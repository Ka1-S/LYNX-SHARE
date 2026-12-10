#pragma once

// Round 190xq (audit 0.1.35 W6-L-1): LYNX started with no usable X display. JUCE's X connection fails quietly
// (XWindowSystem keeps no display, Desktop lists no screen) and the main window was centred on a screen that is not there:
// SIGSEGV in Component::centreWithSize <- createMainWindow (DISPLAY pointing at no server: a Wayland session without
// XWayland, SSH without X forwarding, a DISPLAY left over from another session). The normal start now asks first and, with
// no screen, says why on stderr (and as a desktop notification when a notification service answers) and exits with code 1.
// The command-line modes that open no window (--export, --render, --analyse...) never ask and still run without a display.

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdio>

namespace lynx::platform
{
// true when windows can be shown: on Linux / BSD, when JUCE's X connection gave at least one screen (asking connects to
// the X server, as the first window would); elsewhere always true
inline bool displayUsable()
{
#if JUCE_LINUX || JUCE_BSD
    return juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr;
#else
    return true;
#endif
}

// what the user reads when there is no display (English: it goes to a terminal or a log, before any language is loaded)
inline juce::String noDisplayMessage (const juce::String& display, const juce::String& waylandDisplay)
{
    juce::String m;
    m << "LYNX SHARE could not open its window: no X11 display could be reached "
      << (display.isEmpty() ? juce::String ("(DISPLAY is not set)") : "(DISPLAY=" + display + ")") << ".\n";
    if (waylandDisplay.isNotEmpty())
        m << "This is a Wayland session: LYNX SHARE runs through XWayland. Install or enable XWayland, then start LYNX SHARE again.\n";
    else
        m << "Start LYNX SHARE from a desktop session, or over SSH with X forwarding (ssh -X).\n";
    m << "Command-line modes that open no window still work without a display, e.g. LYNX --export <project> <file.wav>.\n";
    return m;
}

// the message on stderr, and as a desktop notification when notify-send is there and a session bus is set (a Wayland-only
// session has one); never waits more than 2 s for the notification
inline void reportNoDisplay()
{
    const auto message = noDisplayMessage (juce::SystemStats::getEnvironmentVariable ("DISPLAY", {}),
                                           juce::SystemStats::getEnvironmentVariable ("WAYLAND_DISPLAY", {}));
    std::fputs (message.toRawUTF8(), stderr);
    std::fflush (stderr);
#if JUCE_LINUX || JUCE_BSD
    if (juce::SystemStats::getEnvironmentVariable ("DBUS_SESSION_BUS_ADDRESS", {}).isEmpty())
        return;
    juce::ChildProcess notify;
    if (notify.start (juce::StringArray { "notify-send", "--app-name=LYNX SHARE", "LYNX SHARE could not open its window",
                                          message.upToFirstOccurrenceOf ("\n", false, false) },
                      0))
        notify.waitForProcessToFinish (2000);
#endif
}
} // namespace lynx::platform
