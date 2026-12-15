// Round 190zf, sub-round fxinst (0.1.35 effects / instruments parity): GMS renders FL's calls (ChannelDef::engineRev 20),
// Distructor's third-slot chorus starts from the default plug-in's set-up (EffectSlot::engineRev 20), Drumpad's first
// noise state and MIDI velocity, DrumSynth Live's calls and cut voices (ChannelDef::engineRev 20). Below 20 everything
// renders as before, bit for bit.

namespace fxinst190zf
{
inline bool sameFrom (const std::vector<float>& a, const std::vector<float>& b, std::size_t from)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = from; i < a.size(); ++i)
        if (a[i] != b[i])
            return false;
    return true;
}
inline double maxDiff (const std::vector<float>& a, const std::vector<float>& b, std::size_t from, std::size_t to)
{
    double m = 0.0;
    for (std::size_t i = from; i < std::min ({ to, a.size(), b.size() }); ++i)
        m = std::max (m, (double) std::abs (a[i] - b[i]));
    return m;
}
} // namespace fxinst190zf

// GMS revision 20: FL calls GMS once per tick of the project's PPQ while the song plays (core/FlCalls.h, as Sawer 13 and
// SimSynth 14). GMS's voices draw one shared LCG voice by voice per call, and its end test (the voice reset that draws the
// phases a voice gets when it is used again) runs at a call's start, so a re-used voice only gets FL's phases on FL's
// calls (FL's /R renders of the factory bank: "Default" from +1.7 to -77.8 dB, the 16-bit floor; Sci-Fi Siren, Pad 2 and
// Epic Builder to score 10). Revision 20 is the same at every host block size; 19 keeps the host's blocks; stopped, 20
// plays as 19.
TEST (fxinst190zf_gms_renders_fl_calls_of_a_ppq_tick_from_revision_20)
{
    using namespace lynx;
    using engine190yg::Ev;
    ChannelDef base;
    base.instrument = InstrumentKind::gms;
    auto c = banks::withPreset (base, 0);
    if (! c)
        return; // (GMS's presets come from FL's install)
    auto run = [&] (int rev, const std::vector<int>& blocks, bool playing) {
        auto d = *c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        if (inst == nullptr)
            return std::vector<float> {};
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        return engine190yg::run (*inst, blocks, playing, engine190yg::song());
    };
    const auto a = run (20, { 256 }, true), b = run (20, { 64 }, true), m = run (20, { 100, 37, 511, 1 }, true);
    CHECK (! a.empty() && noflnatives190rh::rms (a) > 1e-4);
    CHECK (a == b && a == m); // (FL's calls, not the host's blocks)
    const auto o18 = run (18, { 256 }, true), o19 = run (19, { 256 }, true), o19s = run (19, { 256 }, false);
    CHECK (o18 == o19); // (before 20: as before)
    CHECK (a != o19);
    CHECK (run (20, { 256 }, false) == o19s); // (stopped: the host's blocks)
    std::printf ("  rms revision 19 %.5f, revision 20 %.5f\n", noflnatives190rh::rms (o19), noflnatives190rh::rms (a));
}

// Distructor, effect revision 20: FL builds the plug-in with its default modules and loads the state into them, so a
// chorus in the third slot is the default plug-in's chorus: Module_x64 set it up with its own initial knobs (time 108/768)
// at 44.1 kHz and at the host rate before the state's knobs arrive, and a different time crossfades from the default
// time over Delay 3's keep-pitch fade (0.1 s) from the first sample (FL's "Default": first 0.1 s from -7.5 to -83 dB, the
// whole render -16.6 -> -82.6 dB, score 5 -> 10; the other eleven factory presets unchanged). Off (the Engine default and
// revisions below 20): as before. After the fade both play the same samples.
TEST (fxinst190zf_distructor_third_chorus_starts_from_the_default_plugin_from_revision_20)
{
    using namespace lynx;
    namespace dt = distructor;
    dt::State st;
    st.modules = { dt::defaultModule (dt::ModuleType::distortion), dt::defaultModule (dt::ModuleType::filter),
                   dt::defaultModule (dt::ModuleType::chorus) };
    st.modules[0].algorithm = 3;
    st.modules[2].p[43] = 1; // ("Default"'s chorus time: 1/768)
    st.order = { 0, 1, 2, 3 };
    const auto in = ym190::drums (44100);
    auto run = [&] (bool on) {
        dt::Engine e;
        e.prepare (44100.0, 512);
        e.setFlStartUp (true);
        e.setDefaultChorus (on);
        e.set (st);
        std::vector<float> l = in, r = in;
        for (std::size_t at = 0; at < l.size(); at += 512)
            e.process (l.data() + at, r.data() + at, (int) std::min<std::size_t> (512, l.size() - at));
        return l;
    };
    const auto off = run (false), on = run (true), on2 = run (true);
    CHECK (on == on2);
    const auto head = fxinst190zf::maxDiff (off, on, 0, 4410), tail = fxinst190zf::maxDiff (off, on, 22050, off.size());
    std::printf ("  max |difference| first 0.1 s %.4f, 0.1-0.2 s %.2g, after 0.5 s %.2g\n", head,
                 fxinst190zf::maxDiff (off, on, 4410, 8820), tail);
    CHECK (head > 1e-2); // (the default time's set fades out over the first 0.1 s)
    CHECK (tail < head * 1e-3); // (then the same set: only the controls' glides from the default knobs remain)
    // a chorus outside the third slot is a new processor (190ym): the law does not touch it
    auto moved = st;
    std::swap (moved.modules[1], moved.modules[2]);
    auto runMoved = [&] (bool on) {
        dt::Engine e;
        e.prepare (44100.0, 512);
        e.setFlStartUp (true);
        e.setDefaultChorus (on);
        e.set (moved);
        std::vector<float> l = in, r = in;
        for (std::size_t at = 0; at < l.size(); at += 512)
            e.process (l.data() + at, r.data() + at, (int) std::min<std::size_t> (512, l.size() - at));
        return l;
    };
    CHECK (runMoved (false) == runMoved (true));
    // through the slot: revision 19 as before, 20 with the law
    EffectSlot slot = makeEffectSlot (EffectKind::distructor);
    slot.state = dt::packBlob (dt::serialize (st), {});
    slot.engineRev = 19;
    const auto s19 = ym190::render (slot, ym190::drums (48000));
    slot.engineRev = 18;
    const auto s18 = ym190::render (slot, ym190::drums (48000));
    slot.engineRev = 20;
    const auto s20 = ym190::render (slot, ym190::drums (48000));
    CHECK (s18 == s19);
    CHECK (s20 != s19);
    CHECK (std::all_of (s20.begin(), s20.end(), [] (float x) { return std::isfinite (x); }));
}

