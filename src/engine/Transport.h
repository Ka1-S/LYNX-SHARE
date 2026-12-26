#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>

#include "core/MarkerPlan.h"
#include "core/PatternRange.h"
#include "core/Song.h"

namespace lynx
{
// Transport state shared between the UI and the audio thread.
// Atomics only: the audio thread never blocks waiting for the UI.
// The position (in ticks, core PPQ) is written only by the audio thread.
struct Transport
{
    std::atomic<bool> playing { false };
    std::atomic<bool> metronome { false };
    // round 190lr (DL-47): Live's metronome option "Enable Only While Recording" (a UI setting): the click sounds only while
    // recording (the count-in still counts)
    std::atomic<bool> metronomeOnlyRecording { false };
    // the metronome's sound in FL's Metronome sound menu order (core/MetronomeVoice.h, REA round 165z-a2): 0 Hi-hat,
    // 1 Tick (FL's default), 2 Beep, 3 Cowbell, 4 Pulse
    std::atomic<int> metronomeSound { 1 };
    // LYNX's metronome volume trim (0..1.25; 1 = FL's level). FL has none: its click is set by the mixer track it
    // plays through. Kept so a volume set before 0.1.20 still applies.
    std::atomic<float> metronomeVolume { 1.0f };
    // FL's Settings › Audio › Mixer › "Metronome track": 0 = "---" (the Master), n = insert n
    std::atomic<int> metronomeTrack { 0 };
    // The metronome track's PDC input alignment, set by AudioEngine from the published plan; the Metronome shifts its
    // beat grid by this many samples. A target that skips compensation when recording/stopped gets no shift then.
    std::atomic<int> metronomeOffsetSamples { 0 };
    std::atomic<bool> metronomeOffsetBypassWhenRecording { false };
    // FL's Settings › Audio › Mixer (REA_rodada167j §2–§3): "Play truncated notes on transport" (FL's default: on) and
    // "Reset plugins on transport" (FL's default: off)
    std::atomic<bool> playTruncatedOnTransport { true };
    std::atomic<bool> resetPluginsOnTransport { false };
    // raised each time the user moves the position (seek, rewind, quantized / marker jump): the renderer tells those from
    // the loop's wrap (round 167k, "Play truncated notes on transport" after a jump). Audio thread only.
    std::atomic<unsigned> userJumps { 0 };
    std::atomic<bool> recording { false };
    std::atomic<double> bpm { 130.0 };
    // External clock sync (round 165f): > 0 = the tempo LYNX follows from an incoming MIDI clock, over the song's
    // (written by the audio thread only)
    std::atomic<double> externalBpm { 0.0 };
    // Ableton Link (round 190gl, engine/AbletonLink.h): > 0 = the tempo LYNX plays at in a Link session (the session's,
    // nudged onto its phase), over the song's; an external clock still wins (written by the audio thread only)
    std::atomic<double> linkBpm { 0.0 };
    // Play was pressed in a Link session with other peers: playback waits for the session's phase (core/LinkSync.h); the
    // audio thread starts it, a Stop cancels it
    std::atomic<bool> linkWaiting { false };
    // the tempo the song plays at without an override (its automation and tempo events) and whether it has any:
    // written by the rack's processor each block, read by the Link session (which proposes it to the peers)
    std::atomic<double> songTempoNow { 0.0 };
    std::atomic<bool> songTempoMap { false };
    // the project's tempo (Song::bpm) and the Link quantum in beats (the clip grid's global launch quantisation,
    // core/LinkSync.h), published with the song
    std::atomic<double> projectBpm { 130.0 };
    std::atomic<double> linkQuantum { 4.0 };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<int> beatUnit { 4 }; // (round 190fg: the meter's denominator: the metronome clicks its beats)

