// --- round 191h-B (0.1.35 leftover formats: modules, LMMS, GarageBand .band, older-LYNX copies) ---

// G-modules 903e64: an IT file OpenMPT saved plays at OpenMPT's level (mix-levels mode "PMM.", sample pre-amp mv / "SPA.",
// global volume gv / "DGV."); libxmp (the import's 0.25 per side at the centre) ignored the mode and the pre-amp.
namespace formats191hb
{
// formats190zzb::itLoopFile with header fields and OpenMPT song extensions ("STPM" + reversed ids, 16-bit sizes)
inline std::vector<std::uint8_t> itMixFile (int cwt, int mv, int gv, bool omptTag, std::vector<std::pair<std::string, std::uint32_t>> chunks)
{
    auto b = formats190zzb::itLoopFile (cwt);
    b[0x30] = (std::uint8_t) gv;
    b[0x31] = (std::uint8_t) mv;
    if (omptTag)
        std::memcpy (b.data() + 0x3C, "OMPT", 4);
    if (! chunks.empty())
    {
        tracker190nw::putText (b, "STPM", 4);
        for (const auto& [id, value] : chunks)
        {
            for (int k = 3; k >= 0; --k)
                b.push_back ((std::uint8_t) id[(std::size_t) k]);
            tracker190nw::put16le (b, 4);
            tracker190nw::put32le (b, value);
        }
    }
    return b;
}
inline float gainOf (const std::vector<std::uint8_t>& file)
{
    const auto in = tracker190nw::importOf (file);
    return in.song.has_value() && ! in.song->channels.empty() ? in.song->channels[0].sampler.gainDb : -100.0f;
}
} // namespace formats191hb

TEST (formats191hb_openmpt_it_mix_levels)
{
    using namespace lynx;
    using namespace formats191hb;
    // an Impulse Tracker file and an XM / MOD: no OpenMPT law
    const auto it214 = itMixFile (0x0214, 48, 128, false, {});
    CHECK (! openMptMixLevel (it214.data(), it214.size(), 2).openMpt);
    const auto base = gainOf (it214);
    CHECK (base > -100.0f);
    // OpenMPT compatibility export (no "OMPT" tag, no chunks): Compatible, pre-amp mv → mv / 256 per side: 48 / 64 = −2.50 dB
    {
        const auto f = itMixFile (0x5119, 48, 128, false, {});
        const auto m = openMptMixLevel (f.data(), f.size(), 2);
        CHECK (m.openMpt && m.mode == 4 && m.preAmp == 48 && std::abs (m.gainDb - 20.0 * std::log10 (48.0 / 64.0)) < 1.0e-9);
        CHECK (std::abs (gainOf (f) - base - (float) m.gainDb) < 1.0e-4f);
    }
    // alonely.it's fields (OpenMPT 1.19, "OMPT", PMM. Compatible, SPA. 165 past the header's 128): +8.23 dB (measured −8.54)
    {
        const auto f = itMixFile (0x5119, 128, 128, true, { { "C...", 4 }, { "PMM.", 4 }, { "SPA.", 165 }, { "DGV.", 256 } });
        const auto m = openMptMixLevel (f.data(), f.size(), 4);
        CHECK (m.mode == 4 && m.preAmp == 165 && m.globalVolume == 256 && std::abs (m.gainDb - 20.0 * std::log10 (165.0 / 64.0)) < 1.0e-9);
        const auto in = tracker190nw::importOf (f);
        CHECK (in.song.has_value() && in.song->channels.size() == 1);
        CHECK (std::abs (in.song->channels[0].sampler.gainDb - base - (float) m.gainDb) < 1.0e-4f);
        bool said = false;
        for (const auto& [what, n] : in.report.converted)
            said = said || what.find ("Module level as OpenMPT mixes it (mix levels Compatible, pre-amp 165): +8.2 dB") != std::string::npos;
        CHECK (said);
    }
    // ants_journey.it's (marker 0x0888, PMM. 1.17RC3, SPA. 110, gv 90 / DGV. 180): pre-amp / 128 → +10.72 dB (measured −11.16),
    // "approximated" (RC3's soft panning is not reproduced)
    {
        const auto f = itMixFile (0x0888, 110, 90, false, { { "C...", 8 }, { "PMM.", 3 }, { "SPA.", 110 }, { "DGV.", 180 } });
        const auto m = openMptMixLevel (f.data(), f.size(), 2);
        CHECK (m.mode == 3 && m.channels == 8 && std::abs (m.gainDb - 20.0 * std::log10 (110.0 / 32.0)) < 1.0e-9);
        const auto in = tracker190nw::importOf (f);
        CHECK (in.song.has_value() && ! in.report.approximated.empty());
    }
    // 82730-dawn.it's (0x0888, PMM. 1.17RC2, 17 channels, SPA. 100): pre-amp / (4 · 160) → −4.08 dB (measured +4.12);
    // the channel count is the larger of libxmp's and the "C..." chunk's
    {
        const auto f = itMixFile (0x0888, 100, 60, false, { { "C...", 17 }, { "PMM.", 2 }, { "SPA.", 100 }, { "DGV.", 120 } });
        const auto m = openMptMixLevel (f.data(), f.size(), 2);
        CHECK (m.mode == 2 && m.channels == 17 && std::abs (m.gainDb - 20.0 * std::log10 (100.0 / 160.0)) < 1.0e-9);
        // Original with few channels: T = 96 (two channels)
        const auto g = itMixFile (0x5116, 48, 128, true, {});
        const auto o = openMptMixLevel (g.data(), g.size(), 2);
        CHECK (o.mode == 0 && std::abs (o.gainDb - 20.0 * std::log10 (48.0 / 96.0)) < 1.0e-9);
    }
}

