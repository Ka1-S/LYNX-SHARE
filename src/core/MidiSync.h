#pragma once

// MIDI synchronisation (REA round 165f, docs/analise/REA_rodada165f-midisync.md): FL Studio's Options › MIDI
// "Send master sync" (MIDI clock + Song Position Pointer, or MIDI Time Code at 24 / 25 / 30 / 29.97 fps, drop or
// non-drop) to an output and "External clock sync" (LYNX follows an incoming MIDI clock: tempo, Start / Continue /
// Stop, Song Position Pointer). Pure logic, no devices: the engine feeds blocks and incoming bytes, tests check it.
// Real-time safe: no allocation, no locks; fixed-capacity outputs.

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>

#include "core/LiveEventQueue.h"

namespace lynx::midisync
{
// FL's "Synchronization type" list (the order of its combo box, without the separator)
enum class SyncType
{
    midiClock,
    mtc24,
    mtc25,
    mtc30Drop,
    mtc30,
    mtc2997Drop,
    mtc2997
};
constexpr int syncTypeCount = 7;
const char* syncTypeKey (SyncType type) noexcept;     // stable name for the settings file ("clock", "mtc24", …)
SyncType syncTypeFromKey (const std::string& key) noexcept;
const char* syncTypeName (SyncType type) noexcept;    // English UI name, as FL's list

// --- MIDI Time Code ---------------------------------------------------------------------------------------------
struct MtcRate
{
    double fps = 25.0;   // real frames per second (29.97 = 30000 / 1001)
    int nominal = 25;    // frames counted per second in the labels (30 for 29.97)
    bool drop = false;   // drop-frame numbering (labels 0 and 1 skipped each minute except every 10th)
    int code = 1;        // the rate bits in the hours byte: 0 = 24, 1 = 25, 2 = 30 drop, 3 = 30
};
MtcRate mtcRate (SyncType type) noexcept;

struct Timecode
{
    int hours = 0, minutes = 0, seconds = 0, frames = 0;
    bool operator== (const Timecode&) const = default;
};
// The label of frame number `frame` (0 = 00:00:00:00), drop-frame numbering when the rate says so.
Timecode frameToTimecode (std::int64_t frame, const MtcRate& rate) noexcept;
// The inverse (for tests and the receiver display).
std::int64_t timecodeToFrame (const Timecode& tc, const MtcRate& rate) noexcept;
// Quarter-frame message piece 0…7 (the data byte after 0xF1) for timecode `tc`.
std::uint8_t quarterFrameData (const Timecode& tc, int piece, int rateCode) noexcept;
// The full-frame SysEx F0 7F 7F 01 01 hh mm ss ff F7 (10 bytes) into `out`.
void fullFrame (const Timecode& tc, int rateCode, std::uint8_t* out) noexcept;

// --- what the generator sends -----------------------------------------------------------------------------------
struct Message
{
    int sample = 0;                 // offset in the block it belongs to
    std::uint8_t size = 0;
    std::array<std::uint8_t, 10> bytes {};
};

template <int Capacity>
struct MessageList
{
    std::array<Message, Capacity> items {};
    int count = 0;
    bool overflow = false;
    void clear() noexcept
    {
        count = 0;
        overflow = false;
    }
    void add (int sample, std::initializer_list<std::uint8_t> b) noexcept
    {
        if (count >= Capacity)
        {
            overflow = true;
            return;
        }
        auto& m = items[(std::size_t) count++];
        m.sample = sample;
        m.size = 0;
        for (auto v : b)
            m.bytes[m.size++] = v;
    }
};
using BlockMessages = MessageList<512>;

// One audio block as the transport plays it.
struct Block
{
    double startTicks = 0.0;      // position at the block's first sample (core ticks, 960 PPQ)
    double ticksPerSample = 0.0;  // the tempo during the block
    double sampleRate = 44100.0;
    int numSamples = 0;
    bool playing = false;
    bool jumped = false;          // the position was moved before this block while playing (also detected: a block
                                  // that doesn't start where the previous one ended)
};

// Song Position Pointer value (MIDI beats = 16th notes) for a tick position; rounded up to the next 16th so the
// first clock after Continue falls exactly on it.
int sppFor (double ticks) noexcept;

// Master sync generator for one output. Clock: 24 pulses per quarter note at the sample where the position crosses
// each pulse, Start at 0 / SPP + Continue elsewhere, Stop when the transport stops, SPP + Continue after a jump.
// MTC: quarter frames (4 per frame, 8 pieces over 2 frames, piece 0 on an even frame) from the song time, a full
// frame on every start and locate.
class Generator
{
public:
    void setType (SyncType t) noexcept;
    SyncType type() const noexcept { return syncType; }
    void reset() noexcept;
    // Appends this block's messages (sample offsets relative to the block). `songSeconds` = the song time of the
    // block's first sample (MTC only; the engine computes it from the position and tempo).
    void process (const Block& block, double songSeconds, BlockMessages& out) noexcept;

private:
    void processClock (const Block& block, BlockMessages& out) noexcept;
    void processMtc (const Block& block, double songSeconds, BlockMessages& out) noexcept;

