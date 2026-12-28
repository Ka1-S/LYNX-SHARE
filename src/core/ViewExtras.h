#pragma once

// Round 190so (0.1.33 block A3): the toolbar's and the workspace's switches of the Playlist view group (LYNX extras, each in
// Settings › LYNX extras; ui/WorkflowExtras.cpp keeps them in ui-options.txt). No JUCE.
//  - toolbarextras::meterValues (#294): the output meter's held peaks as numbers beside its bars. FL 2026 shows the level
//    only in the hint bar while the mouse is over its meter ("Peak meter (master) -18.25dB 0.12", live check 190so tb2).
//  - toolbarextras::secondaryTime (#343): a second, smaller time readout beside the song position (REAPER's "Secondary
//    time unit", Logic's two-line display). FL's time panel shows one unit at a time (its right-click menu, tb4c).
//  - emptyworkspace::doubleClick (#305): a double click on the empty workspace shows the Playlist. FL 2026 does nothing
//    there (double and right click pixel-identical, w2-w4).

namespace lynx::toolbarextras
{
inline bool meterValues = true; // (on by default: the coordinator's 190so review, +0.2..0.5 % a toolbar frame)

// The second readout's unit (the time display's right-click menu › Secondary time unit). `automatic`: the other kind of
// the main display's (time while it shows bars or beats, bars while it shows time or SMPTE).
enum class Secondary : int { none = 0, automatic, bars, clock, smpte, beats };
inline bool secondaryTime = false;           // the switch (Settings › LYNX extras)
inline Secondary secondaryUnit = Secondary::automatic;

// What the second readout shows for a main display showing time (`mainShowsTime`: M:S:CS or SMPTE) or bars.
inline Secondary resolve (Secondary unit, bool mainShowsTime) noexcept
{
    if (unit == Secondary::automatic)
        return mainShowsTime ? Secondary::bars : Secondary::clock;
    return unit;
}

// Round 190ss (0.1.33 block C):
//  - pinnedActions (#352): actions pinned from the command palette show as toolbar buttons (their own row, or the Pinned
//    actions panel). Shows nothing until something is pinned. FL 2026 has no palette (on by default: no FL gesture taken).
//  - keyboardMiddleClick (#307): a middle click on the typing-keyboard button opens the instrument the typing keyboard
//    plays (else the Channel rack). FL 2026 does nothing on that click (live check 190ss, raw/fl-13a/b).
//  - headerRoom (#300): a linked track header made wider keeps its fader at 150 px and shows an I/O column in the room
//    (REAPER's TCP); off: the fader stretches with the column, as before 0.1.33.
inline bool pinnedActions = true;
inline bool keyboardMiddleClick = true;
inline bool headerRoom = true;

inline int unitToInt (Secondary s) noexcept { return (int) s; }
inline Secondary unitFromInt (int v) noexcept { return v >= 0 && v <= (int) Secondary::beats ? (Secondary) v : Secondary::automatic; }
} // namespace lynx::toolbarextras

namespace lynx::emptyworkspace
{
inline bool doubleClick = true;
} // namespace lynx::emptyworkspace

// Round 193c (Q60, decision D6): the video window stays above LYNX's main window (not above other programs), so a click in
// the Playlist doesn't send it behind; its right-click menu's "Always on top" still puts it above everything
namespace lynx::videoextras
{
inline bool windowAboveLynx = true;
} // namespace lynx::videoextras
