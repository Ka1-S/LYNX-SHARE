#pragma once

// Issue #385 (round 190ur, stabbing-emoji): LYNX's helper processes stay out of macOS's Dock and App Switcher.
//
// LYNX starts copies of its own executable as helpers: the plugin sandbox's processes (JUCE's ChildProcessCoordinator,
// "--lynx-plugin-host:<pipe>", engine/PluginSandbox.cpp), the plugin scan's child (--scan-one, engine/PluginHost.cpp),
// the Browser's indexer (--browser-indexer, ui/BrowserComponent.cpp), the Plugin picker's pictures of the native plugins
// (--pluginthumbs, ui/PluginThumbs.cpp), the Windows updater's copy (--apply-update, ui/Updater.cpp) and the self-test's
// crash children (--faulttest, --recoverychild). On macOS the executable sits in LYNX.app, whose Info.plist makes it a
// regular app: each helper that sets up AppKit (every JUCE application does, before initialise()) got its own LYNX icon
// in the Dock and in ⌘Tab, an "app" with no window. The policy below is what platform/HelperDock.h gives each one at the
// very start of initialise(), before any window or event loop:
//  - accessory: no Dock icon, not in ⌘Tab, but its windows can still be clicked and typed into (a sandboxed plugin's
//    editor, a licence box a plugin shows while it is scanned, the thumbnails' off-screen editors);
//  - prohibited: a pure background process (the indexer, the self-test's crash children);
//  - regular: LYNX itself (a normal start, a file to open, the command-line tools and tests).
// "Open in new window" (open -n LYNX.app) is a second LYNX on purpose, with its own window: regular.

#include <string>
#include <vector>

namespace lynx::helperdock
{
enum class Policy
{
    regular,
    accessory,
    prohibited
};

inline const char* name (Policy p)
{
    switch (p)
    {
        case Policy::regular: return "regular";
        case Policy::accessory: return "accessory";
        case Policy::prohibited: return "prohibited";
    }
    return "?";
}

// The options that start a helper (each with its policy below); the macOS update (core/MacUpdateSwap.h) skips these processes
// when it looks for other LYNX windows: a helper left behind by a session that crashed has no window to close (round 193d)
inline const std::vector<std::string>& helperOptions()
{
    static const std::vector<std::string> all { "--scan-one", "--pluginthumbs", "--apply-update", "--browser-indexer", "--faulttest", "--recoverychild" };
    return all;
}

// The helper a command line starts and its policy. `sandboxId` is JUCE's worker id of the plugin sandboxes
// (engine/PluginSandbox.h pluginSandboxId): JUCE passes "--<id>:<pipe name>".
inline Policy forArgs (const std::vector<std::string>& args, const std::string& sandboxId)
{
    const auto sandboxPrefix = "--" + sandboxId + ":";
    for (const auto& a : args)
    {
        if (! sandboxId.empty() && a.compare (0, sandboxPrefix.size(), sandboxPrefix) == 0)
            return Policy::accessory;
        if (a == "--scan-one" || a == "--pluginthumbs" || a == "--apply-update")
            return Policy::accessory;
        if (a == "--browser-indexer" || a == "--faulttest" || a == "--recoverychild")
            return Policy::prohibited;
    }
    return Policy::regular;
}
} // namespace lynx::helperdock
