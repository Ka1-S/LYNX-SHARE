    // Round 190tr (0.1.33): #300's menu editor (Customize › Menus: hide / show, move, separators, colours, reset per menu and
    // all; saved per user; hidden items still run from the command palette and their shortcuts) and #349's defaults for clip
    // fades and crossfades (Settings › Project, LYNX; every switch off = today's clips, FL-exact). Through the real main
    // window, Customize page and Playlist, off screen; no window is opened. Included in the app class of Main.cpp;
    // --round190trtest <report> [<shot prefix>] and --selftest "round190tr". The user's menus and fade settings are put back.
    juce::String round190trCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const auto storeBefore = menuui::store();
        const auto fadesBefore = fadedefaults::current();
        menuui::store() = {};
        fadedefaults::current() = {};

        const auto plain = [] (juce::String t) {
            return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)).trim(); // (a mnemonic's mark)
        };
        const auto rows = [&plain] (const juce::PopupMenu& menu) {
            juce::StringArray out;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                const auto& item = it.getItem();
                out.add (item.isSeparator ? juce::String ("-") : item.isSectionHeader ? "#" + plain (item.text) : plain (item.text));
            }
            return out;
        };
        const auto find = [&plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (plain (it.getItem().text) == text || plain (it.getItem().text).startsWith (text + " ("))
                    return &it.getItem();
            return nullptr;
        };
        const auto both = [&shots] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (shots.isEmpty())
                return;
            area = area.getIntersection (c.getLocalBounds());
            if (area.isEmpty())
                return;
            savePng (c.createComponentSnapshot (area, true, 1.0f), shots + "-" + name + ".png");
            savePng (c.createComponentSnapshot (area, true, 1.5f), shots + "-" + name + "@150.png");
        };
        const auto shootMenu = [&shots] (const juce::String& title, const juce::PopupMenu& menu, const juce::String& name) {
            if (shots.isEmpty())
                return;
            for (const auto scale : { 1.0f, 1.5f })
            {
                lynx::shot::scaleOverride() = scale;
                saveMenus (juce::StringArray { title }, std::vector<juce::PopupMenu> { menu }, shots + "-" + name + (scale > 1.0f ? "@150.png" : ".png"));
            }
            lynx::shot::scaleOverride() = 0.0f;
        };

        // ---- the test sound and song: an audio clip with fades on track 1, a pattern clip on track 2 (120 BPM)
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190tr-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
        folder.createDirectory();
        const auto wav = folder.getChildFile ("tone 190tr.wav");
        check ("the test sound is written", writeSine190sr (wav, 220.0, 0.5f, 10.0));
        const auto madeSong = [&wav] {
            auto s = fadedClipSong190sr (wav);
            Clip p;
            p.kind = ClipKind::pattern;
            p.pattern = 0;
            p.track = 1;
            p.start = 0;
            p.length = 4 * ppq;
            s.playlist.push_back (p);
            return s;
        };

        // ===== #300: the menu editor =====================================================================================
        {
            AudioEngine offline (false);
            offline.setSong (madeSong());
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            const auto pump = [&offline] (int ms) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                    offline.dispatchPendingMessages();
#if JUCE_LINUX || JUCE_WINDOWS
                    for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#endif
                    juce::Thread::sleep (3);
                }
            };
            pump (60);
            const auto names = ui.getMenuNamesForSnapshot();
            const auto optionsAt = names.indexOf (tr ("Options")), fileAt = names.indexOf (tr ("File"));
            check ("the menu bar has File and Options", optionsAt >= 0 && fileAt >= 0, names.joinIntoString (" | "));

            // nothing edited: every menu exactly as LYNX builds it, and the filter does not touch it
            {
                bool same = true;
                juce::String which;
                for (int i = 0; i < names.size(); ++i)
                    if (rows (ui.getMenuForSnapshot (i)) != rows (ui.barMenuForCheck (i, names[i])))
                    {
                        same = false;
                        which << names[i] << " ";
                    }
                check ("no edits: every main menu is LYNX's own (FL's items, FL's order)", same, which);
                check ("no edits: the store is empty and nothing is saved", menuui::store().isEmpty() && menuui::store().toString() == "lynx-menus 1\n");
            }

            toolbar::CustomizePanel panel (ui.customizeHostForSnapshot(), 3);
            panel.setSize (panel.getWidth(), juce::jmin (panel.getHeight(), 760));
            auto* page = panel.menusPage();
            check ("Customize has a Menus tab (the fourth)", page != nullptr && toolbar::CustomizePanel::tabCount == 4 && panel.currentTab() == 3);
            if (page == nullptr)
                return result;
            page->showMenu ("Options");
            pump (20);
            const auto ids = page->menuIds();
            check ("the menu box lists the main menus, the context menus and their submenus",
                   ids.contains ("File") && ids.contains ("Help") && ids.contains ("Playlist track") && ids.contains ("Playlist clip")
                       && ids.contains ("Playlist audio clip") && ids.contains ("Channel Rack channel") && ids.contains ("Mixer insert") && ids.contains ("Piano Roll")
                       && ids.contains ("Piano Roll > Edit"),
                   juce::String (ids.size()) + " menus");
            const auto rowOf = [page] (const std::string& key) {
                for (int i = 0; i < page->rowCount(); ++i)
                    if (page->row (i).key == key)
                        return i;
                return -1;
            };
            const auto optionsBuilt = rows (ui.barMenuForCheck (optionsAt, names[optionsAt]));
            check ("the page lists the Options menu as built", page->rowCount() == optionsBuilt.size() && rowOf ("Metronome") >= 0,
                   juce::String (page->rowCount()) + " / " + juce::String (optionsBuilt.size()));
            check ("an item with a value in its text is known without it (\"Metronome volume (...)\")", rowOf ("Metronome volume...") >= 0 || rowOf ("Metronome volume") >= 0);
            if (shots.isNotEmpty())
                both (panel, panel.getLocalBounds(), "customize-menus-options-before");

            // hide Metronome: gone from the menu, still in the palette (it runs from there) and on its shortcut
            const auto metronomeRow = rowOf ("Metronome");
            page->selectRow (metronomeRow);
            page->toggleRow (metronomeRow);
            auto options = ui.getMenuForSnapshot (optionsAt);
            check ("hidden: Metronome is no longer in the Options menu", find (options, tr ("Metronome")) == nullptr && find (options, tr ("Typing keyboard to piano")) != nullptr,
                   rows (options).joinIntoString (" | "));
            check ("hidden: the store has it, keyed by its English text", menuui::store().find ("Options") != nullptr && menuui::store().find ("Options")->find ("Metronome") != nullptr
                                                                             && menuui::store().find ("Options")->find ("Metronome")->hidden);
            {
                const auto items = ui.paletteItemsForCheck();
                const PaletteItem* fromMenu = nullptr;
                const PaletteItem* fromKeys = nullptr;
                for (const auto& p : items)
                {
                    if (p.entry.id == "menu:Options > Metronome")
                        fromMenu = &p;
                    if (p.entry.id == "transport.metronome")
                        fromKeys = &p;
                }
                check ("the hidden item is still in the command palette (its menu path)", fromMenu != nullptr && fromMenu->run != nullptr);
                check ("its key map action is too (its shortcut)", fromKeys != nullptr && fromKeys->run != nullptr);
                const auto before = offline.getTransport().metronome.load();
                if (fromMenu != nullptr && fromMenu->run != nullptr)
                    fromMenu->run();
                pump (20);
                const auto afterMenu = offline.getTransport().metronome.load();
                check ("the hidden item runs from the palette (the metronome switched)", afterMenu != before);
                if (fromKeys != nullptr && fromKeys->run != nullptr)
                    fromKeys->run();
                pump (20);
                check ("and from its shortcut's action (switched back)", offline.getTransport().metronome.load() == before);
                const auto pinned = ui.resolvePaletteEntry ("menu:Options > Metronome");
                check ("a pin of the hidden item still resolves", pinned.run != nullptr);
            }
            // move Typing keyboard to piano to the top, add a separator under it, colour it
            {
                const auto typing = rowOf ("Typing keyboard to piano");
                page->selectRow (typing);
                for (int k = typing; k > 0; --k)
                    page->moveSelected (-1);
                page->addSeparatorAfterSelected();
                page->selectRow (0);
                page->setSelectedColour (1);
                options = ui.getMenuForSnapshot (optionsAt);
                const auto list = rows (options);
                check ("moved: Typing keyboard to piano is the first item", list.size() > 2 && list[0] == tr ("Typing keyboard to piano"), list.joinIntoString (" | "));
                check ("a separator was added under it", list.size() > 2 && list[1] == "-", list.joinIntoString (" | "));
                const auto* first = find (options, tr ("Typing keyboard to piano"));
                check ("coloured: its text is red", first != nullptr && first->colour == menuui::colourOf (1));
                check ("its action is the same item's (it still switches)", first != nullptr && first->action != nullptr);
                check ("the other items keep their order", [&] {
                    juce::StringArray rest, built;
                    for (const auto& t : list)
                        if (t != tr ("Typing keyboard to piano") && t != "-" && ! t.startsWith (tr ("Metronome")))
                            rest.add (t);
                    for (const auto& t : optionsBuilt)
                        if (t != tr ("Typing keyboard to piano") && t != "-" && ! t.startsWith (tr ("Metronome")))
                            built.add (t);
                    return rest == built;
                }());
                if (shots.isNotEmpty())
                {
                    both (panel, panel.getLocalBounds(), "customize-menus-options-edited");
                    shootMenu (tr ("Options"), options, "menu-options-edited");
                    shootMenu (tr ("Options"), ui.barMenuForCheck (optionsAt, names[optionsAt]), "menu-options-lynx");
                }
            }
            // a change of language keeps the edits (keys are English)
            {
                const auto langWas = i18n::current();
                i18n::apply ("de");
                const auto deNames = ui.getMenuNamesForSnapshot();
                const auto de = ui.getMenuForSnapshot (optionsAt);
                check ("in German: Metronome still hidden, Typing keyboard to piano still first",
                       find (de, tr ("Metronome")) == nullptr && rows (de).size() > 0 && rows (de)[0] == tr ("Typing keyboard to piano"), rows (de).joinIntoString (" | "));
                i18n::apply (langWas);
            }
            // persistence: the store written and read back gives the same menus
            {
                const auto file = folder.getChildFile ("menus.txt");
                const auto saved = menuui::store();
                check ("saved to the user's menus file", menuui::saveTo (file) && file.loadFileAsString().contains ("Metronome"));
                check ("nothing of it in the project", offline.getSong().playlist.size() == 2); // (the store is the user's: Song has no field for it)
                menuui::store() = {};
                check ("read back: the same edits", menuui::loadFrom (file) && menuui::store().toString() == saved.toString());
                check ("read back: the same Options menu", rows (ui.getMenuForSnapshot (optionsAt)) == rows (options));
                check ("the settings file is menus.txt in the settings folder", menuui::file().getFileName() == "menus.txt");
            }
            // a submenu and a context menu
            {
                page->showMenu ("Piano Roll > Edit");
                check ("a submenu's items are listed", page->rowCount() > 2, juce::String (page->rowCount()));
                const auto hiddenKey = page->rowCount() > 0 ? page->row (0).key : std::string();
                page->toggleRow (0);
                auto roll = ui.getPianoRollForSnapshot().moreMenuForSnapshot();
                menuui::apply (roll, "Piano Roll");
                const auto* edit = find (roll, tr ("Edit"));
                const auto subRows = edit != nullptr && edit->subMenu != nullptr ? menuui::liveItems (*edit->subMenu) : std::vector<menucustom::Live> {};
                check ("Piano Roll › Edit: its first item hidden in the menu the Piano Roll shows",
                       edit != nullptr && std::none_of (subRows.begin(), subRows.end(), [&] (const auto& l) { return l.key == hiddenKey; }), juce::String (hiddenKey));
                page->showMenu ("Playlist track");
                check ("the Playlist track menu is listed", page->rowCount() > 4, juce::String (page->rowCount()));
                const auto trackKey = page->rowCount() > 1 ? page->row (1).key : std::string();
                page->selectRow (1);
                page->toggleRow (1);
                auto trackMenu = ui.getPlaylistForSnapshot().getTrackMenuForSnapshot (0);
                const auto builtRows = rows (trackMenu);
                menuui::apply (trackMenu, "Playlist track");
                const auto live = menuui::liveItems (trackMenu);
                check ("Playlist track: the hidden item is out of the menu the track header shows",
                       std::none_of (live.begin(), live.end(), [&] (const auto& l) { return l.key == trackKey; }) && (int) live.size() < builtRows.size(),
                       juce::String (trackKey));
                page->showMenu ("Playlist audio clip");
                check ("the audio clip's menu is listed (an audio clip is in the project)", page->rowCount() > 4, juce::String (page->rowCount()));
                page->showMenu ("Playlist clip");
                check ("the pattern clip's menu is listed", page->rowCount() > 4, juce::String (page->rowCount()));
                page->showMenu ("Channel Rack channel");
                check ("the channel menu is listed", page->rowCount() > 4, juce::String (page->rowCount()));
                page->showMenu ("Mixer insert");
                check ("the insert menu is listed", page->rowCount() > 4, juce::String (page->rowCount()));
                if (shots.isNotEmpty())
                {
                    page->showMenu ("Playlist track");
                    page->selectRow (1);
                    both (panel, panel.getLocalBounds(), "customize-menus-track");
                    shootMenu (tr ("Playlist track"), trackMenu, "menu-track-edited");
                }
            }
            // reset this menu / reset all
            {
                page->showMenu ("Options");
                page->resetMenu();
                check ("Reset this menu: Options is LYNX's own again", rows (ui.getMenuForSnapshot (optionsAt)) == optionsBuilt && menuui::store().find ("Options") == nullptr);
                check ("the other menus keep their edits", menuui::store().touches ("Playlist track") && menuui::store().touches ("Piano Roll"));
                page->resetAll();
                check ("Reset all menus: nothing is left", menuui::store().isEmpty());
                bool same = true;
                for (int i = 0; i < names.size(); ++i)
                    same = same && rows (ui.getMenuForSnapshot (i)) == rows (ui.barMenuForCheck (i, names[i]));
                check ("Reset all menus: every main menu is LYNX's own", same);
            }
            // a hidden item does not change what the menu sweep and the palette find: the palette reads the menus as built
            {
                page->showMenu ("File");
                for (int i = 0; i < page->rowCount(); ++i)
                    if (! page->row (i).separator)
                        page->toggleRow (i);
                const auto file = ui.getMenuForSnapshot (fileAt);
                check ("every File item hidden: the File menu is empty", file.getNumItems() == 0, juce::String (file.getNumItems()));
                int fileItems = 0;
                for (const auto& p : ui.paletteItemsForCheck())
                    if (p.entry.id.rfind ("menu:File > ", 0) == 0)
                        ++fileItems;
                check ("and the palette still lists the File menu's items", fileItems > 10, juce::String (fileItems));
                page->resetAll();
            }
            menuBarCheckClose (ui);
        }

        // ===== #349: the defaults for clip fades and crossfades ==========================================================
        {
            using namespace fadedefaults;
            const auto tick10ms = msToTicks (10, 120.0), tick5ms = msToTicks (5, 120.0);
            check ("the defaults: every switch off, 5 ms fade, 10 ms crossfade, S curves; nothing saved",
                   current().isDefault() && ! current().anyOn() && current().fadeMs == 5 && current().crossfadeMs == 10 && current().toString().empty()
                       && current().fadeShape == Shape::sCurve && current().splitCrossfade == SplitCrossfade::none);
            check ("5 ms at 120 BPM is 10 ticks, 10 ms 19", tick5ms == 10 && tick10ms == 19, juce::String (tick5ms) + " / " + juce::String (tick10ms));
            check ("the settings text reads back", Defaults::fromString ("fade=12;fadeShape=1;xfade=40;xfadeShape=2;imported=1;recorded=0;split=1;splitXfade=3").toString()
                                                      == "fade=12;fadeShape=1;xfade=40;xfadeShape=2;imported=1;recorded=0;split=1;splitXfade=3");

            // the Knife through the Playlist with the defaults, then with each choice
            const auto knife = [&] (const Defaults& d) {
                current() = d;
                AudioEngine engine (false);
                engine.setSong (fadedClipSong190sr (wav));
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1400, 500);
                playlist.setVisible (true);
                playlist.setViewForSnapshot (240.0, 0, 0);
                playlist.setToolForSnapshot (EditTool::knife);
                const auto r = playlist.clipBoundsForSnapshot (0);
                const auto x = r.getX() + r.getWidth() * 10 / 16;
                const auto mouse = [&playlist] (juce::Point<int> p) {
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto t = juce::Time::getCurrentTime();
                    return juce::MouseEvent (source, p.toFloat(), juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &playlist, &playlist, t, p.toFloat(), t, 1, false);
                };
                playlist.mouseDown (mouse ({ x, r.getY() + 3 }));
                playlist.mouseDrag (mouse ({ x, r.getBottom() - 3 }));
                playlist.mouseUp (mouse ({ x, r.getBottom() - 3 }));
                std::vector<Clip> clips (engine.getSong().playlist.begin(), engine.getSong().playlist.end());
                std::sort (clips.begin(), clips.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
                current() = {};
                return clips;
            };
            {
                const auto c = knife ({});
                check ("defaults: the Knife's cut is FL's (no fade at the cut, joined seamlessly, the pieces touch)",
                       c.size() == 2 && c[0].fadeIn == ppq && c[0].fadeOut == 0 && c[1].fadeIn == 0 && c[1].fadeOut == ppq && c[0].end() == c[1].start
                           && clipops::declickChoice (c[0], 1) == clipops::declickJoined && clipops::declickChoice (c[1], 0) == clipops::declickJoined);
                // and bit for bit what splitClip gives with no settings (round 190sr's cut)
                auto song = fadedClipSong190sr (wav);
                auto left = song.playlist[0];
                const auto right = splitClip (left, c.size() == 2 ? c[1].start : 0);
                const auto same = [] (const Clip& a, const Clip& b) {
                    return a.start == b.start && a.length == b.length && a.offset == b.offset && a.fadeIn == b.fadeIn && a.fadeOut == b.fadeOut
                           && a.fadeInTension == b.fadeInTension && a.fadeOutTension == b.fadeOutTension && a.linearFades == b.linearFades
                           && a.fadeCurve == b.fadeCurve && a.flFadeFlags == b.flFadeFlags && a.crossfadeIn == b.crossfadeIn && a.crossfadeOut == b.crossfadeOut
                           && a.offsetFraction == b.offsetFraction && a.gain == b.gain && a.channel == b.channel && a.track == b.track;
                };
                check ("defaults: identical to round 190sr's cut", c.size() == 2 && same (left, c[0]) && same (right, c[1]));
            }
            {
                Defaults d;
                d.split = true;
                const auto c = knife (d);
                check ("split fades: each piece gets the 5 ms fade at the cut, marked manual",
                       c.size() == 2 && c[0].fadeOut == tick5ms && c[1].fadeIn == tick5ms && clipops::manualFade (c[0], 1) && clipops::manualFade (c[1], 0)
                           && c[0].fadeIn == ppq && c[1].fadeOut == ppq && c[0].end() == c[1].start,
                       c.size() == 2 ? juce::String (c[0].fadeOut) + " / " + juce::String (c[1].fadeIn) : juce::String());
                d.fadeShape = Shape::straight;
                const auto s = knife (d);
                check ("straight split fades: FL's straight shape on the cut's sides only", s.size() == 2 && (s[0].linearFades & 2) != 0 && (s[1].linearFades & 1) != 0
                                                                                              && (s[0].linearFades & 1) == 0 && (s[1].linearFades & 2) == 0);
            }
            for (const auto where : { SplitCrossfade::left, SplitCrossfade::right, SplitCrossfade::centred })
            {
                Defaults d;
                d.splitCrossfade = where;
                const auto c = knife (d);
                const auto overlap = c.size() == 2 ? c[0].end() - c[1].start : -1;
                const auto cut = c.size() == 2 ? (where == SplitCrossfade::left ? c[0].end() : where == SplitCrossfade::right ? c[1].start : c[1].start + tick10ms / 2) : 0;
                check ("crossfade " + juce::String (splitCrossfadeName (where)) + ": the pieces overlap by the 10 ms crossfade, both fade over it, the audio lines up",
                       c.size() == 2 && overlap == tick10ms && c[0].fadeOut == tick10ms && c[1].fadeIn == tick10ms && c[1].offset - c[0].offset == c[1].start - c[0].start
                           && cut > 0,
                       juce::String (overlap));
                if (where == SplitCrossfade::centred && c.size() == 2)
                {
                    // with Automatic crossfades on (the test song's), the overlap is FL's S crossfade
                    Song s = fadedClipSong190sr (wav);
                    s.playlist.clear();
                    for (const auto& k : c)
                        s.playlist.push_back (k);
                    clipops::updateCrossfades (s);
                    check ("with Automatic crossfades on, the overlap is FL's automatic crossfade", s.playlist[0].crossfadeOut == tick10ms && s.playlist[1].crossfadeIn == tick10ms);
                }
            }
            {
                Defaults d;
                d.splitCrossfade = SplitCrossfade::centred;
                d.crossfadeShape = Shape::equalPower;
                const auto c = knife (d);
                check ("equal power crossfade: the constant power curve on the cut's sides", c.size() == 2 && (c[0].fadeCurve & 2) != 0 && (c[1].fadeCurve & 1) != 0);
            }

            // a file dropped on the Playlist (imported), with the defaults and with the switch
            const auto drop = [&] (const Defaults& d) {
                current() = d;
                AudioEngine engine (false);
                auto song = Song::makeDefault();
                song.bpm = 120.0;
                song.playlist.clear();
                engine.setSong (song);
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1400, 500);
                playlist.setVisible (true);
                playlist.setViewForSnapshot (240.0, 0, 0);
                const auto y = playlist.tracksTopForSnapshot() + 10;
                playlist.filesDropped (juce::StringArray { wav.getFullPathName() }, 400, y);
                current() = {};
                std::vector<Clip> out;
                for (const auto& c : engine.getSong().playlist)
                    if (c.kind == ClipKind::audio)
                        out.push_back (c);
                return out;
            };
            {
                const auto plainDrop = drop ({});
                check ("defaults: a dropped file's clip has no fade (FL)", plainDrop.size() == 1 && plainDrop[0].fadeIn == 0 && plainDrop[0].fadeOut == 0 && plainDrop[0].flFadeFlags == 0,
                       juce::String ((int) plainDrop.size()));
                Defaults d;
                d.imported = true;
                const auto faded = drop (d);
                check ("Imported and dropped: the new clip gets the 5 ms fade in and out", faded.size() == 1 && faded[0].fadeIn == tick5ms && faded[0].fadeOut == tick5ms
                                                                                            && clipops::manualFade (faded[0], 0) && clipops::manualFade (faded[0], 1));
            }
            // a recorded take (TakeRecording's placement)
            {
                const auto record = [&] (const Defaults& d) {
                    current() = d;
                    auto song = Song::makeDefault();
                    song.bpm = 120.0;
                    song.playlist.clear();
                    takes::TakeFile f;
                    f.path = wav.getFullPathName().toStdString();
                    f.name = "Take";
                    f.insert = 1;
                    takes::Part part;
                    part.start = 4 * ppq;
                    part.length = 8 * ppq;
                    takes::placeTakeClips (song, { f }, { part });
                    current() = {};
                    return song.playlist.empty() ? Clip {} : song.playlist.back();
                };
                const auto plainTake = record ({});
                check ("defaults: a recorded take has no fade (FL)", plainTake.kind == ClipKind::audio && plainTake.fadeIn == 0 && plainTake.fadeOut == 0);
                Defaults d;
                d.recorded = true;
                d.fadeMs = 20;
                const auto faded = record (d);
                check ("Recorded: the take gets the fade (20 ms here) in and out", faded.fadeIn == msToTicks (20, 120.0) && faded.fadeOut == msToTicks (20, 120.0));
            }
            // a header drop (core) and the extras' switches
            {
                Defaults d;
                d.imported = true;
                current() = d;
                auto song = Song::makeDefault();
                song.playlist.clear();
                trackmodes::dropOnHeader (song, 0, wav.getFullPathName().toStdString(), "tone", 8 * ppq, trackmodes::HeaderDrop::audioClips, false);
                current() = {};
                check ("a file dropped on a track header gets them too", ! song.playlist.empty() && song.playlist.back().fadeIn > 0);
                AudioEngine engine (false);
                const SettingsHooks hooks;
                for (const auto* id : { "clipFades.imported", "clipFades.recorded", "clipFades.split" })
                {
                    check (juce::String (id) + " is a LYNX extra, off by default", ! lynxExtraOn (engine, hooks, id) && ! extras::defaultOn (id));
                    setLynxExtra (engine, hooks, id, true, false);
                    check (juce::String (id) + " switches the setting", lynxExtraOn (engine, hooks, id) && current().anyOn());
                    setLynxExtra (engine, hooks, id, false, false);
                }
                check ("all off again: the defaults", current().isDefault());
            }
            // the Settings › Project rows (shots at 100 % and @150)
            {
                AudioEngine engine (false);
                auto settingsPanel = makeSettingsPanel (engine, SettingsPage::project, false, {});
                settingsPanel->setSize (900, 1100);
                settingsShowPageForSnapshot (*settingsPanel, SettingsPage::project);
                juce::StringArray texts;
                std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                    for (auto* child : c.getChildren())
                    {
                        if (auto* b = dynamic_cast<juce::Button*> (child))
                            texts.add (b->getButtonText());
                        if (auto* l = dynamic_cast<juce::Label*> (child))
                            texts.add (l->getText());
                        walk (*child);
                    }
                };
                walk (*settingsPanel);
                check ("Settings › Project lists the clip fades next to Automatic crossfades",
                       texts.contains (tr ("Default fade")) && texts.contains (tr ("Default crossfade")) && texts.contains (tr ("Crossfade at a cut"))
                           && texts.contains (tr ("Recorded audio clips get a fade in and out (LYNX)")) && texts.contains (tr ("Enable automatic crossfades in new projects")));
                both (*settingsPanel, settingsPanel->getLocalBounds(), "settings-project");
            }
        }

        menuui::store() = storeBefore;
        fadedefaults::current() = fadesBefore;
        layoutstyle::setCurrent (layoutBefore);
        folder.deleteRecursively();
        return result;
    }

    // (nothing of the main window is left open: the Customize page was a plain component)
    static void menuBarCheckClose (lynx::MainComponent&)
    {
        juce::PopupMenu::dismissAllActiveMenus();
    }
