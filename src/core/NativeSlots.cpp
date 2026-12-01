#include "core/NativeSlots.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/ConvolverFx.h"
#include "core/DistructorFx.h"
#include "core/Effects.h"
#include "core/EquoFx.h"
#include "core/LovePhilter.h"
#include "core/MaximusFx.h"
#include "core/Vocodex.h"

namespace lynx::nativeslots
{
namespace
{
struct Bytes
{
    std::vector<std::uint8_t> b;
    template <typename T>
    void put (T v)
    {
        const auto* p = (const std::uint8_t*) &v;
        b.insert (b.end(), p, p + sizeof (v));
    }
    void i (int v) { put ((std::int32_t) v); }
    void f (double v) { put ((float) v); }
    void u8 (int v) { b.push_back ((std::uint8_t) v); }
    struct Point
    {
        double dx, y;
        float tension = 0.0f;
        int mode = 0;
    };
    // FL's envelope record: kind, version 3, points, flags / on / decay / loop / sustain
    void curve (int kind, const std::vector<Point>& points, bool on = true)
    {
        i (kind), i (3), i ((int) points.size());
        for (const auto& p : points)
            put (p.dx), put (p.y), f (p.tension), u8 (p.mode), u8 (0), u8 (0), u8 (0);
        i (0), i (on ? -1 : 0), i (-1), i (-1), i (-1);
    }
    void flat (double y, bool on = true) { curve (3, { { 0.0, y }, { 1.0, y } }, on); }
};

// Maximus' curve axes: v = log₃(1 + 2·level) / 2 (0.5 = 0 dBFS, 1 = level 4), REA_rodada36 §2
double curveAxis (double db)
{
    return std::clamp (std::log (1.0 + 2.0 * std::pow (10.0, db / 20.0)) / std::log (3.0) * 0.5, 0.0, 1.0);
}
double curveDb (double v)
{
    const auto level = (std::pow (3.0, 2.0 * v) - 1.0) * 0.5;
    return level <= 1e-9 ? -180.0 : 20.0 * std::log10 (level);
}

// A static compression law (soft knee, the textbook form: D. Giannoulis, M. Massberg, J. D. Reiss, "Digital Dynamic Range
// Compressor Design - A Tutorial and Analysis", JAES 60(6), 2012, eq. 4) with a gain after it and a hard ceiling,
// drawn as 33 points evenly spaced on the curve's input axis
std::vector<Bytes::Point> lawPoints (const Law& law)
{
    std::vector<Bytes::Point> points;
    constexpr int n = 32;
    for (int k = 0; k <= n; ++k)
    {
        const auto x = (double) k / n;
        double y = 0.0;
        if (k > 0)
        {
            const auto in = curveDb (x), t = law.thresholdDb, w = std::max (0.0, law.kneeDb), r = std::max (1.0, law.ratio);
            auto out = in;
            if (2.0 * (in - t) > w)
                out = t + (in - t) / r;
            else if (2.0 * std::abs (in - t) <= w && w > 0.0)
                out = in + (1.0 / r - 1.0) * (in - t + w / 2.0) * (in - t + w / 2.0) / (2.0 * w);
            out = std::min (out + law.gainDb, law.ceilingDb);
            y = curveAxis (out);
        }
        points.push_back ({ k == 0 ? 0.0 : 1.0 / n, y });
    }
    return points;
}

// EQUO (REA_rodada61): version 4, every band on at gain 1 (the middle of 0…2), centred, no send track. Round 190ti (QUEUE 0.1.33
// item 43): every bank's send level at 1 too, as FL's own Default preset has them (measured: the same render as FL's Default,
// GATE in the round's folder). With sends at 0 the bank and master send cells had nothing to act on (36 dead controls in the
// no-FL audit: a band sends the product of its bank's and the master bank's cells); with no send track nothing is sent
// either way, so a new EQUO sounds the same.
std::vector<std::uint8_t> equoState()
{
    const equofx::State d;
    Bytes s;
    s.i (4);
    for (int b = 0; b < equofx::numBands; ++b)
        for (int t = 0; t < equofx::numTargets; ++t)
            s.f (d.target[(std::size_t) b][(std::size_t) t].value), s.i (d.target[(std::size_t) b][(std::size_t) t].mode);
    for (int bank = 0; bank < equofx::numBanks; ++bank)
        for (int b = 0; b < equofx::numBands; ++b)
            for (int t = 0; t < equofx::numTargets; ++t)
                s.f (1.0); // volume, pan and send level in the middle (round 190ti: the send too; before, 0 = nothing sent)
    for (const auto k : d.knob)
        s.i (k);
    s.i (0), s.i (d.bandwidth), s.i (-1);
    s.b.resize (4 + (std::size_t) (equofx::numBands * equofx::numTargets) * 8 + 0xD14 + 0x14 + 0x17, 0);
    return s.b;
}

// Vocodex (REA_rodada35 §2.1): version 8, the constructor's maps (vocodex::defaultMap), 24 bands, no Soundgoodizer stage,
// the modulator on the insert's first side input, the carrier on the insert itself
std::vector<std::uint8_t> vocodexState()
{
    Bytes s;
    s.put ((std::uint32_t) 0x00080000u);
    for (int m = 0; m < 13; ++m)
    {
        std::vector<Bytes::Point> points;
        double last = 0.0;
        for (const auto& p : vocodex::defaultMap (m))
        {
            points.push_back ({ p.x - last, p.y, p.tension, (int) p.mode });
            last = p.x;
        }
        s.curve (3, points);
    }
    // wet, SG, modulator pass and its high-pass, carrier pass and its low-pass, noise and its high-pass, hold, attack, its
    // curve, release, its curve, freeze, band width, flatness, modulator width, modulator pitch, unison pitch and pan
    for (const int v : { 500, 0, 0, 0, 0, 65536, 0, 0, 1000, 1000, 1000, 3000, 1000, 0, 500, 0, 2000, 0, 0, 0 })
        s.i (v);
    s.i (0), s.i (2), s.i (0), s.i (24), s.i (1), s.i (1), s.i (0); // peak, order, unison, bands, not draft, inputs
    // L-R encoding off, min times, to mod off, threaded, subtractive gate, to noise off, contour from the carrier off and
    // from the consonants on (round 190sn: with no contour source "To mod" / "To noise" had nothing to act on)
    for (const int v : { 0, 1, 0, 1, 1, 0, 0, 1 })
        s.u8 (v);
    for (int m = 0; m < 13; ++m)
        s.u8 (m == 3 || m == 4 ? 1 : 0);
    s.u8 (0); // no internal carrier tone
    s.i (0);  // no notes
    return s.b;
}

// Love Philter (REA_rodada17 / core/LovePhilter.h). Round 190ti (QUEUE 0.1.33 item 43): the settings of FL's own Default
// preset, written by this code (none of the preset's bytes; GATE in the round's folder: the same render as FL's Default).
// Unit 1 plays, units 2…8 are set up but off: each a single SVF with its input up (IN 128), low out, the shaper's mix at
// half; every articulator's pattern envelopes and LFO are single points at full (off until switched on) and its maps are
// on and flat at rest; the follower's attack / release 4096 / 8192, Mod X / Y 512, 2× oversampling. Round 190rh's start
// (two-stage low-pass, the units' inputs closed, flat envelopes, maps off) left 45 controls with nothing to act on in the
// no-FL audit (the units' band / high outputs, the shaper's pre amp, the envelopes' and LFOs' switches).
std::vector<std::uint8_t> lovePhilterState (int oversampling)
{
    philter::Doc d;
    d.versionWord = 0x000c0003u, d.version = 12;
    Bytes h;
    for (const int v : { 128, 128, 128, 4096, 8192, 1 }) // level, LFO, follower level, attack, release, pattern
        h.i (v);
    for (const int v : { 512, 512, 0, 0, -1, 0, oversampling }) // Mod X, Mod Y, –, –, no solo, HQ envelopes off, 2× oversampling
        h.i (v);
    for (const int v : { 1, 0, 1, 0, 0 }) // smooth, centre, sync patterns
        h.u8 (v);
    h.u8 (0), h.i (0); // USE1
    h.u8 (0);          // no name
    d.head = h.b;
    d.tail = { 0 };
    const auto env = [] (int kind, std::initializer_list<std::pair<double, double>> pts, int flags, bool on) {
        philter::DocEnv e;
        e.kind = kind;
        double last = 0.0;
        for (const auto& [x, y] : pts)
        {
            philter::DocPoint q;
            q.dt = x - last, q.y = y;
            e.pts.push_back (q);
            last = x;
        }
        e.flags = flags;
        e.on = on ? -1 : 0;
        return e;
    };
    for (std::size_t k = 0; k < d.u.size(); ++k)
    {
        auto& u = d.u[k];
        u.p = { 128, 128, 128, 128, 0, 0, 128, 128, 0, 128, 128, 0 }; // cutoff, res, env, L, B, H, WS pre, WS mix, pan, vol, IN, NEXT
        u.mode = 1, u.type = 0; // a single Chocolate SVF
        u.enabled = k == 0 ? 1 : 0;
        u.ws = env (3, { { 0.0, 0.0 }, { 1.0, 0.75 } }, 0, true);
        u.ws.pts[1].tension = 0.75f;
        for (std::size_t t = 0; t < u.art.size(); ++t)
        {
            auto& a = u.art[t];
            const auto centred = t == 0 || t == 2 || t == 3;
            const double rest = centred ? 0.5 : 1.0;
            a.lead = 1;
            a.base = centred ? 0.0f : 1.0f;
            a.envDepth = 1.0f, a.lfoDepth = 1.0f;
            for (auto& p : a.pat)
                p = env (1, { { 0.0, 1.0 } }, 1, false);
            for (auto& knobs : a.patKnobs)
            {
                const std::int32_t adsr[4] { 128, 128, 0, 128 };
                std::memcpy (knobs.data(), adsr, 16);
            }
            a.lfo = env (2, { { 0.0, 1.0 } }, 1, false);
            a.lfoKnobs = { 40000, 0, 0, 0, 0 };
            for (auto& m : a.maps)
                m = env (3, { { 0.0, rest }, { 1.0, rest } }, 0, true);
        }
    }
    return philter::writeDoc (d);
}

// LYNX's own room: a stereo impulse of 1.4 s, decorrelated noise under an exponential decay that is faster for the highs
// (the usual diffuse-field model), after a short gap
// (round 190tn: the room's numbers are parameters, nativeslots::Room; the defaults give the own start's impulse, unchanged)
std::vector<std::uint8_t> roomWav (const Room& room = {})
{
    constexpr int rate = 44100;
    const int n = (int) (room.seconds * rate);
    std::vector<float> x[2];
    for (int c = 0; c < 2; ++c)
    {
        x[c].assign ((std::size_t) n, 0.0f);
        std::uint32_t seed = c == 0 ? 0x1357911u : 0x2468bdfu;
        double low = 0.0;
        // (round 190tn: the preset rooms step the decays by one factor per sample, 2 exp() less per sample: the bank is built
        // when a preset box opens first; the own start keeps its exact formula)
        const auto lowStep = std::exp (-6.908 / (room.lowDecay * rate)), highStep = std::exp (-6.908 / (room.highDecay * rate));
        double lowEnv = 1.0, highEnv = 1.0;
        for (int i = room.gap; i < n; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const auto white = (double) (std::int32_t) seed / 2147483648.0;
            low += room.lowSmoothing * (white - low); // (highs: the rest)
            if (room.steppedDecay)
            {
                x[c][(std::size_t) i] = (float) (room.level * (1.6 * low * lowEnv + (white - low) * highEnv));
                lowEnv *= lowStep, highEnv *= highStep;
                continue;
            }
            const auto t = (double) (i - room.gap) / rate;
            x[c][(std::size_t) i] = (float) (room.level * (1.6 * low * std::exp (-t * 6.908 / room.lowDecay) + (white - low) * std::exp (-t * 6.908 / room.highDecay)));
        }
        x[c][0] = 0.0f;
    }
    Bytes w;
    const auto tag = [&w] (const char* t) { w.b.insert (w.b.end(), t, t + 4); };
    tag ("RIFF"), w.i (36 + n * 4), tag ("WAVE"), tag ("fmt "), w.i (16), w.put ((std::uint16_t) 1), w.put ((std::uint16_t) 2);
    w.i (rate), w.i (rate * 4), w.put ((std::uint16_t) 4), w.put ((std::uint16_t) 16), tag ("data"), w.i (n * 4);
    w.b.reserve (w.b.size() + (std::size_t) n * 4);
    for (int i = 0; i < n; ++i)
        for (auto& c : x)
            w.put ((std::int16_t) std::lround (std::clamp (c[(std::size_t) i], -1.0f, 1.0f) * 32767.0f));
    return w.b;
}

// Fruity Convolver (REA_rodada60): version 15, the impulse embedded in the state, every envelope at rest, a flat EQ curve
std::vector<std::uint8_t> convolverStateOf (const Room& room)
{
    const auto wav = roomWav (room);
    Bytes s;
    s.i (15);
    s.i (1000), s.i (400), s.i (0), s.i (0);
    s.u8 (0), s.u8 (0); // embedded, no path
    s.i ((int) wav.size());
    s.b.insert (s.b.end(), wav.begin(), wav.end());
    s.b.resize (s.b.size() + 0x24, 0);
    for (int e = 0; e < 5; ++e)
        s.flat (0.5);
    for (int k = 0; k < 4; ++k)
        s.u8 (0);
    s.i (0);
    for (const int v : { 0, 0, 0, 0, 1000 })
        s.i (v);
    return s.b;
}

std::vector<std::uint8_t> convolverState() { return convolverStateOf ({}); }

std::vector<std::uint8_t> distructorState()
{
    distructor::State s;
    using distructor::ModuleType;
    s.modules = { distructor::defaultModule (ModuleType::distortion), distructor::defaultModule (ModuleType::filter),
                  distructor::defaultModule (ModuleType::chorus), distructor::defaultModule (ModuleType::distortion) }; // (an amp / cabinet needs FL's impulses)
    return distructor::serialize (s);
}
} // namespace

// A Maximus state (REA_rodada8 §1.2, REA_rodada40): version 7, the 59 parameters, the fixed block's editor bytes 0, then
// per band the compression curve and the second envelope (the engine reads only the first: the identity)
std::vector<std::uint8_t> maximusState (const MaximusDesign& d)
{
    Bytes s;
    s.i (7);
    const auto& table = maximusfx::stateParams();
    for (int i = 0; i < 59; ++i)
    {
        auto v = table[(std::size_t) i].defaultValue;
        if (i < 7)
            v = d.global[(std::size_t) i];
        else
            v = d.band[(std::size_t) ((i - 7) / 13)].p[(std::size_t) ((i - 7) % 13)];
        s.i (std::clamp (v, table[(std::size_t) i].minimum, table[(std::size_t) i].maximum));
    }
    s.b.resize (4 + 0x1fa, 0);
    for (const auto& band : d.band)
    {
        s.curve (3, band.law ? lawPoints (*band.law) : std::vector<Bytes::Point> { { 0.0, 0.0 }, { 1.0, 1.0 } });
        s.curve (3, { { 0.0, 0.0 }, { 1.0, 1.0 } });
    }
    return s.b;
}

// LYNX's own start for a new Maximus (round 190sn): no compression, and every band (and the master) held under 0 dBFS, the
// usual maximiser start. Rendered against FL's Default preset (both on LYNX's exact engine, the round's mix at −22 and −12
// LUFS): identical at both levels (10/10), where round 190rh's state without the ceilings scored 10 and 5 and its controls had
// nothing to act on. Nothing is taken from FL's preset.
MaximusDesign defaultMaximus()
{
    MaximusDesign d;
    for (auto& b : d.band)
        b.law = Law { 0.0, 1.0, 0.0, 0.0, 0.0 };
    return d;
}

std::optional<EffectSlot> make (EffectKind kind)
{
    auto slot = makeEffectSlot (kind);
    switch (kind)
    {
        case EffectKind::maximus:
        {
            maximusfx::Blob blob;
            blob.state = maximusState (defaultMaximus());
            if (maximusfx::presetOf (blob) == nullptr)
                return std::nullopt;
            slot.state = maximusfx::pack (blob);
            return slot;
        }
        case EffectKind::equo:
        {
            slot.state = equoState();
            const auto s = equofx::parse (slot.state);
            if (! s)
                return std::nullopt;
            equofx::toParams (*s, slot.params);
            return slot;
        }
        case EffectKind::vocodex:
        {
            slot.state = vocodexState();
            const auto s = vocodex::parseState (slot.state);
            if (! s)
                return std::nullopt;
            vocodex::controlsToParams (*s, slot.params);
            return slot;
        }
        case EffectKind::lovePhilter: return philter::slotFromFl (lovePhilterState (1));
        case EffectKind::convolver: return convolverFromFl (convolverState(), {});
        case EffectKind::distructor:
        {
            const auto state = distructorState();
            const auto s = distructor::parse (state);
            if (! s)
                return std::nullopt;
            slot.state = distructor::packBlob (state, {});
            distructor::toParams (*s, slot.params.data());
            return slot;
        }
        default: return std::nullopt;
    }
}

std::optional<EffectSlot> convolverRoom (const Room& room)
{
    return convolverFromFl (convolverStateOf (room), {});
}
} // namespace lynx::nativeslots
