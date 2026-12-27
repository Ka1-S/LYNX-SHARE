    // Round 193d, Discussion #486 (0.1.36): Settings > LYNX extras > "Show the Tracker (LYNX)". On (the default), off and on again: every
    // place that offers the Tracker, its key, its window, a project that had it open, the Simple dock's tab, a tracker module,
    // the project's text and the saved key map. Only names the build before has too, so it runs there and is red.
    // --tracker193dtest <report> [<shot prefix>] and --selftest "tracker193d". Included in the app class of Main.cpp.
    juce::String tracker193dCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        Xm190Kit kit { log, shots };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        Xm190Kit::closeModals();
        const auto styleWas = layoutstyle::current();
        const auto tabWas = simpletracks::trackerTab;
        const auto shownWas = workflowextras::extraOn ("general.tracker");
        const auto placesWas = toolWindowReopener();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            Note n;
            n.length = ticksPerStep, n.key = 60;
            song.patterns[0].notes = { n };
            song.tracker.rowsPerBeat = 8;
            song.tracker.showPan = true;
            engine.setSong (song);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            const juce::Component::SafePointer<MainComponent> safe (&ui);
            Xm190Kit::settle (60);
            // the items of a menu that name the Tracker (its key behind the tab left out)
            const auto naming = [&] (const juce::PopupMenu& menu) {
                juce::StringArray found;
                for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                    if (const auto text = it.getItem().text.upToFirstOccurrenceOf ("\t", false, false); text.containsIgnoreCase ("tracker"))
                        found.add (text);
                return found;
            };
            const keys::Chord key { keys::f7, keys::shift };
            const auto press = [&] { return ui.keyPressed (juce::KeyPress (juce::KeyPress::F7Key, juce::ModifierKeys::shiftModifier, 0)); };
            const auto plainText = ProjectFile::toJson (engine.getSong());
            const auto keysText = ui.keyMapForCheck().toJson();
            // a second instrument track for the Simple dock
            int track = -1;
            const auto simpleTab = [&]() -> juce::String {
                simpletracks::trackerTab = true;
                ui.setLayoutStyle (layoutstyle::Style::simple, false);
                Xm190Kit::settle (30);
                juce::String said = "no dock";
                if (auto* simple = ui.getSimpleWorkflowForSnapshot())
                {
                    if (track < 0)
                    {
                        simpletracks::Request r;
                        r.kind = simpletracks::Kind::instrument;
                        r.name = "Bass", r.channel = ChannelDef {};
                        engine.editSong ([&r, &track] (Song& s) { track = simpletracks::addTrack (s, r).track; });
                        Xm190Kit::settle (30);
                    }
                    if (auto* dock = simple->dockForSnapshot())
                    {
                        ui.getPlaylistForSnapshot().selectTrack (track);
                        simple->trackSelected (track);
                        Xm190Kit::settle (30);
                        juce::Component* button = nullptr;
                        const std::function<void (juce::Component&)> look = [&] (juce::Component& c) {
                            if (c.getComponentID() == "simple.dock.tracker")
                                button = &c;
                            for (auto* child : c.getChildren())
                                look (*child);
                        };
                        look (*dock);
                        said = button == nullptr ? "no button" : button->isVisible() ? "shown" : "hidden";
                        // the tab in front when the switch goes: the dock leaves it without a new track being picked
                        if (said == "shown" && workflowextras::extraOn ("general.tracker").value_or (false))
                        {
                            dock->setTab (SimpleDock::Tab::tracker);
                            workflowextras::setExtra ("general.tracker", false);
                            Xm190Kit::settle (20);
                            kit.check ("the Simple dock leaves its Tracker tab at once", ! button->isVisible() && (dock->trackerForSnapshot() == nullptr || ! dock->trackerForSnapshot()->isShowing()));
                            workflowextras::setExtra ("general.tracker", true);
                            Xm190Kit::settle (20);
                            kit.check ("and has it again", button->isVisible());
                        }
                    }
                }
                ui.setLayoutStyle (layoutstyle::Style::pattern, false);
                Xm190Kit::settle (30);
                simpletracks::trackerTab = tabWas;
                return said;
            };

            juce::StringArray paletteWhenOn;
            const auto look = [&] (const juce::String& when, bool shown) {
                const auto want = [&] (const juce::String& what, bool there, const juce::String& detail = {}) {
                    kit.check (when + ": " + what + (shown ? " offers it" : " doesn't"), there == shown, detail);
                };
                // the menu bar in the three layouts (the pattern menu is one of them)
                for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch, layoutstyle::Style::simple })
                {
                    ui.setLayoutStyle (style, false);
                    Xm190Kit::settle (30);
                    juce::StringArray places;
                    const auto names = ui.getMenuNamesForSnapshot();
                    for (int m = 0; m < names.size(); ++m)
                        for (const auto& text : naming (ui.getMenuForSnapshot (m)))
                            places.add (names[m] + " > " + text);
                    want (juce::String ("the menu bar, ") + (style == layoutstyle::Style::pattern ? "Pattern" : style == layoutstyle::Style::clipLaunch ? "Clip-launch" : "Simple"), ! places.isEmpty(), places.joinIntoString (", "));
                    if (style == layoutstyle::Style::clipLaunch)
                    {
                        ui.setClipGridView (PlaylistArea::GridView::grid);
                        Xm190Kit::settle (30);
                        if (auto* grid = ui.getClipGridForSnapshot())
                        {
                            const auto before = engine.getSong();
                            engine.editSong ([] (Song& s) {
                                if (! s.clipGrid)
                                    s.clipGrid.emplace();
                                Clip clip;
                                clip.pattern = 0;
                                clip.length = s.patterns[0].effectiveLength (s.meter());
                                launcher::setClip (s, 0, 0, clip);
                            });
                            Xm190Kit::settle (30);
                            const auto menu = clipGridSlotMenu (*grid, 0, 0);
                            want ("a clip's menu", ! naming (menu).isEmpty(), juce::String (menu.getNumItems()) + " items");
                            engine.setSong (before);
                            Xm190Kit::settle (30);
                        }
                        else
                            kit.check ("the clip grid", false);
                    }
                }
                ui.setLayoutStyle (layoutstyle::Style::pattern, false);
                Xm190Kit::settle (30);
                want ("the pattern menu", ! naming (ui.patternMenuForSnapshot()).isEmpty());
                want ("a channel's menu", ! naming (ui.getRackForSnapshot().getChannelMenuForSnapshot (0)).isEmpty());
                // the command palette, with the rows a search adds: every row that names it, the switches in Settings aside
                juce::StringArray rows, switches;
                for (const auto& item : ui.paletteItemsFullForCheck())
                {
                    const auto id = lynx::utf8text::toJuce (item.entry.id);
                    if (! (lynx::utf8text::toJuce (item.entry.english) + " " + id).containsIgnoreCase ("tracker"))
                        continue;
                    (id.startsWith ("extra:") || id.startsWith ("setting:") ? switches : rows).add (id);
                }
                want ("the command palette", ! rows.isEmpty(), juce::String (rows.size()) + ": " + rows.joinIntoString (", ").substring (0, 300));
                kit.check (when + ": the palette finds the switch", switches.contains ("extra:general.tracker"), switches.joinIntoString (", "));
                rows.sort (false);
                if (when == "on") // (the list is kept between two searches: the same rows once it is on again)
                    paletteWhenOn = rows;
                else if (when == "on again")
                    kit.check (when + ": the command palette lists the same as before", rows == paletteWhenOn, juce::String (rows.size()) + " of " + juce::String (paletteWhenOn.size()));
                want ("the Tools guide", rows.contains ("guide:win.tracker") || rows.contains ("guide:lynx.tracker"));
                // the shortcuts: the function keys of the F1 sheet, Manage shortcuts (its places and what the key finds)
                bool sheet = false;
                for (const auto& b : ui.keyMapForCheck().functionKeyBindings())
                    sheet = sheet || b.actionId == "view.tracker";
                want ("the function keys' list", sheet);
                auto panel = makeShortcutManagerPanel (false);
                panel->setSize (860, 620);
                want ("Manage shortcuts, by its key", findShortcutForCheck (*panel, key).contains ("view.tracker"));
                bool place = false;
                const std::function<void (juce::Component&)> boxes = [&] (juce::Component& c) {
                    if (auto* box = dynamic_cast<juce::ComboBox*> (&c))
                        for (int i = 0; i < box->getNumItems(); ++i)
                            place = place || box->getItemText (i) == tr ("Tracker");
                    for (auto* child : c.getChildren())
                        boxes (*child);
                };
                boxes (*panel);
                want ("Manage shortcuts' places", place);
                bool card = false;
                for (const auto* f : featuremap::pickCards ({}, featuremap::pattern, 1000))
                    card = card || std::string (f->id) == "tracker";
                want ("the start page's cards", card);
                // the key, and the window it opens
                closeTracker();
                press();
                Xm190Kit::settle (40);
                want ("Shift+F7", isTrackerOpen());
                closeTracker();
                ui.runActionForSnapshot ("view.tracker"); // (a pin or a custom action that still names it)
                Xm190Kit::settle (40);
                want ("the action itself", isTrackerOpen());
                closeTracker();
                if (toolWindowReopener())
                {
                    const auto known = toolWindowReopener() ("tracker", true);
                    toolWindowReopener() ("tracker", false);
                    Xm190Kit::settle (40);
                    want ("a project that had its window open", known && isTrackerOpen());
                    closeTracker();
                }
                want ("the Simple dock (its own switch on)", simpleTab() == "shown");
                kit.check (when + ": the saved key map is the same", ui.keyMapForCheck().toJson() == keysText);
            };

            const auto picture = [&] (const juce::String& name) {
                if (shots.isEmpty())
                    return;
                for (const auto& [menu, called] : { std::pair<juce::PopupMenu, const char*> { ui.getRackForSnapshot().getChannelMenuForSnapshot (0), "channel" }, { ui.patternMenuForSnapshot(), "pattern" } })
                    LynxApplication::saveMenus (juce::StringArray { called }, std::vector<juce::PopupMenu> { menu }, shots + "-" + called + "-menu-" + name + ".png");
                const auto names = ui.getMenuNamesForSnapshot();
                if (const auto at = names.indexOf (tr ("View")); at >= 0)
                    LynxApplication::saveMenus (juce::StringArray { "View" }, std::vector<juce::PopupMenu> { ui.getMenuForSnapshot (at) }, shots + "-view-menu-" + name + ".png");
                auto manage = makeShortcutManagerPanel (false);
                manage->setSize (860, 620);
                findShortcutForCheck (*manage, key);
                kit.snap (*manage, {}, "shortcuts-" + name);
                auto settings = makeSettingsPanel (engine, SettingsPage::extras);
                settings->setSize (juce::jmax (760, settings->getWidth()), juce::jmax (620, settings->getHeight()));
                settingsFindForSnapshot (*settings, tr ("Show the Tracker (LYNX)"));
                Xm190Kit::settle (60);
                kit.snap (*settings, {}, "settings-" + name);
            };

            kit.check ("the switch is there, and on", workflowextras::extraOn ("general.tracker").value_or (false) && extras::defaultOn ("general.tracker"));
            look ("on", true);
            picture ("on");

            // off, with its window open: the window closes
            openTracker (engine);
            Xm190Kit::settle (40);
            kit.check ("its window is open", isTrackerOpen());
            const auto layout = toolWindowsState(); // (as a project keeps it: the Tracker open, at its place)
            kit.check ("a project's saved layout has it open", juce::JSON::toString (layout["open"]).contains ("tracker") && layout["places"].hasProperty ("tracker"));
            workflowextras::setExtra ("general.tracker", false);
            Xm190Kit::settle (40);
            kit.check ("switched off, its window closes", ! isTrackerOpen());
            closeTracker();
            const auto windowsWas = juce::Desktop::getInstance().getNumComponents();
            restoreToolWindowsState (layout);
            Xm190Kit::settle (40);
            kit.check ("off: a project whose saved layout has it open brings no window, no empty one either",
                       findToolWindow ("tracker") == nullptr && juce::Desktop::getInstance().getNumComponents() == windowsWas);
            closeTracker();
            kit.check ("the switch is kept", workflowextras::uiOptionsText().contains ("trackerShown=0"));
            look ("off", false);
            picture ("off");

            // Shift+F7 is free: nothing has it, another action may take it, and no conflict is told
            {
                auto& map = ui.keyMapForCheck();
                const std::string own = "view.tempoTapper";
                const auto ownWas = map.chordsFor (own);
                kit.check ("off: Shift+F7 is free", map.find (key, keys::Context::global, false).empty() && map.actionsWith (key, keys::Context::global, own).empty());
                map.setChords (own, { key });
                kit.check ("off: it runs the user's action", map.find (key, keys::Context::global, false) == own && map.shadowedBy (key, own).empty());
                const auto clash = map.conflicts();
                kit.check ("off: no conflict", std::none_of (clash.begin(), clash.end(), [&own] (const auto& c) { return c.first == own || c.second == own; }));
                // the user's key wins when the Tracker comes back, and Manage shortcuts can say so
                workflowextras::setExtra ("general.tracker", true);
                kit.check ("on again: the user's own key stays his", map.findUserBound (key, keys::Context::global, false) == own);
                kit.check ("on again: the shared key is told", ! map.actionsWith (key, keys::Context::global, own).empty());
                map.setChords (own, ownWas);
                workflowextras::setExtra ("general.tracker", false);
                Xm190Kit::settle (20);
            }

            // the song keeps its notes and the Tracker's own view settings, and a module still opens
            {
                AudioEngine other (false);
                juce::String why;
                const auto back = ProjectFile::fromJson (plainText, why);
                kit.check ("off: a project's text is the same", back.has_value() && back->tracker.rowsPerBeat == 8 && back->tracker.showPan && ProjectFile::toJson (*back) == plainText, why);
                std::vector<std::uint8_t> mod (1084 + 1024 + 128, 0);
                std::memcpy (mod.data(), "round193d", 9);
                mod[20 + 23] = 64, mod[20 + 25] = 64, mod[20 + 29] = 1;
                for (int k = 1; k < 31; ++k)
                    mod[(std::size_t) (20 + k * 30 + 29)] = 1;
                mod[950] = 1, mod[951] = 127;
                std::memcpy (mod.data() + 1080, "M.K.", 4);
                mod[1084] = 0x01, mod[1085] = 0xAC, mod[1086] = 0x10;
                for (int i = 0; i < 128; ++i)
                    mod[(std::size_t) (1084 + 1024 + i)] = (std::uint8_t) (std::int8_t) std::lround (90.0 * std::sin (i * 0.39));
                const auto folder = juce::File::createTempFile ("lynx-tracker193d");
                folder.createDirectory();
                const auto file = folder.getChildFile ("one note.mod");
                file.replaceWithData (mod.data(), mod.size());
                juce::String error;
                kit.check ("off: a .mod opens with its note", other.importFlpFile (file, error) && other.getSong().patterns.front().notes.size() == 1, error);
                folder.deleteRecursively();
            }

            workflowextras::setExtra ("general.tracker", true);
            Xm190Kit::settle (40);
            restoreToolWindowsState (layout);
            Xm190Kit::settle (40);
            kit.check ("on again: that layout opens it", isTrackerOpen());
            closeTracker();
            look ("on again", true);
            closeTracker();
        }
        if (shownWas)
            workflowextras::setExtra ("general.tracker", *shownWas);
        simpletracks::trackerTab = tabWas;
        layoutstyle::setCurrent (styleWas);
        setToolWindowReopener (placesWas);
        Xm190Kit::closeModals();
        return kit.result;
#endif
    }
