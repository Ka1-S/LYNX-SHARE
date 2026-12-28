    // Round 192a2: a plugin that gets its own process loads there while LYNX goes on (engine/PluginLoads.h). Included in the app class
    // of Main.cpp; --loadaside192atest <report> <LYNX Test Slow.clap> [<cases, comma separated>]:
    //   add       an instrument that takes 6 s to load is added: how long the window's thread is held, one clear state, what the
    //             user does meanwhile stays, a project saved meanwhile holds its settings byte for byte, and its arrival is no edit
    //   notes     none is kept for it, none hangs
    //   sound     the other channels sound the same, sample for sample, with a plugin that arrives and without one
    //   history   undo while it loads ends the load and its process, redo starts it again; replace, duplicate, Reload
    //   lost      its process ends while it loads
    //   realtime  a real-time export that starts while it loads waits for it: its sound is in the whole file; Cancel meanwhile; and a
    //             plugin whose process ends meanwhile stops the export
    //   shared    in one process with another plugin: a timed backup meanwhile holds nothing up and is made again afterwards
    //   pictures  only by name: a channel and slots that load, their window (PNG files beside the report)
    //   screen    only by name: the same in LYNX's own window on the screen, the pointer on a slot of a narrow strip
    //             (LYNX_SCREEN_SHOT: a command that writes the screen to {file})
    //   quit      LYNX closes while it loads: at once, and no process is left
    // The engine is LYNX's own on a stand-in device; the test calls the callback and what the engine's timer does.
    struct LoadAside192a
    {
        using Slow = SlowHost191p;
        juce::String& log;
        juce::File plugin;
        juce::String result = "OK";
        Slow host { log, plugin }; // (its songs and states)
        static constexpr int loadMs = 6000, block = 512;
        static constexpr double windowMs = 50.0; // the window's thread is never held longer than this

        void check (const juce::String& what, bool ok, const juce::String& detail = {})
        {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        }
        static juce::String ms (double v) { return juce::String (v, 1) + " ms"; }
        template <typename F>
        static double timed (F&& f)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            f();
            return juce::Time::getMillisecondCounterHiRes() - start;
        }

        struct Rig
        {
            Rig (const juce::File& pluginFile, lynx::Song s)
            {
                engine = std::make_unique<lynx::AudioEngine> (true, -1, false, true);
                auto& e = *engine;
                e.loadPluginsAside = true;
                e.setRenderAheadAlways (false);
                e.getPluginHost().addPluginFile (pluginFile);
                e.deviceCallback().audioDeviceAboutToStart (&device); // (its rate first: another one builds every plugin again)
                e.setSong (std::move (s));
                e.dispatchPendingMessages();
                e.getTransport().metronome.store (false);
            }
            ~Rig()
            {
                if (engine != nullptr)
                    engine->deviceCallback().audioDeviceStopped();
            }
            void render (std::vector<float>* into = nullptr)
            {
                float* outs[] = { l.data(), r.data() };
                engine->deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
                if (into != nullptr)
                {
                    into->insert (into->end(), l.begin(), l.end());
                    into->insert (into->end(), r.begin(), r.end());
                }
            }
            // the engine's timer until nothing loads any more; the longest hold of this thread in `longest`
            bool arrive (int limitMs = 40000)
            {
                const auto start = juce::Time::getMillisecondCounter();
                while (! engine->loadingPlugins().empty())
                {
                    if (Slow::msSince (start) > limitMs)
                        return false;
                    longest = juce::jmax (longest, timed ([this] { engine->takeLoadedPlugins(); }));
                    render();
                    juce::Thread::sleep (5);
                }
                return true;
            }
            Slow::Device device { block };
            std::unique_ptr<lynx::AudioEngine> engine;
            std::vector<float> l = std::vector<float> ((std::size_t) block), r = std::vector<float> ((std::size_t) block);
            juce::AudioIODeviceCallbackContext context;
            double longest = 0.0;
        };

        lynx::ChannelDef slowChannel (int load, double value)
        {
            auto c = host.song ({ Slow::stateOf (load, 0, 0, value) }).channels[0];
            c.instance = {};
            return c;
        }
        static bool loads (const lynx::AudioEngine& e, int channel) { return e.loadingPlugin ({ channel, -1, -1 }) != nullptr; }
        static float valueOf (lynx::AudioEngine& e, int channel)
        {
            auto* p = Slow::pluginOf (e, channel);
            return p != nullptr && p->getParameters().size() > 0 ? p->getParameters()[0]->getValue() : -1.0f;
        }

        // waits until `wanted` of the plugins' processes run (the system's own list), 8 s at most; the time that took
        static double untilProcesses (int wanted, int& seen)
        {
            return timed ([&] {
                for (const auto start = juce::Time::getMillisecondCounter(); (seen = lynx::runningChildrenForTest()) != wanted && Slow::msSince (start) < 8000.0;)
                    juce::Thread::sleep (10);
            });
        }

        static int stepsOf (const lynx::AudioEngine& e) { return e.getHistoryPosition(); }
        static int redosOf (const lynx::AudioEngine& e) { return e.getHistorySize() - 1 - e.getHistoryPosition(); }

        void add()
        {
            using namespace lynx;
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            const auto state = Slow::stateOf (loadMs, 0, 0, 0.3);
            e.editSong ([] (Song& s) { s.bpm = 121.0; });
            const auto held = timed ([&] { std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (loadMs, 0.3)); }); });
            check ("add: the window's thread is free again at once", held < windowMs, ms (held));
            const AudioEngine::HostedSlot slot { 1, -1, -1 };
            check ("add: the slot loads, which is a state of its own", e.loadingPlugin (slot) != nullptr && ! e.hostedPluginDown (slot) && e.downHostedPlugins().empty()
                   && Slow::pluginOf (e, 1) == nullptr && e.getPluginHost().getLoadFailures().isEmpty());
            check ("add: it says which plugin", e.loadingPlugin (slot) != nullptr && e.loadingPlugin (slot)->name == host.type->name);
            check ("add: only its slot", e.loadingPlugins().size() == 1 && ! loads (e, 0));

            // what the user does meanwhile
            const AutomationTarget knob { AutomationTargetKind::channelParam, 1, 0, 0 };
            e.applyTargetValues ({ { knob, 0.8f } });
            check ("add: a parameter moved meanwhile shows its new place", std::abs (e.currentTargetValue (knob) - 0.8f) < 1.0e-6f, juce::String (e.currentTargetValue (knob), 3));
            e.editSong ([] (Song& s) {
                s.channels[1].name = "Renamed";
                s.channels[1].muted = true;
                s.channels[1].volume = 0.4f;
                s.channels[1].mixerTrack = 0;
            });
            e.editSong ([] (Song& s) { s.bpm = 130.0; });
            e.undo(); // (a step to redo)
            check ("add: it still loads through all of that, and only once", loads (e, 1) && e.loadingPlugins().size() == 1);

            // a project saved meanwhile
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192a", ".lynx");
            const juce::ScopeGuard gone { [&file] { file.deleteFile(); } };
            e.capturePluginStates();
            juce::String error;
            check ("add: the project is saved meanwhile", ProjectFile::save (e.getSong(), file, error), error);
            check ("add: ... with the slot's own settings, byte for byte", std::string (std::as_const (e.getSong()).channels[1].plugin.state) == state);

            e.markSaved();
            const auto steps = stepsOf (e), redos = redosOf (e);
            const auto arrived = rig.arrive();
            check ("add: the plugin arrives", arrived && Slow::pluginOf (e, 1) != nullptr);
            check ("add: its arrival does not hold the window's thread", rig.longest < windowMs, ms (rig.longest));
            check ("add: its arrival is no edit: no undo step, redo as it was, the project not changed", stepsOf (e) == steps && redosOf (e) == redos && redos > 0 && ! e.isModified(),
                   juce::String (stepsOf (e)) + "/" + juce::String (steps) + " steps, " + juce::String (redosOf (e)) + "/" + juce::String (redos) + " to redo, changed " + juce::String ((int) e.isModified()));
            const auto& c = std::as_const (e.getSong()).channels[1];
            check ("add: what was done with the slot meanwhile stays", c.name == "Renamed" && c.muted && std::abs (c.volume - 0.4f) < 1.0e-6f && c.mixerTrack == 0);
            for (int i = 0; i < 20; ++i)
                rig.render();
            check ("add: the parameter moved meanwhile is the plugin's", std::abs (valueOf (e, 1) - 0.8f) < 1.0e-3f, juce::String (valueOf (e, 1), 3));

            // the saved project opens, and waits for its plugin as before
            const auto opened = ProjectFile::load (file, error);
            check ("add: the saved project opens", opened.has_value(), error);
            if (! opened)
                return;
            const Song& read = *opened;
            check ("add: ... with those settings", read.channels.size() == 2 && std::string (read.channels[1].plugin.state) == state);
            AudioEngine other (false);
            other.getPluginHost().addPluginFile (plugin);
            other.setSong (Song (read));
            const auto valueIn = [&] (AudioEngine& engine) { // (the plugin takes a moved parameter with the next block)
                std::vector<float> a ((std::size_t) block), b ((std::size_t) block);
                float* outs[] = { a.data(), b.data() };
                engine.deviceCallback().audioDeviceAboutToStart (&rig.device);
                engine.dispatchPendingMessages();
                for (int i = 0; i < 20; ++i)
                    engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, {});
                return valueOf (engine, 1);
            };
            const auto there = valueIn (other);
            check ("add: ... and the plugin has them, with the parameter moved while it loaded", Slow::pluginOf (other, 1) != nullptr && std::abs (there - 0.8f) < 1.0e-3f, juce::String (there, 3));
            // opened without a sound device: no block takes the parameter to the plugin, and a save has it all the same
            AudioEngine silent (false);
            silent.getPluginHost().addPluginFile (plugin);
            silent.setSong (Song (read));
            silent.capturePluginStates();
            const auto kept = ProjectFile::save (silent.getSong(), file, error);
            const auto reopened = ProjectFile::load (file, error);
            AudioEngine heard (false);
            heard.getPluginHost().addPluginFile (plugin);
            if (reopened)
                heard.setSong (Song (*reopened));
            const auto after = valueIn (heard);
            check ("add: ... and a save made without a sound device keeps that parameter", kept && reopened.has_value() && std::abs (after - 0.8f) < 1.0e-3f, juce::String (after, 3));
            silent.setHostedParameter ({ 1, -1, -1 }, 0, 0.7f);
            silent.capturePluginStates();
            const auto& moved = std::as_const (silent.getSong()).channels[1].plugin.moved;
            check ("add: ... moved again there, the new place is kept", moved.size() == 1 && std::abs (moved[0].second - 0.7f) < 1.0e-3f, juce::String (moved.empty() ? -1.0f : moved[0].second, 3));
            // once the plugin's own settings are read, they alone count: the parameter moved again, saved, opened
            e.setHostedParameter ({ 1, -1, -1 }, 0, 0.6f);
            for (int i = 0; i < 20; ++i)
                rig.render();
            e.capturePluginStates();
            check ("add: the project is saved again, the plugin there", ProjectFile::save (e.getSong(), file, error), error);
            const auto later = ProjectFile::load (file, error);
            AudioEngine third (false);
            third.getPluginHost().addPluginFile (plugin);
            if (later)
                third.setSong (Song (*later));
            const auto last = valueIn (third);
            check ("add: ... with the parameter's last value", later.has_value() && std::abs (last - 0.6f) < 1.0e-3f, juce::String (last, 3));
        }

        // the device gets another rate just before a plugin that was opened at the old one is taken in: it is not kept beside its slot
        // for ever, and the slot has its plugin in the end, at the new rate
        void rate()
        {
            using namespace lynx;
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (500, 0.3)); });
            const auto load = e.loadingPlugin ({ 1, -1, -1 });
            for (const auto start = juce::Time::getMillisecondCounter(); load != nullptr && ! load->done && Slow::msSince (start) < 20000.0;)
                juce::Thread::sleep (5);
            check ("rate: the plugin is ready, and its slot has not taken it yet", load != nullptr && load->done && loads (e, 1));
            Slow::Device other (block, 96000.0);
            e.deviceCallback().audioDeviceAboutToStart (&other);
            e.takeLoadedPlugins();
            check ("rate: another rate since: nothing is left over beside the slots", e.getPluginHost().preloadedCount() == 0, juce::String (e.getPluginHost().preloadedCount()) + " plugins");
            e.dispatchPendingMessages(); // (its timer builds every plugin again, at the new rate)
            e.timerCallbackForTests();
            const auto arrived = rig.arrive();
            auto* p = Slow::pluginOf (e, 1);
            check ("rate: ... and the slot has its plugin, at the new rate, with its settings", arrived && p != nullptr && std::abs (p->getSampleRate() - 96000.0) < 0.5 && std::abs (valueOf (e, 1) - 0.3f) < 1.0e-3f,
                   p != nullptr ? juce::String (p->getSampleRate(), 0) + " Hz, " + juce::String (valueOf (e, 1), 3) : juce::String ("no plugin"));
            check ("rate: ... with nothing left over then either", e.getPluginHost().preloadedCount() == 0, juce::String (e.getPluginHost().preloadedCount()) + " plugins");
        }

        void notes()
        {
            using namespace lynx;
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192a", ".log");
            Slow::env ("LYNX_TEST_SLOW_LOG", file.getFullPathName());
            const juce::ScopeGuard back { [&file] { Slow::env ("LYNX_TEST_SLOW_LOG", {}); file.deleteFile(); } };
            const auto count = [&file] (const char* what) {
                juce::StringArray lines;
                file.readLines (lines);
                auto n = 0;
                for (const auto& l : lines)
                    n += juce::StringArray::fromTokens (l, " ", {})[3] == what ? 1 : 0;
                return n;
            };
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (loadMs, 0.3)); });
            for (const auto key : { 60, 64, 67 })
                e.sendLiveNote (1, key, 0.8f, true);
            for (int i = 0; i < 50; ++i)
                rig.render();
            e.sendLiveNote (1, 60, 0.0f, false); // (64 and 67 stay held)
            const auto arrived = rig.arrive();
            for (int i = 0; i < 100; ++i)
            {
                rig.render();
                juce::Thread::sleep (5);
            }
            check ("notes: of the three played while it loads, the two still held sound when it is there, the one let go does not", arrived && count ("on") == 2, juce::String (count ("on")) + " notes");
            e.sendLiveNote (1, 72, 0.8f, true);
            auto peak = 0.0f;
            for (int i = 0; i < 60; ++i)
            {
                rig.render();
                for (const auto v : rig.l)
                    peak = juce::jmax (peak, std::abs (v));
                juce::Thread::sleep (5);
            }
            check ("notes: one played after that sounds", count ("on") == 3 && peak > 0.001f, juce::String (peak, 4));
            e.sendLiveNote (1, 72, 0.0f, false);
            e.sendLiveNote (1, 64, 0.0f, false);
            e.sendLiveNote (1, 67, 0.0f, false);
            for (int i = 0; i < 100; ++i)
            {
                rig.render();
                juce::Thread::sleep (5);
            }
            peak = 0.0f;
            for (const auto v : rig.l)
                peak = juce::jmax (peak, std::abs (v));
            check ("notes: none hangs", peak < 1.0e-4f, juce::String (peak, 6));

            // (Q88) the generator of a channel whose key is held is replaced by one that loads: that one plays the key without
            // another press, and nothing before it is there
            e.sendLiveNote (0, 65, 0.7f, true);
            for (int i = 0; i < 20; ++i)
                rig.render();
            const auto before = count ("on");
            const auto start = juce::Time::getMillisecondCounterHiRes();
            std::ignore = e.editSongOrCancel ([&] (Song& s) {
                auto c = slowChannel (loadMs, 0.3);
                c.instance = s.channels[0].instance;
                s.channels[0] = std::move (c);
            });
            auto sounded = 0.0;
            while (juce::Time::getMillisecondCounterHiRes() - start < 20000.0 && sounded == 0.0)
            {
                e.takeLoadedPlugins();
                rig.render();
                if (count ("on") > before)
                    sounded = juce::Time::getMillisecondCounterHiRes() - start;
                juce::Thread::sleep (5);
            }
            check ("notes: a generator replaced under a held key: the new one plays it, once it is there", sounded >= loadMs && ! loads (e, 0), "after " + ms (sounded) + ", its load takes " + ms (loadMs));
            for (int i = 0; i < 50; ++i)
                rig.render();
            check ("notes: ... once", count ("on") == before + 1, juce::String (count ("on") - before));
            const auto offs = count ("off");
            e.sendLiveNote (0, 65, 0.0f, false);
            for (int i = 0; i < 50; ++i)
                rig.render();
            check ("notes: ... and it ends when the key is let go", count ("off") == offs + 1, juce::String (count ("off") - offs));
        }

        void sound()
        {
            using namespace lynx;
            const auto play = [this] (bool adds, bool& arrivedWhilePlaying) {
                Rig rig (plugin, host.song ({}));
                auto& e = *rig.engine;
                std::vector<float> out;
                e.seek (0.0);
                e.play();
                for (int k = 0; k < 900; ++k) // (9.6 s)
                {
                    if (k == 100)
                        std::ignore = e.editSongOrCancel ([&] (Song& s) {
                            if (adds)
                                s.channels.push_back (slowChannel (1500, 0.3));
                            else
                                s.channels.push_back (ChannelDef {}); // (an edit there too: a synth nobody plays)
                        });
                    if (adds && e.takeLoadedPlugins())
                        arrivedWhilePlaying = true;
                    rig.render (&out);
                    juce::Thread::sleep (4);
                }
                e.stop();
                return out;
            };
            auto arrived = false, none = false;
            const auto with = play (true, arrived), without = play (false, none);
            auto worst = 0.0f, loudest = 0.0f;
            auto at = -1;
            for (std::size_t i = 0; i < juce::jmin (with.size(), without.size()); ++i)
            {
                loudest = juce::jmax (loudest, std::abs (without[i]));
                if (const auto d = std::abs (with[i] - without[i]); d > worst)
                {
                    worst = d;
                    if (at < 0)
                        at = (int) (i / (2 * (std::size_t) block));
                }
            }
            check ("sound: the plugin arrives while the song plays", arrived);
            check ("sound: the other channel is the same, sample for sample", loudest > 0.01f && worst == 0.0f,
                   "loudest " + juce::String (loudest, 3) + ", largest difference " + juce::String (worst, 8) + ", first in block " + juce::String (at));
        }

        void history()
        {
            using namespace lynx;
            Rig rig (plugin, host.song ({ Slow::stateOf (0, 0, 0, 0.1) }));
            auto& e = *rig.engine;
            check ("history: a project that opens has its plugin at once, as before", Slow::pluginOf (e, 0) != nullptr && e.loadingPlugins().empty());
            const auto before = runningChildrenForTest();
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (20000, 0.3)); });
            juce::Thread::sleep (1500);
            const auto during = runningChildrenForTest();
            const auto undone = timed ([&] { e.undo(); });
            check ("history: undo while it loads is done at once", undone < windowMs && e.getSong().channels.size() == 1 && e.loadingPlugins().empty(),
                   ms (undone) + ", " + juce::String ((int) e.getSong().channels.size()) + " channels, " + juce::String ((int) e.loadingPlugins().size()) + " load");
            // (nothing is rendered: with the audio device stopped the old rack, and the unit that loads, stay)
            auto left = 0;
            const auto ended = untilProcesses (before, left);
            check ("history: ... and its process ends, long before it would have loaded; the project's own stays", before == 1 && during == 2 && left == 1 && ended < 8000.0,
                   ms (ended) + ", processes: " + juce::String (before) + " before, " + juce::String (during) + " while it loads, " + juce::String (left) + " after");

            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (2000, 0.3)); });
            check ("history: an added one arrives", rig.arrive() && Slow::pluginOf (e, 1) != nullptr);
            e.undo();
            auto arrived = false;
            const auto again = timed ([&] { e.redo(); });
            check ("history: redo brings it back while LYNX goes on", again < windowMs && loads (e, 1), ms (again));
            arrived = rig.arrive();
            check ("history: ... with its settings", arrived && std::abs (valueOf (e, 1) - 0.3f) < 1.0e-3f, juce::String (valueOf (e, 1), 3));

            auto held = timed ([&] { std::ignore = e.editSongOrCancel ([&] (Song& s) { replaceGenerator (s, 1, slowChannel (2000, 0.6)); }); });
            const auto replacing = loads (e, 1);
            arrived = rig.arrive();
            check ("history: replacing it", held < windowMs && replacing && arrived && std::abs (valueOf (e, 1) - 0.6f) < 1.0e-3f, ms (held) + ", " + juce::String (valueOf (e, 1), 3));

            e.capturePluginStates();
            held = timed ([&] { std::ignore = e.editSongOrCancel ([] (Song& s) { cloneChannel (s, 1); }); });
            check ("history: duplicating it", held < windowMs && loads (e, 2) && ! loads (e, 1), ms (held));
            arrived = rig.arrive();
            check ("history: ... and the copy has its settings", arrived && std::abs (valueOf (e, 2) - 0.6f) < 1.0e-3f, juce::String (valueOf (e, 2), 3));

            if (auto* p = Slow::pluginOf (e, 1))
                cutOffSandboxedPluginForTest (*p);
            const auto down = e.downHostedPlugins();
            const auto steps = stepsOf (e);
            auto running = 0;
            held = timed ([&] { running = e.reloadHostedPlugins (down); });
            check ("history: Reload", down.size() == 1 && running == 1 && loads (e, 1) && held < windowMs, ms (held));
            e.noteBroughtBack (down);
            arrived = rig.arrive();
            check ("history: ... it runs again, with its settings, and that is no undo step", arrived && ! e.hostedPluginDown ({ 1, -1, -1 }) && std::abs (valueOf (e, 1) - 0.6f) < 1.0e-3f
                   && stepsOf (e) == steps, juce::String (valueOf (e, 1), 3));
            check ("history: ... and one that LYNX brought back is known as one", Slow::pluginOf (e, 1) != nullptr && wasSandboxedPluginBroughtBack (*Slow::pluginOf (e, 1)));
            // a knob turned in its window (a step of its own), then Reload, and that step is undone and done again while it loads
            const auto settle = [&rig] {
                for (int i = 0; i < 20; ++i)
                    rig.render();
            };
            if (auto* p = Slow::pluginOf (e, 1))
            {
                e.pluginEditBegin (*p, true);
                e.setHostedParameter ({ 1, -1, -1 }, 0, 0.9f);
                settle();
                e.pluginEditEnd (*p, true);
                e.dispatchPendingMessages();
            }
            check ("history: a knob turned in its window is a step", stepsOf (e) == steps + 1 && std::abs (valueOf (e, 1) - 0.9f) < 1.0e-3f, juce::String (stepsOf (e) - steps));
            for (const auto forward : { false, true })
            {
                const auto wanted = forward ? 0.9f : 0.6f;
                if (auto* p = Slow::pluginOf (e, 1))
                    cutOffSandboxedPluginForTest (*p);
                std::ignore = e.reloadHostedPlugins (e.downHostedPlugins());
                const auto loading = loads (e, 1);
                forward ? e.redo() : e.undo();
                const auto still = loads (e, 1);
                arrived = rig.arrive();
                settle();
                const auto now = valueOf (e, 1);
                check (juce::String ("history: ") + (forward ? "redone" : "undone") + " while Reload loads it: the plugin comes with that step's settings", loading && still && arrived && std::abs (now - wanted) < 1.0e-3f,
                       juce::String (now, 3));
                e.capturePluginStates();
                const auto saved = Slow::valueIn (std::as_const (e.getSong()).channels[1].plugin.state);
                check ("history: ... and the next save has them", std::abs (saved - wanted) < 1.0e-3, juce::String (saved, 3));
            }
            check ("history: no arrival held the window's thread", rig.longest < windowMs, ms (rig.longest));
        }

        // another project is opened (or a new one made) while a plugin loads: that one is as it was saved, and the load is over
        void other()
        {
            using namespace lynx;
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            auto before = 0;
            untilProcesses (0, before); // (the case before this one leaves some that are still ending)
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (20000, 0.3)); });
            const auto loading = loads (e, 1);
            juce::Thread::sleep (1500);
            const auto during = runningChildrenForTest();
            const auto next = host.song ({ Slow::stateOf (0, 0, 0, 0.1), Slow::stateOf (0, 0, 0, 0.8) }); // (the same plugin in the same place)
            const auto start = juce::Time::getMillisecondCounter();
            e.setSong (next);
            e.dispatchPendingMessages();
            check ("other: a project opened while one loads is open long before that would have come", loading && Slow::msSince (start) < 12000.0 && e.loadingPlugins().empty(),
                   ms (Slow::msSince (start)));
            const auto whole = [&] {
                return e.getSong().channels.size() == next.channels.size() && std::abs (valueOf (e, 0) - 0.1f) < 1.0e-3f && std::abs (valueOf (e, 1) - 0.8f) < 1.0e-3f
                       && std::string (std::as_const (e.getSong()).channels[1].plugin.state) == std::string (next.channels[1].plugin.state) && ! e.isModified();
            };
            check ("other: ... with its own plugins and settings, not changed", whole(), juce::String (valueOf (e, 0), 3) + ", " + juce::String (valueOf (e, 1), 3));
            auto left = 0;
            const auto ended = untilProcesses (before + 2, left);
            check ("other: ... the load's process ends, its own two stay", before == 0 && during == 1 && left == 2,
                   ms (ended) + ", processes: " + juce::String (before) + " before, " + juce::String (during) + " while it loads, " + juce::String (left) + " after");
            for (const auto until = juce::Time::getMillisecondCounter() + 3000; juce::Time::getMillisecondCounter() < until; juce::Thread::sleep (20))
            {
                e.takeLoadedPlugins();
                rig.render();
            }
            check ("other: ... and nothing comes of it later", whole() && e.loadingPlugins().empty());
        }

       #if JUCE_LINUX
        // ends the plugins' processes from outside, as a crash does; how many there were
        static int endProcesses()
        {
            auto killed = 0;
            for (const auto& entry : juce::File ("/proc").findChildFiles (juce::File::findDirectories, false))
                if (entry.getFileName().containsOnly ("0123456789"))
                {
                    const auto status = entry.getChildFile ("status").loadFileAsString();
                    // (not those that ended and that nobody has waited for yet)
                    if (status.contains ("PPid:\t" + juce::String ((int) getpid()) + "\n") && ! status.contains ("State:\tZ") && ::kill (entry.getFileName().getIntValue(), SIGKILL) == 0)
                        ++killed;
                }
            return killed;
        }
       #endif

        void lost()
        {
           #if JUCE_LINUX
            using namespace lynx;
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (loadMs, 0.3)); });
            juce::Thread::sleep (2000);
            const auto killed = endProcesses();
            const auto start = juce::Time::getMillisecondCounter();
            const auto arrived = rig.arrive();
            check ("lost: its process is ended while it loads", killed == 1, juce::String (killed));
            check ("lost: the slot no longer loads, at once", arrived && Slow::msSince (start) < 3000.0 && e.loadingPlugins().empty(), ms (Slow::msSince (start)));
            check ("lost: it says why, and the settings stay", ! e.getPluginHost().getLoadFailures().isEmpty()
                   && std::string (std::as_const (e.getSong()).channels[1].plugin.state) == Slow::stateOf (loadMs, 0, 0, 0.3), e.getPluginHost().getLoadFailures().joinIntoString ("; "));
           #else
            log << "     lost: Linux only\n";
           #endif
        }

        // round 192a2: "Render through the hardware in real time" plays the live engine: a plugin that still loads would be missing in
        // the whole file (the engine takes none in while it records)
        void realtime()
        {
           #if JUCE_LINUX || JUCE_WINDOWS // (as the exports of SlowHost191p)
            using namespace lynx;
            const auto pump = [] {
                for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            };
            const auto folder = juce::File::createTempFile ("lynx192arealtime");
            folder.createDirectory();
            const auto file = folder.getChildFile ("song.wav");
            struct Exported
            {
                bool ok = false, played = false, named = false, loadedInTheFile = false;
                juce::String error;
                double tookMs = 0.0, longestTurn = 0.0;
                std::vector<float> sound;
            };
            // the song (4 s) exported in real time; `during` gets the ms since the start, true: cancel
            const auto exported = [&] (AudioEngine& e, const std::function<bool (double)>& during) {
                Exported x;
                file.deleteFile();
                exportopts::Options o;
                o.wavBits = 32;
                o.dither = exportopts::DitherMode::none;
                o.tail = exportopts::TailMode::cut;
                {
                    ExportJob job (e, o, file);
                    std::atomic<bool> done { false }, cancel { false }, played { false };
                    std::thread run ([&] {
                        x.ok = job.run ([&] (double p) { if (p > 0.0) played = true; return ! cancel.load(); }, x.error);
                        done = true;
                    });
                    const auto start = juce::Time::getMillisecondCounterHiRes();
                    while (! done.load())
                    {
                        const auto turn = juce::Time::getMillisecondCounterHiRes();
                        pump();
                        const auto now = juce::Time::getMillisecondCounterHiRes();
                        x.longestTurn = juce::jmax (x.longestTurn, now - turn);
                        x.named = x.named || AudioEngine::renderWaitsFor() == juce::String (host.type->name);
                        x.loadedInTheFile = x.loadedInTheFile || (e.isBouncing() && ! e.loadingPlugins().empty());
                        if (during && ! cancel.load() && during (now - start))
                            cancel = true;
                        juce::Thread::sleep (2);
                    }
                    run.join();
                    x.tookMs = juce::Time::getMillisecondCounterHiRes() - start;
                    x.played = played.load();
                }
                juce::AudioFormatManager formats;
                formats.registerBasicFormats();
                if (const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr)
                {
                    juce::AudioBuffer<float> data (2, (int) reader->lengthInSamples);
                    reader->read (&data, 0, data.getNumSamples(), 0, true, true);
                    x.sound.assign (data.getReadPointer (0), data.getReadPointer (0) + data.getNumSamples());
                }
                return x;
            };
            const auto sounding = [] (const std::vector<float>& v) { return (int) std::count_if (v.begin(), v.end(), [] (float f) { return std::abs (f) > 0.01f; }); };
            // LYNX's engine on a device with a thread of its own; the slow plugin's channel is the only one that plays, and an insert
            // has the same plugin in a slot
            const auto with = [&] (int load, const std::function<void (AudioEngine&)>& f) {
                AudioEngine e (true, -1, false, true);
                e.loadPluginsAside = true;
                e.getPluginHost().addPluginFile (plugin);
                const auto opened = e.openStandInDevice (48000.0, 512);
                const juce::ScopeGuard closed { [&e] { e.stop(); e.closeStandInDevice(); } };
                check ("realtime: the stand-in device opens", opened.isEmpty(), opened);
                if (opened.isNotEmpty())
                    return;
                auto s = host.song ({});
                s.patterns[0].lengthTicks = s.playlist[0].length = 8 * ppq;
                auto note = std::as_const (s).patterns[0].notes[0];
                s.patterns[0].notes.clear();
                note.channel = 1;
                note.length = 8 * ppq;
                e.setSong (s);
                e.getTransport().metronome.store (false);
                for (const auto until = juce::Time::getMillisecondCounter() + 300; juce::Time::getMillisecondCounter() < until; juce::Thread::sleep (2)) // (the device runs)
                    pump();
                std::ignore = e.editSongOrCancel ([&] (Song& song) {
                    song.channels.push_back (slowChannel (load, 0.3));
                    song.patterns[0].notes.push_back (note);
                    auto fx = EffectSlot {};
                    fx.kind = EffectKind::plugin;
                    fx.plugin = slowChannel (load, 0.3).plugin;
                    while (song.mixer.size() < 3)
                        song.mixer.emplace_back();
                    song.mixer[2].effects.push_back (fx);
                });
                check ("realtime: the channel and the slot load", e.loadingPlugins().size() == 2, juce::String ((int) e.loadingPlugins().size()));
                f (e);
            };
            with (3000, [&] (AudioEngine& e) {
                const auto waited = exported (e, {});
                const auto after = waited.ok && e.loadingPlugins().empty() ? exported (e, {}) : Exported {};
                const auto a = sounding (waited.sound), b = sounding (after.sound);
                check ("realtime: an export that starts while they load has the plugin's sound from its first note to its last, as one made afterwards",
                       waited.ok && after.ok && b > 180000 && std::abs (a - b) < 512 && waited.sound.size() == after.sound.size() && ! waited.loadedInTheFile,
                       juce::String (a) + " and " + juce::String (b) + " sounding samples of " + juce::String ((int) waited.sound.size()) + " and " + juce::String ((int) after.sound.size())
                           + ", " + waited.error + after.error);
                check ("realtime: its window says which plugin it waits for", waited.named && ! after.named && AudioEngine::renderWaitsFor().isEmpty());
                check ("realtime: nothing holds LYNX's window up meanwhile", waited.longestTurn < 600.0, ms (waited.longestTurn)); // (the start itself waits for silence)
            });
            // the sound card goes while the export still waits, or another one with another rate takes its place: it ends with a word and no
            // file (it would have been written at the old one's rate, too high or too low)
            for (const auto rate : { 0.0, 44100.0 })
                with (20000, [&] (AudioEngine& e) {
                    auto gone = 0.0;
                    const auto x = exported (e, [&] (double now) {
                        if (gone == 0.0 && now > 1000.0)
                        {
                            gone = now;
                            e.closeStandInDevice();
                            if (rate > 0.0)
                                std::ignore = e.openStandInDevice (rate, 512);
                        }
                        return false;
                    });
                    check (juce::String ("realtime: the device ") + (rate > 0.0 ? "gives way to another one" : "goes") + " while the export waits: it ends at once, says so, and leaves no file",
                           gone > 0.0 && ! x.ok && x.error == tr ("The audio device stopped during the real-time export, so the export was stopped and no file was written.") && ! x.played
                               && x.tookMs - gone < 1500.0 && ! file.existsAsFile() && ! e.isBouncing(),
                           "after " + ms (x.tookMs - gone) + ", " + x.error);
                    check ("realtime: ... and nothing holds LYNX's window up meanwhile", x.longestTurn < 600.0, ms (x.longestTurn));
                });
            with (20000, [&] (AudioEngine& e) {
                auto asked = 0.0;
                const auto x = exported (e, [&asked] (double now) { asked = now; return now > 1000.0; });
                check ("realtime: Cancel meanwhile ends it at once, before anything was played, and leaves no file",
                       ! x.ok && x.error == "cancelled" && ! x.played && x.tookMs - asked < 500.0 && ! file.existsAsFile() && ! e.isBouncing() && ! e.getTransport().playing.load(),
                       x.error + ", " + ms (x.tookMs - asked));
                check ("realtime: ... the plugins load on", e.loadingPlugins().size() == 2 && AudioEngine::renderWaitsFor().isEmpty());
            });
            finishSandboxTeardowns (30000);
            auto left = 0;
            untilProcesses (0, left); // (the two that were cancelled are still ending)
            check ("realtime: ... until the export's project goes: then their processes end", left == 0, juce::String (left) + " left");
           #if JUCE_LINUX
            with (20000, [&] (AudioEngine& e) {
                auto killed = 0;
                const auto x = exported (e, [&killed] (double now) {
                    if (now > 2000.0 && killed == 0)
                        killed = endProcesses();
                    return false;
                });
                check ("realtime: one whose process ends meanwhile stops the export, which says which plugin", killed == 2 && ! x.ok && ! x.played && ! file.existsAsFile()
                       && x.error == tr ("{0} did not get ready, so the export was stopped.", { juce::String (host.type->name) }), juce::String (killed) + " ended, " + x.error);
            });
            with (300, [&] (AudioEngine& e) {
                const auto name = tr ("{0} did not get ready, so the export was stopped.", { juce::String (host.type->name) });
                for (const auto until = juce::Time::getMillisecondCounter() + 20000; ! e.loadingPlugins().empty() && juce::Time::getMillisecondCounter() < until; juce::Thread::sleep (2))
                    pump();
                const auto killed = endProcesses();
                for (const auto until = juce::Time::getMillisecondCounter() + 1000; juce::Time::getMillisecondCounter() < until; juce::Thread::sleep (2))
                    pump();
                const auto x = exported (e, {}), y = exported (e, {});
                check ("realtime: one whose process ended before the export is named, and there is no file without it", killed == 2 && ! x.ok && ! y.ok && ! x.played
                       && ! file.existsAsFile() && x.error == name && y.error == name, juce::String (killed) + " ended, \"" + x.error + "\", \"" + y.error + "\"");
                std::ignore = e.editSongOrCancel ([] (Song& song) {
                    song.channels[1].muted = true;
                    song.mixer[2].effects[0].enabled = false;
                });
                const auto z = exported (e, {});
                check ("realtime: ... one that is switched off is not in the way", z.ok && file.existsAsFile(), z.error);
                const auto before = e.pluginsNotThere();
                std::ignore = e.editSongOrCancel ([] (Song& song) {
                    EffectSlot gone;
                    gone.kind = EffectKind::plugin;
                    gone.plugin.id = "CLAP-LYNX not on this PC-1-1";
                    gone.plugin.name = "LYNX not on this PC";
                    while (song.mixer.size() < 4)
                        song.mixer.emplace_back();
                    song.mixer[3].effects.push_back (gone);
                });
                const auto on = e.pluginsNotThere();
                std::ignore = e.editSongOrCancel ([] (Song& song) { song.mixer[3].effects.back().enabled = false; });
                check ("an export's window names the plugins that are not on this PC, unless they are switched off",
                       before.isEmpty() && on == juce::StringArray { "LYNX not on this PC" } && e.pluginsNotThere().isEmpty(), before.joinIntoString (", ") + " | " + on.joinIntoString (", "));
                // the same inside a Patcher, and inside a Patcher in that one; the plugin that is there is not named
                const auto inside = [&] (bool enabled) {
                    std::ignore = e.editSongOrCancel ([enabled, there = slowChannel (300, 0.3).plugin] (Song& song) {
                        const auto node = [] (const char* name) {
                            PatchNode n;
                            n.effect.kind = EffectKind::plugin;
                            n.effect.plugin.id = "CLAP-" + std::string (name) + "-1-1";
                            n.effect.plugin.name = name;
                            return n;
                        };
                        PatchNode inner, good = node ("there");
                        good.effect.plugin = there;
                        inner.effect.kind = EffectKind::patcher;
                        inner.effect.patcher.nodes = { node ("LYNX gone deeper") };
                        EffectSlot outer;
                        outer.kind = EffectKind::patcher;
                        outer.enabled = enabled;
                        outer.patcher.nodes = { good, node ("LYNX gone inside"), inner };
                        song.mixer[3].effects = { outer };
                    });
                    return e.pluginsNotThere();
                };
                const auto deep = inside (true), off = inside (false);
                check ("... and those inside a Patcher", deep == juce::StringArray { "LYNX gone inside", "LYNX gone deeper" } && off.isEmpty(), deep.joinIntoString (", ") + " | " + off.joinIntoString (", "));
            });
           #endif
            folder.deleteRecursively();
           #else
            log << "     realtime: Linux and Windows only\n";
           #endif
        }

        void shared()
        {
            using namespace lynx;
            const auto before = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::allTogether);
            const juce::ScopeGuard back { [before] { setPluginSandboxMode (before); } };
            auto left = 0;
            untilProcesses (0, left); // (the case before this one leaves some that are still ending)
            Slow::env ("LYNX_TEST_END_MS", "3000,3000,3000,5000"); // (the hung one below had plugins that ran: it would have its five minutes to end)
            const juce::ScopeGuard usual { [] { Slow::env ("LYNX_TEST_END_MS", {}); } };
            Rig rig (plugin, host.song ({ Slow::stateOf (0, 0, 0, 0.1) }));
            auto& e = *rig.engine;
            const auto play = [&rig] (int blocks) {
                for (int i = 0; i < blocks; ++i)
                {
                    rig.render();
                    juce::Thread::sleep (5);
                }
            };
            e.setHostedParameter ({ 0, -1, -1 }, 0, 0.9f); // (a knob turned since the project was saved: 0.1 there)
            play (50);
            (void) takeBackupAfterSetUp(); // (another case's)
            const auto notices = pluginStateNotices();
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (loadMs, 0.3)); });
            const auto turned = Slow::valueIn (std::as_const (e.getSong()).channels[0].plugin.state); // (what LYNX knew then)
            play (150);
            const auto processes = runningChildrenForTest();
            check ("shared: the plugin loads in the other one's process", loads (e, 1) && processes == 1, juce::String (processes));
            const auto backup = [&e] { // (the timed one, as MainComponent::autosave reads the settings)
                const ScopedStatePatience patience (StatePatience::background);
                e.capturePluginStates();
            };
            const auto held = timed (backup);
            check ("shared: a timed backup meanwhile holds nothing up, and says nothing", held < windowMs && pluginStateNotices() == notices && loads (e, 1),
                   ms (held) + ", " + juce::String (pluginStateNotices() - notices) + " notice(s)");
            check ("shared: ... it has the settings LYNX knew, and is not due again yet",
                   std::abs (Slow::valueIn (std::as_const (e.getSong()).channels[0].plugin.state) - turned) < 1.0e-3 && ! takeBackupAfterSetUp(), juce::String (turned, 3));
            const auto arrived = rig.arrive();
            auto again = false;
            for (const auto start = juce::Time::getMillisecondCounter(); ! again && Slow::msSince (start) < 5000.0; juce::Thread::sleep (5))
                again = takeBackupAfterSetUp();
            const auto once = again && ! takeBackupAfterSetUp();
            backup();
            const auto now = Slow::valueIn (std::as_const (e.getSong()).channels[0].plugin.state);
            check ("shared: ... it is made again once the plugin is there, with all settings", arrived && once && std::abs (now - 0.9) < 1.0e-3 && pluginStateNotices() == notices,
                   juce::String (again ? "due again, " : "not due again, ") + juce::String (now, 3));

            // a plugin that hangs in that process while it is made, and is undone: what the process's other two are asked is never
            // answered, so a timed backup has their older settings, and the user has to hear of it (LYNX says it once, with both names)
            e.setHostedParameter ({ 0, -1, -1 }, 0, 0.5f);
            play (50);
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (120000, 0.3)); });
            play (150);
            const auto hangs = loads (e, 2);
            std::ignore = e.editSongOrCancel ([] (Song& s) { s.channels.pop_back(); });
            play (50);
            const auto soon = timed (backup);
            const auto quiet = pluginStateNotices() == notices;
            for (const auto start = juce::Time::getMillisecondCounter(); Slow::msSince (start) < 12000.0;)
                play (20);
            const auto later = timed (backup);
            check ("shared: a plugin hangs while it is made and is undone: a backup right after says nothing yet, holds nothing up", hangs && quiet && soon < windowMs, ms (soon));
            check ("shared: ... one 12 s later says that the other two's settings are older ones, once each, and holds nothing up",
                   pluginStateNotices() == notices + 2 && later < windowMs, juce::String (pluginStateNotices() - notices) + " notice(s), " + ms (later));
            backup();
            check ("shared: ... not again at the next one", pluginStateNotices() == notices + 2);
        }

        // three channels and two inserts with three slots whose plugins load, under names of real ones
        void addThatLoad (lynx::AudioEngine& e)
        {
            using namespace lynx;
            std::ignore = e.editSongOrCancel ([this] (Song& s) {
                while (s.mixer.size() < 6)
                    s.mixer.emplace_back();
                const char* const names[] = { "Vital", "ValhallaVintageVerb", "Pro-Q 3" };
                for (const auto* n : names)
                {
                    auto c = slowChannel (60000, 0.3);
                    c.name = c.plugin.name = n;
                    s.channels.push_back (c);
                    auto fx = EffectSlot {};
                    fx.kind = EffectKind::plugin;
                    fx.plugin = c.plugin;
                    s.mixer[1].effects.push_back (fx);
                    s.mixer[2].effects.push_back (fx);
                }
                s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::reverb));
                s.mixer[1].effects[1].enabled = false; // (bypassed while it loads)
                s.channels[2].muted = true;
            });
        }

        // what a narrow strip's list says where the name alone is drawn
        void stripSays (lynx::MixerStrips& strips, const juce::String& where)
        {
            using namespace lynx;
            const auto box = strips.insertsAreaForSnapshot (1);
            const auto rowHeight = MixerStrips::insertsGeometry().rowHeight;
            const auto at = [&box, rowHeight] (int row) { return juce::Point<int> (box.getX() + box.getWidth() / 2, box.getY() + row * rowHeight + rowHeight / 2); };
            juce::Rectangle<int> target;
            const auto wanted = tr ("Loading {0}...", { "Vital" });
            check (where + ": the hint and the pointer's tip say that it loads", strips.hintAt (at (0)).text.startsWith (wanted) && strips.quickTipAt (at (0), target).startsWith (wanted) // (and which one it waits for: Q84)
                   && target.contains (at (0)) && ! target.contains (at (1)), strips.hintAt (at (0)).text);
            check (where + ": ... not for one that does not", ! strips.hintAt (at (3)).text.contains (tr ("Loading {0}...", { "" }).upToFirstOccurrenceOf (" ", false, false))
                   && strips.quickTipAt (at (3), target).isEmpty(), strips.hintAt (at (3)).text.substring (0, 40));
        }

        void screen()
        {
            using namespace lynx;
            const auto command = juce::SystemStats::getEnvironmentVariable ("LYNX_SCREEN_SHOT", {});
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            auto main = std::make_unique<MainWindow> ("LYNX SHARE", e);
            main->reveal();
            Xm190Kit::settle (1000);
            addThatLoad (e);
            auto& ui = main->getContent();
            ui.showPanelsForSnapshot ({ workspace::Panel::channelRack, workspace::Panel::mixer });
            auto& mixer = ui.getMixerForSnapshot();
            auto& strips = mixer.getStripsForSnapshot();
            mixer.selectTrack (1);
            const juce::ScopedValueSetter<bool> list (MixerStrips::showStripInserts, true);
            for (const auto& [layout, name, rows] : { std::tuple { mixerlayout::Layout::compact, "compact", false }, std::tuple { mixerlayout::Layout::wide, "wide", true },
                                                      std::tuple { mixerlayout::Layout::extraLarge, "extralarge", false } })
            {
                MixerStrips::showStripInserts = rows;
                strips.setLayout (layout);
                strips.updateSize();
                Xm190Kit::settle (400);
                if (layout != mixerlayout::Layout::compact) // (the pointer rests on the first slot: its tip)
                {
                    stripSays (strips, "screen " + juce::String (name));
                    juce::Desktop::setMousePosition (strips.localPointToGlobal (strips.insertsAreaForSnapshot (1).getTopLeft() + juce::Point<int> (24, 5)));
                }
                Xm190Kit::settle (1600);
                if (command.isEmpty())
                    continue;
                const auto file = folder.getChildFile ("screen-" + juce::String (name) + ".png");
                file.deleteFile();
                juce::ChildProcess grab;
                if (grab.start (command.replace ("{file}", file.getFullPathName())))
                    grab.waitForProcessToFinish (15000);
                check ("screen " + juce::String (name), mixer.isShowing() && file.getSize() > 10000, juce::String (file.getSize()) + " bytes");
            }
            main = nullptr;
        }

        void pictures()
        {
            using namespace lynx;
            const auto save = [this] (juce::Component& c, const juce::String& name) {
                const auto file = folder.getChildFile (name + ".png");
                file.deleteFile();
                juce::FileOutputStream out (file);
                check ("picture " + name, out.openedOk() && juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), out));
            };
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            addThatLoad (e);
            check ("pictures: nine load", e.loadingPlugins().size() == 9, juce::String (e.loadingPlugins().size()));
            for (const auto width : { 300, 420, 640 })
            {
                ChannelRackComponent rack (e);
                rack.setVisible (true);
                rack.setSize (width, 220);
                save (rack, "rack-" + juce::String (width));
                for (int c = 0; width == 300 && c < (int) std::as_const (e.getSong()).channels.size(); ++c)
                    if (const auto load = e.loadingPlugin ({ c, -1, -1 }))
                        check ("pictures: the hint names the plugin that loads, however narrow its row", rack.getChannelHintForSnapshot (c).text.contains (tr ("Loading {0}...", { load->name })),
                               rack.getChannelHintForSnapshot (c).text.substring (0, 80));
            }
            {
                const juce::Font font (theme::font (theme::type::body));
                const auto said = [&] (float width, ui::NarrowPlace narrow) { return ui::loadingOr (e, { -1, 1, 0 }, "Vital", font, width, narrow); };
                check ("pictures: where \"Loading Vital...\" does not fit, a slot shows the name, a channel \"Loading...\"",
                       said (400.0f, ui::NarrowPlace::showsName) == tr ("Loading {0}...", { "Vital" }) && said (400.0f, ui::NarrowPlace::saysLoading) == tr ("Loading {0}...", { "Vital" })
                           && said (40.0f, ui::NarrowPlace::showsName) == "Vital" && said (40.0f, ui::NarrowPlace::saysLoading) == tr ("Loading..."));
            }
            const juce::ScopedValueSetter<bool> list (MixerStrips::showStripInserts, true);
            for (const auto& [layout, name] : { std::pair { mixerlayout::Layout::compact, "compact" }, std::pair { mixerlayout::Layout::wide, "wide" },
                                                std::pair { mixerlayout::Layout::extraLarge, "extralarge" } })
            {
                MixerStrips::showStripInserts = layout != mixerlayout::Layout::extraLarge; // (that one has FL's own list)
                MixerComponent mixer (e);
                mixer.getStripsForSnapshot().setLayout (layout);
                mixer.setBounds (0, 0, 1000, 640);
                mixer.selectTrack (1);
                if (MixerStrips::showStripInserts || layout == mixerlayout::Layout::extraLarge)
                    if (layout != mixerlayout::Layout::compact)
                        stripSays (mixer.getStripsForSnapshot(), juce::String ("pictures ") + name);
                save (mixer, juce::String ("mixer-") + name);
            }
            const auto window = PluginLoadingWindows::makePanel ("ValhallaVintageVerb");
            save (*window, "window");
        }

        void quit()
        {
            using namespace lynx;
            auto rig = std::make_unique<Rig> (plugin, host.song ({}));
            auto before = 0;
            untilProcesses (0, before);
            std::ignore = rig->engine->editSongOrCancel ([&] (Song& s) {
                for (int i = 0; i < 5; ++i) // (three load at a time, two wait for their turn)
                    s.channels.push_back (slowChannel (20000, 0.3));
            });
            check ("quit: five load", rig->engine->loadingPlugins().size() == 5);
            juce::Thread::sleep (2000);
            auto turn = 0, line = 0;
            for (const auto& w : rig->engine->loadingPlugins())
                if (const auto said = ui::loadingOr (*rig->engine, w); said == tr ("Loading {0}...", { host.type->name }))
                    ++turn;
                else if (said.contains (tr ("Waiting for {0} to get ready...", { host.type->name })))
                    ++line;
            check ("quit: ... the two that wait for their turn say so", turn == 3 && line == 2, juce::String (turn) + " load, " + juce::String (line) + " wait");
            const auto during = runningChildrenForTest();
            const auto closed = timed ([&] { rig = nullptr; });
            check ("quit: LYNX closes at once", closed < 1000.0, ms (closed));
            auto all = false;
            const auto ended = timed ([&] { all = finishSandboxTeardowns (2000); }); // (as Main.cpp's shutdown)
            // (a process whose plugin still loads ends by itself about 3 s later; LYNX does not wait for it. That none stays once
            // LYNX is gone is asked by tests/round/loadaside192a.sh)
            check ("quit: ... with nothing left to wait for", all && before == 0 && during == 3,
                   ms (ended) + ", processes: " + juce::String (before) + " before, " + juce::String (during) + " while they load, " + juce::String (runningChildrenForTest()) + " still ending");
        }

        juce::File folder; // (pictures)
        void run (const juce::StringArray& cases)
        {
            using namespace lynx;
            setPluginSandboxAlerts (false);
            {
                AudioEngine e (false);
                e.getPluginHost().addPluginFile (plugin);
                for (const auto& t : e.getPluginHost().getKnownPlugins().getTypes())
                    if (juce::File (t.fileOrIdentifier) == plugin)
                        host.type = t;
            }
            check ("LYNX Test Slow is found", host.type.has_value(), plugin.getFullPathName());
            if (! host.type)
                return;
            const auto before = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perPlugin);
            const auto wanted = [&cases] (const char* c) { return cases.isEmpty() || cases.contains (c); };
            const std::pair<const char*, void (LoadAside192a::*)()> all[] = { { "add", &LoadAside192a::add }, { "notes", &LoadAside192a::notes }, { "rate", &LoadAside192a::rate }, { "sound", &LoadAside192a::sound },
                                                                             { "history", &LoadAside192a::history }, { "other", &LoadAside192a::other }, { "lost", &LoadAside192a::lost },
                                                                             { "realtime", &LoadAside192a::realtime }, { "shared", &LoadAside192a::shared }, { "quit", &LoadAside192a::quit } };
            for (const auto& [name, f] : all)
                if (wanted (name))
                {
                    (this->*f)();
                    finishSandboxTeardowns (30000);
                }
            if (cases.contains ("pictures"))
                pictures();
            if (cases.contains ("screen"))
                screen();
            setPluginSandboxMode (before);
        }
    };
