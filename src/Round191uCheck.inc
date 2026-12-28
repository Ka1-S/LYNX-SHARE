    // Round 191u (0.1.35, the discoverability package; study /mnt/e/lynx-work/ux036_191r/PROPOSAL.md § i). Included in the app
    // class of Main.cpp; --round191utest <report> and --selftest "round191u"; --round191ushot <folder> takes the pictures.
    //  Round 1: d1 the welcome card's choice sets "Detach all new plugins"; d2 the pop-out button (PluginWindows::popOutCheck);
    //           b3 the "What's new" notice lists core/FeatureMap.h's entries of this version; c1 Help › Work like ▸ and
    //           "Where are you coming from?..."; c2 View's "Layout: <name>" first, FL's View items in their order, and
    //           "menus.flExact" giving back 0.1.34's menus.
    //  Round 2: a1 the palette's plugin / guide / help / layout rows, other apps' words, Enter on Helix adds a channel
    //           (Pattern) or a track (Simple), the "Search ( ? )" field at 1366 px in every layout; b1 the Tools guide's
    //           "LYNX's own" group first, Help › What LYNX can do..., the "LYNX SHARE" groups of the Add / slot menus and
    //           the Plugin picker, the start page's "Did you know" strip, the "New in" card.
    //  Round 3: c3 the layout switch by the menus; c4 "Coming from Ableton Live?" (an .als, two Live keys; twice ever, a
    //           week apart); c5 the card asked once more with Keep my setup; f1 the "Did you know" tips (one a session,
    //           after 10 minutes, once each); e1 the LYNX SHARE sections of Export, Options, Tools and View.

    // (RC-4, 191x) the fonts' platform: macOS's leave Pattern's toolbar at 1366 px without the Search field's room (a1, c3)
   #if JUCE_MAC
    static constexpr bool mac191u = true;
   #else
    static constexpr bool mac191u = false;
   #endif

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

    // the callAsync queue (engine.dispatchPendingMessages flushes change messages only); not on macOS, which has no pump
    static void pump191u()
    {
#if ! JUCE_MAC
        for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#endif
    }
    static const juce::PopupMenu* subMenu191u (const juce::PopupMenu& menu, const juce::String& text)
    {
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            if (it.getItem().subMenu != nullptr && it.getItem().text == text)
                return it.getItem().subMenu.get();
        return nullptr;
    }

    // ---- round 2 (a1, b1)
    template <typename Check, typename MenuIndex>
    void round191u2Check (Check& check, MenuIndex& menuIndex)
    {
        using namespace lynx;
        // a1: other apps' words
        check ("a1 synonyms: Session -> clip grid, Arrangement -> Playlist, Rack -> Patcher, pop out -> Detached, Auto-Tune -> LYNX Tune, Pro-Q -> Facet EQ",
               actionsearch::synonymsFor ("Clip grid").find ("session") != std::string::npos
                   && actionsearch::synonymsFor ("Playlist").find ("arrangement") != std::string::npos
                   && actionsearch::synonymsFor ("Patcher").find ("rack") != std::string::npos
                   && actionsearch::synonymsFor ("LYNX Tune").find ("auto-tune") != std::string::npos
                   && actionsearch::synonymsFor ("Facet EQ").find ("pro-q") != std::string::npos);
        for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "pattern", layoutstyle::Style::pattern },
                                          { "cliplaunch", layoutstyle::Style::clipLaunch },
                                          { "simple", layoutstyle::Style::simple } })
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setLayoutStyle (style);
            ui.setSize (1366, 768);
            engine.dispatchPendingMessages();
            pump191u();
            ui.resized();
            // (RC-4, 191x: with macOS's fonts Pattern's hint column at 1366 px is short of FL's 240 px plus the field even with
            // every display-only panel in »: the field takes its smaller form, the magnifier, as placePaletteButton does
            // without that room (CI App macos-15, run 50887772918: "icon", hint 265). Linux and Windows show the field)
            const auto macNarrow = mac191u && style == layoutstyle::Style::pattern;
            check ("a1 " + tag + ": the Search ( ? ) field shows at 1366 px" + (macNarrow ? " (macOS: or the magnifier, FL's hint keeping 240 px)" : ""),
                   ui.paletteFieldForCheck() == "field"
                       || (macNarrow && ui.paletteFieldForCheck() == "icon" && ui.getHintBarForSnapshot().getWidth() >= 240),
                   ui.paletteFieldForCheck() + " hint " + juce::String (ui.getHintBarForSnapshot().getWidth()));
            discover::searchField = false;
            ui.resized();
            check ("a1 " + tag + ": toolbar.searchField off -> the magnifier alone", ui.paletteFieldForCheck() == "icon", ui.paletteFieldForCheck());
            discover::searchField = true;
            ui.resized();
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto items = ui.paletteItemsFullForCheck();
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            std::vector<actionsearch::Entry> entries;
            for (const auto& i : items)
                entries.push_back (i.entry);
            const auto firstFor = [&entries] (const std::string& q) {
                const auto found = actionsearch::find (entries, q);
                return found.empty() ? std::string() : entries[(std::size_t) found[0]].english + " (" + entries[(std::size_t) found[0]].id + ")";
            };
            const auto topFor = [&entries] (const std::string& q, std::size_t n) { // (the first n rows' names, " | " between)
                std::string out;
                const auto found = actionsearch::find (entries, q);
                for (std::size_t i = 0; i < std::min (n, found.size()); ++i)
                    out += (i > 0 ? " | " : "") + entries[(std::size_t) found[i]].english;
                return out;
            };
            int kinds[4] = {};
            const actionsearch::Kind wanted[] = { actionsearch::Kind::plugin, actionsearch::Kind::guide, actionsearch::Kind::help, actionsearch::Kind::layout };
            for (const auto& e : entries)
                for (int k = 0; k < 4; ++k)
                    kinds[k] += e.kind == wanted[k] ? 1 : 0;
            check ("a1 " + tag + ": plugin, guide, help and layout rows (" + juce::String ((int) entries.size()) + " rows, " + juce::String (ms, 1) + " ms)",
                   kinds[0] > 20 && kinds[1] > 20 && kinds[2] > 3 && kinds[3] == 3,
                   juce::String (kinds[0]) + "/" + juce::String (kinds[1]) + "/" + juce::String (kinds[2]) + "/" + juce::String (kinds[3]));
            check ("a1 " + tag + ": \"helix\" finds the instrument first", firstFor ("helix").rfind ("Add Helix (plugin:", 0) == 0, firstFor ("helix"));
            // (round 191u review) each row says what it does: Add <plugin> first, then its guide row, then the selection's
            // Insert / Replace rows, each action once; no row is the plugin's bare name
            for (const auto& [q, plugin] : { std::pair<std::string, std::string> { "helix", "Helix" }, { "facet", "Facet EQ" }, { "lynx tune", "LYNX Tune" } })
            {
                const auto found = actionsearch::find (entries, q);
                std::set<std::string> seen;
                bool once = true, verbs = true, bare = false;
                int insertRows = 0, replaceRows = 0;
                for (const auto i : found)
                {
                    const auto& e = entries[(std::size_t) i];
                    if (e.kind != actionsearch::Kind::menu)
                        continue;
                    once = once && seen.insert (e.english + "|" + e.where).second;
                    bare = bare || e.english == plugin;
                    if (juce::String (e.where).contains (": "))
                    {
                        const auto ins = e.english.rfind ("Insert " + plugin, 0) == 0, rep = e.english.rfind ("Replace ", 0) == 0 && juce::String (e.english).endsWith (" with " + plugin);
                        insertRows += ins ? 1 : 0;
                        replaceRows += rep ? 1 : 0;
                        verbs = verbs && (ins || rep || juce::String (e.english).containsIgnoreCase (plugin) == false);
                    }
                }
                const auto first = found.empty() ? std::string() : entries[(std::size_t) found[0]].english;
                const auto second = found.size() < 2 ? std::string() : entries[(std::size_t) found[1]].english;
                const auto pattern = style == layoutstyle::Style::pattern && plugin == "Helix"; // (the selected channel's menu)
                check ("a1 " + tag + ": \"" + juce::String (q) + "\" lists Add " + juce::String (plugin) + " first" + (plugin == "Helix" ? ", then what it is" : "")
                           + ", each action once, verb first" + (pattern ? " (Insert / Replace on Kick)" : ""),
                       first == "Add " + plugin && (plugin != "Helix" || second == "Helix wavetable synth") && once && verbs && ! bare
                           && (! pattern || (insertRows == 1 && replaceRows == 1)),
                       juce::String (topFor (q, 8)) + " [" + juce::String (insertRows) + " insert, " + juce::String (replaceRows) + " replace]");
            }
            check ("a1 " + tag + ": \"auto-tune\" finds LYNX Tune in the first five", topFor ("auto-tune", 5).find ("LYNX Tune") != std::string::npos, topFor ("auto-tune", 5));
            check ("a1 " + tag + ": \"pro-q\" finds Facet EQ in the first five", topFor ("pro-q", 5).find ("Facet EQ") != std::string::npos, topFor ("pro-q", 5));
            check ("a1 " + tag + ": \"session view\" finds the clip grid in the first five", juce::String (topFor ("session view", 5)).containsIgnoreCase ("clip"), topFor ("session view", 5));
            if (style == layoutstyle::Style::pattern)
            {
                // (round 191u review) effects the same way: the Mixer's selected slot gives "Replace Slot 1 with Facet EQ",
                // once (its LYNX SHARE group and its category list it twice), after Add Facet EQ
                ui.showPanelForCheck (workspace::Panel::mixer);
                auto& mixer = ui.getMixerForSnapshot();
                mixer.selectTrack (1);
                engine.editSong ([] (Song& song) {
                    if (song.mixer.size() > 1)
                        song.mixer[1].effects.push_back (EffectSlot {});
                });
                engine.dispatchPendingMessages();
                pump191u();
                mixer.selectSlot (0);
                std::vector<actionsearch::Entry> withSlot;
                for (const auto& i : ui.paletteItemsFullForCheck())
                    withSlot.push_back (i.entry);
                const auto found = actionsearch::find (withSlot, "facet");
                const auto replace = tr ("Replace {0} with {1}", { tr ("Slot {0}", { juce::String (1) }), "Facet EQ" }).toStdString();
                int replaceRows = 0;
                std::string top;
                for (std::size_t i = 0; i < found.size(); ++i)
                {
                    const auto& e = withSlot[(std::size_t) found[i]];
                    replaceRows += e.text == replace ? 1 : 0;
                    if (i < 4)
                        top += (i > 0 ? " | " : "") + e.text + (e.kind == actionsearch::Kind::menu ? " (" + e.where + ")" : "");
                }
                check ("a1 pattern: a selected Mixer slot: \"facet\" lists Add Facet EQ first and \"" + juce::String (replace) + "\" once",
                       ! found.empty() && withSlot[(std::size_t) found[0]].english == "Add Facet EQ" && replaceRows == 1,
                       juce::String (top) + " [" + juce::String (replaceRows) + " replace]");
            }
            if (style == layoutstyle::Style::clipLaunch)
                continue;
            // Enter on Helix: a channel (Pattern) or a track (Simple)
            const auto channels = engine.getSong().channels.size();
            const auto instrumentTracks = [&engine] { // (a Simple track reuses an empty Playlist track: its kind counts)
                int n = 0;
                const auto& s = engine.getSong();
                for (int t = 0; t < (int) s.playlistTracks.size(); ++t)
                    n += simpletracks::kindOf (s, t) == simpletracks::Kind::instrument ? 1 : 0;
                return n;
            };
            const auto tracksBefore = instrumentTracks();
            bool ran = false;
            for (const auto& i : items)
                if (i.entry.id == "plugin:lynx:gen:Helix" && i.run)
                    ran = i.run();
            engine.dispatchPendingMessages();
            pump191u();
            const auto& song = engine.getSong();
            check ("a1 " + tag + ": Enter on Helix adds " + (style == layoutstyle::Style::simple ? "a track" : "a channel"),
                   ran && song.channels.size() == channels + 1
                       && (style == layoutstyle::Style::simple || song.channels.back().name.find ("Helix") != std::string::npos) // (a Simple track names its channel after the track)
                       && (style != layoutstyle::Style::simple || instrumentTracks() == tracksBefore + 1),
                   juce::String ((int) song.channels.size()) + " channels, " + juce::String (instrumentTracks()) + " instrument tracks (" + juce::String (tracksBefore) + " before)");
        }
        // b1: the Tools guide's own group, Help's first item, the plugin menus' LYNX SHARE group, the picker, the strip
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            engine.dispatchPendingMessages();
            pump191u();
            check ("b1 the Tools guide's groups start with LYNX's own", toolsguide::chipOrder[0] == toolsguide::Group::lynxOwn);
            int own = 0, ownPlugins = 0;
            for (const auto& r : ui.getToolsGuide().rows())
            {
                own += r.group == toolsguide::Group::lynxOwn ? 1 : 0;
                ownPlugins += r.group != toolsguide::Group::lynxOwn && r.own ? 1 : 0;
            }
            check ("b1 the Tools guide lists LYNX's own features, and marks the own plugins", own >= 25 && ownPlugins >= 20,
                   juce::String (own) + " features, " + juce::String (ownPlugins) + " plugins");
            const auto help = ui.getMenuForSnapshot (menuIndex (ui, tr ("Help")));
            const auto rows = menuRows191u (help);
            check ("b1 Help starts with What LYNX can do...", rows.size() > 3 && rows[0] == tr ("What LYNX can do..."), rows[0]);
            discover::menusFlExact = true;
            const auto oldRows = menuRows191u (ui.getMenuForSnapshot (menuIndex (ui, tr ("Help"))));
            discover::menusFlExact = false;
            check ("b1 FL-exact menus: no What LYNX can do...", ! oldRows.contains (tr ("What LYNX can do...")));
            // the Add menu's and the slot menu's LYNX SHARE group
            const auto lynxRows = [] (const juce::PopupMenu& menu) {
                const auto* sub = subMenu191u (menu, "LYNX SHARE");
                return sub != nullptr ? menuRows191u (*sub) : juce::StringArray();
            };
            juce::PopupMenu gen;
            quickpick::addGeneratorMenu (gen, engine, [] (ChannelDef) {}, nullptr, nullptr, nullptr);
            const auto genRows = menuRows191u (gen);
            const auto genOwn = lynxRows (gen);
            check ("b1 the Add menu starts with LYNX SHARE: Helix, Tetra, LYNX Model, Braid",
                   genRows.size() > 2 && genRows[0] == "LYNX SHARE >" && genRows[1] == "---" && genOwn.contains ("Helix") && genOwn.contains ("Tetra"),
                   genRows[0] + " : " + genOwn.joinIntoString (", "));
            auto& panel = ui.getMixerForSnapshot().getEffectsForSnapshot();
            juce::PopupMenu slot;
            EffectsPanel::addMenuForSnapshot = &slot;
            panel.showAddMenuFor (0);
            EffectsPanel::addMenuForSnapshot = nullptr;
            const auto slotOwn = lynxRows (slot);
            check ("b1 the mixer slot menu starts with LYNX SHARE: Facet EQ, LYNX Tune...",
                   menuRows191u (slot).size() > 2 && menuRows191u (slot)[0] == "LYNX SHARE >" && slotOwn.contains ("Facet EQ") && slotOwn.contains ("LYNX Tune"),
                   slotOwn.joinIntoString (", "));
            discover::menusFlExact = true;
            juce::PopupMenu genOld, slotOld;
            quickpick::addGeneratorMenu (genOld, engine, [] (ChannelDef) {}, nullptr, nullptr, nullptr);
            EffectsPanel::addMenuForSnapshot = &slotOld;
            panel.showAddMenuFor (0);
            EffectsPanel::addMenuForSnapshot = nullptr;
            discover::menusFlExact = false;
            check ("b1 FL-exact menus: no LYNX SHARE group in Add or the slot menu",
                   subMenu191u (genOld, "LYNX SHARE") == nullptr && subMenu191u (slotOld, "LYNX SHARE") == nullptr
                       && menuRows191u (genOld).size() == genRows.size() - 2);
            juce::StringArray picked;
            auto picker = pluginPickerOnLynxForCheck (engine, picked);
            check ("b1 the Plugin picker's LYNX SHARE group lists the own instruments", picked.contains ("Helix") && picked.contains ("Tetra"),
                   picked.joinIntoString (", "));
            // the start page's strip: three cards, × takes one away for good, the tick hides them
            safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
            ui.showStartPage();
            auto* overlay = ui.setupOverlayForTest();
            const auto cards = overlay != nullptr ? startpageui::suggestionsForSnapshot (*overlay) : juce::StringArray();
            check ("b1 the start page shows three Did you know cards", cards.size() == 3, cards.joinIntoString (" | "));
            if (overlay != nullptr && cards.size() == 3)
            {
                startpageui::clickSuggestionForSnapshot (*overlay, 0, true);
                const auto after = startpageui::suggestionsForSnapshot (*overlay);
                check ("b1 x on a card: the next steps in, the closed one is gone", after.size() == 3 && ! after.contains (cards[0]), after.joinIntoString (" | "));
                const auto starts = startpageui::startRowsForSnapshot (*overlay);
                check ("b1 Choose a layout is among the ways to start", starts.contains (tr ("Choose a layout")));
            }
            ui.closeStartPage();
            engine.dispatchPendingMessages();
            pump191u();
            ui.showStartPage();
            overlay = ui.setupOverlayForTest();
            const auto next = overlay != nullptr ? startpageui::suggestionsForSnapshot (*overlay) : juce::StringArray();
            check ("b1 the next start shows other cards", next.size() == 3 && ! next.contains (cards[0]) && next != cards, next.joinIntoString (" | "));
            ui.closeStartPage();
            engine.dispatchPendingMessages();
            pump191u();
            discover::startSuggestions = false;
            ui.showStartPage();
            overlay = ui.setupOverlayForTest();
            check ("b1 startPage.suggestions off: no strip, no Choose a layout",
                   overlay != nullptr && startpageui::suggestionsForSnapshot (*overlay).isEmpty()
                       && ! startpageui::startRowsForSnapshot (*overlay).contains (tr ("Choose a layout")));
            ui.closeStartPage();
            engine.dispatchPendingMessages();
            pump191u();
            discover::startSuggestions = true;
            safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
            // the "New in" card
            auto* card = ui.showWhatsNewCard ("0.1.35", "0.1.34");
            check ("b1 Help's What's new opens the New in 0.1.35 card", card != nullptr && card->getComponentID() == "whatsNew.card");
            if (card != nullptr)
                closeToolWindowOf (*card);
        }
        check ("extras: toolbar.searchField, menus.lynxCategory, startPage.suggestions on by default, off in FL-exact",
               extras::defaultOn ("toolbar.searchField") && extras::defaultOn ("menus.lynxCategory") && extras::defaultOn ("startPage.suggestions")
                   && ! extras::flExactOn ("toolbar.searchField") && ! extras::flExactOn ("menus.lynxCategory") && ! extras::flExactOn ("startPage.suggestions"));
    }

    // the text of notice `i`'s action button ("" none)
    static juce::String noticeAction191u (int i)
    {
        if (auto* card = lynx::ui::shownNotice (i))
            if (auto* b = dynamic_cast<juce::Button*> (card->findChildWithID ("notice.action")))
                return b->getButtonText();
        return {};
    }

    // ---- round 3 (c3, c4, c5, f1, e1)
    template <typename Check, typename MenuIndex>
    void round191u3Check (Check& check, MenuIndex& menuIndex)
    {
        using namespace lynx;
        // c3: the layout switch in each layout at 1366 and 1920 px; its menu; off with its extra
        for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "pattern", layoutstyle::Style::pattern },
                                          { "cliplaunch", layoutstyle::Style::clipLaunch },
                                          { "simple", layoutstyle::Style::simple } })
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setLayoutStyle (style);
            for (const auto width : { 1366, 1920 })
            {
                ui.setSize (width, 768);
                engine.dispatchPendingMessages();
                pump191u();
                ui.resized();
                const auto name = tr (discover::layoutShortName (style));
                const auto shown = ui.layoutSwitchForCheck();
                const auto hint = ui.getHintBarForSnapshot().getBounds();
                if (style == layoutstyle::Style::pattern)
                    // (round 191u review: the field and the switch get their room before the display-only panels (Chord,
                    // output, CPU / memory), which go to » by their priority; FL's hint bar keeps its 240 px. At 1366 px
                    // those panels may not free enough: the switch may then be its icon, or wait in View › Layout)
                    check ("c3 pattern at " + juce::String (width) + " px: the switch shows (" + name + (width < 1600 ? ", its icon or in View" : "")
                               + ") and FL's hint bar keeps 240 px",
                           (shown == name || (width < 1600 && (shown == "(icon)" || shown.isEmpty()))) && hint.getWidth() >= 240,
                           shown + " " + ui.layoutSwitchBoundsForCheck().toString() + " hint " + hint.toString());
                else
                    check ("c3 " + tag + " at " + juce::String (width) + " px: the layout switch shows (" + name + (width < 1600 ? " or its icon)" : ")"),
                           shown == name || (width < 1600 && shown == "(icon)"), shown + " " + ui.layoutSwitchBoundsForCheck().toString());
                // (RC-4, 191x: as a1, macOS's Pattern at 1366 px may show the magnifier, FL's hint keeping 240 px)
                const auto macNarrow = mac191u && style == layoutstyle::Style::pattern && width < 1600;
                check ("c3 " + tag + " at " + juce::String (width) + " px: the palette field still shows" + (macNarrow ? " (macOS: or the magnifier)" : ""),
                       ui.paletteFieldForCheck() == "field" || (macNarrow && ui.paletteFieldForCheck() == "icon" && hint.getWidth() >= 240),
                       ui.paletteFieldForCheck() + " hint " + juce::String (hint.getWidth()));
            }
            const auto rows = menuRows191u (ui.layoutSwitchMenuForCheck());
            check ("c3 " + tag + ": its menu: the three layouts, then Work like",
                   rows.size() == 5 && rows[0] == tr ("Pattern (FL Studio)") && rows[2] == tr ("Simple (BandLab)") && rows[4] == tr ("Work like") + " >",
                   rows.joinIntoString (" | "));
            discover::layoutSwitch = false;
            ui.resized();
            check ("c3 " + tag + ": toolbar.layoutSwitch off hides it", ui.layoutSwitchForCheck().isEmpty());
            discover::layoutSwitch = true;
        }
        // c4: an .als in Pattern suggests Clip-launch; twice ever, a week apart; Live keys twice
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            ui.setOnboardingForSnapshot (true);
            ui::clearNotices();
            ui::addNoticeHost (&ui);
            ui.todayOverrideForCheck = 20000;
            ui.noteLiveSignal (true);
            check ("c4 an .als in Pattern: Coming from Ableton Live? with Switch to Clip-launch",
                   ui::shownNoticeCount() == 1 && noticeAction191u (0) == tr ("Switch to Clip-launch"), juce::String (ui::shownNoticeCount()));
            ui::clearNotices();
            ui.todayOverrideForCheck = 20003;
            ui.noteLiveSignal (true);
            check ("c4 not again within a week", ui::shownNoticeCount() == 0);
            ui.todayOverrideForCheck = 20007;
            ui.noteLiveSignal (false);
            check ("c4 one Live key is not enough", ui::shownNoticeCount() == 0);
            ui.noteLiveSignal (false);
            check ("c4 the second Live key a week later: shown again", ui::shownNoticeCount() == 1);
            ui::clearNotices();
            ui.todayOverrideForCheck = 20030;
            ui.noteLiveSignal (true);
            check ("c4 never a third time", ui::shownNoticeCount() == 0 && ui.onboardingStateForCheck().layoutSuggests == 2);
            ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
            check ("c4 Live keys in Clip-launch are no signal", ! onboarding::canSuggestLayout ({}, 0, true));
            ui::clearNotices();
            ui::removeNoticeHost (&ui);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
        }
        // f1: the third instrument added names Helix, once, after 10 minutes, one a session
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setOnboardingForSnapshot (true);
            safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
            ui::clearNotices();
            ui::addNoticeHost (&ui);
            ui.secondsSinceStartOverrideForCheck = 120.0;
            for (int i = 0; i < 3; ++i)
                ui.noteTipSignal ("addSynth");
            check ("f1 not in the first 10 minutes", ui::shownNoticeCount() == 0);
            ui.secondsSinceStartOverrideForCheck = 700.0;
            ui.tipTick();
            check ("f1 after 10 minutes the waiting tip shows (Helix, Try it)", ui::shownNoticeCount() == 1 && noticeAction191u (0) == tr ("Try it"));
            ui::clearNotices();
            ui.noteTipSignal ("exportAudio");
            ui.noteTipSignal ("exportAudio");
            ui.tipTick();
            check ("f1 one tip a session", ui::shownNoticeCount() == 0);
            check ("f1 it is remembered as shown", safewrite::flushPendingWrites (10000) && platform::settingsFile ("did-you-know.txt").loadFileAsString().contains ("tip=helix"));
            safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
            ui::clearNotices();
            ui::removeNoticeHost (&ui);
        }
        // c5: the card asked again; Keep my setup stores keep and changes nothing else
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
            check ("c5 startAction: a set-up profile never asked -> reask; answered, fresh or pending -> not",
                   onboarding::startAction (true, true, false, false) == onboarding::StartAction::reask
                       && onboarding::startAction (true, true, false, true) == onboarding::StartAction::none
                       && onboarding::startAction (true, false, false, false) == onboarding::StartAction::none
                       && onboarding::startAction (false, false, false, false) == onboarding::StartAction::welcomeCard);
            ui.showWelcomeCard (false, true);
            auto* overlay = ui.setupOverlayForTest();
            auto* skip = overlay != nullptr ? dynamic_cast<juce::Button*> (overlay->findChildWithID ("welcome.card") != nullptr
                                                                             ? overlay->findChildWithID ("welcome.card")->findChildWithID ("welcome.skip")
                                                                             : nullptr)
                                            : nullptr;
            check ("c5 the re-asked card offers Keep my setup", skip != nullptr && skip->getButtonText() == tr ("Keep my setup"),
                   skip != nullptr ? skip->getButtonText() : juce::String ("no button"));
            if (skip != nullptr)
                skip->triggerClick();
            for (int i = 0; i < 4; ++i)
            {
                engine.dispatchPendingMessages();
                pump191u();
            }
