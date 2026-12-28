#pragma once

#include "core/HostedSize.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::hostedsize
{
// The largest size a plugin's view may give a window (round 192a, core/HostedSize.h). Message thread
inline juce::Point<int> most()
{
    int w = 0, h = 0;
    double scale = 1.0;
    for (const auto& d : juce::Desktop::getInstance().getDisplays().displays)
    {
        w = juce::jmax (w, d.totalArea.getWidth());
        h = juce::jmax (h, d.totalArea.getHeight());
        scale = juce::jmax (scale, d.scale);
    }
    return { longestSide (w, scale), longestSide (h, scale) };
}

// `view` made as small as that when it is larger; true: it was
inline bool keepWithin (juce::Component& view, juce::Point<int> limit)
{
    if (view.getWidth() <= limit.x && view.getHeight() <= limit.y)
        return false;
    view.setSize (juce::jmin (view.getWidth(), limit.x), juce::jmin (view.getHeight(), limit.y));
    return true;
}
} // namespace lynx::hostedsize
