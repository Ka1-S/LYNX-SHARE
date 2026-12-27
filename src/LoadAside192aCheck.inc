    // Round 192a2: a plugin that gets its own process loads there while LYNX goes on (engine/PluginLoads.h). Included in the app class
    // of Main.cpp; --loadaside192atest <report> <LYNX Test Slow.clap> [<cases, comma separated>]:
    //   add       an instrument that takes 6 s to load is added: how long the window's thread is held, one clear state, what the
    //             user does meanwhile stays, a project saved meanwhile holds its settings byte for byte, and its arrival is no edit
    //   notes     none is kept for it, none hangs
    //   sound     the other channels sound the same, sample for sample, with a plugin that arrives and without one
    //   history   undo while it loads ends the load and its process, redo starts it again; replace, duplicate, Reload
    //   lost      its process ends while it loads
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
            check ("add: ... and the plugin has them", Slow::pluginOf (other, 1) != nullptr && std::abs (valueOf (other, 1) - 0.3f) < 1.0e-3f, juce::String (valueOf (other, 1), 3));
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
            check ("notes: played while it loads, none sounds late", arrived && count ("on") == 0, juce::String (count ("on")) + " notes");
            e.sendLiveNote (1, 72, 0.8f, true);
            auto peak = 0.0f;
            for (int i = 0; i < 60; ++i)
            {
                rig.render();
                for (const auto v : rig.l)
                    peak = juce::jmax (peak, std::abs (v));
                juce::Thread::sleep (5);
            }
            check ("notes: one played after that sounds", count ("on") == 1 && peak > 0.001f, juce::String (peak, 4));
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

        void lost()
        {
           #if JUCE_LINUX
            using namespace lynx;
            Rig rig (plugin, host.song ({}));
            auto& e = *rig.engine;
            std::ignore = e.editSongOrCancel ([&] (Song& s) { s.channels.push_back (slowChannel (loadMs, 0.3)); });
            juce::Thread::sleep (2000);
            auto killed = 0;
            for (const auto& entry : juce::File ("/proc").findChildFiles (juce::File::findDirectories, false))
                if (entry.getFileName().containsOnly ("0123456789"))
                {
                    const auto status = entry.getChildFile ("status").loadFileAsString();
                    // (not those that ended and that nobody has waited for yet)
                    if (status.contains ("PPid:\t" + juce::String ((int) getpid()) + "\n") && ! status.contains ("State:\tZ") && ::kill (entry.getFileName().getIntValue(), SIGKILL) == 0)
                        ++killed;
                }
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
            check (where + ": the hint and the pointer's tip say that it loads", strips.hintAt (at (0)).text == wanted && strips.quickTipAt (at (0), target) == wanted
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
            const std::pair<const char*, void (LoadAside192a::*)()> all[] = { { "add", &LoadAside192a::add }, { "notes", &LoadAside192a::notes }, { "sound", &LoadAside192a::sound },
                                                                             { "history", &LoadAside192a::history }, { "other", &LoadAside192a::other }, { "lost", &LoadAside192a::lost }, { "quit", &LoadAside192a::quit } };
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
