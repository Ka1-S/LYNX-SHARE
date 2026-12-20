// --- Round 191k-A (0.1.35 follow-ups, revision 32): Timeprism's frame spread over one hop (EffectSlot 32), FL Studio
// Mobile's own velocity -> pan law and per-oscillator Free Run for an FLM 3x Osc inside FL, and FL's render stop one FL
// tick before an FL project's end (ChannelDef 32)

#include <complex>
#include <map>
#include <random>

#include "core/ChannelMiscFx.h"
#include "core/ExportOptions.h"
#include "core/FlmImport.h"
#include "core/Scheduler.h"
#include "core/ThreeOsc.h"
#include "core/Timeprism.h"

namespace follow191ka
{
// a Timeprism engine at `rev` over `in` (stereo, the same on both sides but the right one scaled), in blocks of `block`
// (0 = random lengths 1…1500); returns the left output
inline std::vector<float> timeprismRun (int rev, const std::array<float, lynx::timeprism::count>& p, const std::vector<float>& in, int block,
                                        unsigned seed = 7)
{
    lynx::timeprism::Engine e;
    e.setRevision (rev);
    e.prepare (48000.0);
    std::vector<float> l (in), r (in.size());
    for (std::size_t i = 0; i < in.size(); ++i)
        r[i] = 0.5f * in[i] - 0.25f * in[(i * 7) % in.size()];
    std::mt19937 rng (seed);
    std::uniform_int_distribution<int> len (1, 1500);
    for (std::size_t at = 0; at < in.size();)
    {
        const auto n = (std::size_t) std::min<std::size_t> (block > 0 ? (std::size_t) block : (std::size_t) len (rng), in.size() - at);
        e.process (l.data() + at, r.data() + at, (int) n, p.data(), 120.0);
        at += n;
    }
    return l;
}

inline std::array<float, lynx::timeprism::count> timeprismSettings (int resolution, bool freezer, bool delay, bool order)
{
    namespace t = lynx::timeprism;
    std::array<float, t::count> p {};
    p.fill (0.5f);
    p[t::time] = t::logValue (0.25, 0.01, 3.0);
    p[t::mix] = 1.0f, p[t::input] = 1.0f, p[t::delayMix] = 0.6f;
    p[t::resolution] = t::stepValue (resolution, 4);
    p[t::freezerOn] = freezer ? 1.0f : 0.0f;
    p[t::freeze] = freezer ? 1.0f : 0.0f;
    p[t::delayOn] = delay ? 1.0f : 0.0f;
    p[t::order] = order ? 1.0f : 0.0f;
    return p;
}

// lock-in phase of frequency hz in x over [a, b) samples, against the song's sample s0 + i (44.1 kHz)
inline double phaseAt (const std::vector<float>& x, double hz, std::size_t a, std::size_t b, double s0)
{
    std::complex<double> acc;
    for (auto i = a; i < b; ++i)
        acc += (double) x[i] * std::polar (1.0, -2.0 * 3.141592653589793 * hz * (s0 + (double) i) / 44100.0);
    return std::arg (acc);
}

// one 3x Osc note (key 60) at the song's sample `songSample`, `n` samples of the left output
inline std::vector<float> threeOscNote (const std::vector<std::uint8_t>& state, int rev, std::int64_t songSample, int n)
{
    using namespace lynx;
    ChannelDef c;
    c.instrument = InstrumentKind::threeosc;
    c.pluginState = state;
    c.engineRev = rev;
    auto inst = makeInstrument (InstrumentKind::threeosc);
    inst->configure (c, 120.0);
    inst->prepare (44100.0);
    inst->setSongPosition ((double) songSample * (double) ppq * 120.0 / (60.0 * 44100.0));
    inst->noteOn (60, 0.8f);
    std::vector<float> l ((std::size_t) n, 0.0f), r ((std::size_t) n, 0.0f);
    for (int at = 0; at < n; at += 256)
        inst->render (l.data() + at, r.data() + at, std::min (256, n - at), 1.0f, 1.0f);
    return l;
}

// two notes on key 60, the second `gap` samples after the first while the first still sounds; the left output
inline std::vector<float> threeOscTwice (const std::vector<std::uint8_t>& state, int rev, int gap, int n)
{
    using namespace lynx;
    ChannelDef c;
    c.instrument = InstrumentKind::threeosc;
    c.pluginState = state;
    c.engineRev = rev;
    auto inst = makeInstrument (InstrumentKind::threeosc);
    inst->configure (c, 120.0);
    inst->prepare (44100.0);
    inst->setSongPosition (0.0);
    std::vector<float> l ((std::size_t) n, 0.0f), r ((std::size_t) n, 0.0f);
    inst->noteOn (60, 0.8f);
    for (int at = 0; at < n; at += 256)
    {
        if (at == gap)
            inst->noteOn (60, 0.8f);
        inst->render (l.data() + at, r.data() + at, std::min (256, n - at), 1.0f, 1.0f);
    }
    return l;
}

inline double peakOf (const std::vector<float>& x, int from, int to)
{
    double m = 0.0;
    for (int i = from; i < to; ++i)
        m = std::max (m, (double) std::abs (x[(std::size_t) i]));
    return m;
}
} // namespace follow191ka

