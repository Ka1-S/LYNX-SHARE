#pragma once

// FLAC for the tools and tests (round 190wp). The app reads FLAC with JUCE's reader; renderwav and the parity tools read
// samples through WavReader.h, which had no FLAC, so FL's factory kits with .flac samples (FPC's Jayce Lewis kits)
// rendered silent in the audit (W1 A-FPC) while the app played them. dr_flac (third_party/ysfx/thirdparty/dr_libs,
// public domain / MIT-0), compiled into each tool that includes this (its functions are static).

#include <cstdint>
#include <cstring>
#include <vector>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wconversion"
#endif
#if ! defined(DR_FLAC_IMPLEMENTATION)
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DRFLAC_API static
#define DRFLAC_PRIVATE static
#include "../third_party/ysfx/thirdparty/dr_libs/dr_flac.h"
#endif
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace lynx::tools
{
inline bool looksLikeFlac (const std::uint8_t* data, std::size_t size) noexcept
{
    return data != nullptr && size >= 4 && std::memcmp (data, "fLaC", 4) == 0;
}

// the whole stream as planar floats (−1..1); false if it is not FLAC
inline bool decodeFlac (const std::uint8_t* data, std::size_t size, std::vector<std::vector<float>>& channels, double& sampleRate)
{
    if (! looksLikeFlac (data, size))
        return false;
    unsigned int count = 0, rate = 0;
    drflac_uint64 frames = 0;
    float* pcm = drflac_open_memory_and_read_pcm_frames_f32 (data, size, &count, &rate, &frames, nullptr);
    if (pcm == nullptr)
        return false;
    const auto ok = count > 0 && rate > 0 && frames > 0;
    if (ok)
    {
        sampleRate = (double) rate;
        channels.assign (count, std::vector<float> ((std::size_t) frames));
        for (std::size_t i = 0; i < (std::size_t) frames; ++i)
            for (unsigned int c = 0; c < count; ++c)
                channels[c][i] = pcm[i * count + c];
    }
    drflac_free (pcm, nullptr);
    return ok;
}
} // namespace lynx::tools
