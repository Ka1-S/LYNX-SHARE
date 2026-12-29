    // Round 192b (0.1.36: every control follows the mouse, our own tests hide nothing). Included in the app class of Main.cpp;
    // --selftest "round192b" and --round192btest <report>. Leaves no window behind.
    //  A. the demo's drag (ui.drag) paints nothing by itself: a window it does not touch is not painted while it runs (it
    //     painted every LYNX window at each step, so a knob that only moved at the release looked right in every check).
    //  B. the Mixer's stereo separation knob follows its automation while the song plays, as the volume and pan do.
    //  C. a press on a Playlist header's volume bar shows the level it sets, at the press.
    //  D. the Clip-launch browser's search finds plugins in its plugin categories (Discord 12-23: always "No Results").
    //  E. a sample opened from the Browser into a new channel is read off the message thread: the channel at once, its sound
    //     when the file is read; one undo step.
    //     Also: opened twice while it is read, undone and redone meanwhile, another project meanwhile, a save meanwhile, its
    //     clip rendered meanwhile, a file that can't be decoded.
    //  F. an FPC without a sample says so in its window, and stops saying it once a pad has one.
    //  G. (Linux) a drag out of LYNX finds the other program's window under the pointer, at any UI scale of LYNX.
    //  I. a part of an instrument's page painted alone (what a turned knob asks for) is the same picture as in the whole page.
    //  J. a level moved in one window is followed by the others (Playlist headers, mixer rows, Simple, Clip-launch) while the
    //     mouse is still down; an automation clip's MIN / MAX too.
    //  K. (Linux) a page's base picture is made and checked by the message loop, not inside the page's second paint, and the
    //     page looks the same with it (src/BasePictures192bCheck.inc).
    //  M. what a native plugin writes on a button is inside the button. (L, a line of its own: a lit button's text has 4.5:1.)
    //  N. Toxic Biohazard's emblem lies over no knob.
    //  O. the switch LYNX_DIALOG_OWNER=0 (untied file dialogs, for a comparison) counts in a test only.
    //  H. Linux with LYNX_DOCKED_PLUGINS=1, with the X server's mouse (XTEST): LYNX Tune docked in the main window of a
    //     1080p screen at 125 and 150 % lies inside the desktop, follows the mouse by its title bar, is made smaller and larger
    //     by its corner, and opens as a window of its own with "Detach new plugin windows".
    juce::String round192bCheck (juce::String& log, const juce::String& shots = {}) // `shots`: a folder for the pictures
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (check);
        log << "skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        auto* lookBefore = &juce::LookAndFeel::getDefaultLookAndFeel();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopeGuard lookBack { [lookBefore] { juce::LookAndFeel::setDefaultLookAndFeel (lookBefore); } };
        const juce::ScopedValueSetter<bool> showing (ui::showingForShots(), true);
        const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
        const auto pump = [] (AudioEngine& e, int ms, bool held = false) {
            std::optional<SlowHost191p::HeldButton> button;
            if (held)
                button.emplace();
            for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
            {
                e.dispatchPendingMessages();
                for (int i = 0; i < 256; ++i)
                {
                    if (button)
                        button->hold(); // (LYNX asks now and then whether the button is still down)
                    if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
                        break;
                }
                juce::Thread::sleep (3);
            }
        };

        // the window with everything painted anew, the parts that keep a picture of their own (the Playlist, the Mixer's
        // meters) too: Screen::whole() leaves those as they are
        const std::function<void (juce::Component&)> repaintTree = [&repaintTree] (juce::Component& c) {
            c.repaint();
            for (auto* child : c.getChildren())
                repaintTree (*child);
        };
        const auto anew = [&repaintTree] (SlowHost191p::Screen& screen) {
            repaintTree (screen.kept);
            return screen.shown();
        };

       #if JUCE_LINUX
        struct // the X server's mouse
        {
            void* display = nullptr;
            int (*motion) (void*, int, int, int, unsigned long) = nullptr;
            int (*button) (void*, unsigned int, int, unsigned long) = nullptr;
            int (*flush) (void*) = nullptr;
        } mouse;
        if (auto *x11 = dlopen ("libX11.so.6", RTLD_NOW), *xtst = dlopen ("libXtst.so.6", RTLD_NOW); x11 != nullptr && xtst != nullptr)
        {
            const auto openDisplay = (void* (*) (const char*)) dlsym (x11, "XOpenDisplay");
            mouse.flush = (int (*) (void*)) dlsym (x11, "XFlush");
            mouse.motion = (int (*) (void*, int, int, int, unsigned long)) dlsym (xtst, "XTestFakeMotionEvent");
            mouse.button = (int (*) (void*, unsigned int, int, unsigned long)) dlsym (xtst, "XTestFakeButtonEvent");
            if (openDisplay != nullptr && mouse.flush != nullptr && mouse.motion != nullptr && mouse.button != nullptr)
                mouse.display = openDisplay (nullptr);
        }
       #endif

        // ---- A: ui.drag
        {
            const auto demoWas = demo::active();
            demo::setActive (true);
            const juce::ScopeGuard demoBack { [demoWas] { demo::setActive (demoWas); } };
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1200, 800);
            ui.addToDesktop (0);
            ui.setTopLeftPosition (0, 0);
            ui.setVisible (true);
            ui.selectTabForSnapshot (3);
            pump (engine, 200);
            struct Spy final : juce::Component
            {
                int paints = 0;
                void paint (juce::Graphics& g) override
                {
                    ++paints;
                    g.fillAll (juce::Colours::black);
                }
            } spy;
            spy.setBounds (4, 4, 60, 40); // (over the main window's corner: GitHub's Windows screen ends above the window's lower edge)
            spy.setAlwaysOnTop (true);
            spy.addToDesktop (juce::ComponentPeer::windowIsTemporary);
            spy.setVisible (true);
            pump (engine, 300);
            spy.paints = 0;
            spy.repaint();
            pump (engine, 100);
            check ("A the watched window is painted when it asks", spy.paints >= 1, juce::String (spy.paints));
            spy.paints = 0;
            const auto before = engine.getSong().mixer[1].volume;
            juce::String failed;
            try
            {
                ui.handleDemoOp ("ui.drag", juce::JSON::parse (R"({"from":{"target":"mixer.strips","cell":{"row":4,"column":1}},"to":{"target":"mixer.strips","cell":{"row":4,"column":1},"dy":60},"seconds":0.5})"));
            }
            catch (const std::exception& e)
            {
                failed = e.what();
            }
            pump (engine, 900);
            const auto after = engine.getSong().mixer[1].volume;
            check ("A ui.drag moves the fader", failed.isEmpty() && after != before, failed + juce::String (before, 3) + " -> " + juce::String (after, 3));
            check ("A ui.drag paints no window by itself", spy.paints <= 2, juce::String (spy.paints) + " paints of a window it does not touch");
            juce::ModifierKeys::currentModifiers = {};
            spy.removeFromDesktop();
            ui.removeFromDesktop();
        }

        // ---- B: the stereo separation knob's automation
        {
            constexpr int block = 512;
            SlowHost191p::Device device (block);
            AudioEngine engine (true, -1, false, true);
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.playlist.clear();
            while (song.mixer.size() < 4)
                song.mixer.emplace_back();
            for (const auto kind : { AutomationTargetKind::mixerStereo, AutomationTargetKind::mixerPan })
            {
                Automation a;
                a.name = "Ramp";
                a.target = { kind, 2, 0, 0 };
                a.points = { { 0, 0.1f, 0.0f }, { 8 * ppq, 0.9f, 0.0f } };
                Clip c;
                c.kind = ClipKind::automation;
                c.automation = (int) song.automations.size();
                c.track = c.automation;
                c.length = 8 * ppq;
                song.automations.push_back (a);
                song.playlist.push_back (c);
            }
            engine.setSong (std::move (song));
            auto& callback = engine.deviceCallback();
            callback.audioDeviceAboutToStart (&device);
            {
                std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
                float* outs[] = { l.data(), r.data() };
                const juce::AudioIODeviceCallbackContext context;
                MixerComponent mixer (engine);
                SlowHost191p::Screen screen (mixer, { 0, 0, 700, 560 });
                auto& strips = mixer.getStripsForSnapshot();
                // (a layout with the separation knob on each strip; shared by every Mixer, so given back: a later check of the
                // self-test found its strips outside its picture)
                const juce::ScopeGuard layoutBack { [&strips, was = MixerStrips::layout] { strips.setLayout (was); } };
                strips.setLayout (mixerlayout::Layout::extraLarge);
                pump (engine, 100);
                engine.play();
                const auto run = [&] (int blocks) {
                    for (int k = 0; k < blocks; ++k)
                    {
                        callback.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
                        if (k % 8 == 0)
                            pump (engine, 4);
                    }
                    pump (engine, 200);
                };
                run (10);
                const auto first = screen.shown();
                run (200);
                const auto second = screen.shown(), right = anew (screen);
                for (const auto& [name, area] : { std::pair<const char*, juce::Rectangle<int>> { "pan", strips.panAreaForSnapshot (2) },
                                                  std::pair<const char*, juce::Rectangle<int>> { "stereo separation", strips.stereoAreaForSnapshot (2) } })
                {
                    const auto moved = screen.different (first, second, strips, area), stale = screen.different (second, right, strips, area);
                    check (juce::String ("B the Mixer's ") + name + " knob follows its automation", moved > 10 && stale == 0,
                           juce::String (moved) + " pixels moved, " + juce::String (stale) + " not painted yet, area " + area.toString());
                }
                engine.stop();
            }
            callback.audioDeviceStopped();
        }

        // ---- C: the Playlist header's volume bar
        {
            auto& header = trackheader::current();
            const auto headerWas = header;
            const juce::ScopeGuard headerBack { [&header, headerWas] { header = headerWas; } };
            header.volumeKnob = false;
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.linkTracksToMixer = true;
            song.playlistTracks.resize (6);
            while (song.mixer.size() < 6)
                song.mixer.emplace_back();
            for (int t = 0; t < 4; ++t)
            {
                song.playlistTracks[(std::size_t) t].mode = PlaylistTrackMode::audio;
                song.playlistTracks[(std::size_t) t].mixerTrack = t + 1;
                song.playlistTracks[(std::size_t) t].height = 80;
                song.mixer[(std::size_t) t + 1].volume = 0.9f;
            }
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
           #if JUCE_LINUX
            if (nativechild::dockingEnabled() && mouse.display != nullptr) // (the Playlist is a native window in the main window)
            {
                MainComponent ui (engine, false);
                ui.setSize (1200, 800);
                ui.setTopLeftPosition (20, 20);
                ui.addToDesktop (0);
                ui.setVisible (true);
                ui.selectTabForSnapshot (2);
                auto& docked = ui.getPlaylistForSnapshot();
                docked.trackHeaderLayoutChanged();
                pump (engine, 500);
                const auto bar = docked.headerPartForSnapshot (1, 2);
                const auto at = juce::Desktop::getInstance().getDisplays().logicalToPhysical (docked.localPointToGlobal (juce::Point<int> (bar.getX() + bar.getWidth() / 4, bar.getCentreY()).toFloat())).roundToInt();
                mouse.motion (mouse.display, -1, at.x, at.y, 0);
                mouse.flush (mouse.display);
                pump (engine, 150);
                mouse.button (mouse.display, 1, 1, 0);
                mouse.flush (mouse.display);
                pump (engine, 150);
                const auto level = engine.getSong().mixer[2].volume;
                mouse.button (mouse.display, 1, 0, 0);
                mouse.flush (mouse.display);
                pump (engine, 150);
                check ("C docked: a press of the mouse on the bar sets the level there", std::abs (level - 0.25f) < 0.06f, juce::String (level, 3));
                engine.editSong ([] (Song& so) { so.mixer[2].volume = 0.9f; }, false);
                engine.dispatchPendingMessages();
            }
           #endif
            PlaylistComponent playlist (engine); // (alone: docked it would have a native window, which `Screen` does not see)
            playlist.setSize (1200, 600);
            SlowHost191p::Screen screen (playlist, { 0, 0, 1200, 600 });
            playlist.refreshViewOptions();
            playlist.trackHeaderLayoutChanged();
            pump (engine, 300);
            const auto bar = playlist.headerPartForSnapshot (1, 2);
            check ("C the header has its volume bar", bar.getWidth() > 20, bar.toString());
            if (auto* peer = playlist.getPeer(); peer != nullptr && bar.getWidth() > 20)
            {
                const auto send = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                    auto& window = peer->getComponent();
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, window.getLocalPoint (&playlist, p).toFloat() * window.getDesktopScaleFactor(), mods,
                                            juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
                };
                const juce::Point<int> at (bar.getX() + bar.getWidth() / 4, bar.getCentreY());
                send (at, {});
                pump (engine, 200);
                const auto before = screen.shown();
                send (at, left);
                pump (engine, 150, true);
                const auto pressed = screen.shown(), right = anew (screen);
                const auto level = engine.getSong().mixer[2].volume;
                const auto moved = screen.different (before, right, playlist, bar), stale = screen.different (pressed, right, playlist, bar);
                check ("C a press on the bar sets the level there", std::abs (level - 0.25f) < 0.06f, juce::String (level, 3));
                check ("C ... and the bar shows it at the press", moved > 10 && stale == 0,
                       juce::String (moved) + " pixels to change, " + juce::String (stale) + " of them not painted yet");
                send (at, {});
                juce::ModifierKeys::currentModifiers = {};
                pump (engine, 60);
            }
        }
        // ---- J: a level moved in one window is followed by the others while the mouse is still down
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.linkTracksToMixer = true;
            song.playlistTracks.resize (6);
            while (song.mixer.size() < 6)
                song.mixer.emplace_back();
            for (int t = 0; t < 4; ++t)
            {
                song.playlistTracks[(std::size_t) t].mode = PlaylistTrackMode::audio;
                song.playlistTracks[(std::size_t) t].mixerTrack = t + 1;
                song.playlistTracks[(std::size_t) t].height = 80;
            }
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            const auto rowsBefore = mixerrows::shown;
            const juce::ScopeGuard rowsBack { [rowsBefore] { mixerrows::shown = rowsBefore; } };
            const auto follows = [&] (const juce::String& name, SlowHost191p::Screen& screen, bool rows, bool ranges = false) {
                const auto before = anew (screen);
                const auto published = engine.getPublishCount();
                // (as the Mixer's fader and pan knob do at each mouse move: only levels, no change of the song until the release)
                for (int i = 1; i <= 5; ++i)
                {
                    engine.editLevels ([i, master = rows, ranges] (Song& so) {
                        if (ranges) // (the Channel rack's MIN knob of an automation clip)
                        {
                            so.automations.back().rangeMin = 0.1f * (float) i;
                            return;
                        }
                        so.mixer[master ? 0 : 1].volume = 0.8f - 0.1f * (float) i;
                        if (! master)
                            so.mixer[2].pan = -0.15f * (float) i;
                    });
                    pump (engine, 30, true);
                }
                pump (engine, 150, true);
                // (a publish paints everything: then the lines below would say nothing)
                check ("J " + name + ": nothing is published during the drag", engine.getPublishCount() == published, juce::String ((juce::int64) (engine.getPublishCount() - published)));
                const auto shown = screen.shown(), right = anew (screen), again = anew (screen);
                const auto moved = screen.different (before, right, screen.kept, screen.kept.getLocalBounds()), own = screen.different (right, again, screen.kept, screen.kept.getLocalBounds()),
                           stale = screen.different (shown, right, screen.kept, screen.kept.getLocalBounds());
                check ("J " + name + " follow a level dragged elsewhere", moved > 30 && stale <= own + 8,
                       juce::String (moved) + " pixels to change, " + juce::String (stale) + " of them not painted yet");
                if (shots.isNotEmpty() && stale > own + 8)
                    for (const auto& [image, which] : { std::pair<juce::Image, const char*> { shown, "shown" }, { right, "right" } })
                        if (auto out = juce::File (shots).getChildFile (juce::File::createLegalFileName ("J " + name) + "-" + which + ".png").createOutputStream())
                            juce::PNGImageFormat().writeImageToStream (image, *out);
                juce::ModifierKeys::currentModifiers = {};
                engine.editSong ([] (Song& so) { so.mixer[0].volume = so.mixer[1].volume = 0.8f; so.mixer[2].pan = 0.0f; }, false);
                pump (engine, 300);
            };
            {
                PlaylistComponent playlist (engine);
                playlist.setSize (1400, 700);
                SlowHost191p::Screen screen (playlist, { 0, 0, 1400, 700 });
                for (const auto rows : { false, true })
                {
                    mixerrows::shown = rows;
                    playlist.trackHeaderLayoutChanged();
                    playlist.refreshViewOptions();
                    pump (engine, 500);
                    if (auto* view = playlist.getMixerRowsForSnapshot(); rows) // (the Master and the returns)
                        check ("J the Master's row shows", view != nullptr && view->isVisible() && ! view->insertsShown().empty() && view->insertsShown().front() == 0);
                    follows (rows ? "the mixer rows under the tracks" : "the track headers", screen, rows);
                }
                engine.editSong ([] (Song& so) {
                    Automation a;
                    a.name = "Ramp";
                    a.target = { AutomationTargetKind::mixerVolume, 1, 0, 0 };
                    AutomationPoint from, to;
                    from.tick = 0;
                    from.value = 0.0f;
                    to.tick = 16 * ppq;
                    to.value = 1.0f;
                    a.points = { from, to };
                    so.automations.push_back (a);
                    Clip clip;
                    clip.kind = ClipKind::automation;
                    clip.automation = (int) so.automations.size() - 1;
                    clip.track = 5;
                    clip.length = 16 * ppq;
                    so.playlist.push_back (clip);
                });
                pump (engine, 400);
                follows ("the Playlist's automation clip", screen, false, true);
                engine.editSong ([] (Song& so) {
                    so.playlist.pop_back();
                    so.automations.pop_back();
                });
                pump (engine, 200);
                mixerrows::shown = false;
            }
            if (nativechild::dockingEnabled()) // (its panels are native windows, which `Screen` does not see; the same code paints them)
                log << "J skipped for the main window's layouts: the panels are docked here\n";
            else
            {
                MainComponent ui (engine, false);
                ui.setSize (1400, 850);
                SlowHost191p::Screen screen (ui, { 0, 0, 1400, 850 });
                for (const auto& [name, style, rows] : { std::tuple<const char*, layoutstyle::Style, bool> { "the main window's track headers", layoutstyle::Style::pattern, false },
                                                         { "the main window's mixer rows", layoutstyle::Style::pattern, true }, { "the Simple layout", layoutstyle::Style::simple, false },
                                                         { "the Clip-launch layout", layoutstyle::Style::clipLaunch, false } })
                {
                    ui.setLayoutStyle (style);
                    mixerrows::shown = rows;
                    ui.selectTabForSnapshot (2);
                    ui.getPlaylistForSnapshot().trackHeaderLayoutChanged();
                    ui.getPlaylistForSnapshot().refreshViewOptions();
                    pump (engine, 500);
                    follows (name, screen, rows);
                }
                ui.setLayoutStyle (layoutstyle::Style::pattern);
            }
        }
        // ---- D: the search in Live's plugin categories
        {
            AudioEngine engine (false);
            BrowserComponent browser (engine);
            browser.setSize (320, 600);
            browser.setLiveLayoutForCheck (true);
            const auto labels = [&] (browserplaces::Category category, const juce::String& text) {
                browserplaces::Entry entry;
                entry.category = category;
                browser.showLiveEntry (entry);
                // (typed into the box itself: its change starts the search, as the keyboard's does)
                std::function<juce::TextEditor* (juce::Component&)> box = [&box] (juce::Component& c) -> juce::TextEditor* {
                    for (auto* child : c.getChildren())
                    {
                        if (auto* t = dynamic_cast<juce::TextEditor*> (child); t != nullptr && t->isVisible())
                            return t;
                        if (auto* t = box (*child))
                            return t;
                    }
                    return nullptr;
                };
                if (auto* field = box (browser))
                    field->setText (text, true);
                pump (engine, 600);
                return browser.resultLabelsForCheck();
            };
            const auto search = [&] (browserplaces::Category category, const juce::String& name, const juce::String& plugin) {
                const auto found = labels (category, plugin.toLowerCase());
                check ("D the search in " + name + " finds " + plugin, found.contains (plugin), found.joinIntoString (", ").substring (0, 200));
            };
            // (LYNX's own plugins: there with and without FL Studio)
            for (const auto& e : quickpick::generatorEntries (engine))
                if (e.folder == 0)
                {
                    search (browserplaces::Category::instruments, "Instruments", e.label);
                    break;
                }
            for (const auto& e : quickpick::effectEntries (engine))
                if (e.folder == 0)
                {
                    search (browserplaces::Category::audioEffects, "Audio Effects", e.label);
                    break;
                }
            const auto none = labels (browserplaces::Category::plugIns, "no plugin is called this");
            check ("D a search without a match finds nothing", none.isEmpty(), none.joinIntoString (", ").substring (0, 200));
            // (the plugins installed on this computer: one of them, when there is one)
            const auto entries = quickpick::effectEntries (engine);
            if (const auto it = std::find_if (entries.begin(), entries.end(), [] (const auto& e) { return e.folder == 3; }); it != entries.end())
                check ("D the search in Plug-Ins finds " + it->label, ! labels (browserplaces::Category::plugIns, it->label).isEmpty());
            else
                log << "D no plugin installed here: Plug-Ins itself not searched for one\n";
        }

        // ---- E: a sample opened from the Browser
        {
            const juce::TemporaryFile file (".wav");
            {
                juce::AudioBuffer<float> tone (1, 48000);
                for (int i = 0; i < tone.getNumSamples(); ++i)
                    tone.setSample (0, i, 0.5f * std::sin ((float) i * 0.05f));
                auto stream = file.getFile().createOutputStream();
                std::unique_ptr<juce::AudioFormatWriter> writer (juce::WavAudioFormat().createWriterFor (stream.get(), 48000.0, 1, 16, {}, 0));
                if (writer != nullptr)
                {
                    stream.release();
                    writer->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
                }
            }
            AudioEngine engine (false);
            engine.setSong (Song::makeDefault());
            engine.dispatchPendingMessages();
            BrowserComponent browser (engine);
            const auto path = file.getFile().getFullPathName();
            const auto channels = engine.getSong().channels.size();
            AudioEngine::laterReadDelayMsForTest.store (700);
            const auto start = juce::Time::getMillisecondCounter();
            browser.openFileForCheck (file.getFile());
            const auto took = (int) (juce::Time::getMillisecondCounter() - start);
            const auto& song = engine.getSong();
            check ("E the channel is there at once, the file not read yet", took < 400 && song.channels.size() == channels + 1
                                                                               && song.channels.back().samplePath == path.toStdString() && engine.lazySamplesLeft() == 1,
                   juce::String (took) + " ms, " + juce::String (engine.lazySamplesLeft()) + " to read");
            for (int i = 0; i < 100 && engine.lazySamplesLeft() > 0; ++i)
                pump (engine, 50);
            AudioEngine::laterReadDelayMsForTest.store (0);
            check ("E the channel plays the file once it is read", engine.lazySamplesLeft() == 0 && engine.getSampleLibrary().findLoaded (path) != nullptr);
            engine.undo();
            engine.dispatchPendingMessages();
            check ("E one undo takes the channel away", engine.getSong().channels.size() == channels, juce::String ((int) engine.getSong().channels.size()));

            // what can happen while the file is read (each with a file of its own: the one before may still be held)
            const juce::ScopeGuard noDelay { [] { AudioEngine::laterReadDelayMsForTest.store (0); } };
            const auto settle = [&] {
                for (int i = 0; i < 100 && engine.lazySamplesLeft() > 0; ++i)
                    pump (engine, 50);
                pump (engine, 100);
            };
            const auto copyOf = [&file] (const juce::TemporaryFile& to) { return file.getFile().copyFileTo (to.getFile()); };
            const auto loaded = [&engine] (const juce::TemporaryFile& f) { return engine.getSampleLibrary().findLoaded (f.getFile().getFullPathName()) != nullptr; };
            const juce::TemporaryFile twice (".wav"), undone (".wav"), saved (".wav"), rendered (".wav"), other (".wav"), text (".wav"), project (".lynx");
            check ("E the files for what follows", copyOf (twice) && copyOf (undone) && copyOf (saved) && copyOf (rendered) && copyOf (other)
                                                       && text.getFile().replaceWithText ("this is no sound"));

            AudioEngine::laterReadDelayMsForTest.store (400);
            browser.openFileForCheck (twice.getFile());
            browser.openFileForCheck (twice.getFile());
            settle();
            check ("E opened twice while it is read: two channels, both with it", engine.getSong().channels.size() == channels + 2 && engine.lazySamplesLeft() == 0 && loaded (twice),
                   juce::String ((int) engine.getSong().channels.size()) + " channels");
            engine.undo();
            engine.undo();

            browser.openFileForCheck (undone.getFile());
            engine.undo();
            check ("E undone while it is read", engine.getSong().channels.size() == channels);
            engine.redo();
            check ("E ... and redone: the channel is back", engine.getSong().channels.size() == channels + 1);
            settle();
            check ("E ... and it has its sample", engine.lazySamplesLeft() == 0 && loaded (undone));
            engine.undo();

            browser.openFileForCheck (saved.getFile());
            juce::String error;
            const auto wrote = ProjectFile::save (engine.getSong(), project.getFile(), error);
            const auto back = ProjectFile::load (project.getFile(), error);
            check ("E a save made while it is read has the channel and its file",
                   engine.lazySamplesLeft() == 1 && wrote && back && back->channels.size() == channels + 1
                       && back->channels.back().samplePath == saved.getFile().getFullPathName().toStdString(), error);
            settle();
            engine.undo();

            browser.openFileForCheck (rendered.getFile());
            engine.editSong ([] (Song& s) {
                s.channels.back().instrument = InstrumentKind::audioClip;
                Clip c;
                c.kind = ClipKind::audio;
                c.channel = (int) s.channels.size() - 1;
                c.length = 4 * ppq;
                s.playlist.clear();
                s.playlist.push_back (c);
            });
            const auto early = engine.lazySamplesLeft() == 1;
            const auto audio = engine.renderClipAudio (0);
            const auto peak = audio.left.empty() ? 0.0f : *std::max_element (audio.left.begin(), audio.left.end());
            check ("E its clip rendered while it is read is not silent", early && peak > 0.05f, juce::String (peak, 3));
            settle();
            engine.undo();
            engine.undo();

            // another project meanwhile: nothing of the first arrives in it, and a file it still waits for stays waited for
            browser.openFileForCheck (other.getFile());
            engine.setSong (Song::makeDefault());
            check ("E another project: nothing left to read", engine.lazySamplesLeft() == 0);
            pump (engine, 900);
            check ("E another project: its channels are its own", engine.getSong().channels.size() == Song::makeDefault().channels.size());
            browser.openFileForCheck (text.getFile());
            engine.setSong (Song::makeDefault());
            pump (engine, 200);
            AudioEngine::laterReadDelayMsForTest.store (900);
            browser.openFileForCheck (text.getFile()); // (the first read of it, for the project before, ends meanwhile)
            pump (engine, 600);
            check ("E a failed read of the project before leaves this one's list alone", engine.lazySamplesLeft() == 1, juce::String (engine.lazySamplesLeft()));
            for (int i = 0; i < 60 && engine.lazySamplesLeft() > 0; ++i)
                pump (engine, 50);
            check ("E a file that can't be decoded is not waited for", engine.lazySamplesLeft() == 0 && engine.getSong().channels.back().samplePath == text.getFile().getFullPathName().toStdString());
        }

        // the Browser and its project gone while a file is read
        {
            const juce::TemporaryFile gone (".wav");
            gone.getFile().replaceWithText ("this is no sound");
            AudioEngine::laterReadDelayMsForTest.store (300);
            {
                AudioEngine engine (false);
                engine.setSong (Song::makeDefault());
                {
                    BrowserComponent browser (engine);
                    browser.openFileForCheck (gone.getFile());
                }
                pump (engine, 50);
            }
            AudioEngine::laterReadDelayMsForTest.store (0);
            AudioEngine engine (false);
            pump (engine, 300); // (what was posted for the first engine comes now)
            check ("E the window and the project closed while a file is read", true);
        }

        // ---- F: an FPC without samples
        {
            AudioEngine engine (false);
            {
                ChannelDef channel; // (made here: without FL Studio there is no FPC preset to start from)
                channel.instrument = InstrumentKind::fpc;
                channel.name = "FPC";
                channel.pluginState = fpc::write (fpc::emptyKit());
                Song song;
                song.mixer = Song::defaultMixer (2);
                song.channels.push_back (channel);
                song.patterns.emplace_back();
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                const auto editor = makeChannelFrame (engine, 0, 0);
                std::function<juce::Component* (juce::Component&)> pads = [&] (juce::Component& c) -> juce::Component* {
                    if (c.getName() == "fpc pads")
                        return c.getParentComponent();
                    for (auto* child : c.getChildren())
                        if (auto* found = pads (*child))
                            return found;
                    return nullptr;
                };
                auto* page = editor != nullptr ? pads (*editor) : nullptr;
                check ("F its window", page != nullptr);
                if (page != nullptr)
                {
                    // the free place under the pad's one empty layer, where the line stands
                    const auto ink = [] (juce::Component& c) {
                        const auto area = juce::Rectangle<int> (300, 130, 479, 85).toFloat().transformedBy (juce::AffineTransform::scale ((float) c.getWidth() / 790.0f)).toNearestInt();
                        const auto image = c.createComponentSnapshot (area, true, 1.0f);
                        const auto background = image.getPixelAt (1, 1);
                        int n = 0;
                        for (int y = 0; y < image.getHeight(); ++y)
                            for (int x = 0; x < image.getWidth(); ++x)
                                n += image.getPixelAt (x, y).getBrightness() > background.getBrightness() + 0.25f ? 1 : 0;
                        return n;
                    };
                    if (shots.isNotEmpty())
                        for (const auto scale : { 1.0f, 1.5f })
                            savePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, scale), shots + "/fpc-empty@" + juce::String (juce::roundToInt (scale * 100.0f)) + ".png");
                    const auto empty = ink (*page);
                    check ("F it says that it has no samples", empty > 200, juce::String (empty) + " pixels of text");
                    auto kit = fpc::emptyKit();
                    if (! kit.pads[3].layers.empty())
                        kit.pads[3].layers[0].path = u"C:\\kick.wav";
                    engine.editSong ([&kit] (Song& s) { s.channels[0].pluginState = fpc::write (kit); });
                    pump (engine, 300);
                    const auto loaded = ink (*page);
                    check ("F ... and stops saying it once a pad has one", loaded == 0, juce::String (loaded) + " pixels of text");
                }
            }
        }
       #if JUCE_LINUX
        // ---- G: another program's window under a drag, at LYNX's own UI scale
        {
            auto& desktop = juce::Desktop::getInstance();
            const auto scaleWas = desktop.getGlobalScaleFactor();
            const juce::ScopeGuard scaleBack { [&desktop, scaleWas] { desktop.setGlobalScaleFactor (scaleWas); } };
            AudioEngine engine (false);
            for (const auto scale : { 1.0f, 1.25f, 1.5f, 2.0f })
            {
                desktop.setGlobalScaleFactor (scale);
                juce::Component window;
                window.setOpaque (true);
                window.setBounds (300, 200, 100, 80);
                window.addToDesktop (juce::ComponentPeer::windowIsTemporary);
                window.setVisible (true);
                window.toFront (false);
                pump (engine, 200);
                const auto area = window.getScreenBounds();
                const auto name = "G at " + juce::String (juce::roundToInt (scale * 100.0f)) + " %: ";
                check (name + "LYNX's own window is LYNX's", ! externaldrag::otherProgramAt (area.getCentre()), area.toString());
                externaldrag::setWindowProcessForCheck (window.getWindowHandle(), 1); // (as if another program had made it)
                check (name + "the other program's window is found under the pointer", externaldrag::otherProgramAt (area.getCentre()));
                check (name + "and near its corners", externaldrag::otherProgramAt (area.getTopLeft() + juce::Point<int> (3, 3))
                                                          && externaldrag::otherProgramAt (area.getBottomRight() - juce::Point<int> (4, 4)));
                check (name + "a point beside it is not its", ! externaldrag::otherProgramAt ({ area.getRight() + 8, area.getCentreY() })
                                                                  && ! externaldrag::otherProgramAt ({ area.getCentreX(), area.getBottom() + 8 }));
                window.removeFromDesktop();
                pump (engine, 50);
            }
        }
       #endif

        // ---- I: a part of a plugin page painted alone is the same picture as in the whole page
        {
            std::vector<std::pair<juce::String, ChannelDef>> pages;
            for (const auto& e : natives::instrumentEngines())
            {
                auto c = natives::makeChannel (e.kind, flStudioAccess());
                if (! c)
                    c = banks::defaultChannel (e.kind, e.name);
                if (c)
                    pages.push_back ({ e.name, *c });
            }
            const auto motionBefore = skin::artMotion();
            skin::setArtMotion (false);
            const juce::ScopeGuard motionBack { [motionBefore] { skin::setArtMotion (motionBefore); } };
            juce::StringArray wrong;
            int tiles = 0;
            channelBasePictureAlways() = true;
            const juce::ScopeGuard choiceBack { [] { channelBasePictureAlways() = false; } };
            const auto partsOf = [&] (juce::Component& page, const juce::String& name) {
                page.setVisible (true);
                const auto all = page.getLocalBounds();
                page.createComponentSnapshot (all, true, 1.0f); // (its pictures are made)
                page.createComponentSnapshot (all, true, 1.0f);
                runChannelPanelBaseChecks (page); // (each page that can have a base picture uses it: K)
                // (as a window's repaint: the same origin, the clip on the part)
                // (both by the software renderer: a snapshot on Windows is Direct2D's, whose text has other edges)
                const auto inParts = [&page, all] (float scale, int partWidth, int partHeight) {
                    auto image = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) all.getWidth() * scale), juce::roundToInt ((float) all.getHeight() * scale), true, juce::SoftwareImageType());
                    juce::Graphics g (image);
                    g.addTransform (juce::AffineTransform::scale (scale));
                    for (int y = 0; y < all.getHeight(); y += partHeight)
                        for (int x = 0; x < all.getWidth(); x += partWidth)
                        {
                            const juce::Graphics::ScopedSaveState clip (g);
                            g.reduceClipRegion (juce::Rectangle<int> (x, y, partWidth, partHeight));
                            page.paintEntireComponent (g, true);
                        }
                    return image;
                };
                const auto parts = inParts (1.0f, 56, 40), entire = inParts (1.0f, all.getWidth(), all.getHeight());
                int differ = 0, most = 0, worstTile = 0;
                juce::Rectangle<int> where;
                const juce::Image::BitmapData w (entire, juce::Image::BitmapData::readOnly), p (parts, juce::Image::BitmapData::readOnly);
                for (int y = 0; y < all.getHeight(); y += 40)
                    for (int x = 0; x < all.getWidth(); x += 56)
                    {
                        const auto tile = juce::Rectangle<int> (x, y, 56, 40).getIntersection (all);
                        ++tiles;
                        int here = 0;
                        for (int py = tile.getY(); py < tile.getBottom(); ++py)
                            for (int px = tile.getX(); px < tile.getRight(); ++px)
                            {
                                const auto one = w.getPixelColour (px, py), two = p.getPixelColour (px, py);
                                const auto by = juce::jmax (std::abs (one.getRed() - two.getRed()), std::abs (one.getGreen() - two.getGreen()), std::abs (one.getBlue() - two.getBlue()));
                                if (by > 6)
                                {
                                    ++here;
                                    most = juce::jmax (most, by);
                                }
                            }
                        differ += here;
                        if (here > worstTile)
                        {
                            worstTile = here;
                            where = tile;
                        }
                    }
                // (the pictures for a look: the page as a whole, and as painted in parts, at 100 and 150 %)
                if (shots.isNotEmpty() && (worstTile > 8 || name == "PoiZone" || name == "GMS" || name.startsWith ("Toxic")))
                    for (const auto percent : { 100, 150 })
                    {
                        const auto scale = (float) percent / 100.0f;
                        for (const auto& [image, which] : { std::pair<juce::Image, const char*> { inParts (scale, all.getWidth(), all.getHeight()), "whole" }, { inParts (scale, 56, 40), "parts" } })
                            if (auto out = juce::File (shots).getChildFile (juce::File::createLegalFileName ("page " + name) + "-" + which + "@" + juce::String (percent) + ".png").createOutputStream())
                                juce::PNGImageFormat().writeImageToStream (image, *out);
                    }
                // (up to 8: single specks where a soft edge meets the part's own edge)
                if (worstTile > 8)
                    wrong.add (name + " " + juce::String (differ) + " px, by up to " + juce::String (most) + ", " + juce::String (worstTile) + " of them in " + where.toString());
            };
            for (const auto& [name, channel] : pages)
            {
                AudioEngine offline (false);
                Song song;
                song.mixer = Song::defaultMixer (2);
                song.channels.push_back (channel);
                song.patterns.emplace_back();
                offline.setSong (std::move (song));
                offline.dispatchPendingMessages();
                if (auto frame = makeChannelFrame (offline, 0, 0))
                    partsOf (*frame, name);
            }
            check ("I a part of an instrument's page painted alone is the same as in the whole page", wrong.isEmpty() && tiles > 1000,
                   juce::String ((int) pages.size()) + " pages, " + juce::String (tiles) + " parts" + (wrong.isEmpty() ? juce::String() : ": " + wrong.joinIntoString ("; ")));
        }

        // ---- K: the pages' base pictures (src/BasePictures192bCheck.inc)
        if (const auto pictures = basePictures192b (log); pictures != "OK" && result == "OK")
            result = pictures;

        // ---- L, M, N: what the native plugins write on their buttons, and Toxic Biohazard's emblem
        {
            std::vector<std::pair<juce::String, std::function<std::unique_ptr<juce::Component> (AudioEngine&)>>> editors;
            for (int k = 0; k <= (int) lastEffectKind; ++k)
            {
                const auto kind = (EffectKind) k;
                if (kind == EffectKind::plugin || kind == EffectKind::parallel || kind == EffectKind::hardwareInsert)
                    continue;
                if (const auto slot = natives::newEffect (kind, flStudioAccess()))
                    editors.push_back ({ juce::String::fromUTF8 (effectInfo (kind).name != nullptr ? effectInfo (kind).name : "?"), [kind, made = *slot] (AudioEngine& e) -> std::unique_ptr<juce::Component> {
                        auto song = Song::makeDefault();
                        song.mixer.resize (2);
                        song.mixer[1].effects.assign (1, made);
                        e.setSong (std::move (song));
                        e.dispatchPendingMessages();
                        if (kind == EffectKind::facetEq)
                            return makeFacetEqEditor (e, 1, 0, false);
                        if (ProEditorWindows::handles (kind) && ! (kind == EffectKind::ember && made.params[(std::size_t) mixsuite::ember::voicing] > 0.5f))
                            return makeProEditor (e, 1, 0, false);
                        return makeNativeEffectEditor (e, 1, 0, 1.0f, 0);
                    } });
            }
            const auto channelPage = [] (const ChannelDef& channel) {
                return [channel] (AudioEngine& e) -> std::unique_ptr<juce::Component> {
                    Song song;
                    song.mixer = Song::defaultMixer (2);
                    song.channels.push_back (channel);
                    song.patterns.emplace_back();
                    e.setSong (std::move (song));
                    e.dispatchPendingMessages();
                    return makeChannelFrame (e, 0, 0);
                };
            };
            ChannelDef synth;
            synth.name = "LYNX Synth";
            synth.instrument = InstrumentKind::synth;
            editors.push_back ({ synth.name, channelPage (synth) });
            for (const auto& e : natives::instrumentEngines())
            {
                auto c = natives::makeChannel (e.kind, flStudioAccess());
                if (! c)
                    c = banks::defaultChannel (e.kind, e.name);
                if (c)
                    editors.push_back ({ e.name, channelPage (*c) });
            }
            const auto motionBefore = skin::artMotion();
            skin::setArtMotion (false);
            const juce::ScopeGuard motionBack { [motionBefore] { skin::setArtMotion (motionBefore); } };
            const auto picture = [] (juce::Component& c, float scale) {
                juce::Image image (juce::Image::RGB, juce::roundToInt ((float) c.getWidth() * scale), juce::roundToInt ((float) c.getHeight() * scale), true, juce::SoftwareImageType());
                juce::Graphics g (image);
                g.addTransform (juce::AffineTransform::scale (scale));
                c.paintEntireComponent (g, true);
                return image;
            };
            juce::StringArray cut, faint, covered;
            int litTexts = 0, buttonTexts = 0, knobsSeen = 0;
            for (const auto& [name, make] : editors)
            {
                AudioEngine offline (false), offlineKeys (false);
                const auto page = make (offline), keyed = make (offlineKeys); // (one of its own for the keys: an editor keeps pictures)
                if (page == nullptr || keyed == nullptr)
                    continue;
                page->setVisible (true);
                keyed->setVisible (true);
                if (shots.isNotEmpty())
                    for (const auto percent : { 100, 125, 150 })
                        if (percent == 100 || name == "PoiZone" || name == "GMS" || name == "Toxic Biohazard" || name == "LYNX Synth")
                            if (auto out = juce::File (shots).getChildFile (juce::File::createLegalFileName ("lit " + name) + "@" + juce::String (percent) + ".png").createOutputStream())
                                juce::PNGImageFormat().writeImageToStream (picture (*page, (float) percent / 100.0f), *out);
                for (const auto scale : { 1.0f, 1.25f, 1.5f, 3.0f }) // (3: whole pixels inside a letter's strokes, for the contrast)
                {
                    std::vector<skin::ButtonKey> lit;
                    skin::setButtonKeysForCheck (&lit);
                    const auto keys = picture (*keyed, scale);
                    skin::setButtonKeysForCheck (nullptr);
                    if (lit.empty() || lit.size() > 1024)
                        break;
                    const juce::Image::BitmapData k (keys, juce::Image::BitmapData::readOnly);
                    const auto keyAt = [&k] (int x, int y) { // the button this pixel shows, -1 none
                        const auto* c = (const juce::PixelRGB*) k.getPixelPointer (x, y);
                        return c->getRed() == 255 && c->getGreen() < 128 && c->getBlue() >= 247 && c->getBlue() < 255 ? (254 - c->getBlue()) * 128 + c->getGreen() : -1;
                    };
                    // where the n-th button stands: its left side is an unbroken line of its colour, as high as the button (a
                    // display may have single pixels of the same colour)
                    std::vector<juce::Rectangle<int>> boxes (lit.size());
                    for (int x = 0; x < k.width; ++x)
                        for (int y = 0; y < k.height;)
                        {
                            const auto n = keyAt (x, y);
                            auto end = y + 1;
                            while (end < k.height && keyAt (x, end) == n)
                                ++end;
                            if (n >= 0 && n < (int) lit.size() && boxes[(std::size_t) n].isEmpty() && (float) (end - y) >= lit[(std::size_t) n].height * scale - 2.0f)
                            {
                                auto left = x; // (a text as wide as its button may stand on its side: the rows above and below it are free)
                                while (left > 0 && (keyAt (left - 1, y) == n || keyAt (left - 1, end - 1) == n))
                                    --left;
                                boxes[(std::size_t) n] = juce::Rectangle<int> (left, y, (int) (lit[(std::size_t) n].width * scale) - 1, end - y).getIntersection (keys.getBounds());
                            }
                            y = end;
                        }
                    const auto whole = scale == 3.0f ? picture (*page, scale) : juce::Image();
                    for (std::size_t n = 0; n < boxes.size(); ++n)
                    {
                        const auto box = boxes[n];
                        if (box.getWidth() < 6 || box.getHeight() < 4)
                            continue;
                        const auto where = name + " " + juce::String (juce::roundToInt (scale * 100.0f)) + " % at " + box.toString();
                        // M: its text reaches the button's upper or lower edge
                        if (scale < 3.0f)
                        {
                            int text = 0;
                            const auto ink = [&] (int x, int y) { // (how far the pixel is from the key, 0 to 765)
                                const auto c = keys.getPixelAt (x, y);
                                return std::abs (255 - c.getRed()) + std::abs ((int) (n & 127) - c.getGreen()) + std::abs (254 - c.getBlue());
                            };
                            // (at least half a pixel of ink; a line across the whole button is its frame or a divider, no letter)
                            const auto onEdge = [&] (int row) {
                                int count = 0;
                                for (int x = box.getX() + 2; x < box.getRight() - 2; ++x)
                                {
                                    auto line = true;
                                    for (int y = box.getY(); y < box.getBottom() && line; ++y)
                                        line = ink (x, y) > 100;
                                    count += ! line && ink (x, row) > 250 ? 1 : 0;
                                }
                                return count > (box.getWidth() - 4) * 3 / 4 ? 0 : count;
                            };
                            const auto edge = onEdge (box.getY()) + onEdge (box.getBottom() - 1);
                            for (int y = box.getY(); y < box.getBottom(); ++y)
                                for (int x = box.getX() + 2; x < box.getRight() - 2; ++x)
                                    text += ink (x, y) > 100 ? 1 : 0;
                            buttonTexts += text > 0 ? 1 : 0;
                            if (edge > 1)
                                cut.add (where);
                            continue;
                        }
                        // L: a lit button's text against what is beside it in its row
                        if (! lit[n].lit)
                            continue;
                        const juce::Image::BitmapData w (whole, juce::Image::BitmapData::readOnly);
                        std::vector<float> ratios;
                        for (int y = box.getY(); y < box.getBottom(); ++y)
                            for (int x = box.getX(); x < box.getRight(); ++x)
                                if (keyAt (x, y) != (int) n && k.getPixelColour (x, y) == w.getPixelColour (x, y)) // (a whole pixel of ink)
                                {
                                    int left = x, right = x;
                                    while (left > box.getX() && keyAt (left, y) != (int) n)
                                        --left;
                                    while (right < box.getRight() - 1 && keyAt (right, y) != (int) n)
                                        ++right;
                                    for (const auto side : { left, right })
                                        if (keyAt (side, y) == (int) n)
                                            ratios.push_back (theme::contrast (w.getPixelColour (x, y), w.getPixelColour (side, y)));
                                }
                        if (ratios.size() < 12)
                            continue; // (a button without a text)
                        ++litTexts;
                        std::nth_element (ratios.begin(), ratios.begin() + (std::ptrdiff_t) ratios.size() / 10, ratios.end());
                        if (const auto worst = ratios[ratios.size() / 10]; worst < 4.5f)
                            faint.add (where + " " + juce::String (worst, 2) + ":1");
                    }
                }
                // N: the art's moving emblem over a knob
                if (name == "Toxic Biohazard")
                {
                    const std::function<void (juce::Component&, const std::function<void (juce::Component&)>&)> each = [&each] (juce::Component& c, const std::function<void (juce::Component&)>& f) {
                        f (c);
                        for (auto* child : c.getChildren())
                            each (*child, f);
                    };
                    const auto with = picture (*page, 1.0f);
                    each (*page, [] (juce::Component& c) { if (dynamic_cast<skin::ArtLayer*> (&c) != nullptr) c.setVisible (false); });
                    const auto without = picture (*page, 1.0f);
                    each (*page, [&] (juce::Component& c) {
                        if (dynamic_cast<juce::Slider*> (&c) == nullptr || ! c.isVisible())
                            return;
                        const auto area = page->getLocalArea (&c, c.getLocalBounds()).getIntersection (with.getBounds());
                        ++knobsSeen;
                        int over = 0;
                        for (int y = area.getY(); y < area.getBottom(); ++y)
                            for (int x = area.getX(); x < area.getRight(); ++x)
                                if (const auto a = with.getPixelAt (x, y), b = without.getPixelAt (x, y); std::abs (a.getGreen() - b.getGreen()) > 24)
                                    ++over;
                        if (over > 0)
                            covered.add (c.getName() + " " + juce::String (over) + " px");
                    });
                }
            }
            check ("L a lit button's text has a contrast of 4.5:1", faint.isEmpty() && litTexts > 60,
                   juce::String (litTexts) + " texts" + (faint.isEmpty() ? juce::String() : ", " + juce::String (faint.size()) + " below: " + faint.joinIntoString ("; ")));
            check ("M every button's text is inside it, not cut at the top or bottom", cut.isEmpty() && buttonTexts > 100, juce::String (buttonTexts) + " texts" + (cut.isEmpty() ? juce::String() : ": " + cut.joinIntoString ("; ")));
            check ("N Toxic Biohazard's emblem leaves the knobs free", covered.isEmpty() && knobsSeen > 40, juce::String (knobsSeen) + " knobs" + (covered.isEmpty() ? juce::String() : ": " + covered.joinIntoString (", ")));
            {
                // O. the switch that brings the untied file dialogs back counts in a test only
                const auto env = [] (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}); };
                const auto setEnv = [] (const char* name, const juce::String& value) {
                   #if JUCE_WINDOWS
                    _putenv_s (name, value.toRawUTF8());
                   #else
                    value.isEmpty() ? unsetenv (name) : setenv (name, value.toRawUTF8(), 1);
                   #endif
                };
                const auto offWith = [&] (const juce::String& value, const juce::String& testMode) {
                    setEnv ("LYNX_DIALOG_OWNER", value);
                    setEnv ("LYNX_TEST_MODE", testMode);
                    return env ("LYNX_DIALOG_OWNER") == value && env ("LYNX_TEST_MODE") == testMode ? (int) fileDialogOwnerOff() : -1;
                };
                const auto valueBefore = env ("LYNX_DIALOG_OWNER"), modeBefore = env ("LYNX_TEST_MODE");
                check ("O LYNX_DIALOG_OWNER=0 alone is ignored, with LYNX_TEST_MODE=1 it counts",
                       offWith ("0", {}) == 0 && offWith ("0", "0") == 0 && offWith ("0", "1") == 1 && offWith ({}, "1") == 0 && offWith ("1", "1") == 0);
                offWith (valueBefore, modeBefore);
            }
        }

       #if JUCE_LINUX
        // ---- H: LYNX Tune docked in the main window of a 1080p screen
        if (! nativechild::dockingEnabled())
            log << "H skipped: editors don't dock here (LYNX_DOCKED_PLUGINS=1 docks them)\n";
        else if (mouse.display == nullptr)
            log << "H skipped: no libXtst here\n";
        else
            for (const auto percent : { 125, 150 })
            {
                // (the size LYNX has at that scale: 1920 x 1080 less the taskbar's 48 and the title bar's 31 pixels)
                const auto name = "H " + juce::String (percent) + " %: ";
                AudioEngine engine (false);
                auto song = Song::makeDefault();
                song.mixer.resize (2);
                song.mixer[1].effects.assign (1, makeEffectSlot (EffectKind::lynxTune));
                engine.setSong (std::move (song));
                auto* const dockBefore = dynamic_cast<Workspace*> (editorDockArea());
                const auto detachedBefore = editorsDetachedNow();
                const auto motionBefore = std::exchange (ui::motion::enabled(), false);
                auto window = std::make_unique<juce::DocumentWindow> ("LYNX round 192b", juce::Colours::black, 0, true);
                auto* main = new MainComponent (engine, false);
                window->setUsingNativeTitleBar (true);
                window->setContentOwned (main, false);
                window->setBounds (10, 30, 1920 * 100 / percent, (1080 - 48 - 31) * 100 / percent);
                window->setVisible (true);
                setMainWindowForOwnership (window.get());
                main->selectTabForSnapshot (2);
                pump (engine, 400);
                auto* const desk = dynamic_cast<Workspace*> (editorDockArea());
                const auto find = [] () -> juce::DocumentWindow* {
                    for (auto* w : dockedEditorWindows())
                        if (w != nullptr && w->getName().containsIgnoreCase ("LYNX Tune"))
                            return w;
                    for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
                        if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::Desktop::getInstance().getComponent (i)); w != nullptr && w->getName().containsIgnoreCase ("LYNX Tune"))
                            return w;
                    return nullptr;
                };
                const auto open = [&] {
                    NativeEffectWindows::closeAll();
                    pump (engine, 60);
                    windowplaces::all().erase (windowplaces::slotKey (1, 0));
                    NativeEffectWindows::open (engine, 1, 0);
                    pump (engine, 400);
                    return find();
                };
                setEditorsDetached (false);
                auto* w = open();
                check (name + "it opens docked", desk != nullptr && w != nullptr && (nativechild::isAttached (*w) || desk->hasEditorWindow (*w)));
                if (desk != nullptr && w != nullptr && nativechild::isAttached (*w) && w->getPeer() != nullptr)
                {
                    const auto area = desk->getLocalBounds();
                    const auto place = [&] { return nativechild::boundsIn (*w, *desk); };
                    // the X server's own mouse (XTEST) at a place of the desktop: a title bar's drag reads where the pointer is
                    const auto send = [&] (juce::Point<int> onDesk, std::optional<bool> button = {}) {
                        const auto at = juce::Desktop::getInstance().getDisplays().logicalToPhysical (desk->localPointToGlobal (onDesk.toFloat())).roundToInt();
                        mouse.motion (mouse.display, -1, at.x, at.y, 0);
                        if (button.has_value())
                            mouse.button (mouse.display, 1, *button ? 1 : 0, 0);
                        mouse.flush (mouse.display);
                        pump (engine, 25);
                    };
                    const auto dragBy = [&] (juce::Point<int> from, juce::Point<int> by) {
                        send (from);
                        pump (engine, 700); // (never a double-click with the drag before)
                        send (from, true);
                        for (int i = 1; i <= 10; ++i)
                            send (from + by * i / 10);
                        send (from + by, false);
                        pump (engine, 100);
                    };
                    const auto opened = place();
                    check (name + "whole inside the desktop", area.contains (opened), opened.toString() + " in " + area.toString());
                    dragBy ({ opened.getCentreX(), opened.getY() + 12 }, { -40, 0 });
                    const auto movedLeft = place();
                    dragBy ({ movedLeft.getCentreX(), movedLeft.getY() + 12 }, { 90, 60 });
                    const auto moved = place();
                    check (name + "its title bar moves it", moved.getPosition() - movedLeft.getPosition() == juce::Point<int> (90, 60) && moved.getWidth() == opened.getWidth()
                                                                && moved.getHeight() == opened.getHeight(), opened.toString() + " -> " + movedLeft.toString() + " -> " + moved.toString());
                    dragBy ({ moved.getCentreX(), moved.getY() + 12 }, area.getPosition() - moved.getPosition());
                    const auto home = place();
                    dragBy ({ home.getRight() - 2, home.getBottom() - 2 }, { -120, -80 });
                    const auto smaller = place();
                    check (name + "its corner makes it smaller", smaller.getWidth() < home.getWidth() && smaller.getHeight() < home.getHeight() && smaller.getPosition() == home.getPosition(),
                           home.toString() + " -> " + smaller.toString());
                    dragBy ({ smaller.getRight() - 2, smaller.getBottom() - 2 }, { 60, 40 });
                    const auto larger = place();
                    check (name + "... and larger again", larger.getWidth() > smaller.getWidth() && larger.getHeight() > smaller.getHeight(), larger.toString());
                }
                setEditorsDetached (true);
                w = open();
                check (name + "\"Detach new plugin windows\": it opens as a window of its own", w != nullptr && ! nativechild::isAttached (*w) && w->isOnDesktop());
                NativeEffectWindows::closeAll();
                windowplaces::all().erase (windowplaces::slotKey (1, 0));
                pump (engine, 60);
                setEditorsDetached (detachedBefore);
                setMainWindowForOwnership (nullptr);
                window = nullptr;
                setEditorDock (dockBefore);
                ui::motion::enabled() = motionBefore;
                pump (engine, 50);
            }
       #endif

        // P. work behind a progress box that is told to stop and does not: one whose bar moves on is only slow, its box offers "Save a copy and quit" late;
        // one whose bar and text stand still offers it as soon as a stuck export does (the waits are 1.5 s and 7 s here, not 30 s and two minutes)
        {
            struct Work final : public juce::ThreadWithProgressWindow
            {
                Work (const juce::String& name, int kindOfWork, bool canBeCancelled = true) : juce::ThreadWithProgressWindow (name, true, canBeCancelled), kind (kindOfWork) { setStatusMessage (name); }
                void run() override
                {
                    std::optional<BoxWorker> works;
                    if (kind >= 3)
                        works.emplace (*this);
                    for (int i = 0; ! over.load(); ++i)
                    {
                        if (works && works->cancelled())
                            cancelled = true;
                        if (kind == 4) // (busy with one long thing that has nothing to show)
                            for (const auto until = juce::Time::getMillisecondCounter() + 25; juce::Time::getMillisecondCounter() < until;) {}
                        setProgress (kind == 0 ? juce::jmin (0.95, i * 0.002) : kind == 1 ? 0.4 : -1.0);
                        if (kind == 2)
                            setStatusMessage ("file " + juce::String (i / 10));
                        juce::Thread::sleep (50);
                    }
                }
                bool offers() const
                {
                    auto* box = const_cast<Work*> (this)->getAlertWindow();
                    return box != nullptr && box->getNumButtons() >= 2 && box->getButton (0)->getButtonText() == tr ("Save a copy and quit");
                }
                const int kind;
                std::atomic<bool> over { false }, cancelled { false };
            };
            int quits = 0;
            watchProgressWindows ({ [&quits] (juce::String&, const juce::String&) { ++quits; return true; }, [&quits] (const juce::String&) { ++quits; } });
            progressBoxWaitsForTest (1500, 7000);
            AudioEngine engine (false); // (its messages are dispatched while the boxes wait)
            Work bar ("the bar moves", 0), still ("nothing moves", 1), text ("the text moves", 2);
            for (auto* w : { &bar, &still, &text })
            {
                w->launchThread();
                pump (engine, 300);
                w->getAlertWindow()->exitModalState (0); // (what its Cancel does)
            }
            pump (engine, 1000);
            check ("P not stopped: nobody offers to quit at once", ! bar.offers() && ! still.offers() && ! text.offers());
            // (as a package being written: its Cancel is not clicked, or only takes effect when the drive answers)
            Work packed ("nothing moves, not cancelled", 3), goesOn ("the text moves, not cancelled", 2), decodes ("busy, nothing to show, not cancelled", 4), dropped ("busy, cancelled", 4);
            for (auto* w : { &packed, &goesOn, &decodes, &dropped })
                w->launchThread();
            pump (engine, 700);
            check ("P not cancelled: nobody offers to quit at once", ! packed.offers() && ! goesOn.offers());
            pump (engine, 1800);
            check ("P not cancelled: one that stands still offers it, one that goes on does not", packed.offers() && ! goesOn.offers());
            check ("P not cancelled: one that uses the processor with nothing to show does not offer it", ! decodes.offers());
            {
                auto* box = packed.getAlertWindow();
                check ("P not cancelled: next to the offer Cancel is still there, and nobody has clicked it", box->getNumButtons() == 3 && box->getButton (2)->getButtonText() == tr ("Cancel")
                                                                                                             && box->getButton (2)->isEnabled() && ! packed.cancelled && ! dropped.cancelled);
                if (box->getNumButtons() == 3)
                    box->getButton (2)->triggerClick();
                dropped.getAlertWindow()->getButton (0)->triggerClick();
                pump (engine, 700);
                check ("P cancelled: the work behind the box hears of it, with the offer and without; the box stays until it has ended",
                       packed.cancelled && dropped.cancelled && ! decodes.cancelled && box->isVisible() && packed.offers() && box->getNumButtons() == 3 && ! box->getButton (2)->isEnabled());
            }
            check ("P not stopped: work that stands still offers it after the short wait", still.offers());
            check ("P not stopped: work whose bar or text moves on does not yet", ! bar.offers() && ! text.offers());
            pump (engine, 5500);
            check ("P not stopped: ... but after the long one", bar.offers() && text.offers());
            check ("P not cancelled: work that goes on is still left alone", ! goesOn.offers());
            check ("P not cancelled: work that uses the processor is still left alone", ! decodes.offers());
            for (auto* w : { &bar, &still, &text, &goesOn, &decodes, &dropped })
                w->over = true;
            // (a click on "Save a copy and quit" between the work's end and the box's next look at it: nothing is saved, LYNX stays)
            packed.over = true;
            const auto ended = packed.waitForThreadToExit (3000);
            const auto before = quits;
            if (packed.offers() && packed.getAlertWindow()->getButton (0)->onClick)
                packed.getAlertWindow()->getButton (0)->onClick();
            check ("P not cancelled: a click that comes just after the work has ended does not quit LYNX", ended && packed.offers() && quits == before);
            pump (engine, 500);
            check ("P not cancelled: they end, their boxes go", ! packed.isThreadRunning() && ! goesOn.isThreadRunning() && ! packed.getAlertWindow()->isVisible() && ! goesOn.getAlertWindow()->isVisible());
            check ("P they end, their boxes go", ! bar.isThreadRunning() && ! still.isThreadRunning() && ! text.isThreadRunning() && ! still.getAlertWindow()->isVisible());
            progressBoxWaitsForTest (30000, 120000);
            watchProgressWindows ({});
        }
        return result;
#endif
    }