TEST (follow191ka_timeprism_frame_spread_is_the_old_output_one_hop_later)
{
    using namespace lynx;
    namespace t = timeprism;
    // at revision 32 every frame's work is spread over the next hop: the output is revision 28's one hop (1024) later, bit
    // for bit, at every resolution, with the freezer and the delay in either order, in any block lengths
    std::vector<float> in (48000 * 3);
    std::mt19937 rng (191);
    std::normal_distribution<float> g (0.0f, 0.2f);
    for (std::size_t i = 0; i < in.size(); ++i)
        in[i] = (i / 6000) % 3 == 2 ? 0.0f : g (rng) * (float) std::sin (0.001 * (double) i);
    int bad = 0, cases = 0;
    for (int res = 0; res < 4; ++res)
        for (int combo = 0; combo < 4; ++combo)
        {
            const auto p = follow191ka::timeprismSettings (res, combo & 1, combo & 2, combo == 3);
            const auto old = follow191ka::timeprismRun (28, p, in, 512);
            for (const int block : { 128, 0 })
            {
                const auto now = follow191ka::timeprismRun (32, p, in, block, (unsigned) (res * 4 + combo));
                ++cases;
                for (std::size_t i = 0; i + 1024 < in.size(); ++i)
                    if (std::memcmp (&now[i + 1024], &old[i], sizeof (float)) != 0)
                    {
                        ++bad;
                        break;
                    }
            }
        }
    CHECK (cases == 32 && bad == 0);
    // the latency PDC hears: one hop more (4096 + 1024), whatever the resolution; below 32 as before
    t::Engine e28, e32;
    e28.setRevision (28), e32.setRevision (32);
    e28.prepare (48000.0), e32.prepare (48000.0);
    CHECK (e28.latency() == 4096 && e32.latency() == 5120 && ! e28.isDeferred() && e32.isDeferred());
    auto slot = makeEffectSlot (EffectKind::timeprism);
    CHECK (slot.engineRev == 32 && makeEffect (slot)->latencySamples() == 5120);
    slot.engineRev = 28;
    CHECK (makeEffect (slot)->latencySamples() == 4096);
}

