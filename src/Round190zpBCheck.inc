    // Round 190zp sub-round B (0.1.35 UX part 4: Clip-launch in Live's look). Included in the app class of Main.cpp;
    // --round190zpbtest <report> [<shot prefix>] and --selftest "round190zpB". Live's Link Tracks (611380), the Session
    // Overview strip (be0689), the clip grid's track width and its view kept per user (b98e4f). Opens no menu on screen and
    // leaves no modal behind. Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String zpbShots;
    void zpbSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (zpbShots.isEmpty() || c.getWidth() <= 0 || c.getHeight() <= 0)
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area.getIntersection (c.getLocalBounds()), true, scale);
            const juce::File file (zpbShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    // the item whose text starts with `text` (submenus searched too); nullptr: none
    static const juce::PopupMenu::Item* zpbFindItem (const juce::PopupMenu& menu, const juce::String& text)
    {
        for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            if (const auto& item = it.getItem(); item.text.upToFirstOccurrenceOf ("\t", false, false).trim() == text)
                return &item;
        return nullptr;
    }

    juce::String round190zpBCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zpbShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        // ---- the .lynx field and the copies for older releases (no window needed)
        {
            auto song = makeNewProject();
            song.playlistTracks.resize (4);
            const auto plain = ProjectFile::toJson (song, false);
            check ("611380 a project without links writes no link key", ! plain.contains ("playlistTrackLinks"));
            linktracks::link (song, { 0, 1 });
            const auto linked = ProjectFile::toJson (song, false);
            juce::String error;
            const auto back = ProjectFile::fromJson (linked, error);
            check ("611380 links saved and read back", linked.contains ("playlistTrackLinks") && back.has_value() && linktracks::isLinked (*back, 1)
                                                       && ! linktracks::isLinked (*back, 2), error);
            check ("611380 write -> read -> write is byte-identical", back.has_value() && ProjectFile::toJson (*back, false) == linked);
            linktracks::unlink (song, { 0, 1 });
            check ("611380 unlinked again: the same bytes as before the link", ProjectFile::toJson (song, false) == plain);
            linktracks::link (song, { 0, 1 });
            const auto copy = olderlynx::forRelease (song, "0.1.33");
            bool lineSaid = false;
            for (const auto& l : copy.lost)
                lineSaid = lineSaid || juce::String (l.text).contains ("linked track(s)");
            check ("611380 a copy for 0.1.33 leaves the links out, with a line", copy.ok && ! copy.json.contains ("playlistTrackLinks") && lineSaid);
        }
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "round190zpB: window part skipped on this platform (the check pumps the message queue)\n";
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
        const auto overviewBefore = clipGridOverviewShown();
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
            auto& pl = ui.getPlaylistForSnapshot();
            ui.setClipGridView (PlaylistArea::GridView::song);
            pump();

            // ---- 611380: Live's Link Tracks in the Arrangement's header menu
            pl.selectTracksForSnapshot ({ 0, 1 });
            {
                const auto menu = pl.getTrackMenuForSnapshot (0);
                const auto* link = zpbFindItem (menu, tr ("Link Tracks"));
                const auto* unlink = zpbFindItem (menu, tr ("Unlink Track(s)"));
                check ("611380 the header menu has Link Tracks (enabled with 2 tracks) and Unlink Track(s) (greyed)",
                       link != nullptr && unlink != nullptr && link->isEnabled && ! unlink->isEnabled);
                if (link != nullptr && link->action)
                    link->action();
                pump();
            }
            const auto& song = offline.getSong();
            check ("611380 Link Tracks links the two selected tracks", linktracks::isLinked (song, 0) && linktracks::isLinked (song, 1)
                                                                       && ! linktracks::isLinked (song, 2));
            {
                const auto menu = pl.getTrackMenuForSnapshot (0);
                const auto* unlink = zpbFindItem (menu, tr ("Unlink Track(s)"));
                check ("611380 Unlink Track(s) is enabled on a linked track", unlink != nullptr && unlink->isEnabled);
            }
            check ("611380 the link mark on the linked headers only", ! pl.liveLinkMarkBox (0, { 0.0f, 0.0f, 120.0f, 40.0f }, 0, 40).isEmpty()
                                                                     && pl.liveLinkMarkBox (2, { 0.0f, 0.0f, 120.0f, 40.0f }, 2, 40).isEmpty());
            // the shared time selection (lv06): a drag over track 0 covers track 1 too
            {
                const auto y = pl.trackYForSnapshot (0) + 4;
                pl.drawRangeForSnapshot ({ 500, y }, { 800, y });
                const auto& range = offline.getSong().trackRange;
                check ("611380 a time selection on a linked track covers the linked track", range.covers (0) && range.covers (1) && ! range.covers (2),
                       juce::String (range.tracks.size()));
                pl.setTrackRangeForSnapshot ({});
            }
            // linked clip edits: a clip with a twin on the linked track (same start and end) is selected and moved with it
            {
                offline.editSong ([] (Song& s) {
                    for (int t = 0; t < 3; ++t)
                    {
                        Clip c;
                        c.track = t;
                        c.start = 4 * s.barTicks();
                        c.length = 2 * s.barTicks();
                        c.kind = ClipKind::pattern;
                        c.pattern = 0;
                        s.playlist.push_back (c);
                    }
                });
                pump();
                int first = -1;
                for (int i = 0; i < (int) offline.getSong().playlist.size(); ++i)
                    if (offline.getSong().playlist[(std::size_t) i].track == 0)
                        first = i;
                pl.selectClipsForSnapshot ({ first });
                check ("611380 selecting a clip on a linked track selects its twin, not the unlinked track's", pl.clipSelectionForSnapshot().size() == 2,
                       juce::String ((int) pl.clipSelectionForSnapshot().size()));
                pl.selectClipsForSnapshot ({});
            }
            zpbSnap (pl, { 0, 0, 900, juce::jmin (pl.getHeight(), 360) }, "linked-arrangement");
            // eb7033: the Clip View of a MIDI clip (its tool row, read in the shots per language)
            if (auto* detail = ui.getDetailViewForSnapshot())
            {
                for (int i = 0; i < (int) offline.getSong().playlist.size(); ++i)
                    if (offline.getSong().playlist[(std::size_t) i].track == 0)
                    {
                        detail->showArrangementClip (i);
                        break;
                    }
                ui.setVisible (true); // (the Clip page docks its editors only while every parent is visible)
                detail->setPage (DetailView::Page::clip);
                pump();
                if (detail->isVisible() && detail->getWidth() > 0)
                    zpbSnap (*detail, {}, "clipview");
                // d75dfc: Live's Envelopes tab: the Device chooser (the instrument, the effects, Mixer), the Control chooser
                detail->setClipTab (true);
                pump();
                const auto devices = detail->envelopeChooserItemsForCheck (true), controls = detail->envelopeChooserItemsForCheck (false);
                log << "envelope devices: " << devices.joinIntoString (" | ") << "; controls: " << controls.joinIntoString (" | ") << "\n";
                check ("d75dfc the Envelopes tab shows Live's Device and Control choosers, the Mixer last", detail->envelopeChoosersShownForCheck()
                                                                                                             && devices.size() >= 2 && devices[devices.size() - 1] == tr ("Mixer")
                                                                                                             && controls.size() >= 2,
                       devices.joinIntoString (","));
                check ("d75dfc a Control pick shows that control's events", detail->pickEnvelopeControlForCheck (devices.size() - 1, 1));
                pump();
                if (detail->isVisible() && detail->getWidth() > 0)
                    zpbSnap (*detail, {}, "envelopes");
                detail->setClipTab (false);
                detail->setPage (DetailView::Page::devices);
            }

            // the Pattern layout ignores the links (no menu items)
            {
                layoutstyle::setCurrent (layoutstyle::Style::pattern);
                ui.setLayoutStyle (layoutstyle::Style::pattern);
                pump();
                const auto menu = pl.getTrackMenuForSnapshot (0);
                check ("611380 the Pattern layout's track menu has no Link Tracks", zpbFindItem (menu, tr ("Link Tracks")) == nullptr);
                layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
                ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
                pump();
            }

            // ---- be0689: View › Overview (Ctrl+Alt+O), the Arrangement's strip above the Session
            check ("be0689 Ctrl+Alt+O is Live's Overview in Clip-launch only",
                   livekeys::commandFor (keys::Chord { 'O', (std::uint8_t) (keys::ctrl | keys::alt) }, layoutstyle::Style::clipLaunch) == livekeys::Command::overview
                       && livekeys::commandFor (keys::Chord { 'O', (std::uint8_t) (keys::ctrl | keys::alt) }, layoutstyle::Style::pattern) == livekeys::Command::none);
            clipGridOverviewShown() = false;
            ui.setClipGridView (PlaylistArea::GridView::grid);
            pump();
            auto& area = ui.playlistAreaForCheck();
            auto* grid = ui.getClipGridForSnapshot();
            const auto gridTop = grid != nullptr ? grid->getY() : -1;
            check ("be0689 off by default: no strip in the Session", area.sessionOverviewForCheck() == nullptr || ! area.sessionOverviewForCheck()->isVisible());
            {
                const auto names = ui.getMenuNamesForSnapshot();
                const auto view = names.indexOf (tr ("View"));
                const auto menu = ui.getMenuForSnapshot (view);
                const auto* item = zpbFindItem (menu, tr ("Overview"));
                check ("be0689 the View menu has Overview with Live's key, not ticked", item != nullptr && ! item->isTicked && item->text.contains ("Ctrl+Alt+O"),
                       item != nullptr ? item->text : juce::String ("none"));
                if (item != nullptr && item->action)
                    item->action();
                pump();
            }
            auto* strip = area.sessionOverviewForCheck();
            check ("be0689 Overview on: the strip shows above the grid, 16 px", strip != nullptr && strip->isVisible() && strip->getHeight() == SessionOverviewStrip::height
                                                                                  && grid != nullptr && grid->getY() == gridTop + SessionOverviewStrip::height,
                   strip != nullptr ? strip->getBounds().toString() : juce::String ("none"));
            if (strip != nullptr)
            {
                strip->sync();
                const auto before = strip->repaintsForCheck();
                strip->sync();
                strip->sync();
                check ("be0689 nothing changed: the strip is not repainted", strip->repaintsForCheck() == before);
                offline.editSong ([] (Song& s) {
                    Clip c;
                    c.track = 2;
                    c.start = 12 * s.barTicks();
                    c.length = s.barTicks();
                    s.playlist.push_back (c);
                });
                strip->sync();
                check ("be0689 a song edit repaints the strip once", strip->repaintsForCheck() == before + 1);
                zpbSnap (ui, area.getBounds().withHeight (juce::jmin (area.getHeight(), 260)), "session-overview");
            }
            ui.setClipGridView (PlaylistArea::GridView::beside);
            pump();
            check ("be0689 only in the Session-only view (Both: the Arrangement has its own strip)", strip == nullptr || ! strip->isVisible());
            clipGridOverviewShown() = false;
            ui.setClipGridView (PlaylistArea::GridView::grid);
            pump();

            // ---- 287434: Live's Split Stereo Pan Mode (the pan knob's menu, two L / R boxes, the matrix, the file field)
            if (grid != nullptr)
                if (auto* mixer = clipGridMixer (*grid))
                {
                    syncClipGridMixerForSnapshot (*grid);
                    pump();
                    using P = SessionMixerComponent::Part;
                    const SessionMixerComponent::Hit pan { 2, P::pan, 0 }; // ("3 Audio", a stereo audio track)
                    const auto panMenu = mixer->panMenu (pan); // (kept: the item points into it)
                    const auto* toSplit = zpbFindItem (panMenu, tr ("Select Split Stereo Pan Mode"));
                    check ("287434 the pan menu starts with Live's Select Split Stereo Pan Mode", toSplit != nullptr && toSplit->isEnabled);
                    if (toSplit != nullptr && toSplit->action)
                        toSplit->action();
                    pump();
                    const auto insert = offline.getSong().playlistTracks.size() > 2 ? offline.getSong().playlistTracks[2].mixerTrack : -1;
                    const auto on = insert > 0 && insert < (int) offline.getSong().mixer.size() && offline.getSong().mixer[(std::size_t) insert].splitPan;
                    check ("287434 Split mode: two boxes at 50L / 50R, the knob's menu says Select Stereo Pan Mode",
                           on && mixer->splitPanForCheck (2) && ! mixer->panBoxForCheck (2, 0).isEmpty() && ! mixer->panBoxForCheck (2, 1).isEmpty()
                               && mixer->panBoxForCheck (2, 1).getY() > mixer->panBoxForCheck (2, 0).getY()
                               && zpbFindItem (mixer->panMenu (pan), tr ("Select Stereo Pan Mode")) != nullptr,
                           juce::String (insert));
                    if (on)
                    {
                        offline.editSong ([insert] (Song& s) { s.mixer[(std::size_t) insert].panLeft = -0.84f; });
                        pump();
                        zpbSnap (*mixer, mixer->panBoxForCheck (2, 0).getUnion (mixer->panBoxForCheck (2, 1)).expanded (60, 70), "split-pan");
                        check ("287434 Live's value text (42L)", sessionmixer::splitPanText (-0.84f) == "42L" && sessionmixer::splitPanText (1.0f) == "50R"
                                                                      && sessionmixer::splitPanText (0.0f) == "C");
                        const auto copy = olderlynx::forRelease (offline.getSong(), "0.1.33");
                        check ("287434 a copy for 0.1.33 leaves Split mode out", copy.ok && ! copy.json.contains ("splitPan"));
                        offline.editSong ([insert] (Song& s) { s.mixer[(std::size_t) insert].splitPan = false; });
                        pump();
                    }
                }

            // ---- b98e4f: a track's width (Live's title edge drag) and the grid's view kept per user
            if (grid != nullptr)
            {
                const auto w0 = clipGridTrackWidthForCheck (*grid, 3);
                const auto x1 = clipGridCellForSnapshot (*grid, 0, 1, 0).getX();
                setClipGridTrackWidthForCheck (*grid, 0, 170);
                pump();
                check ("b98e4f a column takes its own width (Live: 95 -> 170 px), the next column moves right",
                       clipGridTrackWidthForCheck (*grid, 0) == 170 && clipGridTrackWidthForCheck (*grid, 3) == w0
                           && clipGridCellForSnapshot (*grid, 0, 1, 0).getX() > x1,
                       juce::String (clipGridTrackWidthForCheck (*grid, 0)) + ", next x " + juce::String (clipGridCellForSnapshot (*grid, 0, 1, 0).getX()));
                setClipGridTrackWidthForCheck (*grid, 1, 5);
                check ("b98e4f the width keeps its limits (no narrower than the default)", clipGridTrackWidthForCheck (*grid, 1) == w0);
                const auto state = clipGridViewState (*grid);
                setClipGridViewState (*grid, {});
                check ("b98e4f a project without a saved view: default widths", clipGridTrackWidthForCheck (*grid, 0) == w0);
                setClipGridViewState (*grid, state);
                check ("b98e4f the saved view brings the width back", clipGridTrackWidthForCheck (*grid, 0) == 170);
                const auto json = juce::JSON::toString (state, true);
                check ("b98e4f the view is { scrollX, scrollY, widths } (project-views.json, not the .lynx)",
                       json.contains ("scrollX") && json.contains ("widths") && ! ProjectFile::toJson (offline.getSong(), false).contains ("widths"));
                syncClipGridMixerForSnapshot (*grid);
                pump();
                zpbSnap (*grid, { 0, 0, juce::jmin (grid->getWidth(), 900), grid->getHeight() }, "session-wide-column");
                setClipGridViewState (*grid, {});
            }
        }
        // ---- 20e675: BandLab's Sampler starter kits as New project templates (Simple layout; none without FL's packs)
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            ui.setLayoutStyle (layoutstyle::Style::simple);
            settle (60);
            const auto kits = starterKitTemplates ? starterKitTemplates() : std::vector<std::pair<std::string, juce::String>>();
            const auto* library = loopstarterui::sources().library;
            const auto withFl = library != nullptr && ! library->empty();
            log << "starter kit templates: " << (int) kits.size() << (withFl ? " (FL's packs found)" : " (no FL Studio packs here)") << "\n";
            check ("20e675 the New project window lists the starter kits only with FL's packs", withFl ? ! kits.empty() : kits.empty());
            if (! kits.empty())
                if (auto* simple = ui.getSimpleWorkflowForSnapshot())
                {
                    const auto added = simple->addStarterKit (kits.front().first);
                    settle (60);
                    int pads = 0;
                    for (int t = 0; t < (int) offline.getSong().playlistTracks.size(); ++t)
                        pads += simpletracks::kindOf (offline.getSong(), t) == simpletracks::Kind::pads ? 1 : 0;
                    check ("20e675 a starter kit template adds a Sampler track with the kit", added && pads == 1);
                }
        }
        // ---- 1ef910: Live's Browser parts in the Clip-launch layout (Results bar, user labels, columns, Tags row, item menu)
        {
            const juce::ScopedValueSetter<bool> noPrefs (BrowserComponent::readPrefs, false);
            const juce::ScopedValueSetter<bool> noRename (BrowserComponent::labelRenameSkipped, true);
            const auto library = PluginHost::settingsFolder().getChildFile ("zpb-browser").getChildFile ("My Samples");
            for (const auto* name : { "Kick Hard.wav", "Kick Soft.wav", "Snare Tight.wav" })
                if (const auto f = library.getChildFile (name); ! f.existsAsFile())
                {
                    library.createDirectory();
                    writeWaveDemo (f, 120.0);
                }
            const auto foldersFile = PluginHost::settingsFolder().getChildFile ("browser-folders.txt");
            const auto foldersBefore = foldersFile.existsAsFile() ? std::optional<juce::String> (foldersFile.loadFileAsString()) : std::nullopt;
            foldersFile.replaceWithText (library.getFullPathName());
            const auto stateBefore = BrowserComponent::liveState();
            const auto tagsBefore = BrowserComponent::tagStore();
            BrowserComponent::liveState() = {};
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            {
                AudioEngine offline (false);
                BrowserComponent browser (offline);
                browser.setSize (330, 740);
                browser.setLiveLayout (true);
                browserplaces::Entry samples;
                samples.category = browserplaces::Category::samples;
                browser.showLiveEntry (samples);
                browser.setSearchForSnapshot ("Kick");
                browser.resized();
                check ("1ef910 a search shows Live's Results bar (Clear, Add Label)", ! browser.liveResultsBarForCheck().isEmpty());
                browser.addLiveLabelFromSearch();
                const auto& labels = BrowserComponent::liveState().labels;
                check ("1ef910 Add Label keeps the search as a user label named after it", labels.size() == 1 && labels[0].name == "Kick" && labels[0].query == "Kick"
                                                                                         && labels[0].category == (int) browserplaces::Category::samples);
                zpbSnap (browser, {}, "browser-results");
                browser.setSearchForSnapshot ({});
                browser.resized();
                check ("1ef910 no search: no Results bar", browser.liveResultsBarForCheck().isEmpty());
                browser.showLiveLabel (0);
                check ("1ef910 a click on the label shows its search again", browser.activeLiveLabel() == 0 && ! browser.liveResultsBarForCheck().isEmpty());
                {
                    const auto menu = browser.liveLabelMenu (0);
                    check ("1ef910 the label's menu: Rename, Remove from Sidebar, Default Icon and the icon grid",
                           zpbFindItem (menu, tr ("Rename")) != nullptr && zpbFindItem (menu, tr ("Remove from Sidebar")) != nullptr
                               && zpbFindItem (menu, tr ("Default Icon")) != nullptr && menu.getNumItems() >= 12);
                }
                {
                    const auto menu = browser.liveColumnsMenu();
                    const auto* ext = zpbFindItem (menu, tr ("Show File Extensions"));
                    check ("1ef910 the columns menu (Date Modified, Size, Type, Rank greyed, Place, Hide All, Show File Extensions on)",
                           zpbFindItem (menu, tr ("Date Modified")) != nullptr && zpbFindItem (menu, tr ("Place")) != nullptr
                               && zpbFindItem (menu, tr ("Rank")) != nullptr && ! zpbFindItem (menu, tr ("Rank"))->isEnabled && ext != nullptr && ext->isTicked);
                }
                BrowserComponent::liveState().columns.dateModified = BrowserComponent::liveState().columns.size = true;
                BrowserComponent::liveStateChanged();
                check ("1ef910 two extra columns", BrowserComponent::liveColumnSlots().size() == 2);
                {
                    // the lead's review: Name keeps min (55 %, 130 px); the columns that don't fit go from the right (Size here)
                    const auto narrow = BrowserComponent::liveColumnCells (290), wide = BrowserComponent::liveColumnCells (600);
                    check ("1ef910 Name keeps its minimum: a narrow list shows Date Modified only, a wide one both",
                           narrow.size() == 1 && narrow[0].id == 0 && narrow[0].x >= 39 + BrowserComponent::liveNameMinimum (290)
                               && wide.size() == 2 && wide[0].id == 0 && wide[1].id == 1,
                           juce::String ((int) narrow.size()) + "/" + juce::String ((int) wide.size()));
                    const auto f = theme::font (theme::type::small);
                    const auto hard = theme::fitMiddle ("Attack Kick Hard 01.wav", f, 70.0f), soft = theme::fitMiddle ("Attack Kick Soft 02.wav", f, 70.0f);
                    check ("1ef910 a cut name keeps its end: two rows never read the same", hard != soft && hard.endsWith ("wav"), hard + " | " + soft);
                }
                const auto kick = library.getChildFile ("Kick Hard.wav");
                browser.locateFile (kick);
                const auto assigned = browser.assignLiveTag ("Punchy");
                const auto chips = browser.liveTagChipsForCheck();
                check ("1ef910 the Tags row: Add... assigns a tag to the selected sample, its chip shows",
                       assigned && BrowserComponent::tagStore().has (kick.getFullPathName().toStdString(), "Punchy") && chips.contains ("Punchy"),
                       chips.joinIntoString (","));
                {
                    const auto menu = browser.buildFileMenu (kick);
                    check ("1ef910 the item menu starts with Show in Places, Show in Explorer, Show Similar Files",
                           zpbFindItem (menu, tr ("Show in Places")) != nullptr && zpbFindItem (menu, tr ("Show in Explorer")) != nullptr
                               && zpbFindItem (menu, tr ("Show Similar Files")) != nullptr);
                }
                zpbSnap (browser, {}, "browser-columns-narrow"); // (the default 330 px panel: Name keeps its room, no column fits)
                browser.setSize (560, 740);
                zpbSnap (browser, {}, "browser-columns-tags");
                browser.setSize (330, 740);
                browser.removeLiveLabel (0);
                check ("1ef910 Remove from Sidebar", BrowserComponent::liveState().labels.empty());
                browser.setLiveLayout (false);
                {
                    const auto menu = browser.buildFileMenu (kick);
                    check ("1ef910 the FL look keeps FL's item menu", zpbFindItem (menu, tr ("Show in Places")) == nullptr);
                }
            }
            BrowserComponent::liveState() = stateBefore;
            BrowserComponent::tagStore() = tagsBefore;
            if (foldersBefore.has_value())
                foldersFile.replaceWithText (*foldersBefore);
            else
                foldersFile.deleteFile();
        }
        clipGridOverviewShown() = overviewBefore;
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
