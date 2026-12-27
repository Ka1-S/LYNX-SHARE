    // Round 193d (issue #441): the swap script as LYNX itself writes it to the disk (ui/MacUpdateInstall.cpp, startSwap). 0.1.35 wrote
    // it with juce::File::replaceWithText, which makes CR LF of every line end, and the Mac's shell gave up at the first redirection.
    // Nothing is started here: a folder stands where the log should be, so the start fails and the file stays to be read.
    // LYNX --macswap193dtest report.txt runs it alone. (macOS and Linux; Windows never writes this script.)
    static juce::String macSwap193dCheck (juce::String& log)
    {
       #if JUCE_WINDOWS
        log << "not on Windows\n";
        return "OK";
       #else
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool good, const juce::String& detail = {}) {
            log << (good ? "ok   " : "FAIL ") << what << (detail.isEmpty() ? juce::String() : "  [" + detail + "]") << "\n";
            if (! good && result == "OK")
                result = "ERROR " + what;
        };
        const auto carriageReturns = [] (const juce::File& f) {
            juce::MemoryBlock bytes;
            f.loadFileAsData (bytes);
            return (int) std::count (bytes.begin(), bytes.end(), (char) 13);
        };
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getNonexistentChildFile (juce::String::fromUTF8 ("lynx swap 193d it's \xc3\xbc"), {}, false);
        const auto logFile = folder.getChildFile ("update-swap.log"), script = folder.getChildFile ("lynx-swap-update.sh"),
                   app = folder.getChildFile ("LYNX.app");
        check ("a folder stands where the log should be", logFile.createDirectory().wasOk());
        juce::String error;
        const auto started = lynx::macupdate::startSwap (folder.getChildFile ("LYNX.app.update"), app, folder.getChildFile ("song.lynx"), logFile, error);
        check ("a log that can't be opened: nothing is started, with a reason", ! started && error.isNotEmpty(), error);
        check ("no note for the next start is left", ! lynx::macupdate::swapResultFile (logFile).exists());
        juce::MemoryBlock bytes;
        script.loadFileAsData (bytes);
        const auto text = bytes.toString();
        check ("LYNX wrote the script", text.startsWith ("#!/bin/sh\n") && text.contains (app.getFileName()), juce::String ((int) bytes.getSize()) + " bytes");
        check ("the script on the disk has no carriage return", bytes.getSize() > 0 && carriageReturns (script) == 0, juce::String (carriageReturns (script)));
        const auto older = folder.getChildFile ("as in 0.1.35.sh");
        older.replaceWithText (text);
        check ("(written as 0.1.35 did, it has)", carriageReturns (older) > 10, juce::String (carriageReturns (older)));
        folder.deleteRecursively();
        // what the next start says of it: a card with the reason, where the details are, and a way to the new version
        using Kind = lynx::macupdate::SwapResult::Kind;
        const juce::File details ("/Users/somebody with a long name/Library/Application Support/LYNX/update-swap.log");
        const auto told = lynx::updater::macSwapNotice ({ Kind::notSwapped, "the update did not begin after LYNX closed" }, details);
        check ("not swapped: the reason and the details", told.detail.contains ("the update did not begin after LYNX closed") && told.detail.contains (details.getFullPathName()), told.detail);
        check ("not swapped: a button, and it stays", told.actionText.isNotEmpty() && told.action != nullptr && told.holdMs >= 60000);
        const auto back = lynx::updater::macSwapNotice ({ Kind::notStarted, "LYNX did not start" }, details);
        check ("swapped, not opened: the details, no button", back.detail.contains (details.getFullPathName()) && back.actionText.isEmpty(), back.detail);
        check ("nothing went wrong: nothing is said", lynx::updater::macSwapNotice ({}, details).detail.isEmpty());
        return result;
       #endif
    }
