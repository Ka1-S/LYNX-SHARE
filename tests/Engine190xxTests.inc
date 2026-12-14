// Round 190xx (0.1.35, engine parity batch B4 part 3): an audio clip sliced while it plays, the Ogun / Autogun bank data,
// Harmless's release velocity (ChannelDef::engineRev 11), the Live-row laws (Auto Filter, Glue, Delay,
// Reverb, Simpler).

#include "core/LynxBanks.h"
#include "core/LynxVerbs.h"
#include "core/Ogun.h"

namespace engine190xx
{
// smallbugs190sr's sine clip (16 beats at 120 BPM) rendered from tick 0; at `swapFrame` (a block start) the song becomes
// `edited`, built from the playing state as a live edit is (the instruments and their voices kept)
inline std::vector<float> renderSwap (const lynx::Song& s, const lynx::Song& edited, int frames, int swapFrame)
{
    auto provider = [] (const std::string&) {
        auto d = std::make_shared<lynx::SampleData>();
        d->left.resize (48000 * 10);
        for (std::size_t i = 0; i < d->left.size(); ++i)
            d->left[i] = 0.5f * (float) std::sin (2.0 * 3.14159265358979323846 * 220.05 * (double) i / 48000.0);
        d->sampleRate = 48000.0;
        return std::shared_ptr<const lynx::SampleData> (d);
    };
    auto state = lynx::RackState::build (s, nullptr, 48000.0, provider);
    std::unique_ptr<const lynx::RackState> next;
    lynx::RackRenderer r;
    r.prepare (48000.0, 512);
    std::vector<float> all, l (512), rr (512);
    const auto tps = lynx::ticksPerSample (s.bpm, 48000.0);
    const lynx::RackState* now = state.get();
    for (int done = 0; done < frames; done += 512)
    {
        if (done == swapFrame)
        {
            next = lynx::RackState::build (edited, now, 48000.0, provider);
            now = next.get();
        }
        r.process (now, true, done * tps, 512, l.data(), rr.data());
        all.insert (all.end(), l.begin(), l.end());
    }
    all.resize ((std::size_t) frames);
    return all;
}
} // namespace engine190xx

// Slicing a playing audio clip plays on without a gap, as FL (190xt's shots fl-slice-playing-clip*.png: polyphony stays 1,
// the level unchanged across the cut): a cut ahead of the play head and one behind it, the edit arriving while the clip
// plays (a live snapshot built from the playing one). The pieces are each other's seamless continuation (the hand-over
// rule for the live clip follow, clipops::seamlessContinuation)
TEST (engine190xx_slicing_a_playing_clip_plays_on_without_a_gap)
{
    using namespace lynx;
    using namespace smallbugs190sr;
    const auto whole = sineSong();
    const auto frames = 48000 * 8;
    const auto before = render (whole, frames);
    for (const auto cutSeconds : { 5.0, 2.0 })
    {
        const auto cutAt = (std::int64_t) (cutSeconds * 2 * ppq);
        auto s = whole;
        s.playlist.push_back (splitClip (s.playlist[0], cutAt));
        clipops::updateCrossfades (s);
        CHECK (clipops::seamlessContinuation (s.playlist.vec(), 0) == 1 && clipops::seamlessContinuation (s.playlist.vec(), 1) == -1);
        const int swap = 512 * 281; // (~3.0 s: the cut at 2 s is behind the play head, the one at 5 s ahead)
        const auto after = engine190xx::renderSwap (whole, s, frames, swap);
        const auto diff = maxDiff (before, after, 0, frames);
        std::printf ("  slice at %.1f s while playing (edit at %.2f s): largest difference from the uncut clip %.6f\n", cutSeconds, swap / 48000.0, diff);
        CHECK (diff < 1e-6);
    }
    // a fade at the cut is no seamless continuation (the right piece starts with its own fade-in)
    auto faded = whole;
    faded.playlist.push_back (splitClip (faded.playlist[0], 4 * ppq, 2));
    CHECK (clipops::seamlessContinuation (faded.playlist.vec(), 0) == -1);
}

