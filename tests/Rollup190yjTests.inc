// Rollup 190yj (0.1.35 integration): checks for what two branches do together.

// Revision 14 (round 190yg: FL's per-tick calls for SimSynth / Drumaxx / PoiZone, exports only) and revision 15 (round
// 190wp's Sytrus FLAT on a moving cutoff, gated at 7 in its own branch and moved to 15 here, so projects saved at 7 … 14
// keep their sound) each switch on their own code path only.
TEST (rollup190yj_revisions_14_and_15_pick_their_code_paths)
{
    using namespace lynx;
    const auto render = [] (const ChannelDef& c, int rev, const std::vector<int>& blocks, const std::vector<engine190yg::Ev>& evs) {
        auto d = c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        if (inst == nullptr)
            return std::vector<float> {};
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        return engine190yg::run (*inst, blocks, true, evs);
    };
    const auto& song = engine190yg::song();

    // Sytrus: FLAT in the ramped Chocolate kernel from 15 only (FL's DLL: quieter, as sytrus190wp_flat_chocolate_moving_cutoff
    // measures); 13 and 14 play the old ramped kernel on the host's blocks, the same samples
    for (const bool flat : { true, false })
    {
        ChannelDef c;
        c.instrument = InstrumentKind::sytrus;
        c.pluginState = sytrus190su::flatChocolateState (flat, 1);
        const auto r13 = render (c, 13, { 256 }, song), r14 = render (c, 14, { 256 }, song), r15 = render (c, 15, { 256 }, song);
        CHECK (! r14.empty() && noflnatives190rh::rms (r14) > 1e-5);
        CHECK (r13 == r14);
        if (flat)
        {
            const auto a = noflnatives190rh::rms (r14), b = noflnatives190rh::rms (r15);
            std::printf ("  Sytrus FLAT, moving Chocolate cutoff: rms revision 14 %.5f, revision 15 %.5f\n", a, b);
            CHECK (r15 != r14);
            CHECK (b < a * 0.95); // (FLAT now rescales the moving filter)
        }
        else
            CHECK (r15 == r14); // (FLAT off: revision 15 changes nothing)
    }

    // SimSynth / Drumaxx / PoiZone: 15 keeps 14's FL calls (whole calls, whatever the host's blocks), 13 does not have them
    static const std::vector<engine190yg::Ev> drums { { 0, 36, true }, { 240, 42, true }, { 480, 38, true }, { 965, 42, true },
                                                      { 1440, 36, true }, { 1920, 38, true } };
    for (const auto kind : { InstrumentKind::simsynth, InstrumentKind::drumaxx, InstrumentKind::poizone })
    {
        ChannelDef base;
        base.instrument = kind;
        const auto c = banks::withPreset (base, 0);
        CHECK (c.has_value());
        if (! c)
            continue;
        const auto& evs = kind == InstrumentKind::drumaxx ? drums : song;
        const auto r15 = render (*c, 15, { 256 }, evs);
        CHECK (! r15.empty());
        CHECK (r15 == render (*c, 15, { 100, 37, 511, 1 }, evs));
        CHECK (r15 == render (*c, 14, { 256 }, evs));
        CHECK (r15 != render (*c, 13, { 256 }, evs));
    }
}
