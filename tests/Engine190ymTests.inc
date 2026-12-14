// Round 190ym (0.1.35 engine parity part 7, effects): Live's Drum Buss ceiling, Live's Saturator Waveshaper curve, Live's
// Utility gain beyond ±24 dB, and EffectSlot::engineRev 10 (190yf's D4: Ember's classic curve and Quell's per-band
// level maths on LYNX's own log2 / exp2).

namespace ym190
{
// a fresh effect of `slot` over `in` (stereo, the same on both sides) in blocks of 480 at 48 kHz; the left output
inline std::vector<float> render (const lynx::EffectSlot& slot, const std::vector<float>& in)
{
    auto fx = lynx::makeEffect (slot);
    fx->prepare (48000.0);
    std::vector<float> l = in, r = in;
    for (std::size_t at = 0; at < in.size(); at += 480)
    {
        const int n = (int) std::min<std::size_t> (480, in.size() - at);
        fx->process (l.data() + at, r.data() + at, n, slot.params, 120.0);
    }
    return l;
}
inline std::vector<float> drums (int n)
{
    // a kick-like decaying 60 Hz burst every 0.25 s and a 2 kHz tick, peak about 0.9
    std::vector<float> x ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const int t = i % 12000;
        const double env = std::exp (-t / 2400.0), tick = t < 96 ? std::exp (-t / 24.0) : 0.0;
        x[(std::size_t) i] = (float) (0.75 * env * std::sin (2.0 * 3.14159265358979323846 * 60.0 * t / 48000.0)
                                      + 0.15 * tick * std::sin (2.0 * 3.14159265358979323846 * 2000.0 * t / 48000.0));
    }
    return x;
}
inline double peakOf (const std::vector<float>& x, std::size_t from = 0)
{
    double m = 0.0;
    for (std::size_t i = from; i < x.size(); ++i)
        m = std::max (m, (double) std::abs (x[i]));
    return m;
}
} // namespace ym190

// Live's Drum Buss never goes over 0 dBFS (190ei e1: no case of 31 peaks over 1.0; LYNX's Anvil reached +16 dBFS at Drive
// 100 % Hard). The translator sets Anvil's hidden liveCeilingOn: a soft ceiling at 1.0 ahead of Transients. Anvil itself
// (and every project before) keeps it off.
TEST (engine190ym_drum_buss_ceiling)
{
    using namespace lynx;
    using als190cf::par;
    CHECK (makeEffectSlot (EffectKind::anvilBus).params[(std::size_t) anvil::liveCeilingOn] == 0.0f);
    const auto bus = als190cf::translate ("<DrumBuss>" + par ("DriveAmount", 1.0) + par ("DriveType", 2) + par ("CrunchAmount", 0.0) +
                                          par ("DampingFrequency", 20000.0) + par ("TransientShaping", 0.0) + par ("BoomAmount", 0.0) +
                                          par ("EnableCompression", 0) + par ("InputTrim", 1.0) + par ("OutputGain", 1.0) + par ("DryWet", 1.0) +
                                          "</DrumBuss>");
    CHECK (bus.has_value());
    if (! bus)
        return;
    CHECK (bus->slot.params[(std::size_t) anvil::liveCeilingOn] == 1.0f);
    const auto in = ym190::drums (96000);
    const auto on = ym190::peakOf (ym190::render (bus->slot, in), 4800);
    auto open = bus->slot;
    open.params[(std::size_t) anvil::liveCeilingOn] = 0.0f;
    const auto off = ym190::peakOf (ym190::render (open, in), 4800);
    std::printf ("  Drum Buss Hard 100 %%: peak %.3f with the ceiling, %.3f without\n", on, off);
    CHECK (on <= 1.05 && off > 1.2);
}

