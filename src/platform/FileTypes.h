#pragma once

#include <functional>

namespace juce
{
class File;
class String;
}

namespace lynx
{
// Round 190gk: FL's "Get properties" (the Sampler waveform menu; GetSamplePropMenuClick 0x11f22a0 resolves the
// sample's file and calls ShellExecuteEx with the verb "properties", REA): the system's file properties window.
// Windows only; `fileProperties` is false elsewhere (the menu leaves the item out there).
constexpr bool fileProperties =
#if defined(_WIN32)
    true;
#else
    false;
#endif
bool showFileProperties (const juce::File& file);

// Round 191t (the Windows UI monkey on RC-3: ShellExecuteW waited 2-8 s inside the shell, on the message thread, when a
// folder or a link was opened): a file, folder or link opened by the system as juce::File::startAsProcess and
// juce::URL::launchInDefaultBrowser open it, on Windows from a worker thread (COM set up as the shell asks), so the UI
// never waits for the shell. `failed` (optional) runs on the message thread when the system could not open it (no program
// for the file's type). Elsewhere the system is asked at once (xdg-open / open start a process of their own). True when it
// was handed over: the file or folder exists, the link is not empty.
bool openWithSystem (const juce::File& fileOrFolder, std::function<void()> failed = {});
bool openLinkWithSystem (const juce::String& url);
// (the address handed to the system exactly as given, as juce::Process::openDocument (url) did: no URL re-encoding)
bool openAddressWithSystem (const juce::String& address);
// (tests) the system opens handed to the worker and not finished yet; and a stand-in for the shell call (nullptr: the
// real one) that the worker runs instead, given the target, returning whether it opened
int systemOpensPending() noexcept;
void setSystemOpenForTest (std::function<bool (const juce::String&)> standIn);

// Registers .lynx project files with Windows for the current user (no admin rights): double-click opens them in this
// LYNX.exe and Explorer shows LYNX's project icon. Rewrites the entries only when they point somewhere else, so a
// moved or updated exe takes the association over. Does nothing on other platforms.
// Linux AppImage: when LYNX's menu entry (made by setAppImageMenuEntry) points at another AppImage file — moved, or
// replaced by a newer version — it is rewritten for this one.
void registerFileTypes();

// Linux (round 161): LYNX runs from an AppImage ($APPIMAGE). AppImages are single files that integrate nothing by
// themselves; on request LYNX adds its applications-menu entry, its icon and the .lynx file type to the user's
// ~/.local/share (no root), pointing at this AppImage, and removes them again.
bool runningAsAppImage();
bool appImageMenuEntryInstalled();
// Issue #278 (round 190qr): whether an AppImage manager (Gear Lever, AppImageLauncher, appimaged) has its own menu entry
// for this AppImage. Then LYNX writes none (setAppImageMenuEntry (true) does nothing) and registerFileTypes removes
// LYNX's, and the switch is not offered.
bool appImageInMenuByManager();
bool setAppImageMenuEntry (bool on);
} // namespace lynx
