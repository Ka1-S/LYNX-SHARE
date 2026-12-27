#pragma once

// Discussion #486 (round 193d): Settings > LYNX extras > "Show the Tracker (LYNX)". On by default. Off, no menu, list, guide or
// shortcut offers the Tracker (core/KeyMap.h isShown: its actions have no keys then, so Shift+F7 is free), and its window
// and the Simple dock's tab are closed. Notes, projects, the key map's file and opening tracker modules don't depend on it.
// Message thread.
namespace lynx::trackerview
{
inline bool shown = true;
}
