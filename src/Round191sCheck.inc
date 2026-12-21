    // Round 191s (0.1.35's last leftovers). Included in the app class of Main.cpp; --round191stest <report> [<shots prefix>]
    // and --selftest "round191s".
    //  A-C. Discord (a take "could not create C:\Users\...\Documents\LYNX\Projects\<song>\Audio\Recorded\<take>.wav"): a
    //     recording, save or export the system refused says why (core/WriteBlock.h, ui/WriteBlockedDialog.h; the LYNX
    //     extra "files.explainBlockedWrites"): the kinds of a failure, the dialog's words and buttons on this platform, and
    //     the main window's recording notice and save going to it. The shots: the dialogs, and the short box they replace.
    //  D. #506 ("Discard don't work", Windows 11): a project not from LYNX (a .mid), edited, File › Open, Discard: the Open
    //     dialog opens in front of the main window and opens the file picked; the same Discard for File › New and for a
    //     close. On Windows through the system's dialog (the report's way, round 190yr's fix); elsewhere JUCE's own.
    //  E. #472's rest: FPC's envelope editor, FL's ▾ Options menu, the point selection and its keys, a group drag,
    //     Type in value... and the level scroller.
    juce::String round191sCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        using writeblock::Kind;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (check, shotPrefix);
        log << "skipped on this platform (the check pumps the message queue)\n";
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
        const auto settleUntil = [] (int ms, const std::function<bool()>& done) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (! done() && juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (5);
            }
            return done();
        };
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (40);
        };
        const auto shoot = [&shotPrefix] (juce::Component* c, const juce::String& name) {
            if (shotPrefix.isEmpty() || c == nullptr)
                return;
            const auto image = c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f);
            juce::File file (shotPrefix + "-" + name + ".png");
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::FileOutputStream out (file);
            juce::PNGImageFormat().writeImageToStream (image, out);
        };
        const auto findId = [] (juce::Component& root, const juce::String& id) {
            std::function<juce::Component*(juce::Component&)> find = [&] (juce::Component& c) -> juce::Component* {
                if (c.getComponentID() == id)
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* f = find (*child))
                        return f;
                return nullptr;
            };
            return find (root);
        };
        const auto setEnv = [] (const char* name, const juce::String& value) {
 #if JUCE_WINDOWS
            _putenv_s (name, value.toRawUTF8());
 #else
            if (value.isEmpty())
                unsetenv (name);
            else
                setenv (name, value.toRawUTF8(), 1);
 #endif
        };
 #if JUCE_WINDOWS
        constexpr bool windows = true;
 #else
        constexpr bool windows = false;
 #endif
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto extraWas = writeblock::explain;
        const auto oldDialog = juce::SystemStats::getEnvironmentVariable ("LYNX_FILE_DIALOG", {});
        if (! windows)
            setEnv ("LYNX_FILE_DIALOG", "builtin"); // (JUCE's own chooser: no zenity in a check)
        closeModals();

        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round191s-" + juce::String (juce::Time::currentTimeMillis()));
        root.createDirectory();
        const auto notAFolder = root.getChildFile ("not-a-folder.txt");
        notAFolder.replaceWithText ("x");
        // (a folder that can't be made: its parent is a file. Windows: ERROR_PATH_NOT_FOUND; POSIX: ENOTDIR)
        const auto unreachableTake = notAFolder.getChildFile ("Audio").getChildFile ("Recorded").getChildFile ("Take_1.wav");

        // ---- A. the kinds
        {
            check ("A the system's code wins: Win32 5 (ERROR_ACCESS_DENIED, Controlled folder access) is blocked",
                   writeblocked::kindOf (root.getChildFile ("x.wav"), { 5, true }, {}) == Kind::blocked);
            check ("A no code kept, the folder can't be reached: missing", writeblocked::kindOf (unreachableTake, {}, "could not create") == Kind::missing);
            check ("A no code kept, a writable folder and an unknown reason: other (the short message stays)",
                   writeblocked::kindOf (root.getChildFile ("x.wav"), {}, "the plugin crashed") == Kind::other);
            check ("A a writable folder and SafeWrite's \"disk is full\": diskFull",
                   writeblocked::kindOf (root.getChildFile ("x.wav"), {}, "the disk is full") == Kind::diskFull);
 #if JUCE_LINUX
            const auto locked = root.getChildFile ("locked");
            locked.createDirectory();
            locked.setReadOnly (true, false);
            const auto probe = writeblock::probeFolder (locked.getFullPathName().toStdString());
            if (probe.kind == Kind::none)
                log << "note: a read-only folder stays writable here (root): the folder probe's refusal is not checked\n";
            else
                check ("A a read-only folder, no code kept: the probe says blocked", writeblocked::kindOf (locked.getChildFile ("Take_1.wav"), {}, {}) == Kind::blocked,
                       juce::String (probe.error.code));
            locked.setReadOnly (false, false);
 #endif
        }

        // ---- B. the dialog: words and buttons on this platform, "Choose another folder", the extra off
        {
            writeblock::explain = true;
            int another = 0;
            const auto target = root.getChildFile ("Audio").getChildFile ("Recorded").getChildFile ("Track 1_Take1.wav");
            const auto shownDialog = writeblocked::explain (writeblocked::What::recording, target, Kind::blocked, [&another] { ++another; });
            settle (40);
            auto* d = dynamic_cast<ui::dialog::Dialog*> (writeblocked::openDialogForCheck());
            check ("B a refused take opens the dialog", shownDialog && d != nullptr && d->isCurrentlyModal());
            if (d != nullptr)
            {
                const auto texts = d->dialogButtonTexts();
                const juce::StringArray expected = windows ? juce::StringArray { "Open Windows Security", "Choose another folder", "Close" }
                                                           : juce::StringArray { "Choose another folder", "Close" };
                check ("B its buttons", texts == expected, texts.joinIntoString (" | "));
                const auto text = d->sentenceText().getText();
                check ("B it names the folder", text.contains (target.getParentDirectory().getFullPathName()));
                if (windows)
                    check ("B on Windows it says Windows blocked the folder and names Controlled folder access",
                           text.contains ("Windows blocked") && text.contains ("Controlled folder access"), text);
                else
                    check ("B elsewhere a plain permission message", text.contains ("no permission"), text);
                check ("B its title", d->getName() == "The recording could not be written" || d->getTitle() == "The recording could not be written", d->getName());
                shoot (d, "dialog-recording-blocked");
                if (auto* b = dynamic_cast<juce::Button*> (findId (*d, "writeBlocked.another")))
                    b->triggerClick();
                settle (80);
                check ("B \"Choose another folder\" closes it and runs the choice after it is gone",
                       another == 1 && writeblocked::openDialogForCheck() == nullptr, juce::String (another));
            }
            closeModals();
            // the other kinds' words (and shots), a save and an export
            for (const auto& [kind, name] : { std::pair { Kind::diskFull, "diskfull" }, std::pair { Kind::missing, "missing" }, std::pair { Kind::readOnly, "readonly" },
                                              std::pair { Kind::inUse, "inuse" } })
            {
                const auto ok = writeblocked::explain (writeblocked::What::project, root.getChildFile ("Song.lynx"), kind, [] {});
                settle (20);
                auto* k = dynamic_cast<ui::dialog::Dialog*> (writeblocked::openDialogForCheck());
                check (juce::String ("B a save that failed, ") + name + ": the dialog, without Windows Security",
                       ok && k != nullptr && ! k->dialogButtonTexts().contains ("Open Windows Security") && k->sentenceText().getText().isNotEmpty());
                shoot (k, juce::String ("dialog-save-") + name);
                closeModals();
            }
            check ("B no words for an unknown failure: the short message stays", ! writeblocked::explain (writeblocked::What::exportFile, target, Kind::other, {}));
            writeblock::explain = false;
            check ("B the extra off: the short message stays", ! writeblocked::explain (writeblocked::What::recording, target, Kind::blocked, {}));
            writeblock::explain = true;
            closeModals();
        }

        struct Ui
        {
            AudioEngine engine { false };
            std::unique_ptr<MainComponent> main;
        };
        const auto makeUi = [&] (Ui& u) {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            u.engine.setSong (Song::makeDefault());
            u.main = std::make_unique<MainComponent> (u.engine, false);
            u.main->setSize (1600, 900);
            closeModals();
        };
        const auto edit = [] (Ui& u) { u.engine.editSong ([] (Song& s) { s.bpm = s.bpm == 130.0 ? 131.0 : 130.0; }); };

        // ---- C. the main window: the engine's notice of a refused take, a save that could not be written
        {
            Ui u;
            makeUi (u);
            AudioEngine::RecordingNotice notice;
            notice.issue = AudioEngine::InputIssue::failed;
            notice.file = unreachableTake;
            notice.detail = "could not create " + unreachableTake.getFullPathName();
            notice.osError = windows ? writeblock::OsError { 5, true } : writeblock::OsError { EACCES, false };
            const auto ok = u.main->explainRecordingFailureForCheck (notice);
            settle (30);
            auto* d = dynamic_cast<ui::dialog::Dialog*> (writeblocked::openDialogForCheck());
            check ("C a take the system refused: the recording's dialog, not \"Audio input needed\"", ok && d != nullptr && d->isCurrentlyModal());
            closeModals();
            auto driver = notice;
            driver.file = juce::File(); // (the driver refused: no file)
            check ("C the driver's failure keeps its own message", ! u.main->explainRecordingFailureForCheck (driver));
            writeblock::explain = false;
            check ("C the extra off: the take's failure keeps \"Audio input needed\"", ! u.main->explainRecordingFailureForCheck (notice));
            writeblock::explain = true;
            closeModals();
            u.main->setRecordingFolderOverrideForCheck (root);
            check ("C the folder picked takes the recordings for the session", u.main->recordingFolderForCheck() == root);
            u.main->setRecordingFolderOverrideForCheck ({});

            // a save into a folder that can't be made: the save's dialog; the project stays modified; "Choose another
            // folder" opens Save as
            edit (u);
            const auto unreachableSong = notAFolder.getChildFile ("Song").getChildFile ("Song.lynx");
            u.main->saveForCheck (true, unreachableSong);
            settle (60);
            u.main->finishPendingSave();
            settle (60);
            auto* s = dynamic_cast<ui::dialog::Dialog*> (writeblocked::openDialogForCheck());
            check ("C a save the system refused: the save's dialog", s != nullptr && s->isCurrentlyModal(), s != nullptr ? s->getName() : juce::String ("none"));
            check ("C the project is still modified (not on disk)", u.engine.isModified());
            shoot (s, "main-save-dialog");
            u.main->setSaveChoiceForCheck ({}); // (from here the user's own Save as: LYNX's Save as window, or the file dialog)
            if (s != nullptr)
                if (auto* b = dynamic_cast<juce::Button*> (findId (*s, "writeBlocked.another")))
                    b->triggerClick();
            const auto saveAs = settleUntil (3000, [] {
                return findToolWindow ("save-project") != nullptr || dynamic_cast<juce::FileChooserDialogBox*> (juce::Component::getCurrentlyModalComponent()) != nullptr;
            });
            check ("C \"Choose another folder\" opens Save as", saveAs && writeblocked::openDialogForCheck() == nullptr);
            closeToolWindow ("save-project");
            closeModals();
            // before (the extra off): the short box this replaces, for the pair shot
            writeblock::explain = false;
            u.main->saveForCheck (true, unreachableSong);
            settle (60);
            u.main->finishPendingSave();
            settle (60);
            auto* box = juce::Component::getCurrentlyModalComponent();
            check ("C the extra off: the short \"Could not save\" box as before", box != nullptr && writeblocked::openDialogForCheck() == nullptr);
            shoot (box, "main-save-before");
            writeblock::explain = true;
            closeModals();
        }

        // ---- D. #506: Discard after File › Open, File › New and a close
        {
            const auto lynxFile = root.getChildFile ("Picked.lynx");
            {
                juce::String error;
                auto song = Song::makeDefault();
                song.bpm = 97.0;
                ProjectFile::save (song, lynxFile, error);
            }
            const auto midFile = root.getChildFile ("NotFromLynx.mid");
            {
                juce::MidiMessageSequence track;
                track.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0.0);
                track.addEvent (juce::MidiMessage::noteOff (1, 60), 480.0);
                juce::MidiFile midi;
                midi.setTicksPerQuarterNote (480);
                midi.addTrack (track);
                juce::FileOutputStream out (midFile);
                midi.writeTo (out);
            }
            Ui u;
            makeUi (u);
            // (one file by its identity: GitHub's Windows runners give the temporary folder as C:\Users\RUNNER~1\..., the system
            // dialog gives the file back by its long name)
            const auto isPicked = [&lynxFile] (const juce::File& f) {
                return f == lynxFile || (f.existsAsFile() && f.getFileIdentifier() != 0 && f.getFileIdentifier() == lynxFile.getFileIdentifier());
            };
            // (what the open left: the file, whether it is still modified, its tempo, what is open above it)
            const auto pickedState = [&lynxFile, &isPicked] (Ui& ui, bool typed, bool openedFile) {
                auto* modal = juce::Component::getCurrentlyModalComponent();
                return juce::String ("picked ") + (typed ? "yes" : "no") + ", opened " + (openedFile ? "yes" : "no")
                     + ", file " + (isPicked (ui.main->getCurrentProjectFile()) ? juce::String ("Picked.lynx") : ui.main->getCurrentProjectFile().getFullPathName() + " (asked " + lynxFile.getFullPathName() + ")")
                     + ", modified " + (ui.engine.isModified() ? "yes" : "no") + ", bpm " + juce::String (ui.engine.getSong().bpm)
                     + ", loading " + (projectLoadRunning() ? "yes" : "no")
                     + ", modal " + (modal != nullptr ? modal->getName() + " " + juce::String (typeid (*modal).name()) : juce::String ("none"));
            };
            // a top-level window, as the report's: the Open dialog has to come in front of it
            u.main->addToDesktop (juce::ComponentPeer::windowHasTitleBar | juce::ComponentPeer::windowAppearsOnTaskbar);
            u.main->setTopLeftPosition (60, 60);
            u.main->setVisible (true);
            u.main->toFront (true);
            settle (200);
            // a project not from LYNX
            u.main->openFileRequest (midFile);
            const auto imported = settleUntil (8000, [&] { return u.main->getCurrentProjectFile() == juce::File() && ! u.engine.getSong().patterns.empty()
                                                                   && juce::Component::getCurrentlyModalComponent() == nullptr && ! projectLoadRunning(); });
            log << "note: the .mid " << (imported ? "opened" : "did not open in 8 s (the default song is edited instead)") << "\n";
            closeModals();

            // File › Open: Discard
            edit (u);
            check ("D the project is modified", u.engine.isModified());
            u.main->toFront (true);
            settle (60);
            u.main->chooseFileToOpenForCheck();
            settle (60);
            auto* q = u.main->discardQuestionForCheck();
            check ("D File > Open asks first", q != nullptr && q->isCurrentlyModal());
            const auto foreground = platform::ownProcessIsForeground();
            const auto before = platform::foreignDialogCount();
            if (q != nullptr)
                q->exitModalState (2); // Discard
 #if JUCE_WINDOWS
            const auto opened = settleUntil (15000, [&] { return platform::foreignDialogCount() > before; });
            check ("D Discard opens the system's Open dialog", opened, juce::String (platform::foreignDialogCount() - before) + " dialog(s)");
            if (opened)
            {
                settle (500);
                const auto above = platform::foreignDialogAbove (u.main->getPeer() != nullptr ? u.main->getPeer()->getNativeHandle() : nullptr);
                if (foreground)
                    check ("D the Open dialog is in front of the main window", above == 1, juce::String (above));
                else
                    log << "note: another program was in front (the runner's): the dialog's place " << above << " is not checked\n";
                const auto typed = platform::typeIntoForeignFileDialog (lynxFile.getFullPathName().toWideCharPointer());
                const auto openedFile = typed && settleUntil (20000, [&] { return isPicked (u.main->getCurrentProjectFile()) && ! projectLoadRunning(); });
                settle (300);
                check ("D the file picked in it opens, the changes discarded", openedFile && ! u.engine.isModified() && u.engine.getSong().bpm == 97.0,
                       pickedState (u, typed, openedFile));
            }
            settleUntil (5000, [&] { return platform::foreignDialogCount() <= before; });
 #else
            juce::ignoreUnused (foreground, before);
            const auto chooser = settleUntil (5000, [] { return dynamic_cast<juce::FileChooserDialogBox*> (juce::Component::getCurrentlyModalComponent()) != nullptr; });
            check ("D Discard opens the Open dialog, the foremost window", chooser);
            if (auto* box = dynamic_cast<juce::FileChooserDialogBox*> (juce::Component::getCurrentlyModalComponent()))
            {
                check ("D the Open dialog is in front", box->isShowing() && u.main->discardQuestionForCheck() == nullptr);
                // the file picked in JUCE's dialog (its name typed, its Open button), as on Windows in the system's
                std::function<juce::Component*(juce::Component&, const std::function<bool(juce::Component&)>&)> findIn =
                    [&findIn] (juce::Component& c, const std::function<bool(juce::Component&)>& is) -> juce::Component* {
                    if (is (c))
                        return &c;
                    for (auto* child : c.getChildren())
                        if (auto* f = findIn (*child, is))
                            return f;
                    return nullptr;
                };
                auto* browser = dynamic_cast<juce::FileBrowserComponent*> (findIn (*box, [] (juce::Component& c) { return dynamic_cast<juce::FileBrowserComponent*> (&c) != nullptr; }));
                bool typed = false;
                if (browser != nullptr)
                {
                    browser->setRoot (lynxFile.getParentDirectory());
                    browser->setFileName (lynxFile.getFileName());
                    settle (200);
                    const auto verb = browser->getActionVerb();
                    if (auto* ok = dynamic_cast<juce::Button*> (findIn (*box, [&verb] (juce::Component& c) {
                            auto* b = dynamic_cast<juce::Button*> (&c);
                            return b != nullptr && b->getButtonText() == verb; })))
                    {
                        ok->triggerClick();
                        typed = true;
                    }
                }
                const auto openedFile = typed && settleUntil (20000, [&] { return isPicked (u.main->getCurrentProjectFile()) && ! projectLoadRunning(); });
                settle (300);
                check ("D the file picked in it opens, the changes discarded", openedFile && ! u.engine.isModified() && u.engine.getSong().bpm == 97.0,
                       pickedState (u, typed, openedFile));
            }
            closeModals();
 #endif
            // File › New: Discard gives the new project
            edit (u);
            u.main->newProjectForCheck();
            settle (60);
            q = u.main->discardQuestionForCheck();
            check ("D File > New asks first", q != nullptr && q->isCurrentlyModal());
            if (q != nullptr)
                q->exitModalState (2);
            // (Discard goes on: FL's File › New makes the new project at once, or LYNX's New project window opens when it is on)
            const auto fresh = settleUntil (8000, [&] {
                return u.main->discardQuestionForCheck() == nullptr
                    && ((! u.engine.isModified() && u.main->getCurrentProjectFile() == juce::File()) || findToolWindow ("new-project") != nullptr);
            });
            check ("D File > New, Discard: a new project (or the New project window), nothing asked again", fresh,
                   juce::String ("modified ") + (u.engine.isModified() ? "yes" : "no") + (findToolWindow ("new-project") != nullptr ? ", window" : ""));
            closeToolWindow ("new-project");
            closeModals();
            // a close (the window's X / Alt+F4 / quit go through confirmDiscard): Discard runs what follows
            edit (u);
            auto closed = std::make_shared<bool> (false);
            u.main->confirmDiscard ([closed] { *closed = true; });
            settle (60);
            q = u.main->discardQuestionForCheck();
            check ("D a close asks first", q != nullptr && q->isCurrentlyModal());
            if (q != nullptr)
                q->exitModalState (2);
            check ("D a close, Discard: it goes on", settleUntil (5000, [closed] { return *closed; }));
            closeModals();
            u.main->removeFromDesktop();
        }

        // ---- E. #472's rest: FPC's envelope editor (the ▾ Options menu, the point selection and its keys, a group drag,
        //      Type in value..., the level scroller)
        {
            AudioEngine engine (false);
            engine.editSongStructural ([] (Song& s) {
                ChannelDef c;
                c.name = "FPC";
                c.instrument = InstrumentKind::fpc;
                setFpcKit (c, fpc::emptyKit(), {});
                s.channels = { c };
            });
            engine.dispatchPendingMessages();
            const auto volumeEnv = [&engine] {
                const auto k = fpc::read (engine.getSong().channels[0].pluginState);
                return k && ! k->pads.empty() && ! k->pads[0].envelopes.empty() ? k->pads[0].envelopes[0] : fpcenv::defaultEnvelope (0);
            };
            const auto undo = [&] {
                engine.undo();
                engine.dispatchPendingMessages();
                settle (30);
            };
            auto editor = makeChannelSettingsPanel (engine, 0);
            settle (40);
            auto* graph = findId (*editor, "fpc.env.graph");
            auto* levels = findId (*editor, "fpc.env.levels");
            auto* menu = findId (*editor, "fpc.env.menu");
            check ("E the envelope's ▾ button and its level scroller", graph != nullptr && levels != nullptr && menu != nullptr);
            if (graph != nullptr && levels != nullptr && menu != nullptr)
            {
                check ("E the level scroller sits right of the graph, as tall", levels->getX() >= graph->getRight() && levels->getHeight() == graph->getHeight()
                                                                                   && menu->getY() > graph->getBottom(),
                       levels->getBounds().toString() + " / " + graph->getBounds().toString());
                const auto runOption = [menu] (const juce::String& text) {
                    const juce::var args[] { text };
                    return menu->getProperties()["lynxOptionsMenu"].getNativeFunction() (juce::var::NativeFunctionArgs ({}, args, 1)).toString();
                };
                const auto entries = menu->getProperties()["lynxOptionsMenu"].getNativeFunction() (juce::var::NativeFunctionArgs ({}, nullptr, 0)).toString();
                const auto presetsOff = entries.contains ("|" + tr ("Presets") + " (off)|"); // (greyed without an FL install)
                const juce::StringArray expected {
                    "#" + tr ("State"), tr ("Presets") + (presetsOff ? " (off)" : ""), tr ("Open state file..."), tr ("Save state file..."),
                    tr ("Copy state"), tr ("Paste state") + " (off)",
                    "#" + tr ("Points selection"), tr ("Select all"), tr ("Deselect all"), tr ("Invert"), tr ("Cut") + " (off)", tr ("Copy") + " (off)",
                    tr ("Paste (insert)") + " (off)", tr ("Paste (replace)") + " (off)", tr ("Duplicate") + " (off)", tr ("Delete") + " (off)",
                    "#" + tr ("Tools"), tr ("Make all loop"), tr ("Insert point at locator") + " (off)", tr ("Flip vertically"), tr ("Scale levels..."), tr ("Normalize levels"),
                    tr ("Decimate points..."), tr ("Filter..."), tr ("Smooth up..."), tr ("Smooth up abrupt changes"), tr ("Turn all points smooth"),
                    tr ("Create sequence..."), tr ("Analyze audio file..."), "#" + tr ("Options"), tr ("Focus on click"),
                    "#" + tr ("View"), tr ("Background gradient"), tr ("Invert grid")
                };
                check ("E the ▾ menu: FL's FPC entries (capture 191s), nothing selected, nothing copied",
                       entries == expected.joinIntoString ("|"), entries);
                if (shotPrefix.isNotEmpty())
                    saveMenus (juce::StringArray { "FPC envelope: Options" }, std::vector<juce::PopupMenu> { fpcEnvelopeMenuForSnapshot (*editor) },
                               shotPrefix + "-fpc-envelope-menu.png");

                // (where EnvGraph draws a point: FL's zoom, 3.75 px margins)
                const auto unit = 57.0f * 1.25f, margin = 3.0f * 1.25f;
                const auto h = (float) graph->getHeight();
                const auto at = [&] (double t, double level) {
                    return juce::Point<float> (margin + (float) t * unit, h - margin - (float) level * (h - 2.0f * margin)).roundToInt();
                };
                const auto middle = juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier);
                const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                const auto click = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                    graph->mouseDown (Xm190Kit::event (*graph, p, mods));
                    graph->mouseUp (Xm190Kit::event (*graph, p, {}));
                };
                const auto p1 = at (0.75, 1.0), p2 = at (2.25, 0.5);
                const auto start = volumeEnv();
                check ("E FL's volume envelope to begin with (4 points)", start.points.size() == 4, juce::String ((int) start.points.size()));

                // a middle click toggles a point's selection; Del deletes the selected points (one undo step)
                click (p1, middle);
                click (p2, middle);
                check ("E Delete deletes the two points a middle click selected", runOption (tr ("Delete")) == "ran" && volumeEnv().points.size() == 2,
                       juce::String ((int) volumeEnv().points.size()));
                undo();
                check ("E undo puts them back", volumeEnv() == start);
                const auto selectTwo = [&] { // (points 1 and 2, nothing else)
                    runOption (tr ("Deselect all"));
                    click (p1, middle);
                    click (p2, middle);
                };
                // Duplicate puts a copy after the last one
                selectTwo();
                runOption (tr ("Duplicate"));
                check ("E Duplicate copies the selection", volumeEnv().points.size() == 6, juce::String ((int) volumeEnv().points.size()));
                undo();
                selectTwo();
                const auto entriesNow = menu->getProperties()["lynxOptionsMenu"].getNativeFunction() (juce::var::NativeFunctionArgs ({}, nullptr, 0)).toString();
                check ("E with points selected Cut / Copy / Duplicate / Delete are on", entriesNow.contains ("|" + tr ("Cut") + "|") && entriesNow.contains ("|" + tr ("Delete") + "|"));

                // a left drag on a selected point moves the whole selection (both levels down by the same)
                {
                    const auto to = p1 + juce::Point<int> (0, 24);
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto now = juce::Time::getCurrentTime();
                    graph->mouseDown (Xm190Kit::event (*graph, p1, left));
                    graph->mouseDrag (juce::MouseEvent (source, to.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, graph, graph, now, p1.toFloat(), now, 1, true));
                    graph->mouseUp (Xm190Kit::event (*graph, to, {}));
                    const auto e = volumeEnv();
                    const auto d1 = start.points[1].value - e.points[1].value, d2 = start.points[2].value - e.points[2].value;
                    check ("E dragging a selected point moves the selection", e.points.size() == 4 && d1 > 0.05 && std::abs (d1 - d2) < 1.0e-6
                                                                                  && e.points[3].value == start.points[3].value,
                           juce::String (d1, 4) + " / " + juce::String (d2, 4));
                    undo();
                    check ("E the drag is one undo step", volumeEnv() == start);
                }

                // Select all, then Tools › Flip vertically
                runOption (tr ("Select all"));
                const auto flipped = runOption (tr ("Flip vertically"));
                check ("E Tools › Flip vertically turns the levels upside down", flipped == "ran" && volumeEnv().points.size() == 4
                                                                                     && std::abs (volumeEnv().points[1].value - (1.0 - start.points[1].value)) < 1.0e-9,
                       flipped);
                undo();
                // Copy, Deselect all
                runOption (tr ("Copy"));
                runOption (tr ("Deselect all"));
                const auto noneSelected = menu->getProperties()["lynxOptionsMenu"].getNativeFunction() (juce::var::NativeFunctionArgs ({}, nullptr, 0)).toString();
                check ("E Copy keeps the points (Paste (insert) on), Deselect all deselects (Delete off)",
                       noneSelected.contains ("|" + tr ("Paste (insert)") + "|") && noneSelected.contains ("|" + tr ("Delete") + " (off)"), noneSelected);

                // Type in value... on point 2 (not selected: only it)
                if (graph->getProperties()["lynxTypeIn"].isMethod())
                {
                    const juce::var args[] { 2 };
                    graph->getProperties()["lynxTypeIn"].getNativeFunction() (juce::var::NativeFunctionArgs ({}, args, 1));
                    settle (40);
                    auto* box = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
                    check ("E Type in value... asks for the point's percent", box != nullptr && box->getComponentID() == "fpc.env.typeIn"
                                                                                  && box->getTextEditorContents ("value") == "50.0",
                           box != nullptr ? box->getTextEditorContents ("value") : juce::String ("no box"));
                    if (box != nullptr)
                    {
                        shoot (box, "fpc-type-in");
                        if (auto* text = box->getTextEditor ("value"))
                            text->setText ("25");
                        box->exitModalState (1);
                        settle (40);
                    }
                    const auto e = volumeEnv();
                    check ("E the typed 25 % is the point's level (the others stay)", std::abs (e.points[2].value - 0.25) < 1.0e-6 && e.points[1].value == start.points[1].value,
                           juce::String (e.points[2].value, 4));
                    undo();
                }
                else
                    check ("E Type in value... is there", false);

                // the level scroller: its top end dragged down shows fewer levels (the graph draws them larger)
                {
                    const auto before = graph->createComponentSnapshot (graph->getLocalBounds());
                    const auto from = juce::Point<int> (levels->getWidth() / 2, levels->getWidth() + 1);
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto now = juce::Time::getCurrentTime();
                    levels->mouseDown (Xm190Kit::event (*levels, from, left));
                    levels->mouseDrag (juce::MouseEvent (source, (from + juce::Point<int> (0, levels->getHeight() / 3)).toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                         levels, levels, now, from.toFloat(), now, 1, true));
                    levels->mouseUp (Xm190Kit::event (*levels, from, {}));
                    const auto after = graph->createComponentSnapshot (graph->getLocalBounds());
                    auto differ = 0;
                    for (int y = 0; y < before.getHeight(); y += 2)
                        for (int x = 0; x < before.getWidth(); x += 2)
                            differ += before.getPixelAt (x, y) != after.getPixelAt (x, y) ? 1 : 0;
                    check ("E the level scroller zooms the levels", differ > 50, juce::String (differ));
                    click (p2, middle); // (a selected point in the shot)
                    shoot (editor.get(), "fpc-envelope-zoomed");
                    levels->mouseDoubleClick (Xm190Kit::event (*levels, from, left, 2));
                    const auto back = graph->createComponentSnapshot (graph->getLocalBounds());
                    auto differBack = 0;
                    for (int y = 0; y < before.getHeight(); y += 2)
                        for (int x = 0; x < before.getWidth(); x += 2)
                            differBack += before.getPixelAt (x, y) != back.getPixelAt (x, y) ? 1 : 0;
                    check ("E a double click shows every level again", differBack < differ, juce::String (differBack));
                }
                // Tools › Make all loop: FL's loop over the whole envelope (a point back at the start level, L at 0, S on it)
                runOption (tr ("Make all loop"));
                {
                    const auto e = volumeEnv();
                    check ("E Make all loop", e.points.size() == 5 && e.points[4].time == 0.0 && e.points[4].value == start.points[0].value
                                                  && fpcenv::marker (e, fpcenv::loopStart) == 0 && fpcenv::marker (e, fpcenv::sustainPoint) == 4);
                    // State › Save state file... writes FL's stream; Open state file... reads it back
                    const auto fnv = root.getChildFile ("looped.fnv");
                    const juce::var saveArgs[] { fnv.getFullPathName() };
                    const auto saved = menu->getProperties()["lynxSaveState"].getNativeFunction() (juce::var::NativeFunctionArgs ({}, saveArgs, 1));
                    juce::MemoryBlock data;
                    fnv.loadFileAsData (data);
                    const auto expectedBytes = fpcenv::writeStateFile (e);
                    check ("E Save state file... writes FL's envelope state stream", (bool) saved && data.getSize() == expectedBytes.size()
                                                                                         && std::memcmp (data.getData(), expectedBytes.data(), expectedBytes.size()) == 0,
                           juce::String ((int) data.getSize()));
                    shoot (editor.get(), "fpc-envelope-loop");
                    undo();
                    const auto opened = menu->getProperties()["lynxOpenState"].getNativeFunction() (juce::var::NativeFunctionArgs ({}, saveArgs, 1));
                    check ("E Open state file... reads it back (one undo step)", (bool) opened && volumeEnv().points == e.points);
                    undo();
                }
                runOption (tr ("Select all"));
                shoot (editor.get(), "fpc-envelope-selected");
                check ("E the kit is what it was after the undos", volumeEnv() == start);
            }
            editor = nullptr;
            closeModals();
        }

        writeblock::explain = extraWas;
        if (! windows)
            setEnv ("LYNX_FILE_DIALOG", oldDialog);
        closeModals();
        root.deleteRecursively();
        return result;
#endif
    }
