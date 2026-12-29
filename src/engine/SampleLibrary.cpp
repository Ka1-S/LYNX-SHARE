#include "engine/FileSort.h"
#include "engine/SafeText.h"
#include "core/SafeLimits.h"
#include "engine/SampleLibrary.h"
#include "core/FlSettings.h"
#include "core/CacheBudget.h"
#include "core/CacheView.h" // round 190zb_b: the budget of the sample copies (Settings › General › Cache)
#include "core/CacheCheck.h"
#include "platform/Paths.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <functional>
#include <map>
#include <set>

#include "core/AudioEdit.h"
#include "core/ContentShare.h"
#include "core/SampleFiles.h"
#include "core/OggVorbis.h"
#include "engine/OpusFormat.h"
#include "core/Mp3Decoder.h"
#include "core/TimeStretch.h"
#include "core/VideoTrack.h"
#include "core/LoadTrace.h"
#include "engine/Mp3Format.h"
#include "engine/WavPackFormat.h"
#include "core/Speech.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <fcntl.h> // (round 190zo-C: syncPcmLater)
 #include <sys/mman.h>
 #include <unistd.h>
#endif

namespace lynx
{
// round 190yw: core/SampleFiles.h's gaplessMp3Suffix as a juce::String, made once (a name is checked without a std::string copy)
static const juce::String& gaplessMp3SuffixJuce()
{
    static const juce::String suffix = juce::String::fromUTF8 (gaplessMp3Suffix.data(), (int) gaplessMp3Suffix.size());
    return suffix;
}

namespace
{
// Decoded samples are shared by every SampleLibrary of the process (the export's engine finds what the open project
// already decoded) and may be loaded from several threads at once (round 112: an open decodes its samples in parallel,
// off the message thread). A path being decoded is waited for, not decoded twice (its stream cache file is written once).
struct SharedCache
{
    std::mutex lock;
    std::condition_variable done;
    std::map<juce::String, std::weak_ptr<const SampleData>> entries;
    std::set<juce::String> loading;
    // round 190ks: the decoded samples in RAM by their content's fingerprint, so a second file with the same audio (a copy
    // in another folder) shares the first one's data instead of holding it twice
    std::multimap<std::uint64_t, std::weak_ptr<const SampleData>> byContent;
    // round 190zo-C: the RAM budget's paths (SampleLibrary::setMappablePaths) and those it sent to the disk cache
    std::set<juce::String> mappable, budgetMapped;
    // stretched copies (pitch-preserving tempo follow): the latest length per file, kept (shared like the decoded ones)
    std::mutex stretchLock;
    std::map<juce::String, std::shared_ptr<const SampleData>> stretched;
};

SharedCache& sharedCache()
{
    static SharedCache c;
    return c;
}

std::atomic<std::int64_t> ramBudgetBytes { 0 }; // (round 190zo-C: SampleLibrary::setRamBudget; 0 = no limit)
thread_local bool budgetMappedNow = false;      // (decode tells loadVia that the budget sent the sample to the disk cache)
} // namespace

namespace
{
// round 190ks: what makes two decoded samples interchangeable — the audio and everything a channel reads beside it
std::uint64_t contentPrint (const SampleData& d) noexcept
{
    auto h = contentshare::hashBytes (d.left.data(), d.left.size() * sizeof (float));
    h = contentshare::hashBytes (d.right.data(), d.right.size() * sizeof (float), h);
    const double fields[] = { d.sampleRate, (double) d.loopStart, (double) d.loopEnd, (double) d.acidBeats, (double) d.sliceMarkers,
                              (double) d.bitsPerSample, d.floatData ? 1.0 : 0.0, d.cropped ? 1.0 : 0.0, d.cropFrom, d.cropTo };
    h = contentshare::hashBytes (fields, sizeof (fields), h);
    return contentshare::hashBytes (d.markerStarts.data(), d.markerStarts.size() * sizeof (std::int64_t), h);
}

bool sameContent (const SampleData& a, const SampleData& b) noexcept
{
    return a.sampleRate == b.sampleRate && a.loopStart == b.loopStart && a.loopEnd == b.loopEnd && a.markerStarts == b.markerStarts
           && a.fileMarkers == b.fileMarkers // (issue #316: same starts, other names or region ends)
           && a.acidBeats == b.acidBeats && a.sliceMarkers == b.sliceMarkers && a.bitsPerSample == b.bitsPerSample && a.floatData == b.floatData
           && a.cropped == b.cropped && a.cropFrom == b.cropFrom && a.cropTo == b.cropTo && a.left.size() == b.left.size()
           && a.right.size() == b.right.size() && ! a.isMapped() && ! b.isMapped()
           // (an empty channel's data() may be null: memcmp only on samples, round 190mo's UBSan run)
           && (a.left.empty() || std::memcmp (a.left.data(), b.left.data(), a.left.size() * sizeof (float)) == 0)
           && (a.right.empty() || std::memcmp (a.right.data(), b.right.data(), a.right.size() * sizeof (float)) == 0);
}

// the data already in RAM with the same content, else `data` itself (then remembered); under the cache's lock
std::shared_ptr<const SampleData> shareContent (SharedCache& shared, std::shared_ptr<const SampleData> data, std::uint64_t print)
{
    const auto [from, to] = shared.byContent.equal_range (print);
    for (auto it = from; it != to;)
    {
        auto other = it->second.lock();
        if (other == nullptr)
        {
            it = shared.byContent.erase (it); // (its last user let it go)
            continue;
        }
        if (other == data || sameContent (*other, *data))
            return other;
        ++it;
    }
    shared.byContent.emplace (print, data);
    return data;
}
} // namespace

namespace
{
// FL stores many factory samples as WAV whose "data" is an Ogg Vorbis stream
// (format tag 0x674F/0x6750/0x6751, "Og"). JUCE's WAV reader doesn't understand this.
std::unique_ptr<juce::MemoryBlock> extractOggFromWav (const juce::File& file)
{
    juce::MemoryBlock bytes;

    if (! file.loadFileAsData (bytes) || bytes.getSize() < 12)
        return nullptr;

    const auto* d = static_cast<const juce::uint8*> (bytes.getData());

    if (std::memcmp (d, "RIFF", 4) != 0 || std::memcmp (d + 8, "WAVE", 4) != 0)
        return nullptr;

    bool isOgg = false;

    for (size_t pos = 12; pos + 8 <= bytes.getSize();)
    {
        const auto size = (size_t) juce::ByteOrder::littleEndianInt (d + pos + 4);
        const auto body = pos + 8;

        if (std::memcmp (d + pos, "fmt ", 4) == 0 && body + 2 <= bytes.getSize())
        {
            const auto tag = juce::ByteOrder::littleEndianShort (d + body);
            isOgg = tag == 0x674F || tag == 0x6750 || tag == 0x6751;
        }
        else if (std::memcmp (d + pos, "data", 4) == 0 && isOgg)
        {
            const auto available = juce::jmin (size, bytes.getSize() - body);
            return std::make_unique<juce::MemoryBlock> (d + body, available);
        }

        pos = body + size + (size & 1);
    }

    return nullptr;
}
// Serves samples decoded up front (FL-exact Ogg Vorbis, core/OggVorbis.h) through JUCE's reader interface.
class DecodedReader final : public juce::AudioFormatReader
{
public:
    explicit DecodedReader (oggvorbis::Decoded d) : juce::AudioFormatReader (nullptr, "Ogg Vorbis (FL)"), decoded (std::move (d))
    {
        sampleRate = decoded.sampleRate;
        bitsPerSample = 32;
        usesFloatingPointData = true;
        numChannels = (unsigned int) decoded.channels;
        lengthInSamples = decoded.data.empty() ? 0 : (juce::int64) decoded.data[0].size();
    }

    bool readSamples (int* const* destSamples, int numDestChannels, int startOffsetInDestBuffer,
                      juce::int64 startSampleInFile, int numSamples) override
    {
        for (int c = 0; c < numDestChannels; ++c)
        {
            if (destSamples[c] == nullptr)
                continue;

            auto* dest = reinterpret_cast<float*> (destSamples[c]) + startOffsetInDestBuffer;

            if (c >= decoded.channels)
            {
                std::fill (dest, dest + numSamples, 0.0f);
                continue;
            }

            const auto& src = decoded.data[(size_t) c];

            for (int i = 0; i < numSamples; ++i)
            {
                const auto pos = startSampleInFile + i;
                dest[i] = pos >= 0 && pos < (juce::int64) src.size() ? src[(size_t) pos] : 0.0f;
            }
        }

        return true;
    }

    // round 190px: the decoded channels themselves (SampleLibrary::decode takes them instead of copying them twice)
    oggvorbis::Decoded& decodedData() noexcept { return decoded; }

private:
    oggvorbis::Decoded decoded;
};

// FL's Ogg-in-WAV samples and .ogg files, decoded the way FL decodes them (REA_rodada77); null when the file is
// something else or does not decode.
std::unique_ptr<juce::AudioFormatReader> createFlOggReader (const juce::File& file)
{
    juce::MemoryBlock head;

    if (auto in = file.createInputStream())
        in->readIntoMemoryBlock (head, 4096);

    const auto* h = static_cast<const std::uint8_t*> (head.getData());

    if (! oggvorbis::isOggWav (h, head.getSize()) && ! oggvorbis::isOggStream (h, head.getSize()))
        return nullptr;

    juce::MemoryBlock bytes;

    if (! file.loadFileAsData (bytes))
        return nullptr;

    oggvorbis::Decoded decoded;

    if (! oggvorbis::decode (static_cast<const std::uint8_t*> (bytes.getData()), bytes.getSize(), decoded)
        || decoded.sampleRate <= 0 || decoded.data.empty() || decoded.data[0].empty())
        return nullptr;

    return std::make_unique<DecodedReader> (std::move (decoded));
}

// Round 190yh (audit G-audioDecode: "64-bit float WAV refused; FFmpeg / REAPER / Live read it"): JUCE's WAV reader takes
// at most 32 bits a sample, so a WAVE_FORMAT_IEEE_FLOAT file of 64 bits (plain or WAVE_FORMAT_EXTENSIBLE with the float
// sub-format) is read here, each double rounded to the nearest float (LYNX's targets are all little-endian, as the file). RIFF only (RF64 / RIFX 64-bit float
// files were not seen).
class Float64WavReader final : public juce::AudioFormatReader
{
public:
    Float64WavReader (juce::InputStream* in, juce::int64 dataStart, juce::int64 frames, unsigned int channels, double rate)
        : juce::AudioFormatReader (in, "WAV file"), start (dataStart)
    {
        sampleRate = rate;
        bitsPerSample = 64;
        usesFloatingPointData = true;
        numChannels = channels;
        lengthInSamples = frames;
    }

