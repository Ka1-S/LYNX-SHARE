// libFuzzer: the other project readers, round 190yb: LMMS (.mmp / .mmpz), tracker modules (.mod / .xm / .s3m / .it),
// BandLab (.blx), GarageBand's song data. The first byte picks the reader. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/BandFormat.h"
#include "core/BandImport.h"
#include "core/BlxImport.h"
#include "core/LmmsImport.h"
#include "core/ModuleImport.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    if (size < 1)
        return 0;
    const auto kind = data[0] % 4;
    const auto file = fuzz::bytes (data + 1, size - 1);
    try
    {
        std::string error;
        switch (kind)
        {
            case 0:
            {
                LmmsImportOptions options;
                options.common = fuzz::noFiles();
                (void) importLmms (file, options, &error);
                break;
            }
            case 1:
            {
                ModuleImportOptions options;
                options.saveSample = [] (const std::vector<std::uint8_t>&, const std::string&) { return std::string(); };
                options.maxSeconds = 600.0;
                (void) importModule (file, options, &error);
                break;
            }
            case 2:
            {
                BlxImportOptions options;
                options.common = fuzz::noFiles();
                options.folder = "/nonexistent-fuzz";
                (void) importBlxBytes (file, options, &error);
                break;
            }
            default:
            {
                auto song = band::isSongData (file.data(), file.size()) ? std::optional<std::vector<std::uint8_t>> (file)
                                                                         : band::songFromProjectData (file, &error);
                if (song)
                    if (const auto project = band::parseSong (*song, &error))
                    {
                        BandImportOptions options;
                        options.common = fuzz::noFiles();
                        (void) importBand (*project, options);
                    }
                (void) band::readPlist (file);
                (void) band::readExs (file);
                break;
            }
        }
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
