    // Round 190zc-W (0.1.35 batch B13, tool windows): FL's event editor Edit menu with "Relocate events" / "Auto smoothing"
    // (REA in docs/analise/REA_rodada190zcW.md), Manage shortcuts' Export... / Import... and "All actions", the command
    // palette (no "Everywhere" column, the query kept, Copy name and keys), the Finish dock ("Mastering", the no-room box's
    // action, the greyed controls' reason, its menu and a dropped reference), the Plugin performance monitor (row actions,
    // the empty table's cases), the plugin picker's empty list, the tracker's Edit mode, the Touch keyboard's place,
    // Customize (pins in words, a dead pin, a dragged panel row), view.lyrics, the video problem boxes and the background
    // video probe. Included in the app class of Main.cpp; --round190zcWtest <report> [<shot prefix>] and --selftest
    // "round190zcW". Opens no menu on screen and leaves no modal behind (CI runs it without LYNX_TEST_MODE). Shots (with a
    // prefix): <prefix>-<name>.png and @150.png.
    juce::String zcwShots;
    void zcwSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (zcwShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (zcwShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190zcWCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zcwShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
               #if JUCE_LINUX || JUCE_WINDOWS // (juce::detail's pump is declared for these two only)
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #elif JUCE_MAC
                // (integration 190zi: macOS too, as Stab190rpCheck.inc does: JUCE's messages come from a CFRunLoop source
                // there. Without it the App macOS self-test failed "acc5ed Esc closes the palette" and "4a5a54 the
                // background probe answers on the message thread": nothing posted to the message thread ran)
                for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
               #endif
                juce::Thread::sleep (2);
            }
        };
        // a menu's item by its text, without its key column and its accelerator mark (core/MenuMnemonic.h: U+0001 before
        // the letter, or " (<mark>K)" appended when the translation has no such letter)
        const auto plain = [] (const juce::String& shown) {
            auto t = shown.upToFirstOccurrenceOf ("\t", false, false);
            const juce::String mark = juce::String::charToString ((juce::juce_wchar) 1);
            if (const auto at = t.indexOf (" (" + mark); at >= 0)
                t = t.substring (0, at);
            return t.removeCharacters (mark);
        };
        const auto findItem = [plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto findDeep = [plain] (const juce::PopupMenu& menu, const juce::String& text) {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (plain (it.getItem().text) == text)
                    return true;
            return false;
        };
        const auto runItem = [&] (const juce::PopupMenu& menu, const juce::String& text) {
            if (const auto* item = findItem (menu, text); item != nullptr && item->isEnabled && item->action)
            {
                item->action();
                return true;
            }
            return false;
        };
        const auto before = layoutstyle::current();
        const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190zcW-" + juce::String (juce::Time::currentTimeMillis()));
        scratch.createDirectory();

        // ---- C-eventEditor 2a7f23 / c7adf7: FL's Edit menu, Relocate events (default on), Auto smoothing (default off)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            const AutomationTarget volume { AutomationTargetKind::mixerVolume, 1, 0, 0 };
            engine.editSong ([&volume] (Song& s) {
                auto& lane = eventedit::laneFor (s.activePattern(), volume);
                lane.events = { { 0, 0.1f }, { 24, 0.2f }, { 48, 0.3f }, { 72, 0.4f } };
            });
            settle (30);
            const auto savedFl = flsettings::serialise(); // (put back at the end: the user's own FL options)
            const auto restoreFl = [&savedFl] {
                flsettings::reset();
                for (const auto& line : juce::StringArray::fromLines (juce::String (savedFl)))
                    if (line.contains ("="))
                        flsettings::parse (line.upToFirstOccurrenceOf ("=", false, false).toStdString(), line.fromFirstOccurrenceOf ("=", false, false).toStdString());
            };
            flsettings::reset();
            check ("2a7f23 FL's defaults: Relocate events on, Auto smoothing off", flsettings::options().eventRelocate.load() && ! flsettings::options().eventAutoSmooth.load());
            const auto key = "eventeditor:" + juce::String ((int) volume.kind) + ":" + juce::String (volume.index) + ":" + juce::String (volume.slot) + ":"
                             + juce::String (volume.param);
            openEventEditor (engine, volume);
            settle (60);
            auto* window = findToolWindow (key);
            auto* editor = window != nullptr ? window->getContentComponent() : nullptr;
            check ("2a7f23 the event editor opens", editor != nullptr);
            check ("30e2d2 it is resizable", window != nullptr && window->isResizable());
            if (editor != nullptr)
            {
                const auto file = eventEditorFileMenuForCheck (*editor);
                for (const auto* text : { "Open automation...", "Browse automations", "Save automation as...", "Import MIDI file...", "Paste from MIDI clipboard...",
                                          "Export as score sheet..." })
                    check (juce::String ("c7adf7 the File menu has ") + text, findItem (file, tr (text)) != nullptr);
                const auto edit = eventEditorEditMenuForCheck (*editor);
                for (const auto* text : { "Cut", "Copy", "Paste", "Delete", "Select all", "Insert space", "Delete space", "Relocate events", "Auto smoothing" })
                    check (juce::String ("2a7f23 the Edit menu has ") + text, findItem (edit, tr (text)) != nullptr);
                const auto* relocate = findItem (edit, tr ("Relocate events"));
                check ("2a7f23 Relocate events is ticked", relocate != nullptr && relocate->isTicked);

                // Cut with Relocate on: the gap closes (FL's default)
                eventEditorSelectForCheck (*editor, 24, 48);
                check ("2a7f23 Cut runs", runItem (eventEditorEditMenuForCheck (*editor), tr ("Cut")));
                settle (30);
                auto lane = eventEditorLaneForCheck (*editor);
                check ("2a7f23 Cut with Relocate events on closes the gap", lane.size() == 3u && lane[1].tick == 24 && std::abs (lane[1].value - 0.3f) < 1e-6f,
                       juce::String ((int) lane.size()));
                // Paste back at 24: with Relocate on it makes room again
                eventEditorSelectForCheck (*editor, 24, 48);
                check ("2a7f23 Paste runs", runItem (eventEditorEditMenuForCheck (*editor), tr ("Paste")));
                settle (30);
                lane = eventEditorLaneForCheck (*editor);
                check ("2a7f23 Paste with Relocate events on inserts", lane.size() == 4u && lane[1].tick == 24 && std::abs (lane[1].value - 0.2f) < 1e-6f
                                                                           && lane[2].tick == 48 && std::abs (lane[2].value - 0.3f) < 1e-6f,
                       juce::String ((int) lane.size()));
                // Relocate off through its menu item: Delete leaves the gap
                check ("2a7f23 Relocate events switches off", runItem (eventEditorEditMenuForCheck (*editor), tr ("Relocate events"))
                                                                  && ! flsettings::options().eventRelocate.load());
                eventEditorSelectForCheck (*editor, 24, 48);
                check ("2a7f23 Delete runs", runItem (eventEditorEditMenuForCheck (*editor), tr ("Delete")));
                settle (30);
                lane = eventEditorLaneForCheck (*editor);
                check ("2a7f23 Delete with Relocate events off leaves the gap", lane.size() == 3u && lane[1].tick == 48, juce::String ((int) lane.size()));
                eventEditorSelectForCheck (*editor, 24, 48);
                check ("c7adf7 Insert space runs", runItem (eventEditorEditMenuForCheck (*editor), tr ("Insert space")));
                settle (30);
                lane = eventEditorLaneForCheck (*editor);
                check ("c7adf7 Insert space moves the later events", lane.size() == 3u && lane[1].tick == 72, juce::String (lane.size() > 1 ? lane[1].tick : -1));
                check ("c7adf7 Delete space runs", runItem (eventEditorEditMenuForCheck (*editor), tr ("Delete space")));
                settle (30);
                lane = eventEditorLaneForCheck (*editor);
                check ("c7adf7 Delete space moves them back", lane.size() == 3u && lane[1].tick == 48);
                check ("c7adf7 Select all runs", runItem (eventEditorEditMenuForCheck (*editor), tr ("Select all")));
                check ("c7adf7 Copy runs", runItem (eventEditorEditMenuForCheck (*editor), tr ("Copy")));
                check ("2a7f23 Auto smoothing switches on", runItem (eventEditorEditMenuForCheck (*editor), tr ("Auto smoothing"))
                                                               && flsettings::options().eventAutoSmooth.load());
                check ("2a7f23 the Auto smoothing item shows it ticked", findItem (eventEditorEditMenuForCheck (*editor), tr ("Auto smoothing")) != nullptr
                                                                             && findItem (eventEditorEditMenuForCheck (*editor), tr ("Auto smoothing"))->isTicked);
                const auto text = flsettings::serialise();
                check ("2a7f23 both switches are kept in the user's settings", text.find ("flEventRelocate=0") != std::string::npos
                                                                                   && text.find ("flEventAutoSmooth=1") != std::string::npos);
                if (window != nullptr && zcwShots.isNotEmpty())
                {
                    window->setSize (980, 440);
                    settle (40);
                    zcwSnap (*editor, {}, "eventeditor");
                }
            }
            restoreFl();
            closeToolWindow (key);
            settle (40);
        }

        // ---- C-shortcuts 0dcb4c / 256138: "All actions", Export... / Import...
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (900, 620);
            juce::ComboBox* where = nullptr;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* box = dynamic_cast<juce::ComboBox*> (child); box != nullptr && where == nullptr)
                        where = box;
                    walk (*child);
                }
            };
            walk (*panel);
            check ("0dcb4c the place filter's first item is All actions", where != nullptr && where->getItemText (0) == tr ("All actions"),
                   where != nullptr ? where->getItemText (0) : juce::String());
            const auto exported = scratch.getChildFile ("keys-export.json");
            check ("256138 Export... writes the shortcuts", shortcutExportForCheck (*panel, exported).isEmpty() && exported.existsAsFile());
            const auto bad = scratch.getChildFile ("not-keys.json");
            bad.replaceWithText ("hello");
            const auto badText = shortcutImportForCheck (*panel, bad);
            check ("256138 Import... of another file names the cause and what to choose", badText.contains (bad.getFileName()) && badText.contains (tr ("Export...")), badText);
            check ("256138 Import... reads an exported file", shortcutImportForCheck (*panel, exported).isEmpty());
            zcwSnap (*panel, {}, "shortcuts");
        }

        // ---- C-palette 4ec475 / acc5ed / 08f02a, C-customize e8394c / 37bc6f, view.lyrics (6c6cf2), Plugin monitor rows (fb5edd)
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            settle (80);

            main->showActionSearchForCheck();
            settle (40);
            auto* palette = main->actionSearchForSnapshot();
            check ("acc5ed the palette opens", palette != nullptr);
            if (palette != nullptr)
            {
                palette->setQuery ("tempo");
                settle (20);
                const auto menu = palette->rowMenuForCheck (0);
                check ("08f02a a row's menu has Copy name and keys", findItem (menu, tr ("Copy name and keys")) != nullptr);
                juce::SystemClipboard::copyTextToClipboard ({});
                runItem (menu, tr ("Copy name and keys"));
                const auto copied = juce::SystemClipboard::getTextFromClipboard();
                check ("08f02a Copy name and keys copies the name", copied.isNotEmpty(), copied);
                zcwSnap (*main, {}, "palette");
                palette->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                settle (60);
                check ("acc5ed Esc closes the palette", main->actionSearchForSnapshot() == nullptr);
                main->showActionSearchForCheck();
                settle (40);
                palette = main->actionSearchForSnapshot();
                check ("acc5ed the palette opens again with the last query", palette != nullptr && palette->query() == "tempo",
                       palette != nullptr ? palette->query() : juce::String());
                main->closeActionSearchForSnapshot();
                settle (20);
            }

            // view.lyrics: an action of the key map, the View menu's Lyrics item runs it
            check ("6c6cf2 view.lyrics is a key-map action without a default key", keys::findAction ("view.lyrics") != nullptr
                                                                                      && keys::findAction ("view.lyrics")->defaults.empty());
            const auto lyricsBefore = main->isLyricsShowing();
            main->runActionForSnapshot ("view.lyrics");
            settle (40);
            check ("6c6cf2 view.lyrics shows / hides the Lyrics panel", main->isLyricsShowing() != lyricsBefore);
            main->runActionForSnapshot ("view.lyrics");
            settle (40);
            if (auto* lyricsPanel = main->getLyricsPanelForSnapshot())
            {
                const auto exportMenu = lyricsPanel->exportMenu();
                for (const auto* text : { "Text file, positions as written...", "Text file, positions as times...", "Text file, without positions...",
                                          "Remove this line's position" })
                    check (juce::String ("11d4e3 the Lyrics export menu has ") + text, findItem (exportMenu, tr (text)) != nullptr);
            }
            else
                check ("11d4e3 the Lyrics panel opens", false);

            // Customize: the pins' places in words, a dead pin greyed, a panel row dragged
            auto host = main->customizeHostForSnapshot();
            check ("e8394c a pin's place is in words", host.pinPlace != nullptr && host.pinPlace ("view.notes").isNotEmpty() && ! host.pinPlace ("view.notes").contains ("view."),
                   host.pinPlace != nullptr ? host.pinPlace ("view.notes") : juce::String());
            check ("e8394c a pin whose action is gone has no place (shown greyed: not available now)",
                   host.pinPlace != nullptr && host.pinPlace ("menu:No such menu > Gone").isEmpty());
            main->pinActionForSnapshot ("view.notes", trc ("@notes window: Notes"));
            main->pinActionForSnapshot ("menu:No such menu > Gone", "Gone");
            main->showCustomizeForSnapshot (0);
            settle (80);
            if (auto* custom = main->customizeForSnapshot())
            {
                check ("37bc6f a panel row is dragged down two rows", custom->dragRowForCheck (0, 2));
                check ("37bc6f and back up", custom->dragRowForCheck (2, 0));
                custom->showTab (1);
                settle (30);
                zcwSnap (*custom, {}, "customize-pins");
            }
            else
                check ("37bc6f Customize opens", false);
            main->pinActionForSnapshot ("view.notes", trc ("@notes window: Notes")); // (unpinned again)
            main->pinActionForSnapshot ("menu:No such menu > Gone", "Gone");

            // the Plugin performance monitor's rows act on their plugin (hooks the main window set)
            check ("fb5edd the main window gives the monitor its row actions", PluginMonitorHooks::openChannel != nullptr && PluginMonitorHooks::openEffect != nullptr
                                                                                  && PluginMonitorHooks::showInMixer != nullptr);
            main.reset();
            settle (40);
            check ("fb5edd the hooks go with the main window", PluginMonitorHooks::openChannel == nullptr);
        }

        // ---- C-pluginMonitor fb5edd / cbbc63 / c01379 (sample measurements)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto panel = makePluginMonitorPanel (engine);
            panel->setSize (900, 420);
            int opened = -1, shown = -1;
            PluginMonitorHooks::openChannel = [&opened] (int c) { opened = c; };
            PluginMonitorHooks::openEffect = [&opened] (int t, int s) { opened = 1000 + t * 100 + s; };
            PluginMonitorHooks::showInMixer = [&shown] (int t) { shown = t; };
            check ("fb5edd a row's Open opens its plugin", pluginMonitorRowCommandForCheck (*panel, 0, 0) && opened >= 0, juce::String (opened));
            auto showable = false;
            for (int row = 0; row < 8 && ! showable; ++row)
                showable = pluginMonitorRowCommandForCheck (*panel, row, 2);
            check ("fb5edd a row's Show in Mixer shows its insert", showable && shown >= 0, juce::String (shown));
            PluginMonitorHooks::openChannel = nullptr;
            PluginMonitorHooks::openEffect = nullptr;
            PluginMonitorHooks::showInMixer = nullptr;
            const auto none = pluginMonitorEmptyTextForCheck (*panel, "zzqqxx", false);
            check ("cbbc63 no match names the Find text and what to do", none.contains ("zzqqxx") && none.contains (tr ("Find")), none);
            zcwSnap (*panel, {}, "plugin-monitor-nomatch");
            check ("c01379 cleared again the table has rows", pluginMonitorEmptyTextForCheck (*panel, {}, false).isEmpty());
        }

        // ---- C-pluginManager eef970: the row menus (sample rows: one failed)
        {
            AudioEngine engine { false };
            auto panel = makePluginManagerPanelForShot (engine, {}, "a sample reason");
            panel->setSize (1000, 600);
            const auto failed = pluginManagerRowMenuForCheck (*panel, true);
            for (const auto* text : { "Try again (scan this file now)", "Remove from the list", "Show in folder", "Copy path" })
                check (juce::String ("eef970 a failed plugin's menu has ") + text, findItem (failed, tr (text)) != nullptr);
            const auto fine = pluginManagerRowMenuForCheck (*panel, false);
            for (const auto* text : { "Favorite", "Hide from the plugin lists" })
                check (juce::String ("eef970 a plugin's menu has ") + text, findItem (fine, tr (text)) != nullptr);
            zcwSnap (*panel, {}, "plugin-manager");
        }

        // ---- C-loopBrowser eee64a / 4f8f08: a Loop Starter channel's menu (FL's dice menu, its arrow button: flchg-0150)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            engine.editSong ([] (Song& s) {
                if (! s.channels.empty())
                    s.channels[0].loopStarterPattern = 0;
            });
            juce::PopupMenu menu;
            loopstarterui::addChannelMenu (menu, engine, 0);
            check ("eee64a a Loop Starter channel's menu has Loop Starter", findItem (menu, tr ("Loop Starter")) != nullptr);
            for (const auto* text : { "Sound", "Replace sample", "Generate steps", "Locked", "One-shot category" })
                check (juce::String ("eee64a its Loop Starter menu has ") + text, findDeep (menu, tr (text)));
        }

        // ---- C-pluginPicker 899b2a / 0ad34a: the empty list says why and what to do
        {
            AudioEngine engine { false };
            const auto text = pluginPickerEmptyTextForCheck (engine, false, "zzqqxx");
            check ("899b2a an empty search result names the search and the next step", text.contains ("zzqqxx"), text);
        }

        // ---- C-finishDock 719bda / 08cd58 / bec292 / f58db3 / 0c4aa9
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            int master = 0;
            juce::File dropped;
            FinishDock::Saving saving;
            saving.referenceMatch = [] {};
            saving.showMaster = [&master] { ++master; };
            saving.referenceMatchWith = [&dropped] (const juce::File& f) { dropped = f; };
            FinishDock dock (engine, {}, saving);
            dock.setSize (420, 860);
            dock.refresh();
            check ("08cd58 the dock is called Mastering", dock.getTitle() == tr ("Mastering"), dock.getTitle());
            juce::Button* hear = nullptr;
            for (auto* c : dock.getChildren())
                if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->getButtonText() == tr ("Hear without"))
                    hear = b;
            check ("bec292 Hear without is greyed with its reason before a look is chosen", hear != nullptr && ! hear->isEnabled()
                                                                                                && hear->getTooltip().contains (tr ("Choose a look first: this works on the chosen look.")));
            zcwSnap (dock, {}, "finish-dock");
            check ("0c4aa9 Hear without's menu has Same loudness as with the look", findItem (dock.hearMenu(), tr ("Same loudness as with the look")) != nullptr);
            const auto menu = dock.dockMenuForCheck();
            for (const auto* text : { "Match a reference track...", "Hear without", "Fade out the end", "Remove look" })
                check (juce::String ("0c4aa9 the dock's menu has ") + text, findItem (menu, tr (text)) != nullptr);
            check ("f58db3 an audio file can be dropped on the dock", dock.isInterestedInFileDrag ({ "/x/reference.wav" }) && ! dock.isInterestedInFileDrag ({ "/x/notes.txt" }));
            dock.filesDropped ({ "/x/reference.wav" }, 10, 10);
            check ("f58db3 the dropped file goes to Reference match", dropped.getFileName() == "reference.wav");
            // no room on the Master: the box offers the Mixer (answered here)
            engine.editSong ([] (Song& s) {
                auto& fx = s.mixer[0].effects;
                fx.clear();
                for (int i = 0; i < maxEffectSlots; ++i)
                {
                    EffectSlot e;
                    e.kind = EffectKind::eq;
                    e.row = i;
                    fx.push_back (e);
                }
            });
            FinishDock::noRoomAnswerForCheck = [] { return 1; };
            dock.chooseForCheck (1);
            FinishDock::noRoomAnswerForCheck = nullptr;
            check ("719bda no room for the look: Show the Master opens the Mixer on it", master == 1, juce::String (master));
        }

        // ---- C-tracker 5611d9: Edit on is said in the hint bar and framed on the grid
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            TrackerComponent tracker (engine);
            tracker.setSize (900, 420);
            tracker.setEditForCheck (true);
            check ("5611d9 Edit on is said first in the hint bar", tracker.hintForCheck().startsWith (tr ("Edit on: typing writes into the pattern"))
                                                                      || tracker.hintForCheck().startsWith (tr ("No notes in this pattern yet: select a channel in the Channel rack, turn Edit on and type notes")),
                   tracker.hintForCheck());
            zcwSnap (tracker, {}, "tracker-edit");
            tracker.setEditForCheck (false);
            check ("5611d9 Edit off: not said", ! tracker.hintForCheck().startsWith (tr ("Edit on: typing writes into the pattern")));
        }

        // ---- C-touchKeyboard db6c5f: it reopens where it was closed, at its size
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            forgetToolWindowPlace ("touch-keyboard");
            toggleTouchKeyboard (engine);
            settle (60);
            auto* window = findToolWindow ("touch-keyboard");
            check ("db6c5f the Touch keyboard opens, resizable", window != nullptr && window->isResizable());
            juce::Rectangle<int> placed;
            if (window != nullptr)
            {
                // (round 190zc lead: inside the screen's work area, so a small screen, such as the Windows CI runner's, does not
                // move it back on screen when it reopens)
                const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (window->getBounds());
                const auto area = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1920, 1080);
                const auto w = juce::jmin (window->getWidth() + 60, area.getWidth() - 80);
                window->setBounds (area.getX() + 37, area.getY() + 120, w, window->getHeight() + 20);
                placed = window->getBounds();
                if (auto* content = window->getContentComponent())
                    zcwSnap (*content, {}, "touch-keyboard");
            }
            toggleTouchKeyboard (engine); // (closed: its place is remembered)
            settle (60);
            toggleTouchKeyboard (engine);
            settle (60);
            window = findToolWindow ("touch-keyboard");
            // (integration 190zi: within 1 px of the place: on the CI's window-manager leg (openbox, 200 %) the window came
            // back at x 38 for 37, the scaled place rounded through the native pixels; the size is exact)
            const auto near = [&placed] (juce::Rectangle<int> r) {
                return r.getWidth() == placed.getWidth() && r.getHeight() == placed.getHeight() && std::abs (r.getX() - placed.getX()) <= 1 && std::abs (r.getY() - placed.getY()) <= 1;
            };
            check ("db6c5f it reopens at its place and size, not at the bottom again", window != nullptr && near (window->getBounds()),
                   window != nullptr ? window->getBounds().toString() + " vs " + placed.toString() : juce::String());
            if (window != nullptr)
            {
                const auto* limits = window->getConstrainer();
                check ("db6c5f it can be made smaller again, down to its controls' width (not the remembered size)",
                       limits != nullptr && limits->getMinimumWidth() < placed.getWidth() && limits->getMinimumWidth() >= 900,
                       limits != nullptr ? juce::String (limits->getMinimumWidth()) : juce::String());
            }
            toggleTouchKeyboard (engine);
            settle (40);
            forgetToolWindowPlace ("touch-keyboard");
        }

        // ---- C-videoTracks 763da0 / 4a5a54: the problem boxes name ffmpeg and offer Locate; the probe runs on a thread
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            const auto fake = scratch.getChildFile ("not-a-video.mp4");
            fake.replaceWithText ("this is no video");
            videoProblemBoxForCheck ([] { return 0; });
            const auto imported = videotracks::importVideo (engine, fake, 0.0);
            const auto text = videoProblemBoxForCheck (nullptr);
            check ("763da0 a file no decoder reads is not imported, and the box says why", ! imported && text.contains (fake.getFileName()), text);
            check ("763da0 without ffmpeg the box offers Locate ffmpeg...", findFfmpeg().existsAsFile() || text.startsWith ("[Locate ffmpeg] "), text);
            auto ready = std::make_shared<std::atomic<bool>> (false); // (shared: a late answer finds it)
            const auto other = scratch.getChildFile ("other.mp4");
            other.replaceWithText ("still no video");
            media::Probe probed;
            check ("4a5a54 nothing is known of a new file", ! media::probeCached (other.getFullPathName(), probed));
            media::probeInBackground (other.getFullPathName(), [ready] { ready->store (true); });
            for (int i = 0; i < 300 && ! ready->load(); ++i)
                settle (10);
            check ("4a5a54 the background probe answers on the message thread", ready->load());
            check ("4a5a54 and its result is kept", media::probeCached (other.getFullPathName(), probed) && ! probed.info.hasVideo);
            media::clearCaches();
        }

        scratch.deleteRecursively();
        layoutstyle::setCurrent (before);
        return result;
    }
