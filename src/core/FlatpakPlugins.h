#pragma once

// PR #386 (TheAifam5), round 190uo: inside the Flatpak (resources/linux/com.lynx_share.LYNX.flatpak.yml), plugins come
// from the org.freedesktop.LinuxAudio.Plugins extensions, merged at /app/extensions/Plugins/{vst3,clap,lv2,vst}
// (the manifest's add-extensions entry). platform::standardPluginFolders() adds the ones that exist, only in a Flatpak;
// native builds keep their folders as they were. Header-only so lynx_tests checks it with a fake marker file and folders.

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

namespace lynx::flatpak
{
inline constexpr const char* appId = "com.lynx_share.LYNX";

// Flatpak puts the regular file /.flatpak-info (a GKeyFile) in every sandbox; it alone decides, and only when its
// [Application] group names LYNX. A native build started from another app's Flatpak sees that app's marker, and one
// started with an inherited FLATPAK_ID sees none: both keep their plugin folders and their updater.
inline bool running (const std::filesystem::path& info = "/.flatpak-info")
{
    std::error_code ec;
    if (! std::filesystem::is_regular_file (info, ec))
        return false;
    const auto trim = [] (std::string_view s)
    {
        const auto first = s.find_first_not_of (" \t\r");
        if (first == std::string_view::npos)
            return std::string_view();
        return s.substr (first, s.find_last_not_of (" \t\r") - first + 1);
    };
    std::ifstream in (info);
    std::string line, name;
    bool inApplication = false;
    while (std::getline (in, line))
    {
        const auto text = trim (line);
        if (text.empty() || text.front() == '#')
            continue;
        if (text.front() == '[')
            inApplication = text == "[Application]";
        else if (const auto eq = text.find ('='); inApplication && eq != std::string_view::npos
                                                  && trim (text.substr (0, eq)) == "name")
            name = trim (text.substr (eq + 1));
    }
    return name == appId;
}

inline constexpr const char* pluginExtensionRoot = "/app/extensions/Plugins";

// The folder of `format` ("vst3", "clap", "lv2", "vst") under the extension root when LYNX runs in a Flatpak and the
// folder exists; empty otherwise.
inline std::filesystem::path pluginFolder (const std::string& format, bool inFlatpak,
                                           const std::filesystem::path& root = pluginExtensionRoot)
{
    if (! inFlatpak)
        return {};
    std::error_code ec;
    auto folder = root / format;
    return std::filesystem::is_directory (folder, ec) ? folder : std::filesystem::path();
}
} // namespace lynx::flatpak
