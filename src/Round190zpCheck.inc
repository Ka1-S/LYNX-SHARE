    // Round 190zp (0.1.35 UX part 4, the lead's rows): the Notes window's name split from the musical "Notes" (190zc: ru showed
    // "Ноты" for the memo window: context keys "@notes window: Notes" / "@ADR cue: Notes" in the Tools guide row, the undo
    // step and the ADR cue's notes), demo mode's contract (audit C-demoMode 4132d6: kept, tested) and the Channel settings
    // window's uiperf steps (C-channelSettings 3accbd). Included in the app class of Main.cpp; --round190zptest <report>
    // [<shot prefix>] and --selftest "round190zp". Opens nothing on screen and leaves no modal behind.
    juce::String round190zpCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::ignoreUnused (shots);
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- ru: the memo window is "Заметки", musical notes stay "Ноты" (the context keys, in every place that names the window)
        {
            const auto before = i18n::current();
            i18n::apply ("ru");
            const auto memo = trc ("@notes window: Notes");
            const auto musical = tr ("Notes");
            check ("ru notes_window_key", memo.isNotEmpty() && memo != musical, memo + " / " + musical);
            const char* guideName = nullptr;
            for (const auto& i : toolsguide::items())
                if (juce::String (i.id) == "win.notes")
                    guideName = i.name;
            check ("ru tools_guide_row_is_the_window", guideName != nullptr && trc (guideName) == memo, guideName != nullptr ? trc (guideName) : juce::String ("no row"));
            const auto* undoName = undonames::names (undonames::Action::notesEdit).lynx;
            check ("ru undo_step_is_the_window", undoName != nullptr && trc (undoName) == memo, undoName != nullptr ? trc (undoName) : juce::String ("none"));
            check ("ru adr_cue_notes_is_a_memo", trc ("@ADR cue: Notes") != musical, trc ("@ADR cue: Notes"));
            i18n::apply ("en");
            check ("en tools_guide_row_reads_Notes", guideName != nullptr && trc (guideName) == "Notes", guideName != nullptr ? trc (guideName) : juce::String());
            check ("en undo_step_reads_Notes", undoName != nullptr && trc (undoName) == "Notes");
            i18n::apply (before);
        }

        // ---- C-demoMode 4132d6 (190zc decision 6 a: kept): its switch, operations, local relays and the one-shot export target
        {
            const auto wasOn = demo::active();
            demo::setActive (true);
            check ("demo switch_on", demo::active());
            const auto ops = demo::operations();
            check ("demo operations_listed", ops.contains ("ui.find") && ops.contains ("ui.click") && ops.contains ("ui.window"), ops.joinIntoString (","));
            check ("demo local_relays_only", demo::isLocalRelay ("http://127.0.0.1:8080") && demo::isLocalRelay ("http://localhost:9000")
                                                 && demo::isLocalRelay ("http://[::1]:9") && ! demo::isLocalRelay ("http://example.com:80")
                                                 && ! demo::isLocalRelay ("https://relay.lynx-share.com"));
            const auto target = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("round190zp-demo-export.wav");
            demo::setExportTarget (target);
            const auto first = demo::takeExportTarget();
            const auto second = demo::takeExportTarget();
            check ("demo export_target_taken_once", first == target && second == juce::File());
            check ("demo virtual_keyboard_named", demo::virtualKeyboardName().isNotEmpty(), demo::virtualKeyboardName());
            demo::setActive (wasOn);
            check ("demo switch_back", demo::active() == wasOn);
        }
        // ---- C-nativeEditorKit 59e176: the Themed plugin art rests while the song is stopped (and moves while it plays)
        {
            skin::setArtSongPlaying (false);
            const auto stopped = skin::artMotionGateOpen();
            skin::setArtSongPlaying (true);
            const auto playing = skin::artMotionGateOpen();
            // (left open, as before the check: the main window's timer tells it the real state at its next tick)
            check ("art rests while stopped, moves while playing", ! stopped && playing);
        }
        // ---- issue #520: Reduce motion follows the system by default (the system's answer stood in for: CI has no such switch)
        {
            using R = ui::motion::Reduce;
            skin::setOsReducedMotionForCheck (1);
            const auto followReduced = ui::motion::animationsFor (R::followSystem, skin::osReducedMotion());
            skin::setOsReducedMotionForCheck (0);
            const auto followFull = ui::motion::animationsFor (R::followSystem, skin::osReducedMotion());
            skin::setOsReducedMotionForCheck (-1);
            check ("520 follow system: the system's reduce switch stops the animations", ! followReduced && followFull);
            check ("520 On / Off win over the system", ! ui::motion::animationsFor (R::on, false) && ui::motion::animationsFor (R::off, true));
            check ("520 default is Follow system", (int) R::followSystem == 0);
        }
        return result;
    }
