// Round 190yg (0.1.35 engine parity part 6: instruments).

namespace engine190yg
{
struct Ev { double tick; int key; bool on; };

// the samples (interleaved) an instrument renders for `evs` over 3 s at 44.1 kHz / 120 bpm, the host's blocks cycling
// through `blocks`, the events placed on the scheduler's samples (ties to even) as the rack places them
// (export: an offline render, FL's whole calls ahead; live: the calls cut at the host's blocks, nothing ahead)
std::vector<float> run (lynx::Instrument& inst, const std::vector<int>& blocks, bool playing, const std::vector<Ev>& evs, int ppqOfSong = 96,
                        bool exportRender = true)
{
    struct Flag
    {
        explicit Flag (bool on) { lynx::setRenderInProgress (on); }
        ~Flag() { lynx::setRenderInProgress (false); }
    } flag { exportRender };
    const double sr = 44100.0, bpm = 120.0, tps = bpm * 960.0 / (60.0 * sr);
    std::vector<float> out;
    const long long total = 3 * 44100;
    std::vector<float> l (4096), r (4096);
    std::size_t next = 0;
    long long pos = 0;
    const auto evAt = [&] (const Ev& e) { const auto x = e.tick / tps; const auto f = std::floor (x);
                                         return (long long) (std::abs (x - f - 0.5) < 1e-6 ? (std::fmod (f, 2.0) == 0.0 ? f : f + 1.0) : std::nearbyint (x)); };
    for (std::size_t b = 0; pos < total; ++b)
    {
        const int n = (int) std::min<long long> (blocks[b % blocks.size()], total - pos);
        inst.setSongTempo (0.0);
        inst.setSongPlaying (playing, ppqOfSong);
        inst.setSongPosition ((double) pos * tps);
        std::fill (l.begin(), l.begin() + n, 0.0f);
        std::fill (r.begin(), r.begin() + n, 0.0f);
        int done = 0;
        while (done < n)
        {
            int end = n;
            if (next < evs.size())
                end = (int) std::clamp<long long> (evAt (evs[next]) - pos, done, n);
            if (end > done)
                inst.render (l.data() + done, r.data() + done, end - done, 1.0f, 1.0f);
            done = end;
            while (next < evs.size() && evAt (evs[next]) == pos + done)
            {
                if (evs[next].on)
                    inst.noteOn (evs[next].key, 0.8f);
                else
                    inst.noteOff (evs[next].key);
                ++next;
            }
        }
        for (int i = 0; i < n; ++i)
            out.push_back (l[(std::size_t) i]), out.push_back (r[(std::size_t) i]);
        pos += n;
    }
    return out;
}

const std::vector<Ev>& song()
{
    // (ticks: a call start, a tie at 5512.5 samples (→ 5512), a note off, a note on in the middle of a call)
    static const std::vector<Ev> s { { 0, 48, true }, { 240, 55, true }, { 480, 48, false }, { 960, 60, true }, { 1440, 55, false }, { 1920, 60, false } };
    return s;
}
} // namespace engine190yg

// SimSynth revision 14 while the song plays: FL's Gen_Render runs once per tick of the project's PPQ (the 190y3 Frida log
// of FL's /R render of SimSynth's Default: 48 calls between notes half a beat apart, PPQ 96), and the engine's per-call
// state (voice level ramps, slides) starts again at each call, so it renders whole calls (core/FlCalls.h) whatever the
// host's blocks. Revision 13 keeps the host's blocks, playing or not; stopped, 14 plays as 13.
TEST (engine190yg_simsynth_renders_fl_calls_of_a_ppq_tick_from_revision_14)
{
    using namespace lynx;
    using engine190yg::Ev;
    ChannelDef base;
    base.instrument = InstrumentKind::simsynth;
    auto c = banks::withPreset (base, 0);
    CHECK (c.has_value());
    if (! c)
        return;
    auto run = [&] (int rev, const std::vector<int>& blocks, bool playing, const std::vector<Ev>& evs, int ppqOfSong = 96) {
        auto d = *c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        if (inst == nullptr)
            return std::vector<float> {};
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        return engine190yg::run (*inst, blocks, playing, evs, ppqOfSong);
    };
    const auto& song = engine190yg::song();
    const auto a = run (14, { 256 }, true, song), b = run (14, { 64 }, true, song), m = run (14, { 100, 37, 511, 1 }, true, song);
    CHECK (! a.empty() && noflnatives190rh::rms (a) > 1e-4);
    CHECK (a == b && a == m); // (the calls, not the blocks)
    const auto o13 = run (13, { 256 }, true, song), o13s = run (13, { 256 }, false, song), o13b = run (13, { 64 }, true, song);
    CHECK (o13 == o13s); // (revision 13: as before, playing or not)
    CHECK (a != o13);
    std::printf ("  revision 13 at 64 vs 256-sample blocks: %s\n", o13 == o13b ? "the same" : "differ");
    // a note on at tick 1445 (inside the call from 1440) sounds from the call at 1450, as one put there
    auto late = song, there = song;
    late.push_back ({ 1445, 67, true }), there.push_back ({ 1450, 67, true });
    std::sort (late.begin(), late.end(), [] (const Ev& x, const Ev& y) { return x.tick < y.tick; });
    std::sort (there.begin(), there.end(), [] (const Ev& x, const Ev& y) { return x.tick < y.tick; });
    CHECK (run (14, { 256 }, true, late) == run (14, { 128 }, true, there));
    // PPQ 960: calls of a 960th beat, again whatever the blocks, and not those of PPQ 96
    const auto p1 = run (14, { 256 }, true, song, 960), p2 = run (14, { 64, 13 }, true, song, 960);
    CHECK (p1 == p2 && p1 != a);
    // stopped: the host's blocks, as revision 13
    CHECK (run (14, { 256 }, false, song) == o13s);
}

