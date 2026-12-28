// libFuzzer: LYNX's small audio-file header scans (round 196t, QUEUE-0.1.37 line 74: not fuzzed before). Each one reads
// only a file's chunks or head, not its audio, and walks them in a loop of its own:
//   0 AIFF / AIFC markers (MARK, INST loops: audioedit::decodeAiffMarkers), the Audio editor and the sample browser
//   1 FLAC cue sheet (audioedit::decodeFlacCues)
//   2 the tags + marks of WAV / AIFF / FLAC files (audiotags::read), kept by Convert and the exports
//   3 a sampler zone's file on disk (msimport::probeSampleFormat: WAV / RF64, NCW, AIFF), the sampler import
//   4 FL's sampler cue points (wavCuePoints: Slicex / Fruity Slicer / DirectWave cues)
//   5 the Convolver's impulse files (convolver::decodeAudio: PCM 8-32, float 32 / 64, extensible, WavPack) and Hybrid's
//     (alsdev::decodeImpulse: + AIFF / AIFC)
//   6 the take repair after a crash and the take reader (takes::repairWav, takes::readWav) on a file in memory (memfd)
// The first byte picks the reader. See FuzzCommon.h for the policy.
#include "FuzzCommon.h"

#include "core/AlsDevices.h"
#include "core/AudioEdit.h"
#include "core/AudioTags.h"
#include "core/ConvolverFx.h"
#include "core/FlSamplers.h"
#include "core/SamplerImport.h"
#include "core/TakeRecording.h"

#include <algorithm>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>

namespace
{
lynx::soundstream::Input inMemory (const std::uint8_t* data, std::size_t size)
{
    lynx::soundstream::Input in;
    in.size = size;
    in.read = [data, size] (std::uint64_t at, void* into, std::size_t bytes) -> std::size_t {
        if (at >= size)
            return 0;
        const auto n = (std::size_t) std::min<std::uint64_t> (bytes, size - at);
        if (n > 0) // (run 52212675630: a read of 0 bytes into an empty buffer's null pointer, the harness's own fault)
            std::memcpy (into, data + at, n);
        return n;
    };
    return in;
}

// the takes' readers open a path: a file in memory, opened again by its /proc name, rewritten for each input
void takeFile (const std::uint8_t* data, std::size_t size)
{
    static const int fd = memfd_create ("lynx-fuzz-take", 0);
    if (fd < 0 || ftruncate (fd, 0) != 0 || pwrite (fd, data, size, 0) != (ssize_t) size)
        return;
    const auto path = "/proc/self/fd/" + std::to_string (fd);
    std::int64_t frames = 0;
    bool changed = false;
    if (lynx::takes::repairWav (path, &frames, &changed))
    {
        std::vector<std::vector<float>> channels;
        double rate = 0.0;
        (void) lynx::takes::readWav (path, channels, &rate);
    }
}
} // namespace

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    if (size < 1)
        return 0;
    const auto kind = data[0] % 7;
    ++data, --size;
    try
    {
        switch (kind)
        {
            case 0: (void) audioedit::decodeAiffMarkers (data, size, 1 << 20); break;
            case 1: (void) audioedit::decodeFlacCues (data, size, 1 << 20); break;
            case 2: (void) audiotags::read (inMemory (data, size)); break;
            case 3:
            {
                msimport::Zone zone;
                (void) msimport::probeSampleFormat (fuzz::bytes (data, std::min<std::size_t> (size, 4096)), size, zone);
                break;
            }
            case 4:
            {
                std::int64_t frames = 0;
                (void) wavCuePoints (fuzz::bytes (data, size), frames);
                break;
            }
            case 5:
            {
                const auto b = fuzz::bytes (data, size);
                (void) convolver::decodeAudio (b);
                (void) alsdev::decodeImpulse (b);
                break;
            }
            default: takeFile (data, size); break;
        }
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