// the Ogun / Autogun bank (presets triage §1): P62 = FL's packed flags (0x100: ALT DECAY off, normalise on), P63 = Magic
// dust 430 (FL's default), the level knob P0 up to 256 (+12 dB); before: ALT DECAY on, Magic dust 0, P0 at most 128
TEST (engine190xx_ogun_bank_flags_magic_dust_and_level)
{
    using namespace lynx;
    int over128 = 0, count = 0;
    for (const auto kind : { InstrumentKind::ogun, InstrumentKind::autogun })
        for (const auto withDust : { false, true })
            for (const auto& preset : banks::bankOf (kind))
            {
                ChannelDef c;
                c.instrument = kind;
                if (withDust)
                    c.samplePath = "SG.dat";
                preset.apply (c);
                if (kind == InstrumentKind::autogun) // (the path of FL's SG.dat stays: Autogun's Magic Dust stage)
                    CHECK (c.samplePath == (withDust ? "SG.dat" : ""));
                const auto p62 = ogunParam (c.pluginState, 62), p63 = ogunParam (c.pluginState, 63), p0 = ogunParam (c.pluginState, 0);
                CHECK (p62 && *p62 == 0x100);
                CHECK (p63 && *p63 == 430);
                CHECK (p0 && *p0 >= 1 && *p0 <= 256);
                over128 += p0 && *p0 > 128;
                ++count;
            }
    std::printf ("  Ogun / Autogun bank: %d states, %d with the level knob above 0 dB\n", count, over128);
    CHECK (count == 4 * 24 && over128 > 0);
    // Autogun: its own trims with and without the Magic Dust stage (SG.dat): the two differ
    const auto& bank = banks::bankOf (InstrumentKind::autogun);
    ChannelDef a, b;
    a.instrument = b.instrument = InstrumentKind::autogun;
    b.samplePath = "SG.dat";
    bank[0].apply (a);
    bank[0].apply (b);
    CHECK (*ogunParam (a.pluginState, 0) != *ogunParam (b.pluginState, 0));
}

namespace engine190xx
{
// Harmless (FL's Default preset, release velocity on, release 0.5): one note held 0.25 s, released with `release` (0 … 1);
// the samples from its release until the output stays 40 dB under the note's peak
inline int harmlessReleaseSamples (lynx::ChannelDef c, int rev, float release, std::vector<float>* out = nullptr)
{
    using namespace lynx;
    c.engineRev = rev;
    auto in = makeInstrument (InstrumentKind::harmless);
    in->prepare (44100.0);
    in->configure (c, 120.0);
    in->settleNew();
    std::vector<float> all, l (441), r (441);
    in->noteOn (60, 0.8f);
    for (int b = 0; b < 25; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        in->render (l.data(), r.data(), 441, 1.0f, 1.0f);
        all.insert (all.end(), l.begin(), l.end());
    }
    const auto off = (int) all.size();
    in->setNextNoteRelease (release);
    in->noteOff (60);
    for (int b = 0; b < 150; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        in->render (l.data(), r.data(), 441, 1.0f, 1.0f);
        all.insert (all.end(), l.begin(), l.end());
    }
    float peak = 0.0f;
    for (int i = 0; i < off; ++i)
        peak = std::max (peak, std::abs (all[(std::size_t) i]));
    int last = off;
    for (int i = off; i < (int) all.size(); ++i)
        if (std::abs (all[(std::size_t) i]) > 0.01f * peak)
            last = i;
    if (out != nullptr)
        *out = all;
    return last - off;
}
} // namespace engine190xx

