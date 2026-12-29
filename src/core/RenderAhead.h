#pragma once

// Render-ahead (anticipative processing; LYNX extra, round 190gq, owner decision O22: on by default, Options › Audio
// settings › "Render ahead (lower CPU at small buffers)"). Reaper's model: the part of the rack nobody plays live renders
// a few device blocks ahead of the song position on its own thread, into a ring; the device callback renders only the
// live part at the device block and mixes in what is ready. A heavy project then has a whole window (about 23 ms) for
// its slow blocks instead of one device block, and its serial chains no longer bound the callback.
//
// The live part, always real-time: every insert with an audio input source (armed, monitored or not), the inserts with
// a recording tap, hardware outputs or hardware inserts, the metronome's and the side input's insert, an insert whose
// audio the audio editor records, the units pinned to the audio thread ("Allow threaded processing" off), the channels
// played live (the selected channels, the MIDI inputs' targets, any channel a live note reached), the units whose editor
// shows live meters or a spectrum, the Master — and everything downstream of any of them (routes, sends, send taps,
// side-chains, a hosted effect's Connections), plus whatever is tied to them by notes or controls (MIDI routes, MIDI
// Out / Dashboard ports, Layers, cut groups, VFX channels, controllers driving a parameter, a generator's extra
// outputs). Each unit is rendered by exactly one of the two renderers (core/RackRenderer.h Split); the units of the
// part rendered ahead that a live insert takes (the boundary) cross over through the ring, chunk by chunk.
//
// Exactness. In steady playback (Song or Pattern mode, loops, the song's wrap, tempo automation) the next blocks'
// positions are worked out exactly as the device callback works them out (planSubBlock), so the ahead part renders the
// very blocks the callback would have rendered: the output is bit-identical to the real-time path (null tests: tests
// render_ahead_*, tools/perfbench --ahead). Offline renders never use it.
//
// What is heard later than real time, by at most the window: edits that reach the ahead part (a knob, a fader, a note
// edited in a pattern, a plugin's own editor) — while edits keep coming the window holds at one block (the "tweak
// hold": a dragged knob is heard about one block late), and 250 ms after the last one it grows back; an edit that changes
// the partition or the timeline (routing, tempo, play mode, current pattern) waits for the ring to drain and then takes
// effect for both parts together. A live note for a channel of the ahead part is played there at once (heard a window
// late) and that channel joins the live part. Stop, a jump and a change of the transport that the window did not foresee
// drop what was rendered ahead: the ahead part's notes end there (a jump then chases them as usual), and their effects'
// tails may hold up to one window of audio that was never heard.
//
// The audio thread never allocates, locks or waits on a lock here; it may spin briefly while the render-ahead thread
// finishes the very block it needs.

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

#include "core/LiveEventQueue.h"
#include "core/LiveInput.h"
#include "core/MarkerPlan.h"
#include "core/Meters.h"
#include "core/RackRenderer.h"
#include "core/SnapshotExchange.h"

