// Round 190y8 (0.1.35 engine parity part 5).

// Sawer revision 13: FL's /R render restores a project's Sawer state between its four rate sets (Frida in FL's process:
// defaults, set, defaults, set, the state, set, set), and its repeated sets run with a rate of 0, which keeps the effects'
// rate state (no chorus line is allocated again). A rate set snaps the filter output weights and the master gain to the
// state's, so a preset with another filter output than the default low pass plays it from the first sample ("FG Angry
// Walk": high pass, +6 dB before, FL bank score 1 → 4); a full set after the state would put the chorus depth back to 1
// ("FG Iron Moog"). Revisions 12 and before keep their order, sample for sample.
TEST (engine190y8_sawer_rate_sets_after_the_state_from_revision_13)
{
    using namespace lynx;
    ChannelDef base;
    base.instrument = InstrumentKind::sawer;
    int changed = 0, presets = 0;
    for (int i = 0; i < 64; ++i)
    {
        auto c = banks::withPreset (base, i);
        if (! c)
            break;
        ++presets;
        auto at = [&c] (int rev) {
            auto d = *c;
            d.engineRev = rev;
            return noflnatives190rh::render (d);
        };
        const auto r11 = at (11), r12 = at (12), r13 = at (13), r13b = at (13);
        CHECK (! r12.empty() && r12.size() == r13.size() && r13 == r13b); // (deterministic)
        CHECK (r12 != r11);                                                // (revision 12 still differs from 11 as before)
        const auto a = noflnatives190rh::rms (r12), b = noflnatives190rh::rms (r13);
        if (r13 != r12)
            ++changed;
        std::printf ("  Sawer bank preset %d: rms revision 12 %.5f, revision 13 %.5f%s\n", i, a, b, r13 != r12 ? " (changed)" : "");
        CHECK (a > 1e-4 && std::abs (20.0 * std::log10 (b / a)) < 6.0);
    }
    CHECK (presets > 0);
    std::printf ("  %d of %d presets change at revision 13\n", changed, presets);

    // LYNX's own bank keeps the default low pass: the same preset set to FL's high pass (parameter 31 = 0.92, as "FG Angry
    // Walk") starts with it at revision 13; at 12 its output weights glide from the low pass, louder in the first 100 ms
    auto c = banks::withPreset (base, 0);
    CHECK (c.has_value());
    if (! c)
        return;
    std::vector<std::uint8_t> st (c->pluginState.begin(), c->pluginState.end());
    const auto at31 = sawerParamOffset (st, 31);
    CHECK (sawerStateUsable (st) && at31 >= 0);
    if (at31 < 0)
        return;
    const float hp = 0.92f;
    std::memcpy (st.data() + at31, &hp, sizeof (float));
    CHECK (sawerParam (st, 31).value_or (0.0f) == hp);
    c->pluginState.assign (st.begin(), st.end());
    // (at 44.1 kHz: at another rate the instance gets one more, full rate set after the state at every revision)
    auto at = [&c] (int rev) {
        auto d = *c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        std::vector<float> out;
        if (inst == nullptr)
            return out;
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        std::vector<float> l (256), r (256);
        for (int b = 0; b < 100; ++b)
        {
            if (b == 0)
                inst->noteOn (36, 0.8f);
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            inst->render (l.data(), r.data(), 256, 1.0f, 1.0f);
            for (int i = 0; i < 256; ++i)
                out.push_back (l[(std::size_t) i]), out.push_back (r[(std::size_t) i]);
        }
        return out;
    };
    const auto r12 = at (12), r13 = at (13);
    CHECK (r12.size() == r13.size() && r12 != r13);
    const std::vector<float> h12 (r12.begin(), r12.begin() + 2 * 4410), h13 (r13.begin(), r13.begin() + 2 * 4410);
    const auto a = noflnatives190rh::rms (h12), b = noflnatives190rh::rms (h13);
    std::printf ("  high pass, first 100 ms: rms revision 12 %.5f, revision 13 %.5f\n", a, b);
    CHECK (b > 0.0 && a > 1.05 * b); // (0.00960 vs 0.00868: the low pass glide adds level at 12)
}
