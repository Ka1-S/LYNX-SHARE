#pragma once

// When the ARA heartbeat may call into the plugins (round 192e, issue #556). On Linux a Windows ARA plugin runs behind a
// bridge: a call such as notifyModelUpdates is answered by the plugin's own GUI thread, and LYNX's message thread waits
// for it. The same GUI thread may just then wait for LYNX's message thread (the plugin changes its editor's size: the
// host's run loop has to do that), and both wait for ever: "Edit in ARA" froze LYNX. The heartbeat only collects news
// (analysis, edits), so it can wait. It is held
//  - while an editor opens, closes or changes its size, until its size has stayed the same for settleMs;
//  - while a mouse button is down with an editor open (its window may be resized; an edit is taken when it ends anyway);
//  - while something waits to be run by the message thread's run loop, but no longer than waitMs in a row (one of LYNX's
//    own sources may be the one that is busy).
// What is left: a plugin that starts such a request by itself, with nothing of the above, during the call.

#include <cstdint>
#include <optional>

namespace lynx::ara
{
class BeatGate
{
public:
    static constexpr double settleMs = 1500.0, waitMs = 500.0;

    // `editors`: a value that changes with the open editors and their sizes (0: none open). True: call now.
    bool open (std::uint64_t editors, bool mouseDown, bool requestWaiting, double nowMs) noexcept
    {
        if (editors != last)
        {
            last = editors;
            changedAt = nowMs;
        }
        if (changedAt && nowMs - *changedAt < settleMs)
            return false;
        changedAt.reset();
        if (editors != 0 && mouseDown)
            return false;
        if (! requestWaiting)
        {
            waitingSince.reset();
            return true;
        }
        if (! waitingSince)
            waitingSince = nowMs;
        if (nowMs - *waitingSince < waitMs)
            return false;
        waitingSince.reset();
        return true;
    }

private:
    std::uint64_t last = 0;
    std::optional<double> changedAt, waitingSince;
};
} // namespace lynx::ara