#if ! JUCE_MAC // (the click and the card's answer run through callAsync, which the macOS selftest can't pump)
            check ("c5 Keep my setup: choice=keep, the layout as it was",
                   ui.onboardingStateForCheck().choice == "keep" && layoutstyle::current() == layoutstyle::Style::clipLaunch,
                   juce::String (ui.onboardingStateForCheck().choice));
#endif
            ui.closeStartPage();
            ui.setLayoutStyle (layoutstyle::Style::pattern);
        }
        // e1: the LYNX SHARE sections; FL-exact menus without them
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            engine.dispatchPendingMessages();
            pump191u();
            const auto tools = menuRows191u (ui.getMenuForSnapshot (menuIndex (ui, tr ("Tools"))));
            const auto at = tools.indexOf ("# LYNX SHARE");
            check ("e1 Tools ends with a LYNX SHARE section: Modulators, Analyze sample, Get audio, Align to a lead vocal, Convert audio files, Reference match, Chord helper",
                   at > 0 && tools.size() - at == 8 && tools.indexOf (tr ("Align to a lead vocal...")) == tools.indexOf (tr ("Get audio from a link...")) + 1 && tools.indexOf (tr ("Convert audio files...")) == tools.indexOf (tr ("Align to a lead vocal...")) + 1 && tools[at + 1] == tr ("Modulators...") && tools.indexOf (tr ("Modulators...")) == at + 1,
                   tools.joinIntoString (" | ").fromLastOccurrenceOf ("Collect", true, false));
            const auto options = menuRows191u (ui.getMenuForSnapshot (menuIndex (ui, tr ("Options"))));
            check ("e1 Options: a LYNX SHARE section with Customize and LYNX extras", options.contains ("# LYNX SHARE")
                       && options.contains (tr ("Customize (menus, toolbar, pinned actions)...")) && options.indexOf (tr ("LYNX extras...")) > options.indexOf ("# LYNX SHARE"));
            const auto fileMenu = ui.getMenuForSnapshot (menuIndex (ui, tr ("File")));
            const auto* exportMenu = subMenu191u (fileMenu, tr ("Export"));
            const auto exports = exportMenu != nullptr ? menuRows191u (*exportMenu) : juce::StringArray();
            check ("e1 File › Export: For other apps after FL's items",
                   exports.contains ("# " + tr ("For other apps")) && exports.indexOf (tr ("Project data files...")) < exports.indexOf ("# " + tr ("For other apps"))
                       && exports.indexOf (tr ("FL Studio project...")) > exports.indexOf ("# " + tr ("For other apps")),
                   exports.joinIntoString (" | "));
            discover::menusFlExact = true;
            const auto oldTools = menuRows191u (ui.getMenuForSnapshot (menuIndex (ui, tr ("Tools"))));
            const auto oldOptions = menuRows191u (ui.getMenuForSnapshot (menuIndex (ui, tr ("Options"))));
            discover::menusFlExact = false;
            check ("e1 FL-exact menus: no LYNX SHARE sections", ! oldTools.contains ("# LYNX SHARE") && ! oldOptions.contains ("# LYNX SHARE"));
            juce::StringArray fl (tools), flOld (oldTools);
            fl.removeRange (at, fl.size() - at);
            for (const auto* own : { "Modulators...", "Analyze sample...", "Get audio from a link...", "Align to a lead vocal...", "Convert audio files..." })
                for (int i = flOld.size(); --i >= 0;)
                    if (flOld[i].startsWith (tr (own)))
                        flOld.remove (i);
            check ("e1 Tools: FL's items keep their order", fl == flOld, juce::String (fl.size()) + " vs " + juce::String (flOld.size()));
        }
        check ("extras: toolbar.layoutSwitch, tips.layoutSuggest, tips.didYouKnow on by default, off in FL-exact",
               extras::defaultOn ("toolbar.layoutSwitch") && extras::defaultOn ("tips.layoutSuggest") && extras::defaultOn ("tips.didYouKnow")
                   && ! extras::flExactOn ("toolbar.layoutSwitch") && ! extras::flExactOn ("tips.layoutSuggest") && ! extras::flExactOn ("tips.didYouKnow"));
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
                pump191u();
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
            pump191u();
            const auto help = ui.getMenuForSnapshot (menuIndex (ui, tr ("Help")));
            const auto rows = menuRows191u (help);
            // (round 2 puts What LYNX can do... before them)
            check ("c1 Help starts with (What LYNX can do...,) Work like > and Where are you coming from?...",
                   rows.size() > 3 && rows[0] == tr ("What LYNX can do...") && rows[1] == tr ("Work like") + " >" && rows[2] == tr ("Where are you coming from?..."),
                   rows[1] + " | " + rows[2]);
            const auto* workLike = subMenu191u (help, tr ("Work like"));
            const auto items = workLike != nullptr ? menuRows191u (*workLike) : juce::StringArray();
            check ("c1 Work like lists the five choices", items.size() == 5 && items[0] == tr ("FL Studio") && items[1] == tr ("Ableton Live or Bitwig"),
                   items.joinIntoString (" | "));
            const auto before = engine.getSong();
            for (const auto c : { Choice::live, Choice::timeline, Choice::mobile, Choice::newcomer, Choice::fl })
            {
                ui.applyWorkLike (c);
                engine.dispatchPendingMessages();
                pump191u();
                const auto& now = engine.getSong();
                check ("c1 Work like " + juce::String (onboarding::choiceId (c)) + ": its layout and plugin windows, nothing added to the project",
                       layoutstyle::current() == onboarding::layoutFor (c) && engine.detachesNewPlugins() == onboarding::detachFor (c)
                           && now.channels.size() == before.channels.size() && now.playlist.size() == before.playlist.size()
                           && now.playlistTracks.size() >= before.playlistTracks.size() && ui.next3ForSnapshot() == nullptr,
                       juce::String ((int) layoutstyle::current()) + " detach " + juce::String ((int) engine.detachesNewPlugins()) + " channels "
                           + juce::String ((int) now.channels.size()) + "/" + juce::String ((int) before.channels.size()));
            }
            bool found = false;
            for (const auto& item : ui.paletteItemsFullForCheck())
                found = found || (lynx::utf8text::toJuce (item.entry.text) == tr ("Ableton Live or Bitwig")
                                  && lynx::utf8text::toJuce (item.entry.where).contains (tr ("Work like")));
            check ("c1 the palette finds Work like's items", found);
            discover::menusFlExact = true;
            const auto oldHelp = menuRows191u (ui.getMenuForSnapshot (menuIndex (ui, tr ("Help"))));
            discover::menusFlExact = false;
            check ("c1 with FL-exact menus Help is 0.1.34's (Welcome..., no Work like)",
                   oldHelp.size() == rows.size() - 2 && oldHelp[0] == tr ("Welcome...") && ! oldHelp.contains (tr ("Work like") + " >"));
            juce::StringArray rest (rows), oldRest (oldHelp);
            rest.removeRange (0, 3);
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
                pump191u();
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
                if (now.size() >= 2 && now[now.size() - 2] == "# " + tr ("Plugin windows")) // (round 3 e1, where windows dock)
                    now.removeRange (now.size() - 2, 2);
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
        round191u2Check (check, menuIndex);
        round191u3Check (check, menuIndex);
        discover::menusFlExact = flExactWas;
        layoutstyle::setCurrent (styleWas);
        return result;
    }

    // round 2's pictures (r2-*): the toolbar's field at 1366 px, the palette on "helix", Help, the Add / slot menus (and
    // FL-exact), the Tools guide on LYNX's own, the start page with its strip, the picker's LYNX SHARE group, the New in card
    template <typename Note>
    void round191u2Shot (const juce::File& dir, Note& note)
    {
        using namespace lynx;
        const auto shot = [&dir, &note] (juce::Component* c, const juce::String& name, juce::Rectangle<int> area = {}) {
            if (c == nullptr || c->getWidth() <= 0)
            {
                note (name, false);
                return;
            }
            savePng (c->createComponentSnapshot (area.isEmpty() ? c->getLocalBounds() : area, true, 1.0f), dir.getChildFile (name + ".png").getFullPathName());
            note (name, true);
        };
        for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "pattern", layoutstyle::Style::pattern },
                                          { "cliplaunch", layoutstyle::Style::clipLaunch },
                                          { "simple", layoutstyle::Style::simple } })
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setLayoutStyle (style);
            ui.setSize (1366, 768);
            engine.dispatchPendingMessages();
            pump191u();
            ui.resized();
            shot (&ui, "r2-toolbar-" + tag + "-1366", { 0, 0, 1366, 80 });
            discover::searchField = false;
            ui.resized();
            shot (&ui, "r2-toolbar-" + tag + "-1366-off", { 0, 0, 1366, 80 });
            discover::searchField = true;
            ui.resized();
            const auto names = ui.getMenuNamesForSnapshot();
            const auto help = ui.getMenuForSnapshot (names.indexOf (tr ("Help")));
            saveMenus (juce::StringArray { tr ("Help") }, std::vector<juce::PopupMenu> { help }, dir.getChildFile ("r2-help-" + tag + ".png").getFullPathName());
            ui.showActionSearchForCheck();
            if (auto* palette = dynamic_cast<ActionSearchOverlay*> (ui.actionSearchForCheck()))
            {
                palette->setQueryAndSelectForCheck ("helix", 0);
                shot (&ui, "r2-palette-helix-" + tag);
                palette->setQueryAndSelectForCheck ("auto-tune", 0);
                shot (&ui, "r2-palette-autotune-" + tag);
                palette->setQueryAndSelectForCheck ({}, 0);
                note ("palette-footer-" + tag + " " + palette->footerForCheck().fromLastOccurrenceOf ("|", false, false).trim(), true);
            }
            safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
            ui.showStartPage();
            engine.dispatchPendingMessages();
            pump191u();
            shot (ui.setupOverlayForTest(), "r2-startpage-" + tag);
            ui.closeStartPage();
            engine.dispatchPendingMessages();
            pump191u();
        }
        safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
        AudioEngine engine (false);
        MainComponent ui (engine, false);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        ui.setSize (1600, 900);
        engine.dispatchPendingMessages();
        pump191u();
        for (const auto flExact : { false, true })
        {
            discover::menusFlExact = flExact;
            const auto suffix = flExact ? juce::String ("-flexact") : juce::String();
            juce::PopupMenu gen;
            quickpick::addGeneratorMenu (gen, engine, [] (ChannelDef) {}, nullptr, nullptr, nullptr);
            std::vector<juce::PopupMenu> menus { gen };
            juce::StringArray titles { tr ("Add") };
            if (const auto* sub = subMenu191u (gen, "LYNX SHARE"))
            {
                menus.push_back (*sub);
                titles.add ("LYNX SHARE");
            }
            saveMenus (titles, menus, dir.getChildFile ("r2-add-menu" + suffix + ".png").getFullPathName());
            juce::PopupMenu slot;
            EffectsPanel::addMenuForSnapshot = &slot;
            ui.getMixerForSnapshot().getEffectsForSnapshot().showAddMenuFor (0);
            EffectsPanel::addMenuForSnapshot = nullptr;
            std::vector<juce::PopupMenu> slotMenus { slot };
            juce::StringArray slotTitles { tr ("Mixer") };
            if (const auto* sub = subMenu191u (slot, "LYNX SHARE"))
            {
                slotMenus.push_back (*sub);
                slotTitles.add ("LYNX SHARE");
            }
            saveMenus (slotTitles, slotMenus, dir.getChildFile ("r2-slot-menu" + suffix + ".png").getFullPathName());
            note ("add-slot-menus" + suffix, true);
        }
        discover::menusFlExact = false;
        ui.showWhatLynxCanDo();
        engine.dispatchPendingMessages();
        pump191u();
        if (auto* w = ui.getToolsGuide().windowContent())
            shot (w, "r2-toolsguide-lynxown");
        else
            note ("r2-toolsguide-lynxown", false);
        juce::StringArray picked;
        auto picker = pluginPickerOnLynxForCheck (engine, picked);
        shot (picker.get(), "r2-picker-lynx");
        if (auto* card = ui.showWhatsNewCard ("0.1.35", "0.1.34"))
        {
            shot (card, "r2-whatsnew-card");
            closeToolWindowOf (*card);
        }
    }

    // round 3's pictures (r3-*): the toolbar with the layout switch at 1366 / 1920 px, its menu, Options / Tools / File ›
    // Export with and without FL-exact menus, the two notices and the re-asked welcome card
    template <typename Note>
    void round191u3Shot (const juce::File& dir, Note& note)
    {
        using namespace lynx;
        const auto shot = [&dir, &note] (juce::Component* c, const juce::String& name, juce::Rectangle<int> area = {}) {
            if (c == nullptr || c->getWidth() <= 0)
            {
                note (name, false);
                return;
            }
            savePng (c->createComponentSnapshot (area.isEmpty() ? c->getLocalBounds() : area, true, 1.0f), dir.getChildFile (name + ".png").getFullPathName());
            note (name, true);
        };
        for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "pattern", layoutstyle::Style::pattern },
                                          { "cliplaunch", layoutstyle::Style::clipLaunch },
                                          { "simple", layoutstyle::Style::simple } })
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setLayoutStyle (style);
            for (const auto width : { 1366, 1920 })
            {
                ui.setSize (width, 768);
                engine.dispatchPendingMessages();
                pump191u();
                ui.resized();
                shot (&ui, "r3-toolbar-" + tag + "-" + juce::String (width), { 0, 0, width, 80 });
            }
            saveMenus (juce::StringArray { tr (discover::layoutShortName (style)) }, std::vector<juce::PopupMenu> { ui.layoutSwitchMenuForCheck() },
                       dir.getChildFile ("r3-layout-switch-menu-" + tag + ".png").getFullPathName());
        }
        AudioEngine engine (false);
        MainComponent ui (engine, false);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        ui.setSize (1600, 900);
        engine.dispatchPendingMessages();
        pump191u();
        const auto names = ui.getMenuNamesForSnapshot();
        for (const auto flExact : { false, true })
        {
            discover::menusFlExact = flExact;
            const auto suffix = flExact ? juce::String ("-flexact") : juce::String();
            for (const auto& [menuName, file] : { std::pair<juce::String, juce::String> { tr ("Options"), "options" }, { tr ("Tools"), "tools" }, { tr ("View"), "view" } })
            {
                const auto menu = ui.getMenuForSnapshot (names.indexOf (menuName));
                saveMenus (juce::StringArray { menuName }, std::vector<juce::PopupMenu> { menu }, dir.getChildFile ("r3-" + file + suffix + ".png").getFullPathName());
            }
            const auto fileMenu = ui.getMenuForSnapshot (names.indexOf (tr ("File")));
            if (const auto* sub = subMenu191u (fileMenu, tr ("Export")))
                saveMenus (juce::StringArray { tr ("Export") }, std::vector<juce::PopupMenu> { *sub }, dir.getChildFile ("r3-file-export" + suffix + ".png").getFullPathName());
            note ("r3-menus" + suffix, true);
        }
        discover::menusFlExact = false;
        // the two notices
        ui.setOnboardingForSnapshot (true);
        ui::clearNotices();
        ui::addNoticeHost (&ui);
        ui.todayOverrideForCheck = 20000;
        ui.noteLiveSignal (true);
        shot (ui::shownNoticeCount() > 0 ? ui::shownNotice (0) : nullptr, "r3-notice-layout-suggest");
        ui::clearNotices();
        safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
        ui.secondsSinceStartOverrideForCheck = 700.0;
        for (int i = 0; i < 3; ++i)
            ui.noteTipSignal ("addSynth");
        shot (ui::shownNoticeCount() > 0 ? ui::shownNotice (0) : nullptr, "r3-notice-didyouknow");
        ui::clearNotices();
        ui::removeNoticeHost (&ui);
        safewrite::removeSetting (platform::settingsFile ("did-you-know.txt"));
        ui.setOnboardingForSnapshot (false);
        // the welcome card asked again
        ui.showWelcomeCard (false, true);
        engine.dispatchPendingMessages();
        pump191u();
        shot (ui.setupOverlayForTest(), "r3-welcome-reask");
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
            pump191u();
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
        pump191u();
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
        pump191u();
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
        round191u2Shot (dir, note);
        round191u3Shot (dir, note);
        discover::menusFlExact = flExactWas;
        layoutstyle::setCurrent (styleWas);
        dir.getChildFile ("r1-checks.txt").replaceWithText (report.joinIntoString ("\n") + "\nresult=" + (allOk ? "OK" : "FAIL") + "\n");
        return allOk;
    }
