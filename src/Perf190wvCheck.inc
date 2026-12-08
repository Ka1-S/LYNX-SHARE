    // Round 190wv (0.1.35 perf batch 6, audit W4 P3): the layout / view-settings files are written off the message thread
    // (engine/SafeWrite.h LaterWriter): the request returns at once, a burst of requests is one write of the newest text,
    // and flushPendingWrites() (quit, tests) waits until it is on disk. Included in the app class of Main.cpp;
    // --perf190wvtest <report> and --selftest "perf190wv". No window, no modal, no message pump needed.
    juce::String perf190wvCheck (juce::String& log)
    {
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-perf190wv-" + juce::String (juce::Random().nextInt64()));
        dir.createDirectory();
        const auto file = dir.getChildFile ("layout.txt");
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 20; ++i)
            lynx::safewrite::replaceWithTextLater (file, "layout " + juce::String (i));
        const auto askMs = juce::Time::getMillisecondCounterHiRes() - t0;
        check ("20 save requests return at once", askMs < 50.0, juce::String (askMs, 2) + " ms");
        const auto flushed = lynx::safewrite::flushPendingWrites();
        check ("the flush waits for the write", flushed && file.existsAsFile());
        check ("the newest text is the one written", file.loadFileAsString() == "layout 19", file.loadFileAsString().substring (0, 40));
        check ("no temporary file is left", dir.getNumberOfChildFiles (juce::File::findFiles) == 1, juce::String (dir.getNumberOfChildFiles (juce::File::findFiles)));
        lynx::safewrite::replaceWithTextLater (file, "after");
        juce::Thread::sleep (lynx::safewrite::LaterWriter::debounceMs + 400);
        check ("a lone request is written by itself after the pause", file.loadFileAsString() == "after");
        check ("a flush with nothing pending returns at once", lynx::safewrite::flushPendingWrites (50));
        dir.deleteRecursively();
        return result;
    }
