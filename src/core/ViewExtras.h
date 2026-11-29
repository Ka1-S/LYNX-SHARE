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

inline int unitToInt (Secondary s) noexcept { return (int) s; }
inline Secondary unitFromInt (int v) noexcept { return v >= 0 && v <= (int) Secondary::beats ? (Secondary) v : Secondary::automatic; }
} // namespace lynx::toolbarextras

namespace lynx::emptyworkspace
{
inline bool doubleClick = true;
} // namespace lynx::emptyworkspace