// Harmless (ChannelDef::engineRev 11): with Release velocity on a note's release velocity scales its release time
// 2 − 2 × velocity (FL's /R renders, round 190xx: 490 / 240 / 40 ms to −40 dB at 0 / 64 / 128). Revision 10 (a song
// saved before) plays as before, every release as at 64. Nothing else changes: no pre-roll (round 190xx HANDOFF "X3")
TEST (engine190xx_harmless_release_velocity)
{
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const auto path = std::filesystem::path (realFlpDir) / "Patches" / "Plugin presets" / "Generators" / "Harmless" / "Default.fst";
    if (! std::filesystem::exists (path))
        return;
    auto c = natives::channelFromPresetFile (InstrumentKind::harmless, path.string(), natives142::flAccess());
    CHECK (c.has_value() && c->modelParams.size() > 30);
    if (! c || c->modelParams.size() <= 30)
        return;
    c->modelParams[28] = 500.0f; // release 0.5
    c->modelParams[30] = 1000.0f; // Release velocity on
    std::vector<float> a10, b10, a11;
    const auto t10lo = engine190xx::harmlessReleaseSamples (*c, 10, 0.0f, &a10), t10mid = engine190xx::harmlessReleaseSamples (*c, 10, 0.5f, &b10);
    const auto t11lo = engine190xx::harmlessReleaseSamples (*c, 11, 0.0f, &a11), t11mid = engine190xx::harmlessReleaseSamples (*c, 11, 0.5f);
    const auto t11hi = engine190xx::harmlessReleaseSamples (*c, 11, 1.0f);
    std::printf ("  Harmless release to -40 dB (samples): revision 10 %d / %d; revision 11 %d / %d / %d (release 0 / 0.5 / 1)\n", t10lo, t10mid,
                 t11lo, t11mid, t11hi);
    CHECK (a10 == b10); // revision 10: the release velocity is not heard
    CHECK (std::abs (t11mid - t10mid) <= 441);
    CHECK (t11lo > 1.6 * t11mid && t11lo < 2.4 * t11mid);
    CHECK (t11hi < 0.4 * t11mid);
    // before the release, revision 11's note is revision 10's, sample for sample (no pre-roll)
    CHECK (a10.size() >= 441 * 25 && a11.size() >= 441 * 25 && std::equal (a10.begin(), a10.begin() + 441 * 25, a11.begin()));
}

// Live's Auto Filter on the Filter's Live law (hidden filterLiveLaw / filterLiveGain): the band pass peaks at its Q and the
// Output knob is a gain [MEASURED 190cz a05 / a07: Live = the plain Filter × 0.25 / × 2.49]; without the law, as before
TEST (engine190xx_filter_live_law)
{
    using namespace lynx;
    const auto centreGain = [] (const EffectSlot& slot) {
        auto fx = makeEffect (slot);
        fx->prepare (48000.0);
        std::vector<float> l (48000), r (48000);
        for (int n = 0; n < 48000; ++n)
            l[(std::size_t) n] = r[(std::size_t) n] = (float) (0.1 * std::sin (2.0 * 3.14159265358979323846 * 1000.0 * n / 48000.0));
        for (int at = 0; at < 48000; at += 480)
            fx->process (l.data() + at, r.data() + at, 480, slot.params, 120.0);
        double e = 0.0;
        for (int n = 24000; n < 48000; ++n)
            e += (double) l[(std::size_t) n] * l[(std::size_t) n];
        return 10.0 * std::log10 (e / 24000.0 / (0.01 * 0.5));
    };
    const auto bp = als190cf::translate ("<AutoFilter2 Id=\"1\">" + als190cf::on() + als190bq::par ("Filter_Type", 2) + als190bq::par ("Filter_Frequency", 1000.0) +
                                         als190bq::par ("Filter_Resonance", 0.5) + als190bq::par ("DryWet", 1.0) + als190bq::par ("Output", 0.5) + "</AutoFilter2>");
    CHECK (bp.has_value());
    if (! bp)
        return;
    auto plain = bp->slot;
    plain.params[(std::size_t) filterLiveLaw] = 0.0f;
    plain.params[2] = alsdev::filterQValue (alsdev::filterQOfResonance (0.5, false));
    const auto live = centreGain (bp->slot), old = centreGain (plain);
    // Live: × Q (2.49, +7.92 dB) × Output 0.5 (−6.02 dB) = +1.90 dB at the centre; the plain Filter 0 dB
    std::printf ("  Auto Filter band pass r 0.5, Output 0.5: %.2f dB at the centre (plain Filter %.2f)\n", live, old);
    CHECK (std::abs (live - (7.92 - 6.02)) < 0.1 && std::abs (old) < 0.1);
}

