    // Round 190sv: #334 (audio2000: files dragged from a GTK / Qt file manager into a third-party plugin's editor; JUCE fix
    // 190sv, the XDND relay), #290 (a touchpad pinch zooms on Linux: JUCE fix 60, XInput 2.4 gestures; pinch in more
    // views; a sideways swipe in Slicex) and #304 (yannik: REAPER-style command markers and =START / =END, LYNX extras).
    // Included in the app class of Main.cpp; --batch334svtest <report> and --selftest "batch334sv".
    juce::String batch334svCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if JUCE_MAC
        // (as 190sk's and 190sq's checks: the selftest has no message pump on macOS, and
        // juce::detail::dispatchNextMessageOnSystemQueue exists only in JUCE's Linux and Windows message loops)
        log << "skipped on macOS (the selftest has no message pump there)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (50);
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-batch334sv-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        root.deleteRecursively();
        root.createDirectory();

        // ---- #304: REAPER-style command markers and =START / =END (LYNX extras; FL's marker actions unchanged) -------
        {
            check ("304 both extras listed and on by default", extras::defaultOn ("markers.commands") && extras::defaultOn ("markers.range")
                                                                  && ! extras::flExactOn ("markers.commands") && markers::commandMarkersOn() && markers::rangeMarkersOn());
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.addMarker ({ 4 * 4 * (std::int64_t) ppq, "Verse" });
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            playlist.setSize (1200, 600);
            // FL 2026's marker menu: its nine actions, then the LYNX submenu that names the marker
            auto menu = playlist.markerMenuForSnapshot (0);
            juce::StringArray items;
            juce::PopupMenu* commands = nullptr;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                items.add (it.getItem().text);
                if (it.getItem().text == tr ("LYNX command marker"))
                    commands = it.getItem().subMenu.get();
            }
            const auto flActions = juce::StringArray { tr ("None"), tr ("Start"), tr ("Loop"), tr ("Marker loop"), tr ("Marker skip"), tr ("Marker pause"),
                                                        tr ("Time signature"), tr ("Start recording"), tr ("Stop recording") };
            auto allFl = true;
            for (const auto& a : flActions)
                allFl = allFl && items.contains (a);
            check ("304 the marker menu keeps FL's nine actions", allFl, items.joinIntoString (" | "));
            juce::StringArray commandItems;
            std::function<void()> stopAction;
            if (commands != nullptr)
                for (juce::PopupMenu::MenuItemIterator it (*commands); it.next();)
                {
                    if (it.getItem().isSeparator)
                        continue;
                    commandItems.add (it.getItem().text);
                    if (it.getItem().text.startsWith (tr ("Stop")))
                        stopAction = it.getItem().action;
                }
            check ("304 the marker menu's LYNX command submenu", commands != nullptr && commandItems.size() == 6 && stopAction != nullptr,
                   commandItems.joinIntoString (" | "));
            // (LYNX_BATCH334SV_SHOTS=<prefix>: the marker menu and its LYNX submenu as pictures, for the FL | LYNX compare)
            if (const auto* shots = std::getenv ("LYNX_BATCH334SV_SHOTS"); shots != nullptr && commands != nullptr)
                saveMenus (juce::StringArray { tr ("Marker"), tr ("LYNX command marker") }, std::vector<juce::PopupMenu> { menu, *commands },
                           juce::String (shots) + "-304-marker-menu.png");
            if (stopAction != nullptr)
                stopAction();
            check ("304 its Stop item names the marker !stop", engine.getSong().markers().size() == 1 && engine.getSong().markers()[0].name == "!stop"
                                                                   && engine.getSong().markers()[0].action == Marker::none);
            // the hint over the tag says what it does
            const auto tagX = (int) std::lround (4 * 4 * ppq * playlist.pixelsPerTickForTests() - playlist.scrollTicksForSnapshot() * playlist.pixelsPerTickForTests())
                              + playlist.headerWidthForSnapshot() + 6;
            juce::String hintValue;
            for (int y = 0; y < 140 && hintValue.isEmpty(); ++y)
                if (const auto h = playlist.hintAt ({ tagX, y }); h.value.contains ("!stop"))
                    hintValue = h.value;
            check ("304 the marker's hint names its command", hintValue.contains (tr ("LYNX command marker: {0}", { tr ("Stop") })), hintValue);
            // the audio thread gets it (the table the engine published), and the switch takes it out at once
            const auto published = [&engine] {
                MarkerPlan plan;
                std::uint32_t version = 0;
                engine.getTransport().readMarkers (plan, version);
                return plan;
            };
            auto plan = published();
            check ("304 the engine's marker table has the stop", plan.count == 1 && plan.jumps[0].kind == MarkerJump::Kind::stop);
            workflowextras::bind (&engine);
            workflowextras::setExtra ("markers.commands", false);
            plan = published();
            check ("304 the switch off: no command in the engine's table", plan.count == 0);
            workflowextras::setExtra ("markers.commands", true);
            plan = published();
            check ("304 the switch on again", plan.count == 1);
            workflowextras::bind (nullptr);
            // the audio thread follows them (a test device, 512-sample blocks at 48 kHz): "!metronome on" at bar 2 switches the
            // click on and playback goes on; "!stop" at bar 3 stops playback on the marker (the UI then goes back as Stop)
            {
                AutoLiveDevice device;
                AudioEngine e (true, -1, false, true);
                auto played = Song::makeDefault();
                played.mode = PlayMode::song;
                played.playlist.clear();
                Clip clip;
                clip.pattern = 0;
                clip.length = 8 * 4 * (std::int64_t) ppq;
                played.playlist.push_back (clip);
                played.addMarker ({ 1 * 4 * (std::int64_t) ppq, "!metronome on" });
                played.addMarker ({ 2 * 4 * (std::int64_t) ppq, "!stop" });
                e.setSong (played);
                e.getTransport().metronome.store (false);
                auto& cb = e.deviceCallback();
                cb.audioDeviceAboutToStart (&device);
                std::vector<float> l (512), r (512);
                float* outs[] = { l.data(), r.data() };
                juce::AudioIODeviceCallbackContext context;
                e.stop();
                e.seek (0.0);
                e.play();
                const auto stopsBefore = e.getTransport().markerStops.load();
                auto metronomeAtBar2 = false;
                for (int k = 0; k < 2000 && e.getTransport().playing.load(); ++k)
                {
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                    const auto pos = e.getTransport().positionTicks.load();
                    if (pos >= 1.5 * 4 * ppq && pos < 2 * 4 * ppq)
                        metronomeAtBar2 = metronomeAtBar2 || e.getTransport().metronome.load();
                }
                const auto at = e.getTransport().positionTicks.load();
                check ("304 engine: !metronome on switches the click on and playback goes on", metronomeAtBar2);
                check ("304 engine: !stop stops playback on its marker", ! e.getTransport().playing.load() && std::abs (at - 2.0 * 4 * ppq) < 1.0
                                                                            && e.getTransport().markerStops.load() == stopsBefore + 1,
                       "at " + juce::String (at, 1) + " ticks");
                // "!goto 6" at bar 2: playback continues from bar 6
                e.editSong ([] (Song& song) {
                    song.markers().clear();
                    song.addMarker ({ 1 * 4 * (std::int64_t) ppq, "!goto 6" });
                });
                e.stop();
                e.seek (0.0);
                e.play();
                auto jumped = false;
                double before = 0.0;
                for (int k = 0; k < 600 && ! jumped; ++k)
                {
                    before = e.getTransport().positionTicks.load();
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                    jumped = e.getTransport().positionTicks.load() > before + 2 * 4 * ppq;
                }
                const auto after = e.getTransport().positionTicks.load();
                check ("304 engine: !goto 6 jumps from bar 2 to bar 6", jumped && std::abs (before - 4.0 * ppq) < 400.0 && after >= 5.0 * 4 * ppq && after < 5.0 * 4 * ppq + 400.0,
                       juce::String (before, 1) + " -> " + juce::String (after, 1));
                e.stop();
                cb.audioDeviceStopped();
            }
            // =START / =END: the export's song range follows them (core: tests/Markers190svTests.inc)
            engine.editSong ([] (Song& s) {
                s.addMarker ({ 2 * 4 * (std::int64_t) ppq, "=START" });
                s.addMarker ({ 6 * 4 * (std::int64_t) ppq, "=END" });
            });
            const auto spans = exportopts::exportSpans (engine.getSong());
            check ("304 =START / =END cut the song's export", spans.size() == 1 && spans[0].first == 2 * 4 * (std::int64_t) ppq && spans[0].second == 6 * 4 * (std::int64_t) ppq);
            closeModals();
        }

