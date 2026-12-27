#pragma once

// Audio recording from hardware inputs, the parts that need no audio device (round 163, docs/analise/REA_rodada163c.md):
//   - where a recorded take lands on the Playlist, to the sample (latency compensation: driver-reported or measured
//     round trip, a manual offset and the plugin delay compensation the Master output had while recording);
//   - the latency "ping": clicks out, found again on an input through a loopback (cable or virtual), the round trip;
//   - the take stream: a lock-free ring the audio thread fills and a writer thread drains, which never loses the
//     timeline (an overflow becomes silence of the same length at the same place, counted);
//   - a WAV file written so a crash loses at most the last second (the header is rewritten every second) and the
//     repair of a WAV left behind by a crash.

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "core/Pdc.h"
#include "core/Recorder.h"
#include "core/WriteBlock.h"

namespace lynx::takes
{
// --- latency compensation -----------------------------------------------------------------------------------------

// What delays a recorded sample from the moment its sound played. `measured` is a round trip measured with the ping
// (outputs -> inputs, as the audio callback sees it), -1 when there is none for this device setup: then the driver's
// reported input + output latencies stand in. `manual` is the user's fine adjust (may be negative). `pdc` = the
// plugin delay compensation of the Master output (the song is heard that much later than it is scheduled).
struct Latency
{
    int driverInput = 0, driverOutput = 0;
    int measured = -1;
    int manual = 0;
    int pdc = 0;

