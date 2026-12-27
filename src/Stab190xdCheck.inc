    // Round 190xd (0.1.35 stability batch 8, audit W6 gaps §0c), the app-side checks:
    //  - #3 crash a07c8bfb: the window-order keeper with a modal component up returns at once (round 190wp's guard, taken
    //    here: before it, matchWindowOrderToScreen and JUCE's bringModalComponentsToFront raised each other until the
    //    stack overflowed);
    //  - #8 quit after Clip-launch: a main window switched Pattern → Clip-launch → Pattern → Clip-launch with the empty-state
    //    hints on is deleted there (the quit); the hint cards hold no view registration afterwards (before round 190ws's fix,
    //    taken here, ~ClipGridComponent called the freed hint card: the crash at quit); #8b the quit with JUCE's built-in
    //    file chooser open (the modal manager deleted its dialog box, a member of the chooser);
    //  - #7 a VST3 editor's view attaches from the message loop once its window's native window is there, never inside
    //    PluginWindows::open (crash class attachPluginWindow ← PluginWindows::open);
    //  - #4 the update bar: ✕ hides it until the next start and skips nothing; "Skip this version" skips; the crash dialog
    //    offers the update ("Fixed in ..." when the release names the crash);
    //  - #11 the stale save temps of a project's folder go, newer ones and the user's files stay;
    //  - #12 a save whose text holds a lone surrogate reads back as written;
    //  - #14 a project handed over by a second start opens in this window, and waits while recording.
    // --stab190xdtest <report> and --selftest "stab190xd". Leaves no window or modal state behind.
    // Round 190xd (#13, audit W6 F-metronome gap 1): where the live engine's click leaves the output against the beat grid,
    // at `rate` with `block`-sample callbacks: the live AudioEngine on the stand-in device, an empty song at 120 bpm, the
    // metronome on, Play. Each click's onset (first sample above -80 dBFS after 2,000 quiet ones) mapped to a song tick
    // through the transport position after each callback. Returns the largest |onset - beat - Master PDC| in samples (the
    // click should leave with the music: the Master's delay compensation late), -1 when nothing was heard.
    // `mode` 0: the stand-in device opens at `rate`; 1: then the engine moves to another device type at the same rate
    // before the song is set (audit W6's route); 2: the song plays first on a 44.1 kHz device, then the engine moves to
    // one at `rate` (a sample rate change in Settings › Audio)
    struct Stab190xdSwitchType final : juce::AudioIODeviceType
    {
        Stab190xdSwitchType (double r, int b, lynx::standin::Device::Tap t)
            : juce::AudioIODeviceType ("LYNX 190xd switch"), rate (r), block (b), tap (std::move (t)) {}
        void scanForDevices() override {}
        juce::StringArray getDeviceNames (bool input) const override { return input ? juce::StringArray() : juce::StringArray ("Stand-in device"); }
        int getDefaultDeviceIndex (bool input) const override { return input ? -1 : 0; }
        int getIndexOfDevice (juce::AudioIODevice* d, bool input) const override { return d != nullptr && ! input ? 0 : -1; }
        bool hasSeparateInputsAndOutputs() const override { return false; }
        juce::AudioIODevice* createDevice (const juce::String&, const juce::String&) override { return new lynx::standin::Device (rate, block, 0, tap); }
        const double rate;
        const int block;
        const lynx::standin::Device::Tap tap;
    };
    static int stab190xdClickTiming (double rate, int block, juce::String& log, int mode = 0)
    {
        using namespace lynx;
        struct Shared
        {
            std::vector<float> out;
            struct Block { std::int64_t end; double posAfter; bool playing; };
            std::vector<Block> blocks;
            std::atomic<std::int64_t> frames { 0 }, playingFrames { 0 };
            std::atomic<bool> armed { false }; // (from Play on: before it a fast device would fill the buffer with silence)
            AudioEngine* engine = nullptr;
        } shared;
        shared.out.reserve ((std::size_t) (rate * 8.0) + 8192);
        shared.blocks.reserve (16384);
        AudioEngine e (false);
        shared.engine = &e;
        const standin::Device::Tap tap = [&shared] (const juce::AudioBuffer<float>& b) {
            const auto n = b.getNumSamples();
            if (! shared.armed.load())
                return;
            if (shared.engine->getTransport().callbackPlaying.load())
                shared.playingFrames.fetch_add (n);
            if (shared.out.size() + (std::size_t) n <= shared.out.capacity() && shared.blocks.size() < shared.blocks.capacity())
            {
                shared.out.insert (shared.out.end(), b.getReadPointer (0), b.getReadPointer (0) + n);
                const auto& t = shared.engine->getTransport();
                shared.blocks.push_back ({ (std::int64_t) shared.out.size(), t.positionTicks.load(), t.callbackPlaying.load() });
            }
            shared.frames.fetch_add (n);
        };
        const auto pump = [&e] (int times) {
            for (int i = 0; i < times; ++i)
            {
                e.timerCallbackForTests();
                juce::Thread::sleep (5);
            }
        };
        auto song = Song::makeDefault();
        song.bpm = 120.0;
        song.mode = PlayMode::song;
        song.playlist.clear();
        for (auto& p : song.patterns)
            p.notes.clear();
        const auto opened = e.openStandInDevice (mode == 2 ? 44100.0 : rate, block, mode == 0 ? tap : standin::Device::Tap {}, 0);
        if (opened.isNotEmpty())
        {
            log << "click timing " << rate << "/" << block << ": no device (" << opened << ")\n";
            return -1;
        }
        if (mode == 2)
        {
            e.setSong (song);
            pump (20);
        }
        if (mode != 0)
        {
            auto& dm = e.getDeviceManager();
            dm.addAudioDeviceType (std::make_unique<Stab190xdSwitchType> (rate, block, tap));
            dm.setCurrentAudioDeviceType ("LYNX 190xd switch", true);
            auto setup = dm.getAudioDeviceSetup();
            setup.outputDeviceName = "Stand-in device";
            setup.sampleRate = rate;
            setup.bufferSize = block;
            if (const auto err = dm.setAudioDeviceSetup (setup, true); err.isNotEmpty() || dm.getCurrentAudioDevice() == nullptr
                                                                         || dm.getCurrentAudioDevice()->getCurrentSampleRate() != rate)
            {
                log << "click timing " << rate << "/" << block << " mode " << mode << ": the switch failed (" << err << ")\n";
                e.closeStandInDevice();
                return -1;
            }
            pump (5);
        }
        if (mode != 2)
            e.setSong (song);
        pump (20);
        e.getTransport().metronome.store (true);
        e.stop();
        e.rewind();
        pump (3);
        shared.armed.store (true);
        e.startPlayback();
        const auto since = juce::Time::getMillisecondCounter();
        while (shared.playingFrames.load() < (std::int64_t) (4.0 * rate) && juce::Time::getMillisecondCounter() - since < 30000)
            pump (1);
        e.stop();
        pump (3);
        const auto pdc = e.getPdcPlan().total;
        e.closeStandInDevice();
        const auto tps = 120.0 * ppq / (60.0 * rate);
        int worst = -1, onsets = 0;
        std::int64_t quiet = 100000;
        std::size_t k = 0;
        juce::String errors;
        for (std::int64_t f = 0; f < (std::int64_t) shared.out.size(); ++f)
        {
            const auto loud = std::abs (shared.out[(std::size_t) f]) > 1.0e-4f;
            if (loud && quiet >= 2000)
            {
                while (k < shared.blocks.size() && shared.blocks[k].end <= f)
                    ++k;
                if (k < shared.blocks.size() && shared.blocks[k].playing)
                {
                    const auto tick = shared.blocks[k].posAfter - (double) (shared.blocks[k].end - f) * tps;
                    const auto late = (tick - std::round (tick / ppq) * ppq) / tps;
                    const auto off = (int) std::lround (std::abs (late - pdc));
                    worst = std::max (worst, off);
                    if (++onsets <= 4)
                        errors << juce::String (late, 1) << " ";
                }
            }
            quiet = loud ? 0 : quiet + 1;
        }
        float peak = 0.0f;
        for (const auto v : shared.out)
            peak = std::max (peak, std::abs (v));
        const auto playingBlocks = std::count_if (shared.blocks.begin(), shared.blocks.end(), [] (const Shared::Block& b) { return b.playing; });
        log << "click timing " << rate << "/" << block << " mode " << mode << ": " << onsets << " clicks, late " << errors << "samples, Master PDC "
            << pdc << " (" << (int) shared.blocks.size() << " callbacks, " << (int) playingBlocks << " playing, peak " << peak << ")\n";
        return onsets >= 4 ? worst : -1;
    }

    juce::String stab190xdCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // #11: the save temps (no UI)
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-stab190xd-temps");
            folder.deleteRecursively();
            folder.createDirectory();
            const auto old = juce::Time::getCurrentTime() - juce::RelativeTime::hours (2);
            const auto make = [&folder] (const char* name, juce::Time when) {
                auto f = folder.getChildFile (name);
                f.replaceWithText ("{}");
                f.setLastModificationTime (when);
                return f;
            };
            const auto stale = make (".Song_temp3fa9c2.lynx", old);
            const auto staleNumbered = make (".Song_temp3fa9c2(2).lynx", old);
            const auto fresh = make (".Song_temp77aa01.lynx", juce::Time::getCurrentTime() + juce::RelativeTime::seconds (5));
            const auto user = make ("Song_temp3fa9c2.lynx", old);
            const auto otherSong = make (".Other_temp3fa9c2.lynx", old);
            const auto project = make ("Song.lynx", old);
            const auto removed = MainComponent::sweepSaveTemps (folder, "Song");
            check ("#11: the stale save temps of the project go", removed == 2 && ! stale.exists() && ! staleNumbered.exists(),
                   juce::String (removed) + " removed");
            check ("#11: a temp of this session, the user's files and other projects' temps stay",
                   fresh.exists() && user.exists() && otherSong.exists() && project.exists());
            check ("#11: the backup folder's sweep (any project) takes the other project's stale temp",
                   MainComponent::sweepSaveTemps (folder, {}) == 1 && ! otherSong.exists() && fresh.exists() && user.exists());
            folder.deleteRecursively();
        }

        // #15 (W6-L-3): the settings files' depth cap (engine/SafeParse.h): a plugins.xml / JSON nested 2,000 / 5,000 deep is
        // refused as damaged instead of recursing until the stack overflows; ordinary files read as before
        {
            using namespace safeparse;
            juce::String deep, deepJson;
            for (int k = 0; k < 2000; ++k)
                deep << "<a>";
            for (int k = 0; k < 5000; ++k)
                deepJson << "[";
            juce::var v;
            check ("#15: a 2,000-deep XML is refused without recursing", xmlDepth (deep) > maxDepth && parseXml (deep) == nullptr);
            check ("#15: a 5,000-deep JSON is refused without recursing", jsonDepth (deepJson) > maxDepth && parseJson (deepJson, v).failed() && v.isVoid());
            check ("#15: comments, CDATA, quoted '<' and empty elements do not count",
                   xmlDepth ("<?xml version=\"1.0\"?><!-- <x><x><x> --><a b=\"<c>\"><d/><e><![CDATA[<f><g>]]></e></a>") == 2);
            const auto plugins = parseXml ("<KNOWNPLUGINS><PLUGIN name=\"x\"/></KNOWNPLUGINS>");
            check ("#15: an ordinary plugins.xml reads", plugins != nullptr && plugins->getNumChildElements() == 1);
            check ("#15: JSON strings do not count", jsonDepth ("{\"a\": \"[[[[\", \"b\": [1, {\"c\": 2}]}") == 3
                                                     && parseJson ("{\"a\": 1}", v).wasOk() && (int) v["a"] == 1);
        }

        // #12: the save's read-back with a lone surrogate in the text
        {
            const juce::juce_wchar chars[] = { '{', '"', 'c', '"', ':', '"', 'a', 0xD800, 'b', '"', '}', 0 };
            const juce::String text { juce::CharPointer_UTF32 (chars) };
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-stab190xd-surrogate.lynx");
            juce::String why;
            const auto written = safewrite::writeText (file, text, why, false, false, nullptr);
            const auto oldSaid = file.loadFileAsString() != text; // (the read-back before round 190xd)
            check ("#12: a text with a lone surrogate reads back as written", written && ProjectFile::readsBackAs (file, text),
                   oldSaid ? "the old text compare called it damaged" : "the old text compare agreed");
            file.replaceWithText ("{\"c\":\"ab\"}");
            check ("#12: a file that differs still fails the read-back", ! ProjectFile::readsBackAs (file, text));
            file.deleteFile();
        }

        // #13 (audit W6 F-metronome): the live click leaves with the music, the Master's delay compensation after the beat
        // (within 3 samples: the sound's own first samples sit under the onset threshold), at 96 kHz and after a move to another device
        for (const auto& [rate, block, mode] : { std::tuple { 96000.0, 256, 0 }, std::tuple { 48000.0, 64, 1 } })
        {
            const auto worst = stab190xdClickTiming (rate, block, log, mode);
            check ("#13: the click at " + juce::String (rate / 1000.0, 1) + " kHz leaves with the music", worst >= 0 && worst <= 3,
                   "|click - beat - PDC| " + juce::String (worst) + " samples");
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the UI part skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (1);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };

        // #3 a07c8bfb: the order keeper with a modal component inside the main window, then in a dialog window
        {
            auto* previous = mainWindowComponent();
            juce::DocumentWindow main ("LYNX 190xd main", juce::Colours::black, 0, true);
            main.setUsingNativeTitleBar (true);
            main.setBounds (40, 40, 420, 300);
            juce::Component content, modal;
            content.setSize (400, 280);
            modal.setBounds (10, 10, 100, 60);
            main.setContentNonOwned (&content, false);
            main.setVisible (true);
            setMainWindowForOwnership (&main);
            juce::DocumentWindow above ("LYNX 190xd above", juce::Colours::darkgrey, 0, true);
            above.setUsingNativeTitleBar (true);
            above.setBounds (80, 80, 240, 160);
            above.setVisible (true);
            keepAboveMainWindow (above);
            content.addAndMakeVisible (modal);
            modal.enterModalState (false);
            const auto trips = windowOrderTripsForTest();
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            main.toFront (false);
            above.toFront (false);
            matchWindowOrderToScreen();
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            check ("#3 a07c8bfb: the order keeper returned under a modal component", windowOrderDepthForTest() == 0 && windowOrderTripsForTest() > trips,
                   juce::String (ms, 1) + " ms");
            check ("#3: the modal component is still the modal one", modal.isCurrentlyModal());
            modal.exitModalState (0);
            content.removeChildComponent (&modal);
            {
                juce::DocumentWindow dialog ("LYNX 190xd dialog", juce::Colours::dimgrey, 0, true);
                dialog.setUsingNativeTitleBar (true);
                dialog.setBounds (120, 120, 200, 120);
                dialog.setVisible (true);
                dialog.enterModalState (false);
                const auto before = windowOrderTripsForTest();
                main.toFront (false);
                above.toFront (false);
                matchWindowOrderToScreen();
                check ("#3: a modal dialog window: the order keeper returned without raising", windowOrderDepthForTest() == 0 && windowOrderTripsForTest() > before);
                dialog.exitModalState (0);
                dialog.setVisible (false);
            }
            setMainWindowForOwnership (previous);
            above.setVisible (false);
            main.setVisible (false);
            main.clearContentComponent();
            settle (300); // (the order keeper's retry after the modal state, 250 ms)
            check ("#3: no modal state left behind", juce::Component::getCurrentlyModalComponent() == nullptr);
        }

        // #7: a VST3 editor's view attach (ui/PluginWindow.cpp)
        {
            juce::String attachLog;
            const auto attach = PluginWindows::deferredAttachCheck (attachLog);
            log << attachLog;
            check ("#7: the VST3 view attaches once its window is on the screen", attach == "OK", attach);
            // round 190zy-C (owner decision L4 A): the wrapper frame answers the click at once, "Loading <plugin>..."
            juce::String loadingLog;
            const auto loading = PluginWindows::loadingFrameCheck (loadingLog);
            log << loadingLog;
            check ("#7b: a plugin window opens loading and its editor comes after", loading == "OK", loading);
            juce::String limitsLog; // (round 192a)
            const auto limits = PluginWindows::ownLimitsCheck (limitsLog);
            log << limitsLog;
            check ("#7c: a plugin window follows its view's own limits, and never for ever", limits == "OK", limits);
        }

        // #4: the update bar's ✕ and "Skip this version"; the crash dialog's update offer
        {
            const auto skippedBefore = updater::skippedVersion();
            updater::setSkippedVersionForChecks ({});
            {
                updater::UpdateBar bar;
                bar.setSize (900, updater::UpdateBar::height);
                bar.showForSnapshot (0);
                check ("#4: the bar offers 0.1.22-alpha with its own Skip button", bar.isVisible() && bar.otherButtonForChecks().isVisible()
                       && bar.otherButtonForChecks().getButtonText() == tr ("Skip this version"));
                bar.closeButtonForChecks().triggerClick();
                settle (30);
                check ("#4: the close button hides the bar", ! bar.isVisible());
                check ("#4: the close button skips no version (the bar comes back at the next start)", updater::skippedVersion().isEmpty(), updater::skippedVersion());
                bar.showForSnapshot (0);
                bar.otherButtonForChecks().triggerClick();
                settle (30);
                check ("#4: Skip this version skips it and hides the bar", updater::skippedVersion() == "0.1.22-alpha" && ! bar.isVisible(),
                       updater::skippedVersion());
            }
            updater::setSkippedVersionForChecks (skippedBefore);
            const auto offer = [&] (int kind) {
                auto dialog = crashreporter::makeDialogForSnapshot (false, kind);
                return dialog != nullptr ? crashreporter::updateOfferTextOf (*dialog) : juce::String ("(no dialog)");
            };
            const auto none = offer (0), available = offer (1), named = offer (2);
            check ("#4: the crash dialog without a newer release offers nothing", none.isEmpty(), none);
            check ("#4: the crash dialog offers a newer release", available == tr ("LYNX SHARE {0} is available. Updating may fix this crash.", { "0.1.35" }), available);
            check ("#4: the crash dialog says which release fixed this crash", named == tr ("Fixed in LYNX SHARE {0}. Update now to get the fix.", { "0.1.35" }), named);
            closeModals();
        }

        // #8: quit after Clip-launch; #14: a handed-over project
        {
            using Style = layoutstyle::Style;
            struct Keep
            {
                Style layout = layoutstyle::current();
                bool detail = DetailView::shownSetting;
                ~Keep()
                {
                    layoutstyle::setCurrent (layout);
                    DetailView::shownSetting = detail;
                }
            } keep;
            const auto baseline = onboardui::EmptyHintCard::listeningForChecks();
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            {
                auto ui = std::make_unique<MainComponent> (offline, false);
                ui->setSize (1400, 860);
                ui->addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
                ui->setTopLeftPosition (0, 0);
                ui->setVisible (true);
                closeModals();
                ui->setOnboardingForSnapshot (true);
                ui->setLayoutStyle (Style::pattern);
                ui->updateOnboarding();
                settle (80);
                for (const auto s : { Style::clipLaunch, Style::pattern, Style::clipLaunch, Style::simple, Style::clipLaunch })
                {
                    ui->setLayoutStyle (s);
                    settle (20);
                }
                check ("#8: the window is in Clip-launch with its empty-state hint", ui->isClipLaunchWorkflow() && ui->emptyHintForSnapshot() != nullptr);

                // #14: a project another start handed over: waits while recording, opens once it stops
                const auto project = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-stab190xd-handed.lynx");
                juce::String why;
                ProjectFile::save (makeNewProject(), project, why);
                offline.getTransport().recording.store (true);
                ui->openHandedOffFile (project);
                settle (100);
                check ("#14: while recording the handed-over project waits", ui->pendingHandedOff == project && ui->currentFileForChecks() != project);
                offline.getTransport().recording.store (false);
                for (int k = 0; k < 40 && ui->currentFileForChecks() != project; ++k)
                    settle (50);
                check ("#14: it opens in this window once the recording stops", ui->currentFileForChecks() == project && ui->pendingHandedOff == juce::File(),
                       ui->currentFileForChecks().getFileName());
                closeModals();
                // #13: the latency ping's card sits in the window's corner and "Not now" takes it away (no ping, no window)
                if (auto* card = ui->showLatencyNoticeForSnapshot ("LYNX test device"))
                {
                    check ("#13: the latency card is inside the window", ui->getLocalBounds().contains (card->getBounds()), card->getBounds().toString());
                    card->laterButtonForChecks().triggerClick();
                    settle (80);
                    check ("#13: Not now takes the card away and opens nothing", ui->latencyNoticeCard() == nullptr && juce::Component::getCurrentlyModalComponent() == nullptr);
                }
                else
                    check ("#13: the latency card", false);
                // back in Clip-launch for the quit (the project's own layout may have switched it)
                ui->setLayoutStyle (Style::clipLaunch);
                settle (20);
                ui = nullptr; // (the quit: the main window goes while Clip-launch shows)
                settle (50);
                project.deleteFile();
            }
            check ("#8: after the quit no hint card is a listener of a view", onboardui::EmptyHintCard::listeningForChecks() == baseline,
                   juce::String (onboardui::EmptyHintCard::listeningForChecks() - baseline) + " left");
            closeModals();
        }
        // #8b (UI monkey under ASan, seeds 3212 / 3213 / 3214 / 3201): the quit's closeModalWindows with JUCE's built-in
        // file chooser up. Before: the modal manager deleted the chooser's dialog box, a member of the chooser (ASan:
        // "attempting free on address which was not malloc()-ed"; release builds: heap corruption at quit)
        {
            auto chooser = lynx::ui::makeBuiltInFileChooser ("190xd", juce::File(), "*");
            int calls = 0;
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [&calls] (const juce::FileChooser&) { ++calls; });
            settle (5);
            const auto up = dynamic_cast<juce::FileChooserDialogBox*> (juce::Component::getCurrentlyModalComponent()) != nullptr;
            lynx::closeModalWindows();
            chooser = nullptr;
            check ("#8b: the quit closes JUCE's built-in file chooser like a cancel (its box is the chooser's, not the manager's)",
                   up && calls == 1 && juce::Component::getCurrentlyModalComponent() == nullptr,
                   juce::String ("open ") + (up ? "yes" : "no") + ", callbacks " + juce::String (calls));
        }
        // the same chooser dismissed (Escape) as the quit starts: the manager's update that ends it never comes (JUCE posts
        // no message once the quit is posted; dropped here the same way), the box still in its stack, inactive
        {
            auto chooser = lynx::ui::makeBuiltInFileChooser ("190xd", juce::File(), "*");
            int calls = 0;
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [&calls] (const juce::FileChooser&) { ++calls; });
            settle (5);
            auto* box = dynamic_cast<juce::FileChooserDialogBox*> (juce::Component::getCurrentlyModalComponent());
            if (box != nullptr)
            {
                box->exitModalState (0);
                ((juce::AsyncUpdater*) juce::ModalComponentManager::getInstance())->cancelPendingUpdate(); // (as at quit)
            }
            lynx::closeModalWindows();
            chooser = nullptr;
            check ("#8b: the quit with the built-in file chooser dismissed but its update dropped (as JUCE does once the quit is posted)",
                   box != nullptr && calls == 1 && juce::Component::getCurrentlyModalComponent() == nullptr,
                   juce::String ("open ") + (box != nullptr ? "yes" : "no") + ", callbacks " + juce::String (calls));
        }
        check ("no modal state left behind", juce::Component::getCurrentlyModalComponent() == nullptr);
        return result;
