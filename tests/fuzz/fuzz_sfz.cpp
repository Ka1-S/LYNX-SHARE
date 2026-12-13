// libFuzzer: SFZ instruments (text, #include, #define), round 190yb. An #include reads the input again (the worst
// case: a file that includes itself). No sample is read (the folder does not exist). See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/Sfz.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    const std::string text (reinterpret_cast<const char*> (data), size);
    try
    {
        (void) sfz::parse (text, [&text] (const std::string&) { return std::optional<std::string> (text); });
        std::string error;
        (void) sfz::loadText (text, "/nonexistent-fuzz", "fuzz", &error);
        (void) sfz::noteNumber (text.substr (0, 16));
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
