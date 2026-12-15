    // Round 190sq: yannik's issues #346 (a desktop entry's "%F" opened as a file at start), #251 follow-up ("Always collect
    // and save" makes a project folder on the first save; later samples are copied too) and #347 (the Playlist's drop
    // outline follows an external file drag from Nautilus through XWayland). Included in the app class of Main.cpp;
    // --yannik190sqtest <report> and --selftest "yannik190sq".
    juce::String yannik190sqCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if JUCE_MAC
        // (rollup 0.1.33 step 6: as 190sk's checks; the selftest has no message pump on macOS, and
        // juce::detail::dispatchNextMessageOnSystemQueue exists only in JUCE's Linux and Windows message loops)
        log << "skipped on macOS (the selftest has no message pump there)\n";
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
        // a short real WAV (the Playlist reads its length for the drop outline; Collect copies it)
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
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-yannik190sq-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        root.deleteRecursively();
        root.createDirectory();
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);

        // ---- #346: the field codes a launcher left in the command are no files; "Could not open" names the path
        {
            using safety::isFileArgument;
            check ("346 %F %f %U %u %i %c %k are no file arguments",
                   ! isFileArgument ("%F") && ! isFileArgument ("%f") && ! isFileArgument ("%U") && ! isFileArgument ("%u") && ! isFileArgument ("%i")
                       && ! isFileArgument ("%c") && ! isFileArgument ("%k") && isFileArgument ("%F.lynx") && isFileArgument ("100%.lynx"));
            check ("346 Gear Lever's \"<AppImage> %F\": nothing to open; \"%U beat.lynx\" opens beat.lynx",
                   safety::startupFileArgument ({ "%F" }) == -1 && safety::startupFileArgument ({ "%U", "beat.lynx" }) == 1
                       && safety::startupFileArgument ({ "beat.lynx" }) == 0 && safety::startupFileArgument ({ "--lang", "de" }) == -1);
            check ("346 the command line handed to a running LYNX drops them too",
                   safety::filesInCommandLine ("%F") .empty() && safety::filesInCommandLine ("%u /x/a.lynx") == std::vector<std::string> { "/x/a.lynx" });
            const auto percent = root.getChildFile ("100% beat.lynx");
            percent.replaceWithText ("{}");
            const auto exists = [] (const std::string& p) { return juce::File (lynx::utf8text::toJuce (p)).exists(); };
            check ("346 an escaped %% names the file with one %",
                   safety::fileArgumentPath (root.getChildFile ("100%% beat.lynx").getFullPathName().toStdString(), exists) == percent.getFullPathName().toStdString());

            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent mainUi (offline, false);
            mainUi.setSize (1600, 900);
            closeModals();
            for (const auto& name : { juce::String ("%F"), juce::String ("gone.lynx"), juce::String ("gone.mid"), juce::String ("gone.flp") })
            {
                const auto missing = root.getChildFile (name);
                ui::lastCouldNotOpenText().clear();
                mainUi.openFile (missing);
                settle (300);
                const auto text = ui::lastCouldNotOpenText();
                auto* box = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
                check ("346 \"Could not open\" names the path it tried: " + name, text.contains (missing.getFullPathName()) && box != nullptr,
                       text.replace ("\n", " | "));
                closeModals();
            }
            {
                const auto codeFile = root.getChildFile ("%F"), zip = root.getChildFile ("a.zip");
                check ("346 the text: the path, then the reason",
                       ui::couldNotOpenText (codeFile, "file not found") == codeFile.getFullPathName() + "\n\nfile not found"
                           && ui::couldNotOpenText (zip, "bad " + zip.getFullPathName()) == "bad " + zip.getFullPathName());
            }
        }

        // ---- #251 follow-up: "Always collect and save" on, the first save of a new project makes <dir>/<name>/<name>.lynx
        //      with Samples/Imported inside; a sample added after it is copied on the next save; off, nothing changes
        {
            const auto collectBefore = saveextras::alwaysCollect();
            const auto desktop = root.getChildFile ("Desktop");
            const auto outside = root.getChildFile ("Music");
            desktop.createDirectory();
            const auto kick = outside.getChildFile ("kick.wav"), snare = outside.getChildFile ("snare.wav"), onDesktop = desktop.getChildFile ("hat.wav");
            check ("251 test samples written", writeWav (kick, 0.3) && writeWav (snare, 0.3) && writeWav (onDesktop, 0.2));
            const auto referenced = [] (const Song& s) {
                juce::StringArray paths;
                for (const auto& p : safety::referencedSamples (s))
                    paths.add (lynx::utf8text::toJuce (p));
                return paths;
            };
            const auto allInside = [] (const juce::StringArray& paths, const juce::File& folder) {
                return ! paths.isEmpty() && std::all_of (paths.begin(), paths.end(), [&] (const juce::String& p) { return juce::File (p).isAChildOf (folder); });
            };

            saveextras::setAlwaysCollect (true);
            {
                AudioEngine offline (false);
                offline.setSong (Song::makeDefault());
                MainComponent mainUi (offline, false);
                mainUi.setSize (1600, 900);
                closeModals();
                auto& playlist = mainUi.getPlaylistForSnapshot();
                playlist.setBounds (0, 0, 1400, 600);
                const auto dropAt = [&] (const juce::File& f, int track) {
                    playlist.filesDropped ({ f.getFullPathName() }, playlist.headerWidthForSnapshot() + 200, playlist.trackRowForSnapshot (track).getCentreY());
                    settle (50);
                };
                dropAt (kick, 0);
                mainUi.saveForCheck (false, desktop.getChildFile ("test"));
                mainUi.finishPendingSave(); // (the file is written on a worker since round 190sp: wait for it, not a fixed 100 ms)
                settle (100);
                closeModals();
                const auto folder = desktop.getChildFile ("test");
                const auto project = folder.getChildFile ("test.lynx");
                check ("251 ON: the dialog's title says a folder is made", mainUi.saveDialogTitle() == tr ("Save project (a folder named after it is created)"),
                       mainUi.saveDialogTitle());
                check ("251 ON: the first save writes <dir>/test/test.lynx (Live's project folder)", project.existsAsFile() && mainUi.currentFileForCheck() == project
                                                                                                           && ! desktop.getChildFile ("test.lynx").exists(),
                       mainUi.currentFileForCheck().getFullPathName());
                check ("251 ON: the sample is in test/Samples/Imported", folder.getChildFile ("Samples/Imported/kick.wav").existsAsFile());
                // a sample added after the first save, from outside and from the folder the project folder is in (yannik's
                // Desktop): copied on the next save
                dropAt (snare, 1);
                dropAt (onDesktop, 2);
                mainUi.saveForCheck (false);
                mainUi.finishPendingSave(); // (the file is written on a worker since round 190sp: wait for it, not a fixed 100 ms)
                settle (100);
                closeModals();
                check ("251 ON: samples added after the first save are copied on the next save",
                       folder.getChildFile ("Samples/Imported/snare.wav").existsAsFile() && folder.getChildFile ("Samples/Imported/hat.wav").existsAsFile());
                juce::String error;
                const auto saved = ProjectFile::load (project, error);
                check ("251 ON: the saved project uses only the copies inside its folder", saved && allInside (referenced (*saved), folder),
                       saved ? referenced (*saved).joinIntoString (" ; ") : error);
                check ("251 ON: the originals stay where they were", kick.existsAsFile() && snare.existsAsFile() && onDesktop.existsAsFile());
                // Save as of a saved project: where the dialog says (a project folder only for a new project)
                mainUi.saveForCheck (true, desktop.getChildFile ("copy"));
                mainUi.finishPendingSave(); // (the file is written on a worker since round 190sp: wait for it, not a fixed 100 ms)
                settle (100);
                closeModals();
                check ("251 ON: Save as of a saved project writes where the dialog says", desktop.getChildFile ("copy.lynx").existsAsFile()
                                                                                         && ! desktop.getChildFile ("copy").isDirectory()
                                                                                         && mainUi.saveDialogTitle() == tr ("Save project"));
            }
            // the folder is there already: an empty one is used; with the project in it, nothing is written over
            {
                const auto newProjectSavedAs = [&] (const juce::File& answer) {
                    AudioEngine offline (false);
                    offline.setSong (Song::makeDefault());
                    MainComponent mainUi (offline, false);
                    mainUi.setSize (1600, 900);
                    closeModals();
                    mainUi.saveForCheck (false, answer);
                    mainUi.finishPendingSave(); // (the file is written on a worker since round 190sp: wait for it, not a fixed 100 ms)
                    settle (100);
                    const auto refused = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent()) != nullptr;
                    closeModals();
                    return std::make_pair (mainUi.currentFileForCheck(), refused);
                };
                desktop.getChildFile ("empty").createDirectory();
                const auto [inEmpty, r1] = newProjectSavedAs (desktop.getChildFile ("empty"));
                check ("251 ON: an empty folder of that name is used", inEmpty == desktop.getChildFile ("empty/empty.lynx") && inEmpty.existsAsFile() && ! r1,
                       inEmpty.getFullPathName());
                const auto before = desktop.getChildFile ("test/test.lynx").loadFileAsString();
                const auto [taken, r2] = newProjectSavedAs (desktop.getChildFile ("test"));
                check ("251 ON: a project of that name in its folder is never written over (the box says so)",
                       taken == juce::File() && r2 && desktop.getChildFile ("test/test.lynx").loadFileAsString() == before);
                desktop.getChildFile ("plain").replaceWithText ("a file, not a folder");
                const auto [onFile, r3] = newProjectSavedAs (desktop.getChildFile ("plain"));
                check ("251 ON: a file where the folder would go is refused", onFile == juce::File() && r3);
                const auto [cleaned, r4] = newProjectSavedAs (desktop.getChildFile ("my:song?. "));
                check ("251 ON: the name is made legal for the folder and the file", cleaned == desktop.getChildFile ("my_song_/my_song_.lynx") && cleaned.existsAsFile(),
                       cleaned.getFullPathName());
                desktop.getChildFile ("inside").createDirectory();
                const auto [inside, r5] = newProjectSavedAs (desktop.getChildFile ("inside/inside.lynx"));
                check ("251 ON: chosen inside the folder of that name: no folder in the folder", inside == desktop.getChildFile ("inside/inside.lynx")
                                                                                                    && ! desktop.getChildFile ("inside/inside").exists(),
                       inside.getFullPathName());
            }
            // off: FL's save, where the dialog says, nothing copied
            saveextras::setAlwaysCollect (false);
            {
                AudioEngine offline (false);
                offline.setSong (Song::makeDefault());
                MainComponent mainUi (offline, false);
                mainUi.setSize (1600, 900);
                closeModals();
                auto& playlist = mainUi.getPlaylistForSnapshot();
                playlist.setBounds (0, 0, 1400, 600);
                playlist.filesDropped ({ kick.getFullPathName() }, playlist.headerWidthForSnapshot() + 200, playlist.trackRowForSnapshot (0).getCentreY());
                settle (50);
                mainUi.saveForCheck (false, desktop.getChildFile ("flat"));
                mainUi.finishPendingSave(); // (the file is written on a worker since round 190sp: wait for it, not a fixed 100 ms)
                settle (100);
                closeModals();
                juce::String error;
                const auto saved = ProjectFile::load (desktop.getChildFile ("flat.lynx"), error);
                check ("251 OFF: saved where the dialog says, no folder, the sample not copied (FL)",
                       mainUi.currentFileForCheck() == desktop.getChildFile ("flat.lynx") && ! desktop.getChildFile ("flat").exists()
                           && ! desktop.getChildFile ("Samples").exists() && saved && referenced (*saved).contains (kick.getFullPathName())
                           && mainUi.saveDialogTitle() == tr ("Save project"),
                       mainUi.currentFileForCheck().getFullPathName());
            }
            saveextras::setAlwaysCollect (collectBefore);
        }

        // ---- #348 (brenhyltin): the Paint tool puts each copy of a clip shorter than (or not a multiple of) the snap on the
        //      next snap position, as FL 2026 does (the clip's length rounded up to whole snap steps); no snap: end to end
        {
            const auto shortWav = root.getChildFile ("paint/oneshot 348.wav");
            writeWav (shortWav, 0.3); // (0.65 beat at 130 BPM)
            const auto gridBefore = EditorGlobals::get().getGridOption();
            const auto optionNamed = [] (const char* name) {
                const auto& all = grid::options();
                for (int i = 0; i < (int) all.size(); ++i)
                    if (juce::String (all[(std::size_t) i].name) == name)
                        return i;
                return -1;
            };
            const auto paintRun = [&] (int option, std::vector<std::int64_t>& starts, std::int64_t& length) {
                AudioEngine engine (false);
                auto song = Song::makeDefault();
                song.playlist.clear();
                song.bpm = 130.0;
                engine.setSong (song);
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1600, 600);
                playlist.setVisible (true);
                EditorGlobals::get().setGridOption (option);
                const auto rowY = [&] (int t) { return playlist.trackRowForSnapshot (t).getCentreY(); };
                const auto xAt = [&] (double tick) { return (int) std::lround (playlist.xOfTickForSnapshot (tick)); };
                playlist.filesDropped ({ shortWav.getFullPathName() }, xAt (0.0) + 2, rowY (0));
                settle (30);
                if (engine.getSong().playlist.size() != 1)
                    return false;
                length = engine.getSong().playlist[0].length;
                playlist.setToolForSnapshot (EditTool::brush);
                const auto event = [&] (int x, int y) {
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto now = juce::Time::getCurrentTime();
                    const juce::Point<float> p ((float) x, (float) y);
                    return juce::MouseEvent (source, p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &playlist,
                                             &playlist, now, juce::Point<float> ((float) xAt (0.0) + 3.0f, (float) rowY (1)), now, 1, false);
                };
                // the clip picked up as the brush (a click on it), then a stroke on track 2 from beat 1 over four beats
                playlist.mouseDown (event (xAt (0.0) + 3, rowY (0)));
                playlist.mouseUp (event (xAt (0.0) + 3, rowY (0)));
                playlist.mouseDown (event (xAt (0.0) + 3, rowY (1)));
                for (int k = 1; k <= 40; ++k)
                    playlist.mouseDrag (event (xAt (0.0) + 3 + (xAt (4.0 * ppq) - xAt (0.0)) * k / 40, rowY (1)));
                playlist.mouseUp (event (xAt (4.0 * ppq), rowY (1)));
                for (const auto& c : engine.getSong().playlist)
                    if (c.track == 1)
                        starts.push_back (c.start);
                std::sort (starts.begin(), starts.end());
                return true;
            };
            const auto text = [] (const std::vector<std::int64_t>& v) {
                juce::StringArray a;
                for (const auto t : v)
                    a.add (juce::String (t));
                return a.joinIntoString (" ");
            };
            std::vector<std::int64_t> beat, step, none;
            std::int64_t length = 0;
            const auto okBeat = paintRun (optionNamed ("Beat"), beat, length);
            check ("348 Beat snap: a 0.65-beat one-shot is painted on every beat (FL 2026)",
                   okBeat && beat.size() >= 4 && beat[0] == 0 && beat[1] == ppq && beat[2] == 2 * ppq && beat[3] == 3 * ppq,
                   "length " + juce::String (length) + ", starts " + text (beat));
            const auto okStep = paintRun (optionNamed ("Step"), step, length);
            const auto stride = (length + ticksPerStep - 1) / ticksPerStep * ticksPerStep;
            check ("348 Step snap: every copy on a step, the length rounded up to whole steps (FL 2026)",
                   okStep && step.size() >= 3 && step[1] - step[0] == stride && step[2] - step[1] == stride && step[1] % ticksPerStep == 0,
                   "stride " + juce::String (stride) + ", starts " + text (step));
            const auto okNone = paintRun (grid::noneOption, none, length);
            check ("348 no snap: end to end (FL's (none))", okNone && none.size() >= 3 && none[1] - none[0] == length && none[2] - none[1] == length,
                   "length " + juce::String (length) + ", starts " + text (none));
            EditorGlobals::get().setGridOption (gridBefore);
        }

        // ---- #347: an external file drag over the Playlist: the drop outline follows the pointer across the tracks,
        //      for a GTK and a Qt X11 file manager and for a Wayland one through XWayland (Smithay's / COSMIC's bridge)
