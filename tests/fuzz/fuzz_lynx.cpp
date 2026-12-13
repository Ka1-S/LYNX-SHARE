// libFuzzer: LYNX's own project files (.lynx: JSON) and the device states inside DAWproject / clipboard documents,
// round 190yb. ProjectFile::load reads the file and calls the same parser; it catches std::bad_alloc only, so any other
// exception leaving the parser is a finding too. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "engine/ProjectFile.h"

#include <new>

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    if (size < 1)
        return 0;
    const auto kind = data[0] % 3;
    ++data, --size;
    try
    {
        if (kind == 0)
        {
            juce::String error, savedBy;
            (void) ProjectFile::fromJson (juce::String::fromUTF8 (reinterpret_cast<const char*> (data), (int) size), error, &savedBy);
        }
        else if (kind == 1)
        {
            const std::vector<std::uint8_t> bytes (data, data + size);
            (void) ProjectFile::channelFromStateBytes (bytes);
            (void) ProjectFile::effectFromStateBytes (bytes);
        }
        else
        {
            juce::String error;
            (void) ProjectFile::mixerTrackStateFromJson (juce::String::fromUTF8 (reinterpret_cast<const char*> (data), (int) size), error);
        }
    }
    catch (const std::bad_alloc&)
    {
    }
    return 0;
}