    int roundTrip() const noexcept { return measured >= 0 ? measured : driverInput + driverOutput; }
    int total() const noexcept { return roundTrip() + manual + pdc; }
};

// FL's Mixer › Disk recording › "Latency compensation" (RecLatCompMenu, on by default; round 190dx, FLEngine 2026
// FUN_0126c040: at record start the take offset is "switch on ? the latency : 0"): with it off a take lands where its
// first sample arrived, nothing is moved (round trip, manual fine adjust and PDC all left out).
inline int compensation (const Latency& latency, bool on) noexcept { return on ? latency.total() : 0; }

// Key of a device setup a measurement belongs to ("type|device|input|rate|block"): another driver, device, rate or
// buffer size has another round trip.
std::string setupKey (const std::string& type, const std::string& output, const std::string& input, double sampleRate, int block);

// --- placement ------------------------------------------------------------------------------------------------------

// A recorded take on the song timeline. `firstTick` = transport position of the take's first sample as the audio
// callback saw it (the start of the block it arrived in, fractional ticks), `takeTicks` = the ticks the transport
// moved while it recorded (the sum over blocks, not wrapped by a loop), `ticksPerSample` at that tempo, `latency` =
// Latency::total(). The clip starts on a whole tick; the source offset keeps the rest so the take's samples sit where
// they were played to the sample (offset + offsetFraction are the ticks of audio skipped at the clip start).
struct Placement
{
    std::int64_t start = 0, length = 0, offset = 0;
    float offsetFraction = 0.0f;
    double exactStart = 0.0; // song tick of the take's first sample (may be negative)
    double ticks = 0.0;      // the take's length in ticks (takeTicks)
    double latencyTicks = 0.0; // the compensation in ticks (firstTick = exactStart + latencyTicks)
    bool valid() const noexcept { return length > 0; }
};
Placement place (double firstTick, double takeTicks, double ticksPerSample, int latency);

// The parts of a placed take inside punch ranges (each with its own source offset; the fraction stays).
struct Part
{
    std::int64_t start = 0, length = 0, offset = 0;
    float offsetFraction = 0.0f;
};
std::vector<Part> punch (const Placement& p, const std::vector<PunchRange>& ranges);

// Loop recording: a take recorded while the transport looped over [loopStart, loopEnd) is cut into one part per pass
// (the first pass may start before the loop: pre-roll, which is left out). `wraps` = where the transport jumped back
// to loopStart, in ticks of the take from its first sample (frames * ticksPerSample, as the audio thread saw them;
// empty: computed for an exact loop length). Each part is in song ticks with its source offset. Passes shorter than
// `minimum` ticks (a pass stopped right away) are dropped, except a lone one.
std::vector<Part> loopPasses (const Placement& p, std::int64_t loopStart, std::int64_t loopEnd, std::int64_t minimum = 0,
                              std::vector<double> wraps = {});
// The same when the loop region moved during the take (round 192e: Ctrl+B in the Playlist, or a region drawn behind the
// playhead that waits for the end of the recording): wrap k went back to `landed[k]`, the loop's start at that moment. The
// first part is the take from its start on, whatever lies before the region now.
std::vector<Part> movedLoopPasses (const Placement& p, const std::vector<double>& wraps, const std::vector<double>& landed, std::int64_t minimum = 0);
// What of these parts lies in the range (round 192e: a punch or pre-roll take the user jumped in: movedLoopPasses with the jumps).
std::vector<Part> within (const std::vector<Part>& parts, const PunchRange& range);

// The Playlist track a take recorded through mixer insert `insert` goes to: the first audio track linked to that insert
// (Playlist track mode "audio", REA round 146a) that is free over [start, end); else a new track after the last one
// used. Then linkTakeTrack() links a fresh track to the insert, so the next take of that insert lands there too. With
// LYNX's "Link Playlist tracks to mixer tracks" on (round 190gz), insert N's take goes to Track N while that track is
// unassigned and empty (autolink::pairedTakeTrack), before the new track after the last one.
int takeTrack (const Song& song, int insert, std::int64_t start, std::int64_t end);
void linkTakeTrack (Song& song, int track, int insert);

// FL 2026 (FLEngine's take finish, FUN_012aa880; docs/analise/REA_rodada190ev.md §2): the mixer insert that plays the
// clip of a take recorded on insert `recordedOn` at the "Record" position `point`. The recording insert itself when it
// records its external input only, or when a Playlist audio track is linked to it; otherwise the take already holds the
// insert's own processing (Post EQ, FL's default, and every other position after the input), so the clip goes where the
// insert goes: the lowest-numbered insert it is routed to (Master, 0, first), Master when it goes nowhere. Never a new
// insert. -1 (a new free insert) only for a take of no insert (Settings' "Record input audio" without armed inserts).
// LYNX's link switch (round 190gz): an insert whose own track will take the take (autolink::pairedTakeTrack) counts as
// linked: the recording insert.
int playbackInsert (const Song& song, int recordedOn, RecordSource point);

// Round 190ub (issue #371, FL 2026 live check docs/analise/REA_rodada190ub.md): an armed insert records at its "Record"
// position. "External input only" records the device input, so it needs one; every other position taps the insert
// (FL's default Post EQ: the audio routed into it — samples, generators, other inserts — plus its input when one is
// chosen) and records with no input device at all. An insert with an input chosen uses the device either way.
constexpr bool takeNeedsInput (RecordSource point, bool hasInput) noexcept { return point == RecordSource::externalInput || hasInput; }

// Whether insert `track`, armed, would record nothing: no input chosen and either "External input only" or nothing feeding
// it (no channel, no route or send from another insert, no Fruity Send / slot output aimed at it). The Mixer's input box
// says so (round 190ir); an insert that only gets routed audio records it (round 190ub).
bool armedRecordsNothing (const Song& song, int track);

// The samples a take tapped inside insert `track` is placed back by: what the tap holds was made inside LYNX at the song
// position minus the delay compensation of what feeds the insert (PdcPlan::inAlign; the slots' latency up to the tap is
// dropped from the take's start, Take::skip). No round trip and no manual offset: those are the device input's. With
// FL's "Latency compensation" off a take is not moved at all (round 190dx).
inline int tapLatency (const PdcPlan& plan, int track, bool compensation) noexcept
{
    if (! compensation || track < 0 || (std::size_t) track >= plan.inAlign.size())
        return 0;
    return std::max (0, plan.inAlign[(std::size_t) track]);
}

// Puts recorded takes on the Playlist: one audio channel per file (through its insert; -1 = a new free insert) and a
// clip per part. Loop passes land as FL 26 leaves them (observed, REA round 177c): one track per pass, each on the next track
// with no clip in its range. The first keeps what it was, usually the header of a new open group; the others join it
// (TakeOptions::groupPasses) and take its name and colour (TakeOptions::namePasses; no name = "Track N"). With Blend off
// every pass is muted, with Blend on every pass plays.
// Comping is a later, explicit step (comp::compTakes).
struct TakeFile
{
    std::string path, name;
    int insert = -1;     // the insert the clip plays through (Master = 0; -1 = a new free insert)
    int recordedOn = -1; // the insert that recorded it (-1 = `insert`): its Playlist audio track holds the clip, and the
                         // clip's track is linked to it only when the clip plays through it (round 190ev)
};
struct TakeOptions
{
    bool loopRecord = false;    // recorded with Loop record on, over a loop region: a lone pass follows `blend` too
    bool blend = false;         // "Blend recorded notes"
    // LYNX's own option (round 163's result): the last pass on top, playing, the earlier ones muted below it, newest
    // first, folded
    bool lastPassPlays = false;
    // FL's Mixer › Disk recording › "Group loop recorded takes" and "Auto name playlist tracks" (both on in FL 2026,
    // REA round 190xr: the take's flags 0x04 / 0x10, set only in Song mode with "Auto-create audio clip" on, are read
    // when a later pass starts: 0x04 marks its track grouped, 0x10 copies the first pass's track name and colour onto
    // it, FUN_012aac70 / FUN_012e60f0). Off, the passes still land one per track, ungrouped and keeping their names.
    bool groupPasses = true;
    bool namePasses = true;
};
void placeTakeClips (Song& song, const std::vector<TakeFile>& files, const std::vector<Part>& parts, TakeOptions options = {});

// Comping (round 163): the comp track of a take lane = the header of its group, when that is a comp track or has round
// 163's shape: the header plays and everything under it is muted (-1: the track is not a lane). promoteTake() puts [from, to) of audio clip `clipIndex` (a lane's take) on `compTrack`, replacing
// what plays there in that range (the comp's clips are split at the range's edges); the promoted piece plays, with
// short fades where it was cut out of the take. The range is clamped to the clip. Returns false when nothing changed.
int compTrackOf (const Song& song, int track);
constexpr std::int64_t compFadeTicks = 8; // ~4 ms at 120 bpm: no click where a comp switches takes
bool promoteTake (Song& song, int clipIndex, int compTrack, std::int64_t from, std::int64_t to);

// --- latency ping ---------------------------------------------------------------------------------------------------

// Writes a click every `period` samples on the outputs and finds it again on one input. The delay of each click is
// counted from the output sample it was written at to the input sample its peak came back at, in the callback's
// samples: what a recording has to be moved back by. Real-time safe (no allocation after start()).
// Round 190zn (190zm finding 2: a loopback that returns -88 dB of what is played, an interface's headphone out at its
// lowest, hides every click under the input's noise): when too few clicks come back, a noise follows (a +-level
// sequence of `noiseSeconds`, noiseSign) and the round trip is the lag where the input correlates best with it — about
// 50 dB of processing gain over 3 s, so even that loopback is found (190zm: 18 dB or more above any other lag).
class LatencyPing
{
public:
    enum class Method
    {
        clicks,
        noise
    };
    struct Result
    {
        bool ok = false;
        int samples = 0;       // median round trip
        int spread = 0;        // max - min of the clicks found
        int found = 0, sent = 0;
        float peak = 0.0f;     // level the clicks came back at (0..1); the noise's loop gain (0..1)
        float noise = 0.0f;    // input level between clicks
        std::string problem;   // why not ok ("no signal", "unstable", ...)
        Method method = Method::clicks;
        float marginDb = 0.0f; // the noise: how far the best lag stands above any other (more than 8 lags away)
    };

