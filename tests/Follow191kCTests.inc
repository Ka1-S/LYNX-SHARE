// --- Round 191k-C (0.1.35 follow-up): Facet EQ's per-band dynamics as Pro-Q 4's (191k-6), a channel's Velocity slot played
// live (191k-7, Live's Velocity MIDI effect), the "Save a copy for an older LYNX" 0.1.26 target and this round's new fields in
// the older targets (191h D6)

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/AlsDevices.h"
#include "core/AlsImport.h"
#include "core/Effects.h"
#include "core/FabFilterStates.h"
#include "core/FacetEq.h"
#include "core/RackRenderer.h"
#include "core/VelocityFx.h"

namespace follow191kc
{
// a +6 dB bell at 1 kHz on band `band` with a −15 dB dynamic range at −40 dB
inline lynx::EffectSlot dynamicBell (int band, double hz = 1000.0)
{
    using namespace lynx;
    auto s = makeEffectSlot (EffectKind::facetEq);
    s.params[(std::size_t) facet::param (band, 0)] = facet::shapeValue (facet::Shape::bell);
    s.params[(std::size_t) facet::param (band, 1)] = facet::hzValue (hz);
    s.params[(std::size_t) facet::param (band, 2)] = facet::gainValue (6.0);
    s.params[(std::size_t) (facet::rangeParam0 + band)] = facet::rangeValue (-15.0);
    s.params[(std::size_t) (facet::thresholdParam0 + band)] = facet::thresholdValue (-40.0);
    return s;
}

// a 1 kHz tone bursting on and off every 0.25 s over quiet noise, 1.5 s at 48 kHz
inline std::vector<float> bursts (double sr = 48000.0, double hz = 1000.0)
{
    std::vector<float> v ((std::size_t) (1.5 * sr));
    unsigned s = 191u;
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        const double t = (double) i / sr;
        s = s * 1664525u + 1013904223u;
        const double on = ((int) (t / 0.25) % 2) == 0 ? 0.5 : 0.01;
        v[i] = (float) (on * std::sin (2.0 * M_PI * hz * t) + 0.002 * ((double) (s >> 8) / 8388608.0 - 1.0));
    }
    return v;
}

// renders `s` over `in` (both sides), with an optional side chain; the left output
inline std::vector<float> render (const lynx::EffectSlot& s, const std::vector<float>& in, const std::vector<float>* side = nullptr,
                                  double sr = 48000.0, int block = 256)
{
    auto fx = lynx::makeEffect (s);
    fx->prepare (sr);
    auto l = in, r = in;
    const int n = (int) l.size();
    for (int off = 0; off < n; off += block)
    {
        if (side != nullptr)
            fx->setSidechain (side->data() + off, side->data() + off);
        fx->process (l.data() + off, r.data() + off, std::min (block, n - off), s.params, 120.0);
    }
    return l;
}

inline std::uint64_t fnv (const std::vector<float>& v)
{
    std::uint64_t h = 1469598103934665603ull;
    for (const float x : v)
    {
        std::uint32_t u;
        std::memcpy (&u, &x, 4);
        for (int k = 0; k < 4; ++k)
        {
            h ^= (u >> (8 * k)) & 0xffu;
            h *= 1099511628211ull;
        }
    }
    return h;
}

inline double rms (const std::vector<float>& v, std::size_t from = 0, std::size_t to = 0)
{
    to = to == 0 ? v.size() : std::min (to, v.size());
    double e = 0.0;
    for (std::size_t i = from; i < to; ++i)
        e += (double) v[i] * v[i];
    return to > from ? std::sqrt (e / (double) (to - from)) : 0.0;
}

