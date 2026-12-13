// libFuzzer: sample files as the app opens them, round 190yb: JUCE's readers (WAV, AIFF, FLAC, Ogg) and LYNX's (MP3, NCW,
// WavPack) through juce::AudioFormatManager, the whole file read into a buffer. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "engine/Mp3Format.h"
#include "engine/WavPackFormat.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    static juce::AudioFormatManager* const formats = [] {
        auto* f = new juce::AudioFormatManager();
        lynx::registerAudioFormats (*f);
        f->registerFormat (new lynx::WavPackAudioFormat(), false);
        return f;
    }();
    for (int i = 0; i < formats->getNumKnownFormats(); ++i)
    {
        auto* stream = new juce::MemoryInputStream (data, size, false);
        std::unique_ptr<juce::AudioFormatReader> reader (formats->getKnownFormat (i)->createReaderFor (stream, true));
        if (reader == nullptr)
            continue;
        const auto channels = (int) std::min<unsigned int> (reader->numChannels, 8);
        const auto frames = (int) std::min<juce::int64> (reader->lengthInSamples, 1 << 20);
        if (channels <= 0 || frames <= 0)
            continue;
        juce::AudioBuffer<float> buffer (channels, frames);
        reader->read (&buffer, 0, frames, 0, true, true);
        (void) reader->metadataValues.size();
    }
    return 0;
}