    bool readSamples (int* const* destSamples, int numDestChannels, int startOffsetInDestBuffer, juce::int64 startSampleInFile, int numSamples) override
    {
        const auto frameBytes = (std::size_t) numChannels * 8;
        for (int c = 0; c < numDestChannels; ++c)
            if (destSamples[c] != nullptr)
                std::fill_n (reinterpret_cast<float*> (destSamples[c]) + startOffsetInDestBuffer, numSamples, 0.0f);
        auto from = std::max<juce::int64> (0, startSampleInFile);
        const auto to = std::min<juce::int64> (lengthInSamples, startSampleInFile + numSamples);
        while (from < to)
        {
            const auto n = (int) std::min<juce::int64> (to - from, 4096);
            block.resize ((std::size_t) n * frameBytes);
            if (! input->setPosition (start + from * (juce::int64) frameBytes))
                return false;
            const auto got = input->read (block.data(), (int) block.size()) / (int) frameBytes;
            for (int c = 0; c < numDestChannels && c < (int) numChannels; ++c)
            {
                if (destSamples[c] == nullptr)
                    continue;
                auto* dest = reinterpret_cast<float*> (destSamples[c]) + startOffsetInDestBuffer + (from - startSampleInFile);
                for (int i = 0; i < got; ++i)
                {
                    double v;
                    std::memcpy (&v, block.data() + (std::size_t) i * frameBytes + (std::size_t) c * 8, 8);
                    dest[i] = std::isfinite (v) ? (float) v : 0.0f;
                }
            }
            if (got < n)
                break;
            from += n;
        }
        return true;
    }

private:
    juce::int64 start = 0;
    std::vector<char> block;
};

std::unique_ptr<juce::AudioFormatReader> createFloat64WavReader (const juce::File& file)
{
    auto in = file.createInputStream();
    if (in == nullptr)
        return nullptr;
    char riff[12] {};
    if (in->read (riff, 12) != 12 || std::memcmp (riff, "RIFF", 4) != 0 || std::memcmp (riff + 8, "WAVE", 4) != 0)
        return nullptr;
    const auto fileSize = in->getTotalLength();
    unsigned int channels = 0;
    double rate = 0.0;
    bool float64 = false;
    for (int chunks = 0; chunks < 4096 && in->getPosition() + 8 <= fileSize; ++chunks)
    {
        char id[4] {};
        if (in->read (id, 4) != 4)
            return nullptr;
        const auto size = (juce::int64) (juce::uint32) in->readInt();
        const auto body = in->getPosition();
        if (std::memcmp (id, "fmt ", 4) == 0 && size >= 16)
        {
            const auto tag = (juce::uint16) in->readShort();
            channels = (unsigned int) (juce::uint16) in->readShort();
            rate = (double) (juce::uint32) in->readInt();
            in->skipNextBytes (6); // byte rate, block align
            const auto bits = (juce::uint16) in->readShort();
            auto format = tag;
            if (tag == 0xFFFE && size >= 40) // WAVE_FORMAT_EXTENSIBLE: the sub-format GUID's first two bytes
            {
                in->skipNextBytes (8); // cbSize, valid bits, channel mask
                format = (juce::uint16) in->readShort();
            }
            float64 = format == 3 && bits == 64;
            if (! float64)
                return nullptr; // (every other WAV is JUCE's)
        }
        else if (std::memcmp (id, "data", 4) == 0)
        {
            if (! float64 || channels == 0 || channels > 64 || ! (rate >= saferead::minFileRate && rate <= saferead::maxFileRate))
                return nullptr;
            const auto bytes = std::min (size, fileSize - body);
            const auto frames = bytes / ((juce::int64) channels * 8);
            return std::make_unique<Float64WavReader> (in.release(), body, frames, channels, rate);
        }
        if (! in->setPosition (body + size + (size & 1)))
            return nullptr;
    }
    return nullptr;
}

// Round 190yh (audit G-audioDecode: "multichannel files (5.1 WAV / FLAC) keep only L / R, no downmix"): a file of more
// than two channels plays as its stereo downmix, ITU-R BS.775's: the left and right channels at unity, the centre and
// the surrounds at -3 dB (0.7071) into their side, LFE left out; a centre surround at -6 dB into both. Channels the file
// does not name (a discrete layout) alternate left / right at -3 dB after the first two. Every read path of the library
// gets the two channels; before, the third and later channels were silently dropped.
class StereoDownmixReader final : public juce::AudioFormatReader
{
public:
    explicit StereoDownmixReader (std::unique_ptr<juce::AudioFormatReader> s)
        : juce::AudioFormatReader (nullptr, s->getFormatName()), source (std::move (s))
    {
        sampleRate = source->sampleRate;
        bitsPerSample = 32;
        usesFloatingPointData = true;
        numChannels = 2;
        lengthInSamples = source->lengthInSamples;
        metadataValues = source->metadataValues;
        const auto layout = source->getChannelLayout();
        const auto n = (int) source->numChannels;
        for (int c = 0; c < n; ++c)
        {
            using T = juce::AudioChannelSet;
            const auto type = layout.size() == n ? layout.getTypeOfChannel (c) : T::discreteChannel0;
            constexpr float half = 0.70710678f;
            std::pair<float, float> g { 0.0f, 0.0f };
            switch (type)
            {
                case T::left: g = { 1.0f, 0.0f }; break;
                case T::right: g = { 0.0f, 1.0f }; break;
                case T::centre: g = { half, half }; break;
                case T::LFE: case T::LFE2: break;
                case T::leftSurround: case T::leftSurroundRear: case T::leftSurroundSide: case T::leftCentre: case T::wideLeft:
                case T::topFrontLeft: case T::topRearLeft: case T::topSideLeft:
                    g = { half, 0.0f };
                    break;
                case T::rightSurround: case T::rightSurroundRear: case T::rightSurroundSide: case T::rightCentre: case T::wideRight:
                case T::topFrontRight: case T::topRearRight: case T::topSideRight:
                    g = { 0.0f, half };
                    break;
                case T::centreSurround: case T::topMiddle: case T::topFrontCentre: case T::topRearCentre:
                    g = { 0.5f, 0.5f };
                    break;
                default: // discrete / unknown: the first two are left and right, the rest alternate
                    g = c < 2 ? std::pair<float, float> { c == 0 ? 1.0f : 0.0f, c == 1 ? 1.0f : 0.0f }
                              : std::pair<float, float> { c % 2 == 0 ? half : 0.0f, c % 2 == 1 ? half : 0.0f };
                    break;
            }
            gains.push_back (g);
        }
    }

    juce::AudioChannelSet getChannelLayout() override { return juce::AudioChannelSet::stereo(); }

    bool readSamples (int* const* destSamples, int numDestChannels, int startOffsetInDestBuffer, juce::int64 startSampleInFile, int numSamples) override
    {
        buffer.setSize ((int) source->numChannels, numSamples, false, false, true);
        if (! source->read (&buffer, 0, numSamples, startSampleInFile, true, true))
            return false;
        for (int d = 0; d < numDestChannels; ++d)
        {
            if (destSamples[d] == nullptr)
                continue;
            auto* dest = reinterpret_cast<float*> (destSamples[d]) + startOffsetInDestBuffer;
            std::fill_n (dest, numSamples, 0.0f);
            if (d > 1)
                continue;
            for (int c = 0; c < buffer.getNumChannels(); ++c)
                if (const auto g = d == 0 ? gains[(std::size_t) c].first : gains[(std::size_t) c].second; g != 0.0f)
                    juce::FloatVectorOperations::addWithMultiply (dest, buffer.getReadPointer (c), g, numSamples);
        }
        return true;
    }

private:
    std::unique_ptr<juce::AudioFormatReader> source;
    std::vector<std::pair<float, float>> gains;
    juce::AudioBuffer<float> buffer;
};
} // namespace

SampleLibrary::SampleLibrary()
{
    registerAudioFormats (formats); // LYNX's MP3 reader first (round 157b), then JUCE's
    formats.registerFormat (new WavPackAudioFormat(), false); // .wv files from FL packs
    // round 190tg: a cache file that fails its check is logged in the settings folder too (core/CacheCheck.h)
    static std::once_flag logNamed;
    std::call_once (logNamed, [] { cachecheck::setLogFile (platform::settingsFile ("cache-check.log").getFullPathName().toStdString()); });
}

bool SampleLibrary::isSampleFile (const juce::File& file)
{
    // (round 190xc: a .webm / .mkv with only audio in it, e.g. what the downloader saves, is a sample; a video is not)
    return isSampleExtension (file.getFileExtension().toStdString()) || (file.hasFileExtension ("webm;mkv") && isAudioOnlyMatroska (file));
}

bool SampleLibrary::readMono (const juce::File& file, double seconds, std::vector<float>& mono, double& sampleRate)
{
    mono.clear();
    const auto reader = createReader (file);
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->numChannels == 0 || reader->lengthInSamples <= 0)
        return false;
    sampleRate = reader->sampleRate;
    const auto frames = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (seconds * reader->sampleRate), (juce::int64) 1 << 26);
    const auto channels = (int) juce::jmin (reader->numChannels, 8u);
    juce::AudioBuffer<float> buffer (channels, frames);
    if (! reader->read (&buffer, 0, frames, 0, true, true))
        return false;
    mono.assign ((std::size_t) frames, 0.0f);
    for (int c = 0; c < channels; ++c)
    {
        const auto* data = buffer.getReadPointer (c);
        for (int i = 0; i < frames; ++i)
            mono[(std::size_t) i] += data[i] / (float) channels;
    }
    return true;
}

juce::String SampleLibrary::wildcard() const
{
    // FL's speech files are samples too (round 168b); M4A / AAC through the system's decoder (round 190ud: macOS's Core
    // Audio lists them already)
    auto w = formats.getWildcardForAllFormats() + ";*.speech";
    for (const auto* e : { "*.m4a", "*.aac" })
        if (! w.containsIgnoreCase (e))
            w << ";" << e;
    return w;
}

namespace
{
std::atomic<SampleLibrary::VideoSoundDecoder> videoSoundDecoder { nullptr };
}

void SampleLibrary::setVideoSoundDecoder (VideoSoundDecoder decoder) noexcept { videoSoundDecoder.store (decoder); }

namespace
{
std::atomic<SampleLibrary::SoundFileDecoder> soundFileDecoder { nullptr };
}

void SampleLibrary::setSoundFileDecoder (SoundFileDecoder decoder) noexcept { soundFileDecoder.store (decoder); }

// Round 190wx (L-1, L-9): how many frames a file of this size can really hold. A header's length is never compared with
// the file by JUCE: a 22 KB WAV whose data chunk claims 2 GB wrote 4.29 GB of stream cache (FLAC STREAMINFO and RF64's
// ds64 the same). PCM stores every frame; a compressed stream costs at least a few bytes per 4,096 frames even for
// digital silence (FLAC's constant subframes), so 2,048 frames per byte is far above any real file.
juce::int64 SampleLibrary::framesFileCanHold (const juce::File& file, const juce::AudioFormatReader& reader)
{
    const auto bytes = std::max<juce::int64> (0, file.getSize());
    const auto format = reader.getFormatName();
    // (an M4A / AAC file off macOS is read from the WAV the system decoder wrote: the WAV reader, the small AAC file;
    // the Windows self-test's 1.5 s tone came out 0.1 s long with the PCM bound)
    // (JUCE's own two names exactly: "WavPack" contains "WAV", and FL's packed .wv samples were cut to an eighth or so)
    const bool pcm = (format == "WAV file" || format == "AIFF file")
                     && ! isSystemDecodedExtension (file.getFileExtension().toStdString());
    const auto frameBytes = (juce::int64) std::max (1, (int) reader.numChannels) * std::max (1, (int) reader.bitsPerSample / 8);
    const auto bound = pcm ? bytes / frameBytes : bytes * 2048;
    return std::min<juce::int64> (bound, (juce::int64) saferead::maxStreamFrames);
}

std::unique_ptr<juce::AudioFormatReader> SampleLibrary::createReader (const juce::File& file, bool gaplessMp3, bool downmix)
{
    // a video file: its sound track, decoded by the system into a cached WAV (round als190ka, issue #193); a WebM /
    // Matroska file with only Opus or Vorbis audio in it is read by LYNX itself (round 190xc)
    if (videotrack::isVideoPath (file.getFullPathName().toStdString()) && ! isAudioOnlyMatroska (file))
    {
        if (const auto decoder = videoSoundDecoder.load(); decoder != nullptr)
            if (const auto wav = decoder (file); wav.existsAsFile())
                return std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (wav));
        return nullptr;
    }

    // round 190wx: the length and rate a file claims, checked against what it can hold (see framesFileCanHold); a rate
    // outside 1 kHz … 768 kHz is not audio (a 200 MHz header scaled the in-memory cap to a 4.3 GB buffer, L-9)
    auto checked = [&file, downmix] (std::unique_ptr<juce::AudioFormatReader> reader) -> std::unique_ptr<juce::AudioFormatReader> {
        if (reader == nullptr)
            return nullptr;
        if (! (reader->sampleRate >= saferead::minFileRate && reader->sampleRate <= saferead::maxFileRate) || reader->numChannels > 64)
            return nullptr;
        reader->lengthInSamples = std::min (reader->lengthInSamples, framesFileCanHold (file, *reader));
        if (reader->numChannels > 2 && downmix) // (round 190yh: the stereo downmix, above)
            return std::make_unique<StereoDownmixReader> (std::move (reader));
        return reader;
    };
    // round 190wx (W6-L-2): every reader that decodes up front (MP3, FL's Ogg, WavPack, NCW) can run out of memory on
    // a long file; that fails this file's load as unreadable, it never ends LYNX (field crash 6e571509: bad_alloc out of
    // the MP3 reader while a project opened)
    const auto guarded = [&checked] (auto&& open) -> std::unique_ptr<juce::AudioFormatReader> {
        try
        {
            return checked (open());
        }
        catch (const std::bad_alloc&)
        {
            return nullptr;
        }
    };
    return guarded ([&]() -> std::unique_ptr<juce::AudioFormatReader> {

    // round 190yw (G-audioDecode:6.0): a channel's gapless MP3 — LYNX's MP3 reader with the gapless timing (another
    // file named .mp3 that it does not take goes on as any file)
    if (gaplessMp3)
    {
        Mp3AudioFormat gapless (mp3::Timing::gapless);
        if (auto stream = file.createInputStream())
            if (auto reader = std::unique_ptr<juce::AudioFormatReader> (gapless.createReaderFor (stream.release(), true)))
                return reader;
    }

    // round 190ud (issue #375): M4A / AAC. macOS: JUCE's CoreAudioFormat reads them (by extension); elsewhere the app's
    // decoder writes a cached WAV. Never tried by content: no other reader here reads MPEG-4, and an ADTS stream could
    // pass the MP3 reader's sniffing.
    if (isSystemDecodedExtension (file.getFileExtension().toStdString()))
    {
        if (auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (file)))
            return reader;
        if (const auto decoder = soundFileDecoder.load(); decoder != nullptr)
            if (const auto wav = decoder (file); wav.existsAsFile())
                return std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (wav));
        return nullptr;
    }

    // before JUCE's own Ogg reader (vorbisfile), which drops blocks in many of FL's files (REA_rodada77 §3)
    if (auto reader = createFlOggReader (file))
        return reader;

    if (auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (file)))
        return reader;

    // a 64-bit float WAV (round 190yh), which JUCE's reader refuses
    if (auto reader = createFloat64WavReader (file))
        return reader;

    // Misleading extension (e.g. an Ogg saved as .wav): try every format by content.
    if (auto* reader = formats.createReaderFor (file.createInputStream()))
        return std::unique_ptr<juce::AudioFormatReader> (reader);

    if (auto ogg = extractOggFromWav (file))
    {
        juce::OggVorbisAudioFormat vorbis;

        // The reader takes ownership of the stream; on failure, JUCE itself deletes the stream.
        if (auto* reader = vorbis.createReaderFor (new juce::MemoryInputStream (std::move (*ogg)), true))
            return std::unique_ptr<juce::AudioFormatReader> (reader);
    }

    return nullptr;
    });
}