// G-lmms b3400d: the next LADSPA effects of LMMS 1.2.2's bundled projects on LYNX natives
namespace formats191hb
{
inline std::string ladspa (const char* plugin, const char* file, const std::string& ports, const char* on = "1")
{
    return std::string (R"(<effect name="ladspaeffect" on=")") + on + R"(" wet="1"><ladspacontrols ports="9">)" + ports + R"(</ladspacontrols><key><attribute name="file" value=")"
           + file + R"("/><attribute name="plugin" value=")" + plugin + R"("/></key></effect>)";
}
inline std::string chain (const std::vector<std::string>& effects)
{
    std::string fx;
    for (const auto& e : effects)
        fx += e;
    return R"(<fxmixer><fxchannel num="0" name="Master" volume="1"><fxchain enabled="1" numofeffects=")" + std::to_string (effects.size()) + R"(">)" + fx
           + "</fxchain></fxchannel></fxmixer>";
}
} // namespace formats191hb

TEST (formats191hb_lmms_caps_eq_fitted_on_parametric_eq)
{
    using namespace lynx;
    // flat: 0 dB at every band's centre (the trims), the parallel band-passes' ripple between the low bands (−1.7 dB at most
    // from 40 Hz up), and the fit stays within 2 dB of that curve
    {
        std::array<double, 10> flat {};
        for (const auto f : { 31.25, 125.0, 1000.0, 8000.0, 16000.0 })
            CHECK (std::abs (lmms::capsEqResponseDb (flat, 44100.0, f)) < 0.01);
        for (const auto f : { 40.0, 90.0, 180.0, 11000.0, 15000.0 })
            CHECK (std::abs (lmms::capsEqResponseDb (flat, 44100.0, f)) < 1.8);
        double rms = 0.0, worst = 0.0;
        lmms::capsEqOnParametricEq (flat, &rms, &worst);
        std::printf ("  caps Eq fit, flat: rms %.2f dB, worst %.2f dB\n", rms, worst);
        CHECK (rms < 1.0 && worst < 2.0);
    }
    // settings from the demos (Impulslogik-Zen, CapDan, Greippi: boosts, a mid scoop, a low cut by killed bands): the fit is
    // far closer than leaving the EQ out (its error is the curve itself)
    const std::vector<std::array<double, 10>> cases {
        { 0, 14.4, -8.64, -5.04, 0, 0, 0, 0, 8.64, 10.8 },
        { 0, 0, -16.56, -18, -18, -14.4, 14.4, 11.52, 5.76, 6.48 },
        { -47.97, -47.97, -47.97, -15.57, -20.25, -7.83, 0, -11.61, 0, 0 },
        { 0, 0, 0, 0, 0, -20.97, -14.85, 0.45, -14.76, -22.59 } };
    for (const auto& g : cases)
    {
        double rms = 0.0, worst = 0.0;
        const auto params = lmms::capsEqOnParametricEq (g, &rms, &worst);
        auto none = 0.0;
        for (int k = 0; k < 37; ++k)
        {
            const auto f = 31.25 * std::pow (2.0, 9.0 * k / 36.0);
            none += std::pow (std::max (-30.0, lmms::capsEqResponseDb (g, 44100.0, f)), 2.0);
        }
        none = std::sqrt (none / 37.0);
        std::printf ("  caps Eq fit: rms %.2f dB, worst %.2f dB (no EQ: %.2f dB rms)\n", rms, worst, none);
        CHECK (rms < 0.35 * none && rms < 3.0);
        // the slot's own response is what the fit measured
        const auto f = 1000.0;
        CHECK (std::isfinite (peq::responseDb (params, 44100.0, f)));
    }
    // the import: a Parametric EQ slot, "approximated", nothing dropped
    using namespace lmms190tx;
    std::string ports;
    for (int i = 1; i <= 10; ++i)
        ports += "<port0" + std::to_string (i) + R"( data=")" + std::to_string (i == 3 ? 6.0 : 0.0) + R"("/>)";
    const auto r = import (bytes (project (instrumentTrack ("Osc", tosc(), ""), R"(bpm="120")", formats191hb::chain ({ formats191hb::ladspa ("Eq", "caps", ports) }))));
    CHECK (r.song.has_value() && r.song->mixer[0].effects.size() == 1);
    if (r.song && ! r.song->mixer[0].effects.empty())
    {
        const auto& slot = r.song->mixer[0].effects[0];
        CHECK (slot.kind == EffectKind::parametricEq);
        CHECK (std::abs (peq::responseDb (slot.params, 44100.0, 125.0) - lmms::capsEqResponseDb ({ 0, 0, 6, 0, 0, 0, 0, 0, 0, 0 }, 44100.0, 125.0)) < 1.0);
    }
    CHECK (has (r.report.approximated, "LADSPA Eq (caps)") && ! has (r.report.droppedEffects, "Eq (caps)"));
}