    SyncType syncType = SyncType::midiClock;
    bool wasPlaying = false;
    double nextPulseTicks = 0.0;         // the next clock pulse position (multiple of 40 ticks)
    double expectedTicks = 0.0;          // where the next block should start (else: a jump)
    std::int64_t nextQuarter = 0;        // MTC: the next quarter-frame index (frame * 4 + piece)
    double mtcSeconds = 0.0;             // MTC: the song time at the next block's first sample
};

// --- external clock in ------------------------------------------------------------------------------------------
// Fed by the MIDI thread with each real-time / SPP message and its time stamp (seconds, same clock as the engine's
// Time::getMillisecondCounterHiRes()/1000). Publishes a smoothed tempo and a song position for the audio thread.
class Receiver
{
public:
    enum class Command : std::uint8_t
    {
        none,
        start,
        stop,
        resume,
        locate
    };

    // returns true if the message was a sync message (consumed)
    bool feed (const std::uint8_t* bytes, int size, double seconds) noexcept;
    void reset() noexcept;

    // --- read from any thread (atomics) ---
    double bpm() const noexcept { return tempo.load (std::memory_order_relaxed); }   // 0 = no clock yet
    bool running() const noexcept { return isRunning.load (std::memory_order_relaxed); }
    bool receiving (double now) const noexcept;                                         // a clock in the last 0.5 s
    // The song position (ticks) the master is at at time `seconds`, while running: the last pulse's position plus
    // the time since it at the measured tempo (extrapolated at most 0.1 s, or one pulse).
    double ticksAt (double seconds) const noexcept;
    // Transport commands for the audio thread (start / stop / continue / SPP), oldest first.
    bool popCommand (Command& c, double& ticks) noexcept;

    // Round 190zz (ledger F-midiSync a92e05; a LYNX extra: FL's External clock sync follows MIDI clock only, REA 165f):
    // MIDI Time Code in. Eight quarter frames (F1) make a timecode, the full-frame SysEx (F0 7F 7F 01 01 hh mm ss ff F7)
    // sets one at once; the rate comes with it (24 / 25 / 29.97 drop / 30). MTC carries no tempo: the engine plays from the
    // position at the song's own tempo. `mtcSecondsAt` = the master's position at `now` (the last whole timecode, +7/4 of a
    // frame for the quarter frames' own time, + the time since, at most 0.15 s ahead); `mtcRunning` = quarter frames came in
    // the last 0.25 s; `mtcLocated` counts the full-frame messages (a locate while stopped).
    bool mtcRunning (double now) const noexcept;
    double mtcSecondsAt (double now) const noexcept;
    bool mtcKnown() const noexcept { return mtcStamp.load (std::memory_order_relaxed) >= 0.0; }
    double mtcFrameSeconds() const noexcept { return mtcFrame.load (std::memory_order_relaxed); }
    std::uint32_t mtcLocated() const noexcept { return mtcLocates.load (std::memory_order_relaxed); }
    bool tooFast() const noexcept { return fast.load (std::memory_order_relaxed); }   // over 522 BPM (FL: "Clock is too fast !")

    static constexpr int window = 96;          // pulses in the tempo estimate (four beats)
    static constexpr double hysteresis = 0.1; // BPM
    static constexpr double minBpm = 10.0, maxBpm = 522.0; // FL's tempo range (its receiver clamps there)

private:
    void pushCommand (Command c, double ticks) noexcept;
    void pulse (double seconds) noexcept;

    // MIDI thread only
    std::array<double, window + 1> times {};
    int timeCount = 0, timeHead = 0, changeVotes = 0;
    double shownBpm = 0.0;
    bool armed = false;            // after Start/Continue: the next pulse is the first one played
    double positionTicks = 0.0;    // the master's position (ticks) at the last pulse
    double sppTicks = 0.0;