namespace lynx
{
class WorkerPool;
class OsSemaphore;
class OverloadGuard;

// Options › Audio settings › "Render ahead (lower CPU at small buffers)": on by default (O22). App-wide, kept in
// ui-options.txt ("renderAhead=0/1").
std::atomic<bool>& renderAheadOption() noexcept;

namespace renderahead
{
// The live targets the engine knows (UI / MIDI threads write, the audio thread reads): the channels notes are played into
// live and the inserts that must stay real-time for the UI (an open editor's live meters...). A seqlock: the reader
// gets a consistent copy or keeps its last one.
struct Targets
{
    static constexpr int maxChannels = 64, maxTracks = 32;
    void publish (const int* channels, int channelCount, const int* tracks, int trackCount) noexcept;
    // false: unchanged since `version` (or being written: try again next block)
    bool read (std::array<int, maxChannels>& channels, int& channelCount, std::array<int, maxTracks>& tracks, int& trackCount,
               std::uint32_t& version) const noexcept;
    // An edit that may reach the part rendered ahead without a new snapshot (a fader or knob drag through the live
    // levels, a hosted plugin's parameter): the window holds at one block while they keep coming.
    void tweaked() noexcept { tweaks.fetch_add (1, std::memory_order_relaxed); }
    std::uint32_t tweakCount() const noexcept { return tweaks.load (std::memory_order_relaxed); }

private:
    std::atomic<std::uint32_t> versionCounter { 0 };
    std::array<std::atomic<int>, maxChannels> channelList {};
    std::array<std::atomic<int>, maxTracks> trackList {};
    std::atomic<int> channelTotal { 0 }, trackTotal { 0 };
    std::atomic<std::uint32_t> tweaks { 0 };
};

// The device callback's transport, as it moves the song position block by block (AudioEngine's audio callback: the
// loop region or the song's wrap, FL's marker actions). Read by the audio thread from the engine's Transport each block.
struct TransportModel
{
    double sampleRate = 44100.0;
    int deviceBlock = 0; // the callback's samples
    int offset = 0;      // where the current sub-block starts in it
    bool songMode = false;
    // the Transport's atomics as the callback reads them
    double loopStart = 0.0, loopEnd = 0.0, songEnd = 0.0, songStart = 0.0;
    bool linear = false, throughRegion = false;
    patternrange::Range range {}; // Pattern mode: the Piano roll's time selection (round 192e, LiveInput::playedRange)
    std::int64_t patternPass = 0; // ...and the ticks of one pass under it (patternrange::period)
    const MarkerPlan* markers = nullptr; // Song mode: FL's marker actions (nullptr = none)
    double pendingAt = -1.0;             // the user's quantized jump waiting at this tick (< 0 = none)
    // anything the window cannot foresee (an external MIDI clock): false
    bool predictable = true;
    bool operator== (const TransportModel& o) const noexcept;
};

// One sub-block of the device callback while playing: where it starts and how long it is. `position` is the transport's
// position before it (as the callback has it after the previous sub-block), `done` the samples of the device block
// already played, `tps` the ticks per sample the callback uses for it. Mirrors AudioEngine::audioDeviceIOCallbackWithContext.
struct SubBlock
{
    double start = 0.0; // the sub-block's first tick (after a wrap at the loop's end)
    int samples = 0;
    double next = 0.0;  // the transport's position after it (wrapped at the loop's end)
    bool last = false;  // a marker jump / pause is due after it: nothing after it can be foreseen
};
// `movedTps` > 0 (rounds 190wv, 191p): the tempo the rack rendered the block with; the position moves on with it (as the
// callback's does), the samples are planned with `tps` (the tempo known before the block)
SubBlock planSubBlock (const TransportModel& model, double position, int done, double tps, double movedTps = 0.0) noexcept;
// the transport's ticks per sample at `bpm` (engine/Transport.h ticksPerSample, the same arithmetic)
inline double transportTps (double bpm, double sampleRate) noexcept { return bpm * ppq / (60.0 * sampleRate); }

// What the callback renders now (ChannelRackProcessor::processBlock)
struct Block
{
    bool playing = false;
    double startTick = 0.0;
    int samples = 0;
    double tps = 0.0;             // the ticks per sample the callback advances this sub-block with
    double tempoOverride = 0.0;   // an external MIDI clock's tempo (> 0: no render-ahead)
    bool playTruncated = true, resetPlugins = false;
    unsigned userJumps = 0;
    const TransportModel* model = nullptr; // nullptr: not the device callback (an offline render, a warm-up)
    int metronomeTrack = 0;       // the metronome's insert (live)
    int sideTrack = -1;           // the side-chain bus's insert (live)
    int captureTrack = -1;        // an insert the audio editor records (live)
    bool metering = true;         // false: an export through the graph (no render-ahead)
    LiveInput::PlayFlags flags;   // (round 192a) how the song goes on at its end, as the callback read it for this block
};

// Counters for the tests, perfbench and the CPU panel (audio thread writes, any thread reads)
struct Stats
{
    std::atomic<std::uint64_t> blocks { 0 }, fromRing { 0 }, waited { 0 }, inline_ { 0 }, flushes { 0 }, drains { 0 },
        engagements { 0 }, partitionChanges { 0 }, promoted { 0 }, splitMismatches { 0 }, statesSwapped { 0 }, backoffs { 0 },
        probes { 0 }, keptOn { 0 }, keptOff { 0 },
        startedOver { 0 },     // (round 192b: startOver found it engaged: no block had told it of a Stop)
        keptForOverruns { 0 }, // (perfgate190id: kept on by favourFewerOverruns alone, not by a CPU win)
        waitSleeps { 0 }; // (round 190wv: waits for the thread that slept on ownerFree after the spin budget)
    // the last probe: the rack's CPU (% of a core) and overruns per minute, render-ahead off and on
    std::atomic<float> probeCpuOff { 0.0f }, probeCpuOn { 0.0f }, probeOverOff { 0.0f }, probeOverOn { 0.0f };
    std::atomic<int> aheadChannels { 0 }, aheadTracks { 0 }, boundary { 0 }, window { 0 };
    std::atomic<bool> engaged { false };
    // Round 190of (P24, the split CPU meter, like Cubase 14's real-time / prefetch figures): the device callback's own
    // time in the renderers (the live part, and whatever it had to render of the ahead part itself), the render-ahead
    // thread's rendering time, and the audio they were for, in ns, counted up while playing or stopped (readers take
    // differences: share of real time = time / audio)
    std::atomic<std::uint64_t> liveNs { 0 }, aheadNs { 0 }, audioNs { 0 };
};

// Round 190of (P24): the split CPU meter's figures between two readings of Stats: the live part and the part rendered
// ahead as shares of real time (1 = one core for the whole time the audio lasts). Any thread.
struct SplitLoad
{
    double live = 0.0, ahead = 0.0;
    bool valid = false; // false: no audio was rendered since the last reading
};
class SplitLoadReader
{
public:
    SplitLoad take (const Stats& stats) noexcept
    {
        const auto live = stats.liveNs.load (std::memory_order_relaxed), ahead = stats.aheadNs.load (std::memory_order_relaxed),
                   audio = stats.audioNs.load (std::memory_order_relaxed);
        SplitLoad out;
        if (audio > lastAudio && live >= lastLive && ahead >= lastAhead)
        {
            const auto span = (double) (audio - lastAudio);
            out = { (double) (live - lastLive) / span, (double) (ahead - lastAhead) / span, true };
        }
        lastLive = live, lastAhead = ahead, lastAudio = audio;
        return out;
    }

private:
    std::uint64_t lastLive = 0, lastAhead = 0, lastAudio = 0;
};
} // namespace renderahead

class RenderAhead
{
public:
    // `live`: the renderer the callback renders with (it renders everything while render-ahead is off)
    explicit RenderAhead (RackRenderer& live);
    ~RenderAhead();
    RenderAhead (const RenderAhead&) = delete;
    RenderAhead& operator= (const RenderAhead&) = delete;