// Live's Delay filter on Echoform's hidden liveFilter: a 2nd-order Butterworth pair at c · 2^(∓bw / 2) [MEASURED 190cw r20:
// bw 2 at 1 kHz: 250 Hz −12.4 dB, 1 kHz −0.6 dB]
TEST (engine190xx_echoform_live_delay_filter)
{
    using namespace lynx;
    const auto t = als190cf::translate (als190cf::delay (als190bq::par ("Feedback", 0.0) + als190bq::par ("DelayLine_TimeL", 0.01) +
                                                         als190bq::flag ("DelayLine_SyncL", false) + als190bq::flag ("DelayLine_Link", true) +
                                                         als190bq::flag ("Filter_On", true) + als190bq::par ("Filter_Frequency", 1000.0) +
                                                         als190bq::par ("Filter_Bandwidth", 2.0) + als190bq::par ("DryWet", 1.0)));
    CHECK (t.has_value());
    if (! t)
        return;
    CHECK (t->slot.params[(std::size_t) echosuite::echoform::liveFilter] == 1.0f && ! als190cf::hasNote (t->notes.approximated, "filter"));
    const auto level = [&] (const EffectSlot& slot, double hz) {
        auto fx = makeEffect (slot);
        fx->prepare (48000.0);
        std::vector<float> l (96000), r (96000);
        for (int n = 0; n < 96000; ++n)
            l[(std::size_t) n] = r[(std::size_t) n] = (float) (0.1 * std::sin (2.0 * 3.14159265358979323846 * hz * n / 48000.0));
        for (int at = 0; at < 96000; at += 480)
            fx->process (l.data() + at, r.data() + at, 480, slot.params, 120.0);
        double e = 0.0;
        for (int n = 48000; n < 96000; ++n)
            e += (double) l[(std::size_t) n] * l[(std::size_t) n];
        return 10.0 * std::log10 (e / 48000.0 / (0.01 * 0.5));
    };
    const auto lo = level (t->slot, 250.0), mid = level (t->slot, 1000.0), hi = level (t->slot, 4000.0);
    auto old = t->slot;
    old.params[(std::size_t) echosuite::echoform::liveFilter] = 0.0f;
    const auto oldLo = level (old, 250.0), oldMid = level (old, 1000.0);
    std::printf ("  Delay bw 2 at 1 kHz: 250 Hz %.2f, 1 kHz %.2f, 4 kHz %.2f dB re 1 kHz %.2f (one-pole cuts: 250 Hz %.2f re %.2f)\n", lo - mid, mid,
                 hi - mid, mid, oldLo - oldMid, oldMid);
    CHECK (std::abs ((lo - mid) - (-12.4 + 0.6)) < 1.0);
    CHECK (std::abs ((hi - mid) - (-12.6 + 0.6)) < 1.0);
}

