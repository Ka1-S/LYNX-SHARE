// M4A export on macOS (owner decision D5, round als190ka-export): AudioToolbox's ExtAudioFile writes an MPEG-4 audio
// file (kAudioFileM4AType) through Apple's AAC encoder (kAudioFormatMPEG4AAC, AAC-LC), both part of macOS (see
// engine/AacEncoder.h for why LYNX bundles no encoder). Plain C API: no Objective-C. Linked with AudioToolbox and
// CoreFoundation (CMakeLists.txt; JUCE's audio modules link them too).

#include "engine/AacEncoder.h"

#if defined(__APPLE__)

#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>

#include <algorithm>
#include <cstdio>
#include <vector>

namespace lynx::aac
{
namespace
{
std::string failed (const char* what, OSStatus status)
{
    char text[160];
    std::snprintf (text, sizeof (text), "M4A export: %s failed (OSStatus %d)", what, (int) status);
    return text;
}

bool findEncoder()
{
    UInt32 format = kAudioFormatMPEG4AAC, size = 0;
    return AudioFormatGetPropertyInfo (kAudioFormatProperty_Encoders, sizeof (format), &format, &size) == noErr && size > 0;
}

class FileWriter final : public Writer
{
public:
    FileWriter (ExtAudioFileRef f, int c) : file (f), channels (c) {}
    ~FileWriter() override
    {
        if (file != nullptr)
            ExtAudioFileDispose (file);
    }
    bool write (const float* left, const float* right, int frames, std::string& error) override
    {
        interleaved.resize ((std::size_t) frames * (std::size_t) channels);
        for (int i = 0; i < frames; ++i)
            for (int c = 0; c < channels; ++c)
                interleaved[(std::size_t) i * (std::size_t) channels + (std::size_t) c] = std::clamp ((c == 0 ? left : right)[i], -1.0f, 1.0f);
        AudioBufferList list;
        list.mNumberBuffers = 1;
        list.mBuffers[0].mNumberChannels = (UInt32) channels;
        list.mBuffers[0].mDataByteSize = (UInt32) (interleaved.size() * sizeof (float));
        list.mBuffers[0].mData = interleaved.data();
        const auto status = ExtAudioFileWrite (file, (UInt32) frames, &list);
        if (status != noErr)
            error = failed ("encoding (ExtAudioFileWrite)", status);
        return status == noErr;
    }
    bool finish (std::string& error) override
    {
        const auto status = ExtAudioFileDispose (file);
        file = nullptr;
        if (status != noErr)
            error = failed ("finishing the file", status);
        return status == noErr;
    }

private:
    ExtAudioFileRef file;
    int channels;
    std::vector<float> interleaved;
};
} // namespace

bool available()
{
    static const bool found = findEncoder();
    return found;
}

std::string unavailableReason()
{
    return available() ? std::string() : std::string ("M4A (AAC) export needs macOS' AAC encoder, which was not found");
}

std::unique_ptr<Writer> openWriter (const std::string& utf8Path, int channels, int sampleRate, int kbps, std::string& error)
{
    if (channels != 1 && channels != 2)
        channels = 2;
    if (sampleRate != 44100 && sampleRate != 48000)
    {
        error = "M4A export: the AAC encoder takes 44100 or 48000 Hz";
        return nullptr;
    }
    kbps = kbps <= 112 ? 96 : kbps <= 144 ? 128 : kbps <= 176 ? 160 : 192;
    if (! available())
    {
        error = unavailableReason();
        return nullptr;
    }

    CFURLRef url = CFURLCreateFromFileSystemRepresentation (kCFAllocatorDefault, reinterpret_cast<const UInt8*> (utf8Path.c_str()),
                                                            (CFIndex) utf8Path.size(), false);
    if (url == nullptr)
    {
        error = "M4A export: bad file name";
        return nullptr;
    }

    AudioStreamBasicDescription fileFormat {};
    fileFormat.mSampleRate = sampleRate;
    fileFormat.mFormatID = kAudioFormatMPEG4AAC;
    fileFormat.mChannelsPerFrame = (UInt32) channels;
    fileFormat.mFramesPerPacket = 1024;

    ExtAudioFileRef file = nullptr;
    auto status = ExtAudioFileCreateWithURL (url, kAudioFileM4AType, &fileFormat, nullptr, kAudioFileFlags_EraseFile, &file);
    CFRelease (url);
    if (status != noErr || file == nullptr)
    {
        error = failed ("creating the file", status);
        return nullptr;
    }

    // what LYNX hands over: interleaved 32-bit float (the converter makes AAC of it)
    AudioStreamBasicDescription client {};
    client.mSampleRate = sampleRate;
    client.mFormatID = kAudioFormatLinearPCM;
    client.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    client.mBitsPerChannel = 32;
    client.mChannelsPerFrame = (UInt32) channels;
    client.mFramesPerPacket = 1;
    client.mBytesPerFrame = (UInt32) (4 * channels);
    client.mBytesPerPacket = client.mBytesPerFrame;
    status = ExtAudioFileSetProperty (file, kExtAudioFileProperty_ClientDataFormat, sizeof (client), &client);
    if (status == noErr)
    {
        // the bitrate is the converter's; ExtAudioFile picks the change up when its converter configuration is reset
        AudioConverterRef converter = nullptr;
        UInt32 size = sizeof (converter);
        if (ExtAudioFileGetProperty (file, kExtAudioFileProperty_AudioConverter, &size, &converter) == noErr && converter != nullptr)
        {
            UInt32 bitrate = (UInt32) kbps * 1000u;
            AudioConverterSetProperty (converter, kAudioConverterEncodeBitRate, sizeof (bitrate), &bitrate);
            CFArrayRef config = nullptr;
            ExtAudioFileSetProperty (file, kExtAudioFileProperty_ConverterConfig, sizeof (config), &config);
        }
    }
    if (status != noErr)
    {
        ExtAudioFileDispose (file);
        error = failed ("the encoder's input format", status);
        return nullptr;
    }

    return std::make_unique<FileWriter> (file, channels);
}

bool encode (const std::string& utf8Path, const float* left, const float* right, long long frames, int channels, int sampleRate,
             int kbps, std::string& error)
{
    if (right == nullptr)
        right = left;
    if (frames <= 0 || left == nullptr)
    {
        error = "M4A export: nothing to write";
        return false;
    }
    const auto writer = openWriter (utf8Path, channels, sampleRate, kbps, error);
    if (writer == nullptr)
        return false;
    constexpr long long block = 8192;
    for (long long done = 0; done < frames; done += block)
        if (! writer->write (left + done, right + done, (int) std::min (block, frames - done), error))
            return false;
    return writer->finish (error);
}
} // namespace lynx::aac

#endif
