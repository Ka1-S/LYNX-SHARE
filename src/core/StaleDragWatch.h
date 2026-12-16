#pragma once

// Issue #515 (round 190zn-B): the decision of ui/StaleDrag.h's guard, without JUCE (tests/StaleDrag190znTests.inc).
// A drag is watched from a press the system itself shows held; during it the real button state is asked at most every
// checkEveryMs; a drag the program still believes held while the system shows no button is ended, once.

namespace lynx::staledrag
{
constexpr double checkEveryMs = 40.0;

struct Watch
{
    bool watching = false; // a real press is held (as far as we know)
    bool pending = false;  // its end is posted
    double lastCheck = 0.0;

    // a press; `realHeld`: the system shows a button held now (a press made up by a test or a replay shows none)
    void press (bool realHeld, double nowMs) noexcept
    {
        lastCheck = nowMs;
        watching = realHeld;
    }

    void release() noexcept { watching = false; }

    // a drag event: whether to ask the system for the real button state now
    bool wantsCheck (double nowMs) const noexcept { return watching && ! pending && nowMs - lastCheck >= checkEveryMs; }

    // the answer: true = the drag lost its button (end it now; nothing more is asked until the end is done)
    bool checked (bool believedHeld, bool realHeld, double nowMs) noexcept
    {
        lastCheck = nowMs;
        if (! believedHeld || realHeld)
            return false;
        watching = false;
        pending = true;
        return true;
    }

    void ended() noexcept { pending = false; }
};
} // namespace lynx::staledrag
