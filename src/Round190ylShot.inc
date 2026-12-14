    // --round190ylshot <prefix> (round 190yl, audit B7 / B8): the screens the round changed, off screen (again with
    // --shot-scale 1.5 --shot-suffix @150 for the 150 % pictures). <prefix>-checks.txt lists the checks and the texts read.
    //   C-controlMenu 846138   a knob's menu: FL's in the Pattern layout, Live 12's in Clip-launch (capture 190yl L4)
    //   C-clipGrid 81904b      the clip grid's track menu: Insert Audio Track Ctrl+T
    //   C-simpleTimeline       the Simple track header's "Fx ·n" pill
    //   C-startPage 3f016d     the start page's template rows with their lines
    //   C-simpleDock 18b4fd    an instrument track's dock without the Tracker tab
    //   C-liveArrangement 2c7ece  Live's Loop Start / Loop Length boxes in the Clip-launch control bar
    // Included in the app class of Main.cpp.
    bool runRound190ylShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        juce::String checks;
        bool allOk = true;
        const auto check = [&checks, &allOk, &prefix] (const juce::String& what, bool ok) {
            checks << (ok ? "ok   " : "FAIL ") << what << "\n";
            allOk = allOk && ok;
            juce::File (prefix + "-checks.txt").replaceWithText (checks);
        };
        const auto line = [&checks, &prefix] (const juce::String& what) {
            checks << "     " << what << "\n";
            juce::File (prefix + "-checks.txt").replaceWithText (checks);
        };
        const auto write = [&prefix] (juce::Component& c, const juce::String& name) { savePng (lynx::shot::snapshot (c), prefix + "-" + name + ".png"); };
        const auto area = [&prefix] (juce::Component& c, juce::Rectangle<int> r, const juce::String& name) {
            r = r.getIntersection (c.getLocalBounds());
            if (! r.isEmpty())
                saveArea (c, r, prefix + "-" + name + ".png");
        };
        const auto menuShot = [&prefix] (const juce::PopupMenu& menu, const juce::String& title, const juce::String& name) {
            saveMenus (juce::StringArray { title }, std::vector<juce::PopupMenu> { menu }, prefix + "-" + name + ".png");
        };
        const auto texts = [] (const juce::PopupMenu& menu) {
            juce::StringArray out;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                out.add (it.getItem().text);
            return out;
        };
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1920, 1080);
        ui.setVisible (true);
        const auto settle = [&offline] {
            for (int k = 0; k < 4; ++k)
                offline.dispatchPendingMessages();
#if JUCE_LINUX || JUCE_WINDOWS
            for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#endif
        };
        settle();

        // a knob's spec as the Device View's cards make it (a mixer track's effect parameter)
        auto spec = ui::percentSpec ("Decay", 0.5);
        spec.target = AutomationTarget { AutomationTargetKind::effectParam, 1, 0, 0 };
        juce::Component dummy;

        // ---- the Pattern layout: FL's menu, unchanged
        {
            juce::PopupMenu menu;
            ui::addValueItems (menu, dummy, &offline, spec, 0.5, [] (double) {});
            const auto items = texts (menu);
            check ("Pattern: FL's menu starts with Reset", items.size() > 0 && items[0].startsWith (tr ("Reset")));
            menuShot (menu, "Decay: 50%", "pattern-control-menu");
        }

        // ---- the Clip-launch layout: Live's menu, the clip grid's track menu, the Session view
        ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
        settle();
        {
            juce::PopupMenu menu;
            ui::addLiveValueItems (menu, dummy, &offline, spec, 0.5, [] (double) {});
            juce::StringArray items;
            for (const auto& t : texts (menu))
                if (t.isNotEmpty())
                    items.add (t);
            line ("Clip-launch control menu: " + items.joinIntoString (" | ").replace ("\t", " "));
            check ("Clip-launch: Live's order (Show Automation, Show Automation In New Lane, Return to Default, Edit MIDI Map, Edit Key Map, Copy Parameter Name)",
                   items.size() >= 6 && items[0] == tr ("Show Automation") && items[1] == tr ("Show Automation In New Lane")
                       && items[2] == tr ("Return to Default") && items[3].startsWith (tr ("Edit MIDI Map")) && items[4] == tr ("Edit Key Map") + "\tCtrl+K"
                       && items[5] == tr ("Copy Parameter Name"));
            check ("Clip-launch: FL's menu one step away (More)", items.contains (tr ("More (FL Studio's menu)")));
            menuShot (menu, juce::String(), "cliplaunch-control-menu");
        }
        if (auto* grid = ui.getClipGridForSnapshot())
        {
            const auto menu = clipGridHeaderMenu (*grid, 0);
            const auto all = texts (menu);
            check ("Clip-launch: Insert Audio Track shows Live's Ctrl+T", all.contains (tr ("Insert Audio Track") + "\tCtrl+T"));
            menuShot (menu, tr ("Track"), "grid-header-menu");
        }
        // C-liveArrangement 2c7ece: Live's Loop Start / Loop Length boxes, first with no loop (dimmed), then 3. 1. 1 / 4. 0. 0
        area (ui, ui.getToolbarBoundsForSnapshot(), "cliplaunch-bar-noloop");
        offline.editSong ([] (Song& s) {
            s.loopStart = 2 * s.barTicks();
            s.loopEnd = 6 * s.barTicks();
        });
        settle();
        ui.resized();
        settle();
        area (ui, ui.getToolbarBoundsForSnapshot(), "cliplaunch-bar-loop");
        write (ui, "cliplaunch");

        // ---- the Simple layout: the Fx pill, the dock's tabs
        ui.setLayoutStyle (layoutstyle::Style::simple);
        settle();
        {
            // the template's second track (linked to its insert): four effects on that insert, the track selected
            int track = -1, insert = -1;
            for (int t = 1; t < 16 && track < 0; ++t)
                if (const auto i = simpletracks::insertOf (offline.getSong(), t); i > 0 && i < (int) offline.getSong().mixer.size())
                    track = t, insert = i;
            if (track >= 0)
            {
                auto s = offline.getSong();
                for (int k = 0; k < 4; ++k)
                    s.mixer[(std::size_t) insert].effects.push_back (EffectSlot {});
                offline.setSong (s);
                settle();
                ui.getPlaylistForSnapshot().selectTrack (track);
                settle();
            }
            check ("Simple: a track to show", track >= 0);
            {
                const auto& song = offline.getSong();
                const auto at = track >= 0 ? simpletracks::insertOf (song, track) : -1;
                const auto effects = at > 0 && at < (int) song.mixer.size() ? (int) song.mixer[(std::size_t) at].effects.size() : -1;
                check ("Simple: the track's insert holds the four effects (track " + juce::String (track) + ", insert " + juce::String (at) + ", "
                           + juce::String (effects) + ")", effects == 4);
            }
            auto& playlist = ui.getPlaylistForSnapshot();
            playlist.setScrollYForSnapshot (0);
            settle();
            write (ui, "simple");
            const auto top = track >= 0 ? juce::jmax (0, playlist.trackYForSnapshot (track) - 90) : 0;
            area (playlist, juce::Rectangle<int> (0, top, 560, 220), "simple-header");
        }
        return allOk;
    }
