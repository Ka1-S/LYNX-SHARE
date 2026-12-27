// restcheck: what a built-in effect leaves behind after its sound has ended, per sample rate (round 192f, discussion #577).
// A filter of a few Hz in single precision can have a pole rounded onto 1 at a high rate: it keeps an offset for good, or
// runs away (Sawer's 4 Hz guard at 176.4 and 384 kHz). Every kind plays noise with an offset for a second, then silence;
// settings: the defaults, every parameter at 0 (cut-offs at their lowest) and each one alone at 0.
// --instruments: four held notes for a second, then nothing; the defaults and each control of the editor alone at its lowest.
// Every setting is played at every rate (genfuzz picks its rates by chance: it can miss a fault of one rate).
// --control: a made-up fault at each rate, which it has to find.
// Usage: restcheck [--instruments | --control] [--rates 48000,176400,..] [--only <kind number, or the instrument's name>] [--shard i/n] [--silence <s>]
// Prints a line for each setting whose rest is over -60 dBFS at one rate and 10 times that at the first rate given.
#include "CtlAudit.h"
#include "core/Effects.h"
#include "core/InnerRate.h"
#include "core/NativeEngines.h"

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
    double peak = 0.0, mean = 0.0, loudest = 0.0; // loudest: while it sounds
    bool finite = true;
};

// one second of sound, then silence: `block (l, r, b, sounds)` plays 512 samples; what is left in the last half second
template <typename Block>
Rest listen (double rate, double silence, const Block& block)
{
    std::vector<float> l (512), r (512);
    const int on = (int) (rate / 512.0), all = (int) (rate * (1.0 + silence) / 512.0), last = all - (int) (rate * 0.5 / 512.0);
    Rest out;
    double sum = 0.0;
    long n = 0;
    for (int b = 0; b < all; ++b)
    {
        block (l.data(), r.data(), b, b < on);
        for (int i = 0; i < 512; ++i)
        {
            const double x = l[(std::size_t) i], y = r[(std::size_t) i];
            if (! std::isfinite (x) || ! std::isfinite (y))
            {
                out.finite = false;
                return out;
            }
            if (b < on)
                out.loudest = std::max ({ out.loudest, std::abs (x), std::abs (y) });
            if (b >= last)
                out.peak = std::max ({ out.peak, std::abs (x), std::abs (y) }), sum += x, ++n;
        }
    }
    out.mean = n > 0 ? sum / (double) n : 0.0;
    return out;
}

Rest play (const EffectSlot& slot, double rate, double silence)
{
    const auto fx = innerrate::make (slot, rate);
    if (fx == nullptr)
        return {};
    unsigned seed = 7;
    return listen (rate, silence, [&] (float* l, float* r, int, bool sounds) {
        for (int i = 0; i < 512; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            l[i] = sounds ? 0.1f + 0.4f * (float) ((int) seed / 2147483648.0) : 0.0f;
            r[i] = 0.8f * l[i];
        }
        fx->process (l, r, 512, slot.params, 120.0);
    });
}

Rest play (const ChannelDef& channel, double rate, double silence)
{
    auto pattern = ctlaudit::patternFor (channel.instrument);
    pattern.rate = rate;
    ctlaudit::Player player (channel, pattern, [] (const std::string&) { return std::shared_ptr<const SampleData>(); });
    auto* in = player.inst();
    if (in == nullptr)
        return {};
    bool held = false;
    return listen (rate, silence, [&] (float* l, float* r, int, bool sounds) {
        if (sounds != held)
            for (std::size_t k = 0; k < std::min<std::size_t> (4, pattern.keys.size()); ++k)
                sounds ? in->noteOn (pattern.keys[k], 0.8f) : in->noteOff (pattern.keys[k]);
        held = sounds;
        std::fill (l, l + 512, 0.0f), std::fill (r, r + 512, 0.0f);
        in->render (l, r, 512, 1.0f, 1.0f);
    });
}

