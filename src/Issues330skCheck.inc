    // Round 190sk: audio2000's Linux issues #330-#342 (0.1.33), through the real components, off screen. Included in the
    // app class of Main.cpp; --issues330sktest <report> and --selftest "issues330sk".
    juce::String issues330skCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto mouseOn = [] (juce::Component& target, juce::Point<int> p, juce::ModifierKeys mods) {
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, p.toFloat(), now, 1, false);
        };
        const auto notch = [] (float deltaY) {
            juce::MouseWheelDetails w {};
            w.deltaY = deltaY; // (one notch of a Linux mouse wheel: JUCE's X11 peer gives 50/256)
            return w;
        };
        const auto motionBefore = ui::motion::enabled();
        ui::motion::enabled() = false; // (the wheel jumps: no glide to wait for)
        const auto layoutBefore = layoutstyle::current();
        const auto bar = (std::int64_t) 4 * ppq;

        // ---- #336: the wheel over the Playlist's vertical scroll bar scrolls as over the tracks, both ways
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            engine.setSong (Song::makeDefault());
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 500);
            playlist.setVisible (true);
            auto& bar336 = playlist.vBarForCheck();
            const auto onBar = bar336.getBounds().getCentre();
            const auto onGrid = juce::Point<int> (playlist.headerWidthForSnapshot() + 300, onBar.y);
            playlist.setScrollYForSnapshot (0);
            bar336.mouseWheelMove (mouseOn (bar336, bar336.getLocalBounds().getCentre(), {}), notch (-50.0f / 256.0f));
            const auto downOnBar = playlist.scrollYForCheck();
            playlist.setScrollYForSnapshot (0);
            playlist.mouseWheelMove (mouseOn (playlist, onGrid, {}), notch (-50.0f / 256.0f));
            const auto downOnGrid = playlist.scrollYForCheck();
            check ("336 a notch down over the scroll bar scrolls down as over the tracks", downOnBar > 0 && downOnBar == downOnGrid,
                   juce::String (downOnBar) + " / " + juce::String (downOnGrid) + " px");
            bar336.mouseWheelMove (mouseOn (bar336, bar336.getLocalBounds().getCentre(), {}), notch (50.0f / 256.0f));
            const auto upOnBar = playlist.scrollYForCheck();
            check ("336 and a notch up scrolls back", upOnBar < downOnGrid, juce::String (upOnBar) + " px");
            juce::ignoreUnused (onBar);
        }

        // ---- #342: Simple layout, Shift+wheel on a track header never moves a track into / past the drop lane row
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            for (int t = 0; t < 3; ++t)
            {
                Clip c;
                c.kind = ClipKind::pattern;
                c.pattern = 0;
                c.track = t;
                c.start = bar * t;
                c.length = bar;
                song.playlist.push_back (c);
            }
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            playlist.setSimpleHeaders (true);
            playlist.setBounds (0, 0, 1400, 600);
            playlist.setVisible (true);
            const auto header = [&] (int track) { return juce::Point<int> (20, playlist.trackRowForSnapshot (track).getCentreY()); };
            const auto trackOfClip = [&] (int k) {
                for (const auto& c : engine.getSong().playlist)
                    if (c.start == bar * k)
                        return c.track;
                return -1;
            };
            playlist.mouseWheelMove (mouseOn (playlist, header (2), juce::ModifierKeys::shiftModifier), notch (-50.0f / 256.0f));
            check ("342 Shift+wheel down on the last track: it stays above the drop lane", trackOfClip (2) == 2,
                   "track " + juce::String (trackOfClip (2)));
            playlist.mouseWheelMove (mouseOn (playlist, header (2), juce::ModifierKeys::shiftModifier), notch (50.0f / 256.0f));
            check ("342 Shift+wheel up still moves it (swaps with the track above)", trackOfClip (2) == 1 && trackOfClip (1) == 2,
                   juce::String (trackOfClip (2)) + "/" + juce::String (trackOfClip (1)));
            // the Pattern layout (no drop lane) keeps FL's move into the free tracks below
            playlist.setSimpleHeaders (false);
            playlist.mouseWheelMove (mouseOn (playlist, header (2), juce::ModifierKeys::shiftModifier), notch (-50.0f / 256.0f));
            check ("342 Pattern layout: Shift+wheel down moves the last track into a free one (FL)", trackOfClip (1) == 3,
                   "track " + juce::String (trackOfClip (1)));
        }

        // ---- #338: the Slice tool cuts exactly at the pixel clicked (Alt: no snap)
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.track = 0;
            c.start = 0;
            c.length = 4 * bar;
            song.playlist.push_back (c);
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 500);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (240.0, 0, 0);
            playlist.setToolForSnapshot (EditTool::knife);
            const auto row = playlist.trackRowForSnapshot (0);
            const auto x = (int) playlist.xOfTickForSnapshot ((double) bar * 1.37);
            const auto at = juce::Point<int> (x, row.getCentreY());
            const auto alt = juce::ModifierKeys (juce::ModifierKeys::altModifier | juce::ModifierKeys::leftButtonModifier);
            playlist.mouseDown (mouseOn (playlist, at, alt));
            playlist.mouseUp (mouseOn (playlist, at, juce::ModifierKeys (juce::ModifierKeys::altModifier)));
            std::int64_t cut = -1;
            for (const auto& k : engine.getSong().playlist)
                if (k.start > 0)
                    cut = k.start;
            const auto v = playlist.viewForSnapshot();
            const auto clicked = (x - playlist.headerWidthForSnapshot()) / v.pixelsPerTick + v.scrollTicks;
            const auto edgeX = cut >= 0 ? playlist.xOfTickForSnapshot ((double) cut) : -1.0;
            check ("338 a click with the Slice tool (Alt) cuts at the clicked pixel", engine.getSong().playlist.size() == 2 && std::abs ((double) cut - clicked) <= 1.0
                                                                                           && std::abs (edgeX - x) < 1.0,
                   "x " + juce::String (x) + ", cut at tick " + juce::String (cut) + " = x " + juce::String (edgeX, 2) + ", clicked tick " + juce::String (clicked, 1));
        }

        // ---- #331: a quick tip's window takes the interface zoom (it was drawn and placed unzoomed: far left)