// Live's Saturator Waveshaper at its default Ws values (Drive 1, Lin 0.5, Curve 0.05, Damp / Depth / Period 0), fitted
// on live190cz x70 / x71 (rms error 0.00065): 0.49312 x + 0.99895 sin (0.314 x²), then Ember's DC blocker. Other Ws values
// keep the old approximation (noted).
TEST (engine190ym_saturator_waveshaper_curve)
{
    using namespace lynx;
    using als190cf::par;
    namespace em = mixsuite::ember;
    for (const float x : { -3.0f, -1.0f, -0.25f, 0.0f, 0.5f, 1.0f, 2.5f })
        CHECK (std::abs (em::liveCurveShape (5, x) - (0.49312f * x + 0.99895f * std::sin (0.314f * x * x))) < 1.0e-5f);
    const auto ws = [] (double curve) {
        return als190cf::translate ("<Saturator>" + par ("PreDrive", 6.0) + par ("PostDrive", 0.0) + par ("Type", 7) + par ("DryWet", 1.0) +
                                    par ("WsDrive", 1.0) + par ("WsLin", 0.5) + par ("WsCurve", curve) + par ("WsDamp", 0.0) + par ("WsDepth", 0.0) +
                                    par ("WsPeriod", 0.0) + "</Saturator>");
    };
    const auto plain = ws (0.05), other = ws (0.3);
    CHECK (plain.has_value() && other.has_value());
    if (! plain || ! other)
        return;
    CHECK (em::liveCurveIndex (plain->slot.params[(std::size_t) em::liveCurve]) == 5);
    CHECK (em::liveCurveIndex (other->slot.params[(std::size_t) em::liveCurve]) == 0);
}

// Live's Utility reaches +35 dB (Gain 56.23); LYNX's knob ±24 dB. The rest goes into Utility's hidden parameter 6 (set by
// the translator only; 0 = none, every project before): 190cz's +35 / −35 dB pairs around a Glue drive it as Live does.
TEST (engine190ym_utility_gain_beyond_24_db)
{
    using namespace lynx;
    using als190cf::par;
    CHECK (makeEffectSlot (EffectKind::utility).params[6] == 0.0f && utilityWideDb (0.0f) == 0.0f);
    const auto levelDb = [] (const EffectSlot& slot) {
        std::vector<float> in (9600, 0.001f);
        const auto out = ym190::render (slot, in);
        return 20.0 * std::log10 (std::abs ((double) out.back()) / 0.001);
    };
    for (const double db : { 35.0, 30.0, -35.0, 12.0 })
    {
        const auto u = als190cf::translate ("<StereoGain>" + par ("Gain", std::pow (10.0, db / 20.0)) + "</StereoGain>");
        CHECK (u.has_value());
        if (! u)
            continue;
        const auto got = levelDb (u->slot);
        std::printf ("  Live Utility %+.0f dB -> %+.3f dB\n", db, got);
        CHECK (std::abs (got - db) < 0.01);
        CHECK ((std::abs (db) <= 24.0) == (u->slot.params[6] == 0.0f));
        // the .als export reads the same gain back
        const auto back = alsdev::liveUtilityOf (u->slot);
        CHECK (back.has_value() && std::abs (20.0 * std::log10 (back->gain) - db) < 0.01);
    }
}

// EffectSlot::engineRev 10 (190yf's D4 through the plugin quality gate): Ember's classic engine runs its curve in float with
// LYNX's own log2 / exp2, Quell's bands their level / gain maths with core/FastMath.h; both stay within float rounding of
// revision 9, which renders as before (bit for bit, the old law).
TEST (engine190ym_revision_10_float_close)
{
    using namespace lynx;
    CHECK (makeEffectSlot (EffectKind::ember).engineRev >= 10); // (merge 190yt: 16 since 190yk)
    const auto in = ym190::drums (48000);
    for (const auto kind : { EffectKind::ember, EffectKind::quellDenoiser })
    {
        auto slot = makeEffectSlot (kind);
        if (kind == EffectKind::ember) // the Classic voicing (its curve is what revision 10 changes)
        {
            slot.params[(std::size_t) mixsuite::ember::voicing] = 1.0f;
            slot.params[(std::size_t) mixsuite::ember::classicDrive] = 0.8f;
        }
        auto old = slot;
        old.engineRev = 9;
        const auto a = ym190::render (old, in), b = ym190::render (slot, in), a2 = ym190::render (old, in);
        double err = 0.0, ref = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            err = std::max (err, (double) std::abs (a[i] - b[i]));
            ref = std::max (ref, (double) std::abs (a[i]));
        }
        std::printf ("  %s: revision 10 vs 9 at most %.2e (peak %.3f)\n", effectInfo (kind).name, err, ref);
        CHECK (a == a2);
        CHECK (ref > 0.01 && err < 1.0e-5 * ref); // (lab/emberlab: 5 styles × 4 drives at most 6.7e-7 of the peak, ESR −133 dB)
    }
}

