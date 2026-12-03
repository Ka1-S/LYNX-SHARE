#pragma once

// Issue #378 (round 190uk): the keys each operating system keeps for itself, and LYNX's default keys on each platform.
//
// LYNX's default key map is FL Studio 2026's (for Windows). FL Studio for Mac uses Cmd where Windows uses Ctrl (the FL
// manual, "Shortcuts": "Ctrl -> command (Cmd), Alt -> option (Opt)"; core/ModifierMap.h), so FL's Ctrl+Q / Ctrl+H /
// Ctrl+M / Ctrl+Space became ⌘Q / ⌘H / ⌘M / ⌘Space on a Mac: macOS's Quit, Hide, Minimize and Spotlight. The tables
// below list, per platform, the keys the system (or its desktop's window manager) uses, with their source:
//  - macOS: Apple, "Mac keyboard shortcuts" (support.apple.com/102650): the app menu's ⌘Q / ⌘H / ⌥⌘H, the window keys
//    ⌘M / ⌥⌘M / ⌘W / ⌥⌘W / ⌘` / ⌃⌘F, ⌘, (the app's Settings) and the keys the system takes before any app (⌘Tab,
//    ⌘Space, the screenshots, ⌃⌘Q, Mission Control's ⌃ arrows...);
//  - Windows: Microsoft, "Keyboard shortcuts in Windows" (Alt+F4, Alt+Tab, Alt+Space, Ctrl+Esc, Ctrl+Shift+Esc,
//    Ctrl+Alt+Del...; the Windows key's combinations never reach an app's key map);
//  - Linux, every desktop: Alt+F4, Alt+Tab, Ctrl+Alt+Del, Ctrl+Alt+F1..F12 (the virtual terminals);
//  - GNOME (and the desktops with its window manager's keys: Unity, Budgie, Pantheon, Cinnamon, MATE, Xfce): mutter's
//    defaults, gsettings-desktop-schemas org.gnome.desktop.wm.keybindings (Alt+F7 move, Alt+F8 resize, Alt+F10, Alt+F5,
//    Alt+F6, Alt+Space, Alt+F2, Alt+Esc, Ctrl+Alt+arrows workspaces...) and gnome-shell's Ctrl+Shift+Alt+R screen recording;
//  - KDE Plasma 6: KWin (virtualdesktops.cpp Ctrl+F1..F4, windowvieweffect.cpp Ctrl+F7 / F9 / F10, useractions.cpp
//    Alt+F3 / Alt+F4), KRunner Alt+Space / Alt+F2, and docs.kde.org "Common Keyboard Shortcuts" (Ctrl+F12 Show desktop,
//    Ctrl+Esc, Ctrl+Alt+Esc, Ctrl+Alt+L lock, Ctrl+Alt+A).
// A default key the platform keeps moves: to FL Studio for Mac's own key where it has one (Quick quantize: Ctrl+Q/Cmd+Opt+Q
// in FL's manual), else to the same key with Shift added when that is free, else the action has no default key there.
// docs/analise/REA_rodada190uk.md has the conflict table.

#include "core/ModifierMap.h"

#include <cstdint>
#include <string>
#include <vector>

namespace lynx::keys
{
struct Chord;
}

namespace lynx::oskeys
{
using modmap::Os;

// The Linux desktop (its window manager's keys); none on Windows and macOS
enum class Desktop : std::uint8_t
{
    none,
    gnome, // GNOME and the desktops that share its window manager's keys
    kde,   // KDE Plasma
    other  // another or unknown desktop (no XDG_CURRENT_DESKTOP): the keys every Linux desktop keeps
};

struct Platform
{
    Os os = Os::windows;
    Desktop desktop = Desktop::none;
    bool operator== (const Platform&) const = default;

