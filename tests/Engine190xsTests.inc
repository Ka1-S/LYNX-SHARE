// Round 190xs (0.1.35, engine parity batch B4 part 2): live edits that stopped the sounding notes (Harmor, Transistor
// Bass' Sequence number) and Echoform's Hybrid / Tape echoes stepping on a time change (EffectSlot::engineRev 9).

namespace engine190xs
{
// the largest sample-to-sample step of l before and after `at`, the time knobs moved from `from` to `to` at `at`
inline std::pair<double, double> echoformSteps (int rev, float hybridV, float lawV, float tapeV, float from, float to)
{
    using namespace lynx;
    namespace e = echosuite::echoform;
    auto slot = makeEffectSlot (EffectKind::echoform);
    slot.engineRev = rev;
    slot.params[e::mix] = 1.0f;
    slot.params[e::syncL] = slot.params[e::syncR] = 1.0f;
    slot.params[e::noteL] = slot.params[e::noteR] = from;
    slot.params[e::hybrid] = hybridV;
    slot.params[e::hybridLaw] = lawV;
    slot.params[e::tapeVoicing] = tapeV;
    auto fx = makeEffect (slot);
    fx->prepare (48000.0);
    const int block = 256, n = block * 600, at = block * 300; // (whole blocks: the time moves at a block start)
    std::vector<float> l ((std::size_t) n), r ((std::size_t) n);
    for (int i = 0; i < n; ++i)
        l[(std::size_t) i] = r[(std::size_t) i] = 0.3f * (float) std::sin (2.0 * 3.14159265358979 * 220.0 * i / 48000.0);
    double before = 0.0, after = 0.0;
    for (int off = 0; off < n; off += block)
    {
        if (off == at)
            slot.params[e::noteL] = slot.params[e::noteR] = to;
        fx->process (l.data() + off, r.data() + off, block, slot.params, 120.0);
        for (int i = std::max (1, off); i < off + block; ++i)
        {
            const auto d = (double) std::abs (l[(std::size_t) i] - l[(std::size_t) i - 1]);
            auto& m = off < at ? before : after;
            m = std::max (m, d);
        }
    }
    return { before, after };
}

inline float noteValue (const char* text)
{
    for (int i = 0; i <= 1000; ++i)
        if (lynx::formatEffectParam (lynx::EffectKind::echoform, lynx::echosuite::echoform::noteL, (float) i / 1000.0f, 120.0) == text)
            return (float) i / 1000.0f;
    return -1.0f;
}
} // namespace engine190xs

// Echoform (EffectSlot::engineRev 9): the Hybrid engine (both laws) and the Tape voicings glide a new time as the Echo
// engine does (0.12 s, at most 0.9 sample per sample); before, their reads jumped to the new whole-sample time (a step)
TEST (engine190xs_echoform_hybrid_and_tape_glide_a_new_time)
{
    using namespace lynx;
    namespace e = echosuite::echoform;
    const auto quarter = engine190xs::noteValue ("1/4"), eighth = engine190xs::noteValue ("1/8");
    CHECK (quarter >= 0.0f && eighth >= 0.0f);
    CHECK (makeEffectSlot (EffectKind::echoform).engineRev >= 9);
    struct Mode
    {
        const char* name;
        float hybridV, lawV, tapeV;
    };
    const Mode modes[] { { "Hybrid clean", e::hybridValue (1), 0.0f, 0.0f },
                         { "Hybrid analog", e::hybridValue (2), 0.0f, 0.0f },
                         { "Hybrid law 1", e::hybridValue (1), 1.0f, 0.0f },
                         { "Tape ping-pong", 0.0f, 0.0f, e::tapeVoicingValue (1) },
                         { "Tape studio", 0.0f, 0.0f, e::tapeVoicingValue (2) },
                         { "Tape studio hot", 0.0f, 0.0f, e::tapeVoicingValue (3) } };
    for (const auto& m : modes)
    {
        const auto [before8, after8] = engine190xs::echoformSteps (8, m.hybridV, m.lawV, m.tapeV, quarter, eighth);
        const auto [before9, after9] = engine190xs::echoformSteps (9, m.hybridV, m.lawV, m.tapeV, quarter, eighth);
        std::printf ("  Echoform %s 1/4 -> 1/8: largest step %.4f before; after %.4f (revision 8) / %.4f (revision 9)\n", m.name,
                     before9, after8, after9);
        CHECK (before9 == before8);  // (at rest: the same samples)
        CHECK (after9 < after8 / 5.0); // (a shorter time: the heads run up to 1.9x, a pitch sweep up, no jump)
        // a longer time (1/8 -> 1/4: the heads slow down, the pitch sweeps down): fxaudit's click rule
        const auto [slowBefore, slowAfter8] = engine190xs::echoformSteps (8, m.hybridV, m.lawV, m.tapeV, eighth, quarter);
        const auto [slowBefore9, slowAfter9] = engine190xs::echoformSteps (9, m.hybridV, m.lawV, m.tapeV, eighth, quarter);
        std::printf ("  Echoform %s 1/8 -> 1/4: largest step %.4f before; after %.4f (revision 8) / %.4f (revision 9)\n", m.name,
                     slowBefore9, slowAfter8, slowAfter9);
        CHECK (slowBefore9 == slowBefore);
        CHECK (slowAfter9 < 3.0 * slowBefore9);
        CHECK (slowAfter9 < slowAfter8);
    }
    (void) sizeof (e::mix);
}

