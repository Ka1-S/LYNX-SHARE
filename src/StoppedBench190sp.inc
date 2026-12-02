    // Round 190sp (0.1.33 perf block E, QUEUE item 41): what the engine's device callback costs while the song is STOPPED,
    // for instruction-count compares between versions (8 x Surge XT stopped: 0.1.32's release build measured 8.2 % of a core
    // on Windows against 5.9 % before). Included in the app class of Main.cpp.
    //   LYNX --stoppedbench190sp project.(flp|lynx) report.txt [--blocks N] [--warmup W] [--settle S] [--buffer B] [--rate R]
    // The project opens in an engine of its own (no window, no audio device); a stand-in device of B samples at R Hz is
    // started and its callback driven by hand on the message thread: W warm-up blocks at about the device's pace (the
    // message thread runs between them, so the graph, the plugins' messages and the timers settle; at least S seconds),
    // then N blocks in a row, measured. Under callgrind (valgrind's callgrind.h at build time) the counters are zeroed
    // before the N blocks and dumped after them ("stopped-blocks"), so the dump holds those blocks only, every thread.
    // LYNX_BENCH_PLUGIN=<plugin file> adds a plugin file to the engine's plugin list first (a Linux build of a plugin the
    // project names). The report: the time per block, the output's peak, the hosted plugins.
    void runStoppedBench190sp (const juce::File& project, const juce::File& report, int blocks, int warmup, double settle, int block, double rate)
    {
        struct StandIn final : juce::AudioIODevice
        {
            StandIn (int b, double r) : juce::AudioIODevice ("stoppedbench", "test"), block (b), rate (r) {}
            const int block;
            const double rate;
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { rate }; }
            juce::Array<int> getAvailableBufferSizes() override { return { block }; }
            int getDefaultBufferSize() override { return block; }
            juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
            void close() override {}
            bool isOpen() override { return true; }
            void start (juce::AudioIODeviceCallback*) override {}
            void stop() override {}
            bool isPlaying() override { return true; }
            juce::String getLastError() override { return {}; }
            int getCurrentBufferSizeSamples() override { return block; }
            double getCurrentSampleRate() override { return rate; }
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
        auto text = std::make_shared<juce::String>();
        auto step = [report, text] (const juce::String& line) { *text << line << "\n"; report.replaceWithText (*text); };
        const auto finish = [this, step] (bool ok) {
            step (juce::String ("result=") + (ok ? "OK" : "FAIL"));
            setApplicationReturnValue (ok ? 0 : 1);
            engine.reset();
            quit();
        };
        step ("stopped bench (round 190sp): " + project.getFullPathName() + ", blocks of " + juce::String (block) + " at "
              + juce::String (rate, 0) + " Hz, " + juce::String (warmup) + " warm-up blocks (>= " + juce::String (settle, 1) + " s), "
              + juce::String (blocks) + " measured");
        // LYNX_BENCH_WORKERS=<n>: the engine's extra renderer threads (default: by the CPU's cores, as the app); 0 = every
        // block on the calling thread (an instruction count without the workers' timing-dependent waits)
        const auto workers = juce::SystemStats::getEnvironmentVariable ("LYNX_BENCH_WORKERS", "-1").getIntValue();
        engine = std::make_unique<lynx::AudioEngine> (true, workers);
        engine->getDeviceManager().closeAudioDevice(); // the engine's callback is driven by hand below
        step ("renderer threads: " + juce::String (workers < 0 ? "by the cores" : juce::String (workers)));
        if (const auto plugin = juce::SystemStats::getEnvironmentVariable ("LYNX_BENCH_PLUGIN", {}); plugin.isNotEmpty())
            step ("plugin file " + plugin + ": " + juce::String (engine->getPluginHost().addPluginFile (juce::File (plugin))) + " types");
        juce::String error;
        auto loaded = true;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        if (project.hasFileExtension ("flp") || project.hasFileExtension ("als")) // (round 190ts: a Live set too)
            loaded = engine->importFlpFile (project, error);
        else if (auto song = lynx::ProjectFile::load (project, error))
            engine->setSong (std::move (*song));
        else
            loaded = false;
        if (! loaded)
        {
            step ("FAIL open: " + error);
            finish (false);
            return;
        }
        step ("opened in " + juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0) + " ms; channels "
              + juce::String ((int) engine->getSong().channels.size()) + ", hosted plugins on channels "
              + juce::String ((int) std::count_if (engine->getSong().channels.begin(), engine->getSong().channels.end(),
                                                   [] (const auto& c) { return c.instrument == lynx::InstrumentKind::plugin && ! c.plugin.id.empty(); })));
        auto device = std::make_shared<StandIn> (block, rate);
        engine->deviceCallback().audioDeviceAboutToStart (device.get());
        engine->stop();
        // round 190ts: LYNX_BENCH_PLAY=1 plays the song instead (the memory of a project while it plays)
        const auto playing = juce::SystemStats::getEnvironmentVariable ("LYNX_BENCH_PLAY", "0") == "1";
        if (playing)
            engine->play();
        struct State
        {
            std::vector<float> l, r;
            int warmed = 0;
            double started = 0.0;
        };
        auto state = std::make_shared<State>();
        state->l.resize ((std::size_t) block);
        state->r.resize ((std::size_t) block);
        state->started = juce::Time::getMillisecondCounterHiRes();
        auto tick = std::make_shared<std::function<void()>>();
        *tick = [this, step, finish, state, device, weakTick = std::weak_ptr (tick), blocks, warmup, settle, block, rate] {
            const auto self = weakTick.lock();
            if (self == nullptr || engine == nullptr)
                return;
            auto& cb = engine->deviceCallback();
            float* outs[] = { state->l.data(), state->r.data() };
            juce::AudioIODeviceCallbackContext context;
            const auto perTick = juce::jmax (1, (int) (0.05 * rate / block)); // (~50 ms of audio, then the message thread runs)
            for (int k = 0; k < perTick && state->warmed < warmup; ++k, ++state->warmed)
                cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
            const auto waited = (juce::Time::getMillisecondCounterHiRes() - state->started) / 1000.0;
            if (state->warmed < warmup || waited < settle)
            {
                juce::Timer::callAfterDelay (juce::jmax (1, (int) (perTick * block * 1000.0 / rate)), [self] { (*self)(); });
                return;
            }
            step ("warm-up: " + juce::String (state->warmed) + " blocks in " + juce::String (waited, 1) + " s");
            float peak = 0.0f;
           #if LYNX_STOPPEDBENCH_CALLGRIND
            CALLGRIND_ZERO_STATS;
           #endif
            const auto m0 = juce::Time::getMillisecondCounterHiRes();
            for (int k = 0; k < blocks; ++k)
            {
                cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
                peak = juce::jmax (peak, juce::FloatVectorOperations::findMaximum (state->l.data(), block),
                                   -juce::FloatVectorOperations::findMinimum (state->l.data(), block));
            }
            const auto ms = juce::Time::getMillisecondCounterHiRes() - m0;
           #if LYNX_STOPPEDBENCH_CALLGRIND
            CALLGRIND_DUMP_STATS_AT ("stopped-blocks");
           #endif
            step ("measured: " + juce::String (blocks) + " blocks in " + juce::String (ms, 1) + " ms = " + juce::String (1000.0 * ms / blocks, 2)
                  + " us per block (" + juce::String (100.0 * ms / (blocks * block * 1000.0 / rate), 2) + " % of the device's time); output peak "
                  + juce::String (peak, 6));
            step ("memory (round 190ts): " + processMemory190ts()); // (the engine, its plugins and the app around them)
            // round 190ts: the heaviest units of the engine's next 2 s window (its CPU meter's list), the measured blocks in it
            juce::Timer::callAfterDelay (2300, [this, step, finish, device] {
                if (engine == nullptr)
                    return;
                for (const auto& u : engine->getHeaviestUnits())
                    step ("unit: " + u.name + " " + juce::String (100.0 * u.load, 2) + " %");
                engine->deviceCallback().audioDeviceStopped();
                finish (true);
            });
        };
        juce::Timer::callAfterDelay (200, [tick] { (*tick)(); });
    }