// Round 190ym, revision 10: FL's Flush at play start on the stereo matrix plug-ins (no creation fade in a render) and the
// latencies FL's PDC compensates (Vintage Phaser's up-sampler); older slots keep their fade and report nothing
TEST (engine190ym_revision_10_flush_and_latency)
{
    using namespace lynx;
    for (const int rev : { 9, 10 })
    {
        auto slot = makeEffectSlot (EffectKind::stereoShaper);
        slot.engineRev = rev;
        auto fx = makeEffect (slot);
        fx->prepare (44100.0);
        fx->setPlaying (true);
        std::vector<float> l (256, 0.5f), r (256, 0.5f);
        fx->process (l.data(), r.data(), 256, slot.params, 120.0);
        if (rev >= 10)
            CHECK (std::abs (l[10] - 0.5f) < 1e-6f && std::abs (r[200] - 0.5f) < 1e-6f); // FL's render: full level at once
        else
            CHECK (std::abs (l[10]) < 0.05f); // the creation fade-in (0.001 per sample)

        auto vp = makeEffectSlot (EffectKind::vintagePhaser);
        vp.engineRev = rev;
        auto v = makeEffect (vp);
        v->prepare (44100.0);
        CHECK (v->latencySamples() == (rev >= 10 ? 44 : 0));

        // Gross Beat: 15 frames reported at revision 10, and held while the transport stands (the engine passes its
        // input straight through then; a play from stop starts on such a block): the selftest's sample-zero check
        auto gb = makeEffectSlot (EffectKind::grossBeat);
        gb.engineRev = rev;
        auto g = makeEffect (gb);
        g->prepare (44100.0);
        CHECK (g->latencySamples() == (rev >= 10 ? 15 : 0));
        std::vector<float> gl (64, 0.0f), gr (64, 0.0f);
        for (int block = 0; block < 2; ++block) // the song position does not move: stopped
        {
            std::fill (gl.begin(), gl.end(), 0.0f), std::fill (gr.begin(), gr.end(), 0.0f);
            if (block == 1)
                gl[0] = gr[0] = 1.0f;
            g->setSongPosition (0.0);
            g->process (gl.data(), gr.data(), 64, gb.params, 120.0);
        }
        const int at = (int) (std::max_element (gl.begin(), gl.end()) - gl.begin());
        CHECK (at == (rev >= 10 ? 15 : 0) && std::abs (gl[(std::size_t) at] - 1.0f) < 1e-6f);
    }
}

// Round 190ym (rea-transmitter/NOTES.md): FL's Transmitter levels run 0…12800 and its synced delays 1…768 ticks; a slot
// of revision < 10 keeps every knob over 0…10000
TEST (engine190ym_transmitter_fl_ranges)
{
    using namespace lynx::transmitter;
    CHECK (std::abs (paramFromRaw (transientLevel, 8743) - 8743.0f / 12800.0f) < 1e-6f);
    CHECK (std::abs (engineValue (sustainLevel, 8743)) < 0.01f); // FL's Default preset: 0 dB (LYNX read +7.6 dB)
    CHECK (std::abs (legacyEngineValue (sustainLevel, 0.8743f) - 7.64f) < 0.01f);
    CHECK (syncedText (144) == "3:0" && std::abs (engineValue (sDelaySynced, 144) - 16.0f * 143.0f / 767.0f) < 1e-5f);
    // the effect: a slot of revision 10 plays the FL law (a 0 dB level passes a sustained input at its level once the
    // detector settles), one of revision 9 the old one (+7.6 dB)
    double rms[2] {};
    for (const int rev : { 9, 10 })
    {
        auto slot = lynx::makeEffectSlot (lynx::EffectKind::transmitter);
        slot.engineRev = rev;
        for (int k : { (int) transientEffect, (int) sustainEffect })
            slot.params[(std::size_t) k] = paramFromRaw (k, off);
        slot.params[transientLevel] = slot.params[sustainLevel] = rev >= 10 ? paramFromRaw (transientLevel, 8743) : 0.8743f;
        auto fx = lynx::makeEffect (slot);
        fx->prepare (44100.0);
        std::vector<float> l (44100), r;
        for (int i = 0; i < 44100; ++i)
            l[(std::size_t) i] = 0.25f * (float) std::sin (2.0 * 3.14159265358979323846 * 220.0 * i / 44100.0);
        r = l;
        for (int at = 0; at < 44100; at += 512)
            fx->process (l.data() + at, r.data() + at, std::min (512, 44100 - at), slot.params, 120.0);
        double e = 0;
        for (int i = 22050; i < 44100; ++i)
            e += (double) l[(std::size_t) i] * l[(std::size_t) i];
        rms[rev - 9] = 10.0 * std::log10 (e / 22050.0 / (0.25 * 0.25 / 2.0));
    }
    CHECK (std::abs (rms[1]) < 0.5 && std::abs (rms[0] - 7.64) < 0.5);
}
