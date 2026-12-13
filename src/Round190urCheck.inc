    // Round 190ur (issues #385 and #387, stabbing-emoji). Included in the app class of Main.cpp; --round190urtest <report>
    // and --selftest "round190ur".
    //  #385 (macOS: two LYNX icons in the Dock and ⌘Tab, the second with no window): LYNX's helper copies of itself stay
    //       out of the Dock and the App Switcher (core/HelperDock.h, platform/HelperDock.h).
    //   1. every helper command line LYNX builds (a plugin sandbox's, the plugin scan's, the Browser indexer's, the plugin
    //      pictures', the Windows updater's, the self-test's crash children) gets the accessory or prohibited policy;
    //      LYNX's own starts (no argument, a project, the tools and tests) stay regular;
    //   2. macOS: helpers started the way the app starts them (the same executable and arguments: the Browser indexer, and
    //      a plugin sandbox process hosting Apple's AUDelay) are, by NSRunningApplication, accessory or prohibited, never
    //      regular; this process (a regular app) is the query's control.
    //  #387 (the command palette's Esc worked only with the keys in its text box): the palette in a window, Pattern and
    //       Simple layouts, keys and clicks sent as the system sends them (the window's peer): a click on the box's edge
    //       leaves the keys in its text box and Esc closes it; Esc closes it after a click on a row, with the main window
    //       holding the keys, and with no component holding them; Esc in the text box (as before). Linux / Windows (the
    //       message pump; the code is the same on macOS).
    juce::String round190urCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        int failures = 0;
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok)
            {
                ++failures;
                if (result == "OK")
                    result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
            }
        };

        // ---- #385 1. the helpers' command lines (as engine/PluginSandbox.cpp, engine/PluginHost.cpp, ui/BrowserComponent.cpp,
        //      ui/PluginThumbs.cpp, ui/Updater.cpp and the self-test build them) ---------------------------------------------
        {
            const std::string exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName().toStdString();
            const std::string sandbox = pluginSandboxId;
            struct Case
            {
                const char* what;
                std::vector<std::string> args;
                helperdock::Policy expected;
            };
            const std::vector<Case> cases {
                { "plugin sandbox process (JUCE's worker: --<id>:<pipe>)", { exe, "--" + sandbox + ":lynx_7f3a2b" }, helperdock::Policy::accessory },
                { "plugin scan child", { exe, "--scan-one", "VST3", "/Library/Audio/Plug-Ins/VST3/A.vst3", "/tmp/lynx-scan-1.xml" }, helperdock::Policy::accessory },
                { "plugin pictures (Plugin picker)", { exe, "--pluginthumbs", "/tmp/thumbs" }, helperdock::Policy::accessory },
                { "updater's copy (Windows)", { exe, "--apply-update", "setup.exe", "C:/LYNX", "1234", "" }, helperdock::Policy::accessory },
                { "Browser indexer", { exe, "--browser-indexer", "1234", "/tmp/browser-index-roots.txt" }, helperdock::Policy::prohibited },
                { "self-test crash child", { exe, "--faulttest", "plain", "/tmp/f" }, helperdock::Policy::prohibited },
                { "self-test recovery child", { exe, "--recoverychild", "autosave", "/tmp/r" }, helperdock::Policy::prohibited },
                { "LYNX itself", { exe }, helperdock::Policy::regular },
                { "LYNX opening a project", { exe, "/Users/me/Music/song.flp" }, helperdock::Policy::regular },
                { "LYNX opening a project named like a helper option", { exe, "/Users/me/--scan-one song.lynx" }, helperdock::Policy::regular },
                { "the self-test", { exe, "--selftest", "/tmp/s.txt", "/tmp/s.lynx" }, helperdock::Policy::regular },
                { "--offline start", { exe, "--offline" }, helperdock::Policy::regular },
            };
            for (const auto& c : cases)
            {
                const auto got = helperdock::forArgs (c.args, sandbox);
                check (juce::String ("#385 ") + c.what + ": " + helperdock::name (c.expected), got == c.expected, helperdock::name (got));
            }
           #if ! JUCE_MAC
            check ("#385 nothing changes outside macOS", juce::String (platform::applyHelperDockPolicy ("--browser-indexer 1 x")) == "regular"
                                                             && platform::activationPolicyOf (1) == -1);
           #endif
        }

       #if JUCE_MAC
        // ---- #385 2. macOS: the helpers as the app starts them, asked by process id ----------------------------------
        {
            const auto policyName = [] (int p) {
                return p == 0 ? juce::String ("regular") : p == 1 ? juce::String ("accessory") : p == 2 ? juce::String ("prohibited") : juce::String ("no LaunchServices app");
            };
            const auto own = platform::activationPolicyOf ((int) ::getpid());
            log << "info #385 control: this process (LYNX --selftest, a regular app) reads as " << policyName (own) << "\n";
            // polls `pid` until it reads accessory / prohibited (up to 15 s; a helper may read regular for the moment between
            // AppKit's set-up and initialise()); the last reading
            const auto settled = [] (int pid) {
                auto last = -1;
                for (int k = 0; k < 150; ++k)
                {
                    last = platform::activationPolicyOf (pid);
                    if (last == 1 || last == 2)
                        break;
                    juce::Thread::sleep (100);
                }
                return last;
            };
            const auto judge = [&] (const juce::String& what, int pid, int reading) {
                // (no LaunchServices app: no Dock entry either; only meaningful when the control reads, so it is noted)
                check ("#385 " + what + " (pid " + juce::String (pid) + ") is not a regular app: " + policyName (reading),
                       pid > 0 && reading != 0, own < 0 ? juce::String ("the control could not be read either") : juce::String());
            };

            // the Browser indexer: `LYNX --browser-indexer <this pid> <roots file>` (an empty roots file: it indexes nothing,
            // writes nothing, sleeps until its parent ends; this check ends it)
            {
                const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName().toStdString();
                const auto roots = juce::File::createTempFile ("lynx190ur-roots.txt");
                roots.replaceWithText ({});
                std::vector<std::string> argv { exe, "--browser-indexer", std::to_string ((long long) ::getpid()), roots.getFullPathName().toStdString() };
                std::vector<char*> raw;
                for (auto& a : argv)
                    raw.push_back (a.data());
                raw.push_back (nullptr);
                const auto pid = ::fork();
                if (pid == 0)
                {
                    ::execv (raw[0], raw.data());
                    ::_exit (127);
                }
                const auto reading = pid > 0 ? settled ((int) pid) : -1;
                judge ("the Browser indexer", (int) pid, reading);
                if (pid > 0)
                {
                    ::kill (pid, SIGKILL);
                    int status = 0;
                    ::waitpid (pid, &status, 0);
                }
                roots.deleteFile();
            }

            // a plugin sandbox process (engine/PluginSandbox.cpp) hosting Apple's AUDelay, there on every Mac
            {
                juce::AudioUnitPluginFormat au;
                juce::OwnedArray<juce::PluginDescription> found;
                au.findAllTypesForFile (found, "AudioUnit:Effects/aufx,dely,appl");
                if (found.isEmpty())
                    log << "info #385 AUDelay not found: the sandbox process is checked by its command line only (part 1)\n";
                else
                {
                    juce::String error;
                    auto remote = createSandboxedPlugin (*found[0], 48000.0, 512, {}, error);
                    if (remote == nullptr)
                        log << "info #385 the sandbox could not host AUDelay (" << error << "): checked by its command line only (part 1)\n";
                    else
                    {
                        const auto pid = sandboxedPluginProcessId (*remote);
                        judge ("a plugin sandbox process (AUDelay)", pid, pid > 0 ? settled (pid) : -1);
                        remote = nullptr;
                        finishSandboxTeardowns (5000);
                    }
                }
            }
        }
       #endif

        // ---- #387: the command palette's Esc wherever its keys are ---------------------------------------------------
       #if JUCE_LINUX || JUCE_WINDOWS
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
        {
            const auto layoutBefore = layoutstyle::current();
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple })
            {
                const juce::String layout = style == layoutstyle::Style::simple ? "Simple" : "Pattern";
                AudioEngine offline (false);
                offline.setSong (Song::makeDefault());
                MainComponent ui (offline, false);
                ui.setSize (1400, 860);
                const auto settle = [&] {
                    for (int k = 0; k < 4; ++k)
                        offline.dispatchPendingMessages();
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {} // (JUCE's messages)
                };
                ui.setLayoutStyle (style);
                settle();
                juce::DocumentWindow window ("round190ur #387", juce::Colours::black, 0);
                window.setUsingNativeTitleBar (true);
                window.setContentNonOwned (&ui, true);
                window.setVisible (true);
                // (round 190yi, notes B21: under a window manager the WM maps the window and gives it the keys a moment later;
                // on xd's openbox-at-200 % CI leg the palette opened first and the keys went back to the window when its focus
                // arrived, so this waits on the clock, up to 3 s, until the window has the keys; a bare X server: at once)
                window.toFront (true);
                for (const auto until = juce::Time::getMillisecondCounter() + 3000u; juce::Time::getMillisecondCounter() < until;)
                {
                    settle();
                    if (auto* p = window.getPeer(); p != nullptr && p->isFocused())
                        break;
                    juce::Thread::sleep (10);
                }
                ui.grabKeyboardFocus(); // (as the app's main window gives it at start)
                for (int k = 0; k < 10; ++k)
                    settle();
                auto* peer = window.getPeer();
                if (peer == nullptr || ! ui.isShowing())
                {
                    log << "info #387 " << layout << ": the window isn't showing, skipped\n";
                    window.setVisible (false);
                    window.clearContentComponent();
                    continue;
                }
                const auto focusPath = [] {
                    juce::String path;
                    for (auto* c = juce::Component::getCurrentlyFocusedComponent(); c != nullptr && path.length() < 160; c = c->getParentComponent())
                        path << (path.isEmpty() ? "" : " < ") << juce::String (typeid (*c).name()).getLastCharacters (24);
                    return path.isEmpty() ? juce::String ("nothing") : path;
                };
                const auto open = [&] {
                    ui.showActionSearchForCheck();
                    for (int k = 0; k < 6; ++k)
                        settle(); // (the palette gives its text box the keys by a message)
                    return ui.actionSearchForCheck();
                };
                const auto click = [&] (juce::Component& c, juce::Point<float> at) {
                    const auto p = peer->getComponent().getLocalPoint (&c, at);
                    const auto now = juce::Time::currentTimeMillis();
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, now);
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, p, {}, 1.0f, 0.0f, now + 40);
                    juce::ModifierKeys::currentModifiers = {};
                    for (int k = 0; k < 6; ++k)
                        settle(); // (the Simple layout's click watcher acts after the click, and once more by a message)
                };
                const auto escape = [&] {
                    auto* focused = juce::Component::getCurrentlyFocusedComponent();
                    auto* keyPeer = focused != nullptr && focused->getPeer() != nullptr ? focused->getPeer() : peer;
                    keyPeer->handleKeyPress (juce::KeyPress (juce::KeyPress::escapeKey));
                    for (int k = 0; k < 6; ++k)
                        settle();
                    return ui.actionSearchForCheck() == nullptr;
                };
                const auto fieldHasKeys = [] (juce::Component* palette) {
                    auto* f = juce::Component::getCurrentlyFocusedComponent();
                    return palette != nullptr && f != nullptr && dynamic_cast<juce::TextEditor*> (f) != nullptr && palette->isParentOf (f);
                };

                // (control) Esc in the text box
                if (auto* palette = open())
                {
                    check ("#387 " + layout + ": the palette opens with the keys in its text box", fieldHasKeys (palette), focusPath());
                    check ("#387 " + layout + ": Esc in the text box closes it", escape());
                }
                else
                    check ("#387 " + layout + ": the palette opens", false);

                // the issue: a click on the box's edge (its left margin, beside the text box and the list), then Esc
                if (auto* palette = open(); palette != nullptr && palette->getNumChildComponents() > 0)
                {
                    auto& box = *palette->getChildComponent (0);
                    click (box, { 3.0f, (float) box.getHeight() * 0.5f });
                    check ("#387 " + layout + ": a click on the box's edge keeps it open", ui.actionSearchForCheck() == palette);
                    check ("#387 " + layout + ": ... and leaves the keys in its text box (typing goes on)", fieldHasKeys (palette), focusPath());
                    const auto path = focusPath();
                    check ("#387 " + layout + ": ... then Esc closes it", escape(), "keys were at " + path);
                }

                // a click on a row of the list, then Esc
                if (auto* palette = open(); palette != nullptr && palette->getNumChildComponents() > 0)
                {
                    juce::ListBox* list = nullptr;
                    for (auto* c : palette->getChildComponent (0)->getChildren())
                        if (auto* l = dynamic_cast<juce::ListBox*> (c))
                            list = l;
                    if (list != nullptr && list->getListBoxModel() != nullptr && list->getListBoxModel()->getNumRows() > 1)
                    {
                        click (*list, list->getRowPosition (1, true).getCentre().toFloat());
                        check ("#387 " + layout + ": a click on a row, then Esc closes it", escape(), "keys were at " + focusPath());
                    }
                    else
                        check ("#387 " + layout + ": the palette lists rows", false);
                    if (ui.actionSearchForCheck() != nullptr)
                        escape();
                }

                // the main window holding the keys
                if (open() != nullptr)
                {
                    ui.grabKeyboardFocus();
                    settle();
                    const auto path = focusPath();
                    check ("#387 " + layout + ": with the main window holding the keys, Esc closes it", escape(), "keys were at " + path);
                }

                // no component holding the keys
                if (auto* palette = open(); palette != nullptr)
                {
                    if (auto* f = juce::Component::getCurrentlyFocusedComponent())
                        f->giveAwayKeyboardFocus();
                    settle();
                    const auto none = juce::Component::getCurrentlyFocusedComponent() == nullptr;
                    log << "info #387 " << layout << ": keys nowhere: " << (none ? "yes" : "no, " + focusPath()) << "\n";
                    check ("#387 " + layout + ": with no component holding the keys, Esc closes it", escape());
                }

                if (ui.actionSearchForCheck() != nullptr)
                    escape();
                window.setVisible (false);
                window.clearContentComponent();
                settle();
            }
            layoutstyle::setCurrent (layoutBefore);
        }
        else
            log << "info #387 no display: the palette's window part is skipped\n";
       #else
        log << "info #387 the palette's window part runs on Linux and Windows (its code is the same on macOS)\n";
       #endif

        log << "# " << failures << " failures\n";
        return result;
    }
