    // Round 190vu (issue #433, yannikthegenius, LYNX 0.1.33 AppImage): after a start with the start page turned off LYNX no
    // longer opened (killed before its window). The start page setting only ever skipped the page, after the window; what
    // stopped that start was not found from the report alone. So: (1) a start that does not finish never stops the next one
    // (the safe start, core/StartupGuard.h: the session file says whether its start finished; the next start skips the
    // start-up project, the start page, the window's saved place and layout, the LV2 folder load and the start-up scan,
    // and says so); (2) every start-up project path falls back to LYNX's default project with a notice: a default
    // template that is gone or that does not open, a "Last used project" that is gone, a damaged new-project.txt.
    // Included in the app class of Main.cpp; --round190vutest <report> and --selftest "round190vu". It writes
    // new-project.txt and one template file for its cases and puts both back as they were.
    juce::String round190vuCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- (1) the decision: the session files' words
        {
            using startupguard::Why;
            const std::string header = "LYNX session\nversion=0.1.34\npid=1\nstart=2\nstarted=x\n" + std::string (startupguard::headerLine) + "\n";
            const std::vector<std::string> beforeWindow { "UI not responding for 2 s", "opening audio device ALSA: default" };
            const std::vector<std::string> finished { "Playlist picture: 1011 x 801 px", std::string (startupguard::finishedStep), "crashed: backtrace" };
            check ("a session killed before its start finished: the next start is a safe start",
                   startupguard::decide (false, header, beforeWindow) == Why::unfinishedStart && startupguard::decide (false, header, {}) == Why::unfinishedStart);
            check ("a session that finished its start and crashed later: a normal start", startupguard::decide (false, header, finished) == Why::none);
            check ("an older LYNX's session (no startupSteps line, 0.1.33): a normal start, it cannot tell",
                   startupguard::decide (false, "LYNX session\nversion=0.1.33\npid=1\n", beforeWindow) == Why::none);
            check ("no unclean session: a normal start; --safe-mode: a safe start", startupguard::decide (false, {}, {}) == Why::none
                                                                                         && startupguard::decide (true, {}, {}) == Why::asked);
            check ("a safe start that did not finish either: a clean start",
                   startupguard::decide (false, header, { std::string (startupguard::safeStartStep), "crashed: backtrace" }) == Why::unfinishedSafe);
            check ("Windows line ends in the session file", startupguard::decide (false, "LYNX session\r\nstartupSteps=1\r\n", {}) == Why::unfinishedStart);
            check ("the set-aside names", startupguard::setAsideName ("workspace.txt") == "workspace (before safe start).txt"
                                              && startupguard::setAsideName ("main-window.txt") == "main-window (before safe start).txt");
        }

        // ---- (1) the files a safe start sets aside (a folder of its own)
        {
            const auto folder = juce::File::createTempFile ("round190vu-settings");
            folder.createDirectory();
            folder.getChildFile ("workspace.txt").replaceWithText ("lynx-layout 1 mine");
            folder.getChildFile ("main-window.txt").replaceWithText ("fs 96 60 1408 880");
            folder.getChildFile ("workspace (before safe start).txt").replaceWithText ("an older copy");
            folder.getChildFile ("ui-options.txt").replaceWithText ("startPage=0");
            const auto names = setAsideForSafeStart (folder);
            check ("a safe start renames the window place and the layout, keeps their text, leaves the other settings",
                   names.size() == 2 && ! folder.getChildFile ("workspace.txt").exists() && ! folder.getChildFile ("main-window.txt").exists()
                       && folder.getChildFile ("workspace (before safe start).txt").loadFileAsString() == "lynx-layout 1 mine"
                       && folder.getChildFile ("main-window (before safe start).txt").loadFileAsString() == "fs 96 60 1408 880"
                       && folder.getChildFile ("ui-options.txt").loadFileAsString() == "startPage=0",
                   names.joinIntoString (", "));
            check ("nothing to set aside: nothing renamed", setAsideForSafeStart (folder).isEmpty());
            // the clean start (the safe start did not finish either): every settings file but the kept ones moves, nothing is lost
            folder.getChildFile ("language.txt").replaceWithText ("de");
            folder.getChildFile ("plugins.xml").replaceWithText ("<PLUGINS/>");
            folder.getChildFile ("Windows").createDirectory();
            folder.getChildFile ("Windows/1.json").replaceWithText ("{}");
            folder.getChildFile ("Presets").createDirectory();
            folder.getChildFile ("autosave").createDirectory();
            const auto clean = moveForCleanStart (folder, "2026-12-06 09-00-00");
            const auto into = folder.getChildFile (clean);
            check ("a clean start moves the settings into a folder of their own, keeps the language and the folders",
                   clean == "Settings before the clean start 2026-12-06 09-00-00" && into.getChildFile ("ui-options.txt").loadFileAsString() == "startPage=0"
                       && into.getChildFile ("plugins.xml").existsAsFile() && into.getChildFile ("Windows/1.json").existsAsFile()
                       && into.getChildFile ("workspace (before safe start).txt").existsAsFile() && ! folder.getChildFile ("ui-options.txt").exists()
                       && folder.getChildFile ("language.txt").loadFileAsString() == "de" && folder.getChildFile ("Presets").isDirectory()
                       && folder.getChildFile ("autosave").isDirectory(),
                   clean);
            check ("a second clean start with nothing to move: no folder", moveForCleanStart (folder, "2026-12-06 09-05-00").isEmpty()
                                                                               && ! folder.getChildFile ("Settings before the clean start 2026-12-06 09-05-00").exists());
            folder.deleteRecursively();
        }

        // ---- (3) issue #433's own cause: a pinned action of the File menu ("File > Start page..." in his toolbar) made the
        // constructor's first layout build the File menu, whose Online session items reached the live session manager before
        // it was made: every start crashed. His ui-options.txt, window and layout files in a profile of their own, and a
        // real start of this LYNX on them (--opentime: the normal start-up, then a normal quit); also one pin alone.
