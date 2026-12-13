// Seed corpora for the fuzz harnesses (round 190yb; not a fuzzer, scripts/fuzz-readers.sh runs it):
//   fuzz_seeds flpstate <out dir> <.flp / .fst files...>   every plug-in state in the files, as fuzz_flpstate's input
//   fuzz_seeds sf2 <out dir>                              small generated SoundFonts (layers, loops, exclusive classes)
#include "core/SoundFont.h"
#include "flp/Flp.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace
{
std::vector<std::uint8_t> readFile (const char* path)
{
    std::ifstream in (path, std::ios::binary);
    return std::vector<std::uint8_t> ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
}

void writeFile (const std::string& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream (path, std::ios::binary).write ((const char*) bytes.data(), (std::streamsize) bytes.size());
}

std::uint64_t hash (const std::vector<std::uint8_t>& b)
{
    std::uint64_t h = 1469598103934665603ull;
    for (auto c : b)
        h = (h ^ c) * 1099511628211ull;
    return h;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: fuzz_seeds flpstate|sf2 <out dir> [files...]\n");
        return 2;
    }
    const std::string mode = argv[1], out = argv[2];
    int written = 0;
    if (mode == "flpstate")
    {
        std::set<std::uint64_t> seen;
        const auto emit = [&] (std::uint8_t type, const std::string& name, const std::vector<std::uint8_t>& state) {
            if (name.empty() || name.size() > 60 || state.size() > (1u << 20))
                return;
            std::vector<std::uint8_t> seed { type };
            seed.insert (seed.end(), name.begin(), name.end());
            seed.push_back (0);
            seed.insert (seed.end(), state.begin(), state.end());
            if (seen.insert (hash (seed)).second)
                writeFile (out + "/s" + std::to_string (written++), seed);
        };
        for (int i = 3; i < argc; ++i)
        {
            const auto bytes = readFile (argv[i]);
            for (const bool preset : { false, true })
                try
                {
                    const auto project = flp::parseProject (bytes, preset);
                    for (const auto& c : project.channels)
                        if (! c.pluginState.empty())
                            emit ((std::uint8_t) c.type, c.pluginName, c.pluginState);
                    for (const auto& insert : project.mixer)
                        for (const auto& slot : insert.slots)
                            if (! slot.state.empty())
                                emit (1, slot.plugin, slot.state);
                    break;
                }
                catch (const std::exception&)
                {
                }
        }
    }
    else if (mode == "sf2")
    {
        using lynx::sf::TestPreset;
        const std::vector<std::vector<TestPreset>> sets {
            { { "Piano", 0, 0 } },
            { { "Lead", 0, 80, 0, false }, { "Kit", 128, 0, 1, false } },
            { { "A", 0, 1 }, { "B", 0, 2, 3 }, { "C", 8, 1 } },
        };
        int layers = 1;
        for (const auto& s : sets)
            for (const int rate : { 22050, 8000 })
                writeFile (out + "/font" + std::to_string (written++) + ".sf2", lynx::sf::makeTestFont (s, layers++ % 4 + 1, rate));
        // with modulators (SoundFont 2.01 pmod / imod): routings, a replaced default, preset amounts that add
        TestPreset modded { "Mods", 0, 3 };
        modded.instMods = { { 0x00CA, 8, 0, 0, -2000.0f }, { 0x0081, 6, 0, 0, 100.0f }, { 0x0502, 48, 0x0081, 2, 480.0f }, { 0x020E, 52, 0x0010, 0, 0.0f },
                            { 0x0D02, 21, 0, 0, 1200.0f }, { 0x0003, 36, 0, 0, -600.0f } };
        modded.presetMods = { { 0x00CA, 8, 0, 0, -400.0f }, { 0x000D, 17, 0, 0, 300.0f } };
        writeFile (out + "/font" + std::to_string (written++) + ".sf2", lynx::sf::makeTestFont ({ modded, { "Plain", 0, 4 } }, 2, 22050));
    }
    std::printf ("%d seeds\n", written);
    return 0;
}
