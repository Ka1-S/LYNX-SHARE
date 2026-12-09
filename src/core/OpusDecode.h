#pragma once

// Round 190xc (0.1.35 "Get from a link", follow-up of 190xa): LYNX's own reader for Opus and WebM audio, so the pages
// the downloader brings as Opus / WebM need no ffmpeg on any OS.
//
// - Ogg Opus (.opus, also Opus in .ogg / .oga; RFC 7845): the first Opus logical stream of the file (other streams in it
//   are ignored), its pre-skip removed, its end trimmed to the last page's granule position, its output gain applied.
// - WebM / Matroska audio (.webm, .weba, .mka; also .mkv): the first audio track whose codec is Opus (A_OPUS: OpusHead in
//   CodecPrivate, CodecDelay / pre-skip removed, DiscardPadding trimmed) or Vorbis (A_VORBIS: the three Xiph-laced
//   headers in CodecPrivate); SimpleBlocks and BlockGroups, all three lacings, clusters of unknown size; a track with
//   content encodings (compression, encryption) is refused. Files with a video track are "video" for the rest of LYNX
//   (core/VideoTrack.h): `audioOnly` tells them apart.
//
// Opus is decoded with libopus 1.5.2 (third_party/opus, BSD) at 48 kHz; Vorbis with LYNX's libvorbis
// (third_party/vorbis). Everything is decoded up front into float channels, like the MP3 and FL-Ogg readers.
//
// Hostile input: every length is checked against the bytes there are, every loop advances, a damaged packet is skipped,
// at most 8 channels, and the decoded audio is capped (`maxSamples` floats over all channels, 2 GiB by default) so a
// small file can't ask for unbounded memory (tests/Opus190xcTests.inc: truncated and corrupted files under a 4 GB cap).

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lynx::opusdecode
{
struct Decoded
{
    int sampleRate = 0;
    int channels = 0;
    std::vector<std::vector<float>> data; // one vector per channel, all the same length
    std::string codec;                    // "opus" or "vorbis"
    std::string container;                // "ogg" or "matroska"
};

enum class Container
{
    none,
    oggOpus,  // an Ogg file whose first stream (or one of its first streams) is Opus
    matroska  // an EBML file (WebM / Matroska)
};
// What the first bytes say (64 KB are plenty)
Container sniff (const std::uint8_t* bytes, std::size_t size);

// The tracks of a WebM / Matroska file, read from its first bytes (the Tracks element comes before the first cluster in
// the files muxers write)
struct Probe
{
    bool matroska = false; // an EBML header and a segment
    bool tracksRead = false;
    int audioTracks = 0, videoTracks = 0;
    std::string codec; // the first audio track LYNX decodes: "opus", "vorbis", or "" (none)
    int channels = 0;
    double sampleRate = 0.0;
};
Probe probeMatroska (const std::uint8_t* bytes, std::size_t size);
// A WebM / Matroska file with no video track and an audio track LYNX decodes
inline bool audioOnly (const Probe& p) { return p.matroska && p.tracksRead && p.videoTracks == 0 && ! p.codec.empty(); }

constexpr int maxChannels = 8;
constexpr std::size_t maxDecodedSamples = (std::size_t) 1 << 29; // floats over all channels (2 GiB of audio)

// Decodes an Ogg Opus or WebM / Matroska (Opus or Vorbis) file's whole bytes. False when nothing could be decoded; `why`
// (optional) then says why in English. A file that ends early (a cut download) gives what it holds.
bool decode (const std::uint8_t* bytes, std::size_t size, Decoded& out, std::string* why = nullptr, std::size_t maxSamples = maxDecodedSamples);

// --- test files (tests/Opus190xcTests.inc, --selftest "round190xc") ---------------------------------------------------------
// Writers for files the tests decode: the packets come from the caller (libopus' encoder in the tests, JUCE's Vorbis
// encoder in the app's check). Not used by LYNX itself.
namespace testfiles
{
// An OpusHead (channel mapping family 0: 1 or 2 channels)
std::vector<std::uint8_t> opusHead (int channels, int preSkip, int inputRate = 48000, int gainQ8 = 0);
// Three Vorbis headers as Matroska's CodecPrivate (Xiph lacing)
std::vector<std::uint8_t> xiphLaced (const std::vector<std::vector<std::uint8_t>>& headers);
// Ogg Opus: the header pages, then the packets (`frames[i]` 48 kHz frames each) on pages of up to `packetsPerPage`; the
// last page's granule position = preSkip + validFrames (the end trim)
std::vector<std::uint8_t> oggOpus (const std::vector<std::vector<std::uint8_t>>& packets, const std::vector<int>& frames, int channels,
                                   int preSkip, std::uint64_t validFrames, int gainQ8 = 0, int packetsPerPage = 25);
struct Track
{
    std::string codecId = "A_OPUS"; // or "A_VORBIS"
    std::vector<std::uint8_t> codecPrivate;
    int channels = 2;
    double sampleRate = 48000.0;
    std::uint64_t codecDelayNs = 0;
    std::vector<std::vector<std::uint8_t>> packets;
    std::int64_t lastDiscardPaddingNs = 0; // the last packet's DiscardPadding (a BlockGroup), 0 = none
};
struct Layout
{
    std::string docType = "webm";
    int lacing = 0;               // 0 none, 1 Xiph, 2 fixed (packets of one size only), 3 EBML; 4 packets per laced block
    bool unknownSizeClusters = false;
    bool unknownSizeSegment = false;
    bool videoTrackFirst = false; // a VP9 track (number 1) before the audio
    int packetsPerCluster = 40;
};
std::vector<std::uint8_t> matroska (const Track& track, const Layout& layout = {});
// The packets of an Ogg file's first logical stream (an Ogg Vorbis file's three headers, then its audio)
std::vector<std::vector<std::uint8_t>> oggPackets (const std::uint8_t* bytes, std::size_t size);
} // namespace testfiles
} // namespace lynx::opusdecode
