// Round 190zp (lead): Live's legacy Redux converts to Lo-fi as Redux2 does (audit B-LiveReduxLegacy 7517b7), values from the
// Core Library's "Legacy/Redux Legacy" presets (Live 12.4)
TEST (lead190zp_redux_legacy_becomes_lofi)
{
    using namespace lynx;
    using namespace lynx::alsdev;
    using als190cf::par;
    using als190cf::flag;
    const auto legacy = [] (bool hard, double rough, double soft, bool bitsOn, double bits) {
        return als190cf::translate ("<Redux Id=\"9\">" + als190cf::on() + flag ("BitDepthOn", bitsOn) + par ("BitDepth", bits) + flag ("SampleResMode", hard) +
                                    par ("SampleResRough", rough) + par ("SampleResSoft", soft) + "</Redux>");
    };
    // "Redux" (the default): Hard, factor 1, Bit Reduction off: Lo-fi at 44100 Hz, 16 bits, fully wet
    const auto plain = legacy (true, 1.0, 1.0, false, 16.0);
    CHECK (plain && plain->slot.kind == EffectKind::lofi && plain->from == "Redux Legacy" && plain->slot.params[0] == lofiRateValue (44100.0)
           && plain->slot.params[1] == lofiBitsValue (16.0) && plain->slot.params[2] == 1.0f);
    // "Old Sampler": Hard, factor 8, 8 bits
    const auto old = legacy (true, 8.0, 6.42857122, true, 8.0);
    CHECK (old && old->slot.params[0] == lofiRateValue (44100.0 / 8.0) && old->slot.params[1] == lofiBitsValue (8.0) && old->notes.approximated.empty());
    // "Down 2.66": Soft, factor 2.66 (Lo-fi's nearest whole step, noted), Bit Reduction off (its 16 kept)
    const auto soft = legacy (false, 15.0, 2.65873003, false, 16.0);
    CHECK (soft && soft->slot.params[0] == lofiRateValue (44100.0 / 2.65873003) && soft->slot.params[1] == lofiBitsValue (16.0)
           && als190cf::hasNote (soft->notes.approximated, "Soft downsample 2.66"));
    // not a legacy Redux: nothing
    CHECK (! als190cf::translate ("<Redux Id=\"9\">" + als190cf::on() + "</Redux>").has_value());
}
