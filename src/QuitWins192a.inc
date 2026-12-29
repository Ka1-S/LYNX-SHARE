    // Round 192a (192d's reading of the quit): LYNX was asked to quit while the project was still being written, and waits for that.
    // Another request that has to wait for it too (a project double-clicked meanwhile) took the quit's place: LYNX stayed open with
    // that project. The quit stays; of two requests of one kind the newer one counts, as before. Included in the app class of
    // Main.cpp; part of stab190rpCheck (LYNX --recoverytest report.txt; --selftest "stab190rp").
    static juce::String quitWins192aCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("lynx-quitwins192a-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
        folder.createDirectory();
        const auto project = folder.getChildFile ("Quit 192a" + juce::String (ProjectFile::extension));
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            // `asked`: q = a quit, o = another project, one after the other while a save is being written. The answer: the numbers of
            // the requests that ran once it was
            const auto ran = [&] (const juce::String& asked) -> juce::String {
                const auto done = std::make_shared<juce::String>();
                const auto saved = std::make_shared<bool> (false);
                ui.saveNowForTest (project, [saved] { *saved = true; });
                if (! ui.isSaveWriting())
                    return "no save is being written";
                for (int i = 0; i < asked.length(); ++i)
                    ui.confirmDiscard ([done, i] { *done << i; }, asked[i] == 'q');
                if (done->isNotEmpty())
                    return "ran before the file was written: " + *done;
                pumpFor192b (20000, [&] { return *saved && done->isNotEmpty(); });
                pumpFor192b (100);
                return *done;
            };
            struct Case
            {
                const char *asked, *right, *what;
            };
            for (const auto& c : { Case { "oq", "1", "a project, then a quit, during a save: the quit" }, Case { "qo", "0", "a quit, then a project, during a save: the quit" },
                                   Case { "qoo", "0", "a quit, then two projects: the quit" }, Case { "oqo", "1", "a project, a quit, another project: the quit" },
                                   Case { "qq", "1", "two quits: the newer one, once" }, Case { "oo", "1", "two projects: the newer one" } })
            {
                const auto got = ran (c.asked);
                check (c.what, got == c.right, "ran: " + got);
            }
            // the other way to wait: "Save" was answered to the question of the quit, and that save is being written
            {
                const auto done = std::make_shared<juce::String>();
                auto waits = false;
                for (int i = 0; i < 20 && ! waits; ++i) // (a save that is through before it is seen: again)
                {
                    done->clear();
                    offline.editSong ([i] (Song& s) { s.bpm = 100.0 + i; });
                    ui.confirmDiscard ([done] { *done << "q"; }, true);
                    pumpFor192b (200);
                    if (auto* question = juce::Component::getCurrentlyModalComponent())
                        question->exitModalState (1);
                    pumpFor192b (5000, [&ui, done] { return ui.isSaveWriting() || done->isNotEmpty(); });
                    waits = ui.isSaveWriting() && done->isEmpty();
                }
                check ("a quit answered with Save waits for that save", waits, "ran: " + *done);
                ui.confirmDiscard ([done] { *done << "o"; }, false);
                pumpFor192b (20000, [done, &ui] { return done->isNotEmpty() && ! ui.isSaveWriting(); });
                pumpFor192b (300);
                check ("... then a project, during it: the quit alone", *done == "q", "ran: " + *done);
                while (auto* left = juce::Component::getCurrentlyModalComponent())
                {
                    left->exitModalState (0);
                    pumpFor192b (50);
                }
            }
        }
        folder.deleteRecursively();
        return result;
    }
