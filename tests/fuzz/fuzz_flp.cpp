// libFuzzer: FL Studio projects and presets (.flp, .fst, mixer-track presets), round 190yb. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/FlEffects.h"
#include "core/FlPluginDb.h"
#include "flp/Flp.h"

#include <span>

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    const std::span<const std::uint8_t> file (data, size);
    // opening an .flp (AudioEngine: parse, the plug-in scan list, the import)
    try
    {
        const auto project = flp::parseProject (file);
        (void) flpForeignPlugins (project);
        FlpImportReport report;
        const auto song = importFlp (project, fuzz::noFiles (&report));
        (void) song;
    }
    catch (const std::exception&)
    {
    }
    if (size > (256u << 10))
        return 0;
    // a channel / effect preset (.fst) and a mixer-track preset: the same event stream, smaller files
    try
    {
        const auto preset = flp::parseProject (file, true);
        if (! preset.channels.empty())
            (void) importFlp (preset, fuzz::noFiles());
    }
    catch (const std::exception&)
    {
    }
    try
    {
        (void) effectFromFlPreset (fuzz::bytes (data, size));
        (void) synthFromFlPreset (fuzz::bytes (data, size));
        if (flp::looksLikeMixerPreset (file))
            (void) mixerTrackFromFlPreset (file, fuzz::noFiles());
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
