#pragma once

// The main window's title (round 193b): "LYNX SHARE", or "LYNX SHARE - My song" with a project's name.
//
// Issue #566: Settings › LYNX extras "The version in the window's title (LYNX)" (ui-options.txt titleVersion, off by
// default) puts the version after the program's name, so the project stays at the end: "LYNX SHARE 0.1.36 - My song".
//
// No JUCE: tested in tests/Round193bTests.inc.

#include <string>

namespace lynx::windowtitle
{
inline bool versionShown = false;

inline std::string compose (const std::string& project, const std::string& version, bool withVersion)
{
    std::string title = "LYNX SHARE";
    if (withVersion && ! version.empty())
        title += " " + version;
    if (! project.empty())
        title += " - " + project;
    return title;
}
} // namespace lynx::windowtitle