    // Playlist time-signature changes for the metronome (song mode): the bar restarts at each
    // `signatureTick[i]` with `signatureLength[i]` ticks, clicked in beats of `signatureBeat[i]` ticks (round 190fg:
    // a 6/8 bar clicks six eighths). The UI writes under a "seqlock": odd version while writing; readers check the
    // version before and after.
    static constexpr int maxSignatures = 64;
    std::array<std::atomic<std::int64_t>, maxSignatures> signatureTick {}, signatureLength {}, signatureBeat {};
    std::atomic<int> signatureCount { 0 };
    // Issue #504 (round 193d): in Pattern mode the table holds the pattern's own signatures and the position is folded into
    // the pass that plays (`patternPassNow`, written by the audio callback). A pattern without any clicks as before: the
    // project's meter on the running position.
    std::atomic<bool> signaturesOfPattern { false };
    std::atomic<std::int64_t> patternPassNow { 0 };
    std::atomic<std::uint32_t> signatureVersion { 0 };
    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<double> positionTicks { 0.0 };
    // Count-in before recording: ticks of pre-roll left. While > 0 playback has not started (`playing` is
    // false), the metronome clicks the count and the audio thread counts it down, then starts playing.
    std::atomic<double> countIn { 0.0 };
    std::atomic<bool> rewindRequested { false };
    std::atomic<double> seekRequest { -1.0 }; // < 0 = none; the audio thread applies it on the next block

    // The current pattern's length and the bar after its end (ticks; `barsFrom`: its last time signature, round 193d), for the Piano roll's time selection in Pattern mode
    // (LiveInput::patternRange, core/PatternRange.h, round 192e)
    std::atomic<std::int64_t> patternLength { ppq * 4 }, barLength { ppq * 4 }, barsFrom { 0 };
    std::int64_t patternPass (patternrange::Range range) const noexcept
    {
        return patternrange::period (range, patternLength.load (std::memory_order_relaxed), barLength.load (std::memory_order_relaxed),
                                     barsFrom.load (std::memory_order_relaxed));
    }

    // Playlist loop region (song mode only). end <= start = disabled.
    std::atomic<bool> songMode { false };
    std::atomic<double> loopStart { 0.0 }, loopEnd { 0.0 };
    std::atomic<double> songEnd { 0.0 }; // Song::songLength(): without a loop region Song mode loops there
    std::atomic<double> songStart { 0.0 }; // Performance mode: the song loops back to its Start marker (round 165m)

    // The Playlist markers' actions (core/MarkerPlan.h) for the audio thread, published by the UI under a seqlock
    // like the signatures above (odd version while writing; the audio thread keeps its last good copy).
    std::array<std::atomic<std::int64_t>, MarkerPlan::maxJumps> markerAt {}, markerTo {};
    std::array<std::atomic<int>, MarkerPlan::maxJumps> markerKind {};
    std::atomic<int> markerCount { 0 };
    std::atomic<std::int64_t> markerWrapTo { 0 }, markerStart { -1 }, markerSongEnd { 0 };
    std::atomic<std::uint32_t> markerVersion { 0 };
    // LYNX command markers (issue #304, round 190sv): counts of the "!stop" markers reached (the UI then does what Stop
    // does: back to where Play started) and of the "!metronome" switches made (the UI's button follows)
    std::atomic<int> markerStops { 0 }, markerMetronome { 0 };

    void publishMarkers (const MarkerPlan& plan) noexcept
    {
        markerVersion.fetch_add (1, std::memory_order_acq_rel); // odd: writing
        const auto count = std::min (plan.count, MarkerPlan::maxJumps);
        for (int i = 0; i < count; ++i)
        {
            markerAt[(std::size_t) i].store (plan.jumps[(std::size_t) i].at, std::memory_order_relaxed);
            markerTo[(std::size_t) i].store (plan.jumps[(std::size_t) i].to, std::memory_order_relaxed);
            markerKind[(std::size_t) i].store ((int) plan.jumps[(std::size_t) i].kind, std::memory_order_relaxed);
        }
        markerCount.store (count, std::memory_order_relaxed);
        markerWrapTo.store (plan.wrapTo, std::memory_order_relaxed);
        markerStart.store (plan.start, std::memory_order_relaxed);
        markerSongEnd.store (plan.songEnd, std::memory_order_relaxed);
        markerVersion.fetch_add (1, std::memory_order_acq_rel); // even: ready
    }

