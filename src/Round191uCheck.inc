    // Round 191u (0.1.35, the discoverability package; study /mnt/e/lynx-work/ux036_191r/PROPOSAL.md § i). Included in the app
    // class of Main.cpp; --round191utest <report> and --selftest "round191u"; --round191ushot <folder> takes the pictures.
    //  Round 1: d1 the welcome card's choice sets "Detach all new plugins"; d2 the pop-out button (PluginWindows::popOutCheck);
    //           b3 the "What's new" notice lists core/FeatureMap.h's entries of this version; c1 Help › Work like ▸ and
    //           "Where are you coming from?..."; c2 View's "Layout: <name>" first, FL's View items in their order, and
    //           "menus.flExact" giving back 0.1.34's menus.

    // the texts of a menu's top-level rows ("---" a separator, "# x" a section header, "x >" a submenu)
    static juce::StringArray menuRows191u (const juce::PopupMenu& menu)
    {
        juce::StringArray rows;
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        {
            const auto& item = it.getItem();
            rows.add (item.isSeparator ? juce::String ("---") : item.isSectionHeader ? "# " + item.text : item.subMenu != nullptr ? item.text + " >" : item.text);
        }
        return rows;
    }

    static const juce::PopupMenu* subMenu191u (const juce::PopupMenu& menu, const juce::String& text)
    {
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            if (it.getItem().subMenu != nullptr && it.getItem().text == text)
                return it.getItem().subMenu.get();
        return nullptr;
    }

    juce::String round191uCheck (juce::String& log, const juce::File& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        const auto styleWas = layoutstyle::current();
        const auto flExactWas = discover::menusFlExact;
        discover::menusFlExact = false;
        const auto menuIndex = [] (MainComponent& ui, const juce::String& name) {
            const auto names = ui.getMenuNamesForSnapshot();
            return names.indexOf (name);
        };

        // ---- d1: the choice's plugin-window default (owner decision O5)
        {
            using onboarding::Choice;
            check ("d1 Live and the timeline DAWs float plugin windows, FL / BandLab / newcomers dock them",
                   onboarding::detachFor (Choice::live) && onboarding::detachFor (Choice::timeline) && ! onboarding::detachFor (Choice::fl)
                       && ! onboarding::detachFor (Choice::mobile) && ! onboarding::detachFor (Choice::newcomer) && ! onboarding::detachFor (Choice::none));
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            for (const auto c : { Choice::live, Choice::fl, Choice::timeline, Choice::mobile })
            {
                ui.applyWelcomeChoice (c);
                engine.dispatchPendingMessages();
                check ("d1 the welcome card's " + juce::String (onboarding::choiceId (c)) + " sets Detach all new plugins "
                           + (onboarding::detachFor (c) ? "on" : "off"),
                       engine.detachesNewPlugins() == onboarding::detachFor (c));
            }
            ui.applyWelcomeChoice (Choice::none);
            check ("d1 Skip leaves it as it is", ! engine.detachesNewPlugins());
            ui.setLayoutStyle (layoutstyle::Style::pattern);
        }

        // ---- c1: Help › Work like ▸ (no starter on a project with content) and "Where are you coming from?..."
        {
            using onboarding::Choice;
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            engine.dispatchPendingMessages();
            const auto help = ui.getMenuForSnapshot (menuIndex (ui, tr ("Help")));
            const auto rows = menuRows191u (help);
            check ("c1 Help starts with Work like > and Where are you coming from?...",
                   rows.size() > 2 && rows[0] == tr ("Work like") + " >" && rows[1] == tr ("Where are you coming from?..."), rows[0] + " | " + rows[1]);
            const auto* workLike = subMenu191u (help, tr ("Work like"));
            const auto items = workLike != nullptr ? menuRows191u (*workLike) : juce::StringArray();
            check ("c1 Work like lists the five choices", items.size() == 5 && items[0] == tr ("FL Studio") && items[1] == tr ("Ableton Live or Bitwig"),
                   items.joinIntoString (" | "));
            const auto before = engine.getSong();
            for (const auto c : { Choice::live, Choice::timeline, Choice::mobile, Choice::newcomer, Choice::fl })
            {
                ui.applyWorkLike (c);
                engine.dispatchPendingMessages();
                const auto& now = engine.getSong();
                check ("c1 Work like " + juce::String (onboarding::choiceId (c)) + ": its layout and plugin windows, nothing added to the project",
                       layoutstyle::current() == onboarding::layoutFor (c) && engine.detachesNewPlugins() == onboarding::detachFor (c)
                           && now.channels.size() == before.channels.size() && now.playlist.size() == before.playlist.size()
                           && now.playlistTracks.size() >= before.playlistTracks.size() && ui.next3ForSnapshot() == nullptr,
                       juce::String ((int) layoutstyle::current()) + " detach " + juce::String ((int) engine.detachesNewPlugins()) + " channels "
                           + juce::String ((int) now.channels.size()) + "/" + juce::String ((int) before.channels.size()));
            }
            bool found = false;
            for (const auto& item : ui.paletteItemsForCheck())
                found = found || (lynx::utf8text::toJuce (item.entry.text) == tr ("Ableton Live or Bitwig")
                                  && lynx::utf8text::toJuce (item.entry.where).contains (tr ("Work like")));
            check ("c1 the palette finds Work like's items", found);
            discover::menusFlExact = true;
            const auto oldHelp = menuRows191u (ui.getMenuForSnapshot (menuIndex (ui, tr ("Help"))));
            discover::menusFlExact = false;
            check ("c1 with FL-exact menus Help is 0.1.34's (Welcome..., no Work like)",
                   oldHelp.size() == rows.size() - 1 && oldHelp[0] == tr ("Welcome...") && ! oldHelp.contains (tr ("Work like") + " >"));
            juce::StringArray rest (rows), oldRest (oldHelp);
            rest.removeRange (0, 2);
            oldRest.remove (0);
            check ("c1 the rest of Help is unchanged", rest == oldRest);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
        }

        // ---- c2: View's "Layout: <name>" first in every layout; FL's View items keep their relative order
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch, layoutstyle::Style::simple })
            {
                ui.setLayoutStyle (style);
                engine.dispatchPendingMessages();
                const auto tag = juce::String (discover::layoutShortName (style));
                const auto view = ui.getMenuForSnapshot (menuIndex (ui, tr ("View")));
                const auto rows = menuRows191u (view);
                const auto head = tr ("Layout: {0}", { tr (discover::layoutShortName (style)) });
                check ("c2 " + tag + ": View's first row is " + head, rows.size() > 2 && rows[0] == head + " >" && rows[1] == "---", rows[0]);
                const auto* sub = subMenu191u (view, head);
                const auto subRows = sub != nullptr ? menuRows191u (*sub) : juce::StringArray();
                check ("c2 " + tag + ": the layouts say what they are like, then Work like",
                       subRows.size() >= 5 && subRows[0] == tr ("Pattern (FL Studio)") && subRows[1] == tr ("Clip-launch (Ableton Live)")
                           && subRows[2] == tr ("Simple (BandLab)") && subRows[subRows.size() - 1] == tr ("Work like") + " >",
                       subRows.joinIntoString (" | "));
                discover::menusFlExact = true;
                const auto oldView = ui.getMenuForSnapshot (menuIndex (ui, tr ("View"))); // (kept: the submenu lives in it)
                const auto old = menuRows191u (oldView);
                const auto* oldSub = subMenu191u (oldView, tr ("Layout style"));
                discover::menusFlExact = false;
                check ("c2 " + tag + ": FL-exact menus keep 0.1.34's Layout style in the middle, with its names",
                       ! old.isEmpty() && old[0] != head + " >" && old.contains (tr ("Layout style") + " >") && oldSub != nullptr
                           && menuRows191u (*oldSub)[0] == tr ("Pattern workflow (default)"));
                juce::StringArray now (rows), was (old);
                now.removeRange (0, 2);
                was.removeString (tr ("Layout style") + " >");
                check ("c2 " + tag + ": every other View item keeps its place and order", now == was,
                       juce::String (now.size()) + " vs " + juce::String (was.size()));
            }
            ui.setLayoutStyle (layoutstyle::Style::pattern);
        }

        // ---- b3: the "What's new" notice of this version
        {
            const auto e35 = featuremap::newSince ("0.1.34", "0.1.35");
            check ("b3 FeatureMap has 0.1.35 entries", e35.size() >= 5, juce::String ((int) e35.size()));
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui::clearNotices();
            ui::addNoticeHost (&ui);
            const auto listed = ui.showWhatsNewForCheck ("0.1.35", "0.1.33");
            check ("b3 an old whats-new-shown.txt (0.1.33) -> the 0.1.35 entries, best first",
                   listed.size() == (int) e35.size() && listed[0] == e35[0]->id && listed.contains ("workLike") && listed.contains ("surround"),
                   listed.joinIntoString (","));
            check ("b3 the notice shows, titled New in 0.1.35", ui::shownNoticeCount() >= 1);
            const auto none = ui.showWhatsNewForCheck ("0.1.34", "0.1.34");
            check ("b3 no 0.1.34 entries: nothing to list (the stale 0.1.33 sentence is gone)", none.isEmpty());
            ui::clearNotices();
            ui::removeNoticeHost (&ui);
        }

        // ---- d2: the pop-out button (in a real window: docked frames live in its workspace)
