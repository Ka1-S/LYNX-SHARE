#pragma once

// Round 190xp (audit 0.1.35 H-2, Waves StudioRack for OBS): the C / C++ runtime DLLs a plugin may carry next to its own
// file ("app-local" copies of the Visual C++ runtime, MinGW's libstdc++ / libgcc / winpthread, libc++). The Windows
// guard for faults on a plugin's own threads (platform/CrashGuard.cpp) blames the first module that is not Windows'
// own; a fault inside such a copy (StudioRack's thread faulted inside MSVCP140's codecvt) must be blamed on the plugin
// that called it, as the System32 copy is. Called from the crash handler: no allocation, no locale. No JUCE.

namespace lynx::runtimenames
{
// `fileName`: the file's name without its folder (any case)
template <typename Char>
bool isRuntimeLibrary (const Char* fileName) noexcept
{
    if (fileName == nullptr)
        return false;
    static const char* const prefixes[] = { "msvcp1", "msvcp2", "vcruntime", "ucrtbase", "concrt", "vccorlib", "api-ms-win-crt-",
                                            "libstdc++", "libgcc_s", "libwinpthread", "libc++", "libunwind" };
    for (const auto* prefix : prefixes)
    {
        int i = 0;
        for (; prefix[i] != 0; ++i)
        {
            auto c = fileName[i];
            if (c >= 'A' && c <= 'Z')
                c = (Char) (c - 'A' + 'a');
            if (c != (Char) prefix[i])
                break;
        }
        if (prefix[i] == 0)
            return true;
    }
    return false;
}
} // namespace lynx::runtimenames
