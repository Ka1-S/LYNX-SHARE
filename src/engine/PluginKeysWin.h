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
// not one of ours; one that lets clicks through (a tooltip, a shadow: JUCE's answer HTTRANSPARENT, or WS_EX_TRANSPARENT) or an
// input method's window doesn't count. (Same thread: the hit test is a plain call.)
inline bool pluginPopupShown (HWND viewRoot)
{
    struct Look
    {
        HWND root;
        bool found;
    } look { viewRoot, false };
    EnumThreadWindows (
        GetCurrentThreadId(),
        [] (HWND h, LPARAM data) -> BOOL {
            auto& l = *reinterpret_cast<Look*> (data);
            if (h == l.root || ! IsWindowVisible (h) || ! IsWindowEnabled (h))
                return TRUE;
            const auto style = (DWORD) GetWindowLongPtrW (h, GWL_STYLE), ex = (DWORD) GetWindowLongPtrW (h, GWL_EXSTYLE);
            if ((style & WS_POPUP) == 0 || (ex & WS_EX_TRANSPARENT) != 0 || ownJuceWindow (h))
                return TRUE;
            wchar_t cls[64] = {};
            GetClassNameW (h, cls, 63);
            if (std::wcsstr (cls, L"tooltips") != nullptr || std::wcsstr (cls, L"IME") != nullptr)
                return TRUE;
            RECT r {};
            GetWindowRect (h, &r);
            if (SendMessageW (h, WM_NCHITTEST, 0, MAKELPARAM ((r.left + r.right) / 2, (r.top + r.bottom) / 2)) == HTTRANSPARENT)
                return TRUE;
            l.found = true;
            return FALSE;
        },
        (LPARAM) &look);
    return look.found;
}

// Every key stays the plugin's now: a text field of it is being typed into, or a menu is open
inline bool pluginKeepsKeys (HWND focus)
{
    return focus != nullptr && (caretShown() || nativeMenuOpen() || pluginPopupShown (GetAncestor (focus, GA_ROOT)));
}
} // namespace lynx::pluginkeys
#endif
