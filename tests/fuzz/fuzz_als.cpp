// libFuzzer: Ableton Live sets and presets (.als, .adv, .adg: gzip + XML), round 190yb. See FuzzCommon.h.
// A gzip input goes through the whole reader; plain XML (a decompressed set: what the fuzzer can reach the importer
// with) is parsed and imported directly.
#include "FuzzCommon.h"

#include "core/AlsImport.h"
#include "core/Gzip.h"
#include "core/XmlLite.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    const auto file = fuzz::bytes (data, size);
    AlsImportOptions options;
    options.common = fuzz::noFiles();
    try
    {
        if (gzip::isGzip (data, size))
        {
            std::string error;
            (void) alsForeignPlugins (file);
            (void) importAls (file, options, &error);
            (void) importLiveDevicePreset (file, options, &error);
            (void) importLiveInstrumentPreset (file, options, &error);
        }
        else
        {
            xml::Document document;
            if (document.parse (std::string (file.begin(), file.end())))
            {
                std::string error;
                options.common = fuzz::samplesExist(); // (Simpler and Sampler stop where their sample is missing)
                options.sessionOnPlaylist = (size & 1) != 0;
                (void) importAlsXml (document, options, &error);
            }
        }
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
