    // Round 192b: three LYNX that ended without closing: the crash report and the recovery box tell of the one that ended
    // last, wherever its file comes in the folder. Included in the app class of Main.cpp; part of stab190rpCheck
    // (LYNX --recoverytest report.txt; --selftest "stab190rp").
    juce::String deadSessions192b (juce::String& log)
    {
        const auto keptSteps = uncleanSteps;
        const auto keptText = uncleanSessionText;
        juce::String result = "OK";
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-dead192b-" + juce::String (lynx::crashguard::processId()));
        for (int newest = 0; newest < 3; ++newest)
        {
            folder.createDirectory();
            for (int i = 0; i < 3; ++i)
            {
                // (no process has these ids: over every system's highest)
                const auto file = folder.getChildFile ("session-" + juce::String (2100000001 + i) + ".txt");
                file.replaceWithText ("LYNX session\nversion=0\npid=" + juce::String (2100000001 + i) + "\nstart=1\nstep=10:00:00 session " + juce::String (i) + "\n");
                file.setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::minutes (i == newest ? 5 : 60 + i));
            }
            const auto last = collectUncleanSessions (folder);
            const auto wanted = "session " + juce::String (newest);
            const auto left = folder.getNumberOfChildFiles (juce::File::findFiles);
            const auto ok = last == wanted && uncleanSteps.contains (wanted) && uncleanSessionText.contains (wanted) && left == 0;
            log << (ok ? "ok   " : "FAIL ") << "three sessions ended without closing: number " << (newest + 1) << " ended last and is the one told  [" << last << ", " << left << " files left]\n";
            if (! ok && result == "OK")
                result = "ERROR three dead sessions: the one that ended last is not the one told";
            folder.deleteRecursively();
        }
        uncleanSteps = keptSteps;
        uncleanSessionText = keptText;
        return result;
    }
