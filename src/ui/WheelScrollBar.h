#pragma once

// Issue #336 (round 190sk, audio2000, Linux): the wheel over the Playlist's vertical scroll bar crept up a pixel a notch
// and did nothing downwards. JUCE's ScrollBar scrolls by its "single step" (0.1 by default) times ten times the wheel's
// delta: a tenth of a pixel or so a notch on bars whose range is in pixels, and the views keep a whole-pixel scroll
// position, so the step down was rounded away. The editors' own bars now pass the wheel to their view, which scrolls as
// it does over the grid (FL scrolls the view the same over its scroll bar and over the tracks).

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace lynx::ui
{
class WheelScrollBar final : public juce::ScrollBar
{
public:
    using juce::ScrollBar::ScrollBar;

    // the view's own wheel handling (the event relative to the bar); none: JUCE's
    std::function<void (const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (onWheel)
            onWheel (e, wheel);
        else
            juce::ScrollBar::mouseWheelMove (e, wheel);
    }
};
} // namespace lynx::ui
