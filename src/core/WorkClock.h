#pragma once

// Issue #498 (round 190xm): Project info's working time. FL Studio counts the wall-clock time the project is open, focused
// or not (REA round 167g §3: the saver stores Now − the clock reference; nothing pauses it), and LYNX does the same by
// default. LYNX extra "files.workTimeActive" (off by default, Settings › LYNX extras): the clock runs only while LYNX is
// the app in front AND something happened in the last 5 minutes (a click, a mouse move, a key, or playback / recording).
// No JUCE: tests/Issues190xmUiTests.inc.

namespace lynx::workclock
{
inline bool activeOnly = false;               // the extra (ui-options.txt "workTimeActive"); off = FL
inline constexpr double idleSeconds = 300.0;  // "away" after this long without input (the issue's 5 minutes)

// Whether the working time runs now
constexpr bool counts (bool activeOnlyOn, bool foreground, double secondsSinceInput, bool playing) noexcept
{
    return ! activeOnlyOn || (foreground && (playing || secondsSinceInput < idleSeconds));
}
} // namespace lynx::workclock
