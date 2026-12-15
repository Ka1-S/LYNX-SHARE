// Round 190zf (0.1.35, effects and instruments parity part 3; round 190zb's decision 1): Sytrus' parameters by FL's own
// numbers. sytrus::flParamValue / setFlParam find FL's parameter k (ProcessParam 0…596) in a state by a walk of it (the
// importer writes FL's song-start values there); the engine plays the operators' volumes and the filters' values live
// from channel revision 20 on. Uses round 190su's state writer (tests/Sytrus288_190suTests.inc, included before).

namespace sytrus190zf
{
// renders a held C5 at 44.1 kHz (live settings) for n samples; `at` / `k` / `value`: a live FL value at that sample
std::vector<float> heldNote (const std::vector<std::uint8_t>& state, int n, int at = -1, int k = 0, int value = 0)
{
    auto patch = lynx::sytrus::parsePatch (state);
    if (! patch)
        return {};
    lynx::sytrus::Engine e;
    e.setTempo (120.0);
    e.prepare (44100.0, false, 512);
    e.setPatch (patch);
    lynx::sytrus::NoteParams note;
    note.key = 72.0f;
    note.id = 1;
    e.noteOn (note);
    std::vector<float> l ((std::size_t) n, 0.0f), r ((std::size_t) n, 0.0f);
    for (int s = 0; s < n; s += 64)
    {
        if (at >= s && at < s + 64)
            e.setFlParam (k, value);
        e.render (l.data() + s, r.data() + s, std::min (64, n - s), 1.0f, 0.0f);
    }
    return l;
}

double rmsOf (const std::vector<float>& x, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i)
        s += (double) x[(std::size_t) i] * x[(std::size_t) i];
    return std::sqrt (s / std::max (1, to - from));
}
} // namespace sytrus190zf

TEST (sytrus190zf_fl_parameters_are_found_by_a_walk_of_the_state)
{
    using namespace sytrus190su;
    using lynx::sytrus::flParamValue;
    // today's layout (25) and an old one (13, read through its upgrade): the values round 190su's writer put there
    for (const int v : { 25, 13 })
    {
        const auto st = sytrusState (v);
        CHECK (flParamValue (st, 0) == std::make_optional (128));     // Main - Master level (main int 0)
        CHECK (flParamValue (st, 18) == std::make_optional (256));    // Main - Modulation X (main int 190)
        CHECK (flParamValue (st, 3) == std::make_optional (128));     // Main - Volume attack (main int 165)
        CHECK (flParamValue (st, 11) == std::make_optional (1));      // Main - Unison order (main int 173)
        CHECK (flParamValue (st, 21) == std::make_optional (256));    // Operator 1 - Volume (unit p[1])
        CHECK (flParamValue (st, 22) == std::make_optional (1200));   // Operator 1 - Pitch envelope / LFO amount (p[2])
        CHECK (flParamValue (st, 21 + 51 * 5) == std::make_optional (256)); // Operator 6 - Volume
        CHECK (flParamValue (st, 23) == std::make_optional (128));    // Operator 1 - Panning - Attack time scale (knob 0)
        CHECK (flParamValue (st, 25) == std::make_optional (0));      // ... Sustain level offset (knob 2)
        CHECK (flParamValue (st, 27) == std::make_optional (40898));  // ... LFO speed (the LFO's first int)
        CHECK (flParamValue (st, 28) == std::make_optional (0));      // ... LFO tension
        CHECK (flParamValue (st, 31) == std::make_optional (128));    // Operator 1 - Volume - Attack (its volume articulator)
        CHECK (flParamValue (st, 326) == std::make_optional (1));     // Filter 1 - Filter mode (p[0])
        CHECK (flParamValue (st, 328) == std::make_optional (128));   // Filter 1 - Cutoff frequency (p[2])
        CHECK (flParamValue (st, 329) == std::make_optional (64));    // Filter 1 - Resonance (p[3])
        CHECK (flParamValue (st, 330) == std::make_optional (128));   // Filter 1 - Low / gain / drive (p[4])
        CHECK (flParamValue (st, 336) == std::make_optional (128));   // Filter 1 - Panning - Attack time scale
        CHECK (flParamValue (st, 340) == std::make_optional (40898)); // Filter 1 - Panning - LFO speed
        CHECK (flParamValue (st, 476) == std::make_optional (128));   // Filter 3 - Cutoff frequency (474 + 2)
        CHECK (flParamValue (st, 483) == std::make_optional (128));   // Filter 3 - Panning - Attack (9 ints before its arts)
        CHECK (flParamValue (st, 487) == std::make_optional (40898)); // Filter 3 - Panning - LFO speed
        CHECK (flParamValue (st, 547) == std::make_optional (0));     // Effects - Panning (main int 180)
        CHECK (flParamValue (st, 556) == std::make_optional (64));    // Effects - delay 1 feedback level
        CHECK (flParamValue (st, 557) == std::make_optional (144));   // ... delay 1 time
        CHECK (flParamValue (st, 559) == std::make_optional (64));    // ... delay 1 volume
        CHECK (flParamValue (st, 566) == std::make_optional (64));    // ... delay 3 feedback level
        CHECK (flParamValue (st, 567) == std::make_optional (144));   // ... delay 3 time
        CHECK (flParamValue (st, 571) == std::make_optional (128));   // Effects - Panning - Attack (the effects' articulator)
        CHECK (flParamValue (st, 583) == std::make_optional (40898)); // Effects - Volume - LFO speed
        CHECK (flParamValue (st, 587) == std::make_optional (0));     // Main - EQ band 1 level
        CHECK (flParamValue (st, 590) == std::make_optional (5777));  // Main - EQ band 1 freq
        CHECK (flParamValue (st, 592) == std::make_optional (45777)); // Main - EQ band 3 freq
        CHECK (flParamValue (st, 593) == std::make_optional (17500)); // Main - EQ band 1 width
        CHECK (flParamValue (st, 596) == std::make_optional (0));     // Main - Portamento (the flag byte)
        CHECK (! flParamValue (st, 597) && ! flParamValue (st, -1));  // (FL's 597…599 read back nothing)
    }
}