    // `clicks` clicks, one every `period` samples (the first after one period); the click is a short band-limited
    // pulse of `level`. `noiseSeconds` > 0 (at `sampleRate`): the noise follows when the clicks are not found, at
    // `noiseLevel`, listened for up to `maxLagSeconds` after it.
    void start (int clicks = 8, int period = 12000, float level = 0.5f, double noiseSeconds = 0.0, double sampleRate = 48000.0,
                float noiseLevel = 0.25f, double maxLagSeconds = 0.5);
    void cancel() noexcept { running.store (false); }
    bool isRunning() const noexcept { return running.load (std::memory_order_acquire); }
    // the clicks did not come back: the noise plays now (UI: "measuring with noise")
    bool playingNoise() const noexcept { return noisePhase.load (std::memory_order_acquire); }

    // audio thread: `in` = the input listened to (may be null), the click is added on `outs` (null entries skipped)
    void process (const float* in, float* const* outs, int numOuts, int n) noexcept;

    // after isRunning() turned false
    Result result() const;

    static constexpr int maxClicks = 32;

private:
    std::atomic<bool> running { false };
    int clicks = 8, period = 12000;
    float level = 0.5f;
    std::int64_t position = 0;
    int sent = 0;
    std::int64_t lastClick = -1; // output sample of the click being listened for
    float best = 0.0f;
    std::int64_t bestAt = -1;
    std::array<int, maxClicks> delays {};
    std::array<float, maxClicks> peaks {};
    int found = 0;
    double noiseSum = 0.0;
    std::int64_t noiseCount = 0;
    // (round 190zn) the noise: plays from `noiseFrom` for `noiseLength` samples, the input kept in `noiseRec` (allocated
    // by start) for that and `noiseLag` more
    std::atomic<bool> noisePhase { false };
    bool noiseDone = false;
    float noiseLevel = 0.25f;
    std::int64_t noiseFrom = -1, noiseLength = 0, noiseLag = 0;
    std::vector<float> noiseRec;
};

// The +-1 sequence the noise plays (an integer hash of its sample index: any stretch of it can be made again).
inline float noiseSign (std::int64_t n) noexcept
{
    auto x = (std::uint64_t) n * 0x9E3779B97F4A7C15ull;
    x ^= x >> 29;
    x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 32;
    return (x & 1u) != 0 ? 1.0f : -1.0f;
}

// Round 190zn: the lag (0 .. maxLag-1) at which `recorded` (recorded[k + lag] ~ gain * reference[k]) holds `reference`
// best, by FFT cross-correlation; `marginDb` = |best| over the largest |c| more than 8 lags away; `gain` = c / energy
// of the reference (negative: the loop inverts). -1 when it can't be worked out.
int correlationLag (const float* recorded, std::int64_t recordedLength, const float* reference, std::int64_t referenceLength,
                    std::int64_t maxLag, float& marginDb, float& gain);


// --- take stream ----------------------------------------------------------------------------------------------------

// One take's samples between the audio thread (push) and the writer thread (pull), planar, 1 or 2 channels.
// When the writer falls behind and the ring is full, the frames that don't fit are counted as a gap at that place:
// pull() hands out that many zeros there, so the file keeps its length and every later sample its time.
class TakeStream
{
public:
    explicit TakeStream (int channels, int capacityFrames = 1 << 20);