#if JUCE_LINUX
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr && std::getenv ("LYNX_SKIP_XDND190SQ") == nullptr)
        {
            const auto wav = root.getChildFile ("drag/kick 347.wav");
            writeWav (wav, 0.25);
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            juce::DocumentWindow window ("yannik190sq #347", juce::Colours::black, 0);
            window.setUsingNativeTitleBar (true);
            playlist.setSize (1300, 640);
            window.setContentNonOwned (&playlist, true);
            window.setTopLeftPosition (40, 40);
            window.setVisible (true);
            settle (400);
            auto* peer = window.getPeer();
            const auto handle = peer != nullptr ? (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle() : 0ul;
            const auto x = playlist.headerWidthForSnapshot() + 260;
            const auto trackAt = [&] (int y) {
                for (int t = 0; t < 40; ++t)
                    if (playlist.trackRowForSnapshot (t).contains (x, y))
                        return t;
                return -1;
            };
            const auto y0 = playlist.trackRowForSnapshot (0).getCentreY(), y1 = playlist.trackRowForSnapshot (7).getCentreY();
            struct Mode
            {
                const char* name;
                xdndtest::Style style;
                int delayMs;
                bool roundTrips = false; // a timer making X round trips meanwhile (as the Channel rack's isShowing() does)
                bool withoutLoopFix = false; // (for the log only: the event loop without fix 59's queued-events check)
            };
            // (JUCE fix 59: Xlib reads events into its own queue during a round trip; the event loop then slept on a
            // socket with nothing new, and a source that waits for each XdndStatus sent nothing more)
            struct RoundTrips final : juce::Timer
            {
                juce::Component* c = nullptr;
                int calls = 0;
                void timerCallback() override { calls += c->isShowing() ? 1 : 1; }
            } roundTrips;
            roundTrips.c = &playlist;
            for (const auto& mode : { Mode { "GTK", xdndtest::Style::gtk, 0 }, Mode { "Qt", xdndtest::Style::qt, 0 },
                                      Mode { "XWayland (Smithay, files 5 ms)", xdndtest::Style::xwayland, 5 },
                                      Mode { "XWayland (Smithay, files 40 ms)", xdndtest::Style::xwayland, 40 },
                                      Mode { "XWayland (server times, files 40 ms)", xdndtest::Style::xwaylandServerTime, 40 },
                                      Mode { "XWayland (files given once, 40 ms)", xdndtest::Style::xwaylandOneTransfer, 40 },
                                      Mode { "XWayland (Smithay) with X round trips from a timer", xdndtest::Style::xwayland, 5, true },
                                      Mode { "XWayland (Smithay) with X round trips, event loop without fix 59", xdndtest::Style::xwayland, 5, true, true } })
            {
                // down from track 1 to track 8 in small moves, a rest on track 4 on the way, a rest at the end
                std::vector<xdndtest::Step> path;
                const auto steps = 48;
                for (int i = 0; i <= steps; ++i)
                {
                    const auto y = y0 + (y1 - y0) * i / steps;
                    const auto g = playlist.localPointToGlobal (juce::Point<int> (x, y));
                    const auto p = juce::Desktop::getInstance().getDisplays().logicalToPhysical ((g.toFloat() * juce::Desktop::getInstance().getGlobalScaleFactor()).roundToInt()); // (round 190yv: under a global scale too)
                    path.push_back ({ p.x, p.y, i == steps / 2 ? 300 : i == steps ? 600 : 12 });
                }
                std::atomic<int> stepsDone { 0 };
                std::atomic<bool> leaving { false }, done { false };
                xdndtest::PathResult r;
                if (mode.roundTrips)
                    roundTrips.startTimer (3);
                const auto loopFix = juce::lynxFdWithQueuedEvents;
                if (mode.withoutLoopFix)
                    juce::lynxFdWithQueuedEvents = nullptr;
                std::thread source ([&] {
                    r = xdndtest::runPath (handle, path, juce::URL (wav).toString (false).toStdString(), mode.style, mode.delayMs, false, &stepsDone, &leaving);
                    done = true;
                });
                std::set<int> tracksSeen;
                int ghostAtEnd = -2, ghostMid = -2;
                const auto ghostTrack = [&] { return playlist.dropGhostForCheck().empty() ? -1 : playlist.dropGhostForCheck().front().track; };
                const auto end = juce::Time::getMillisecondCounter() + 20000u;
                while (! done.load() && juce::Time::getMillisecondCounter() < end)
                {
                    settle (4);
                    if (leaving.load())
                        continue;
                    const auto g = ghostTrack();
                    if (g >= 0)
                        tracksSeen.insert (g);
                    if (stepsDone.load() == steps / 2 + 1)
                        ghostMid = g;
                    if (stepsDone.load() == steps + 1)
                        ghostAtEnd = g;
                }
                source.join();
                roundTrips.stopTimer();
                juce::lynxFdWithQueuedEvents = loopFix;
                settle (150);
                const auto wantMid = trackAt (y0 + (y1 - y0) * (steps / 2) / steps);
                const auto wantEnd = trackAt (y1);
                juce::String seen;
                for (const auto t : tracksSeen)
                    seen << (t + 1) << " ";
                const juce::String detail = "tracks shown: " + seen + "| rest on track " + juce::String (wantMid + 1) + ": " + juce::String (ghostMid + 1)
                                            + ", end on track " + juce::String (wantEnd + 1) + ": " + juce::String (ghostAtEnd + 1) + " | positions "
                                            + juce::String (r.positionsSent) + ", statuses " + juce::String (r.statuses) + ", file requests "
                                            + juce::String (r.requests) + " (answered " + juce::String (r.answered) + ", stale " + juce::String (r.staleFailed) + ")"
                                            + (r.error.empty() ? juce::String() : ", " + juce::String (r.error));
                if (mode.withoutLoopFix) // (what the fix changes, shown in the log; not a check: other X traffic may wake the loop)
                {
                    log << "info 347 " << mode.name << ": " << detail << "\n";
                    continue;
                }
                check (juce::String ("347 ") + mode.name + ": the drop outline follows the pointer (on the track under it at a rest and at the end)",
                       r.ran && ghostMid == wantMid && ghostAtEnd == wantEnd && tracksSeen.size() >= 5, detail);
                check (juce::String ("347 ") + mode.name + ": cleared when the drag leaves", playlist.dropGhostForCheck().empty());
            }
            // the drop lands on the track under the pointer (XWayland bridge)
            {
                std::vector<xdndtest::Step> path;
                for (int i = 0; i <= 12; ++i)
                {
                    const auto g = playlist.localPointToGlobal (juce::Point<int> (x, y0 + (playlist.trackRowForSnapshot (5).getCentreY() - y0) * i / 12));
                    const auto p = juce::Desktop::getInstance().getDisplays().logicalToPhysical ((g.toFloat() * juce::Desktop::getInstance().getGlobalScaleFactor()).roundToInt()); // (round 190yv: under a global scale too)
                    path.push_back ({ p.x, p.y, 12 });
                }
                std::atomic<bool> done { false };
                xdndtest::PathResult r;
                std::thread source ([&] {
                    r = xdndtest::runPath (handle, path, juce::URL (wav).toString (false).toStdString(), xdndtest::Style::xwayland, 40, true);
                    done = true;
                });
                const auto end = juce::Time::getMillisecondCounter() + 20000u;
                while (! done.load() && juce::Time::getMillisecondCounter() < end)
                    settle (5);
                source.join();
                settle (300);
                const auto& clips = engine.getSong().playlist;
                check ("347 XWayland: the drop lands on the track under the pointer (track 6)", clips.size() == 1 && clips[0].track == 5 && r.finished > 0,
                       juce::String ((int) clips.size()) + " clip(s)" + (clips.empty() ? juce::String() : ", track " + juce::String (clips[0].track + 1)));
            }
            // JUCE fix 59's event loop: an event Xlib already read into its queue during a round trip (a timer's
            // isShowing()) is handled before the loop sleeps; without the check the loop slept on a socket with nothing
            // new (the stuck outline in Smithay's compositor: shots/347-anvil-*.png)
            if (auto* display = juce::lynxX11Display())
            {
                const auto queuedHandled = [&] (bool withFix) {
                    const auto keep = juce::lynxFdWithQueuedEvents;
                    if (! withFix)
                        juce::lynxFdWithQueuedEvents = nullptr;
                    settle (50);
                    xdndtest::sendClientMessageFromOutside (handle);
                    juce::Thread::sleep (100); // (on the socket now)
                    const auto before = xdndtest::queuedAfterRoundTrip (display);
                    for (int i = 0; i < 20; ++i)
                        juce::detail::dispatchNextMessageOnSystemQueue (true);
                    const auto after = xdndtest::queuedNow (display);
                    juce::lynxFdWithQueuedEvents = keep;
                    settle (50); // (without the fix: the next X event or the check's end takes it)
                    return std::make_pair (before, after);
                };
                const auto [before, after] = queuedHandled (true);
                check ("347 an X event Xlib already queued is handled before the event loop sleeps (fix 59)", before > 0 && after == 0,
                       juce::String (before) + " queued after the round trip, " + juce::String (after) + " left");
                const auto [before0, after0] = queuedHandled (false);
                log << "info 347 without the event loop's check: " << before0 << " queued, " << after0 << " left after 20 dispatches\n";
            }

            window.setVisible (false);
            window.clearContentComponent();

            // the Channel rack's drop mark (FL's outlined name button) follows the same drag through the XWayland bridge
            {
                AudioEngine rackEngine (false);
                auto rackSong = Song::makeDefault();
                while (rackSong.channels.size() < 6)
                    rackSong.channels.push_back (rackSong.channels.back());
                rackEngine.setSong (rackSong);
                ChannelRackComponent rack (rackEngine);
                juce::DocumentWindow rackWindow ("yannik190sq #347 rack", juce::Colours::black, 0);
                rackWindow.setUsingNativeTitleBar (true);
                rack.setSize (900, 500);
                rackWindow.setContentNonOwned (&rack, true);
                rackWindow.setTopLeftPosition (60, 60);
                rackWindow.setVisible (true);
                settle (400);
                auto* rackPeer = rackWindow.getPeer();
                const auto rackHandle = rackPeer != nullptr ? (unsigned long) (juce::pointer_sized_uint) rackPeer->getNativeHandle() : 0ul;
                const auto rowY = [&] (int row) { return rack.rowTopForSnapshot (row) + ChannelRackComponent::rowHeight / 2; };
                std::vector<xdndtest::Step> path;
                const auto steps = 30;
                for (int i = 0; i <= steps; ++i)
                {
                    const auto g = rack.localPointToGlobal (juce::Point<int> (10, rowY (0) + (rowY (4) - rowY (0)) * i / steps));
                    const auto p = juce::Desktop::getInstance().getDisplays().logicalToPhysical ((g.toFloat() * juce::Desktop::getInstance().getGlobalScaleFactor()).roundToInt()); // (round 190yv: under a global scale too)
                    path.push_back ({ p.x, p.y, i == steps ? 600 : 12 });
                }
                std::atomic<int> stepsDone { 0 };
                std::atomic<bool> leaving { false }, done { false };
                xdndtest::PathResult r;
                std::thread source ([&] {
                    r = xdndtest::runPath (rackHandle, path, juce::URL (wav).toString (false).toStdString(), xdndtest::Style::xwayland, 40, false, &stepsDone, &leaving);
                    done = true;
                });
                std::set<int> rowsSeen;
                int atEnd = -9;
                const auto end = juce::Time::getMillisecondCounter() + 20000u;
                while (! done.load() && juce::Time::getMillisecondCounter() < end)
                {
                    settle (4);
                    if (leaving.load())
                        continue;
                    if (rack.fileDropRowForSnapshot() >= 0)
                        rowsSeen.insert (rack.fileDropRowForSnapshot());
                    if (stepsDone.load() == steps + 1)
                        atEnd = rack.fileDropRowForSnapshot();
                }
                source.join();
                settle (150);
                check ("347 Channel rack, XWayland: the drop mark follows the pointer (channel 5 at the end)", atEnd == 4 && rowsSeen.size() >= 3,
                       "rows " + juce::String ((int) rowsSeen.size()) + ", at the end " + juce::String (atEnd) + ", requests " + juce::String (r.requests)
                           + " (stale " + juce::String (r.staleFailed) + ")");
                check ("347 Channel rack: the mark goes when the drag leaves", rack.fileDropRowForSnapshot() == ChannelRackComponent::noDrop);
                rackWindow.setVisible (false);
                rackWindow.clearContentComponent();
            }
        }
#endif

        layoutstyle::setCurrent (layoutBefore);
        if (std::getenv ("LYNX_190SQ_KEEP") == nullptr) // (kept for a look at the files when set)
            root.deleteRecursively();
        else
            log << "kept " << root.getFullPathName() << "\n";
        return result;
#endif
    }