    // Off the audio thread (allocates; the audio callback is not running): as RackRenderer::prepare
    void prepare (double sampleRate, int maxBlockSize);
    // the workers (shared with the live renderer while render-ahead is off; may be nullptr) and the start of the
    // render-ahead thread; `onThreadStart` raises its priority (as the workers'). Once, before playback.
    void setWorkerPool (WorkerPool* pool, std::function<void()> onThreadStart = {});
    void setLiveInput (LiveInput* input) noexcept { liveInput = input; }
    // Round 190px (perf 7, fluidity): the engine's "Safe overloads" guard and its clock (ms, the callbacks' clock). While
    // the guard says the UI starves, the render-ahead thread refills its window without the workers (unless the ring is
    // about to run dry) and gives up a slice of the CPU after each block it renders while two or more wait in the ring.
    // Only when blocks are rendered changes, never what they hold. Once, before playback; nullptr = never paced.
    void setUiGuard (OverloadGuard* guard, double (*clockMs)() noexcept) noexcept
    {
        uiGuard = guard;
        uiClock = clockMs;
    }
    void setTargets (const renderahead::Targets* t) noexcept { targets = t; }
    // the window in samples (default about 23 ms; tests use other values)
    void setWindowSamples (int samples) noexcept { windowSamples = samples; }
    // With the option on, render-ahead runs only where the engine has measured it to be a clear win for this project
    // (the probe below: fewer overruns at no more CPU, or less CPU at no more overruns); it also stops after
    // `idleSeconds` with the whole rack under `idleLoad`. always = true (tests, null runs): whenever it can.
    void setAlwaysEngage (bool always) noexcept { alwaysEngage = always; }
    static constexpr double engageLoad = 0.20, engageSpike = 0.60, idleLoad = 0.08, idleSeconds = 10.0;

