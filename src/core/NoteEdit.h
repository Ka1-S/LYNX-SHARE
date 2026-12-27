#pragma once

// Note editing operations used by the Piano Roll (selection, copy/paste,
// quantize...). They work with indices into Pattern::notes. No JUCE, testable.

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "core/Song.h"
#include "core/FlSettings.h"

namespace lynx::noteedit
{
// Sorts items with a `start` field (notes, clips) and updates `tracked` (indices) to the new positions.
template <typename T>
void sortByStartTracking (std::vector<T>& items, std::vector<int>& tracked)
{
    std::vector<int> order (items.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = (int) i;

    std::stable_sort (order.begin(), order.end(),
                      [&] (int a, int b) { return items[(std::size_t) a].start < items[(std::size_t) b].start; });

    std::vector<int> newIndex (order.size());
    std::vector<T> sorted;
    sorted.reserve (order.size());

    for (std::size_t j = 0; j < order.size(); ++j)
    {
        newIndex[(std::size_t) order[j]] = (int) j;
        sorted.push_back (items[(std::size_t) order[j]]);
    }

    items = std::move (sorted);

    for (auto& i : tracked)
        if (i >= 0 && i < (int) newIndex.size())
            i = newIndex[(std::size_t) i];
}

// Sorts the notes by start and updates `tracked` (indices) to the new positions.
void sortTracking (Pattern& pattern, std::vector<int>& tracked);

// Removes the notes at the given indices (in any order, duplicates ignored).
void remove (Pattern& pattern, std::vector<int> indices);

// Copies of the notes at the given indices, in start order.
std::vector<Note> copy (const Pattern& pattern, const std::vector<int>& indices);

// Appends `notes` shifted by `offset` ticks; channel >= 0 forces the channel.
// Returns the indices of the new notes (the vector is not re-sorted).
std::vector<int> paste (Pattern& pattern, const std::vector<Note>& notes, std::int64_t offset, int channel = -1);

// Start of the first note and end of the last (0, 0 if empty).
void span (const std::vector<Note>& notes, std::int64_t& start, std::int64_t& end);

// Duplicates the notes right after themselves (like FL's Ctrl+B): the offset is the
// span length rounded up to a multiple of `grid`. Returns the new indices.
std::vector<int> duplicate (Pattern& pattern, const std::vector<int>& indices, std::int64_t grid);

// Ctrl+B / Duplicate, FL's rule (issue #558, round 192e; docs/analise/REA_rodada192e.md), for notes and for clips:
//  - without a time selection the copy starts exactly where the last of the sources ends (a note of no length counts one
//    step): no rounding to the grid or to bars;
//  - with one, its length is the distance, for every source, inside it or not (repeatTime for clips), and it moves on by
//    its own length (movedTimeSelection);
//  - if every copied note would then overlap a note of its channel and key that is there already (the sources too), all of
//    them move one step further, once and whatever the snap, so no copy hides on another note. Notes only: FL lets clips
//    overlap.
// "Select all" makes a time selection over the whole pattern, which ends on a bar line, so select all + duplicate repeats in time.
std::vector<int> duplicateAfter (Pattern& pattern, const std::vector<int>& indices);
std::vector<int> duplicateAfter (std::vector<Clip>& clips, const std::vector<int>& indices);
std::vector<int> duplicateBy (Pattern& pattern, const std::vector<int>& indices, std::int64_t offset);
// Those of `indices` that a time selection takes: every note it touches, one that began before it too (as clipsInTime; FL).
std::vector<int> notesInTime (const std::vector<Note>& notes, const std::vector<int>& indices, std::int64_t from, std::int64_t to);

// The Clip-launch layout's Duplicate and the clip view's button: the copy goes whole bars later, the selection's span
// rounded up to bars (notes over steps 1-8 -> bar 2, over 1-24 -> bar 3), so a riff repeats in time even when its last note
// ends before the bar line. (Every layout until issue #558: round 170h read it from FL after a Ctrl+A.)
std::vector<int> duplicateBars (Pattern& pattern, const std::vector<int>& indices, Meter meter);

// Rounds the notes' start to the nearest multiple of `grid` (length kept).
void quantize (Pattern& pattern, const std::vector<int>& indices, std::int64_t grid);

// Rounds start and end to the nearest multiple of `grid` (the length stays at least one grid unit).
void quantizeFull (Pattern& pattern, const std::vector<int>& indices, std::int64_t grid);

// Moves the notes by (deltaTicks, deltaKeys), clamping so none leaves [0, ...) and [0, 127].
// Returns the offset actually applied.
void move (Pattern& pattern, const std::vector<int>& indices, std::int64_t& deltaTicks, int& deltaKeys);

// --- quick note operations (each is one undo step in the Piano Roll) -----------------

// Splits note `index` at `tick` (absolute) when the tick is strictly inside it. The original keeps the
// head; the tail is appended. Returns the tail's index, or -1 when nothing was split.
int split (Pattern& pattern, int index, std::int64_t tick);

// Chop to grid: cuts every note at each multiple of `grid` that falls inside it. Returns the indices of
// all the resulting pieces (originals included; the vector is not re-sorted).
std::vector<int> chop (Pattern& pattern, const std::vector<int>& indices, std::int64_t grid);

// Join: merges notes of the same channel and key that touch (end == next start) or overlap into one
// note (the first one's properties are kept). Returns the number of notes removed.
int join (Pattern& pattern, const std::vector<int>& indices);

// Legato: each note (per channel) lasts until the next later start among the given notes; notes that
// start together (a chord) end together. The last ones keep their length.
void legato (Pattern& pattern, const std::vector<int>& indices);

// Shrink to grid: every length becomes one grid unit.
void shrinkToGrid (Pattern& pattern, const std::vector<int>& indices, std::int64_t grid);

// Rotate within the bar: moves the notes `steps` grid units (negative = left), wrapping inside the
// whole bars the notes start in (`bar` = ticks per bar).
void rotate (Pattern& pattern, const std::vector<int>& indices, std::int64_t grid, std::int64_t bar, int steps);

// --- grid --------------------------------------------------------------------------

// The multiple of `step` at or before `tick` (step <= 1: whole ticks).
std::int64_t snapDown (double tick, std::int64_t step);

// The multiple of `step` nearest to `tick`, a tie going to the later one (step <= 1: whole ticks). FL puts the song
// position on the grid line nearest to a click in the Playlist's ruler (round 169d, [SHOT] r169d f32–f34: Bar snap,
// clicks at bar 5.33 / 5.5 / 5.83 → 5:01, 6:01, 6:01), not on the line before it.
std::int64_t snapRound (double tick, std::int64_t step);

// The candidate closest to `tick` within `maxDistance` ticks (the first of two as close); nothing: none is.
std::optional<std::int64_t> nearestOf (double tick, const std::vector<std::int64_t>& candidates, double maxDistance);

// The candidate closest to `tick` when it lies within `maxDistance` ticks; otherwise snapDown (tick, fallbackStep).
std::int64_t snapNearest (double tick, const std::vector<std::int64_t>& candidates, double maxDistance, std::int64_t fallbackStep);

// An edge of a time range drawn on a ruler (issue #565; FL's FUN_00e5a620 / FUN_00e5a350, REA_rodada192e.md): the grid line
// nearest to `tick` for the start as for the end, never before the start of the song; step <= 1 (no snap, Alt): the nearest
// whole tick. `edges` (LYNX's "Events" snap): one within `maxDistance` ticks goes first.
std::int64_t rangeEdge (double tick, std::int64_t step, const std::vector<std::int64_t>& edges = {}, double maxDistance = 0.0);

// The finest of the usual grid steps (1/4 step, 1/2 step, step, beat, bar, then whole multiples of bars)
// whose width on screen is at least `minPixels`, i.e. the lines the editor draws ("Screen" grid).
// `beat`: the signature's (round 193d: 480 in x/8).
std::int64_t screenStep (double pixelsPerTick, std::int64_t bar, double minPixels = 16.0, std::int64_t beat = ppq);

// The step of FL's "Line" and "Cell" snaps at a zoom (round 190ax; FL 2026 FLEngine FUN_00e59e90, which both modes
// share: they differ in how a position is rounded, not in the step; docs/analise/REA_rodada190ax.md). With `min` =
// minPixels truncated to whole pixels (FL: 10), the first of these that holds:
//   a step is at least `min` wide                        -> one step
//   two steps are (not in x/16 with an odd numerator)    -> two steps (half a beat in x/4)
//   a beat is                                            -> one beat
//   two beats are, and the numerator is even             -> two beats
//   otherwise                                            -> one bar, doubled while narrower than `min` (up to 32 bars)
// So it is never finer than a step, however far in the zoom goes. (FL's one exception, 1 tick at its maximum zoom of
// 8 px per tick, is not drawn: since round 190qr (issue #277) LYNX's Playlist and Piano roll reach that zoom too,
// maxPixelsPerTick, but at LYNX's 960 PPQ a tick line every 8 px would be a wall of lines.)
// numerator / denominator: the time signature (a beat is 16 / denominator steps, a bar `numerator` beats).
std::int64_t flLineStep (double pixelsPerTick, int numerator, int denominator = 4, double minPixels = 10.0);

// "bar:step:tick" (bar and step from 1, tick from 0; 16 steps per 4/4 bar) <-> ticks.
std::string formatTime (std::int64_t ticks, Meter meter, bool isLength = false); // lengths count bars and steps from 0
bool parseTime (const std::string& text, Meter meter, std::int64_t& ticks, bool isLength = false);

// --- Playlist clips ------------------------------------------------------------------

// Moves the clip's left edge to `newStart` without moving its content (the offset follows). The start
// cannot go before the content's beginning (offset 0) nor past end - minLength.
void trimStart (Clip& clip, std::int64_t newStart, std::int64_t minLength);

// Slip: moves the content under the clip by `delta` ticks (positive = later); the clip stays put.
// The offset never goes below 0.
void slip (Clip& clip, std::int64_t delta);

// The Playlist's paint brush (round 169d, issue #32): a copy it would paint over a clip of the same source (pattern,
// audio channel, automation) on the same track. FL's brush does not stack one there ([SHOT] r169d f37–f39: a stroke
// from bar 1 across clips of the same pattern at bars 2–6 adds only bar 1's; deleting bar 3's leaves nothing under it).
// Stacked copies played the pattern twice ("later on playback they sound doubled (louder)").
bool paintWouldStack (const std::vector<Clip>& playlist, const Clip& c);

// Issue #348 (round 190sq): how far apart the Playlist's paint brush puts its copies. FL 2026 (checked live, shots/
// 348-fl2026-paint-stepping.png): with snap on, the clip's length rounded UP to whole snap steps (a 0.65-beat one-shot at
// Beat snap: every beat; a 1.73-beat one: every 2 beats at Beat, every 7 steps at Step; 2.8 beats: every 12 steps), so
// each copy starts on the grid as one placed by hand; with snap off ("(none)", Alt) end to end. `grid` <= 1: no snap.
std::int64_t paintStride (std::int64_t length, std::int64_t grid);

// Inserts `length` ticks of silence at `at`: clips starting at or after it (and markers) move right.
void insertTime (std::vector<Clip>& clips, std::vector<Marker>& markers, std::int64_t at, std::int64_t length);

// Removes [from, to) from the timeline: what lies inside is deleted, clips crossing an edge are cut,
// and everything after `to` (clips and markers) moves left.
void deleteTime (std::vector<Clip>& clips, std::vector<Marker>& markers, std::int64_t from, std::int64_t to);

// Playlist › Edit › "Slice & insert space" (Ctrl+Alt+Ins; EESliceInsSpaceAction, Tag 0 → FUN_00eb35f0 / FUN_00e3b2b0,
// round 189e): the clips crossing `at` are cut there first, then `length` ticks are inserted as insertTime does.
void sliceInsertTime (std::vector<Clip>& clips, std::vector<Marker>& markers, std::int64_t at, std::int64_t length);

// Playlist › Edit › "Trim selection" (EETrimSpaceAction → FUN_00eb35f0, its "trim space" branch, round 189e): the space
// after `to` (to the end of the song) and then the space before `from` are deleted as deleteTime does, so only the time
// selection is left, at the song start.
void trimTime (std::vector<Clip>& clips, std::vector<Marker>& markers, std::int64_t from, std::int64_t to);

// Indices of the clips that overlap [from, to).
std::vector<int> clipsInTime (const std::vector<Clip>& clips, std::int64_t from, std::int64_t to);

// Repeats the time selection [from, to) right after itself: copies of `sources` (or, if empty, of the
// clips that start inside it) shifted by its length. Returns the new indices.
std::vector<int> repeatTime (std::vector<Clip>& clips, std::int64_t from, std::int64_t to, std::vector<int> sources);

// --- ripple editing and time-selection moves (docs/WORKFLOW_FL.md P2) -------------------------

// Ripple delete: removes the clips and closes each gap: on the same track, the clips after a removed
// clip move left by its length.
void rippleDelete (std::vector<Clip>& clips, std::vector<int> indices);

// Ripple resize: clip `index` gets `newLength` (at least 1) and every later clip on its track moves by the
// change, so nothing after it overlaps or opens a gap.
void rippleResize (std::vector<Clip>& clips, int index, std::int64_t newLength);

// Moves (or copies) what lies inside the time selection [from, to) by `delta` ticks: clips crossing its
// edges are cut there first, so only the part inside moves. Returns the indices of the moved clips (or
// of the copies). The start never goes below 0.
std::vector<int> moveTimeRange (std::vector<Clip>& clips, std::int64_t from, std::int64_t to, std::int64_t delta, bool copy);

// --- Playlist tracks and clips (docs/WORKFLOW_FL.md P2: clip and track menus) ------------------

// Cuts clip `index` at every multiple of `grid` (song time) inside it. Returns the indices of all pieces.
std::vector<int> chopClip (std::vector<Clip>& clips, int index, std::int64_t grid);

// Inserts an empty track at `track` (the clips there and below move down); every arrangement follows.
void insertTrack (Song& song, int track);
// Removes track `track` and its clips (the tracks below move up), in every arrangement.
void removeTrack (Song& song, int track);
// Swaps two tracks (their clips and headers), in every arrangement.
void swapTracks (Song& song, int a, int b);
// FL's Move up / down of the selected Playlist tracks (round 190ri, FL 2026 live): a run of tracks moves as one block past the
// next track up / down, or past that track's whole group (a group header and its members); tracks not in one run move
// one by one. `count` = the rows shown. Returns where the tracks are now.
std::vector<int> moveTrackBlock (Song& song, std::vector<int> tracks, int direction, int count);
// Solo: `track` plays alone (every other track muted); on the only unmuted track it unmutes all.
// `memory` (round 190bx, core/FlSettings.h; null = none kept): the solo remembers every track's mute switch; with
// `restore` (FL's General › "Restore previous state after solo") the un-solo puts them back instead of unmuting
// everything.
void soloTrack (Song& song, int track, int trackCount, flsettings::SoloMemory* memory = nullptr, bool restore = false);
// FL's channel solo (FUN_00ffaaa0, REA_rodada167l §5): `channel` plays and every other channel is muted, except the
// ones with "Lock active/mute state"; on a channel already playing alone (among the unlocked ones) every channel the
// solo touched plays again (`memory` / `restore`: as soloTrack's).
void soloChannel (Song& song, int channel, flsettings::SoloMemory* memory = nullptr, bool restore = false);
// FL's Alt+click on a channel's mute switch (round 190mv, DE-12; capture 190mv A4): the solo within the channel's filter
// group — the channel plays and the other channels of its group are muted (the channels without a group are one group,
// FL's "Unsorted"); other groups and the locked channels keep theirs. Again on the channel heard alone in its group:
// the whole group plays.
void soloChannelInGroup (Song& song, int channel);

// --- Playlist track groups (FL's "Group with above track", REA round 104) -----------------------------
// A track with `grouped` set belongs to the group of the nearest ungrouped track above it: the header.
bool isGroupHeader (const Song& song, int track);            // the next track is grouped with it
int groupHeaderOf (const Song& song, int track);             // the header of the track's group (itself for a header), -1 if none
std::vector<int> groupMembers (const Song& song, int header); // the grouped tracks under a header
bool isFoldedAway (const Song& song, int track);             // a member of a collapsed group (drawn as a thin row)
void groupWithAbove (Song& song, int track);                 // no-op on track 0
void ungroupTrack (Song& song, int track);                   // a member leaves its group (headers stay)
void setGroupCollapsed (Song& song, int track, bool collapsed); // the group of `track`
void colourGroup (Song& song, int track);                    // "Auto color group": members take the header's colour

// --- Round 190jf (slice B17): folders = nested track groups (LYNX; FL's groups are one level) and FL's group mute / solo ----
// The functions above are nest-aware: a header is any track followed by a deeper one, its members are every track of its
// folder (sub-folders included), a track is folded away when any folder it is in is collapsed.
int folderDepth (const Song& song, int track);                     // 0 = not grouped; `grouped ? 1 + nest : 0`
int folderParent (const Song& song, int track);                    // the header of the folder it is directly in, −1 = none
int folderEnd (const Song& song, int header);                      // the last track of the folder (`header` itself when none)
std::vector<int> folderChildren (const Song& song, int header);    // the tracks directly in the folder
// Every track is at most one level deeper than the track above it (the first track at 0). Returns true when it changed.
bool normalizeFolders (Song& song);
// FL's group mute / solo (manual, Playlist › Mute / Solo: "(Alt+Click) the Mute icon for any member of the group",
// Alt+left = mute, Alt+right = solo): the tracks of the group `track` is in — a header's own folder, else its parent's
// folder (the header included). Mute: every track takes the clicked track's flipped state. Solo: the group plays and
// every other track is muted; on a group already playing alone everything plays again (or, with `restore`, what
// played before). Both return false when the track is in no group.
std::vector<int> groupMuteSet (const Song& song, int track);
// `insertOf` (rollup 0.1.30, round 190jf × 190ib): the mixer insert a linked header's M button mutes (≤ 0: none), for
// the Playlist tracks linked to the mixer. Their LED is lit by the track's mute or by the insert's, so the clicked
// track's state is that lit state, and a group switched back on also unmutes its linked inserts: every LED of the
// group goes out, as every LED came on. Empty: FL's groups (the Playlist mutes only).
bool muteGroup (Song& song, int track, const std::vector<int>& insertOf = {});
bool soloGroup (Song& song, int track, int trackCount, flsettings::SoloMemory* memory = nullptr, bool restore = false);
// Moves `track` with its folder so that it starts at the old index `before` (count = to the end), at folder `depth`
// (clamped to what the place allows: at most one deeper than the track above). The clips follow. Returns the track's
// new index, −1 when nothing moved. LYNX's Alt+drag of a track header (B17).
int moveFolder (Song& song, int track, int before, int depth);
int maxFolderDepthAt (const Song& song, int before, int track); // the deepest `moveFolder` allows there
bool nestTrack (Song& song, int track);   // one level deeper (with its folder), under the track above
bool unnestTrack (Song& song, int track); // out of its folder: below the folder, one level up

// --- Piano roll note template and Alt+wheel (round 166e, FL 2026 measured in docs/analise/REA_rodada166e.md) --------
// FL: clicking a note (or Alt+wheel-editing the nearest one) makes its properties the ones new notes get. Velocity and
// pan were measured; release, fine pitch and mod X / Y travel with them (the length already did: lastLength).
struct NoteTemplate
{
    float velocity = Note {}.velocity, pan = Note {}.pan, release = Note {}.release, finePitch = Note {}.finePitch;
    float modX = Note {}.modX, modY = Note {}.modY;

    void takeFrom (const Note& n) noexcept
    {
        velocity = n.velocity;
        pan = n.pan;
        release = n.release;
        finePitch = n.finePitch;
        modX = n.modX;
        modY = n.modY;
    }
    void applyTo (Note& n) const noexcept
    {
        n.velocity = velocity;
        n.pan = pan;
        n.release = release;
        n.finePitch = finePitch;
        n.modX = modX;
        n.modY = modY;
    }
};

// FL's Alt+wheel with nothing selected: the note of `candidates` nearest to the mouse at (tick, key), measured in
// pixels to the note's rectangle (`pixelsPerTick` across, `rowHeight` per key); −1 when there are none.
inline int nearestNote (const std::vector<Note>& notes, const std::vector<int>& candidates, double tick, int key, double pixelsPerTick,
                        double rowHeight)
{
    int best = -1;
    double bestDistance = 0.0;
    for (auto i : candidates)
    {
        if (i < 0 || i >= (int) notes.size())
            continue;
        const auto& n = notes[(std::size_t) i];
        const auto dx = std::max ({ 0.0, (double) n.start - tick, tick - (double) (n.start + n.length) }) * pixelsPerTick;
        const auto dy = (double) std::abs (n.key - key) * rowHeight;
        const auto d = dx * dx + dy * dy;
        if (best < 0 || d < bestDistance)
        {
            best = i;
            bestDistance = d;
        }
    }
    return best;
}

// FL's editor arrow keys on a selection (ShortcutsModule EEShiftU/D, EEShiftU12/D12, EEShiftL/R, round 167j):
// Shift+Up/Down = a semitone, Ctrl+Up/Down = an octave, Shift+Left/Right = one grid step. The plain arrows act like
// Shift (a LYNX extra). Ctrl+Shift+Left/Right (rotate), Ctrl+Left/Right and Alt are not arrow moves.
struct ArrowMove
{
    bool handled = false;
    int keys = 0;      // semitones
    int gridSteps = 0; // multiples of the grid
};

enum class Arrow { up, down, left, right };

inline ArrowMove arrowMove (Arrow arrow, bool ctrl, bool shift, bool alt) noexcept
{
    if (alt)
        return {};
    if (arrow == Arrow::up || arrow == Arrow::down)
    {
        if (ctrl && shift)
            return {};
        const auto sign = arrow == Arrow::up ? 1 : -1;
        return { true, sign * (ctrl ? 12 : 1), 0 };
    }
    if (ctrl)
        return {};
    return { true, 0, arrow == Arrow::right ? 1 : -1 };
}

// --- Piano roll Select / Edit items of FL's editor menu (round 168g, docs/analise/REA_rodada168g.md) -------------------
// Select one at random (Shift+R) / more at random (Shift+M) (EESelRndAction → FUN_00eb2510): adds random notes of
// `channelNotes` that are not selected yet to `selection`: one, or (more) half as many as the channel has (rounded
// down, at least the ones left). Returns the new selection (sorted).
std::vector<int> selectRandomMore (const Pattern& pattern, const std::vector<int>& channelNotes, std::vector<int> selection, bool more,
                                   std::uint32_t seed);
// Select odd (Shift+O, EESelSwingAction → FUN_00eb2b70: "Select odd (swung) notes"): adds the notes whose start rounds to
// an odd multiple of `step` (FL: one step = PPQ / 4) to `selection`. Returns the new selection (sorted).
std::vector<int> selectOddSteps (const Pattern& pattern, const std::vector<int>& channelNotes, std::vector<int> selection, std::int64_t step);

// Insert space / Slice & insert space / Delete space / Trim (EEInsSpaceAction → FUN_00eb35f0 / FUN_00e3b2b0) on the
// time selection [from, to) of the notes `channelNotes`. Insert: every note starting at or after `from` moves right by
// to - from (`slice`: the notes crossing `from` are cut there first, so their tails move). Delete: the notes crossing
// `from` and `to` are cut there, the ones starting inside are removed and the later ones move left. Returns the
// indices of the notes that moved (FL selects them); pattern markers follow (moved / removed like the notes).
std::vector<int> insertSpace (Pattern& pattern, const std::vector<int>& channelNotes, std::int64_t from, std::int64_t to, bool slice);
std::vector<int> deleteSpace (Pattern& pattern, const std::vector<int>& channelNotes, std::int64_t from, std::int64_t to);
// Trim (FUN_00eb35f0, the "trim space" branch): deletes the space after `to` (to the pattern's end `end`) and before
// `from`, so only the time selection is left, at the start of the pattern.
void trimToSelection (Pattern& pattern, int channel, std::int64_t from, std::int64_t to, std::int64_t end);

// The Piano roll's pattern time markers (FL's Piano roll › Time markers, the same EEMarker* items as the Playlist's on
// the pattern's own list, editor +0xd84; .flp: inside the pattern's events). Add one (Alt+T, FUN_0122b0d0 Tag 0: the
// name dialog, then FUN_00e543b0 type 0): the new marker's index.
int addPatternMarker (Pattern& pattern, const Marker& marker);
// Ctrl+T "Add auto": "Auto", "Auto #2"... at `tick`; a marker already there is kept (its index is returned)
int addPatternAutoMarker (Pattern& pattern, std::int64_t tick);
// Time markers › "Add one every" › Bar / 2 / 4 / 8 bars (round 190ta; FL's EEMenu EEMarkerAddEvery1..8Menu, the Playlist's
// items on the pattern's own list): a plain marker named by its bar number on every `bars`-th bar line of [from, to)
// (the time selection; from < 0: the whole pattern, 0 .. `end`); bar lines that already have a marker are skipped. The
// number of markers added.
int addPatternMarkersEvery (Pattern& pattern, int bars, std::int64_t from, std::int64_t to, std::int64_t end, Meter meter);
// Time markers › "Add two..." (round 190ta; FL's EEMarkerAddTwoMenu, FL 2026 live check 11-30, rea033_190ta raw/h04c..h09c):
// enabled only with a time selection; FL asks a "Marker base name" and adds a plain marker at the selection's start named
// "<base> - start" and one at its end named "<base> - end" ("start" / "end" with an empty base), also where markers
// already are. The number of markers added (0 without a selection).
int addPatternMarkerPair (Pattern& pattern, std::int64_t from, std::int64_t to, const std::string& base);
// Time markers › "Delete" (round 190ta; FL's EEMarkerDelAllMenu, as the Playlist's since #281): the pattern's markers in
// the time selection [from, to), or every marker when there is none (from < 0). The number removed.
int deletePatternMarkersIn (Pattern& pattern, std::int64_t from, std::int64_t to);
// Round 190ta: FL's Select time around selection (Ctrl+Enter) in the Piano roll: [first start, last end) of the notes
// `selected` ({-1, -1} when none); and Select previous / next time (Ctrl+Left / Right): [from, to) moved by its own length
// (`direction` -1 / +1), {-1, -1} when there is no selection or it would start before 0
std::pair<std::int64_t, std::int64_t> spanOf (const std::vector<Note>& notes, const std::vector<int>& selected);
std::pair<std::int64_t, std::int64_t> movedTimeSelection (std::int64_t from, std::int64_t to, int direction);
// Shift+Alt+T (FUN_0122b0d0 Tag 2): a num/den change at `from` (floored to a beat) named "num/den" (FL's "%d/%d"); with a
// time selection ending at `to`, the signature in force before comes back there (unless a change is already there)
void addPatternSignatureChange (Pattern& pattern, std::int64_t from, std::int64_t to, int numerator, int denominator, Meter meter);
// the pattern's signature at `tick`: its last signature marker at or before it, else the song's meter
std::pair<int, int> patternSignatureAt (const Pattern& pattern, std::int64_t tick, Meter meter);
// FL's Paint tool in the Piano roll (round 189o; FLEngine 2026 [DECOMP] FUN_00e5cd20: mode 0x11 "mono paint" when
// Shift != General › "Monophonic painting in piano roll", PRPaintMode, off by default): with the option on, a plain
// stroke paints monophonically and Shift paints chords / layers as before.
inline bool monophonicPaint (bool shiftDown, bool monophonicOption) noexcept { return shiftDown != monophonicOption; }

} // namespace lynx::noteedit