// a Pro-Q 4 state of one dynamic bell (23 values per band, refcap0124 layout) with its dynamics panel
inline lynx::fabfilter::State proQ4 (bool autoMode, float attackPct, float releasePct, bool external, bool free, float lowLog2, float highLog2)
{
    lynx::fabfilter::State st;
    st.count = 600;
    st.values.assign (600, 0.0f);
    auto& v = st.values;
    v[0] = 1; v[1] = 1; v[2] = (float) std::log2 (1000.0); v[3] = 6.0f; v[4] = 0.5f; v[6] = 2; v[7] = 2;
    v[9] = -15.0f; v[10] = 1.0f; v[11] = autoMode ? 1.0f : 0.0f; v[12] = 0.4f; v[13] = attackPct; v[14] = releasePct;
    v[15] = external ? 1.0f : 0.0f; v[16] = free ? 1.0f : 0.0f; v[17] = lowLog2; v[18] = highLog2;
    return st;
}

// a song of one LYNX Synth channel playing `notes` (key 60, velocities) one per beat in pattern mode at 120 BPM
inline lynx::Song synthSong (std::initializer_list<float> velocities)
{
    using namespace lynx;
    Song s;
    s.bpm = 120.0;
    s.mode = PlayMode::pattern;
    s.mixer = Song::defaultMixer (1);
    ChannelDef c;
    c.instrument = InstrumentKind::synth;
    c.volume = 1.0f;
    c.mixerTrack = 1;
    s.channels.push_back (c);
    s.patterns.emplace_back();
    std::int64_t at = 0;
    for (const auto v : velocities)
    {
        Note n;
        n.start = at;
        n.length = ppq / 2;
        n.channel = 0;
        n.key = 60;
        n.velocity = v;
        s.patterns[0].notes.push_back (n);
        at += ppq;
    }
    return s;
}

inline std::vector<float> renderSong (const lynx::Song& s, int frames, int startFrame = 0)
{
    auto state = lynx::RackState::build (s, nullptr, 48000.0);
    lynx::RackRenderer r;
    r.prepare (48000.0, 512);
    std::vector<float> all, l (512), rr (512);
    const auto tps = lynx::ticksPerSample (s.bpm, 48000.0);
    for (int done = startFrame; done < startFrame + frames; done += 512)
    {
        r.process (state.get(), true, done * tps, 512, l.data(), rr.data());
        all.insert (all.end(), l.begin(), l.end());
    }
    all.resize ((std::size_t) frames);
    return all;
}

// the peak of each beat's note (one per 24000 samples)
inline std::vector<double> notePeaks (const std::vector<float>& v)
{
    std::vector<double> peaks;
    for (std::size_t b = 0; b + 24000 <= v.size(); b += 24000)
    {
        double p = 0.0;
        for (std::size_t i = b; i < b + 24000; ++i)
            p = std::max (p, (double) std::abs (v[i]));
        peaks.push_back (p);
    }
    return peaks;
}
} // namespace follow191kc

// ---- 191k-6: Facet EQ per-band dynamics ----------------------------------------------------------------------------------

