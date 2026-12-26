#pragma once

#include <string_view>

namespace lynx::reportfacts
{
// Round 192a: what the session file notes since 0.1.36 about the way a session ended stays on this computer. A report leaves
// these steps out, so it holds the same kinds of facts as 0.1.35's, until the owner has decided about sending them and the
// privacy text says so. This switch is the only place.
inline constexpr bool sendNewFacts = false;

// `step`: with or without its time stamp ("HH:MM:SS ")
inline bool leaveOut (std::string_view step, bool send = sendNewFacts) noexcept
{
    if (send)
        return false;
    if (step.size() > 9 && step[2] == ':' && step[5] == ':' && step[8] == ' ')
        step.remove_prefix (9);
    for (const std::string_view start : { "exit called (", "seen by the next start: ", "the audio threads worked without a pause up to",
                                          "ended by SIGINT", "ended by SIGQUIT" })
        if (step.substr (0, start.size()) == start)
            return true;
    return false;
}
} // namespace lynx::reportfacts
