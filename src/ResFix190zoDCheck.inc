    // Round 190zo-D (0.1.35 resource fixes after the plugin resource audit 190zl), through the real SampleLibrary and a
    // MainComponent on files made here. Included in the app class of Main.cpp; --resfix190zoDtest <report>,
    // --resfix190zoDshot <prefix> and --selftest "resfix190zoD".
    //  - D1: a 35 s WAV is memory-mapped from the disk cache (empty vectors); FL Studio Mobile's DW Sampler and Slicer and
    //    Fruity Slicer play / analyse it as they do the same floats held in RAM, with sound past 30 s;
    //  - D2: a .lynx open reads its samples behind the progress panel (each file held back by a test delay, as a slow
    //    disk): the open returns at once and the message loop keeps answering, the panel says "Loading samples... N of M",
    //    Play pressed meanwhile starts the new project once it is in; Cancel (its button) leaves the project you had as it
    //    was; a project whose samples are loaded opens at once as before; the window closing during an open is clean.
    juce::String resfix190zoDCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto dir = SampleLibrary::cacheFolder().getParentDirectory().getChildFile ("selftest-190zoD-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        dir.createDirectory();
        // a stereo WAV of decaying noise hits every half second (`seed` makes each file its own)
        const auto writeWav = [&dir] (const juce::String& name, double seconds, int seed) {
            const auto wav = dir.getChildFile (name);
            const auto frames = (int) (44100.0 * seconds);
            juce::AudioBuffer<float> audio (2, frames);
            juce::Random random (seed);
            for (int i = 0; i < frames; ++i)
            {
                const auto env = (float) std::exp (-(double) (i % 22050) / 44100.0 * 18.0);
                const auto noise = random.nextFloat() * 2.0f - 1.0f;
                audio.setSample (0, i, 0.6f * env * noise);
                audio.setSample (1, i, 0.5f * env * noise + 0.05f * std::sin (0.03f * (float) i));
            }
            juce::WavAudioFormat format;
            std::unique_ptr<juce::OutputStream> out (wav.createOutputStream().release());
            if (auto* w = format.createWriterFor (out.get(), 44100.0, 2u, 16, {}, 0))
            {
                out.release();
                std::unique_ptr<juce::AudioFormatWriter> writer (w);
                writer->writeFromAudioSampleBuffer (audio, 0, frames);
            }
            return wav;
        };
        const auto sounds = [] (const std::vector<float>& x, double from, double to) {
            for (auto i = (std::size_t) (from * 44100.0); i < std::min (x.size(), (std::size_t) (to * 44100.0)); ++i)
                if (std::abs (x[i]) > 1.0e-3f)
                    return true;
            return false;
        };
        const auto play = [] (Instrument& inst, std::initializer_list<int> keys, double seconds) {
            for (const auto k : keys)
                inst.noteOn (k, 1.0f);
            const auto n = (int) (seconds * 44100.0);
            std::vector<float> l ((std::size_t) n, 0.0f), r ((std::size_t) n, 0.0f);
            for (int at = 0; at < n; at += 512)
                inst.render (l.data() + at, r.data() + at, std::min (512, n - at), 1.0f, 1.0f);
            l.insert (l.end(), r.begin(), r.end());
            return l;
        };

        // --- D1: the players read a mapped (> 30 s) sample whole ------------------------------------------------------
        {
            SampleLibrary library;
            const auto wav = writeWav ("long-35s.wav", 35.0, 190);
            const auto mapped = library.load (wav.getFullPathName());
            check ("a 35 s WAV is mapped from the disk cache (its vectors empty)", mapped != nullptr && mapped->isMapped() && mapped->left.empty()
                                                                                    && mapped->frames() == (std::size_t) (35 * 44100));
            if (mapped != nullptr && mapped->frames() > 0)
            {
                auto ram = std::make_shared<SampleData>(); // (the same floats held in RAM)
                ram->sampleRate = mapped->sampleRate;
                ram->left.assign (mapped->leftData(), mapped->leftData() + mapped->frames());
                ram->right.assign (mapped->rightData(), mapped->rightData() + mapped->frames());

                const auto dw = [&play] (std::shared_ptr<const SampleData> s) {
                    ChannelDef c;
                    c.instrument = InstrumentKind::sampler;
                    c.modelParams = flmdw::channelParams (std::vector<float> (flmdw::defaults, flmdw::defaults + flmdw::paramCount), 2, false, { true });
                    SampleZone z;
                    c.zones = { z };
                    auto inst = flmdw::makeInstrument ({ { z, true, std::move (s) } });
                    inst->prepare (44100.0);
                    inst->configure (c, 120.0);
                    return play (*inst, { 60 }, 35.5);
                };
                const auto a = dw (ram), b = dw (mapped);
                check ("FLM DW Sampler: the mapped sample plays as in RAM, past 30 s and to its end", a == b && sounds (b, 30.5, 31.0) && sounds (b, 34.5, 35.0));

                const auto starts = flmslicer::slices (*mapped, 0.25f);
                check ("FLM Slicer: the mapped sample's slices are the RAM ones, past 30 s too (" + juce::String ((int) starts.size()) + ")",
                       starts == flmslicer::slices (*ram, 0.25f) && starts.size() >= 40 && starts.back() > (std::int64_t) (30 * 44100));
                const auto slicer = [&play, &starts] (std::shared_ptr<const SampleData> s) {
                    ChannelDef c;
                    c.instrument = InstrumentKind::sampler;
                    c.modelParams = flmslicer::channelParams ({ 1.0f, 0.5f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f }, 0.25f, 0);
                    auto inst = flmslicer::makeInstrument (std::move (s));
                    inst->prepare (44100.0);
                    inst->configure (c, 120.0);
                    inst->settleNew();
                    return play (*inst, { (int) starts.size() - 2 }, 1.5);
                };
                const auto sa = slicer (ram), sb = slicer (mapped);
                check ("FLM Slicer: a slice past 30 s plays to the end as in RAM", ! starts.empty() && sa == sb && sounds (sb, 0.0, 0.3));

                auto state = fslicer::fresh ("long-35s.wav", 44100);
                state.slices.clear();
                for (int s = 0; s < 35; s += 2)
                {
                    fslicer::Slice slice;
                    slice.position = s * 44100;
                    state.slices.push_back (slice);
                }
                state.slices[16].flags = 1;
                state.declick = 1;
                const auto pa = fslicer::prepare (*ram, state), pb = fslicer::prepare (*mapped, state);
                const auto fruity = [&play, &state] (std::shared_ptr<const SampleData> prepared) {
                    ChannelDef def;
                    def.instrument = InstrumentKind::fruityslicer;
                    def.pluginState = fslicer::write (state);
                    auto inst = makeInstrument (InstrumentKind::fruityslicer, std::move (prepared));
                    inst->prepare (44100.0);
                    inst->configure (def, 120.0);
                    inst->settleNew();
                    return play (*inst, { fslicer::sliceKey (state, 15), fslicer::sliceKey (state, 16), fslicer::sliceKey (state, 17) }, 1.0);
                };
                const auto fa = fruity (pa), fb = fruity (pb);
                check ("Fruity Slicer: the mapped sample's slices past 30 s play as in RAM",
                       pa->left == pb->left && pa->right == pb->right && fa == fb && sounds (fb, 0.0, 0.5));
            }
        }

#if JUCE_MAC
        // (as 190sk's and 190sq's checks: the selftest has no message pump on macOS, and
        // juce::detail::dispatchNextMessageOnSystemQueue exists only in JUCE's Linux and Windows message loops)
        log << "D2 skipped on macOS (the selftest has no message pump there)\n";
#else
        // --- D2: the .lynx open behind the panel ------------------------------------------------------------------------
        {
            // the message loop's answers: a timer every 10 ms notes the longest gap between its ticks
            struct Ping final : juce::Timer
            {
                double last = 0.0, longest = 0.0;
                void timerCallback() override
                {
                    const auto now = juce::Time::getMillisecondCounterHiRes();
                    if (last > 0.0)
                        longest = std::max (longest, now - last);
                    last = now;
                }
                void restart() { last = 0.0, longest = 0.0; }
            } ping;
            const auto settle = [] (int ms) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (2);
                }
            };
            const auto settleUntil = [&settle] (const std::function<bool()>& done, int maxMs) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) maxMs;
                while (! done() && juce::Time::getMillisecondCounter() < end)
                    settle (10);
                return done();
            };
            const auto closeModals = [&settle] {
                for (int k = 0; k < 20; ++k)
                    if (auto* modal = juce::Component::getCurrentlyModalComponent())
                        modal->exitModalState (0);
                settle (50);
            };
            // a project of `files` sampler channels, each its own new 2 s WAV (not loaded by anyone yet)
            const auto project = [&dir, &writeWav] (const juce::String& name, int files, int seed) {
                auto song = makeNewProject();
                song.channels.clear();
                for (int i = 0; i < files; ++i)
                {
                    ChannelDef c;
                    c.name = (name + " " + juce::String (i + 1)).toStdString();
                    c.instrument = InstrumentKind::sampler;
                    c.samplePath = writeWav (name + "-" + juce::String (i + 1) + ".wav", 2.0, seed + i).getFullPathName().toStdString();
                    song.channels.push_back (c);
                }
                const auto file = dir.getChildFile (name + ".lynx");
                juce::String error;
                ProjectFile::save (song, file, error);
                return file;
            };
            const auto first = project ("first", 8, 1000), second = project ("second", 8, 2000), third = project ("third", 8, 3000);
            const auto delayBefore = AudioEngine::preloadDelayMsForTest.load();
            {
                lynx::AudioEngine offline (false);
                auto ui = std::make_unique<lynx::MainComponent> (offline, false);
                ui->setSize (1280, 720);
                ui->setAsyncLynxOpen (true);
                ping.startTimer (10);
                const auto startOpens = offline.getOpenCount();

                // 1. the open returns at once; the samples are read behind the panel while the message loop answers
                AudioEngine::preloadDelayMsForTest = 300;
                ping.restart();
                auto t0 = juce::Time::getMillisecondCounterHiRes();
                ui->openFile (first);
                const auto returnedMs = juce::Time::getMillisecondCounterHiRes() - t0;
                check ("the open returns at once (" + juce::String (returnedMs, 0) + " ms) with the panel up and the old project still in",
                       returnedMs < 1000.0 && projectLoadRunning() && offline.isOpeningProject() && offline.getOpenCount() == startOpens);
                settleUntil ([] { return lynxLoadStatus().contains (tr ("Loading samples...").upToFirstOccurrenceOf ("...", false, false)); }, 2000);
                const auto status = lynxLoadStatus();
                check ("the panel says what it reads (" + status + ")", status.startsWith (tr ("Loading samples...").upToFirstOccurrenceOf ("...", false, false)));
                // Play meanwhile: remembered, the old project does not start
                offline.startPlayback();
                const auto told = settleUntil ([] { return lynxLoadStatus().contains (tr ("Play starts once the project has loaded")); }, 1000);
                check ("Play pressed while it loads does not play the project being replaced, the panel says when it will",
                       ! offline.getTransport().playing.load() && told);
                const auto loaded = settleUntil ([] { return ! projectLoadRunning(); }, 30000);
                const auto openMs = juce::Time::getMillisecondCounterHiRes() - t0;
                check ("the project opens (" + juce::String (openMs, 0) + " ms) with its 8 channels and samples loaded",
                       loaded && offline.getOpenCount() == startOpens + 1 && offline.getSong().channels.size() == 8
                           && offline.getSampleLibrary().findLoaded (lynx::utf8text::toJuce (offline.getSong().channels[0].samplePath)) != nullptr
                           && ! offline.isOpeningProject());
                check ("the message loop kept answering (longest gap " + juce::String (ping.longest, 0) + " ms)", ping.longest < 250.0);
                check ("Play pressed while it loaded plays the new project once it is in", offline.getTransport().playing.load());
                offline.stop();
                closeModals();

                // 2. a project whose samples are all loaded opens at once, as before (no panel)
                const auto firstOpens = offline.getOpenCount();
                ui->openFile (first);
                check ("a project with its samples loaded opens at once, without the panel", ! projectLoadRunning() && offline.getOpenCount() == firstOpens + 1
                                                                                                 && offline.getSong().channels.size() == 8);
                closeModals();

                // 3. Cancel (its button, offered after a moment): the project you had stays as it was
                const auto keptOpens = offline.getOpenCount();
                AudioEngine::preloadDelayMsForTest = 1200;
                ui->openFile (second);
                juce::Button* cancel = nullptr;
                settleUntil ([&] {
                    cancel = dynamic_cast<juce::Button*> (ui->findChildWithID ("projectLoading.lynx") != nullptr
                                                              ? ui->findChildWithID ("projectLoading.lynx")->findChildWithID ("projectLoading.cancel") : nullptr);
                    return cancel != nullptr && cancel->isVisible();
                }, 5000);
                check ("Cancel is offered while it reads", cancel != nullptr && cancel->isVisible() && projectLoadRunning());
                offline.startPlayback(); // (remembered, then dropped by the cancel)
                t0 = juce::Time::getMillisecondCounterHiRes();
                if (cancel != nullptr)
                    cancel->triggerClick();
                const auto gone = settleUntil ([] { return ! projectLoadRunning(); }, 2000);
                check ("Cancel ends the open at once (" + juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0)
                           + " ms) and the project you had stays, not playing",
                       gone && offline.getOpenCount() == keptOpens && offline.getSong().channels.size() == 8 && ! offline.isOpeningProject()
                           && ! offline.getTransport().playing.load() && ui->findChildWithID ("projectLoading.lynx") == nullptr);
                // and the project you had is usable: an edit lands in it
                offline.editSong ([] (Song& s) { s.bpm = 133.0; });
                check ("after Cancel an edit lands in the project you had", std::abs (offline.getSong().bpm - 133.0) < 1e-9);
                closeModals();

                // 4. the window closing while an open reads its samples: the reading stops, nothing of it reaches the engine
                AudioEngine::preloadDelayMsForTest = 400;
                ui->openFile (third);
                settle (100);
                const auto running = projectLoadRunning();
                t0 = juce::Time::getMillisecondCounterHiRes();
                ui.reset();
                const auto closeMs = juce::Time::getMillisecondCounterHiRes() - t0;
                check ("the window closing during an open ends it (" + juce::String (closeMs, 0) + " ms) and leaves the project as it was",
                       running && ! projectLoadRunning() && ! offline.isOpeningProject() && offline.getOpenCount() == keptOpens && closeMs < 8000.0);
                ping.stopTimer();
                AudioEngine::preloadDelayMsForTest = delayBefore;
                closeModals();
            }
        }