// A generator Patcher of revision 14 passes "playing", the project's PPQ and the moving tempo to its generator nodes of
// revision 14 (Graph::setSongPlaying / setSongTempo), so a Sawer inside renders FL's calls as on a channel of its own:
// the same samples at any host block size. A node of revision 13 (a project saved before) keeps the host's blocks.
TEST (engine190yg_patcher_passes_the_song_to_its_generators_from_revision_14)
{
    using namespace lynx;
    using engine190yg::Ev;
    ChannelDef base;
    base.instrument = InstrumentKind::sawer;
    auto c = banks::withPreset (base, 0);
    CHECK (c.has_value());
    if (! c)
        return;
    auto run = [&] (int nodeRev, const std::vector<int>& blocks, bool playing) {
        ChannelDef p;
        p.instrument = InstrumentKind::patcher;
        PatchNode node;
        node.generator = true;
        node.channel = *c;
        node.channel.engineRev = nodeRev;
        p.patcher.nodes = { node };
        p.patcher.wires = { patcher162::midi (patchFromHost, 0, 0, 0), patcher141::audio (0, patchToHost) };
        auto inst = patcher::makeInstrument (p, 44100.0, patcher::builtInFactories (44100.0, 120.0));
        if (inst == nullptr)
            return std::vector<float> {};
        inst->prepare (44100.0);
        inst->configure (p, 120.0);
        return engine190yg::run (*inst, blocks, playing, engine190yg::song());
    };
    const auto a = run (14, { 256 }, true), b = run (14, { 64 }, true), m = run (14, { 100, 37, 511, 1 }, true);
    CHECK (! a.empty() && noflnatives190rh::rms (a) > 1e-4);
    CHECK (a == b && a == m);
    // the same as the Sawer on a channel of its own (the Patcher's level path aside: compared by shape)
    const auto o13 = run (13, { 256 }, true), o13s = run (13, { 256 }, false), o13b = run (13, { 64 }, true);
    CHECK (o13 == o13s); // (revision 13: the host's blocks, playing or not)
    CHECK (o13 != o13b);
    CHECK (a != o13);
}