#if JUCE_LINUX
        // ---- #290: a touchpad pinch (XInput 2.4) reaches the views as mouseMagnify ----------------------------------
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            juce::DocumentWindow window ("batch334sv #290", juce::Colours::black, 0);
            window.setUsingNativeTitleBar (true);
            playlist.setSize (1200, 600);
            window.setContentNonOwned (&playlist, true);
            window.setTopLeftPosition (40, 40);
            window.setVisible (true);
            settle (300);
            // (after a window was made: each new window asks, the first one looks for XInput 2.4)
            int asked = 0;
            const auto opcode = juce::lynxPinchOpcodeForTest (&asked);
            if (opcode >= 0)
                check ("290 XInput 2.4 here: LYNX's windows ask for pinches", asked > 0, juce::String (asked) + " window(s), XInput opcode " + juce::String (opcode));
            else
                log << "info 290 this X server has no XInput 2.4 gestures (before X.Org 21.1, or no libXi 1.8): pinches can't come; checked through the hook\n";
            auto* peer = window.getPeer();
            const auto handle = peer != nullptr ? (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle() : 0ul;
            // (round 190yv: the window's pixels per point: the platform's scale and LYNX_UI_SCALE's global one)
            const auto scale = peer != nullptr ? peer->getPlatformScaleFactor() * (double) window.getDesktopScaleFactor() : 1.0;
            if (opcode >= 0) // the X server holds the window's selection: XI_GesturePinchBegin / Update / End (27-29)
            {
                struct Mask { int deviceid; int mask_len; unsigned char* mask; };
                auto* xi = dlopen ("libXi.so.6", RTLD_NOW);
                auto* getSelected = xi != nullptr ? reinterpret_cast<Mask* (*) (void*, unsigned long, int*)> (dlsym (xi, "XIGetSelectedEvents")) : nullptr;
                auto* xFree = reinterpret_cast<int (*) (void*)> (dlsym (RTLD_DEFAULT, "XFree"));
                int count = 0;
                auto* masks = getSelected != nullptr ? getSelected (juce::lynxX11Display(), handle, &count) : nullptr;
                const auto pinchBits = masks != nullptr && count > 0 && masks[0].mask_len >= 4 && (masks[0].mask[3] & 0x38) == 0x38;
                check ("290 the X server has the window's pinch selection", pinchBits, juce::String (count) + " mask(s)");
                if (masks != nullptr && xFree != nullptr)
                    xFree (masks);
            }
            const auto at = playlist.getLocalPoint (&window, juce::Point<int> (0, 0)) * -1 + juce::Point<int> (playlist.headerWidthForSnapshot() + 300, 300);
            const auto before = playlist.pixelsPerTickForTests();
            const auto scrollBefore = playlist.scrollTicksForSnapshot();
            const auto tickUnder = scrollBefore + (double) (300) / before;
            // a pinch: begin (scale 1), the fingers apart to 1.25 then 1.5625 of the start, end
            juce::lynxPinchForTest (handle, 0, at.x * scale, at.y * scale, 1.0, 0);
            juce::lynxPinchForTest (handle, 1, at.x * scale, at.y * scale, 1.25, 0);
            juce::lynxPinchForTest (handle, 1, at.x * scale, at.y * scale, 1.5625, 0);
            juce::lynxPinchForTest (handle, 2, at.x * scale, at.y * scale, 1.5625, 0);
            settle (50);
            const auto after = playlist.pixelsPerTickForTests();
            const auto tickAfter = playlist.scrollTicksForSnapshot() + (double) (300) / after;
            check ("290 Playlist: a pinch apart zooms in by its scale (1.5625)", std::abs (after / before - 1.5625) < 0.01,
                   juce::String (before, 5) + " -> " + juce::String (after, 5));
            check ("290 Playlist: around the pointer (the tick under it stays)", std::abs (tickAfter - tickUnder) < 2.0,
                   juce::String (tickUnder, 1) + " -> " + juce::String (tickAfter, 1));
            // together again: back
            juce::lynxPinchForTest (handle, 0, at.x * scale, at.y * scale, 1.0, 0);
            juce::lynxPinchForTest (handle, 1, at.x * scale, at.y * scale, 0.64, 0);
            juce::lynxPinchForTest (handle, 2, at.x * scale, at.y * scale, 0.64, 0);
            settle (50);
            check ("290 Playlist: a pinch together zooms out", std::abs (playlist.pixelsPerTickForTests() / after - 0.64) < 0.01);
            // Ctrl+wheel and the pinch agree in direction: one notch up zooms in
            {
                const auto p0 = playlist.pixelsPerTickForTests();
                juce::MouseWheelDetails wheel {};
                wheel.deltaY = 50.0f / 256.0f;
                const auto e = juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys (juce::ModifierKeys::ctrlModifier),
                                                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &playlist, &playlist, juce::Time::getCurrentTime(), at.toFloat(),
                                                 juce::Time::getCurrentTime(), 1, false);
                playlist.mouseWheelMove (e, wheel);
                check ("290 Ctrl+wheel up zooms in, as a pinch apart", playlist.pixelsPerTickForTests() > p0);
            }
            window.setVisible (false);
            window.clearContentComponent();

            // the Piano roll
            PianoRollComponent roll (engine);
            juce::DocumentWindow rollWindow ("batch334sv #290 piano roll", juce::Colours::black, 0);
            rollWindow.setUsingNativeTitleBar (true);
            roll.setSize (1000, 500);
            rollWindow.setContentNonOwned (&roll, true);
            rollWindow.setTopLeftPosition (40, 40);
            rollWindow.setVisible (true);
            settle (300);
            auto* rollPeer = rollWindow.getPeer();
            const auto rollHandle = rollPeer != nullptr ? (unsigned long) (juce::pointer_sized_uint) rollPeer->getNativeHandle() : 0ul;
            const auto rp = roll.getLocalPoint (&rollWindow, juce::Point<int> (0, 0)) * -1 + juce::Point<int> (400, 250);
            const auto rollBefore = roll.pixelsPerTickForTests();
            juce::lynxPinchForTest (rollHandle, 0, rp.x * scale, rp.y * scale, 1.0, 0);
            juce::lynxPinchForTest (rollHandle, 1, rp.x * scale, rp.y * scale, 1.25, 0);
            juce::lynxPinchForTest (rollHandle, 2, rp.x * scale, rp.y * scale, 1.25, 0);
            settle (50);
            check ("290 Piano roll: a pinch zooms the time line", std::abs (roll.pixelsPerTickForTests() / rollBefore - 1.25) < 0.01,
                   juce::String (rollBefore, 5) + " -> " + juce::String (roll.pixelsPerTickForTests(), 5));
            rollWindow.setVisible (false);
            rollWindow.clearContentComponent();
        }