#if JUCE_LINUX || JUCE_WINDOWS
        {
            const juce::String hisOptions = juce::String::fromUTF8 (
#include "Issue433UiOptions.inc"
            );
            check ("#433: his ui-options.txt has the File menu pin", hisOptions.contains ("toolbarPins=menu%3AFile > Start page...")
                                                                         && hisOptions.contains ("pinnedActions=1"));
            const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            const auto setEnv = [] (const char* name, const char* value) {
               #if JUCE_WINDOWS
                _putenv_s (name, value != nullptr ? value : "");
               #else
                if (value != nullptr)
                    setenv (name, value, 1);
                else
                    unsetenv (name);
               #endif
            };
            const auto startOn = [&] (const juce::String& tag, const juce::String& options) {
                const auto profile = juce::File::createTempFile ("round190vu-" + tag);
                profile.getChildFile ("LYNX").createDirectory();
                const auto settings = profile.getChildFile ("LYNX");
                settings.getChildFile ("ui-options.txt").replaceWithText (options, false, false, "\n");
                settings.getChildFile ("main-window.txt").replaceWithText ("fs 3040 1760 800 400", false, false, "\n");
                settings.getChildFile ("workspace.txt").replaceWithText (
                    "lynx-layout 1\npanel playlist 1 1 0 0.46414 0.00000 0.53586 1.00000 0 0 0 0\n"
                    "panel channelRack 1 0 1 0.47046 0.00000 0.52954 1.00000 2882 1152 476 956\n"
                    "panel pianoRoll 0 0 0 0.26160 0.08073 0.47046 0.87760 0 0 0 0\n"
                    "panel mixer 0 0 1 0.23840 0.50521 0.75316 0.46875 3362 1152 474 458\n"
                    "panel browser 1 0 0 0.00000 0.00000 0.46414 1.00000 0 0 0 0\n"
                    "order pianoRoll browser mixer channelRack playlist\nfocus playlist\ndock left\n", false, false, "\n");
                settings.getChildFile ("new-project.txt").replaceWithText ("show=1\nfolder=\nauthor=\nownFolder=1\ndefaultTemplate=user:YTG-Template.lynx\n", false, false, "\n");
                const auto report = profile.getChildFile ("opentime.txt");
                const juce::String oldProfile = juce::SystemStats::getEnvironmentVariable ("LYNX_PROFILE_DIR", {}),
                                   oldTest = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_MODE", {});
                setEnv ("LYNX_PROFILE_DIR", profile.getFullPathName().toRawUTF8());
                setEnv ("LYNX_TEST_MODE", "1");
                juce::ChildProcess child;
                const auto started = child.start (juce::StringArray { exe.getFullPathName(), "--opentime", "-", report.getFullPathName(), "1" }, 0);
                setEnv ("LYNX_PROFILE_DIR", oldProfile.isNotEmpty() ? oldProfile.toRawUTF8() : nullptr);
                setEnv ("LYNX_TEST_MODE", oldTest.isNotEmpty() ? oldTest.toRawUTF8() : nullptr);
                const auto finished = started && child.waitForProcessToFinish (180000);
                if (started && ! finished)
                    child.kill();
                const auto code = finished ? (int) child.getExitCode() : -1;
                const auto crashFiles = settings.getChildFile ("autosave").findChildFiles (juce::File::findFiles, false, "crash*");
                const auto text = report.loadFileAsString();
                const auto ok = finished && code == 0 && text.contains ("result=OK") && crashFiles.isEmpty();
                const auto detail = "exit " + juce::String (code) + ", " + juce::String (crashFiles.size()) + " crash file(s), "
                                    + text.fromFirstOccurrenceOf ("window_s=", true, false).upToFirstOccurrenceOf ("\n", false, false);
                profile.deleteRecursively();
                return std::make_pair (ok, detail);
            };
            const auto his = startOn ("his", hisOptions);
            check ("#433: LYNX starts and quits normally on his settings (0.1.33 crashed in the main window's constructor)", his.first, his.second);
            const auto one = startOn ("pin", "pinnedActions=1\ntoolbarPins=menu%3AFile > Start page...:Start page...:1\n");
            check ("#433: one pin of the File menu alone", one.first, one.second);
        }
