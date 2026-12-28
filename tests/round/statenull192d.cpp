// Round 192d: do valid plug-in states still read and sound the same, bit for bit? Built as `sleepcheck` in two trees by
// tests/round/states192d.sh; the two outputs are compared. One line per state: plug-in, what was read, what it sounds like.
#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "flp/Flp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

namespace
{
std::uint64_t mix (std::uint64_t h, const void* p, std::size_t n)
{
    for (std::size_t i = 0; i < n; ++i)
        h = (h ^ ((const unsigned char*) p)[i]) * 1099511628211ull;
    return h;
}
std::uint32_t seed = 192;
std::uint32_t next() { return (seed = seed * 1664525u + 1013904223u) >> 8; }

int lines = 0, silent = 0;
void show (const std::string& name, const std::vector<std::uint8_t>& state)
{
    using namespace lynx;
    const auto slot = effectFromFl (name, state, 120.0);
    if (! slot)
    {
        std::printf ("%s\trefused\n", name.c_str());
        ++lines;
        return;
    }
    auto read = mix (1469598103934665603ull, slot->params.data(), slot->params.size() * sizeof (slot->params[0]));
    const int kind = (int) slot->kind;
    read = mix (mix (read, &kind, sizeof kind), slot->state.data(), slot->state.size());
    auto fx = makeEffect (*slot);
    std::uint64_t sound = 1469598103934665603ull;
    double sum = 0.0;
    if (fx)
    {
        fx->prepare (48000.0);
        std::uint32_t noise = 7;
        for (int block = 0; block < 40; ++block)
        {
            float l[256], r[256];
            for (int i = 0; i < 256; ++i)
            {
                noise = noise * 1664525u + 1013904223u;
                const auto tone = 0.3f * (float) std::sin ((block * 256 + i) * 0.031);
                l[i] = block < 30 ? tone + 0.2f * ((float) (noise >> 8) / 8388608.0f - 1.0f) : 0.0f;
                r[i] = block < 30 ? tone - 0.1f * ((float) (noise >> 8) / 8388608.0f - 1.0f) : 0.0f;
            }
            fx->process (l, r, 256, slot->params, 120.0);
            for (int i = 0; i < 256; ++i)
                sum += std::abs ((double) l[i]) + std::abs ((double) r[i]);
            sound = mix (mix (sound, l, sizeof l), r, sizeof r);
        }
    }
    silent += sum == 0.0;
    std::printf ("%s\t%016llx\t%016llx\n", name.c_str(), (unsigned long long) read, (unsigned long long) sound);
    ++lines;
}
std::vector<std::uint8_t> words (std::initializer_list<int> head, int count, int lo, int hi, std::size_t size)
{
    std::vector<std::uint8_t> d;
    const auto put = [&] (int v) { for (int b = 0; b < 4; ++b) d.push_back ((std::uint8_t) ((std::uint32_t) v >> (8 * b))); };
    for (const int v : head) put (v);
    for (int i = 0; i < count; ++i) put (lo + (int) (next() % (std::uint32_t) (hi - lo + 1)));
    d.resize (size);
    return d;
}

// a file of the fuzz seeds (fuzz_seeds flpstate: the channel type, the plug-in's name, a 0, the state): as an effect, and as a
// channel of an .flp: every setting the import gives the channel
void showSeed (const std::string& path)
{
    using namespace lynx;
    std::ifstream in (path, std::ios::binary);
    const std::vector<std::uint8_t> file ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    const auto zero = file.size() < 2 ? file.end() : std::find (file.begin() + 1, file.end(), 0);
    if (zero == file.end())
        return;
    const std::string name (file.begin() + 1, zero);
    const std::vector<std::uint8_t> state (zero + 1, file.end());
    show (name, state);
    flp::Project project;
    project.version = "25.2.0.5000";
    project.versionNumber = 25'002'000u;
    flp::Channel channel;
    channel.type = flp::ChannelType::instrument;
    channel.name = channel.pluginName = name;
    channel.pluginState = state;
    project.channels.push_back (channel);
    const auto song = importFlp (project);
    auto h = 1469598103934665603ull;
    for (const auto& c : song.channels)
    {
        const int kind = (int) c.instrument;
        h = mix (h, &kind, sizeof kind);
        h = mix (h, c.modelParams.data(), c.modelParams.size() * sizeof (float));
        h = mix (h, c.pluginState.data(), c.pluginState.size());
        h = mix (h, c.controllerState.data(), c.controllerState.size());
        for (const float v : { c.volume, c.pan, c.sampler.pitch, c.sampler.attack, c.sampler.release, c.synth.osc[0].level, c.synth.osc[1].level, c.synth.osc[2].level,
                               c.synth.osc[0].detune, c.synth.osc[1].detune, c.synth.osc[2].detune })
            h = mix (h, &v, sizeof v);
        h = mix (h, c.synth.spectrum.data(), c.synth.spectrum.size() * sizeof (float));
        for (const int v : { c.synth.osc[0].semitones, c.synth.osc[1].semitones, c.synth.osc[2].semitones, c.synth.osc[0].octave, c.synth.osc[1].octave, c.synth.osc[2].octave,
                             (int) c.zones.size(), (int) c.patcher.nodes.size(), (int) c.patcher.surface.size() })
            h = mix (h, &v, sizeof v);
    }
    std::printf ("%s\tchannel\t%016llx\n", name.c_str(), (unsigned long long) h);
}
} // namespace

