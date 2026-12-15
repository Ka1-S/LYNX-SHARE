#pragma once

// Round 190zb (audit F-captureMidi:4.0:75b034): Capture MIDI (core/Recorder.h, round 170d, LYNX's own; FL Studio's nearest
// is Tools › "Dump score log to selected pattern", which has no default key and no indicator) shows when it has something
// to capture: a small dot on the Record button while notes played without recording came after the last capture, as
// Ableton Live lights its Capture MIDI button. Visual only: a LYNX extra on by default ("record.captureReady"), off with
// FL-exact. Its key stays Ctrl+Shift+Alt+R: Live's Ctrl+Shift+C is FL's "Clone pattern" (DFM ShortCut 24643 / KeyMap
// pattern.clone) and FL's Dump score log has no key to take over.
// No JUCE: tests/Midi190zbaTests.inc.

namespace lynx::capturecue
{
inline bool shown = true; // ui-options.txt "captureReadyCue" (written only when off)
constexpr double keepMs = 10.0 * 60.0 * 1000.0; // (the score log's useful reach: older notes are not offered)

// `lastPlayedMs`: the newest note-on played without recording (< 0: none); `lastCaptureMs`: the newest note Capture MIDI
// took (< 0: none yet).
constexpr bool ready (double lastPlayedMs, double lastCaptureMs, double nowMs) noexcept
{
    return lastPlayedMs >= 0.0 && lastPlayedMs > lastCaptureMs && nowMs - lastPlayedMs <= keepMs;
}
} // namespace lynx::capturecue