namespace
{
// Time-stretched copies on disk (round 165i): opening a project stretched every "keep pitch" sample again (FL's Thief:
// 23 vocal chops, 2.0 s of the 4.4 s open). The copy is kept in the cache folder, keyed by the source file (path, size,
// date), the ratio, the method and the stretcher's own fingerprint — a short test signal stretched by this build — so
// a changed algorithm never reuses an old copy. The floats are stored as computed: what plays is bit for bit the same.
// Round 190tg: version 2 of the file (core/CacheCheck.h cachecheck::str): a 64-byte header with an XXH3-64 hash of the
// header and the samples, checked on every read; a file that fails it (or an older version-1 file) is deleted and made
// again, and logged.
constexpr auto stretchHeader = (int) cachecheck::str::headerBytes;
// round 190px (perf 7): the header's channel count for a stereo copy whose two channels are the same samples — one
// channel is stored, both read it (Thief: the stretched copies of its four long stems, 67 MB of the 229 MB locked in
// RAM). An older LYNX refuses the file (channels other than 1 / 2) and stretches again.
constexpr std::int32_t stretchStereoSame = cachecheck::str::stereoSame;
// the stretched copies' limit: a third of Settings › General › Cache's budget (1 GB at its default; round 190zb_b), pruned
// (oldest first) to 3/4 of it when exceeded: cacheview::stretchLimitBytes()

std::uint64_t fnv (const void* data, std::size_t bytes, std::uint64_t h = 1469598103934665603ULL) noexcept
{
    const auto* b = static_cast<const unsigned char*> (data);
    for (std::size_t i = 0; i < bytes; ++i)
        h = (h ^ b[i]) * 1099511628211ULL;
    return h;
}

std::uint64_t stretchFingerprint (StretchMethod method)
{
    // one print per method (round 175a: the warp modes 3…6 shared method 2's, so a change to them kept stale files)
    static std::array<std::once_flag, (std::size_t) stretchMethodCount> once;
    static std::array<std::uint64_t, (std::size_t) stretchMethodCount> prints {};
    const auto m = (std::size_t) juce::jlimit (0, stretchMethodCount - 1, (int) method);
    std::call_once (once[m], [m] {
        SampleData test;
        test.sampleRate = 44100.0;
        std::uint32_t noise = 12345;
        for (int i = 0; i < 6000; ++i)
        {
            noise = noise * 1664525u + 1013904223u;
            const auto n = (float) (noise >> 8) / 16777216.0f - 0.5f;
            const auto t = (double) i / test.sampleRate;
            test.left.push_back ((float) (0.5 * std::sin (2.0 * 3.14159265358979 * 220.0 * t)) + 0.1f * n + (i % 1500 == 0 ? 0.8f : 0.0f));
            test.right.push_back ((float) (0.4 * std::sin (2.0 * 3.14159265358979 * 331.0 * t)) - 0.1f * n);
        }
        const auto out = timeStretch (test, 2.6, (StretchMethod) m); // (beyond 2x: the seeded randomised steps count too)
        auto h = fnv (out->left.data(), out->left.size() * sizeof (float));
        h = fnv (out->right.data(), out->right.size() * sizeof (float), h);
        if ((StretchMethod) m == StretchMethod::beats) // and Beats' transposed pieces
        {
            const auto up = timeStretch (test, 2.6, StretchMethod::beats, 5.0);
            h = fnv (up->left.data(), up->left.size() * sizeof (float), h);
        }
        prints[m] = h;
    });
    return prints[m];
}

// Round 190ik: Complex Pro's own engine print (its transposition with the formants kept), keyed only into Complex Pro's
// copies so the plain Complex ones stay valid
juce::String proFingerprintKey (StretchMethod method, const StretchOptions& options)
{
    if (method != StretchMethod::complex || ! stretchBakesPitch (method, options.modes))
        return {};
    static const auto print = [] {
        SampleData test;
        test.sampleRate = 44100.0;
        for (int i = 0; i < 6000; ++i)
        {
            const auto t = (double) i / test.sampleRate;
            test.left.push_back ((float) (0.3 * std::sin (2.0 * 3.14159265358979 * 220.0 * t) + 0.2 * std::sin (2.0 * 3.14159265358979 * 660.0 * t)));
        }
        StretchOptions pro;
        pro.modes.complexPro = true;
        const auto out = timeStretch (test, 2.6, StretchMethod::complex, 5.0, pro);
        return fnv (out->left.data(), out->left.size() * sizeof (float));
    }();
    return "|pf" + juce::String::toHexString ((juce::int64) print);
}

// A warp map's part of a cache key ("" for none). "wm1": the mapped renderer's version — raise it when its output changes
juce::String stretchMapKey (const StretchMap& map)
{
    if (map.empty())
        return {};
    juce::String s;
    for (const auto& [x, y] : map)
        s << juce::String (x, 3) << ',' << juce::String (y, 3) << ';';
    return "|wm1:" + juce::String::toHexString (s.hashCode64());
}

juce::File stretchCacheFile (const juce::String& path, double ratio, StretchMethod method, double semitones, const StretchMap& map,
                             const StretchOptions& options)
{
    // (round 190yw: a gapless MP3's name, core/SampleFiles.h samplePlayKey: the file's, its stretch kept apart)
    // (no std::string of the path unless it carries the suffix: this runs for every stretched sample a view asks for)
    const auto gapless = path.endsWith (gaplessMp3SuffixJuce());
    const auto source = platform::localFile (gapless ? path.dropLastCharacters ((int) gaplessMp3SuffixJuce().length()) : path);
    if (! source.existsAsFile())
        return {};
    const auto key = source.getFullPathName() + (gapless ? "|gapless" : "") + "|" + juce::String (source.getSize()) + "|" + juce::String (source.getLastModificationTime().toMilliseconds())
                   + "|" + juce::String (ratio, 10) + "|" + juce::String ((int) method) + "|" + juce::String::toHexString ((juce::int64) stretchFingerprint (method))
                   + (semitones != 0.0 ? "|st" + juce::String (semitones, 6) : juce::String()) + stretchMapKey (map)
                   + juce::String (stretchOptionsKey (options, method)) + proFingerprintKey (method, options);
    return SampleLibrary::cacheFolder().getChildFile (juce::String::toHexString (key.hashCode64()) + ".str");
}

// A precomputed span's stretched copy on disk (round 190gn): keyed by the span's audio (rate, frames and a hash of its
// floats), the ratio, the method, the stretcher's fingerprint and the warp mode's own settings
juce::File spanCacheFile (const SampleData& span, double ratio, StretchMethod method, double semitones, const StretchOptions& options)
{
    if (span.frames() == 0)
        return {};
    auto h = fnv (span.leftData(), span.frames() * sizeof (float));
    if (span.isStereo())
        h = fnv (span.rightData(), span.frames() * sizeof (float), h);
    const auto key = "span|" + juce::String::toHexString ((juce::int64) h) + "|" + juce::String (span.sampleRate, 3) + "|" + juce::String ((juce::int64) span.frames())
                     + "|" + juce::String (ratio, 10) + "|" + juce::String ((int) method) + "|" + juce::String::toHexString ((juce::int64) stretchFingerprint (method))
                     + (semitones != 0.0 ? "|st" + juce::String (semitones, 6) : juce::String())
                     + juce::String (stretchOptionsKey (options, method)) // (rollup 0.1.28: round 190fm's warp settings)
                     + proFingerprintKey (method, options);
    return SampleLibrary::cacheFolder().getChildFile (juce::String::toHexString (key.hashCode64()) + ".str");
}

// Round 190gn (A2, memory): a stretched copy read back from the disk cache is mapped from its file instead of copied
// into the process's own memory (FL's Thief: 24 copies, 229 MB of private memory), and every page of the mapping is
// locked in RAM (VirtualLock / mlock) before the sampler can see it: the audio thread never waits for the disk and
// never takes a page fault on it (locked pages are always mapped and resident). The pages are the cache file's, not
// the process's (no commit, shared with another LYNX that maps the same copy). When the pages can't be locked (the
// system's limit for locked memory) the copy is read into RAM as before. The floats are the file's: the same sound.
namespace lockedpages
{
std::mutex& budgetLock()
{
    static std::mutex m;
    return m;
}
#if JUCE_WINDOWS
std::size_t& lockedTotal()
{
    static std::size_t total = 0;
    return total;
}
#endif

bool lock (const void* at, std::size_t bytes)
{
    if (at == nullptr || bytes == 0)
        return false;
    static const bool off = [] { const auto* e = std::getenv ("LYNX_STRETCH_MAP"); return e != nullptr && e[0] == '0'; }();
    if (off)
        return false;
#if JUCE_WINDOWS
    // a process may lock about its minimum working set: raise it (and the maximum) by what is locked
    const std::scoped_lock l (budgetLock());
    const auto process = GetCurrentProcess();
    SIZE_T least = 0, most = 0;
    if (! GetProcessWorkingSetSize (process, &least, &most))
        return false;
    const SIZE_T slack = 4u << 20;
    if (! SetProcessWorkingSetSize (process, least + bytes + slack, std::max (most, least + bytes + slack) + bytes))
        return false;
    if (! VirtualLock (const_cast<void*> (at), bytes))
    {
        SetProcessWorkingSetSize (process, least, most);
        return false;
    }
    lockedTotal() += bytes;
    return true;
#else
    return mlock (at, bytes) == 0;
#endif
}

void unlock (const void* at, std::size_t bytes)
{
    if (at == nullptr || bytes == 0)
        return;
#if JUCE_WINDOWS
    const std::scoped_lock l (budgetLock());
    VirtualUnlock (const_cast<void*> (at), bytes);
    const auto process = GetCurrentProcess();
    SIZE_T least = 0, most = 0;
    if (GetProcessWorkingSetSize (process, &least, &most) && least > bytes)
        SetProcessWorkingSetSize (process, least - bytes, most > bytes ? most - bytes : most);
    lockedTotal() -= std::min (lockedTotal(), bytes);
#else
    munlock (at, bytes);
#endif
}

// the bytes of [at, at + bytes) that are resident and locked now (Windows: the working set's Valid + Locked bits;
// elsewhere resident pages, the lock itself is mlock's promise) — the load log's proof. `locked` false (round 190zo-C,
// the RAM view): resident, locked or not.
std::int64_t lockedBytes (const void* at, std::size_t bytes, bool locked = true)
{
    if (at == nullptr || bytes == 0)
        return 0;
#if JUCE_WINDOWS
    struct Block { void* va; ULONG_PTR flags; }; // PSAPI_WORKING_SET_EX_INFORMATION (flags bit 0 Valid, bit 22 Locked)
    using Query = BOOL (WINAPI*) (HANDLE, PVOID, DWORD);
    static const auto query = (Query) (void*) GetProcAddress (GetModuleHandleW (L"kernel32.dll"), "K32QueryWorkingSetEx");
    if (query == nullptr)
        return -1;
    SYSTEM_INFO info {};
    GetSystemInfo (&info);
    const auto page = (std::size_t) info.dwPageSize;
    const auto first = reinterpret_cast<std::uintptr_t> (at) / page * page;
    const auto pages = (reinterpret_cast<std::uintptr_t> (at) + bytes - first + page - 1) / page;
    std::vector<Block> blocks (pages);
    for (std::size_t i = 0; i < pages; ++i)
        blocks[i].va = reinterpret_cast<void*> (first + i * page);
    if (! query (GetCurrentProcess(), blocks.data(), (DWORD) (blocks.size() * sizeof (Block))))
        return -1;
    std::int64_t in = 0;
    for (const auto& b : blocks)
        if ((b.flags & 1u) != 0 && (! locked || (b.flags & (1u << 22)) != 0))
            in += (std::int64_t) page;
    return std::min<std::int64_t> (in, (std::int64_t) bytes);
#else
    juce::ignoreUnused (locked);
    const auto page = (std::size_t) sysconf (_SC_PAGESIZE);
    const auto first = reinterpret_cast<std::uintptr_t> (at) / page * page;
    const auto pages = (reinterpret_cast<std::uintptr_t> (at) + bytes - first + page - 1) / page;
    std::vector<unsigned char> resident (pages);
   #if defined(__APPLE__)
    if (mincore (reinterpret_cast<void*> (first), pages * page, reinterpret_cast<char*> (resident.data())) != 0)
   #else
    if (mincore (reinterpret_cast<void*> (first), pages * page, resident.data()) != 0)
   #endif
        return -1;
    std::int64_t in = 0;
    for (const auto r : resident)
        in += (r & 1) != 0 ? (std::int64_t) page : 0;
    return std::min<std::int64_t> (in, (std::int64_t) bytes);
#endif
}
} // namespace lockedpages

// the owner of a mapped, locked stretched copy (SampleData::mapping)
struct LockedCopy
{
    std::unique_ptr<juce::MemoryMappedFile> file;
    const void* at = nullptr;
    std::size_t bytes = 0;
    ~LockedCopy() { lockedpages::unlock (at, bytes); }
};

// What every mapped stretched copy holds locked now (memoryUse)
std::mutex& lockedCopiesLock()
{
    static std::mutex m;
    return m;
}
std::vector<std::weak_ptr<const LockedCopy>>& lockedCopies()
{
    static std::vector<std::weak_ptr<const LockedCopy>> list;
    return list;
}

// Round 190tg: a cache file that failed its check goes (the caller makes it again) and the log says so
void dropDamaged (const juce::File& file, cachecheck::Verdict why)
{
    file.deleteFile();
    cachecheck::reportRebuilt (file.getFullPathName().toStdString(), why);
    loadtrace::add ("cache_rebuilt", 0.0);
}

// The copy from a checked file's bytes: mapped and locked when it can be, else copied into RAM
std::shared_ptr<SampleData> stretchedFrom (const char* file, const cachecheck::str::Info& info, std::shared_ptr<LockedCopy> copy)
{
    const auto frames = info.frames;
    const auto channels = info.channels;
    const auto* samples = file + stretchHeader;
    const auto bytes = (std::size_t) info.payloadBytes();
    auto out = std::make_shared<SampleData>();
    out->sampleRate = info.sampleRate;
    if (copy != nullptr && lockedpages::lock (samples, bytes))
    {
        copy->at = samples;
        copy->bytes = bytes;
        out->mappedFrames = (std::size_t) frames;
        out->mappedLeft = reinterpret_cast<const float*> (samples);
        out->mappedRight = channels == 2 ? reinterpret_cast<const float*> (samples) + frames
                           : channels == stretchStereoSame ? out->mappedLeft : nullptr;
        {
            const std::scoped_lock l (lockedCopiesLock());
            auto& list = lockedCopies();
            list.erase (std::remove_if (list.begin(), list.end(), [] (const std::weak_ptr<const LockedCopy>& w) { return w.expired(); }), list.end());
            list.push_back (copy);
        }
        out->mapping = std::move (copy);
        return out;
    }
    // (not mapped: the two channels in RAM, as a stereo copy read this way was)
    const auto* f = reinterpret_cast<const float*> (samples);
    out->left.assign (f, f + frames);
    if (channels == 2)
        out->right.assign (f + frames, f + 2 * frames);
    else if (channels == stretchStereoSame)
        out->right = out->left;
    return out;
}

std::shared_ptr<SampleData> readStretched (const juce::File& file)
{
    if (file == juce::File() || ! file.existsAsFile())
        return nullptr;
    const auto fileBytes = file.getSize();
    cachecheck::str::Info info;
    {
        // the header alone first (round 190gn), its shape against the file's size (round 190tg: anything else goes)
        juce::FileInputStream in (file);
        if (! in.openedOk())
            return nullptr;
        char header[stretchHeader] {};
        const auto got = in.read (header, stretchHeader);
        if (const auto shape = cachecheck::str::readHeader (header, (std::size_t) juce::jmax (0, got), (std::uint64_t) fileBytes, info);
            shape != cachecheck::Verdict::ok)
        {
            dropDamaged (file, shape);
            return nullptr;
        }
    }

    std::shared_ptr<SampleData> out;
    // round 190gn: mapped and locked when it can be; round 190tg: every byte checked against the header's hash first
    auto copy = std::make_shared<LockedCopy>();
    copy->file = std::make_unique<juce::MemoryMappedFile> (file, juce::MemoryMappedFile::readOnly);
    const auto* d = static_cast<const char*> (copy->file->getData());
    if (d != nullptr && (juce::int64) copy->file->getSize() == fileBytes)
    {
        // the pages locked first (stretchedFrom), then checked: locking brings every page in anyway, so the check reads
        // memory that is already there (on Windows a page fault per 4 KB page through the mapping cost more than the hash)
        out = stretchedFrom (d, info, copy);
        auto verdict = cachecheck::Verdict::ok;
        {
            const loadtrace::Scope timing ("cache_check"); // (round 190tg: the check's own cost, in load.log and the --export report)
            verdict = cachecheck::str::verify (d, (std::size_t) fileBytes, info);
        }
        if (verdict != cachecheck::Verdict::ok)
        {
            out.reset();
            copy.reset(); // (unlocked and unmapped before it is deleted: Windows keeps a mapped file)
            dropDamaged (file, verdict);
            return nullptr;
        }
    }
    else
    {
        copy.reset();
        juce::MemoryBlock block;
        if (! file.loadFileAsData (block))
            return nullptr;
        const auto verdict = cachecheck::str::verify (block.getData(), block.getSize(), info);
        if (verdict != cachecheck::Verdict::ok)
        {
            dropDamaged (file, verdict);
            return nullptr;
        }
        out = stretchedFrom (static_cast<const char*> (block.getData()), info, nullptr);
    }
    file.setLastModificationTime (juce::Time::getCurrentTime()); // (recently used: pruned last)
    return out;
}

void pruneStretchCache()
{
    // writes cut short by quitting (an hour old: not one another LYNX is writing now)
    for (const auto& t : SampleLibrary::cacheFolder().findChildFiles (juce::File::findFiles, false, "*.str.*.tmp"))
        if (t.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::hours (1))
            t.deleteFile();
    const auto files = SampleLibrary::cacheFolder().findChildFiles (juce::File::findFiles, false, "*.str");
    std::vector<cachebudget::Entry> entries;
    for (const auto& f : files)
        entries.push_back ({ f.getSize(), f.getLastModificationTime().toMilliseconds() });
    for (const auto i : cachebudget::toPrune (entries, cacheview::stretchLimitBytes())) // (round 190zb_b: Settings › General › Cache)
        files[(int) i].deleteFile();
}

// round 190tg: `header` (cachecheck::str::makeHeader) was made, with its hash, where the copy was made
void writeStretched (const juce::File& file, const SampleData& data, const std::array<char, cachecheck::str::headerBytes>& header)
{
    static std::once_flag pruned;
    std::call_once (pruned, pruneStretchCache);
    const auto temp = file.getSiblingFile (file.getFileName() + "." + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()) + ".tmp");
    auto ok = false;
    {
        juce::FileOutputStream out (temp);
        if (out.failedToOpen())
            return;
        std::int32_t channels = 0;
        std::memcpy (&channels, header.data() + 24, 4);
        ok = out.write (header.data(), header.size()) && out.write (data.left.data(), data.left.size() * sizeof (float));
        if (ok && channels == 2)
            ok = out.write (data.right.data(), data.right.size() * sizeof (float));
        out.flush();
        ok = ok && out.getStatus().wasOk();
    }
    if (! ok)
    {
        temp.deleteFile();
        return;
    }
    if (! temp.moveFileTo (file)) // (another LYNX wrote it meanwhile: keep that one)
        temp.deleteFile();
}
// The disk copy is written in the background, off the project open (round 165i: on Windows the 23 stretched copies of
// Thief, 229 MB, took 14.7 s of the threads' time to write, the open waited 7 s more than without the cache). One
// low-priority thread, never destroyed: a write cut short by quitting leaves a .tmp, which the next prune removes.
juce::ThreadPool& cacheWriter()
{
    static auto* writer = new juce::ThreadPool (juce::ThreadPoolOptions{}
                                                    .withThreadName ("LYNX stretch cache")
                                                    .withNumberOfThreads (1)
                                                    .withDesiredThreadPriority (juce::Thread::Priority::background));
    return *writer;
}

