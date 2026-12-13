#pragma once

// Round 190xm (0.1.35's GitHub issues): the Playlist's mouse wheel, vertical zoom, paint stroke and right click.
//  - #488 / #489, LYNX extra plmouse::simpleWheelByTrack (Settings › LYNX extras, on by default): in the Simple layout a
//    notch of the mouse wheel scrolls one track, so a track's top always meets the pane's top whatever the tracks'
//    heights (BandLab's track list). Off: the wheel scrolls two default rows of pixels a notch (as before 0.1.35). A
//    trackpad's smooth scroll stays free. The Pattern and Clip-launch layouts keep their pixel scroll (FL's, Live's).
//  - #490, LYNX extra plmouse::zoomKeepsTrackTop (off by default: it changes what FL's Alt+wheel does): the vertical zoom
//    keeps the top of the track under the mouse where it is and the track grows downwards, instead of zooming around the
//    mouse.
//  - #477, LYNX extra plmouse::rightClickDeletesEverywhere (off by default): a right click on a Playlist clip deletes it
//    (FL's erase sweep) in the Clip-launch and Simple layouts too; the clip menu stays on the clip's menu icon, as in the
//    Pattern layout. The session clip grid keeps its own menu.
//  - #439: the paint stroke (the Paint tool, the Draw tool with Shift) paints to the left too: paintSlots. (Round 190xt, FL 2026
//    on screen: the stroke keeps the track it started on; the Playlist passes newTrack = false.)
// ui/WorkflowExtras.cpp keeps the switches in ui-options.txt. No JUCE: tests/Issues190xmPlTests.inc.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lynx::plmouse
{
inline bool simpleWheelByTrack = true;
inline bool zoomKeepsTrackTop = false;
inline bool rightClickDeletesEverywhere = false;

// #488 / #489: where a notch of the wheel scrolls to. `stops` (ascending) are the scroll positions that put a row's top
// at the pane's top; from `from`, `direction` > 0 goes to the first stop below it, < 0 to the last one above it (half a
// pixel counts as there). Past the last stop: the end of the scroll range. Clamped to 0..maxScroll.
inline double wheelStop (const std::vector<double>& stops, double from, int direction, double maxScroll)
{
    maxScroll = std::max (0.0, maxScroll);
    auto to = from;
    if (direction > 0)
    {
        const auto it = std::upper_bound (stops.begin(), stops.end(), from + 0.5);
        to = it != stops.end() ? *it : maxScroll;
    }
    else if (direction < 0)
    {
        const auto it = std::lower_bound (stops.begin(), stops.end(), from - 0.5);
        to = it != stops.begin() ? *(it - 1) : 0.0;
    }
    return std::clamp (to, 0.0, maxScroll);
}

// #439: a paint stroke lays copies at anchor + k * stride (the first copy is the anchor, k = 0). With the mouse at `tick`
// (snapped as the copies are), the copies to add: every slot from the one next to the anchor up to the mouse's own slot,
// in the order the mouse crossed them, rightwards or leftwards (before 0.1.35 only rightwards). On another track than the
// last copy's (`newTrack`), the anchor's slot too when the mouse is still in it (a stroke straight up or down). Slots
// that would start before 0 are left out; at most `limit` copies. `anchor` becomes the mouse's slot.
struct PaintStep
{
    std::vector<std::int64_t> starts;
    std::int64_t anchor = 0;
};

inline PaintStep paintSlots (std::int64_t anchor, std::int64_t stride, double tick, bool newTrack, int limit = 64)
{
    stride = std::max<std::int64_t> (1, stride);
    auto k = (std::int64_t) std::floor ((tick - (double) anchor) / (double) stride);
    k = std::max (k, -(anchor / stride)); // (no slot before 0)
    PaintStep step;
    step.anchor = anchor + k * stride;
    if (k == 0)
    {
        if (newTrack)
            step.starts.push_back (anchor);
        return step;
    }
    const auto dir = k > 0 ? 1 : -1;
    for (std::int64_t j = dir; (int) step.starts.size() < limit; j += dir)
    {
        step.starts.push_back (anchor + j * stride);
        if (j == k)
            break;
    }
    return step;
}

// #484: the Slice tool's cut (and its line) with snap off: the whole tick NEAREST the pointer's tip (positions are whole
// ticks: 960 a quarter note, FL's finest timebase), not the one left of it, so the tip is never more than half a tick from
// the line. With snap on: the nearest grid line, as before.
constexpr double sliceRounding (bool snapOn, std::int64_t gridTicks) noexcept
{
    return snapOn ? (double) gridTicks / 2.0 : 0.5;
}
} // namespace lynx::plmouse
