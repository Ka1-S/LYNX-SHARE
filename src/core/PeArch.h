#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// The CPU a Windows module (DLL / EXE, a PE file) was built for, from its first bytes (round 176a: 32-bit plugins run
// in LYNX-bridge32.exe). Pure, so the core tests cover it.
namespace lynx::pearch
{
enum class Arch
{
    unknown, // not a PE file, or cut short
    x86,     // IMAGE_FILE_MACHINE_I386: a 32-bit plugin
    x64,     // IMAGE_FILE_MACHINE_AMD64
    arm64,   // IMAGE_FILE_MACHINE_ARM64 (and ARM64EC / ARM64X modules, which also run in an x64 process)
    other
};

// How many leading bytes `fromHeader` may need: the DOS header names where the PE header is (e_lfanew, usually
// 0x80-0x200); 4096 covers every linker in use.
constexpr std::size_t headerBytes = 4096;

inline Arch fromHeader (const std::uint8_t* data, std::size_t size) noexcept
{
    if (data == nullptr || size < 0x40 || data[0] != 'M' || data[1] != 'Z')
        return Arch::unknown;
    std::uint32_t peOffset = 0;
    std::memcpy (&peOffset, data + 0x3c, 4); // (little-endian on every platform LYNX builds for)
    if (peOffset > size || size - peOffset < 6 || std::memcmp (data + peOffset, "PE\0\0", 4) != 0)
        return Arch::unknown;
    const auto machine = (std::uint16_t) (data[peOffset + 4] | (data[peOffset + 5] << 8));
    switch (machine)
    {
        case 0x014c: return Arch::x86;
        case 0x8664: return Arch::x64;
        case 0xaa64: case 0xa641: return Arch::arm64;
        default: return Arch::other;
    }
}

// Round 190zo (audit 190zl finding 2): where a module's export directory lies in the file (its offset and size; {0, 0}
// when there is none or the header is cut short), from the first `headerBytes` bytes: the export data directory and
// the section holding it. The export directory carries the exported names, e.g. PACE's licence wrapper's
// "pace_wrapping_fi" (sonible, Eiosis, Soundtoys, SSL, Auto-Tune...), so a caller reads only those few hundred bytes.
struct FileRange
{
    std::uint64_t offset = 0, size = 0;
};

inline FileRange exportRange (const std::uint8_t* data, std::size_t size) noexcept
{
    const auto arch = fromHeader (data, size);
    if (arch == Arch::unknown)
        return {};
    const auto u16 = [data] (std::size_t at) { return (std::uint32_t) (data[at] | (data[at + 1] << 8)); };
    const auto u32 = [data] (std::size_t at) {
        return (std::uint32_t) data[at] | ((std::uint32_t) data[at + 1] << 8) | ((std::uint32_t) data[at + 2] << 16) | ((std::uint32_t) data[at + 3] << 24);
    };
    std::uint32_t peOffset = 0;
    std::memcpy (&peOffset, data + 0x3c, 4);
    const std::size_t coff = (std::size_t) peOffset + 4, optional = coff + 20;
    if (optional + 2 > size)
        return {};
    const auto sections = u16 (coff + 2), optionalSize = u16 (coff + 16), magic = u16 (optional);
    const std::size_t directories = magic == 0x20b ? optional + 112 : magic == 0x10b ? optional + 96 : 0;
    const std::size_t count = magic == 0x20b ? optional + 108 : optional + 92; // NumberOfRvaAndSizes
    if (directories == 0 || directories + 8 > optional + optionalSize || directories + 8 > size || u32 (count) < 1)
        return {};
    const auto rva = u32 (directories), length = u32 (directories + 4);
    if (rva == 0 || length == 0)
        return {};
    for (std::size_t i = 0; i < sections; ++i)
    {
        const auto at = optional + optionalSize + 40 * i;
        if (at + 40 > size)
            return {};
        const auto virtualSize = u32 (at + 8), address = u32 (at + 12), rawSize = u32 (at + 16), rawPointer = u32 (at + 20);
        const auto extent = virtualSize > rawSize ? virtualSize : rawSize;
        if (rva >= address && rva - address < extent)
            return { (std::uint64_t) rawPointer + (rva - address), length };
    }
    return {};
}

// The module a VST3 bundle runs on this architecture (Contents/<folder>/<bundle name>), Steinberg's folder names.
inline const char* vst3Folder (Arch arch) noexcept
{
    switch (arch)
    {
        case Arch::x86: return "x86-win";
        case Arch::x64: return "x86_64-win";
        case Arch::arm64: return "arm64-win";
        default: return "";
    }
}
} // namespace lynx::pearch
