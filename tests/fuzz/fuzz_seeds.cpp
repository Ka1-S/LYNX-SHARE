// Seed corpora for the fuzz harnesses (round 190yb; not a fuzzer, scripts/fuzz-readers.sh runs it):
//   fuzz_seeds flpstate <out dir> [.flp / .fst files...]   every plug-in state in the files, as fuzz_flpstate's input, and
//                                                          the state LYNX itself writes for each native effect and instrument
//   fuzz_seeds damaged <out dir>                          those same states of LYNX, each with one word out of every range
//                                                          (or all of them): scripts/state-damage.sh reads them all
//   fuzz_seeds sf2 <out dir>                              small generated SoundFonts (layers, loops, exclusive classes)
#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/FlpExport.h"
#include "core/Instruments.h"
#include "core/NativeEngines.h"
#include "core/SoundFont.h"
#include "flp/Flp.h"

#include <algorithm>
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

struct Named
{
    std::uint8_t type;
    std::string name;
    std::vector<std::uint8_t> state;
};
// What LYNX's own writers make of its own defaults: no FL Studio file is read (no path of the access exists)
std::vector<Named> ownStates()
{
    using namespace lynx;
    std::vector<Named> out;
    for (const auto kind : flpexport::freshNativeKinds())
        for (const float at : { -1.0f, 0.0f, 0.37f, 1.0f }) // (-1: the defaults)
        {
            auto slot = makeEffectSlot (kind);
            if (at >= 0.0f)
                for (int i = 0; i < (int) effectInfo (kind).params.size() && i < (int) slot.params.size(); ++i)
                    slot.params[(std::size_t) i] = at;
            if (auto w = flpexport::freshNativeState (slot))
                out.push_back ({ 1, w->first, w->second });
        }
    natives::FlAccess none;
    none.fileExists = [] (const std::string&) { return false; };
    none.readFile = [] (const std::string&) { return std::vector<std::uint8_t> {}; };
    for (const auto& e : natives::instrumentEngines())
        if (const auto c = natives::makeChannel (e.kind, none); c && ! c->pluginState.empty())
            if (const auto name = flpexport::flGeneratorName (*c); ! name.empty())
                out.push_back ({ 2, name, c->pluginState.vec() });
    // Image-Line's "SSLF" records of floats: Pitcher (33 values, the note mask, the port) and Effector (64 reserved, 12 values)
    const auto record = [] (std::size_t size, const char* tag) {
        std::vector<std::uint8_t> d (size, 0);
        std::copy_n ("SSLF", 4, d.begin());
        std::copy_n (tag, 4, d.begin() + 8);
        return d;
    };
    out.push_back ({ 1, "Pitcher", record (12 + 33 * 4 + 12 + 4, "1RTP") });
    out.push_back ({ 1, "Effector", record (12 + 76 * 4, "10XF") });
    // effects LYNX reads and has no writer for: for each version word the smallest state of zeros the reader takes (three
    // sizes at most)
    std::set<std::string> written;
    for (const auto& s : out)
        written.insert (s.name);
    for (const char* name : { "Control Surface", "Distructor", "EQUO", "Edison", "Frequency Splitter", "Fruity Convolver", "Fruity Delay Bank",
                              "Fruity Envelope Controller", "Fruity Formula Controller", "Fruity Keyboard Controller", "Fruity Love Philter", "Fruity Mute 2",
                              "Fruity Parametric EQ 2", "Fruity Peak Controller", "Fruity Scratcher", "Fruity Vocoder", "Fruity X-Y Controller",
                              "Fruity X-Y-Z Controller", "Gross Beat", "Hardcore", "Maximus", "Multiband Delay", "Newtone", "Soundgoodizer",
                              "Transmitter", "Transporter", "Vocodex", "Wave Candy", "Wave Traveller" })
    {
        std::set<std::size_t> sizes;
        const auto takes = [&] (const std::vector<std::uint8_t>& d) {
            try
            {
                return effectFromFl (name, d, 120.0).has_value();
            }
            catch (const std::exception&)
            {
                return false;
            }
        };
        for (int version = 0; version <= 12 && sizes.size() < 3 && ! written.count (name); ++version)
            for (std::size_t n = 8; n <= 800; ++n)
            {
                std::vector<std::uint8_t> d (n, 0);
                d[0] = (std::uint8_t) version;
                if (! takes (d))
                    continue;
                if (d.size() % 4 != 0) // (whole words, where the reader takes those too)
                    if (auto whole = d; whole.resize ((n + 3) / 4 * 4), takes (whole))
                        d = whole;
                if (sizes.insert (d.size()).second)
                    out.push_back ({ 1, name, d });
                break;
            }
        if (sizes.empty() && ! written.count (name))
            std::fprintf (stderr, "fuzz_seeds: no state of zeros for %s\n", name);
    }
    // generators with a reader of their own that are no instrument engine: nobody made a state of them, so the fuzzer and not this
    // list found Fruity Dance's overflow (round 192d). States of zeros in three sizes, for two versions
    for (const char* name : { "Dashboard", "DirectWave", "FPC", "Fruity Dance", "Fruity DrumSynth Live", "Fruity Envelope Controller", "Fruity Granulizer",
                              "Fruity Keyboard Controller", "Fruity Slicer", "Fruity Slicer 2", "Fruity Soundfont Player", "Fruity Video Player",
                              "Fruity Voltage Controller", "Layer", "MIDI Out", "Patcher", "Slicex", "SoundFont Player" })
        for (const std::uint8_t version : { 1, 2 })
            for (const std::size_t n : { 40, 200, 800 })
            {
                std::vector<std::uint8_t> d (n, 0);
                d[0] = version;
                out.push_back ({ 2, name, d });
            }
    return out;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: fuzz_seeds flpstate|damaged|sf2 <out dir> [files...]\n");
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
        for (const auto& s : ownStates())
            if (s.state.size() <= 4096)
                emit (s.type, s.name, s.state);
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
    else if (mode == "damaged")
    {
        // the ends of an int, and floats an int can't hold (as an int: huge values too; as a double's upper half: infinite)
        const std::uint32_t words[] { 0x80000000u, 0x7fffffffu, 0xffffffffu, 0x7f800000u, 0x7fc00000u, 0x7149f2cau, 0xf149f2cau, 0x7ff00000u };
        std::set<std::string> names;
        for (const auto& s : ownStates())
        {
            // (a state's settings come first; a big one goes on with samples and tables)
            const auto n = std::min<std::size_t> (s.state.size(), 1600);
            names.insert (s.name);
            for (const auto w : words)
            {
                const auto put = [&] (std::vector<std::uint8_t>& d, std::size_t at) {
                    for (std::size_t b = 0; b < 4; ++b)
                        d[at + b] = (std::uint8_t) (w >> (8 * b));
                };
                const auto write = [&] (const std::vector<std::uint8_t>& d) {
                    std::vector<std::uint8_t> f { s.type };
                    f.insert (f.end(), s.name.begin(), s.name.end());
                    f.push_back (0);
                    f.insert (f.end(), d.begin(), d.end());
                    writeFile (out + "/d" + std::to_string (written++), f);
                };
                // (odd-sized states have single bytes between their words, so every place counts there)
                for (std::size_t at = 0; at + 4 <= n; at += s.state.size() % 4 == 0 ? 4 : 1)
                {
                    auto d = s.state;
                    put (d, at);
                    write (d);
                }
                auto all = s.state; // (the version word stays)
                for (std::size_t at = 4; at + 4 <= n; at += 4)
                    put (all, at);
                write (all);
            }
        }
        for (const auto& name : names)
            std::printf ("  %s\n", name.c_str());
        std::printf ("%d plug-ins\n", (int) names.size());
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
