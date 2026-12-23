#pragma once

// Issue #515 (round 190zn-B): a mouse drag whose button release never reached LYNX.
//
// On X11 (the Linux AppImage, also under XWayland) a window manager that moves windows with Alt+drag (Xfce's xfwm4,
// Cinnamon, MATE, LXQt / Openbox, KDE Plasma 5...) can take the pointer after LYNX got the Alt+press: the release then
// goes to the window manager. JUCE's X11 code takes only the key modifiers from a later motion event's state, never its
// buttons, so it keeps the button "down": every later mouse move reaches the pressed component as a drag (an automation
// pen stroke that goes on following the mouse with no button held, a point that stays grabbed) until the next click.
//
// The guard, a global mouse listener of the main window: during a drag, at most every `checkEveryMs`, it asks the system
// for the real button state; when no button is held any more, the drag ends at once with a release at the pointer
// (posted, so the component gets its usual mouseUp and closes the gesture as after any release: one undo step, the pen's
// stroke thinned...). Only a press the system itself shows held is watched, so a drag made up by a test or a replay is
// left alone. On the other systems the release always arrives, so it watches nothing there.
//
// The decision is core/StaleDragWatch.h (tests/StaleDrag190znTests.inc); the Guard is checked by --selftest "round190znB".

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

#include "core/StaleDragWatch.h"

namespace lynx::ui::staledrag
{
class Guard final : private juce::MouseListener
{
public:
    // `listen`: watch the drags (the default: on X11 only, LYNX_STALEDRAG=0 for the before / after check; the selftest switches
    // it on everywhere with its own probe)
    explicit Guard (bool listen = defaultOn())
    {
        if (listen)
            juce::Desktop::getInstance().addGlobalMouseListener (this);
    }

    ~Guard() override
    {
        juce::Desktop::getInstance().removeGlobalMouseListener (this);
        masterReference.clear();
    }

    // The real button state (tests: a stand-in); empty = the system's, juce::ModifierKeys::getCurrentModifiersRealtime
    std::function<juce::ModifierKeys()> probe;
    int released = 0; // stale drags ended (selftest)

    static bool defaultOn()
    {
       #if JUCE_LINUX || JUCE_BSD
        return juce::SystemStats::getEnvironmentVariable ("LYNX_STALEDRAG", "1") != "0";
       #else
        return false;
       #endif
    }

private:
    lynx::staledrag::Watch watch;

    static double now() { return juce::Time::getMillisecondCounterHiRes(); }

    // the system's buttons now, leaving JUCE's own modifier state as it was (the query writes it on X11)
    juce::ModifierKeys realState() const
    {
        if (probe)
            return probe();
        const auto kept = juce::ModifierKeys::currentModifiers;
        const auto real = juce::ModifierKeys::getCurrentModifiersRealtime();
        juce::ModifierKeys::currentModifiers = kept;
        return real;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // only a press the system shows held is watched: one made up by a test or a replay (no real button) is left alone
        watch.press (e.source.isMouse() && realState().isAnyMouseButtonDown(), now());
    }

    void mouseUp (const juce::MouseEvent&) override { watch.release(); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! e.source.isMouse() || ! watch.wantsCheck (now()))
            return;
        if (! watch.checked (e.mods.isAnyMouseButtonDown(), realState().isAnyMouseButtonDown(), now()))
            return;
        // (posted: not inside the dispatch of the drag event that is going on)
        juce::MessageManager::callAsync ([weak = juce::WeakReference<Guard> (this)] {
            if (auto* self = weak.get())
                self->release();
        });
    }

    void release()
    {
        watch.ended();
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        auto* component = source.getComponentUnderMouse(); // (while a button is down: the pressed component)
        auto* peer = component != nullptr ? component->getPeer() : nullptr;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys::currentModifiers.withoutMouseButtons();
        if (peer == nullptr || ! source.isDragging()) // (a real release came meanwhile)
            return;
        ++released;
        // (round 192b: a peer takes its points unscaled, the source gives them divided by LYNX's own UI scale: at 200 % the
        // release came at half the pointer's place, so the drag ended somewhere else)
        const auto at = source.getScreenPosition() * juce::Desktop::getInstance().getGlobalScaleFactor();
        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, peer->globalToLocal (at),
                                juce::ModifierKeys::currentModifiers, juce::MouseInputSource::defaultPressure,
                                juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
    }

    JUCE_DECLARE_WEAK_REFERENCEABLE (Guard)
    JUCE_DECLARE_NON_COPYABLE (Guard)
};
} // namespace lynx::ui::staledrag
