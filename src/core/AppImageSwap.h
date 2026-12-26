#pragma once

// Issue #576 (round 193b): the updated AppImage takes the old one's place, so whatever starts LYNX SHARE (its own menu entry,
// Gear Lever's, a panel icon, a script) starts the new version. JUCE-free; the app side is ui/Updater.cpp.
//
// The new AppImage is made at "<file>.new" beside the old one and checked there (signed SHA-256). Then:
//   1. it gets the old file's permissions, and always the owner's right to start it, and is written out to the disk;
//   2. the old AppImage gets a second name, "<file>.old" (a hard link: the file itself never moves);
//   3. "<file>.new" is renamed to "<file>", which replaces it in one step: at every moment the path holds a whole AppImage.
// A file system without hard links (exFAT, FAT) renames the old one to "<file>.old" first and puts it back when 3. fails.
// Neither name ends in .AppImage: Gear Lever, AppImageLauncher and appimaged list what does, and would show LYNX twice.

#include "core/Utf8Path.h"

#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>

#if ! defined(_WIN32)
 #include <fcntl.h>
 #include <unistd.h>
#endif

namespace lynx::update
{
inline std::string appImageStaged (const std::string& current) { return current.empty() ? std::string() : current + ".new"; }
inline std::string appImageKept (const std::string& current) { return current.empty() ? std::string() : current + ".old"; }

struct AppImageSwap
{
    bool ok = false;
    std::string error; // the step that failed and the system's words (update.log)
};

// Puts `staged` (whole and checked) at `current`. `keepOld` false: the kept copy already there stays as it is (a second
// update before the first one was started: the version that is known to run is the one worth keeping).
// On failure `current` is what it was, and `staged` is still there.
inline AppImageSwap swapAppImage (const std::string& current, const std::string& staged, bool keepOld = true)
{
    namespace fs = std::filesystem;
    std::error_code e;
    const auto failed = [&e] (const char* step) { return AppImageSwap { false, std::string (step) + ": " + e.message() }; };
    // (the file itself when the path is a link: the link then leads to the new version)
    const auto place = fs::canonical (upath::fromUtf8 (current), e);
    if (e)
        return failed ("the old AppImage");
    const auto fresh = upath::fromUtf8 (staged), kept = upath::fromUtf8 (appImageKept (current));
    const auto rights = fs::status (place, e).permissions();
    if (e)
        return failed ("the old AppImage's permissions");
    fs::permissions (fresh, rights | fs::perms::owner_read | fs::perms::owner_write | fs::perms::owner_exec, e);
    if (e)
        return failed ("the new AppImage's permissions");
   #if ! defined(_WIN32)
    if (const int fd = ::open (fresh.c_str(), O_RDONLY | O_CLOEXEC); fd >= 0)
    {
        ::fsync (fd); // (after a power cut the path holds a whole file, not a name without its bytes)
        ::close (fd);
    }
   #endif
    bool moved = false;
    if (keepOld)
    {
        fs::remove (kept, e);
        e.clear();
        fs::create_hard_link (place, kept, e);
        if (e)
        {
            e.clear();
            fs::rename (place, kept, e);
            if (e)
                return failed ("the old AppImage's second name");
            moved = true;
        }
    }
    fs::rename (fresh, place, e);
    if (! e)
        return { true, {} };
    const auto result = failed ("the new AppImage's place");
    std::error_code ignored;
    if (moved)
        fs::rename (kept, place, ignored);
    else if (keepOld)
        fs::remove (kept, ignored);
    return result;
}

// The version in an AppImage's file name against `version` ("0.1.36" or "0.1.36-beta"; the numbers count): none, this one,
// or another one.
enum class AppImageName { none, same, other };
inline AppImageName appImageName (const std::string& path, const std::string& version)
{
    const auto digit = [] (char c) { return std::isdigit ((unsigned char) c) != 0; };
    // the "1.2.3" that starts at `at`, which goes past it; empty with fewer than two dots
    const auto numbers = [&digit] (const std::string& s, std::size_t& at) {
        const auto from = at;
        int dots = 0;
        for (; at < s.size() && (digit (s[at]) || (s[at] == '.' && at + 1 < s.size() && digit (s[at + 1]))); ++at)
            dots += s[at] == '.';
        return dots >= 2 ? s.substr (from, at - from) : std::string();
    };
    std::size_t at = 0;
    const auto wanted = numbers (version, at);
    const auto name = path.substr (path.find_last_of ('/') + 1); // (npos + 1 = 0)
    auto result = AppImageName::none;
    for (std::size_t i = 0; i < name.size() && ! wanted.empty();)
    {
        if (! digit (name[i]))
        {
            ++i;
            continue;
        }
        const auto found = numbers (name, i);
        if (found == wanted)
            return AppImageName::same;
        if (! found.empty())
            result = AppImageName::other;
    }
    return result;
}
// LYNX-0.1.35-x86_64.AppImage after the update to 0.1.36: the name stays (menu entries hold it) and the "was updated" bar
// says so
inline bool appImageNamesOther (const std::string& path, const std::string& version) { return appImageName (path, version) == AppImageName::other; }
inline bool appImageNamed (const std::string& path, const std::string& version) { return appImageName (path, version) == AppImageName::same; }
} // namespace lynx::update
