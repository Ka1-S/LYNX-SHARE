#include "engine/OpusFormat.h"

#include <map>
#include <mutex>

#include "core/OpusDecode.h"

namespace lynx
{
namespace
{
class OpusReader final : public juce::AudioFormatReader
{
public:
    explicit OpusReader (opusdecode::Decoded&& d) : juce::AudioFormatReader (nullptr, OpusAudioFormat::formatName), audio (std::move (d))
    {
        sampleRate = audio.sampleRate;
        bitsPerSample = 32;
        usesFloatingPointData = true;
        numChannels = (unsigned int) audio.channels;
        lengthInSamples = audio.data.empty() ? 0 : (juce::int64) audio.data[0].size();
        metadataValues.set ("Codec", juce::String (audio.codec));
        metadataValues.set ("Container", juce::String (audio.container));
    }

    bool readSamples (int* const* destChannels, int numDestChannels, int startOffsetInDestBuffer, juce::int64 startSampleInFile, int numSamples) override
    {
        for (int c = 0; c < numDestChannels; ++c)
        {
            if (destChannels[c] == nullptr)
                continue;
            auto* dest = reinterpret_cast<float*> (destChannels[c]) + startOffsetInDestBuffer;
            if (c >= audio.channels)
            {
                std::fill (dest, dest + numSamples, 0.0f);
                continue;
            }
            const auto& source = audio.data[(std::size_t) c];
            const auto size = (juce::int64) source.size();
            for (int i = 0; i < numSamples; ++i)
            {
                const auto index = startSampleInFile + i;
                dest[i] = index >= 0 && index < size ? source[(std::size_t) index] : 0.0f;
            }
        }
        return true;
    }

private:
    opusdecode::Decoded audio;
};
} // namespace

OpusAudioFormat::OpusAudioFormat() : juce::AudioFormat (formatName, ".opus .ogg .oga .webm .weba .mka") {}

juce::AudioFormatReader* OpusAudioFormat::createReaderFor (juce::InputStream* source, bool deleteStreamIfOpeningFails)
{
    std::unique_ptr<juce::InputStream> owned (source);
    auto fail = [&]() -> juce::AudioFormatReader* {
        if (! deleteStreamIfOpeningFails && source != nullptr)
        {
            source->setPosition (0); // the caller will try another format with the same stream
            owned.release();
        }
        return nullptr;
    };
    if (source == nullptr)
        return fail();
    // a quick look first: another format's file tried by content is not read whole
    const auto start = source->getPosition();
    juce::MemoryBlock head;
    source->readIntoMemoryBlock (head, 1 << 16);
    const auto* h = static_cast<const std::uint8_t*> (head.getData());
    const auto kind = opusdecode::sniff (h, head.getSize());
    if (kind == opusdecode::Container::none)
        return fail();
    if (kind == opusdecode::Container::matroska)
    {
        // (a video stays a video: LYNX reads its sound through the video path)
        const auto probe = opusdecode::probeMatroska (h, head.getSize());
        if (! probe.matroska || probe.videoTracks > 0 || (probe.tracksRead && probe.codec.empty()))
            return fail();
    }
    juce::MemoryBlock bytes;
    source->setPosition (start);
    source->readIntoMemoryBlock (bytes);
    opusdecode::Decoded decoded;
    if (! opusdecode::decode (static_cast<const std::uint8_t*> (bytes.getData()), bytes.getSize(), decoded) || decoded.channels <= 0)
        return fail();
    return new OpusReader (std::move (decoded));
}

bool isAudioOnlyMatroska (const juce::File& file)
{
    if (! file.hasFileExtension ("webm;weba;mka;mkv"))
        return false;
    struct Entry
    {
        juce::int64 size = 0, modified = 0;
        bool audioOnly = false;
    };
    static std::mutex lock;
    static std::map<juce::String, Entry> cache;
    const auto size = file.getSize();
    const auto modified = file.getLastModificationTime().toMilliseconds();
    if (size <= 0)
        return false;
    const auto key = file.getFullPathName();
    {
        const std::lock_guard<std::mutex> l (lock);
        if (const auto it = cache.find (key); it != cache.end() && it->second.size == size && it->second.modified == modified)
            return it->second.audioOnly;
    }
    bool audioOnly = false;
    if (auto in = file.createInputStream())
    {
        // (the track list comes before the first cluster: 64 KB, or 1 MB when a large header pushed it further)
        for (const int amount : { 1 << 16, 1 << 20 })
        {
            in->setPosition (0);
            juce::MemoryBlock head;
            in->readIntoMemoryBlock (head, amount);
            const auto probe = opusdecode::probeMatroska (static_cast<const std::uint8_t*> (head.getData()), head.getSize());
            audioOnly = opusdecode::audioOnly (probe);
            if (! probe.matroska || probe.tracksRead || (juce::int64) head.getSize() >= size)
                break;
        }
    }
    const std::lock_guard<std::mutex> l (lock);
    if (cache.size() > 4096)
        cache.clear();
    cache[key] = { size, modified, audioOnly };
    return audioOnly;
}
} // namespace lynx
