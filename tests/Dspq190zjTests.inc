// Round 190zj (sub-round dspq, 0.1.35 DSP quality rows; ChannelDef::engineRev 21).
//  - Fruity DX10 (row A-FruityDX10:2.0:0c29f0): while the song plays, revision 21 renders FL's calls (one per tick of the
//    project's PPQ, from FL's tick sample, ties to even; an export renders whole calls ahead: core/FlCalls.h). The
//    plugin-wide vibrato oscillator is stepped by every sounding voice a call at a time, so two overlapping voices with
//    vibrato read FL's values only when the calls are FL's (FL's bank presets Violin / Space Pad, measured in NOTES.md).
//  - Patcher (row B-Patcher:2.0:b16f21): revision 21 hands the channel's gains to its generator nodes and puts none on
//    its output, as FL hands the hosted generators the Patcher channel's Final.Vol / Final.Pan (FL's render tests
//    "Patcher (generator)" and "Sytrus" are bit-identical).

namespace dspq190zj
{
// a DX10 channel from LYNX's own bank whose patch has vibrato (FM Organ: Vibrato 0.22, LFO 0.55)
inline std::optional<lynx::ChannelDef> dx10Vibrato()
{
    lynx::ChannelDef base;
    base.instrument = lynx::InstrumentKind::dx10;
    return lynx::banks::withPreset (base, 3);
}
} // namespace dspq190zj

// Revision 21: the same samples at any host block size while the song plays (FL's calls); two notes overlap (the second
// starts while the first releases), so the shared vibrato oscillator is stepped by both voices. Revision 20 cuts the calls
// at the host's blocks (its samples depend on them) and differs from 21.
TEST (dspq190zj_dx10_renders_fl_calls_from_revision_21)
{
    using namespace lynx;
    using engine190yg::Ev;
    const auto c = dspq190zj::dx10Vibrato();
    CHECK (c.has_value());
    if (! c)
        return;
    const auto run = [&] (int rev, const std::vector<int>& blocks) {
        auto d = *c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        if (inst == nullptr)
            return std::vector<float> {};
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        // (ticks at 960 PPQ: notes on the beat, the second while the first one releases, a third on a call boundary)
        static const std::vector<Ev> song { { 0, 60, true }, { 480, 60, false }, { 480, 67, true }, { 1440, 67, false }, { 1440, 72, true },
                                            { 2400, 72, false } };
        return engine190yg::run (*inst, blocks, true, song);
    };
    const auto a = run (21, { 512 }), b = run (21, { 64 }), m = run (21, { 100, 37, 511, 1 });
    CHECK (! a.empty() && noflnatives190rh::rms (a) > 1e-4);
    CHECK (a == b && a == m);
    const auto o = run (20, { 512 }), ob = run (20, { 100, 37, 511, 1 });
    CHECK (! o.empty() && noflnatives190rh::rms (o) > 1e-4);
    CHECK (o != ob); // (revision 20: the host's blocks cut the calls)
    CHECK (a != o);
}

// Revision 21: a generator Patcher renders its nodes with the channel's gains and its output at unit gain. For a node
// whose engine applies the gains linearly (LYNX's Kick) the result is the same level as revision 20's; the gains still act
// (half the volume, half the output).
TEST (dspq190zj_patcher_hands_its_gains_to_generator_nodes_from_revision_21)
{
    using namespace lynx;
    const auto run = [] (int rev, float gl, float gr) {
        ChannelDef p;
        p.instrument = InstrumentKind::patcher;
        p.engineRev = rev;
        PatchNode node;
        node.generator = true;
        node.channel.instrument = InstrumentKind::kick;
        p.patcher.nodes = { node };
        p.patcher.wires = { patcher162::midi (patchFromHost, 0, 0, 0), patcher141::audio (0, patchToHost) };
        auto inst = patcher::makeInstrument (p, 44100.0, patcher::builtInFactories (44100.0, 120.0));
        std::vector<float> out;
        if (inst == nullptr)
            return out;
        inst->prepare (44100.0);
        inst->configure (p, 120.0);
        inst->noteOn (60, 0.8f);
        std::vector<float> l (256), r (256);
        for (int b = 0; b < 40; ++b)
        {
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            inst->render (l.data(), r.data(), 256, gl, gr);
            for (int i = 0; i < 256; ++i)
                out.push_back (l[(std::size_t) i]), out.push_back (r[(std::size_t) i]);
        }
        return out;
    };
    const auto a21 = run (21, 0.7f, 0.4f), a20 = run (20, 0.7f, 0.4f), h21 = run (21, 0.35f, 0.2f);
    CHECK (! a21.empty() && noflnatives190rh::rms (a21) > 1e-3);
    CHECK (a21.size() == a20.size() && a21.size() == h21.size());
    double worst = 0.0, half = 0.0;
    for (std::size_t i = 0; i < a21.size() && i < a20.size() && i < h21.size(); ++i)
    {
        worst = std::max (worst, (double) std::abs (a21[i] - a20[i]));
        half = std::max (half, (double) std::abs (2.0f * h21[i] - a21[i]));
    }
    std::printf ("  patcher generator gains: |rev21 - rev20| max %.3g, |2 * half - full| max %.3g\n", worst, half);
    CHECK (worst < 1e-6); // (a linear engine: the same samples up to float rounding)
    CHECK (half < 1e-6);
}
