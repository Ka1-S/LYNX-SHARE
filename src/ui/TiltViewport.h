#pragma once

// Issue #254 (round 190ou): a list that only scrolls up and down takes a notch of the horizontal wheel (a tilt wheel, a
// second wheel) as a notch of the vertical one, as FL 2026's Browser does: a tilt to the right scrolls up, as the
// wheel turned up. JUCE's Viewport ignores the horizontal wheel when it has no horizontal scroll bar. A trackpad's
// swipe and Shift+wheel are left as they are (core/EditorGestures.h, horizontalWheelNotch).

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/EditorGestures.h"
#include "platform/Paths.h"
#include "ui/FlMods.h"
#include "ui/FrameTicker.h"
#include "ui/Motion.h"

namespace lynx::ui
{
class TiltViewport : public juce::Viewport
{
public:
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const auto w = flmods::normalisedWheel (wheel);
        if (! getHorizontalScrollBar().isVisible() && gesture::horizontalWheelNotch (w.deltaX, w.deltaY, w.isSmooth, e.mods.isShiftDown()) != 0)
        {
            auto vertical = wheel;
            vertical.deltaY = -wheel.deltaX;
            vertical.deltaX = 0.0f;
            scrollByWheel (e, vertical);
            return;
        }
        scrollByWheel (e, wheel);
    }

private:
    // A wheel notch glides to where JUCE would have jumped, under the same switches as the Playlist's and Piano roll's
    // wheel. A trackpad is smooth already, and the self-tests read the position right after the wheel: both jump
    void scrollByWheel (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        if (gliding && getViewPositionY() != shownY) // moved by something else (scroll bar, keys): the glide gives way
            gliding = false;

        if (wheel.isSmooth || platform::testMode() || ! motion::enabled() || ! motion::smoothView())
        {
            gliding = false;
            juce::Viewport::mouseWheelMove (e, wheel);
            return;
        }

        const auto from = getViewPositionY();
        if (gliding) // the next notch adds to where this one was heading
            setViewPosition (getViewPositionX(), juce::roundToInt (glide.target));
        juce::Viewport::mouseWheelMove (e, wheel);
        const auto to = getViewPositionY();
        if (to == from)
        {
            gliding = false;
            return;
        }

        setViewPosition (getViewPositionX(), from);
        glide.current = from;
        glide.target = to;
        shownY = from;
        if (! gliding)
        {
            gliding = true;
            lastMs = juce::Time::getMillisecondCounterHiRes() - 1000.0 / 60.0; // the first step is at once
        }
        vblank.start();
        frame();
    }

    bool frame()
    {
        if (! gliding || getViewPositionY() != shownY)
            return gliding = false;

        // eased by elapsed time, so every refresh rate takes equally long
        const auto now = juce::Time::getMillisecondCounterHiRes();
        const auto fraction = 1.0 - std::exp (-juce::jlimit (0.0, 50.0, now - lastMs) / 55.0);
        lastMs = now;
        setViewPosition (getViewPositionX(), juce::roundToInt (glide.step (fraction)));
        shownY = getViewPositionY();
        return gliding = glide.isMoving();
    }

    gesture::Glide glide;
    double lastMs = 0.0;
    int shownY = 0;
    bool gliding = false;
    OnDemandVBlank vblank { *this, [this] { return frame(); } };
};
} // namespace lynx::ui
