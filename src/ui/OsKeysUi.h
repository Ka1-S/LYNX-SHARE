#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/KeyMap.h"
#include "core/OsKeys.h"

// Issue #378 (round 190uk): the keys the system keeps (core/OsKeys.h) reach it.
//  - macOS: a key monitor (platform/OsKeysMac.mm, NSEvent's local monitor) sees every key before LYNX's windows do; for
//    the app menu's and the window keys (⌘Q, ⌘H, ⌥⌘H, ⌘M, ⌥⌘M, ⌘W, ⌥⌘W, ⌘`, ⌃⌘F, Fn+F) it does the system's job and
//    no LYNX window gets the key (a text field, the typing keyboard or a panel can't take it). ⌘Q goes through the save
//    question, as the app menu's Quit. A key the user gave an action himself (Settings › Shortcuts) stays his.
//  - every platform: the main window's and the secondary windows' key handlers give a reserved key back (the system's
//    window manager acts on it: Windows' Alt+Space, Linux's Alt+F7...) before the typing keyboard or a panel sees it,
//    unless LYNX's action for that job has it (Alt+F4: File › Exit, ⌘, : Settings) or the user bound it himself.
namespace lynx::oskeysui
{
// The key as the system sees it (macOS: ⌘ and Control apart)
oskeys::Raw rawOf (const juce::KeyPress& key);

// What the main window does with a key before anything else
enum class Route
{
    normal,   // not reserved here (or the user's own key): LYNX's usual handling
    toAction, // LYNX's action for the system's job has it (Alt+F4 -> file.exit): the key map runs it
    toSystem  // give it back: not used, so the system (or its window manager) acts on it
};
// `action`: for toAction, the action's id
Route route (const juce::KeyPress& key, const keys::KeyMap& map, std::string* action);
Route route (const juce::KeyPress& key, const keys::KeyMap& map);
Route route (const oskeys::Raw& key, const keys::KeyMap& map, oskeys::Platform platform, std::string* action);
Route route (const oskeys::Raw& key, const keys::KeyMap& map, oskeys::Platform platform);

// The jobs LYNX does for the system (macOS): quit (the save question), close the focused secondary window, close them all.
struct Hooks
{
    std::function<void()> quit;
    std::function<bool()> closeFocusedWindow; // false: the main window has the focus (⌘W leaves it open)
    std::function<void()> closeAllWindows;
    std::function<bool (const keys::Chord&)> userBinds; // the main window's key map
};
void setHooks (Hooks hooks);
Hooks currentHooks(); // (checks: kept and given back)

// macOS's key monitor's question: true when it took the key (did `job` for the system). The checks set `performed` to see
// the job instead of doing it.
bool takeMacKey (const oskeys::Raw& key);
extern std::function<void (oskeys::Job)> performedForCheck;

// A text naming the Clip-launch layout's Ctrl+M (Live's MIDI Map Mode key) in parentheses, without that part on a Mac: ⌘M is
// macOS's Minimize there. Elsewhere unchanged.
juce::String withoutMacMidiMapKey (const juce::String& text);

// Installs macOS's key monitor once (no-op elsewhere; false when not installed)
bool installMacKeyMonitor();
bool macKeyMonitorInstalled() noexcept;

#if JUCE_MAC
// platform/OsKeysMac.mm
bool macInstallMonitor();
void macDo (oskeys::Job job); // hide, hideOthers, minimise, minimiseAll, fullScreen, cycleWindows
// an NSEvent's key as oskeys::Raw (the checks build one: characters ignoring modifiers, its modifier flags, its key code)
oskeys::Raw macRawForCheck (const char* charactersIgnoringModifiers, unsigned long modifierFlags, unsigned short keyCode);
#endif
} // namespace lynx::oskeysui
