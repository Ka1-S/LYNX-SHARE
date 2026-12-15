    // Round 190td (QUEUE 0.1.33 items 72-78, owner decisions D1 / D2). Included in the app class of Main.cpp;
    // --details190tdtest <report> and --selftest "details190td".
    //  - D2 / item 72: the undo step names per layout (FL's in Pattern, Live's in Clip-launch, LYNX's in Simple), named by
    //    the editing code (AudioEngine::editSong's action, NamedEdit) and kept over undo / redo and a gesture;
    //  - D1: the LYNX extra "Esc clears the selection first" (on: LYNX's #217; off: FL closes the Playlist, keeps it);
    //  - item 75: a clip an undo brings back is selected (FL 2026, capture A8.2);
    //  - item 73: Live's Esc ends a clip drag in the Session grid (through the window peer, when a display is there;
    //    Linux / Windows: see the note at the check);
    //  - item 78: the Clip-launch Browser's "No Results".
    juce::String details190tdCheck (juce::String& log)
    {
        using namespace lynx;
        using undonames::Action;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            bool escFirst = escclose::clearsSelectionFirst(), escOn = escclose::enabled();
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                escclose::clearsSelectionFirst() = escFirst;
                escclose::enabled() = escOn;
            }
        } keep;

        const auto makeSong = [] {
            auto song = Song::makeDefault();
            song.currentPattern = 0;
            auto& p = song.patterns.front();
            p.name = "Synth Bass";
            p.notes.clear();
            for (int i = 0; i < 3; ++i)
            {
                Note n;
                n.channel = 0;
                n.start = i * 4 * ticksPerStep;
                n.length = 4 * ticksPerStep;
                n.key = 60 + i;
                p.notes.push_back (n);
            }
            song.playlist.clear();
            for (int i = 0; i < 2; ++i)
            {
                Clip c;
                c.pattern = 0;
                c.track = i;
                c.start = i * 4 * ppq * 4;
                c.length = 4 * ppq * 4;
                song.playlist.push_back (c);
            }
            return song;
        };
        const auto name = [] (const ChangeLabel& l, layoutstyle::Style style, bool list = false) {
            layoutstyle::setCurrent (style);
            return ui::undoStepName (l, list);
        };

        // --- D2: the engine keeps the name the code gave -------------------------------------------------------------
        {
            AudioEngine engine (false);
            engine.setSong (makeSong());
            const auto newest = [&engine] { return engine.getHistoryLabel (engine.getHistoryPosition()); };
            engine.editSong (Action::noteTranspose, [] (Song& s) { s.patterns[0].notes[0].key += 1; });
            check ("a named edit keeps its action", newest().action == Action::noteTranspose);
            check ("Pattern: FL's name in the Edit menu form", name (newest(), layoutstyle::Style::pattern) == "piano roll transpose note",
                   name (newest(), layoutstyle::Style::pattern));
            check ("Pattern: capitalised in a list (FL's History)", name (newest(), layoutstyle::Style::pattern, true) == "Piano roll transpose note");
            check ("Clip-launch: Live's name", name (newest(), layoutstyle::Style::clipLaunch) == juce::String (undonames::names (Action::noteTranspose).live));
            check ("Simple: LYNX's translated name", name (newest(), layoutstyle::Style::simple) == tr ("Edit notes: {0}", { "Synth Bass" }),
                   name (newest(), layoutstyle::Style::simple));
            engine.editSong ([] (Song& s) { s.patterns[0].notes[0].key += 1; });
            check ("the same edit without a name: from the diff (a move)", newest().action == Action::noteMove);
            {
                const AudioEngine::NamedEdit named (engine, Action::noteQuantize);
                engine.editSong ([] (Song& s) { s.patterns[0].notes[1].start += 1; });
            }
            check ("NamedEdit names the edits inside it", newest().action == Action::noteQuantize);
            engine.editSong ([] (Song& s) { s.patterns[0].notes[1].start += 1; });
            check ("... and only those", newest().action == Action::noteMove);
            engine.nameNextStep (Action::clipShift);
            engine.editSong ([] (Song& s) { s.swing = 0.3f; }, false);
            engine.editSong ([] (Song& s) { s.bpm = 133.0; });
            check ("a name is for the next edit only (a non-undoable edit uses it up)", newest().action == Action::tempo,
                   juce::String ((int) newest().action));
            check ("FL: knob tweak (Tempo)", name (newest(), layoutstyle::Style::pattern) == "knob tweak (Tempo)");
            // a gesture: the first name it gets
            const auto before = engine.getHistoryPosition();
            engine.beginUndoGesture();
            engine.editSong ([] (Song& s) { s.patterns[0].notes[2].start += 10; });
            engine.editSong (Action::noteShift, [] (Song& s) { s.patterns[0].notes[2].start += 10; });
            engine.editSong (Action::noteVelocity, [] (Song& s) { s.patterns[0].notes[2].start += 10; });
            engine.endUndoGesture();
            check ("a gesture is one step", engine.getHistoryPosition() == before + 1);
            check ("a gesture takes the first name it gets", newest().action == Action::noteShift);
            // undo / redo carry the name
            const auto position = engine.getHistoryPosition();
            engine.undo();
            engine.undo();
            check ("after two undos the redo steps keep their names",
                   engine.getHistoryLabel (position).action == Action::noteShift && engine.getHistoryLabel (position - 1).action == Action::tempo);
            engine.redo();
            engine.redo();
            check ("redone: the names are back on the undo side", newest().action == Action::noteShift
                                                                   && engine.getHistoryLabel (position - 1).action == Action::tempo);
            check ("the History's first row: FL's \"Last reset\"", name (engine.getHistoryLabel (0), layoutstyle::Style::pattern, true) == "Last reset");
            check ("Simple keeps LYNX's \"Start\"", name (engine.getHistoryLabel (0), layoutstyle::Style::simple, true) == tr ("Start"));
        }

        // --- the editors name their own steps --------------------------------------------------------------------------
        {
            AudioEngine engine (false);
            engine.setSong (makeSong());
            engine.setSelectedChannel (0);
            PianoRollComponent roll (engine);
            roll.setBounds (0, 0, 1200, 700);
            engine.dispatchPendingMessages();
            roll.setSelectionForSnapshot ({ 0 });
            roll.keyForTests (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0));
            const auto l = engine.getHistoryLabel (engine.getHistoryPosition());
            check ("Piano roll Shift+Up: piano roll transpose note (FL B3x)", name (l, layoutstyle::Style::pattern) == "piano roll transpose note",
                   name (l, layoutstyle::Style::pattern));
            roll.keyForTests (juce::KeyPress (juce::KeyPress::rightKey, juce::ModifierKeys::shiftModifier, 0));
            const auto r = engine.getHistoryLabel (engine.getHistoryPosition());
            check ("Piano roll Shift+Right: piano roll shift note (FL B3x)", name (r, layoutstyle::Style::pattern) == "piano roll shift note",
                   name (r, layoutstyle::Style::pattern));

            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 420);
            engine.dispatchPendingMessages();
            playlist.selectForSnapshot ({ 0 });
            playlist.keyForTests (juce::KeyPress (juce::KeyPress::rightKey, juce::ModifierKeys::shiftModifier, 0));
            const auto p = engine.getHistoryLabel (engine.getHistoryPosition());
            check ("Playlist Shift+Right: playlist shift clip (FL A9x)", name (p, layoutstyle::Style::pattern) == "playlist shift clip",
                   name (p, layoutstyle::Style::pattern));
            check ("... Live: Drop Clip(s)", name (p, layoutstyle::Style::clipLaunch) == "Drop Clip(s)");
        }

        // --- the Edit menu and the hint after an undo, through the main window ----------------------------------------
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            engine.setSong (makeSong());
            const auto editMenuFirst = [&ui] {
                const auto names = ui.getMenuNamesForSnapshot();
                const auto menu = ui.getMenuForSnapshot (juce::jmax (0, names.indexOf (tr ("Edit"))));
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    return it.getItem().text;
                return juce::String();
            };
            layoutstyle::setCurrent (layoutstyle::Style::pattern); // (the window's own style: the checks above set the global one)
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch, layoutstyle::Style::simple })
            {
                ui.setLayoutStyle (style);
                engine.dispatchPendingMessages();
                engine.editSong ([] (Song& s) { s.playlist.edit()[0].start += 96; });
                const auto first = editMenuFirst();
                const auto want = style == layoutstyle::Style::pattern      ? juce::String ("playlist move clip")
                                  : style == layoutstyle::Style::clipLaunch ? juce::String ("Drop Clip(s)")
                                                                            : tr ("Edit clips");
                check ("Edit menu " + juce::String (layoutstyle::id (style)) + ": Undo " + want, first.startsWith (tr ("Undo {0}", { want })), first);
            }
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            engine.dispatchPendingMessages();

            // --- D1: Esc with a selection in the Playlist (Pattern layout) ---
            auto& playlist = ui.getPlaylistForSnapshot();
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            engine.dispatchPendingMessages();
            escclose::enabled() = true;
            escclose::clearsSelectionFirst() = true;
            playlist.selectForSnapshot ({ 0 });
            const auto taken = playlist.keyForTests (juce::KeyPress (juce::KeyPress::escapeKey));
            check ("D1 on: the first Esc clears the Playlist's selection", taken && ! playlist.isClipSelectedForCheck (0));
            escclose::clearsSelectionFirst() = false;
            playlist.selectForSnapshot ({ 0 });
            const auto passed = ! playlist.keyForTests (juce::KeyPress (juce::KeyPress::escapeKey));
            check ("D1 off: Esc goes on to the window (FL closes it) and the selection stays", passed && playlist.isClipSelectedForCheck (0));
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            const auto simpleTaken = playlist.keyForTests (juce::KeyPress (juce::KeyPress::escapeKey));
            check ("D1 off in a layout where Esc closes nothing: the selection is still cleared", simpleTaken && ! playlist.isClipSelectedForCheck (0));
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            escclose::clearsSelectionFirst() = true;
            check ("D1: the switch is saved with the UI options", workflowextras::uiOptionsText().contains ("escClearsSelection=1"));

            // --- item 75: a clip an undo brings back is selected ---
            playlist.selectForSnapshot ({ 1 });
            engine.dispatchPendingMessages();
            playlist.deleteSelectionForSnapshot();
            engine.dispatchPendingMessages();
            check ("item 75: the clip is deleted", engine.getSong().playlist.size() == 1);
            engine.undo();
            for (int k = 0; k < 3; ++k)
                engine.dispatchPendingMessages();
            check ("item 75: undo brings it back selected (FL A8.2)", engine.getSong().playlist.size() == 2 && playlist.isClipSelectedForCheck (1)
                                                                          && ! playlist.isClipSelectedForCheck (0));

            // --- item 78: Live's "No Results" in Clip-launch ---
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            check ("item 78: Clip-launch Browser says No Results (Live L2)", BrowserComponent::nothingFoundText ("zzqqxx") == tr ("No Results"));
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            check ("item 78: Pattern keeps LYNX's sentence", BrowserComponent::nothingFoundText ("zzqqxx") == tr ("Nothing found for \"{0}\".", { "zzqqxx" }));
        }

        // --- issue #355: the export window's preset row (Update, Rename..., the "modified" mark) ---------------------------
        {
            AudioEngine engine (false);
            engine.setSong (makeSong());
            const auto shots = juce::SystemStats::getEnvironmentVariable ("LYNX_190TD_SHOTS", {});
            const auto r = exportPresets355Check (engine, shots.isEmpty() ? juce::String() : shots + "/export");
            check ("#355 export presets: Update, Rename..., modified", r == "OK", r);
        }

        // --- item 76: a drag from a note's left edge moves it in the Pattern layout (FL F1c), resizes it elsewhere -----
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch })
        {
            layoutstyle::setCurrent (style);
            AudioEngine engine (false);
            engine.setSong (makeSong());
            engine.setSelectedChannel (0);
            PianoRollComponent roll (engine);
            roll.setBounds (0, 0, 1200, 700);
            roll.setToolForSnapshot (EditTool::pencil);
            engine.dispatchPendingMessages();
            const auto& n0 = engine.getSong().patterns[0].notes[1];
            const auto start0 = n0.start, length0 = n0.length;
            const auto rect = roll.noteRectForTests (n0).toNearestInt();
            const auto from = juce::Point<int> (rect.getX() + 1, rect.getCentreY());
            const auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const auto event = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &roll, &roll, now, from.toFloat(), now, 1, p != from);
            };
            const auto button = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const AudioEngine::UndoGesture press (engine, AudioEngine::UndoGesture::begin);
            roll.mouseDown (event (from, button));
            for (int k = 1; k <= 6; ++k)
                roll.mouseDrag (event (from + juce::Point<int> (12 * k, 0), button));
            roll.mouseUp (event (from + juce::Point<int> (72, 0), {}));
            engine.endUndoGesture();
            const auto& n1 = engine.getSong().patterns[0].notes[1];
            if (style == layoutstyle::Style::pattern)
                check ("item 76 Pattern: the left edge moves the note (FL: Allow resizing from left is off)",
                       n1.start > start0 && n1.length == length0, juce::String (n1.start) + " / " + juce::String (n1.length));
            else
                check ("item 76 Clip-launch: the left edge resizes the note (its end stays)",
                       n1.start > start0 && n1.start + n1.length == start0 + length0, juce::String (n1.start) + " / " + juce::String (n1.length));
        }
        layoutstyle::setCurrent (layoutstyle::Style::pattern);

        // --- item 73: Esc ends a Session clip drag (Live L3), through the window peer -----------------------------------
        // (Linux / Windows only, as round190te's #357 window part. On macOS JUCE finds the component under a mouse event
        // through NSWindow windowNumberAtPoint (NSViewComponentPeer::contains): a window this check has just put on the
        // desktop is not the window there yet (or another one covers it), so the events reach no component and no drag
        // can start; rollup 0.1.33 step 18's Tests run failed "item 73: the clip drag started" on macOS for that reason.
        // The Esc handling itself (ClipGridComponent: cancelClipDrag) is the same code on every system.)
       #if JUCE_LINUX || JUCE_WINDOWS
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
        {
            AudioEngine engine (false);
            auto song = makeSong();
            engine.setSong (song);
            engine.editSong ([] (Song& s) { session::fromPlaylist (s, 0, 0, 0, false); });
            struct Host final : juce::Component, juce::DragAndDropContainer
            {
            } host;
            auto grid = makeClipGrid (engine);
            host.setBounds (0, 0, 1200, 700);
            grid->setBounds (host.getLocalBounds());
            host.addAndMakeVisible (*grid);
            host.addToDesktop (0);
            host.setVisible (true);
            engine.dispatchPendingMessages();
            auto* peer = host.getPeer();
            const auto cell = clipGridCellForSnapshot (*grid, 0, 0, 0);
            if (peer == nullptr || cell.isEmpty())
                check ("item 73: the grid's window", false, peer == nullptr ? "no peer" : "no cell");
            else
            {
                auto t = juce::Time::currentTimeMillis();
                const auto send = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, peer->globalToLocal (grid->localPointToGlobal (p.toFloat()) * grid->getDesktopScaleFactor()) /* (round 190yv: unscaled screen points) */, mods,
                                            juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, t += 16, {}, 0);
                };
                const auto held = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                const auto from = juce::Point<int> (cell.getRight() - 12, cell.getCentreY()); // (the clip's name, not its launch button)
                const auto steps = engine.getHistoryPosition();
                const auto slotBefore = session::copyOf (engine.getSong(), 0, 0).has_value();
                send (from, {});
                send (from, held);
                for (int k = 1; k <= 6; ++k)
                    send (from + juce::Point<int> (0, 6 * k), held);
                check ("item 73: the clip drag started", host.isDragAndDropActive());
                const auto escTaken = clipGridKeyForSnapshot (*grid, juce::KeyPress (juce::KeyPress::escapeKey));
                check ("item 73: Esc ends the drag at once", escTaken && ! host.isDragAndDropActive());
                for (int k = 7; k <= 12; ++k)
                    send (from + juce::Point<int> (0, 6 * k), held);
                check ("item 73: the held button starts no second drag", ! host.isDragAndDropActive());
                send (from + juce::Point<int> (0, 72), {});
                engine.dispatchPendingMessages();
                check ("item 73: no undo step, the clip stays in its slot",
                       engine.getHistoryPosition() == steps && slotBefore && session::copyOf (engine.getSong(), 0, 0).has_value());
            }
            host.removeFromDesktop();
        }
        else
            log << "skip item 73: no display\n";
       #else
        log << "skip item 73 on macOS: synthetic events through a window peer reach no component there (the window is not the "
               "system's window at that point yet); Linux and Windows cover it\n";
       #endif
        return result;
    }

    // --details190tdshot <prefix> (round 190td): the pictures of the visible changes for the FL | LYNX pairs: the Edit menu
    // and the History with FL's / Live's names, the Piano roll's "Allow resizing from left", the "Zoom level N" hint, the
    // export window's preset row (#355) and the Clip-launch Browser's "No Results". `prefix-shots.txt` lists them.
    bool runDetails190tdShot (const juce::String& prefix)
    {
        using namespace lynx;
        using undonames::Action;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::StringArray made;
        const layoutstyle::Style was = layoutstyle::current();
        const auto save = [&] (const juce::Image& image, const juce::String& name) {
            savePng (image, prefix + "-" + name + ".png");
            made.add (prefix + "-" + name + ".png");
        };
        AudioEngine engine (false);
        MainComponent ui (engine, false);
        ui.setSize (1600, 900);
        auto song = Song::makeDefault();
        song.patterns[0].name = "Synth Bass";
        Clip c;
        c.pattern = 0;
        c.track = 0;
        c.length = 4 * ppq * 4;
        song.playlist.edit().clear();
        song.playlist.edit().push_back (c);
        engine.setSong (song);
        engine.dispatchPendingMessages();
        // a few named steps, as FL's B7 / A8 lists them
        engine.editSong ([] (Song& s) { s.playlist.edit()[0].start += 96; });                     // playlist move clip
        engine.editSong ([] (Song& s) { Note n; n.key = 47; s.patterns[0].notes.push_back (n); }); // piano roll add note
        engine.editSong (Action::noteTranspose, [] (Song& s) { s.patterns[0].notes.back().key += 1; });
        engine.editSong ([] (Song& s) { s.patterns[0].notes.back().velocity = 0.46f; });            // velocity edit
        engine.editSong ([] (Song& s) { s.bpm += 1.0; });                                           // knob tweak (Tempo)
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch, layoutstyle::Style::simple })
        {
            ui.setLayoutStyle (style);
            engine.dispatchPendingMessages();
            const juce::String tag = layoutstyle::id (style);
            const auto names = ui.getMenuNamesForSnapshot();
            const auto edit = juce::jmax (0, names.indexOf (tr ("Edit")));
            saveMenus (juce::StringArray { names[edit] }, std::vector<juce::PopupMenu> { ui.getMenuForSnapshot (edit) }, prefix + "-editmenu-" + tag + ".png");
            made.add (prefix + "-editmenu-" + tag + ".png");
            auto history = makeHistoryPanel (engine);
            history->setSize (320, 300);
            save (shot::snapshot (*history), "history-" + tag);
        }
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        engine.dispatchPendingMessages();

        // the Piano roll's options menu (item 76: FL's "Allow resizing from left", off)
        saveMenus (juce::StringArray { "Piano roll" }, std::vector<juce::PopupMenu> { ui.getPianoRollForSnapshot().moreMenuForSnapshot() },
                   prefix + "-pianoroll-options.png");
        made.add (prefix + "-pianoroll-options.png");

        // item 74: Alt+wheel's "Zoom level N" in the hint bar (FL F4: 26 px = level 5, a notch = 3 levels)
        {
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1200, 500);
            engine.dispatchPendingMessages();
            playlist.stepFlZoomLevelForCheck (3);
            if (const auto posted = ui::postedHint())
            {
                ui::HintBar bar;
                bar.setLarger (true);
                bar.setBounds (0, 0, 320, 36);
                bar.setHint (*posted);
                save (shot::snapshot (bar), "hint-zoomlevel");
            }
        }

        // #355: the export window's preset row, modified then renamed
        exportPresets355Check (engine, prefix + "-export");
        made.add (prefix + "-export-355-modified.png");
        made.add (prefix + "-export-355-renamed.png");

        // item 78: the Clip-launch Browser's empty result (Live: "No Results")
        for (const auto style : { layoutstyle::Style::clipLaunch, layoutstyle::Style::pattern })
        {
            ui.setLayoutStyle (style);
            engine.dispatchPendingMessages();
            auto& browser = ui.getBrowserForSnapshot();
            browser.setSize (300, 360);
            browser.setSearchForSnapshot ("zzqqxx");
            engine.dispatchPendingMessages();
            save (shot::snapshot (browser), juce::String ("browser-noresults-") + layoutstyle::id (style));
            browser.setSearchForSnapshot ({});
        }
        ui.setLayoutStyle (was);
        juce::File (prefix + "-shots.txt").replaceWithText (made.joinIntoString ("\n") + "\n");
        return true;
    }
