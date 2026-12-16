    // --exportfreeze190zn report.txt "<plugin file or bundle>" [--noeditor] [--wavonly] [--nohold] [--rate Hz] [--oldsetup] (round 190zn, issue #517: LYNX froze
    // when "Export WAV + MP3" ran with a third-party plugin's window open, ZL Equalizer 2 on Linux). The plugin goes on the
    // Master's first slot of a short song, its editor opens (as the reporter had it), then the Export window's own export
    // starts (ui/ExportDialog.h startWindowExportForCheck: the backup hook, the hold of the playing plugins, the job, the
    // progress window and its thread) as WAV + MP3. The message thread is pumped and watched: a watchdog thread ends the
    // run with "result=FREEZE" when the export has not come back after 90 s (the freeze), "result=OK" when both files are
    // written and the message thread never stopped for more than 2 s. Not in --selftest (third-party plugin, a window).
    void runExportFreeze190zn (const juce::File& report, const juce::File& pluginFile, bool openEditor, bool mp3, bool hold, double rate)
    {
        auto text = std::make_shared<juce::String>();
        auto textLock = std::make_shared<std::mutex>();
        auto step = [report, text, textLock] (const juce::String& line) {
            const std::lock_guard<std::mutex> l (*textLock);
            *text << line << "\n";
            report.replaceWithText (*text);
        };
        const auto pump = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
               #if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #endif
                juce::Thread::sleep (5);
            }
        };
        // the watchdog: the message thread's last beat; no beat for 90 s while the export runs = the freeze
        auto beat = std::make_shared<std::atomic<double>> (juce::Time::getMillisecondCounterHiRes());
        auto finished = std::make_shared<juce::WaitableEvent>();
        auto worstGap = std::make_shared<std::atomic<double>> (0.0);
        std::thread watchdog ([beat, finished, step, worstGap] {
            while (! finished->wait (250))
            {
                const auto gap = juce::Time::getMillisecondCounterHiRes() - beat->load();
                if (gap > worstGap->load())
                    worstGap->store (gap);
                if (gap > 90000.0)
                {
                    step ("the message thread has not come back for " + juce::String (gap / 1000.0, 1) + " s");
                    step ("result=FREEZE");
                    std::_Exit (3);
                }
            }
        });
        const auto beatPump = [&pump, beat] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                beat->store (juce::Time::getMillisecondCounterHiRes());
                pump (20);
            }
            beat->store (juce::Time::getMillisecondCounterHiRes());
        };
        auto finish = [&] (bool ok) {
            step (juce::String ("result=") + (ok ? "OK" : "FAIL"));
            finished->signal();
            watchdog.join();
            lynx::PluginWindows::closeAll();
            pump (200);
            engine.reset();
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
        };

        step ("export freeze check (issue #517): " + pluginFile.getFullPathName() + (openEditor ? ", editor open" : ", no editor")
              + (mp3 ? ", WAV + MP3" : ", WAV"));
        engine = std::make_unique<lynx::AudioEngine>();
        auto& host = engine->getPluginHost();
        juce::StringArray before;
        for (const auto& t : host.getKnownPlugins().getTypes())
            before.add (t.createIdentifierString());
        host.addPluginFile (pluginFile);
        std::optional<juce::PluginDescription> effect;
        for (const auto& t : host.getKnownPlugins().getTypes())
            if (! t.isInstrument && ! effect
                && (! before.contains (t.createIdentifierString()) || t.fileOrIdentifier.contains (pluginFile.getFileName())))
                effect = t;
        if (! effect)
        {
            step ("FAIL: no effect plugin in " + pluginFile.getFullPathName());
            finish (false);
            return;
        }
        step ("plugin: " + effect->name + " (" + effect->pluginFormatName + ")");

        auto song = lynx::Song::makeDefault();
        song.bpm = 120.0;
        song.mode = lynx::PlayMode::pattern;
        auto& notes = song.patterns[0].notes;
        notes.clear();
        for (int k = 0; k < 8; ++k)
            notes.push_back ({ (std::int64_t) k * lynx::ppq, lynx::ppq / 2, 0, 60 + (k % 4) * 3, 0.8f });
        song.patterns[0].sortNotes();
        song.patterns[0].lengthTicks = 8 * lynx::ppq;
        auto slot = lynx::makeEffectSlot (lynx::EffectKind::plugin);
        slot.plugin.id = effect->createIdentifierString().toStdString();
        slot.plugin.name = effect->name.toStdString();
        song.mixer[0].effects.insert (song.mixer[0].effects.begin(), slot);
        engine->setSong (std::move (song));

        std::shared_ptr<lynx::Effect> owner;
        lynx::PluginEffect* hosted = nullptr;
        for (int waited = 0; hosted == nullptr && waited < 30000; waited += 100)
        {
            beatPump (100);
            owner = engine->getEffect (0, 0);
            hosted = dynamic_cast<lynx::PluginEffect*> (owner.get());
        }
        if (hosted == nullptr)
        {
            step ("FAIL: the plugin did not load on the Master");
            finish (false);
            return;
        }
        if (openEditor)
        {
            lynx::PluginWindows::open (owner, hosted->getInstance(), effect->name,
                                       { engine.get(), [] (lynx::Song& s) -> lynx::PluginRef* {
                                            return ! s.mixer.empty() && ! s.mixer[0].effects.empty() ? &s.mixer[0].effects[0].plugin : nullptr;
                                        }, false });
            beatPump (2500);
            step ("editor open: " + juce::String ((int) lynx::PluginWindows::isOpen (hosted->getInstance())));
        }
        owner.reset();

        lynx::exportopts::Options o;
        o.format = lynx::exportopts::Format::wav;
        o.range = lynx::exportopts::Range::pattern;
        if (rate > 0.0)
            o.sampleRate = rate;
        if (mp3)
            o.moreFormats = 1u << (int) lynx::exportopts::Format::mp3;
        const auto wav = report.getSiblingFile ("exportfreeze190zn.wav");
        const auto mp3File = wav.withFileExtension (".mp3");
        wav.deleteFile();
        mp3File.deleteFile();
        auto done = std::make_shared<int> (-1);
        const auto started = juce::Time::getMillisecondCounterHiRes();
        worstGap->store (0.0);
        beat->store (started);
        lynx::startWindowExportForCheck (*engine, o, wav, [done] (bool ok) { *done = ok ? 1 : 0; }, hold);
        step ("export started" + juce::String (hold ? "" : " (no hold: the export's own instances)") + " at " + juce::String (o.sampleRate) + " Hz, the live engine at "
              + juce::String (engine->getTransport().sampleRate.load()) + " Hz");
        while (*done < 0 && juce::Time::getMillisecondCounterHiRes() - started < 120000.0)
            beatPump (50);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - started;
        beatPump (500); // (the thread's own clean-up, the plugin given back)
        step ("export done=" + juce::String (*done) + " after " + juce::String (ms / 1000.0, 2) + " s; longest message-thread gap "
              + juce::String (worstGap->load(), 0) + " ms");
        step ("wav=" + juce::String (wav.getSize()) + " bytes" + (mp3 ? ", mp3=" + juce::String (mp3File.getSize()) + " bytes" : juce::String()));
        const auto ok = *done == 1 && wav.getSize() > 1000 && (! mp3 || mp3File.getSize() > 1000) && worstGap->load() < 2000.0;
        finish (ok);
    }