TEST (follow191kc_facet_band_dynamics_are_hidden_and_saved_only_while_set)
{
    using namespace lynx;
    CHECK (effectInfo (EffectKind::facetEq).params.size() == (std::size_t) facet::paramCount); // no new automatable control
    CHECK (facet::bandAttackParam0 == facet::api560GainParam0 + 10 && facet::auditionParam == facet::sideHighParam0 + facet::bands
           && facet::storedParamCount == facet::auditionParam + 1 && facet::storedParamCount <= maxEffectParams);
    auto s = makeEffectSlot (EffectKind::facetEq);
    CHECK (savedEffectParamCount (s) <= (std::size_t) facet::paramCount);
    for (int b = 0; b < facet::bands; ++b)
        CHECK (facet::bandAttack (s.params, b) == s.params[(std::size_t) facet::attackParam]
               && facet::bandRelease (s.params, b) == s.params[(std::size_t) facet::releaseParam] && ! facet::externalSideChain (s.params, b)
               && ! facet::freeSideChain (s.params, b) && facet::sideLowHz (s.params, b) <= 10.0001 && facet::sideHighHz (s.params, b) >= 19999.0);
    s.params[(std::size_t) (facet::bandReleaseParam0 + 3)] = facet::bandTimeValue (0.25f);
    CHECK (savedEffectParamCount (s) == (std::size_t) facet::bandReleaseParam0 + 4);
    CHECK (std::abs (facet::bandRelease (s.params, 3) - 0.25f) < 1e-6f && facet::bandRelease (s.params, 2) == s.params[(std::size_t) facet::releaseParam]);
    // names: each hidden parameter has one, and the name finds it again
    for (int k = facet::bandAttackParam0; k < facet::storedParamCount; ++k)
    {
        const auto* name = facet::hiddenParamName (k);
        CHECK (name != nullptr && facet::hiddenParamIndex (name) == k);
        CHECK (hiddenEffectParamIndex (EffectKind::facetEq, name) == k);
    }
    CHECK (facet::hiddenParamName (facet::api560GainParam0) == nullptr && facet::hiddenParamIndex ("9 Attack") < 0);
    CHECK (facet::sideChainValue (true, false) > 0.0f && facet::sideChainValue (false, true) > facet::sideChainValue (true, false));
    s.params[(std::size_t) (facet::sideChainParam0 + 1)] = facet::sideChainValue (true, true);
    CHECK (facet::externalSideChain (s.params, 1) && facet::freeSideChain (s.params, 1) && ! facet::externalSideChain (s.params, 0));
    s.params[(std::size_t) (facet::sideLowParam0 + 1)] = facet::sideHzValue (200.0);
    s.params[(std::size_t) (facet::sideHighParam0 + 1)] = 1.0f - facet::sideHzValue (5000.0);
    CHECK (std::abs (facet::sideLowHz (s.params, 1) / 200.0 - 1.0) < 1e-3 && std::abs (facet::sideHighHz (s.params, 1) / 5000.0 - 1.0) < 1e-3);
}

TEST (follow191kc_facet_band_dynamics_off_render_as_before)
{
    using namespace lynx;
    using namespace follow191kc;
    // a band's own times equal to the global ones (and every new parameter 0) give the same bits as before
    const auto in = bursts();
    auto plain = dynamicBell (2);
    plain.params[(std::size_t) facet::attackParam] = 0.6f;
    plain.params[(std::size_t) facet::releaseParam] = 0.4f;
    const auto before = render (plain, in);
    auto same = plain;
    same.params[(std::size_t) (facet::bandAttackParam0 + 2)] = facet::bandTimeValue (0.6f);
    same.params[(std::size_t) (facet::bandReleaseParam0 + 2)] = facet::bandTimeValue (0.4f);
    CHECK (fnv (render (same, in)) == fnv (before));
    // another band's own times do not touch band 2
    auto other = plain;
    other.params[(std::size_t) (facet::bandAttackParam0 + 5)] = facet::bandTimeValue (0.05f);
    CHECK (fnv (render (other, in)) == fnv (before));
    // a side chain given to a band that does not listen to it changes nothing
    const auto side = bursts (48000.0, 3000.0);
    CHECK (fnv (render (plain, in, &side)) == fnv (before));
}