// Round 190tg: a stretched copy made from a sample whose decoded copy on disk is still waiting for its check after the open
// (checkPcmLater) is written only once that check passes: a copy stretched from damaged samples must not be kept on disk
// with a hash that says it is good. A failed check drops it.
std::mutex& unsettledLock()
{
    static std::mutex m;
    return m;
}
std::map<juce::String, int>& unsettledPaths() // path -> checks still running
{
    static std::map<juce::String, int> m;
    return m;
}
std::multimap<juce::String, std::function<void()>>& heldWrites()
{
    static std::multimap<juce::String, std::function<void()>> m;
    return m;
}

void writeStretchedLater (const juce::File& file, std::shared_ptr<const SampleData> data, const juce::String& source = {})
{
    if (file == juce::File() || data == nullptr || data->isMapped() || data->left.empty() || (! data->right.empty() && data->right.size() != data->left.size()))
        return;
    // round 190tg: the header and its hash now, on the thread that made the copy (a bit that flips while the copy waits for
    // the writer makes a file that fails its check, not one that plays wrong in every later session)
    cachecheck::str::Info info;
    info.sampleRate = data->sampleRate;
    info.frames = (std::int64_t) data->left.size();
    info.channels = data->right.empty() ? 1 : 2;
    if (info.channels == 2 && std::memcmp (data->left.data(), data->right.data(), data->left.size() * sizeof (float)) == 0)
        info.channels = stretchStereoSame;
    std::array<char, cachecheck::str::headerBytes> header {};
    {
        const loadtrace::Scope timing ("cache_seal"); // (the hash's own share of the write)
        cachecheck::str::makeHeader (header.data(), info, data->left.data(), data->right.empty() ? nullptr : data->right.data());
    }
    std::function<void()> write = [file, data = std::move (data), header] { writeStretched (file, *data, header); };
    {
        const std::scoped_lock l (unsettledLock());
        if (source.isNotEmpty() && unsettledPaths().count (source) > 0)
        {
            heldWrites().emplace (source, std::move (write));
            return;
        }
    }
    cacheWriter().addJob (std::move (write));
}
} // namespace

std::shared_ptr<const SampleData> SampleLibrary::loadStretched (const juce::String& path, double ratio, StretchMethod method, double semitones,
                                                               const StretchMap& map, const StretchOptions& options)
{
    if (! stretchBakesPitch (method, options.modes))
        semitones = 0.0; // (only Beats and, round 190ik, Complex Pro render a transposition offline)
    // 10 significant digits: ratios within 0.1 % of 1 are resampled to the exact length, so 4 decimals were too coarse
    const auto key = path + "|" + juce::String (ratio, 10) + "|" + juce::String ((int) method)
                     + (semitones != 0.0 ? "|st" + juce::String (semitones, 6) : juce::String()) + stretchMapKey (map)
                     + juce::String (stretchOptionsKey (options, method)); // (round 190fm: empty for the defaults)
    auto& shared = sharedCache();

    {
        const std::scoped_lock l (shared.stretchLock);
        if (auto it = shared.stretched.find (key); it != shared.stretched.end())
            return it->second;
    }

    static const bool useDisk = [] { const auto* e = std::getenv ("LYNX_STRETCH_DISK"); return e == nullptr || e[0] != '0'; }();
    const auto onDisk = useDisk ? stretchCacheFile (path, ratio, method, semitones, map, options) : juce::File();
    std::shared_ptr<const SampleData> stretched;
    {
        const loadtrace::Scope timing ("stretch_disk_read");
        stretched = readStretched (onDisk);
    }
    if (stretched == nullptr)
    {
        auto original = load (path);

        if (original == nullptr)
            return nullptr;

        std::shared_ptr<SampleData> made;
        {
            const loadtrace::Scope timing ("stretch_compute");
            made = map.empty() ? timeStretch (*original, ratio, method, semitones, options)
                               : timeStretchMapped (*original, map, method, semitones, options);
        }
        // (round 190un: a deferred render given up half-way, core/StretchDefer.h, is neither kept nor written)
        if (made == nullptr || stretchdetail::cancelled())
            return nullptr;
        stretched = std::move (made);
        if (stretched != nullptr && onDisk != juce::File())
            writeStretchedLater (onDisk, stretched, path);
    }

    // the other lengths of this file go when nothing uses them any more (changing the BPM replaces the stretched one).
    // Round 165i: every other length was dropped, also the ones the song being opened still needed — two channels
    // stretching one sample to different lengths (Thief's vocal chops) were stretched again on the message thread
    // while building the rack (rack_stretch 754 ms), each evicting the other
    const std::scoped_lock l (shared.stretchLock);
    for (auto it = shared.stretched.begin(); it != shared.stretched.end();)
        it = it->first.startsWith (path + "|") && it->second.use_count() == 1 ? shared.stretched.erase (it) : std::next (it);

    shared.stretched[key] = stretched;
    return stretched;
}

