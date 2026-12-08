    // Round 190ws (crash in the published 0.1.32-0.1.34: View › Layout style Clip-launch → Pattern or Simple → Clip-launch,
    // any project). The empty-state hint over the clip grid stayed in the grid's component listeners when the grid left the
    // window, the hint was deleted for the next layout's, and putting the grid back called the freed hint
    // (ui/Onboarding.cpp, EmptyHintCard::attachTo). This check, on a main window on the desktop with the empty-state hints on:
    //  - every ordered layout transition (Pattern → Clip-launch → Simple → Pattern → Simple → Clip-launch → Pattern), 20 cycles,
    //    (1) on an empty project, (2) with windows and docks open (Mixer, Piano roll, Browser, Channel rack, a channel's editor,
    //    the detail view, the Tools guide, the Simple layout's Lyrics and Finish docks), (3) with a demo song open;
    //  - after each switch: the layout is the one asked for; the hint cards hold exactly one view registration per card that
    //    watches a view (none left behind by a deleted card); the hint is the layout's own and sits over its view; the
    //    clip grid and the detail view are in the window only in Clip-launch.
    // Leaves no window behind. --round190wstest <report> and --selftest "round190ws". Under ASan (scripts/build-sanitize.sh)
    // the old code fails here with a heap-use-after-free at the second Clip-launch entry.
    juce::String round190wsCheck (juce::String& log)
    {
        using namespace lynx;
        using Style = layoutstyle::Style;
        using Panel = workspace::Panel;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the UI part skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (1);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };
        struct Keep
        {
            Style layout = layoutstyle::current();
            bool detail = DetailView::shownSetting;
            ~Keep()
            {
                layoutstyle::setCurrent (layout);
                DetailView::shownSetting = detail;
            }
        } keep;

        const auto baseline = onboardui::EmptyHintCard::listeningForChecks(); // (cards of other windows, if any)
        // every ordered transition once per cycle: P→C, C→S, S→P, P→S, S→C, C→P
        constexpr Style order[] = { Style::clipLaunch, Style::simple, Style::pattern, Style::simple, Style::clipLaunch, Style::pattern };
        const auto name = [] (Style s) { return juce::String (layoutstyle::id (s)); };

        // `emptySong`: the hint must be the layout's own (an empty project in Pattern and Clip-launch shows one)
        const auto cycle = [&] (MainComponent& ui, const juce::String& what, bool emptySong, int cycles) {
            juce::String bad;
            int switches = 0, hintsSeen = 0;
            Style from = layoutstyle::current();
            for (int c = 0; c < cycles && bad.isEmpty(); ++c)
                for (const auto s : order)
                {
                    ui.setLayoutStyle (s);
                    settle (c == 0 ? 15 : 2);
                    ++switches;
                    const auto step = name (from) + " -> " + name (s) + " (cycle " + juce::String (c + 1) + ")";
                    from = s;
                    if (layoutstyle::current() != s || ui.isClipLaunchWorkflow() != (s == Style::clipLaunch))
                        bad = step + ": the layout did not switch";
                    auto* card = ui.emptyHintForSnapshot();
                    const auto watching = card != nullptr && card->getView() != nullptr ? 1 : 0;
                    if (bad.isEmpty() && onboardui::EmptyHintCard::listeningForChecks() != baseline + watching)
                        bad = step + ": " + juce::String (onboardui::EmptyHintCard::listeningForChecks() - baseline)
                            + " view registrations held by the hint cards, " + juce::String (watching) + " expected";
                    if (bad.isEmpty() && card != nullptr && card->getView() != nullptr && card->getParentComponent() != nullptr
                        && card->getParentComponent() != card->getView()->getParentComponent())
                        bad = step + ": the hint is not over its view";
                    if (bad.isEmpty() && emptySong && s != Style::simple)
                    {
                        const auto want = s == Style::clipLaunch ? onboarding::EmptyHint::clipGrid : onboarding::EmptyHint::playlist;
                        auto* view = s == Style::clipLaunch ? ui.getClipGridForSnapshot() : nullptr;
                        if (card == nullptr || card->getKind() != want || (view != nullptr && card->getView() != view))
                            bad = step + ": not the layout's own empty-state hint";
                        else
                            ++hintsSeen;
                    }
                    auto* grid = ui.getClipGridForSnapshot();
                    if (bad.isEmpty() && grid != nullptr && (grid->getParentComponent() != nullptr) != (s == Style::clipLaunch))
                        bad = step + ": the clip grid is " + (s == Style::clipLaunch ? "not in the window" : "still in the window");
                    auto* detail = ui.getDetailViewForSnapshot();
                    if (bad.isEmpty() && detail != nullptr && s != Style::simple
                        && (detail->getParentComponent() != nullptr) != (s == Style::clipLaunch))
                        bad = step + ": the detail view is " + (s == Style::clipLaunch ? "not in the window" : "still in the window");
                }
            check (what + ": " + juce::String (switches) + " layout switches, every transition " + juce::String (cycles) + " times", bad.isEmpty(), bad);
            if (emptySong)
                check (what + ": the layout's own empty-state hint after each Pattern / Clip-launch switch", hintsSeen == switches * 4 / 6,
                       juce::String (hintsSeen) + " of " + juce::String (switches * 4 / 6));
        };

        AudioEngine offline (false);
        offline.setSong (makeNewProject());
        {
            MainComponent ui (offline, false);
            ui.setSize (1600, 960);
            ui.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
            ui.setTopLeftPosition (0, 0);
            ui.setVisible (true);
            closeModals();
            ui.setOnboardingForSnapshot (true);
            ui.setLayoutStyle (Style::pattern);
            ui.updateOnboarding();
            settle (100);

            // (1) an empty project, nothing else open
            cycle (ui, "an empty project", true, 20);

            // (2) windows and docks open
            ui.setLayoutStyle (Style::pattern);
            settle (30);
            ui.showPanelsForSnapshot ({ Panel::mixer, Panel::pianoRoll, Panel::browser, Panel::channelRack });
            const auto channel = juce::jmax (0, (int) offline.getSong().channels.size() - 1);
            ui.getRackForSnapshot().toggleEditor (channel, true);
            DetailView::shownSetting = true;
            ui.setLayoutStyle (Style::clipLaunch);
            settle (30);
            auto& guide = ui.getToolsGuide();
            guide.showWindow();
            ui.setLayoutStyle (Style::simple);
            settle (30);
            ui.toggleLyrics();
            if (auto* simple = ui.getSimpleWorkflowForSnapshot())
                simple->showFinish();
            settle (60);
            check ("windows open: the channel's editor and the Tools guide",
                   ui.getRackForSnapshot().isEditorOpen (channel) && guide.windowContent() != nullptr);
            cycle (ui, "with the Mixer, Piano roll, Browser, Channel rack, an editor, the detail view, the Tools guide, Lyrics and Finish open",
                   true, 20);
            check ("the detail view was made with the clip grid", ui.getDetailViewForSnapshot() != nullptr && ui.getClipGridForSnapshot() != nullptr);
            guide.closeWindow();
            ui.getRackForSnapshot().toggleEditor (channel, true);
            ui.runActionForSnapshot ("view.closeWindows");
            settle (60);

            // (3) a demo song open (no empty-state hint)
            ui.setLayoutStyle (Style::pattern);
            ui.startNewProjectForSnapshot (demos::make (1));
            settle (150);
            closeModals();
            cycle (ui, "a demo song", false, 20);

            ui.setLayoutStyle (Style::pattern);
            ui.setOnboardingForSnapshot (false);
            settle (60);
            closeModals();
        }
        settle (60);
        check ("no hint card left registered with a view once the window is gone", onboardui::EmptyHintCard::listeningForChecks() == baseline,
               juce::String (onboardui::EmptyHintCard::listeningForChecks() - baseline));
        check ("no modal window left", juce::Component::getCurrentlyModalComponent() == nullptr);
        return result;
#endif
    }