TEST (formats191hb_lmms_single_para_sc4_delays_on_natives)
{
    using namespace lynx;
    using namespace lmms190tx;
    using formats191hb::ladspa;
    const auto mixer = formats191hb::chain ({
        ladspa ("singlePara", "single_para_1203", R"(<port00 data="5.5"/><port01 data="264.6"/><port02 data="2"/><port10 data="5.5"/><port11 data="264.6"/><port12 data="2"/>)"),
        ladspa ("sc4", "sc4_1882", R"(<port00 data="0"/><port01 data="47.82"/><port02 data="63.84"/><port03 data="-30"/><port04 data="4.3225"/><port05 data="3.24"/><port06 data="16.56"/>)"),
        ladspa ("VintageDelay", "calf", R"(<port04 data="120"/><port05 data="8"/><port06 data="4"/><port07 data="4"/><port08 data="0.5"/><port09 data="0.5"/><port010 data="1"/><port011 data="0"/><port012 data="1"/><port013 data="1"/>)"),
        ladspa ("tap_stereo_echo", "tap_echo", R"(<port00 data="250"/><port01 data="40"/><port02 data="250"/><port03 data="40"/><port04 data="-6"/><port05 data="-6"/><port06 data="0"/><port07 data="0"/>)"),
        ladspa ("fbdelay_1s", "cmt", R"(<port00 data="500"/><port01 data="0.4"/><port04 data="0.5"/>)"),
        ladspa ("Compressor", "calf", R"(<port05 data="1"/><port010 data="0.125"/><port011 data="4"/><port012 data="20"/><port013 data="250"/><port014 data="2"/><port015 data="2.828427125"/>)") });
    const auto r = import (bytes (project (instrumentTrack ("Osc", tosc(), ""), R"(bpm="120")", mixer)));
    CHECK (r.song.has_value());
    if (! r.song)
        return;
    const auto& fx = r.song->mixer[0].effects;
    // the cmt delay's balance 0.4 puts a Utility of −4.4 dB (1 − 0.4) in front of its Delay: 7 slots
    CHECK (fx.size() == 7);
    if (fx.size() != 7)
        return;
    // singlePara: the same peaking biquad (bandwidth 2 octaves at 264.6 Hz) — exact at 44.1 kHz
    {
        constexpr double pi = 3.14159265358979323846;
        const auto w0 = 2.0 * pi * 264.6 / 44100.0, a = std::pow (10.0, 5.5 / 40.0);
        const auto g = std::sin (w0) * std::sinh (std::log (2.0) / 2.0 * 2.0 * w0 / std::sin (w0));
        auto worst = 0.0;
        for (const auto f : { 50.0, 120.0, 264.6, 600.0, 2000.0, 9000.0 })
        {
            const auto w = 2.0 * pi * f / 44100.0;
            const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
            const auto h = ((1.0 + g * a) + (-2.0 * std::cos (w0)) * z1 + (1.0 - g * a) * z2) / ((1.0 + g / a) + (-2.0 * std::cos (w0)) * z1 + (1.0 - g / a) * z2);
            worst = std::max (worst, std::abs (peq::responseDb (fx[0].params, 44100.0, f) - 20.0 * std::log10 (std::abs (h))));
        }
        CHECK (fx[0].kind == EffectKind::parametricEq && worst < 0.01);
    }
    // sc4: Crest (Clean), threshold −30 dB, ratio 4.32, knee 2 × 3.24 dB, makeup 16.56 dB
    {
        using namespace dyn::crest;
        const auto& p = fx[1].params;
        CHECK (fx[1].kind == EffectKind::crestCompressor && std::abs (thresholdDb (p[threshold]) + 30.0) < 0.01 && std::abs (ratioOf (p[ratio]) - 4.3225) < 0.01
               && std::abs (kneeDb (p[knee]) - 6.48) < 0.01 && std::abs (trimDb (p[output]) - 16.56) < 0.01 && std::abs (attackMs (p[attack]) - 47.82) < 0.05);
    }
    // VintageDelay: 4 of 8 subdivisions at 120 BPM = half a beat = LYNX's 1/8, ping-pong, feedback 0.5, amount 0.5
    CHECK (fx[2].kind == EffectKind::delay && (int) (fx[2].params[0] * 8.0f) == 1 && fx[2].params[3] == 1.0f && std::abs (fx[2].params[1] - 0.5f / 0.95f) < 1.0e-6f
           && std::abs (fx[2].params[2] - 0.5f) < 1.0e-6f);
    // TAP Stereo Echo: 250 ms at 120 BPM = half a beat; echo level −6 dB
    CHECK (fx[3].kind == EffectKind::delay && (int) (fx[3].params[0] * 8.0f) == 1 && std::abs (fx[3].params[2] - (float) std::pow (10.0, -6.0 / 20.0)) < 1.0e-6f);
    // cmt fbdelay_1s: 500 ms = one beat (1/4), Mix 0.4 / 0.6 after a Utility of 0.6
    CHECK (fx[4].kind == EffectKind::utility && std::abs (fx[4].params[0] * 48.0f - 24.0f - (float) (20.0 * std::log10 (0.6))) < 1.0e-3f);
    CHECK (fx[5].kind == EffectKind::delay && (int) (fx[5].params[0] * 8.0f) == 3 && std::abs (fx[5].params[2] - 0.4f / 0.6f) < 1.0e-6f);
    // calf Compressor: threshold 0.125 = −18.06 dB, ratio 4, makeup 2 = +6.02 dB
    {
        using namespace dyn::crest;
        const auto& p = fx[6].params;
        CHECK (fx[6].kind == EffectKind::crestCompressor && std::abs (thresholdDb (p[threshold]) + 18.0618) < 0.01 && std::abs (ratioOf (p[ratio]) - 4.0) < 0.01
               && std::abs (trimDb (p[output]) - 6.0206) < 0.01);
    }
    CHECK (has (r.report.converted, "singlePara") && has (r.report.approximated, "sc4") && has (r.report.approximated, "VintageDelay")
           && has (r.report.approximated, "tap_stereo_echo") && has (r.report.approximated, "delay (cmt)") && has (r.report.approximated, "Compressor (calf)"));
    CHECK (r.report.droppedEffects.empty());
}