    // FL Studio's own platform: the key map's reference (its defaults as written in core/KeyMap.cpp)
    static constexpr Platform flReference() noexcept { return { Os::windows, Desktop::none }; }
};

// XDG_CURRENT_DESKTOP ("GNOME", "ubuntu:GNOME", "KDE", "X-Cinnamon"...) -> the desktop; other for an empty or unknown one
Desktop desktopOf (const std::string& xdgCurrentDesktop);
const char* platformName (Platform p); // "macOS", "Windows", "Linux (GNOME)"... (English)

// The platform whose defaults KeyMap() starts with. FL's reference until the app sets the platform it runs on (at start;
// the unit tests keep the reference: they check FL's keys, and build a KeyMap per platform for this file's rules).
Platform keymapPlatform() noexcept;
void setKeymapPlatform (Platform p) noexcept;
Platform hostPlatform(); // the platform this process runs on (Linux: XDG_CURRENT_DESKTOP)

// A key as the system sees it. `command`: ⌘ on macOS (the Windows / Super key never reaches an app's key map). `fn`:
// macOS's Fn / Globe key held (Fn+F = full screen); macOS sets it for the arrows and F-keys too, so it only counts for
// letters. Key codes as keys::Key (printable keys: upper-case ASCII).
struct Raw
{
    int key = 0;
    bool shift = false, control = false, alt = false, command = false, fn = false;
    bool operator== (const Raw&) const = default;
};

// What the system does with a reserved key
enum class Job : std::uint8_t
{
    none,
    // keys the system expects the app to answer the system's way (macOS: its app menu's and window keys; Alt+F4)
    quit,
    hide,
    hideOthers,
    minimise,
    minimiseAll,
    closeWindow,
    closeAllWindows,
    fullScreen,
    cycleWindows,
    settings, // ⌘, : the app's Settings (LYNX's Settings key)
    // the system or its window manager takes the key before any app: LYNX does not get it (or only when the user switched
    // that system key off)
    system
};

struct Reserved
{
    Raw key;
    Job job;
    const char* what;       // English (the UI translates it): "Quit", "Spotlight", "Switch desktops"...
    const char* lynxAction; // the LYNX action that does this job and keeps the key as its default (nullptr: none)
    std::uint8_t desktops;  // Linux only: the desktops that keep it (bits: 1 << (int) Desktop)
    // the system's default can be switched off and FL Studio for Mac keeps the key (macOS's F11 Show Desktop: FL's F11
    // Project info): LYNX keeps it too; the key editor still says what the system does with it
    bool flKeeps = false;
};

// The platform's reserved keys (Linux: every desktop's ones plus `p.desktop`'s)
std::vector<Reserved> reservedKeys (Platform p);
// The reserved key `key` is on `p` (nullptr: none)
const Reserved* reserved (const Raw& key, Platform p);
// A key-map chord as the platform's keys: FL's Ctrl is ⌘ on macOS (FL for Mac's rule), Ctrl elsewhere
Raw rawOf (const keys::Chord& chord, Os os) noexcept;
// The reserved key a chord is on `p` (nullptr: none)
const Reserved* reservedChord (const keys::Chord& chord, Platform p);
// The chord a raw key is in the key map (an invalid chord for keys it can't hold: macOS's Control or Fn held)
keys::Chord chordOf (const Raw& key, Os os) noexcept;
// "⌘Q", "Ctrl+Alt+Del", "⌃⌘F", "Fn+F" (the platform's names)
std::string rawText (const Raw& key, Os os);

// The default keys of an action on `p`: FL's (`flDefaults`) with every key the platform keeps moved (FL for Mac's key,
// else Shift added when free, else none). `all`: every action's FL defaults with its context, for the free check.
struct ActionKeys
{
    const char* id;
    int context; // keys::Context (global = 0)
    const std::vector<keys::Chord>* chords;
};
std::vector<std::vector<keys::Chord>> platformDefaults (const std::vector<ActionKeys>& all, Platform p);
} // namespace lynx::oskeys
