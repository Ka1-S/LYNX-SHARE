    // Round 197c (coordinator's must): LYNX --cloudquit197ctest <report> starts LYNX again as a child, as a user's start, with
    // cloud copies on and a copy waiting, against a server in this process that takes the upload and never answers. The
    // child is asked to quit while the upload hangs, and its uploader stays in "the request" 5 s after the stop
    // (LYNX_CLOUD_TEST_STUCK_MS), so the quit's "still under way after 2 s" path is taken. Pass: exit 0, the quit's log
    // line says it waited at most ~2 s, no crash or hang file. Linux has the same row through clicks (tests/round/cloud197c.py).
    static juce::String cloudQuit197c (juce::String& log)
    {
        auto say = [&log] (bool good, const juce::String& what) {
            log << (good ? "ok   " : "FAIL ") << what << "\n";
            return good;
        };
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-cloud197c-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        const auto profile = folder.getChildFile ("profile"), project = folder.getChildFile ("Cloud quit.lynx");
        profile.getChildFile ("LYNX").createDirectory();
        project.replaceWithText ("{\"format\":\"lynx-project\",\"version\":1}\n");

        // the server: takes connections and reads, never answers
        juce::StreamingSocket listener;
        if (! listener.createListener (0, "127.0.0.1"))
            return "FAILED (no listening socket)";
        const auto port = listener.getBoundPort();
        std::atomic<int> accepted { 0 };
        std::atomic<juce::uint32> acceptedAt { 0 }, closedAt { 0 };
        std::atomic<bool> serving { true };
        std::vector<std::unique_ptr<juce::StreamingSocket>> clients;
        std::mutex clientsLock;
        std::thread server ([&] {
            while (serving)
            {
                if (listener.waitUntilReady (true, 200) != 1)
                    continue;
                std::unique_ptr<juce::StreamingSocket> c (listener.waitForNextConnection());
                if (c == nullptr)
                    continue;
                if (++accepted == 1)
                    acceptedAt = juce::Time::getMillisecondCounter();
                const std::lock_guard<std::mutex> l (clientsLock);
                clients.push_back (std::move (c));
            }
        });
        std::thread reader ([&] {
            char buffer[65536];
            while (serving)
            {
                {
                    const std::lock_guard<std::mutex> l (clientsLock);
                    for (auto& c : clients)
                        if (c->isConnected() && c->waitUntilReady (true, 0) == 1 && c->read (buffer, (int) sizeof buffer, false) <= 0)
                        {
                            c->close(); // (the client cut it: the upload was given up)
                            if (closedAt.load() == 0)
                                closedAt = juce::Time::getMillisecondCounter();
                        }
                }
                juce::Thread::sleep (20);
            }
        });

        const auto code = lynx::cloudcrypto::newCode();
        profile.getChildFile ("LYNX/cloud-copies-secret.txt")
            .replaceWithText ("on=1\ncode=" + juce::String (code) + "\npending=" + project.getFullPathName() + "\n", false, false, "\n");
        auto setEnv = [] (const char* name, const juce::String& value) {
           #if JUCE_WINDOWS
            _putenv_s (name, value.toRawUTF8());
           #else
            if (value.isEmpty())
                unsetenv (name);
            else
                setenv (name, value.toRawUTF8(), 1);
           #endif
        };
        setEnv ("LYNX_PROFILE_DIR", profile.getFullPathName());
        setEnv ("LYNX_TEST_MODE", "1");
        setEnv ("LYNX_OFFLINE", "");
        setEnv ("LYNX_CLOUD_ENDPOINT", "http://127.0.0.1:" + juce::String (port) + "/v1/cloud");
        setEnv ("LYNX_CLOUD_TEST_QUIT_MS", "2500");
        setEnv ("LYNX_CLOUD_TEST_STUCK_MS", "5000");

        juce::ChildProcess child;
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
        const auto t0 = juce::Time::getMillisecondCounter();
        const auto started = child.start (juce::StringArray { exe }, 0); // (its output not piped: a full pipe would stop it)
        bool ended = false;
        if (say (started, "the child LYNX started"))
        {
            ended = child.waitForProcessToFinish (180000);
            if (! ended)
                child.kill();
        }
        const auto seconds = (juce::Time::getMillisecondCounter() - t0) / 1000.0;
        serving = false;
        listener.close();
        server.join();
        reader.join();

        const auto exitCode = ended ? (int) child.getExitCode() : -1;
        say (accepted.load() > 0, "the waiting copy's upload reached the hanging server (" + juce::String (accepted.load()) + " connection(s))");
        say (ended && exitCode == 0, "the child ended with exit 0 (" + juce::String (exitCode) + ", " + juce::String (seconds, 1) + " s from its start)");
        const auto testLog = profile.getChildFile ("LYNX/test-mode.log").loadFileAsString();
        const auto line = testLog.fromFirstOccurrenceOf ("cloud copies: the quit waited ", false, false).upToFirstOccurrenceOf ("\n", false, false);
        const auto waited = line.getIntValue();
        say (line.isNotEmpty() && line.contains ("left to the process's end") && line.contains ("windows gone"),
             "the quit took the 'still under way' path after the windows were gone, and said so (" + line.upToFirstOccurrenceOf (";", false, false) + ")");
        say (line.isNotEmpty() && waited <= 150, "the quit waited at most ~50 ms for the cloud copy, late in the quit (" + juce::String (waited) + " ms)");
        // the child is asked to quit 2.5 s after its upload starts; the upload must be cut then, not waited for
        const auto cutAfter = closedAt.load() != 0 && acceptedAt.load() != 0 ? (int) (closedAt.load() - acceptedAt.load()) : -1;
        say (cutAfter >= 0 && cutAfter <= 3500, "the upload's connection was cut by the quit (" + juce::String (cutAfter) + " ms after it opened; the quit came at ~2500)");
        juce::StringArray crashes;
        for (const auto& f : profile.findChildFiles (juce::File::findFiles, true))
        {
            // (CrashGuard's "crash <time>.txt" / "hang <time>.txt", and a session file left behind: an end that was not clean)
            const auto name = f.getFileName().toLowerCase();
            if (name.startsWith ("crash ") || name.startsWith ("hang ") || (name.startsWith ("session-") && f.getParentDirectory().getFileName() == "sessions"))
                crashes.add (f.getRelativePathFrom (profile));
        }
        say (crashes.isEmpty(), "no crash or hang file, no session left open (" + (crashes.isEmpty() ? juce::String ("none") : crashes.joinIntoString (", ")) + ")");
        const auto secret = profile.getChildFile ("LYNX/cloud-copies-secret.txt").loadFileAsString();
        say (secret.contains ("pending=" + project.getFullPathName()), "the unsent copy stays pending for the next start");
        log << "child's test-mode.log (last lines):\n" << testLog.getLastCharacters (2000) << "\n";
        folder.deleteRecursively();
        return log.contains ("FAIL ") ? "FAILED" : "OK";
    }
