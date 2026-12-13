// libFuzzer: DAWproject archives (.dawproject: zip + XML), round 190yb. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/DawProject.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    const auto file = fuzz::bytes (data, size);
    DawProjectImportOptions options;
    options.common = fuzz::noFiles();
    try
    {
        std::string error;
        (void) dawProjectForeignPlugins (file);
        (void) importDawProject (file, options, &error);
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