std::shared_ptr<const SampleData> SampleLibrary::loadStretchedSpan (const juce::String& path, const std::string& variantKey,
                                                                   const std::shared_ptr<const SampleData>& span, double ratio,
                                                                   StretchMethod method, double semitones, const StretchOptions& options)
{
    if (span == nullptr || span->frames() == 0)
        return nullptr;
    if (! stretchBakesPitch (method, options.modes))
        semitones = 0.0;
    const auto key = path + "|span|" + lynx::utf8text::toJuce (variantKey) + "|" + juce::String (ratio, 10) + "|"
                     + juce::String ((int) method) + (semitones != 0.0 ? "|st" + juce::String (semitones, 6) : juce::String())
                     + juce::String (stretchOptionsKey (options, method));
    auto& shared = sharedCache();
    {
        const std::scoped_lock l (shared.stretchLock);
        if (auto it = shared.stretched.find (key); it != shared.stretched.end())
            return it->second;
    }
    // round 190gn (A2): on disk too (the stretch is the costly part of an open: Thief's 10 spans, 1.8 s), keyed by the span's
    // own audio (what is stretched), so any change to the file or to its precomputed effects makes another copy
    static const bool useDisk = [] { const auto* e = std::getenv ("LYNX_STRETCH_DISK"); return e == nullptr || e[0] != '0'; }();
    const auto onDisk = useDisk ? spanCacheFile (*span, ratio, method, semitones, options) : juce::File();
    std::shared_ptr<const SampleData> stretched;
    {
        const loadtrace::Scope timing ("stretch_disk_read");
        if (auto read = readStretched (onDisk))
        {
            copySpanInfo (*span, *read);
            stretched = std::move (read);
        }
    }
    if (stretched == nullptr)
    {
        const loadtrace::Scope timing ("stretch_compute");
        stretched = timeStretchSpan (*span, ratio, method, semitones, options);
        if (stretchdetail::cancelled()) // (round 190un: a deferred render given up half-way is neither kept nor written)
            return nullptr;
        if (stretched != nullptr && onDisk != juce::File())
            writeStretchedLater (onDisk, stretched);
    }
    if (stretched == nullptr)
        return nullptr;
    const std::scoped_lock l (shared.stretchLock);
    for (auto it = shared.stretched.begin(); it != shared.stretched.end();)
        it = it->first.startsWith (path + "|") && it->second.use_count() == 1 ? shared.stretched.erase (it) : std::next (it);
    shared.stretched[key] = stretched;
    return stretched;
}

juce::File SampleLibrary::cacheFolder()
{
    // (under a test profile, LYNX_PROFILE_DIR: inside it)
    const auto profile = platform::profileOverride();
    auto folder = (profile != juce::File() ? profile.getChildFile ("cache") : juce::File::getSpecialLocation (juce::File::tempDirectory)).getChildFile ("LYNX-cache");
    folder.createDirectory();
    return folder;
}

namespace
{
// One cache file per channel: 32-byte header + contiguous float32. Round 190tg: version 2 (core/CacheCheck.h
// cachecheck::pcm), the header's last 8 bytes an XXH3-64 hash of its first 24 and the samples, checked whenever the file is
// mapped; a file that fails it (or a version-1 file) is decoded again, and logged.
constexpr int cacheHeader = (int) cachecheck::pcm::headerBytes;

struct Mapped
{
    std::unique_ptr<juce::MemoryMappedFile> left, right;
};

// The samples' hash from a plain read of the file, not through a mapping: the mapping's pages stay untouched until they
// play (as before 190tg), and no page fault per 4 KB page (Windows) is paid for the check
cachecheck::Verdict checkPcmContent (const juce::File& file, juce::int64 size)
{
    const loadtrace::Scope timing ("cache_check"); // (round 190tg: the check's own cost)
    juce::FileInputStream in (file);
    cachecheck::Hasher hash;
    std::vector<char> buffer ((std::size_t) 1 << 20);
    auto ok = in.openedOk() && in.read (buffer.data(), cacheHeader) == cacheHeader;
    std::uint64_t stored = 0;
    if (ok)
    {
        hash.add (buffer.data(), cachecheck::pcm::hashOffset);
        std::memcpy (&stored, buffer.data() + cachecheck::pcm::hashOffset, sizeof (stored));
    }
    for (auto left = size - cacheHeader; ok && left > 0;)
    {
        const auto n = in.read (buffer.data(), (int) juce::jmin<juce::int64> ((juce::int64) buffer.size(), left));
        ok = n > 0;
        if (ok)
        {
            hash.add (buffer.data(), (std::size_t) n);
            left -= n;
        }
    }
    return ! ok ? cachecheck::Verdict::truncated : hash.value() == stored ? cachecheck::Verdict::ok : cachecheck::Verdict::mismatch;
}

// The channel's file mapped and checked; nullptr when it is missing (why = ok) or failed its check (why says how).
// `content` false: the file was just written here from the samples its hash was made of (the header and size are still
// checked, the samples are not read again: the write's cost stays the decode's)
std::unique_ptr<juce::MemoryMappedFile> mapChannel (const juce::File& file, double sampleRate, juce::int64 frames, cachecheck::Verdict& why,
                                                    bool content = true)
{
    why = cachecheck::Verdict::ok;
    if (! file.existsAsFile())
        return nullptr;

    auto mapped = std::make_unique<juce::MemoryMappedFile> (file, juce::MemoryMappedFile::readOnly);
    const auto* d = static_cast<const char*> (mapped->getData());

    if (d == nullptr || (juce::int64) mapped->getSize() != file.getSize())
    {
        why = cachecheck::Verdict::truncated; // (an empty file can't be mapped)
        return nullptr;
    }
    // the header and the size first (only the header's page is touched)
    why = cachecheck::pcm::verify (d, mapped->getSize(), sampleRate, frames, false);
    if (why == cachecheck::Verdict::ok && content)
        why = checkPcmContent (file, (juce::int64) mapped->getSize());
    return why == cachecheck::Verdict::ok ? std::move (mapped) : nullptr;
}

// Round 190tg: the decoded copies' checks after the open (SampleLibrary::setInlineCacheChecks)
std::atomic<bool> inlinePcmChecks { false };
std::atomic<int> pendingPcmChecks { 0 };

juce::File badMarker (const juce::File& file)
{
    return file.getSiblingFile (file.getFileName() + ".bad");
}

juce::ThreadPool& pcmChecker()
{
    static auto* pool = new juce::ThreadPool (juce::ThreadPoolOptions{}
                                                  .withThreadName ("LYNX cache check")
                                                  .withNumberOfThreads (1)
                                                  .withDesiredThreadPriority (juce::Thread::Priority::background));
    return *pool;
}

// A copy mapped with only its header and size checked: its samples checked on the checker thread once no project is
// opening (the open's own reads come first). One that fails is logged, marked (<file>.bad) and deleted where the system
// lets it (a mapped file stays on Windows: the marker makes the next load decode again), and the next load() of the
// sample in this session reads the file again.
SampleLibrary::DamagedHandler& damagedHandler()
{
    static SampleLibrary::DamagedHandler h;
    return h;
}
std::mutex& damagedHandlerLock()
{
    static std::mutex m;
    return m;
}

void checkPcmLater (const juce::String& path, std::vector<juce::File> files)
{
    ++pendingPcmChecks;
    {
        const std::scoped_lock l (unsettledLock());
        ++unsettledPaths()[path];
    }
    pcmChecker().addJob ([path, files = std::move (files)] {
        for (int i = 0; i < 300 && loadtrace::active(); ++i) // (at most 30 s)
            juce::Thread::sleep (100);
        juce::File damaged;
        auto why = cachecheck::Verdict::ok;
        for (const auto& f : files)
            if (const auto v = checkPcmContent (f, f.getSize()); v != cachecheck::Verdict::ok)
            {
                badMarker (f).create();
                f.deleteFile(); // (where the system lets it: Windows keeps a file mapped by the copy that plays now)
                if (damaged == juce::File())
                    damaged = f, why = v;
            }
        // the stretched copies made from it meanwhile: written now, or dropped (they came from the damaged samples)
        std::vector<std::function<void()>> writes;
        {
            const std::scoped_lock l (unsettledLock());
            if (--unsettledPaths()[path] <= 0)
                unsettledPaths().erase (path);
            const auto [from, to] = heldWrites().equal_range (path);
            for (auto it = from; it != to; ++it)
                writes.push_back (std::move (it->second));
            heldWrites().erase (from, to);
        }
        if (damaged == juce::File())
            for (auto& w : writes)
                cacheWriter().addJob (std::move (w));
        else
        {
            // rebuilt now, here (decoded again into new files: the marker), then swapped in where it plays: the app's
            // handler reloads it in every channel on the message thread (AudioEngine::reloadSampleEverywhere) and logs
            // what was done; the new copy is held until then, so the reload finds it decoded
            SampleLibrary::forgetShared (path);
            std::shared_ptr<const SampleData> fresh;
            {
                SampleLibrary library;
                fresh = library.load (path);
            }
            SampleLibrary::DamagedHandler handler;
            {
                const std::scoped_lock l (damagedHandlerLock());
                handler = damagedHandler();
            }
            const auto file = damaged.getFullPathName().toStdString();
            if (fresh == nullptr)
                cachecheck::reportDamaged (file, why, "it could not be decoded again (the source file is gone?); the copy loaded now plays until the project is opened again");
            else if (handler == nullptr)
                cachecheck::reportDamaged (file, why, "rebuilt; nothing here can swap it in, it plays from the next load");
            else
                handler (path, file, why, std::move (fresh));
        }
        --pendingPcmChecks;
    });
}

// round 190xe: this thread's load is loadMapped's: loadStreamed leaves the pages on disk
static thread_local bool mappedLoad = false;

// Round 167e: the decoded copies (*.L.pcm / *.R.pcm) had no size limit (2.4 GB in the temp folder of the PC LYNX is
// made on). Like the stretched copies: past the limit the least recently used go (oldest first) down to 3/4 of it, once
// per session in the background. A copy mapped right now is not lost: Windows refuses to delete it, and elsewhere the
// mapping keeps the data until it is unmapped. A copy found again is marked as used (its date), so it goes last.
// (the decoded copies' limit: two thirds of the budget, 2 GB at its default: cacheview::pcmLimitBytes(), round 190zb_b)

void markUsed (const juce::File& file)
{
    const auto now = juce::Time::getCurrentTime();
    if (file.getLastModificationTime() < now - juce::RelativeTime::hours (1)) // (not a write on every load)
        file.setLastModificationTime (now);
}

void prunePcmCacheLater()
{
    static std::once_flag once;
    std::call_once (once, [] { cacheWriter().addJob ([] { SampleLibrary::prunePcmCache (cacheview::pcmLimitBytes()); }); }); // (round 190zb_b)
}

// Round 190zo-C: a decoded copy is written under "<name>.<random>.tmp" beside its place and renamed once complete
juce::File pcmTempFor (const juce::File& target)
{
    return target.getSiblingFile (target.getFileName() + "." + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()) + ".tmp");
}

