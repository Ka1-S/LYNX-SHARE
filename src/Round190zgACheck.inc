    // Round 190zg sub-round A (0.1.35 UX and layouts part 3: Clip-launch / Live Arrangement / Simple / Start page /
    // toolbar rows). Included in the app class of Main.cpp; --round190zgatest <report> [<shot prefix>] and --selftest
    // "round190zgA". Opens no menu on screen and leaves no modal behind. Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String zgaShots;
    void zgaSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (zgaShots.isEmpty() || c.getWidth() <= 0 || c.getHeight() <= 0)
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (zgaShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190zgACheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zgaShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "round190zgA: skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto layoutBefore = layoutstyle::current();

        // ---- the Clip-launch layout: a new song (File > New) is Live's new set in every view
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            const auto pump = [&] {
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                settle (40);
            };
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
            pump();
            ui.startNewProjectForSnapshot (makeNewProject());
            ui.resetLayoutForStyle();
            pump();
            if (auto* grid = ui.getClipGridForSnapshot())
                syncClipGridMixerForSnapshot (*grid);
            pump();
            const auto& s = offline.getSong();
            juce::StringArray names;
            for (const auto& t : s.playlistTracks)
                names.add (lynx::utf8text::toJuce (t.name));
            log << "new set tracks: " << names.joinIntoString (" | ") << " (" << (int) s.playlistTracks.size() << " in the song)\n";
            // 572c2e / 3124e0: Live's new set, the same tracks in the grid and the Arrangement
            int typed = 0;
            for (const auto& t : s.playlistTracks)
                typed += t.mode != PlaylistTrackMode::unassigned ? 1 : 0;
            check ("572c2e the new set has Live's 4 tracks (1 MIDI, 2 MIDI, 3 Audio, 4 Audio)", typed == 4 && names.size() >= 4 && names[0] == "1 MIDI"
                                                                                                  && names[3] == "4 Audio", names.joinIntoString (","));
            auto& pl = ui.getPlaylistForSnapshot();
            ui.setClipGridView (PlaylistArea::GridView::song);
            pump();
            check ("572c2e the Arrangement shows the set's 4 tracks, no extra empty rows", pl.numTracksForSnapshot() == 4, juce::String (pl.numTracksForSnapshot()));
            check ("7baa59 the Clip-launch Arrangement uses Live's headers", pl.liveHeaders());
            // 83dd16: every Live header has its meter (MIDI tracks too, as Live's): the insert each one meters
            const auto m0 = pl.meteredInsertForCheck (0), m2 = pl.meteredInsertForCheck (2);
            check ("83dd16 a MIDI track's header meters its mixer track", m0 > 0, juce::String (m0));
            check ("83dd16 an audio track's header meters its mixer track", m2 > 0 && m2 != m0, juce::String (m2));
            // a 5th track (a clip below the set) adds its row
            const auto tracksBefore = offline.getSong().playlistTracks.size();
            offline.editSong ([] (Song& song) {
                if (song.playlistTracks.size() < 7)
                    song.playlistTracks.resize (7);
                song.playlistTracks[6].name = "Mine";
            });
            pump();
            check ("572c2e a named track further down is shown with the rows above it", pl.numTracksForSnapshot() == 7, juce::String (pl.numTracksForSnapshot()));
            offline.editSong ([tracksBefore] (Song& song) {
                song.playlistTracks[6].name.clear();
                song.playlistTracks.resize (tracksBefore);
            });
            pump();
            ui.setClipGridView (PlaylistArea::GridView::grid);
            pump();

            // 6660ab / c9b8d2: the Live look's "..." menu has Live's views, no Pattern / Song switch and no Patterns
            {
                juce::StringArray items;
                std::function<void (const juce::PopupMenu&)> walk = [&] (const juce::PopupMenu& m) {
                    for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                    {
                        items.add (it.getItem().text);
                        if (it.getItem().subMenu != nullptr)
                            walk (*it.getItem().subMenu);
                    }
                };
                walk (ui.makeToolbarMoreMenuForSnapshot());
                const auto has = [&] (const juce::String& t) { for (const auto& i : items) if (i.startsWith (t)) return true; return false; };
                check ("6660ab the Live look's more menu has no Pattern / Song switch", ! has (tr ("Pattern mode: plays the current pattern in a loop"))
                                                                                           && ! has (tr ("Song mode: plays the Playlist arrangement")));
                check ("6660ab the Live look's more menu has no Patterns", ! has (tr ("Patterns")));
                check ("6660ab the Live look's more menu lists Live's views", has (tr ("Session")) && has (tr ("Arrangement")) && has (tr ("Clip View"))
                                                                                  && has (tr ("Device View")) && ! has ("Channel rack") && ! has ("Piano roll"));
            }
            // b98e4f: a folded Group Track hides its tracks' columns (Live's fold button), unfolded they come back
            if (auto* gridView = ui.getClipGridForSnapshot())
            {
                const auto before = clipGridColumnTracks (*gridView);
                offline.editSong ([] (Song& song) { song.playlistTracks[1].grouped = true; song.playlistTracks[0].collapsed = true; });
                pump();
                const auto folded = clipGridColumnTracks (*gridView);
                offline.editSong ([] (Song& song) { song.playlistTracks[0].collapsed = false; });
                pump();
                const auto open = clipGridColumnTracks (*gridView);
                offline.editSong ([] (Song& song) {
                    Clip clip;
                    clip.kind = ClipKind::pattern;
                    clip.pattern = 0;
                    clip.length = song.barTicks();
                    launcher::setClip (song, 1, 0, clip);
                });
                pump();
                zgaSnap (*gridView, gridView->getLocalBounds().withHeight (160), "cl-group-slots");
                offline.editSong ([] (Song& song) { song.playlistTracks[1].grouped = false; });
                pump();
                const auto has1 = [] (const std::vector<int>& v) { return std::find (v.begin(), v.end(), 1) != v.end(); };
                check ("b98e4f a folded group hides its tracks' columns", has1 (before) && ! has1 (folded) && has1 (open),
                       juce::String ((int) before.size()) + "/" + juce::String ((int) folded.size()) + "/" + juce::String ((int) open.size()));
            }
            zgaSnap (ui, {}, "cl-new-session");
            ui.setClipGridView (PlaylistArea::GridView::song);
            pump();
            zgaSnap (ui, {}, "cl-new-arrangement");
            ui.setClipGridView (PlaylistArea::GridView::beside);
            pump();
            zgaSnap (ui, {}, "cl-new-both");
        }

        // ---- the Simple layout: a new song
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            const auto pump = [&] {
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                settle (40);
            };
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            ui.setLayoutStyle (layoutstyle::Style::simple);
            pump();
            ui.startNewProjectForSnapshot (makeNewProject());
            ui.resetLayoutForStyle();
            pump();
            zgaSnap (ui, {}, "simple-new");
            {
                juce::StringArray items;
                std::function<void (const juce::PopupMenu&)> walk = [&] (const juce::PopupMenu& m) {
                    for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                    {
                        items.add (it.getItem().text);
                        if (it.getItem().subMenu != nullptr)
                            walk (*it.getItem().subMenu);
                    }
                };
                walk (ui.makeToolbarMoreMenuForSnapshot());
                const auto has = [&] (const juce::String& t) { for (const auto& i : items) if (i.startsWith (t)) return true; return false; };
                check ("c9b8d2 the Simple look's more menu has no Patterns, Pattern / Song, Channel rack or Piano roll",
                       ! has (tr ("Patterns")) && ! has (tr ("Pattern mode: plays the current pattern in a loop")) && ! has (tr ("Channel rack"))
                           && ! has (tr ("Piano roll")) && has (tr ("Mixer")));
            }

            // 9b5d05: Sampler starter kits from FL's installed packs (none without FL), and d811da: the dock's tabs reflow
            if (auto* simple = ui.getSimpleWorkflowForSnapshot())
            {
                simple->addPads();
                pump();
                const auto& s = offline.getSong();
                int track = -1;
                for (int t = 0; t < (int) s.playlistTracks.size() && track < 0; ++t)
                    if (simpletracks::kindOf (s, t) == simpletracks::Kind::pads)
                        track = t;
                auto* dock = simple->dockForSnapshot();
                check ("9b5d05 a Sampler track and its dock", track >= 0 && dock != nullptr);
                if (dock != nullptr && track >= 0)
                {
                    simple->trackSelected (track);
                    pump();
                    const auto kits = dock->starterKitCountForCheck();
                    const auto* library = loopstarterui::sources().library;
                    const auto withFl = library != nullptr && ! library->empty();
                    log << "starter kits: " << kits << (withFl ? " (FL's packs found)" : " (no FL Studio packs here)") << "\n";
                    check ("9b5d05 starter kits only with FL's packs", withFl ? kits > 0 : kits == 0, juce::String (kits));
                    if (kits > 0)
                    {
                        const auto filled = dock->fillStarterKitForCheck (dock->firstStarterKitForCheck());
                        pump();
                        check ("9b5d05 a starter kit fills the pads", filled >= 4 && filled <= simplepads::padCount, juce::String (filled));
                    }
                    // the tabs at the widths of a small window: never cut and never under the right-hand text
                    juce::String detail;
                    bool fit = true, sawIcons = false;
                    const auto height = dock->getHeight() > 0 ? dock->getHeight() : 300;
                    for (const auto w : { 1600, 1280, 1024, 800, 640, 520 })
                    {
                        dock->setSize (w, height);
                        bool icons = false;
                        const auto ok = dock->tabsFitForCheck (icons);
                        fit = fit && ok;
                        sawIcons = sawIcons || icons;
                        detail << w << (ok ? (icons ? ":icons " : ":ok ") : ":CUT ");
                        if (w == 640)
                            zgaSnap (*dock, dock->getLocalBounds().withHeight (60), "simple-dock-640");
                    }
                    check ("d811da the Simple dock's tabs fit from 1600 to 520 px", fit, detail);
                    check ("d811da a 1600 px dock keeps the labelled tabs", [&] { dock->setSize (1600, height); bool i = false; dock->tabsFitForCheck (i); return ! i; }());
                    ui.resized();
                    pump();
                }
            }
        }

        // b98e4f: Live's Group Track slots: a group's header slot holds its tracks' clips of that scene
        {
            Song song = makeNewProject();
            song.playlistTracks.resize (5);
            song.playlistTracks[0].name = "1 Group";
            song.playlistTracks[1].grouped = song.playlistTracks[2].grouped = true;
            Clip clip;
            clip.kind = ClipKind::pattern;
            clip.pattern = 0;
            clip.length = song.barTicks();
            launcher::setClip (song, 1, 0, clip);
            launcher::setClip (song, 3, 1, clip);
            const auto row0 = clipGridGroupSlotMembers (song, 0, 0), row1 = clipGridGroupSlotMembers (song, 0, 1);
            check ("b98e4f a Group Track's slot holds its tracks' clips of the scene", row0 == std::vector<int> { 1 } && row1.empty(),
                   juce::String ((int) row0.size()) + "/" + juce::String ((int) row1.size()));
            check ("b98e4f a track outside a group has no group slot", clipGridGroupSlotMembers (song, 3, 1).empty() && clipGridGroupSlotMembers (song, 1, 0).empty());
        }

        // 122545: at 1280 px (FL's layout, English) the window buttons stay on the bar: the time and tempo displays shrink first
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            // (the default toolbar, whatever an earlier self-test left in the profile; not saved)
            ui.setToolbarLayoutForSnapshot (toolbarlayout::Layout::makeDefault());
            juce::String detail;
            bool kept = true;
            for (const auto w : { 1280, 1366 })
            {
                ui.setSize (w, 800);
                ui.resized();
                settle (30);
                juce::StringArray over;
                bool windowsFolded = false;
                for (auto i : ui.getToolbarOverflowForSnapshot())
                {
                    over.add (toolbarlayout::itemId (i));
                    windowsFolded = windowsFolded || toolbarlayout::groupOf (i) == toolbarlayout::Group::windows;
                }
                kept = kept && ! windowsFolded && ui.checkToolbarItemsForSnapshot().isEmpty();
                detail << w << ": " << (over.isEmpty() ? juce::String ("-") : over.joinIntoString (",")) << "; ";
                if (w == 1280)
                    zgaSnap (ui, ui.getToolbarBoundsForSnapshot(), "toolbar-1280");
            }
            log << "toolbar overflow " << detail << (kept ? "(window buttons kept)" : "(window buttons folded)") << "\n";
            // the contract, whatever the menu bar's width (language, earlier self-tests' text settings): just before the
            // window buttons fold, the time display is already narrower than its full width
            const auto windowsShown = [&ui] {
                for (auto i : ui.getToolbarOverflowForSnapshot())
                    if (toolbarlayout::groupOf (i) == toolbarlayout::Group::windows)
                        return false;
                return true;
            };
            ui.setSize (1920, 800);
            ui.resized();
            const auto fullTime = ui.getTimeDisplayForSnapshot().getWidth();
            int narrowest = -1, timeThere = -1;
            for (int w = 1500; w >= 1000; w -= 2)
            {
                ui.setSize (w, 800);
                ui.resized();
                if (! windowsShown())
                    break;
                narrowest = w;
                timeThere = ui.getTimeDisplayForSnapshot().getWidth();
            }
            log << "toolbar: window buttons down to " << narrowest << " px, time display " << timeThere << " of " << fullTime << " px there\n";
            check ("122545 the time display shrinks before the window buttons fold", narrowest > 0 && timeThere > 0 && timeThere < fullTime,
                   juce::String (narrowest) + " px: " + juce::String (timeThere) + "/" + juce::String (fullTime));
        }

        // 379581: the Start page lists FL's task starters after "New project..." and before the templates
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1280, 800);
            ui.showStartPage();
            settle (60);
            std::function<juce::Component* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Component* {
                if (c.getComponentID() == "startpage.card")
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* f = find (*child))
                        return f;
                return nullptr;
            };
            juce::Component* card = find (ui);
            for (int i = 0; card == nullptr && i < juce::Desktop::getInstance().getNumComponents(); ++i)
                card = find (*juce::Desktop::getInstance().getComponent (i));
            check ("379581 the Start page is shown", card != nullptr);
            if (card != nullptr)
            {
                const auto rows = startpageui::startRowsForSnapshot (*card);
                log << "start rows: " << rows.joinIntoString (" | ") << "\n";
                check ("379581 FL's four task starters after New project", rows.size() >= 5 && rows[1] == tr ("Launch Loop Starter")
                                                                            && rows[2] == tr ("Create a chord progression") && rows[3] == tr ("Remix a song")
                                                                            && rows[4] == tr ("Record Audio"), rows.joinIntoString (","));
                zgaSnap (*card, {}, "startpage");
            }
            ui.closeStartPage();
            settle (40);
        }
        // the card's rows: a task row runs its task, the template rows still open their own template
        {
            startpageui::Host host;
            int ran = -1, opened = -1;
            for (int t = 0; t < 4; ++t)
                host.tasks.push_back ({ "Task " + juce::String (t), "line", [&ran, t] { ran = t; } });
            for (const auto* n : { "Default", "Empty" })
                host.templates.push_back (n);
            host.newFromTemplate = [&opened] (int i) { opened = i; };
            auto card = startpageui::makeCard (host);
            startpageui::clickStartRowForSnapshot (*card, 3);
            check ("379581 a task row runs its task", ran == 2, juce::String (ran));
            startpageui::clickStartRowForSnapshot (*card, 6);
            check ("379581 a template row below the tasks opens its template", opened == 1, juce::String (opened));
        }

        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
