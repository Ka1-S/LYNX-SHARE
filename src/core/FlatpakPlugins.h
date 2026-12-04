#pragma once

// PR #386 (TheAifam5), round 190uo: inside the Flatpak (resources/linux/com.lynx_share.LYNX.flatpak.yml), plugins come
// from the org.freedesktop.LinuxAudio.Plugins extensions, merged at /app/extensions/Plugins/{vst3,clap,lv2,vst}
// (the manifest's add-extensions entry). platform::standardPluginFolders() adds the ones that exist, only in a Flatpak;
// native builds keep their folders as they were. Header-only so lynx_tests checks it with a fake marker file and folders.

#include <filesystem>
#include <string>
#include <system_error>

namespace lynx::flatpak
{
// Flatpak puts the regular file /.flatpak-info in every sandbox (its own documented marker); it alone decides. An
// inherited FLATPAK_ID does not: a native build started from a Flatpak keeps its plugin folders and its updater.
inline bool running (const std::filesystem::path& info = "/.flatpak-info")
{
    std::error_code ec;
    return std::filesystem::is_regular_file (info, ec);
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