TEST (follow191ka_timeprism_rest_matches_zeros_at_32)
{
    using namespace lynx;
    namespace t = timeprism;
    // the exact sleep (rest) of a revision-32 engine leaves it where zeros through process() would: the same output after
    for (int res = 0; res < 4; ++res)
        for (const bool delay : { false, true })
        {
            const auto p = follow191ka::timeprismSettings (res, false, delay, false);
            t::Engine a, b;
            a.setRevision (32), b.setRevision (32);
            a.prepare (48000.0), b.prepare (48000.0);
            std::vector<float> zl (48000 * 2, 0.0f), zr (48000 * 2, 0.0f);
            for (std::size_t at = 0; at < zl.size(); at += 300)
                a.process (zl.data() + at, zr.data() + at, 300, p.data(), 120.0);
            std::vector<float> wl (48000 * 2, 0.0f), wr (48000 * 2, 0.0f);
            for (std::size_t at = 0; at < 48000; at += 300) // (the hold of zeros heard, then the rest)
                b.process (wl.data() + at, wr.data() + at, 300, p.data(), 120.0);
            CHECK (b.restable (p.data()));
            for (std::size_t at = 48000; at < wl.size(); at += 300)
                b.rest (300, p.data());
            std::vector<float> sl (48000), sr (48000);
            for (std::size_t i = 0; i < sl.size(); ++i)
                sl[i] = sr[i] = 0.3f * (float) std::sin (0.01 * (double) i);
            auto al = sl, ar = sr, bl = sl, br = sr;
            for (std::size_t at = 0; at < sl.size(); at += 300)
            {
                a.process (al.data() + at, ar.data() + at, 300, p.data(), 120.0);
                b.process (bl.data() + at, br.data() + at, 300, p.data(), 120.0);
            }
            CHECK (std::memcmp (al.data(), bl.data(), sizeof (float) * al.size()) == 0);
            CHECK (std::memcmp (ar.data(), br.data(), sizeof (float) * ar.size()) == 0);
        }
}

TEST (follow191ka_flm_velocity_pan_law)
{
    using namespace lynx;
    // FL 2026's renders of an FLM 3x Osc inside FL (flr/keep/vp_*, x3_velpan): velocity -> pan 0.8, middle 0.833: the
    // constant-power pans that give the measured R / L at velocities 10, 40, 64, 90, 110, 127
    ChannelMisc m;
    m.velocity.mid = 100;
    m.velocity.pan = 1.0f; // (8 (0.8 − 0.5) kept in −1…1 by the import)
    m.velocity.flmPan = 4.0f * (0.8f - 0.5f);
    m.velocity.flmMid = (float) (0.1 * (std::exp (2.2480268 * 0.833) - 1.0));
    const int vel[] = { 10, 40, 64, 90, 110, 127 };
    const double fl[] = { -0.5755, -0.2922, -0.0653, 0.1797, 0.3695, 0.5200 };
    double err28 = 0.0, err32 = 0.0;
    for (int i = 0; i < 6; ++i)
    {
        const auto v = (float) vel[i] / 128.0f;
        const auto p32 = channelmisc::trackedPan (m, 60, v, 0.0f, 32), p28 = channelmisc::trackedPan (m, 60, v, 0.0f, 28);
        CHECK (std::abs (p32 - fl[i]) < 0.003);
        CHECK (std::abs (p32 - fl[i]) <= std::abs (p28 - fl[i]));
        err28 += std::abs (p28 - fl[i]), err32 += std::abs (p32 - fl[i]);
        auto desk = m;
        desk.velocity.flmPan = desk.velocity.flmMid = 0.0f;
        CHECK (p28 == channelmisc::trackedPan (desk, 60, v, 0.0f, 28) && p28 == channelmisc::trackedPan (desk, 60, v, 0.0f, 32));
    }
    CHECK (err32 < 0.01 && err32 < err28);
    // the module's velocity: (min(v, 126) − 1) / 127 of FL's v; v = 1 is silent (w = 0)
    CHECK (channelmisc::flmVelocity (1.0f / 128.0f) == 0.0 && channelmisc::flmVelocity (127.0f / 128.0f) == 125.0 / 127.0);
    CHECK (channelmisc::flmVelocity (100.0f / 128.0f) == 99.0 / 127.0 && channelmisc::flmVelocity (1.0f) == 125.0 / 127.0);
    // amount 1.0 is not clamped at ±1 the way the desktop knob is: velocity 10 → −0.959 (FL −29.9 dB R-L)
    m.velocity.flmPan = 2.0f;
    CHECK (std::abs (channelmisc::trackedPan (m, 60, 10.0f / 128.0f, 0.0f, 32) - (-0.9590)) < 0.003);

    // the .flp import of an "FL Studio Mobile Rack" 3x Osc keeps the law at 32 (only there), as FLM's own values
    namespace j = flm190jv;
    auto prm = flm190fe::threeOsc();
    prm[126] = 0.9f;
    prm[125] = 0.5f;
    const auto state = flm190fn::rackState (flm182c::rack (flm::kindNormal, { flm190de::moduleWith (39, 2, prm) }));
    const auto lead = [&state] (int rev) {
        FlpImportReport report;
        auto o = j::options (report);
        o.channelRev = rev;
        const auto s = importFlp (j::project (state), o);
        return s.channels.empty() ? ChannelDef {} : s.channels[0];
    };
    const auto c32 = lead (32), c28 = lead (28);
    CHECK (c32.engineRev == 32 && std::abs (c32.misc.velocity.flmPan - 1.6f) < 1e-6f);
    CHECK (std::abs (c32.misc.velocity.flmMid - (float) (0.1 * (std::exp (2.2480268 * 0.5) - 1.0))) < 1e-6f);
    CHECK (c28.engineRev == 28 && c28.misc.velocity.flmPan == 0.0f && c28.misc.velocity.flmMid == 0.0f);
    CHECK (c28.misc.velocity.pan == c32.misc.velocity.pan && c28.misc.velocity.mid == c32.misc.velocity.mid);
    // a module at the knob's centre sets nothing
    prm[126] = 0.5f;
    const auto centred = flm190fn::rackState (flm182c::rack (flm::kindNormal, { flm190de::moduleWith (39, 2, prm) }));
    FlpImportReport report;
    auto o = j::options (report);
    const auto s = importFlp (j::project (centred), o);
    CHECK (! s.channels.empty() && s.channels[0].misc.velocity.flmPan == 0.0f);
}

