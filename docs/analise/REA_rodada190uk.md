# Round 190uk — the keys each system keeps (issue #378, 0.1.33)

Issue #378 (stabbing-emoji, macOS): LYNX took ⌘Q, ⌘H, ⌘⇧F, ⌘Space; Alt+F4 must close the app on Windows, GNOME, KDE.
Cause: LYNX's default key map is FL Studio 2026's (Windows) and FL's Ctrl is ⌘ on a Mac (FL's own rule,
core/ModifierMap.h), so FL's Ctrl+Q / Ctrl+H / Ctrl+M / Ctrl+Space became macOS's Quit / Hide / Minimize / Spotlight.
(⌘⇧F is no LYNX key and no macOS key: macOS's full screen is ⌃⌘F or Fn+F. ⌃⌘F reached LYNX as ⌘F = Browser search,
because the key map reads ⌘ as Ctrl and ignores Control.)

## Sources

| What | Source |
|---|---|
| FL Studio for Mac's keys | FL manual, "Shortcuts" (image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_shortcuts.htm): "Ctrl → command (Cmd), Alt → option (Opt)"; the only Mac key of its own for a collision is **"Ctrl+Q/Cmd+Opt+Q Quick quantize"** (Piano roll). The manual keeps "Ctrl/Cmd+H Stop sound (panic)", "Ctrl/Cmd+Space Start/Pause", "Ctrl/Cmd+M Toggle metronome", "Ctrl/Cmd+M Import MIDI" (Piano roll), "Alt/Opt+F4 Close FL Studio", "F11 song info". Image-Line forum p=1280192 (2018, confirmed 2020): "the keyboard shortcut does not currently Quantize anything but closes FL completely" — why FL moved Quick quantize to Cmd+Opt+Q. |
| macOS | Apple, "Mac keyboard shortcuts" (support.apple.com/102650): ⌘Q Quit, ⌘H Hide, ⌥⌘H Hide others, ⌘M Minimize, ⌥⌘M Minimize all, ⌘W / ⌥⌘W close, ⌘Tab, ⌘`, ⌘Space Spotlight, ⌥⌘Space, ⌃⌘Space Character viewer, ⌃⌘F full screen, ⌘, Settings, ⌥⌘Esc Force quit, ⌃⌘Q lock, ⇧⌘Q / ⌥⇧⌘Q log out, ⇧⌘3/4/5 screenshots, ⌥⌘D Dock, ⌃Space input source. Mission Control's ⌃↑ ⌃↓ ⌃← ⌃→ and F11 Show Desktop (System Settings › Keyboard › Shortcuts). Fn/Globe+F: full screen (macOS 12+). |
| Windows | Microsoft, "Keyboard shortcuts in Windows": Alt+F4, Alt+Tab, Ctrl+Alt+Tab, Alt+Esc, Alt+Space (window menu), Ctrl+Esc (Start), Ctrl+Shift+Esc (Task Manager), Ctrl+Alt+Del; Win+anything never reaches an app's key events in JUCE. |
| GNOME | gsettings-desktop-schemas `org.gnome.desktop.wm.keybindings` defaults (read from the schema): close Alt+F4, begin-move **Alt+F7**, begin-resize **Alt+F8**, toggle-maximized Alt+F10, unmaximize Alt+F5, cycle-group Alt+F6, activate-window-menu Alt+Space, panel-run-dialog Alt+F2, switch-applications Alt+Tab, switch-group Alt+`, cycle-windows Alt+Esc, switch-panels Ctrl+Alt+Tab, cycle-panels Ctrl+Alt+Esc, workspaces Ctrl+Alt+←/→/↑/↓ (+Shift: move the window); gnome-shell `show-screen-recording-ui` **Ctrl+Shift+Alt+R**; gnome-settings-daemon logout Ctrl+Alt+Del. Super+… everywhere. |
| KDE Plasma 6 | KWin source: virtualdesktops.cpp **Ctrl+F1..F4** (switch to desktop N), windowvieweffect.cpp Ctrl+F7 / F9 / F10, useractions.cpp Alt+F3 / Alt+F4, tabbox.cpp Alt+Tab / Alt+`; KRunner (org.kde.krunner.desktop) Alt+Space, Alt+F2; docs.kde.org "Common keyboard shortcuts": **Ctrl+F12** Show desktop, Ctrl+Esc System activity, Ctrl+Alt+Esc force quit, **Ctrl+Alt+L** lock, Ctrl+Alt+A, Ctrl+Alt+Del. (Plasma 6 moved the grid / overview to Meta+G / Meta+W: Ctrl+F8 is free.) |
| Linux, any desktop | Ctrl+Alt+F1..F12 (virtual terminals), Alt+F4, Alt+Tab, Ctrl+Alt+Del. |

The tables are in `src/core/OsKeys.cpp` (one entry per key, its job, its source in the header).

## Conflict table (LYNX 0.1.32 defaults vs each platform)

| Platform | Action | 0.1.32 key | The system's | Now |
|---|---|---|---|---|
| macOS | Quick quantize (Piano roll) | ⌘Q | Quit | **⌥⌘Q** (FL for Mac's own) |
| macOS | Quantize the clips' starts (Playlist) | ⌘Q | Quit | **⌥⌘Q** (FL for Mac's rule) |
| macOS | Stop sound | ⌘H | Hide | ⇧⌘H |
| macOS | Undo history (LYNX's key) | ⌥⌘H | Hide others | ⌥⇧⌘H |
| macOS | Metronome | ⌘M | Minimize | none (⇧⌘M is FL's Export MIDI) |
| macOS | Import MIDI (Piano roll) | ⌘M | Minimize | none (⇧⌘M is FL's Export MIDI) |
| macOS | Export › Master | ⌥⌘M | Minimize all | ⌥⇧⌘M |
| macOS | Play / pause | ⌘Space | Spotlight | ⇧⌘Space |
| macOS | Browser search | ⌘F (⌃⌘F arrived as ⌘F) | Full screen | ⌘F stays; ⌃⌘F / Fn+F now full screen |
| macOS | Settings (LYNX's #181) | ⌘, | the app's Settings | ⌘, (the same job) |
| macOS | Project info | F11 | Show Desktop (Mission Control, can be switched off) | F11 (FL for Mac keeps it) |
| macOS (Clip-launch) | MIDI Map Mode (Live's key) | ⌘M | Minimize | none on a Mac (toolbar's MIDI button) |
| macOS (Newtone) | Quantize time | ⌘Q | Quit | ⌥⌘Q |
| macOS (Event editor) | Import MIDI | ⌘M | Minimize | none on a Mac |
| GNOME | Browser | Alt+F8 | Resize the window | Shift+Alt+F8 |
| GNOME | Touch keyboard | Alt+F7 | Move the window | Shift+Alt+F7 |
| GNOME | Capture MIDI (LYNX's key) | Ctrl+Shift+Alt+R | Screen recording | none |
| KDE | Next empty pattern (no naming) | Ctrl+F4 | Desktop 4 | Ctrl+Shift+F4 |
| KDE | Close all windows but the focused one | Ctrl+F12 | Show desktop | Ctrl+Shift+F12 |
| KDE (Clip-launch) | Detail view (Live's key) | Ctrl+Alt+L | Lock screen | Ctrl+Shift+Alt+L |
| Windows | — | — | — | every FL key kept |
| all | Exit (new action) | — (Alt+F4 was the system's) | Close the window | **Alt+F4 = File › Exit** (FL's "Close FL Studio"; ⌥F4 on a Mac, as FL for Mac) |

No other default key of the 452 actions is a reserved key on any platform (checked by `oskeys190uk_*` and
`--round190uktest` for Windows, macOS, Linux, GNOME, KDE).

## Rules (core/OsKeys.h)

1. A default key the platform keeps moves to FL Studio for Mac's own key where the manual gives one (only Quick quantize).
2. Else the same key with Shift added, when no action of a place that meets this one (the same panel, or global) has it
   and the platform doesn't keep it either.
3. Else the action has no default key on that platform (it stays in the menus, the toolbar and Manage shortcuts).
4. A key whose job LYNX does itself stays: Alt+F4 = File › Exit (FL's), ⌘, = Settings.
5. macOS's F11 Show Desktop is kept as FL for Mac keeps it (the system's default can be switched off).

Linux picks the desktop from `XDG_CURRENT_DESKTOP` (GNOME, Unity, Budgie, Pantheon, Cinnamon, MATE, Xfce → GNOME's
window keys; KDE → Plasma's; anything else → only the keys every desktop keeps). The unit tests keep FL's reference map.

## Getting the keys to the system

- **macOS:** an `NSEvent` local key monitor (platform/OsKeysMac.mm) sees each key before any LYNX window. ⌘Q → the app's
  quit (`systemRequestedQuit`: the "save changes?" question), ⌘H / ⌥⌘H → `[NSApp hide:]` / `hideOtherApplications:`,
  ⌘M → the focused window minimized (JUCE's), ⌥⌘M → every window, ⌘W → the focused plugin / tool window closed (the main
  window stays), ⌥⌘W → LYNX's Close all windows, ⌘` → the next window, ⌃⌘F / Fn+F → full screen (JUCE's
  ResizableWindow). The key goes nowhere else: a text field, the typing keyboard or a panel can't take it. The keys the
  system takes before any app (⌘Space, ⌘Tab, screenshots, Mission Control) are not bound by default.