TEST (follow191kc_facet_band_times_external_side_chain_and_free_filter)
{
    using namespace lynx;
    using namespace follow191kc;
    const auto in = bursts();
    auto plain = dynamicBell (0);
    plain.params[(std::size_t) facet::attackParam] = 0.5f;
    plain.params[(std::size_t) facet::releaseParam] = 0.5f;
    const auto base = render (plain, in);
    // the band's own release: a fast release lets the band come back sooner after each burst
    auto fast = plain;
    fast.params[(std::size_t) facet::bandReleaseParam0] = facet::bandTimeValue (0.01f);
    const auto quick = render (fast, in);
    CHECK (fnv (quick) != fnv (base));
    // (0.27 … 0.29 s: the quiet stretch right after the first burst; the fast band is back up to +6 dB, louder)
    CHECK (rms (quick, 12960, 13920) > rms (base, 12960, 13920) * 1.2);
    // an external band listens to the side chain: a silent side chain keeps it from cutting (louder than on its own input)
    auto ext = plain;
    ext.params[(std::size_t) facet::sideChainParam0] = facet::sideChainValue (true, false);
    const std::vector<float> silent (in.size(), 0.0f);
    const auto keyed = render (ext, in, &silent);
    CHECK (rms (keyed, 2400, 9600) > rms (base, 2400, 9600) * 1.5);
    // without a side chain the external band hears its input (Pro-Q 4 with nothing on the side-chain bus does too [model])
    CHECK (fnv (render (ext, in)) == fnv (base));
    // Free side-chain filtering: a band that listens to 5 … 10 kHz does not hear the 1 kHz bursts (it does not cut)
    auto free = plain;
    free.params[(std::size_t) facet::sideChainParam0] = facet::sideChainValue (false, true);
    free.params[(std::size_t) facet::sideLowParam0] = facet::sideHzValue (5000.0);
    free.params[(std::size_t) facet::sideHighParam0] = 1.0f - facet::sideHzValue (10000.0);
    const auto deaf = render (free, in);
    CHECK (rms (deaf, 2400, 9600) > rms (base, 2400, 9600) * 1.5);
    // and Free over the band's own region cuts as the band does (within 1 dB)
    auto wide = plain;
    wide.params[(std::size_t) facet::sideChainParam0] = facet::sideChainValue (false, true);
    wide.params[(std::size_t) facet::sideLowParam0] = facet::sideHzValue (500.0);
    wide.params[(std::size_t) facet::sideHighParam0] = 1.0f - facet::sideHzValue (2000.0);
    const auto region = render (wide, in);
    CHECK (std::abs (20.0 * std::log10 (rms (region, 2400, 9600) / rms (base, 2400, 9600))) < 1.0);
    // audition: the band's trigger signal alone (here the 1 kHz region of the input)
    auto aud = plain;
    aud.params[(std::size_t) facet::auditionParam] = 1.0f / 8.0f; // band 1 (index 0)
    CHECK (facet::auditionBand (aud.params[(std::size_t) facet::auditionParam]) == 0);
    const auto heard = render (aud, in);
    CHECK (fnv (heard) != fnv (base) && rms (heard) > 0.01);
}

TEST (follow191kc_pro_q4_band_dynamics_translate_at_revision_32_only)
{
    using namespace lynx;
    using namespace follow191kc;
    const auto st = proQ4 (false, 80.0f, 20.0f, true, true, (float) std::log2 (200.0), (float) std::log2 (6000.0));
    auto at28 = makeEffectSlot (EffectKind::facetEq);
    at28.engineRev = 28;
    CHECK (fabfilter::fromProQ4 (st, at28) > 0);
    for (int k = facet::bandAttackParam0; k < facet::storedParamCount; ++k)
        CHECK (at28.params[(std::size_t) k] == 0.0f); // revision 28: as before
    auto at32 = makeEffectSlot (EffectKind::facetEq);
    at32.engineRev = 32;
    CHECK (fabfilter::fromProQ4 (st, at32) > 0);
    // the band's own times: 9.22 ms · 10^((80 − 50) / 50) and 268 ms · 10^((20 − 50) / 50) (round 190js's law)
    const auto ms = [] (float v, double lo) { return lo * std::pow (200.0, (double) v); };
    CHECK (std::abs (ms (facet::bandAttack (at32.params, 0), 0.25) / (9.22 * std::pow (10.0, 0.6)) - 1.0) < 1e-3);
    CHECK (std::abs (ms (facet::bandRelease (at32.params, 0), 20.0) / (268.0 * std::pow (10.0, -0.6)) - 1.0) < 1e-3);
    CHECK (facet::externalSideChain (at32.params, 0) && facet::freeSideChain (at32.params, 0));
    CHECK (std::abs (facet::sideLowHz (at32.params, 0) / 200.0 - 1.0) < 1e-3 && std::abs (facet::sideHighHz (at32.params, 0) / 6000.0 - 1.0) < 1e-3);
    // Auto mode ignores the panel's times and filtering (Pro-Q 4's help); the external switch stays
    auto autoSlot = makeEffectSlot (EffectKind::facetEq);
    autoSlot.engineRev = 32;
    fabfilter::fromProQ4 (proQ4 (true, 80.0f, 20.0f, true, true, (float) std::log2 (200.0), (float) std::log2 (6000.0)), autoSlot);
    CHECK (std::abs (ms (facet::bandAttack (autoSlot.params, 0), 0.25) / 9.22 - 1.0) < 1e-3 && ! facet::freeSideChain (autoSlot.params, 0)
           && facet::externalSideChain (autoSlot.params, 0) && facet::sideLowHz (autoSlot.params, 0) <= 10.0001);
    // the band's own times equal to the global law's: the same sound as revision 28 when nothing else is set
    const auto plainState = proQ4 (false, 50.0f, 50.0f, false, false, 0.0f, 0.0f);
    auto p28 = makeEffectSlot (EffectKind::facetEq), p32 = p28;
    p28.engineRev = 28;
    p32.engineRev = 32;
    fabfilter::fromProQ4 (plainState, p28);
    fabfilter::fromProQ4 (plainState, p32);
    const auto in = bursts();
    CHECK (fnv (render (p28, in)) == fnv (render (p32, in)));
}

