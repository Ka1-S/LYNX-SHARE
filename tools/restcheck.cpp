// restcheck: what a built-in effect leaves behind after its sound has ended, per sample rate (round 192f, discussion #577).
// A filter of a few Hz in single precision can have a pole rounded onto 1 at a high rate: it keeps an offset for good, or
// runs away (Sawer's 4 Hz guard at 176.4 and 384 kHz). Every kind plays noise with an offset for a second, then silence;
// settings: the defaults, every parameter at 0 (cut-offs at their lowest) and each one alone at 0.
// Usage: restcheck [--rates 48000,176400,..] [--only <kind number>] [--shard i/n] [--silence <s>]
// Prints a line for each setting whose rest is over -60 dBFS at one rate and 10 times that at the first rate given.
// (The instruments' twin is genfuzz: its STUCK line.)
#include "core/Effects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace lynx;

namespace
{
struct Rest
{
    double peak = 0.0, mean = 0.0;
    bool finite = true;
};

Rest play (const EffectSlot& slot, double rate, double silence)
{
    auto fx = makeEffect (slot);
    if (fx == nullptr)
        return {};
    fx->prepare (rate);
    std::vector<float> l (512), r (512);
    unsigned seed = 7;
    const int on = (int) (rate / 512.0), all = (int) (rate * (1.0 + silence) / 512.0), last = all - (int) (rate * 0.5 / 512.0);
    Rest out;
    double sum = 0.0;
    long n = 0;
    for (int b = 0; b < all; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            l[(std::size_t) i] = b < on ? 0.1f + 0.4f * (float) ((int) seed / 2147483648.0) : 0.0f;
            r[(std::size_t) i] = 0.8f * l[(std::size_t) i];
        }
        fx->process (l.data(), r.data(), 512, slot.params, 120.0);
        for (int i = 0; i < 512; ++i)
        {
            const double x = l[(std::size_t) i], y = r[(std::size_t) i];
            if (! std::isfinite (x) || ! std::isfinite (y))
            {
                out.finite = false;
                return out;
            }
            if (b >= last)
                out.peak = std::max ({ out.peak, std::abs (x), std::abs (y) }), sum += x, ++n;
        }
    }
    out.mean = n > 0 ? sum / (double) n : 0.0;
    return out;
}
} // namespace

int main (int argc, char** argv)
{
    std::vector<double> rates { 48000.0, 96000.0, 176400.0, 192000.0, 352800.0, 384000.0 };
    int only = -1, shard = 1, shards = 1, kinds = 0, settings = 0, found = 0;
    double silence = 5.0;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        const char* v = i + 1 < argc ? argv[i + 1] : "";
        if (a == "--rates")
        {
            rates.clear();
            for (const char* p = v; *p != 0;)
            {
                char* end = nullptr;
                const double rate = std::strtod (p, &end);
                if (end == p || rate < 8000.0)
                    return 2;
                rates.push_back (rate);
                p = *end == ',' ? end + 1 : end;
            }
            ++i;
        }
        else if (a == "--only") only = std::atoi (v), ++i;
        else if (a == "--silence") silence = std::atof (v), ++i;
        else if (a == "--shard" && std::sscanf (v, "%d/%d", &shard, &shards) == 2) ++i;
        else return 2;
    }
    if (rates.empty())
        return 2;
    for (int k = 0; k <= (int) lastEffectKind; ++k)
    {
        const auto kind = (EffectKind) k;
        const auto& info = effectInfo (kind);
        if (info.name == nullptr || *info.name == 0 || (only >= 0 && k != only) || k % shards != shard - 1)
            continue;
        ++kinds;
        const auto base = makeEffectSlot (kind);
        const int params = (int) std::min (info.params.size(), base.params.size());
        for (int c = -2; c < params; ++c) // −2 the defaults, −1 every parameter at 0, else that one at 0
        {
            auto slot = base;
            for (int p = 0; p < params; ++p)
                if (c == -1 || c == p)
                    slot.params[(std::size_t) p] = 0.0f;
            ++settings;
            std::vector<Rest> rest;
            for (const double rate : rates)
                rest.push_back (play (slot, rate, silence));
            bool odd = false;
            for (const auto& x : rest)
                odd = odd || x.finite != rest[0].finite || (x.peak > 0.001 && x.peak > 10.0 * rest[0].peak);
            if (! odd)
                continue;
            ++found;
            std::printf ("REST %s, %s:", info.name, c == -2 ? "defaults" : c == -1 ? "all at 0" : (info.params[(std::size_t) c].name + std::string (" at 0")).c_str());
            for (std::size_t i = 0; i < rates.size(); ++i)
                if (rest[i].finite)
                    std::printf ("  %.0f: peak %.2g offset %+.2g", rates[i], rest[i].peak, rest[i].mean);
                else
                    std::printf ("  %.0f: not finite", rates[i]);
            std::printf ("\n");
            std::fflush (stdout);
        }
    }
    std::printf ("restcheck: %d kinds, %d settings, %d findings\n", kinds, settings, found);
    return found > 0 ? 1 : 0;
}
