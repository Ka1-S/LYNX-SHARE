    // Round 190wp (0.1.35 fix batch 3), the two app-side fixes:
    //  - crash a07c8bfb (0.1.34 Linux, opening a .lynx): a modal component inside the main window and a window kept above
    //    it made matchWindowOrderToScreen and JUCE's bringModalComponentsToFront raise each other until the stack
    //    overflowed. The main window comes to the front here with exactly that set-up, and again with the modal one in a
    //    dialog window of its own (round 190wq's monkey); before the fix this check never came back (a stack overflow),
    //    now the order keeper refuses to raise anything while a modal component is up and the modal state is left as it was.
    //  - issue #478: the sandbox's shared block holds 128 channels (was 32) and a plugin with more channels gets its
    //    extra buses switched off, the last ones first (SandboxBuses.h fitBusesToBlock).
    // Included in the app class of Main.cpp; --bugs190wptest <report> and --selftest "bugs190wp". No window is left behind.
    juce::String bugs190wpCheck (juce::String& log)
    {
        juce::StringArray failures;
        auto check = [&] (bool ok, const juce::String& what) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok)
                failures.add (what);
        };

        // #478: the block and the guard
        {
            using Set = juce::AudioChannelSet;
            check (lynx::sandboxipc::blockChannels == 128, "#478: the shared block holds 128 channels");
            juce::AudioProcessor::BusesLayout kontakt; // (Kontakt 8: a stereo main out and 31 stereo aux outs = 64 channels)
            for (int b = 0; b < 32; ++b)
                kontakt.outputBuses.add (Set::stereo());
            auto fits = kontakt;
            check (! lynx::sandboxipc::fitBusesToBlock (fits) && fits == kontakt, "#478: 64 outputs fit as they are");
            juce::AudioProcessor::BusesLayout big; // 1 + 80 stereo outs = 162 channels, a stereo in and a side in
            for (int b = 0; b < 81; ++b)
                big.outputBuses.add (Set::stereo());
            big.inputBuses.add (Set::stereo());
            big.inputBuses.add (Set::stereo());
            auto fitted = big;
            check (lynx::sandboxipc::fitBusesToBlock (fitted), "#478: 162 outputs are fitted");
            int outs = 0, enabled = 0;
            for (const auto& s : fitted.outputBuses)
            {
                outs += s.size();
                enabled += s.isDisabled() ? 0 : 1;
            }
            check (outs == 128 && enabled == 64 && ! fitted.outputBuses[0].isDisabled() && fitted.outputBuses[80].isDisabled(),
                   "#478: the last aux outputs are off, the main one stays (" + juce::String (outs) + " channels, " + juce::String (enabled) + " buses)");
            check (fitted.inputBuses == big.inputBuses, "#478: the inputs that fit are untouched");
            juce::AudioProcessor::BusesLayout hugeMain; // a main bus wider than the block alone: left to the spare channels
            hugeMain.outputBuses.add (Set::discreteChannels (130));
            check (! lynx::sandboxipc::fitBusesToBlock (hugeMain), "#478: a main bus is never switched off");
        }

        // a07c8bfb: the order keeper and a modal component inside the main window
        {
            auto* previous = lynx::mainWindowComponent();
            juce::DocumentWindow main ("LYNX 190wp main", juce::Colours::black, 0, true);
            main.setUsingNativeTitleBar (true);
            main.setBounds (40, 40, 420, 300);
            juce::Component content, modal;
            content.setSize (400, 280);
            modal.setBounds (10, 10, 100, 60);
            main.setContentNonOwned (&content, false);
            main.setVisible (true);
            lynx::setMainWindowForOwnership (&main);
            juce::DocumentWindow above ("LYNX 190wp above", juce::Colours::darkgrey, 0, true);
            above.setUsingNativeTitleBar (true);
            above.setBounds (80, 80, 240, 160);
            above.setVisible (true);
            lynx::keepAboveMainWindow (above);
            main.getContentComponent()->addAndMakeVisible (modal);
            modal.enterModalState (false);
            const auto tripsBefore = lynx::windowOrderTripsForTest();
            const auto start = juce::Time::getMillisecondCounterHiRes();
            main.toFront (false);       // (the main window to the front: its listener, the order keeper, runs)
            above.toFront (false);      // (a window kept above: JUCE brings the modal component's window back to the front)
            lynx::matchWindowOrderToScreen();
            const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
            check (lynx::windowOrderDepthForTest() == 0, "a07c8bfb: the order keeper returned (" + juce::String (ms, 1) + " ms)");
            check (modal.isCurrentlyModal(), "a07c8bfb: the modal component is still the modal one");
            check (lynx::windowOrderTripsForTest() > tripsBefore, "a07c8bfb: the order keeper refused to raise anything under the modal one");
            modal.exitModalState (0);
            main.getContentComponent()->removeChildComponent (&modal);
            check (juce::Component::getCurrentlyModalComponent() == nullptr || juce::Component::getCurrentlyModalComponent() != &modal,
                   "a07c8bfb: no modal state left behind");

            // round 190wq's monkey: the same loop with the modal component in a window of its own (a dialog), not only
            // inside the main window
            {
                juce::DocumentWindow dialog ("LYNX 190wp dialog", juce::Colours::dimgrey, 0, true);
                dialog.setUsingNativeTitleBar (true);
                dialog.setBounds (120, 120, 200, 120);
                dialog.setVisible (true);
                dialog.enterModalState (false);
                const auto trips = lynx::windowOrderTripsForTest();
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                main.toFront (false);
                above.toFront (false);
                lynx::matchWindowOrderToScreen();
                const auto took = juce::Time::getMillisecondCounterHiRes() - t0;
                check (lynx::windowOrderDepthForTest() == 0 && lynx::windowOrderTripsForTest() > trips,
                       "a07c8bfb: a modal dialog window: the order keeper returned without raising (" + juce::String (took, 1) + " ms)");
                check (dialog.isCurrentlyModal(), "a07c8bfb: the dialog is still the modal one");
                dialog.exitModalState (0);
                dialog.setVisible (false);
                check (juce::Component::getCurrentlyModalComponent() != &dialog, "a07c8bfb: no modal dialog left behind");
            }
            lynx::setMainWindowForOwnership (previous);
            above.setVisible (false);
            main.setVisible (false);
            main.clearContentComponent();
        }
        return failures.isEmpty() ? juce::String ("OK") : "FAIL: " + failures.joinIntoString ("; ");
    }