// Round 190zo-C: the decoded copies written by this session reach the disk in the background, well after the open: one
// batch on a thread of its own (not the cache writer: its stretched copies must not wait) that waits until no project is
// opening, then 30 s more (the system's own writeback has written most of it by then, so the fsync is cheap and does not
// compete with the open's reads or the message thread's own small fsyncs), then syncs every file queued by then.
// Linux / macOS: fsync. Windows keeps a mapped file open without write sharing, so a flush from here can't open it there:
// the system's lazy writer writes it within seconds. Either way the next session checks each copy against its hash.
std::mutex& syncLock()
{
    static std::mutex m;
    return m;
}
std::vector<juce::File>& syncQueue()
{
    static std::vector<juce::File> files;
    return files;
}
juce::ThreadPool& pcmSyncer()
{
    static auto* pool = new juce::ThreadPool (juce::ThreadPoolOptions{}
                                                  .withThreadName ("LYNX cache sync")
                                                  .withNumberOfThreads (1)
                                                  .withDesiredThreadPriority (juce::Thread::Priority::background));
    return *pool;
}

void syncPcmLater (std::vector<juce::File> files)
{
   #if JUCE_WINDOWS
    juce::ignoreUnused (files);
   #else
    bool startJob = false;
    {
        const std::scoped_lock l (syncLock());
        auto& queue = syncQueue();
        startJob = queue.empty();
        queue.insert (queue.end(), files.begin(), files.end());
    }
    if (! startJob)
        return;
    pcmSyncer().addJob ([] {
        for (int i = 0; i < 6000 && loadtrace::active(); ++i) // (the open first, at most 10 minutes)
            juce::Thread::sleep (100);
        juce::Thread::sleep (30000);
        std::vector<juce::File> batch;
        {
            const std::scoped_lock l (syncLock());
            batch.swap (syncQueue());
        }
        for (const auto& f : batch)
            if (const auto fd = ::open (f.getFullPathName().toRawUTF8(), O_RDONLY | O_CLOEXEC); fd >= 0)
            {
                ::fsync (fd);
                ::close (fd);
            }
    });
   #endif
}

// Reads one sample per page so the OS brings the range in from disk now (off the audio thread).
float touch (const float* data, std::size_t from, std::size_t to)
{
    float sum = 0.0f;
    for (auto i = from; i < to; i += 1024)
        sum += data[i];
    return sum;
}
} // namespace

std::shared_ptr<const SampleData> SampleLibrary::loadStreamed (const juce::File& file, juce::AudioFormatReader& reader)
{
    const auto frames = reader.lengthInSamples;
    const auto channels = juce::jmin (2, (int) reader.numChannels);
    const auto key = juce::String::toHexString ((file.getFullPathName() + "|" + juce::String (file.getSize()) + "|"
                                                 + juce::String (file.getLastModificationTime().toMilliseconds())
                                                 // the decoder too: a file read by another one is decoded again
                                                 + (reader.getFormatName() == Mp3AudioFormat::formatName ? juce::String ("|") + mp3::decoderId : juce::String())
                                                 // round 190yw: the gapless decode of an MP3 is another file than FL's timing
                                                 + (reader.metadataValues["Mp3Timing"] == "gapless" ? juce::String ("|gapless") : juce::String()))
                                                    .hashCode64());
    auto leftFile = cacheFolder().getChildFile (key + ".L.pcm");
    auto rightFile = cacheFolder().getChildFile (key + ".R.pcm");
    // round 190tg: a copy the background check found damaged (checkPcmLater) goes now; where it can't (still mapped by
    // another holder, on Windows) the sample is decoded to other files beside it
    for (int other = 1; other < 4 && (badMarker (leftFile).exists() || badMarker (rightFile).exists()); ++other)
    {
        if ((! leftFile.exists() || leftFile.deleteFile()) && (! rightFile.exists() || rightFile.deleteFile()))
        {
            badMarker (leftFile).deleteFile();
            badMarker (rightFile).deleteFile();
            break;
        }
        leftFile = cacheFolder().getChildFile (key + "-" + juce::String (other) + ".L.pcm");
        rightFile = cacheFolder().getChildFile (key + "-" + juce::String (other) + ".R.pcm");
    }
    // round 190px (perf 7): a stereo file whose two channels decode to the same samples keeps one channel on disk and in
    // memory; this marker says so (Thief's four long stems: 67 MB of the 211 MB its streamed samples map)
    const auto sameFile = rightFile.getSiblingFile (rightFile.getFileName().replace (".R.pcm", ".R.same"));
    bool rightIsLeft = channels > 1 && sameFile.existsAsFile() && leftFile.existsAsFile();

    prunePcmCacheLater();
    if (leftFile.existsAsFile())
    {
        markUsed (leftFile);
        if (channels > 1 && ! rightIsLeft)
            markUsed (rightFile);
    }
    auto mapped = std::make_shared<Mapped>();
    auto whyLeft = cachecheck::Verdict::ok, whyRight = cachecheck::Verdict::ok;
    const auto checkNow = inlinePcmChecks.load(); // (else after the open, checkPcmLater)
    mapped->left = mapChannel (leftFile, reader.sampleRate, frames, whyLeft, checkNow);
    mapped->right = channels > 1 && ! rightIsLeft ? mapChannel (rightFile, reader.sampleRate, frames, whyRight, checkNow) : nullptr;
    const auto foundOnDisk = mapped->left != nullptr && (channels < 2 || rightIsLeft || mapped->right != nullptr);
    // round 190tg: a file that failed its check goes, and is decoded again below
    if (whyLeft != cachecheck::Verdict::ok)
        dropDamaged (leftFile, whyLeft);
    if (whyRight != cachecheck::Verdict::ok)
        dropDamaged (rightFile, whyRight);

    // a cache written before round 190px holds both channels: compared once (a read of what is mapped, cheaper than
    // decoding again), and the answer kept beside it (.R.same: the right file goes; .R.diff: both stay)
    const auto diffFile = rightFile.getSiblingFile (rightFile.getFileName().replace (".R.pcm", ".R.diff"));
    if (mapped->left != nullptr && mapped->right != nullptr && ! diffFile.existsAsFile())
    {
        const auto* a = static_cast<const char*> (mapped->left->getData()) + cacheHeader;
        const auto* b = static_cast<const char*> (mapped->right->getData()) + cacheHeader;
        if (std::memcmp (a, b, (std::size_t) frames * sizeof (float)) == 0)
        {
            mapped->right = nullptr; // (unmapped before it is deleted: Windows keeps a mapped file)
            if (sameFile.create().wasOk() && rightFile.deleteFile())
                rightIsLeft = true;
            else
            {
                sameFile.deleteFile();
                auto why = cachecheck::Verdict::ok;
                mapped->right = mapChannel (rightFile, reader.sampleRate, frames, why);
            }
        }
        else
            diffFile.create();
    }

    if (mapped->left == nullptr || (channels > 1 && ! rightIsLeft && mapped->right == nullptr))
    {
        // decode once, in chunks, straight into the cache files
        // (round 192b, measure only: each step's time; a step over 20 ms is counted apart, with its longest)
        const auto step = [] (const char* name, auto&& f) {
            struct T
            {
                const char* n;
                double from = juce::Time::getMillisecondCounterHiRes();
                ~T()
                {
                    const auto ms = juce::Time::getMillisecondCounterHiRes() - from;
                    loadtrace::add (std::string ("t_") + n, ms);
                    if (ms > 20.0)
                        loadtrace::add (std::string ("slow_") + n + "_" + std::to_string ((int) (ms / 100.0)) + "00", ms);
                }
            } t { name };
            return f();
        };
        mapped->left = nullptr;
        mapped->right = nullptr;
        step ("delete", [&] { leftFile.deleteFile(); rightFile.deleteFile(); sameFile.deleteFile(); return diffFile.deleteFile(); });
        rightIsLeft = false;
        bool same = channels > 1, writeFailed = false;
        // round 190zo-C (audit 190zl finding 4): written under temporary names and renamed once complete, so a write cut
        // short (a crash, a full disk) never leaves a file under the cache's name, and no other process maps a half-written
        // one. No fsync here: it ran on the open's threads, the message thread among them (a cold stream.lynx, 24 x 60 s
        // takes, froze the window > 60 s on a busy disk); the samples are in the system's file cache once written, which is
        // what the mapping reads. The files are synced in the background after the open (syncPcmLater), and every later
        // session checks them against their hash anyway (round 190tg).
        const auto tempLeft = pcmTempFor (leftFile), tempRight = pcmTempFor (rightFile);
        {
            std::unique_ptr<juce::FileOutputStream> outLp, outR;
            step ("create", [&] { outLp = std::make_unique<juce::FileOutputStream> (tempLeft); return 0; });
            auto& outL = *outLp;

            if (channels > 1)
                step ("create", [&] { outR = std::make_unique<juce::FileOutputStream> (tempRight); return 0; });

            // round 190tg: the header's first 24 bytes now, its hash (of them and of the samples, as they are decoded) at the end
            char header[cacheHeader];
            cachecheck::pcm::makeHeaderStart (header, reader.sampleRate, frames);
            cachecheck::Hasher hashL, hashR;
            hashL.add (header, cachecheck::pcm::hashOffset);
            hashR.add (header, cachecheck::pcm::hashOffset);
            // (a file that can't be made: the streams close and the temporary files go below, as for a failed write)
            writeFailed = outL.failedToOpen() || (outR != nullptr && outR->failedToOpen()) || ! outL.write (header, cacheHeader)
                          || (outR != nullptr && ! outR->write (header, cacheHeader));

            constexpr int block = 1 << 16;
            juce::AudioBuffer<float> buffer (channels, writeFailed ? 0 : block);

            double sealMs = 0.0; // (round 190tg: the hash's own share of the write, load.log's cache_seal)
            for (juce::int64 done = 0; ! writeFailed && done < frames; done += block)
            {
                const auto n = (int) juce::jmin<juce::int64> (block, frames - done);
                step ("read", [&] { return reader.read (&buffer, 0, n, done, true, channels > 1); });
                // round 190wx (L-1): a failed write (a full disk) stops the decode; it went on to the claimed length
                if (! step ("write", [&] { return outL.write (buffer.getReadPointer (0), (size_t) n * sizeof (float)); })
                    || (outR != nullptr && ! step ("write", [&] { return outR->write (buffer.getReadPointer (1), (size_t) n * sizeof (float)); })))
                {
                    writeFailed = true;
                    break;
                }
                auto t = juce::Time::getMillisecondCounterHiRes();
                hashL.add (buffer.getReadPointer (0), (size_t) n * sizeof (float));
                sealMs += juce::Time::getMillisecondCounterHiRes() - t;

                if (outR != nullptr)
                {
                    t = juce::Time::getMillisecondCounterHiRes();
                    hashR.add (buffer.getReadPointer (1), (size_t) n * sizeof (float));
                    sealMs += juce::Time::getMillisecondCounterHiRes() - t;
                    same = same && std::memcmp (buffer.getReadPointer (0), buffer.getReadPointer (1), (size_t) n * sizeof (float)) == 0;
                }
            }

            // the hash into the header; the move back to the start hands the stream's buffer to the system (a failed
            // write shows in its status), without flush()'s fsync (round 190zo-C)
            const auto sealed = [] (juce::FileOutputStream& out, std::uint64_t hash) {
                return out.setPosition ((juce::int64) cachecheck::pcm::hashOffset) && out.write (&hash, sizeof (hash)) && out.setPosition (0)
                       && out.getStatus().wasOk();
            };
            loadtrace::add ("cache_seal", sealMs);
            if (! writeFailed)
                writeFailed = step ("seal", [&] { return ! sealed (outL, hashL.value()) || (outR != nullptr && ! sealed (*outR, hashR.value())); });
            step ("close", [&] { outLp.reset(); outR.reset(); return 0; });
        }
        if (writeFailed) // (the streams are closed: the partial files go, the sample is not loaded)
        {
            tempLeft.deleteFile();
            tempRight.deleteFile();
            return nullptr;
        }
        // complete: under the cache's names now. The right file is written as it decodes (whether the channels match is
        // only known at the end) and dropped then; the marker is made once the left file is in place, so a crash between
        // the steps leaves a copy the next load decodes again, never a wrong one.
        const auto placed = [&step] (const juce::File& temp, const juce::File& target) {
            if (step ("rename", [&] { return temp.moveFileTo (target); }))
                return true;
            temp.deleteFile(); // (another LYNX placed its copy meanwhile and maps it (Windows): that one is used below)
            return false;
        };
        auto own = placed (tempLeft, leftFile);
        if (! own)
        {
            // another LYNX's copy of the same file: what it says about its right channel holds
            tempRight.deleteFile();
            rightIsLeft = channels > 1 && sameFile.existsAsFile();
        }
        else if (channels > 1)
        {
            if (same && step ("mark", [&] { return sameFile.create().wasOk(); }))
            {
                step ("delete", [&] { return tempRight.deleteFile(); });
                rightIsLeft = true;
            }
            else
            {
                sameFile.deleteFile();
                diffFile.create();
                own = placed (tempRight, rightFile);
            }
        }
        if (! leftFile.existsAsFile())
            return nullptr;

        // (`content` false only for what this process wrote: a copy another one placed meanwhile is checked in full)
        mapped->left = mapChannel (leftFile, reader.sampleRate, frames, whyLeft, ! own);
        mapped->right = channels > 1 && ! rightIsLeft ? mapChannel (rightFile, reader.sampleRate, frames, whyRight, ! own) : nullptr;

        if (mapped->left == nullptr || (channels > 1 && ! rightIsLeft && mapped->right == nullptr))
            return nullptr;
        if (own)
        {
            std::vector<juce::File> written { leftFile };
            if (mapped->right != nullptr)
                written.push_back (rightFile);
            syncPcmLater (std::move (written));
        }
    }

    if (foundOnDisk && ! checkNow && mapped->left != nullptr)
    {
        std::vector<juce::File> later { leftFile };
        if (mapped->right != nullptr)
            later.push_back (rightFile);
        checkPcmLater (file.getFullPathName(), std::move (later));
    }

    auto data = std::make_shared<SampleData>();
    data->sampleRate = reader.sampleRate;
    data->bitsPerSample = (int) reader.bitsPerSample;
    data->floatData = reader.usesFloatingPointData;
    data->mappedFrames = (std::size_t) frames;
    data->mappedLeft = reinterpret_cast<const float*> (static_cast<const char*> (mapped->left->getData()) + cacheHeader);
    data->mappedRight = mapped->right != nullptr
                            ? reinterpret_cast<const float*> (static_cast<const char*> (mapped->right->getData()) + cacheHeader)
                            : (rightIsLeft ? data->mappedLeft : nullptr); // (stereo, the same samples: isStereo() stays true)
    data->mapping = mapped;

    // the first seconds already in memory: the clip start doesn't wait for the disk (round 190xe: not for loadMapped's
    // thousands of short samples read after an open, whose whole files would be brought in: they come in when played)
    const auto head = mappedLoad ? (std::size_t) 0 : juce::jmin ((std::size_t) frames, (std::size_t) (reader.sampleRate * 3.0));
    volatile float sink = touch (data->leftData(), 0, head) + touch (data->rightData(), 0, head);
    juce::ignoreUnused (sink);
    return data;
}

