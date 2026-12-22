    // Round 190vg (0.1.34 block D, the owner's 12-02 ask): the Tools guide (core/ToolsGuide.h, ui/ToolsGuide.h). Checks
    //  - the rows: the tour's stops are rows of their layout; every target parses; the state file round-trips; the built-in
    //    plugins of the plugin menus have the site catalogue's words (core/ToolsGuideCatalog.h);
    //  - all 15 languages: every text of the guide (rows, categories, the window's and the card's words) has a translation
    //    in each of the 14 tables (the app's own tr(), switched language by language);
    //  - on a real main window (on the desktop) in the Pattern, Clip-launch and Simple layouts: every row's Show me finds a
    //    control on screen (opening its window first) and rings it, the card beside it; the instruments' and effects' rows
    //    share one target per kind, checked on a few of each;
    //  - the window: it lists every row, the search (also loose letters), the group chips, Show me from it closes it and
    //    "Back to the guide" opens it again as it was; Help's two items and the key-map action;
    //  - the tour: offered once (No thanks: never again), Start / Back / Next / Skip, Help reopens it, Done ends it.
    // Leaves no window behind. --round190vgtest <report> and --selftest "round190vg"; --round190vgshot <prefix> (shots).
    juce::String round190vgCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- the rows and the state (no UI)
        {
            using namespace toolsguide;
            juce::StringArray bad;
            for (const auto s : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch, layoutstyle::Style::simple })
                for (const auto& id : tourStops (s))
                    if (const auto* i = findItem (id); i == nullptr || (i->layouts & layoutBit (s)) == 0)
                        bad.add (juce::String (id));
            check ("the tour: six stops per layout, each a row of that layout", bad.isEmpty() && tourStops (layoutstyle::Style::pattern).size() == 7 // (round 191d, A15d: + the first step)
                                                                                    && tourStops (layoutstyle::Style::clipLaunch).size() == 7
                                                                                    && tourStops (layoutstyle::Style::simple).size() == 6,
                   bad.joinIntoString (", "));
            bad.clear();
            for (const auto& i : items())
                if (parseTarget (i.target).empty() || i.layouts == 0 || *i.name == 0 || *i.what == 0)
                    bad.add (i.id);
            check ("every hand-written row has a name, a text, a layout and a target", bad.isEmpty(), bad.joinIntoString (", "));
            State s;
            check ("the state: offered once, then never", shouldOffer (s) && parse (serialize (s)) == s);
            s.tourOffered = true;
            check ("the state round-trips (offered)", ! shouldOffer (s) && parse (serialize (s)) == s);
            s.tourDone = true;
            check ("the state round-trips (done)", parse (serialize (s)) == s && parse ("tourDone=1\r\n").tourDone);
        }

        // ---- every text in the 14 tables
        {
            juce::StringArray texts;
            for (const auto& i : toolsguide::items())
                for (const auto* t : { i.what, i.when })
                    if (*t != 0)
                        texts.add (juce::String::fromUTF8 (t));
            for (int g = 0; g < toolsguide::groupCount; ++g)
                texts.add (toolsguide::groupName ((toolsguide::Group) g));
            for (const auto& c : toolsguide::catalog::categories)
                texts.add (juce::String::fromUTF8 (c.name));
            for (const auto& p : toolsguide::catalog::plugins)
                texts.add (juce::String::fromUTF8 (p.what));
            for (const auto* t : { "Every window and tool in LYNX: what it is, when to use it and where it is.", "Search tools, instruments and effects",
                                   "Take the tour", "Show me", "Wiki page", "Enter or a double-click: Show me", "A quick look around",
                                   "Six stops: where each main window is and what it does. About a minute.", "Start the tour", "No thanks",
                                   "Back to the guide", "Add it from here.", "Not on screen in this layout.", "Tools guide...", "Tour of the main windows",
                                   "Help › Tools guide lists every tool, instrument and effect, with Show me.",
                                   "It is in the » menu: the toolbar has no room for it at this window size.",
                                   "End the tour. Help › Tour of the main windows shows it again.",
                                   "Tools guide: every window, tool, instrument and effect, with Show me" })
                texts.add (juce::String::fromUTF8 (t));
            const auto before = i18n::current();
            juce::StringArray missing;
            int languages = 0;
            for (const auto& l : i18n::languages())
            {
                const juce::String id (l.id);
                if (id == "en")
                    continue;
                ++languages;
                i18n::apply (id);
                int untranslated = 0;
                juce::String first;
                for (const auto& t : texts)
                    if (tr (t) == t && t.length() > 12) // (short names such as "Delay" or "Reverb" may stay the same)
                    {
                        ++untranslated;
                        if (first.isEmpty())
                            first = t;
                    }
                if (untranslated > 0)
                    missing.add (id + ": " + juce::String (untranslated) + " (" + first.substring (0, 50) + ")");
            }
            i18n::apply (before);
            check ("all 15 languages: the guide's " + juce::String (texts.size()) + " texts translated in each of the " + juce::String (languages)
                       + " tables",
                   languages == 14 && missing.isEmpty(), missing.joinIntoString ("; "));
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the UI part skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };
        const auto layoutBefore = layoutstyle::current();

        AudioEngine offline (false);
        offline.setSong (makeNewProject());
        {
            MainComponent ui (offline, false);
            ui.setSize (1600, 960);
            ui.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
            ui.setTopLeftPosition (0, 0);
            ui.setVisible (true);
            closeModals();
            settle (200);
            auto& guide = ui.getToolsGuide();

            // ---- Help's items and the key-map action
            {
                const auto names = ui.getMenuNamesForSnapshot();
                const auto help = ui.getMenuForSnapshot (names.size() - 1);
                bool guideItem = false, tourItem = false;
                for (juce::PopupMenu::MenuItemIterator it (help); it.next();)
                {
                    const auto text = it.getItem().text.upToFirstOccurrenceOf ("\t", false, false);
                    guideItem = guideItem || text == tr ("Tools guide...");
                    tourItem = tourItem || text == tr ("Tour of the main windows");
                }
                check ("Help > Tools guide... and Help > Tour of the main windows", guideItem && tourItem);
                check ("the key map's help.toolsGuide (no key of its own: the palette and the shortcut editor)",
                       keys::findAction ("help.toolsGuide") != nullptr && keys::findAction ("help.toolsGuide")->defaults.empty());
                ui.runActionForSnapshot ("help.toolsGuide");
                settle (60);
                check ("the action opens the guide", guide.windowContent() != nullptr && findToolWindow ("toolsGuide") != nullptr);
                guide.closeWindow();
                settle (30);
            }

            const std::pair<layoutstyle::Style, const char*> layouts[] { { layoutstyle::Style::pattern, "Pattern" },
                                                                         { layoutstyle::Style::clipLaunch, "Clip-launch" },
                                                                         { layoutstyle::Style::simple, "Simple" } };
            for (const auto& [style, layoutName] : layouts)
            {
                const juce::String L (layoutName);
                ui.setLayoutStyle (style);
                ui.resetLayoutForStyle();
                closeModals();
                settle (250);
                const auto rows = guide.rows();
                int hand = 0, tools = 0, gens = 0, fxs = 0, withCatalogue = 0;
                for (const auto& r : rows)
                {
                    hand += toolsguide::findItem (r.id) != nullptr ? 1 : 0;
                    // (the editing tools from the registry; round 190wr's hand-written audio clip tools are rows of the group too)
                    tools += r.group == toolsguide::Group::editing && toolsguide::findItem (r.id) == nullptr ? 1 : 0;
                    gens += r.group == toolsguide::Group::instruments ? 1 : 0;
                    fxs += r.group == toolsguide::Group::effects ? 1 : 0;
                    if (r.group == toolsguide::Group::instruments || r.group == toolsguide::Group::effects)
                        withCatalogue += r.category.empty() ? 0 : 1;
                }
                check (L + ": rows from the registries (" + juce::String (hand) + " windows / toolbar / help, " + juce::String (tools) + " editing tools, "
                           + juce::String (gens) + " instruments, " + juce::String (fxs) + " effects)",
                       hand >= 8 && gens >= 20 && fxs >= 60 && (style != layoutstyle::Style::pattern || tools == (int) editTools().size()));
                check (L + ": the built-in plugins' words from the site catalogue (" + juce::String (withCatalogue) + " of " + juce::String (gens + fxs) + ")",
                       withCatalogue * 10 >= (gens + fxs) * 9);

                // ---- Show me on every row (the plugins: a few of each kind, they share their kind's target)
                // (round 190yn: Notes and Lyrics open docked; the docks Show me opened are closed after the rows)
                const auto notesBefore = ui.isNotesShowing(), lyricsBefore = ui.isLyricsShowing();
                juce::StringArray failed;
                int shownCount = 0, geni = 0, fxi = 0;
                for (const auto& r : rows)
                {
                    // (round 191u, b1: a LYNX feature's row runs its Try it, a menu, a window or a web page, with no ring)
                    if (r.open.rfind ("feature:", 0) == 0)
                        continue;
                    if (r.group == toolsguide::Group::instruments && geni++ >= 3)
                        continue;
                    if (r.group == toolsguide::Group::effects && fxi++ >= 3)
                        continue;
                    guide.showMe (r.id);
                    settle (25);
                    guide.settleForCheck();
                    settle (5);
                    auto* target = guide.coachTargetForCheck();
                    const auto ring = guide.ringForCheck();
                    auto* card = guide.cardForCheck();
                    const auto big = ring.getWidth() > 400 || ring.getHeight() > 300; // (a whole window: the card sits inside it)
                    auto* cardParent = card != nullptr ? card->getParentComponent() : nullptr;
                    const auto ok = guide.coachShowing() && target != nullptr && target->isShowing() && ! ring.isEmpty() && card != nullptr && card->isVisible()
                                    && (cardParent == nullptr || cardParent->getLocalBounds().contains (card->getBounds()))
                                    && (big || cardParent == nullptr || ! card->getBounds().intersects (ring));
                    if (ok)
                        ++shownCount;
                    else
                        failed.add (juce::String (r.id) + (target == nullptr ? " (no control)" : ring.isEmpty() ? " (no ring)" : " (card)"));
                    guide.clickForCheck ("gotIt");
                    closeModals();
                }
                check (L + ": Show me rings a control on screen for every row (" + juce::String (shownCount) + ")", failed.isEmpty(),
                       failed.joinIntoString (", "));
                if (! notesBefore && ui.isNotesShowing())
                    ui.hideNotes();
                if (! lyricsBefore && ui.isLyricsShowing())
                    ui.hideLyrics();
                closeAllToolWindows();
                if (auto* h = juce::Component::getCurrentlyModalComponent())
                    h->exitModalState (0);
                ui.runActionForSnapshot ("view.closeWindows");
                closeModals();
                settle (60);

                // ---- the tour: offered once, No thanks, Start / Back / Next / Skip, Help again, Done
                guide.offerTour();
                settle (20);
                const auto offered = guide.coachShowing() && guide.cardForCheck() != nullptr && guide.ringForCheck().isEmpty();
                if (style == layoutstyle::Style::pattern)
                {
                    check (L + ": the first-run offer shows (a card, no ring)", offered);
                    guide.clickForCheck ("noThanks");
                    settle (10);
                    check (L + ": No thanks closes it and keeps it from coming back", ! guide.coachShowing() && guide.state().tourOffered);
                }
                guide.offerTour();
                settle (10);
                check (L + ": the offer stays dismissed", ! guide.coachShowing());
                guide.startTour();
                settle (40);
                guide.settleForCheck();
                const auto stops = guide.tourStopCount();
                bool walk = guide.tourStep() == 0 && guide.coachShowing() && ! guide.ringForCheck().isEmpty();
                juce::StringArray stopFails;
                guide.clickForCheck ("next");
                settle (40);
                guide.settleForCheck();
                walk = walk && guide.tourStep() == 1;
                guide.clickForCheck ("back");
                settle (40);
                guide.settleForCheck();
                walk = walk && guide.tourStep() == 0;
                check (L + ": the tour starts at stop 1, Next and Back move it", walk && stops == (style == layoutstyle::Style::simple ? 6 : 7)); // (round 191d, A15d)
                guide.clickForCheck ("skip");
                settle (10);
                check (L + ": Skip tour ends it", ! guide.coachShowing() && guide.tourStep() == -1 && guide.state().tourDone);
                guide.startTour(); // (Help › Tour of the main windows: again, any time)
                for (int i = 0; i < stops; ++i)
                {
                    settle (40);
                    guide.settleForCheck();
                    if (guide.tourStep() != i || ! guide.coachShowing() || guide.ringForCheck().isEmpty() || guide.coachTargetForCheck() == nullptr)
                        stopFails.add (juce::String (i + 1) + " " + juce::String (toolsguide::tourStops (style)[(std::size_t) juce::jmin (i, (int) toolsguide::tourStops (style).size() - 1)]));
                    guide.clickForCheck ("next");
                }
                settle (20);
                check (L + ": Help reopens the tour; each of the six stops rings its window or control; Done ends it",
                       stopFails.isEmpty() && ! guide.coachShowing() && guide.tourStep() == -1, stopFails.joinIntoString (", "));
                ui.runActionForSnapshot ("view.closeWindows");
                closeModals();
                settle (40);
            }

            // ---- the window (Pattern layout)
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            ui.resetLayoutForStyle();
            closeModals();
            settle (200);
            {
                const auto all = (int) guide.rows().size();
                guide.showWindow();
                settle (60);
                check ("the window lists every row", guide.listedForCheck() == all, juce::String (guide.listedForCheck()) + " of " + juce::String (all));
                guide.setQueryForCheck ("reverb", -1);
                const auto reverbs = guide.listedForCheck();
                guide.setQueryForCheck ("mtrnm", -1);
                const auto loose = guide.listedForCheck();
                guide.setQueryForCheck ("", (int) toolsguide::Group::effects);
                int effects = 0;
                for (const auto& r : guide.rows())
                    effects += r.group == toolsguide::Group::effects ? 1 : 0;
                const auto effectsListed = guide.listedForCheck();
                guide.setQueryForCheck ("zzqqxx", -1);
                const auto none = guide.listedForCheck();
                check ("search: \"reverb\" finds the reverbs by their words, \"mtrnm\" the Metronome, the Effects chip only effects, nonsense nothing",
                       reverbs >= 5 && loose >= 1 && effectsListed == effects && none == 0,
                       juce::String (reverbs) + " " + juce::String (loose) + " " + juce::String (effectsListed) + "/" + juce::String (effects) + " "
                           + juce::String (none));
                guide.setQueryForCheck ("mixer", -1);
                guide.showMe ("win.mixer", true);
                settle (60);
                guide.settleForCheck();
                auto* guideButton = guide.cardForCheck() != nullptr ? guide.cardForCheck()->findChildWithID ("toolsGuide.guide") : nullptr;
                check ("Show me from the guide closes it and offers Back to the guide", guide.windowContent() == nullptr && guide.coachShowing()
                                                                                       && guideButton != nullptr && guideButton->isVisible());
                guide.clickForCheck ("guide");
                settle (60);
                const auto again = guide.windowContent() != nullptr && ! guide.coachShowing();
                guide.setQueryForCheck ("mixer", -1);
                check ("Back to the guide opens it again", again && guide.listedForCheck() >= 1);
                guide.closeWindow();
                settle (30);
                check ("the guide closes", guide.windowContent() == nullptr && findToolWindow ("toolsGuide") == nullptr);
            }
            closeAllToolWindows();
            closeModals();
            ui.removeFromDesktop();
        }
        layoutstyle::setCurrent (layoutBefore);
        settle (30);
        check ("no window left behind", juce::Component::getCurrentlyModalComponent() == nullptr && findToolWindow ("toolsGuide") == nullptr);
        return result;
