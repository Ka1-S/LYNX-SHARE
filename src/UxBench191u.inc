    // Round 191u (perf gate of the discoverability package): LYNX --uxbench191u <report> [runs]. Off screen, no project, a
    // fresh MainComponent at 1920 x 1080 in each layout: the instructions and wall time of
    //  - the start page's full paint (its overlay, as showStartPage makes it),
    //  - the menu bar and toolbar strip's paint (the top 72 px of the window),
    //  - building each menu of the bar (what a click on its name does before the menu shows),
    //  - building the command palette's list, and opening the palette (its footer, with the item count, is logged).
    // Each cell: the median of `runs` (default 15) after two warm-ups. Written so that it builds on RC-3 (3873b444e9) too:
    // the "before" side is the same file on that commit.
    bool uxBench191u (const juce::File& reportFile, int runs)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        ui::motion::enabled() = false;
        runs = juce::jmax (3, runs);
        // LYNX_UXBENCH_FLEXACT=1: the package's visible extras off and FL-exact menus (what the FL-exact preset gives),
        // for the "same content as RC-3" comparison (the palette's own rows stay: they are not an extra)
        const auto flExact = juce::SystemStats::getEnvironmentVariable ("LYNX_UXBENCH_FLEXACT", {}) == "1";
        if (flExact)
        {
            discover::menusFlExact = true;
            discover::searchField = discover::lynxCategory = discover::startSuggestions = discover::layoutSwitch = false;
        }
        const lynx::platform::ThreadInstructions counter;
        juce::String report;
        report << "uxbench191u runs=" << runs << " counter=" << (counter.available() ? "on" : "off") << "\n";
        const auto measure = [&] (const juce::String& name, const std::function<void()>& job) {
            std::vector<double> ms;
            std::vector<long long> ins;
            for (int i = 0; i < runs + 2; ++i)
            {
                const auto i0 = counter.now();
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                job();
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                const auto i1 = counter.now();
                if (i < 2)
                    continue;
                ms.push_back (t1 - t0);
                ins.push_back (i0 >= 0 && i1 >= 0 ? i1 - i0 : -1);
            }
            std::sort (ms.begin(), ms.end());
            std::sort (ins.begin(), ins.end());
            report << name << " instructions " << (juce::int64) ins[ins.size() / 2] << " ms " << juce::String (ms[ms.size() / 2], 3) << "\n";
        };
        // (round 191u perf: the cells below only on this branch, after the RC-3 ones so the two reports line up: the first
        // paint with every cached layer drawn again ("cold"), and the palette's rows that the first letter typed adds)
        juce::String extra;
        const auto coldMeasure = [&] (const juce::String& name, juce::Component& root, const std::function<void()>& job) {
            std::function<void (juce::Component&)> dirty = [&dirty] (juce::Component& c) {
                c.repaint();
                for (auto* k : c.getChildren())
                    dirty (*k);
            };
            std::vector<long long> ins;
            std::vector<double> ms;
            for (int i = 0; i < runs + 2; ++i)
            {
                dirty (root);
                const auto i0 = counter.now();
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                job();
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                const auto i1 = counter.now();
                if (i < 2)
                    continue;
                ms.push_back (t1 - t0);
                ins.push_back (i0 >= 0 && i1 >= 0 ? i1 - i0 : -1);
            }
            std::sort (ms.begin(), ms.end());
            std::sort (ins.begin(), ins.end());
            extra << name << " instructions " << (juce::int64) ins[ins.size() / 2] << " ms " << juce::String (ms[ms.size() / 2], 3) << "\n";
        };
        const auto styleWas = layoutstyle::current();
        for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "pattern", layoutstyle::Style::pattern },
                                          { "cliplaunch", layoutstyle::Style::clipLaunch },
                                          { "simple", layoutstyle::Style::simple } })
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1920, 1080);
            ui.setLayoutStyle (style);
            engine.dispatchPendingMessages();
            ui.resized();
            measure (tag + " toolbar+menubar paint", [&ui] { (void) ui.createComponentSnapshot ({ 0, 0, ui.getWidth(), 72 }, true, 1.0f); });
            const auto names = ui.getMenuNamesForSnapshot();
            for (int m = 0; m < names.size(); ++m)
                measure (tag + " menu " + names[m] + " build", [&ui, m] { (void) ui.getMenuForSnapshot (m); });
            std::size_t count = 0;
            measure (tag + " palette list build", [&ui, &count] { count = ui.paletteItemsForCheck().size(); });
            report << tag << " palette items " << (int) count << "\n";
            {
                const auto before = report.length();
                std::size_t full = 0;
                measure (tag + " palette list + first-letter rows", [&ui, &full] { full = ui.paletteItemsFullForCheck().size(); });
                extra << report.substring (before) << tag << " palette items after the first letter " << (int) full << "\n";
                report = report.substring (0, before);
            }
            coldMeasure (tag + " toolbar+menubar paint (cold)", ui, [&ui] { (void) ui.createComponentSnapshot ({ 0, 0, ui.getWidth(), 72 }, true, 1.0f); });
            ui.showActionSearchForCheck();
            engine.dispatchPendingMessages();
            if (auto* palette = dynamic_cast<ActionSearchOverlay*> (ui.actionSearchForCheck()))
                report << tag << " palette footer: " << palette->footerForCheck() << "\n";
            ui.showStartPage();
            if (auto* page = ui.setupOverlayForTest())
            {
                page->setBounds (ui.getLocalBounds());
                measure (tag + " start page paint", [page] { (void) page->createComponentSnapshot (page->getLocalBounds(), true, 1.0f); });
                coldMeasure (tag + " start page paint (cold)", *page, [page] { (void) page->createComponentSnapshot (page->getLocalBounds(), true, 1.0f); });
            }
            else
                report << tag << " start page: not shown\n";
            ui.closeStartPage();
        }
        layoutstyle::setCurrent (styleWas);
        report << "result=OK\n" << extra;
        reportFile.replaceWithText (report);
        return true;
    }

    // LYNX --menudump191u <report> (round 191u, item e1): every menu of the bar in each layout, recursively ("  " per level;
    // "---" a separator, "# x" a header, "x >" a submenu, "[keys]" its shortcut, "(off)" disabled, "(on)" ticked). On RC-3 it
    // writes 0.1.34's menus: the golden files "FL-exact menus" must give back. LYNX_MENUDUMP_FLEXACT=1 on this branch sets
    // that switch first. The Add menu's plugin folders depend on the scan: left out below the first level (the same both sides).
    static void dumpMenu191u (juce::String& out, const juce::PopupMenu& menu, int depth, bool deep)
    {
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        {
            const auto& item = it.getItem();
            out << juce::String::repeatedString ("  ", depth);
            if (item.isSeparator)
                out << "---";
            else if (item.isSectionHeader)
                out << "# " << item.text;
            else
            {
                out << item.text << (item.subMenu != nullptr ? " >" : "");
                if (item.shortcutKeyDescription.isNotEmpty())
                    out << " [" << item.shortcutKeyDescription << "]";
                if (! item.isEnabled)
                    out << " (off)";
                if (item.isTicked)
                    out << " (on)";
            }
            out << "\n";
            if (item.subMenu != nullptr && deep)
                dumpMenu191u (out, *item.subMenu, depth + 1, deep);
        }
    }

    bool menuDump191u (const juce::File& reportFile)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto styleWas = layoutstyle::current();
        juce::String out;
        for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "pattern", layoutstyle::Style::pattern },
                                          { "cliplaunch", layoutstyle::Style::clipLaunch },
                                          { "simple", layoutstyle::Style::simple } })
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setLayoutStyle (style);
            ui.setSize (1920, 1080);
            engine.dispatchPendingMessages();
            const auto names = ui.getMenuNamesForSnapshot();
            out << "==== " << tag << ": " << names.joinIntoString (" | ") << "\n";
            for (int i = 0; i < names.size(); ++i)
            {
                out << "== " << names[i] << "\n";
                const auto menu = ui.getMenuForSnapshot (i);
                dumpMenu191u (out, menu, 1, names[i] != tr ("Add"));
            }
        }
        layoutstyle::setCurrent (styleWas);
        return reportFile.replaceWithText (out);
    }
