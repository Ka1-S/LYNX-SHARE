// Round 190yu (0.1.35 effects parity part 2, audit batch B4): GMS's render resets (ChannelDef::engineRev 18).

// GMS revision 18: FL's /R render resets all of GMS's voices four more times than the constructor and the rate set before
// the first note, so the voices' random phases (draws of GMS's LCG at each reset) start further on (FL's renders of the
// factory bank: "Default"'s first note within -78 dB, Moon Landing / Syncme / Drivepass / Pad 2 / Epic Builder from score
// 4 to 7-8). A channel saved before (revision 17 or less) keeps its phases; the revision may arrive after prepare (the
// rack configures a channel after preparing it) and still seeds the voices before any note.
TEST (fx190yu_gms_seeds_its_voices_after_fls_render_resets_from_revision_18)
{
    using namespace lynx;
    using engine190yg::Ev;
    ChannelDef base;
    base.instrument = InstrumentKind::gms;
    auto c = banks::withPreset (base, 0);
    if (! c)
        return; // (GMS's presets come from FL's install)
    const std::vector<Ev> notes { { 0, 48, true }, { 480, 48, false }, { 960, 60, true }, { 1440, 60, false } };
    auto run = [&] (int rev, bool configureFirst) {
        auto d = *c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        if (inst == nullptr)
            return std::vector<float> {};
        if (configureFirst)
            inst->configure (d, 120.0), inst->prepare (44100.0);
        else
            inst->prepare (44100.0), inst->configure (d, 120.0);
        return engine190yg::run (*inst, { 256 }, true, notes);
    };
    const auto o16 = run (16, false), o17 = run (17, true), n18 = run (18, false), n18b = run (18, true);
    CHECK (! o16.empty() && noflnatives190rh::rms (o16) > 1e-4);
    CHECK (o16 == o17); // (before revision 18: as before)
    CHECK (n18 == n18b); // (the revision before or after prepare)
    CHECK (n18 != o16);
    std::printf ("  rms revision 16 %.5f, revision 18 %.5f (the phases move: the voices beat elsewhere)\n", noflnatives190rh::rms (o16),
                 noflnatives190rh::rms (n18));
    CHECK (noflnatives190rh::rms (n18) > 1e-4);
}

// Effect revision 18: FL's render runs Multiband Delay, Love Philter, Vintage Chorus and EQUO on silence before the
// song's first sample (1536 samples taken; FL's runs vary 1024…2304), so their smoothers and clocks start where that
// silence left them (the FL banks: Multiband Delay 6.92 -> 8.92, Love Philter 5.9 -> 8.1, Vintage Chorus 5.5 -> 7.4,
// EQUO 8.33 -> 8.67, none worse). Below 18 the slots render as before.
TEST (fx190yu_fl_effects_warm_up_on_fls_pre_roll_from_revision_18)
{
    using namespace lynx;
    const auto in = ym190::drums (48000);
    int moved = 0;
    for (const auto kind : { EffectKind::multibandDelay, EffectKind::lovePhilter, EffectKind::vintageChorus, EffectKind::equo })
    {
        auto slot = makeEffectSlot (kind);
        CHECK (slot.engineRev == 19); // (a new slot: the newest revision, 19 since round 190yz; 18 is the one this test needs)
        slot.engineRev = 16;
        const auto o16 = ym190::render (slot, in);
        slot.engineRev = 17;
        const auto o17 = ym190::render (slot, in);
        slot.engineRev = 18;
        const auto n18 = ym190::render (slot, in), n18b = ym190::render (slot, in);
        CHECK (o16 == o17); // (before 18: as before)
        CHECK (n18 == n18b);
        CHECK (std::all_of (n18.begin(), n18.end(), [] (float x) { return std::isfinite (x); }));
        if (n18 != o17)
            ++moved;
    }
    std::printf ("  %d of 4 default slots start elsewhere at revision 18\n", moved);
}

// Effect revision 18, FL Studio Mobile's effects (pocket/NOTES.md): the Gate reports FLM's 256-sample ring as FL compensates
// it (FL's render of the factory preset nulls 1 sample before LYNX's 255), and a new Comb Filter starts at rest on its pitch
// (FL's renders: the glide has run through FL's start-up silence). Below 18: as before.
TEST (fx190yu_pocket_gate_reports_256_and_the_comb_starts_on_its_pitch_from_revision_18)
{
    using namespace lynx;
    auto gate = makeEffectSlot (EffectKind::pocketGate);
    gate.engineRev = 17;
    auto g17 = makeEffect (gate);
    gate.engineRev = 18;
    auto g18 = makeEffect (gate);
    CHECK (g17 != nullptr && g18 != nullptr);
    if (g17 && g18)
    {
        g17->prepare (44100.0), g18->prepare (44100.0);
        CHECK (g18->latencySamples() == g17->latencySamples() + 1);
    }
    auto comb = makeEffectSlot (EffectKind::pocketComb);
    const auto in = ym190::drums (24000);
    comb.engineRev = 16;
    const auto c16 = ym190::render (comb, in);
    comb.engineRev = 17;
    CHECK (ym190::render (comb, in) == c16);
    comb.engineRev = 18;
    const auto c18 = ym190::render (comb, in);
    CHECK (std::all_of (c18.begin(), c18.end(), [] (float x) { return std::isfinite (x); }));
    CHECK (c18 != c16);
}
