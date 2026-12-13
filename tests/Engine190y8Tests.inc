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

// Sawer revision 13 while the song plays: FL calls a native generator once per tick of the project's PPQ (Frida on FL's
// /R render: at PPQ 96, call k from sample rint (k · 229.6875) at 120 bpm / 44.1 kHz, ties to even; PPQ 960: 22 / 23
// samples) and Sawer's control chunks start again at each call, so the engine renders whole calls, whatever the host's
// blocks: the same samples at any block size. A note inside a call starts at the next one, as in FL. Revision 12 keeps
// the host's blocks, playing or not.
TEST (engine190y8_sawer_renders_fl_calls_of_a_ppq_tick_from_revision_13)
{
    using namespace lynx;
    ChannelDef base;
    base.instrument = InstrumentKind::sawer;
    auto c = banks::withPreset (base, 0);
    CHECK (c.has_value());
    if (! c)
        return;
    struct Ev { double tick; int key; bool on; };
    const double sr = 44100.0, bpm = 120.0, tps = bpm * 960.0 / (60.0 * sr);
    // (ticks: a call start, a tie at 5512.5 samples (→ 5512), a note off, a note on in the middle of a call)
    auto run = [&] (int rev, const std::vector<int>& blocks, bool playing, const std::vector<Ev>& evs, int ppqOfSong = 96) {
        auto d = *c;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        std::vector<float> out;
        if (inst == nullptr)
            return out;
        inst->prepare (sr);
        inst->configure (d, bpm);
        lynx::setRenderInProgress (true); // (round 190yg: FL's whole calls ahead are an export's; live cuts them at the blocks)
        struct Clear { ~Clear() { lynx::setRenderInProgress (false); } } clear;
        const long long total = 3 * 44100;
        std::vector<float> l (4096), r (4096);
        std::size_t next = 0;
        long long pos = 0;
        for (std::size_t b = 0; pos < total; ++b)
        {
            const int n = (int) std::min<long long> (blocks[b % blocks.size()], total - pos);
            inst->setSongPlaying (playing, ppqOfSong);
            inst->setSongPosition ((double) pos * tps);
            std::fill (l.begin(), l.begin() + n, 0.0f);
            std::fill (r.begin(), r.begin() + n, 0.0f);
            int done = 0;
            while (done < n)
            {
                // the event's sample as the scheduler places it (ties to even)
                const auto evAt = [&] (const Ev& e) { const auto x = e.tick / tps; const auto f = std::floor (x);
                                                     return (long long) (std::abs (x - f - 0.5) < 1e-6 ? (std::fmod (f, 2.0) == 0.0 ? f : f + 1.0) : std::nearbyint (x)); };
                int end = n;
                if (next < evs.size())
                    end = (int) std::clamp<long long> (evAt (evs[next]) - pos, done, n);
                if (end > done)
                    inst->render (l.data() + done, r.data() + done, end - done, 1.0f, 1.0f);
                done = end;
                while (next < evs.size() && evAt (evs[next]) == pos + done)
                {
                    if (evs[next].on)
                        inst->noteOn (evs[next].key, 0.8f);
                    else
                        inst->noteOff (evs[next].key);
                    ++next;
                }
            }
            for (int i = 0; i < n; ++i)
                out.push_back (l[(std::size_t) i]), out.push_back (r[(std::size_t) i]);
            pos += n;
        }
        return out;
    };
    const std::vector<Ev> song { { 0, 48, true }, { 240, 55, true }, { 480, 48, false }, { 960, 60, true }, { 1440, 55, false }, { 1920, 60, false } };
    const auto a = run (13, { 256 }, true, song), b = run (13, { 64 }, true, song), m = run (13, { 100, 37, 511, 1 }, true, song);
    CHECK (! a.empty() && noflnatives190rh::rms (a) > 1e-4);
    CHECK (a == b && a == m); // (the calls, not the blocks)
    const auto o12 = run (12, { 256 }, true, song), o12s = run (12, { 256 }, false, song), o12b = run (12, { 64 }, true, song);
    CHECK (o12 == o12s); // (revision 12: as before, playing or not)
    CHECK (o12 != o12b); // (its blocks show: control chunks start again at each)
    CHECK (a != o12);
    // a note on at tick 1445 (inside the call from 1440) sounds from the call at 1450, as one put there
    auto late = song, there = song;
    late.push_back ({ 1445, 67, true }), there.push_back ({ 1450, 67, true });
    std::sort (late.begin(), late.end(), [] (const Ev& x, const Ev& y) { return x.tick < y.tick; });
    std::sort (there.begin(), there.end(), [] (const Ev& x, const Ev& y) { return x.tick < y.tick; });
    CHECK (run (13, { 256 }, true, late) == run (13, { 128 }, true, there));
    // PPQ 960: calls of a 960th beat, again whatever the blocks, and not those of PPQ 96
    const auto p1 = run (13, { 256 }, true, song, 960), p2 = run (13, { 64, 13 }, true, song, 960);
    CHECK (p1 == p2 && p1 != a);
    // stopped: the host's blocks (live playing answers at once)
    const auto s1 = run (13, { 256 }, false, song), s2 = run (13, { 64 }, false, song);
    CHECK (s1 != a && s1 != s2);
}
