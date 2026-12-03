    // Round 190uq (Discord 12-03, sidthenugget, on 0.1.32's Simple layout):
    //  1. "double clicking a clip doesn't always open the correct clip in the piano roll ... when a different track is
    //     selected vs the clip your clicking ... by the end you can still see an empty piano roll". A clip whose notes are
    //     another channel's than its track's (his tracks' modes had been given other channels) fell back to the Pattern
    //     layout's rule: the Piano roll opened in its own window on the channel selected for the other track, empty; the
    //     dock's Editor tab then forced the track's channel over the clip (empty again), and a dock already open stayed
    //     scrolled where the last clip's notes were. Now the double-click opens the dock on the clip, on the channel that
    //     plays its notes (core/TrackOnly.h notesChannelOf), and the docked roll scrolls to them. The Pattern layout keeps
    //     FL's rule; the Clip-launch layout's Clip page selects the clip's track's channel too (it kept the channel of
    //     the track picked before).
    //  2. the Simple layout's "+" row: it was the first empty track, so a clip moved two rows down left a blank "ghost"
    //     row between the tracks; now the "+" sits under the last track (simpletracks::appendTrack), stays there once there
    //     are tracks (the drop strip still goes), a new track is added there, and the main menu's Add › adds tracks.
    //  3. (round 190un's finding) an empty Playlist in Song mode looped every bar and that jump ended every voice: a
    //     key held live, a launched Clip-launch clip. Now nothing wraps while nothing is arranged (core/SongWrap.h);
    //     the Pattern / Simple layouts still show FL's one looping bar, the Clip-launch layout Live's running position.
    // Included in the app class of Main.cpp; --round190uqtest <report> [<shot prefix>] and --selftest "round190uq".
    juce::String round190uqCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        using workspace::Panel;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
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
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };
        const auto wasStyle = layoutstyle::current();
        const auto wasTrackOnly = trackonly::enabled();
        const auto wasDropStrip = simpletracks::dropStripAlways;
        trackonly::setEnabled (false);
        simpletracks::dropStripAlways = false;
        ui::motion::enabled() = false;
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto bar = Song::makeDefault().barTicks();
        const auto noteOf = [] (int channel, int key, std::int64_t start, std::int64_t length) {
            Note n;
            n.channel = channel;
            n.key = key;
            n.start = start;
            n.length = length;
            return n;
        };
        // a pattern of `notes` placed as a clip on `track` at bar `at` (one bar long)
        const auto placePattern = [bar] (Song& s, const std::string& name, int track, int at, std::vector<Note> notes) {
            Pattern p;
            p.name = name;
            p.notes = std::move (notes);
            p.lengthTicks = bar;
            p.trackClip = trackclips::owns (s, track);
            s.patterns.push_back (std::move (p));
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = (int) s.patterns.size() - 1;
            c.track = track;
            c.start = (std::int64_t) at * bar;
            c.length = bar;
            s.playlist.push_back (c);
            return c.pattern;
        };
        const auto synthDef = [] (const char* name) {
            ChannelDef c;
            c.name = name;
            c.instrument = InstrumentKind::synth;
            return c;
        };
        const auto countIn = [] (const Song& s, int pattern, int channel) {
            int n = 0;
            if (pattern >= 0 && pattern < (int) s.patterns.size())
                for (const auto& note : s.patterns[(std::size_t) pattern].notes)
                    n += note.channel == channel ? 1 : 0;
            return n;
        };

        // --- 0. the core rules ---------------------------------------------------------------------------------------
        {
            auto s = Song::makeDefault();
            s.playlist.clear();
            const auto a = (int) s.channels.size();
            s.channels.push_back (synthDef ("A"));
            const auto b = (int) s.channels.size();
            s.channels.push_back (synthDef ("B"));
            const auto empty = placePattern (s, "empty", 0, 0, {});
            const auto own = placePattern (s, "own", 0, 1, { noteOf (a, 60, 0, ppq), noteOf (b, 62, 0, ppq) });
            const auto other = placePattern (s, "other", 0, 2, { noteOf (b, 60, 0, ppq), noteOf (b, 64, 0, ppq), noteOf (a + 99, 61, 0, ppq) });
            check ("notesChannelOf: an empty clip is its track's instrument's", trackonly::notesChannelOf (s, empty, a) == a);
            check ("... a clip with notes of its track's instrument stays on it", trackonly::notesChannelOf (s, own, a) == a);
            check ("... a clip with only another channel's notes opens on that channel", trackonly::notesChannelOf (s, other, a) == b);
            check ("... no track channel: the notes' channel; no pattern: none", trackonly::notesChannelOf (s, other, -1) == b && trackonly::notesChannelOf (s, 999, a) == -1);

            auto t = Song::makeDefault();
            t.playlist.clear();
            check ("appendTrack: an empty song adds on the first track", simpletracks::appendTrack (t) == 0 && simpletracks::rowsShown (t, 500) == 1);
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.length = bar;
            c.track = 0;
            t.playlist.push_back (c);
            c.track = 3; // (a clip moved two rows down: tracks 1 and 2 are empty between)
            t.playlist.push_back (c);
            check ("... a clip on track 4 with tracks 2-3 empty: the + under it (5), not in the hole (2)",
                   simpletracks::appendTrack (t) == 4 && simpletracks::nextEmptyTrack (t) == 1 && simpletracks::rowsShown (t, 500) == 5,
                   juce::String (simpletracks::appendTrack (t)) + " / " + juce::String (simpletracks::rowsShown (t, 500)));
            simpletracks::Request q;
            q.kind = simpletracks::Kind::instrument;
            q.channel = synthDef ("Keys");
            const auto made = simpletracks::addTrack (t, q);
            check ("... a new track goes there too", made.ok() && made.track == 4, juce::String (made.track));
            t.playlistTracks.resize (500);
            t.playlistTracks[499].name = "last";
            check ("... with FL's last track used: the first empty one", simpletracks::appendTrack (t) == 1);

            auto e = Song::makeDefault();
            e.playlist.clear();
            check ("songwrap::wrapLength: an empty Playlist never wraps (0), its song length stays a bar for the display",
                   ! songwrap::arranged (e) && songwrap::wrapLength (e) == 0 && e.songLength() >= bar, juce::String (e.songLength()));
            c.track = 0;
            e.playlist.push_back (c);
            check ("... an arranged song wraps at its end, as before", songwrap::arranged (e) && songwrap::wrapLength (e) == e.songLength() && e.songLength() == bar);
        }

        // --- 1 & 2. the Simple layout through the real window ----------------------------------------------------------
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            for (auto& p : song.patterns)
                p.notes.clear();
            simpletracks::Request qa;
            qa.kind = simpletracks::Kind::instrument;
            qa.name = "Keys";
            qa.channel = synthDef ("Keys");
            const auto madeA = simpletracks::addTrack (song, qa);
            auto qb = qa;
            qb.name = "Bass";
            qb.channel = synthDef ("Bass");
            const auto madeB = simpletracks::addTrack (song, qb);
            check ("two Simple instrument tracks made", madeA.ok() && madeB.ok());
            if (! madeA.ok() || ! madeB.ok())
                return result;
            const auto A = madeA.track, B = madeB.track;
            const auto a = song.playlistTracks[(std::size_t) A].channel, b = song.playlistTracks[(std::size_t) B].channel;
            const auto c = (int) song.channels.size(); // a channel of no track (his Piano track's clip played the bass's notes)
            song.channels.push_back (synthDef ("Lead"));
            const auto pa1 = placePattern (song, "Keys clip 1", A, 0, { noteOf (a, 60, 0, ppq), noteOf (a, 64, ppq, ppq) });
            const auto pa2 = placePattern (song, "Keys clip 2", A, 4, { noteOf (a, 96, 0, ppq), noteOf (a, 100, ppq, ppq) });
            const auto px = placePattern (song, "Keys clip 3", A, 8, { noteOf (c, 36, 0, ppq), noteOf (c, 40, ppq, ppq) });
            const auto pb = placePattern (song, "Bass clip 1", B, 0, { noteOf (b, 40, 0, ppq) });
            song.mode = PlayMode::song;
            engine.setSong (song);
            engine.dispatchPendingMessages();
            MainComponent ui (engine, false);
            ui.setSize (1600, 1000);
            ui.setVisible (true); // (off the desktop; the dock's Editor docks only into a shown tree)
            engine.dispatchPendingMessages();
            ui.startNewProjectForSnapshot (song);
            engine.dispatchPendingMessages();
            ui.setLayoutStyle (layoutstyle::Style::simple);
            engine.dispatchPendingMessages();
            settle (50);
            auto* sw = ui.getSimpleWorkflowForSnapshot();
            auto* dock = sw != nullptr ? sw->dockForSnapshot() : nullptr;
            check ("the Simple dock is there", dock != nullptr);
            if (dock == nullptr)
                return result;
            auto& pl = ui.getPlaylistForSnapshot();
            auto& roll = ui.getPianoRollForSnapshot();
            pl.setSize (juce::jmax (pl.getWidth(), 1100), juce::jmax (pl.getHeight(), 500));
            pl.setViewForSnapshot (100.0, 0, 0);
            pl.setToolForSnapshot (EditTool::pencil);
            engine.dispatchPendingMessages();
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
            const auto event = [&] (juce::Point<int> p, juce::ModifierKeys mods, int clicks) {
                return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, p.toFloat(), now, clicks, false);
            };
            const auto doubleClick = [&] (juce::Point<int> p) {
                pl.mouseDown (event (p, left, 1));
                pl.mouseUp (event (p, {}, 1));
                pl.mouseDown (event (p, left, 2));
                pl.mouseUp (event (p, {}, 2));
                pl.mouseDoubleClick (event (p, left, 2));
                engine.dispatchPendingMessages();
                ui.resized();
                settle (60);
                engine.dispatchPendingMessages();
            };
            const auto at = [&pl] (int t, double barAt) {
                return juce::Point<int> (pl.headerWidthForSnapshot() + (int) std::lround (barAt * 100.0) + 20, pl.trackRowForSnapshot (t).getCentreY());
            };
            const auto pick = [&] (int t) { // another track, its Editor tab showing (as he had Piano 2 selected)
                pl.selectTrack (t);
                engine.dispatchPendingMessages();
                dock->setTab (SimpleDock::Tab::editor);
                ui.resized();
                settle (40);
                engine.dispatchPendingMessages();
            };
            const auto state = [&] {
                const auto& s = engine.getSong();
                const auto view = roll.notesInViewForTests();
                return "dock track " + juce::String (dock->shownTrack()) + ", docked " + juce::String ((int) dock->isEditorDocked()) + ", pattern "
                       + juce::String (s.currentPattern) + ", channel " + juce::String (engine.getSelectedChannel()) + ", notes in view "
                       + juce::String (view.first) + "/" + juce::String (view.second) + ", Piano roll window " + juce::String ((int) ui.panelShownForCheck (Panel::pianoRoll));
            };
            ui.hidePanelForCheck (Panel::pianoRoll);
            ui.hidePanelForCheck (Panel::channelRack);

            pick (B);
            check ("1.0 the Bass track picked: its clip in the dock's editor", dock->shownTrack() == B && dock->isEditorDocked()
                       && engine.getSong().currentPattern == pb && engine.getSelectedChannel() == b, state());
            doubleClick (at (A, 4.5));
            {
                const auto view = roll.notesInViewForTests();
                check ("1.1 Bass picked, a double-click on Keys' second clip: the dock shows Keys, on that clip (not its first)",
                       dock->shownTrack() == A && dock->getTab() == SimpleDock::Tab::editor && dock->isEditorDocked() && engine.getSong().currentPattern == pa2,
                       state());
                check ("... on Keys' instrument, its notes in view (they sit 3 octaves above the Bass clip's)",
                       engine.getSelectedChannel() == a && view.second == countIn (engine.getSong(), pa2, a) && view.first == view.second, state());
                check ("... no Piano roll window, no Channel rack", ! ui.panelShownForCheck (Panel::pianoRoll) && ! ui.panelShownForCheck (Panel::channelRack), state());
            }
            if (shots.isNotEmpty())
            {
                savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.0f), shots + "-1-simple-doubleclick-other-track.png");
                savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.5f), shots + "-1-simple-doubleclick-other-track@150.png");
            }

            pick (B);
            doubleClick (at (A, 8.5));
            {
                const auto view = roll.notesInViewForTests();
                check ("1.2 a Keys clip whose notes are another channel's (his tracks' wrong channels): the dock, on that clip",
                       dock->shownTrack() == A && dock->isEditorDocked() && engine.getSong().currentPattern == px && ! ui.panelShownForCheck (Panel::pianoRoll),
                       state());
                check ("... on the channel that plays them, every note in view (it was an empty roll)", engine.getSelectedChannel() == c
                           && view.second == 2 && view.first == 2, state());
            }
            // a song change refreshes the dock: it keeps that channel (it forced the track's own back)
            engine.editSong ([] (Song& s) { s.bpm += 1.0; });
            engine.dispatchPendingMessages();
            settle (40);
            engine.dispatchPendingMessages();
            check ("... and keeps it when the dock refreshes", engine.getSelectedChannel() == c && engine.getSong().currentPattern == px, state());
            if (shots.isNotEmpty())
            {
                savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.0f), shots + "-1-simple-doubleclick-other-channel.png");
                savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.5f), shots + "-1-simple-doubleclick-other-channel@150.png");
            }

            // the Piano roll in its own window (the dock's "Open in the Piano roll"): a double-click shows the clip there
            pick (B);
            ui.runActionForSnapshot ("panel.pianoRoll");
            engine.dispatchPendingMessages();
            settle (40);
            const auto window = ui.panelShownForCheck (Panel::pianoRoll);
            doubleClick (at (A, 0.5));
            check ("1.3 with the Piano roll in its own window: the double-clicked clip, on its track's instrument",
                   window && engine.getSong().currentPattern == pa1 && engine.getSelectedChannel() == a, state());
            ui.hidePanelForCheck (Panel::pianoRoll);
            engine.dispatchPendingMessages();

            // --- 2. the "+" row -------------------------------------------------------------------------------------
            const auto addRowAt = [&pl] { return pl.yToTrackForSnapshot (pl.simpleAddButtonForSnapshot().getCentreY()); };
            check ("2.1 two tracks: the + under them (row 3), the drop strip gone (an empty project's)",
                   pl.addRowForSnapshot() == 2 && ! pl.simpleAddButtonForSnapshot().isEmpty() && addRowAt() == 2 && ! pl.dropStripShownForSnapshot(),
                   "row " + juce::String (pl.addRowForSnapshot()) + ", + on row " + juce::String (addRowAt()));
            // his video: a clip dragged down onto the + row, then one more row down
            {
                Clip moved;
                moved.kind = ClipKind::pattern;
                moved.pattern = pa1;
                moved.track = 3;
                moved.start = 12 * bar;
                moved.length = bar;
                engine.editSong ([moved] (Song& s) { s.playlist.push_back (moved); });
                engine.dispatchPendingMessages();
            }
            check ("2.2 a clip on row 4 with row 3 empty: the + under it (row 5), row 3 an ordinary empty track (was the blank + row)",
                   pl.addRowForSnapshot() == 4 && addRowAt() == 4 && simpletracks::rowsShown (engine.getSong(), 500) == 5,
                   "row " + juce::String (pl.addRowForSnapshot()) + ", + on row " + juce::String (addRowAt()));
            if (shots.isNotEmpty())
            {
                savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.0f), shots + "-2-simple-plus-row.png");
                savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.5f), shots + "-2-simple-plus-row@150.png");
            }
            {
                const auto plus = pl.simpleAddButtonForSnapshot().getCentre();
                pl.mouseMove (event (plus, {}, 1));
                pl.mouseDown (event (plus, left, 1));
                pl.mouseUp (event (plus, {}, 1));
                engine.dispatchPendingMessages();
                settle (30);
                check ("2.3 a click on the + opens the New-track chooser", sw->isChooserShowing());
                sw->hideChooser();
                closeModals();
            }

            // the main menu's Add
            {
                auto menu = ui.getMenuForSnapshot (2);
                juce::StringArray top;
                std::function<void()> synth;
                bool addTrackItem = false;
                std::function<void (const juce::PopupMenu&)> walk = [&] (const juce::PopupMenu& m) {
                    for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                    {
                        const auto& item = it.getItem();
                        addTrackItem = addTrackItem || (item.text == tr ("Add track...") && item.action != nullptr);
                        if (item.text == "Synth" && item.action != nullptr && synth == nullptr)
                            synth = item.action;
                        if (item.subMenu != nullptr)
                            walk (*item.subMenu);
                    }
                };
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    if (it.getItem().isSectionHeader)
                        top.add (it.getItem().text);
                walk (menu);
                check ("2.4 Simple layout, Add: a Track section with Add track... and the sounds (no Channel section)",
                       top.contains (tr ("Track")) && ! top.contains (tr ("Channel")) && addTrackItem && synth != nullptr, top.joinIntoString (", "));
                const auto tracksBefore = simpletracks::rowsShown (engine.getSong(), 500);
                const auto channelsBefore = engine.getSong().channels.size();
                const auto expected = simpletracks::appendTrack (engine.getSong());
                if (synth != nullptr)
                    synth();
                engine.dispatchPendingMessages();
                settle (30);
                const auto& s = engine.getSong();
                const auto kind = simpletracks::kindOf (s, expected);
                check ("... Add › Synth makes a Simple Instrument track under the last one (was a Channel rack channel)",
                       kind == simpletracks::Kind::instrument && s.channels.size() == channelsBefore + 1
                           && simpletracks::rowsShown (s, 500) == tracksBefore + 1 && s.playlistTracks[(std::size_t) expected].channel == (int) channelsBefore,
                       "track " + juce::String (expected) + ", rows " + juce::String (tracksBefore) + " -> " + juce::String (simpletracks::rowsShown (s, 500)));
                closeModals();
            }

            // an empty project: the strip and its + (as before); one track: the + stays, the strip goes
            {
                auto fresh = Song::makeDefault();
                fresh.playlist.clear();
                for (auto& p : fresh.patterns)
                    p.notes.clear();
                ui.startNewProjectForSnapshot (fresh);
                engine.dispatchPendingMessages();
                settle (30);
                sw->hideChooser();
                closeModals();
                check ("2.5 an empty project: the drop strip with the + on the first row", pl.addRowForSnapshot() == 0 && pl.dropStripShownForSnapshot()
                                                                                         && ! pl.simpleAddButtonForSnapshot().isEmpty());
                simpletracks::Request q;
                q.kind = simpletracks::Kind::instrument;
                q.channel = synthDef ("Keys");
                sw->add (std::move (q));
                engine.dispatchPendingMessages();
                settle (30);
                check ("... one track: the + stays under it, the strip goes", pl.addRowForSnapshot() == 1 && ! pl.dropStripShownForSnapshot()
                                                                                  && ! pl.simpleAddButtonForSnapshot().isEmpty() && addRowAt() == 1);
                if (shots.isNotEmpty())
                {
                    savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.0f), shots + "-2-simple-one-track.png");
                    savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.5f), shots + "-2-simple-one-track@150.png");
                }
            }

            // --- the Pattern layout keeps FL's rule; its Add menu keeps the Channel rack's -------------------------------
            ui.startNewProjectForSnapshot (song);
            engine.dispatchPendingMessages();
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            engine.dispatchPendingMessages();
            settle (30);
            pl.setSize (juce::jmax (pl.getWidth(), 1100), juce::jmax (pl.getHeight(), 500));
            pl.setViewForSnapshot (100.0, 0, 0);
            ui.hidePanelForCheck (Panel::pianoRoll);
            engine.setSelectedChannel (b);
            doubleClick (at (A, 4.5));
            check ("1.4 Pattern layout (FL's rule, unchanged): the Piano roll window on the clip, on the channel with its notes",
                   ui.panelShownForCheck (Panel::pianoRoll) && engine.getSong().currentPattern == pa2 && engine.getSelectedChannel() == a, state());
            ui.hidePanelForCheck (Panel::pianoRoll);
            {
                juce::StringArray top;
                const auto addMenu = ui.getMenuForSnapshot (2);
                for (juce::PopupMenu::MenuItemIterator it (addMenu); it.next();)
                    if (it.getItem().isSectionHeader)
                        top.add (it.getItem().text);
                check ("2.6 Pattern layout, Add: FL's Channel section, as before", top.contains (tr ("Channel")) && ! top.contains (tr ("Track")), top.joinIntoString (", "));
            }

            // --- the Clip-launch layout's Clip page -------------------------------------------------------------------
            {
                auto grid = Song::makeDefault();
                grid.playlist.clear();
                for (auto& p : grid.patterns)
                    p.notes.clear();
                const auto ga = trackmodes::addInstrumentTrack (grid, synthDef ("Keys"));
                const auto gb = trackmodes::addInstrumentTrack (grid, synthDef ("Bass"));
                const auto gc = (int) grid.channels.size();
                grid.channels.push_back (synthDef ("Lead"));
                const auto ta = ga >= 0 ? trackmodes::instrumentTracksOf (grid, ga).front() : -1;
                const auto tb = gb >= 0 ? trackmodes::instrumentTracksOf (grid, gb).front() : -1;
                check ("clip-launch: two instrument tracks", ta >= 0 && tb >= 0);
                if (ta < 0 || tb < 0)
                    return result;
                const auto slot = [&] (int track, int scene, std::vector<Note> notes) {
                    Pattern p;
                    p.name = "slot";
                    p.notes = std::move (notes);
                    p.lengthTicks = bar;
                    grid.patterns.push_back (std::move (p));
                    Clip k;
                    k.kind = ClipKind::pattern;
                    k.pattern = (int) grid.patterns.size() - 1;
                    k.length = bar;
                    launcher::setClip (grid, track, scene, k);
                    return k.pattern;
                };
                const auto ka = slot (ta, 0, { noteOf (ga, 96, 0, ppq) });
                slot (tb, 0, { noteOf (gb, 40, 0, ppq) });
                const auto kx = slot (ta, 1, { noteOf (gc, 36, 0, ppq) });
                ui.startNewProjectForSnapshot (grid);
                engine.dispatchPendingMessages();
                ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
                engine.dispatchPendingMessages();
                settle (40);
                auto* dv = ui.getDetailViewForSnapshot();
                check ("clip-launch: the detail view is there", dv != nullptr);
                if (dv != nullptr)
                {
                    const auto show = [&] (int track, int scene) {
                        dv->showSelection (track, scene);
                        dv->setPage (DetailView::Page::clip);
                        ui.resized();
                        engine.dispatchPendingMessages();
                        settle (60);
                        engine.dispatchPendingMessages();
                    };
                    show (tb, 0);
                    show (ta, 0);
                    const auto view = roll.notesInViewForTests();
                    check ("1.5 Clip-launch: Bass's clip, then Keys' clip in the Clip page: on Keys' instrument (it kept Bass's: an empty roll)",
                           engine.getSong().currentPattern == ka && engine.getSelectedChannel() == ga && view.second == 1 && view.first == 1, state());
                    if (shots.isNotEmpty())
                    {
                        savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.0f), shots + "-1-cliplaunch-clip-page.png");
                        savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.5f), shots + "-1-cliplaunch-clip-page@150.png");
                    }
                    show (tb, 0);
                    show (ta, 1);
                    check ("... a Keys clip with another channel's notes: on that channel", engine.getSong().currentPattern == kx && engine.getSelectedChannel() == gc, state());
                }
            }
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            engine.dispatchPendingMessages();
            closeModals();
        }

        // --- 3. an empty Song mode: no wrap, no voice ended ------------------------------------------------------------
        {
            struct StandIn final : juce::AudioIODevice
            {
                StandIn() : juce::AudioIODevice ("round190uq", "test") {}
                juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
                juce::StringArray getInputChannelNames() override { return {}; }
                juce::Array<double> getAvailableSampleRates() override { return { 44100.0 }; }
                juce::Array<int> getAvailableBufferSizes() override { return { 256 }; }
                int getDefaultBufferSize() override { return 256; }
                juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
                void close() override {}
                bool isOpen() override { return true; }
                void start (juce::AudioIODeviceCallback*) override {}
                void stop() override {}
                bool isPlaying() override { return true; }
                juce::String getLastError() override { return {}; }
                int getCurrentBufferSizeSamples() override { return 256; }
                double getCurrentSampleRate() override { return 44100.0; }
                int getCurrentBitDepth() override { return 32; }
                juce::BigInteger getActiveOutputChannels() const override
                {
                    juce::BigInteger bits;
                    bits.setRange (0, 2, true);
                    return bits;
                }
                juce::BigInteger getActiveInputChannels() const override { return {}; }
                int getOutputLatencyInSamples() override { return 0; }
                int getInputLatencyInSamples() override { return 0; }
            };
            auto device = std::make_unique<StandIn>();
            // the song: a synth (LYNX's own: full sustain), nothing in the Playlist, Song mode, 120 BPM (a bar = 2 s)
            const auto makeSong = [&] (bool launched, bool arranged) {
                auto s = Song::makeDefault();
                s.playlist.clear();
                for (auto& p : s.patterns)
                    p.notes.clear();
                s.bpm = 120.0;
                auto synth = synthDef ("Pad");
                synth.mixerTrack = 0;
                s.channels.push_back (synth);
                const auto ch = (int) s.channels.size() - 1;
                if (launched) // a 4-bar clip in the grid holding one 4-bar note
                {
                    Pattern p;
                    p.name = "held";
                    p.notes = { noteOf (ch, 60, 0, 4 * s.barTicks()) };
                    p.lengthTicks = 4 * s.barTicks();
                    s.patterns.push_back (std::move (p));
                    Clip k;
                    k.kind = ClipKind::pattern;
                    k.pattern = (int) s.patterns.size() - 1;
                    k.length = 4 * s.barTicks();
                    launcher::setClip (s, 0, 0, k);
                    s.clipGrid->globalQuant = LaunchQuant::none;
                }
                if (arranged) // an empty one-bar pattern clip: the song wraps every bar (FL's loop, unchanged)
                {
                    Clip k;
                    k.kind = ClipKind::pattern;
                    k.pattern = 0;
                    k.track = 5;
                    k.length = s.barTicks();
                    s.playlist.push_back (k);
                }
                s.mode = PlayMode::song;
                return std::make_pair (s, ch);
            };
            struct Run
            {
                float quietest = 0.0f, loudest = 0.0f;
                int quietBlock = -1;
                double position = 0.0, shown = 0.0, songEnd = -1.0;
            };
            // `seconds` of playback; the level of every block from 0.1 s on (the note's attack) and where the transport is
            const auto play = [&] (bool launched, bool arranged, layoutstyle::Style style, double seconds) {
                layoutstyle::setCurrent (style);
                auto [s, ch] = makeSong (launched, arranged);
                AudioEngine e (true, 0, false, true); // (ready to play, no device: driven by hand)
                e.setSong (s);
                e.dispatchPendingMessages();
                e.deviceCallback().audioDeviceAboutToStart (device.get());
                std::vector<float> l (256), r (256);
                juce::AudioIODeviceCallbackContext context;
                float* outs[] = { l.data(), r.data() };
                e.play();
                e.dispatchPendingMessages();
                if (launched)
                {
                    launcher::Command go;
                    go.type = launcher::Command::Type::launch;
                    go.track = 0;
                    go.scene = 0;
                    e.launcherCommand (go);
                }
                else
                    e.sendLiveNote (ch, 60, 0.8f, true); // (a key held on the computer keyboard)
                Run run;
                run.quietest = 1.0e9f;
                const auto blocks = (int) (seconds * 44100.0 / 256.0);
                for (int k = 0; k < blocks; ++k)
                {
                    e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
                    float peak = 0.0f;
                    for (std::size_t i = 0; i < 256; ++i)
                        peak = std::max (peak, std::max (std::abs (l[i]), std::abs (r[i])));
                    if (k * 256 >= (int) (0.1 * 44100.0))
                    {
                        run.loudest = std::max (run.loudest, peak);
                        if (peak < run.quietest)
                        {
                            run.quietest = peak;
                            run.quietBlock = k;
                        }
                    }
                    if (k % 50 == 0)
                        e.dispatchPendingMessages();
                }
                run.position = e.getTransport().positionTicks.load();
                run.shown = e.songPlayheadTicks();
                run.songEnd = e.getTransport().songEnd.load();
                if (! launched)
                    e.sendLiveNote (ch, 60, 0.0f, false);
                e.stop();
                e.dispatchPendingMessages();
                return run;
            };
            const auto describe = [] (const Run& r) {
                return "quietest block " + juce::String (r.quietest, 4) + " at " + juce::String (r.quietBlock * 256.0 / 44100.0, 2) + " s, loudest "
                       + juce::String (r.loudest, 4) + ", position " + juce::String (r.position / (double) ppq, 2) + " beats, shown "
                       + juce::String (r.shown / (double) ppq, 2) + ", song end " + juce::String (r.songEnd);
            };
            const auto beatsShown = [] (const Run& r) { return r.shown / (double) ppq; };
            const auto held = play (false, false, layoutstyle::Style::pattern, 5.0);
            check ("3.1 Pattern layout, empty Song mode, a key held live 5 s (2.5 bars): it sounds on over each bar line (was ended at 2 s)",
                   held.loudest > 0.01f && held.quietest > 0.3f * held.loudest, describe (held));
            check ("... the transport runs on (no wrap); the song position shows FL's empty song looping its bar",
                   held.songEnd == 0.0 && held.position > 9.5 * ppq && beatsShown (held) < 4.0 + 1.0e-6 && beatsShown (held) > 1.0, describe (held));
            const auto clip = play (true, false, layoutstyle::Style::clipLaunch, 5.0);
            check ("3.2 Clip-launch layout, empty Arrangement: a launched clip's 4-bar note sounds on over each bar line (was cut at 2 s)",
                   clip.loudest > 0.01f && clip.quietest > 0.3f * clip.loudest, describe (clip));
            check ("... the position runs on, as Live's empty Arrangement (no loop)", clip.songEnd == 0.0 && beatsShown (clip) > 9.5, describe (clip));
            const auto simple = play (false, false, layoutstyle::Style::simple, 3.0);
            check ("3.3 Simple layout: the same (FL's one looping bar in the display, no voice ended)",
                   simple.quietest > 0.3f * simple.loudest && simple.songEnd == 0.0 && beatsShown (simple) < 4.0 + 1.0e-6, describe (simple));
            // (round 190us: in the Pattern layout; the Clip-launch layout now plays on past the end, as Live: Round190usCheck 2.1)
            const auto looped = play (true, true, layoutstyle::Style::pattern, 3.0);
            check ("3.4 an arranged one-bar song still wraps at its end in the Pattern layout (FL's song loop, unchanged)",
                   looped.songEnd == (double) Song::makeDefault().barTicks() && looped.position < (double) Song::makeDefault().barTicks() + 1.0, describe (looped));
        }

        layoutstyle::setCurrent (wasStyle);
        trackonly::setEnabled (wasTrackOnly);
        simpletracks::dropStripAlways = wasDropStrip;
        closeModals();
        return result;
#endif
    }