    std::atomic<double> tempo { 0.0 }, lastPulse { -1.0 }, lastPulseTicks { 0.0 }, pulseSeconds { 0.0 };
    std::atomic<bool> isRunning { false }, fast { false };
    // MTC in (round 190zz): MIDI thread state, then what the engine reads
    void quarterFrame (std::uint8_t data, double seconds) noexcept;
    std::array<std::uint8_t, 8> mtcPieces {};
    std::uint8_t mtcSeen = 0; // (bit per piece of the sequence under way)
    std::atomic<double> mtcSeconds { 0.0 }, mtcStamp { -1.0 }, mtcLastQuarter { -1.0 }, mtcFrame { 0.04 };
    std::atomic<std::uint32_t> mtcLocates { 0 };
    struct Pending
    {
        Command command = Command::none;
        double ticks = 0.0;
    };
    SpscQueue<Pending, 64> commands;
};

// FL's status text: "Receiving clock 120.0 BPM" / "No clock" (the UI translates the parts).
std::string statusText (const Receiver& r, double now);

// Tempo smoothing: a least-squares fit of the last `window` pulse times (robust to per-message jitter), then
// hysteresis: the published tempo moves only when the estimate differs by more than `threshold` BPM, so a steady
// clock with jitter shows a steady tempo. Exposed for tests.
double fitBpm (const double* times, int count) noexcept;

// What FL sends to an output with "Send all notes off" when the transport is set to a new position with "Reset
// plugins on transport" on (FUN_011c89c0, REA_rodada167l §6): midiOutShortMsg (0x7bb0 + ch) = CC 123 value 0 on the
// 16 channels, nothing else (no CC 64, unlike the init / after-render reset). `out` gets 16 × 3 bytes.
void transportNotesOff (std::array<std::uint8_t, 48>& out) noexcept;
// --- SysEx to the hardware ports (round 190zz, ledger F-midiOutPort 747c2e) -----------------------------------------
// The port pipeline (a plugin's output → the rack → MidiSyncIo's queue → the sender thread) carries fixed 3-byte
// messages, so a SysEx (F0 … F7) a plugin sends to its wrapper's output port goes in pieces of up to 3 bytes, all at
// the same sample: the first starts with F0, the next ones hold data bytes only (< 0x80), the last ends with F7. The
// sender joins them and sends the whole message once its F7 arrives. A piece that went missing (a queue was full) never
// lets a cut message out: the audio side skips the rest of a message once a piece was dropped, and the joiner throws
// away a message that a new F0 or any status byte interrupts, and one that passes its byte limit.
constexpr int sysexPieceCount (int size) noexcept { return size <= 0 ? 0 : (size + 2) / 3; }
// Whole SysEx (F0 … F7, data bytes between) that can go out as pieces.
inline bool sysexSendable (const std::uint8_t* bytes, int size) noexcept
{
    if (bytes == nullptr || size < 2 || bytes[0] != 0xF0 || bytes[size - 1] != 0xF7)
        return false;
    for (int k = 1; k < size - 1; ++k)
        if (bytes[k] >= 0x80)
            return false;
    return true;
}
// Piece `index` of a SysEx of `size` bytes: its first byte and its length (1…3).
inline int sysexPiece (const std::uint8_t* bytes, int size, int index, std::array<std::uint8_t, 3>& out) noexcept
{
    const auto from = index * 3, n = std::min (3, size - from);
    out = { bytes[from], n > 1 ? bytes[from + 1] : std::uint8_t { 0 }, n > 2 ? bytes[from + 2] : std::uint8_t { 0 } };
    return n;
}
// A port message that is a SysEx piece (an F0 start, a data continuation, or a last piece that is the F7 alone)
inline bool isSysexPiece (const std::uint8_t* bytes, int size) noexcept
{
    return bytes != nullptr && size >= 1 && (bytes[0] == 0xF0 || bytes[0] == 0xF7 || bytes[0] < 0x80);
}

// The sender thread's joiner, one per output device (not real-time: it owns a buffer reserved once).
class SysexJoiner
{
public:
    static constexpr std::size_t maxBytes = 65536;
    enum class Result
    {
        notSysex, // a channel message: send it as it is
        piece,    // taken, the message goes on
        complete, // message() holds a whole F0 … F7
        dropped   // a broken piece or an over-long message: nothing to send
    };
    Result feed (const std::uint8_t* bytes, int size)
    {
        if (! isSysexPiece (bytes, size))
        {
            if (open)
                cut++;
            open = false;
            return Result::notSysex;
        }
        if (bytes[0] == 0xF0)
        {
            if (open)
                cut++;
            buffer.clear();
            if (buffer.capacity() < 256)
                buffer.reserve (256);
            open = true;
        }
        else if (! open)
            return Result::dropped; // (a stray continuation: its start was lost)
        for (int k = 0; k < size; ++k)
        {
            if (buffer.size() >= maxBytes || (k > 0 && bytes[k] >= 0x80 && bytes[k] != 0xF7))
            {
                open = false;
                cut++;
                return Result::dropped;
            }
            buffer.push_back (bytes[k]);
            if (bytes[k] == 0xF7)
            {
                open = false;
                return k + 1 == size ? Result::complete : (cut++, Result::dropped);
            }
        }
        return Result::piece;
    }
    const std::vector<std::uint8_t>& message() const noexcept { return buffer; }
    int cutCount() const noexcept { return cut; }

private:
    std::vector<std::uint8_t> buffer;
    bool open = false;
    int cut = 0;
};
} // namespace lynx::midisync