// ---- 191k-7: the channel's Velocity slot ----------------------------------------------------------------------------------

TEST (follow191kc_velocity_law_matches_the_import_line_at_drive_and_compand_0)
{
    using namespace lynx;
    // Drive / Compand 0, no Random: every input velocity maps as the .als import wrote it into the notes (bit for bit)
    for (const int mode : { 0, 1, 2 })
        for (const auto& [lowest, range, low, high] : { std::array<int, 4> { 1, 127, 1, 127 }, std::array<int, 4> { 20, 60, 33, 95 },
                                                        std::array<int, 4> { 64, 0, 10, 120 }, std::array<int, 4> { 1, 127, 110, 20 } })
        {
            VelocityFx fx;
            fx.on = true;
            fx.mode = mode;
            fx.lowest = lowest;
            fx.range = range;
            fx.outLow = low;
            fx.outHi = high;
            alsdev::NoteEffect e;
            e.kind = alsdev::NoteEffect::Kind::velocity;
            e.mode = mode;
            e.lowest = lowest;
            e.range = range;
            e.outLow = low;
            e.outHigh = high;
            for (int v = 1; v <= 127; ++v)
            {
                float vel = (float) v / 127.0f;
                std::uint32_t rng = 1;
                const bool plays = velfx::map (fx, vel, rng);
                const auto baked = alsdev::applyNoteEffect (e, { 60, (float) v / 127.0f, 1.0 });
                CHECK (plays == ! baked.empty());
                if (plays && ! baked.empty())
                    CHECK (vel == baked.front().velocity);
            }
        }
    // the default slot changes nothing
    VelocityFx fx;
    fx.on = true;
    for (int v = 1; v <= 127; ++v)
    {
        float vel = (float) v / 127.0f;
        std::uint32_t rng = 1;
        CHECK (velfx::map (fx, vel, rng) && vel == (float) v / 127.0f);
    }
    // Drive above 0 bows the line up (louder notes), below 0 down; Compand below 0 pulls towards the middle; all keep the ends
    fx.drive = 0.5f;
    CHECK (velfx::curve (fx, 0.5) > 0.5 && velfx::curve (fx, 0.0) == 0.0 && velfx::curve (fx, 1.0) == 1.0);
    fx.drive = -0.5f;
    CHECK (velfx::curve (fx, 0.5) < 0.5);
    fx.drive = 0.0f;
    fx.compand = -0.5f;
    CHECK (velfx::curve (fx, 0.25) > 0.25 && velfx::curve (fx, 0.75) < 0.75 && velfx::curve (fx, 0.5) == 0.5);
    fx.compand = 0.5f;
    CHECK (velfx::curve (fx, 0.25) < 0.25 && velfx::curve (fx, 0.75) > 0.75);
    // Random: ± up to Random steps, the same stream from the same seed
    fx.compand = 0.0f;
    fx.random = 30.0f;
    std::uint32_t a = velfx::seedFor (7u, 0), b = velfx::seedFor (7u, 0);
    bool moved = false;
    for (int i = 0; i < 200; ++i)
    {
        float x = 64.0f / 127.0f, y = x;
        velfx::map (fx, x, a);
        velfx::map (fx, y, b);
        CHECK (x == y && std::abs (x * 127.0f - 64.0f) <= 30.001f);
        moved = moved || std::abs (x * 127.0f - 64.0f) > 1.0f;
    }
    CHECK (moved && velfx::seedFor (7u, 0) != velfx::seedFor (7u, 1));
}

