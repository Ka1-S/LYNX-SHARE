#pragma once

// Round 190xc: Ogg Opus and WebM / Matroska audio (Opus or Vorbis) for JUCE, read-only, through core/OpusDecode
// (libopus, LYNX's libvorbis). The whole file is decoded on open at its own rate (Opus: 48 kHz), like the MP3 reader.
// registerAudioFormats (engine/Mp3Format.h) lists it before JUCE's basic formats (round 190yn: macOS' CoreAudio claimed
// .opus otherwise); its content sniff refuses Ogg Vorbis, so an .ogg file holding Vorbis stays JUCE's / FL's, and one
// holding Opus comes here.

#include <juce_audio_formats/juce_audio_formats.h>

namespace lynx
{
class OpusAudioFormat final : public juce::AudioFormat
{
public:
    OpusAudioFormat();

    static constexpr const char* formatName = "Opus / WebM audio (LYNX)";

    juce::Array<int> getPossibleSampleRates() override { return { 8000, 16000, 22050, 24000, 32000, 44100, 48000, 96000 }; }
    juce::Array<int> getPossibleBitDepths() override { return {}; }
    bool canDoStereo() override { return true; }
    bool canDoMono() override { return true; }
    bool isCompressed() override { return true; }

    // Opus in Ogg, or a WebM / Matroska file with no video and an Opus or Vorbis track; null for anything else
    juce::AudioFormatReader* createReaderFor (juce::InputStream* source, bool deleteStreamIfOpeningFails) override;
    juce::AudioFormatWriter* createWriterFor (juce::OutputStream*, double, unsigned int, int, const juce::StringPairArray&, int) override
    {
        return nullptr;
    }
    using juce::AudioFormat::createWriterFor;
};

// A .webm / .weba / .mka / .mkv file with no video track and an audio track LYNX decodes (Opus, Vorbis): a sample for
// the Browser, the drop targets and Analyse sample, not a video (ui/VideoTracks, engine/SampleLibrary). Reads the file's
// first bytes once per path, size and date (cached); false for other extensions.
bool isAudioOnlyMatroska (const juce::File& file);
} // namespace lynx
