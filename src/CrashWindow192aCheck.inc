    // Round 192a: what the "closed unexpectedly" window says of a session. Made-up session files go the whole way (read, judged, the
    // window shown): a plugin's window counts as opening only while its opening had not finished; one that was open for an hour is
    // said to have been open, not to be the cause; and where nothing on file explains the end, LYNX says that it doesn't know.
    // Included in the app class of Main.cpp; LYNX --crashwindow192atest report.txt [folder for pictures] (in a profile of its own).
    juce::String crashWindow192aCheck (juce::String& log, const juce::File& pictures)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const juce::String fresh ("Fresh Synth"), opening ("09:00:01 opening the editor of Fresh Synth"), made ("09:00:02 editor open: Fresh Synth"),
            shown ("09:00:02 editor shown: Fresh Synth"), hour ("10:01:00 opened the project settings"),
            library ("10:01:07 exit called (code 1) by /usr/lib/x86_64-linux-gnu/libX11.so.6+0x4a1c0"),
            driver ("10:01:07 crashed: backtrace in autosave\\crash made-up 192a.txt"), call ("10:01:07 crashed: backtrace in autosave\\crash made-up 192a call.txt"),
            caller ("10:01:07 crashed: backtrace in autosave\\crash made-up 192a caller.txt");
        const auto crashFile = [] (const juce::String& name, const juce::String& address, const juce::String& frames) {
            platform::settingsFile ("autosave").createDirectory();
            platform::settingsFile ("autosave").getChildFile (name).replaceWithText ("made up\n--- frames (module+offset)\nexception 0xc0000005 (access violation) at " + address + "\n" + frames);
        };
        crashFile ("crash made-up 192a.txt", "nvoglv64.dll+0x10", "0: nvoglv64.dll+0x10\n1: LYNX.exe+0x20\n");
        crashFile ("crash made-up 192a call.txt", "ntdll.dll+0x30", "0: ntdll.dll+0x30\n1: nvoglv64.dll+0x10\n2: LYNX.exe+0x20\n");
        crashFile ("crash made-up 192a caller.txt", "LYNX.exe+0x40", "0: LYNX.exe+0x40\n1: nvoglv64.dll+0x10\n2: LYNX.exe+0x20\n");

        const auto dontKnow = tr ("LYNX SHARE doesn't know why it ended.");
        const auto wasOpening = [&] (const juce::String& where) { return tr ("It happened while the window of {0} was opening{1}.", { fresh, where }); };
        const auto wasOpen = tr ("The window of {0} was open at the time. That needn't be the cause.", { fresh });
        const auto hadCrashed = tr ("The window of {0} had crashed earlier in that session. That needn't be the cause.", { fresh });
        const auto inDriver = tr ("The crash was in the graphics driver ({0}).", { "nvoglv64.dll" });
        const auto lastCall = tr ("The last call was into the graphics driver ({0}).", { "nvoglv64.dll" });
        const auto lastStep = [] (const juce::String& step) {
            return tr ("The last session ended without closing normally. Last step: {0}. Backup copies of your project are in LYNX SHARE's autosave "
                       "folder; details in crash-history.log.",
                       { translatedStep (shownSteps (step.fromFirstOccurrenceOf (" ", false, false))) }); // (with the system's separator, translated as the notice does)
        };
        struct Case
        {
            juce::String name;
            juce::StringArray steps, says;
            int gpu = -1; // (Q41) afterwards LYNX draws with the GPU: 1 as before, 0 no more, -1 not looked at
            int tick = -1; // (Q35) "Run Fresh Synth in a separate process": 1 ticked, 0 not ticked, -1 not looked at
        };
        const std::vector<Case> cases {
            { "opening", { hour, opening }, { lastStep (opening), wasOpening ({}) }, 1, 1 },
            { "opening, made but not on the screen", { opening, made }, { wasOpening ({}) } },
            { "opening, its frame says Loading", { opening, shown, "09:00:02 making the editor of Fresh Synth" }, { wasOpening ({}) } },
            { "opening, in the graphics driver", { opening, made, driver }, { wasOpening (tr (" (in the graphics driver, {0})", { "nvoglv64.dll" })) } },
            { "opening, the graphics driver only called last", { opening, made, call }, { lastCall, wasOpening ({}) } },
            { "open for an hour, the graphics driver only called last", { opening, made, shown, call }, { lastCall, wasOpen } },
            { "open for an hour, the graphics driver called what crashed", { opening, made, shown, caller }, { wasOpen } },
            { "open for an hour", { opening, made, shown, hour }, { lastStep (hour), dontKnow + " " + wasOpen }, 1, 0 },
            { "open for an hour, loaded in its frame", { opening, shown, made, hour }, { dontKnow + " " + wasOpen } },
            { "open for an hour, its opening no longer on file", { made, shown, hour }, { dontKnow + " " + wasOpen } },
            { "open for an hour, in the graphics driver", { opening, made, shown, driver }, { inDriver, wasOpen } },
            { "closed before", { opening, made, shown, "09:30:00 closing the editor of Fresh Synth" }, { dontKnow } },
            { "a library named, the window open", { opening, made, shown, library }, { lastStep (library), wasOpen } },
            { "a library named, no window", { hour, library }, { lastStep (library) } },
            { "its window crashed earlier", { "09:00:03 plugin editor crashed: Fresh Synth (access violation at made-up), trace in autosave\\none.txt", hour, hour, hour, hour }, { dontKnow + " " + hadCrashed }, 1, 1 },
            { "no window, in the graphics driver", { hour, driver }, { inDriver }, 0 },
            { "no window, the graphics driver only called last", { hour, call }, { lastCall }, 0 },
            { "no window, the graphics driver called what crashed", { hour, caller }, { lastStep (caller) }, 1 },
            { "a step only", { hour }, { lastStep (hour), dontKnow } },
            { "nothing on file", {}, { tr ("The last session ended without closing normally. Backup copies of your project are in LYNX SHARE's autosave folder; details in crash-history.log."), dontKnow } },
        };
        const juce::StringArray all { dontKnow, wasOpening ({}), wasOpening (tr (" (in the graphics driver, {0})", { "nvoglv64.dll" })), wasOpen, hadCrashed, inDriver, lastCall };

        const std::function<juce::String (juce::Component&)> textOf = [&] (juce::Component& c) -> juce::String {
            if (auto* label = dynamic_cast<juce::Label*> (&c); label != nullptr && label->getText().contains ("crash-history.log"))
                return label->getText();
            for (auto* child : c.getChildren())
                if (const auto text = textOf (*child); text.isNotEmpty())
                    return text;
            return {};
        };
        const juce::ScopeGuard gpuBack { [was = gpuRenderingEnabled()] { setGpuRenderingEnabled (was); } };
        const std::function<juce::ToggleButton* (juce::Component&)> tickOf = [&] (juce::Component& c) -> juce::ToggleButton* {
            if (auto* t = dynamic_cast<juce::ToggleButton*> (&c); t != nullptr && t->getButtonText().contains (fresh))
                return t;
            for (auto* child : c.getChildren())
                if (auto* t = tickOf (*child))
                    return t;
            return nullptr;
        };
        int number = 0;
        for (const auto& one : cases)
        {
            ++number;
            forgetPluginCrash (fresh); // (each case on its own)
            setGpuRenderingEnabled (true);
            PluginHost::settingsFolder().getChildFile ("open-at-the-end.txt").deleteFile();
            juce::String text ("LYNX session\nversion=0.1.36\npid=999999999\nstart=1\nplugin=Fresh Synth|Made up|VST3|1.0\n");
            for (const auto& step : one.steps)
                text << "step=" << step << "\n";
            const auto file = sessionsFolder().getChildFile ("session-999999999.txt");
            file.getParentDirectory().createDirectory();
            file.replaceWithText (one.steps.isEmpty() ? juce::String() : text);
            uncleanLastStep = collectUncleanSessions();
            if (one.steps.isEmpty() && uncleanLastStep == "start-up") // (a LYNX without round 192b's rule for a file with nothing in it)
                uncleanLastStep = uncleansession::unknownStep;
            check (one.name + ": the session is read (" + uncleanLastStep + ")", uncleanLastStep.isNotEmpty() && ! file.exists());
            showUncleanNotice();
            juce::String said;
            pumpFor192b (5000, [&] {
                if (auto* window = juce::Component::getCurrentlyModalComponent())
                    said = textOf (*window);
                return said.isNotEmpty();
            });
            log << "     | " << said.replace ("\n", "\n     | ") << "\n";
            for (const auto& part : one.says)
                check (one.name + ": it says \"" + part + "\"", said.contains (part));
            for (const auto& part : all) // (nothing else of these; a part may hold two of them)
                if (std::none_of (one.says.begin(), one.says.end(), [&part] (const juce::String& s) { return s.contains (part); }))
                    check (one.name + ": and not \"" + part + "\"", ! said.contains (part));
            if (one.steps.isEmpty())
                check (one.name + ": the word \"unknown\" is not shown as a step", ! said.contains (uncleansession::unknownStep));
            if (one.says.size() > 1)
                check (one.name + ": in this order", said.indexOf (one.says[0]) < said.indexOf (one.says[1]));
            if (one.gpu >= 0)
                check (one.name + (one.gpu == 1 ? ": LYNX goes on drawing with the GPU" : ": LYNX draws without the GPU from now on"), gpuRenderingEnabled() == (one.gpu == 1));
            if (one.tick >= 0)
            {
                auto* tick = juce::Component::getCurrentlyModalComponent() != nullptr ? tickOf (*juce::Component::getCurrentlyModalComponent()) : nullptr;
                check (one.name + ": \"Run Fresh Synth in a separate process\" is there, " + (one.tick == 1 ? "ticked" : "not ticked"), tick != nullptr && tick->getToggleState() == (one.tick == 1));
                check (one.name + ": nothing is decided before the answer", ! pluginIsCrashProne (fresh) && ! pluginAlwaysSeparate (fresh));
            }
            if (auto* window = juce::Component::getCurrentlyModalComponent())
            {
                if (pictures != juce::File())
                {
                    pumpFor192b (300);
                    pictures.createDirectory();
                    savePng (window->createComponentSnapshot (window->getLocalBounds(), true, 1.5f), pictures.getChildFile (juce::String (number).paddedLeft ('0', 2) + " " + one.name + ".png").getFullPathName());
                }
                window->exitModalState (0);
            }
            pumpFor192b (300);
            check (one.name + ": the window is gone", juce::Component::getCurrentlyModalComponent() == nullptr);
        }
        return result;
    }
