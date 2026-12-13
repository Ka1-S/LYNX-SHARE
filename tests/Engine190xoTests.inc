// Round 190xo (0.1.35, engine parity batch B4 part 1): the controls W1's audit never heard change the sound. Most need a
// context (a route, a mode, a performance: tools/ctlaudit.cpp's new --set / --keys / --offline ... options); these are the
// real bugs it found, each behind its engine revision where a saved song would change.

namespace engine190xo
{
inline double maxAbsDiff (const std::vector<float>& a, const std::vector<float>& b)
{
    double d = 0.0;
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i)
        d = std::max (d, (double) std::abs (a[i] - b[i]));
    return d;
}
// Braid: engine B on, with its own Mod envelope routed to its pitch
inline std::vector<double> braidLinkState (bool link)
{
    namespace b = lynx::braid;
    const auto& d = b::defaults();
    std::vector<double> s (d.begin(), d.end());
    s[(std::size_t) (b::engineBase (1) + b::eng::on)] = 1.0;
    s[(std::size_t) b::linkAmp] = link ? 1.0 : 0.0;
    // B's Mod envelope: a slow rise (A's stays the default), routed to B's pitch
    s[(std::size_t) (b::engineBase (1) + b::eng::modAttack)] = 0.8;
    s[(std::size_t) (b::engineBase (1) + b::eng::modPeak)] = 1.0;
    s[(std::size_t) (b::engineBase (1) + b::eng::modSustain)] = 1.0;
    s[(std::size_t) b::matrixIndex (b::tgt::perEngine + b::tgt::pitch, b::src::bModEnv)] = 0.25;
    return s;
}
inline std::vector<float> braidPlay (const std::vector<double>& s, int revision)
{
    lynx::braid::RefNote n;
    n.key = 60;
    n.release = 36000;
    return lynx::braid::renderReference (s, { n }, 48000.0, 48000, 256, 120.0, revision);
}
// Braid: A's LFO 1 through its transformers to A's pitch (engine B off)
inline std::vector<double> braidFxState (int fx1, double macro1, int fx2 = 0, double macro2 = 0.0)
{
    namespace b = lynx::braid;
    const auto& d = b::defaults();
    std::vector<double> s (d.begin(), d.end());
    s[(std::size_t) (b::engineBase (1) + b::eng::on)] = 0.0;
    s[(std::size_t) (b::engineBase (0) + b::eng::lfo1Rate)] = 2.0;
    s[(std::size_t) (b::engineBase (0) + b::eng::lfo1Fx1)] = fx1;
    s[(std::size_t) (b::engineBase (0) + b::eng::lfo1Fx1Macro)] = macro1;
    s[(std::size_t) (b::engineBase (0) + b::eng::lfo1Fx2)] = fx2;
    s[(std::size_t) (b::engineBase (0) + b::eng::lfo1Fx2Macro)] = macro2;
    s[(std::size_t) b::matrixIndex (b::tgt::pitch, b::src::aLfo1Fx)] = 0.25;
    return s;
}
} // namespace engine190xo

// Link Envelopes links both envelopes (Live's renders of the Core Library: round 190xo measured B keeping its own Mod
// envelope and 5 of 15 linked presets got worse): the revisions agree, and the link moves B's pitch here
TEST (engine190xo_braid_link_envelopes_links_the_mod_envelope_too)
{
    using namespace engine190xo;
    const auto linked9 = braidPlay (braidLinkState (true), 9), free9 = braidPlay (braidLinkState (false), 9);
    CHECK (linked9 == braidPlay (braidLinkState (true), 8));
    CHECK (maxAbsDiff (linked9, free9) > 0.01);
}

// LFO 1's transformers in the order of Live's menu (revision 9): the defaults (Attenuverter / Fade In at macro 0) and None
// play as before; types whose index meant another transformer before now differ; every type stays bounded
TEST (engine190xo_braid_lfo1_transformers_follow_lives_menu)
{
    using namespace engine190xo;
    namespace b = lynx::braid;
    CHECK (std::string (b::paramText (b::eng::lfo1Fx1, 13.0)) == "Slew Down");
    CHECK (std::string (b::paramText (b::eng::lfo1Fx1, 6.0)) == "Unipolarizer");
    CHECK (braidPlay (braidFxState (0, 0.0), 9) == braidPlay (braidFxState (0, 0.0), 8));
    CHECK (braidPlay (braidFxState (2, 0.0, 11, 0.0), 9) == braidPlay (braidFxState (2, 0.0, 11, 0.0), 8));
    CHECK (braidPlay (braidFxState (2, 0.5), 9) == braidPlay (braidFxState (2, 0.5), 8)); // (Attenuverter's law kept)
    const auto plain = braidPlay (braidFxState (0, 0.0), 9);
    for (int fx = 1; fx < 19; ++fx)
    {
        const auto out = braidPlay (braidFxState (fx, 0.6), 9);
        bool finite = true;
        float peak = 0.0f;
        for (const auto v : out)
            finite = finite && std::isfinite (v), peak = std::max (peak, std::abs (v));
        CHECK (finite && peak < 2.0f);
        if (fx != 2 && fx != 11) // (a transformer with its macro at 0.6 changes the LFO)
            CHECK (maxAbsDiff (out, plain) > 1.0e-3);
    }
    // Slew Down (13) and Unipolarizer (6) are not the old list's invert / skew any more
    CHECK (braidPlay (braidFxState (13, 0.6), 9) != braidPlay (braidFxState (13, 0.6), 8));
    CHECK (braidPlay (braidFxState (6, 0.6), 9) != braidPlay (braidFxState (6, 0.6), 8));
}