    // Audio thread, one sub-block: as ChannelRackProcessor would call RackRenderer::process. The snapshot is taken from
    // `exchange` here (while render-ahead runs, a new one waits until the part rendered ahead can take it too).
    void process (SnapshotExchange<RackState>& exchange, const renderahead::Block& block, float* left, float* right, LiveEventQueue* live,
                  MeterBank* meters, LiveEventQueue* moreLive) noexcept;

    // The tempo the next sub-block moves with while render-ahead runs (the transport follows it instead of the song's
    // tempo until a tempo edit takes effect for both parts): > 0, else the Transport's own
    double pinnedBpm() const noexcept { return pinned.load (std::memory_order_relaxed); }
    // The workers: the audio callback parks them after its block only while render-ahead is off (the render-ahead thread
    // parks them when it sleeps)
    bool ownsWorkers() const noexcept { return engagedNow.load (std::memory_order_relaxed); }
    // The renderer that renders `channel` now (soundingKeys: the Piano roll's keyboard)
    const RackRenderer& rendererOf (int channel) const noexcept;
    RackRenderer& aheadRenderer() noexcept { return *ahead; }
    // the snapshot the live renderer rendered the last block with (audio thread)
    const RackState* currentState() const noexcept { return liveState; }
    const renderahead::Stats& stats() const noexcept { return counters; }
    // the touched / released automation slots (RackRenderer::setOverriddenSlots / setReleasedSlots) reach both renderers
    void setOverriddenSlots (const std::vector<int>& slots) noexcept;
    void setReleasedSlots (const std::vector<int>& slots) noexcept;
    void setKeepReleasedOnPlay (bool keep) noexcept; // (round 190oa, DL-58: both renderers)
    void setProfiling (bool on) noexcept;
    void setStoppedSleep (bool on) noexcept; // round 190ts: both renderers (RackRenderer::setStoppedSleep)
    // The render-ahead thread renders nothing more (the engine is going away: its snapshots are about to be freed);
    // returns once it is idle. prepare() lets it work again.
    void halt() noexcept;
    // Round 190jb: after a halt() while the engine lives on (an export rendered with its plugins): the thread may
    // render again. The device callback must not be running (the engine's export hold keeps it out).
    void resume() noexcept { halted.store (false, std::memory_order_seq_cst); }
    // Round 192b, any thread, before the new state and the start reach the callback: everything begins anew (Play from a Stop, a real-time export's start). The next block
    // drops what was rendered ahead, live notes on their way there are handed back, and the live renderer renders that block alone, as after a Stop. A Stop, the new units
    // and the start may all come between two blocks: then no block told of the Stop, and the part rendered ahead went on, its first block with the old units
    void startOver() noexcept { startsOver.store (true, std::memory_order_seq_cst); }

    // the partition of a state (tests): [channel] / [track] 1 = rendered ahead; false = nothing to render ahead.
    // `editors` (optional): the open editors' wants (levelWanted, metersWanted, the analyser's key) to partition with
    struct Partition;
    static bool partitionOf (const RackState& state, const int* liveChannels, int liveChannelCount, const int* liveTracks, int liveTrackCount,
                             const LiveInput* input, std::vector<char>& aheadChannels, std::vector<char>& aheadTracks, int& boundary,
                             const ProcessTimes* editors = nullptr);

