#pragma once

// Round 190tg (0.1.33, QUEUE item 85): the integrity check of LYNX's disk caches.
//
// Round 190sm found one flipped bit (faulty RAM) in a cached stretch file (.str, 4.9 MB, byte 448046, bit 6): every later
// render that read it was wrong until the cache was cleared. A cache file that LYNX reads back as DATA (what plays, or what
// a choice is made from) now carries an XXH3-64 hash of its content (third_party/xxhash, BSD-2-Clause), checked on every
// read. A file that fails it (a changed byte, a file cut short, an older LYNX's file without the hash) is deleted, made
// again from its source, and one line is logged ("cache file X failed its check (why) and was rebuilt").
//
// Which caches (the inventory is in docs and in the round's HANDOFF):
//   - binary audio caches: the time-stretched copies (*.str, StretchHeader below) and the decoded long samples
//     (*.L.pcm / *.R.pcm, PcmHeader below), both memory-mapped by engine/SampleLibrary;
//   - text caches that decide behaviour: FL's plugin database cache, the SoundFont preset index, the loop analysis
//     results (sealText / unsealText: a last line with the hash);
//   - a video's sound track (a WAV that must stay a WAV): a sidecar file with the hash (sidecarText / sidecarMatches).
// Picture-only caches (waveform peaks, plugin thumbnails) are not checked: a damaged one draws wrong, it never sounds wrong.
//
// What it cannot catch: a bit that flips in RAM while the data is being computed (before its hash exists). The stretched
// copies are hashed right when they are made, before they wait in memory for the background writer.
//
// No JUCE here (core, tests in tests/CacheCheck190tgTests.inc). Thread-safe.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>

namespace lynx::cachecheck
{
// XXH3-64 of a block (seed 0)
std::uint64_t hash (const void* data, std::size_t bytes) noexcept;

// XXH3-64 over several blocks, the same value as hash() of their concatenation
class Hasher
{
public:
    Hasher();
    ~Hasher();
    Hasher (const Hasher&) = delete;
    Hasher& operator= (const Hasher&) = delete;
    void add (const void* data, std::size_t bytes) noexcept;
    std::uint64_t value() const noexcept;

private:
    struct State;
    std::unique_ptr<State> state;
};

// Why a file failed (the log line's words)
enum class Verdict
{
    ok,
    oldFormat,  // an older LYNX's file (no hash): made again once
    truncated,  // shorter (or longer) than its header says
    mismatch,   // the hash differs: a byte changed
    unreadable, // not a cache file of this kind at all
};
const char* describe (Verdict v) noexcept;

// --- the log --------------------------------------------------------------------------------------------------------
// One line per file that failed its check: "cache file <path> failed its check (<why>) and was rebuilt". Written to
// stderr and, once the app named one (setLogFile), appended to that file (kept under 64 KB, the newest lines).
void setLogFile (const std::string& path);
void reportRebuilt (const std::string& file, Verdict why);
// A file found damaged later (the decoded samples' check after the open) and what was done:
// "cache file <path> was damaged (<why>); <outcome>"
void reportDamaged (const std::string& file, Verdict why, const std::string& outcome);
// How many files failed since start (the self-test counts them)
int rebuiltCount() noexcept;
std::string lastReport();

// --- the time-stretched copies (*.str) -----------------------------------------------------------------------------
// Version 2 (round 190tg), 64 bytes, then the float32 samples (one channel, or left then right):
//   0  "LYNXSTR2"   8  sample rate (double)   16  frames (int64)   24  channels (int32: 1, 2, or -2 = stereo, both
//   channels the same samples, one stored)   28  0 (int32)   32  XXH3-64 of the 64 header bytes with this field 0, then
//   the samples   40..63  0
// Version 1 (rounds 165i..190tf) was 32 bytes, "LYNXSTR1", no hash: read as oldFormat.
namespace str
{
constexpr char magic[8] = { 'L', 'Y', 'N', 'X', 'S', 'T', 'R', '2' };
constexpr char magicV1[8] = { 'L', 'Y', 'N', 'X', 'S', 'T', 'R', '1' };
constexpr std::size_t headerBytes = 64;
constexpr std::int32_t stereoSame = -2;

struct Info
{
    double sampleRate = 0.0;
    std::int64_t frames = 0;
    std::int32_t channels = 0;
    std::size_t storedChannels() const noexcept { return channels == stereoSame ? 1 : (std::size_t) channels; }
    std::uint64_t payloadBytes() const noexcept { return (std::uint64_t) frames * storedChannels() * sizeof (float); }
};

// The header for these samples (`left` and, for channels 2, `right`; frames floats each), its hash filled in
void makeHeader (char* header, const Info& info, const float* left, const float* right) noexcept;
// The header's fields alone (magic, a sane shape); `fileBytes` the file's size: truncated when it doesn't fit
Verdict readHeader (const void* header, std::size_t available, std::uint64_t fileBytes, Info& info) noexcept;
// The whole file in memory (mapped or read): header and hash
Verdict verify (const void* file, std::size_t bytes, Info& info) noexcept;
} // namespace str

// --- the decoded long samples (*.L.pcm / *.R.pcm, one channel per file) ---------------------------------------------
// Version 2 (round 190tg), 32 bytes as version 1 so the samples stay where they were:
//   0  "LYNXPCM2"   8  sample rate (double)   16  frames (int64)   24  XXH3-64 of bytes 0..23, then the samples
// Version 1 ("LYNXPCM1", 24..31 = 0): oldFormat.
namespace pcm
{
constexpr char magic[8] = { 'L', 'Y', 'N', 'X', 'P', 'C', 'M', '2' };
constexpr char magicV1[8] = { 'L', 'Y', 'N', 'X', 'P', 'C', 'M', '1' };
constexpr std::size_t headerBytes = 32;
constexpr std::size_t hashOffset = 24;

// The first 24 bytes (the hash is written at hashOffset when the samples are all written)
void makeHeaderStart (char* header, double sampleRate, std::int64_t frames) noexcept;
// The whole file in memory: magic, rate and frames as expected, size, hash (`content` false: all but the hash, for a file
// this process has just written from the hashed samples)
Verdict verify (const void* file, std::size_t bytes, double sampleRate, std::int64_t frames, bool content = true) noexcept;
} // namespace pcm

// --- text caches ----------------------------------------------------------------------------------------------------
// `body` plus a last line "lynx-cache-check xxh3 <16 hex digits>\n" (the hash of body). A reader that predates the line
// sees one line it does not know (the loop analysis and the SoundFont index skip it; FL's database cache is refused and
// made again, as before).
std::string sealText (std::string_view body);
// The body when the last line is there and matches (ok); oldFormat when there is no such line (also a file cut short)
Verdict unsealText (std::string_view text, std::string_view& body);

// --- a sidecar for a file that must keep its own format (a video's sound track WAV) ----------------------------------
// "lynx-cache-check xxh3 <hex> <size>\n"
std::string sidecarText (const void* data, std::size_t bytes);
Verdict sidecarMatches (std::string_view sidecar, const void* data, std::size_t bytes);
} // namespace lynx::cachecheck