#if JUCE_LINUX
        {
            const auto globalBefore = juce::Desktop::getInstance().getGlobalScaleFactor();
            juce::DocumentWindow window ("issues330sk tip", juce::Colours::black, juce::DocumentWindow::closeButton);
            window.setUsingNativeTitleBar (true);
            juce::Component child;
            child.setSize (40, 20);
            window.setContentNonOwned (&child, true);
            for (const auto zoom : { 1.0f, 1.5f })
            {
                juce::Desktop::getInstance().setGlobalScaleFactor (zoom);
                window.setTopLeftPosition (40, 40);
                window.setVisible (true);
                const auto juceOwn = juce::Component::getApproximateScaleFactorForComponent (&child);
                const auto tipScale = ui::QuickTipWindow::scaleFor (&child);
                check ("331 at " + juce::String ((int) (zoom * 100)) + " %: the tip window's scale is the interface zoom", std::abs (tipScale - zoom) < 0.01f,
                       "tip " + juce::String (tipScale, 2) + ", JUCE's own " + juce::String (juceOwn, 2));
                window.setVisible (false);
            }
            window.clearContentComponent();
            juce::Desktop::getInstance().setGlobalScaleFactor (globalBefore);
        }
#endif

        // ---- #332 / #333 (JUCE fix 57): a file dragged from a Qt file manager is known while it is dragged (the drop
        // indicator, a plugin window's "can I take this"), as from a GTK one; the drop lands in both
