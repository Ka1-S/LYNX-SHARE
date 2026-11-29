#pragma once

// Round 190so (issue #312, yannikthegenius): "Jump to time marker 1…9" (REAPER's number keys). The nine actions are in
// Manage shortcuts (Playlist) and in the Playlist's Time markers menu. Marker N is the Nth marker of the current
// arrangement from the left, as the ruler shows them (Song::markers(), sorted by tick), whatever its kind.
//
// FL 2026 uses the plain number keys in its Playlist (live check 190so, NOTES.md): with the typing keyboard off 1-5 zoom
// (Shift+1-5 too); with it on the digits play notes; 7 / 8 / 9 pitch the selected clips down / up a semitone and reverse
// them, with any modifier (Ctrl: "incremental"). So the plain keys are a LYNX extra, off by default ("Number keys 1-9 jump
// to time markers (REAPER)", ui-options.txt markerNumberKeys): with it on, a plain 1-9 in the focused Playlist jumps to
// that marker while the typing keyboard is off; with the typing keyboard on the keys keep playing notes. No JUCE.

#include <vector>

#include "core/Song.h"

namespace lynx::markerjump
{
inline bool numberKeys = false;

// The index into `markers` (sorted by tick) of marker number `n` (1-based); -1 when there is none.
inline int indexOf (const std::vector<Marker>& markers, int n) noexcept
{
    return n >= 1 && n <= (int) markers.size() ? n - 1 : -1;
}

// The marker number a key press asks for (1..9), or 0: not a plain number key, or the typing keyboard has it.
// `key`: the key code (the upper-case ASCII code for printable keys, core/KeyMap.h).
inline int numberOfKey (int key, bool anyModifier, bool typingKeyboard) noexcept
{
    if (anyModifier || typingKeyboard || key < '1' || key > '9')
        return 0;
    return key - '0';
}
} // namespace lynx::markerjump
