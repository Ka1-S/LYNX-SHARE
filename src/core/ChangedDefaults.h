#pragma once

// Round 190zb_b (0.1.35 audit J-profile 244538): a LYNX extra whose default turned on in a new version reached its users
// silently (only the release notes said so; ExtrasDefaults.h: an extra the user never set follows the default of the
// LYNX that runs). On the first start of a new version, one notice lists the extras that turned on since the version the
// profile ran before and that the user never set, with a button to Settings › LYNX extras. Once per version
// (defaults-seen.txt in the settings folder: the version that ran last). A new profile gets no notice (everything is new
// to it). No JUCE here (tests/Safety190zbbTests.inc).

#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/ExtrasDefaults.h"
#include "core/UpdateCheck.h"

namespace lynx::extras
{
inline constexpr std::string_view seenFile = "defaults-seen.txt";

struct DefaultsRelease
{
    const char* version;
    std::vector<std::string_view> ids;
};

// The versions whose release turned extras on, with their ids (ExtrasDefaults.h's onSince lists)
inline std::vector<DefaultsRelease> defaultsReleases()
{
    const auto of = [] (std::initializer_list<std::pair<const std::string_view*, const std::string_view*>> lists) {
        std::vector<std::string_view> ids;
        for (const auto& [first, last] : lists)
            ids.insert (ids.end(), first, last);
        return ids;
    };
    return {
        { "0.1.32", of ({ { std::begin (onSince0132), std::end (onSince0132) } }) },
        { "0.1.33", of ({ { std::begin (onSince0133), std::end (onSince0133) } }) },
        { "0.1.34", of ({ { std::begin (onSince0134), std::end (onSince0134) } }) },
        { "0.1.35", of ({ { std::begin (onSince0135), std::end (onSince0135) },
                          { std::begin (onSince0135Hosting), std::end (onSince0135Hosting) },
                          { std::begin (onSince0135Simple), std::end (onSince0135Simple) } }) },
        { "0.1.36", of ({ { std::begin (onSince0136), std::end (onSince0136) } }) },
    };
}

// The extras that turned on after `previous` and up to `running` (versions as CMake writes them, "0.1.35"; a stage
// suffix is ignored) that the user never set (`userSet`, ExtrasDefaults.h). `previous` empty or not a version: the
// profile ran a LYNX SHARE without defaults-seen.txt (0.1.34 or older): only `running`'s own release counts, the
// earlier ones were in the notes of versions the user already had. The same version again: nothing.
inline std::vector<std::string_view> changedDefaults (const std::string& previous, const std::string& running, const std::set<std::string>& userSet)
{
    std::vector<std::string_view> out;
    const auto now = update::parseVersion (running);
    if (! now.valid)
        return out;
    auto before = update::parseVersion (previous);
    const bool known = before.valid;
    for (const auto& release : defaultsReleases())
    {
        const auto v = update::parseVersion (release.version);
        const bool inRange = known ? update::compare (v, before) > 0 && update::compare (v, now) <= 0
                                   : v.major == now.major && v.minor == now.minor && v.patch == now.patch;
        if (! inRange)
            continue;
        for (const auto id : release.ids)
            if (userSet.count (std::string (id)) == 0 && defaultOn (id))
                out.push_back (id);
    }
    return out;
}

// What defaults-seen.txt holds: the version that ran last (one line)
inline std::string parseSeen (std::string_view text)
{
    while (! text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
        text.remove_suffix (1);
    while (! text.empty() && (text.front() == ' ' || text.front() == '\t'))
        text.remove_prefix (1);
    return update::parseVersion (std::string (text)).valid ? std::string (text) : std::string();
}

// The caption of an extra (its switch's text, English: the caller translates it); the id when unknown
inline std::string_view titleOf (std::string_view id)
{
    for (const auto& item : items)
        if (item.id == id)
            return item.title;
    return id;
}
} // namespace lynx::extras
