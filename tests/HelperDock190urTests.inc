// Round 190ur: issue #385 — LYNX's helper copies of itself (plugin sandbox, plugin scan, Browser indexer, plugin
// pictures, updater, the self-test's crash children) stay out of macOS's Dock and ⌘Tab: core/HelperDock.h names the
// activation policy each command line gets (platform/HelperDockMac.mm sets it first in initialise()). --round190urtest
// asks macOS for the policy of helpers it starts.

#include "core/HelperDock.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace helperdock190ur
{
inline std::filesystem::path sourceRoot()
{
    const auto here = std::filesystem::path (__FILE__).parent_path().parent_path() / "src";
    for (const auto& c : { here, std::filesystem::current_path() / "src", std::filesystem::current_path().parent_path() / "src" })
        if (std::filesystem::is_regular_file (c / "engine" / "PluginSandbox.h"))
            return c;
    return {};
}

inline std::string read (const std::filesystem::path& p)
{
    std::ifstream in (p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
} // namespace helperdock190ur

TEST (helperdock190ur_helpers_are_not_regular_apps)
{
    using lynx::helperdock::forArgs;
    using lynx::helperdock::Policy;
    const std::string id = "lynx-plugin-host";
    CHECK (forArgs ({ "/A/LYNX.app/Contents/MacOS/LYNX", "--lynx-plugin-host:lynx_0a1b" }, id) == Policy::accessory);
    CHECK (forArgs ({ "LYNX", "--scan-one", "AudioUnit", "AudioUnit:Effects/aufx,dely,appl", "/tmp/r.xml" }, id) == Policy::accessory);
    CHECK (forArgs ({ "LYNX", "--pluginthumbs", "/tmp/t" }, id) == Policy::accessory);
    CHECK (forArgs ({ "LYNX", "--apply-update", "s.exe", "C:/LYNX", "12", "" }, id) == Policy::accessory);
    CHECK (forArgs ({ "LYNX", "--browser-indexer", "12", "/tmp/roots.txt" }, id) == Policy::prohibited);
    CHECK (forArgs ({ "LYNX", "--faulttest", "plain", "/tmp/f" }, id) == Policy::prohibited);
    CHECK (forArgs ({ "LYNX", "--recoverychild", "save", "/tmp/r" }, id) == Policy::prohibited);
    // LYNX's own starts stay regular apps (a Dock icon, ⌘Tab)
    CHECK (forArgs ({ "LYNX" }, id) == Policy::regular);
    CHECK (forArgs ({ "LYNX", "/Users/a/song.flp" }, id) == Policy::regular);
    CHECK (forArgs ({ "LYNX", "/Users/a/--scan-one.lynx" }, id) == Policy::regular);
    CHECK (forArgs ({ "LYNX", "--lynx-plugin-host" }, id) == Policy::regular); // (JUCE's worker form has ":<pipe>")
    CHECK (forArgs ({ "LYNX", "--selftest", "/tmp/s.txt", "/tmp/s.lynx" }, id) == Policy::regular);
    CHECK (forArgs ({ "LYNX", "--lynx-plugin-host:x" }, "") == Policy::regular);
    CHECK (std::string (lynx::helperdock::name (Policy::accessory)) == "accessory");
}

TEST (helperdock190ur_the_sources_use_it)
{
    const auto root = helperdock190ur::sourceRoot();
    if (root.empty())
        return; // (the sources are not next to the tests)
    // the sandbox id the policy knows is the one the sandbox uses
    CHECK (helperdock190ur::read (root / "engine" / "PluginSandbox.h").find ("pluginSandboxId = \"lynx-plugin-host\"") != std::string::npos);
    // every helper flag is one the app dispatches on (Main.cpp / BrowserComponent.cpp) and one the app starts itself with
    const auto main = helperdock190ur::read (root / "Main.cpp");
    for (const auto* flag : { "--scan-one", "--pluginthumbs", "--browser-indexer", "--faulttest", "--recoverychild", "--apply-update" })
        CHECK (main.find (std::string ("\"") + flag + "\"") != std::string::npos);
    CHECK (helperdock190ur::read (root / "ui" / "PluginThumbs.cpp").find ("\"--pluginthumbs\"") != std::string::npos);
    CHECK (helperdock190ur::read (root / "ui" / "BrowserComponent.cpp").find ("\"--browser-indexer\"") != std::string::npos);
    CHECK (helperdock190ur::read (root / "engine" / "PluginHost.cpp").find ("\"--scan-one\"") != std::string::npos);
    // initialise() sets the policy first, before any window or event loop
    const auto init = main.find ("void initialise (const juce::String& commandLine) override");
    const auto call = main.find ("lynx::platform::applyHelperDockPolicy (commandLine);");
    CHECK (init != std::string::npos && call != std::string::npos && call > init && call - init < 600);
}