// G-lmms 4e2063: LMMS Kicker's power-law sweep / level → LYNX Kick's exponential ones fitted over the first 400 ms; never
// worse than round 190tx's mapping (it starts from it), much better on the demos' default Kicker
TEST (formats191hb_lmms_kicker_fit)
{
    using namespace lynx;
    const auto def = lmms::kickerOnKick (150.0, 40.0, 440.0, 0.163, 0.06, false);
    std::printf ("  Kicker 150 → 40 Hz, 440 ms: sweep %.0f → %.0f cents, level %.2f → %.2f dB (max %.0f min %.0f Tp %.0f Ta %.0f)\n", def.sweepCentsBefore,
                 def.sweepCents, def.levelDbBefore, def.levelDb, def.maxHz, def.minHz, def.pitchDecayMs, def.ampDecayMs);
    CHECK (def.sweepCents < 0.5 * def.sweepCentsBefore && def.levelDb < 0.5 * def.levelDbBefore);
    for (const auto& k : std::vector<std::array<double, 5>> { { 150, 40, 5000, 0.163, 0.06 }, { 200, 50, 300, 0.2, 0.1 }, { 1000, 5, 151.5, 1, 0.052 }, { 230, 1000, 1330, 1, 1 } })
    {
        const auto fit = lmms::kickerOnKick (k[0], k[1], k[2], k[3], k[4], false);
        CHECK (fit.sweepCents <= fit.sweepCentsBefore + 1.0e-9 && fit.levelDb <= fit.levelDbBefore + 1.0e-9);
        CHECK (fit.maxHz >= fit.minHz && fit.minHz >= 20.0 && fit.maxHz <= 1000.0 && fit.pitchDecayMs >= 5.0 && fit.pitchDecayMs <= 1000.0
               && fit.ampDecayMs >= 20.0 && fit.ampDecayMs <= 4000.0);
    }
    // start and end from the note: one pitch, the level fitted
    const auto one = lmms::kickerOnKick (110.0, 110.0, 440.0, 0.163, 0.06, true);
    CHECK (one.maxHz == 110.0 && one.minHz == 110.0 && one.levelDb <= one.levelDbBefore);
}