// Harmor: an edit of the state while a note sounds (a knob of the editor) builds a new patch; with the same layout the
// sounding records go on with it (before: setPatch reset the engine, the note stopped dead with a click)
TEST (engine190xs_harmor_live_edit_keeps_the_note)
{
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const auto song = flparity190pr::demos() / "Product demos" / "Square a Saw - Lightning (VEELA Vocals Resynthesized).flp";
    if (! std::filesystem::exists (song))
        return;
    const auto project = flp::parseProject (flparity190pr::readFile (song));
    std::vector<std::uint8_t> state;
    for (const auto& c : project.channels)
        if (c.index == 50)
            state = c.pluginState;
    if (! harmorStateUsable (state))
        return;
    ChannelDef ch;
    ch.instrument = InstrumentKind::harmor;
    ch.pluginState = state;
    auto in = makeInstrument (InstrumentKind::harmor);
    in->prepare (44100.0);
    in->configure (ch, 120.0);
    in->settleNew();
    std::vector<float> l (88200), r (88200);
    in->noteOn (72, 0.78125f);
    in->render (l.data(), r.data(), 44100, 0.7071f, 0.7071f);
    // filter 1's frequency through the state (as the editor's knob writes it)
    const auto at = harmorParamOffset (ch.pluginState, 0, 52);
    CHECK (at >= 0);
    if (at < 0)
        return;
    const int open = 8192;
    std::memcpy (ch.pluginState.edit().data() + at, &open, 4);
    in->configure (ch, 120.0);
    in->render (l.data() + 44100, r.data() + 44100, 44100, 0.7071f, 0.7071f);
    const auto before = flparity190pr::rmsDb (l, 44100 - 2205, 44100), after = flparity190pr::rmsDb (l, 44100, 44100 + 2205);
    double stepBefore = 0.0, stepAt = 0.0;
    for (int i = 44100 - 2205; i < 44100; ++i)
        stepBefore = std::max (stepBefore, (double) std::abs (l[(std::size_t) i] - l[(std::size_t) i - 1]));
    for (int i = 44100; i < 44100 + 64; ++i)
        stepAt = std::max (stepAt, (double) std::abs (l[(std::size_t) i] - l[(std::size_t) i - 1]));
    std::printf ("  Harmor live edit: %.1f dB before, %.1f dB after; largest step %.4f before, %.4f at the edit\n", before, after,
                 stepBefore, stepAt);
    CHECK (before > -60.0);
    CHECK (after > before - 12.0); // (the note goes on; before: silence)
    CHECK (stepAt < 3.0 * stepBefore + 1.0e-4);
}

