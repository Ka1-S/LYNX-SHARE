#pragma once

// Round 190im: the off-screen picture routes draw views that are not on the desktop, so juce::Component::isShowing() is
// false for them and their live frame steps (playhead, picker marks, activity strips) would do nothing. A route that
// needs those steps sets this flag; the steps then take the view as shown. Never set by the app itself.

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/CoveredBySibling.h"

namespace lynx::ui
{
inline bool& showingForShots() noexcept
{
    static bool on = false;
    return on;
}
inline bool showingOrShot (const juce::Component& c) { return c.isShowing() || showingForShots(); }

// (rollup 0.1.30; shared by round 190y7) `c` or one of its parents lies wholly under a later, visible, opaque sibling (a
// maximised panel's frame): repainting it would only make that sibling paint again (core/CoveredBySibling.h)
inline bool hiddenBehindOpaque (const juce::Component& c) { return covered::behindOpaqueSibling (c); }
} // namespace lynx::ui
