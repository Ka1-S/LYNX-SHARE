    // Round 191c (issues #529, #530): --selftest "issues191c" (and --issues191ctest <report> [shot prefix]). Included in the
    // app class of Main.cpp.
    //  - #529: the setup wizard's plugin scan bar shows only while a scan runs, and says so ("Scanning plugins… 50 %");
    //    a finished scan leaves the line below it to say the result (the bar stayed full: a red pill with no text).
    //  - #530: popup menus open at the mouse on the monitor of the window they came from, with the reporter's three
    //    monitors (XWayland under GNOME, mixed fractional scaling): DP-1 3840x2160 at 0,0 (scale 1.0, above), eDP-1
    //    3360x2100 at 0,2160 (1.333, below), HDMI-1 3072x1728 at 3360,2160 (1.25, primary), Xft.dpi 192. The display list is
    //    a stand-in (JUCE fix 421) with the scales JUCE finds for it.
    juce::String issues191cCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok)
                result = "FAILED";
        };
        const auto settle = [] (int ms) {
           #if JUCE_LINUX || JUCE_WINDOWS
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (5);
            } while (juce::Time::getMillisecondCounter() < end);
           #else
            juce::ignoreUnused (ms);
           #endif
        };

        auto* lookBefore = &juce::LookAndFeel::getDefaultLookAndFeel();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel); // (the app's look, as the wizard has it)
        const juce::ScopeGuard lookBack { [lookBefore] { juce::LookAndFeel::setDefaultLookAndFeel (lookBefore); } };

        // --- #529 ----------------------------------------------------------------------------------------------------
        {
            AudioEngine engine (false);
            struct Case { const char* name; PluginHost::ScanState state; bool barShown; const char* text; };
            PluginHost::ScanState idle, running, finished;
            running.running = true;
            running.progress = 0.5f;
            running.file = "/usr/lib/vst3/Example.vst3";
            finished.finished = 1;
            finished.found = 2;
            const Case cases[] = { { "idle", idle, false, "" }, { "running", running, true, "50" }, { "finished", finished, false, "" } };
            for (const auto& c : cases)
            {
                setupWizardScanStateForShots (c.state);
                auto wizard = makeSetupWizardContent (engine, {}, {});
                juce::String text;
                const auto shown = setupWizardScanBarForTests (*wizard, text);
                check (juce::String ("#529: scan bar ") + c.name + ": " + (c.barShown ? "shown with its label" : "hidden"),
                       shown == c.barShown && text == (c.barShown ? tr ("Scanning plugins… {0} %", { juce::String (c.text) }) : juce::String()),
                       (shown ? "shown, " : "hidden, ") + text);
                if (shotPrefix.isNotEmpty())
                {
                    settle (150); // (the bar takes its value on its own timer)
                    savePng (shot::paint (*wizard), shotPrefix + "-529-" + c.name + ".png");
                }
            }
            setupWizardScanStateForShots (std::nullopt);
        }

        // --- #530 ----------------------------------------------------------------------------------------------------
       #if JUCE_LINUX
        {
            struct Monitor { juce::Rectangle<int> physical; double scale; bool main; };
            const auto layout = [] (double top, double below, double right) {
                return std::vector<Monitor> { { { 3360, 2160, 3072, 1728 }, right, true },
                                              { { 0, 0, 3840, 2160 }, top, false },
                                              { { 0, 2160, 3360, 2100 }, below, false } };
            };
            const auto run = [&] (const std::vector<Monitor>& monitors, const juce::String& name) {
                juce::lynxDisplaysForChecks = [monitors] (float master) {
                    juce::Array<juce::Displays::Display> list;
                    for (const auto& m : monitors)
                    {
                        juce::Displays::Display d;
                        d.totalArea = d.userArea = m.physical;
                        d.scale = master * m.scale;
                        d.isMain = m.main;
                        d.dpi = 96.0 * m.scale;
                        list.add (d);
                    }
                    return list;
                };
                const juce::ScopeGuard back { [] {
                    juce::lynxDisplaysForChecks = nullptr;
                    const_cast<juce::Displays&> (juce::Desktop::getInstance().getDisplays()).refresh();
                } };
                auto& displays = const_cast<juce::Displays&> (juce::Desktop::getInstance().getDisplays());
                displays.refresh();
                // (round 192b: the Displays' logical points are a component's screen points times the global scale, LYNX's own UI scale)
                const auto global = juce::Desktop::getInstance().getGlobalScaleFactor();
                const auto toScreen = [&displays, global] (juce::Point<float> p) { return displays.physicalToLogical (p) / global; };
                const auto toPhysical = [&displays, global] (juce::Rectangle<int> r) { return displays.logicalToPhysical (r.toFloat() * global).toNearestInt(); };
                juce::String layoutText;
                for (const auto& d : displays.displays)
                    layoutText << d.totalArea.toString() << " x" << juce::String (d.scale, 3) << "; ";
                log << "     (" << name << ": logical " << layoutText << ")\n";
                // the mouse on DP-1 (the top monitor), at three places, as a track header's right-click
                for (const auto physical : { juce::Point<float> (1200.0f, 900.0f), juce::Point<float> (600.0f, 1900.0f), juce::Point<float> (3400.0f, 200.0f) })
                {
                    const auto at = toScreen (physical);
                    juce::PopupMenu menu;
                    for (int i = 1; i <= 14; ++i)
                        menu.addItem (i, "Item " + juce::String (i));
                    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> (juce::roundToInt (at.x), juce::roundToInt (at.y), 1, 1)));
                    // (read before the message loop runs: a menu with no focused window of its own closes at once on Linux)
                    auto* window = juce::Component::getCurrentlyModalComponent();
                    const auto bounds = window != nullptr ? window->getScreenBounds() : juce::Rectangle<int>();
                    const auto onPhysical = toPhysical (bounds);
                    const auto top = juce::Rectangle<int> (0, 0, 3840, 2160);
                    const auto near = onPhysical.toFloat().expanded (8.0f).contains (physical) || onPhysical.getY() <= (int) physical.y + 8;
                    check ("#530 " + name + ": a menu at the mouse " + physical.toString() + " on DP-1 opens on DP-1, at the mouse",
                           window != nullptr && top.contains (onPhysical) && near,
                           "logical " + bounds.toString() + ", physical " + onPhysical.toString());
                    juce::PopupMenu::dismissAllActiveMenus();
                    settle (80);
                }
                // a window on DP-1 and a menu from one of its components (as a track header's right-click menu)
                {
                    juce::Component host;
                    const auto area = (displays.physicalToLogical (juce::Rectangle<float> (200.0f, 300.0f, 2000.0f, 1200.0f)) / global).toNearestInt();
                    host.setBounds (area);
                    host.addToDesktop (juce::ComponentPeer::windowIsTemporary);
                    host.setVisible (true);
                    juce::Component header;
                    header.setBounds (40, 20, 300, 60); // (round 192b: high enough that the menu fits below it at a UI scale of 200 % too)
                    host.addAndMakeVisible (header);
                    settle (200);
                    juce::PopupMenu menu;
                    for (int i = 1; i <= 14; ++i)
                        menu.addItem (i, "Item " + juce::String (i));
                    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&header));
                    auto* window = juce::Component::getCurrentlyModalComponent();
                    const auto bounds = window != nullptr && window != &host ? window->getScreenBounds() : juce::Rectangle<int>();
                    const auto onPhysical = toPhysical (bounds);
                    const auto headerPhysical = toPhysical (header.getScreenBounds());
                    check ("#530 " + name + ": a menu from a component of a window on DP-1 opens on DP-1, beside the component",
                           ! bounds.isEmpty() && juce::Rectangle<int> (0, 0, 3840, 2160).contains (onPhysical)
                               && std::abs (onPhysical.getY() - headerPhysical.getBottom()) < 40,
                           "window " + host.getScreenBounds().toString() + ", header " + header.getScreenBounds().toString() + " (physical " + headerPhysical.toString()
                               + "), menu " + bounds.toString() + " (physical " + onPhysical.toString() + ")");
                    juce::PopupMenu::dismissAllActiveMenus();
                    settle (80);
                }
            };
            // the scales JUCE finds for them (no GNOME scale setting it can read on NixOS: each monitor's own DPI, rounded)
            run (layout (2.0, 3.0, 3.0), "per-monitor DPI scales 2 / 3 / 3");
            // one scale for all (Xft.dpi 192), and none (a window scaling factor of 1)
            run (layout (2.0, 2.0, 2.0), "one scale 2");
            run (layout (1.0, 1.0, 1.0), "one scale 1");
        }
       #endif
        return result;
    }
