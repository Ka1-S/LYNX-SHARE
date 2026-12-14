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
    CHECK (std::abs (noflnatives190rh::rms (n18) / noflnatives190rh::rms (o16) - 1.0) < 0.25); // (the phases move, not the level)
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
        CHECK (slot.engineRev == 18);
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
