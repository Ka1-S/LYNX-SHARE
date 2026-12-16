// Round 190zo (sub-round A, audit 190zl finding 2): PACE's licence wrapper is told from a module's export directory
// (core/PeArch.h exportRange); engine/PluginSandbox.cpp reads only that range and looks for "pace_wrapping_fi".

namespace hosting190zoA
{
// a minimal PE32+ file: DOS header, PE header, an optional header with the export data directory, one section (.edata)
// whose raw data holds `names` at file offset 0x400 (the export directory's RVA 0x2000 lies in the section at 0x2000)
inline std::vector<std::uint8_t> pe64WithExports (const std::string& names, std::uint16_t optionalSize = 240)
{
    std::vector<std::uint8_t> f (0x400 + names.size() + 16, 0);
    const auto put16 = [&f] (std::size_t at, std::uint32_t v) { f[at] = (std::uint8_t) v; f[at + 1] = (std::uint8_t) (v >> 8); };
    const auto put32 = [&f] (std::size_t at, std::uint32_t v) { for (int i = 0; i < 4; ++i) f[at + (std::size_t) i] = (std::uint8_t) (v >> (8 * i)); };
    f[0] = 'M';
    f[1] = 'Z';
    const std::uint32_t pe = 0x80;
    put32 (0x3c, pe);
    std::memcpy (f.data() + pe, "PE\0\0", 4);
    const auto coff = pe + 4, optional = coff + 20;
    put16 (coff, 0x8664);
    put16 (coff + 2, 1);            // one section
    put16 (coff + 16, optionalSize); // SizeOfOptionalHeader
    put16 (optional, 0x20b);        // PE32+
    put32 (optional + 108, 16);     // NumberOfRvaAndSizes
    put32 (optional + 112, 0x2000); // export directory RVA
    put32 (optional + 116, (std::uint32_t) names.size());
    const auto section = optional + optionalSize;
    std::memcpy (f.data() + section, ".edata", 6);
    put32 (section + 8, 0x1000);  // VirtualSize
    put32 (section + 12, 0x2000); // VirtualAddress
    put32 (section + 16, 0x200);  // SizeOfRawData
    put32 (section + 20, 0x400);  // PointerToRawData
    std::memcpy (f.data() + 0x400, names.data(), names.size());
    return f;
}
} // namespace hosting190zoA

TEST (hosting190zoA_pe_export_range_finds_the_licence_wrapper_name)
{
    const std::string names ("GetPluginFactory\0InitDll\0pace_wrapping_fi\0", 42);
    const auto f = hosting190zoA::pe64WithExports (names);
    const auto r = lynx::pearch::exportRange (f.data(), f.size());
    CHECK (r.offset == 0x400 && r.size == names.size());
    const std::string inRange (reinterpret_cast<const char*> (f.data() + r.offset), (std::size_t) r.size);
    CHECK (inRange.find (std::string ("pace_wrapping_fi\0", 17)) != std::string::npos);
}

TEST (hosting190zoA_pe_export_range_rejects_cut_or_odd_headers)
{
    const auto f = hosting190zoA::pe64WithExports (std::string ("x\0", 2));
    CHECK (lynx::pearch::exportRange (nullptr, 0).size == 0);
    CHECK (lynx::pearch::exportRange (f.data(), 0x90).size == 0);  // cut inside the optional header
    CHECK (lynx::pearch::exportRange (f.data(), 0x180).size == 0); // the section table cut off
    auto noExports = f;
    std::memset (noExports.data() + 0x80 + 24 + 112, 0, 8); // no export directory
    CHECK (lynx::pearch::exportRange (noExports.data(), noExports.size()).size == 0);
    auto odd = f;
    odd[0x80 + 24] = 0x07; // an unknown optional-header magic
    CHECK (lynx::pearch::exportRange (odd.data(), odd.size()).size == 0);
    const auto shortOptional = hosting190zoA::pe64WithExports (std::string ("x\0", 2), 100); // too short for the directory
    CHECK (lynx::pearch::exportRange (shortOptional.data(), shortOptional.size()).size == 0);
}
