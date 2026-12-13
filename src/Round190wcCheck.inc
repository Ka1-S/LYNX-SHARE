    // Round 190wc (0.1.35's first bug fixes): #457 the wheel setting on the Playlist's Master row and the other knobs that
    // skipped it, #459 a pin in the » menu takes a right-click as its chip does, #460 the Pinned actions list scrolls, #455
    // Simple's round + at the top of its track headers and Add › an instrument as a new track. #446 (Playlist mutes heard at
    // once) and #450 (program changes under the plugin's lock) are tests/Bugs035_190wcTests.inc and --programrace190wc.
    // Included in the app class of Main.cpp; --round190wctest <report> [<shot prefix>] and --selftest "round190wc".
    // Every menu it opens is dismissed before it returns.
    juce::String round190wcCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (shots);
        log << "skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto closeMenus = [&settle] {
            juce::PopupMenu::dismissAllActiveMenus();
            settle (60);
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (20);
        };
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto event = [&source] (juce::Component& c, juce::Point<int> p, juce::ModifierKeys mods) {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p.toFloat(), now, 1, false);
        };
        const auto notch = [] (float dy) { return juce::MouseWheelDetails { 0.0f, dy, false, false, false }; };
        const auto snap = [&shots] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (shots.isEmpty())
                return;
            for (const auto scale : { 1.0f, 1.5f })
            {
                const auto im = c.createComponentSnapshot (area, true, scale);
                const juce::File file (shots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
                file.deleteFile();
                juce::PNGImageFormat png;
                if (auto out = file.createOutputStream())
                    png.writeImageToStream (im, *out);
            }
        };
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            int wheel = knobwheel::mode();
            bool rows = mixerrows::shown, top = mixerrows::atTop, pinned = mixerrows::pinned, zones = wheelzones::enabled();
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                knobwheel::mode() = wheel;
                mixerrows::shown = rows;
                mixerrows::atTop = top;
                mixerrows::pinned = pinned;
                wheelzones::setEnabled (zones);
            }
        } keep;

        // ===== #457: "Mouse wheel on knobs and faders" on the Playlist's Master row (and the knobs that skipped it) ==========
        {
            mixerrows::shown = true;
            mixerrows::atTop = false;
            mixerrows::pinned = true;
            AudioEngine engine (false);
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 700);
            playlist.setVisible (true);
            playlist.refreshViewOptions();
            auto* rows = playlist.getMixerRowsForSnapshot();
            check ("#457 the Master row shows", rows != nullptr && rows->isVisible() && ! rows->insertsShown().empty() && rows->insertsShown().front() == 0);
            if (rows != nullptr && ! rows->insertsShown().empty())
            {
                const auto at = rows->faderArea (0).getCentre();
                const auto volume = [&engine] { return engine.getSong().mixer[0].volume; };
                const auto turned = [&] (int mode, juce::ModifierKeys mods) {
                    knobwheel::mode() = mode;
                    engine.editSong ([] (Song& s) { s.mixer[0].volume = 0.5f; }, false);
                    rows->mouseWheelMove (event (*rows, at, mods), notch (0.25f));
                    return std::abs (volume() - 0.5f) > 1.0e-6f;
                };
                const auto ctrl = juce::ModifierKeys (juce::ModifierKeys::ctrlModifier), none = juce::ModifierKeys();
                check ("#457 Always: the plain wheel turns the Master row's fader (FL)", turned (knobwheel::always, none));
                check ("#457 Only with Ctrl held: the plain wheel leaves it alone (the issue)", ! turned (knobwheel::withCtrl, none));
                check ("#457 Only with Ctrl held: Ctrl+wheel turns it", turned (knobwheel::withCtrl, ctrl));
                check ("#457 Never: neither turns it", ! turned (knobwheel::never, none) && ! turned (knobwheel::never, ctrl));
            }
            // the toolbar's master pitch knob (it turned with any wheel)
            toolbar::MasterKnob pitch (engine, toolbar::MasterKnob::Kind::pitch);
            pitch.setBounds (0, 0, 40, 40);
            const auto pitched = [&] (int mode, juce::ModifierKeys mods) {
                knobwheel::mode() = mode;
                engine.editSong ([] (Song& s) { s.masterPitch = 0.0f; }, false);
                pitch.mouseWheelMove (event (pitch, { 20, 20 }, mods), notch (0.25f));
                return engine.getSong().masterPitch;
            };
            check ("#457 the master pitch knob: Always turns it a semitone a notch", std::abs (pitched (knobwheel::always, {}) - 100.0f) < 0.01f,
                   juce::String (pitched (knobwheel::always, {})));
            check ("#457 the master pitch knob: Only with Ctrl held leaves the plain wheel alone", pitched (knobwheel::withCtrl, {}) == 0.0f);
            check ("#457 ... and Ctrl+wheel turns it a semitone (Ctrl is not fine there)",
                   std::abs (pitched (knobwheel::withCtrl, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier)) - 100.0f) < 0.01f);
            check ("#457 the master pitch knob: Never", pitched (knobwheel::never, {}) == 0.0f);
            knobwheel::mode() = keep.wheel;
        }

        // ===== #459: a pin in the » menu: a right-click opens its own menu; a click runs it ==================================
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            settle (60);
            const auto zonesWere = wheelzones::enabled();
            ui.pinActionForSnapshot ("extra:playlist.wheelZones", "Wheel zones");
            ui.pinActionForSnapshot ("menu:Nope > Nothing", "Gone");
            settle (40);
            const auto menu = ui.pinnedActionsMenuForSnapshot();
            std::vector<juce::PopupMenu::Item> items;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                items.push_back (it.getItem());
            check ("#459 the pins' menu lists both pins and Pinned actions...", items.size() >= 3 && items[0].text == "Wheel zones" && items[1].text == "Gone",
                   juce::String ((int) items.size()));
            if (items.size() >= 2)
            {
                auto* run = items[0].customComponent.get();
                auto* gone = items[1].customComponent.get();
                check ("#459 each pin is drawn by the pin item (it hears the button)", run != nullptr && gone != nullptr);
                if (run != nullptr && gone != nullptr)
                {
                    run->setBounds (0, 0, 300, 24);
                    gone->setBounds (0, 0, 300, 24);
                    const auto runsBefore = ui.pinsRun190wc;
                    // the right button: the menu triggers the item (JUCE: any button's release), the item opens the pin's menu
                    ui.lastPinMenu190wc = -1;
                    run->mouseDown (event (*run, { 20, 12 }, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier)));
                    if (items[0].action)
                        items[0].action();
                    settle (40);
                    check ("#459 a right-click on a pin in the menu opens its menu (Run, Rename..., Move, Unpin)", ui.lastPinMenu190wc == 0);
                    check ("#459 ... and does not run it", ui.pinsRun190wc == runsBefore && wheelzones::enabled() == zonesWere);
                    if (shots.isNotEmpty())
                        if (auto* shown = juce::Component::getCurrentlyModalComponent())
                            snap (*shown, shown->getLocalBounds(), "pin-menu-from-overflow");
                    closeMenus();
                    // the left button: it runs, as before
                    run->mouseDown (event (*run, { 20, 12 }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)));
                    if (items[0].action)
                        items[0].action();
                    settle (60);
                    check ("#459 a click on it still runs it", ui.pinsRun190wc == runsBefore + 1 && wheelzones::enabled() != zonesWere);
                    wheelzones::setEnabled (zonesWere);
                    // a greyed pin (its action is gone): the menu never triggers it, its right-click opens its menu from the item
                    ui.lastPinMenu190wc = -1;
                    gone->mouseDown (event (*gone, { 20, 12 }, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier)));
                    gone->mouseUp (event (*gone, { 20, 12 }, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier)));
                    settle (60);
                    check ("#459 a greyed pin's right-click opens its menu too (to Rename or Unpin it)", ui.lastPinMenu190wc == 1 && ! items[1].isEnabled);
                    closeMenus();
                }
            }
            closeMenus();
        }

        // ===== #460: the Pinned actions list scrolls ========================================================================
        {
            toolbarlayout::Layout layout;
            for (int i = 0; i < 30; ++i)
                layout.pins.push_back ({ "extra:pin" + std::to_string (i), "Pin " + std::to_string (i + 1), false });
            toolbar::CustomizePanel::Host host;
            host.layout = [&layout] { return layout; };
            host.setLayout = [&layout] (const toolbarlayout::Layout& l) { layout = l; };
            host.renamePin = [] (int) {};
            toolbar::CustomizePanel panel (host, 1);
            const auto shown = panel.pinRowsShown();
            check ("#460 the list uses the page's height (it stopped at 12 rows)", shown > 12 && shown < 30, juce::String (shown));
            check ("#460 it starts at the first pin", panel.pinsScrolled() == 0);
            snap (panel, panel.getLocalBounds(), "pins-list-top");
            panel.mouseWheelMove (event (panel, { 100, panel.getHeight() / 2 }, {}), notch (-0.25f));
            check ("#460 the wheel scrolls it (three rows a notch)", panel.pinsScrolled() == 3, juce::String (panel.pinsScrolled()));
            panel.selectPin (29);
            check ("#460 the last pin selected comes into view", panel.pinsScrolled() == 30 - shown, juce::String (panel.pinsScrolled()));
            snap (panel, panel.getLocalBounds(), "pins-list-bottom");
            panel.selectPin (0);
            check ("#460 and the first one again", panel.pinsScrolled() == 0);
            const auto down = juce::KeyPress (juce::KeyPress::downKey);
            for (int k = 0; k < shown + 2; ++k)
                panel.keyPressed (down);
            check ("#460 the arrow keys walk the pins and the list follows", panel.pinsScrolled() == 3, juce::String (panel.pinsScrolled()));
        }

        // ===== #455: Simple: the round + at the top of the track headers; Add › an instrument makes a track =================
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::simple);
            settle (80);
            auto& playlist = ui.getPlaylistForSnapshot();
            auto* plus = playlist.getAddTrackButtonForSnapshot();
            check ("#455 Simple: the + at the top of the track headers shows", plus != nullptr && plus->isVisible() && plus->getComponentID() == "simple.addTrack");
            check ("#455 Simple: no \"+ Add track\" in the Playlist's title bar any more", [&ui] {
                std::function<bool (juce::Component&)> has = [&has] (juce::Component& c) {
                    if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->isVisible() && b->getButtonText() == "+ " + tr ("Add track"))
                        return true;
                    for (auto* child : c.getChildren())
                        if (has (*child))
                            return true;
                    return false;
                };
                return ! has (ui);
            }());
            if (plus != nullptr)
                snap (playlist, playlist.getLocalBounds().withHeight (juce::jmin (playlist.getHeight(), 260)).withWidth (420), "simple-plus");
            // Add › the first LYNX instrument (any one the menu offers)
            const auto channelsBefore = offline.getSong().channels.size();
            const auto menu = ui.barMenuForCheck (2, trc ("@menu bar: Add"));
            std::function<const juce::PopupMenu::Item* (const juce::PopupMenu&)> firstInstrument = [&] (const juce::PopupMenu& m) -> const juce::PopupMenu::Item* {
                for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                {
                    const auto& item = it.getItem();
                    if (item.subMenu != nullptr && ! item.text.contains ("Plugin"))
                        if (const auto* found = firstInstrument (*item.subMenu))
                            return found;
                    if (item.subMenu == nullptr && item.isEnabled && item.action && item.text.containsIgnoreCase ("synth") && ! item.text.contains ("..."))
                        return &item;
                }
                return nullptr;
            };
            const auto* synth = firstInstrument (menu);
            check ("#455 Simple: Add lists the instruments", synth != nullptr);
            if (synth != nullptr)
            {
                log << "     Add › " << synth->text << "\n";
                synth->action();
                settle (120);
                closeMenus();
                const auto& song = offline.getSong();
                const auto made = (int) song.channels.size() - 1;
                bool ownTrack = false;
                for (const auto& t : song.playlistTracks)
                    ownTrack = ownTrack || (t.channel == made && t.mode == PlaylistTrackMode::instrument);
                check ("#455 Simple: Add › an instrument adds its channel", song.channels.size() == channelsBefore + 1,
                       juce::String ((int) channelsBefore) + " -> " + juce::String ((int) song.channels.size()));
                check ("#455 Simple: ... on a new track of its own (not only in the Channel rack)", ownTrack);
            }
            closeMenus();
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            settle (40);
            check ("#455 the Pattern layout keeps FL's + (no Simple id)", plus != nullptr && plus->isVisible() && plus->getComponentID().isEmpty());
        }
        closeMenus();
        return result;
#endif
    }
