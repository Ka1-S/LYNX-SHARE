#pragma once

// Round 192a: the end of a plugin's process (engine/SandboxWorker.cpp, the child; engine/PluginSandbox.cpp, LYNX).
//
// A process LYNX is done with ends by its message thread: the plugins are destroyed, the app quits. A plugin that hangs there
// (in its destructor, in a state it saves, waiting for a thread of its own) kept the process for ever: every close of such a
// project left one behind, with its memory and its audio driver or licence. JUCE's own notice does not help: the child's side
// handles LYNX's kill message and a lost connection on that same message thread.
//
//  - The child watches itself: a thread of its own (it takes no lock and allocates nothing) knows since when the process should
//    be gone and ends it by force when the time below is over (EndWatch).
//  - LYNX is the backup for a process that cannot do that (frozen): it ends its own child, and only that one, once the child
//    has outlived its longest own limit by a minute (reapAfterMs; platform/OwnChild.h).
//  - Not covered: a process that is frozen while LYNX itself is gone.

#include <algorithm>
#include <cstdio>

#include "core/PluginScanPolicy.h"

namespace lynx::hostend
{
struct Limits
{
    int idleMs = scanpolicy::stallMs;    // nothing done for this long: hung
    int busyMs = scanpolicy::busyCapMs;  // working never longer than this after it was asked to end
    int stateMs = scanpolicy::busyCapMs; // a state being saved or loaded: from when that began (a sampler with a large library
                                         // may do nothing one can see while it reads a slow drive)
    int marginMs = 60000;                // LYNX, on top of the longest of them
};

// Round 192a2: a process in which no plugin was ever finished, and the one that loads there is not wanted any more (undone,
// removed, LYNX closed): a moment to end by itself, then by force
inline constexpr int unwantedMs = 3000;

// LYNX_TEST_END_MS=<idle>,<busy>,<state>,<margin> (--slowhost191ptest): shorter ones. Anything else: the app's own.
inline Limits limitsFrom (const char* text)
{
    Limits l;
    if (text != nullptr && std::sscanf (text, "%d,%d,%d,%d", &l.idleMs, &l.busyMs, &l.stateMs, &l.marginMs) == 4
        && std::min ({ l.idleMs, l.busyMs, l.stateMs, l.marginMs }) > 0)
        return l;
    return {};
}

// when LYNX itself ends the process, after it was asked to end
constexpr int reapAfterMs (const Limits& l) noexcept { return std::max (l.busyMs, l.stateMs) + l.marginMs; }

// The child's side: asked for now and then, from the moment the process should end.
class EndWatch
{
public:
    explicit EndWatch (const Limits& l) noexcept : limits (l) {}

    // `elapsedMs` since it was asked to end; `stateForMs` how long the message thread has been in one save or load of a state
    // (-1: in none). True: the time is over.
    bool expired (int elapsedMs, scanpolicy::ChildActivity now, int stateForMs) noexcept
    {
        now.windows = 0; // (a plugin window that is still up is no reason to stay: nobody can use it any more)
        const auto worked = seen && scanpolicy::childWorked (last, now, elapsedMs - lastAt);
        last = now;
        lastAt = elapsedMs;
        seen = true;
        if (worked || stateForMs >= 0) // (after a state the time without work starts again: the rest of the end follows it)
            lastWork = elapsedMs;
        if (elapsedMs >= std::max (limits.stateMs, limits.busyMs))
            return true;
        if (stateForMs >= 0)
        {
            stateSeen = true;
            return stateForMs >= limits.stateMs;
        }
        // (a state may have used up the time for work: what follows it then has the time without work, and the whole)
        return (elapsedMs >= limits.busyMs && ! stateSeen) || elapsedMs - lastWork >= limits.idleMs;
    }

private:
    const Limits limits;
    scanpolicy::ChildActivity last {};
    int lastAt = 0, lastWork = 0;
    bool seen = false, stateSeen = false;
};

// Whether a process is the one LYNX started. A process's number alone says nothing: the system gives it to another one once it
// is free. So: LYNX is its parent, it started after LYNX did, and it is the very one that was looked at when it was taken.
struct Identity
{
    int pid = 0, parent = 0;
    long long started = 0; // the system's own unit; only compared
};
constexpr bool isChildOf (const Identity& p, const Identity& us) noexcept
{
    return p.pid > 1 && p.pid != us.pid && us.pid > 1 && p.parent == us.pid && us.started > 0 && p.started >= us.started;
}
constexpr bool sameProcess (const Identity& a, const Identity& b) noexcept
{
    return a.pid > 1 && a.started > 0 && a.pid == b.pid && a.parent == b.parent && a.started == b.started;
}
} // namespace lynx::hostend
