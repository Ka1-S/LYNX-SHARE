    // --custom190ssshot <prefix> (round 190ss, 0.1.33 block C, the customisation group): off screen at 100 % and @150, the
    // real app window at 1920 and 1366 px, and the checks behind each item. <prefix>-checks.txt lists them (result=OK /
    // FAIL). An empty prefix writes no picture (--selftest item "custom190ss").
    //   toolbar: the Pattern toolbar (default, Grouped, one row), its menu, the Customize toolbar dialog
    //   Playlist: the linked track headers (FL's "link tracks to mixer" extra) at their own width, wider, and taller
    //   the command palette, the typing-keyboard button, the built-in synth's window title
    bool runCustom190ssShot (const juce::String& prefix, juce::String* selftestResult = nullptr)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto motionBefore = ui::motion::enabled();
        ui::motion::enabled() = false;
        const auto dragWas = headerwidth::draggable;
        const auto extraWas = headerwidth::extra;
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
        const auto menus = [&prefix] (const juce::String& title, const juce::PopupMenu& menu, const juce::String& name) {
            if (prefix.isEmpty())
                return;
            for (const auto scale : { 1.0f, 1.5f })
            {
                lynx::shot::scaleOverride() = scale;
                saveMenus (juce::StringArray { title }, std::vector<juce::PopupMenu> { menu }, prefix + "-" + name + (scale > 1.0f ? "@150.png" : ".png"));
            }
            lynx::shot::scaleOverride() = 0.0f;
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

        // --- the made song: 8 tracks linked to inserts 1-8 (Song::linkTracksToMixer), effects on three inserts, a send
        auto made = [&] {
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.bpm = 120.0;
            song.linkTracksToMixer = true;
            const char* names[] { "Drums", "Bass", "Keys", "Lead vocal", "Backing", "Pad", "FX", "Strings" };
            song.playlistTracks.resize (12);
            while (song.mixer.size() < 10)
                song.mixer.push_back ({});
            while (song.channels.size() < 8)
                song.channels.push_back (song.channels.front());
            for (int t = 0; t < 8; ++t)
            {
                auto& track = song.playlistTracks[(std::size_t) t];
                track.name = names[t];
                track.mode = t == 3 || t == 4 ? PlaylistTrackMode::audio : PlaylistTrackMode::instrument;
                track.mixerTrack = t + 1;
                track.channel = t;
                song.channels[(std::size_t) t].name = names[t];
                if (t == 2) // (Keys: LYNX's built-in synth, #307's window title)
                    song.channels[(std::size_t) t].instrument = InstrumentKind::synth;
                song.channels[(std::size_t) t].mixerTrack = t + 1;
                song.mixer[(std::size_t) t + 1].name = names[t];
            }
            for (int t = 8; t < 12; ++t)
                song.playlistTracks[(std::size_t) t].name = "Track " + std::to_string (t + 1);
            for (auto [insert, count] : { std::pair { 1, 3 }, std::pair { 4, 5 }, std::pair { 3, 1 } })
                for (int i = 0; i < count; ++i)
                {
                    EffectSlot slot;
                    slot.kind = (EffectKind) (i % 4);
                    song.mixer[(std::size_t) insert].effects.push_back (slot);
                }
            song.mixer[4].sends.push_back ({ 9, 0.5f });
            song.mixer[9].name = "REVERB";
            song.playlistTracks[3].height = 140; // a tall track (REAPER: the room shows more)
            for (int t = 0; t < 8; ++t)
            {
                Clip c;
                c.kind = ClipKind::pattern;
                c.pattern = 0;
                c.track = t;
                c.start = (t % 4) * bar;
                c.length = 4 * bar;
                song.playlist.push_back (c);
            }
            return song;
        }();

        lynx::MainComponent ui (engine, false);
        ui.setSize (1920, 1080);
        pump (50);
        engine.setSong (made);
        pump (100);
        ui.selectTabForSnapshot (2);
        pump (100);
        auto& playlist = ui.getPlaylistForSnapshot();

        // ============ toolbar ===========================================================================================
        for (const auto width : { 1920, 1366 })
        {
            ui.setSize (width, 1080);
            pump (60);
            const auto base = ui.getToolbarLayoutForSnapshot();
            const auto tb = ui.getToolbarBoundsForSnapshot();
            both (ui, tb, "toolbar-" + juce::String (width));
            auto grouped = base;
            grouped.grouped = true;
            ui.setToolbarLayoutForSnapshot (grouped);
            pump (40);
            both (ui, ui.getToolbarBoundsForSnapshot(), "toolbar-grouped-" + juce::String (width));
            ui.setToolbarLayoutForSnapshot (toolbarlayout::applyPreset (base, toolbarlayout::Preset::flClassic));
            pump (40);
            both (ui, ui.getToolbarBoundsForSnapshot(), "toolbar-onerow-" + juce::String (width));
            ui.setToolbarLayoutForSnapshot (base);
            pump (40);
            check ("toolbar " + juce::String (width) + ": every item on the bar or in the overflow", ui.checkToolbarItemsForSnapshot().isEmpty());
        }
        ui.setSize (1920, 1080);
        pump (60);
        menus ("Toolbar", ui.getToolbarMenuForSnapshot(), "toolbar-menu");
        {
            toolbar::CustomizePanel panel (ui.getToolbarLayoutForSnapshot());
            both (panel, panel.getLocalBounds(), "customize");
        }
        // the typing-keyboard button (#307)
        if (auto* key = ui.toolbarPartForSnapshot ("190qg:typingPiano"); key != nullptr && key->isVisible())
            both (ui, ui.getLocalArea (key->getParentComponent(), key->getBounds()).expanded (60, 12), "typing-key");

        // ============ Playlist: the linked headers =====================================================================
        {
            const auto area = [&] { return ui.getLocalArea (&playlist, playlist.getLocalBounds()).withWidth (760).withHeight (560); };
            both (ui, area(), "headers-default");
            headerwidth::draggable = true;
            headerwidth::extra = 260;
            playlist.resized();
            pump (60);
            both (ui, area().withWidth (1020), "headers-wide");
            headerwidth::draggable = dragWas;
            headerwidth::extra = extraWas;
            playlist.resized();
            pump (40);
        }

        // ============ the command palette ==============================================================================
        ui.runActionForSnapshot ("view.commandPalette");
        pump (80);
        if (auto* palette = ui.actionSearchForSnapshot())
        {
            palette->setQuery ("metronome");
            pump (60);
            both (ui, ui.getLocalBounds().withHeight (640), "palette");
            // #352: the row's menu offers Pin to toolbar
            const auto rowMenu = palette->rowMenuForSnapshot (0);
            juce::StringArray texts;
            for (juce::PopupMenu::MenuItemIterator it (rowMenu); it.next();)
                texts.add (it.getItem().text);
            check ("#352 palette: a row's right-click menu has Run and Pin to toolbar", texts.contains (tr ("Run")) && texts.contains (tr ("Pin to toolbar")));
            menus ("Palette row", rowMenu, "palette-rowmenu");
            ui.runActionForSnapshot ("view.commandPalette"); // (closes it)
            pump (60);
        }
        if (auto* palette = ui.actionSearchForSnapshot(); palette != nullptr && palette->onClose)
        {
            palette->onClose();
            pump (60);
        }

        // ============ #352 pinned actions ===============================================================================
        const auto baseHeight = ui.getToolbarBoundsForSnapshot().getHeight();
        const auto base = ui.getToolbarLayoutForSnapshot();
        // a menu item: the File menu's first item with an action
        juce::String menuPin, menuPinName;
        {
            const auto names = ui.getMenuNamesForSnapshot();
            const auto fileMenu = ui.getMenuForSnapshot (0); // (an iterator over a temporary menu would read freed items)
            for (juce::PopupMenu::MenuItemIterator it (fileMenu); it.next();)
                if (it.getItem().action != nullptr && it.getItem().subMenu == nullptr && it.getItem().text.isNotEmpty())
                {
                    menuPinName = it.getItem().text.upToFirstOccurrenceOf ("\t", false, false).trim();
                    menuPin = "menu:" + names[0] + " > " + menuPinName;
                    break;
                }
        }
        check ("#352 a menu item resolves by its id (" + menuPin + ")", menuPin.isNotEmpty() && ui.resolvePaletteEntry (menuPin.toStdString()).run != nullptr);
        check ("#352 a key-map action and a LYNX extra resolve", ui.resolvePaletteEntry ("panel.mixer").run != nullptr && ui.resolvePaletteEntry ("extra:playlist.wheelZones").run != nullptr);
        check ("#352 an id that no longer exists has no run (its chip shows greyed)", ui.resolvePaletteEntry ("menu:Nope > Nothing").run == nullptr);
        ui.pinActionForSnapshot ("panel.mixer", tr ("Mixer"));
        ui.pinActionForSnapshot ("extra:playlist.wheelZones", tr ("Wheel: scroll over the track headers, zoom over the arrangement"));
        ui.pinActionForSnapshot (menuPin.toStdString(), menuPinName);
        ui.pinActionForSnapshot ("menu:Nope > Nothing", "Gone");
        pump (60);
        auto& pinBar = ui.pinnedBarForSnapshot();
        const auto rowH = ui.pinRowHeightForSnapshot();
        check ("#352 the pinned row shows under the toolbar once something is pinned (" + juce::String (rowH) + " px)",
               rowH > 0 && pinBar.isVisible() && ui.getToolbarBoundsForSnapshot().getHeight() == baseHeight + rowH
                   && pinBar.getBottom() <= ui.getToolbarBoundsForSnapshot().getBottom() && pinBar.getY() >= baseHeight - 2);
        ui.refreshPinStatesForSnapshot();
        check ("#352 the gone action's chip is greyed, the others can run", pinBar.hasPins() && pinBar.chipAt (pinBar.chipBounds (3).getCentre()) == 3);
        check ("#352 every item still on the pinBar or in the overflow with the row", ui.checkToolbarItemsForSnapshot().isEmpty());
        {
            const auto wheelWas = lynx::wheelzones::enabled();
            pinBar.onRun (1);
            pump (80);
            check ("#352 a pinned LYNX extra switches it", lynx::wheelzones::enabled() != wheelWas);
            pinBar.onRun (1);
            pump (80);
            check ("#352 ... and back", lynx::wheelzones::enabled() == wheelWas);
        }
        for (const auto width : { 1920, 1366 })
        {
            ui.setSize (width, 1080);
            pump (60);
            both (ui, ui.getToolbarBoundsForSnapshot(), "pins-row-" + juce::String (width));
            auto g = ui.getToolbarLayoutForSnapshot();
            g.grouped = true;
            ui.setToolbarLayoutForSnapshot (g);
            pump (40);
            both (ui, ui.getToolbarBoundsForSnapshot(), "pins-row-grouped-" + juce::String (width));
            g.grouped = false;
            g.oneRow = true;
            ui.setToolbarLayoutForSnapshot (g);
            pump (40);
            both (ui, ui.getToolbarBoundsForSnapshot(), "pins-row-onerow-" + juce::String (width));
            check ("#352 one row " + juce::String (width) + ": the pinned row under it, every item placed", ui.pinRowHeightForSnapshot() > 0 && ui.checkToolbarItemsForSnapshot().isEmpty());
            g.oneRow = false;
            g.setShown (toolbarlayout::Group::pinned, true); // the panel instead of the row
            ui.setToolbarLayoutForSnapshot (g);
            pump (40);
            both (ui, ui.getToolbarBoundsForSnapshot(), "pins-panel-" + juce::String (width));
            {
                juce::StringArray over;
                for (auto i : ui.getToolbarOverflowForSnapshot())
                    over.add (toolbarlayout::itemId (i));
                checks.add ("     pins panel " + juce::String (width) + ": panel " + ui.panelBoundsForSnapshot (toolbarlayout::Group::pinned).toString() + ", bar "
                            + pinBar.getBounds().toString() + (pinBar.isVisible() ? " shown" : " hidden") + ", overflow: " + over.joinIntoString (","));
            }
            check ("#352 the Pinned actions panel " + juce::String (width) + ": no row, the panel on the pinBar or in the »",
                   ui.pinRowHeightForSnapshot() == 0 && ui.getToolbarBoundsForSnapshot().getHeight() == baseHeight && ui.checkToolbarItemsForSnapshot().isEmpty());
            g.setShown (toolbarlayout::Group::pinned, false);
            ui.setToolbarLayoutForSnapshot (g);
            pump (40);
        }
        ui.setSize (1920, 1080);
        pump (60);
        menus ("Pinned actions", ui.pinnedActionsMenuForSnapshot(), "pins-menu");
        {
            auto hidden = ui.getToolbarLayoutForSnapshot();
            hidden.visible = false; // Ctrl+F11
            ui.setToolbarLayoutForSnapshot (hidden);
            pump (40);
            check ("#352 Ctrl+F11 hides the pinned row with the panels", ui.pinRowHeightForSnapshot() == 0 && ! pinBar.isVisible());
            hidden.visible = true;
            ui.setToolbarLayoutForSnapshot (hidden);
            pump (40);
        }
        {
            const auto was = toolbarextras::pinnedActions;
            toolbarextras::pinnedActions = false;
            ui.setToolbarLayoutForSnapshot (ui.getToolbarLayoutForSnapshot());
            pump (40);
            check ("#352 the extra off: no row", ui.pinRowHeightForSnapshot() == 0);
            toolbarextras::pinnedActions = was;
            ui.setToolbarLayoutForSnapshot (ui.getToolbarLayoutForSnapshot());
            pump (40);
        }

        // ============ #297 presets ======================================================================================
        {
            auto& presets = ui.userPresetsForSnapshot();
            presets.clear();
            auto mine = ui.getToolbarLayoutForSnapshot(); // (the pins, plus its own look)
            mine.grouped = true;
            mine.setWidth (toolbarlayout::Group::output, 240);
            toolbarlayout::savePreset (presets, "Mixing (wide meters)", mine);
            toolbarlayout::savePreset (presets, "Tracking", toolbarlayout::applyPreset (base, toolbarlayout::Preset::flClassic));
            ui.setToolbarLayoutForSnapshot (toolbarlayout::applyUserPreset (ui.getToolbarLayoutForSnapshot(), presets[0]));
            pump (40);
            const auto menu = ui.presetsMenuForSnapshot();
            juce::StringArray texts, ticked;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                texts.add (it.getItem().text);
                if (it.getItem().isTicked)
                    ticked.add (it.getItem().text);
            }
            check ("#297 Presets: FL's Factory / User presets, Save preset as..., Delete preset",
                   texts.contains (tr ("Factory presets")) && texts.contains (tr ("User presets")) && texts.contains (tr ("Save preset as...")) && texts.contains (tr ("Delete preset")));
            check ("#297 the user preset in use is ticked (and no factory one)", ticked.size() == 1 && ticked[0] == "Mixing (wide meters)");
            menus ("Presets", menu, "presets-menu");
            ui.setToolbarLayoutForSnapshot (toolbarlayout::applyPreset (ui.getToolbarLayoutForSnapshot(), toolbarlayout::Preset::compact));
            pump (40);
            ui.setToolbarLayoutForSnapshot (toolbarlayout::applyUserPreset (ui.getToolbarLayoutForSnapshot(), presets[0]));
            pump (40);
            check ("#297 a preset brings back the whole look: grouped, widths, pins", toolbarlayout::sameLook (ui.getToolbarLayoutForSnapshot(), mine));
            both (ui, ui.getToolbarBoundsForSnapshot(), "preset-mine-1920");
        }

        // ============ #306 working time =================================================================================
        {
            auto l = ui.getToolbarLayoutForSnapshot();
            l.grouped = false;
            l.widths = {};
            l.setShown (toolbarlayout::Group::worktime, true);
            ui.setToolbarLayoutForSnapshot (l);
            pump (80);
            auto& wt = ui.workTimeForSnapshot();
            const auto& over = ui.getToolbarOverflowForSnapshot();
            check ("#306 the Working time panel shows on the toolbar (or in the » when the room is short), every item placed",
                   (wt.isVisible() || std::find (over.begin(), over.end(), toolbarlayout::Item::worktime) != over.end()) && ui.checkToolbarItemsForSnapshot().isEmpty());
            check ("#306 its text: h:mm:ss", toolbar::WorkTimePanel::format (3725.4) == "1:02:05" && toolbar::WorkTimePanel::format (-3) == "0:00:00");
            both (ui, ui.getToolbarBoundsForSnapshot(), "worktime-1920");
            if (wt.isVisible())
                both (ui, ui.getLocalArea (&wt, wt.getLocalBounds()).expanded (10, 4), "worktime-panel");
            l.oneRow = true;
            ui.setToolbarLayoutForSnapshot (l);
            pump (60);
            both (ui, ui.getToolbarBoundsForSnapshot(), "worktime-onerow-1920");
            check ("#306 one row: placed", ui.checkToolbarItemsForSnapshot().isEmpty());
            l.oneRow = false;
            l.setShown (toolbarlayout::Group::worktime, false);
            ui.setToolbarLayoutForSnapshot (l);
            pump (40);
            check ("#306 hidden again: not on the screen (no timer)", ! wt.isShowing());
        }

        // ============ nynsai: widths by hand ============================================================================
        {
            auto l = ui.getToolbarLayoutForSnapshot();
            l.pins.clear();
            // (at 1920 px the default toolbar has no room to spare: two panels hidden give the widths their room)
            l.setShown (toolbarlayout::Group::record, false);
            l.setShown (toolbarlayout::Group::file, false);
            l.setShown (toolbarlayout::Group::master, false);
            l.setShown (toolbarlayout::Group::chord, false);
            l.setWidth (toolbarlayout::Group::snap, 260);
            l.setWidth (toolbarlayout::Group::output, 200);
            l.hintWidth = 420;
            ui.setToolbarLayoutForSnapshot (l);
            pump (60);
            const auto snapW = ui.panelBoundsForSnapshot (toolbarlayout::Group::snap).getWidth() - 10;
            const auto outW = ui.panelBoundsForSnapshot (toolbarlayout::Group::output).getWidth() - 10;
            const auto hintW = ui.fixedToolbarAreaForSnapshot().getWidth() - 8;
            checks.add ("     widths at 1920: snap " + juce::String (snapW) + ", output " + juce::String (outW) + ", hint " + juce::String (hintW));
            check ("widths: the snap and pattern panel, the output monitor and the hint column keep the widths set by hand at 1920 px", snapW == 260 && outW == 200 && hintW <= 420 && hintW >= 300); // (the hint: at most its width, what is left)
            both (ui, ui.getToolbarBoundsForSnapshot(), "widths-1920");
            ui.setToolbarEditingForSnapshot (true);
            pump (60);
            both (ui, ui.getLocalBounds().withHeight (ui.getToolbarAndTrayHeightForSnapshot()), "widths-editmode-1920");
            ui.setToolbarEditingForSnapshot (false);
            pump (40);
            for (const auto width : { 1366, 1280, 1024 })
            {
                ui.setSize (width, 900);
                pump (60);
                check ("widths at " + juce::String (width) + ": every item placed (too narrow: the panels' own widths)", ui.checkToolbarItemsForSnapshot().isEmpty());
            }
            both (ui, ui.getToolbarBoundsForSnapshot(), "widths-1024");
            ui.setSize (1920, 1080);
            l = ui.getToolbarLayoutForSnapshot();
            l.oneRow = true;
            ui.setToolbarLayoutForSnapshot (l);
            pump (60);
            check ("widths, one row: every item placed", ui.checkToolbarItemsForSnapshot().isEmpty());
            both (ui, ui.getToolbarBoundsForSnapshot(), "widths-onerow-1920");
            // the default panels at 1920 px: a width set by hand takes only the room left, never a panel's place
            ui.setToolbarLayoutForSnapshot (base);
            pump (40);
            const auto baseOverflow = ui.getToolbarOverflowForSnapshot();
            l = base;
            l.setWidth (toolbarlayout::Group::snap, 600);
            l.hintWidth = 900;
            ui.setToolbarLayoutForSnapshot (l);
            pump (60);
            // (round 191u: "no panel sent": every item in » was there at the default widths. The default may have fewer on the
            // bar: its Search field and layout switch send the display-only panels first, which a hand-set hint width does not)
            const auto& nowOverflow = ui.getToolbarOverflowForSnapshot();
            check ("widths: a width bigger than the room left sends no panel to the overflow",
                   std::all_of (nowOverflow.begin(), nowOverflow.end(),
                                [&] (auto i) { return std::find (baseOverflow.begin(), baseOverflow.end(), i) != baseOverflow.end(); })
                       && ui.checkToolbarItemsForSnapshot().isEmpty());
            ui.setToolbarLayoutForSnapshot (base);
            pump (60);
        }

        // ============ Customize ==========================================================================================
        {
            auto& presets = ui.userPresetsForSnapshot();
            ui.setToolbarLayoutForSnapshot (toolbarlayout::applyUserPreset (ui.getToolbarLayoutForSnapshot(), presets[0]));
            pump (40);
            for (int tab = 0; tab < toolbar::CustomizePanel::tabCount; ++tab)
            {
                toolbar::CustomizePanel panel (ui.customizeHostForSnapshot(), tab);
                pump (20);
                both (panel, panel.getLocalBounds(), "customize-" + juce::String (tab));
                // every control inside the dialog (the longest translations too: run with --lang de)
                bool inside = true;
                juce::String out;
                for (auto* c : panel.getChildren())
                    if (c->isVisible() && ! panel.getLocalBounds().reduced (8, 0).contains (c->getBounds()))
                    {
                        inside = false;
                        out << c->getName() << " " << c->getBounds().toString() << "; ";
                    }
                check ("Customize tab " + juce::String (tab) + ": every control inside the dialog " + out, inside);
            }
            ui.setToolbarLayoutForSnapshot (base);
            pump (40);
        }

        // ============ #300 the linked headers ============================================================================
        {
            auto& header = trackheader::current();
            const auto headerWas = header;
            const auto area = [&] (int w) { return ui.getLocalArea (&playlist, playlist.getLocalBounds()).withWidth (w).withHeight (560); };
            const auto widthOf = [&] (int t, int part) { return playlist.headerPartForSnapshot (t, part).getWidth(); };
            const auto defaultFader = widthOf (0, 2);
            check ("#300 the linked header at its own width: the fader as before (" + juce::String (defaultFader) + " px), no I/O", defaultFader > 60 && widthOf (0, 4) == 0);
            headerwidth::draggable = true;
            headerwidth::extra = 260;
            playlist.resized();
            pump (60);
            check ("#300 a wider header: the fader stops at 150 px, an I/O column takes the room", widthOf (0, 2) == trackheader::faderMax && widthOf (0, 4) >= trackheader::ioMin);
            both (ui, area (1020), "headers-wide-after");
            toolbarextras::headerRoom = false;
            playlist.trackHeaderLayoutChanged();
            pump (40);
            check ("#300 the extra off: the fader as long as the header, no I/O (as before)", widthOf (0, 2) > trackheader::faderMax && widthOf (0, 4) == 0);
            toolbarextras::headerRoom = true;
            header.volumeKnob = true;
            playlist.trackHeaderLayoutChanged();
            pump (40);
            const auto knob = playlist.headerPartForSnapshot (1, 2), solo = playlist.headerPartForSnapshot (1, 1);
            check ("#300 volume as a knob: a 14 px knob on the first row, left of the buttons", knob.getWidth() == trackheader::knob && knob.getRight() < solo.getX() && std::abs (knob.getCentreY() - solo.getCentreY()) <= 1);
            both (ui, area (1020), "headers-knob-wide");
            headerwidth::draggable = dragWas;
            headerwidth::extra = extraWas;
            playlist.resized();
            pump (40);
            both (ui, area (760), "headers-knob");
            header = {};
            header.setShown (trackheader::Element::mute, false);
            header.setShown (trackheader::Element::pan, false);
            playlist.trackHeaderLayoutChanged();
            pump (40);
            check ("#300 M hidden: no M, S takes its place; no pan", playlist.headerPartForSnapshot (0, 0).isEmpty() && ! playlist.headerPartForSnapshot (0, 1).isEmpty()
                                                                      && playlist.headerPartForSnapshot (0, 3).isEmpty() && widthOf (0, 2) > 0);
            both (ui, area (760), "headers-hidden");
            header = headerWas;
            playlist.trackHeaderLayoutChanged();
            pump (40);
            check ("#300 back to the default header", widthOf (0, 2) == defaultFader);
            menus ("Track", playlist.viewTrackMenuForSnapshot (0), "header-menu");
        }

        // ============ #307 the typing keyboard button's middle click =====================================================
        {
            engine.setSelectedChannel (2); // "Keys"
            pump (40);
            ui.openPlayedInstrumentForSnapshot();
            pump (200);
            juce::String title;
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
                if (auto* c = juce::Desktop::getInstance().getComponent (i); c != nullptr && c->getName().contains ("Keys"))
                    title = c->getName();
            check ("#307 a middle click opens the instrument the typing keyboard plays (window \"" + title + "\")", title.isNotEmpty());
            check ("#307 the built-in synth's window names LYNX's instrument", ! title.contains ("Synth settings") || title.contains ("LYNX Synth"));
            ui.openPlayedInstrumentForSnapshot(); // (closes it again)
            pump (100);
        }

        // ============ #352 (coordinator review): a pinned menu item outlives a change of language ========================
        {
            const auto langWas = i18n::current();
            auto l = ui.getToolbarLayoutForSnapshot();
            ui.pinActionForSnapshot (menuPin.toStdString(), menuPinName);
            pump (40);
            check ("#352 a menu item's id is its English path", menuPin.startsWith ("menu:File > ") || i18n::current() != "en");
            i18n::apply ("de");
            ui.refreshPinStatesForSnapshot();
            const auto inGerman = ui.resolvePaletteEntry (menuPin.toStdString());
            check ("#352 pinned in English, the language switched to German: still active (\"" + lynx::utf8text::toJuce (inGerman.entry.text) + "\")",
                   inGerman.run != nullptr && inGerman.entry.enabled && ui.pinnedBarForSnapshot().hasPins());
            // a pin kept under its German path (before the ids were English) is read back into the English one
            juce::String germanId;
            {
                const auto deNames = ui.getMenuNamesForSnapshot();
                const auto deMenu = ui.getMenuForSnapshot (0);
                for (juce::PopupMenu::MenuItemIterator it (deMenu); it.next();)
                    if (const auto text = it.getItem().text.upToFirstOccurrenceOf ("\t", false, false).trim(); it.getItem().action != nullptr
                                                                                                                   && i18n::english (text) == menuPinName)
                    {
                        germanId = "menu:" + deNames[0] + " > " + text;
                        break;
                    }
            }
            auto old = ui.getToolbarLayoutForSnapshot();
            old.pins = { { germanId.toStdString(), "old", false } };
            ui.setToolbarLayoutForSnapshot (old);
            ui.migratePinsForSnapshot();
            const auto& now = ui.getToolbarLayoutForSnapshot().pins;
            check ("#352 a pin saved under the German path (" + germanId + ") is migrated to the English id",
                   germanId.isNotEmpty() && germanId != menuPin && now.size() == 1 && lynx::utf8text::toJuce (now[0].id) == menuPin);
            i18n::apply (langWas);
            l.pins.clear();
            ui.setToolbarLayoutForSnapshot (l);
            pump (40);
        }

        ui::motion::enabled() = motionBefore;
        if (prefix.isNotEmpty())
            juce::File (prefix + "-checks.txt").replaceWithText (checks.joinIntoString ("\n") + "\nresult=" + (allOk ? "OK" : "FAIL") + "\n");
        if (selftestResult != nullptr)
            *selftestResult = allOk ? "OK" : "FAIL: " + checks.joinIntoString ("; ");
        return allOk;
    }
