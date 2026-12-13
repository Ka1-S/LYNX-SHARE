    // Round 190ts (0.1.33 block E): sleep while stopped (core/Patcher.h Graph::setStoppedSleep, RackRenderer::setStoppedSleep).
    // Two engines play the same song through a stand-in device driven block by block: A sleeps while stopped (as the app),
    // B never (LYNX_STOPPED_SLEEP=0's way). The song: a generator Patcher (LYNX's synth -> a Reeverb 2 node) on insert 1,
    // which holds a Reeverb 2, a Patcher effect (a Fruity Delay 3 node) and Wave Candy. Checked: playing, A renders the
    // very samples of B; after the stop the tails ring on in A exactly as in B; then A's reverb and Patchers sleep (their
    // units stop being run) while Wave Candy keeps running; an editor open on the reverb keeps it awake; a live note while
    // stopped and asleep sounds at once (as loud as in B); playing again renders as B. Included in the app class of Main.cpp;
    // --round190tstest <report> and --selftest "round190ts".
    juce::String round190tsCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        struct StandIn final : juce::AudioIODevice
        {
            StandIn() : juce::AudioIODevice ("round190ts", "test") {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { 44100.0 }; }
            juce::Array<int> getAvailableBufferSizes() override { return { 256 }; }
            int getDefaultBufferSize() override { return 256; }
            juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
            void close() override {}
            bool isOpen() override { return true; }
            void start (juce::AudioIODeviceCallback*) override {}
            void stop() override {}
            bool isPlaying() override { return true; }
            juce::String getLastError() override { return {}; }
            int getCurrentBufferSizeSamples() override { return 256; }
            double getCurrentSampleRate() override { return 44100.0; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override
            {
                juce::BigInteger b;
                b.setRange (0, 2, true);
                return b;
            }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
        };

        // the song
        Song song = Song::makeDefault();
        song.channels.resize (1);
        auto& ch = song.channels[0];
        ch = ChannelDef {};
        ch.name = "Rack";
        ch.instrument = InstrumentKind::patcher;
        ch.mixerTrack = 1;
        {
            PatchNode gen;
            gen.generator = true;
            gen.channel.instrument = InstrumentKind::synth;
            const auto g = patcher::addNode (ch.patcher, gen);
            PatchNode fx;
            fx.effect = makeEffectSlot (EffectKind::reeverb2);
            const auto f = patcher::addNode (ch.patcher, fx);
            PatchWire notes;
            notes.kind = PatchWire::Kind::midi;
            notes.from = patchFromHost;
            notes.to = g;
            ch.patcher.wires.push_back (notes);
            PatchWire a;
            a.from = g;
            a.to = f;
            ch.patcher.wires.push_back (a);
            PatchWire o;
            o.from = f;
            o.to = patchToHost;
            ch.patcher.wires.push_back (o);
        }
        song.mixer = Song::defaultMixer (2);
        auto delayRack = makeEffectSlot (EffectKind::patcher);
        {
            PatchNode d;
            d.effect = makeEffectSlot (EffectKind::fruityDelay3);
            const auto n = patcher::addNode (delayRack.patcher, d);
            PatchWire in;
            in.from = patchFromHost;
            in.to = n;
            delayRack.patcher.wires.push_back (in);
            PatchWire out;
            out.from = n;
            out.to = patchToHost;
            delayRack.patcher.wires.push_back (out);
        }
        song.mixer[1].effects = { makeEffectSlot (EffectKind::reeverb2), delayRack, makeEffectSlot (EffectKind::waveCandy) };
        for (auto& e : song.mixer[1].effects)
            e.smartDisable = false; // (FL's per-slot smart disable off, as in most FL projects: only the stopped sleep acts)
        song.patterns.resize (1);
        song.patterns[0].notes.clear();
        {
            Note n;
            n.channel = 0;
            n.start = 0;
            n.length = ppq / 4;
            n.key = 60;
            n.velocity = 0.8f;
            song.patterns[0].notes.push_back (n);
        }
        song.mode = PlayMode::pattern;

        auto device = std::make_unique<StandIn>();
        auto makeEngine = [&] (bool sleeps) {
            auto e = std::make_unique<AudioEngine> (true, 0, false, true); // (ready to play, no device: driven by hand below)
            e->setStoppedSleep (sleeps);
            e->setSong (song);
            e->dispatchPendingMessages();
            e->deviceCallback().audioDeviceAboutToStart (device.get());
            return e;
        };
        auto a = makeEngine (true), b = makeEngine (false);
        std::vector<float> al (256), ar (256), bl (256), br (256);
        juce::AudioIODeviceCallbackContext context;
        auto block = [&] (AudioEngine& e, std::vector<float>& l, std::vector<float>& r) {
            float* outs[] = { l.data(), r.data() };
            e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
        };
        auto peak = [] (const std::vector<float>& l, const std::vector<float>& r) {
            float p = 0.0f;
            for (std::size_t i = 0; i < l.size(); ++i)
                p = std::max (p, std::max (std::abs (l[i]), std::abs (r[i])));
            return p;
        };
        auto both = [&] { block (*a, al, ar); block (*b, bl, br); };
        auto settle = [&] { a->dispatchPendingMessages(); b->dispatchPendingMessages(); };

        // 1. playing: the same samples (1.5 s, the note every bar)
        a->play();
        b->play();
        settle();
        bool same = true;
        float loudest = 0.0f;
        for (int k = 0; k < 260; ++k)
        {
            both();
            same = same && al == bl && ar == br;
            loudest = std::max (loudest, peak (bl, br));
        }
        check ("playing: the engine that sleeps when stopped renders the very samples of one that never does", same && loudest > 0.01f,
               "peak " + juce::String (loudest, 4));

        // 2. stopped: the tails ring on, the same samples, until they have fallen below -96 dBFS
        a->stop();
        b->stop();
        settle();
        int ringing = 0, firstDiff = -1, lastLoudB = -1;
        float largest = 0.0f;
        for (int k = 0; k < 2600; ++k) // (15 s: the delay's echoes fall below -96 dBFS, then its 4 s hold)
        {
            both();
            if (peak (bl, br) >= 1.0e-4f)
                lastLoudB = k;
            if (peak (al, ar) > 1.0e-4f)
                ++ringing;
            if (firstDiff < 0 && ! (al == bl && ar == br))
                firstDiff = k;
            for (std::size_t i = 0; i < 256; ++i)
                largest = std::max (largest, std::max (std::abs (al[i] - bl[i]), std::abs (ar[i] - br[i])));
            if (k % 100 == 0)
                settle();
        }
        check ("after the stop the reverbs and the delay ring on (tails)", ringing > 40, juce::String (ringing) + " blocks above -80 dBFS");
        // (each unit sleeps once its own input and output stayed below -96 dBFS past its tail: the output may differ from the
        // one of the engine that never sleeps by those residues, never by more)
        check ("... the same samples as without the sleep but for residues below -96 dBFS", largest < 1.5849e-5f,
               "first difference at block " + juce::String (firstDiff) + ", last above -80 dBFS " + juce::String (lastLoudB) + ", largest difference "
                   + juce::String (largest, 8));

        // 3. asleep: the reverb slot and the channel's Patcher are no longer run, Wave Candy is
        auto unitsNow = [] (AudioEngine& e) {
            return std::array<std::uint64_t, 4> { e.effectUnitNanoseconds (1, 0), e.effectUnitNanoseconds (1, 1), e.effectUnitNanoseconds (1, 2),
                                                  e.channelUnitNanoseconds (0) };
        };
        // (round 190xv: the Patcher slot's share is a time ratio, so one preemption inside A's window (~2 ms seen on a loaded
        // CI runner) could fail it; up to 5 windows of 200 blocks, the first one that holds counts. The two "never run" parts
        // must hold in every window.)
        auto a0 = unitsNow (*a), b0 = unitsNow (*b), a1 = a0, b1 = b0;
        bool asleep = false, neverRun = true;
        int windows = 0;
        while (windows < 5 && ! asleep)
        {
            ++windows;
            a0 = unitsNow (*a);
            b0 = unitsNow (*b);
            for (int k = 0; k < 200; ++k)
                both();
            a1 = unitsNow (*a);
            b1 = unitsNow (*b);
            neverRun = neverRun && a1[0] == a0[0] && a1[3] == a0[3];
            asleep = neverRun && (a1[1] - a0[1]) * 4 < (b1[1] - b0[1]) + 1;
            if (! neverRun)
                break;
        }
        const auto detail = "A reverb " + juce::String ((juce::int64) (a1[0] - a0[0])) + " ns, Patcher slot " + juce::String ((juce::int64) (a1[1] - a0[1]))
                            + " ns, Wave Candy " + juce::String ((juce::int64) (a1[2] - a0[2])) + " ns, channel " + juce::String ((juce::int64) (a1[3] - a0[3]))
                            + " ns; B reverb " + juce::String ((juce::int64) (b1[0] - b0[0])) + " ns; window " + juce::String (windows) + " of 5";
        check ("stopped and silent: the built-in reverb sleeps, the Patcher slot's graph and the generator Patcher sleep", asleep, detail);
        check ("... Wave Candy (an analyser) keeps running, and B runs everything", a1[2] > a0[2] && b1[0] > b0[0] && b1[3] > b0[3], detail);
        // an editor open on the reverb keeps it awake
        if (auto* times = a->getProcessTimes())
        {
            const auto key = (std::size_t) maxEffectSlots;
            times->editorsOpen[key].fetch_add (1);
            const auto e0 = a->effectUnitNanoseconds (1, 0);
            for (int k = 0; k < 20; ++k)
                both();
            check ("an editor open on the slot keeps it awake while stopped", a->effectUnitNanoseconds (1, 0) > e0);
            times->editorsOpen[key].fetch_sub (1);
            for (int k = 0; k < 900; ++k) // (asleep again after its hold)
                both();
        }
        else
            check ("the engine's process times", false);

        // 4. a live note while stopped and asleep: it sounds at once, as loud as in B
        a->sendLiveNote (0, 67, 0.8f, true);
        b->sendLiveNote (0, 67, 0.8f, true);
        float pa = 0.0f, pb = 0.0f, diff = 0.0f;
        for (int k = 0; k < 40; ++k)
        {
            both();
            pa = std::max (pa, peak (al, ar));
            pb = std::max (pb, peak (bl, br));
            for (std::size_t i = 0; i < 256; ++i)
                diff = std::max (diff, std::max (std::abs (al[i] - bl[i]), std::abs (ar[i] - br[i])));
            if (k == 2)
                check ("a live note while asleep: heard in its first blocks", pa > 0.01f, "peak " + juce::String (pa, 4));
        }
        a->sendLiveNote (0, 67, 0.0f, false);
        b->sendLiveNote (0, 67, 0.0f, false);
        check ("... as in the engine that never sleeps (the slept reverb's residue below -96 dBFS only)", pb > 0.01f && diff < 1.0e-3f,
               "peak " + juce::String (pa, 4) + " / " + juce::String (pb, 4) + ", largest difference " + juce::String (diff, 7));
        for (int k = 0; k < 1900; ++k)
            both();

        // 5. playing again: the units run again
        const auto p0 = unitsNow (*a);
        a->play();
        b->play();
        settle();
        float again = 0.0f;
        for (int k = 0; k < 120; ++k)
        {
            both();
            again = std::max (again, peak (al, ar));
        }
        const auto p1 = unitsNow (*a);
        check ("playing again: everything runs and sounds", p1[0] > p0[0] && p1[1] > p0[1] && p1[3] > p0[3] && again > 0.01f);
        a->stop();
        b->stop();
        a->deviceCallback().audioDeviceStopped();
        b->deviceCallback().audioDeviceStopped();
        a.reset();
        b.reset();
        return result;
    }
