#pragma once

// Opt-in anonymous session counter (round 190xv, plan: ci035_190xq/SESSION-COUNTER-PLAN.md; owner approval 12-06).
//
// Off by default (Settings › General › Crash reports › "Count sessions"). When it is on, LYNX sends ONE small POST per
// ended session and nothing else, so the crash-free rate per version and OS can be measured:
//
//   {"schema":1,"version":"0.1.35","os":"windows","arch":"x86_64","ended":"clean","minutes":"5-30"}
//
// - no ID of any kind: no machine / install / session id, no time stamp (the server counts per its own UTC day);
// - coarse buckets only: the OS has no version, the minutes are one of four ranges;
// - "ended": clean (normal quit), crash (crash file), hang (ended while frozen), unclean (ended without a word: killed,
//   power loss, fail-fast). The plan listed clean / crash / hang only; "unclean" keeps those ends from being counted as
//   crashes. It is still one value of a closed list: no more data;
// - test mode, offline mode, --demo and CI machines never send (quietEnvironment).
// Only sessions that STARTED with the switch on are counted (each writes a marker file at start); turning the switch off
// deletes the markers, so nothing is sent later about a session from before.
//
// No JUCE here: the tests and the app share it. The app side is ui/SessionCounter.{h,cpp}; the server is
// server/app/lynx_session.py (it accepts exactly these six keys and values, nothing else).

#include <cstdint>
#include <string>

namespace lynx::sessioncounter
{
inline constexpr int schema = 1;
inline constexpr const char* defaultEndpoint = "https://api.lynx-share.com/v1/session";

// the four minute ranges (a session's length is never sent more precisely)
inline const char* bucketMinutes (double minutes) noexcept
{
    if (! (minutes >= 0.0)) // (NaN or a clock that went back: the shortest range)
        return "0-5";
    if (minutes < 5.0)
        return "0-5";
    if (minutes < 30.0)
        return "5-30";
    if (minutes < 120.0)
        return "30-120";
    return "120+";
}

// "clean" | "crash" | "hang" | "unclean"; anything else is "unclean"
inline const char* endedValue (const std::string& kind) noexcept
{
    if (kind == "clean")
        return "clean";
    if (kind == "crash")
        return "crash";
    if (kind == "hang")
        return "hang";
    return "unclean";
}

// "windows" | "linux" | "macos": the family only, never the OS version
inline const char* osValue() noexcept
{
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#else
    return "linux";
#endif
}

inline const char* archValue() noexcept
{
#if defined(__aarch64__) || defined(_M_ARM64) || defined(__arm64__)
    return "arm64";
#else
    return "x86_64";
#endif
}

// A version the server accepts: digits and dots only ("0.1.35", "0.1.35.1"), at most 16 characters; anything else
// (a branch name, a "-dev" suffix) is sent as "other" so a build can never leak more than its release number.
inline std::string versionValue (const std::string& version)
{
    if (version.empty() || version.size() > 16 || version.front() == '.' || version.back() == '.')
        return "other";
    int dots = 0;
    for (const char c : version)
    {
        if (c == '.')
            ++dots;
        else if (c < '0' || c > '9')
            return "other";
    }
    return dots >= 1 && dots <= 3 ? version : std::string ("other");
}

// The whole body, in this key order, with no space: the server checks it field by field
inline std::string buildBody (const std::string& version, const std::string& ended, double minutes, const char* os = osValue(),
                              const char* arch = archValue())
{
    std::string s = "{\"schema\":" + std::to_string (schema);
    s += ",\"version\":\"" + versionValue (version) + "\"";
    s += ",\"os\":\"" + std::string (os) + "\"";
    s += ",\"arch\":\"" + std::string (arch) + "\"";
    s += ",\"ended\":\"" + std::string (endedValue (ended)) + "\"";
    s += ",\"minutes\":\"" + std::string (bucketMinutes (minutes)) + "\"}";
    return s;
}

// Not a person's session: test mode, offline mode, --demo, a CI machine (CI / GITHUB_ACTIONS set), or
// LYNX_NO_SESSION_COUNTER set. Nothing is counted or sent then.
inline bool quietEnvironment (bool testMode, bool offlineMode, bool demoMode, const std::string& ci, const std::string& githubActions,
                              const std::string& noCounter) noexcept
{
    return testMode || offlineMode || demoMode || ! ci.empty() || ! githubActions.empty() || ! noCounter.empty();
}

// The marker a counted session leaves while it runs (session-counter/open-<pid>.txt): which process, and when it began
struct Marker
{
    std::uint32_t pid = 0;
    std::uint64_t processStart = 0; // the crash guard's process start value (Windows: creation time; 0 elsewhere)
    std::int64_t beganMs = 0;       // wall clock, ms since 1970 (kept on this computer only, never sent)
};

inline std::string formatMarker (const Marker& m)
{
    return "pid=" + std::to_string (m.pid) + "\nstart=" + std::to_string (m.processStart) + "\nbegan=" + std::to_string (m.beganMs) + "\n";
}

inline bool parseMarker (const std::string& text, Marker& m)
{
    m = {};
    bool pid = false, began = false;
    std::size_t at = 0;
    while (at < text.size())
    {
        auto end = text.find ('\n', at);
        if (end == std::string::npos)
            end = text.size();
        const auto line = text.substr (at, end - at);
        at = end + 1;
        const auto eq = line.find ('=');
        if (eq == std::string::npos)
            continue;
        const auto key = line.substr (0, eq);
        auto value = line.substr (eq + 1);
        if (! value.empty() && value.back() == '\r')
            value.pop_back();
        if (value.empty() || value.size() > 20 || value.find_first_not_of ("0123456789") != std::string::npos)
            return false;
        const auto number = std::stoull (value);
        if (key == "pid")
        {
            if (number == 0 || number > 0xffffffffull)
                return false;
            m.pid = (std::uint32_t) number;
            pid = true;
        }
        else if (key == "start")
            m.processStart = (std::uint64_t) number;
        else if (key == "began")
        {
            if (number > 0x7fffffffffffffffull)
                return false;
            m.beganMs = (std::int64_t) number;
            began = true;
        }
    }
    return pid && began;
}

// Minutes between a marker's start and the last sign of life of its session (its breadcrumb file's last write)
inline double minutesBetween (std::int64_t beganMs, std::int64_t lastMs) noexcept
{
    return lastMs > beganMs ? (double) (lastMs - beganMs) / 60000.0 : 0.0;
}
} // namespace lynx::sessioncounter
