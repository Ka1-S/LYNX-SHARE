// PR #386 (TheAifam5), round 190uo: in the Flatpak the LinuxAudio plugin extensions' folders
// (/app/extensions/Plugins/{vst3,clap,lv2,vst}) join the default plugin folders, only those that exist, and only in a
// Flatpak (core/FlatpakPlugins.h; platform::standardPluginFolders). A fake marker file and fake folders here.

#include "core/FlatpakPlugins.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

namespace flatpak386
{
inline void setEnv (const char* name, const char* value) // (nullptr: unset)
{
#if defined(_WIN32)
    _putenv_s (name, value != nullptr ? value : "");
#else
    if (value != nullptr)
        setenv (name, value, 1);
    else
        unsetenv (name);
#endif
}
} // namespace flatpak386

TEST (flatpak386_extension_plugin_folders)
{
    namespace fs = std::filesystem;
    using namespace lynx;
    const char* before = std::getenv ("FLATPAK_ID");
    const std::string saved = before != nullptr ? before : "";
    const auto noInfo = fs::temp_directory_path() / "lynx-flatpak386-no-such-file";

    // detection: only the sandbox's regular /.flatpak-info (a fake one here); FLATPAK_ID alone is no Flatpak
    flatpak386::setEnv ("FLATPAK_ID", nullptr);
    CHECK (! flatpak::running (noInfo));
    flatpak386::setEnv ("FLATPAK_ID", "");
    CHECK (! flatpak::running (noInfo));
    flatpak386::setEnv ("FLATPAK_ID", "com.lynx_share.LYNX");
    CHECK (! flatpak::running (noInfo)); // (an inherited FLATPAK_ID does not disable the native update behaviour)
    flatpak386::setEnv ("FLATPAK_ID", nullptr);
    const auto root = fs::temp_directory_path() / ("lynx-flatpak386-" + std::to_string (std::random_device {}()));
    fs::create_directories (root / "Plugins" / "vst3");
    fs::create_directories (root / "Plugins" / "lv2");
    { std::ofstream (root / "Plugins" / "clap") << "not a folder"; } // (a file named like a format is no folder)
    { std::ofstream (root / "flatpak-info") << "[Application]\nname=com.lynx_share.LYNX\n"; }
    CHECK (flatpak::running (root / "flatpak-info"));
    CHECK (! flatpak::running (root)); // (a folder is not the marker file)
    // the marker must name LYNX in its [Application] group: another app's Flatpak is no LYNX Flatpak
    { std::ofstream (root / "foreign-info") << "[Application]\nname=org.example.Other\n"; }
    CHECK (! flatpak::running (root / "foreign-info"));
    { std::ofstream (root / "section-info") << "[Application]\nruntime=runtime/org.example.Platform\n"
                                               "[Instance]\nname=com.lynx_share.LYNX\n"; }
    CHECK (! flatpak::running (root / "section-info")); // (LYNX's id in another group)
    { std::ofstream (root / "spaced-info") << "# marker\r\n[Application]\r\n  name = com.lynx_share.LYNX \r\n\r\n"
                                              "[Instance]\r\nname=x\r\n"; }
    CHECK (flatpak::running (root / "spaced-info"));

    // the folders: only in a Flatpak, only those that exist
    const auto plugins = root / "Plugins";
    CHECK (flatpak::pluginFolder ("vst3", true, plugins) == plugins / "vst3");
    CHECK (flatpak::pluginFolder ("lv2", true, plugins) == plugins / "lv2");
    CHECK (flatpak::pluginFolder ("clap", true, plugins).empty());
    CHECK (flatpak::pluginFolder ("vst", true, plugins).empty());
    CHECK (flatpak::pluginFolder ("vst3", false, plugins).empty()); // native builds: unchanged
    CHECK (flatpak::pluginFolder ("lv2", false, plugins).empty());

    // the real root outside a Flatpak (this test machine): nothing, whatever exists
    if (! flatpak::running())
        for (const char* f : { "vst3", "clap", "lv2", "vst" })
            CHECK (flatpak::pluginFolder (f, flatpak::running()).empty());

    std::error_code ec;
    fs::remove_all (root, ec);
    flatpak386::setEnv ("FLATPAK_ID", saved.empty() ? nullptr : saved.c_str());
}