- **Every platform:** MainComponent::keyPressed and keyFromSecondaryWindow give a reserved key back (not used, so the
  window manager / Windows' DefWindowProc acts) before the typing keyboard, a panel or the key map see it; Alt+F4 in the
  main window runs File › Exit (the save question), in a secondary window it is the system's (that window closes).
- **The user's own key wins:** a reserved key the user gave an action in Manage shortcuts runs that action (the monitor
  and the main window let it through). Manage shortcuts warns first ("⌘H is the system's key for "Hide". Assigned
  here, it runs this action in LYNX instead." / for a key the system takes first: "...it may never reach this action").
  While it waits for keys, the monitor lets every key through to it.
- **keys.json:** saved overrides only (unchanged); a file now starts with `"$keymap": "2"`. A file without it that names
  FL's own default keys where this platform's moved (an early LYNX wrote every action) leaves those actions at this
  platform's defaults; anything else stays the user's. A moved default the user already uses for another action stays
  the user's (the moved default goes without it).

## Owner decisions (reversible; recommended option taken)

- **Metronome on macOS has no default key** (⇧⌘M is FL's Export MIDI; ⌥⌘M is macOS's Minimize all). Options: ⌥⇧⌘M
  (then Export › Master has none), or another free key.
- **Stop sound ⇧⌘H on macOS** (the Shift rule) vs ⌘. (macOS's "stop" key); FL's Ctrl+Shift+H is "Arrange windows", which
  LYNX doesn't have.
- **Linux follows the desktop** (GNOME / KDE / other) instead of the union of every desktop's keys (that would move FL's
  Ctrl+F4 / Ctrl+F12 / Alt+F7 / Alt+F8 for everyone).
- **macOS ⌘M in the Clip-launch layout** is Minimize, not Live's MIDI Map Mode (Live for Mac keeps ⌘M): the issue asked
  for the system's keys.