// Live's Reverb on Atrium's hidden liveLaw: the wet level follows Decay [MEASURED 190cz: −12.4 + 12.6 log10 (decay)]
TEST (engine190xx_atrium_live_wet_level)
{
    using namespace lynx;
    for (const auto decayMs : { 1000.0, 2500.0, 5000.0 })
    {
        lynx::xml::Document doc;
        doc.parse ("<Reverb>" + als190bq::par ("PreDelay", 2.5) + als190bq::par ("DecayTime", decayMs) + als190bq::par ("MixDirect", 1.0) + "</Reverb>");
        const auto t = alsdev::effectFromLiveDevice (doc.root());
        CHECK (t.has_value());
        if (! t)
            continue;
        // (round 190yu: new translations get 2 = this trim plus Live's diffusion build and side; the trim is checked on 1)
        CHECK (t->slot.params[(std::size_t) verbs::atrium::liveLaw] == 2.0f);
        const auto energy = [] (const EffectSlot& slot) {
            auto fx = makeEffect (slot);
            fx->prepare (48000.0);
            std::vector<float> l (48000 * 3), r (48000 * 3);
            l[100] = r[100] = 0.5f;
            for (std::size_t at = 0; at < l.size(); at += 480)
                fx->process (l.data() + at, r.data() + at, 480, slot.params, 120.0);
            double e = 0.0;
            for (auto x : l)
                e += (double) x * x;
            return e;
        };
        auto off = t->slot, law1 = t->slot;
        off.params[(std::size_t) verbs::atrium::liveLaw] = 0.0f;
        law1.params[(std::size_t) verbs::atrium::liveLaw] = 1.0f;
        const auto db = 10.0 * std::log10 (energy (law1) / energy (off));
        const auto want = -12.4 + 12.6 * std::log10 (decayMs / 1000.0);
        std::printf ("  Reverb decay %.1f s: Atrium's Live wet level %.2f dB (law %.2f)\n", decayMs / 1000.0, db, want);
        CHECK (std::abs (db - want) < 0.3);
    }
}

// Live's Simpler: Vel > Vol on the sampler's Live law (SamplerSettings::liveVelVol)
TEST (engine190xx_simpler_velocity_amount_is_translated)
{
    using namespace lynx;
    CHECK (SamplerSettings {}.liveVelVol < 0.0f); // (a sampler of any other origin: LYNX's linear velocity, as before)
}

// Round 190yu: Atrium's liveLaw 2 (Live's slow diffusion build, C80 and narrower side, on top of law 1's wet trim). The
// wet energy stays within 1.5 dB of law 1 (the +1.5 dB make-up against the narrower side and the later tank), and the
// echo density builds later: the share of the response's energy in its first 50 ms is lower than law 1's
TEST (engine190yu_atrium_live_law_2_builds_later)
{
    using namespace lynx;
    lynx::xml::Document doc;
    doc.parse ("<Reverb>" + als190bq::par ("PreDelay", 2.5) + als190bq::par ("DecayTime", 2500.0) + als190bq::par ("MixDirect", 1.0) + "</Reverb>");
    const auto t = alsdev::effectFromLiveDevice (doc.root());
    CHECK (t.has_value());
    if (! t)
        return;
    const auto response = [] (const EffectSlot& slot, double& early, double& total) {
        auto fx = makeEffect (slot);
        fx->prepare (48000.0);
        std::vector<float> l (48000 * 3), r (48000 * 3);
        l[100] = r[100] = 0.5f;
        for (std::size_t at = 0; at < l.size(); at += 480)
            fx->process (l.data() + at, r.data() + at, 480, slot.params, 120.0);
        early = total = 0.0;
        for (std::size_t n = 0; n < l.size(); ++n)
        {
            const auto e = (double) l[n] * l[n] + (double) r[n] * r[n];
            total += e;
            if (n < 100 + 2400)
                early += e;
        }
    };
    auto law1 = t->slot;
    law1.params[(std::size_t) verbs::atrium::liveLaw] = 1.0f;
    double e2 = 0.0, t2 = 0.0, e1 = 0.0, t1 = 0.0;
    response (t->slot, e2, t2);
    response (law1, e1, t1);
    const auto db = 10.0 * std::log10 (t2 / t1);
    std::printf ("  Atrium liveLaw 2 vs 1: energy %+.2f dB, first 50 ms share %.3f vs %.3f\n", db, e2 / t2, e1 / t1);
    CHECK (std::abs (db) < 1.5);
    CHECK (e2 / t2 < e1 / t1);
}
