#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace lynx::sessionlife
{
// Round 192a (crash reports: many Linux sessions "ended without closing" with nothing that says why). While LYNX runs, its session
// file keeps a sign of life, once a minute; the next start compares it with the computer as it is then and says in one line of the
// report what it can tell: the computer was started again, the desktop session is another one, the kernel ended programs for lack of
// memory, how far a normal close got. The boot id and the session id stay in the file on this computer; the line only says whether
// they changed.
struct Facts
{
    std::string boot, desktopSession;             // "": not known
    std::int64_t time = 0;                        // seconds since 1970
    std::int64_t ownMb = -1, freeMb = -1, totalMb = -1, swapUsedMb = -1;
    std::int64_t oomKills = -1;                   // /proc/vmstat oom_kill: since the computer was started
    std::int64_t sleeps = 0;                      // how often the computer slept while LYNX ran
};

inline std::string toText (const Facts& f)
{
    char numbers[200];
    std::snprintf (numbers, sizeof (numbers), "%lld %lld %lld %lld %lld %lld %lld", (long long) f.time, (long long) f.ownMb, (long long) f.freeMb,
                   (long long) f.totalMb, (long long) f.swapUsedMb, (long long) f.oomKills, (long long) f.sleeps);
    const auto word = [] (const std::string& s) { return s.empty() || s.find (' ') != std::string::npos ? std::string ("-") : s; };
    return std::string (numbers) + " " + word (f.boot) + " " + word (f.desktopSession);
}

inline bool fromText (const std::string& text, Facts& f)
{
    long long n[7] = {};
    char boot[80] = {}, session[80] = {};
    if (std::sscanf (text.c_str(), "%lld %lld %lld %lld %lld %lld %lld %79s %79s", n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6, boot, session) != 9)
        return false;
    f.time = n[0], f.ownMb = n[1], f.freeMb = n[2], f.totalMb = n[3], f.swapUsedMb = n[4], f.oomKills = n[5], f.sleeps = n[6];
    f.boot = std::string_view (boot) == "-" ? "" : boot;
    f.desktopSession = std::string_view (session) == "-" ? "" : session;
    return true;
}

// `last`: the ended session's; `now`: this start's; `bootedAt`: when the computer was started (0: not known); `closing`: how far a
// normal close got ("": none began)
inline std::string describe (const Facts& last, const Facts& now, std::int64_t bootedAt, const std::string& closing)
{
    const auto minutes = [] (std::int64_t s) { return std::to_string ((s < 0 ? 0 : s) / 60) + " min"; };
    std::string s = "last sign of life " + minutes (now.time - last.time) + " before this start";
    if (last.ownMb >= 0)
        s += ", LYNX used " + std::to_string (last.ownMb) + " MB, " + std::to_string (last.freeMb) + " of " + std::to_string (last.totalMb) + " MB free, swap used "
           + std::to_string (last.swapUsedMb) + " MB";
    if (last.sleeps > 0)
        s += ", the computer had slept " + std::to_string (last.sleeps) + " x";
    if (! closing.empty())
        s += "; it was closing, reached: " + closing;
    if (! last.boot.empty() && ! now.boot.empty() && last.boot != now.boot)
        return s + "; since then the computer was started again" + (bootedAt > 0 ? ", " + minutes (bootedAt - last.time) + " after it" : std::string());
    if (last.oomKills >= 0 && now.oomKills > last.oomKills)
        s += "; since then the kernel ended " + std::to_string (now.oomKills - last.oomKills) + " program(s) for lack of memory";
    if (! last.desktopSession.empty() && ! now.desktopSession.empty() && last.desktopSession != now.desktopSession)
        s += "; another desktop session now (logged out since, or started from another place)";
    return s;
}
} // namespace lynx::sessionlife
