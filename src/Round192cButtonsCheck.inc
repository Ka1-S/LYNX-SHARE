    // Round 192c (JUCE fix 711, Windows): a window's title bar buttons act when the press was on them, not only the release. A drag
    // from a tool window's title bar that ended over the main window's X asked LYNX to close. --round192cbuttonstest <report> runs
    // it alone; --selftest runs it too. Linux and macOS: the system has these buttons, nothing to look at.
    struct ButtonsWindow192c final : juce::DocumentWindow
    {
        explicit ButtonsWindow192c (const juce::String& name, int x) : juce::DocumentWindow (name, juce::Colours::black, juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setBounds (x, 80, 320, 200);
            setVisible (true);
        }
        void closeButtonPressed() override { ++closed; }
        int closed = 0;
    };

    juce::String round192cButtonsCheck (juce::String& log)
    {
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        {
            // round 192b: a fix's switch (LYNX_FIX<n>=0) counts in a test only (cmake/LynxPatchJuce.cmake)
            const auto env = [] (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}); };
            const auto setEnv = [] (const char* name, const juce::String& value) {
               #if JUCE_WINDOWS
                _putenv_s (name, value.toRawUTF8());
               #else
                value.isEmpty() ? unsetenv (name) : setenv (name, value.toRawUTF8(), 1);
               #endif
            };
            const auto asked = [&] (const juce::String& value, const juce::String& testMode) {
                setEnv ("LYNX_FIX_CHECK192B", value);
                setEnv ("LYNX_TEST_MODE", testMode);
                return env ("LYNX_FIX_CHECK192B") == value && env ("LYNX_TEST_MODE") == testMode ? (int) juce::lynxSwitchedOff ("LYNX_FIX_CHECK192B") : -1;
            };
            const auto before = env ("LYNX_TEST_MODE");
            check ("a fix's switch alone is ignored, with LYNX_TEST_MODE=1 it counts",
                   asked ("0", {}) == 0 && asked ("0", "0") == 0 && asked ("0", "1") == 1 && asked ({}, "1") == 0 && asked ("1", "1") == 0);
            asked ({}, before);
        }
       #if JUCE_WINDOWS
        using Part = lynx::nativechild::TitlePart;
        ButtonsWindow192c main ("round 192c, main", 60), tool ("round 192c, tool", 420);
        const auto messages = [] {
            for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
        };
        // (from, its part) down, then (to, its part) up; how often `main` and `tool` were asked to close
        const auto closes = [&] (ButtonsWindow192c* from, Part pressed, ButtonsWindow192c& to, Part released) {
            messages();
            main.closed = tool.closed = 0;
            if (from != nullptr)
                lynx::nativechild::titleBarButtonForTest (from->getWindowHandle(), true, pressed);
            lynx::nativechild::titleBarButtonForTest (to.getWindowHandle(), false, released);
            messages();
            return main.closed * 10 + tool.closed;
        };
        check ("a click on the X closes its window, once", closes (&main, Part::close, main, Part::close) == 10 && closes (&tool, Part::close, tool, Part::close) == 1);
        check ("pressed on a tool window's title bar, let go over the main window's X: nothing closes", closes (&tool, Part::caption, main, Part::close) == 0);
        check ("pressed on a tool window's X, let go over the main window's: nothing closes", closes (&tool, Part::close, main, Part::close) == 0);
        check ("pressed on minimise, let go over the X beside it: nothing closes", closes (&main, Part::minimise, main, Part::close) == 0);
        check ("a press that ended elsewhere doesn't count for the next release", closes (&main, Part::close, main, Part::caption) == 0 && closes (nullptr, Part::close, main, Part::close) == 0);
        check ("pressed on the X, let go over the content: the next release over the X, pressed in no window of LYNX, doesn't close (round 192b)",
               closes (&main, Part::close, main, Part::content) == 0 && closes (nullptr, Part::close, main, Part::close) == 0);
        check ("a tool window's title bar, let go over the main window's maximise and minimise: it stays as it is",
               closes (&tool, Part::caption, main, Part::maximise) == 0 && ! main.isFullScreen() && closes (&tool, Part::caption, main, Part::minimise) == 0 && ! main.isMinimised());
        closes (&main, Part::maximise, main, Part::maximise);
        const auto large = main.isFullScreen();
        closes (&main, Part::maximise, main, Part::maximise);
        check ("a click on maximise still maximises, another one gives the size back", large && ! main.isFullScreen());
        check ("and the X closes after all that", closes (&main, Part::close, main, Part::close) == 10);
       #else
        log << "     nothing to look at: the system has the title bar's buttons\n";
       #endif
        return result;
    }