#endif

        // ---- (2) the start-up project paths, through a real main component
        const auto settings = platform::settingsFile ("new-project.txt");
        const auto hadSettings = settings.existsAsFile();
        juce::MemoryBlock savedSettings;
        if (hadSettings)
            settings.loadFileAsData (savedSettings);
        const auto wasSafe = startupguard::active();
        const auto templates = userTemplatesFolder();
        const auto bad = templates.getChildFile (juce::String ("round190vu damaged template") + ProjectFile::extension);
        const auto gone = juce::File::createTempFile (juce::String ("round190vu-gone") + ProjectFile::extension);
        const auto outcome = [] (const std::function<void (MainComponent&)>& before = {}) {
            AudioEngine engine { false };
            MainComponent main (engine, false);
            if (before)
                before (main);
            const auto songBefore = engine.getSong().channels.size();
            main.openStartupProject();
            return main.startupOutcomeForCheck() + "|" + juce::String ((int) engine.getSong().channels.size()) + "|" + juce::String ((int) songBefore);
        };
        const auto settingsText = [&settings] (const juce::String& text) {
            settings.getParentDirectory().createDirectory();
            settings.replaceWithText (text);
        };
        {
            startupguard::active() = true;
            settingsText ("show=1\nstartupProject=last\ndefaultTemplate=builtin:Basic beat\n");
            const auto o = outcome();
            check ("a safe start opens no start-up project (LYNX's default project stays)", o.startsWith ("safe start: the default project|"), o);
            startupguard::active() = false;

            settingsText (juce::String ("show=1\ndefaultTemplate=user:round190vu no such template") + ProjectFile::extension + "\n");
            const auto missing = outcome();
            check ("a default template that is gone: LYNX's default project, \"not found\"", missing.startsWith ("template missing|"), missing);

            templates.createDirectory();
            juce::MemoryBlock junk;
            juce::Random random (190);
            for (int i = 0; i < 4096; ++i)
            {
                const auto b = (std::uint8_t) random.nextInt (256);
                junk.append (&b, 1);
            }
            bad.replaceWithData (junk.getData(), junk.getSize());
            settingsText ("show=1\ndefaultTemplate=user:" + bad.getFileName() + "\n");
            const auto damaged = outcome();
            check ("a default template that does not open: LYNX's default project, \"could not be opened\"", damaged.startsWith ("template unreadable|"), damaged);
            bad.deleteFile();

            settingsText ("show=1\nstartupProject=last\n");
            gone.deleteFile();
            const auto last = outcome ([&gone] (MainComponent& m) { m.addRecentForCheck (gone); });
            check ("a \"Last used project\" that is gone: said, then the default template", last.startsWith ("last project gone|"), last);

            settingsText ("show=1\ndefaultTemplate=builtin:Empty\n");
            const auto empty = outcome();
            check ("the default template set: it opens", empty.startsWith ("default template|"), empty);

            juce::MemoryBlock noise;
            for (int i = 0; i < 3000; ++i)
            {
                const auto b = (std::uint8_t) random.nextInt (256);
                noise.append (&b, 1);
            }
            settings.replaceWithData (noise.getData(), noise.getSize());
            const auto corrupt = outcome();
            check ("a damaged new-project.txt: LYNX's default project", corrupt.startsWith ("default project|") || corrupt.startsWith ("template missing|"), corrupt);
        }
        startupguard::active() = wasSafe;
        if (hadSettings)
            settings.replaceWithData (savedSettings.getData(), savedSettings.getSize());
        else
            settings.deleteFile();
        bad.deleteFile();
        check ("new-project.txt is back as it was", hadSettings ? settings.loadFileAsString() == savedSettings.toString() : ! settings.exists());
        return result;
    }