    int channels() const noexcept { return numChannels; }

    // audio thread. `data[c]` for c < channels(). Never blocks or allocates.
    void push (const float* const* data, int n) noexcept;
    // audio thread: n frames of silence (an input channel that is not there this block)
    void pushSilence (int n) noexcept;

    // after the audio thread let go of this take (no more push): the frames it lost at the very end are handed out
    // by pull() too
    void finish() noexcept;

    // writer thread: up to `maxFrames` frames into out[c] (planar). Returns the frames written (0 = nothing yet).
    int pull (float* const* out, int maxFrames) noexcept;

    std::int64_t pushedFrames() const noexcept { return pushed.load (std::memory_order_acquire); } // incl. gaps
    std::int64_t lostFrames() const noexcept { return lost.load (std::memory_order_acquire); }       // turned to silence
    bool empty() const noexcept;

private:
    int numChannels;
    std::uint64_t capacity, mask;
    std::vector<float> ring; // [channel][capacity]
    std::atomic<std::uint64_t> writeIndex { 0 }, readIndex { 0 };
    // gaps: (ring position where the gap goes, frames); a small SPSC queue
    struct Gap
    {
        std::uint64_t at = 0;
        std::int64_t frames = 0;
    };
    static constexpr std::uint64_t maxGaps = 256;
    std::array<Gap, maxGaps> gaps {};
    std::atomic<std::uint64_t> gapWrite { 0 }, gapRead { 0 };
    std::int64_t pendingGap = 0;          // audio thread: frames lost not yet queued (queue was full)
    std::int64_t zerosLeft = 0;           // writer thread: zeros still to hand out for the current gap
    std::atomic<std::int64_t> finishedPending { 0 }; // lost at the end (finish())
    std::atomic<std::int64_t> pushed { 0 }, lost { 0 };
};

// --- WAV file -------------------------------------------------------------------------------------------------------

// (pcm16 since round 190bf: FL's Mixer › Disk recording › Format "16Bit int"; added last so saved values keep their meaning)
enum class SampleFormat : std::uint8_t { pcm24, float32, pcm16 };
constexpr int bytesPerSample (SampleFormat f) noexcept { return f == SampleFormat::pcm16 ? 2 : f == SampleFormat::pcm24 ? 3 : 4; }

// A WAV writer for takes: the header is valid from the start and rewritten with the current length every
// `syncSeconds` (and the file flushed to the system), so a crash of LYNX leaves a playable file missing at most that
// much.
// Round 190pz: the file is also made durable on the disk itself (fsync / _commit: what survives a power cut or a crash
// of the system), with a fresh header, every `durableSeconds` (≥ syncSeconds), starting `durablePhase` (0..1) of that
// period early. Until 0.1.31 every 1-second flush was durable: on Windows each _commit (FlushFileBuffers) took 2-17 ms
// on a SATA SSD and ~50 ms (up to 330 ms) on a hard disk, so 16 takes kept the one recording thread busy 28 % / 91 % of
// the time with stalls past 1 s (nativeperf_190pz/RECORDING.md), and a busier disk would fill the takes' rings. The
// engine gives its takes phases k / count, so their durable syncs come one at a time, not in one burst.
class WavTakeWriter
{
public:
    ~WavTakeWriter();
    bool open (const std::string& path, double sampleRate, int channels, SampleFormat format, double syncSeconds = 1.0,
               double durableSeconds = 5.0, double durablePhase = 0.0);
    bool write (const float* const* data, int n); // planar
    // Another sample format for a file opened but not written to yet (round 190bj, issue B3: the next take's files are
    // made when the previous take ends, with the format of that moment; a change made before its first sample now
    // reaches it). False once samples were written (the format then stays) or when no file is open.
    bool changeFormat (SampleFormat newFormat);
    SampleFormat sampleFormat() const noexcept { return format; }
    bool close();                                 // final header; the file is complete. Round 192e: when a write failed (the disk is
                                                  // full), the header is set to what the file holds
    void abandon();                               // tests: closes the file as a crash would leave it (no final header)
    bool isOpen() const noexcept { return file != nullptr; }
    std::int64_t frames() const noexcept { return written; }
    const std::string& error() const noexcept { return problem; }
    // round 191s: the system's error code of the failed open / write (core/WriteBlock.h), 0 when none
    writeblock::OsError osError() const noexcept { return systemError; }

private:
    bool writeHeader();
    std::FILE* file = nullptr;
    std::string name;    // the open file's path
    bool broken = false; // a write failed: `written` may count samples the C library had taken and then dropped
    int numChannels = 0;
    SampleFormat format = SampleFormat::pcm24;
    double rate = 48000.0;
    std::int64_t written = 0, sinceSync = 0, syncFrames = 48000;
    std::int64_t sinceDurable = 0, durableFrames = 5 * 48000; // (round 190pz)
    std::vector<unsigned char> buffer;
    std::string problem;
    writeblock::OsError systemError;
};

// A WAV whose header lengths don't match the file (left by a crash while recording): sets them from the file's size.
// Returns true when the file is now a valid WAV (it already was, or was repaired); `frames` = its length.
bool repairWav (const std::string& path, std::int64_t* frames = nullptr, bool* changed = nullptr);

// Reads a WAV written by WavTakeWriter (pcm24 / float32; tests and the recovery's checks). Planar.
bool readWav (const std::string& path, std::vector<std::vector<float>>& channels, double* sampleRate = nullptr);

// --- crash recovery journal -------------------------------------------------------------------------------------------

// What a take in progress needs to be placed again after a crash: written next to the WAV as "<file>.lynxrec" when
// its first sample arrives, removed when the take is finished normally.
// Why a kept take has nothing on the Playlist (round 192e): the recording ended before the part set for recording (punch, pre-roll,
// recording markers), began after it, never went through it, or is shorter than the delay it is placed earlier by
enum class Unplaced { unknown, before, after, outside, tooShort };
// `played`: where the whole recording was played
Unplaced whyUnplaced (const std::vector<Part>& played, const std::vector<PunchRange>& ranges);

struct Journal
{
    std::string wav;
    double firstTick = 0.0, ticksPerSample = 0.0, sampleRate = 0.0;
    int latency = 0;
    int insert = -1;       // mixer insert it plays through (Master = 0; -1 = a new one). Saved as "playsThrough"; the
                           // older key "insert" (0 = a new one) is still written and read
    int playlistTrack = -1;
    std::string project;   // project file (empty: unsaved)
    Unplaced unplaced = Unplaced::unknown; // (not in the file: what the message about a kept take says)
};
std::string journalText (const Journal& j);
bool parseJournal (const std::string& text, Journal& j);

// File names (round 163): "<Track>_Take<N>" ("Audio" when the insert has no name), with characters a file name can't
// hold replaced. The caller makes the name unique by raising N.
std::string takeName (const std::string& trackName, int take);

// Minutes of recording `bytesFree` holds for `channels` channels in total at `sampleRate` in `format`.
double minutesLeft (std::int64_t bytesFree, double sampleRate, int channels, SampleFormat format) noexcept;
} // namespace lynx::takes