void SampleLibrary::setDamagedHandler (DamagedHandler handler)
{
    const std::scoped_lock l (damagedHandlerLock());
    damagedHandler() = std::move (handler);
}

void SampleLibrary::setInlineCacheChecks (bool checkInline) noexcept
{
    inlinePcmChecks.store (checkInline);
}

bool SampleLibrary::waitForCacheChecks (int timeoutMs)
{
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (0, timeoutMs);
    while (pendingPcmChecks.load() > 0 && juce::Time::getMillisecondCounter() < until)
        juce::Thread::sleep (20);
    return pendingPcmChecks.load() == 0;
}

juce::int64 SampleLibrary::prunePcmCache (juce::int64 limitBytes)
{
    // round 190zo-C: writes cut short by quitting or a crash (an hour old: not one another LYNX is writing now)
    for (const auto& t : cacheFolder().findChildFiles (juce::File::findFiles, false, "*.pcm.*.tmp"))
        if (t.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::hours (1))
            t.deleteFile();
    const auto files = cacheFolder().findChildFiles (juce::File::findFiles, false, "*.pcm");
    std::vector<cachebudget::Entry> entries;
    juce::int64 total = 0;
    for (const auto& f : files)
    {
        entries.push_back ({ f.getSize(), f.getLastModificationTime().toMilliseconds() });
        total += entries.back().bytes;
    }
    for (const auto i : cachebudget::toPrune (entries, limitBytes))
        if (files[(int) i].deleteFile()) // (mapped now, on Windows: kept)
            total -= entries[i].bytes;
    return total;
}

void prefetchSample (const SampleData& data, double fromSeconds, double toSeconds)
{
    if (! data.isMapped())
        return;

    const auto from = (std::size_t) juce::jlimit (0.0, (double) data.frames(), fromSeconds * data.sampleRate);
    const auto to = (std::size_t) juce::jlimit (0.0, (double) data.frames(), toSeconds * data.sampleRate);
    volatile float sink = touch (data.leftData(), from, to) + (data.isStereo() ? touch (data.rightData(), from, to) : 0.0f);
    juce::ignoreUnused (sink);
}

void SampleLibrary::forget (const juce::String& path)
{
    forgetShared (path);
}

void SampleLibrary::forgetShared (const juce::String& path)
{
    auto& shared = sharedCache();
    {
        const std::scoped_lock l (shared.lock);
        shared.entries.erase (path);
        shared.entries.erase (path + gaplessMp3SuffixJuce()); // (round 190yw: its gapless decode too)
    }
    const std::scoped_lock l (shared.stretchLock);
    for (auto it = shared.stretched.begin(); it != shared.stretched.end();)
        it = it->first.startsWith (path + "|") ? shared.stretched.erase (it) : std::next (it);
}

std::shared_ptr<const SampleData> SampleLibrary::load (const juce::String& path)
{
    return loadVia (path, false);
}

std::shared_ptr<const SampleData> SampleLibrary::loadMapped (const juce::String& path)
{
    mappedLoad = true;
    const juce::ScopeGuard done { [] { mappedLoad = false; } };
    return loadVia (path, true);
}

std::shared_ptr<const SampleData> SampleLibrary::loadVia (const juce::String& path, bool mapped)
{
    auto& shared = sharedCache();
    {
        std::unique_lock l (shared.lock);
        for (;;)
        {
            if (const auto it = shared.entries.find (path); it != shared.entries.end())
                if (auto cached = it->second.lock())
                {
                    // round 190zo-C: a copy the RAM budget mapped, asked for by a project in which not only audio clips
                    // play it, is read into RAM again (its holders keep the mapped one)
                    if (! (cached->isMapped() && ! mapped && shared.budgetMapped.count (path) > 0 && shared.mappable.count (path) == 0))
                        return cached;
                }
            if (shared.loading.count (path) == 0)
                break;
            shared.done.wait (l);
        }
        shared.loading.insert (path);
    }
    // round 190wx: a file that asks for more memory than there is (or that a decoder throws on) is unreadable, never
    // the end of LYNX: std::bad_alloc from a decoder went uncaught (L-6, L-9)
    std::shared_ptr<const SampleData> data;
    budgetMappedNow = false;
    if (juce::MessageManager::existsAndIsCurrentThread())
        ++messageThreadDecodesForTest;
    try
    {
        data = decode (path, mapped);
    }
    catch (const std::exception&)
    {
        data = nullptr;
    }
    const auto byBudget = std::exchange (budgetMappedNow, false) && data != nullptr;
    // round 190ks: a sample decoded into RAM whose audio another file already holds shares that one's (mapped ones are
    // the OS's page cache already). The print is made outside the lock.
    const auto print = data != nullptr && ! data->isMapped() && data->frames() > 0 && contentshare::enabled() ? contentPrint (*data) : 0;
    {
        const std::scoped_lock l (shared.lock);
        shared.loading.erase (path);
        if (data != nullptr && print != 0)
            data = shareContent (shared, std::move (data), print);
        if (data != nullptr)
        {
            shared.entries[path] = data;
            if (byBudget)
                shared.budgetMapped.insert (path);
            else
                shared.budgetMapped.erase (path);
        }
    }
    shared.done.notify_all();
    return data;
}

namespace
{
// A WAV's cue points / regions and ACID beats (core/AudioEdit decodeWavExtras): its chunks read without the audio.
// Round 190xp (audit 0.1.35 G-fileMarkers): known by its content, not its name (a WAV named .aif or without an
// extension kept no markers), RF64 / BW64 too (their data chunk's real size is in ds64), and the markers of AIFF / AIFC
// (MARK, INST loops) and FLAC (CUESHEET) files.
void readWavExtras (const juce::File& file, SampleData& data)
{
    juce::FileInputStream in (file);
    if (! in.openedOk())
        return;
    std::vector<std::uint8_t> head (12);
    if (in.read (head.data(), 12) != 12)
        return;
    const auto total = in.getTotalLength();
    const auto frames = (std::int64_t) data.frames();
    const auto is = [&head] (const char* tag, int at = 0) { return std::memcmp (head.data() + at, tag, 4) == 0; };
    auto useCues = [&data] (const audioedit::WavExtras& x) {
        data.markerStarts = x.markerStarts;
        data.fileMarkers.clear();
        for (const auto& c : x.cues)
            data.fileMarkers.push_back ({ c.start, c.end, c.name });
    };
    if (is ("fLaC"))
    {
        // the metadata blocks (the cue sheet is small; a picture block is skipped, not read)
        std::vector<std::uint8_t> blocks (head.begin(), head.begin() + 4);
        in.setPosition (4);
        for (int guard = 0; guard < 128 && in.getPosition() + 4 <= total; ++guard)
        {
            std::uint8_t h[4];
            if (in.read (h, 4) != 4)
                break;
            const auto len = ((std::int64_t) h[1] << 16) | ((std::int64_t) h[2] << 8) | h[3];
            const auto next = in.getPosition() + len;
            if ((h[0] & 0x7f) == 5 && len <= (1 << 20) && next <= total)
            {
                const auto at = blocks.size();
                blocks.insert (blocks.end(), h, h + 4);
                blocks[at] |= 0x80; // (the last block read here)
                blocks.resize (at + 4 + (std::size_t) len);
                if (in.read (blocks.data() + at + 4, (int) len) != (int) len)
                    return;
                break;
            }
            if ((h[0] & 0x80) != 0 || next > total || ! in.setPosition (next))
                break;
        }
        if (blocks.size() > 4)
            useCues (audioedit::decodeFlacCues (blocks.data(), blocks.size(), frames));
        return;
    }
    const auto aiff = is ("FORM") && (is ("AIFF", 8) || is ("AIFC", 8));
    const auto wav = (is ("RIFF") || is ("RF64") || is ("BW64")) && is ("WAVE", 8);
    if (! aiff && ! wav)
        return;
    std::vector<std::uint8_t> riff (head);
    if (wav)
        std::memcpy (riff.data(), "RIFF", 4); // (decodeWavExtras reads the chunks the same way)
    std::int64_t ds64Data = -1; // RF64's real data chunk size
    for (int guard = 0; guard < 256 && in.getPosition() + 8 <= total; ++guard)
    {
        std::uint8_t h[8];
        if (in.read (h, 8) != 8)
            break;
        auto len = aiff ? (std::int64_t) (((std::uint32_t) h[4] << 24) | ((std::uint32_t) h[5] << 16) | ((std::uint32_t) h[6] << 8) | (std::uint32_t) h[7])
                        : (std::int64_t) ((std::uint32_t) h[4] | ((std::uint32_t) h[5] << 8) | ((std::uint32_t) h[6] << 16) | ((std::uint32_t) h[7] << 24));
        if (wav && std::memcmp (h, "ds64", 4) == 0 && len >= 16 && len <= 4096)
        {
            std::uint8_t d[16];
            if (in.read (d, 16) != 16)
                break;
            std::uint64_t size = 0;
            for (int b = 7; b >= 0; --b)
                size = (size << 8) | d[8 + b];
            ds64Data = (std::int64_t) std::min<std::uint64_t> (size, (std::uint64_t) total);
            in.setPosition (in.getPosition() - 16);
        }
        if (wav && std::memcmp (h, "data", 4) == 0 && len == 0xffffffffLL && ds64Data >= 0)
            len = ds64Data;
        const auto next = in.getPosition() + len + (len & 1);
        const auto wanted = aiff ? (std::memcmp (h, "MARK", 4) == 0 || std::memcmp (h, "INST", 4) == 0)
                                 : (std::memcmp (h, "cue ", 4) == 0 || std::memcmp (h, "LIST", 4) == 0 || std::memcmp (h, "acid", 4) == 0
                                    || std::memcmp (h, "strc", 4) == 0);
        if (wanted && len <= (1 << 20) && in.getPosition() + len <= total)
        {
            const auto at = riff.size();
            riff.insert (riff.end(), h, h + 8);
            riff.resize (at + 8 + (std::size_t) len + (std::size_t) (len & 1), 0);
            if (in.read (riff.data() + at + 8, (int) len) != (int) len)
                break;
        }
        if (next > total || ! in.setPosition (next))
            break;
    }
    if (riff.size() <= 12)
        return;
    if (aiff)
    {
        useCues (audioedit::decodeAiffMarkers (riff.data(), riff.size(), frames));
        return;
    }
    const auto x = audioedit::decodeWavExtras (riff.data(), riff.size(), frames);
    useCues (x);
    data.sliceMarkers = x.sliceMarkers;
    // (FL's General › "Read sample tempo information", round 190bx: off = the tempo stored in the file is ignored)
    data.acidBeats = flsettings::sampleTempoBeats (x.acidBeats);
}
} // namespace

