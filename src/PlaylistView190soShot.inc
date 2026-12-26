    // --playlistview190soshot <prefix> [project] (round 190so, 0.1.33 block A3, the Playlist view group): off screen at 100 % and
    // @150, the real app window (1920 x 1080), and the checks behind each item. <prefix>-checks.txt lists them (result=OK /
    // FAIL). An empty prefix writes no picture (--selftest item "playlistview190so", on a song made here). With a project
    // (FL's Thief for the FL | LYNX pairs) the pictures show it; the checks run on the made song either way.
    //   #293 pinned tracks: the band, its rows under the ruler, the rest scrolled under it, the cap, the saved pins
    //   #294 / kainproctor: the Master and return rows at the bottom; M, S, the fader; the grid gives them the room
    //   #295 wide meters: the header column grows (FL's plates keep their width), the value box resets
    //   #294 toolbar: the output meter's numbers; the toolbar's panels stay where they are at 1920 and 1366 px
    //   #343 the second time readout right of the time display, the main one as it was
    //   #305 a double click on the empty workspace shows the Playlist; the card's second line
    //   #312 / FL: plain 1-5 zoom, 7 / 8 / 9 (+ modifiers) pitch and reverse, the marker keys with the extra on
    bool runPlaylistView190soShot (const juce::String& prefix, const juce::String& projectPath = {}, juce::String* selftestResult = nullptr)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto motionBefore = ui::motion::enabled();
        ui::motion::enabled() = false;
        // (the switches this route turns: put back at the end)
        const auto pinnedWas = pinned::enabled, rowsWas = mixerrows::shown, wideWas = widemeter::on, valuesWas = toolbarextras::meterValues,
                   secondaryWas = toolbarextras::secondaryTime, keysWas = markerjump::numberKeys, dblWas = emptyworkspace::doubleClick;
        const auto unitWas = toolbarextras::secondaryUnit;
        juce::StringArray checks;
        bool allOk = true;
        const auto check = [&checks, &allOk] (const juce::String& what, bool ok) {
            checks.add ((ok ? "ok   " : "FAIL ") + what);
            allOk = allOk && ok;
        };
        const auto both = [&prefix] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (prefix.isEmpty())
                return;
            area = area.getIntersection (c.getLocalBounds());
            if (area.isEmpty())
                return;
            savePng (c.createComponentSnapshot (area, true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (area, true, 1.5f), prefix + "-" + name + "@150.png");
        };
        AudioEngine engine (false);
        const auto pump = [&engine] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                engine.dispatchPendingMessages();
