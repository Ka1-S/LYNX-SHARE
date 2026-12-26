    // Round 190ye (0.1.35, audit batch B13 "UI text and window behaviour" + the owner's items X1-X4): Live's default set for
    // a new Clip-launch song (2 MIDI + 2 Audio tracks), the Mixer's strip names whole at a 450 px docked Mixer (FL keeps
    // them whole), a middle click on the empty desktop opens the Plugin picker (FL), one event editor per control, the
    // Browser's empty search with its next step, an ARA editor's Detached kept for the run, and FL's stand-in for a
    // separate-process plugin's editor ("Toggle"). Included in the app class of Main.cpp; --round190yetest <report>
    // [<shot prefix>] and --selftest "round190ye". Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String yeShots;
    void yeSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (yeShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (yeShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190yeCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        yeShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        // ---- the Browser's empty search names the folder it was kept to and the next step (ledger C-browser d23390)
        {
            const auto before = layoutstyle::current();
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            const auto narrowed = BrowserComponent::nothingFoundText ("kick", "Drums");
            check ("an empty search in a folder says where and what next", narrowed.contains ("Drums") && narrowed.contains ("kick") && narrowed != BrowserComponent::nothingFoundText ("kick"), narrowed);
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            check ("Live's \"No Results\" in Clip-launch", BrowserComponent::nothingFoundText ("kick", "Drums") == tr ("No Results"));
            layoutstyle::setCurrent (before);
        }

        // ---- FL's stand-in for a separate-process plugin's editor (ledger C-pluginWrapper bd66e9)
        {
            struct Silent final : juce::AudioProcessor
            {
                const juce::String getName() const override { return "Silent"; }
                void prepareToPlay (double, int) override {}
                void releaseResources() override {}
                void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
                double getTailLengthSeconds() const override { return 0.0; }
                bool acceptsMidi() const override { return false; }
                bool producesMidi() const override { return false; }
                juce::AudioProcessorEditor* createEditor() override { return nullptr; }
                bool hasEditor() const override { return false; }
                int getNumPrograms() override { return 1; }
                int getCurrentProgram() override { return 0; }
                void setCurrentProgram (int) override {}
                const juce::String getProgramName (int) override { return {}; }
                void changeProgramName (int, const juce::String&) override {}
                void getStateInformation (juce::MemoryBlock&) override {}
                void setStateInformation (const void*, int) override {}
            } silent;
            int shows = 0, hides = 0;
            if (auto standIn = makeBridgedStandInForCheck (silent, [&shows] (juce::int64) { ++shows; }, [&hides] { ++hides; }))
            {
                check ("FL's 353 x 186 stand-in", standIn->getWidth() == 353 && standIn->getHeight() == 186,
                       juce::String (standIn->getWidth()) + " x " + juce::String (standIn->getHeight()));
                juce::TextButton* toggle = nullptr;
                juce::StringArray lines;
                for (auto* child : standIn->getChildren())
                {
                    if (auto* b = dynamic_cast<juce::TextButton*> (child))
                        toggle = b;
                    else if (auto* l = dynamic_cast<juce::Label*> (child))
                        lines.add (l->getText());
                }
                check ("its two lines", lines.size() == 2 && lines[0] == tr ("This plugin's editor window is detached.")
                                            && lines[1] == tr ("If you don't see it, click the button below to show it."), lines.joinIntoString (" | "));
                check ("its Toggle button, hint \"Show plugin editor\"", toggle != nullptr && toggle->getButtonText() == tr ("Toggle")
                                                                             && toggle->getTooltip() == tr ("Show plugin editor")
                                                                             && toggle->getBounds() == juce::Rectangle<int> (124, 113, 106, 29));
#if JUCE_LINUX || JUCE_WINDOWS // (rollup 190yj: macOS has no dispatchNextMessageOnSystemQueue; the window part below is skipped there too)
                if (toggle != nullptr)
                {
                    // (round 191ab: the click's message may wait behind another one in the queue, a timer's or an earlier
                    // check's deferred deletion: up to 64 messages are run until it has been seen; one was run before)
                    // (round 192c: 64 were too few once on Windows, after a whole self-test: a click's message goes behind every
                    // message that earlier checks left; up to 2 s now, and the report says how many it took)
                    juce::StringArray took;
                    const auto runUntil = [&took] (const std::function<bool()>& seen) {
                        const auto end = juce::Time::getMillisecondCounter() + 2000;
                        int ran = 0;
                        while (! seen() && juce::Time::getMillisecondCounter() < end && juce::detail::dispatchNextMessageOnSystemQueue (true))
                            ++ran;
                        took.add (juce::String (ran));
                    };
                    toggle->triggerClick();
                    runUntil ([&shows] { return shows > 0; });
                    const auto shownOnce = shows;
                    toggle->triggerClick();
                    runUntil ([&hides] { return hides > 0; });
                    check ("Toggle shows the editor window, a second click hides it", shownOnce == 1 && hides == 1,
                           juce::String (shows) + " / " + juce::String (hides) + ", after " + took.joinIntoString (" and ") + " messages");
                }
#endif
                yeSnap (*standIn, {}, "bridged-stand-in");
            }
            else
                log << "the stand-in: no separate-process plugins on this platform\n";
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the window part skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto layoutBefore = layoutstyle::current();
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1400, 820);
            const auto pump = [&] {
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                settle (40);
            };
            const auto to = [&] (layoutstyle::Style style) {
                layoutstyle::setCurrent (style);
                ui.setLayoutStyle (style);
                pump();
            };

            // ---- X2 (owner decision): a new Clip-launch song is Live's default set, 1 MIDI / 2 MIDI / 3 Audio / 4 Audio
            to (layoutstyle::Style::clipLaunch);
            {
                ui.startNewProjectForSnapshot (makeNewProject());
                pump();
                const auto& s = offline.getSong();
                const char* names[] { "1 MIDI", "2 MIDI", "3 Audio", "4 Audio" };
                bool named = s.playlistTracks.size() >= 4;
                for (int t = 0; named && t < 4; ++t)
                    named = s.playlistTracks[(std::size_t) t].name == names[t] && s.playlistTracks[(std::size_t) t].mixerTrack == t + 1
                            && s.playlistTracks[(std::size_t) t].mode == (t < 2 ? PlaylistTrackMode::instrument : PlaylistTrackMode::audio);
                check ("a new Clip-launch song has Live's 2 MIDI + 2 Audio tracks", named, s.playlistTracks.empty() ? juce::String() : juce::String (s.playlistTracks[0].name));
                check ("two instruments for the MIDI tracks", s.channels.size() == 2, juce::String ((int) s.channels.size()));
                check ("and Live's A Reverb / B Delay returns", sessionmixer::returnsOf (s).size() == 2);
                check ("no Track 5 strip: 4 inserts, 2 returns, the Master", s.mixer.size() == 7, juce::String ((int) s.mixer.size()));
                ui.resetLayoutForStyle();
                pump();
                if (auto* grid = ui.getClipGridForSnapshot())
                    syncClipGridMixerForSnapshot (*grid);
                pump();
                yeSnap (ui, {}, "cliplaunch-default-set");

                // X4: what one Session-meter step costs on the message thread (the meters' tick and the strips' paint),
                // times the steps a second before (the display's rate) and after (at most 60)
                if (auto* grid = ui.getClipGridForSnapshot())
                {
                    SessionMixerComponent* sm = nullptr;
                    std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                        for (auto* child : c.getChildren())
                        {
                            if (sm == nullptr)
                                sm = dynamic_cast<SessionMixerComponent*> (child);
                            if (sm == nullptr)
                                find (*child);
                        }
                    };
                    find (*grid);
                    if (sm != nullptr && sm->getWidth() > 0 && sm->getHeight() > 0)
                    {
                        juce::Image im (juce::Image::ARGB, sm->getWidth(), sm->getHeight(), true);
                        const auto steps = 300;
                        const auto t0 = juce::Time::getMillisecondCounterHiRes();
                        for (int k = 0; k < steps; ++k)
                        {
                            for (int col = 1; col <= 4; ++col) // (levels that move every step, as while playing)
                            {
                                const auto v = 0.2f + 0.6f * (float) ((k * 7 + col * 3) % 10) / 10.0f;
                                sm->setMeterForSnapshot (col, v, v * 0.9f, v, v, v);
                            }
                            sm->tick();
                            juce::Graphics g (im);
                            sm->paintEntireComponent (g, false);
                        }
                        const auto perStep = (juce::Time::getMillisecondCounterHiRes() - t0) / steps;
                        lynx::ui::MeterStep cap;
                        int capped = 0;
                        for (int f = 0; f < 1440; ++f)
                            capped += cap.due (1000.0 + f * 1000.0 / 144.0) ? 1 : 0;
                        log << "X4 Session mixer, one meter step (tick + whole paint, " << sm->getWidth() << "x" << sm->getHeight() << "): "
                            << juce::String (perStep, 3) << " ms; at 144 Hz before: 144 steps/s = " << juce::String (perStep * 144.0, 1)
                            << " ms/s, after: " << juce::String (capped / 10) << " steps/s = " << juce::String (perStep * capped / 10.0, 1) << " ms/s\n";
                    }
                }

                // a song with notes (a template, a starter) is not replaced
                auto withNotes = makeNewProject();
                if (! withNotes.patterns.empty())
                {
                    Note n;
                    n.key = 60;
                    n.length = ppq;
                    withNotes.patterns[0].notes.push_back (n);
                }
                ui.startNewProjectForSnapshot (withNotes);
                pump();
                check ("a song with notes keeps its own channels", offline.getSong().channels.size() == withNotes.channels.size()
                                                                       && (offline.getSong().playlistTracks.empty() || offline.getSong().playlistTracks[0].name != "1 MIDI"));
            }
            to (layoutstyle::Style::pattern);
            {
                const auto fresh = makeNewProject();
                ui.startNewProjectForSnapshot (fresh);
                pump();
                check ("a new Pattern song is FL's, unchanged", offline.getSong().channels.size() == fresh.channels.size() && sessionmixer::returnsOf (offline.getSong()).empty());
            }

            // ---- X3 (ledger C-mixer 12da05): the strip names whole at a 450 px docked Mixer, as FL keeps them
            {
                auto& mixer = ui.getMixerForSnapshot();
                mixer.setSize (1400, 450);
                pump();
                auto& strips = mixer.getStripsForSnapshot();
                const auto& s = offline.getSong();
                juce::StringArray cut;
                for (int t = 0; t < juce::jmin (6, (int) s.mixer.size()); ++t)
                    if (const auto shownName = strips.nameShownForSnapshot (t); shownName != lynx::utf8text::toJuce (s.mixer[(std::size_t) t].name))
                        cut.add (shownName);
                check ("Master and the inserts' names whole at 450 px", cut.isEmpty(), cut.joinIntoString (", "));
                const auto fader = strips.faderRailForSnapshot (1);
                check ("the fader keeps its room", fader.getHeight() >= 40, juce::String (fader.getHeight()));
                yeSnap (mixer, {}, "mixer-450");
                mixer.setSize (1400, 360);
                pump();
                yeSnap (mixer, {}, "mixer-360");
            }

            // ---- FL: a middle click on the empty desktop opens the Plugin picker
            {
                auto& desk = ui.getWorkspaceForSnapshot();
                if (ui.pluginPickerForSnapshot() != nullptr)
                    ui.togglePluginPickerForSnapshot();
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                const juce::Point<float> p (20.0f, 20.0f);
                const juce::MouseEvent middle (source, p, juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                               &desk, &desk, now, p, now, 1, false);
                desk.mouseDown (middle);
                pump();
                check ("a middle click on the desktop opens the Plugin picker", ui.pluginPickerForSnapshot() != nullptr);
                if (ui.pluginPickerForSnapshot() != nullptr)
                    ui.togglePluginPickerForSnapshot();
                pump();
                const juce::MouseEvent left (source, p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             &desk, &desk, now, p, now, 1, false);
                desk.mouseDown (left);
                pump();
                check ("a left click opens nothing", ui.pluginPickerForSnapshot() == nullptr);
            }

            // ---- X1: an ARA editor (no plugin entry in the song) keeps "Detached" for this run
            {
                juce::AudioProcessorGraph::AudioGraphIOProcessor io (juce::AudioProcessorGraph::AudioGraphIOProcessor::audioOutputNode);
                const auto detached = PluginWindows::detachedWithoutEntryCheck (io);
                check ("an editor with no song entry keeps Detached for the run", detached == "OK", detached);
            }

            // ---- one event editor per control, as FL (ledger C-eventEditor 683049), resizable (30e2d2)
            {
                const AutomationTarget volume { AutomationTargetKind::mixerVolume, 1, 0, 0 }, pan { AutomationTargetKind::mixerPan, 1, 0, 0 };
                const auto keyOf = [] (const AutomationTarget& t) {
                    return "eventeditor:" + juce::String ((int) t.kind) + ":" + juce::String (t.index) + ":" + juce::String (t.slot) + ":" + juce::String (t.param);
                };
                openEventEditor (offline, volume);
                pump();
                openEventEditor (offline, pan);
                pump();
                auto* first = findToolWindow (keyOf (volume));
                auto* second = findToolWindow (keyOf (pan));
                check ("two controls: two event editors", first != nullptr && second != nullptr && first != second);
                check ("the event editor can be resized", first != nullptr && first->isResizable());
                openEventEditor (offline, volume);
                pump();
                check ("the same control again: still one window for it", findToolWindow (keyOf (volume)) != nullptr && findToolWindow (keyOf (pan)) != nullptr);
                closeToolWindow (keyOf (volume));
                closeToolWindow (keyOf (pan));
                pump();
            }
        }
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
