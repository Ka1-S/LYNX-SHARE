    // Round 190ue (PR #373, DERALKERAL; FL 2026 live check 12-02, /mnt/e/lynx-work/pr373_190ue/raw): FL's Save as window
    // (TNewProjForm) for the first save of a project never saved, driven through the real window (tool window
    // "save-project", ui/SaveProjectDialog.h) off screen: a fresh save (Project_1, its own folder, the used samples copied
    // into Samples/Imported: two "kick.wav" from different folders, one missing file), Enter in the Name field, the
    // Information fields; a second save (no window); a second new project (Project_2) given a taken name (FL's "already
    // exists, replace?" answered No, then Yes) and a folder that is not empty (FL's question, Yes); Cancel and Esc; Skip (the
    // file dialog's answer) with "Don't show this in the future"; names a file system refuses; a saved project's Save as...
    // (the file dialog, as FL) and the LYNX extra "file.saveWindowAlways" (the window for Save as... and Save to new project
    // folder...). Every question is answered and every window closed. Included in the app class of Main.cpp;
    // --round190uetest <report> [<shot prefix>] and --selftest "round190ue".
    juce::String round190ueCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // which save opens the window (FL 2026: a project never saved; a saved one with the LYNX extra only)
        check ("the window opens for a project never saved, unless 'Don't show this in the future'",
               saveOpensWindow (true, true, false) && ! saveOpensWindow (true, false, false) && saveOpensWindow (true, true, true));
        check ("a saved project's Save as... is the file dialog (FL), the window only with the LYNX extra",
               ! saveOpensWindow (false, true, false) && saveOpensWindow (false, true, true) && saveOpensWindow (false, false, true));
        check ("Windows' device names are made legal", legalProjectName ("CON") == "CON_" && legalProjectName ("lpt1.mix") == "lpt1_.mix"
                                                         && legalProjectName ("Concert") == "Concert");

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (shots);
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
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (50);
        };
        const auto writeWav = [] (const juce::File& f, double seconds) {
            f.getParentDirectory().createDirectory();
            f.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> out (f.createOutputStream().release());
            if (out == nullptr)
                return false;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), 44100.0, 1, 16, {}, 0));
            if (w == nullptr)
                return false;
            out.release();
            juce::AudioBuffer<float> b (1, (int) (seconds * 44100.0));
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (0, i, 0.5f * std::sin ((float) i * 0.05f) * std::exp (-(float) i / 4000.0f));
            return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        };
        const auto shotScale = (float) juce::jlimit (1.0, 3.0, juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SCALE", "1").getDoubleValue());
        const auto shotSuffix = juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SUFFIX", "");
        const auto shoot = [&] (juce::Component& c, const juce::String& name) {
            if (shots.isEmpty())
                return;
            const auto picture = c.createComponentSnapshot (c.getLocalBounds(), true, shotScale);
            const juce::File file (shots + "-" + name + shotSuffix + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (picture, stream);
        };
        const auto window = [] { return findToolWindow ("save-project"); };
        const auto panel = [&window]() -> juce::Component* {
            auto* w = window();
            return w != nullptr ? w->getContentComponent() : nullptr;
        };
        const auto part = [&panel] (const char* id) -> juce::Component* {
            auto* p = panel();
            return p != nullptr ? p->findChildWithID (id) : nullptr;
        };
        const auto editor = [&part] (const char* id) { return dynamic_cast<juce::TextEditor*> (part (id)); };
        const auto button = [&part] (const char* id) { return dynamic_cast<juce::Button*> (part (id)); };
        const auto text = [&part] (const char* id) {
            if (auto* l = dynamic_cast<juce::Label*> (part (id)))
                return l->getText();
            if (auto* e = dynamic_cast<juce::TextEditor*> (part (id)))
                return e->getText();
            return juce::String();
        };
        const auto on = [&button] (const char* id) { auto* b = button (id); return b != nullptr && b->getToggleState(); };
        const auto enabled = [&part] (const char* id) { auto* c = part (id); return c != nullptr && c->isEnabled(); };
        const auto visible = [&part] (const char* id) { auto* c = part (id); return c != nullptr && c->isVisible(); };
        const auto click = [&] (const char* id) {
            if (auto* b = button (id))
            {
                b->triggerClick();
                settle (60);
                return true;
            }
            return false;
        };
        const auto press = [&] (const char* id, int key) { // a key in one of the window's text fields
            if (auto* e = editor (id))
            {
                const auto used = e->keyPressed (juce::KeyPress (key));
                settle (60);
                return used;
            }
            return false;
        };
        const auto type = [&] (const char* id, const juce::String& t) {
            if (auto* e = editor (id))
            {
                e->setText (t, true);
                settle (30);
            }
        };
        const auto alertText = [] {
            if (auto* a = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent()))
                return a->getProperties()["question"].toString();
            return juce::String();
        };
        const auto answer = [&settle] (bool yes) {
            if (auto* modal = juce::Component::getCurrentlyModalComponent())
                modal->exitModalState (yes ? 1 : 0);
            settle (80);
        };
        const auto sep = juce::File::getSeparatorString();

        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round190ue-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        root.deleteRecursively();
        const auto projects = root.getChildFile ("Projects");
        projects.createDirectory();
        const auto kick = root.getChildFile ("Music/kick.wav"), kick2 = root.getChildFile ("Music2/kick.wav"), gone = root.getChildFile ("Music/gone.wav");
        check ("test samples written", writeWav (kick, 0.3) && writeWav (kick2, 0.2) && writeWav (gone, 0.1));
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const auto extraBefore = saveextras::saveWindowAlways();
        const auto collectBefore = saveextras::alwaysCollect();
        saveextras::setSaveWindowAlways (false);
        saveextras::setAlwaysCollect (false);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto referenced = [] (const Song& s) {
            juce::StringArray paths;
            for (const auto& p : safety::referencedSamples (s))
                paths.add (lynx::utf8text::toJuce (p));
            return paths;
        };
        struct Ui
        {
            AudioEngine engine { false };
            std::unique_ptr<MainComponent> main;
        };
        const auto makeUi = [&] (Ui& u) {
            u.engine.setSong (Song::makeDefault());
            u.main = std::make_unique<MainComponent> (u.engine, false);
            u.main->setSize (1600, 900);
            u.main->setSaveWindowFolderForCheck (projects);
            closeModals();
        };

        // ---- 1. a fresh save: Ctrl+S on a project never saved opens the window
        {
            Ui u;
            makeUi (u);
            auto& playlist = u.main->getPlaylistForSnapshot();
            playlist.setBounds (0, 0, 1400, 600);
            int track = 0;
            for (const auto& f : { kick, kick2, gone })
            {
                playlist.filesDropped ({ f.getFullPathName() }, playlist.headerWidthForSnapshot() + 200, playlist.trackRowForSnapshot (track++).getCentreY());
                settle (50);
            }
            gone.deleteFile(); // (a sample the project uses that is not on this computer any more)
            u.main->saveForCheck (false);
            settle (150);
            check ("fresh save: Ctrl+S on a new project opens the Save as window", window() != nullptr && window()->getName() == tr ("Save as"),
                   window() != nullptr ? window()->getName() : juce::String ("no window"));
            check ("fresh save: the name is filled in as FL's Project_1", text ("name") == "Project_1", text ("name"));
            check ("fresh save: the Location is the project's own folder, with FL's trailing separator",
                   text ("location") == projects.getChildFile ("Project_1").getFullPathName() + sep, text ("location"));
            check ("fresh save: Create new project folder and Copy used samples on, the recordings moved (FL's defaults)",
                   on ("ownFolder") && on ("copySamples") && enabled ("copySamples") && dynamic_cast<juce::ComboBox*> (part ("createdFiles")) != nullptr
                       && dynamic_cast<juce::ComboBox*> (part ("createdFiles"))->getSelectedId() == 1 && button ("dontShow") != nullptr && ! on ("dontShow"));
            if (auto* p = panel())
                shoot (*p, "window");
            click ("ownFolder");
            check ("no project folder: the Location is the folder itself and the copy options are greyed (FL)",
                   text ("location") == projects.getFullPathName() + sep && part ("copySamples") != nullptr && ! enabled ("copySamples")
                       && part ("createdFiles") != nullptr && ! enabled ("createdFiles"),
                   text ("location"));
            if (auto* p = panel())
                shoot (*p, "nofolder");
            click ("ownFolder");
            click ("info");
            check ("Information... unfolds Title, Author, Web link and Genre", visible ("title") && visible ("author") && visible ("url") && visible ("genre")
                                                                               && panel() != nullptr && panel()->getHeight() > 500);
            if (auto* p = panel())
                shoot (*p, "info");
            type ("title", "Night Drive");
            type ("author", "Deral");
            check ("fresh save: Enter in the Name field saves", press ("name", juce::KeyPress::returnKey) && window() == nullptr);
            u.main->finishPendingSave();
            settle (100);
            const auto folder = projects.getChildFile ("Project_1");
            const auto file = folder.getChildFile ("Project_1.lynx");
            check ("fresh save: <location>/Project_1/Project_1.lynx is written and is the project's file",
                   file.existsAsFile() && u.main->currentFileForCheck() == file, u.main->currentFileForCheck().getFullPathName());
            check ("copy samples: both kick.wav (two folders) copied into Samples/Imported, one renamed",
                   folder.getChildFile ("Samples/Imported/kick.wav").existsAsFile() && folder.getChildFile ("Samples/Imported/kick_2.wav").existsAsFile());
            juce::String error;
            const auto saved = ProjectFile::load (file, error);
            const auto paths = saved ? referenced (*saved) : juce::StringArray();
            check ("copy samples: the saved project uses the copies; the missing file keeps its path and the save went on",
                   saved && paths.size() == 3 && paths.contains (folder.getChildFile ("Samples/Imported/kick.wav").getFullPathName())
                       && paths.contains (folder.getChildFile ("Samples/Imported/kick_2.wav").getFullPathName()) && paths.contains (gone.getFullPathName()),
                   saved ? paths.joinIntoString (" ; ") : error);
            check ("copy samples: the originals stay", kick.existsAsFile() && kick2.existsAsFile());
            check ("Information: the title and author typed are saved", saved && saved->info.title == "Night Drive" && saved->info.author == "Deral");
            check ("no question was left open", juce::Component::getCurrentlyModalComponent() == nullptr);

            // ---- 2. the second save: Ctrl+S writes the file again, no window
            const auto before = file.getLastModificationTime();
            juce::Thread::sleep (1100);
            u.main->saveForCheck (false);
            settle (150);
            const auto noWindow = window() == nullptr;
            u.main->finishPendingSave();
            check ("second save: no window, the same file written again", noWindow && file.getLastModificationTime() > before
                                                                              && u.main->currentFileForCheck() == file && ! projects.getChildFile ("Project_2").exists());
            // ---- a saved project's Save as...: the file dialog (FL), here given its answer
            u.main->saveForCheck (true, root.getChildFile ("Desktop/copy"));
            settle (150);
            const auto noWindow2 = window() == nullptr;
            u.main->finishPendingSave();
            closeModals();
            check ("a saved project's Save as... is the file dialog, as in FL", noWindow2 && root.getChildFile ("Desktop/copy.lynx").existsAsFile());
        }

        // ---- 3. a second new project: Project_2; a name that is taken asks first (FL), No keeps the window, Yes replaces
        {
            Ui u;
            makeUi (u);
            const auto taken = projects.getChildFile ("Project_1/Project_1.lynx");
            const auto oldText = taken.loadFileAsString();
            u.main->saveForCheck (false);
            settle (150);
            check ("second new project: the name offered is Project_2 (Project_1's folder is taken)", text ("name") == "Project_2", text ("name"));
            type ("name", "Project_1");
            check ("a typed name that is taken is shown as typed (FL)", text ("location") == projects.getChildFile ("Project_1").getFullPathName() + sep,
                   text ("location"));
            press ("name", juce::KeyPress::returnKey);
            check ("taken name: FL's question 'already exists, replace it?'", alertText() == tr ("The selected project file already exists. Do you want to replace it?"),
                   alertText());
            answer (false);
            check ("taken name, No: the window stays, nothing written", window() != nullptr && taken.loadFileAsString() == oldText
                                                                            && u.main->currentFileForCheck() == juce::File());
            click ("save");
            const auto asked = alertText().isNotEmpty();
            answer (true);
            u.main->finishPendingSave();
            settle (80);
            juce::String error;
            const auto replaced = ProjectFile::load (taken, error);
            check ("taken name, Yes: the project file is replaced", asked && window() == nullptr && u.main->currentFileForCheck() == taken && replaced
                                                                        && replaced->info.title.empty(),
                   error);
            check ("no question was left open", juce::Component::getCurrentlyModalComponent() == nullptr);
        }

        // ---- 3b. round 192b: a whole path typed as the name is the place and the name (it became "_tmp_..._Track" in the projects folder)
        {
            Ui u;
            makeUi (u);
            u.main->saveForCheck (false);
            settle (150);
            const auto there = root.getChildFile ("Elsewhere");
            const auto shown = [&] (const juce::String& t) { type ("name", t); settle (500); return text ("location"); }; // (the disk is asked on another thread)
            const auto own = there.getChildFile ("Track").getFullPathName() + sep;
            const auto place = there.getFullPathName();
            check ("typed path: the folder and the name are taken from it", shown (place + sep + "Track") == own, text ("location"));
            check ("typed path: the project's extension is not part of the name", shown (place + sep + "Track.lynx") == own, text ("location"));
            check ("typed path: a file in a folder of its name gets no second one", shown (place + sep + "Track" + sep + "Track.lynx") == own, text ("location"));
            check ("typed path: a separator at the end means the place, with a free name",
                   shown (place + sep) == there.getChildFile ("Project_1").getFullPathName() + sep, text ("location"));
            check ("typed path: a folder that is there means the place too",
                   shown (projects.getFullPathName()).startsWith (projects.getFullPathName() + sep + "Project_"), text ("location"));
            check ("a name with a slash in it stays a name", shown ("AC/DC") == projects.getChildFile ("AC_DC").getFullPathName() + sep, text ("location"));
            type ("name", place + sep + "Track");
            press ("name", juce::KeyPress::returnKey);
            settle (500); // (the disk is asked first)
            u.main->finishPendingSave();
            settle (80);
            const auto file = there.getChildFile ("Track/Track.lynx");
            check ("typed path: the project is saved there", window() == nullptr && file.existsAsFile() && u.main->currentFileForCheck() == file,
                   u.main->currentFileForCheck().getFullPathName());
            closeModals();
        }

        // ---- 4. a folder that is not empty: FL's question, Yes uses it (its files stay)
        {
            Ui u;
            makeUi (u);
            const auto busy = projects.getChildFile ("Busy");
            busy.createDirectory();
            busy.getChildFile ("notes.txt").replaceWithText ("mine");
            u.main->saveForCheck (false);
            settle (150);
            const auto opened = window() != nullptr;
            type ("name", "Busy");
            const auto where = text ("location");
            press ("name", juce::KeyPress::returnKey);
            check ("folder not empty: FL's question", alertText() == tr ("The selected project folder is not empty. Do you want to use this folder as your project folder?"),
                   alertText() + " | window " + juce::String (opened ? "open" : "none") + " | " + where);
            answer (true);
            u.main->finishPendingSave();
            settle (80);
            check ("folder not empty, Yes: Busy/Busy.lynx written, its other files kept", busy.getChildFile ("Busy.lynx").existsAsFile()
                                                                                             && busy.getChildFile ("notes.txt").loadFileAsString() == "mine");
        }

        // ---- 5. Cancel and Esc: nothing written, no folder made
        {
            Ui u;
            makeUi (u);
            u.main->saveForCheck (false);
            settle (150);
            const auto offered = text ("name");
            press ("name", juce::KeyPress::escapeKey);
            check ("Esc closes the window, nothing saved", window() == nullptr && u.main->currentFileForCheck() == juce::File()
                                                               && offered.isNotEmpty() && ! projects.getChildFile (offered).exists(),
                   offered);
            u.main->saveForCheck (false);
            settle (150);
            click ("cancel");
            check ("Cancel closes the window, nothing saved", window() == nullptr && u.main->currentFileForCheck() == juce::File());

            // ---- names a file system refuses become legal in the preview and the file
            u.main->saveForCheck (false);
            settle (150);
            type ("name", "a:b?");
            check ("illegal characters become '_'", text ("location") == projects.getChildFile ("a_b_").getFullPathName() + sep, text ("location"));
            type ("name", "CON");
            check ("a Windows device name gets a '_'", text ("location") == projects.getChildFile ("CON_").getFullPathName() + sep, text ("location"));
            click ("cancel");

            // ---- 6. Skip: the regular file dialog (given its answer); "Don't show this in the future" turns the window off
            u.main->saveForCheck (false);
            settle (150);
            click ("dontShow");
            u.main->setSaveChoiceForCheck (root.getChildFile ("Desktop/skipped"));
            click ("skip");
            u.main->finishPendingSave();
            settle (80);
            closeModals();
            check ("Skip: the file dialog's answer is saved", window() == nullptr && root.getChildFile ("Desktop/skipped.lynx").existsAsFile()
                                                                  && u.main->currentFileForCheck() == root.getChildFile ("Desktop/skipped.lynx"));
            check ("Don't show this in the future: the window is off for new projects (Settings › General › Backup)", ! u.main->askSaveWindowForCheck());
        }

        // ---- 7. the LYNX extra: a saved project's Save as... and Save to new project folder... open the window (FL's "_2")
        {
            Ui u;
            makeUi (u);
            const auto opened = projects.getChildFile ("Project_1/Project_1.lynx");
            u.main->openFile (opened);
            for (int k = 0; k < 60 && u.main->currentFileForCheck() != opened; ++k)
                settle (50);
            closeModals();
            saveextras::setSaveWindowAlways (true);
            u.main->saveForSnapshot (true);
            settle (150);
            check ("extra on: Save as... of a saved project opens the window, its name with FL's _2, next to its folder",
                   window() != nullptr && text ("name") == "Project_1_2" && text ("location") == projects.getChildFile ("Project_1_2").getFullPathName() + sep,
                   text ("name") + " | " + text ("location"));
            click ("cancel");
            u.main->saveToNewProjectFolderForCheck();
            settle (150);
            check ("extra on: Save to new project folder... opens it too, with a project folder", window() != nullptr && on ("ownFolder"));
            click ("cancel");
            saveextras::setSaveWindowAlways (false);
            check ("extra on: Cancel left the project as it was", u.main->currentFileForCheck() == projects.getChildFile ("Project_1/Project_1.lynx"));
        }

        closeAllToolWindows();
        closeModals();
        check ("no window or question left behind", juce::Component::getCurrentlyModalComponent() == nullptr && window() == nullptr);
        saveextras::setSaveWindowAlways (extraBefore);
        saveextras::setAlwaysCollect (collectBefore);
        layoutstyle::setCurrent (layoutBefore);
        root.deleteRecursively();
        return result;
#endif
    }