#if JUCE_LINUX
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
        {
            struct Target final : juce::Component, juce::FileDragAndDropTarget
            {
                std::atomic<bool> dropping { false };
                int beforeDrop = 0;
                juce::StringArray dropped;
                bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
                void fileDragEnter (const juce::StringArray& f, int, int) override { count (f); }
                void fileDragMove (const juce::StringArray& f, int, int) override { count (f); }
                void filesDropped (const juce::StringArray& f, int, int) override { dropped = f; }
                void count (const juce::StringArray& f)
                {
                    if (! dropping.load() && ! f.isEmpty())
                        ++beforeDrop;
                }
            };
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-issues330sk drop.wav");
            file.replaceWithText ("x");
            for (const auto qt : { true, false })
            {
                const juce::String tag = qt ? "Qt" : "GTK";
                juce::DocumentWindow window ("issues330sk drop " + tag, juce::Colours::black, 0);
                window.setUsingNativeTitleBar (true);
                Target target;
                target.setSize (300, 200);
                window.setContentNonOwned (&target, true);
                window.setTopLeftPosition (60, 60);
                window.setVisible (true);
                const auto settle = [] (int ms) {
                    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                    while (juce::Time::getMillisecondCounter() < end)
                    {
                        for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                        juce::Thread::sleep (5);
                    }
                };
                settle (300);
                auto* peer = window.getPeer();
                const auto handle = peer != nullptr ? (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle() : 0ul;
                const auto centre = target.localPointToGlobal (target.getLocalBounds().getCentre());
                const auto physical = juce::Desktop::getInstance().getDisplays().logicalToPhysical (centre);
                std::atomic<bool> done { false };
                xdndtest::Result r;
                std::thread source ([&] {
                    r = xdndtest::runSource (handle, physical.x, physical.y, juce::URL (file).toString (false).toStdString(), qt, 5, true, &target.dropping);
                    done = true;
                });
                const auto end = juce::Time::getMillisecondCounter() + 15000u;
                while (! done.load() && juce::Time::getMillisecondCounter() < end)
                    settle (20);
                source.join();
                settle (200);
                check ("332 " + tag + " source: the drag's files are known while it moves (the drop indicator)", r.ran && target.beforeDrop > 0,
                       juce::String (target.beforeDrop) + " moves with files; requests " + juce::String (r.requests) + ", answered " + juce::String (r.answered)
                           + (r.error.empty() ? juce::String() : ", " + juce::String (r.error)));
                check ("333 " + tag + " source: the drop lands with the file", target.dropped.size() == 1 && juce::File (target.dropped[0]) == file && r.finished > 0,
                       target.dropped.joinIntoString (";"));
                window.setVisible (false);
                window.clearContentComponent();
            }
            file.deleteFile();
        }
#endif

        // ---- #337 (JUCE fix 58): a new window shows LYNX's background, not the screen under it, until its first paint;
        // the colour follows the palette (a light theme)
#if JUCE_LINUX
        if (auto* display = juce::lynxX11Display(); display != nullptr && juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
        {
            const auto settle = [] (int ms) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (5);
                }
            };
            struct Fill final : juce::Component
            {
                juce::Colour colour;
                void paint (juce::Graphics& g) override { g.fillAll (colour); }
            };
            const auto area = juce::Rectangle<int> (120, 120, 300, 200);
            Fill under;
            under.colour = juce::Colours::red;
            under.setOpaque (true);
            under.setBounds (area);
            under.addToDesktop (0);
            under.setVisible (true);
            settle (400); // (painted red)
            const auto newWindowPixel = [&] {
                Fill top;
                top.colour = juce::Colours::blue;
                top.setOpaque (true);
                top.setBounds (area);
                top.addToDesktop (0);
                top.setVisible (true); // (mapped; nothing painted yet: no message is dispatched before the probe)
                auto* peer = top.getPeer();
                // (round 190yh: under a window manager the window is shown once the manager handled its map request; the
                // probe ran before that and read nothing. Waited for on the X server only: no message, so no paint)
                if (peer != nullptr)
                    xdndtest::waitViewable (display, (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle(), 3000);
                const auto pixel = peer != nullptr ? xdndtest::probePixel (display, (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle(), 20, 20) : -1L;
                top.removeFromDesktop();
                settle (100);
                return pixel;
            };
            const auto hex = [] (long v) { return v < 0 ? juce::String ("none") : "#" + juce::String::toHexString ((int) v).paddedLeft ('0', 6); };
            const auto keep = juce::lynxX11WindowBackground;
            juce::lynxX11WindowBackground = 0; // JUCE's own way, to show what the probe sees without the fix
            const auto without = newWindowPixel();
            juce::lynxX11WindowBackground = keep;
            const auto with = newWindowPixel();
            const auto bg = (long) (theme::colour::bg1.getARGB() & 0xffffff);
            // (round 190yh) a window manager may place the window elsewhere or frame it: without the fix it then shows
            // whatever is under it there, not necessarily the red window; it is still not LYNX's background
            const auto managed = xdndtest::windowManagerRunning (display);
            check ("337 a new window shows LYNX's background before its first paint (without fix 58: the screen under it)",
                   with == bg && (managed ? without >= 0 && without != bg : without == 0xff0000),
                   "with " + hex (with) + ", without " + hex (without) + ", background " + hex (bg) + (managed ? ", window manager" : ""));
            // a light palette: the window background follows
            const auto paletteBefore = theme::currentPalette();
            auto light = paletteBefore;
            light.bg1 = 0xfff2f2f0;
            theme::setPalette (light);
            const auto lightPixel = newWindowPixel();
            check ("337 with a light palette the new window's background is its light colour", lightPixel == 0xf2f2f0, hex (lightPixel));
            theme::setPalette (paletteBefore);
            check ("337 and back with the palette", (long) (juce::lynxX11WindowBackground & 0xffffff) == bg);
            under.removeFromDesktop();
            settle (100);
        }
#endif

        layoutstyle::setCurrent (layoutBefore);
        ui::motion::enabled() = motionBefore;
        return result;
    }