TEST (sytrus190zf_set_fl_parameter_moves_only_its_int)
{
    using namespace sytrus190su;
    using lynx::sytrus::flParamValue;
    for (const int v : { 25, 13 })
    {
        const auto base = sytrusState (v);
        std::vector<int> before;
        for (int k = 0; k < 597; ++k)
            before.push_back (flParamValue (base, k).value_or (INT_MIN));
        for (const int k : { 0, 11, 21, 27, 46, 225, 326, 328, 400 + 9, 476, 546, 550, 558, 570, 586, 589, 595, 596 })
        {
            auto st = base;
            const auto value = k == 596 ? 1 : 3 + k;
            CHECK (lynx::sytrus::setFlParam (st, k, value));
            CHECK (st[2] == 0x19); // (an old state is stored in today's layout, as setSetting does)
            CHECK (lynx::sytrus::stateUsable (st));
            for (int j = 0; j < 597; ++j)
                CHECK (flParamValue (st, j).value_or (INT_MIN) == (j == k ? value : before[(std::size_t) j]));
        }
    }
    auto st = sytrusState (25);
    CHECK (! lynx::sytrus::setFlParam (st, 598, 1));
    CHECK (st == sytrusState (25));
    // the same value as setSetting writes for a main-page control
    auto a = sytrusState (25), b = a;
    CHECK (lynx::sytrus::setFlParam (a, 18, 300) && lynx::sytrus::setSetting (b, 18, 300));
    CHECK (a == b);
}

TEST (sytrus190zf_live_operator_volume_and_filter_values)
{
    using namespace sytrus190su;
    using namespace sytrus190zf;
    const auto st = sytrusState (25);
    constexpr int n = 22050, at = 8192;
    const auto plain = heldNote (st, n);
    CHECK (! plain.empty() && rmsOf (plain, 4096, at) > 1.0e-3);
    // operator 1's volume 256 -> 64 mid-note: the sounding voice follows (FL's renders, syt-opvol), a quarter of the level
    const auto vol = heldNote (st, n, at, 21, 64);
    CHECK (vol.size() == plain.size());
    for (int i = 0; i < at; ++i)
        CHECK (vol[(std::size_t) i] == plain[(std::size_t) i]); // (nothing moves before the value)
    const auto ratio = rmsOf (vol, at + 4096, n) / rmsOf (plain, at + 4096, n);
    CHECK (std::abs (ratio - 0.25) < 0.01);
    // the same value at the note's start: the voice starts from it
    const auto early = heldNote (st, n, 0, 21, 64);
    CHECK (std::abs (rmsOf (early, 4096, at) / rmsOf (plain, 4096, at) - 0.25) < 0.01);
    // a value of a parameter that is not live (operator 1's starting phase) changes nothing
    CHECK (heldNote (st, n, at, 20, 100) == plain);
    CHECK (! lynx::sytrus::isLiveFlParam (20) && lynx::sytrus::isLiveFlParam (21) && lynx::sytrus::isLiveFlParam (21 + 51 * 5)
           && lynx::sytrus::isLiveFlParam (328) && lynx::sytrus::isLiveFlParam (330 + 74) && lynx::sytrus::isLiveFlParam (480)
           && ! lynx::sytrus::isLiveFlParam (326) && ! lynx::sytrus::isLiveFlParam (481) && ! lynx::sytrus::isLiveFlParam (547));
}

