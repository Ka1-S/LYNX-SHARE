// Round 192a: see ui/WaitClick.h. A file of its own: X11's headers define None, Status, Bool... as macros.
#define JUCE_GUI_BASICS_INCLUDE_XHEADERS 1
#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/WaitClick.h"

#if JUCE_WINDOWS
 #include <windows.h>
#elif JUCE_LINUX || JUCE_BSD
 #include <dlfcn.h>
#elif JUCE_MAC
namespace lynx::oskeysui
{
unsigned int macClicksSoFar();  // platform/OsKeysMac.mm
void macDropWaitingClicks();
bool macEscapeIsDown();
void macDropWaitingKeys();
} // namespace lynx::oskeysui
#endif

namespace lynx::ui
{
namespace
{
[[maybe_unused]] bool isOver (const juce::Component& button, juce::Point<float> physical)
{
    auto& desktop = juce::Desktop::getInstance();
    const auto at = desktop.getDisplays().physicalToLogical (physical) / desktop.getGlobalScaleFactor();
    return button.getScreenBounds().toFloat().contains (at);
}
} // namespace

bool takeClickOn (juce::Component& button)
{
    if (! button.isShowing())
        return false;
    auto clicked = false;
   #if JUCE_WINDOWS
    // (input only: PM_QS_INPUT leaves the messages other threads send where they are, as keepWindowAnswering does)
    for (MSG m; PeekMessageW (&m, nullptr, WM_LBUTTONDOWN, WM_LBUTTONUP, PM_REMOVE | PM_QS_INPUT) != 0;)
        if (m.message == WM_LBUTTONUP)
            clicked = clicked || isOver (button, juce::Point<int> (m.pt.x, m.pt.y).toFloat());
   #elif JUCE_LINUX || JUCE_BSD
    auto* system = juce::XWindowSystem::getInstanceWithoutCreating();
    auto* display = system != nullptr ? system->getDisplay() : nullptr;
    auto* peer = button.getPeer();
    if (display == nullptr || peer == nullptr)
        return false;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    const auto window = (::Window) (juce::pointer_sized_uint) peer->getNativeHandle();
    XEvent e;
    while (juce::X11Symbols::getInstance()->xCheckWindowEvent (display, window, ButtonPressMask | ButtonReleaseMask, &e))
        if (e.type == ButtonRelease && e.xbutton.button == Button1)
            clicked = clicked || isOver (button, juce::Point<int> (e.xbutton.x_root, e.xbutton.y_root).toFloat());
   #elif JUCE_MAC
    // (AppKit's queue cannot be read without running what waits in the run loop: the system's own count of clicks, and where
    // the mouse is now, a tenth of a second later at most)
    static juce::Component::SafePointer<juce::Component> watched;
    static unsigned int seen = 0;
    const auto count = oskeysui::macClicksSoFar();
    if (watched != &button)
    {
        watched = &button;
        seen = count;
    }
    if (std::exchange (seen, count) != count)
    {
        clicked = button.getScreenBounds().contains (juce::Desktop::getMousePosition());
        oskeysui::macDropWaitingClicks();
    }
   #endif
    return clicked;
}

bool takeEscape()
{
   #if JUCE_WINDOWS
    // the first key that waits; behind another one it is only seen while it is held down (the queue cannot be looked through
    // without taking the keys out of it)
    MSG m;
    if (PeekMessageW (&m, nullptr, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE | PM_QS_INPUT) != 0 && m.wParam == VK_ESCAPE)
        return PeekMessageW (&m, nullptr, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE | PM_QS_INPUT) != 0;
    DWORD process = 0;
    GetWindowThreadProcessId (GetForegroundWindow(), &process);
    return process == GetCurrentProcessId() && (GetAsyncKeyState (VK_ESCAPE) & 0x8000) != 0;
   #elif JUCE_LINUX || JUCE_BSD
    // (JUCE's own table of X11 calls has none that looks through the whole queue)
    using CheckIf = Bool (*) (::Display*, XEvent*, Bool (*) (::Display*, XEvent*, XPointer), XPointer);
    static const auto checkIf = [] {
        auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
        return lib != nullptr ? (CheckIf) dlsym (lib, "XCheckIfEvent") : nullptr;
    }();
    auto* system = juce::XWindowSystem::getInstanceWithoutCreating();
    auto* display = system != nullptr ? system->getDisplay() : nullptr;
    if (display == nullptr || checkIf == nullptr)
        return false;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto escape = (unsigned int) juce::X11Symbols::getInstance()->xKeysymToKeycode (display, 0xff1b); // (XK_Escape)
    XEvent e;
    return escape != 0
           && checkIf (display, &e, [] (::Display*, XEvent* event, XPointer code) -> Bool {
                  return event->type == 2 /* KeyPress: JUCE takes the macro away */ && event->xkey.keycode == *reinterpret_cast<const unsigned int*> (code) ? 1 : 0;
              }, reinterpret_cast<XPointer> (&escape)) != 0;
   #elif JUCE_MAC
    // (as with the clicks, AppKit's queue is not read: Esc counts while it is held down, looked at ten times a second)
    if (! juce::Process::isForegroundProcess() || ! oskeysui::macEscapeIsDown())
        return false;
    oskeysui::macDropWaitingKeys();
    return true;
   #else
    return false;
   #endif
}
} // namespace lynx::ui
