#pragma once

#include <utility>
#include <string> // (round 190ta: markers::addPair)

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace lynx
{
struct Marker;
struct Song;

// What FL Studio's Playlist marker actions do to playback (REA_rodada165f-markers.md), compiled once per song edit
// into a fixed-size table the audio thread can follow without allocating: the position jumps (or playback pauses)
// when it reaches `at`.
struct MarkerJump
{
    enum class Kind : int
    {
        jump = 1,  // the position goes to `to` (Marker loop, Marker skip)
        pause = 2, // playback stops at `at` (Marker pause); Play continues from there
        // round 190ri (FL 2026 live): a Marker skip whose section ends on a Marker pause lands there and stops
        jumpThenPause = 3,
        // LYNX extra (issue #304, round 190sv; REAPER's action markers, markers::parseCommand): "!stop" stops playback at
        // `at` and the UI then does what Stop does (Transport::markerStops); "!metronome" switches the metronome at `at`
        // (`to`: 0 off, 1 on, 2 the other way) and playback goes on
        stop = 4,
        metronome = 5,
    };

    std::int64_t at = 0;
    Kind kind = Kind::jump;
    std::int64_t to = 0;
};

struct MarkerPlan
{
    static constexpr int maxJumps = 64;
    std::array<MarkerJump, maxJumps> jumps {}; // sorted by `at`
    int count = 0;
    std::int64_t wrapTo = 0;  // where Song mode goes back to at the song's end (FL's "Loop" marker; else 0)
    std::int64_t start = -1;  // FL's "Start" marker: Play from the song's beginning starts here (< 0 = none)
    std::int64_t songEnd = 0; // the song's end (> 0: overrides Song::songLength for the wrap)

    // the first jump in (from, to]: reached by playing from `from` to `to` (nullptr = none)
    const MarkerJump* firstIn (double from, double to) const noexcept
    {
        for (int i = 0; i < count; ++i)
        {
            const auto at = (double) jumps[(std::size_t) i].at;
            if (at > from && at <= to)
                return &jumps[(std::size_t) i];
            if (at > to)
                break;
        }
        return nullptr;
    }
};

// (`commands`: with the LYNX command markers, issue #304; the export's spans leave them out)
MarkerPlan makeMarkerPlan (const Song& song, bool commands = true);

// The transport's position is a double that moves by n · ticksPerSample per block, so a point it must stop at (the loop
// region's end, a marker jump, a quantized jump) is reached up to a rounding error early or late. Both the "how many
// samples until it" and the "has it been reached" tests take positions within transportTickEpsilon of the point as the
// point: before (round 167q), the remaining 192000.00000001 samples of a loop pass were rounded up, so every wrap played
// one sample more (100 wraps = 100 samples late).
constexpr double transportTickEpsilon = 1.0e-6;
inline bool transportReached (double position, double point) noexcept { return position >= point - transportTickEpsilon; }
// The samples to play from `position` until `point` (1 at least, `n` at most).
inline int transportSamplesUntil (double position, double point, double ticksPerSample, int n) noexcept
{
    if (ticksPerSample <= 0.0 || n <= 1)
        return std::max (1, n);
    const auto samples = std::ceil ((point - position - transportTickEpsilon) / ticksPerSample);
    return samples >= (double) n ? n : std::max (1, (int) samples);
}

// One step of the audio thread's transport (Song mode, playing): how many of the `n` samples to play before a marker
// jump / pause or the user's quantized jump (`pendingAt`, < 0 = none) falls due, and what happens after them.
// Real-time safe (no allocation).
struct MarkerStep
{
    int samples = 0;                    // play this many samples, then:
    const MarkerJump* jump = nullptr;   // this marker jump / pause is due, or
    bool userJump = false;              // the user's quantized jump is due
};
MarkerStep markerStep (const MarkerPlan& plan, double position, int n, double ticksPerSample, double pendingAt) noexcept;

// LYNX extra (issue #304, round 190sv): what a marker named "!command" does (markers::parseCommand)
struct MarkerCommand
{
    enum class Kind { none, stop, pause, jump, metronome };
    Kind kind = Kind::none;
    std::int64_t to = 0; // jump: the target tick
    int value = 2;       // metronome: 0 off, 1 on, 2 the other way
};

namespace markers
{
// "Quantize song jumps" (FL's Playlist menu): 0 Off, 1 Beats, 2 Bars, 3 2 bars, 4 4 bars, 5 8 bars. The tick where a
// jump asked at `position` happens (`position` itself when off).
std::int64_t quantizedJumpTick (const Song& song, double position, int quantize);

// Gives `marker` FL's action `action` (Marker::none ... Marker::keyScale): "Time signature" makes it a signature change
// (the song's current one at that point), any other action makes it a plain / action marker again.
void setAction (const Song& song, Marker& marker, int action);
// FL's Playlist menu › Time markers:
// "Add one every" N bars: plain markers on every N-th bar line of the time selection (else the whole song), named by
// their bar number; lines that already have a marker are skipped.
void addEvery (Song& song, int bars);
// "Add two..." (round 190ta; FL 2026 live check 11-30, the same EEMarkerAddTwo action as the Piano roll's): with a time
// selection [loopStart, loopEnd), a plain marker "<base> - start" at its start and "<base> - end" at its end ("start" /
// "end" with an empty base), also where markers already are. The number added (0 without a selection).
int addPair (Song& song, const std::string& base);
// "Add jump to next bar": a Marker skip at `tick` and a plain marker one bar later — playback skips that bar
// [SHOT fl_add_jump_next_bar.png]
void addJumpToNextBar (Song& song, std::int64_t tick);
// "Change to marker loop": the time selection becomes a marker loop (a Marker loop at its start, a marker at its end)
// and the selection is cleared
void changeToMarkerLoop (Song& song);
// Time markers › "Delete" (issue #281; FL 2026's manual: "Delete the marker/s in the time-line selection. If no selection
// is made then all markers are deleted."): the markers in the song's time selection [loopStart, loopEnd) go, or every
// marker when there is no selection. The number of markers removed.
int deleteInSelection (Song& song);
// FL's marker menu "Move content left / right" (round 190ri, FL 2026 live, flmark/m2*.flp; FL's manual: "moves this content to the
// left or right of the next markers content region. A markers 'content' is defined as those Clips between the current
// marker and the next"): the section from marker `index` to the next marker (or the song's end) and the section next to it
// (right: the following one; left: the one before, from the previous marker or bar 1) change places, with the clips that
// start in them and their markers. False (nothing changed) when there is no section on that side.
bool canMoveContent (const Song& song, int index, int direction);
bool moveContent (Song& song, int index, int direction);

// The Playlist's Time markers keys (round 167k, FL 2026's EEMarkerMainMenu):
// Ctrl+T "Add auto" (FUN_0122a070 → FUN_00e546a0): a plain marker at `tick` named "Auto", "Auto #2", "Auto #3"... (the
// first name no marker has); a marker already at `tick` is kept and nothing is added. The marker's index.
int addAuto (Song& song, std::int64_t tick);
// Shift+T "Place loop" (FUN_0122bb80): every song Loop marker goes; unless the old one was at `tick`, a Loop marker is
// placed at `tick` (the same key again takes it away)
void placeSongLoop (Song& song, std::int64_t tick);
// Shift+Alt+T "Add time signature change..." (FUN_0122bd20): a num/den change at `from` (floored to a beat); when the
// time selection ends at `to` > 0 before the song's end with no signature there, a change back to the signature that
// was in force at `from` is added at `to` (floored to a beat), so only the selection changes
void addSignatureChange (Song& song, std::int64_t from, std::int64_t to, int numerator, int denominator);
// the time signature in force at `tick` (the last signature marker at or before it, else the song's beats per bar / 4)
std::pair<int, int> signatureAt (const Song& song, std::int64_t tick);

// ---- LYNX extra (issue #304, round 190sv): REAPER-style command markers and =START / =END -----------------------------
// REAPER runs the actions in a marker's name that starts with '!' when playback passes it ("!1016" stops), and renders
// "the entire project" from a marker named =START to one named =END. LYNX keeps FL's marker actions as they are and adds
// both on top, for marker names only (nothing new is saved; FL never names a marker so):
//   !stop      (or REAPER's !1016)   playback stops there, and goes back as Stop does
//   !pause     (or !1008)            playback stops there; Play goes on from it (as FL's Marker pause)
//   !goto <n>  (or !jump <n>)        playback jumps to bar n, or to the marker named n when no bar number
//   !metronome [on|off]  (or !40364) switches the metronome at that point
// One command per marker, the first word after '!' (case does not matter). Song mode only, as FL's actions; the export
// ignores them (the export plays straight through, as it does FL's). Settings › LYNX extras switches each on or off.
bool& commandMarkersOn() noexcept; // the extra "markers.commands" (on by default)
bool& rangeMarkersOn() noexcept;   // the extra "markers.range" (=START / =END; on by default)
// the command a marker's name holds (none: no '!' first, an unknown word, a bar or marker that is not there, the extra off)
MarkerCommand parseCommand (const Song& song, const std::string& name);
// a marker named =START / =END (case does not matter; the first of each), or -1: the song range the export renders is cut
// to them (the extra off: -1 both)
std::int64_t rangeMarkerStart (const Song& song);
std::int64_t rangeMarkerEnd (const Song& song);
// the command's short text for the marker's hint (an English key for tr(): "Stop", "Go to bar {0}"... with `arg` for {0}),
// "" for none
std::string commandText (const Song& song, const std::string& name, std::string& arg);

// FL's name of an action ("Marker loop"...; English, for tr()), empty for none / unknown
const char* actionName (int action) noexcept;
// the action's short tag on the ruler (FL draws an icon): "" for plain markers
const char* actionTag (int action) noexcept;
} // namespace markers
} // namespace lynx
