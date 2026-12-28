#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Discussion #345 (round 196h): when a key pressed in a plugin's view has to stay the plugin's whatever LYNX's options say, in
// LYNX's own process (ui/WindowOwner.cpp) and in a plugin's own (engine/SandboxWorker.cpp) alike. Include it after the JUCE
// headers (it brings <windows.h> on Windows).
#if JUCE_WINDOWS
 #include <windows.h>
 #include <cwchar>

namespace lynx::pluginkeys
{
// A text field of the plugin has the keyboard: the thread shows a caret. Windows' Edit controls make one, and so does JUCE's
// TextEditor (HWNDComponentPeer::textInputRequired), in the plugin's own copy of JUCE too.
inline bool caretShown()
{
    GUITHREADINFO info {};
    info.cbSize = sizeof (info);
    return GetGUIThreadInfo (GetCurrentThreadId(), &info) && info.hwndCaret != nullptr;
}

// A menu of Windows' own is open (TrackPopupMenu, the system menu)
inline bool nativeMenuOpen()
{
    GUITHREADINFO info {};
    info.cbSize = sizeof (info);
    return GetGUIThreadInfo (GetCurrentThreadId(), &info) && (info.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) != 0;
}

// One of this process's own JUCE windows (LYNX's, or the separate process's window around the plugin). A plugin made with
// JUCE has its own copy of JUCE, so its windows are not in this list.
inline bool ownJuceWindow (HWND h)
{
    for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i)
        if (auto* peer = juce::ComponentPeer::getPeer (i); peer != nullptr && peer->getNativeHandle() == (void*) h)
            return true;
    return false;
}

// A window the plugin put up over its view, in this thread: a popup menu or a list of its own drawing (JUCE's PopupMenu leaves
// the keyboard focus in the view and takes the keys from there). A visible popup window that is not the view's own window and
// not one of ours; one that lets clicks through by its style (WS_EX_TRANSPARENT) or an input method's window doesn't count.
// Nothing here calls into the plugin's code: no message is sent to its windows (192d's reading; GitHub's Windows, round 196h:
// a window procedure that faults on a message sent from LYNX's key hook ends LYNX with 0xC000041D, a fault in a user callback,
// which no crash guard catches). So a tooltip of a JUCE plugin, shown, counts as a popup: Space goes to the plugin meanwhile.
struct PopupLook
{
    HWND root;
    bool found;
};

// (a named function: a lambda has no __stdcall in the 32-bit bridge's build)
inline BOOL CALLBACK lookForPopup (HWND h, LPARAM data)
{
    auto& l = *reinterpret_cast<PopupLook*> (data);
    if (h == l.root || ! IsWindowVisible (h) || ! IsWindowEnabled (h))
        return TRUE;
    const auto style = (DWORD) GetWindowLongPtrW (h, GWL_STYLE), ex = (DWORD) GetWindowLongPtrW (h, GWL_EXSTYLE);
    if ((style & WS_POPUP) == 0 || (ex & WS_EX_TRANSPARENT) != 0 || ownJuceWindow (h))
        return TRUE;
    wchar_t cls[64] = {};
    GetClassNameW (h, cls, 63);
    if (std::wcsstr (cls, L"tooltips") != nullptr || std::wcsstr (cls, L"IME") != nullptr)
        return TRUE;
    l.found = true;
    return FALSE;
}

inline bool pluginPopupShown (HWND viewRoot)
{
    PopupLook look { viewRoot, false };
    EnumThreadWindows (GetCurrentThreadId(), lookForPopup, (LPARAM) &look);
    return look.found;
}

// Round 196h, tests only (LYNX_TEST_MODE=1 and LYNX_KEYS_TRACE=<file>): one line per decision of the key hooks, appended
inline void trace (const juce::String& line)
{
    static const auto path = [] {
        const auto mode = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_MODE", {}).trim().toLowerCase();
        const auto on = mode.isNotEmpty() && mode != "0" && mode != "false" && mode != "no" && mode != "off";
        return on ? juce::SystemStats::getEnvironmentVariable ("LYNX_KEYS_TRACE", {}) : juce::String();
    }();
    if (path.isNotEmpty())
        juce::File (path).appendText (juce::String ((int) GetCurrentProcessId()) + " " + line + "\n", false, false, "\n");
}

inline juce::String windowText (HWND h)
{
    wchar_t cls[64] = {}, title[128] = {};
    if (h != nullptr)
        GetClassNameW (h, cls, 63), InternalGetWindowText (h, title, 127); // (no WM_GETTEXT into a plugin's window)
    return juce::String::toHexString ((juce::pointer_sized_int) h) + " '" + juce::String (cls) + "' \"" + juce::String (title) + "\"";
}

struct PopupName
{
    HWND root, found;
};

inline BOOL CALLBACK nameThePopup (HWND h, LPARAM data)
{
    auto& name = *reinterpret_cast<PopupName*> (data);
    PopupLook one { name.root, false };
    if (lookForPopup (h, (LPARAM) &one) == FALSE)
    {
        name.found = h;
        return FALSE;
    }
    return TRUE;
}

// Every key stays the plugin's now: a text field of it is being typed into, or a menu is open
inline bool pluginKeepsKeys (HWND focus)
{
    if (focus == nullptr)
        return false;
    const auto caret = caretShown(), menu = nativeMenuOpen();
    PopupLook look { GetAncestor (focus, GA_ROOT), false };
    HWND found = nullptr;
    if (! caret && ! menu)
    {
        EnumThreadWindows (GetCurrentThreadId(), lookForPopup, (LPARAM) &look);
        if (look.found) // (again, to name it in the trace)
        {
            PopupName name { look.root, nullptr };
            EnumThreadWindows (GetCurrentThreadId(), nameThePopup, (LPARAM) &name);
            found = name.found;
        }
    }
    trace ("keeps? focus " + windowText (focus) + " caret " + juce::String ((int) caret) + " menu " + juce::String ((int) menu)
           + " popup " + juce::String ((int) look.found) + (look.found ? " " + windowText (found) : juce::String()));
    return caret || menu || look.found;
}
} // namespace lynx::pluginkeys
#endif