#endif
        dir.deleteRecursively();
        return result;
    }

    // --resfix190zoDshot <prefix>: the loading panel (Play remembered, Cancel offered) in each language: its painted text
    // checked for cuts, pictures at 100 % and 150 % for en / de / ru / pt-BR; <prefix>-textfit.txt lists the cuts ("none")
    bool runResFix190zoDShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        juce::StringArray cuts;
        const auto before = i18n::current();
#if ! JUCE_MAC
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto dir = SampleLibrary::cacheFolder().getParentDirectory().getChildFile ("shot-190zoD-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        dir.createDirectory();
        const auto delayBefore = AudioEngine::preloadDelayMsForTest.load();
        AudioEngine::preloadDelayMsForTest = 1000;
        int n = 0;
        for (const auto& language : i18n::languages())
        {
            const juce::String lang (language.id);
            i18n::apply (lang);
            const auto pictures = lang == "en" || lang == "de" || lang == "ru" || lang == "pt-BR";
            // a project of 12 one-second files nobody has loaded (new names each time), named like a real one
            auto song = makeNewProject();
            song.channels.clear();
            for (int i = 0; i < 12; ++i)
            {
                ChannelDef c;
                c.instrument = InstrumentKind::sampler;
                const auto wav = dir.getChildFile ("s" + juce::String (++n) + ".wav");
                {
                    juce::AudioBuffer<float> audio (1, 44100);
                    audio.clear();
                    juce::WavAudioFormat format;
                    std::unique_ptr<juce::OutputStream> out (wav.createOutputStream().release());
                    if (auto* w = format.createWriterFor (out.get(), 44100.0, 1u, 16, {}, 0))
                    {
                        out.release();
                        std::unique_ptr<juce::AudioFormatWriter> writer (w);
                        writer->writeFromAudioSampleBuffer (audio, 0, 44100);
                    }
                }
                c.samplePath = wav.getFullPathName().toStdString();
                song.channels.push_back (c);
            }
            const auto file = dir.getChildFile (lang).getChildFile ("Sunday Session - live takes (final mix).lynx");
            file.getParentDirectory().createDirectory();
            juce::String error;
            ProjectFile::save (song, file, error);
            {
                lynx::AudioEngine offline (false);
                lynx::MainComponent ui (offline, false);
                ui.setSize (1280, 720);
                ui.setAsyncLynxOpen (true);
                ui.openFile (file);
                offline.startPlayback(); // (remembered: the panel's two-line state)
                const auto end = juce::Time::getMillisecondCounter() + 4000;
                juce::Component* panel = nullptr;
                while (juce::Time::getMillisecondCounter() < end)
                {
                    settle (20);
                    panel = ui.findChildWithID ("projectLoading.lynx");
                    if (panel != nullptr)
                        if (auto* cancel = panel->findChildWithID ("projectLoading.cancel"); cancel != nullptr && cancel->isVisible()
                                                                                              && lynxLoadStatus().contains ("\n"))
                            break;
                }
                showLynxLoadForTest();
                settle (40);
                if (panel == nullptr)
                    cuts.add ("panel " + lang + " | the loading panel did not show");
                else
                {
                    textFitLog().clear();
                    checkTextFit (*panel, "loading " + lang);
                    cuts.addArray (textFitLog());
                    if (pictures && prefix.isNotEmpty())
                    {
                        const auto box = juce::Rectangle<int> (0, 0, 520, 220).withCentre (panel->getLocalBounds().getCentre());
                        savePng (panel->createComponentSnapshot (box, true, 1.0f), prefix + "-loading-" + lang + ".png");
                        savePng (panel->createComponentSnapshot (box, true, 1.5f), prefix + "-loading-" + lang + "@150.png");
                    }
                }
                cancelLynxLoad();
                settle (100);
            }
            cancelProjectLoad();
        }
        AudioEngine::preloadDelayMsForTest = delayBefore;
        dir.deleteRecursively();
#else
        cuts.add ("skipped on macOS (no message pump in the shot routes)");
#endif
        i18n::apply (before);
        juce::File (prefix + "-textfit.txt").replaceWithText (cuts.isEmpty() ? juce::String ("none\n") : cuts.joinIntoString ("\n") + "\n");
        return cuts.isEmpty();
    }