int main (int argc, char** argv)
{
    using namespace lynx;
    for (int i = 1; i < argc; ++i)
        showSeed (argv[i]);
    // every native effect with a writer: 24 states each, the settings anywhere in their range
    for (const auto kind : flpexport::freshNativeKinds())
        for (int pass = 0; pass < 24; ++pass)
        {
            auto slot = makeEffectSlot (kind);
            const auto n = std::min (effectInfo (kind).params.size(), slot.params.size());
            if (pass > 0)
                for (std::size_t i = 0; i < n; ++i)
                    slot.params[i] = pass == 1 ? 0.0f : pass == 2 ? 1.0f : (float) (next() & 0xffff) / 65535.0f;
            if (const auto w = flpexport::freshNativeState (slot))
                show (w->first, w->second);
        }
    // the four effects of the round: their raw words, inside their ranges, then well outside them but far from an int's ends
    for (const auto& [lo, hi] : { std::pair { 0, 1024 }, std::pair { -2000, 70000 }, std::pair { -1000000, 1000000 } })
        for (int pass = 0; pass < 400; ++pass)
        {
            show ("Fruity X-Y Controller", words ({ 1 }, 12, lo, hi, 52));
            show ("Fruity Free Filter", words ({ pass % 3 }, 4, lo, hi, 21));
            show ("Fruity Fast Dist", words ({}, 5, lo, hi, 20));
            show ("Frequency Splitter", words ({ pass % 5 }, 21, lo, hi, 96));
            if (hi > 1024 || pass >= 60)
                continue; // (heavy: a few states, inside their ranges)
            auto pitcher = words ({ 0x464c5353, 0, 0x50545231 }, 0, 0, 0, 12 + 33 * 4 + 12 + 4); // "SSLF", "1RTP", floats
            for (std::size_t k = 0; k < 33; ++k)
            {
                const float v = k == 32 ? (float) (next() % 80) / 10.0f - 1.0f : (float) (next() & 0xffff) / 65535.0f;
                std::memcpy (pitcher.data() + 12 + 4 * k, &v, 4);
            }
            show ("Pitcher", pitcher);
            auto vocodex = words ({ 8 }, 0, 0, 0, 549); // (13 maps without points, then 20 settings)
            for (std::size_t k = 0; k < 20; ++k)
            {
                const auto v = (std::int32_t) (next() % 1025u);
                std::memcpy (vocodex.data() + 420 + 4 * k, &v, 4);
            }
            vocodex[504] = 2, vocodex[512] = 20; // order, bands
            show ("Vocodex", vocodex);
        }
    std::printf ("%d states, %d of them silent\n", lines, silent);
    return lines > 4000 ? 0 : 1;
}