    // The probe's verdict (round perfgate190id, the engagement rule as a function for tests): from the rack's CPU share
    // (of a core) and the overruns per second measured with render-ahead off and on. `forOverruns`: kept by
    // favourFewerOverruns (fewer overruns for some more CPU), not by a CPU win.
    struct ProbeVerdict
    {
        bool keep = false, forOverruns = false;
    };
    static ProbeVerdict probeVerdict (double cpuShareOff, double cpuShareOn, double overRateOff, double overRateOn) noexcept;

private:
    struct Entry;
    void processBlock (SnapshotExchange<RackState>& exchange, const renderahead::Block& block, float* left, float* right, LiveEventQueue* live,
                       MeterBank* meters, LiveEventQueue* moreLive) noexcept;
    // Round 190gq, the owner's rule "no project gets worse": when render-ahead might help, the engine measures it — a
    // probe of probeRounds × (probeSeconds off, probeSeconds on), the rack's own CPU time (the callback's, the workers',
    // the render-ahead thread's: per-thread CPU clocks) and its overruns (a callback longer than its block) — and keeps
    // render-ahead only with no more overruns and at most probeCpuMargin more CPU. The choice holds for decidedSeconds
    // of playback or until the project changes; the back-off rules still apply while it is on. Each switch is a clean
    // sync (the output stays bit-identical).
    void account (double wallNs, double cpuNs, int samples, bool playing, const RackState* state) noexcept;
    bool renderAheadAllowed() const noexcept;
    enum class Probe { none, off, on, decidedOn, decidedOff };
    Probe probe = Probe::none;
    static constexpr double probeSeconds = 3.0, probeWarmup = 0.25, probeCpuMargin = 1.02, decidedSeconds = 60.0;
    // render-ahead is kept only with a clear win (off is the baseline: a tie is off): at least probeOverrunGain fewer
    // overruns, or probeCpuGain less CPU, without losing on the other. A probe starts when the callback, off, overruns
    // at least probeTriggerOverruns times a second or carries probeTriggerLoad of its block on average.
    static constexpr double probeOverrunGain = 0.8, probeCpuGain = 0.9, probeTriggerOverruns = 1.0, probeTriggerLoad = 0.5;
    // no probe when the rack's measured serial work (all units, A7's timers) exceeds this share of a block: the ahead
    // part would need the workers anyway, so render-ahead cannot save their hand-offs (synth100: kept off every time,
    // and the probe's own windows cost +4 % CPU)
    static constexpr double probeMaxWork = 0.7;
    double workShare = 0.0; // (an average of RackRenderer::lastWorkShare while off)
    double recentOverruns = 0.0; // (an average of overruns per second, the last couple of seconds)
    // round 190wv (#427): isolated misses — a heavy plugin's 10…35 ms block now and then, two or three in a few seconds —
    // never reached probeTriggerOverruns (the 2 s average peaks near 0.75 a second) and the load average stays low, so
    // render-ahead was never tried on them. A slower average (probeMissSeconds) starts a probe from probeTriggerMisses: three
    // misses within about six seconds of playback (two at once do not). The probe's verdict decides as before.
    double recentMisses = 0.0;

public:
    static constexpr double probeMissSeconds = 10.0, probeTriggerMisses = 0.22;
    // the averages (overruns per second over `tau` seconds) after a block of `seconds`
    static double overrunAverage (double average, double seconds, double tau, bool over) noexcept
    {
        return average + std::min (1.0, seconds / tau) * ((over ? 1.0 / seconds : 0.0) - average);
    }
    // whether a probe starts (render-ahead off, measured while playing)
    static bool probeWanted (double recentOverruns, double recentMisses, double loadAverage, double workShare) noexcept
    {
        return (recentOverruns >= probeTriggerOverruns || recentMisses >= probeTriggerMisses || loadAverage >= probeTriggerLoad)
               && workShare <= probeMaxWork;
    }

private:
    double offHold = decidedSeconds; // a "kept off" verdict holds this long; doubled for each one in a row (max 10 min)
    // a project where render-ahead cuts the overruns 5-20x for a few % more CPU (at most probeCpuMargin): kept on.
    // Owner decision for 0.1.28 (rollup step 9): on by default — synth100-type projects keep render-ahead (its probe:
    // 340 -> 20 overruns / min at equal CPU); 190gq had it off (no project worse in any measure)
    static constexpr bool favourFewerOverruns = true;
    // Owner decision for 0.1.30 (round perfgate190id, recommended option): with at least 4x fewer overruns
    // (probeMuchFewer) up to probeCpuMarginMuchFewer (+5 %) more CPU is accepted. On a loaded machine the probe measured
    // synth100 at 64 samples going from 29438 to 1429 overruns / min at +2.5 % CPU, and the +2 % margin kept it off.
    // Fewer dropouts matter more than a little CPU.
    static constexpr double probeMuchFewer = 0.25, probeCpuMarginMuchFewer = 1.05;
    static constexpr int probeRounds = 2;
    double probeLeft = 0.0, decidedLeft = 0.0, warmupLeft = 0.0;
    int probeRound = 0;
    double cpuOff = 0.0, cpuOn = 0.0, secondsOff = 0.0, secondsOn = 0.0;
    int overOff = 0, overOn = 0;
    std::uint64_t decidedState = 0;
    std::atomic<bool> startsOver { false }; // (startOver)
    std::atomic<std::uint64_t> aheadCpuNs { 0 }; // the render-ahead thread's CPU time (the thread adds per block)
    std::uint64_t lastWorkersCpu = 0, lastAheadCpu = 0;
    void threadLoop (std::function<void()> onStart);
    bool producing() const noexcept;
    void wakeThread() noexcept;
    bool claimForCallback() noexcept; // waits while the thread renders; true when the callback holds the renderer
    // Round 190wv (W4 P13, E-renderAhead): the callback waits for the thread finishing a block — it spun until then (an
    // unpaced run burned a core on it: big200's process CPU 2x). It spins at most spinBudgetNs (the thread is usually just
    // finishing), then sleeps on ownerFree until the thread lets go. LYNX_RA_SPIN_US=<µs> (A/B; -1 = always spin).
    void waitWhileThreadRenders() noexcept;
    void releaseOwnerFromThread() noexcept;
    void releaseClaim() noexcept;
    void renderJob (Entry& entry, const RackState& state, double startTick, int samples, bool playing, bool useWorkers, std::int64_t dueNs) noexcept;
    void harvestMeters (Entry& entry) noexcept;
    void replayMeters (const Entry& entry, MeterBank* meters) noexcept;
    bool engage (const RackState& state, const renderahead::Block& block) noexcept;
    void disengage (const RackState* state, bool dropped) noexcept;
    void dropRing (const RackState& state) noexcept;
    bool computePartition (const RackState& state, const renderahead::Block& block, Partition& out) noexcept;
    void applyPartition (const RackState& state, Partition& next, bool moving) noexcept;
    void routeLiveEvents (LiveEventQueue* queue) noexcept;
    void renderLive (const RackState& state, const renderahead::Block& block, Entry& entry, float* left, float* right, MeterBank* meters) noexcept;
    void retireHeld (SnapshotExchange<RackState>& exchange) noexcept;
    void noteLoad (double ns, int samples, bool playing) noexcept;

