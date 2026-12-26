#pragma once

// Round 193c (issue #548): the formats LYNX decodes with its own code (MP3, Ogg Vorbis, FL's Ogg-in-WAV, Ogg Opus,
// WavPack), read a piece at a time, so converting a file of several hours needs no more memory than a short one. The
// decoders a project's samples use (core/Mp3Decoder.h, OggVorbis.h, OpusDecode.h, WavPack.h) hold the whole sound and are
// not touched; these give the same samples (tests/Convert193cTests.inc compares them). An MP3 starts and ends where the
// original did (Timing::gapless). No JUCE.

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace lynx::soundstream
{
// A file (or bytes in memory): `read` copies up to `bytes` from `position` and returns how many it got
struct Input
{
    std::uint64_t size = 0;
    std::function<std::size_t (std::uint64_t position, void* into, std::size_t bytes)> read;
};

using Channels = std::vector<std::vector<float>>; // one vector per channel, all the same length

class Stream
{
public:
    virtual ~Stream() = default;
    // Appends the next frames to `out` (sized to `channels`). False: the sound is over (nothing was appended).
    virtual bool read (Channels& out) = 0;

    int sampleRate = 0, channels = 0;
    int bits = 0;              // the file's own whole-number samples (WavPack 8..32); 0: decoded from a lossy format, or float
    bool floating = false;     // WavPack with float samples
    std::int64_t frames = -1;  // the length the file states, for a progress bar; -1: not known
    std::uint64_t at = 0;      // how far into the file the reading is (bytes)
    bool damaged = false;      // something in the file could not be read and was left out, or it ends too early
};

// nullptr: not such a file, or one this reader does not take (the caller has others)
std::unique_ptr<Stream> openMp3 (Input);     // core/Mp3Decoder.cpp (minimp3 lives there)
std::unique_ptr<Stream> openVorbis (Input);  // .ogg and FL's Ogg-in-WAV; mono and stereo
std::unique_ptr<Stream> openOpus (Input);    // .opus; up to 8 channels
std::unique_ptr<Stream> openWavPack (Input); // .wv; every channel
} // namespace lynx::soundstream