TEST (follow191ka_three_osc_free_run)
{
    using namespace lynx;
    // LYNX's version-15 3x Osc state: version 14 + an int of Free Run bits; a state without any is version 14 as before
    std::vector<std::uint8_t> v13 (4 + 21 * 4 + 8, 0);
    v13[0] = 13;
    const auto v14 = threeOscNormalisedState (v13, {});
    CHECK (v14.size() == 460 && v14[0] == 14);
    auto v15 = v14;
    v15[0] = 15;
    v15.insert (v15.end(), { 1, 0, 0, 0 }); // osc 1
    CHECK (threeOscStateUsable (v15) && threeOscNormalisedState (v15, {}) == v15);
    CHECK (threeOscNormalisedState (v14, {}) == v14 && threeOscParam (v15, 2) == threeOscParam (v14, 2));
    auto cut = v15;
    cut.resize (460); // (a version 15 without its bits is not a normalised state)
    CHECK (! threeOscParam (cut, 2));

    // below 32, and without the bits, the note plays bit for bit as before
    const auto old = follow191ka::threeOscNote (v14, 28, 5000, 8192);
    CHECK (follow191ka::threeOscNote (v15, 28, 5000, 8192) == old && follow191ka::threeOscNote (v14, 32, 5000, 8192) == old);
    // at 32 the oscillator runs with the song's time (FL 2026's renders flr/keep/fr_*: phase 2π f (t + 460) / fs at the
    // song's sample t): two notes 10000 samples apart have the same phase against the song; before, each from 0
    const auto hz = 523.2511306011972; // (key 60 at the desktop 3x Osc's pitch)
    const auto a = follow191ka::threeOscNote (v15, 32, 0, 8192), b = follow191ka::threeOscNote (v15, 32, 10000, 8192);
    CHECK (a != old);
    const auto pa = follow191ka::phaseAt (a, hz, 2000, 6000, 0.0), pb = follow191ka::phaseAt (b, hz, 2000, 6000, 10000.0);
    CHECK (std::abs (std::remainder (pa - pb, 2.0 * 3.141592653589793)) < 0.01);
    const auto oa = follow191ka::threeOscNote (v14, 32, 0, 8192), ob = follow191ka::threeOscNote (v14, 32, 10000, 8192);
    const auto qa = follow191ka::phaseAt (oa, hz, 2000, 6000, 0.0), qb = follow191ka::phaseAt (ob, hz, 2000, 6000, 10000.0);
    CHECK (std::abs (std::remainder (qa - qb, 2.0 * 3.141592653589793)) > 0.1); // (free of the song's time: 10000 samples of C5 = 118.65 cycles)

    // a second note on the same key: at 32 with Free Run the first voice ends with the end fade (FL 2026's render
    // flr/keep/fr_on_ovl: one voice's level once the fade is over); below 32, or without Free Run, both voices play on
    {
        const auto one = follow191ka::peakOf (follow191ka::threeOscNote (v15, 32, 0, 8192), 4096, 8192);
        const auto two = follow191ka::peakOf (follow191ka::threeOscTwice (v15, 32, 2048, 8192), 4096, 8192);
        CHECK (std::abs (two - one) < 0.02 * one);
        CHECK (follow191ka::threeOscTwice (v15, 28, 2048, 8192) == follow191ka::threeOscTwice (v14, 28, 2048, 8192));
        CHECK (follow191ka::threeOscTwice (v14, 32, 2048, 8192) == follow191ka::threeOscTwice (v14, 28, 2048, 8192));
    }

    // the .flp import of an FLM 3x Osc with Free Run on osc 1: version 15 at 32, version 14 below (not listed as lost)
    namespace j = flm190jv;
    auto prm = flm190fe::threeOsc();
    prm[146] = 1.0f;
    const auto state = flm190fn::rackState (flm182c::rack (flm::kindNormal, { flm190de::moduleWith (39, 2, prm) }));
    const auto lead = [&state] (int rev) {
        FlpImportReport report;
        auto o = j::options (report);
        o.channelRev = rev;
        const auto s = importFlp (j::project (state), o);
        return s.channels.empty() ? ChannelDef {} : s.channels[0];
    };
    const auto c32 = lead (32), c28 = lead (28);
    CHECK (c32.pluginState.size() == 464 && c32.pluginState[0] == 15 && c32.pluginState[460] == 1);
    CHECK (c28.pluginState.size() == 460 && c28.pluginState[0] == 14);
    CHECK (std::equal (c28.pluginState.vec().begin() + 4, c28.pluginState.vec().end(), c32.pluginState.vec().begin() + 4));
}