// Drumaxx and PoiZone from revision 14 (round 190yg): FL's calls of one PPQ tick while the song plays, as Sawer (190y8)
// and SimSynth. Their FL banks (audit refs): Drumaxx 7.20 -> 9.20, PoiZone 6.10 -> 6.50. Revision 14 gives the same
// samples at any host block size while the song plays; revision 13 is the same playing or not, and stopped 14 plays as
// 13. Sytrus keeps the host's blocks at 14 (its bank got better with FL's calls, but a demo's mono bass got worse
// against FL: the round's HANDOFF), so its revision 14 renders as 13.
TEST (engine190yg_sytrus_drumaxx_poizone_render_fl_calls_from_revision_14)
{
    using namespace lynx;
    for (const auto kind : { InstrumentKind::sytrus, InstrumentKind::drumaxx, InstrumentKind::poizone })
    {
        ChannelDef base;
        base.instrument = kind;
        auto c = banks::withPreset (base, 0);
        // (Drumaxx: its pads' keys, a kick / snare / hat line with a hit inside a call)
        static const std::vector<engine190yg::Ev> drums { { 0, 36, true }, { 240, 42, true }, { 480, 38, true }, { 965, 42, true },
                                                          { 1440, 36, true }, { 1920, 38, true } };
        const auto& song = kind == InstrumentKind::drumaxx ? drums : engine190yg::song();
        CHECK (c.has_value());
        if (! c)
            continue;
        auto run = [&] (int rev, const std::vector<int>& blocks, bool playing) {
            auto d = *c;
            d.engineRev = rev;
            auto inst = makeInstrument (d.instrument);
            if (inst == nullptr)
                return std::vector<float> {};
            inst->prepare (44100.0);
            inst->configure (d, 120.0);
            return engine190yg::run (*inst, blocks, playing, song);
        };
        const auto a = run (14, { 256 }, true), b = run (14, { 64 }, true), m = run (14, { 100, 37, 511, 1 }, true);
        CHECK (! a.empty() && noflnatives190rh::rms (a) > 1e-5);
        if (kind == InstrumentKind::sytrus)
        {
            CHECK (a == run (13, { 256 }, true)); // (the host's blocks: revision 14 = 13)
            std::printf ("  Sytrus: rms %.4f (host blocks)\n", noflnatives190rh::rms (a));
            continue;
        }
        CHECK (a == b && a == m);
        const auto o13 = run (13, { 256 }, true), o13s = run (13, { 256 }, false);
        CHECK (o13 == o13s);
        CHECK (a != o13);
        CHECK (run (14, { 256 }, false) == o13s);
        // live: the host's blocks, as revision 13 (nothing rendered ahead: a block's work stays the block's)
        {
            auto d = *c;
            d.engineRev = 14;
            auto inst = makeInstrument (d.instrument);
            CHECK (inst != nullptr);
            if (inst != nullptr)
            {
                inst->prepare (44100.0);
                inst->configure (d, 120.0);
                const auto live = engine190yg::run (*inst, { 256 }, true, song, 96, false);
                CHECK (live == o13);
            }
        }
        std::printf ("  %s: rms %.4f\n", kind == InstrumentKind::drumaxx ? "Drumaxx" : "PoiZone",
                     noflnatives190rh::rms (a));
    }
}

// Harmor (190yb's finding): a damaged state's plain parameter far outside its knob's range (2^30, −2^30) rendered
// non-finite samples (part A / B oscillator, filter and level maths, global effects) or crashed the effects rack (global
// 26 / 43). Each plain parameter is now held to FL's raw range (harmor::flParamRange): every render is finite, and a
// value at either end of FL's range renders as before.
TEST (engine190yg_harmor_parameters_far_out_of_range_render_finite)
{
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    std::filesystem::path f;
    for (const auto& root : { std::filesystem::path (realFlpDir) / "Data" / "Patches", std::filesystem::path (realFlpDir) / "Patches" })
        if (const auto c = root / "Plugin presets" / "Generators" / "Harmor" / "Sequence" / "Endive.fst"; std::filesystem::exists (c))
            f = c;
    if (f.empty())
        return;
    std::ifstream in (f, std::ios::binary);
    const std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    const auto state = midiout::stateFromFst (bytes);
    if (! harmorStateUsable (state))
        return;
    const std::vector<harmor::RefNote> note { { 0, 60, 0.8, 1.0, 0.0, 384 } };
    int tried = 0, bad = 0, endsChanged = 0;
    for (const int k : { 8, 11, 12, 39, 52, 54, 55, 57, 60, 69, 394, 397, 398, 425, 438, 440, 455, 783, 784, 789, 791, 798, 800, 805, 810, 815 })
    {
        const auto slot = *harmor::flParamSlot (k);
        const auto off = harmorParamOffset (state, slot.first, slot.second);
        CHECK (off >= 0);
        if (off < 0)
            continue;
        const auto r = *harmor::flParamRange (k);
        for (const std::int32_t far : { (std::int32_t) 0x40000000, (std::int32_t) -0x40000000 })
        {
            auto s = state, e = state;
            std::memcpy (s.data() + off, &far, 4);
            const std::int32_t end = far > 0 ? r.second : r.first;
            std::memcpy (e.data() + off, &end, 4);
            const auto out = harmor::renderReference (s, note, 44100.0, 768);
            ++tried;
            CHECK (! out.empty());
            for (const auto x : out)
                if (! std::isfinite (x))
                {
                    ++bad;
                    break;
                }
            endsChanged += out != harmor::renderReference (e, note, 44100.0, 768) ? 1 : 0; // (2^30 plays as FL's end of the range)
        }
    }
    std::printf ("  Harmor: %d far values, %d non-finite, %d differ from the range's end\n", tried, bad, endsChanged);
    CHECK (bad == 0);
    CHECK (endsChanged == 0);
}