#if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#endif
                juce::Thread::sleep (5);
            }
        };
        const auto bar = (std::int64_t) 4 * ppq;

        // --- the made song: 30 tracks with clips, two audio tracks on inserts 1 and 2, a send from 1 to 5 (a return), insert
        // 6 a Live return, 3 markers, an audio clip
        auto made = [&] {
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.bpm = 120.0;
            song.playlistTracks.resize (30);
            for (int t = 0; t < 30; ++t)
                song.playlistTracks[(std::size_t) t].name = "Track " + std::to_string (t + 1);
            song.playlistTracks[3].name = "Lead vocal";
            song.playlistTracks[4].name = "Backing";
            for (int t : { 3, 4 })
            {
                song.playlistTracks[(std::size_t) t].mode = PlaylistTrackMode::audio;
                song.playlistTracks[(std::size_t) t].mixerTrack = t - 2;
            }
            while (song.mixer.size() < 8)
                song.mixer.push_back ({});
            song.mixer[1].name = "Lead vocal";
            song.mixer[2].name = "Backing";
            song.mixer[5].name = "REVERB";
            song.mixer[6].name = "DELAY";
            song.mixer[1].sends.push_back ({ 5, 0.6f });
            song.mixer[6].liveReturn = true;
            for (int t = 0; t < 30; ++t)
            {
                Clip c;
                c.kind = ClipKind::pattern;
                c.pattern = 0;
                c.track = t;
                c.start = (t % 4) * bar;
                c.length = 4 * bar;
                song.playlist.push_back (c);
            }
            Clip audio;
            audio.kind = ClipKind::audio;
            audio.channel = 0;
            audio.track = 3;
            audio.start = 8 * bar;
            audio.length = 4 * bar;
            song.playlist.push_back (audio);
            for (auto [tick, name] : std::vector<std::pair<std::int64_t, const char*>> { { 2 * bar, "Verse" }, { 8 * bar, "Chorus" }, { 16 * bar, "Bridge" } })
            {
                Marker m;
                m.tick = tick;
                m.name = name;
                song.markers().push_back (m);
            }
            return song;
        }();

        lynx::MainComponent ui (engine, false);
        ui.setSize (1920, 1080);
        pump (50);
        const auto openShown = [&] {
            if (projectPath.isNotEmpty())
                ui.openFile (juce::File (projectPath));
            else
                engine.setSong (made);
            pump (100);
            ui.selectTabForSnapshot (2);
            pump (100);
        };
        auto& playlist = ui.getPlaylistForSnapshot();
        auto& workspace = ui.getWorkspaceForSnapshot();

        // ============ checks on the made song ============================================================================
        engine.setSong (made);
        pump (100);
        ui.selectTabForSnapshot (2);
        pump (100);

        // --- #293 pinned tracks ----------------------------------------------------------------------------------------------
        {
            pinned::enabled = true;
            check ("pinned: the track menu has Pin to top, after FL's Move down",
                   [&] {
                       const auto menu = playlist.viewTrackMenuForSnapshot (10);
                       juce::PopupMenu::MenuItemIterator it (menu);
                       juce::String last, beforeLast;
                       while (it.next())
                           if (! it.getItem().isSeparator && it.getItem().text != tr ("Notes...") // (round 190tj: the Notes window's item comes last)
                               && it.getItem().text != tr ("Visual spacer") // (round 190yr, #503: the spacers' submenu, after the pin)
                               && it.getItem().text != tr ("Master and return rows at the bottom of the Playlist (LYNX)")) // (round 192e, #294: after the pin)
                           {
                               beforeLast = last;
                               last = it.getItem().text;
                           }
                       return last == tr ("Pin to top") && beforeLast.startsWith (tr ("Move down").substring (0, 4).removeCharacters ("&"));
                   }());
            engine.editSong ([] (Song& s) { s.playlistTracks[12].pinned = s.playlistTracks[20].pinned = true; });
            pump (50);
            playlist.stepMetersForSnapshot();
            playlist.setScrollYForSnapshot (400);
            pump (50);
            const auto top = playlist.tracksTopForSnapshot();
            const auto band = playlist.pinnedBandForSnapshot();
            check ("pinned: two rows in the band, the band as tall as they are (" + juce::String (band) + " px)", playlist.pinnedRowsForSnapshot() == 2 && band > 20);
            check ("pinned: the pinned tracks sit under the ruler while the view is scrolled", playlist.trackYForSnapshot (12) == top && playlist.trackAtYForSnapshot (top + 3) == 12);
            check ("pinned: the second pinned track right under the first", playlist.trackAtYForSnapshot (playlist.trackYForSnapshot (20) + 3) == 20);
            check ("pinned: a press under the band reaches the scrolled tracks (not a pinned one)", [&] {
                const auto t = playlist.trackAtYForSnapshot (top + band + 4);
                return t != 12 && t != 20 && playlist.trackYForSnapshot (t) <= top + band + 4;
            }());
            check ("pinned: the band never takes more than 40 % of the view", [&] {
                engine.editSong ([] (Song& s) {
                    for (int t = 0; t < 30; t += 2)
                        s.playlistTracks[(std::size_t) t].pinned = true;
                });
                pump (50);
                playlist.stepMetersForSnapshot();
                const auto view = playlist.gridAreaForSnapshot().getHeight();
                const auto ok = playlist.pinnedBandForSnapshot() <= (view + playlist.pinnedBandForSnapshot()) * 2 / 5 + 1 && playlist.pinnedBandForSnapshot() > 0;
                engine.editSong ([] (Song& s) {
                    for (auto& t : s.playlistTracks)
                        t.pinned = false;
                    s.playlistTracks[12].pinned = s.playlistTracks[20].pinned = true;
                });
                pump (50);
                playlist.stepMetersForSnapshot();
                return ok;
            }());
            check ("pinned: saved with the project and read back", [&] {
                juce::String error;
                const auto back = ProjectFile::fromJson (ProjectFile::toJson (engine.getSong()), error);
                return back.has_value() && back->playlistTracks.size() > 20 && back->playlistTracks[12].pinned && back->playlistTracks[20].pinned
                       && ! back->playlistTracks[13].pinned;
            }());
            pinned::enabled = false;
            playlist.refreshViewOptions();
            pump (30);
            check ("pinned: the switch off scrolls every track (the pins stay in the song)", playlist.pinnedBandForSnapshot() == 0 && engine.getSong().playlistTracks[12].pinned);
            pinned::enabled = true;
            playlist.refreshViewOptions();
            playlist.setScrollYForSnapshot (0);
            engine.editSong ([] (Song& s) { s.playlistTracks[12].pinned = s.playlistTracks[20].pinned = false; });
            pump (30);
        }

        // --- #294 + kainproctor: the mixer rows ------------------------------------------------------------------------------
        {
            const auto gridBefore = playlist.gridAreaForSnapshot();
            mixerrows::shown = true;
            playlist.refreshViewOptions();
            pump (50);
            auto* rows = playlist.getMixerRowsForSnapshot();
            check ("mixer rows: the returns (REVERB from a send, DELAY Live's) and the Master last", rows != nullptr && rows->insertsShown() == std::vector<int> ({ 5, 6, 0 }));
            check ("mixer rows: shown at the bottom, the clip tracks' grid shorter by them",
                   rows != nullptr && rows->isVisible() && playlist.gridAreaForSnapshot().getBottom() < gridBefore.getBottom()
                       && rows->getBottom() == playlist.getHeight());
            if (rows != nullptr && rows->isVisible())
            {
                check ("mixer rows: the headers in the track header column", rows->rowArea (0).getX() == 0 && rows->meterArea (0).getRight() <= playlist.headerWidthForSnapshot());
                const auto press = [&] (juce::Point<int> p, bool down) {
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto now = juce::Time::getCurrentTime();
                    const juce::MouseEvent e (source, p.toFloat(), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, rows, rows, now,
                                              p.toFloat(), now, 1, false);
                    down ? rows->mouseDown (e) : rows->mouseUp (e);
                };
                press (rows->muteButton (0).getCentre(), true);
                press (rows->muteButton (0).getCentre(), false);
                check ("mixer rows: M mutes the return", engine.getSong().mixer[5].muted);
                press (rows->muteButton (0).getCentre(), true);
                press (rows->muteButton (0).getCentre(), false);
                press (rows->soloButton (1).getCentre(), true);
                press (rows->soloButton (1).getCentre(), false);
                check ("mixer rows: S solos DELAY alone; the Master has no S", engine.getSong().mixer[6].solo && ! engine.getSong().mixer[5].solo && rows->soloButton (2).isEmpty()
                                                                                    && ! engine.getSong().mixer[5].muted);
                press (rows->soloButton (1).getCentre(), true);
                press (rows->soloButton (1).getCentre(), false);
                const auto f = rows->faderArea (2);
                press ({ f.getX() + f.getWidth() / 2, f.getCentreY() }, true);
                press ({ f.getX() + f.getWidth() / 2, f.getCentreY() }, false);
                pump (30);
                check ("mixer rows: the fader sets the Master's volume", std::abs (engine.getSong().mixer[0].volume - 0.5f) < 0.06f);
                engine.editLevels ([] (Song& s) { s.mixer[0].volume = unityFader; });
            }
            mixerrows::shown = false;
            playlist.refreshViewOptions();
            pump (30);
            check ("mixer rows: off by default, nothing shown when off", ! extras::defaultOn ("playlist.mixerRows") && (rows == nullptr || ! rows->isVisible())
                                                                       && playlist.gridAreaForSnapshot() == gridBefore);
        }

        // --- #295 wide meters ------------------------------------------------------------------------------------------------
        {
            const auto headerBefore = playlist.headerWidthForSnapshot();
            widemeter::on = true;
            playlist.refreshViewOptions();
            playlist.stepMetersForSnapshot();
            pump (30);
            check ("wide meters: the header column grows by the meter's room (FL's plates keep their width): " + juce::String (headerBefore) + " -> "
                       + juce::String (playlist.headerWidthForSnapshot()),
                   playlist.headerWidthForSnapshot() == headerBefore + widemeter::width - 9);
            check ("wide meters: a linked audio track shows one, an unassigned track none", ! playlist.wideMeterWellForSnapshot (3).isEmpty() && playlist.wideMeterWellForSnapshot (10).isEmpty());
            widemeter::on = false;
            playlist.refreshViewOptions();
            playlist.stepMetersForSnapshot();
            pump (30);
            check ("wide meters: off gives FL's width back", playlist.headerWidthForSnapshot() == headerBefore);
        }

        // --- #312 and FL's Playlist digits -----------------------------------------------------------------------------------
        {
            workspace.show (Workspace::Panel::playlist);
            pump (30);
            const auto keyPress = [&] (int code, juce::ModifierKeys mods = {}) { return ui.keyPressed (juce::KeyPress (code, mods, (juce::juce_wchar) code)); };
            // (FL's digits as checked live: with the typing keyboard off; LYNX starts with it on, as FL here)
            const auto typingWas = ui.typingPianoForCheck();
            if (typingWas)
                ui.runActionForSnapshot ("view.typingPiano");
            check ("FL: the typing keyboard is off for these keys", ! ui.typingPianoForCheck());
            playlist.setViewForSnapshot (40.0, 0, 0);
            pump (20);
            const auto zoomBefore = playlist.viewForSnapshot().pixelsPerTick;
            keyPress ('1');
            pump (30);
            check ("FL: a plain 1 zooms the Playlist (typing keyboard off)", playlist.viewForSnapshot().pixelsPerTick != zoomBefore);
            // 7 / Ctrl+7 on a selected audio clip
            const auto audioIndex = (int) engine.getSong().playlist.size() - 1;
            playlist.selectClipsForSnapshot ({ audioIndex });
            keyPress ('8');
            pump (20);
            check ("FL: 8 pitches the selected audio clip up a semitone", engine.getSong().playlist[(std::size_t) audioIndex].pitch == 1.0f);
            keyPress ('7', juce::ModifierKeys (juce::ModifierKeys::ctrlModifier));
            pump (20);
            check ("FL: Ctrl+7 pitches it down (incremental: the first clip one semitone)", engine.getSong().playlist[(std::size_t) audioIndex].pitch == 0.0f);
            keyPress ('9', juce::ModifierKeys (juce::ModifierKeys::shiftModifier));
            pump (20);
            check ("FL: Shift+9 reverses it", engine.getSong().playlist[(std::size_t) audioIndex].reversed);
            playlist.selectClipsForSnapshot ({});
            // #312 extra on: 3 jumps to the third marker
            markerjump::numberKeys = true;
            keyPress ('3');
            pump (30);
            check ("#312 on: 3 jumps to the third time marker (bar 17)", std::abs (engine.getTransport().seekRequest.load() - (double) (16 * bar)) < 1.0
                                                                          || std::abs (engine.getTransport().positionTicks.load() - (double) (16 * bar)) < 1.0);
            const auto zoomNow = playlist.viewForSnapshot().pixelsPerTick;
            keyPress ('2');
            pump (30);
            check ("#312 on: 2 is a marker key, not FL's zoom", playlist.viewForSnapshot().pixelsPerTick == zoomNow);
            // with the typing keyboard on the keys stay the piano's (8 still FL's pitch: before the piano)
            ui.runActionForSnapshot ("view.typingPiano");
            const auto positionNow = engine.getTransport().seekRequest.load();
            keyPress ('1');
            pump (20);
            check ("#312 on, typing keyboard on: 1 is the piano's, no jump", engine.getTransport().seekRequest.load() == positionNow || engine.getTransport().seekRequest.load() < 0.0);
            playlist.selectClipsForSnapshot ({ audioIndex });
            keyPress ('8');
            pump (20);
            check ("FL: 8 pitches the clip with the typing keyboard on too", engine.getSong().playlist[(std::size_t) audioIndex].pitch == 1.0f);
            playlist.selectClipsForSnapshot ({});
            if (ui.typingPianoForCheck() != typingWas)
                ui.runActionForSnapshot ("view.typingPiano");
            markerjump::numberKeys = false;
        }

        // --- #305 the empty workspace ----------------------------------------------------------------------------------------
        {
            for (auto p : { Workspace::Panel::playlist, Workspace::Panel::channelRack, Workspace::Panel::pianoRoll, Workspace::Panel::mixer, Workspace::Panel::browser })
                workspace.hide (p);
            pump (30);
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const auto at = juce::Point<float> ((float) workspace.getWidth() * 0.7f, (float) workspace.getHeight() * 0.8f);
            const juce::MouseEvent e (source, at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &workspace, &workspace, now, at, now,
                                      2, false);
            emptyworkspace::doubleClick = false;
            workspace.mouseDoubleClick (e);
            check ("#305 off: a double click leaves the workspace empty (FL)", ! workspace.isPanelVisible (Workspace::Panel::playlist));
            emptyworkspace::doubleClick = true;
            workspace.mouseDoubleClick (e);
            pump (30);
            check ("#305 on: a double click on the empty workspace shows the Playlist", workspace.isPanelVisible (Workspace::Panel::playlist));
        }

        // --- #294 toolbar numbers and #343 the second readout: the panels stay where they are -------------------------------
        {
            for (const auto width : { 1920, 1366 })
            {
                ui.setSize (width, 1080);
                pump (30);
                ui.resized();
                pump (30);
                auto& out = ui.getOutputForSnapshot();
                const auto outBefore = out.getBounds();
                const auto visibleBefore = out.isVisible();
                // the overflow's contents with the extras off: the second readout must not send a panel there
                const auto panelsBefore = [&] {
                    juce::StringArray shownNow;
                    for (auto* c : ui.getChildren())
                        if (c->isVisible() && c->getY() < ui.getToolbarBoundsForSnapshot().getBottom())
                            shownNow.add (c->getName() + "@" + juce::String (c->getWidth() > 0 ? 1 : 0));
                    return shownNow.size();
                }();
                const auto timeBefore = ui.getTimeDisplayForSnapshot().getBounds();
                toolbarextras::meterValues = true;
                ui.resized();
                pump (20);
                check ("#294 toolbar numbers at " + juce::String (width) + " px: the output meter keeps its place, size and visibility (" + outBefore.toString() + " / "
                           + out.getBounds().toString() + ")",
                       out.getBounds() == outBefore && out.isVisible() == visibleBefore);
                toolbarextras::meterValues = false;
                toolbarextras::secondaryTime = true;
                ui.resized();
                pump (20);
                const auto& second = ui.getSecondaryTimeForSnapshot();
                const auto timeNow = ui.getTimeDisplayForSnapshot().getBounds();
                {
                    int shownNow = 0;
                    for (auto* c : ui.getChildren())
                        if (c->isVisible() && c->getY() < ui.getToolbarBoundsForSnapshot().getBottom() && c != &second)
                            ++shownNow;
                    check ("#343 at " + juce::String (width) + " px: at most the Chord panel goes to the overflow for it (" + juce::String (panelsBefore) + " / "
                               + juce::String (shownNow) + " other parts shown)",
                           shownNow >= panelsBefore - 1);
                }
                if (width == 1920)
                    check ("#343 at 1920 px: the second readout right of the time display, the main display's height and digits as before",
                           second.isVisible() && second.getX() > timeNow.getRight() && timeNow.getHeight() == timeBefore.getHeight());
                else
                {
                    // (coordinator 190so: no silent failure) without room it is in the » menu, as a panel that doesn't fit
                    juce::StringArray texts;
                    const auto overflowMenu = ui.makeToolbarOverflowMenuForSnapshot(); // (kept: the iterator reads it)
                    for (juce::PopupMenu::MenuItemIterator it (overflowMenu); it.next();)
                        texts.add (it.getItem().text);
                    check ("#343 at 1366 px: the second readout shows, or is in the overflow menu (" + juce::String (second.isVisible() ? "shown" : "in the overflow menu") + ")",
                           (second.isVisible() && second.getX() > timeNow.getRight())
                               || (ui.secondaryInOverflowForSnapshot() && texts.contains (tr ("Second time readout (LYNX)"))));
                }
                toolbarextras::secondaryTime = false;
                ui.resized();
                pump (20);
            }
            ui.setSize (1920, 1080);
            pump (20);
        }

        // ============ the pictures ==========================================================================================
        if (prefix.isNotEmpty())
        {
            openShown();
            workspace.show (Workspace::Panel::playlist);
            if (! workspace.isMaximised (Workspace::Panel::playlist))
                workspace.toggleMaximised (Workspace::Panel::playlist);
            pump (100);
            both (ui, ui.getLocalBounds(), "base");
            // the track menu (FL's items, then Pin to top)
            {
                const auto menu = playlist.viewTrackMenuForSnapshot (2);
                juce::StringArray items;
                juce::PopupMenu::MenuItemIterator it (menu);
                while (it.next())
                    items.add (it.getItem().isSeparator ? juce::String ("---") : it.getItem().text);
                juce::File (prefix + "-trackmenu.txt").replaceWithText (items.joinIntoString ("\n") + "\n");
                saveMenus (juce::StringArray { "Playlist track menu" }, std::vector<juce::PopupMenu> { menu }, prefix + "-trackmenu.png");
            }
            // #293: two tracks pinned, the view scrolled
            const auto count = (int) engine.getSong().playlistTracks.size();
            const auto pinA = juce::jmin (16, count - 1), pinB = juce::jmin (17, count - 1);
            engine.editSong ([pinA, pinB] (Song& s) { s.playlistTracks[(std::size_t) pinA].pinned = s.playlistTracks[(std::size_t) pinB].pinned = true; }, false);
            pump (50);
            playlist.stepMetersForSnapshot();
            playlist.setScrollYForSnapshot (300);
            pump (50);
            both (ui, ui.getLocalBounds(), "pinned");
            {
                juce::String error; // (the project with its two pins, for the paint gate with pins on)
                ProjectFile::save (engine.getSong(), juce::File (prefix + "-pinned.lynx"), error);
            }
            engine.editSong ([pinA, pinB] (Song& s) { s.playlistTracks[(std::size_t) pinA].pinned = s.playlistTracks[(std::size_t) pinB].pinned = false; }, false);
            playlist.setScrollYForSnapshot (0);
            pump (50);
            // #294: the mixer rows (the made song's returns when the project has none)
            mixerrows::shown = true;
            playlist.refreshViewOptions();
            pump (50);
            if (auto* rows = playlist.getMixerRowsForSnapshot(); rows != nullptr)
            {
                for (const auto insert : rows->insertsShown())
                    playlist.setHeaderLevelsForSnapshot (insert, insert == 0 ? 0.62f : 0.18f, insert == 0 ? 0.58f : 0.15f, insert == 0 ? 0.81f : 0.22f);
                rows->step (-1.0); // (the rows' peaks from those levels)
                pump (30);
                rows->repaint();
                both (ui, ui.getLocalBounds(), "mixerrows");
                const auto r = rows->getBoundsInParent().translated (playlist.getScreenX() - ui.getScreenX(), playlist.getScreenY() - ui.getScreenY());
                both (ui, r.withTop (r.getY() - 80).withWidth (900), "mixerrows-crop");
            }
            mixerrows::shown = false;
            playlist.refreshViewOptions();
            // #295: wide meters (two tracks linked as audio tracks, one of them tall)
            engine.editSong ([] (Song& s) {
                for (int t : { 1, 2, 3 })
                    if (t < (int) s.playlistTracks.size())
                    {
                        s.playlistTracks[(std::size_t) t].mode = PlaylistTrackMode::audio;
                        s.playlistTracks[(std::size_t) t].mixerTrack = t;
                    }
                if (s.playlistTracks.size() > 2)
                    s.playlistTracks[2].height = 64;
            }, false);
            widemeter::on = true;
            playlist.refreshViewOptions();
            playlist.stepMetersForSnapshot();
            for (int insert : { 1, 2, 3 })
                playlist.setHeaderLevelsForSnapshot (insert, 0.35f + 0.1f * (float) insert, 0.3f + 0.1f * (float) insert, 0.5f + 0.12f * (float) insert);
            pump (50);
            both (ui, ui.getLocalBounds(), "widemeters");
            both (ui, juce::Rectangle<int> (0, 0, 700, 420).translated (playlist.getScreenX() - ui.getScreenX(), playlist.getScreenY() - ui.getScreenY()), "widemeters-crop");
            widemeter::on = false;
            playlist.refreshViewOptions();
            // #294 toolbar numbers and #343 the second readout, at 1920 and 1366
            for (const auto width : { 1920, 1366 })
            {
                ui.setSize (width, 1080);
                toolbarextras::meterValues = true;
                toolbarextras::secondaryTime = true;
                ui.resized();
                ui.getOutputForSnapshot().setSidesForShot (0.62f, 0.55f, false, false);
                pump (50);
                both (ui, ui.getToolbarBoundsForSnapshot(), "toolbar-" + juce::String (width));
                if (ui.secondaryInOverflowForSnapshot()) // (round 190so: the » menu holding it)
                    saveMenus (juce::StringArray { "Toolbar overflow menu" }, std::vector<juce::PopupMenu> { ui.makeToolbarOverflowMenuForSnapshot() },
                               prefix + "-overflow-" + juce::String (width) + ".png");
                toolbarextras::meterValues = toolbarextras::secondaryTime = false;
                ui.resized();
                pump (30);
                both (ui, ui.getToolbarBoundsForSnapshot(), "toolbar-off-" + juce::String (width));
            }
            ui.setSize (1920, 1080);
            pump (30);
            // #305: the empty workspace card
            for (auto p : { Workspace::Panel::playlist, Workspace::Panel::channelRack, Workspace::Panel::pianoRoll, Workspace::Panel::mixer, Workspace::Panel::browser })
                workspace.hide (p);
            pump (50);
            both (ui, ui.getLocalBounds(), "empty");
        }

        pinned::enabled = pinnedWas;
        mixerrows::shown = rowsWas;
        widemeter::on = wideWas;
        toolbarextras::meterValues = valuesWas;
        toolbarextras::secondaryTime = secondaryWas;
        toolbarextras::secondaryUnit = unitWas;
        markerjump::numberKeys = keysWas;
        emptyworkspace::doubleClick = dblWas;
        ui::motion::enabled() = motionBefore;
        checks.add (juce::String ("result=") + (allOk ? "OK" : "FAIL"));
        if (prefix.isNotEmpty())
            juce::File (prefix + "-checks.txt").replaceWithText (checks.joinIntoString ("\n") + "\n");
        if (selftestResult != nullptr)
        {
            juce::StringArray failed;
            for (const auto& c : checks)
                if (c.startsWith ("FAIL"))
                    failed.add (c.substring (5));
            *selftestResult = allOk ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
        }
        return allOk;
    }