TEST (follow191kc_velocity_slot_plays_live_on_song_and_live_notes)
{
    using namespace lynx;
    using namespace follow191kc;
    auto song = synthSong ({ 0.2f, 0.5f, 0.9f, 1.0f });
    const auto plain = renderSong (song, 4 * 24000);
    // absent and "on = false" are the same song
    auto off = song;
    off.channels[0].velocityFx.on = false;
    off.channels[0].velocityFx.drive = 0.7f;
    CHECK (fnv (renderSong (off, 4 * 24000)) == fnv (plain));
    // Fixed at Out Hi 127: every note as loud as the velocity-1.0 one
    auto fixed = song;
    fixed.channels[0].velocityFx.on = true;
    fixed.channels[0].velocityFx.mode = 2;
    const auto peaks = notePeaks (renderSong (fixed, 4 * 24000)), before = notePeaks (plain);
    CHECK (peaks.size() == 4 && before.size() == 4);
    CHECK (before[0] < before[3] * 0.9 && std::abs (peaks[0] - before[3]) < 0.02 * before[3] && std::abs (peaks[2] - before[3]) < 0.02 * before[3]);
    // switched off (Live's device switch): as without
    fixed.channels[0].velocityFx.enabled = false;
    CHECK (fnv (renderSong (fixed, 4 * 24000)) == fnv (plain));
    // Gate over 60 … 127: the first note (velocity 25) is not played
    auto gate = song;
    gate.channels[0].velocityFx = { true, true, 0.0f, 0.0f, 0.0f, 127, 1, 67, 60, 1, 0 };
    const auto gated = notePeaks (renderSong (gate, 4 * 24000));
    CHECK (gated[0] < 1e-4 && gated[1] > 0.01);
    // Release velocity only: the notes' velocities stay (this synth takes no release velocity: the same sound)
    auto release = song;
    release.channels[0].velocityFx = { true, true, 0.0f, 0.0f, 0.0f, 10, 1, 127, 1, 2, 1 };
    CHECK (fnv (renderSong (release, 4 * 24000)) == fnv (plain));
    // Random: a render plays the same notes each time, and other velocities than without it
    auto random = song;
    random.channels[0].velocityFx.on = true;
    random.channels[0].velocityFx.random = 40.0f;
    const auto r1 = renderSong (random, 4 * 24000), r2 = renderSong (random, 4 * 24000);
    CHECK (fnv (r1) == fnv (r2) && fnv (r1) != fnv (plain));
    // a live note (the typing keyboard, MIDI input, the Piano roll's preview) goes through the slot too
    const auto liveRender = [] (const Song& s) {
        auto state = RackState::build (s, nullptr, 48000.0);
        RackRenderer r;
        r.prepare (48000.0, 512);
        LiveEventQueue live;
        NoteEvent on;
        on.channel = 0;
        on.key = 60;
        on.velocity = 0.2f;
        live.push (on);
        std::vector<float> all, l (512), rr (512);
        for (int b = 0; b < 16; ++b)
        {
            r.process (state.get(), false, 0.0, 512, l.data(), rr.data(), b == 0 ? &live : nullptr);
            all.insert (all.end(), l.begin(), l.end());
        }
        return all;
    };
    auto loud = song;
    loud.patterns[0].notes.clear();
    auto quiet = loud;
    loud.channels[0].velocityFx.on = true;
    loud.channels[0].velocityFx.mode = 2;
    const auto pl = liveRender (loud), pq = liveRender (quiet);
    CHECK (rms (pq) > 1e-4 && rms (pl) > rms (pq) * 1.5);
}