    // audio thread: refreshes `plan` when a new table is complete (false = kept as it was)
    bool readMarkers (MarkerPlan& plan, std::uint32_t& version) const noexcept
    {
        const auto before = markerVersion.load (std::memory_order_acquire);
        if ((before & 1u) != 0 || before == version)
            return false;
        MarkerPlan copy;
        copy.count = std::clamp (markerCount.load (std::memory_order_relaxed), 0, MarkerPlan::maxJumps);
        for (int i = 0; i < copy.count; ++i)
            copy.jumps[(std::size_t) i] = { markerAt[(std::size_t) i].load (std::memory_order_relaxed),
                                            (MarkerJump::Kind) markerKind[(std::size_t) i].load (std::memory_order_relaxed),
                                            markerTo[(std::size_t) i].load (std::memory_order_relaxed) };
        copy.wrapTo = markerWrapTo.load (std::memory_order_relaxed);
        copy.start = markerStart.load (std::memory_order_relaxed);
        copy.songEnd = markerSongEnd.load (std::memory_order_relaxed);
        if (markerVersion.load (std::memory_order_acquire) != before)
            return false;
        plan = copy;
        version = before;
        return true;
    }

    // A jump asked by the user while playing (marker click, keyboard, MIDI "Song marker jump"): the audio thread
    // makes it when the position reaches `pendingJumpAt` (FL's "Quantize song jumps"; < 0 = none).
    std::atomic<double> pendingJumpAt { -1.0 }, pendingJumpTo { -1.0 };

    // The tempo that replaces the song's now: an external MIDI clock's, else the Link session's (0 = none).
    double overrideBpm() const noexcept
    {
        const auto external = externalBpm.load (std::memory_order_relaxed);
        return external > 0.0 ? external : linkBpm.load (std::memory_order_relaxed);
    }

    // Render-ahead (round 190gq, core/RenderAhead.h): while part of the rack renders ahead, the tempo the position moves
    // with is the one both parts render with (> 0); a tempo edit takes over when it reaches both. Audio thread only.
    std::atomic<double> pinnedBpm { 0.0 };
    // Round 191p: the tempo the rack rendered the last block with (RackRenderer::currentBpm, Half speed included; a block
    // whose tempo moved tick by tick: its average, round 190wv), 0 = the rack did not run. The position moves on with it,
    // as an export's does: moved with the tempo read before the block, the first block after a tempo jump ended elsewhere
    // than the rack had rendered to, and the rack took that for a seek and cut every held note. Audio thread only.
    std::atomic<double> renderedBpm { 0.0 };
    // The device callback's block (samples) and where its current sub-block starts, while the callback runs the rack
    // (inDeviceCallback); an offline render through the graph leaves them unset. Audio thread only.
    std::atomic<int> callbackSamples { 0 }, callbackOffset { 0 };
    std::atomic<bool> inDeviceCallback { false };
    // (round 190hn) the callback's own view of `playing` for that sub-block: the rack renders with it, so a start from the
    // UI landing between the callback's check and the rack's cannot play a block the callback does not move on from
    std::atomic<bool> callbackPlaying { false };

    // FL's tempo menu "Half speed" (round 190mp, DF-16): 0.5 = the song plays at half its tempo, the tempo shown stays
    // (a temporary state: not saved, not in an export — renderOffline plays at 1). Render-ahead stays off meanwhile.
    std::atomic<double> playSpeed { 1.0 };

    double ticksPerSample() const noexcept
    {
        // (rollup 0.1.28: an external clock or Link first, then 190gq's pinned tempo, then the song's)
        // (round 190mp: Half speed scales the override and the song's tempo; a pinned tempo is the renderer's, already scaled)
        const auto over = overrideBpm();
        const auto pinned = pinnedBpm.load (std::memory_order_relaxed);
        const auto speed = playSpeed.load (std::memory_order_relaxed);
        return (over > 0.0 ? over * speed : pinned > 0.0 ? pinned : bpm.load (std::memory_order_relaxed) * speed) * ppq / (60.0 * sampleRate.load (std::memory_order_relaxed));
    }

    // What one sample moved the position in the block the rack just rendered (`before`: ticksPerSample() before it; the same
    // operations in the same order, so a tempo that holds gives the very same number)
    double renderedTicksPerSample (double before) const noexcept
    {
        const auto rendered = renderedBpm.load (std::memory_order_relaxed);
        return rendered > 0.0 ? rendered * ppq / (60.0 * sampleRate.load (std::memory_order_relaxed)) : before;
    }

    double positionInBeats() const noexcept
    {
        return positionTicks.load (std::memory_order_relaxed) / ppq;
    }
};
} // namespace lynx