#if JUCE_MAC
        log << "     (d2: skipped on macOS)\n";
#else
 #if JUCE_WINDOWS
        if (juce::SystemStats::getEnvironmentVariable ("CI", {}).isEmpty() && juce::SystemStats::getEnvironmentVariable ("GITHUB_ACTIONS", {}).isEmpty()
            && juce::SystemStats::getEnvironmentVariable ("LYNX_MENUSWEEP", {}) != "1")
            log << "     (d2: skipped on this Windows desktop, LYNX_MENUSWEEP=1 runs it)\n";
        else
 #endif
        {
            AudioEngine engine (false);
            auto window = std::make_unique<juce::DocumentWindow> ("LYNX round191u", juce::Colours::darkgrey, 0);
            auto* ui = new MainComponent (engine, false);
            window->setUsingNativeTitleBar (true);
            window->setContentOwned (ui, false);
            window->setBounds (20, 20, 1500, 900);
            window->setVisible (true);
            setMainWindowForOwnership (window.get());
            juce::String popLog;
            const auto r = PluginWindows::popOutCheck (popLog, shots);
            log << popLog;
            check ("d2 the pop-out button detaches a docked window and Dock back docks it", r == "OK", r);
            setMainWindowForOwnership (nullptr);
            window = nullptr;
        }
