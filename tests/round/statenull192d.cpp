// Round 192d: do valid plug-in states still read and sound the same, bit for bit? Built as `sleepcheck` in two trees by
// tests/round/states192d.sh; the two outputs are compared. One line per state: plug-in, what was read, what it sounds like.
#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/FlpExport.h"

#include <cmath>
#include <cstdio>
#include <cstring>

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
} // namespace

int main()
{
    using namespace lynx;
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
