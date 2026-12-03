#pragma once

// PR #386 (TheAifam5), round 190uo: inside the Flatpak (resources/linux/com.lynx_share.LYNX.flatpak.yml), plugins come
// from the org.freedesktop.LinuxAudio.Plugins extensions, merged at /app/extensions/Plugins/{vst3,clap,lv2,vst}
// (the manifest's add-extensions entry). platform::standardPluginFolders() adds the ones that exist, only in a Flatpak;
// native builds keep their folders as they were. Header-only so lynx_tests checks it with a fake FLATPAK_ID and folders.

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace lynx::flatpak
{
// Flatpak puts /.flatpak-info in every sandbox (its own documented marker) and `flatpak run` sets FLATPAK_ID.
// Either one counts: outside a Flatpak neither exists (a FLATPAK_ID leaked into a host process only makes LYNX look
// for /app/extensions/Plugins, which a host does not have).
inline bool running (const std::filesystem::path& info = "/.flatpak-info")
{
    std::error_code ec;
    if (std::filesystem::is_regular_file (info, ec))
        return true;
    const auto* id = std::getenv ("FLATPAK_ID");
    return id != nullptr && *id != 0;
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
