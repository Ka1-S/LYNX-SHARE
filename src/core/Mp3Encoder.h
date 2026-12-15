#pragma once

// MP3 encoding for Export (constant bitrate, or (round 190yw) LAME's variable bitrate; LAME 3.100's libmp3lame,
// third_party/lame, LGPL). No JUCE.

#include <cstdint>
#include <string>
#include <vector>

namespace lynx
{
class Mp3Encoder
{
public:
    Mp3Encoder() = default;
    ~Mp3Encoder();
    Mp3Encoder (const Mp3Encoder&) = delete;
    Mp3Encoder& operator= (const Mp3Encoder&) = delete;

    // `inputRate`: the rendered audio's rate; `outputRate`: 32000/44100/48000 (LAME resamples when they differ).
    // `title`/`artist` go into an ID3 tag. False (with `error`) when LAME refuses them.
    // `vbrQuality` (round 190yw, G-audioExport:3.0): −1 = constant bitrate `kbps` (as before); 0..9 = variable bitrate
    // (lame_set_VBR vbr_default, lame_set_VBR_quality q: LAME's -V0 best .. -V9 smallest; `kbps` is not used). The Xing /
    // LAME tag finish() writes then holds the frame count and seek table players need for a VBR file.
    bool open (int inputRate, int outputRate, int channels, int kbps, std::string& error,
               const std::string& title = {}, const std::string& artist = {}, int vbrQuality = -1);

    // Encodes `n` frames (float, ±1 full scale; `right` ignored for mono) and appends the MP3 bytes to `out`.
    bool encode (const float* left, const float* right, int n, std::vector<std::uint8_t>& out);
    // Flushes the last frames, and writes the LAME tag (delay, padding, length) over the first frame: `out` must hold the
    // whole stream from its first byte (round 190wx).
    bool finish (std::vector<std::uint8_t>& out);

private:
    void* handle = nullptr; // lame_t
    int channels = 2;
};

// Parses MP3 frame headers in `bytes` (after an optional ID3v2 tag): the number of frames found in a row, their
// bitrate (kbps, 0 when they differ) and sample rate. For tests and diagnostics.
struct Mp3Scan
{
    int frames = 0, kbps = 0, sampleRate = 0, channels = 0;
};
Mp3Scan scanMp3 (const std::vector<std::uint8_t>& bytes);
} // namespace lynx