    RackRenderer& live;
    std::unique_ptr<RackRenderer> ahead;
    WorkerPool* pool = nullptr;
    LiveInput* liveInput = nullptr;
    std::unique_ptr<LiveInput> aheadInput; // the flags the ahead renderer reads (no device input reaches it)
    std::unique_ptr<MeterBank> aheadMeters; // its meters, taken into the ring and replayed when the block is heard
    std::unique_ptr<HostTimeline> aheadTimeline;
    const renderahead::Targets* targets = nullptr;
    OverloadGuard* uiGuard = nullptr; // (round 190px)
    double (*uiClock)() noexcept = nullptr;
    renderahead::Stats counters;

    // the partition in use and the one being worked out (the renderers hold pointers into `current`)
    std::unique_ptr<Partition> current, next;

    // the ring: entries in order, the thread writes at `writeIndex`, the callback reads at `readIndex`
    std::vector<std::unique_ptr<Entry>> entries;
    std::vector<float> audioPool;
    std::vector<std::uint8_t> flagPool;
    std::atomic<int> entryCount { 0 }, targetFill { 0 }; // (round 190rf, ThreadSanitizer: producing() may still ask while engage() sets them)
    int stride = 0;
    std::atomic<int> writeIndex { 0 }, readIndex { 0 };
    int windowSamples = 0;
    double sampleRate = 44100.0;
    int maxBlock = 0;