TEST (follow191ka_fl_render_stops_one_fl_tick_before_the_end)
{
    using namespace lynx;
    // FL 2026's /R renders of the Fruity Limiter bank project with its one note to the song's end (flr/keep/end_lim*)
    // equal LYNX's render of the note one FL tick shorter (to int16 rounding): FL's render stops at the last tick
    Song s;
    s.bpm = 120.0;
    s.flAutomationPpq = 96;
    s.channels = { ChannelDef {}, ChannelDef {} };
    s.channels[1].engineRev = 28;
    Pattern p;
    p.name = "P";
    p.notes = { Note { 0, 4 * ppq, 0, 60, 0.8f }, Note { 0, 4 * ppq, 1, 64, 0.8f }, Note { 0, 2 * ppq, 0, 67, 0.8f } };
    s.patterns = { p };
    Clip c;
    c.pattern = 0;
    c.length = 4 * ppq;
    s.playlist = { c };
    std::int64_t music = 0;
    const auto out = makeExportSong (s, true, ppq, music);
    CHECK (music == 4 * ppq && out.flRenderStop == 4 * ppq - 10); // (one tick of PPQ 96 = 10 of LYNX's 960)
    // the note offs: the revision-32 channel's long note at the stop, the revision-28 one's at the end, the short one as written
    const auto tps = ticksPerSample (out.bpm, 44100.0);
    const auto index = makeScheduleIndex (out);
    std::map<int, double> offs;
    for (double t = 0.0; t < (double) (6 * ppq); t += 256 * tps)
    {
        EventBuffer ev;
        scheduleSong (out, t, 256, tps, ev, t == 0.0, &index, false);
        for (const auto& e : ev)
            if (e.type == NoteEvent::Type::off && ! offs.count (e.key))
                offs[e.key] = t + e.sampleOffset * tps;
    }
    CHECK (offs.count (60) && std::abs (offs[60] - (double) (4 * ppq - 10)) < 1.0);
    CHECK (offs.count (64) && std::abs (offs[64] - (double) (4 * ppq)) < 1.0);
    CHECK (offs.count (67) && std::abs (offs[67] - (double) (2 * ppq)) < 1.0);
    // LYNX's own songs, a pattern render and an export of a selection: no stop
    s.flAutomationPpq = 0;
    CHECK (makeExportSong (s, true, ppq, music).flRenderStop == 0);
    s.flAutomationPpq = 96;
    CHECK (makeExportSong (s, false, ppq, music).flRenderStop == 0);
    exportopts::Options o;
    o.range = exportopts::Range::song;
    std::int64_t musicTicks = 0, loopTicks = 0;
    CHECK (exportopts::makeRenderSong (s, o, 0, musicTicks, loopTicks).flRenderStop == 4 * ppq - 10);
    o.loops = 2;
    CHECK (exportopts::makeRenderSong (s, o, 0, musicTicks, loopTicks).flRenderStop == 0);
}