// Live's Operator: a Sync loop "only works if the song is playing, and otherwise it will behave like Beat Mode". Tetra's
// engine stopped (songBeats −1): Sync = Beat, and its Repeat moves the sound; −2 (a channel of revision < 9): as before
TEST (engine190xo_tetra_sync_loop_behaves_like_beat_while_stopped)
{
    using namespace lynx;
    const auto render = [] (double mode, double repeat, double songBeats) {
        auto s = tetraState (ChannelDef {});
        s[25] = mode;   // A Env loop mode (2 Beat, 3 Sync)
        s[21] = 0.3;    // A sustain
        s[27] = repeat; // A Env repeat
        fm::Engine e;
        e.prepare (48000.0);
        e.setState (s.data());
        e.note (60, 0.8f);
        std::vector<float> l (98304, 0.0f), r (98304, 0.0f); // (192 blocks of 512)
        for (int pos = 0; pos < 98304; pos += 512)
            e.render (l.data() + pos, r.data() + pos, 512, 120.0, songBeats);
        return l;
    };
    const auto beat = render (2.0, 3.0, -1.0), sync = render (3.0, 3.0, -1.0), syncOther = render (3.0, 8.0, -1.0);
    CHECK (sync == beat);
    CHECK (engine190xo::maxAbsDiff (sync, syncOther) > 1.0e-3);
    // revision < 9 (−2): Sync never restarts while stopped, whatever its Repeat
    CHECK (render (3.0, 3.0, -2.0) == render (3.0, 8.0, -2.0));
    CHECK (render (3.0, 3.0, -2.0) != beat);
}

// Echoform (EffectSlot::engineRev 8): a jump of the delay time (1/4 -> 8/1 at 120 BPM) glides with the read head between
// 0.1x and 1.9x the tape speed; before, it swept the line backwards at ~128x (a burst: fxaudit's Note L / R click)
TEST (engine190xo_echoform_time_jump_glides_without_a_burst)
{
    using namespace lynx;
    namespace e = echosuite::echoform;
    float quarter = -1.0f, eightBars = -1.0f;
    for (int i = 0; i <= 1000; ++i)
    {
        const auto v = (float) i / 1000.0f;
        const auto t = formatEffectParam (EffectKind::echoform, e::noteL, v, 120.0);
        if (t == "1/4" && quarter < 0.0f)
            quarter = v;
        if (t == "8/1" && eightBars < 0.0f)
            eightBars = v;
    }
    CHECK (quarter >= 0.0f && eightBars >= 0.0f);
    const auto run = [&] (int rev) {
        auto slot = makeEffectSlot (EffectKind::echoform);
        CHECK (slot.engineRev >= 8);
        slot.engineRev = rev;
        slot.params[e::mix] = 1.0f;
        slot.params[e::syncL] = slot.params[e::syncR] = 1.0f;
        slot.params[e::noteL] = slot.params[e::noteR] = quarter;
        auto fx = makeEffect (slot);
        fx->prepare (48000.0);
        const int n = 48000 * 4, block = 256;
        std::vector<float> l ((std::size_t) n), r ((std::size_t) n);
        for (int i = 0; i < n; ++i)
            l[(std::size_t) i] = r[(std::size_t) i] = 0.3f * (float) std::sin (2.0 * 3.14159265358979 * 220.0 * i / 48000.0);
        double jump = 0.0, before = 0.0;
        for (int off = 0; off < n; off += block)
        {
            if (off == 48000 * 2)
                slot.params[e::noteL] = slot.params[e::noteR] = eightBars;
            fx->process (l.data() + off, r.data() + off, block, slot.params, 120.0);
            for (int i = std::max (1, off); i < off + block; ++i)
            {
                const auto d = (double) std::abs (l[(std::size_t) i] - l[(std::size_t) i - 1]);
                (off < 48000 * 2 ? before : jump) = std::max (off < 48000 * 2 ? before : jump, d);
            }
        }
        return std::pair<double, double> { before, jump };
    };
    const auto [before8, after8] = run (8);
    const auto [before3, after3] = run (3);
    std::printf ("  Echoform 1/4 -> 8/1: largest step %.4f before the jump; after: %.4f (revision 3) / %.4f (revision 8)\n", before8,
                 after3, after8);
    CHECK (before8 == before3);
    CHECK (after8 < 3.0 * before8); // (fxaudit's click rule)
    CHECK (after3 > after8);
}
