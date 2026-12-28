    // --slowdisk192b <report>  (round 192b; Linux, with LD_PRELOAD=slowdisk.so from tests/slowdisk, LYNX_SLOWDISK="Plugin
    // database:Templates:session-192b" and a fresh profile): the menus, the search palette and the Browser never ask a disk on the message
    // thread. The library counts the file calls the message thread makes in the Plugin database and the templates folder, and
    // makes each one slow; the check opens each menu once and expects none, then that what changed on the disk is shown
    // the next time. Included in the app class of Main.cpp; not part of --selftest (it needs the library).
    bool runSlowDisk192b (const juce::File& report)
    {
        using namespace lynx;
        juce::String log;
        bool allOk = true;
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            allOk = allOk && ok;
        };
       #if JUCE_LINUX
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto callsNow = reinterpret_cast<int (*)()> (dlsym (RTLD_DEFAULT, "lynx_slowdisk_calls"));
        check ("the slow disk library is loaded", callsNow != nullptr);
        if (callsNow != nullptr)
        {
            // 150 templates of the user, every third with a title of its own
            const auto templates = userTemplatesFolder();
            for (int i = 0; i < 150; ++i)
            {
                const auto folder = i < 100 ? templates : templates.getChildFile ("Drums");
                const auto name = "Beat " + juce::String (i).paddedLeft ('0', 3);
                folder.createDirectory();
                folder.getChildFile (name + ProjectFile::extension).replaceWithText ("{}");
                if (i % 3 == 0)
                    folder.getChildFile (name + ".nfo").replaceWithText ("Title=Titled " + juce::String (i) + "\r\nDescription=Made here\r\n");
            }
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1400, 900);
            quickpick::installPluginDatabase (engine);
            auto& host = engine.getPluginHost();
            const auto root = quickpick::pluginDatabaseFolder().getFullPathName().toStdString();
            const auto pump = [&engine] (int ms, const std::function<bool()>& until = {}) {
                for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
                {
                    engine.dispatchPendingMessages();
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    if (until && until())
                        break;
                    juce::Thread::sleep (5);
                }
            };
            const std::function<bool (const juce::PopupMenu&, const juce::String&)> lists = [&lists] (const juce::PopupMenu& menu, const juce::String& text) {
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    if (it.getItem().text == text || (it.getItem().subMenu != nullptr && lists (*it.getItem().subMenu, text)))
                        return true;
                return false;
            };
            const auto fileMenu = [&ui] { return ui.barMenuForCheck (0, ui.getMenuNamesForSnapshot()[0]); };
            pump (20000, [&] { return host.databaseFolders().effects.size() > 0 && lists (fileMenu(), "Beat 100"); });
            pump (500);

            const auto measure = [&] (const juce::String& what, const std::function<void()>& act) {
                const auto before = callsNow();
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                act();
                const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
                const auto calls = callsNow() - before;
                check (what + " asks no disk on the message thread", calls == 0, juce::String (calls) + " file calls, " + juce::String (ms, 1) + " ms");
            };
            const auto plus = [&engine] {
                juce::PopupMenu menu;
                quickpick::addGeneratorMenu (menu, engine, [] (ChannelDef) {}, [] {}, nullptr, nullptr);
                return menu;
            };

            // --- the templates
            juce::PopupMenu menu;
            measure ("the File menu", [&] { menu = fileMenu(); });
            check ("... and lists the templates, by their titles", lists (menu, "Beat 001") && lists (menu, "Titled 0") && lists (menu, "Titled 102") && ! lists (menu, "Beat 000"));
            pump (300);
            std::size_t found = 0;
            measure ("the search palette", [&] { found = ui.paletteItemsForCheck().size(); });
            check ("... and lists commands", found > 100, juce::String ((int) found));
            measure ("the list for Settings and the New project window", [&] {
                for (const auto& choice : availableTemplates (true))
                    juce::ignoreUnused (templateChoiceName (choice), templateNfoOf (choice));
            });
            pump (300);
            templates.getChildFile (juce::String ("Added later") + ProjectFile::extension).replaceWithText ("{}");
            measure ("the File menu after a template was added in the file manager", [&] { menu = fileMenu(); });
            pump (5000, [&] { return lists (fileMenu(), "Added later"); });
            measure ("the File menu once more", [&] { menu = fileMenu(); });
            check ("... and now lists the added template", lists (menu, "Added later"));

            // --- the Plugin database
            for (const auto* what : { "the Channel rack's + menu", "the Mixer's effect menu" })
            {
                quickpick::markPluginDatabaseChanged();
                measure (juce::String (what) + " after a change in the Plugin database", [&] {
                    juce::PopupMenu m;
                    if (what[4] == 'C')
                        m = plus();
                    else
                        quickpick::addFolderGroups (m, engine, std::function<void (EffectSlot)> ([] (EffectSlot) {}));
                    check (juce::String (what) + " is not empty", m.getNumItems() > 0, juce::String (m.getNumItems()) + " items");
                });
                pump (1500);
            }
            auto& browser = ui.getBrowserForSnapshot();
            browser.showPluginDatabaseForSnapshot();
            pump (500);
            measure ("the right-click menus of a folder and a plugin in the Browser", [&] { browser.pluginDatabaseMenusForSnapshot(); });
            pump (1500);

            // a change made in LYNX reaches the folder, and stays in LYNX
            const std::string key = "lynx:fx:LYNX Limiter";
            std::string effect;
            for (const auto& e : quickpick::effectEntries (engine))
                if (e.folder != 3 && (effect.empty() || e.key == key))
                    effect = e.key;
            measure ("a plugin renamed in LYNX", [&] { host.setPluginName (effect, "My effect"); });
            check ("... has its name at once", quickpick::shownName (engine, effect, "x") == "My effect");
            measure ("a plugin moved to a folder in LYNX", [&] {
                auto folders = host.databaseFolders();
                plugincatalog::moveToFolder (folders, false, effect, "Mine/Best");
                host.setDatabaseFolders (folders);
            });
            const auto entry = [&] { return juce::File (utf8text::toJuce (plugindb::entryFile (root, effect, false))); };
            pump (3000);
            check ("... both are in the folder on disk", entry().getFullPathName().endsWith ("Effects/Mine/Best/My effect.lynxplugin"), entry().getFullPathName());
            check ("... and in LYNX still", quickpick::shownName (engine, effect, "x") == "My effect" && host.databaseFolders().of.count (effect) > 0
                                                && host.databaseFolders().of.at (effect) == "Mine/Best");

            // a change made in the file manager reaches LYNX
            const auto from = entry();
            const auto to = from.getParentDirectory().getParentDirectory().getChildFile ("Renamed outside.lynxplugin");
            check ("the entry moved and renamed on disk", from.moveFileTo (to));
            quickpick::markPluginDatabaseChanged();
            measure ("the folder read again after it", [&] { quickpick::refreshPluginDatabase (engine, true); });
            pump (5000, [&] { return quickpick::shownName (engine, effect, "x") == "Renamed outside"; });
            check ("... LYNX has the new name and folder", quickpick::shownName (engine, effect, "x") == "Renamed outside" && host.databaseFolders().of.count (effect) > 0
                                                               && host.databaseFolders().of.at (effect) == "Mine");
            // the steps kept for a report after a crash: a click made LYNX wait for this file (8.9 s on a busy disk)
            const auto steps = platform::settingsFile ("session-192b.txt");
            const auto before = callsNow();
            crashguard::beginSession (steps.getFullPathName().toStdString(), "LYNX session\n");
            crashguard::note ("first step");
            crashguard::setSessionInfo ("audio", "a device");
            crashguard::notePlugin ("a plugin");
            crashguard::note ("last step");
            const auto made = callsNow() - before;
            const auto text = steps.loadFileAsString(); // (at once: the process may die right after a step)
            check ("the steps for a crash report ask no disk on the message thread", made == 0, juce::String (made) + " file calls");
            check ("... and are on file when note() returns", text.contains ("first step") && text.contains ("info.audio=a device") && text.contains ("plugin=a plugin") && text.contains ("last step"), text);
            crashguard::endSession();
            check ("... and are gone after a clean end", ! steps.existsAsFile());
            // a disk that does not answer: opening a pipe waits until somebody reads it, here a thread, 1.5 s later
            const auto slowSteps = platform::settingsFile ("session-192b-slow.txt").getFullPathName().toStdString();
            const auto pipe = slowSteps + ".new"; // (where the writer opens its file)
            if (::mkfifo (pipe.c_str(), 0600) == 0)
            {
                std::thread reader ([pipe] {
                    std::this_thread::sleep_for (std::chrono::milliseconds (1500));
                    if (const auto h = ::open (pipe.c_str(), O_RDONLY); h >= 0)
                    {
                        char bytes[4096];
                        while (::read (h, bytes, sizeof (bytes)) > 0) {}
                        ::close (h);
                    }
                });
                const auto start = juce::Time::getMillisecondCounterHiRes();
                crashguard::beginSession (slowSteps, "LYNX session\n");
                auto ms = juce::Time::getMillisecondCounterHiRes() - start;
                for (int i = 0; i < 30 && ms < 500.0; ++i) // (thirty more while the same write waits)
                {
                    crashguard::note ("step " + std::to_string (i));
                    ms = juce::Time::getMillisecondCounterHiRes() - start;
                }
                crashguard::endSession();
                reader.join();
                check ("thirty steps wait no longer than a moment for a disk that does not answer", ms < 500.0, juce::String (ms, 0) + " ms");
            }
            else
                check ("the pipe for the disk that does not answer was made", false);
        }
       #else
        check ("this check runs on Linux only", false);
       #endif
        report.replaceWithText (log + "slowdisk192b=" + (allOk ? "OK" : "FAILED") + "\n");
        return allOk;
    }

    // --slowwrites192b <report>  (round 192b step 3d; Linux, LD_PRELOAD=slowdisk.so, LYNX_SLOWSYNC_MS=500, a fresh profile):
    // the small settings files never hold the message thread while they are written to the disk (192c: the switch to the Simple
    // layout stood still 1 to 5 s on a busy disk). Every fsync takes half a second here; a layout switch and the settings make
    // none on the message thread. The last value wins, a reader sees it at once, a project is still on the disk when its save
    // returns. The last line asks for one more setting and quits: the caller checks that it is on the disk after LYNX ended.
    bool runSlowWrites192b (const juce::File& report)
    {
        using namespace lynx;
        juce::String log;
        bool allOk = true;
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            allOk = allOk && ok;
        };
       #if JUCE_LINUX
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto syncsNow = reinterpret_cast<int (*)()> (dlsym (RTLD_DEFAULT, "lynx_slowdisk_syncs"));
        check ("the slow disk library is loaded", syncsNow != nullptr);
        if (syncsNow != nullptr)
        {
            AudioEngine engine (false);
            const auto pump = [&engine] (int ms) {
                for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
                {
                    engine.dispatchPendingMessages();
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (5);
                }
            };
            const auto measure = [&] (const juce::String& what, const std::function<void()>& act, int thenPump = 0) {
                const auto before = syncsNow();
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                act();
                const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
                if (thenPump > 0)
                    pump (thenPump); // (what it leaves for the next turns of the message loop counts too)
                const auto syncs = syncsNow() - before;
                check (what + " waits for no disk on the message thread", syncs == 0, juce::String (syncs) + " syncs, " + juce::String (ms, 0) + " ms");
            };
            {
                std::unique_ptr<MainComponent> main;
                measure ("the main window's start", [&] {
                    main = std::make_unique<MainComponent> (engine, true); // (a profile's settings are read and written, as in the app)
                    main->setSize (1400, 900);
                }, 1500);
                auto& ui = *main;
                for (const auto& [name, style] : { std::pair<const char*, layoutstyle::Style> { "Simple", layoutstyle::Style::simple }, { "Clip-launch", layoutstyle::Style::clipLaunch },
                                                   { "Pattern", layoutstyle::Style::pattern }, { "Simple, once more", layoutstyle::Style::simple } })
                    measure ("the switch to the layout " + juce::String (name), [&, s = style] { ui.setLayoutStyle (s); }, 700);
                ui.setLayoutStyle (layoutstyle::Style::pattern);
                pump (700);
                for (const auto* action : { "view.toolbar", "view.touchKeyboard", "view.notes" })
                    for (const auto* turn : { "", ", back" })
                        measure ("the action " + juce::String (action) + turn, [&] { ui.runActionForSnapshot (action); }, 700);
            }
            measure ("the shortcut set", [] { saveShortcutSet (savedShortcutSet()); });
            measure ("the text size, eight times", [] {
                for (int percent = 100; percent <= 140; percent += 5)
                    theme::saveTextSize (percent);
            });
            check ("... is read back at once", theme::savedTextSize() == 140, juce::String (theme::savedTextSize()));
            measure ("the text size back to 100 %", [] { theme::saveTextSize (100); });
            check ("... is read back at once", theme::savedTextSize() == 100, juce::String (theme::savedTextSize()));
            measure ("a favourite plugin", [&engine] { engine.getPluginHost().setFavourite ("lynx:fx:LYNX Limiter", true); });
            measure ("the interface font", [] { theme::saveUiFont ("DejaVu Sans"); });
            check ("everything asked for is written on a flush", safewrite::flushPendingWrites (60000));
            check ("the text size's file is gone, not brought back by an earlier value", ! platform::settingsFile ("ui-text-size.txt").existsAsFile());
            check ("the font's file has the value", platform::settingsFile ("ui-font.txt").loadFileAsString().trim() == "DejaVu Sans");

            // the user's project keeps its safety: on the disk, synced, when the save returns
            const auto project = report.getSiblingFile ("slowwrites-project.lynx");
            const auto before = syncsNow();
            juce::String why;
            const auto saved = ProjectFile::save (engine.getSong(), project, why);
            check ("a project is synced to the disk before its save returns", saved && syncsNow() - before >= 1 && ProjectFile::load (project, why).has_value(),
                   juce::String (syncsNow() - before) + " syncs");
            theme::saveTextSize (125); // (still waiting when LYNX quits)
        }
       #else
        check ("this check runs on Linux only", false);
       #endif
        report.replaceWithText (log + "slowwrites192b=" + (allOk ? "OK" : "FAILED") + "\n");
        return allOk;
    }
