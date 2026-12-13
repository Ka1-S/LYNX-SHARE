#pragma once

// Round 190ye (owner decision X4): the Clip-launch layout's Session meters step at most 60 times a second, whatever the
// display's rate (the clip grid's frame ticker runs at the display's refresh: on a 144 Hz display the Session mixer's
// meters were stepped and repainted 144 times a second while playing). The grid itself keeps the display's rate.
// No JUCE: tested in isolation (tests/UiText190yeTests.inc).

namespace lynx::ui
{
struct MeterStep
{
    double stepMs = 1000.0 / 60.0;
    // a frame that comes up to this early still steps: a 60 Hz display's frames with a little jitter are never skipped
    // (skipping every other one would halve the meters to 30 Hz)
    double slackMs = 4.0;
    double nextMs = 0.0;

    // Whether the meters step on the frame at `nowMs` (a steady clock in ms); over time at most 1000 / stepMs a second.
    bool due (double nowMs) noexcept
    {
        if (nowMs + slackMs < nextMs)
            return false;
        const auto steady = nextMs + stepMs, afterPause = nowMs + stepMs - slackMs;
        nextMs = steady > afterPause ? steady : afterPause;
        return true;
    }
};
} // namespace lynx::ui
