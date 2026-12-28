#pragma once

// Issue #274 (round 190qr), a LYNX extra (on by default since round 190ro, EXTRAS-2.md ON-1: it only shows where FL shows
// no handle at all, and a press beside its half circle still moves the clip): the Playlist's clip gain handle stays in view.
// FL Studio 2026 draws an audio clip's gain handle (a semicircle on its bottom edge) in the middle of the clip, so when
// one zooms in on a long clip its middle is often off screen and the handle with it (REAPER keeps its item volume in the
// item's title bar). On: the handle sits in the middle of the part of the clip that shows; with the whole clip in view that is
// where FL has it. (Until round 192e it left the clip's middle only once that was off screen: at the view's edge just before,
// it jumped to the middle of the view the step after; the reporter's second pair of screenshots.) Settings › LYNX extras,
// ui-options.txt "gainHandleFollowsView".
// The issue's other option (round 192e), "clipGainInTitle", off by default because a press there moves the clip in FL: with
// the mouse over an audio clip its gain is a number at the right end of its title bar, which drags and opens the menu as the
// handle does.

namespace lynx::cliphandle
{
inline bool& gainFollowsView() noexcept
{
    static bool on = true;
    return on;
}
inline bool& gainInTitle() noexcept
{
    static bool on = false;
    return on;
}
} // namespace lynx::cliphandle
