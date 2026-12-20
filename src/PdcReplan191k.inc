    // --pdcreplantest191k report.txt "<LYNX Test Heavy.vst3>" [--buffer N] [--device real|dummy] [--gate] (round 191k-2,
    // audit M-pdcReplan 7ab162: does a re-plan of the delay compensation glitch with a latent hosted plugin?). A song with
    // one audio clip on insert 1, LYNX Test Heavy (tools/testplugin/lynx_test_heavy_vst3.cpp: 512 samples of latency, a
    // few hundred sines per frame of real work) in insert 1's first slot, playing. While it plays the clip is moved 10
    // times (the Playlist's own move: clipops::shiftClipsInTime in editSong, as PlaylistComponent::moveClips) and an
    // insert is put in before insert 1 and taken out again 5 times (the Mixer's "Insert one" and "Delete":
    // mixerops::insertTrack in editSong, mixerops::deleteTracks in editSongStructural): every edit is the app's normal
    // publish, the PDC plan built again each time. No window, no injected input.
    //   device "dummy" (default): a stand-in device whose thread calls the engine's callback block by block at the real
    //   pace (the next call at the previous deadline, as a sound card); "real": the engine's own device (the system's
    //   default output), the callback timed through a pass-through callback.
    // Each callback's time is kept and reported against its budget (block / rate): median / p99 / worst / over budget,
    // for every callback, for the steady ones and for the first blocks after each kind of edit; the edits' own time on the
    // message thread; the plugin's instances (LYNX_TEST_HEAVY_LOG: a re-plan must not make it again); the engine's
    // dropout counters and the lines this run added to the glitch log (audio-glitches.log of the profile).
    // result=SKIP with --device real when no sound card opens (exit 0).
    // result=OK when the plugin played on insert 1 with its latency compensated, every edit came through and the plugin
    // kept its instance; the timing is reported, and fails the run only with --gate (CI runners are too noisy to gate).
    void runPdcReplanTest191k (const juce::File& report, const juce::File& pluginFile, int block, bool realDevice, bool gate)
    {
        // (the stand-in device: a device of its own type in the engine's device manager, whose thread calls the callback at
        // the real pace: each call at the deadline of the one before, as a sound card asks; a call that comes back late is
        // followed at once, and a device far behind skips ahead, as one that dropped blocks)
        struct Paced final : juce::AudioIODevice, private juce::Thread
        {
            Paced (int b, double r) : juce::AudioIODevice ("Paced stand-in", "LYNX paced stand-in"), juce::Thread ("paced stand-in"), block (b), rate (r) {}
            ~Paced() override { close(); }
            const int block;
            const double rate;
            juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { rate }; }
            juce::Array<int> getAvailableBufferSizes() override { return { block }; }
            int getDefaultBufferSize() override { return block; }
            juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override
            {
                close();
                data.setSize (2, block);
                opened = true;
                startThread (juce::Thread::Priority::highest);
                return {};
            }
            void close() override
            {
                stop();
                stopThread (10000);
                opened = false;
            }
            bool isOpen() override { return opened; }
            void start (juce::AudioIODeviceCallback* cb) override
            {
                if (! opened || cb == nullptr)
                    return;
                cb->audioDeviceAboutToStart (this);
                const juce::ScopedLock sl (callbackLock);
                callback = cb;
            }
            void stop() override
            {
                juce::AudioIODeviceCallback* old = nullptr;
                {
                    const juce::ScopedLock sl (callbackLock);
                    old = std::exchange (callback, nullptr);
                }
                if (old != nullptr)
                    old->audioDeviceStopped();
            }
            bool isPlaying() override { return callback != nullptr; }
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
            int getOutputLatencyInSamples() override { return block; }
            int getInputLatencyInSamples() override { return 0; }

        private:
            void run() override
            {
                const auto period = std::chrono::nanoseconds ((std::int64_t) (1.0e9 * block / rate));
                auto next = std::chrono::steady_clock::now();
                while (! threadShouldExit())
                {
                    {
                        const juce::ScopedLock sl (callbackLock);
                        if (callback != nullptr)
                            callback->audioDeviceIOCallbackWithContext (nullptr, 0, data.getArrayOfWritePointers(), 2, block, {});
                    }
                    next += period;
                    const auto now = std::chrono::steady_clock::now();
                    if (next < now - 4 * period)
                        next = now;
                    std::this_thread::sleep_until (next);
                }
            }
            juce::AudioBuffer<float> data;
            juce::CriticalSection callbackLock;
            juce::AudioIODeviceCallback* callback = nullptr;
            bool opened = false;
        };
        struct PacedType final : juce::AudioIODeviceType
        {
            PacedType (int b, double r) : juce::AudioIODeviceType ("LYNX paced stand-in"), block (b), rate (r) {}
            const int block;
            const double rate;
            void scanForDevices() override {}
            juce::StringArray getDeviceNames (bool input) const override { return input ? juce::StringArray() : juce::StringArray ("Paced stand-in"); }
            int getDefaultDeviceIndex (bool input) const override { return input ? -1 : 0; }
            int getIndexOfDevice (juce::AudioIODevice* d, bool input) const override { return d != nullptr && ! input ? 0 : -1; }
            bool hasSeparateInputsAndOutputs() const override { return false; }
            juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
            {
                return out == "Paced stand-in" || out.isEmpty() ? new Paced (block, rate) : nullptr;
            }
        };

        // every callback: when it started, how long it took, its budget and the edit published last before it
        struct Call
        {
            double startMs = 0.0;
            float usedMs = 0.0f, budgetMs = 0.0f;
            int edit = 0;
        };
        struct Timing final : juce::AudioIODeviceCallback
        {
            explicit Timing (juce::AudioIODeviceCallback& e) : engineCallback (e) { calls.resize (1 << 18); }
            juce::AudioIODeviceCallback& engineCallback;
            std::vector<Call> calls;
            std::atomic<int> count { 0 }, edit { 0 };
            std::atomic<bool> recording { false };
            void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int samples,
                                                   const juce::AudioIODeviceCallbackContext& context) override
            {
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                engineCallback.audioDeviceIOCallbackWithContext (in, numIn, out, numOut, samples, context);
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                if (! recording.load (std::memory_order_acquire) || rate <= 0.0)
                    return;
                const auto i = count.load (std::memory_order_relaxed);
                if (i < (int) calls.size())
                {
                    calls[(std::size_t) i] = { t0, (float) (t1 - t0), (float) (1000.0 * samples / rate), edit.load (std::memory_order_acquire) };
                    count.store (i + 1, std::memory_order_release);
                }
            }
            void audioDeviceAboutToStart (juce::AudioIODevice* d) override
            {
                rate = d->getCurrentSampleRate();
                engineCallback.audioDeviceAboutToStart (d);
            }
            void audioDeviceStopped() override { engineCallback.audioDeviceStopped(); }
            void audioDeviceError (const juce::String& e) override { engineCallback.audioDeviceError (e); }
            double rate = 0.0;
        };

        auto text = std::make_shared<juce::String>();
        auto step = [report, text] (const juce::String& line) { *text << line << "\n"; report.replaceWithText (*text); };
        auto ok = std::make_shared<bool> (true);
        auto fail = [step, ok] (const juce::String& why) {
            step ("FAIL " + why);
            *ok = false;
        };
        const auto heavyLog = report.getSiblingFile ("pdcreplan191k-heavy-" + juce::String (juce::Time::currentTimeMillis()) + ".log");
       #if JUCE_WINDOWS
        _putenv_s ("LYNX_TEST_HEAVY_LOG", heavyLog.getFullPathName().toRawUTF8());
       #else
        setenv ("LYNX_TEST_HEAVY_LOG", heavyLog.getFullPathName().toRawUTF8(), 1);
       #endif
        step ("PDC re-plan test (round 191k-2, audit M-pdcReplan 7ab162): device " + juce::String (realDevice ? "real" : "dummy") + ", buffer "
              + juce::String (block) + ", plugin " + pluginFile.getFullPathName());

        // the audio clip: 8 s of a tone with a click every beat (48 kHz stereo), beside the report
        constexpr double clipRate = 48000.0, bpm = 120.0;
        const auto wav = report.getSiblingFile ("pdcreplan191k-clip.wav");
        {
            juce::AudioBuffer<float> b (2, (int) (8.0 * clipRate));
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const auto t = i / clipRate;
                const auto beat = std::fmod (t * bpm / 60.0, 1.0);
                const auto v = (float) (0.25 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t) + (beat < 0.01 ? 0.5 : 0.0));
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
            wav.deleteFile();
            std::unique_ptr<juce::OutputStream> out (wav.createOutputStream());
            std::unique_ptr<juce::AudioFormatWriter> writer (out != nullptr ? juce::WavAudioFormat().createWriterFor (out.get(), clipRate, 2, 24, {}, 0) : nullptr);
            if (writer == nullptr)
            {
                fail ("can't write " + wav.getFullPathName());
                step ("result=FAIL");
                setApplicationReturnValue (1);
                quit();
                return;
            }
            out.release();
            writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }

        engine = std::make_unique<lynx::AudioEngine> (realDevice); // (dummy: no device of the system is opened)
        auto& host = engine->getPluginHost();
        host.addPluginFile (pluginFile);
        std::optional<juce::PluginDescription> heavy;
        for (const auto& type : host.getKnownPlugins().getTypes())
            if (type.pluginFormatName == "VST3" && ! heavy && juce::File (type.fileOrIdentifier).getFileName() == pluginFile.getFileName())
                heavy = type;
        auto finish = std::make_shared<std::function<void()>>();
        auto timing = std::make_shared<Timing> (engine->deviceCallback());
        const auto glitchLog = lynx::AudioEngine::glitchLogFile();
        const auto glitchStart = glitchLog.getSize();
        *finish = [this, step, ok, fail, timing, glitchLog, glitchStart, heavyLog, wav, gate, block] {
            // (the engine's 30 Hz timer writes the glitch log through its file jobs: give it the time it waits between lines)
            juce::Timer::callAfterDelay (2600, [this, step, ok, fail, timing, glitchLog, glitchStart, heavyLog, wav, gate, block] {
                timing->recording.store (false);
                if (engine != nullptr)
                {
                    engine->stop();
                    auto& dm = engine->getDeviceManager();
                    dm.removeAudioCallback (timing.get());
                    dm.closeAudioDevice();
                }
                const auto stats = engine != nullptr ? engine->getRtStats().snapshot() : lynx::RtStats::Snapshot {};
                step ("engine counters: " + juce::String ((juce::int64) stats.callbacks) + " callbacks, over deadline " + juce::String ((juce::int64) stats.overBudget)
                      + ", near (>= 80 %) " + juce::String ((juce::int64) stats.nearBudget) + ", late calls " + juce::String ((juce::int64) stats.lateCalls)
                      + ", max load " + juce::String (stats.maxLoad * 100.0, 1) + " %, average " + juce::String (stats.averageLoad * 100.0, 1) + " %");
                // the glitch log: what this run added
                juce::String added;
                if (glitchLog.existsAsFile() && glitchLog.getSize() > glitchStart)
                {
                    juce::FileInputStream in (glitchLog);
                    if (in.openedOk())
                    {
                        in.setPosition (glitchStart);
                        added = in.readEntireStreamAsString().trim();
                    }
                }
                step ("glitch log (" + glitchLog.getFullPathName() + "): " + (added.isEmpty() ? juce::String ("no line added by this run") : juce::String ("lines added by this run:")));
                if (added.isNotEmpty())
                    for (const auto& line : juce::StringArray::fromLines (added))
                        step ("  | " + line);

                // the plugin's instances: made once (the scan may make one before the song), never again for a re-plan
                juce::StringArray heavyLines;
                heavyLog.readLines (heavyLines);
                heavyLines.removeEmptyStrings();
                step ("LYNX Test Heavy instances (" + heavyLog.getFileName() + "): " + heavyLines.joinIntoString (", "));

                const auto n = std::min (timing->count.load(), (int) timing->calls.size());
                const std::vector<Call> calls (timing->calls.begin(), timing->calls.begin() + n);
                // callbacks per group: steady (before the first edit, and more than `after` blocks after the last one), and the
                // first `after` blocks after each kind of edit (the publish lands in the first of them)
                constexpr int after = 4;
                auto kindOf = [] (int edit) { return edit <= 0 ? 0 : (edit <= 10 ? 1 : 2); }; // 1..10 clip moves, 11..20 inserts
                std::array<std::vector<double>, 4> loads, used; // 0 all, 1 steady, 2 after a clip move, 3 after an insert in / out
                double worstLoad = 0.0;
                int worstIndex = -1, sinceEdit = 1 << 20, lastEdit = 0;
                for (int i = 0; i < n; ++i)
                {
                    const auto& c = calls[(std::size_t) i];
                    if (c.edit != lastEdit)
                    {
                        sinceEdit = 0;
                        lastEdit = c.edit;
                    }
                    const auto load = c.budgetMs > 0.0f ? (double) c.usedMs / c.budgetMs : 0.0;
                    const auto group = sinceEdit < after && lastEdit > 0 ? 1 + kindOf (lastEdit) : 1;
                    for (const auto g : { 0, group })
                    {
                        loads[(std::size_t) g].push_back (load);
                        used[(std::size_t) g].push_back (c.usedMs);
                    }
                    if (load > worstLoad)
                    {
                        worstLoad = load;
                        worstIndex = i;
                    }
                    ++sinceEdit;
                }
                const auto budget = n > 0 ? (double) calls[0].budgetMs : 0.0;
                step ("");
                step ("per-callback time vs the budget (" + juce::String (budget, 3) + " ms = " + juce::String (block) + " samples)");
                step ("| callbacks | count | median ms | p99 ms | worst ms | worst / budget | over budget | >= 80 % |");
                step ("|---|---:|---:|---:|---:|---:|---:|---:|");
                static const char* const names[] = { "all", "steady", "first 4 after a clip move", "first 4 after an insert in / out" };
                int over = 0;
                for (std::size_t g = 0; g < loads.size(); ++g)
                {
                    auto u = used[g];
                    auto l = loads[g];
                    if (u.empty())
                    {
                        step (juce::String ("| ") + names[g] + " | 0 | - | - | - | - | - | - |");
                        continue;
                    }
                    std::sort (u.begin(), u.end());
                    std::sort (l.begin(), l.end());
                    const auto at = [] (const std::vector<double>& v, double q) { return v[(std::size_t) std::min ((double) v.size() - 1.0, std::floor (q * (double) v.size()))]; };
                    const auto overHere = (int) std::count_if (l.begin(), l.end(), [] (double x) { return x >= 1.0; });
                    const auto nearHere = (int) std::count_if (l.begin(), l.end(), [] (double x) { return x >= 0.8; });
                    if (g == 0)
                        over = overHere;
                    step (juce::String ("| ") + names[g] + " | " + juce::String ((int) u.size()) + " | " + juce::String (at (u, 0.5), 3) + " | " + juce::String (at (u, 0.99), 3)
                          + " | " + juce::String (u.back(), 3) + " | " + juce::String (l.back(), 2) + "x | " + juce::String (overHere) + " | " + juce::String (nearHere) + " |");
                }
                if (worstIndex >= 0)
                {
                    const auto& w = calls[(std::size_t) worstIndex];
                    const auto edit = w.edit;
                    step ("worst callback: #" + juce::String (worstIndex) + ", " + juce::String (w.usedMs, 3) + " ms (" + juce::String (worstLoad, 2) + "x the budget), "
                          + (edit == 0 ? juce::String ("before the first edit")
                                       : "after edit " + juce::String (edit) + (kindOf (edit) == 1 ? " (a clip move)" : " (an insert in / out)")));
                }
                // the device's pace: gaps between callbacks (a late call = the device itself starved)
                double longestGap = 0.0;
                for (int i = 1; i < n; ++i)
                    longestGap = std::max (longestGap, calls[(std::size_t) i].startMs - calls[(std::size_t) i - 1].startMs);
                step ("longest gap between two callbacks: " + juce::String (longestGap, 3) + " ms (" + juce::String (budget > 0.0 ? longestGap / budget : 0.0, 2) + "x the budget)");
                if (n < 100)
                    fail ("only " + juce::String (n) + " callbacks timed");
                if (gate && over > 0)
                    fail (juce::String (over) + " callback(s) over the budget (--gate)");
                step (juce::String ("budget=") + (over == 0 ? "PASS" : "OVER (" + juce::String (over) + ")") + (gate ? "" : " (report only)"));
                step (juce::String ("result=") + (*ok ? "OK" : "FAIL"));
                if (*ok)
                {
                    heavyLog.deleteFile();
                    wav.deleteFile();
                }
                setApplicationReturnValue (*ok ? 0 : 1);
                engine.reset();
                quit();
            });
        };
        if (! heavy)
        {
            fail ("no VST3 in " + pluginFile.getFullPathName());
            (*finish)();
            return;
        }
        step ("plugin: " + heavy->name + " (" + heavy->pluginFormatName + (heavy->isInstrument ? ", instrument" : ", effect") + ")");

        // the song: the clip's channel on insert 1, LYNX Test Heavy in insert 1's first slot, Song mode
        lynx::Song song;
        song.bpm = bpm;
        song.mixer = lynx::Song::defaultMixer (8);
        for (auto& t : song.mixer)
            t.effects.clear();
        lynx::ChannelDef c;
        c.instrument = lynx::InstrumentKind::audioClip;
        c.samplePath = wav.getFullPathName().toStdString();
        c.name = "clip";
        c.mixerTrack = 1;
        song.channels.push_back (c);
        lynx::EffectSlot slot;
        slot.kind = lynx::EffectKind::plugin;
        slot.plugin.id = heavy->createIdentifierString().toStdString();
        slot.plugin.name = heavy->name.toStdString();
        song.mixer[1].effects.push_back (slot);
        lynx::Clip clip;
        clip.kind = lynx::ClipKind::audio;
        clip.channel = 0;
        clip.track = 0;
        clip.start = 0;
        clip.length = 16 * (std::int64_t) lynx::ppq; // (8 s at 120 BPM)
        song.playlist.push_back (clip);
        song.mode = lynx::PlayMode::song;
        engine->setSong (std::move (song));

        // the device: the engine's callback, timed
        juce::String deviceName;
        auto& dm = engine->getDeviceManager();
        if (! realDevice)
        {
            // (openStandInDevice gives the engine's player its graph and its callback; then the paced type takes over)
            dm.addAudioDeviceType (std::make_unique<PacedType> (block, 48000.0));
            if (const auto e = engine->openStandInDevice (48000.0, block); e.isNotEmpty())
            {
                fail ("the stand-in device: " + e);
                (*finish)();
                return;
            }
            dm.setCurrentAudioDeviceType ("LYNX paced stand-in", true);
            auto setup = dm.getAudioDeviceSetup();
            setup.outputDeviceName = "Paced stand-in";
            setup.inputDeviceName = {};
            setup.sampleRate = 48000.0;
            setup.bufferSize = block;
            setup.useDefaultInputChannels = false;
            setup.inputChannels.clear();
            setup.useDefaultOutputChannels = false;
            setup.outputChannels.clear();
            setup.outputChannels.setRange (0, 2, true);
            if (const auto e = dm.setAudioDeviceSetup (setup, true); e.isNotEmpty())
            {
                fail ("the paced stand-in device: " + e);
                (*finish)();
                return;
            }
        }
        auto* device = dm.getCurrentAudioDevice();
        if (device == nullptr && realDevice)
        {
            // (a computer without a sound card, as WSL or a CI runner: nothing to time, which is not a failure)
            step ("SKIP no audio device opened (" + dm.getCurrentAudioDeviceType() + "): run it with --device dummy");
            step ("result=SKIP");
            heavyLog.deleteFile();
            wav.deleteFile();
            engine.reset();
            setApplicationReturnValue (0);
            quit();
            return;
        }
        if (device == nullptr)
        {
            fail ("no audio device opened (" + dm.getCurrentAudioDeviceType() + ")");
            (*finish)();
            return;
        }
        if (realDevice && block > 0 && device->getCurrentBufferSizeSamples() != block)
        {
            auto setup = dm.getAudioDeviceSetup();
            setup.bufferSize = block;
            if (const auto e = dm.setAudioDeviceSetup (setup, true); e.isNotEmpty())
                step ("note: buffer " + juce::String (block) + " refused: " + e);
            device = dm.getCurrentAudioDevice();
            if (device == nullptr)
            {
                fail ("the audio device closed");
                (*finish)();
                return;
            }
        }
        deviceName = dm.getCurrentAudioDeviceType() + " / " + device->getName() + ", " + juce::String (device->getCurrentSampleRate()) + " Hz, buffer "
                     + juce::String (device->getCurrentBufferSizeSamples()) + (realDevice ? "" : " (calls at the device's pace)");
        dm.removeAudioCallback (&engine->deviceCallback());
        dm.addAudioCallback (timing.get());
        step ("device: " + deviceName);

        // the plan: wait until the plugin plays with its latency compensated, then play and edit
        auto waited = std::make_shared<int> (0);
        auto edits = std::make_shared<std::function<void (int)>>();
        auto editMs = std::make_shared<std::array<std::vector<double>, 2>>();
        auto heavyLinesBefore = std::make_shared<int> (0); // (the plugin's log lines when the edits start)
        auto heavyLinesSeen = std::make_shared<int> (0);   // (... and after the edit before, to tell which edit did what)
        const auto heavyLines = [heavyLog] {
            juce::StringArray lines;
            heavyLog.readLines (lines);
            lines.removeEmptyStrings();
            return lines;
        };
        *edits = [this, step, fail, timing, edits, editMs, finish, heavyLinesBefore, heavyLinesSeen, heavyLines] (int k) {
            if (engine == nullptr)
                return;
            // edits 1..10: the clip one beat later / earlier; 11..20: an insert in before insert 1, then out again
            if (k > 20)
            {
                const auto stat = [] (std::vector<double> v) {
                    if (v.empty())
                        return juce::String ("-");
                    std::sort (v.begin(), v.end());
                    return "median " + juce::String (v[v.size() / 2], 2) + " ms, worst " + juce::String (v.back(), 2) + " ms";
                };
                step ("edits on the message thread (the publish included): clip moves " + stat ((*editMs)[0]) + "; insert in / out " + stat ((*editMs)[1]));
                const auto& s = engine->getSong();
                const auto onInsert1 = ! s.channels.empty() && s.channels[0].mixerTrack == 1 && s.mixer.size() > 1 && ! s.mixer[1].effects.empty()
                                       && s.mixer[1].effects[0].kind == lynx::EffectKind::plugin;
                if (! onInsert1)
                    fail ("after the edits the clip's channel and the plugin are not on insert 1 any more");
                if (s.playlist.empty() || s.playlist[0].start != 0)
                    fail ("the clip did not come back to the song start");
                step ("PDC after the edits: " + juce::String (engine->getLatencySamples()) + " samples");
                if (engine->getLatencySamples() < 512)
                    fail ("the plugin's latency is no longer compensated");
                // a re-plan must keep the plugin's instance: no instance made by the 20 edits (an older instance let go is
                // reported, not failed: it is not the one playing once a new one plays)
                auto during = heavyLines();
                if (during.size() > std::max (*heavyLinesSeen, *heavyLinesBefore))
                {
                    auto after = during;
                    after.removeRange (0, std::max (*heavyLinesSeen, *heavyLinesBefore));
                    step ("LYNX Test Heavy in the 400 ms after edit 20: " + after.joinIntoString (", "));
                }
                during.removeRange (0, *heavyLinesBefore);
                step ("LYNX Test Heavy instances made or destroyed from edit 1 on: " + (during.isEmpty() ? juce::String ("none") : during.joinIntoString (", ")));
                if (during.joinIntoString (" ").contains ("create"))
                    fail ("the edits made the plugin again (its instance did not survive the re-plan)");
                juce::Timer::callAfterDelay (1000, [finish] { (*finish)(); });
                return;
            }
            // (the plugin's log lines: those since the edit before came in the 400 ms after it, those the edit's own call made)
            const auto newLines = [heavyLines, heavyLinesSeen, heavyLinesBefore] {
                auto lines = heavyLines();
                const auto seen = std::max (*heavyLinesSeen, *heavyLinesBefore);
                *heavyLinesSeen = lines.size();
                lines.removeRange (0, seen);
                return lines.joinIntoString (", ");
            };
            const auto between = newLines();
            if (between.isNotEmpty())
                step ("LYNX Test Heavy " + (k == 1 ? juce::String ("while playing, before edit 1") : "in the 400 ms after edit " + juce::String (k - 1)) + ": " + between);
            if (k == 1)
                *heavyLinesBefore = *heavyLinesSeen; // (the edits' own lines start here)
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            juce::String what;
            if (k <= 10)
            {
                const auto delta = (k % 2 == 1 ? 1 : -1) * (std::int64_t) lynx::ppq;
                engine->editSong ([delta] (lynx::Song& s) { lynx::clipops::shiftClipsInTime (s.playlist.edit(), { 0 }, delta); });
                const auto start = engine->getSong().playlist.empty() ? -1 : engine->getSong().playlist[0].start;
                if (start != (k % 2 == 1 ? (std::int64_t) lynx::ppq : 0))
                    fail ("clip move " + juce::String (k) + ": the clip starts at " + juce::String ((juce::int64) start));
                what = "clip at tick " + juce::String ((juce::int64) start);
            }
            else if ((k - 10) % 2 == 1)
            {
                bool done = false;
                engine->editSong ([&done] (lynx::Song& s) { done = lynx::mixerops::insertTrack (s, 1); });
                const auto& s = engine->getSong();
                if (! done || s.channels.empty() || s.channels[0].mixerTrack != 2 || s.mixer.size() < 3 || s.mixer[2].effects.empty())
                    fail ("insert in " + juce::String ((k - 9) / 2) + ": the clip's insert did not move to insert 2");
                what = "insert in before insert 1 (the plugin now on insert 2)";
            }
            else
            {
                int deleted = 0;
                engine->editSongStructural ([&deleted] (lynx::Song& s) { deleted = lynx::mixerops::deleteTracks (s, { 1 }); });
                const auto& s = engine->getSong();
                if (deleted != 1 || s.channels.empty() || s.channels[0].mixerTrack != 1 || s.mixer.size() < 2 || s.mixer[1].effects.empty())
                    fail ("insert out " + juce::String ((k - 10) / 2) + ": the clip's insert did not come back to insert 1");
                what = "insert out (the plugin back on insert 1)";
            }
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            (*editMs)[k <= 10 ? 0 : 1].push_back (ms);
            timing->edit.store (k, std::memory_order_release);
            const auto own = newLines();
            step ("edit " + juce::String (k) + ": " + what + "; " + juce::String (ms, 2) + " ms; PDC " + juce::String (engine->getLatencySamples()) + " samples"
                  + (own.isEmpty() ? juce::String() : "; LYNX Test Heavy in the edit's call: " + own));
            juce::Timer::callAfterDelay (400, [edits, k] { (*edits) (k + 1); });
        };
        auto start = std::make_shared<std::function<void()>>();
        *start = [this, step, fail, timing, waited, start, edits, finish, heavyLinesBefore, heavyLines] {
            if (engine == nullptr)
                return;
            const auto latency = engine->getLatencySamples();
            if (latency < 512 && ++*waited < 100) // (up to 10 s for the plugin to be made and its latency planned)
            {
                juce::Timer::callAfterDelay (100, [start] { (*start)(); });
                return;
            }
            step ("PDC before the edits: " + juce::String (latency) + " samples (the plugin reports 512)");
            if (latency < 512)
            {
                fail ("the plugin's latency was never compensated");
                (*finish)();
                return;
            }
            *heavyLinesBefore = heavyLines().size();
            step ("LYNX Test Heavy instances before the edits: " + heavyLines().joinIntoString (", "));
            engine->seek (0.0);
            engine->play();
            timing->recording.store (true, std::memory_order_release);
            juce::Timer::callAfterDelay (1500, [edits] { (*edits) (1); }); // (1.5 s steady first)
        };
        juce::Timer::callAfterDelay (200, [start] { (*start)(); });
    }
