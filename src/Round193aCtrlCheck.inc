    // Round 193a (issues #497, #447): MIDI controllers in the real window, with an engine that plays without a device.
    //  1. an Akai APC Key 25 mk2 by its port name: Shift + Play turns the pads to clips, a pad plays its clip, the lights
    //     follow, Stop All Clips stops; another device gets nothing sent; MIDI Machine Control works from any device; the
    //     device is pulled out while a clip plays;
    //  2. the Pattern layout: MIDI Map Mode is in the Options menu and works, Ctrl+M stays the metronome, a key mapped in the
    //     project does not act there until "Key Map Mode in the Pattern layout" is on.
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
                }
                auto panel = makeSettingsPanel (engine, SettingsPage::extras, false, hooks);
                panel->setSize (720, 700);
                settingsFindForSnapshot (*panel, tr ("MIDI Map Mode in the Pattern layout (LYNX)"));
                savePng (panel->createComponentSnapshot (panel->getLocalBounds(), true, 1.0f), shots + "-extras-" + id + ".png");
            }
            i18n::apply (language);
        }
        layoutstyle::setCurrent (layoutBefore);
        return result;
    }