#endif
    }

    // --stab190xdtest <report> --stab190xdshot <prefix> (round 190xd): pictures of the new UI, at the shot scale
    // (--shot-scale 1.5 for 150 %): the update bar with its Skip button, the crash dialog's update strip (fixed in / available),
    // the latency ping's card in a main window, Settings › General (the start-up toggle). The file names list what was written.
    juce::StringArray stab190xdShots (const juce::String& prefix)
    {
        using namespace lynx;
        juce::StringArray written;
        const auto save = [&] (juce::Component& c, const juce::String& name) {
            juce::Component frame;
            frame.setSize (c.getWidth(), c.getHeight());
            frame.setOpaque (true);
            const auto* parent = c.getParentComponent();
            if (parent == nullptr)
            {
                frame.addAndMakeVisible (c);
                c.setTopLeftPosition (0, 0);
            }
            auto image = shot::paint (parent == nullptr ? frame : c, theme::panel);
            if (parent == nullptr)
                frame.removeChildComponent (&c);
            const auto file = shot::file (juce::File (prefix + name));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream(); out != nullptr && png.writeImageToStream (image, *out))
                written.add (file.getFileName());
        };
        {
            updater::UpdateBar bar;
            bar.setSize (1100, updater::UpdateBar::height);
            bar.showForSnapshot (0);
            save (bar, "-update-bar-skip.png");
        }
        for (const auto [kind, name] : { std::pair { 2, "-crash-fixed.png" }, std::pair { 1, "-crash-update.png" } })
            if (auto dialog = crashreporter::makeDialogForSnapshot (false, kind))
                save (*dialog, name);
        {
            latencynotice::Card card ("Focusrite USB Audio", nullptr);
            save (card, "-latency-card.png");
        }
        {
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            MainComponent ui (offline, false);
            ui.setSize (1400, 860);
            if (ui.showLatencyNoticeForSnapshot ("Focusrite USB Audio") != nullptr)
                save (ui, "-latency-notice-window.png");
            if (auto general = makeSettingsPanel (offline, SettingsPage::general))
            {
                general->setSize (general->getWidth(), juce::jmax (general->getHeight(), 2600)); // (tall: the Start-up section with its new switch in view)
                save (*general, "-settings-general.png");
            }
        }
        return written;
    }
