#include "engine/AudioConvert.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <set>
#include <utility>

#include <juce_audio_formats/juce_audio_formats.h>

#include "core/AudioTags.h"
#include "core/ConvertNames.h"
#include "core/Dither.h"
#include "core/Loudness.h"
#include "core/Md5.h"
#include "core/Mp3Encoder.h"
#include "core/OggVorbis.h"
#include "core/OpusDecode.h"
#include "core/SoundStreams.h"
#include "core/StreamResampler.h"
#include "core/VideoTrack.h"
#include "engine/AacEncoder.h"
#include "engine/PowerHints.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "engine/SampleLibrary.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <cerrno>
 #include <cstdio>
 #include <fcntl.h>
 #include <unistd.h>
 #if JUCE_LINUX
  #include <sys/resource.h>
  #include <sys/syscall.h>
 #elif JUCE_MAC
  #include <pthread.h>
 #endif
#endif

namespace lynx::convert
{
using soundstream::Channels;
using soundstream::Stream;

namespace
{
constexpr int blockFrames = 8192;

// --- reading --------------------------------------------------------------------------------------------------------
// A JUCE reader (WAV, AIFF, FLAC, and what the sample library decodes for it) as a stream
class ReaderStream final : public Stream
{
public:
    explicit ReaderStream (std::unique_ptr<juce::AudioFormatReader> r) : reader (std::move (r))
    {
        sampleRate = (int) std::lround (reader->sampleRate);
        channels = (int) reader->numChannels;
        floating = reader->usesFloatingPointData;
        floatBits = reader->bitsPerSample > 32 ? 64 : 32;
        const auto name = reader->getFormatName();
        const auto whole = name.startsWithIgnoreCase ("WAV") || name.startsWithIgnoreCase ("AIFF") || name.startsWithIgnoreCase ("FLAC") || name.startsWithIgnoreCase ("NCW");
        ogg = name.startsWithIgnoreCase ("Ogg");
        bits = whole && ! floating ? (int) reader->bitsPerSample : 0;
        if (! whole)
            floating = false; // (decoded from a compressed format, handed over as floats)
        frames = reader->lengthInSamples;
        block.resize ((std::size_t) channels);
        for (auto& b : block)
            b.resize ((std::size_t) blockFrames);
    }
    // A FLAC file's own checksum of its sound (all zeros: the encoder wrote none): compared at the end
    void expect (const std::array<std::uint8_t, 16>& sum)
    {
        if (sum != std::array<std::uint8_t, 16> {} && ! floating && bits >= 8 && bits <= 32)
        {
            wanted = sum;
            check = std::make_unique<Md5>();
        }
    }
    bool read (Channels& out) override
    {
        const auto n = (int) std::min<juce::int64> (blockFrames, frames - done);
        if (n <= 0)
        {
            if (check != nullptr)
                damaged = damaged || check->finish() != wanted;
            check.reset();
            return false;
        }
        std::vector<int*> into;
        for (auto& b : block)
            into.push_back (b.data());
        if (! reader->read (into.data(), channels, done, n, false))
        {
            damaged = true;
            return false;
        }
        for (int c = 0; c < channels; ++c)
        {
            auto& to = out[(std::size_t) c];
            const auto& from = block[(std::size_t) (ogg ? soundstream::oggChannel (c, channels) : c)];
            if (reader->usesFloatingPointData)
                for (int i = 0; i < n; ++i)
                {
                    float v;
                    std::memcpy (&v, &from[(std::size_t) i], 4);
                    to.push_back (std::isfinite (v) ? v : 0.0f);
                }
            else
                for (int i = 0; i < n; ++i)
                    to.push_back ((float) ((double) from[(std::size_t) i] / 2147483648.0)); // (exact up to 24 bits)
        }
        if (check != nullptr)
        {
            // the samples as the encoder got them: whole numbers, the lowest byte first, the channels in turn
            const auto bytes = (bits + 7) / 8;
            packed.clear();
            for (int i = 0; i < n; ++i)
                for (int c = 0; c < channels; ++c)
                {
                    const auto v = block[(std::size_t) c][(std::size_t) i] >> (32 - bits);
                    for (int b = 0; b < bytes; ++b)
                        packed.push_back ((std::uint8_t) (v >> (8 * b)));
                }
            check->add (packed.data(), packed.size());
        }
        done += n;
        return true;
    }

private:
    std::unique_ptr<juce::AudioFormatReader> reader;
    std::unique_ptr<Md5> check;
    std::array<std::uint8_t, 16> wanted {};
    std::vector<std::uint8_t> packed;
    std::vector<std::vector<int>> block;
    std::int64_t done = 0;
    bool ogg = false; // (its order of the speakers)
};

// More than two channels as two, ITU-R BS.775's way, as the sample library does it for a project: the centre and the
// surrounds at -3 dB into their side, a centre surround at -6 dB into both, the LFE left out. For the formats whose order
// of speakers is fixed; a WAV that names its own goes through the library.
class Folded final : public Stream
{
public:
    explicit Folded (std::unique_ptr<Stream> s) : source (std::move (s)), block ((std::size_t) source->channels)
    {
        sampleRate = source->sampleRate;
        channels = 2;
        frames = source->frames;
        constexpr float h = 0.70710678f;
        using G = std::pair<float, float>;
        const G left { 1.0f, 0.0f }, right { 0.0f, 1.0f }, centre { h, h }, low { 0.0f, 0.0f }, sideLeft { h, 0.0f }, sideRight { 0.0f, h }, back { 0.5f, 0.5f };
        switch (source->channels)
        {
            case 3: gains = { left, right, centre }; break;
            case 4: gains = { left, right, sideLeft, sideRight }; break;
            case 5: gains = { left, right, centre, sideLeft, sideRight }; break;
            case 6: gains = { left, right, centre, low, sideLeft, sideRight }; break;
            case 7: gains = { left, right, centre, low, back, sideLeft, sideRight }; break;
            case 8: gains = { left, right, centre, low, sideLeft, sideRight, sideLeft, sideRight }; break;
            default:
                for (int c = 0; c < source->channels; ++c)
                    gains.push_back (c == 0 ? left : c == 1 ? right : c % 2 == 0 ? sideLeft : sideRight);
        }
    }
    bool read (Channels& out) override
    {
        for (auto& b : block)
            b.clear();
        const auto more = source->read (block);
        at = source->at;
        damaged = source->damaged;
        if (! more)
            return false;
        for (std::size_t i = 0; i < block[0].size(); ++i)
        {
            float l = 0.0f, r = 0.0f;
            for (std::size_t c = 0; c < block.size(); ++c)
            {
                l += gains[c].first * block[c][i];
                r += gains[c].second * block[c][i];
            }
            out[0].push_back (l);
            out[1].push_back (r);
        }
        return true;
    }

private:
    std::unique_ptr<Stream> source;
    std::vector<std::pair<float, float>> gains;
    Channels block;
};

// Whether a WAV or AIFF file ends before its header says it does
bool cutShort (const juce::File& file)
{
    juce::FileInputStream in (file);
    char id[12] {};
    if (in.failedToOpen() || in.read (id, 12) != 12)
        return false;
    const auto riff = std::memcmp (id, "RIFF", 4) == 0 && std::memcmp (id + 8, "WAVE", 4) == 0;
    const auto form = std::memcmp (id, "FORM", 4) == 0 && std::memcmp (id + 8, "AIF", 3) == 0;
    if (! riff && ! form)
        return false;
    const auto total = in.getTotalLength();
    for (int chunks = 0; chunks < 4096 && in.getPosition() + 8 <= total; ++chunks)
    {
        char name[4] {};
        if (in.read (name, 4) != 4)
            return false;
        const auto size = (juce::int64) (juce::uint32) (riff ? in.readInt() : in.readIntBigEndian());
        const auto end = in.getPosition() + size;
        if (std::memcmp (name, riff ? "data" : "SSND", 4) == 0)
            return end > total && size < 0xfffff000; // (a recorder that streams leaves the size at its largest)
        if (! in.setPosition (end + (size & 1)))
            return false;
    }
    return false;
}

struct Source
{
    std::unique_ptr<Stream> stream;
    bool cut = false; // the file is shorter than its header says
};

soundstream::Input inputOf (const juce::File& file)
{
    auto in = std::make_shared<juce::FileInputStream> (file);
    if (in->failedToOpen())
        return {};
    return { (std::uint64_t) in->getTotalLength(), [in] (std::uint64_t position, void* into, std::size_t bytes) -> std::size_t {
                if (! in->setPosition ((juce::int64) position))
                    return 0;
                const auto got = in->read (into, (int) std::min<std::size_t> (bytes, 1 << 30));
                return got > 0 ? (std::size_t) got : 0;
            } };
}

// `stereo`: a file of more than two channels as its stereo downmix (the sample library's)
Source openSource (const juce::File& file, bool stereo)
{
    Source s;
    const auto input = inputOf (file);
    if (input.size == 0)
        return s;
    if (videotrack::isVideoPath (file.getFullPathName().toStdString()) && ! SampleLibrary::isSampleFile (file))
        return s; // (videos are not converted here)
    std::vector<std::uint8_t> head (65536);
    head.resize (input.read (0, head.data(), head.size()));
    const auto starts = [&head] (const char* tag) { return head.size() >= std::strlen (tag) && std::memcmp (head.data(), tag, std::strlen (tag)) == 0; };
    // by what the file is, not by its name
    if (starts ("OggS") || oggvorbis::isOggWav (head.data(), head.size()))
    {
        s.stream = opusdecode::sniff (head.data(), head.size()) == opusdecode::Container::oggOpus ? soundstream::openOpus (input) : soundstream::openVorbis (input);
    }
    else if (starts ("wvpk"))
        s.stream = soundstream::openWavPack (input);
    else if (! starts ("RIFF") && ! starts ("FORM") && ! starts ("fLaC") && ! starts ("RF64") && (file.hasFileExtension ("mp3") || ! file.hasFileExtension ("m4a;aac;ncw;weba;mka;webm;mkv;opus")))
        s.stream = soundstream::openMp3 (input);
    if (s.stream == nullptr)
    {
        SampleLibrary library;
        const auto ogg = starts ("OggS"); // (surround Vorbis: JUCE's reader, its channels put in order and folded here)
        auto reader = stereo && ! ogg ? library.openStereo (file) : library.openEveryChannel (file);
        const auto folded = stereo && reader != nullptr && reader->usesFloatingPointData; // (a downmix is no longer what was packed)
        if (reader != nullptr && reader->lengthInSamples > 0 && reader->numChannels > 0)
        {
            const auto flac = reader->getFormatName().startsWithIgnoreCase ("FLAC") && reader->numChannels <= 8 && ! folded;
            auto stream = std::make_unique<ReaderStream> (std::move (reader));
            if (std::array<std::uint8_t, 16> sum {}; flac && head.size() >= 42 && starts ("fLaC"))
            {
                std::copy_n (head.begin() + 26, 16, sum.begin()); // (STREAMINFO is the first block, its last 16 bytes)
                stream->expect (sum);
            }
            s.stream = std::move (stream);
        }
        s.cut = cutShort (file);
    }
    if (s.stream != nullptr && s.stream->channels > 2 && stereo)
        s.stream = std::make_unique<Folded> (std::move (s.stream));
    return s;
}

// --- the sound ------------------------------------------------------------------------------------------------------
int channelsFor (const Settings& settings, int source)
{
    if (settings.channels != 0)
        return settings.channels;
    const auto f = settings.out.format;
    return f == exportopts::Format::mp3 || f == exportopts::Format::aac || source > 8 ? std::min (source, 2) : source;
}

int rateFor (const Settings& settings, int source)
{
    const auto wanted = settings.rate > 0 ? settings.rate : source;
    if (settings.out.format == exportopts::Format::mp3)
        return (int) exportopts::mp3SampleRate (wanted);
    if (settings.out.format == exportopts::Format::aac)
        return wanted % 11025 == 0 ? 44100 : 48000;
    // (round 192f, #577: no Ogg Vorbis above 192 kHz: half the rate, as in the Export window)
    auto rate = wanted;
    while (settings.out.format == exportopts::Format::ogg && ! exportopts::carriesRate (settings.out.format, rate))
        rate /= 2;
    return rate;
}

// 0: the format has no whole-number samples of its own; 32: float
int bitsFor (const Settings& settings, const Facts& source)
{
    using F = exportopts::Format;
    const auto f = settings.out.format;
    if (f != F::wav && f != F::aiff && f != F::flac)
        return 0;
    auto bits = settings.bits;
    if (bits == 0) // as the source; a compressed file has no depth of its own: 24 loses nothing of it
        bits = source.floating || source.bits > 24 ? 32 : source.bits == 0 || source.bits > 16 ? 24 : 16;
    if (bits != 16 && bits != 24 && bits != 32)
        bits = 24;
    return bits == 32 && f != F::wav ? 24 : bits;
}

// The source in the new channels and the new rate, a block at a time
class Shaped
{
public:
    Shaped (Stream& s, int channelsOut, int rateOut) : source (s), channels (channelsOut)
    {
        raw.resize ((std::size_t) source.channels);
        if (rateOut != source.sampleRate)
            resampler = std::make_unique<StreamResampler> (source.sampleRate, rateOut, channelsOut);
    }
    // Fills `out` with the next frames; false at the end
    bool read (Channels& out)
    {
        out.assign ((std::size_t) channels, {});
        while (! over && out[0].empty())
        {
            for (auto& c : raw)
                c.clear();
            if (! source.read (raw))
            {
                over = true;
                if (resampler != nullptr)
                    resampler->finish (out);
                break;
            }
            // two channels -> one: both mixed; one -> two: the same in both
            if (channels == 1 && raw.size() == 2)
                for (std::size_t i = 0; i < raw[0].size(); ++i)
                    raw[0][i] = 0.5f * (raw[0][i] + raw[1][i]);
            if (resampler == nullptr)
            {
                for (int c = 0; c < channels; ++c)
                    out[(std::size_t) c] = raw[std::min ((std::size_t) c, raw.size() - 1)];
                continue;
            }
            std::vector<const float*> in;
            for (int c = 0; c < channels; ++c)
                in.push_back (raw[std::min ((std::size_t) c, raw.size() - 1)].data());
            resampler->push (in.data(), (int) raw[0].size(), out);
        }
        return ! out[0].empty();
    }

private:
    Stream& source;
    int channels;
    Channels raw;
    std::unique_ptr<StreamResampler> resampler;
    bool over = false;
};

// --- writing --------------------------------------------------------------------------------------------------------
// The new file's stream. Unlike safewrite::CheckedFileStream its flush() does not wait for the disk: a writer flushes when it
// closes, also when the user cancels, and on a busy disk that took seconds. onDisk() does it once, for a complete file.
class NewFile final : public juce::OutputStream
{
public:
    struct State
    {
        bool failed = false;
        juce::String reason;
        juce::int64 end = 0; // the furthest byte written
        void fail (const juce::File& f, const juce::Result& why)
        {
            if (! std::exchange (failed, true))
                reason = safewrite::reasonOfShortWrite (f, why);
        }
    };
    NewFile (const juce::File& f, std::shared_ptr<State> s) : file (f), state (std::move (s)), out (f)
    {
        if (out.failedToOpen())
            state->fail (file, out.getStatus());
        state->end = std::max (state->end, out.getPosition()); // (an existing file is continued at its end)
    }
    void flush() override {}
    bool setPosition (juce::int64 p) override { return check (out.setPosition (p)); }
    juce::int64 getPosition() override { return out.getPosition(); }
    bool write (const void* data, size_t n) override
    {
        const auto ok = check (out.write (data, n));
        state->end = std::max (state->end, out.getPosition());
        return ok;
    }
    // After the stream is closed: every byte is there, and on the disk
    static bool onDisk (const juce::File& f, State& state)
    {
        if (state.failed)
            return false;
        if (f.getSize() != state.end)
            state.fail (f, juce::Result::ok());
        else
        {
            juce::FileOutputStream again (f);
            again.flush();
            if (again.getStatus().failed())
                state.fail (f, again.getStatus());
        }
        return ! state.failed;
    }

private:
    bool check (bool ok)
    {
        if (! ok || out.getStatus().failed())
            state->fail (file, out.getStatus());
        return ok;
    }
    juce::File file;
    std::shared_ptr<State> state;
    juce::FileOutputStream out;
};

class Sink
{
public:
    virtual ~Sink() = default;
    virtual bool write (Channels& block) = 0; // (may change the block)
    virtual bool finish() = 0;                // the file is complete and closed
    bool clipped = false;                     // samples over full scale that the format can't hold
};

class PcmSink final : public Sink
{
public:
    PcmSink (std::unique_ptr<juce::AudioFormatWriter> w, int bitsOut, bool ditherIt, exportopts::DitherMode mode, int rate, bool oggOrder)
        : writer (std::move (w)), bits (bitsOut), ogg (oggOrder)
    {
        if (ditherIt && (bits == 16 || bits == 24))
            for (int c = 0; c < writer->getNumChannels(); c += 2)
                dither.emplace_back (bits, (DitherKind) exportopts::ditherKindOf (mode), (double) rate);
    }
    bool write (Channels& block) override
    {
        const auto n = (int) block[0].size();
        std::vector<const int*> pointers;
        if (writer->isFloatingPoint())
        {
            for (const auto& c : block)
                pointers.push_back (reinterpret_cast<const int*> (c.data()));
            return writer->write (pointers.data(), n);
        }
        whole.resize (block.size());
        const auto depth = bits == 0 ? 32 : bits; // (Ogg Vorbis takes 32-bit whole numbers)
        const auto scale = std::ldexp (1.0, depth - 1);
        for (std::size_t c = 0; c < block.size(); ++c)
        {
            auto& samples = block[c];
            for (const auto v : samples)
                clipped = clipped || std::abs (v) > 1.001f;
            const auto bias = dither.empty() ? 0.0f : dither[c / 2].writerBias();
            if (! dither.empty())
                dither[c / 2].process (samples.data(), n, (int) c & 1);
            whole[c].resize ((std::size_t) n);
            for (int i = 0; i < n; ++i)
            {
                const auto v = std::clamp (std::round ((double) (samples[(std::size_t) i] - bias) * scale), -scale, scale - 1.0);
                whole[c][(std::size_t) i] = (int) ((juce::uint32) (juce::int64) v << (32 - depth)); // (the format's bits on top)
            }
        }
        pointers.resize (block.size());
        for (std::size_t c = 0; c < block.size(); ++c)
            pointers[ogg ? (std::size_t) soundstream::oggChannel ((int) c, (int) block.size()) : c] = whole[c].data();
        return writer->write (pointers.data(), n);
    }
    bool finish() override
    {
        writer.reset(); // (writes the header)
        return true;
    }

private:
    std::unique_ptr<juce::AudioFormatWriter> writer;
    std::vector<Dither> dither;
    std::vector<std::vector<int>> whole;
    int bits;
    bool ogg;
};

// The encoder's bytes go to the file as they come. Its last act is to fill in the first frame (length, delay, seek table):
// the start of the stream is kept for that and written again at the end.
class Mp3Sink final : public Sink
{
public:
    Mp3Sink (std::unique_ptr<juce::OutputStream> o, const std::vector<std::uint8_t>& tag) : out (std::move (o)), start ((juce::int64) tag.size())
    {
        if (! tag.empty())
            out->write (tag.data(), tag.size()); // (the file's stream keeps a failure)
    }
    bool open (int rate, int channels, const exportopts::Options& o)
    {
        std::string error;
        return encoder.open (rate, rate, channels, o.mp3Kbps, error, {}, {}, o.mp3Vbr);
    }
    bool write (Channels& block) override
    {
        for (auto& c : block) // (LAME takes what is over full scale and clips it later than the others: the same limit here)
            for (auto& v : c)
            {
                clipped = clipped || std::abs (v) > 1.001f;
                v = std::clamp (v, -1.0f, 1.0f);
            }
        auto& to = head.size() < keep ? head : bytes;
        if (! encoder.encode (block[0].data(), block.back().data(), (int) block[0].size(), to))
            return false;
        if (&to == &head)
            return true;
        if (! headOut)
        {
            headOut = true;
            headSize = head.size();
            if (! out->write (head.data(), head.size()))
                return false;
        }
        const auto ok = out->write (bytes.data(), bytes.size());
        bytes.clear();
        return ok;
    }
    bool finish() override
    {
        if (! encoder.finish (head)) // (appends the last frames, and writes over the first)
            return false;
        if (! headOut)
            return out->write (head.data(), head.size());
        return out->write (head.data() + headSize, head.size() - headSize) && out->setPosition (start) && out->write (head.data(), headSize);
    }

private:
    static constexpr std::size_t keep = 65536; // more than the ID3 tag and the first frame
    Mp3Encoder encoder;
    std::unique_ptr<juce::OutputStream> out;
    std::vector<std::uint8_t> head, bytes;
    juce::int64 start = 0; // where the first frame is
    std::size_t headSize = 0;
    bool headOut = false;
};

// M4A, by the system's encoder
class AacSink final : public Sink
{
public:
    explicit AacSink (std::unique_ptr<aac::Writer> w) : writer (std::move (w)) {}
    bool write (Channels& block) override
    {
        return writer->write (block[0].data(), block.back().data(), (int) block[0].size(), error);
    }
    bool finish() override { return writer->finish (error); }

private:
    std::unique_ptr<aac::Writer> writer;
    std::string error;
};

// JUCE's FLAC writer has no tags: its empty comment block, near the start of the file, is swapped for ours on the way
class FlacTagStream final : public juce::OutputStream
{
public:
    FlacTagStream (std::unique_ptr<juce::OutputStream> o, const audiotags::Tags& t) : out (std::move (o)), tags (t) {}
    ~FlacTagStream() override { flush(); }
    void flush() override
    {
        passOn();
        out->flush();
    }
    bool setPosition (juce::int64 p) override
    {
        passOn();
        return out->setPosition (p); // (the writer only goes back to the first block, which stays where it was)
    }
    juce::int64 getPosition() override { return out->getPosition() + (juce::int64) held.size(); }
    bool write (const void* data, size_t n) override
    {
        if (through)
            return out->write (data, n);
        const auto* p = static_cast<const std::uint8_t*> (data);
        held.insert (held.end(), p, p + n);
        // "fLaC", the stream's facts (4 + 34 bytes), then the comment block
        constexpr std::size_t at = 42;
        if (held.size() < at + 4)
            return true;
        const auto size = ((std::size_t) held[at + 1] << 16) | ((std::size_t) held[at + 2] << 8) | held[at + 3];
        if ((held[at] & 0x7f) != 4 || size < 8)
            return passOn();
        if (held.size() < at + 4 + size)
            return true;
        const auto vendor = std::min<std::size_t> ((std::size_t) held[at + 4] | ((std::size_t) held[at + 5] << 8), size - 8);
        auto block = audiotags::vorbisComment (tags, std::string (held.begin() + (std::ptrdiff_t) at + 8, held.begin() + (std::ptrdiff_t) (at + 8 + vendor)));
        if (block.size() < (1u << 24))
        {
            const std::vector<std::uint8_t> size3 { (std::uint8_t) (block.size() >> 16), (std::uint8_t) (block.size() >> 8), (std::uint8_t) block.size() };
            block.insert (block.begin(), size3.begin(), size3.end());
            held.erase (held.begin() + (std::ptrdiff_t) at + 1, held.begin() + (std::ptrdiff_t) (at + 4 + size));
            held.insert (held.begin() + (std::ptrdiff_t) at + 1, block.begin(), block.end());
        }
        return passOn();
    }

private:
    bool passOn()
    {
        through = true;
        const auto ok = held.empty() || out->write (held.data(), held.size());
        held.clear();
        return ok;
    }
    std::unique_ptr<juce::OutputStream> out;
    const audiotags::Tags tags;
    std::vector<std::uint8_t> held;
    bool through = false;
};

// Adds chunks to the end of a finished WAV or AIFF file and corrects its length. The failure, if any, is in `state`.
bool appendChunks (const juce::File& file, const std::vector<std::uint8_t>& chunks, const std::shared_ptr<NewFile::State>& state)
{
    if (chunks.empty())
        return true;
    std::uint8_t head[36] {};
    {
        juce::FileInputStream in (file);
        if (in.failedToOpen() || in.read (head, 36) != 36)
            return false;
    }
    const auto is = [&head] (int at, const char* id) { return std::memcmp (head + at, id, 4) == 0; };
    const auto form = is (0, "FORM"), large = is (0, "RF64") && is (12, "ds64");
    if (! form && ! large && ! is (0, "RIFF"))
        return false;
    NewFile out (file, state); // (opens at the end)
    if (state->failed)
        return false;
    if ((out.getPosition() & 1) != 0)
        out.writeByte (0);
    out.write (chunks.data(), chunks.size());
    const auto length = (juce::uint64) out.getPosition() - 8;
    if (length > 0xffffffffull && ! large)
        return false;
    if (large)
    {
        out.setPosition (20);
        out.writeInt64 ((juce::int64) length);
    }
    else
    {
        out.setPosition (4);
        form ? out.writeIntBigEndian ((int) (juce::uint32) length) : out.writeInt ((int) (juce::uint32) length);
    }
    return ! state->failed;
}

int oggQuality (juce::AudioFormat& format, int kbps)
{
    const auto options = format.getQualityOptions();
    for (int i = 0; i < options.size(); ++i)
        if (options[i].getIntValue() == kbps)
            return i;
    return juce::jmax (0, options.size() - 3);
}

std::unique_ptr<Sink> openSink (const juce::File& file, const std::shared_ptr<NewFile::State>& state, const Settings& settings, int rate, int channels, int bits,
                                bool ditherIt, const audiotags::Tags& tags)
{
    using F = exportopts::Format;
    if (settings.out.format == F::aac)
    {
        std::string error;
        auto writer = aac::openWriter (file.getFullPathName().toStdString(), channels, rate, settings.out.aacKbps, error);
        if (writer == nullptr)
            return nullptr;
        return std::make_unique<AacSink> (std::move (writer));
    }
    std::unique_ptr<juce::OutputStream> out = std::make_unique<NewFile> (file, state);
    if (state->failed)
        return nullptr;
    const auto f = settings.out.format;
    if (f == F::mp3)
    {
        auto sink = std::make_unique<Mp3Sink> (std::move (out), audiotags::id3 (tags));
        if (! sink->open (rate, channels, settings.out))
            return nullptr;
        return sink;
    }
    std::unique_ptr<juce::AudioFormat> format;
    juce::StringPairArray comments; // (Ogg Vorbis)
    int quality = 0;
    if (f == F::flac)
    {
        format = std::make_unique<juce::FlacAudioFormat>();
        quality = settings.out.flacLevel;
        if (tags.anyText())
            out = std::make_unique<FlacTagStream> (std::move (out), tags);
    }
    else if (f == F::ogg)
    {
        format = std::make_unique<juce::OggVorbisAudioFormat>();
        quality = oggQuality (*format, settings.out.oggKbps);
        using V = juce::OggVorbisAudioFormat;
        for (const auto& [key, value] : { std::pair<const char*, const std::string&> { V::id3title, tags.title }, { V::id3artist, tags.artist }, { V::id3album, tags.album }, { V::id3comment, tags.comment },
                                          { V::id3genre, tags.genre }, { V::id3date, tags.date }, { V::id3trackNumber, tags.track } })
            if (! value.empty())
                comments.set (key, utf8text::toJuce (value));
    }
    else if (f == F::aiff)
        format = std::make_unique<juce::AiffAudioFormat>();
    else if (f == F::wav)
        format = std::make_unique<juce::WavAudioFormat>();
    else
        return nullptr;
    std::unique_ptr<juce::AudioFormatWriter> writer (format->createWriterFor (out.get(), rate, (unsigned int) channels, bits == 0 ? 16 : bits, comments, quality));
    if (writer == nullptr)
        return nullptr;
    out.release(); // (the writer's now)
    return std::make_unique<PcmSink> (std::move (writer), bits, ditherIt, settings.out.dither, rate, f == F::ogg);
}

// --- one file -------------------------------------------------------------------------------------------------------
Facts factsFrom (const Stream& s)
{
    return { s.sampleRate, s.channels, s.floating ? s.floatBits : s.bits, s.floating, s.frames > 0 && s.sampleRate > 0 ? (double) s.frames / s.sampleRate : 0.0 };
}

struct Measured
{
    std::int64_t frames = 0, first = -1, last = -1; // first / last frame at or above the trim level
    float peak = 0.0f;
    double loudness = loudness::silence, truePeak = loudness::silence;
};

std::string hexName()
{
    return juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()).toStdString();
}
} // namespace