TEST (follow191kc_als_velocity_goes_into_the_slot_at_revision_32)
{
    using namespace lynx;
    using als190cf::par;
    using als190cf::v;
    // Live's Velocity in front of a MIDI track's Simpler (Velocity Compression I of set 190ug s8); one note at velocity 100
    const auto velocity = [] (int id, const char* operation, int low, int high) {
        return "<MidiVelocity Id=\"" + std::to_string (id) + "\">" + als190cf::on() + par ("Drive", -0.03174603358) + par ("Compand", -0.4444444478)
               + par ("Random", 0.0) + par ("Mode", 0) + par ("Operation", std::string (operation)) + par ("MaxOut", high) + par ("MinOut", low)
               + par ("Range", 127) + par ("Lowest", 1) + "</MidiVelocity>";
    };
    const auto globals = v ("NumVoices", "5") + par ("PortamentoMode", 0) + v ("PlaybackMode", "0");
    const auto simpler = als190bq::simpler (globals, "<VolumeAndPan>" + par ("Volume", 0.0) + par ("Panorama", 0.0) + "</VolumeAndPan>");
    const auto clip = als190cf::keyTrack (0, 60, als175a::midiNote (0, 0.5, 100));
    const auto load = [&] (const std::string& devices, int rev) -> std::optional<Song> {
        xml::Document doc;
        if (! doc.parse (als190cf::set (devices + simpler, {}, clip)))
            return std::nullopt;
        FlpImportReport report;
        auto options = als175a::options (&report);
        options.common.channelRev = rev;
        std::string error;
        return importAlsXml (doc, options, &error);
    };
    const auto keysOf = [] (const Song& s) -> const ChannelDef* {
        for (const auto& c : s.channels)
            if (c.name == "Keys")
                return &c;
        return nullptr;
    };
    const auto velocityOf = [] (const Song& s) {
        for (const auto& p : s.patterns)
            for (const auto& n : p.notes)
                return n.velocity;
        return -1.0f;
    };
    const auto at28 = load (velocity (2, "2", 33, 95), 28), at32 = load (velocity (2, "2", 33, 95), 32);
    CHECK (at28 && at32 && keysOf (*at28) != nullptr && keysOf (*at32) != nullptr);
    if (! at28 || ! at32 || keysOf (*at28) == nullptr || keysOf (*at32) == nullptr)
        return;
    // 28: written into the notes as before (100 → 33 + 99/126 · 62); 32: the note keeps 100 and the slot holds Live's device
    CHECK (! keysOf (*at28)->velocityFx.on && std::abs (velocityOf (*at28) * 127.0f - (33.0f + 99.0f / 126.0f * 62.0f)) < 0.01f);
    const auto& fx = keysOf (*at32)->velocityFx;
    CHECK (fx.on && fx.enabled && std::abs (velocityOf (*at32) - 100.0f / 127.0f) < 1e-6f);
    CHECK (std::abs (fx.drive + 0.0317f) < 1e-3f && std::abs (fx.compand + 0.4444f) < 1e-3f && fx.outLow == 33 && fx.outHi == 95 && fx.lowest == 1
           && fx.range == 127 && fx.mode == 0 && fx.operation == 2);
    // Release velocity only: 28 left the device out (unsupported), 32 takes it into the slot
    const auto rel32 = load (velocity (2, "1", 33, 95), 32);
    CHECK (rel32 && keysOf (*rel32) != nullptr && keysOf (*rel32)->velocityFx.on && keysOf (*rel32)->velocityFx.operation == 1);
    // a second Velocity after it: the slot would play after both, so both are written into the notes, as at 28
    const auto twice = load (velocity (2, "2", 33, 95) + velocity (3, "0", 1, 64), 32), twice28 = load (velocity (2, "2", 33, 95) + velocity (3, "0", 1, 64), 28);
    CHECK (twice && twice28 && keysOf (*twice) != nullptr && ! keysOf (*twice)->velocityFx.on && velocityOf (*twice) == velocityOf (*twice28));
}

// (the project file, the 0.1.26 target and the older targets' lines need JUCE: src/Round191kCCheck.inc, in --selftest)