// Transistor Bass: a new Sequence number for the edited program reaches the playing engine as a live change (before, the
// steps then compared against the old sequence's and liveChange gave up: the engine was rebuilt, the note stopped)
TEST (engine190xs_transistor_bass_sequence_number_is_a_live_edit)
{
    using namespace lynx;
    auto c = modal190mc::tbChannel ("Factory programs.fst");
    if (! c)
        return;
    CHECK (modelparams::setRawValue (*c, tbseq::sequencer, 0.0f));
    auto in = makeInstrument (InstrumentKind::transistorbass);
    in->prepare (44100.0);
    in->configure (*c, 140.0);
    in->settleNew();
    std::vector<float> l (44100), r (44100);
    in->noteOn (48, 0.8f);
    in->render (l.data(), r.data(), 22050, 0.7071f, 0.7071f);
    CHECK (modelparams::setRawValue (*c, tbprog::sequence, 20.0f));
    in->configure (*c, 140.0);
    in->render (l.data() + 22050, r.data() + 22050, 22050, 0.7071f, 0.7071f);
    const auto before = flparity190pr::rmsDb (l, 22050 - 2205, 22050), after = flparity190pr::rmsDb (l, 22050, 22050 + 2205);
    std::printf ("  Transistor Bass Sequence number edit: %.1f dB before, %.1f dB after\n", before, after);
    CHECK (before > -60.0);
    CHECK (after > before - 6.0); // (the held note goes on)
    CHECK (in->selectedProgram() >= 0); // (no new engine waiting)
}

// Fruity DrumSynth Live: an old 24-patch kit (version 1: FL's own Default / Extra presets) is read as FL reads it
// [DECOMP FUN_00717770]; before, it was refused and the import played a sampler's steady tone instead
TEST (engine190xs_drumsynth_live_reads_version_1_kits)
{
    using namespace lynx;
    std::vector<std::uint8_t> s (8 + 0x240 + 24 * (std::size_t) drumSynthPatchParams * 4, 0);
    const auto put = [&s] (std::size_t at, std::int32_t v) { std::memcpy (s.data() + at, &v, 4); };
    put (0, 1);
    put (4, 2); // the editor's key
    for (int i = 0; i < 24; ++i)
        for (int k = 0; k < drumSynthPatchParams; ++k)
            put (8 + 0x240 + 4 * (std::size_t) (i * drumSynthPatchParams + k), k == 34 ? i : k == 36 ? -1 : 100 * i + k);
    const auto p = drumSynthLiveParams (s);
    CHECK (p.has_value());
    if (! p)
        return;
    const auto at = [&] (int slot, int k) { return (*p)[(std::size_t) (slot * drumSynthPatchParams + k)]; };
    for (int g = 0; g < 5; ++g)
        for (int i = 0; i < 24; ++i)
        {
            CHECK (at (g * 24 + i, 0) == (float) (100 * i));
            CHECK (at (g * 24 + i, 5) == (float) (100 * i + 5));
            CHECK (at (g * 24 + i, 34) == (float) (i + 48)); // (the morph target is a key: += 48)
            CHECK (at (g * 24 + i, 36) == 0.0f);             // (version < 4: −1 → 0)
        }
    CHECK ((*p)[(std::size_t) drumSynthEditorKeyIndex] == 50.0f);
    s.resize (s.size() - 4);
    CHECK (! drumSynthLiveParams (s).has_value());
}

// Harmless / Harmor (ChannelDef::engineRev 10): the rack compressor's latency is reported for the host's PDC, as FL
// compensates it (FL's renders start 88 samples earlier with compression type 1, 153 with type 2: presets triage X1);
// revision 9 (a song saved before) reports 0, as before
TEST (engine190xs_harmless_and_harmor_report_their_rack_latency)
{
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const auto fl = natives142::flAccess();
    const auto dir = std::filesystem::path (realFlpDir) / "Patches" / "Plugin presets" / "Generators";
    struct Case
    {
        InstrumentKind kind;
        const char* preset;
        int want;
    };
    for (const auto& k : { Case { InstrumentKind::harmless, "Harmless/Leads/Venise GOL.fst", 88 },
                           Case { InstrumentKind::harmless, "Harmless/Basses/Boulder AG.fst", 153 },
                           Case { InstrumentKind::harmor, "Harmor/Keyboard/Piano.fst", 153 },
                           Case { InstrumentKind::harmless, "Harmless/Default.fst", 0 } })
    {
        const auto path = (dir / k.preset).string();
        if (! std::filesystem::exists (path))
            continue;
        auto c = natives::channelFromPresetFile (k.kind, path, fl);
        CHECK (c.has_value());
        if (! c)
            continue;
        const auto reported = [&] (int rev) {
            c->engineRev = rev;
            auto in = makeInstrument (k.kind);
            in->prepare (44100.0);
            in->configure (*c, 120.0);
            in->settleNew();
            return in->latencySamples();
        };
        const auto now = reported (10), before = reported (9);
        std::printf ("  %s: latency %d (revision 10), %d (revision 9)\n", k.preset, now, before);
        CHECK (before == 0);
        CHECK (std::abs (now - k.want) <= 2);
    }
}
