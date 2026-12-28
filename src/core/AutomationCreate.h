#pragma once

// Issue #594 (round 194t): what "Create automation clip" shows afterwards. FL Studio 2026.1.7 (checked 2026-12-27:
// right-click › Create automation clip on a channel's pan and volume knobs, a mixer pan knob and a Sampler knob) puts the
// clip in the Playlist, brings the Playlist forward with the new clip as the Picker's choice, and opens no window; a
// double-click on the clip opens its editor. LYNX opened the editor every time (since a1d871e270, 2026-10-13).
// Settings › LYNX extras "Open the automation editor when creating automation", off by default (FL's way);
// ui-options.txt "automationEditorOnCreate". A clip linked to nothing yet (Add › Automation clip) still opens its editor:
// that is where it gets linked.
//
// No JUCE.

#include <functional>

namespace lynx::autocreate
{
// "Open the automation editor when creating automation" (LYNX extra, off by default)
inline bool& opensEditor() noexcept
{
    static bool on = false;
    return on;
}
// The main window shows a clip just made: the Playlist in front, the new automation's clips selected, the Picker and
// the pencil on it (FL). Bound by the main window (message thread); empty in tests and off-screen runs.
inline std::function<void (int automation)> reveal;
} // namespace lynx::autocreate
