    // Round 190xt (0.1.35's FL-exact UX texts and window behaviour, batch B13, and the other rounds' UI leftovers):
    // Ctrl+R = FL's "Wave file" export, the Clip-launch layout's Live gaps from round 190xe's KLM study (Ctrl+click picks
    // scattered slots, "Select All Slots in Scene", the colours inline in the clip and scene menus). Included in the app
    // class of Main.cpp; --round190xttest <report> [<shot prefix>] and --selftest "round190xt". Opens no dialog or menu on
    // screen. Shots (with a prefix): <prefix>-<name>.png and @150.png.
    // a shot at 100 % and 150 % (<prefix>-<name>.png and <prefix>-<name>@150.png)
    juce::String xtShots;
    std::function<void (const juce::String&, bool)> xtCheck = [] (const juce::String&, bool) {};
    void snap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (xtShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (xtShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    // the main window's parts this round changed: the Pattern layout's desktop (Channel rack at 16 steps, the Playlist's
    // track names), the Mixer's effects panel title, the Simple layout's Finish dock, the Customize window
    template <typename Settle>
    void uiShots (const juce::String& shots, Settle&& settle)
    {
        using namespace lynx;
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1400, 820);
        const auto pump = [&] {
            for (int k = 0; k < 4; ++k)
                offline.dispatchPendingMessages();
            settle (40);
        };
        auto song = Song::makeDefault();
        song.mode = PlayMode::song;
        song.playlistTracks.resize (juce::jmax ((std::size_t) 8, song.playlistTracks.size()));
        const char* names[] = { "Kick and snare loop", "Hi-hats (open)", "Bassline 808 long", "Lead vocal take 3", "Pad strings", "FX risers", "Piano chords", "Backing vocals" };
        for (int t = 0; t < 8; ++t)
            song.playlistTracks[(std::size_t) t].name = names[t];
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        offline.setSong (song);
        pump();
        ui.showDesktopForSnapshot (false);
        pump();
        snap (ui, {}, "desktop-pattern");
        auto& pl = ui.getPlaylistForSnapshot();
        if (pl.isVisible() && pl.getWidth() > 0)
            snap (pl, pl.trackRowForSnapshot (0).getUnion (pl.trackRowForSnapshot (7)).withX (0).withWidth (juce::jmin (pl.getWidth(), 360)), "playlist-names");
        ui.selectTabForSnapshot (3);
        pump();
        snap (ui, {}, "mixer-pattern");
        // the Channel rack's Delete...: FL's confirm (answered Cancel; the channel stays)
        {
            const auto channels = offline.getSong().channels.size();
            const auto menu = ui.getRackForSnapshot().getChannelMenuForSnapshot (0);
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (it.getItem().text.upToFirstOccurrenceOf ("\t", false, false).removeCharacters (juce::String::charToString (1)) == tr ("Delete...")
                    && it.getItem().action != nullptr)
                {
                    it.getItem().action();
                    break;
                }
            pump();
            auto* modal = juce::Component::getCurrentlyModalComponent();
            xtCheck ("Delete... asks FL's question first", modal != nullptr && offline.getSong().channels.size() == channels);
            if (modal != nullptr)
            {
                snap (*modal, {}, "channel-delete");
                modal->exitModalState (0);
            }
            pump();
            xtCheck ("Cancel keeps the channel", offline.getSong().channels.size() == channels);
        }
        ui.showCustomizeForSnapshot (0);
        pump();
        if (auto* panel = ui.customizeForSnapshot())
        {
            // the hover tint (round 190xt): the mouse over the third row of the Panels list
            panel->mouseMove (Xm190Kit::event (*panel, { panel->getWidth() / 3, 0 }, {}));
            for (int y = 0; y < panel->getHeight(); y += 4) // (the list's third row: the first y the tint moves to row 2)
            {
                panel->mouseMove (Xm190Kit::event (*panel, { panel->getWidth() / 3, y }, {}));
                if (panel->hoverRowForCheck() == 2)
                    break;
            }
            pump();
            snap (*panel, {}, "customize-hover");
            closeToolWindowOf (*panel);
            pump();
        }
        juce::PopupMenu::dismissAllActiveMenus();
        layoutstyle::setCurrent (layoutstyle::Style::simple);
        ui.setLayoutStyle (layoutstyle::Style::simple);
        ui.setSize (1400, 1180); // (the Finish dock's Save section in view)
        offline.setSong (Song::makeDefault());
        pump();
        if (auto* simple = ui.getSimpleWorkflowForSnapshot())
        {
            simple->showFinish();
            pump();
            if (auto* dock = simple->finishDockForSnapshot(); dock != nullptr && dock->getWidth() > 0)
                snap (*dock, {}, "simple-finish");
            snap (ui, {}, "desktop-simple-finish");
            simple->hideFinish();
            pump();
        }
    }

    juce::String round190xtCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        xtShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        xtCheck = [&check] (const juce::String& what, bool ok) { check (what, ok); };

        // ---- FL's Ctrl+R: File › Export › Wave file (FL's "Last exported format(s)" has no key)
        {
            const auto* wav = keys::findAction ("file.exportWav");
            const auto* exp = keys::findAction ("file.export");
            const auto ctrlR = keys::Chord { 'R', keys::ctrl };
            check ("Ctrl+R exports a Wave file (FL)", wav != nullptr && wav->defaults.size() == 1 && wav->defaults[0] == ctrlR);
            check ("the Export window has no key of its own", exp != nullptr && exp->defaults.empty());
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the clip grid part skipped on this platform (the check pumps the message queue)\n";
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
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        const auto find = [&plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto swatches = [] (const juce::PopupMenu& menu) {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().customComponent != nullptr && it.getItem().text == tr ("Change color"))
                    return true;
            return false;
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.patterns.resize (1);
            song.patterns[0].name = "Riff";
            song.patterns[0].lengthTicks = 4 * ppq;
            Note n;
            n.channel = 0;
            song.patterns[0].notes = { n };
            auto& grid = launcher::ensureGrid (song);
            grid.scenes.resize (4);
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.length = 4 * ppq;
            for (int track = 0; track < 3; ++track)
                for (int scene = 0; scene < 3; ++scene)
                    launcher::setClip (song, track, scene, c);
            engine.setSong (song);
            engine.dispatchPendingMessages();
            auto view = makeClipGrid (engine);
            view->setSize (1200, 600);
            settle (30);
            const auto filled = [&engine] (int t, int s) {
                return engine.getSong().clipGrid.has_value() && launcher::clipAt (*engine.getSong().clipGrid, t, s) != nullptr;
            };

            // Ctrl+click picks: (0,0) selected, then (1,1) and (2,0) added, (1,1) taken out again
            selectClipGridSlotForSnapshot (*view, 0, 0);
            clipGridPickSlotForSnapshot (*view, 1, 1);
            clipGridPickSlotForSnapshot (*view, 2, 0);
            check ("Ctrl+click picks scattered slots (3)", clipGridSelectedCountForSnapshot (*view) == 3, juce::String (clipGridSelectedCountForSnapshot (*view)));
            clipGridPickSlotForSnapshot (*view, 1, 1);
            check ("a second Ctrl+click takes a slot out (2)", clipGridSelectedCountForSnapshot (*view) == 2, juce::String (clipGridSelectedCountForSnapshot (*view)));
            clipGridPickSlotForSnapshot (*view, 1, 2);
            const auto taken = clipGridKeyForSnapshot (*view, juce::KeyPress (juce::KeyPress::deleteKey));
            settle (30);
            check ("Delete clears every picked slot, not the ones between", taken && ! filled (0, 0) && ! filled (2, 0) && ! filled (1, 2) && filled (1, 0) && filled (1, 1));
            check ("one undo step", engine.canUndo());
            engine.undo();
            settle (30);
            check ("undo brings them all back", filled (0, 0) && filled (2, 0) && filled (1, 2));
            selectClipGridSlotForSnapshot (*view, 0, 0);
            check ("a plain click ends the picks", clipGridSelectedCountForSnapshot (*view) == 1);

            // Live's scene menu: Select All Slots in Scene, and the colours in the menu itself
            const auto sceneMenu = clipGridSceneMenu (*view, 1);
            const auto* all = find (sceneMenu, "Select All Slots in Scene");
            check ("the scene menu has Select All Slots in Scene", all != nullptr && all->isEnabled);
            if (all != nullptr && all->action != nullptr)
                all->action();
            const auto columns = (int) clipGridColumnTracks (*view).size();
            check ("it selects the scene's row", clipGridSelectedCountForSnapshot (*view) == columns && columns >= 3,
                   juce::String (clipGridSelectedCountForSnapshot (*view)) + " of " + juce::String (columns));
            check ("the scene menu shows the colours inline", swatches (sceneMenu) && find (sceneMenu, "No Color") != nullptr && find (sceneMenu, "Change color") != nullptr);
            const auto clipMenu = clipGridSlotMenu (*view, 0, 0);
            check ("the clip menu shows the colours inline", swatches (clipMenu) && find (clipMenu, "No Color") != nullptr);
            if (shots.isNotEmpty())
            {
                saveMenus (juce::StringArray { "clip" }, std::vector<juce::PopupMenu> { clipMenu }, shots + "-clip-menu-swatches.png");
                saveMenus (juce::StringArray { "scene" }, std::vector<juce::PopupMenu> { sceneMenu }, shots + "-scene-menu-swatches.png");
                clipGridPickSlotForSnapshot (*view, 0, 0);
                clipGridPickSlotForSnapshot (*view, 2, 1);
                clipGridPickSlotForSnapshot (*view, 1, 2);
                view->setSize (700, 360);
                settle (30);
                snap (*view, {}, "grid-picked");
            }
            view = nullptr;
            settle (10);
        }
        uiShots (shots, settle); // (the main window's parts: checks, and shots with a prefix)
        xtCheck = [] (const juce::String&, bool) {};
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