    // who renders with `ahead`: 0 nobody, 1 the render-ahead thread, 2 the audio callback
    std::atomic<int> owner { 0 };
    std::atomic<bool> running { false };     // the thread may produce (engaged and not draining)
    std::atomic<bool> drain { false };       // the callback waits for the ring to empty, then syncs
    std::atomic<bool> sleeping { false };
    std::atomic<bool> quit { false }, halted { false };
    std::atomic<bool> engagedNow { false };
    std::atomic<double> pinned { 0.0 };
    std::unique_ptr<OsSemaphore> wake;
    std::atomic<int> ownerWaiters { 0 }; // round 190wv (waitWhileThreadRenders)
    std::unique_ptr<OsSemaphore> ownerFree;
    std::thread worker;

    // the thread's model of the transport (written by whoever holds the claim)
    renderahead::TransportModel model;
    MarkerPlan modelMarkers;
    double nextPosition = 0.0;
    int nextDone = 0;
    std::atomic<bool> modelStop { true }; // nothing past the last planned block can be foreseen
    renderahead::Block jobBlock;      // the transport options of the jobs
    bool jobRecording = false;
    LiveInput::PlayFlags jobFlags;

    // snapshots: the callback's (live) state, the one the ahead renderer uses, the one waiting for a sync
    const RackState* liveState = nullptr;
    const RackState* held = nullptr;                 // still used by the ahead renderer (not retired yet)
    bool pendingSync = false;                        // the exchange's active state waits for the next sync
    std::atomic<const RackState*> aheadNext { nullptr }, aheadAck { nullptr };
    const RackState* aheadState = nullptr;           // the thread's / inline jobs' state

    // live events for channels of the ahead part (the audio thread pushes, the ahead renderer pops), and the live
    // renderer's own
    std::unique_ptr<LiveEventQueue> forward, localEvents;
    std::array<int, 64> promotedChannels {};
    int promotedCount = 0;
    bool promotionPending = false;
    // Round 190ys (typing190yb_live_note_off: a quick key tap on a channel rendered ahead was silent): live notes for the
    // part rendered ahead lost their spacing on the way. A note-on waited in `forward` while the ring drained (the
    // promotion's sync) and the key's note-off joined it there, so a disengage handed both back in one block; or the
    // thread, held off the CPU, took both in one block it rendered. Either way the note started and ended at once: nothing
    // heard. Now each event pushed to `forward` carries the callback's clock (samples it has played, `forwardClock`, in
    // the same order), and both sides keep the events as far apart as they came: the part rendered ahead takes them at
    // its own clock (`aheadWait`: an event no earlier than the one before it plus the time between them), a disengage
    // plays the first one handed back at once and the rest at their distances (`deferred`; a channel's new live notes
    // queue behind its notes there, never ahead of a note-off).
    struct Deferred
    {
        NoteEvent event;
        std::int64_t at = 0;    // the clock (the callback's, or the part rendered ahead's) when it plays
        std::int64_t stamp = 0; // the callback's clock when it came
    };
    std::unique_ptr<SpscQueue<std::int64_t, 256>> forwardClock; // (beside `forward`, one per event)
    std::array<Deferred, 256> deferred {}, aheadWait {};
    std::array<Deferred, 512> handScratch {}; // (handBack's, off the audio thread's stack)
    int deferredHead = 0, deferredCount = 0, aheadWaitHead = 0, aheadWaitCount = 0;
    std::int64_t liveClock = 0;  // the callback's clock at this block's start (audio thread)
    std::int64_t aheadClock = 0; // samples the part rendered ahead has rendered (its renderer's owner)
    std::int64_t aheadLastStamp = 0, aheadLastAt = 0; // the last event `aheadWait` took: its stamp and its time there
    bool aheadLastSet = false;
    LiveEventQueue aheadEvents; // (what a block rendered ahead plays: `aheadWait`'s events due in it)
    void pushForward (const NoteEvent& e) noexcept;
    void stageForward() noexcept;               // (the ahead renderer's owner) `forward` into `aheadWait`, spaced
    void releaseAhead (int samples) noexcept;   // `aheadWait`'s events due in the next `samples` into `aheadEvents`
    void handBack() noexcept;                   // (disengage) the waiting notes to the live renderer, spaced as they came
    void releaseDeferred (bool engaged, bool all = false) noexcept;
    bool defers (int channel) const noexcept;
    void deferBehind (const NoteEvent& e) noexcept;
    void takeLiveQueue (LiveEventQueue* queue) noexcept; // (not engaged) a live queue into localEvents, behind `deferred`