TEST (follow191ka_transporter_flushed_at_the_end_of_an_fl_render)
{
    using namespace lynx;
    // FL's render flushes Transporter at the music's end (audit fxbank B-Transporter: zeros for its 220-sample look-ahead
    // before the end, then the flushed engine's tail): Effect::flRenderEnd() at revision 32; below it nothing happens
    auto run = [] (int rev, bool end) {
        auto slot = makeEffectSlot (EffectKind::flTransporter);
        slot.engineRev = rev;
        auto fx = makeEffect (slot);
        fx->prepare (44100.0);
        std::vector<float> out;
        int t = 0;
        for (int b = 0; b < 60; ++b)
        {
            std::vector<float> l (256), r (256);
            for (int i = 0; i < 256; ++i, ++t)
                l[(size_t) i] = r[(size_t) i] = 0.25f * (float) std::sin (2.0 * 3.14159265358979 * 220.0 * t / 44100.0);
            fx->setPlaying (true);
            fx->process (l.data(), r.data(), 256, slot.params, 120.0);
            out.insert (out.end(), l.begin(), l.end());
            if (end && b == 49)
                fx->flRenderEnd();
        }
        return out;
    };
    const auto at = (size_t) 50 * 256;
    const auto old = run (28, false);
    CHECK (run (28, true) == old);
    const auto now = run (32, true), plain = run (32, false);
    CHECK (std::equal (now.begin(), now.begin() + (std::ptrdiff_t) at, plain.begin()));
    double peak = 0.0, before = 0.0;
    for (size_t i = at; i < at + 220; ++i)
        peak = std::max (peak, (double) std::abs (now[i])), before = std::max (before, (double) std::abs (plain[i]));
    CHECK (peak == 0.0 && before > 0.1);
}

