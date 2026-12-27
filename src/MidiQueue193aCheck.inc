    // Round 193a: notes from two sides at once. A keyboard plays on its MIDI thread while the window sends notes too (the note pads of a
    // controller's profile, a game controller): both go into the same queues to the audio thread and to the recorder, which take one
    // sender at a time. Every note has to be recorded once, and none may sound on. And the audio callback takes none of the locks on
    // that way: it runs through while all of them are held.
    // Included in the app class of Main.cpp; --midiqueue193atest <report> and --selftest "midiqueue193a".
    juce::String midiQueue193aCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        struct Device final : juce::AudioIODevice
        {
            Device() : juce::AudioIODevice ("midiqueue193a", "test") {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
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
            double getCurrentSampleRate() override { return 48000.0; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override { return juce::BigInteger (3); }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
        };
        Device device; // (outlives the engine)
        AudioEngine e (true, 0, false, true);
        auto s = Song::makeDefault();
        s.channels.assign (1, ChannelDef {});
        s.channels[0].name = "Held";
        s.channels[0].instrument = InstrumentKind::synth;
        s.patterns.assign (1, Pattern {});
        s.currentPattern = 0;
        s.patterns[0].lengthTicks = 64 * s.barTicks();
        s.mode = PlayMode::pattern;
        e.setSong (s);
        e.setSelectedChannel (0);
        e.dispatchPendingMessages();
        e.deviceCallback().audioDeviceAboutToStart (&device);
        const auto block = [&e] {
            std::array<float, 256> l {}, r {};
            float* outs[] = { l.data(), r.data() };
            juce::AudioIODeviceCallbackContext context;
            e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
            auto peak = 0.0f;
            for (const auto v : l)
                peak = juce::jmax (peak, std::abs (v));
            return peak;
        };
        auto options = e.getRecordOptions();
        options.recordNotes = true;
        options.recordAudio = options.recordAutomation = options.waitForInput = false;
        options.countInBars = options.quantise = options.preRollBars = options.postRollBars = 0;
        e.setRecordOptions (options);

        constexpr int bursts = 150, notesEach = 20;
        // A burst from each side, then time for the audio thread and the recorder to take it: the queues never fill up, so every
        // note lost was lost between the senders. `together`: both at the same moment; else one after the other, as a measure.
        const auto record = [&] (bool together) {
            e.stop();
            e.setSong (s);
            e.rewind();
            e.setRecording (true);
            e.play();
            std::atomic<bool> go { true };
            std::atomic<int> blocks { 0 }, start { 0 }, done { 0 };
            std::thread audio ([&] {
                while (go.load())
                {
                    block();
                    blocks.fetch_add (1);
                    juce::Thread::sleep (2);
                }
            });
            const auto pair = [&] (int key, bool window) {
                for (const auto& m : { juce::MidiMessage::noteOn (1, key, (juce::uint8) 100), juce::MidiMessage::noteOff (1, key) })
                    if (window)
                        e.injectMidiInput (m);
                    else
                        e.midiCallback().handleIncomingMidiMessage (nullptr, m);
            };
            std::thread keyboard ([&] {
                for (int b = 1; b <= bursts; ++b)
                {
                    while (start.load() < b)
                        std::this_thread::yield();
                    for (int k = 0; k < notesEach; ++k)
                        pair (30 + k, false);
                    done.store (b);
                }
            });
            for (int b = 1; b <= bursts; ++b)
            {
                start.store (b);
                while (! together && done.load() < b)
                    std::this_thread::yield();
                for (int k = 0; k < notesEach; ++k)
                    pair (60 + k, true);
                while (done.load() < b)
                    std::this_thread::yield();
                const auto until = blocks.load() + 3;
                while (blocks.load() < until)
                    juce::Thread::sleep (1);
                e.dispatchPendingMessages();
                e.timerCallbackForTests();
            }
            e.stop();
            go = false;
            keyboard.join();
            audio.join();
            block();
            e.dispatchPendingMessages();
            e.timerCallbackForTests();
            e.setRecording (false);
            const auto notes = (int) e.getSong().activePattern().notes.size();
            for (int k = 0; k < 800; ++k)
                block();
            auto after = 0.0f;
            for (int k = 0; k < 30; ++k)
                after = juce::jmax (after, block());
            return std::pair { notes, after };
        };
        constexpr auto all = 2 * bursts * notesEach;
        const auto [inTurn, afterTurns] = record (false);
        check ("a keyboard and the window in turn: every note recorded once, none sounds on", inTurn == all && afterTurns < 0.0001f,
               juce::String (inTurn) + " of " + juce::String (all) + ", then " + juce::String (afterTurns, 6));
        const auto [atOnce, afterBoth] = record (true);
        check ("a keyboard and the window at once: every note recorded once, none sounds on", atOnce == all && afterBoth < 0.0001f,
               juce::String (atOnce) + " of " + juce::String (all) + ", then " + juce::String (afterBoth, 6));

        // the audio callback while midiInputLock, claimLock, midiPrefsLock, coarseStampLock and scoreLogLock are held
        {
            e.setSong (s);
            e.play();
            e.injectMidiInput (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
            std::atomic<int> done { 0 };
            std::thread audio;
            auto through = false;
            e.holdMidiLocksForTest ([&] {
                audio = std::thread ([&] {
                    for (int k = 0; k < 400; ++k)
                    {
                        block();
                        done.fetch_add (1);
                    }
                });
                const auto from = juce::Time::getMillisecondCounter();
                while (done.load() < 400 && juce::Time::getMillisecondCounter() - from < 20000)
                    juce::Thread::sleep (1);
                through = done.load() == 400;
            });
            audio.join();
            check ("the audio callback runs through while midiInputLock, claimLock, midiPrefsLock, coarseStampLock and scoreLogLock are held", through,
                   juce::String (done.load()) + " of 400 blocks");
            e.injectMidiInput (juce::MidiMessage::noteOff (1, 60));
            e.stop();
        }
        e.deviceCallback().audioDeviceStopped();
        return result;
    }