// The control (--control): the case the check is for, four notes' end leaving an offset at one rate only. It has to be found.
struct Control { double badRate; };
Rest play (const Control& c, double rate, double silence)
{
    const float left = rate == c.badRate ? 0.002f : 0.0f;
    return listen (rate, silence, [&] (float* l, float* r, int, bool sounds) { std::fill (l, l + 512, sounds ? 0.5f : left), std::fill (r, r + 512, sounds ? 0.5f : left); });
}

int unheard = 0; // settings that made no sound at any rate: nothing was checked there

// one setting at every rate; true: something is left at one of them that isn't at the first
template <typename Def>
bool leaves (const std::string& what, const Def& def, const std::vector<double>& rates, double silence)
{
    std::vector<Rest> rest;
    for (const double rate : rates)
        rest.push_back (play (def, rate, silence));
    if (std::all_of (rest.begin(), rest.end(), [] (const Rest& x) { return x.finite && x.loudest < 1.0e-4; }))
    {
        ++unheard;
        if (what.size() > 10 && what.compare (what.size() - 10, 10, ", defaults") == 0)
            std::printf ("UNHEARD %s\n", what.c_str());
    }
    bool odd = false;
    for (const auto& x : rest)
        odd = odd || x.finite != rest[0].finite || (x.peak > 0.001 && x.peak > 10.0 * rest[0].peak);
    if (! odd)
        return false;
    std::printf ("REST %s:", what.c_str());
    for (std::size_t i = 0; i < rates.size(); ++i)
        if (rest[i].finite)
            std::printf ("  %.0f: peak %.2g offset %+.2g", rates[i], rest[i].peak, rest[i].mean);
        else
            std::printf ("  %.0f: not finite", rates[i]);
    std::printf ("\n");
    std::fflush (stdout);
    return true;
}
} // namespace

int main (int argc, char** argv)
{
    std::vector<double> rates { 48000.0, 96000.0, 176400.0, 192000.0, 352800.0, 384000.0 };
    bool instruments = false, control = false;
    std::string name;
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
        else if (a == "--instruments") instruments = true;
        else if (a == "--control") control = true;
        else if (a == "--only") only = std::atoi (v), name = v, ++i;
        else if (a == "--silence") silence = std::atof (v), ++i;
        else if (a == "--shard" && std::sscanf (v, "%d/%d", &shard, &shards) == 2) ++i;
        else return 2;
    }
    if (rates.empty())
        return 2;
    if (control)
    {
        bool seen = true;
        for (std::size_t i = 1; i < rates.size(); ++i)
            seen = leaves ("the control", Control { rates[i] }, rates, silence) && seen;
        const auto clean = ! leaves ("the control without a fault", Control { 0.0 }, rates, silence);
        std::printf ("control %s\n", seen && clean ? "found at every rate, and only there" : "NOT found: the check is blind");
        return seen && clean ? 0 : 3;
    }
    int number = 0;
    if (instruments)
        for (const auto& e : natives::instrumentEngines())
        {
            if ((! name.empty() && name != e.name) || (number++ % shards != shard - 1 && name.empty()))
                continue;
            const auto channel = natives::makeChannel (e.kind, natives::FlAccess {});
            if (! channel)
            {
                std::printf ("not played, needs FL's files: %s\n", std::string (e.name).c_str());
                continue;
            }
            ++kinds, ++settings;
            found += leaves (std::string (e.name) + ", defaults", *channel, rates, silence);
            for (const auto& c : ctlaudit::editorControls (*channel))
                if (auto d = *channel; c.set (d, c.low))
                    ++settings, found += leaves (std::string (e.name) + ", " + c.name + " lowest", d, rates, silence);
        }
    for (int k = 0; k <= (int) lastEffectKind && ! instruments; ++k)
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
            found += leaves (std::string (info.name) + ", " + (c == -2 ? "defaults" : c == -1 ? "all at 0" : (info.params[(std::size_t) c].name + std::string (" at 0")).c_str()), slot, rates, silence);
        }
    }
    std::printf ("restcheck: %d kinds, %d settings (%d without a sound), %d findings\n", kinds, settings, unheard, found);
    return found > 0 ? 1 : 0;
}
