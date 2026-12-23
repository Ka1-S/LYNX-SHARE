    // Round 191t (0.1.35, plugin windows: fit and performance). Included in the app class of Main.cpp; --round191ttest
    // <report> [<shot prefix>] and --selftest "round191t". Every window it opens is closed again; the dock, the detach
    // switch and the shell's stand-in are given back.
    //  A. A docked editor fits the main window (191q's finding: LYNX Tune docked on a 1080p notebook at 125-150 % had its
    //     keys strip and its resize corner below the main window). A stand-in main window with a desktop (Workspace) far
    //     smaller than LYNX Tune's 125 % window: the docked window fits the desktop and can still be resized, down to its
    //     minimum; the desktop made smaller again fits it again; a fixed-size window larger than the desktop keeps its
    //     size with its title bar at the top and its close button inside; "Detach all new plugins" still opens a window of
    //     its own. Where windows don't dock (Linux and macOS unless LYNX_DOCKED_PLUGINS=1) the same fit is checked on the
    //     windows through ui/WindowOwner.h dockedFit.
    //  B. A folder opened by the system (platform/FileTypes.h openWithSystem) never waits for the shell on the message
    //     thread on Windows: a stand-in shell that takes 1.5 s and fails; the call returns at once, the failure comes back
    //     to the message thread. Elsewhere the call is direct (it starts a process) and the failure is told at once.
    //  Shots (<prefix>-<screen>-<percent>-before|after.png): the stand-in main window of a maximised LYNX on a 1366 x 768
    //  and a 1920 x 1080 screen at 125 % and 150 % (the taskbar's 48 px and the title bar's 31 px off, LYNX's toolbar
    //  drawn as a plain strip of its height), LYNX Tune docked in it, before (RC-3's docking: the place clamped, the size
    //  kept) and after, drawn at the screen's scale.
    juce::String round191tCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        const auto settle = [] (int ms) {
           #if JUCE_LINUX || JUCE_WINDOWS
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
           #else
            juce::ignoreUnused (ms);
           #endif
        };
        const auto rect = [] (juce::Rectangle<int> r) { return r.toString(); };

        // ---- A. docked editors fit the desktop
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[0].name = "Master";
            song.mixer[1].name = "Insert 1";
            song.mixer[1].effects.assign (1, makeEffectSlot (EffectKind::lynxTune));
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();

            auto* const dockBefore = dynamic_cast<Workspace*> (editorDockArea());
            const auto detachedBefore = editorsDetachedNow();
            const auto motionBefore = ui::motion::enabled();
            ui::motion::enabled() = false;
            auto desk = std::make_unique<Workspace>();
            juce::DocumentWindow standIn ("LYNX (dock fit check)", juce::Colours::black, 0, true);
            standIn.setUsingNativeTitleBar (true);
            standIn.setContentNonOwned (desk.get(), false);
            standIn.setBounds (30, 30, 900, 470);
            standIn.setVisible (true);
            setEditorDock (desk.get());
            setEditorsDetached (false);
            settle (200);
            // a window manager sizes the stand-in when it gets to it: up to 5 s, then say so instead of checking against a wrong desktop
            for (int i = 0; i < 50 && desk->getLocalBounds().getHeight() < 440; ++i)
                settle (100);
            check ("A the stand-in main window has the size it asked for (900 x 470)", desk->getWidth() >= 800 && desk->getHeight() >= 440, rect (desk->getLocalBounds()));
            const auto docking = nativechild::dockingEnabled();
            log << "docking " << (docking ? "on" : "off (the fit is checked through dockedFit)") << ", desktop " << rect (desk->getLocalBounds()) << "\n";

            const auto findTune = [] () -> juce::DocumentWindow* {
                for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
                    if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::Desktop::getInstance().getComponent (i)))
                        if (w->getName().containsIgnoreCase ("LYNX Tune"))
                            return w;
                for (auto* w : dockedEditorWindows())
                    if (w != nullptr && w->getName().containsIgnoreCase ("LYNX Tune"))
                        return w;
                return nullptr;
            };
            const auto openTune = [&] {
                NativeEffectWindows::closeAll();
                settle (60);
                windowplaces::all().erase (windowplaces::slotKey (1, 0));
                NativeEffectWindows::open (engine, 1, 0);
                settle (250);
                return findTune();
            };
            const auto isDocked = [&desk] (juce::Component& w) { return nativechild::isAttached (w) || desk->hasEditorWindow (w); };

            if (auto* w = openTune())
            {
                auto* limits = w->getConstrainer();
                const auto minW = limits != nullptr ? limits->getMinimumWidth() : 0, minH = limits != nullptr ? limits->getMinimumHeight() : 0;
                const auto area = desk->getLocalBounds();
                auto r = nativechild::boundsIn (*w, *desk);
                if (! docking || ! isDocked (*w))
                {
                    check ("A LYNX Tune: docked where docking is on", ! docking, "not docked");
                    // the size it would dock with: its window's, as it opens
                    r = dockedFit (*w, juce::Rectangle<int> (40, 30, w->getWidth(), w->getHeight() + 26), area);
                }
                log << "LYNX Tune at " << rect (r) << ", minimum " << minW << " x " << minH << ", maximum " << (limits != nullptr ? limits->getMaximumWidth() : 0) << " x "
                    << (limits != nullptr ? limits->getMaximumHeight() : 0) << ", aspect " << (limits != nullptr ? limits->getFixedAspectRatio() : 0.0) << ", resizable "
                    << (w->isResizable() ? 1 : 0) << ", full screen " << (w->isFullScreen() ? 1 : 0) << ", minimised " << (w->isMinimised() ? 1 : 0) << "\n";
                check ("A LYNX Tune: its minimum fits this desktop (so it must fit whole)", minW < area.getWidth() && minH < area.getHeight(),
                       juce::String (minW) + " x " + juce::String (minH));
                check ("A LYNX Tune: made smaller than its 125 % window (the case of 191q)", r.getHeight() < 668 * 5 / 4, rect (r));
                check ("A LYNX Tune: inside the desktop, its corner reachable", area.contains (r), rect (r) + " in " + rect (area));
                check ("A LYNX Tune: still resizable", w->isResizable());
                check ("A LYNX Tune: not below its minimum size", r.getWidth() >= minW && r.getHeight() >= minH, rect (r));
                if (docking && isDocked (*w))
                {
                    // the main window made smaller: the docked window fits again
                    standIn.setSize (760, 420);
                    settle (200);
                    const auto area2 = desk->getLocalBounds();
                    const auto r2 = nativechild::boundsIn (*w, *desk);
                    check ("A LYNX Tune: the main window made smaller, it fits again", area2.contains (r2), rect (r2) + " in " + rect (area2));
                    // the Scaling menu's 200 %: it grows past the desktop and shrinks to it again
                    w->setSize (1600, 1300);
                    settle (100);
                    const auto r3 = nativechild::boundsIn (*w, *desk);
                    check ("A LYNX Tune: grown past the desktop (Scaling), it shrinks to it", r3.getWidth() <= area2.getWidth() && r3.getHeight() <= area2.getHeight(), rect (r3));
                    standIn.setSize (900, 470);
                    settle (100);
                }
            }
            else
                check ("A LYNX Tune's window opened", false);
            NativeEffectWindows::closeAll();
            settle (60);

            // a fixed-size window larger than the desktop: its size kept, title bar at the top, close button inside
            {
                auto fixed = std::make_unique<juce::DocumentWindow> ("LYNX dock fit check (fixed size)", juce::Colours::darkslategrey, juce::DocumentWindow::closeButton, false);
                auto* content = new juce::Component();
                content->setSize (1300, 700);
                fixed->setContentOwned (content, true);
                fixed->setUsingNativeTitleBar (true);
                fixed->setResizable (false, false);
                fixed->setTopLeftPosition (200, 160);
                const auto size = juce::Point<int> (fixed->getWidth(), fixed->getHeight());
                fixed->addToDesktop (fixed->getDesktopWindowStyleFlags());
                fixed->setVisible (true);
                const auto docked = dockOrKeepAbove (*fixed);
                settle (120);
                const auto area = desk->getLocalBounds();
                auto r = nativechild::boundsIn (*fixed, *desk);
                if (! docked)
                    r = dockedFit (*fixed, juce::Rectangle<int> (200, 160, size.x, size.y), area);
                check ("A fixed-size window: docked where docking is on", docked == docking);
                check ("A fixed-size window: its size kept", r.getWidth() >= size.x && r.getHeight() >= size.y, rect (r));
                check ("A fixed-size window: title bar at the desktop's top, close button inside", r.getY() == 0 && r.getRight() == area.getRight(),
                       rect (r) + " in " + rect (area));
                fixed = nullptr;
                settle (60);
            }

            // "Detach all new plugins": a window of its own, fitted to the screen
            setEditorsDetached (true);
            if (auto* w = openTune())
            {
                check ("A Detach all new plugins: a window of its own", ! isDocked (*w) && w->isOnDesktop());
                const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (w->getScreenBounds());
                if (display != nullptr)
                    check ("A Detach all new plugins: its title bar on the screen", w->getScreenY() >= display->userArea.getY() && w->getScreenBounds().getRight() <= display->userArea.getRight(),
                           rect (w->getScreenBounds()) + " on " + rect (display->userArea));
            }
            else
                check ("A Detach all new plugins: LYNX Tune's window opened", false);
            NativeEffectWindows::closeAll();
            setEditorsDetached (detachedBefore);
            settle (60);

            // ---- the shots: LYNX Tune docked in a maximised LYNX, before | after
            if (shotPrefix.isNotEmpty())
            {
                const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
                const auto toolbar = 2 * toolbarlayout::rowHeight (toolbarlayout::IconSize::medium) + 12;
                struct Case
                {
                    int w, h, percent;
                };
                for (const auto c : { Case { 1366, 768, 125 }, Case { 1366, 768, 150 }, Case { 1920, 1080, 125 }, Case { 1920, 1080, 150 } })
                {
                    const auto scale = (float) c.percent / 100.0f;
                    const auto mainW = juce::roundToInt ((float) c.w / scale), mainH = juce::roundToInt ((float) c.h / scale) - 48 - 31;
                    standIn.setSize (mainW, mainH - toolbar);
                    settle (120);
                    for (const auto after : { false, true })
                    {
                        setDockFitForTest (after);
                        auto* w = openTune();
                        if (w == nullptr)
                        {
                            check ("shots: LYNX Tune opened", false);
                            continue;
                        }
                        auto r = nativechild::boundsIn (*w, *desk);
                        if (! isDocked (*w))
                        {
                            r = dockedFit (*w, juce::Rectangle<int> (60, 40, w->getWidth(), w->getHeight()), desk->getLocalBounds());
                            w->setSize (r.getWidth(), r.getHeight());
                        }
                        juce::Image picture (juce::Image::ARGB, juce::roundToInt ((float) mainW * scale), juce::roundToInt ((float) mainH * scale), true);
                        {
                            juce::Graphics g (picture);
                            g.addTransform (juce::AffineTransform::scale (scale));
                            g.fillAll (theme::colour::bg0);
                            g.setColour (theme::colour::bg2);
                            g.fillRect (0, 0, mainW, toolbar);
                            g.setColour (theme::colour::textSecondary);
                            g.setFont (theme::font (theme::type::body));
                            g.drawText ("LYNX toolbar (" + juce::String (toolbar) + " px)  -  " + juce::String (c.w) + " x " + juce::String (c.h) + " at "
                                            + juce::String (c.percent) + " %, desktop " + juce::String (desk->getWidth()) + " x " + juce::String (desk->getHeight())
                                            + (after ? "  -  round 191t: fitted" : "  -  RC-3: size kept"),
                                        juce::Rectangle<int> (10, 0, mainW - 20, toolbar), juce::Justification::centredLeft, true);
                            g.setOrigin (0, toolbar);
                            desk->paintEntireComponent (g, true);
                            g.reduceClipRegion (desk->getLocalBounds());
                            g.setOrigin (r.getX(), r.getY());
                            w->paintEntireComponent (g, true);
                        }
                        const juce::File file (shotPrefix + "-" + juce::String (c.w) + "x" + juce::String (c.h) + "-" + juce::String (c.percent) + (after ? "-after.png" : "-before.png"));
                        file.getParentDirectory().createDirectory();
                        file.deleteFile();
                        juce::FileOutputStream out (file);
                        const auto saved = out.openedOk() && juce::PNGImageFormat().writeImageToStream (picture, out);
                        log << "shot " << file.getFileName() << ": desktop " << desk->getWidth() << " x " << desk->getHeight() << ", LYNX Tune " << rect (r)
                            << (saved ? "" : " (NOT SAVED)") << "\n";
                        if (after)
                            check ("shots " + juce::String (c.w) + "x" + juce::String (c.h) + " " + juce::String (c.percent) + " %: LYNX Tune inside the desktop",
                                   desk->getLocalBounds().contains (r) || r.getY() == 0, rect (r));
                    }
                }
                setDockFitForTest (true);
                NativeEffectWindows::closeAll();
            }

            setEditorDock (dockBefore);
            standIn.setVisible (false);
            standIn.clearContentComponent();
            desk = nullptr;
            ui::motion::enabled() = motionBefore;
            settle (60);
        }

        // ---- B. a folder opened by the system: the message thread never waits for the shell
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-191t-open");
            folder.createDirectory();
            std::atomic<bool> shellRan { false };
            setSystemOpenForTest ([&shellRan] (const juce::String&) {
                juce::Thread::sleep (1500);
                shellRan = true;
                return false;
            });
            bool failedTold = false;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto handed = openWithSystem (folder, [&failedTold] { failedTold = true; });
            const auto took = juce::Time::getMillisecondCounterHiRes() - t0;
            check ("B an existing folder is handed to the system", handed);
           #if JUCE_WINDOWS
            check ("B the message thread does not wait for the shell (1.5 s stand-in)", took < 250.0, juce::String (took, 1) + " ms");
            for (int i = 0; i < 300 && ! failedTold; ++i)
                settle (20);
            check ("B the shell's failure comes back to the message thread", failedTold && shellRan);
            for (int i = 0; i < 100 && systemOpensPending() > 0; ++i)
                settle (20);
            check ("B no open left pending", systemOpensPending() == 0, juce::String (systemOpensPending()));
           #else
            check ("B elsewhere the system is asked at once and its failure told", shellRan && failedTold, juce::String (took, 1) + " ms");
           #endif
            check ("B a folder that does not exist is not handed over", ! openWithSystem (folder.getChildFile ("missing")));
            check ("B an empty link is not handed over", ! openLinkWithSystem ("  "));
            setSystemOpenForTest (nullptr);
            folder.deleteRecursively();
        }
        return result;
    }
