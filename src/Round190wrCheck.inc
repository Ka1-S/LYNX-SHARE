    // Round 190wr (0.1.35 fix batch 4, audit wave W2). Checks
    //  - the smart jobs (ui/SmartJob.h): a job runs its work on a worker and its result on the message thread; a long one
    //    shows a progress window with Cancel while it runs (Cancel drops the result), none is left behind; the command-line
    //    mode runs both at once;
    //  - the command palette lists the smart audio tools (tools.extractStems...), run without an audio clip selected they
    //    only say so (no window); the Tools guide lists their rows;
    //  - the Extract stems form has the Rest stem, the Convert to MIDI dialog "Fewer ghost notes" (shots with a prefix);
    //  - FL's Slicex rule for auto-slicing on load (1 to 30 s).
    // Leaves no window behind. --round190wrtest <report> [shot prefix] and --selftest "round190wr".
    static void savePng190wr (const juce::Image& image, const juce::String& path)
    {
        const juce::File file (path);
        file.deleteFile();
        if (auto out = file.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (image, *out);
    }

    juce::String round190wrCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- no UI
        check ("Slicex auto-slices on load only 1 to 30 s (FL: Slicex_x64.dll 0x8815a0)",
               slicex::autoSlicesOnLoad (44100, 44100.0) && slicex::autoSlicesOnLoad (30 * 44100, 44100.0) && ! slicex::autoSlicesOnLoad (30 * 44100 + 1, 44100.0)
                   && ! slicex::autoSlicesOnLoad (44099, 44100.0));
        check ("stems: FL's default When done (mute the source track), the Rest stem off", stemsplit::Options {}.whenDone == stemsplit::WhenDone::muteTrack
                                                                                             && ! stemsplit::Options {}.rest);

        const auto wasInline = ui::smartJobsInline();
        {
            ui::setSmartJobsInline (true);
            std::vector<int> order;
            ui::runSmartJob ("t", "m", [&order] (const ui::SmartJobContext&) { order.push_back (1); }, [&order] { order.push_back (2); });
            check ("command-line mode: the work, then the result, before runSmartJob returns", order == std::vector<int> { 1, 2 });
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        ui::setSmartJobsInline (wasInline);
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
        const auto waitJobs = [&settle] {
            for (int k = 0; k < 400 && ui::runningSmartJobs() > 0; ++k)
                settle (10);
        };

        // ---- the smart jobs, as the app runs them
        ui::setSmartJobsInline (false);
        {
            auto state = std::make_shared<std::atomic<int>> (0);
            auto workThread = std::make_shared<std::atomic<bool>> (false);
            bool applied = false, appliedOnMessageThread = false;
            ui::runSmartJob (tr ("Tempo detection"), tr ("Detecting the tempo..."),
                             [state, workThread] (const ui::SmartJobContext& job) {
                                 *workThread = ! juce::MessageManager::getInstance()->isThisTheMessageThread();
                                 for (int k = 0; k < 60 && ! job.cancelled(); ++k)
                                 {
                                     job.progress (k / 60.0);
                                     juce::Thread::sleep (10);
                                 }
                                 *state = 1;
                             },
                             [&] {
                                 applied = true;
                                 appliedOnMessageThread = juce::MessageManager::getInstance()->isThisTheMessageThread();
                             });
            check ("a job returns at once, the result not yet there", ! applied && ui::runningSmartJobs() == 1);
            settle (400);
            const auto windowWhileRunning = juce::Component::getCurrentlyModalComponent() != nullptr;
            if (shotPrefix.isNotEmpty() && windowWhileRunning)
                savePng190wr (shot::snapshot (*juce::Component::getCurrentlyModalComponent()), shotPrefix + "-smart-job-progress.png");
            waitJobs();
            settle (60);
            check ("a long job: its work on a worker, a progress window while it runs, the result on the message thread, no window after",
                   applied && appliedOnMessageThread && workThread->load() && windowWhileRunning && juce::Component::getCurrentlyModalComponent() == nullptr
                       && ui::runningSmartJobs() == 0,
                   juce::String ((int) applied) + juce::String ((int) appliedOnMessageThread) + juce::String ((int) workThread->load())
                       + juce::String ((int) windowWhileRunning));

            // Cancel (the window's button, as Escape presses it): the result is dropped
            bool cancelledApplied = false;
            ui::runSmartJob ("Check", "Working...",
                             [] (const ui::SmartJobContext& job) {
                                 for (int k = 0; k < 500 && ! job.cancelled(); ++k)
                                     juce::Thread::sleep (10);
                             },
                             [&cancelledApplied] { cancelledApplied = true; });
            settle (400);
            auto* modal = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
            if (modal != nullptr && modal->getNumButtons() > 0)
                modal->getButton (0)->triggerClick();
            settle (60);
            waitJobs();
            settle (60);
            check ("Cancel closes the window and drops the result", modal != nullptr && ! cancelledApplied && ui::runningSmartJobs() == 0
                                                                       && juce::Component::getCurrentlyModalComponent() == nullptr);
        }
        ui::setSmartJobsInline (wasInline);

        // ---- the panels (shots with a prefix)
        {
            auto panel = makeStemOptionsPanel (stemsplit::Options {}, [] (stemsplit::Options) {});
            juce::ToggleButton* rest = nullptr;
            for (auto* c : panel->getChildren())
                if (auto* b = dynamic_cast<juce::ToggleButton*> (c); b != nullptr && b->getButtonText() == tr ("Rest of the mix"))
                    rest = b;
            check ("the Extract stems form has the Rest stem, off", rest != nullptr && ! rest->getToggleState());
            if (shotPrefix.isNotEmpty())
                savePng190wr (shot::paint (*panel, theme::colour::bg2), shotPrefix + "-stem-options.png");
        }

        AudioEngine offline (false);
        offline.setSong (makeNewProject());
        {
            auto dialog = makeConvertOptionsForSnapshot (offline, ticksPerStep);
            std::function<juce::ToggleButton* (juce::Component&)> findFewer = [&findFewer] (juce::Component& c) -> juce::ToggleButton* {
                if (auto* b = dynamic_cast<juce::ToggleButton*> (&c); b != nullptr && b->getButtonText() == tr ("Fewer ghost notes"))
                    return b;
                for (auto* child : c.getChildren())
                    if (auto* found = findFewer (*child))
                        return found;
                return nullptr;
            };
            auto* fewer = findFewer (*dialog);
            check ("the Convert to MIDI dialog offers Fewer ghost notes, off (Basic Pitch's thresholds)", fewer != nullptr && ! fewer->getToggleState());
            if (shotPrefix.isNotEmpty())
                savePng190wr (shot::snapshot (*dialog), shotPrefix + "-convert-options.png");
        }

        // ---- the palette and the Tools guide, on a real main window
        {
            MainComponent ui (offline, false);
            ui.setSize (1600, 960);
            ui.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
            ui.setTopLeftPosition (0, 0);
            ui.setVisible (true);
            closeModals();
            settle (200);
            const char* const tools[] { "tools.extractStems", "tools.convertToMidi", "tools.sliceToMidiTrack", "tools.detectTempo", "tools.detectKey",
                                        "tools.detectChords", "tools.autoWarp" };
            const auto items = ui.paletteItemsForCheck();
            juce::StringArray missing;
            for (const auto* id : tools)
                if (std::none_of (items.begin(), items.end(), [id] (const PaletteItem& p) { return p.entry.id == id; }))
                    missing.add (id);
            check ("the command palette lists the smart audio tools", missing.isEmpty(), missing.joinIntoString (", "));
            bool ran = true;
            for (const auto* id : tools)
                ran = ui.runActionForSnapshot (id) && ran;
            settle (60);
            check ("without an audio clip selected they only say so (no window)", ran && juce::Component::getCurrentlyModalComponent() == nullptr);
            juce::StringArray rowsMissing;
            for (const auto* id : { "tool.extractStems", "tool.convertToMidi", "tool.sliceToMidiTrack", "tool.detectTempo", "tool.detectKey", "tool.detectChords",
                                    "tool.autoWarp", "tool.slicers" })
            {
                const auto rows = ui.getToolsGuide().rows();
                if (std::none_of (rows.begin(), rows.end(), [id] (const toolsguide::Row& r) { return r.id == id; }))
                    rowsMissing.add (id);
            }
            check ("the Tools guide lists them (Pattern layout)", rowsMissing.isEmpty(), rowsMissing.joinIntoString (", "));
            if (shotPrefix.isNotEmpty())
            {
                ui.runActionForSnapshot ("help.toolsGuide");
                settle (200);
                ui.getToolsGuide().setQueryForCheck ("stems", -1);
                settle (100);
                if (auto* content = ui.getToolsGuide().windowContent())
                    savePng190wr (shot::snapshot (*content), shotPrefix + "-tools-guide-stems.png");
                ui.runActionForSnapshot ("view.closeWindows");
            }
            closeModals();
            ui.removeFromDesktop();
        }
        settle (60);
        check ("no window left behind", juce::Component::getCurrentlyModalComponent() == nullptr);
        return result;
#endif
    }