std::string extensionOf (const Settings& settings) { return exportopts::extension (settings.out.format); }

bool factsOf (const juce::File& file, Facts& facts)
{
    const auto s = openSource (file, false);
    if (s.stream == nullptr)
        return false;
    facts = factsFrom (*s.stream);
    return true;
}

Facts shapeOf (const Facts& source, const Settings& settings)
{
    Facts f;
    f.rate = rateFor (settings, source.rate);
    f.channels = channelsFor (settings, source.channels);
    f.bits = bitsFor (settings, source);
    f.floating = f.bits == 32;
    f.seconds = source.seconds;
    return f;
}

Move moveWithoutReplacing (const juce::File& from, const juce::File& to, juce::String& error)
{
#if JUCE_WINDOWS
    if (MoveFileExW (from.getFullPathName().toWideCharPointer(), to.getFullPathName().toWideCharPointer(), MOVEFILE_WRITE_THROUGH))
        return Move::done;
    const auto code = GetLastError();
    if (code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS)
        return Move::exists;
    error = code == ERROR_ACCESS_DENIED && to.exists() ? juce::String() : juce::String ("the folder can't be written to");
    return error.isEmpty() ? Move::exists : Move::failed;
#else
    const auto *a = from.getFullPathName().toRawUTF8(), *b = to.getFullPathName().toRawUTF8();
    int result = -1;
 #if JUCE_LINUX && defined (SYS_renameat2)
    result = (int) ::syscall (SYS_renameat2, AT_FDCWD, a, AT_FDCWD, b, 1u /* RENAME_NOREPLACE */);
 #elif JUCE_MAC
    result = ::renamex_np (a, b, RENAME_EXCL);
 #else
    errno = EINVAL;
 #endif
    if (result == 0)
        return Move::done;
    if (errno == EEXIST)
        return Move::exists;
    // a file system without that call (some network and FAT drives): a second name for the file, which never replaces
    // either, then the first one goes
    if (::link (a, b) == 0)
    {
        ::unlink (a);
        return Move::done;
    }
    if (errno == EEXIST)
        return Move::exists;
    // neither (FAT): the name is taken with an empty file first, which fails when it exists, and that is replaced
    const auto fd = ::open (b, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    if (fd >= 0)
    {
        ::close (fd);
        if (::rename (a, b) == 0)
            return Move::done;
        const auto why = errno;
        ::unlink (b);
        errno = why;
    }
    if (errno == EEXIST)
        return Move::exists;
    error = errno == ENOSPC || errno == EDQUOT ? "the disk is full" : "the folder can't be written to";
    return Move::failed;
#endif
}

Result convertFile (const juce::File& file, const std::function<juce::File()>& nextTarget, const Settings& settings, const Control& control)
{
    Result r;
    const auto cancelled = [&control] { return control.cancel != nullptr && control.cancel->load(); };
    const auto fail = [&r] (const juce::String& why) {
        r.state = State::failed;
        r.note = why;
        return r;
    };
    const auto cancel = [&r] {
        r.state = State::cancelled;
        return r;
    };
    if (! file.existsAsFile())
        return fail (TR_NOOP ("the file is gone"));
    const auto skip = [&r] {
        r.state = State::skipped;
        r.note = TR_NOOP ("a file with this name is there already");
        return r;
    };
    auto target = nextTarget();
    if (target == juce::File())
        return skip();
    const auto folder = target.getParentDirectory();

    // the shape of the new file
    auto stereo = false; // more than two channels folded into two
    auto source = openSource (file, stereo);
    const auto fileChannels = source.stream != nullptr ? source.stream->channels : 0;
    if (fileChannels > 2 && channelsFor (settings, fileChannels) < fileChannels)
    {
        stereo = true; // (one or two channels asked for, or all that the new format takes)
        source = openSource (file, true);
    }
    if (cancelled())
        return cancel();
    if (source.stream == nullptr)
    {
        const auto why = undecodableReason (file);
        return fail (why.empty() ? TR_NOOP ("there is no sound in the file")
                     : why == "the file is empty" ? TR_NOOP ("the file is empty")
                     : why.starts_with ("a ") ? TR_NOOP ("damaged, or in an encoding LYNX SHARE does not read") // (a known kind of file)
                     : TR_NOOP ("not an audio format LYNX SHARE reads"));
    }
    const auto shape = shapeOf (factsFrom (*source.stream), settings);
    const auto channels = shape.channels, rate = shape.rate, bits = shape.bits;

    // the measuring pass, when something needs to know the whole file first
    const auto trims = settings.trimDb < 0.0, fades = settings.fadeMs > 0.0, levels = settings.level != Level::off;
    const auto folds = stereo && fileChannels > 2; // (the sum of several channels can be louder than a file can hold)
    const auto measures = trims || fades || levels || folds;
    Measured m;
    auto gain = 1.0;
    Channels block;
    auto part = 0.0f; // how much of the progress is behind us
    std::int64_t expected = source.stream->frames > 0 ? StreamResampler::framesFor (source.stream->frames, source.stream->sampleRate, rate) : -1;
    const auto fileSize = (double) std::max<juce::int64> (1, file.getSize());
    const auto report = [&] (std::int64_t done, float share) {
        if (! control.progress)
            return;
        const auto at = expected > 0 ? (double) done / (double) expected : (double) source.stream->at / fileSize;
        control.progress (juce::jlimit (0.0f, 1.0f, part + share * (float) std::clamp (at, 0.0, 1.0)));
    };
    if (measures)
    {
        Shaped shaped (*source.stream, channels, rate);
        const auto edge = trims ? (float) std::pow (10.0, settings.trimDb / 20.0) : 0.0f;
        auto meter = std::make_unique<loudness::Meter>();
        meter->prepare (rate);
        const auto loud = settings.level == Level::loudness;
        while (shaped.read (block))
        {
            if (cancelled())
                return cancel();
            const auto n = block[0].size();
            for (const auto& c : block)
                for (std::size_t i = 0; i < n; ++i)
                {
                    const auto v = std::abs (c[i]);
                    m.peak = std::max (m.peak, v);
                    if (trims && v >= edge)
                    {
                        const auto at = m.frames + (std::int64_t) i;
                        m.first = m.first < 0 ? at : std::min (m.first, at);
                        m.last = std::max (m.last, at);
                    }
                }
            if (loud)
                meter->process (block[0].data(), block[block.size() > 1 ? 1 : 0].data(), (int) n);
            m.frames += (std::int64_t) n;
            report (m.frames, 0.4f);
        }
        if (loud)
        {
            m.loudness = meter->integratedLoudness();
            m.truePeak = meter->truePeakDb();
        }
        if (m.frames == 0)
            return fail (TR_NOOP ("there is no sound in the file"));
        if (folds && ! levels && bits != 32 && m.peak > 1.0f)
        {
            gain = 1.0 / m.peak;
            r.note = TR_NOOP ("turned down: the mixed channels were too loud for the format");
        }
        if (settings.level == Level::peak && m.peak > 1.0e-6f)
            gain = std::pow (10.0, settings.levelDb / 20.0) / m.peak;
        if (loud && m.loudness > -70.0)
            gain = std::pow (10.0, std::min (settings.levelDb - m.loudness, -1.0 - m.truePeak) / 20.0);
        if (loud && m.loudness > -70.0 && settings.levelDb - m.loudness > -1.0 - m.truePeak + 0.05)
            r.note = TR_NOOP ("quieter than asked: its peaks leave no more room");
        part = 0.4f;
        source = openSource (file, stereo);
        if (source.stream == nullptr)
            return fail (TR_NOOP ("the file is gone"));
        expected = m.frames;
    }
    const auto silent = trims && m.first < 0; // (nothing above the level: the file stays as long as it is)
    if (silent)
        r.note = TR_NOOP ("only silence: nothing was cut");
    const auto first = trims && ! silent ? m.first : 0, last = trims && ! silent ? m.last + 1 : m.frames; // (last: only with measures)
    const auto length = last - first;
    const auto fade = fades ? std::min<std::int64_t> ((std::int64_t) std::llround (settings.fadeMs * rate / 1000.0), length / 2) : 0;

    // the new file, under a name of its own until it is complete
    {
        // one at a time: files of one list make the same folders, and JUCE takes "it is there already" for a failure
        static std::mutex making;
        const std::lock_guard<std::mutex> lock (making);
        if (! folder.isDirectory() && folder.createDirectory().failed())
            return fail (TR_NOOP ("the folder can't be written to"));
    }
    const auto temp = folder.getChildFile (".lynx-convert-" + juce::String (hexName()) + ".part");
    struct DeleteTemp
    {
        const juce::File& f;
        ~DeleteTemp() { f.deleteFile(); }
    } deleteTemp { temp };
    auto tags = settings.details ? audiotags::read (inputOf (file)) : audiotags::Tags {};
    const auto state = std::make_shared<NewFile::State>();
    // (AIFF counts its bytes in 32 bits; WAV goes on as RF64)
    if (settings.out.format == exportopts::Format::aiff && (double) (measures ? length : expected) * channels * (bits / 8) > 4.29e9)
        return fail (TR_NOOP ("too long for AIFF: it holds 4 GB at most"));
    const auto changed = rate != source.stream->sampleRate || (channels == 1 && source.stream->channels > 1) || std::abs (gain - 1.0) > 1.0e-9 || fade > 0;
    const auto fewer = bits > 0 && bits < 32 && (source.stream->bits == 0 || source.stream->bits > bits);
    auto sink = openSink (temp, state, settings, rate, channels, bits, settings.out.dither != exportopts::DitherMode::none && (changed || fewer), tags);
    if (sink == nullptr)
        return fail (state->failed ? state->reason : juce::String (TR_NOOP ("the format can't hold this sample rate or number of channels")));
    std::int64_t at = 0, written = 0;
    {
        Shaped shaped (*source.stream, channels, rate);
        while (shaped.read (block))
        {
            if (cancelled())
                return sink.reset(), cancel();
            const auto n = (std::int64_t) block[0].size();
            if (measures)
            {
                const auto from = std::clamp<std::int64_t> (first - at, 0, n), to = std::clamp<std::int64_t> (last - at, 0, n);
                for (auto& c : block)
                {
                    if (gain != 1.0)
                        for (auto i = from; i < to; ++i)
                            c[(std::size_t) i] = (float) (c[(std::size_t) i] * gain);
                    if (fade > 0)
                        for (auto i = from; i < to; ++i)
                        {
                            const auto p = at + i - first, q = length - 1 - p;
                            if (const auto k = std::min (p, q); k < fade)
                                c[(std::size_t) i] = (float) (c[(std::size_t) i] * ((double) k / (double) fade));
                        }
                    c.erase (c.begin() + (std::ptrdiff_t) to, c.end());
                    c.erase (c.begin(), c.begin() + (std::ptrdiff_t) from);
                }
            }
            at += n;
            if (! block[0].empty())
            {
                written += (std::int64_t) block[0].size();
                if (! sink->write (block) || state->failed)
                {
                    sink.reset();
                    return fail (state->failed ? state->reason : juce::String (TR_NOOP ("the file could not be written")));
                }
            }
            report (at, 1.0f - part);
        }
    }
    if (written == 0)
        return sink.reset(), fail (TR_NOOP ("there is no sound in the file"));
    const auto ok = sink->finish();
    // (only for a float file: loud MP3s go a little over all the time, and nobody can do anything about it)
    if (sink->clipped && source.stream->floating && r.note.isEmpty())
        r.note = TR_NOOP ("louder than the format can hold: its peaks are cut");
    sink.reset(); // (closes the file)
    if (state->failed || ! ok)
        return fail (state->failed ? state->reason : juce::String (TR_NOOP ("the file could not be written")));
    if (settings.out.format == exportopts::Format::wav || settings.out.format == exportopts::Format::aiff)
    {
        audiotags::moveTo (tags, first, source.stream->sampleRate, rate, written);
        const auto chunks = settings.out.format == exportopts::Format::wav ? audiotags::wavChunks (tags, rate) : audiotags::aiffChunks (tags);
        if (! appendChunks (temp, chunks, state))
            return fail (state->failed ? state->reason : juce::String (TR_NOOP ("the file could not be written")));
    }
    if (cancelled())
        return cancel();
    if (settings.out.format == exportopts::Format::aac)
        state->end = temp.getSize(); // (the system's encoder wrote the file)
    if (! NewFile::onDisk (temp, *state))
        return fail (state->reason);
    if (source.cut || source.stream->damaged)
        r.note = TR_NOOP ("the source is damaged or cut short: what could be read is there");

    // its real name, and never another file's
    for (; target != juce::File(); target = nextTarget())
    {
        juce::String error;
        const auto moved = moveWithoutReplacing (temp, target, error);
        if (moved == Move::done)
        {
            r.state = State::done;
            r.written = target;
            return r;
        }
        if (moved == Move::failed)
            return fail (error);
    }
    return skip();
}

// --- the list -------------------------------------------------------------------------------------------------------
// The names this batch has promised to its files, whichever finishes first. Compared without regard to case, as Windows
// and macOS do (ASCII letters here; the move itself never replaces a file, whatever the file system thinks is equal).
static juce::File folderFor (const Row& row, const Settings& settings)
{
    if (settings.besideSource)
        return row.source.getParentDirectory();
    const juce::File folder (utf8text::toJuce (settings.folder));
    if (settings.keepFolders && row.root != juce::File() && row.source.isAChildOf (row.root))
        if (const auto below = row.source.getParentDirectory().getRelativePathFrom (row.root); below != ".")
            return folder.getChildFile (below);
    return folder;
}

static std::string nameFor (const Row& row, int index, int count, const Settings& settings, juce::Time now)
{
    using F = exportopts::Format;
    const auto& o = settings.out;
    NameOf n;
    n.name = row.source.getFileNameWithoutExtension().toStdString();
    n.folder = row.source.getParentDirectory().getFileName().toStdString();
    n.number = index + 1;
    n.count = count;
    n.format.year = now.getYear();
    n.format.month = now.getMonth() + 1;
    n.format.day = now.getDayOfMonth();
    n.format.hour = now.getHours();
    n.format.minute = now.getMinutes();
    n.format.second = now.getSeconds();
    n.format.format = exportopts::formatName (o.format);
    const auto shape = shapeOf (row.facts, settings);
    n.format.sampleRate = shape.rate;
    n.format.bitDepth = shape.bits > 0 ? std::to_string (shape.bits) + "bit"
                        : o.format == F::mp3 && o.mp3Vbr >= 0 ? "V" + std::to_string (o.mp3Vbr)
                        : std::to_string (o.format == F::mp3 ? o.mp3Kbps : o.format == F::ogg ? o.oggKbps : o.aacKbps) + "kbps";
    return newName (settings.name, n);
}

juce::File plannedFile (const Row& row, int index, int count, const Settings& settings, juce::Time now)
{
    return folderFor (row, settings).getChildFile (utf8text::toJuce (fileName (nameFor (row, index, count, settings, now), extensionOf (settings), 1)));
}

struct Batch::Names
{
    std::set<juce::String> promised;
    static juce::String key (const juce::File& f) { return f.getFullPathName().toLowerCase(); }
};

Batch::Batch (std::vector<Row> rows, Settings s, int count)
    : list (std::move (rows)), settings (std::move (s)), names (std::make_unique<Names>())
{
    // half of the processor at most: the song that plays meanwhile needs the rest
    workers = count > 0 ? count : juce::jlimit (1, 4, juce::SystemStats::getNumCpus() / 2);
}

Batch::~Batch()
{
    cancel();
    for (auto& t : threads)
        t.join();
}

void Batch::start()
{
    if (! threads.empty())
        return;
    workers = std::min (workers, std::max (1, (int) list.size()));
    busy = workers;
    for (int i = 0; i < workers; ++i)
        threads.emplace_back ([this] {
            work();
            ++stamp;
            --busy;
        });
}

void Batch::cancel()
{
    stop = true;
    const std::lock_guard<std::mutex> lock (mutex);
    for (auto& r : list)
        if (r.state == State::waiting)
            r.state = State::cancelled;
    ++stamp;
}

std::vector<Row> Batch::rows() const
{
    const std::lock_guard<std::mutex> lock (mutex);
    return list;
}

void Batch::work()
{
    const powerhints::KeepAwake awake;
    const powerhints::BelowNormalPriority low;
#if JUCE_LINUX
    ::setpriority (PRIO_PROCESS, (id_t) ::syscall (SYS_gettid), 10); // (this thread alone)
#elif JUCE_MAC
    pthread_set_qos_class_self_np (QOS_CLASS_UTILITY, 0);
#endif
    const auto now = juce::Time::getCurrentTime();
    for (;;)
    {
        std::size_t index = 0;
        Row row;
        std::string name;
        juce::File folder;
        {
            // the names are given in the list's order, also when a later file is finished first
            const std::lock_guard<std::mutex> lock (mutex);
            while (next < list.size() && list[next].state != State::waiting)
                ++next;
            if (stop || next >= list.size())
                return;
            index = next++;
            auto& r = list[index];
            r.state = State::running;
            r.progress = 0.0f;
            row = r;
            ++stamp;
        }
        if (row.facts.rate == 0)
            factsOf (row.source, row.facts);
        folder = folderFor (row, settings);
        name = nameFor (row, (int) index, (int) list.size(), settings, now);

        Control control;
        control.cancel = &stop;
        auto shown = 0.0f;
        control.progress = [&] (float p) {
            if (p < shown + 0.01f && p < 1.0f)
                return;
            shown = p;
            const std::lock_guard<std::mutex> lock (mutex);
            list[index].progress = p;
            ++stamp;
        };
        Result result;
        try
        {
            result = convertFile (row.source, [this, &folder, &name, copy = 0]() mutable -> juce::File {
                const std::lock_guard<std::mutex> lock (mutex);
                while (++copy < 100000)
                {
                    const auto f = folder.getChildFile (utf8text::toJuce (fileName (name, extensionOf (settings), copy)));
                    if (! f.exists() && names->promised.insert (Names::key (f)).second)
                        return f;
                    if (settings.taken == Taken::skip)
                        break;
                }
                return {};
            }, settings, control);
        }
        catch (const std::bad_alloc&)
        {
            result = {};
            result.note = TR_NOOP ("not enough memory for this file");
        }
        const std::lock_guard<std::mutex> lock (mutex);
        auto& r = list[index];
        r.state = result.state;
        r.note = result.note;
        r.written = result.written;
        r.target = result.written.getFileName();
        r.progress = 1.0f;
        ++stamp;
    }
}
} // namespace lynx::convert