    // the engine's targets as last read
    std::array<int, renderahead::Targets::maxChannels> targetChannels {};
    std::array<int, renderahead::Targets::maxTracks> targetTracks {};
    int targetChannelCount = 0, targetTrackCount = 0;
    std::uint32_t targetVersion = ~0u, lastTweaks = 0, partitionTargets = ~0u;
    std::atomic<int> tweakHoldSamples { 0 };
    int editorPoll = 0;
    bool localPending = false; // live notes left in localEvents by a disengage
    bool engageBlocked = false;                      // nothing to render ahead in this state: retry when it changes
    std::uint64_t blockedSerial = 0;
    std::uint32_t blockedTargets = ~0u;
    int blockedLiveSeed = 0;
    int lastBlockSize = 0, stableSamples = 0; // a device whose block size changes: render-ahead waits until it holds
    // the load (wall time / block duration): the callback's while off, both parts' while on (the thread adds its jobs)
    bool alwaysEngage = false;
    bool stickyOn = false; // started once since playback started: syncs (edits) don't wait for the load again
    double loadAverage = 0.0;
    bool spiked = false;
    double idleFor = 0.0;
    std::atomic<std::uint64_t> aheadBusyNs { 0 }; // the thread's rendering time since the callback last looked
    // (the thread) the ahead part's load rendered serially (job time / block time): above serialLimit one thread can't
    // keep the window, the workers take part; a serial job now and then measures it again
    double serialLoad = 0.0;
    std::atomic<float> serialLoadSeen { 0.0f }; // (the callback reads it)
    // Back-off (the owner's rule: no project may get worse): render-ahead stops by itself, cleanly, when it cannot help —
    // its part needs the workers anyway (serial load at or above serialLimit for backoffHeavySeconds: it would only add a
    // thread and a second renderer's per-block work to a pool that is busy already), or the callback had to wait for
    // the thread or render in its place in more than backoffWaitShare of the blocks of the last backoffWindowSeconds
    // (the window is not absorbing anything). It stays off for backoffSeconds of playback, or until the project changes.
    static constexpr double backoffHeavySeconds = 1.0, backoffWaitShare = 0.05, backoffWindowSeconds = 2.0, backoffSeconds = 0.0;
    double heavyFor = 0.0, windowSeconds = 0.0, backoffLeft = 0.0;
    int windowBlocks = 0, windowWaits = 0;
    std::uint64_t backoffState = 0;
    bool backoffPending = false;
    int jobsSinceSerial = 0;
    static constexpr double serialLimit = 0.7;
    renderahead::TransportModel lastModel;
    bool lastFlagsSet = false;
    std::vector<float> scratchL, scratchR;
};
} // namespace lynx
