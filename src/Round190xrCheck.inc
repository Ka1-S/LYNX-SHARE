    // Round 190xr (0.1.35 batch B10: recording, I/O and collaboration). Included in the app class of Main.cpp;
    // --round190xrtest <report> [<shot prefix>] and --selftest "round190xr". No audio device, no network.
    //  1. Mixer › Disk recording: FL 2026's "Auto name playlist tracks" / "Group loop recorded takes" after Latency
    //     compensation, ticked by default, greyed while Auto-create audio clip is off; the two items FL hides are absent
    //     (REA round 190xr, docs/analise/REA_rodada190xr.md);
    //  2. step edit: Numpad * / Numpad / move the step-edit position only while step edit is on and the transport is
    //     stopped, and pass the key on otherwise (the key map's record.stepSkip / record.stepBack);
    //  3. Settings › General › Offline mode: the switch turns offline mode on and off at once (not written: the page is
    //     not persistent here); a web link in offline mode opens no browser and shows the address instead;
    //  4. the new texts are translated in every language;
    //  5. Settings › Audio's input latency / round trip line on a stand-in device with inputs.
    juce::String round190xrCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        struct Found
        {
            int index = -1;
            bool ticked = false, enabled = false;
            std::function<void()> action;
        };
        const auto find = [&plain] (const juce::PopupMenu& menu, const juce::String& text) {
            Found f;
            int k = 0;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next(); ++k)
                if (plain (it.getItem().text) == text)
                {
                    f.index = k;
                    f.ticked = it.getItem().isTicked;
                    f.enabled = it.getItem().isEnabled;
                    f.action = it.getItem().action;
                    break;
                }
            return f;
        };
        const auto subMenu = [&plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (plain (it.getItem().text) == text && it.getItem().subMenu != nullptr)
                    return it.getItem().subMenu.get();
            return nullptr;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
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
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };
        const auto onBackground = [] (const juce::Image& picture) {
            juce::Image out (juce::Image::ARGB, picture.getWidth(), picture.getHeight(), true);
            juce::Graphics g (out);
            g.fillAll (theme::colour::bg1); // (the Settings window's background: a page itself is transparent)
            g.drawImageAt (picture, 0, 0);
            return out;
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        // the app's look (the --round190xrtest route runs before any window set it), back as it was at the end
        const bool hadLook = &juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        AudioEngine eng (false);
        eng.setSong (Song::makeDefault());
        MainComponent mainUi (eng, false);
        mainUi.setSize (1600, 900);
        closeModals();

        // ---- 1. Mixer › Disk recording
        {
            auto o = eng.getRecordOptions();
            check ("Disk recording: FL 2026's defaults (auto name on, group on, auto-create clip on)", o.autoNameTracks && o.groupLoopTakes && o.autoCreateClip);
            auto& strips = mainUi.getMixerForSnapshot().getStripsForSnapshot();
            const auto menu = strips.buildMenu (1);
            const auto* disk = subMenu (menu, tr ("Disk recording"));
            check ("the Mixer menu has Disk recording", disk != nullptr);
            if (disk != nullptr)
            {
                if (shots.isNotEmpty())
                    saveMenus (juce::StringArray { "Disk recording" }, std::vector<juce::PopupMenu> { *disk }, shots + "-disk-recording.png");
                const auto lat = find (*disk, tr ("Line up recordings with the audio latency"));
                const auto name = find (*disk, tr ("Auto name playlist tracks"));
                const auto group = find (*disk, tr ("Group loop recorded takes"));
                check ("Auto name playlist tracks / Group loop recorded takes follow Latency compensation, in FL's order",
                       lat.index >= 0 && name.index == lat.index + 1 && group.index == name.index + 1,
                       juce::String (lat.index) + " " + juce::String (name.index) + " " + juce::String (group.index));
                check ("both ticked and enabled", name.ticked && group.ticked && name.enabled && group.enabled);
                check ("FL 2026's hidden items are not shown", find (*disk, "Ignore silent takes").index < 0
                                                                     && find (*disk, "Apply track level and mute when recording").index < 0);
                if (group.action != nullptr)
                    group.action();
                check ("Group loop recorded takes switches off", ! eng.getRecordOptions().groupLoopTakes);
                if (name.action != nullptr)
                    name.action();
                check ("Auto name playlist tracks switches off", ! eng.getRecordOptions().autoNameTracks);
            }
            o = eng.getRecordOptions();
            o.autoCreateClip = false;
            eng.setRecordOptions (o);
            const auto greyMenu = strips.buildMenu (1);
            if (const auto* grey = subMenu (greyMenu, tr ("Disk recording")); grey != nullptr)
            {
                const auto name = find (*grey, tr ("Auto name playlist tracks"));
                const auto group = find (*grey, tr ("Group loop recorded takes"));
                check ("greyed while Auto-create audio clip is off (FL's popup)", name.index >= 0 && group.index >= 0 && ! name.enabled && ! group.enabled);
            }
            o.autoCreateClip = o.autoNameTracks = o.groupLoopTakes = true;
            eng.setRecordOptions (o);
        }

        // ---- 2. step edit keys
        {
            // (no audio device here: the seek the keys ask for is taken as the audio thread would take it)
            const auto pos = [&eng] {
                auto& t = eng.getTransport();
                if (const auto target = t.seekRequest.exchange (-1.0); target >= 0.0)
                    t.positionTicks.store (target);
                return t.positionTicks.load();
            };
            const auto noteCount = [&eng] {
                std::size_t n = 0;
                for (const auto& pat : eng.getSong().patterns)
                    n += pat.notes.size();
                return n;
            };
            const auto notesBefore = noteCount();
            eng.setStepEdit (false);
            const auto before = pos();
            check ("Numpad * does nothing with step edit off (the key goes on)", ! mainUi.runActionForSnapshot ("record.stepSkip") && pos() == before);
            mainUi.runActionForSnapshot ("record.stepEdit");
            check ("step edit is on", eng.isStepEdit());
            const auto star = mainUi.keyPressed (juce::KeyPress (juce::KeyPress::numberPadMultiply));
            settle (20);
            const auto afterSkip = pos();
            check ("Numpad * skips one step forward", star && afterSkip > before, juce::String (before) + " -> " + juce::String (afterSkip));
            mainUi.keyPressed (juce::KeyPress (juce::KeyPress::numberPadMultiply));
            settle (20);
            const auto two = pos();
            check ("a second Numpad * skips another step of the same size", two > afterSkip && std::abs ((two - afterSkip) - (afterSkip - before)) < 0.5,
                   juce::String (afterSkip) + " -> " + juce::String (two));
            const auto slash = mainUi.keyPressed (juce::KeyPress (juce::KeyPress::numberPadDivide));
            settle (20);
            check ("Numpad / steps back one step", slash && std::abs (pos() - afterSkip) < 0.5, juce::String (pos()));
            mainUi.keyPressed (juce::KeyPress (juce::KeyPress::numberPadDivide));
            mainUi.keyPressed (juce::KeyPress (juce::KeyPress::numberPadDivide));
            settle (20);
            check ("Numpad / stops at the start", pos() <= before + 0.5, juce::String (pos()));
            check ("skips (rests) add no notes", noteCount() == notesBefore);
            mainUi.runActionForSnapshot ("record.stepEdit");
            check ("step edit is off again", ! eng.isStepEdit());
        }

        // ---- 3. Settings › General › Offline mode
        {
            const auto was = offline::fromSettings();
            offline::setFromSettings (false);
            SettingsHooks hooks;
            auto changed = 0;
            hooks.offlineChanged = [&changed] { ++changed; };
            auto page = makeGeneralPage (eng, hooks, false);
            page->setSize (760, 4200); // (taller than the page: every row is laid out, nothing scrolls)
            juce::ToggleButton* toggle = nullptr;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* t = dynamic_cast<juce::ToggleButton*> (child); t != nullptr && t->getButtonText() == tr ("Offline mode (no network connection at all)"))
                        toggle = t;
                    walk (*child);
                }
            };
            walk (*page);
            check ("Settings › General has the Offline mode switch", toggle != nullptr && toggle->isVisible());
            if (shots.isNotEmpty() && toggle != nullptr)
            {
                // the end of the page: Remote control, Updates (when this build has them) and Offline mode
                settle (60);
                const auto at = page->getLocalArea (toggle, toggle->getLocalBounds());
                const auto top = juce::jmax (0, at.getY() - 300);
                savePng (onBackground (lynx::shot::snapshot (*page, juce::Rectangle<int> (0, top, page->getWidth(), at.getBottom() + 60 - top))), shots + "-settings-general.png");
            }
            if (toggle != nullptr && ! offline::forced())
            {
                check ("it is off and can be switched", ! toggle->getToggleState() && toggle->isEnabled());
                toggle->triggerClick();
                settle (20);
                check ("switching it on turns offline mode on at once", offline::enabled() && offline::fromSettings() && changed == 1);
                // a web link in offline mode: no browser, a box with the address (copied), closed again here
                const auto opened = openWebLink ("https://lynx-share.com/wiki/");
                settle (30);
                auto* box = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
                check ("a web link in offline mode starts no browser and says so", ! opened && box != nullptr && box->getName() == tr ("Offline mode")
                                                                                       && offlineLinkText ("https://lynx-share.com/wiki/").contains ("https://lynx-share.com/wiki/"));
                closeModals();
                check ("no box is left open", juce::Component::getCurrentlyModalComponent() == nullptr);
                toggle->triggerClick();
                settle (20);
                check ("and off again", ! offline::enabled() && ! offline::fromSettings() && changed == 2);
            }

            offline::setFromSettings (was);
        }

        // ---- 5. Settings › Audio: the input latency and round trip line (row 800) on a stand-in device with two inputs
        //         (it never calls back: the page only reads the device's figures)
        {
            struct StandIn final : juce::AudioIODevice
            {
                StandIn() : juce::AudioIODevice ("Stand-in 2x2", "190xr stand-in") {}
                juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
                juce::StringArray getInputChannelNames() override { return { "In 1", "In 2" }; }
                juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
                juce::Array<int> getAvailableBufferSizes() override { return { 256 }; }
                int getDefaultBufferSize() override { return 256; }
                juce::String open (const juce::BigInteger& in, const juce::BigInteger& out, double, int) override
                {
                    ins = in;
                    outs = out;
                    opened = true;
                    return {};
                }
                void close() override { opened = false; }
                bool isOpen() override { return opened; }
                void start (juce::AudioIODeviceCallback* cb) override { playing = cb != nullptr; }
                void stop() override { playing = false; }
                bool isPlaying() override { return playing; }
                juce::String getLastError() override { return {}; }
                int getCurrentBufferSizeSamples() override { return 256; }
                double getCurrentSampleRate() override { return 48000.0; }
                int getCurrentBitDepth() override { return 32; }
                juce::BigInteger getActiveOutputChannels() const override { return outs; }
                juce::BigInteger getActiveInputChannels() const override { return ins; }
                int getOutputLatencyInSamples() override { return 96; }
                int getInputLatencyInSamples() override { return 96; }
                juce::BigInteger ins, outs;
                bool opened = false, playing = false;
            };
            struct StandInType final : juce::AudioIODeviceType
            {
                StandInType() : juce::AudioIODeviceType ("190xr stand-in") {}
                void scanForDevices() override {}
                juce::StringArray getDeviceNames (bool) const override { return juce::StringArray ("Stand-in 2x2"); }
                int getDefaultDeviceIndex (bool) const override { return 0; }
                int getIndexOfDevice (juce::AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
                bool hasSeparateInputsAndOutputs() const override { return false; }
                juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
                {
                    return out == "Stand-in 2x2" ? new StandIn() : nullptr;
                }
            };
            AudioEngine audio (false);
            auto& devices = audio.getDeviceManager();
            devices.addAudioDeviceType (std::make_unique<StandInType>());
            devices.setCurrentAudioDeviceType ("190xr stand-in", true);
            auto setup = devices.getAudioDeviceSetup();
            setup.outputDeviceName = setup.inputDeviceName = "Stand-in 2x2";
            setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
            setup.inputChannels.setRange (0, 2, true);
            setup.outputChannels.setRange (0, 2, true);
            const auto opened = devices.setAudioDeviceSetup (setup, true);
            check ("the stand-in device opens with two inputs", opened.isEmpty() && devices.getCurrentAudioDevice() != nullptr, opened);
            {
                auto page = makeAudioPage (audio, false);
                page->setSize (760, 1400);
                settle (60);
                juce::String line;
                std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                    for (auto* child : c.getChildren())
                    {
                        if (auto* l = dynamic_cast<juce::Label*> (child); l != nullptr && l->getText().startsWith (tr ("Input latency {0} ms").upToFirstOccurrenceOf ("{0}", false, false)))
                            line = l->isVisible() ? l->getText() : "(hidden) " + l->getText();
                        walk (*child);
                    }
                };
                walk (*page);
                // the stand-in's 96 samples at 48 kHz = 2.0 ms each way, as the engine counts them (round 190zn, 190zm finding 3:
                // the page added one buffer per direction, 7.3 / 14.7 ms); with no ping the round trip is the two together
                check ("Settings › Audio shows the input latency and the round trip (row 800)",
                       line == tr ("Input latency {0} ms", { "2.0" }) + juce::String::fromUTF8 ("   \xc2\xb7   ") + tr ("round trip {0} ms (driver's figures)", { "4.0" }), line);
                if (shots.isNotEmpty())
                    savePng (onBackground (lynx::shot::snapshot (*page, juce::Rectangle<int> (0, 0, 760, 560))), shots + "-settings-audio.png");
            }
            devices.closeAudioDevice();
        }

        // ---- 4. translations
        {
            const auto before = i18n::current();
            juce::StringArray untranslated;
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const char* key : { "Auto name playlist tracks", "Group loop recorded takes", "Step edit: skip forward a step (a rest; held notes get longer)",
                                         "Step edit: step back", "Offline mode", "Offline mode (no network connection at all)",
                                         "Input latency {0} ms", "round trip {0} ms (measured)", "round trip {0} ms (driver's figures)",
                                         "The last automatic check failed on {0} ({1}). Check now tries again.",
                                         "On for this run: LYNX SHARE was started with LYNX_OFFLINE or --offline.",
                                         "Offline mode is on, so LYNX SHARE did not open your web browser. The link is copied, to paste where you like:",
                                         "PipeWire did not connect LYNX SHARE to {0}",
                                         "Nothing plays or records. Is the session manager (WirePlumber) running? Start it, or choose ALSA in Settings › Audio." })
                    if (tr (key) == juce::String (key))
                        untranslated.add (lang + ": " + key);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty(), untranslated.joinIntoString (", "));
        }

        closeModals();
        layoutstyle::setCurrent (layoutBefore);
        if (! hadLook)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
#endif
    }
