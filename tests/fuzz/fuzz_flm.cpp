// libFuzzer: FL Studio Mobile projects (.flm, .songtmpl), round 190yb. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/FlmImport.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    FlmImportOptions options;
    options.common = (size & 1) != 0 ? fuzz::samplesExist() : fuzz::noFiles(); // (a drum kit stops where its samples are missing)
    try
    {
        std::string error;
        (void) importFlm (fuzz::bytes (data, size), options, &error);
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
