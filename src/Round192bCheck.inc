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
        const auto pump = [left] (AudioEngine& e, int ms, bool held = false) {
            for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
            {
                e.dispatchPendingMessages();
                for (int i = 0; i < 256; ++i)
                {
                    if (held)
                        juce::ModifierKeys::currentModifiers = left; // (LYNX asks now and then whether the button is still down)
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
            spy.setBounds (40, 820, 60, 40); // (beside the main window: nothing LYNX shows covers it)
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
                strips.setLayout (mixerlayout::Layout::extraLarge); // (a layout with the separation knob on each strip)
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
            MainComponent ui (engine, false);
            ui.setSize (1200, 800);
            ui.selectTabForSnapshot (2);
            SlowHost191p::Screen screen (ui, { 0, 0, 1200, 800 });
            auto& playlist = ui.getPlaylistForSnapshot();
            playlist.trackHeaderLayoutChanged();
            pump (engine, 300);
            const auto bar = playlist.headerPartForSnapshot (1, 2);
            check ("C the header has its volume bar", bar.getWidth() > 20, bar.toString());
            if (auto* peer = screen.getPeer(); peer != nullptr && bar.getWidth() > 20)
            {
                const auto send = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, screen.getLocalPoint (&playlist, p).toFloat() * screen.getDesktopScaleFactor(), mods,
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
        return result;
#endif
    }
