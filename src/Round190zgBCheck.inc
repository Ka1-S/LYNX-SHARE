    // Round 190zg-b (0.1.35 UX and layouts part 3, sub-round B): the Audio editor's and the Tracker's keys from the key map
    // (C-audioEditor 39ca92, C-tracker 0ab5c1), the context menus of the selection in the command palette (K-a11yKeyboard
    // 8571de), what a screen reader reads from knobs, Channel rack rows and Mixer strips (K-a11yScreenReader d5a8e4), the
    // Mixer's keyboard focus ring (C-mixer f869ab) and FL's Channel rack options (C-channelRack fa277b: Auto resize, Focus
    // selected channel on playback, the button splitter). Included in the app class of Main.cpp; --round190zgbtest <report>
    // [<shot prefix>] and --selftest "round190zgb". Opens no menu on screen and leaves no modal behind. Shots (with a prefix):
    // <prefix>-<name>.png and @150.png.
    juce::String zgbShots;
    void zgbSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (zgbShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (zgbShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }
    void zgbSnapMenu (const juce::PopupMenu& menu, const juce::String& name)
    {
        if (zgbShots.isEmpty())
            return;
        const auto im = columnMenuImage (menu);
        const juce::File file (zgbShots + "-" + name + ".png");
        file.deleteFile();
        juce::PNGImageFormat png;
        if (auto out = file.createOutputStream())
            png.writeImageToStream (im, *out);
    }

    juce::String round190zgbCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zgbShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
               #if JUCE_LINUX || JUCE_WINDOWS // (juce::detail's pump is declared for these two only)
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #endif
                juce::Thread::sleep (2);
            }
        };
        // (the item with a key column first: the Undo history submenu lists the edits done, "Normalize" among them)
        const auto findItem = [] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            const juce::PopupMenu::Item* plain = nullptr;
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (it.getItem().text.upToFirstOccurrenceOf ("\t", false, false).trim() == text)
                {
                    if (it.getItem().text.containsChar ('\t'))
                        return &it.getItem();
                    if (plain == nullptr)
                        plain = &it.getItem();
                }
            return plain;
        };
        const auto keysOf = [] (const juce::PopupMenu::Item* item) {
            return item != nullptr && item->text.containsChar ('\t') ? item->text.fromFirstOccurrenceOf ("\t", false, false).trim() : juce::String();
        };
        const auto before = layoutstyle::current();
        const auto pianoBefore = EditorGlobals::get().typingPiano;
        const auto* mapBefore = ui::keytext::liveMap();

        // ---- C-audioEditor 39ca92: the Audio editor's keys are the key map's (Edison's defaults), its menus show them,
        // a remap moves both, and a plain letter is the typing keyboard's while that is on (R no longer records at once)
        {
            keys::KeyMap map;
            ui::keytext::setKeyMap (&map);
            AudioEngine offline (false);
            audioedit::Document doc;
            doc.title = "Tone";
            doc.audio.sampleRate = 44100.0;
            doc.audio.channels.assign (2, std::vector<float> ((std::size_t) 44100, 0.1f));
            if (auto editor = makeAudioEditorForSnapshot (offline, std::move (doc), false))
            {
                editor->setSize (1100, 560);
                auto menu = audioEditorMainMenuForSnapshot (*editor);
                const auto normalize = keysOf (findItem (menu, tr ("Normalize")));
                check ("39ca92 Normalize shows Edison's key from the key map", normalize == ui::keytext::action ("audioEditor.normalize") && normalize.isNotEmpty(), normalize);
                check ("39ca92 Reverse shows Edison's Alt+Left", keysOf (findItem (menu, tr ("Reverse"))) == ui::keytext::action ("audioEditor.reverse"),
                       keysOf (findItem (menu, tr ("Reverse"))));
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();) // (the Tools menu: Normalize, Reverse... with their keys)
                    if (it.getItem().subMenu != nullptr && it.getItem().text == tr ("Tools"))
                        zgbSnapMenu (*it.getItem().subMenu, "audio-editor-tools-menu");
                EditorGlobals::get().typingPiano = true;
                check ("39ca92 with the typing keyboard on, R is a note (not Record)", ! editor->keyPressed (juce::KeyPress ('r')));
                check ("39ca92 with the typing keyboard on, S is a note", ! editor->keyPressed (juce::KeyPress ('s')));
                // (commandModifier, here and in the remap below: Ctrl on Linux / Windows, Cmd on macOS, where the key map's
                // Ctrl+N is Cmd+N (the menu shows ⌘N) and Control+N is a plain letter to the typing keyboard; integration 5:
                // the App macOS self-test)
                check ("39ca92 with the typing keyboard on, Ctrl+N still normalizes", editor->keyPressed (juce::KeyPress ('n', juce::ModifierKeys::commandModifier, 0)));
                EditorGlobals::get().typingPiano = false;
                check ("39ca92 with the typing keyboard off, S switches the spectrogram (Edison's S)", editor->keyPressed (juce::KeyPress ('s')));
                editor->keyPressed (juce::KeyPress ('s')); // (back)
                // remapped: Normalize on Ctrl+Shift+N — the menu shows it, Ctrl+N does nothing, the new key acts
                map.setChords ("audioEditor.normalize", { keys::Chord { 'N', (std::uint8_t) (keys::ctrl | keys::shift) } });
                menu = audioEditorMainMenuForSnapshot (*editor);
                const auto moved = keysOf (findItem (menu, tr ("Normalize")));
                check ("39ca92 a remapped key shows in the menu", moved == ui::keytext::action ("audioEditor.normalize") && moved.contains ("N") && moved != normalize, moved);
                check ("39ca92 the old key stops acting", ! editor->keyPressed (juce::KeyPress ('n', juce::ModifierKeys::commandModifier, 0)));
                check ("39ca92 the new key acts", editor->keyPressed (juce::KeyPress ('n', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)));
                check ("39ca92 the key map's action runs the editor's code", audioEditorKeyActionForCheck (*editor, "audioEditor.zoomOutFull"));
            }
            else
                check ("39ca92 an Audio editor is made", false);
            ui::keytext::setKeyMap (mapBefore);
            EditorGlobals::get().typingPiano = pianoBefore;
        }

        // ---- C-tracker 0ab5c1: the Tracker's keys are key-map actions; a remap moves them
        {
            keys::KeyMap map;
            ui::keytext::setKeyMap (&map);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            TrackerComponent tracker (engine);
            tracker.setSize (1000, 600);
            const auto octave = TrackerComponent::octave;
            tracker.keyForCheck (juce::KeyPress (juce::KeyPress::numberPadMultiply));
            check ("0ab5c1 Numpad * is Octave up", TrackerComponent::octave == juce::jmin (octave + 1, 8) || octave >= 8,
                   juce::String (octave) + " -> " + juce::String (TrackerComponent::octave));
            map.setChords ("tracker.octaveUp", { keys::Chord { keys::numpadMultiply, keys::shift } });
            const auto now = TrackerComponent::octave;
            tracker.keyForCheck (juce::KeyPress (juce::KeyPress::numberPadMultiply));
            check ("0ab5c1 after a remap the old key does nothing", TrackerComponent::octave == now);
            tracker.keyForCheck (juce::KeyPress (juce::KeyPress::numberPadMultiply, juce::ModifierKeys::shiftModifier, 0));
            check ("0ab5c1 the new key moves the octave", TrackerComponent::octave != now || now >= 8);
            map.setChords ("tracker.clear", { keys::Chord { keys::del, keys::shift } });
            zgbSnap (tracker, {}, "tracker-legend-remapped");
            TrackerComponent::octave = octave;
            ui::keytext::setKeyMap (mapBefore);
        }

        // ---- K-a11yKeyboard 8571de, C-mixer f869ab, C-channelRack fa277b: in the main window
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            main->showPanelsForSnapshot ({ workspace::Panel::channelRack, workspace::Panel::mixer });
            settle (60);
            auto& rack = main->getRackForSnapshot();
            engine.setSelectedChannel (0);
            const auto channelName = lynx::utf8text::toJuce (engine.getSong().channels.front().name);
            auto items = main->paletteItemsForCheck();
            const auto where = tr ("Channel Rack") + " > " + tr ("Channel: {0}", { channelName });
            const PaletteItem* graph = nullptr;
            int rackRows = 0, mixerRows = 0;
            for (const auto& p : items)
            {
                const auto w = lynx::utf8text::toJuce (p.entry.where);
                if (w == where)
                {
                    ++rackRows;
                    if (lynx::utf8text::toJuce (p.entry.text) == tr ("Graph editor"))
                        graph = &p;
                }
                if (w.startsWith (tr ("Mixer") + " > " + tr ("Mixer: {0}", { juce::String() }).trim()))
                    ++mixerRows;
            }
            check ("8571de the selected channel's menu items are palette rows", rackRows >= 10, juce::String (rackRows));
            check ("8571de the selected mixer track's menu items are palette rows", mixerRows >= 10, juce::String (mixerRows));
            if (graph != nullptr && graph->run)
            {
                const auto lanes = rack.areGraphLanesShown();
                graph->run();
                check ("8571de a palette row runs the menu item's code (Graph editor)", rack.areGraphLanesShown() != lanes);
                if (rack.areGraphLanesShown() != lanes)
                    rack.toggleGraphLanes();
            }
            else
                check ("8571de the channel menu's Graph editor is in the palette", false);
            {
                std::unique_ptr<ActionSearchOverlay> overlay = std::make_unique<ActionSearchOverlay> (main->paletteItemsForCheck());
                main->addAndMakeVisible (*overlay);
                overlay->setBounds (main->getLocalBounds());
                overlay->setQueryAndSelectForCheck (tr ("Graph editor"), 0);
                settle (30);
                zgbSnap (*main, {}, "palette-context-rows");
                main->removeChildComponent (overlay.get());
            }

            // C-channelRack fa277b: the Options items, FL's order and defaults
            const PaletteItem* minimum = nullptr;
            const PaletteItem* focus = nullptr;
            for (const auto& p : items)
            {
                const auto w = lynx::utf8text::toJuce (p.entry.where);
                const auto t = lynx::utf8text::toJuce (p.entry.text);
                if (w == tr ("Channel Rack") + " > " + tr ("Auto resize") && t == tr ("Minimum height"))
                    minimum = &p;
                if (w == tr ("Channel Rack") && t == tr ("Focus selected channel on playback"))
                    focus = &p;
            }
            check ("fa277b Auto resize › Minimum height is there, ticked (FL's default)", minimum != nullptr && minimum->entry.state == tr ("on").toStdString());
            check ("fa277b Focus selected channel on playback is there, off", focus != nullptr && focus->entry.state.empty());
            check ("fa277b the splitter's range is FL's (92 % to 412 %)", ui::RackNameGrip::percentFor (1) == 92 && ui::RackNameGrip::percentFor (100000) == 412
                                                                             && ui::RackNameGrip::percentFor (150) == 100);
            check ("fa277b a drag let go near a stop takes the stop, else a custom width", ui::RackNameGrip::snapped (199) == 200 && ui::RackNameGrip::snapped (150) == 150);
            {
                const auto widthBefore = ChannelRackComponent::buttonWidthPercent;
                rack.setButtonWidth (250);
                check ("fa277b a custom width sets the buttons' width", ChannelRackComponent::nameWidth == ChannelRackComponent::widthForPercent (250));
                rack.setButtonWidth (widthBefore);
            }
            zgbSnap (main->getWorkspaceForSnapshot(), main->getWorkspaceForSnapshot().getPanelBounds (workspace::Panel::channelRack), "rack-title-grip");
            {
                // the rack's title-bar menu and its Auto resize submenu, for the pair with FL's fl28c / fl29-31 captures
                const auto rackMenu = main->rackMenuForSnapshot();
                zgbSnapMenu (rackMenu, "rack-menu");
                for (juce::PopupMenu::MenuItemIterator it (rackMenu); it.next();)
                    if (it.getItem().subMenu != nullptr && it.getItem().text == tr ("Auto resize"))
                        zgbSnapMenu (*it.getItem().subMenu, "rack-auto-resize-menu");
            }

            // C-mixer f869ab: the keys move the selected strip and show its focus ring; a click hides it
            auto& mixer = main->getMixerForSnapshot();
            auto& strips = mixer.getStripsForSnapshot();
            mixer.selectTrack (1);
            check ("f869ab no focus ring before the keys are used", ! strips.keyRingShownForCheck());
            mixer.runAction ("mixer.selectNext");
            check ("f869ab Right selects the next strip", strips.getSelectedTrack() == 2, juce::String (strips.getSelectedTrack()));
            check ("f869ab the keys show the focus ring", strips.keyRingShownForCheck());
            zgbSnap (main->getWorkspaceForSnapshot(), main->getWorkspaceForSnapshot().getPanelBounds (workspace::Panel::mixer), "mixer-focus-ring");
            {
                const juce::MouseEvent click (juce::Desktop::getInstance().getMainMouseSource(), { 5.0f, 5.0f }, {}, juce::MouseInputSource::defaultPressure,
                                              0.0f, 0.0f, 0.0f, 0.0f, &strips, &strips, juce::Time::getCurrentTime(), { 5.0f, 5.0f },
                                              juce::Time::getCurrentTime(), 1, false);
                strips.mouseDown (click);
                strips.mouseUp (click);
                check ("f869ab a click hides the focus ring", ! strips.keyRingShownForCheck());
            }

            // ---- K-a11yScreenReader d5a8e4: on screen, a reader's walk of the Channel rack and the Mixer strips
            main->addToDesktop (juce::ComponentPeer::windowIsTemporary);
            main->setVisible (true);
            settle (60);
            if (auto* handler = rack.getAccessibilityHandler())
            {
                std::vector<a11y::Node> nodes;
                a11y::walk (*handler, nodes);
                int items190 = 0, sliders = 0, toggles = 0;
                juce::String firstTitle, firstVolume;
                for (const auto& n : nodes)
                {
                    if (n.role == juce::AccessibilityRole::listItem)
                    {
                        if (items190++ == 0)
                            firstTitle = n.title;
                    }
                    if (n.role == juce::AccessibilityRole::slider)
                    {
                        ++sliders;
                        if (n.title.endsWith (tr ("Volume")) && firstVolume.isEmpty())
                            firstVolume = n.value;
                    }
                    if (n.role == juce::AccessibilityRole::toggleButton)
                        ++toggles;
                }
                const auto channels = (int) engine.getSong().channels.size();
                check ("d5a8e4 the rack is a list named Channel Rack", handler->getRole() == juce::AccessibilityRole::list && handler->getTitle() == tr ("Channel Rack"));
                check ("d5a8e4 one list item per channel, named as the channel", items190 == channels && firstTitle == channelName, juce::String (items190) + " " + firstTitle);
                check ("d5a8e4 each row has its pan and volume sliders and its mute switch", sliders == 2 * channels && toggles == channels,
                       juce::String (sliders) + " / " + juce::String (toggles));
                check ("d5a8e4 a volume slider reads the hint's value text", firstVolume.endsWith ("%"), firstVolume);
                // a reader sets the volume and selects the second channel
                for (auto* row : handler->getChildren())
                    if (row != nullptr && row->getTitle() == channelName)
                        for (auto* knob : row->getChildren())
                            if (knob != nullptr && knob->getRole() == juce::AccessibilityRole::slider && knob->getTitle().endsWith (tr ("Volume")))
                                if (auto* value = knob->getValueInterface())
                                {
                                    value->setValue (0.5);
                                    check ("d5a8e4 a reader sets the channel's volume", std::abs (engine.getSong().channels.front().volume - 0.5f) < 1e-4f,
                                           juce::String (engine.getSong().channels.front().volume));
                                }
                const auto children = handler->getChildren();
                if (children.size() > 1 && children[1] != nullptr)
                {
                    children[1]->getActions().invoke (juce::AccessibilityActionType::press);
                    check ("d5a8e4 a reader's press selects the channel", engine.getSelectedChannel() == 1, juce::String (engine.getSelectedChannel()));
                }
                log << "     rack tree: " << (int) nodes.size() << " nodes\n";
            }
            else
                check ("d5a8e4 the rack has a handler", false);
            if (auto* handler = strips.getAccessibilityHandler())
            {
                std::vector<a11y::Node> nodes;
                a11y::walk (*handler, nodes);
                int items190 = 0, sliders = 0;
                juce::String master, fader;
                for (const auto& n : nodes)
                {
                    if (n.role == juce::AccessibilityRole::listItem && items190++ == 0)
                        master = n.title;
                    if (n.role == juce::AccessibilityRole::slider)
                    {
                        ++sliders;
                        if (fader.isEmpty())
                            fader = n.value;
                    }
                }
                const auto shownTracks = strips.a11yStripCountForCheck();
                check ("d5a8e4 the Mixer's strips are list items (Master first)", items190 > 1 && master.isNotEmpty(), juce::String (items190) + " " + master);
                check ("d5a8e4 each shown strip has its fader and pan sliders with value text", sliders == 2 * items190 && fader.isNotEmpty() && shownTracks >= items190,
                       juce::String (sliders) + " " + fader);
            }
            else
                check ("d5a8e4 the Mixer's strips have a handler", false);
            if (auto* handler = main->getPlaylistForSnapshot().getAccessibilityHandler())
            {
                std::vector<a11y::Node> nodes;
                a11y::walk (*handler, nodes);
                int tracks = 0;
                juce::String first;
                for (const auto& n : nodes)
                    if (n.role == juce::AccessibilityRole::listItem && tracks++ == 0)
                        first = n.title;
                check ("d5a8e4 the Playlist's tracks are list items with their names", tracks == main->getPlaylistForSnapshot().numTracksForSnapshot() && first.isNotEmpty(),
                       juce::String (tracks) + " " + first);
                // the third track's stand-in (found by its name: the Playlist has other children too), toggled by a reader
                juce::AccessibilityHandler* third = nullptr;
                const auto& tracksNow = engine.getSong().playlistTracks;
                const auto own = tracksNow.size() > 2 ? lynx::utf8text::toJuce (tracksNow[2].name).trim() : juce::String();
                const auto thirdTitle = own.isNotEmpty() ? own : tr ("Track {0}", { juce::String (3) });
                for (auto* child : handler->getChildren())
                    if (child != nullptr && child->getRole() == juce::AccessibilityRole::listItem && child->getTitle() == thirdTitle && third == nullptr)
                        third = child;
                if (third != nullptr)
                {
                    const auto mutedBefore = tracksNow.size() > 2 && tracksNow[2].muted;
                    third->getActions().invoke (juce::AccessibilityActionType::toggle);
                    settle (30);
                    const auto& pt = engine.getSong().playlistTracks;
                    check ("d5a8e4 a reader's toggle mutes the track", pt.size() > 2 && pt[2].muted != mutedBefore, thirdTitle);
                    third->getActions().invoke (juce::AccessibilityActionType::toggle);
                    settle (30);
                }
                else
                    check ("d5a8e4 the third track has a stand-in", false, thirdTitle);
            }
            else
                check ("d5a8e4 the Playlist has a handler", false);
            {
                // a controller knob (ui/ControllerKnob.h)
                double v = 0.25;
                ctlui::Knob knob (&engine, ui::percentSpec ("Cutoff", 0.5), [&v] { return v; }, [&v] (double x) { v = x; });
                knob.setBounds (10, 10, 40, 50);
                main->addAndMakeVisible (knob);
                if (auto* h = knob.getAccessibilityHandler())
                {
                    auto* value = h->getValueInterface();
                    check ("d5a8e4 a knob is a slider with its name and value text", h->getRole() == juce::AccessibilityRole::slider && h->getTitle() == "Cutoff"
                                                                                          && value != nullptr && value->getCurrentValueAsString() == ui::percentSpec ("Cutoff", 0.5).text (0.25),
                           value != nullptr ? value->getCurrentValueAsString() : juce::String());
                    if (value != nullptr)
                        value->setValue (0.75);
                    check ("d5a8e4 a reader sets a knob", std::abs (v - 0.75) < 1e-9);
                    check ("d5a8e4 a knob offers its menu", h->getActions().contains (juce::AccessibilityActionType::showMenu));
                }
                else
                    check ("d5a8e4 a knob has a handler", false);
                main->removeChildComponent (&knob);
            }
            main->removeFromDesktop();
            main.reset();
            settle (30);
        }

        layoutstyle::setCurrent (before);
        return result;
    }
