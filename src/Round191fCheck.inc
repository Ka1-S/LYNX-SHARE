    // Round 191f (integration 8, JUCE fix 491): quitting with a native file dialog open. The Windows UI monkey (OS input,
    // seed 3403, run 50632461446) left LYNX hanging at quit: ~MainComponent freed a juce::FileChooser whose native dialog
    // was still open with a box of its own over it, and ~Win32NativeFileChooser waited for the dialog's thread forever.
    // Included in the app class of Main.cpp; --round191ftest <report> and --selftest "round191f". Windows only (the
    // dialog runs on its own thread there): a native Open dialog, then its "not found" box over it (a name that does not
    // exist + Open), then the chooser freed: it has to return within 10 s (fix 491 waits 3 s at most) and leave no dialog
    // window behind. A watchdog ends the process (exit 91, "FAIL" in the report) after 40 s, so a hang reports itself.
    juce::String round191fCheck (juce::String& log, const juce::File& hangReport = {})
    {
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
#if ! JUCE_WINDOWS
        (void) check;
        (void) hangReport;
        log << "skipped on this platform (JUCE fix 491 is Windows only: the native file dialog runs on its own thread there)\n";
        return result;
#else
        const auto settleUntil = [] (int ms, const std::function<bool()>& done) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (! done() && juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (5);
            }
            return done();
        };
        const auto before = lynx::platform::foreignDialogCount();
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round191f");
        dir.createDirectory();

        // (LYNX's own path, ui/FileChoosers.h: the system's dialog on Windows unless LYNX_FILE_DIALOG asks for the built-in one)
        auto chooser = lynx::ui::makeFileChooser ("LYNX round 191f", dir, "*.lynx");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [] (const juce::FileChooser&) {});
        const auto opened = settleUntil (15000, [&] { return lynx::platform::foreignDialogCount() > before; });
        check ("the native Open dialog opened (its own thread)", opened, juce::String (lynx::platform::foreignDialogCount()) + " dialog(s)");

        if (opened)
        {
            settleUntil (500, [] { return false; }); // (the dialog fills its folder view)
            const auto typed = lynx::platform::typeIntoForeignFileDialog (L"lynx-round191f-no-such-file.lynx");
            const auto boxed = typed && settleUntil (8000, [&] { return lynx::platform::foreignDialogCount() > before + 1; });
            log << "note: name typed " << (typed ? "yes" : "no") << ", the dialog's box over it " << (boxed ? "yes" : "no")
                << " (" << lynx::platform::foreignDialogCount() - before << " dialog window(s))\n";
        }

        juce::WaitableEvent freed;
        std::thread watchdog ([&freed, hangReport] {
            if (freed.wait (40000))
                return;
            const juce::String text = "FAIL round191f: the FileChooser was not freed within 40 s (the quit hang of fix 491)\nround191f=FAILED\n";
            if (hangReport != juce::File())
                hangReport.replaceWithText (text);
            std::fputs (text.toRawUTF8(), stderr);
            std::fflush (stderr);
            std::_Exit (91);
        });
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        chooser.reset();
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        freed.signal();
        watchdog.join();
        check ("the chooser with its dialog open is freed within 10 s", ms < 10000.0, juce::String (ms, 0) + " ms");
        const auto gone = settleUntil (5000, [&] { return lynx::platform::foreignDialogCount() <= before; });
        check ("no dialog window is left", gone, juce::String (lynx::platform::foreignDialogCount() - before) + " left");
        dir.deleteRecursively();
        return result;
#endif
    }