#endif
    }

    // --round190vgshot <prefix>: the guide's window, Show me and the tour in the three layouts, at 100 % and 150 %
    bool runRound190vgShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::String log;
        const auto result = round190vgCheck (log);
        juce::File (prefix + "-checks.txt").replaceWithText (log + "round190vg=" + result + "\n");
#if JUCE_LINUX || JUCE_WINDOWS
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto both = [&prefix] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            area = area.getIntersection (c.getLocalBounds());
            if (area.isEmpty())
                return;
            savePng (c.createComponentSnapshot (area, true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (area, true, 1.5f), prefix + "-" + name + "@150.png");
        };
        AudioEngine offline (false);
        offline.setSong (makeNewProject());
        MainComponent ui (offline, false);
        ui.setSize (1600, 960);
        ui.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        ui.setTopLeftPosition (0, 0);
        ui.setVisible (true);
        settle (300);
        auto& guide = ui.getToolsGuide();
        const auto coach = [&] (const std::string& id, const juce::String& name) {
            guide.showMe (id);
            settle (80);
            guide.settleForCheck();
            settle (60);
            both (ui, ui.getLocalBounds(), name);
            guide.clickForCheck ("gotIt");
            ui.runActionForSnapshot ("view.closeWindows");
            settle (40);
        };
        // the window
        guide.showWindow();
        settle (150);
        if (auto* w = guide.windowContent())
        {
            both (*w, w->getLocalBounds(), "window-all");
            guide.setQueryForCheck ("reverb", -1);
            settle (40);
            both (*w, w->getLocalBounds(), "window-search-reverb");
            guide.setQueryForCheck ("", (int) toolsguide::Group::toolbar);
            settle (40);
            both (*w, w->getLocalBounds(), "window-toolbar");
            guide.setQueryForCheck ("", (int) toolsguide::Group::instruments);
            settle (40);
            both (*w, w->getLocalBounds(), "window-instruments");
        }
        guide.closeWindow();
        settle (60);
        coach ("win.mixer", "p-showme-mixer");
        coach ("tb.metronome", "p-showme-metronome");
        coach ("tool.pencil", "p-showme-draw");
        coach ("fx.atrium", "p-showme-effect");
        guide.offerTour();
        settle (60);
        both (ui, ui.getLocalBounds(), "p-offer");
        guide.clickForCheck ("start");
        settle (100);
        guide.settleForCheck();
        both (ui, ui.getLocalBounds(), "p-tour-1");
        guide.clickForCheck ("next");
        settle (100);
        guide.settleForCheck();
        both (ui, ui.getLocalBounds(), "p-tour-2");
        guide.clickForCheck ("skip");
        ui.runActionForSnapshot ("view.closeWindows");
        settle (60);
        ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
        ui.resetLayoutForStyle();
        settle (300);
        coach ("win.clipGrid", "c-showme-grid");
        guide.startTour();
        settle (100);
        guide.settleForCheck();
        guide.clickForCheck ("next");
        settle (100);
        guide.settleForCheck();
        both (ui, ui.getLocalBounds(), "c-tour-2");
        guide.clickForCheck ("skip");
        ui.setLayoutStyle (layoutstyle::Style::simple);
        ui.resetLayoutForStyle();
        settle (300);
        coach ("simple.addTrack", "s-showme-addtrack");
        guide.startTour();
        settle (100);
        guide.settleForCheck();
        both (ui, ui.getLocalBounds(), "s-tour-1");
        guide.clickForCheck ("skip");
        guide.showWindow();
        settle (150);
        if (auto* w = guide.windowContent())
            both (*w, w->getLocalBounds(), "s-window-all");
        guide.closeWindow();
        closeAllToolWindows();
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        settle (60);
        ui.removeFromDesktop();
#endif
        return result == "OK";
    }
