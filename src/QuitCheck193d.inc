    // Round 193d: LYNX quits with every kind of window it has open, for real (tests/round/quit193d.sh): the app starts as always
    // with LYNX_QUIT_CHECK=<report>, opens them and asks for the end as the main window's close button does. A window in a list
    // of its own that nobody closes outlives the engine and JUCE, and is destroyed at the process's exit: a crash now and then.
    // LYNX_QUIT_CHECK_ONLY=<kind>[,<kind>...] opens only those ("none": none); LYNX_QUIT_CHECK_SAVE=1 quits with unsaved work
    // and answers the question with Save.
    struct QuitCheck
    {
        juce::File report;
        juce::StringArray only;
        bool save = false, answered = false;
        juce::File project; // (LYNX_QUIT_CHECK_SAVE: the one that is saved)
    } quitCheck;

    static juce::StringArray quitCheckWindows (const juce::Component* except = nullptr)
    {
        juce::StringArray list;
        for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
            if (const auto* w = juce::TopLevelWindow::getTopLevelWindow (i); w != nullptr && w != except)
                list.add (w->getName());
        return list;
    }
    void quitCheckSay (const juce::String& line) const { quitCheck.report.appendText (line + "\n", false, false, "\n"); }

    void startQuitCheck()
    {
        const auto file = juce::SystemStats::getEnvironmentVariable ("LYNX_QUIT_CHECK", {});
        if (file.isEmpty())
            return;
        quitCheck.report = juce::File (file);
        quitCheck.report.deleteFile();
        quitCheck.only.addTokens (juce::SystemStats::getEnvironmentVariable ("LYNX_QUIT_CHECK_ONLY", {}), ",", {});
        quitCheck.save = juce::SystemStats::getEnvironmentVariable ("LYNX_QUIT_CHECK_SAVE", {}) == "1";
        if (quitCheck.save) // (a project of its own, so that Save asks for no file)
        {
            quitCheck.project = quitCheck.report.withFileExtension ("lynx");
            juce::String error;
            auto song = lynx::Song::makeDefault();
            song.bpm = 111.0;
            const auto written = lynx::ProjectFile::save (song, quitCheck.project, error);
            quitCheckSay ((written ? "ok   the project to save is there" : "FAIL the project to save: ") + error);
            juce::Timer::callAfterDelay (3000, [this] { mainWindow->getContent().openFile (quitCheck.project); });
        }
        juce::Timer::callAfterDelay (6000, [this] { openEveryWindow(); });
    }

    void openEveryWindow()
    {
        using namespace lynx;
        auto& ui = mainWindow->getContent();
        engine->editSong ([this] (Song& s) {
            if (quitCheck.save)
                s.bpm = 123.0;
            s.videoTracks.push_back ({ "", false, 0, 0, { { "/nowhere/clip.mp4", 0.0, 0.0, 4.0, 4.0, 1 } } });
            Automation a;
            a.name = "Quit check";
            a.target = { AutomationTargetKind::none, 0, 0, 0 };
            s.automations.push_back (std::move (a));
        });
        // one effect of each window class, each in a slot of its own (NativeEffectWindows::open sends each kind to its own list)
        const std::vector<std::pair<const char*, EffectKind>> effects { { "effect", EffectKind::delay }, { "formula", EffectKind::formulaController },
            { "controller", EffectKind::xyController }, { "newtone", EffectKind::newtone }, { "visual", EffectKind::waveCandy }, { "extra", EffectKind::tuner },
            { "facet eq", EffectKind::facetEq }, { "pro", EffectKind::ember }, { "edison", EffectKind::edison }, { "patcher", EffectKind::patcher } };
        engine->editSong ([&] (Song& s) {
            s.mixer[1].effects.clear();
            for (const auto& [name, kind] : effects)
                s.mixer[1].effects.push_back (makeEffectSlot (kind));
        });
        const auto automation = (int) engine->getSong().automations.size() - 1, video = (int) engine->getSong().videoTracks.size() - 1;
        const auto add = [this] (const juce::String& kind, const std::function<void()>& open) {
            if (! quitCheck.only.isEmpty() && ! quitCheck.only.contains (kind))
                return;
            const auto before = quitCheckWindows().size();
            open();
            const auto more = quitCheckWindows().size() - before;
            quitCheckSay ((more > 0 ? "ok   opened: " : "FAIL not opened: ") + kind + (more > 1 ? " (" + juce::String (more) + ")" : juce::String()));
        };
        add ("video", [&] { videotracks::showWindow (*engine, video); });
        add ("mapping curve", [] { openMappingCurve ("Mapping", { { 0.0f, 0.0f }, { 1.0f, 1.0f } }, [] (std::vector<velmap::Point>) {}); });
        add ("missing files", [] {
            MissingFilesInfo info;
            MissingFile f;
            f.path = "/nowhere/kick.wav";
            info.files.push_back (f);
            showMissingFilesDialog (std::move (info), [] (const std::map<std::string, std::string>&) {}, {});
        });
        add ("project files", [] { showProjectFilesWindow ({}, {}); });
        add ("convert audio files", [&] { convertui::open (*engine); });
        add ("adr", [&] { adrwindow::show (*engine); });
        add ("remote control", [&] { openRemoteControlSettings (*engine, { { AutomationTargetKind::mixerVolume, 0, 0, 0 } }); });
        add ("automation", [&] { openAutomationEditor (*engine, automation); });
        add ("modulators", [&] { openModulators (*engine); });
        add ("channel", [&] { openChannelSettings (*engine, 0); });
        add ("saved chats", [] { liveui::showSavedChats(); });
        add ("tool", [&] { ui.runActionForSnapshot ("edit.history"); });
        add ("detached panel", [&] { ui.workspaceForTest().setDetached (workspace::Panel::pianoRoll, true); });
        for (std::size_t slot = 0; slot < effects.size(); ++slot)
            add (effects[slot].first, [&] { NativeEffectWindows::open (*engine, 1, (int) slot); });
        if (! quitCheck.save)
            engine->markSaved();
        juce::Timer::callAfterDelay (4000, [this] {
            quitCheckSay ("open at the end: " + quitCheckWindows (mainWindow.get()).joinIntoString (" | "));
            quitCheckSay ("asked to quit");
            if (quitCheck.save)
                answerQuitQuestion (0);
            systemRequestedQuit();
        });
    }

    void answerQuitQuestion (int tries)
    {
        juce::Timer::callAfterDelay (500, [this, tries] {
            auto* manager = juce::ModalComponentManager::getInstance();
            for (int i = 0; i < manager->getNumModalComponents(); ++i)
                if (auto* box = manager->getModalComponent (i))
                    for (auto* child : box->getChildren())
                        if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getButtonText() == lynx::tr ("Save"))
                        {
                            quitCheck.answered = true;
                            juce::String error;
                            const auto before = lynx::ProjectFile::load (quitCheck.project, error);
                            quitCheckSay (juce::String (before && before->bpm == 111.0 ? "ok   " : "FAIL ") + "the question is up, nothing is saved before its answer");
                            button->triggerClick();
                            return;
                        }
            if (tries < 20)
                answerQuitQuestion (tries + 1);
            else
                quitCheckSay ("FAIL no question about the unsaved work");
        });
    }

    // from shutdown(), the UI just gone and the engine still there
    void quitCheckAfterUi()
    {
        if (quitCheck.report == juce::File())
            return;
        const auto left = quitCheckWindows();
        quitCheckSay (left.isEmpty() ? juce::String ("ok   no window outlives the UI") : "FAIL " + juce::String (left.size()) + " windows outlive the UI: " + left.joinIntoString (" | "));
        if (! quitCheck.save)
            return;
        juce::String error;
        const auto saved = lynx::ProjectFile::load (quitCheck.project, error);
        quitCheckSay (juce::String (quitCheck.answered && saved && saved->bpm == 123.0 ? "ok   " : "FAIL ") + "Save wrote the work before LYNX ends " + error);
    }
