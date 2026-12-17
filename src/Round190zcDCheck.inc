    // Round 190zc-D (0.1.35 audit B5 docs + the Tools guide window rows): the Tools guide's rows for the toolbar controls
    // and the chord tools, each toolbar button's own glyph on its row (C-toolbar e041f5, K-icons 987a9c), the "when" and
    // "where" lines of the built-in instruments and effects (C-toolsGuide e03a99), the selected row's whole text under the
    // list (9df309), dimmed group chips with nothing to list (f8d158) and the Live device names the search finds (B-Live*).
    // Included in the app class of Main.cpp; --round190zcDtest <report> [<shot prefix>] and --selftest "round190zcD".
    // Opens no menu and no modal; closes the guide and the windows Show me opened. Shots (with a prefix, in the language
    // the app runs in): <prefix>-<name>.png and @150.png.
    juce::String zcdShots;
    void zcdSnap (juce::Component& c, const juce::String& name)
    {
        if (zcdShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
            const juce::File file (zcdShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190zcDCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zcdShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        // ---- the data (no window): the new rows, their texts in the 14 tables, the plugin lines
        {
            juce::StringArray missing;
            for (const auto* id : { "tb.open", "tb.redo", "tb.recordOptions", "tb.songTime", "tb.songPosition", "tb.detectedChord",
                                    "tool.chordStamp", "tool.chordHelper", "tool.chordLane" })
                if (toolsguide::findItem (id) == nullptr)
                    missing.add (id);
            check ("the new toolbar and chord tool rows exist", missing.isEmpty(), missing.joinIntoString (", "));
            juce::StringArray noWhen;
            for (const auto& c : toolsguide::catalog::categories)
                if (juce::String (toolsguide::pluginWhen (c.id, true)) == toolsguide::pluginWhen ("", true)
                    && juce::String (toolsguide::pluginWhen (c.id, false)) == toolsguide::pluginWhen ("", false))
                    noWhen.add (c.id);
            check ("every catalogue category has its own 'when' line", noWhen.isEmpty(), noWhen.joinIntoString (", "));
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
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            ui.resetLayoutForStyle();
            closeModals();
            settle (250);
            auto& guide = ui.getToolsGuide();
            const auto rows = guide.rows();
            const auto rowOf = [&rows] (const std::string& id) -> const toolsguide::Row* {
                for (const auto& r : rows)
                    if (r.id == id)
                        return &r;
                return nullptr;
            };

            // ---- e041f5 / 987a9c: every toolbar button with a quick tip has a row that rings it by that name, with the
            // button's own glyph (the window buttons have the window rows; New pattern / Pattern options / Snap on / off
            // belong to the Pattern and Snap rows next to them)
            {
                juce::StringArray noRow, wrongGlyph, matched;
                // (round 190zc lead: Pattern mode is the other half of the tb.mode row, whose target is the Song mode button)
                const juce::StringArray elsewhere { tr ("New pattern"), tr ("New pattern (find first / next empty)"), tr ("Pattern options"), tr ("Snap on / off"), tr ("New project"), tr ("Pattern mode") };
                for (auto* child : ui.getChildren())
                {
                    auto* button = dynamic_cast<IconButton*> (child);
                    if (button == nullptr || ! button->isShowing() || ! ui.getToolbarBoundsForSnapshot().contains (button->getBounds()))
                        continue;
                    const auto name = ui::quickTipOf (*button).upToFirstOccurrenceOf ("\t", false, false);
                    if (name.isEmpty())
                        continue;
                    const toolsguide::Row* found = nullptr;
                    for (const auto& r : rows)
                        for (const auto& l : toolsguide::parseTarget (r.target))
                            if (found == nullptr && l.kind == "tip" && tr (utf8text::toJuce (l.value)) == name)
                                found = &r;
                    if (found == nullptr)
                    {
                        // a window button: its window's row (panel name)
                        for (const auto& r : rows)
                            if (found == nullptr && r.group == toolsguide::Group::windows && utf8text::toJuce (r.name) == name)
                                found = &r;
                    }
                    if (found == nullptr)
                    {
                        if (! elsewhere.contains (name))
                            noRow.add (name);
                        continue;
                    }
                    matched.add (name);
                    if (button->getIcon() != Icon::none && found->glyph != (int) button->getIcon())
                        wrongGlyph.add (name + " (" + utf8text::toJuce (found->id) + ")");
                }
                check ("every toolbar button has a Tools guide row (" + juce::String (matched.size()) + " buttons)", noRow.isEmpty() && matched.size() >= 15,
                       noRow.joinIntoString (", "));
                check ("each of those rows shows its button's own glyph", wrongGlyph.isEmpty(), wrongGlyph.joinIntoString (", "));
                int toolbarRows = 0, withGlyph = 0;
                for (const auto& r : rows)
                    if (r.group == toolsguide::Group::toolbar)
                    {
                        ++toolbarRows;
                        withGlyph += r.glyph > 0 ? 1 : 0;
                    }
                check ("toolbar rows with a glyph: " + juce::String (withGlyph) + " of " + juce::String (toolbarRows), withGlyph + 5 >= toolbarRows);
            }

            // ---- e03a99: the instruments and effects have a "when" and a "where" line
            {
                int plugins = 0, whenAndWhere = 0, ownWhen = 0;
                for (const auto& r : rows)
                    if (r.group == toolsguide::Group::instruments || r.group == toolsguide::Group::effects)
                    {
                        ++plugins;
                        whenAndWhere += ! r.when.empty() && ! r.where.empty() && r.glyph > 0 ? 1 : 0;
                        ownWhen += ! r.categoryId.empty() ? 1 : 0;
                    }
                check ("every built-in instrument and effect row has when / where / glyph (" + juce::String (whenAndWhere) + " of " + juce::String (plugins)
                           + ", " + juce::String (ownWhen) + " by their category)",
                       plugins >= 80 && whenAndWhere == plugins && ownWhen * 10 >= plugins * 9);
            }

            // ---- the window: the detail pane (9df309), the chips (f8d158), the Live device names (B-Live*)
            guide.showWindow();
            settle (80);
            auto* window = guide.windowContent();
            check ("the guide opens", window != nullptr);
            if (window != nullptr)
            {
                guide.setQueryForCheck ("Live devices", -1);
                settle (30);
                const auto* live = rowOf ("help.liveDevices");
                const auto pane = guide.detailsForCheck();
                auto* details = window->findChildWithID ("toolsGuide.details");
                check ("the selected row's whole text shows under the list (what / when)", live != nullptr && pane.size() == 3
                           && pane[0] == utf8text::toJuce (live->what) && pane[1] == utf8text::toJuce (live->when)
                           && details != nullptr && details->isVisible() && details->getHeight() >= 40,
                       pane.joinIntoString (" | "));
                zcdSnap (*window, "guide-live-details");

                // (within Help and search: the effects' own Frequency / Pitch Shifter rows match "Shifter" too)
                guide.setQueryForCheck ("Shifter", (int) toolsguide::Group::help);
                settle (30);
                const auto shifter = guide.detailsForCheck();
                guide.setQueryForCheck ("Auto Filter Legacy", -1);
                settle (30);
                const auto legacy = guide.detailsForCheck();
                check ("the search finds Live's Shifter and Auto Filter Legacy on the Live devices row", live != nullptr && guide.listedForCheck() >= 1
                           && shifter.size() == 3 && shifter[0] == utf8text::toJuce (live->what) && legacy.size() == 3
                           && legacy[0] == shifter[0]);

                guide.setQueryForCheck ("reverb", (int) toolsguide::Group::effects);
                settle (30);
                const auto fx = guide.detailsForCheck();
                check ("an effect's pane has its when and where lines", fx.size() == 3 && fx[1].isNotEmpty() && fx[2].isNotEmpty()
                                                                        && fx[2] == tr (toolsguide::pluginWhere (false, layoutstyle::Style::pattern)),
                       fx.joinIntoString (" | "));
                zcdSnap (*window, "guide-effect-details");

                // a query that only toolbar rows match: the other groups' chips are dimmed, All and Toolbar stay live
                guide.setQueryForCheck ("metronome", -1);
                settle (30);
                const auto toolbarLive = guide.chipEnabledForCheck ((int) toolsguide::Group::toolbar) && guide.chipEnabledForCheck (-1);
                const auto fxDim = ! guide.chipEnabledForCheck ((int) toolsguide::Group::effects) && ! guide.chipEnabledForCheck ((int) toolsguide::Group::instruments);
                zcdSnap (*window, "guide-chips-dimmed");
                guide.setQueryForCheck ("zzqqxx", -1);
                settle (30);
                int liveChips = 0;
                for (int i = 0; i < toolsguide::groupCount; ++i)
                    liveChips += guide.chipEnabledForCheck (i) ? 1 : 0;
                const auto nothing = guide.listedForCheck() == 0 && guide.chipEnabledForCheck (-1) && liveChips == 0 && guide.detailsForCheck().isEmpty();
                guide.setQueryForCheck ("", -1);
                settle (30);
                int allLive = 0;
                for (int i = -1; i < toolsguide::groupCount; ++i)
                    allLive += guide.chipEnabledForCheck (i) ? 1 : 0;
                check ("group chips with nothing to list are dimmed; the shown group and All stay live; the pane hides with no row",
                       toolbarLive && fxDim && nothing && allLive == toolsguide::groupCount + 1,
                       juce::String ((int) toolbarLive) + " " + juce::String ((int) fxDim) + " " + juce::String ((int) nothing) + " " + juce::String (allLive));
                guide.setQueryForCheck ("chord", -1);
                settle (30);
                zcdSnap (*window, "guide-chord-rows");
                guide.closeWindow();
                settle (40);
            }

            // ---- Show me on the new rows (Pattern layout)
            {
                juce::StringArray failed;
                for (const auto* id : { "tb.open", "tb.redo", "tb.recordOptions", "tb.songTime", "tb.songPosition", "tb.detectedChord",
                                        "tool.chordStamp", "tool.chordHelper", "tool.chordLane" })
                {
                    guide.showMe (id);
                    settle (40);
                    guide.settleForCheck();
                    settle (10);
                    auto* target = guide.coachTargetForCheck();
                    if (! guide.coachShowing() || target == nullptr || ! target->isShowing() || guide.ringForCheck().isEmpty())
                        failed.add (juce::String (id) + (target == nullptr ? " (no control)" : " (no ring)"));
                    guide.clickForCheck ("gotIt");
                    closeModals();
                }
                check ("Show me rings a control for each new row", failed.isEmpty(), failed.joinIntoString (", "));
            }
            closeAllToolWindows();
            closeModals();
            ui.removeFromDesktop();
        }
        layoutstyle::setCurrent (layoutBefore);
        settle (30);
        check ("no window left behind", juce::Component::getCurrentlyModalComponent() == nullptr && findToolWindow ("toolsGuide") == nullptr
                                            && findToolWindow ("chordHelper") == nullptr);
        return result;
#endif
    }
