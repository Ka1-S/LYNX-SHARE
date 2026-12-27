    // Round 193a (issues #497, #447): MIDI controllers in the real window, with an engine that plays without a device.
    //  1. an Akai APC Key 25 mk2 by its port name: Shift + Play turns the pads to clips, a pad plays its clip, the lights
    //     follow, Stop All Clips stops; another device gets nothing sent; MIDI Machine Control works from any device; the
    //     device is pulled out while a clip plays; a button that arrives as Machine Control and as a note acts once;
    //  2. the Pattern layout: MIDI Map Mode is in the Options menu and works, Ctrl+M stays the metronome, a key mapped in the
    //     project does not act there until "Key Map Mode in the Pattern layout" is on.
    //  3. a device whose output blocks, disappears or never comes back holds nothing up, at quit neither
    //     (LYNX_CTL_BLOCKED_QUIT=1: the process ends with such an output; tests/round/193a-ctrl.sh measures it).
    //  4. an Akai Fire (issue #380, core/FirePads.h) by its port name, from the message at its port to the song and back to its
    //     lights: steps, a melody and a set length left alone, controls linked by hand, clips, another project, pulled out and
    //     put back, switched off.
    // Included in the app class of Main.cpp; --round193actrltest <report> [<picture prefix>] and --selftest "round193actrl".
    juce::String round193aCtrlCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        struct Device final : juce::AudioIODevice
        {
            Device() : juce::AudioIODevice ("round193actrl", "test") {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
            juce::Array<int> getAvailableBufferSizes() override { return { 256 }; }
            int getDefaultBufferSize() override { return 256; }
            juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
            void close() override {}
            bool isOpen() override { return true; }
            void start (juce::AudioIODeviceCallback*) override {}
            void stop() override {}
            bool isPlaying() override { return true; }
            juce::String getLastError() override { return {}; }
            int getCurrentBufferSizeSamples() override { return 256; }
            double getCurrentSampleRate() override { return 48000.0; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override { return juce::BigInteger (3); }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
        };

        const auto layoutBefore = layoutstyle::current();
        const juce::ScopedValueSetter<bool> midiMap (inputextras::mapModesInPattern, true), keyMap (inputextras::keyMapInPattern, false);
        {
            Device device; // (outlives the engine)
            AudioEngine e (true, 0, false, true);
            {
                auto s = Song::makeDefault();
                for (int k = 0; k < 2; ++k)
                {
                    Pattern p;
                    p.name = k == 0 ? "Beat" : "Chords";
                    Note n;
                    n.channel = 0;
                    n.key = 60 + k * 4;
                    n.length = s.barTicks();
                    p.notes = { n };
                    p.lengthTicks = 2 * s.barTicks();
                    s.patterns.push_back (std::move (p));
                    Clip c;
                    c.kind = ClipKind::pattern;
                    c.pattern = (int) s.patterns.size() - 1;
                    c.length = 2 * s.barTicks();
                    launcher::setClip (s, k, 0, c);
                }
                s.clipGrid->globalQuant = LaunchQuant::none;
                remotemap::assignKey (s, remotemap::Target::of (RemoteAction::play), 'G');
                e.setSong (std::move (s));
            }
            MainComponent ui (e, false);
            ui.setSize (1600, 900);
            ui.setVisible (true); // (no window: Map Mode's overlay looks for what is under each place, and nothing is under an invisible one)
            ui.setClipLaunchWorkflow (true);
            e.dispatchPendingMessages();
            e.deviceCallback().audioDeviceAboutToStart (&device);
            const auto run = [&e] (int blocks) {
                std::vector<float> l (256), r (256);
                float* outs[] = { l.data(), r.data() };
                juce::AudioIODeviceCallbackContext context;
                for (int k = 0; k < blocks; ++k)
                    e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
                e.dispatchPendingMessages();
            };

            // ---- 1. the controller
            const std::string apc = "MIDIIN2 (APC Key 25 mk2)", other = "Some Keyboard";
            auto& io = e.getControllers();
            io.loadProfiles ({}); // (the built-in ones only)
            std::vector<std::pair<std::string, std::vector<std::uint8_t>>> sent;
            io.onSend = [&sent] (const std::string& input, const std::uint8_t* bytes, std::size_t size) { sent.push_back ({ input, { bytes, bytes + size } }); };
            const std::array<std::atomic<std::uint64_t>, 2> none {};
            const auto play = [&] (const std::string& from, std::vector<std::uint8_t> bytes) { return io.take (from, bytes.data(), (int) bytes.size(), none); };
            const auto tick = [&] {
                io.pump (false);
                run (8);
                io.pump (false);
            };
            // the last value sent to a light (note `n` on any MIDI channel), -1: none
            const auto light = [&sent] (int n) {
                int v = -1;
                for (const auto& [input, m] : sent)
                    if (m.size() == 3 && (m[0] & 0xF0) == 0x90 && m[1] == n)
                        v = m[2];
                return v;
            };
            prefs::MidiPrefs midiSettings;
            io.configure (midiSettings, { apc, other }, false);
            tick();
            check ("the APC Key 25 mk2 is found by its port's name", io.profileOf (apc) != nullptr && io.profileOf (other) == nullptr);
            check ("the device is asked who it is", std::any_of (sent.begin(), sent.end(), [] (const auto& m) { return m.second == std::vector<std::uint8_t> { 0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7 }; }));
            check ("its answer is taken", play (apc, { 0xF0, 0x7E, 0x00, 0x06, 0x02, 0x47, 0x4E, 0x00, 0x19, 0x00, 0x01, 0x00, 0x00, 0x00, 0xF7 }));
            tick();
            {
                // a pad that plays a note is heard without the window's timer (nothing is pumped between the press and the sound)
                const auto loudest = [&] (int blocks) {
                    std::vector<float> l (256), r (256);
                    float* outs[] = { l.data(), r.data() };
                    juce::AudioIODeviceCallbackContext context;
                    auto peak = 0.0f;
                    for (int k = 0; k < blocks; ++k)
                    {
                        e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
                        for (const auto v : l)
                            peak = juce::jmax (peak, std::abs (v));
                    }
                    return peak;
                };
                e.injectMidiInput (juce::MidiMessage (0x90, 0, 100), apc);
                const auto heard = loudest (30);
                e.injectMidiInput (juce::MidiMessage (0x80, 0, 0), apc);
                loudest (800);
                const auto after = loudest (30);
                check ("a note pad sounds at once and ends with its release", heard > 0.001f && after < 0.0001f, juce::String (heard, 5) + ", then " + juce::String (after, 6));
                tick();
                check ("... and the window does not play it again", loudest (30) < 0.0001f);
            }
            for (const auto& m : std::vector<std::vector<std::uint8_t>> { { 0x90, 98, 127 }, { 0x90, 91, 127 }, { 0x80, 91, 0 }, { 0x80, 98, 0 } })
                play (apc, m);
            tick();
            check ("Shift + Play: the pads show the clips (yellow), an empty slot is dark", light (32) == 13 && light (33) == 13 && light (34) <= 0,
                   juce::String (light (32)) + " " + juce::String (light (33)) + " " + juce::String (light (34)));
            const auto playing = [&e] (int track) {
                const auto* state = e.launcherState();
                return state != nullptr ? state->tracks[(std::size_t) track].playing.load() : -1;
            };
            play (apc, { 0x90, 32, 127 });
            play (apc, { 0x80, 32, 0 });
            tick();
            tick();
            check ("a pad plays its clip", playing (0) == 0 && playing (1) < 0, juce::String (playing (0)) + " " + juce::String (playing (1)));
            check ("its light is green, the other clip's stays yellow", light (32) == 21 && light (33) == 13, juce::String (light (32)) + " " + juce::String (light (33)));
            play (apc, { 0x90, 81, 127 });
            play (apc, { 0x80, 81, 0 });
            tick();
            tick();
            check ("Stop All Clips stops it", playing (0) < 0 && light (32) == 13, juce::String (playing (0)) + " " + juce::String (light (32)));
            e.stop();
            run (4);

            check ("MIDI Machine Control: play, from a device without a profile", play (other, { 0xF0, 0x7F, 0x7F, 0x06, 0x02, 0xF7 }));
            tick();
            check ("... the song plays", e.getTransport().playing.load());
            play (other, { 0xF0, 0x7F, 0x7F, 0x06, 0x01, 0xF7 });
            tick();
            check ("... and stops", ! e.getTransport().playing.load());
            {
                // one press of Play that the keyboard sends twice: as Machine Control and as the note its profile (or a mapping) uses
                const std::vector<std::uint8_t> mmcPlay { 0xF0, 0x7F, 0x7F, 0x06, 0x02, 0xF7 }, mmcStop { 0xF0, 0x7F, 0x7F, 0x06, 0x01, 0xF7 },
                    mmcRecord { 0xF0, 0x7F, 0x7F, 0x06, 0x06, 0xF7 };
                const auto pause = [&] { juce::Thread::sleep ((int) controller::PressGuard::window + 20); };
                const auto on = [&e] { return e.getTransport().playing.load(); };
                pause();
                play (apc, mmcPlay), play (apc, { 0x90, 91, 127 }), play (apc, { 0x80, 91, 0 });
                tick();
                check ("Play as Machine Control and as a profile's note: it plays", on());
                pause();
                play (apc, { 0x90, 91, 127 }), play (apc, { 0x80, 91, 0 }), play (apc, mmcPlay);
                tick();
                check ("... and the next press pauses, once", ! on());
                e.stop();
                run (4);
                pause();
                const auto was = e.getTransport().recording.load();
                ui.fireRemote ({ remotemap::Target::of (RemoteAction::record), remotemap::Edge::press }); // (as MIDI Map Mode's mapping does)
                play (other, mmcRecord);
                tick();
                check ("Record as a mapping and as Machine Control: pressed once", ! was && e.getTransport().recording.load());
                pause();
                play (other, { 0xF0, 0x7F, 0x7F, 0x06, 0x07, 0xF7 });
                tick();
                check ("... Record exit switches it off", ! e.getTransport().recording.load());
                e.stop();
                run (4);
                // a pad mapped as Play and one as Stop, pressed play, stop, play within 300 ms: every press counts
                pause();
                const auto pad = [&ui] (RemoteAction a) { ui.fireRemote ({ remotemap::Target::of (a), remotemap::Edge::press }); };
                pad (RemoteAction::play);
                const auto one = on();
                pad (RemoteAction::stop);
                const auto two = ! on();
                pad (RemoteAction::play);
                check ("quick presses of mapped pads all count: play, stop, play", one && two && on());
                e.stop();
                run (4);
                // locate: 4 seconds, at the project's tempo
                play (other, { 0xF0, 0x7F, 0x7F, 0x06, 0x44, 0x06, 0x01, 0x60, 0x00, 0x04, 0x00, 0x00, 0xF7 });
                tick();
                const auto want = 4.0 * e.getSong().bpm / 60.0 * ppq;
                check ("Locate moves the song position", std::abs (e.getTransport().positionTicks.load() - want) < 2.0, juce::String (e.getTransport().positionTicks.load()) + ", wanted " + juce::String (want));
                play (other, mmcStop);
                tick();
                check ("Stop while stopped stays there", std::abs (e.getTransport().positionTicks.load() - want) < 2.0);
                // addressed to another device; and switched off in the settings
                pause();
                check ("Play for another device's number is not taken", ! play (other, { 0xF0, 0x7F, 0x11, 0x06, 0x02, 0xF7 }));
                io.setMachineControl (false);
                check ("switched off, Machine Control is not taken", ! play (other, mmcPlay));
                tick();
                check ("... and nothing plays", ! on());
                io.setMachineControl (true);
                e.seek (0.0);
            }
            check ("nothing was sent to the device without a profile", std::none_of (sent.begin(), sent.end(), [&other] (const auto& m) { return m.first == other; }));

            play (apc, { 0x90, 33, 127 }); // (held while the device is pulled out)
            tick();
            io.configure (midiSettings, { other }, false);
            run (8);
            check ("pulled out while a clip plays: the clip goes on, the device is gone", playing (1) == 0 && io.profileOf (apc) == nullptr, juce::String (playing (1)));
            check ("its notes play as from any keyboard's", ! play (apc, { 0x90, 32, 127 }));
            e.stop();
            run (4);
            io.onSend = nullptr;

            // ---- 3. outputs that hang and disappear
            {
                struct Port
                {
                    std::mutex m;
                    std::condition_variable cv;
                    bool blocked = false;
                    std::atomic<int> taken { 0 };
                    void take()
                    {
                        std::unique_lock lock (m);
                        cv.wait (lock, [this] { return ! blocked; });
                        ++taken;
                    }
                    void set (bool block)
                    {
                        {
                            const std::lock_guard lock (m);
                            blocked = block;
                        }
                        cv.notify_all();
                    }
                };
                const auto waitFor = [] (const std::function<bool()>& done) {
                    for (int k = 0; k < 2000 && ! done(); ++k)
                        juce::Thread::sleep (5);
                    return done();
                };
                auto& leaked = *new std::vector<std::shared_ptr<Port>>(); // (a blocked thread may outlive this check)
                std::vector<std::pair<std::string, std::string>> listed;
                std::weak_ptr<int> device; // the one opened last
                std::shared_ptr<Port> port;
                const auto prepare = [&] (ControllerIo& c) {
                    c.loadProfiles ({});
                    c.listOutputs = [&listed] { return listed; };
                    c.openOutput = [&] (const std::string&) -> ControllerIo::Opened {
                        port = std::make_shared<Port>();
                        leaked.push_back (port);
                        auto d = std::make_shared<int> (1);
                        device = d;
                        return { d, [p = port] (const std::uint8_t*, std::size_t) { p->take(); } };
                    };
                };
                ControllerBridge bridge (e, {});
                const auto timed = [] (const std::function<void()>& f) {
                    const auto from = juce::Time::getMillisecondCounterHiRes();
                    f();
                    return juce::Time::getMillisecondCounterHiRes() - from;
                };
                auto own = std::make_unique<ControllerIo>();
                prepare (*own);
                own->setSurface (&bridge);
                listed = { { "MIDIOUT2 (APC Key 25 mk2)", "first" } };
                own->configure (midiSettings, { apc }, true);
                own->pump (false);
                check ("a device's output is opened and gets its lights", port != nullptr && waitFor ([&] { return port->taken.load() > 10; }), own->outputOf (apc));
                if (port != nullptr)
                {
                    // it blocks: LYNX goes on, also when it is pulled out then and comes back
                    port->set (true);
                    const auto first = port;
                    const auto firstDevice = device;
                    const auto ms = timed ([&] {
                        for (int k = 0; k < 200; ++k)
                        {
                            const std::vector<std::uint8_t> shift { 0x90, 98, 127 }, change { 0x90, 91, 127 }, up { 0x80, 98, 0 };
                            for (const auto* m : { &shift, &change, &up })
                                own->take (apc, m->data(), (int) m->size(), none);
                            own->pump (false);
                        }
                    });
                    check ("an output that blocks: 200 rounds of new lights do not wait for it", ms < 1000.0, juce::String (ms, 1) + " ms");
                    const auto out = timed ([&] {
                        listed.clear();
                        own->configure (midiSettings, { other }, true);
                        own->devicesChanged();
                        own->pump (false);
                    });
                    check ("... pulling it out neither", out < 500.0 && own->profileOf (apc) == nullptr, juce::String (out, 1) + " ms");
                    listed = { { "MIDIOUT2 (APC Key 25 mk2)", "second" } };
                    own->configure (midiSettings, { apc }, true);
                    own->pump (false);
                    check ("... plugged in again it works, on a thread of its own", port != first && waitFor ([&] { return port->taken.load() > 10; }));
                    check ("... the old device is still there for its thread", ! firstDevice.expired());
                    first->set (false);
                    check ("... and goes once that is done", waitFor ([&] { own->pump (false); return firstDevice.expired(); }));
                    // it disappears without a word
                    const auto second = device;
                    listed.clear();
                    own->configure (midiSettings, {}, true);
                    check ("an output that disappears is closed", waitFor ([&] { own->pump (false); return second.expired(); }) && own->outputOf (apc).empty());
                    // LYNX quits while one blocks
                    listed = { { "MIDIOUT2 (APC Key 25 mk2)", "third" } };
                    own->configure (midiSettings, { apc }, true);
                    port->set (true);
                    own->pump (false);
                    const auto quit = timed ([&] { own.reset(); });
                    check ("quitting while an output blocks", quit < 1500.0, juce::String (quit, 1) + " ms");
                    if (juce::SystemStats::getEnvironmentVariable ("LYNX_CTL_BLOCKED_QUIT", {}) != "1")
                        port->set (false); // (else it stays blocked for good, and the process has to end with it)
                }
            }

            // ---- 2. the Pattern layout
            ui.setClipLaunchWorkflow (false);
            const auto options = ui.getMenuNamesForSnapshot().indexOf (tr ("Options"));
            const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&"); };
            const auto listed = [&] (const juce::String& text) {
                const auto menu = ui.getMenuForSnapshot (options);
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    if (plain (it.getItem().text) == text)
                        return true;
                return false;
            };
            check ("Pattern layout: Options has MIDI Map Mode, not Key Map Mode", options >= 0 && listed (tr ("MIDI Map Mode")) && ! listed (tr ("Key Map Mode")));
            if (shots.isNotEmpty())
                saveMenus ({ tr ("Options") }, { ui.getMenuForSnapshot (options) }, shots + "-options-menu.png");
#if ! JUCE_MAC // (there the command key takes the place of Ctrl, and that key with M is the system's)
            const auto metronome = e.getTransport().metronome.load();
            ui.keyPressed (juce::KeyPress ('M', juce::ModifierKeys::ctrlModifier, 0));
            check ("Ctrl+M stays the metronome there", ui.getMapMode() == remotemap::Mode::off && e.getTransport().metronome.load() != metronome);
            ui.keyPressed (juce::KeyPress ('M', juce::ModifierKeys::ctrlModifier, 0));
#endif
            ui.setMapMode (remotemap::Mode::key);
            check ("Key Map Mode stays off there", ui.getMapMode() == remotemap::Mode::off);
            ui.setMapMode (remotemap::Mode::midi);
            auto* overlay = ui.mapOverlayForSnapshot();
            check ("MIDI Map Mode is on and shows what can be mapped", ui.getMapMode() == remotemap::Mode::midi && overlay != nullptr);
            if (overlay != nullptr)
            {
                overlay->refresh();
                const auto& spots = overlay->spots();
                const auto has = [&spots] (RemoteAction a) { return std::any_of (spots.begin(), spots.end(), [a] (const auto& s) { return s.target.action == a; }); };
                check ("play, stop and record among it", has (RemoteAction::play) && has (RemoteAction::stop) && has (RemoteAction::record), juce::String ((int) spots.size()) + " places");
            }
            if (shots.isNotEmpty())
                savePng (lynx::shot::snapshot (ui), shots + "-midi-map-pattern.png");
            ui.setMapMode (remotemap::Mode::off);

            const auto pressG = [&] {
                ui.keyPressed (juce::KeyPress ('G', juce::ModifierKeys::noModifiers, 'g'));
                run (4);
                const auto on = e.getTransport().playing.load();
                ui.keyStateChanged (false); // (let go: else the next press is this one's repeat)
                e.stop();
                run (4);
                return on;
            };
            check ("a key mapped in the project does nothing in the Pattern layout", ! pressG());
            inputextras::keyMapInPattern = true;
            check ("... and acts with its option on, where Key Map Mode is in the menu too", pressG() && listed (tr ("Key Map Mode")));
            inputextras::keyMapInPattern = false;
            ui.setClipLaunchWorkflow (true);
            check ("... and in the Clip-launch layout as before", pressG());
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist, workspace::Panel::browser }); // (no floating window over the grid)
            ui.setClipGridView (PlaylistArea::GridView::grid);
            // (the menu bar hears of another layout's menus by a message; none is delivered here, so the pictures would show the
            // Pattern layout's titles in a bar measured for this one's)
            const auto freshMenus = [&ui] {
                if (auto* menus = dynamic_cast<juce::MenuBarComponent*> (&ui.menuBarForCheck()))
                    menus->menuBarItemsChanged (nullptr);
            };
            freshMenus();
            ui.resized();
            e.dispatchPendingMessages();
            {
                // every menu whole and beside the Search button: each language, from the smallest window up, without and with Map Mode
                const juce::String language (i18n::current());
                juce::StringArray bad;
                auto places = 0;
                for (const auto& lang : i18n::languages())
                {
                    i18n::apply (lang.id);
                    freshMenus();
                    for (const auto width : { 800, 1024, 1280, 1366, 1600, 1920 })
                        for (const auto mode : { remotemap::Mode::off, remotemap::Mode::midi })
                        {
                            ui.setMapMode (mode);
                            ui.setSize (width, 900);
                            ui.resized();
                            const auto& menus = ui.menuBarForCheck();
                            auto end = 0;
                            for (const auto* title : menus.getChildren())
                                end = juce::jmax (end, title->getRight());
                            const auto& search = ui.paletteButtonForSnapshot();
                            ++places;
                            if (menus.getNumChildComponents() != 7 || end > menus.getWidth() || menus.getRight() > width
                                || (search.isVisible() && search.getBounds().intersects (menus.getBounds())))
                                bad.add (juce::String (lang.id) + " " + juce::String (width) + ": " + juce::String (menus.getNumChildComponents()) + " menus, "
                                         + juce::String (end) + " of " + juce::String (menus.getWidth()));
                        }
                }
                ui.setMapMode (remotemap::Mode::off);
                i18n::apply (language);
                freshMenus();
                ui.setSize (1600, 900);
                ui.resized();
                check ("Clip-launch layout: every menu up to Help is whole and clear of Search, in every language", bad.isEmpty(), juce::String (places) + " cases" + (bad.isEmpty() ? "" : "; ") + bad.joinIntoString ("; "));
            }
            ui.setMapMode (remotemap::Mode::midi);
            if (auto* places = ui.mapOverlayForSnapshot())
            {
                places->refresh();
                const auto& spots = places->spots();
                const auto clips = std::count_if (spots.begin(), spots.end(), [] (const auto& p) { return p.target.action == RemoteAction::clipSlot; });
                check ("MIDI Map Mode in the Clip-launch layout marks the clip slots too", clips > 0, juce::String ((int) clips) + " of " + juce::String ((int) spots.size()) + " places");
                // (a track scrolled behind the return tracks: its fader and pan were marked on top of the returns' own)
                std::vector<mapmode::Spot> strips;
                std::copy_if (spots.begin(), spots.end(), std::back_inserter (strips), [] (const auto& p) {
                    return p.target.action == RemoteAction::parameter
                        && (p.target.param.kind == AutomationTargetKind::mixerVolume || p.target.param.kind == AutomationTargetKind::mixerPan);
                });
                juce::StringArray over;
                for (std::size_t i = 0; i < strips.size(); ++i)
                    for (auto j = i + 1; j < strips.size(); ++j)
                        if (strips[i].target.param.index != strips[j].target.param.index && strips[i].area.intersects (strips[j].area))
                            over.add (juce::String (strips[i].target.param.index) + " over " + juce::String (strips[j].target.param.index));
                check ("... and no insert's fader or pan is marked over another insert's", strips.size() > 20 && over.isEmpty(), juce::String ((int) strips.size()) + " marks" + (over.isEmpty() ? "" : ": ") + over.joinIntoString (", "));
            }
            if (shots.isNotEmpty())
                savePng (lynx::shot::snapshot (ui), shots + "-midi-map-cliplaunch.png");
            ui.setMapMode (remotemap::Mode::off);

            // ---- 4. an Akai Fire (issue #380)
            {
                ui.setMapMode (remotemap::Mode::off);
                ui.setClipLaunchWorkflow (false);
                const std::string fire = "FL STUDIO FIRE";
                auto opened = 0;
                std::vector<std::vector<std::uint8_t>> got; // what the device received
                std::mutex gotLock;                         // (from the thread that sends)
                io.onSend = nullptr;
                const auto oldList = io.listOutputs;
                const auto oldOpen = io.openOutput;
                std::string portId = "a";
                io.listOutputs = [&] { return std::vector<std::pair<std::string, std::string>> { { other, "x" }, { fire, portId } }; };
                io.openOutput = [&] (const std::string&) {
                    ++opened;
                    return ControllerIo::Opened { std::make_shared<int> (0), [&] (const std::uint8_t* b, std::size_t n) {
                                                     const std::lock_guard hold (gotLock);
                                                     got.emplace_back (b, b + n);
                                                 } };
                };
                const auto look = [&] { // LYNX's timer comes round, and what it sent has arrived
                    for (int i = 0; i < 4; ++i)
                    {
                        juce::Thread::sleep (32);
                        e.dispatchPendingMessages();
                        io.pump (false);
                        run (1);
                    }
                    juce::Thread::sleep (30);
                };
                struct Lights
                {
                    std::map<int, int> button;
                    std::array<std::array<int, 3>, 64> pad {};
                    int padMessages = 0, padsTold = 0, others = 0;
                };
                Lights lit;
                const auto read = [&] {
                    look();
                    const std::lock_guard hold (gotLock);
                    lit.padMessages = lit.padsTold = 0;
                    for (const auto& m : got)
                        if (m.size() == 3 && m[0] == 0xB0)
                            lit.button[m[1]] = m[2];
                        else if (m.size() > 8 && m[0] == 0xF0 && m[1] == 0x47 && m[3] == 0x43 && m[4] == 0x65)
                        {
                            ++lit.padMessages;
                            for (std::size_t i = 7; i + 4 < m.size(); i += 4, ++lit.padsTold)
                                lit.pad[m[i] & 63] = { m[i + 1], m[i + 2], m[i + 3] };
                        }
                        else
                            ++lit.others;
                    got.clear();
                };
                const auto dark = [&] (int pad) { return lit.pad[(std::size_t) pad] == std::array<int, 3> {}; };
                const auto down = [&] (int note) { e.injectMidiInput (juce::MidiMessage (0x90, note, 90), fire); };
                const auto up = [&] (int note) { e.injectMidiInput (juce::MidiMessage (0x80, note, 0), fire); };
                const auto press = [&] (int note) { down (note), look(), up (note), look(); };
                constexpr int pads = 0x36, stepKey = 0x2C, noteKey = 0x2D, performKey = 0x2F;

                Song s = Song::makeDefault();
                s.channels.resize (juce::jmin<std::size_t> (s.channels.size(), 4));
                const auto rows = (int) s.channels.size();
                s.patterns.assign (1, Pattern {});
                s.currentPattern = 0;
                s.patterns[0].lengthTicks = 12 * ticksPerStep; // a set length of twelve steps
                Note melody;
                melody.channel = 1;
                melody.key = 67;
                melody.length = 3 * ticksPerStep;
                s.patterns[0].notes = { melody };
                const auto steps = [&e] (int channel) {
                    auto n = 0;
                    for (const auto& note : e.getSong().activePattern().notes)
                        n += note.channel == channel ? 1 : 0;
                    return n;
                };

                io.configure (midiSettings, { other }, true);
                look();
                check ("Fire: none connected, no port opened", opened == 0 && got.empty());
                e.setSong (s);
                io.configure (midiSettings, { other, fire }, true);
                read();
                check ("Fire: found by its port's name, its own port opened", rows >= 2 && opened == 1 && io.outputOf (fire) == fire && lit.padsTold >= 64);
                check ("Fire: nothing but lights and pad colours was sent", lit.others == 0, juce::String (lit.others));
                check ("Fire: a set length of 12 steps: the four pads after it are dark", ! dark (11) && dark (12) && dark (15));
                press (pads);
                read();
                check ("Fire: a pad sets a step in the pattern, brighter than the others", steps (0) == 1 && e.getSong().activePattern().hasStep (0, 0)
                                                                                                  && lit.pad[0] != lit.pad[1]);
                press (pads + 12);
                check ("Fire: a pad after the end does nothing", steps (0) == 1 && e.getSong().activePattern().lengthTicks == 12 * ticksPerStep);
                press (pads);
                check ("Fire: the pad again takes the step away", steps (0) == 0);
                const auto before = e.getSong().activePattern().notes;
                press (pads + 16);
                press (pads + 17);
                check ("Fire: a melody's row keeps its notes", e.getSong().activePattern().notes == before && steps (1) == 1 && e.getSelectedChannel() == 1);
                press (noteKey);
                run (1);
                {
                    e.setSelectedChannel (0);
                    std::vector<float> l (256), r (256);
                    float* outs[] = { l.data(), r.data() };
                    juce::AudioIODeviceCallbackContext context;
                    auto peak = 0.0f;
                    look();
                    down (pads + 48); // (it sounds without the window's timer: nothing is pumped here)
                    for (int k = 0; k < 40; ++k)
                    {
                        e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
                        for (const auto v : l)
                            peak = juce::jmax (peak, std::abs (v));
                    }
                    up (pads + 48);
                    look();
                    check ("Fire: NOTE plays the selected channel at once", peak > 0.001f, juce::String (peak, 4));
                }
                press (stepKey);

                // links made by hand while the Fire was a plain controller: a pad, and knob 1 (CC 16)
                e.editSong ([] (Song& song) {
                    MidiLink pad (linkNoteBase + pads + 1, -1, { AutomationTargetKind::mixerPan, 1, 0, 0 });
                    MidiLink knob (0x10, -1, { AutomationTargetKind::mixerVolume, 2, 0, 0 });
                    song.midiLinks = { pad, knob };
                });
                read();
                const auto pan = e.getSong().mixer[1].pan, volume = e.getSong().mixer[2].volume;
                const auto channelVolume = e.getSong().channels[(std::size_t) e.getSelectedChannel()].volume;
                check ("Fire: a pad linked by hand has no light of the mode's", dark (1) && ! dark (2));
                down (pads + 1);
                look();
                e.injectMidiInput (juce::MidiMessage::controllerEvent (1, 0x10, 5), fire);
                look();
                check ("Fire: a pad and a knob linked by hand keep their links", std::abs (e.getSong().mixer[1].pan - pan) > 0.01f && std::abs (e.getSong().mixer[2].volume - volume) > 0.01f
                                                                                  && steps (0) == 0
                                                                                  && std::abs (e.getSong().channels[(std::size_t) e.getSelectedChannel()].volume - channelVolume) < 1.0e-6f);
                up (pads + 1);
                look();

                // PERFORM: nothing to play in the Pattern layout, the grid in Clip-launch
                press (performKey);
                press (pads);
                read();
                auto anyLit = false;
                for (int i = 0; i < 64; ++i)
                    anyLit = anyLit || ! dark (i);
                check ("Fire: PERFORM without clips on the screen: dark pads, the layout stays", ! anyLit && ! ui.isClipLaunchWorkflow());
                ui.setClipLaunchWorkflow (true);
                ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
                ui.setClipGridView (PlaylistArea::GridView::grid);
                ui.resized();
                e.editSong ([] (Song& song) {
                    Clip c;
                    c.kind = ClipKind::pattern;
                    c.pattern = 0;
                    c.length = 12 * ticksPerStep;
                    launcher::setClip (song, 0, 0, c);
                    song.clipGrid->globalQuant = LaunchQuant::none;
                });
                read();
                const auto gridShown = ui.clipGridShown();
                check ("Fire: PERFORM shows the clip grid", ! gridShown || ! dark (0));
                if (gridShown)
                {
                    press (pads);
                    run (8);
                    check ("Fire: a pad plays its clip", playing (0) == 0, juce::String (playing (0)));
                }
                else
                    log << "     (the clip grid is not on the screen here: its pads are tested in the core tests)\n";
                e.stop();
                ui.setClipLaunchWorkflow (false);
                press (stepKey);

                // another project: its own steps, none of the old one's
                press (pads + 3);
                read();
                const auto stepColour = lit.pad[3];
                e.setSong (s);
                read();
                check ("Fire: another project is drawn afresh", steps (0) == 0 && lit.pad[3] != stepColour);
                // pulled out and put back (the system gives its port another name inside)
                portId = "b";
                io.devicesChanged();
                read();
                check ("Fire: put back, everything is sent once more", opened == 2 && lit.padsTold == 64 && lit.button.count (0x2C) != 0, juce::String (lit.padsTold));
                read();
                check ("Fire: nothing changes, nothing is sent", lit.padMessages == 0);
                // the mode switched off (Controller type: Generic): lights out, and the pads are plain notes again
                auto generic = midiSettings;
                auto in = midiSettings.input (fire);
                in.name = fire;
                in.controller = controller::genericChoice;
                generic.inputs.push_back (in);
                io.configure (generic, { other, fire }, true);
                read();
                anyLit = false;
                for (int i = 0; i < 64; ++i)
                    anyLit = anyLit || ! dark (i);
                for (const auto& [number, value] : lit.button)
                    anyLit = anyLit || value != 0;
                check ("Fire: switched off, every light is out", ! anyLit && io.profileOf (fire) == nullptr);
                press (pads + 5);
                check ("Fire: ... and its pads are plain MIDI", steps (0) == 0 && got.empty());
                io.configure (midiSettings, {}, false);
                io.listOutputs = oldList;
                io.openOutput = oldOpen;
            }
            e.deviceCallback().audioDeviceStopped();
        }

        if (shots.isNotEmpty())
        {
            const auto language = i18n::current();
            for (const juce::String id : { "en", "de", "ru", "ja" })
            {
                i18n::apply (id);
                AudioEngine engine (false);
                GeneralOptions general;
                general.language = id;
                SettingsHooks hooks;
                hooks.getGeneral = [&general] { return general; };
                hooks.setGeneral = [&general] (const GeneralOptions& o) { general = o; };
                for (const int width : { 720, 560 })
                {
                    auto panel = makeSettingsPanel (engine, SettingsPage::midi, false, hooks);
                    panel->setSize (width, 700);
                    savePng (panel->createComponentSnapshot (panel->getLocalBounds(), true, 1.0f), shots + "-settings-midi-" + id + "-" + juce::String (width) + ".png");
                    // (the switch for Machine Control is further down: the search takes the page there)
                    check ("the MIDI page's MMC switch is found by its name (" + id + ")", settingsFindForSnapshot (*panel, tr ("Play, stop and record from MMC buttons (LYNX)")).matches > 0);
                    savePng (panel->createComponentSnapshot (panel->getLocalBounds(), true, 1.0f), shots + "-settings-mmc-" + id + "-" + juce::String (width) + ".png");
                }
                auto panel = makeSettingsPanel (engine, SettingsPage::extras, false, hooks);
                panel->setSize (720, 700);
                const auto row = tr ("MIDI Map Mode in the Pattern layout (LYNX)").upToFirstOccurrenceOf ("(LYNX)", false, false).trim(); // (the page's captions go without it)
                check ("the LYNX extras page has the MIDI Map Mode switch (" + id + ")", settingsFindForSnapshot (*panel, row).matches > 0);
                savePng (panel->createComponentSnapshot (panel->getLocalBounds(), true, 1.0f), shots + "-extras-" + id + ".png");
            }
            // the MIDI page as it opens, in every language: the three buttons under the devices as wide as their texts
            for (const auto& lang : i18n::languages())
            {
                i18n::apply (lang.id);
                AudioEngine engine (false);
                auto panel = makeSettingsPanel (engine, SettingsPage::midi);
                const std::function<juce::Button*(juce::Component&, const juce::String&)> button = [&button] (juce::Component& in, const juce::String& text) -> juce::Button* {
                    for (auto* c : in.getChildren())
                    {
                        if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == text)
                            return b;
                        if (auto* found = button (*c, text))
                            return found;
                    }
                    return nullptr;
                };
                auto wide = 0, wanted = 0, found = 0;
                for (const auto* text : { "Refresh device list", "Controller profiles folder", "How to connect a controller" })
                    if (auto* b = dynamic_cast<juce::TextButton*> (button (*panel, tr (text))))
                        ++found, wide += b->getWidth(), wanted += b->getBestWidthForHeight (b->getHeight());
                check ("the three buttons keep their texts on one line (" + juce::String (lang.id) + ")", found == 3 && wide >= wanted, juce::String (wide) + " wide, " + juce::String (wanted) + " wanted");
                savePng (panel->createComponentSnapshot (panel->getLocalBounds(), true, 1.0f), shots + "-midi-page-" + juce::String (lang.id) + ".png");
                if (juce::String (lang.id) == "en") // (the handbook's picture, website/assets/img/wiki/settings-midi.webp: from a Windows build)
                    savePng (panel->createComponentSnapshot (panel->getLocalBounds(), true, 2.0f), shots + "-midi-page-en@2x.png");
            }
            i18n::apply (language);
        }
        layoutstyle::setCurrent (layoutBefore);
        return result;
    }