// Drumpad revision 20: engine_x64.dll's voice constructor seeds each voice's noise generator from one process-wide
// generator (x -> x * 0x1c3c718d - 0xaf2c25b, 1000 steps per voice, from 0 at load), so the first hit's mallet noise
// starts from that state (FL's noise presets without "noise retrigger": first hit -36…-40 -> -67 dB); and FL gives
// the voice its velocity as a MIDI value (trunc(127 ln(1 + 10 Init.Vol) / ln 21)), the morph using sqrt(that / 127)
// (DnB MidTom's first hit -45 -> -85 dB). Revision 19 renders as 18.
TEST (fxinst190zf_drumpad_first_noise_state_and_midi_velocity_from_revision_20)
{
    using namespace lynx;
    using engine190yg::Ev;
    ChannelDef base;
    base.instrument = InstrumentKind::drumpad;
    const std::vector<Ev> hits { { 0, 60, true }, { 480, 60, false }, { 960, 60, true }, { 1440, 60, false } };
    int moved = 0, presets = 0;
    for (int i = 0; i < 12; ++i)
    {
        auto c = banks::withPreset (base, i);
        if (! c)
            break;
        auto run = [&] (int rev) {
            auto d = *c;
            d.engineRev = rev;
            auto inst = makeInstrument (d.instrument);
            if (inst == nullptr)
                return std::vector<float> {};
            inst->prepare (44100.0);
            inst->configure (d, 120.0);
            return engine190yg::run (*inst, { 256 }, true, hits);
        };
        const auto o18 = run (18), o19 = run (19), n20 = run (20), n20b = run (20);
        CHECK (o18 == o19);
        CHECK (n20 == n20b);
        CHECK (std::all_of (n20.begin(), n20.end(), [] (float x) { return std::isfinite (x); }));
        ++presets;
        if (n20 != o19)
            ++moved;
    }
    std::printf ("  %d of %d Drumpad presets start elsewhere at revision 20\n", moved, presets);
    CHECK (presets == 0 || moved > 0);
}

// Fruity DrumSynth Live revision 20: FL calls it once per tick of the project's PPQ while the song plays (core/FlCalls.h),
// and a voice cut by a new note (Mono / Group) keeps rendering, drawing the instance's shared noise generator, for four
// calls from the cutting note before it goes (FL's "Extra" kit: hits 2 to 4 from about +5 to -70…-90 dB). Revision 20
// is the same at every host block size while playing; 19 keeps the host's blocks; stopped, 20 plays as 19.
TEST (fxinst190zf_drumsynth_live_renders_fl_calls_and_cut_voices_from_revision_20)
{
    using namespace lynx;
    using engine190yg::Ev;
    ChannelDef base;
    base.instrument = InstrumentKind::drumsynth;
    auto c = banks::withPreset (base, 0);
    if (! c)
        return; // (no bank here)
    // the same key again and again: in a Mono patch each hit cuts the one before
    c->samplePath.clear();
    const auto slot = (std::size_t) drumSynthKeyToSlot (48);
    if (c->modelParams.size() >= (slot + 1) * (std::size_t) drumSynthPatchParams)
        c->modelParams[slot * (std::size_t) drumSynthPatchParams + 24] = 0.0f; // (Mono)
    const std::vector<Ev> hits { { 0, 48, true },   { 240, 48, false }, { 480, 48, true },
                                 { 720, 48, false }, { 960, 48, true },  { 1200, 48, false } };
    auto run = [&] (int rev, const std::vector<int>& blocks, bool playing) {
        auto d = *c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        if (inst == nullptr)
            return std::vector<float> {};
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        return engine190yg::run (*inst, blocks, playing, hits);
    };
    const auto a = run (20, { 256 }, true), b = run (20, { 64 }, true), m = run (20, { 100, 37, 511, 1 }, true);
    CHECK (! a.empty() && noflnatives190rh::rms (a) > 1e-5);
    CHECK (a == b && a == m); // (FL's calls, not the host's blocks)
    const auto o18 = run (18, { 256 }, true), o19 = run (19, { 256 }, true), o19s = run (19, { 256 }, false);
    CHECK (o18 == o19);
    CHECK (a != o19);
    CHECK (run (20, { 256 }, false) == o19s); // (stopped: the host's blocks)
    CHECK (std::all_of (a.begin(), a.end(), [] (float x) { return std::isfinite (x); }));
    std::printf ("  rms revision 19 %.5f, revision 20 %.5f\n", noflnatives190rh::rms (o19), noflnatives190rh::rms (a));
}
