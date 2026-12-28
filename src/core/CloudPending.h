#pragma once

// Cloud copies (round 197c): the projects whose copy still waits to be sent, kept as "pending=<path>" lines in
// cloud-copies-secret.txt so a quit before the upload loses nothing (ui/CloudCopies.cpp). No JUCE: the tests share it.

#include <algorithm>
#include <cstddef>
#include <vector>

namespace lynx::cloudpending
{
inline constexpr std::size_t maxPending = 200;

// The newest `cap` entries are kept (oldest first in the list): on load and on every save (192d / coordinator, 0.1.36)
template <typename Str>
void cap (std::vector<Str>& list, std::size_t limit = maxPending)
{
    if (list.size() > limit)
        list.erase (list.begin(), list.begin() + (std::ptrdiff_t) (list.size() - limit));
}

// `path` waits (true) or not (false); true when the list changed. An entry added again moves to the newest end.
template <typename Str>
bool set (std::vector<Str>& list, const Str& path, bool waiting, std::size_t limit = maxPending)
{
    const auto it = std::find (list.begin(), list.end(), path);
    if (! waiting)
    {
        if (it == list.end())
            return false;
        list.erase (it);
        return true;
    }
    if (it != list.end())
        return false;
    list.push_back (path);
    cap (list, limit);
    return true;
}

// The resend at start-up (about 30 s after the window is up) goes only if, at that moment, the switch is still on, a
// recovery code is kept and offline mode is off; otherwise the entries stay for a later start
inline bool resendNow (bool switchOn, bool hasCode, bool offline) noexcept
{
    return switchOn && hasCode && ! offline;
}
} // namespace lynx::cloudpending
