#pragma once

// Issue #390 (round 190ut): the Channel rack's knobs and mute switch on a multi-selection.
//
// FL Studio 2026 (checked live in round 190ut, raw/c03-c10 of /mnt/e/lynx-work/small3_190ut): with several channels
// selected, a drag of one channel's volume or pan knob changes that channel only, plain or with Shift, Ctrl (fine), Alt
// (a click resets) or Ctrl+Shift, and a click on its mute switch mutes that channel only. FL's way to mute several is the
// channel menu's "Mute selected" / "Unmute selected"; its Mixer moves the faders of selected strips together (manual).
// FL has no gesture for it, so these are two LYNX extras (Settings › LYNX extras, core/LynxExtras.h):
//  - "rack.shiftDragSelection", on by default: Shift+drag on a selected channel's volume or pan knob moves every selected
//    channel's, each by the same amount (FL's Shift does nothing on these knobs: the drag is the same as without it);
//  - "rack.selectionControls", off by default (it changes what FL's plain drag and click do): the plain drag, the reset
//    click and a click on the mute switch of a selected channel act on every selected channel. With the mute switch FL's
//    Ctrl, Shift and Alt clicks (solo, lock, filter-group solo) stay as they are.
// Ableton Live does the plain form (a mixer control of a selected track moves the other selected tracks' too).
//
// No JUCE: tests/Round190utTests.inc.

#include <algorithm>
#include <utility>
#include <vector>

namespace lynx::rackgroup
{
// the switches (message thread; ui-options.txt "rackShiftDragSelection" / "rackSelectionControls")
inline bool& shiftDrag() noexcept
{
    static bool on = true;
    return on;
}
inline bool& plainGestures() noexcept
{
    static bool on = false;
    return on;
}

enum class Control
{
    knob,      // volume or pan: a drag, or a reset click
    muteSwitch // a plain click on the mute switch
};

// Whether a gesture on channel `row` acts on every selected channel: `row` is one of two or more selected channels
// (`selected` sorted) and the switches say so. `shift` = Shift held at the press (a knob only).
inline bool acts (const std::vector<int>& selected, int row, Control control, bool shift, bool shiftDragOn, bool plainOn) noexcept
{
    if (selected.size() < 2 || ! std::binary_search (selected.begin(), selected.end(), row))
        return false;
    if (plainOn)
        return true;
    return control == Control::knob && shift && shiftDragOn;
}
inline bool acts (const std::vector<int>& selected, int row, Control control, bool shift) noexcept
{
    return acts (selected, row, control, shift, shiftDrag(), plainGestures());
}

// The other selected channels' values when the drag starts: they follow the dragged knob by the same amount
struct Group
{
    std::vector<std::pair<int, double>> others; // (channel, value at the press)
    double grabbed = 0.0;                       // the dragged knob's value at the press

    bool empty() const noexcept { return others.empty(); }
    void clear() noexcept { others.clear(); }
    // each channel's new value for the dragged knob at `value`, kept in [lo, hi]
    template <typename Set>
    void follow (double value, double lo, double hi, Set&& set) const
    {
        for (const auto& [channel, start] : others)
            set (channel, std::clamp (start + (value - grabbed), lo, hi));
    }
};
} // namespace lynx::rackgroup
