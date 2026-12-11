#pragma once

// Issue #451 (round 190y6, 0.1.35): per-row step length in the Channel rack, polyrhythm (Studio One's Pattern editor
// "Resolution" per lane, Cubase's per-lane step resolution). A LYNX extra: FL 2026 has no step length per channel (REA:
// the rack's TStepSeqForm and the channel settings form TPluginForm hold none; the step is the project's 1/16). FL's own
// per-channel step count is its loop point (core/ChannelLoops.h, .flp 0xA0 / 0xA1), and that is the row's step count
// here too: a row with its own step length counts its loop point in its own steps.
//
// Model: a row's steps are notes, as every step in LYNX (Pattern::hasStep / toggleStep): step k of a row with step
// length L is a note at k · L ticks, one step long. So playback, the Piano roll and every export see real notes; only the
// loop point (counted in the row's steps) needs the row's length, and it is expanded where FL's loops are expanded: in
// the engine's snapshot (RackRenderer::RackState::build → channelloops::expandSong). ChannelDef::stepTicks = 0 (every
// project before, every FL import) keeps FL's 1/16 step, so nothing changes for a row that never had a length set.
// No JUCE.

#include <cstdint>
#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx::rowgrid
{
// A step length offered in the rack (ticks at LYNX's 960 PPQ, all whole numbers: FL's 1/16 is 240).
struct Rate
{
    int ticks = ticksPerStep;
    const char* name = "1/16";
    int group = 0; // 0 straight, 1 triplets, 2 dotted, 3 quintuplets (5 in the time of 4)
};
// Every rate the rack offers, in menu order (straight, triplets, dotted, quintuplets). Septuplets (x 4/7) have no whole
// tick length at 960 PPQ and are not offered.
const std::vector<Rate>& rates();
// The LYNX extra's switch (Settings › LYNX extras "rack.stepLengths", on by default; ui-options.txt "rackStepLengths"):
// the rack offers a step length per row (its column and the channel menu's "Step length"). Off: nothing offers one; rows
// that have one still play and draw at it (the project holds it).
inline bool& offered() noexcept
{
    static bool on = true;
    return on;
}
// The shortest and longest step a row may have (ticks); a project value outside is read as FL's step.
constexpr int minTicks = 40, maxTicks = 4 * ppq;

// The row's step length in ticks: its own, or FL's 1/16 step (240).
constexpr int stepTicks (const ChannelDef& c) noexcept { return c.stepTicks >= minTicks && c.stepTicks <= maxTicks ? c.stepTicks : ticksPerStep; }
int stepTicks (const Song& song, int channel) noexcept;
// Whether a row has a step length of its own (not FL's 1/16).
constexpr bool hasOwnRate (const ChannelDef& c) noexcept { return stepTicks (c) != ticksPerStep; }
bool anyOwnRate (const Song& song) noexcept;

// "1/16", "1/8T", "1/8D", "1/16 5:4"; a length not in rates(): "<n> ticks".
std::string rateName (int ticks);
// The index of `ticks` in rates() (−1: none).
int rateIndex (int ticks) noexcept;
// The rate one place up (direction > 0: longer) or down in length order from `ticks` (the wheel on the rate box).
int nextRate (int ticks, int direction) noexcept;

// Each channel's step length, by channel index; EMPTY when every row has FL's step (the fast path everywhere).
std::vector<int> units (const Song& song);
// One row's unit from such a list (FL's step past its end or when it is empty).
inline int unitOf (const std::vector<int>& units, int channel) noexcept
{
    return channel >= 0 && channel < (int) units.size() ? units[(std::size_t) channel] : ticksPerStep;
}

// Whether a note sits on the row's step grid as a plain step (the rack shows it as a lit step, not a miniature): on a
// step start, at most one step long, FL's step key and no slide / porta. With FL's step this is FL's rule.
constexpr bool isRowStep (const Note& n, int unit) noexcept
{
    return n.start % unit == 0 && n.length <= unit && n.key == 60 && ! n.slide && ! n.porta;
}

// The pure expansion of one row: `rowNotes` (one channel's notes, any order) played in cycles of `cycle` ticks over a
// pattern `patternLength` long. Notes that start at or after `cycle` don't play (FL's rule for a loop point,
// FUN_01064140); the rest repeat at +k · cycle while they start before the pattern's end, a repeat cut at the end.
// cycle <= 0 or >= patternLength: the notes as they are. Sorted by start (stable).
std::vector<Note> expandRow (const std::vector<Note>& rowNotes, std::int64_t cycle, std::int64_t patternLength);
// The same for a row of on / off steps (tests, previews): step k of `steps` at k · unit, one step long, the row's
// `count` steps (0: all of `steps`) repeated over the pattern.
std::vector<Note> stepsToNotes (const std::vector<bool>& steps, int channel, int unit, int count, std::int64_t patternLength);

// Sets channel `channel`'s step length to `ticks` (FL's step: back to 0). Its notes in every pattern keep their step
// numbers, so they move: start and length scale by new / old (Studio One's "the lane runs faster"). Loop points stay in
// steps. Returns false when nothing changed.
bool setRate (Song& song, int channel, int ticks);

// For FL and for LYNX releases before 0.1.35, which have no step length per row: every row with its own length gets
// FL's step again (stepTicks 0) with its notes where they are (they play the same); a loop point that FL plays the same
// in FL steps is written in FL steps, any other is burnt into notes (channelloops::burnChannel). Returns the rows
// changed (0: the song is untouched).
int flattenToFlSteps (Song& song);
} // namespace lynx::rowgrid
