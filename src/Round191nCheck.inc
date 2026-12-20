    // Round 191n (0.1.35, GitHub #538: "when I record a midi track, it should play the sound from that track that was armed
    // for recording"). Included in the app class of Main.cpp; --round191ntest <report> and --selftest "round191n". Opens no
    // window.
    //  A. The take of the transport's Record through the live engine (src/engine/MidiRec191nTest.cpp): Clip-launch and
    //     Simple put it in a new clip of the armed / selected track, played by the instrument heard while recording; the
    //     Pattern layout keeps FL's take into the current pattern. `pluginPath` (--round191ntest's third argument): an
    //     instrument plugin file played instead of LYNX's synth (the report's Surge XT CLAP).
    juce::String round191nCheck (juce::String& log, const juce::String& pluginPath = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };

        // ---- A. #538: the take goes to the armed track and plays through its instrument
        {
            juce::String engineLog;
            const auto r = AudioEngine::midiRec191nSelfTest ([&engineLog] (const juce::String& line) { engineLog << "  " << line << "\n"; }, pluginPath);
            log << engineLog;
            check ("A #538 the recorded notes go to the armed track's clip and play through its instrument", r == "OK", r);
        }
        return result;
    }

    // LYNX --round191nshot <prefix> (round 191n, #538): the before | after pair under Xvfb, through the real components. The
    // takes are the check's own (the live engine, case "0.1.34 new project, synth on Track 5 armed, Song mode"): before =
    // the fix off (0.1.34's take), after = the fix on; each song shown in the Clip-launch layout's arrangement (the
    // Playlist), and the record button's menu in the three layouts (the Pattern layout's Notes item is 0.1.34's text in
    // every layout). With --shot-scale / LYNX_SHOT_SCALE the pictures are drawn at that scale. <prefix>-checks.txt.
    bool round191nShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        ui::motion::enabled() = false;
        juce::StringArray report;
        bool allOk = true;
        const auto check = [&report, &allOk] (const juce::String& name, bool ok, const juce::String& detail = {}) {
            report.add (name + "=" + (ok ? "OK" : "FAIL") + (detail.isEmpty() ? juce::String() : " " + detail));
            allOk = allOk && ok;
        };
        const auto styleWas = layoutstyle::current();

        std::vector<std::pair<juce::String, Song>> songs;
        AudioEngine::midiRec191nSongs = &songs;
        const auto r = AudioEngine::midiRec191nSelfTest();
        AudioEngine::midiRec191nSongs = nullptr;
        check ("engine_check", r == "OK", r);
        const auto find = [&songs] (const juce::String& name) -> const Song* {
            for (const auto& [n, s] : songs)
                if (n == name)
                    return &s;
            return nullptr;
        };
        const juce::String caseName = "Clip-launch, 0.1.34 new project, synth on Track 5 armed, Song mode";
        const auto* before = find (caseName + " | before");
        const auto* after = find (caseName + " | after");
        check ("songs", before != nullptr && after != nullptr);
        if (before != nullptr && after != nullptr)
        {
            for (const auto& [tag, song] : { std::pair<juce::String, const Song*> { "01-before", before }, { "02-after", after } })
            {
                AudioEngine engine (false);
                MainComponent ui (engine, false);
                ui.setSize (1920, 1080);
                ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
                engine.setSong (*song);
                engine.dispatchPendingMessages();
                auto& pl = ui.getPlaylistForSnapshot();
                pl.setBounds (0, 0, 1400, 420);
                pl.setViewForSnapshot (160.0, 0, 0);
                pl.resized();
                engine.dispatchPendingMessages();
                savePng (shot::snapshot (pl), prefix + "-" + tag + "-cliplaunch-arrangement.png");
            }
        }
        // the record button's menu in each layout
        {
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1920, 1080);
            for (const auto& [tag, style] : { std::pair<juce::String, layoutstyle::Style> { "03-record-menu-pattern", layoutstyle::Style::pattern },
                                              { "04-record-menu-cliplaunch", layoutstyle::Style::clipLaunch },
                                              { "05-record-menu-simple", layoutstyle::Style::simple } })
            {
                ui.setLayoutStyle (style);
                engine.dispatchPendingMessages();
                const auto menu = ui.getFullRecordMenuForSnapshot();
                const auto want = style == layoutstyle::Style::clipLaunch ? tr ("Notes (MIDI and PC keyboard) into a new clip on the armed track")
                                  : style == layoutstyle::Style::simple   ? tr ("Notes (MIDI and PC keyboard) into a new clip on the selected track")
                                                                          : tr ("Notes (MIDI and PC keyboard) into the current pattern");
                bool has = false;
                for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                    has = has || it.getItem().text == want;
                check (tag, has, want);
                saveMenus (juce::StringArray { "Recording" }, std::vector<juce::PopupMenu> { menu }, prefix + "-" + tag + ".png");
            }
            ui.setLayoutStyle (layoutstyle::Style::pattern);
        }
        layoutstyle::setCurrent (styleWas);
        juce::File (prefix + "-checks.txt").replaceWithText (report.joinIntoString ("\n") + "\nresult=" + (allOk ? "OK" : "FAIL") + "\n");
        return allOk;
    }