#endif

#if JUCE_LINUX
        // ---- #334: a file dragged from a file manager over a plugin's editor goes to the plugin's own window ----------
        //      The "plugin" is an XdndAware window on an X connection of its own inside LYNX's NativeEmbed (as a CLAP / VST2
        //      editor is; VST3 / LV2 use JUCE's XEmbedComponent the same way), taking drops as a JUCE 8.0.4 plugin or a GTK 3
        //      one does; the drags come from GTK-, Qt- and XWayland-style sources (ui/XdndTestSourceX11)
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr && std::getenv ("LYNX_SKIP_XDND190SV") == nullptr)
        {
            const auto wav = root.getChildFile ("drag/kick 334.wav");
            wav.getParentDirectory().createDirectory();
            wav.replaceWithText ("RIFF"); // (the targets only get the file's name)
            const auto uri = juce::URL (wav).toString (false).toStdString();

            struct OwnTarget final : juce::Component, juce::FileDragAndDropTarget
            {
                int moves = 0, exits = 0, drops = 0;
                juce::StringArray files;
                bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
                void fileDragMove (const juce::StringArray&, int, int) override { ++moves; }
                void fileDragExit (const juce::StringArray&) override { ++exits; }
                void filesDropped (const juce::StringArray& f, int, int) override
                {
                    ++drops;
                    files = f;
                }
                void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff303038)); }
            };
            struct Host final : juce::Component
            {
                OwnTarget own;
                platform::NativeEmbed embed;
                Host()
                {
                    addAndMakeVisible (own);
                    addAndMakeVisible (embed);
                }
                void resized() override
                {
                    own.setBounds (0, 0, 400, getHeight());
                    embed.setBounds (400, 0, getWidth() - 400, getHeight());
                }
            } host;
            host.setSize (800, 300);
            juce::DocumentWindow window ("batch334sv #334", juce::Colours::black, 0);
            window.setUsingNativeTitleBar (true);
            window.setContentNonOwned (&host, true);
            window.setTopLeftPosition (60, 60);
            window.setVisible (true);
            settle (400);
            for (int k = 0; k < 50 && ! host.embed.create(); ++k)
                settle (20);
            auto* peer = window.getPeer();
            const auto handle = peer != nullptr ? (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle() : 0ul;
            // (round 190yv: a component's screen point times the global scale is the Displays' logical point: LYNX_UI_SCALE=200, the
            // Linux WM leg without xsettingsd, ran these checks with a global scale of 2 and their pointer at half the place)
            const auto physical = [] (juce::Point<int> g) { return juce::Desktop::getInstance().getDisplays().logicalToPhysical ((g.toFloat() * juce::Desktop::getInstance().getGlobalScaleFactor()).roundToInt()); };
            const auto scale = peer != nullptr ? peer->getPlatformScaleFactor() * (double) window.getDesktopScaleFactor() : 1.0; // (round 190yv: X pixels per point)
            const auto embedSize = host.embed.getLocalBounds();
            xdndtest::DropTarget plugin;
            const auto made = host.embed.isCreated()
                              && plugin.start (host.embed.x11Window(), 0, 0, (int) std::lround (embedSize.getWidth() * scale), (int) std::lround (embedSize.getHeight() * scale),
                                               xdndtest::TargetStyle::juce);
            settle (400);
            check ("334 the plugin's window is inside LYNX's (NativeEmbed)", made && handle != 0, made ? juce::String() : "no display or embed");

            // a path from LYNX's own area into the plugin's, or out of it
            const auto path = [&] (bool intoPlugin) {
                std::vector<xdndtest::Step> steps;
                const auto ownPoint = physical (host.own.localPointToGlobal (juce::Point<int> (200, 150)));
                const auto plugPoint = physical (host.embed.localPointToGlobal (juce::Point<int> (200, 150)));
                const auto a = intoPlugin ? ownPoint : plugPoint, b = intoPlugin ? plugPoint : ownPoint;
                for (int i = 0; i <= 24; ++i)
                    steps.push_back ({ a.x + (b.x - a.x) * i / 24, a.y + (b.y - a.y) * i / 24, i == 0 || i == 24 ? 300 : 16 });
                return steps;
            };
            const auto runDrag = [&] (const std::vector<xdndtest::Step>& steps, xdndtest::Style style, bool drop) {
                std::atomic<bool> done { false };
                xdndtest::PathResult r;
                std::thread source ([&] {
                    r = xdndtest::runPath (handle, steps, uri, style, style == xdndtest::Style::gtk || style == xdndtest::Style::qt ? 0 : 20, drop);
                    done = true;
                });
                const auto end = juce::Time::getMillisecondCounter() + 20000u;
                while (! done.load() && juce::Time::getMillisecondCounter() < end)
                    settle (4);
                source.join();
                settle (200);
                return r;
            };
            const auto describe = [] (const xdndtest::PathResult& r, const xdndtest::TargetLog& t) {
                return "source: statuses " + juce::String (r.statusesFromTarget) + " (accepted " + juce::String (r.acceptedFromTarget) + "), finished "
                       + juce::String (r.finishedFromTarget) + " (flags " + juce::String (r.finishedFlags) + "), replies naming another window "
                       + juce::String (r.repliesFromOthers) + " | plugin: enter " + juce::String (t.enters) + " v" + juce::String (t.version) + ", positions "
                       + juce::String (t.positions) + ", leave " + juce::String (t.leaves) + ", drop " + juce::String (t.drops) + ", type list "
                       + (t.typeListRead ? "read" : "not read") + ", requests " + juce::String (t.requests) + " (answered " + juce::String (t.answers)
                       + "), files \"" + juce::String (t.files).trim() + "\"" + (r.error.empty() ? juce::String() : ", " + juce::String (r.error));
            };

            if (made)
            {
                struct Mode
                {
                    const char* name;
                    xdndtest::Style source;
                    xdndtest::TargetStyle target;
                };
                for (const auto& mode : { Mode { "GTK file manager -> JUCE plugin", xdndtest::Style::gtk, xdndtest::TargetStyle::juce },
                                          Mode { "Qt file manager -> JUCE plugin", xdndtest::Style::qt, xdndtest::TargetStyle::juce },
                                          Mode { "GTK file manager -> GTK plugin", xdndtest::Style::gtk, xdndtest::TargetStyle::gtk },
                                          Mode { "Qt file manager -> GTK plugin", xdndtest::Style::qt, xdndtest::TargetStyle::gtk },
                                          Mode { "Wayland file manager (XWayland) -> JUCE plugin", xdndtest::Style::xwayland, xdndtest::TargetStyle::juce },
                                          Mode { "Wayland file manager (XWayland) -> GTK plugin", xdndtest::Style::xwayland, xdndtest::TargetStyle::gtk } })
                {
                    plugin.stop();
                    plugin.start (host.embed.x11Window(), 0, 0, (int) std::lround (embedSize.getWidth() * scale), (int) std::lround (embedSize.getHeight() * scale), mode.target);
                    settle (300);
                    host.own.moves = host.own.exits = host.own.drops = 0;
                    const auto r = runDrag (path (true), mode.source, true);
                    const auto t = plugin.log();
                    const auto got = juce::String (t.files).contains ("kick%20334.wav") || juce::String (t.files).contains ("kick 334.wav");
                    check (juce::String ("334 ") + mode.name + ": the drop lands in the plugin, which got the file",
                           r.ran && t.enters == 1 && t.drops == 1 && got && t.typeListRead && host.own.drops == 0, describe (r, t));
                    check (juce::String ("334 ") + mode.name + ": the file manager hears the plugin through LYNX's window",
                           r.acceptedFromTarget > 0 && r.finishedFromTarget == 1 && (r.finishedFlags & 1) == 1 && r.repliesFromOthers == 0, describe (r, t));
                    check (juce::String ("334 ") + mode.name + ": LYNX's own drop target had the drag first, then let it go",
                           host.own.moves > 0 && host.own.exits > 0, "moves " + juce::String (host.own.moves) + ", exits " + juce::String (host.own.exits));
                    check (juce::String ("334 ") + mode.name + ": the relay ends with the drop", juce::lynxXdndRelayTargetForTest() == 0);
                }
                // out of the plugin into LYNX's own area: the plugin gets a leave, LYNX the drop
                {
                    plugin.reset();
                    host.own.moves = host.own.exits = host.own.drops = 0;
                    host.own.files.clear();
                    const auto r = runDrag (path (false), xdndtest::Style::gtk, true);
                    const auto t = plugin.log();
                    check ("334 out of the plugin: it gets XdndLeave, LYNX's own target the drop",
                           t.enters == 1 && t.leaves == 1 && t.drops == 0 && host.own.drops == 1 && host.own.files.size() == 1
                               && host.own.files[0].endsWith ("kick 334.wav") && r.finishedFromTarget == 1,
                           describe (r, t) + " | LYNX: drops " + juce::String (host.own.drops) + " " + host.own.files.joinIntoString (","));
                }
                // a drag that leaves over the plugin (cancelled): the plugin gets the leave
                {
                    plugin.reset();
                    host.own.drops = 0;
                    const auto r = runDrag (path (true), xdndtest::Style::qt, false);
                    const auto t = plugin.log();
                    check ("334 cancelled over the plugin: it gets XdndLeave, nothing is dropped",
                           t.enters == 1 && t.leaves == 1 && t.drops == 0 && host.own.drops == 0 && r.finished == 0 && juce::lynxXdndRelayTargetForTest() == 0,
                           describe (r, t));
                }
                // what the relay changes: without it, the plugin hears nothing and LYNX's window takes the drop
                {
                    plugin.reset();
                    host.own.drops = 0;
                    juce::lynxXdndRelayOn = false;
                    const auto r = runDrag (path (true), xdndtest::Style::gtk, true);
                    juce::lynxXdndRelayOn = true;
                    const auto t = plugin.log();
                    check ("334 without the relay (JUCE as before): the plugin hears nothing", t.enters == 0 && t.drops == 0, describe (r, t));
                    log << "info 334 without the relay: LYNX's own target took the drop " << host.own.drops << " time(s)\n";
                }
            }
            plugin.stop();
            window.setVisible (false);
            window.clearContentComponent();
            settle (100);

            // dragging a file OUT of LYNX still works (the relay is the drop target's side only): a JUCE external file drag
            // from a LYNX window to another application's XdndAware window (a GTK-style target, top-level), the pointer moved
            // and the button pressed and released through XTest
            {
                auto* xtst = dlopen ("libXtst.so.6", RTLD_NOW);
                auto* x11 = dlopen ("libX11.so.6", RTLD_NOW);
                using FakeMotion = int (*) (void*, int, int, int, unsigned long);
                using FakeButton = int (*) (void*, unsigned int, int, unsigned long);
                auto motion = xtst != nullptr ? (FakeMotion) dlsym (xtst, "XTestFakeMotionEvent") : nullptr;
                auto button = xtst != nullptr ? (FakeButton) dlsym (xtst, "XTestFakeButtonEvent") : nullptr;
                auto open = x11 != nullptr ? (void* (*) (const char*)) dlsym (x11, "XOpenDisplay") : nullptr;
                auto close = x11 != nullptr ? (int (*) (void*)) dlsym (x11, "XCloseDisplay") : nullptr;
                auto flush = x11 != nullptr ? (int (*) (void*)) dlsym (x11, "XFlush") : nullptr;
                auto* xd = open != nullptr ? open (nullptr) : nullptr;
                if (xd == nullptr || motion == nullptr || button == nullptr || flush == nullptr)
                    log << "info 334 drag-out: no XTest here, skipped\n";
                else
                {
                    struct DragSource final : juce::Component
                    {
                        juce::String file;
                        bool started = false, finished = false;
                        void mouseDown (const juce::MouseEvent&) override
                        {
                            started = juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file }, false, this, [this] { finished = true; });
                        }
                        void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff404858)); }
                    } dragSource;
                    dragSource.file = wav.getFullPathName();
                    juce::DocumentWindow out ("batch334sv drag out", juce::Colours::black, 0);
                    out.setUsingNativeTitleBar (true);
                    dragSource.setSize (300, 200);
                    out.setContentNonOwned (&dragSource, true);
                    out.setTopLeftPosition (60, 500);
                    out.setVisible (true);
                    xdndtest::DropTarget other;
                    const auto targetOk = other.start (0, 1100, 500, 300, 200, xdndtest::TargetStyle::gtk);
                    settle (500);
                    const auto from = physical (dragSource.localPointToGlobal (juce::Point<int> (150, 100)));
                    motion (xd, -1, from.x, from.y, 0);
                    flush (xd);
                    settle (100);
                    button (xd, 1, 1, 0);
                    flush (xd);
                    settle (200);
                    for (int i = 1; i <= 20; ++i)
                    {
                        motion (xd, -1, from.x + (1250 - from.x) * i / 20, from.y + (600 - from.y) * i / 20, 0);
                        flush (xd);
                        settle (30);
                    }
                    settle (300);
                    button (xd, 1, 0, 0);
                    flush (xd);
                    const auto end = juce::Time::getMillisecondCounter() + 3000u;
                    while (other.log().finishedSent == 0 && juce::Time::getMillisecondCounter() < end)
                        settle (20);
                    settle (200);
                    const auto t = other.log();
                    check ("334 dragging a file out of LYNX to another application still works", targetOk && dragSource.started && t.enters >= 1 && t.drops == 1
                                                                                                && (juce::String (t.files).contains ("kick%20334.wav") || juce::String (t.files).contains ("kick 334.wav")),
                           "started " + juce::String (dragSource.started ? 1 : 0) + ", enter " + juce::String (t.enters) + ", positions " + juce::String (t.positions)
                               + ", drop " + juce::String (t.drops) + ", files \"" + juce::String (t.files).trim() + "\"");
                    other.stop();
                    out.setVisible (false);
                    out.clearContentComponent();
                    close (xd);
                }
            }
        }
#endif
        root.deleteRecursively();
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