TEST (follow191ka_timeprism_rest_matches_zeros_across_a_resolution_switch)
{
    using namespace lynx;
    namespace t = timeprism;
    // sleepcheck's script (zeros, settings P2 in the silence, a programme, a transport reset, asleep again, a programme)
    // at revision 32 with a resolution switch and a reset: asleep (rest) or awake, the same bits. The frame being worked
    // on ends when its transform is left or reset, as it ran whole at its hop below 32 (its shift turn, its count)
    static const float p1[t::count] = { 0.029381f, 0.409896f, 0.014200f, 0.443118f, 0.909237f, 0.681345f, 0.440855f,
                                        0.571205f, 0.570382f, 0.033210f, 0.772587f, 0.338666f, 0.723619f, 0.203439f,
                                        0.089797f, 0.967763f, 0.861197f, 0.014966f, 0.805546f, 0.989891f, 0.555908f,
                                        0.394839f, 0.865089f, 0.356795f, 0.279687f, 0.791356f, 0.003443f, 0.743275f };
    static const float p2[t::count] = { 0.692862f, 0.914815f, 0.760497f, 0.734239f, 0.270567f, 0.068984f, 0.533772f,
                                        0.155295f, 0.267414f, 0.589034f, 0.742183f, 0.253135f, 0.180949f, 0.041738f,
                                        0.959596f, 0.461596f, 0.418813f, 0.742264f, 0.847473f, 0.259129f, 0.870067f,
                                        0.402148f, 0.418969f, 0.118931f, 0.519514f, 0.336668f, 0.886024f, 0.075571f };
    const double rate = 44100.0;
    static const int sizes[] = { 333, 512, 97, 256, 480, 128, 441, 64, 389 };
    auto run = [&] (int rev, bool sleep, long& rested) {
        t::Engine e;
        e.setRevision (rev);
        e.prepare (rate);
        e.reset();
        std::vector<float> out;
        int k = 0;
        long pos = 0, zerosSince = 0;
        const long total = (long) (9.7 * rate);
        bool fresh = true, didReset = false;
        const float* last = nullptr;
        rested = 0;
        while (pos < total)
        {
            int n = sizes[k++ % 9];
            const double tt = (double) pos / rate;
            for (double mark : { 2.5, 3.5, 4.0, 5.0, 6.5, 9.0 })
                if (const long at = (long) (mark * rate); pos < at && pos + n > at)
                    n = (int) (at - pos);
            n = (int) std::min<long> (n, total - pos);
            if (tt >= 6.5 && ! didReset)
                e.reset(), didReset = true, fresh = true, zerosSince = pos;
            const bool sound = (tt >= 4.0 && tt < 5.0) || tt >= 9.0;
            std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
            if (sound)
            {
                fresh = false;
                for (int i = 0; i < n; ++i)
                {
                    const double s = (double) (pos + i) / rate;
                    l[(size_t) i] = (float) (0.3 * std::sin (2.0 * 3.141592653589793 * 220.0 * s) * std::exp (-3.0 * std::fmod (s, 0.25)));
                    r[(size_t) i] = 0.7f * l[(size_t) i];
                }
            }
            const float* p = (tt >= 2.5 && tt < 6.5) ? p2 : p1;
            if (p != last)
                zerosSince = pos, last = p;
            if (sound)
                zerosSince = pos + n;
            if (sleep && fresh && ! sound && pos - zerosSince >= (long) rate && e.restable (p))
                e.rest (n, p), rested += n;
            else
                e.process (l.data(), r.data(), n, p, (tt >= 2.6 && tt < 6.5) ? 97.0 : 120.0);
            out.insert (out.end(), l.begin(), l.end());
            pos += n;
        }
        return out;
    };
    for (int rev : { 28, 32 })
    {
        long a = 0, b = 0;
        const auto awake = run (rev, false, a), asleep = run (rev, true, b);
        CHECK (b > 100000);
        CHECK (awake.size() == asleep.size() && std::memcmp (awake.data(), asleep.data(), awake.size() * sizeof (float)) == 0);
    }
}