#endif
        // ---- the two new extras
        check ("extras: plugins.popOutButton on by default, off in FL-exact; menus.flExact off by default, on in FL-exact",
               extras::defaultOn ("plugins.popOutButton") && ! extras::flExactOn ("plugins.popOutButton") && ! extras::defaultOn ("menus.flExact")
                   && extras::flExactOn ("menus.flExact"));
        discover::menusFlExact = flExactWas;
        layoutstyle::setCurrent (styleWas);
        return result;
    }

    // LYNX --round191ushot <folder> (round 191u): the pictures of the menus and cards this round changes, at 1x, under Xvfb.
    // With LYNX_DOCKED_PLUGINS=1 also the docked title with the pop-out button and the detached header with Dock back.
    bool round191uShot (const juce::String& folder)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        ui::motion::enabled() = false;
        const juce::File dir (folder);
        dir.createDirectory();
        juce::StringArray report;
        bool allOk = true;
        const auto note = [&report, &allOk] (const juce::String& name, bool ok) {
            report.add (name + "=" + (ok ? "OK" : "FAIL"));
            allOk = allOk && ok;
        };
        const auto styleWas = layoutstyle::current();
        const auto flExactWas = discover::menusFlExact;
        AudioEngine engine (false);
        MainComponent ui (engine, false);
        ui.setSize (1920, 1080);
        const auto menuIndex = [&ui] (const juce::String& name) { return ui.getMenuNamesForSnapshot().indexOf (name); };
        for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "pattern", layoutstyle::Style::pattern },
                                          { "cliplaunch", layoutstyle::Style::clipLaunch },
                                          { "simple", layoutstyle::Style::simple } })
        {
            ui.setLayoutStyle (style);
            engine.dispatchPendingMessages();
            for (const auto flExact : { false, true })
            {
                discover::menusFlExact = flExact;
                const auto suffix = flExact ? juce::String ("-flexact") : juce::String();
                const auto view = ui.getMenuForSnapshot (menuIndex (tr ("View")));
                saveMenus (juce::StringArray { tr ("View") }, std::vector<juce::PopupMenu> { view }, dir.getChildFile ("r1-view-" + tag + suffix + ".png").getFullPathName());
                const auto help = ui.getMenuForSnapshot (menuIndex (tr ("Help")));
                saveMenus (juce::StringArray { tr ("Help") }, std::vector<juce::PopupMenu> { help }, dir.getChildFile ("r1-help-" + tag + suffix + ".png").getFullPathName());
                note ("view-" + tag + suffix, true);
            }
            discover::menusFlExact = false;
            const auto view = ui.getMenuForSnapshot (menuIndex (tr ("View")));
            const auto head = tr ("Layout: {0}", { tr (discover::layoutShortName (style)) });
            if (const auto* sub = subMenu191u (view, head))
            {
                saveMenus (juce::StringArray { head }, std::vector<juce::PopupMenu> { *sub }, dir.getChildFile ("r1-view-layout-submenu-" + tag + ".png").getFullPathName());
                note ("layout-submenu-" + tag, true);
            }
            else
                note ("layout-submenu-" + tag, false);
        }
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        engine.dispatchPendingMessages();
        const auto helpMenu = ui.getMenuForSnapshot (menuIndex (tr ("Help"))); // (kept: the submenu lives in it)
        if (const auto* sub = subMenu191u (helpMenu, tr ("Work like")))
            saveMenus (juce::StringArray { tr ("Work like") }, std::vector<juce::PopupMenu> { *sub }, dir.getChildFile ("r1-help-worklike.png").getFullPathName());
        // the What's new notice (0.1.35's entries after an update from 0.1.33)
        ui::clearNotices();
        ui::addNoticeHost (&ui);
        ui.showWhatsNewForCheck ("0.1.35", "0.1.33");
        if (ui::shownNoticeCount() > 0)
            if (auto* card = ui::shownNotice (0))
            {
                savePng (card->createComponentSnapshot (card->getLocalBounds(), true, 1.0f), dir.getChildFile ("r1-whatsnew-notice.png").getFullPathName());
                note ("whatsnew", true);
            }
        ui::clearNotices();
        ui::removeNoticeHost (&ui);
        // the Next-3 card of the Live choice (its plugin-window line)
        ui.setOnboardingForSnapshot (true);
        ui.applyWelcomeChoice (onboarding::Choice::live);
        engine.dispatchPendingMessages();
        if (auto* card = ui.next3ForSnapshot())
        {
            savePng (card->createComponentSnapshot (card->getLocalBounds(), true, 1.0f), dir.getChildFile ("r1-next3-live.png").getFullPathName());
            note ("next3-live", true);
        }
        else
            note ("next3-live", false);
        ui.setOnboardingForSnapshot (false);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        // the docked title's pop-out button and the detached header's Dock back (with docking on)
        if (lynx::nativechild::dockingEnabled())
        {
            AudioEngine windowEngine (false);
            auto window = std::make_unique<juce::DocumentWindow> ("LYNX round191u shots", juce::Colours::darkgrey, 0);
            auto* main = new MainComponent (windowEngine, false);
            window->setUsingNativeTitleBar (true);
            window->setContentOwned (main, false);
            window->setBounds (20, 20, 1500, 900);
            window->setVisible (true);
            setMainWindowForOwnership (window.get());
            juce::String popLog;
            const auto r = PluginWindows::popOutCheck (popLog, dir);
            note ("plugin-title " + r, r == "OK");
            setMainWindowForOwnership (nullptr);
            window = nullptr;
        }
        discover::menusFlExact = flExactWas;
        layoutstyle::setCurrent (styleWas);
        dir.getChildFile ("r1-checks.txt").replaceWithText (report.joinIntoString ("\n") + "\nresult=" + (allOk ? "OK" : "FAIL") + "\n");
        return allOk;
    }