std::shared_ptr<const SampleData> SampleLibrary::findLoaded (const juce::String& path)
{
    auto& shared = sharedCache();
    const std::scoped_lock l (shared.lock);
    if (const auto it = shared.entries.find (path); it != shared.entries.end())
        return it->second.lock();
    return nullptr;
}

namespace
{
std::int64_t heldBytes (const SampleData& d)
{
    return (std::int64_t) (d.left.capacity() + d.right.capacity()) * (std::int64_t) sizeof (float);
}
std::int64_t mappedBytesOf (const SampleData& d)
{
    return d.isMapped() ? (std::int64_t) d.mappedFrames * (d.mappedRight != nullptr && d.mappedRight != d.mappedLeft ? 2 : 1) * (std::int64_t) sizeof (float) : 0;
}
} // namespace

std::int64_t SampleLibrary::lockedStretchedBytes()
{
    std::vector<std::shared_ptr<const LockedCopy>> live;
    {
        const std::scoped_lock l (lockedCopiesLock());
        for (const auto& w : lockedCopies())
            if (auto c = w.lock())
                live.push_back (std::move (c));
    }
    std::int64_t locked = 0;
    for (const auto& c : live)
    {
        const auto n = lockedpages::lockedBytes (c->at, c->bytes);
        if (n < 0)
            return -1;
        locked += n;
    }
    return locked;
}

SampleLibrary::MemoryUse SampleLibrary::memoryUse()
{
    MemoryUse use;
    auto& shared = sharedCache();
    {
        const std::scoped_lock l (shared.lock);
        std::set<const SampleData*> counted; // (round 190ks: two files sharing one copy count once)
        for (const auto& [path, weak] : shared.entries)
            if (const auto data = weak.lock(); data != nullptr && counted.insert (data.get()).second)
            {
                if (data->isMapped())
                {
                    ++use.mappedSamples, use.mappedBytes += mappedBytesOf (*data);
                    if (shared.budgetMapped.count (path) > 0) // (round 190zo-C)
                        ++use.budgetMapped, use.budgetMappedBytes += mappedBytesOf (*data);
                }
                else
                    ++use.samples, use.sampleBytes += heldBytes (*data);
            }
    }
    const std::scoped_lock l (shared.stretchLock);
    for (const auto& [key, data] : shared.stretched)
        if (data != nullptr)
        {
            ++use.stretched, use.stretchedBytes += heldBytes (*data) + mappedBytesOf (*data);
            if (data->isMapped())
                ++use.stretchedMapped, use.stretchedMappedBytes += mappedBytesOf (*data);
        }
    return use;
}

std::int64_t SampleLibrary::residentMappedBytes()
{
    std::vector<std::shared_ptr<const SampleData>> live;
    {
        auto& shared = sharedCache();
        {
            const std::scoped_lock l (shared.lock);
            std::set<const SampleData*> counted;
            for (const auto& [path, weak] : shared.entries)
                if (auto data = weak.lock(); data != nullptr && data->isMapped() && counted.insert (data.get()).second)
                    live.push_back (std::move (data));
        }
        const std::scoped_lock l (shared.stretchLock);
        for (const auto& [key, data] : shared.stretched)
            if (data != nullptr && data->isMapped())
                live.push_back (data);
    }
    std::int64_t resident = 0;
    for (const auto& d : live)
    {
        const auto bytes = d->mappedFrames * sizeof (float);
        const auto left = lockedpages::lockedBytes (d->mappedLeft, bytes, false);
        const auto right = d->mappedRight != nullptr && d->mappedRight != d->mappedLeft ? lockedpages::lockedBytes (d->mappedRight, bytes, false) : 0;
        if (left < 0 || right < 0)
            return -1;
        resident += left + right;
    }
    return resident;
}

void SampleLibrary::setRamBudget (std::int64_t bytes) noexcept
{
    ramBudgetBytes.store (std::max<std::int64_t> (0, bytes));
}

std::int64_t SampleLibrary::ramBudget() noexcept
{
    return ramBudgetBytes.load();
}

void SampleLibrary::setMappablePaths (std::set<juce::String> paths)
{
    auto& shared = sharedCache();
    const std::scoped_lock l (shared.lock);
    shared.mappable = std::move (paths);
}

namespace
{
// Round 190zo-C: whether a sample of `bytes` decoded into RAM would take the decoded samples past the RAM budget, for a
// path that only audio clips play (the budget's only candidates)
bool overRamBudget (const juce::String& path, std::int64_t bytes)
{
    const auto budget = ramBudgetBytes.load();
    if (budget <= 0)
        return false;
    {
        auto& shared = sharedCache();
        const std::scoped_lock l (shared.lock);
        if (shared.mappable.count (path) == 0)
            return false;
    }
    return SampleLibrary::memoryUse().sampleBytes + bytes > budget;
}
} // namespace

std::shared_ptr<const SampleData> SampleLibrary::decode (const juce::String& key, bool mapped)
{
    // round 190yw: a name from samplePlayKey ("<file>|mp3-gapless") is the file's gapless MP3 decode
    const auto gaplessMp3 = key.endsWith (gaplessMp3SuffixJuce());
    const auto path = gaplessMp3 ? key.dropLastCharacters ((int) gaplessMp3SuffixJuce().length()) : key;
    auto file = platform::localFile (path); // FL's Windows spelling on macOS/Linux (platform/Paths.h)

    if (! file.existsAsFile())
        return nullptr;

    // a video's sound track (round als190ka): read from its decoded WAV, which also keys the disk cache (a cache keyed on
    // the video would outlive a better decode of the same file)
    if (videotrack::isVideoPath (file.getFullPathName().toStdString()) && ! isAudioOnlyMatroska (file)) // (round 190xc: audio-only WebM is a sample)
    {
        const auto decoder = videoSoundDecoder.load();
        const auto wav = decoder != nullptr ? decoder (file) : juce::File();
        if (! wav.existsAsFile())
            return nullptr;
        file = wav;
    }

    // FL's .speech files: spoken by LYNX's speech synthesizer, one slice (marker) per word (round 168b; FL's sample
    // loader speaks them too and hands the words over as a Zero-X grid)
    if (file.hasFileExtension ("speech"))
    {
        speech::Settings settings;
        if (! speech::parse (file.loadFileAsString().toStdString(), settings))
            return nullptr;
        auto spoken = speech::render (settings, 44100.0);
        if (spoken.samples.empty())
            return nullptr;
        auto data = std::make_shared<SampleData>();
        data->sampleRate = spoken.sampleRate;
        data->left = std::move (spoken.samples);
        data->markerStarts = std::move (spoken.wordStarts);
        return data;
    }

    auto reader = createReader (file, gaplessMp3);

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0)
        return nullptr;

    // the file's own loop (WAV smpl, first loop; JUCE gives the end frame inclusive), its markers and ACID beats
    const auto addFileMetadata = [&reader, &file] (SampleData& data, std::int64_t frames) {
        const auto& meta = reader->metadataValues;
        if (meta.getValue ("NumSampleLoops", "0").getIntValue() > 0)
        {
            const auto start = meta.getValue ("Loop0Start", "-1").getLargeIntValue();
            const auto end = meta.getValue ("Loop0End", "-1").getLargeIntValue() + 1;
            if (start >= 0 && end > start && end <= frames)
                data.loopStart = start, data.loopEnd = end;
        }
        readWavExtras (file, data);
    };

    if (mapped || (double) reader->lengthInSamples > reader->sampleRate * streamAboveSeconds)
        if (auto streamed = loadStreamed (file, *reader))
            return streamed;
    // In memory: 10-minute safety limit (long ones go through the disk cache).
    // (round 190wx: in frames, not seconds at the file's own rate, so no header can scale it: 10 minutes at 192 kHz)
    const auto frames = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 600.0), (juce::int64) saferead::maxInMemoryFrames);
    const auto channels = juce::jmin (2, (int) reader->numChannels);

    // round 190zo-C: past the RAM budget, a sample only audio clips play goes to the disk cache like a long one; the
    // metadata a RAM decode reads is added, so it plays exactly as it would from RAM
    if (frames == reader->lengthInSamples && overRamBudget (key, (std::int64_t) frames * channels * (std::int64_t) sizeof (float)))
        if (auto streamed = loadStreamed (file, *reader))
        {
            auto data = std::make_shared<SampleData> (*streamed);
            addFileMetadata (*data, frames);
            budgetMappedNow = true;
            return data;
        }

    auto data = std::make_shared<SampleData>();
    data->sampleRate = reader->sampleRate;
    data->bitsPerSample = (int) reader->bitsPerSample;
    data->floatData = reader->usesFloatingPointData;
    // round 190px (perf 7): FL's Ogg samples are decoded whole already; their channels move into the sample (the same
    // floats AudioFormatReader::read copies, without the two copies of every sample that made the open's peak)
    juce::AudioBuffer<float> buffer;
    if (auto* ogg = dynamic_cast<DecodedReader*> (reader.get());
        ogg != nullptr && (int) ogg->decodedData().data.size() >= channels && (juce::int64) ogg->decodedData().data[0].size() >= frames)
    {
        auto& d = ogg->decodedData().data;
        data->left = std::move (d[0]);
        data->left.resize ((std::size_t) frames);
        if (channels > 1)
        {
            data->right = std::move (d[1]);
            data->right.resize ((std::size_t) frames, 0.0f); // (as the reader's zeros past a shorter channel)
        }
        for (auto* v : { &data->left, &data->right }) // (cut at the 10-minute limit: no large spare room kept)
            if (v->capacity() - v->size() > 16384)
                v->shrink_to_fit();
    }
    else
    {
        buffer.setSize (channels, frames);
        reader->read (&buffer, 0, frames, 0, true, channels > 1);
        data->left.assign (buffer.getReadPointer (0), buffer.getReadPointer (0) + frames);
        if (channels > 1)
            data->right.assign (buffer.getReadPointer (1), buffer.getReadPointer (1) + frames);
    }
    addFileMetadata (*data, frames);
    return data;
}

// Round 190kx: what the loop analysis reads (see the header)
bool SampleLibrary::readForAnalysis (const juce::File& file, double seconds, SampleData& out, double& totalSeconds)
{
    out = SampleData {};
    totalSeconds = 0.0;
    const auto reader = createReader (file);
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->numChannels == 0 || reader->lengthInSamples <= 0)
        return false;
    totalSeconds = (double) reader->lengthInSamples / reader->sampleRate;
    out.sampleRate = reader->sampleRate;
    const auto frames = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (seconds * reader->sampleRate), (juce::int64) 1 << 26);
    const auto channels = (int) juce::jmin (reader->numChannels, 8u);
    juce::AudioBuffer<float> buffer (channels, frames);
    if (! reader->read (&buffer, 0, frames, 0, true, true))
        return false;
    out.left.assign ((std::size_t) frames, 0.0f);
    for (int c = 0; c < channels; ++c)
    {
        const auto* data = buffer.getReadPointer (c);
        for (int i = 0; i < frames; ++i)
            out.left[(std::size_t) i] += data[i] / (float) channels;
    }
    readWavExtras (file, out);
    return true;
}

std::string undecodableReason (const juce::File& file)
{
    const auto size = file.getSize();
    if (size <= 0)
        return "the file is empty";
    unsigned char head[12] {};
    {
        juce::FileInputStream in (file);
        if (! in.openedOk())
            return "the file could not be opened (in use or no permission)";
        in.read (head, (int) sizeof (head));
    }
    const auto is = [&head] (int at, const char* tag) { return std::memcmp (head + at, tag, std::strlen (tag)) == 0; };
    const char* container = nullptr;
    if (is (0, "RIFF") || is (0, "RF64") || is (0, "BW64"))
        container = "WAV";
    else if (is (0, "FORM"))
        container = "AIFF";
    else if (is (0, "fLaC"))
        container = "FLAC";
    else if (is (0, "OggS"))
        container = "Ogg";
    else if (is (0, "ID3") || (head[0] == 0xff && (head[1] & 0xe0) == 0xe0))
        container = "MP3";
    else if (is (0, "caff"))
        container = "CAF";
    else if (is (4, "ftyp"))
        container = "MP4 / M4A";
    if (container == nullptr)
        return "not an audio format LYNX reads";
    {
        // a well-formed file without a single frame (an empty "data" chunk): silence, as in FL, not a decoding failure
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        if (const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr && reader->lengthInSamples == 0)
            return {};
    }
    return std::string ("a ") + container + " file whose encoding LYNX does not decode, or a damaged one";
}
} // namespace lynx
