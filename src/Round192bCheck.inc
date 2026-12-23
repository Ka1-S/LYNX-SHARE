    // Round 192b (0.1.36: every control follows the mouse, our own tests hide nothing). Included in the app class of Main.cpp;
    // --selftest "round192b" and --round192btest <report>. Leaves no window behind.
    //  A. the demo's drag (ui.drag) paints nothing by itself: a window it does not touch is not painted while it runs (it
    //     painted every LYNX window at each step, so a knob that only moved at the release looked right in every check).
    //  B. the Mixer's stereo separation knob follows its automation while the song plays, as the volume and pan do.
    //  C. a press on a Playlist header's volume bar shows the level it sets, at the press.
    //  D. the Clip-launch browser's search finds plugins in its plugin categories (Discord 12-23: always "No Results").
    //  E. a sample opened from the Browser into a new channel is read off the message thread: the channel at once, its sound
    //     when the file is read; one undo step.
    //  F. an FPC without a sample says so in its window, and stops saying it once a pad has one.
    juce::String round192bCheck (juce::String& log)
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
                const auto second = screen.shown(), right = screen.whole();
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
                const auto pressed = screen.shown(), right = screen.whole();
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
                browser.typeSearchForSnapshot (text);
                pump (engine, 400);
                return browser.resultLabelsForCheck();
            };
            for (const auto& [category, name, plugin] : { std::tuple<browserplaces::Category, const char*, const char*> { browserplaces::Category::instruments, "Instruments", "Sytrus" },
                                                          std::tuple<browserplaces::Category, const char*, const char*> { browserplaces::Category::audioEffects, "Audio Effects", "Reeverb" } })
            {
                const auto found = labels (category, juce::String (plugin).toLowerCase());
                const auto all = std::all_of (found.begin(), found.end(), [plugin = plugin] (const juce::String& l) { return l.containsIgnoreCase (plugin); });
                check (juce::String ("D the search in ") + name + " finds " + plugin, ! found.isEmpty() && all, found.joinIntoString (", ").substring (0, 200));
            }
            const auto none = labels (browserplaces::Category::plugIns, "no plugin is called this");
            check ("D a search without a match finds nothing", none.isEmpty(), none.joinIntoString (", "));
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
        }

        // ---- F: an FPC without samples
        {
            AudioEngine engine (false);
            auto channel = banks::defaultChannel (InstrumentKind::fpc, "FPC");
            check ("F an empty FPC", channel.has_value());
            if (channel)
            {
                channel->zones.clear();
                channel->pluginState = fpc::write (fpc::emptyKit());
                Song song;
                song.mixer = Song::defaultMixer (2);
                song.channels.push_back (*channel);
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
                    // the empty list of layers, where the line stands: text on it, or one flat colour
                    const auto area = juce::Rectangle<int> (300, 99, 479, 118).toFloat().transformedBy (juce::AffineTransform::scale ((float) page->getWidth() / 790.0f)).toNearestInt().reduced (10);
                    const auto image = page->createComponentSnapshot (area, true, 1.0f);
                    const auto background = image.getPixelAt (1, 1);
                    int ink = 0;
                    for (int y = 0; y < image.getHeight(); ++y)
                        for (int x = 0; x < image.getWidth(); ++x)
                            ink += image.getPixelAt (x, y).getBrightness() > background.getBrightness() + 0.25f ? 1 : 0;
                    check ("F it says that it has no samples", ink > 200, juce::String (ink) + " pixels of text");
                }
            }
        }
        return result;
#endif
    }