TEST (sytrus190zf_instrument_takes_live_values_from_revision_20)
{
    using namespace sytrus190su;
    // the instrument: FL's operator 1 volume lane (0…1 over FL's −256…256) moves a held note at revision 20; channels of
    // revision 19 and before ignore it, as before
    const auto render = [] (int rev, bool automate) {
        lynx::ChannelDef c;
        c.instrument = lynx::InstrumentKind::sytrus;
        c.pluginState = sytrusState (25);
        c.engineRev = rev;
        auto inst = lynx::makeSytrusInstrument();
        inst->prepare (44100.0);
        inst->configure (c, 120.0);
        inst->noteOn (72, 0.78125f);
        std::vector<float> l (16384, 0.0f), r (16384, 0.0f);
        for (int s = 0; s < 16384; s += 256)
        {
            if (automate && s == 8192)
                inst->setParameter (21, 0.625f); // (−256 + 0.625 · 512 = 64)
            inst->render (l.data() + s, r.data() + s, 256, 0.70710678f, 0.70710678f);
        }
        return l;
    };
    CHECK (render (19, true) == render (19, false));
    const auto a = render (20, true), b = render (20, false);
    CHECK (a != b);
    CHECK (std::abs (sytrus190zf::rmsOf (a, 12288, 16384) / sytrus190zf::rmsOf (b, 12288, 16384) - 0.25) < 0.01);
}

// Vocodex's internal carrier (round 190yu's decision D4): in FL's renders the synth's running time is 16 samples on when
// the latched keys start, so operators that follow the running time start 16 samples further on in their cycle (effect
// revision 20; the effect passes 16 from there, 0 before). Round 190su's test state has such operators (flag 0x823).
TEST (sytrus190zf_vocodex_carrier_keys_start_16_samples_into_the_running_time)
{
    using namespace sytrus190su;
    lynx::vocodex::State vs;
    vs.notes = { 60 };
    const auto st = sytrusState (25);
    const auto run = [] (lynx::vocodex::Carrier& c) {
        c.prepare (44100.0);
        std::vector<float> out (2 * 8192, 0.0f);
        c.render (out.data(), 8192);
        return out;
    };
    auto plain = lynx::vocodex::makeInternalCarrier (vs, st);
    auto zero = lynx::vocodex::makeInternalCarrier (vs, st, 0);
    auto lead = lynx::vocodex::makeInternalCarrier (vs, st, 16);
    CHECK (plain != nullptr && zero != nullptr && lead != nullptr);
    if (plain == nullptr || zero == nullptr || lead == nullptr)
        return;
    const auto a = run (*plain), b = run (*zero), c = run (*lead);
    CHECK (a == b); // (no lead: as before, bit for bit)
    CHECK (a != c);
    // the lead is the synth's own running time: the same as an engine that ran 16 samples on silence before the key
    auto patch = lynx::sytrus::parsePatch (st);
    lynx::sytrus::Engine e;
    e.prepare (44100.0, false, 512);
    e.setPatch (patch);
    std::vector<float> l (512, 0.0f), r (512, 0.0f);
    e.render (l.data(), r.data(), 16, 0.5f, 0.0f);
    lynx::sytrus::NoteParams n;
    n.key = 60.0f, n.velocity = 0.78125f, n.releaseVelocity = 1.0f, n.id = 1;
    e.noteOn (n);
    std::vector<float> ref (2 * 8192, 0.0f);
    for (int at = 0; at < 8192; at += 512)
    {
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        e.render (l.data(), r.data(), 512, 0.5f, 0.0f);
        for (int k = 0; k < 512; ++k)
            ref[(std::size_t) (2 * (at + k))] = l[(std::size_t) k], ref[(std::size_t) (2 * (at + k) + 1)] = r[(std::size_t) k];
    }
    CHECK (c == ref);
}
