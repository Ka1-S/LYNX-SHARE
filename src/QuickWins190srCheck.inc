    // Round 190sr, the coordinator's quick wins for 0.1.33 (one commit each): #318 (About's version can be selected), and
    // the ones after it. Included in the app class of Main.cpp; --quickwins190srtest <report> and --selftest "quickwins190sr".
    juce::String quickWins190srCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto findId = [] (juce::Component& root, const juce::String& id) -> juce::Component* {
            std::function<juce::Component* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Component* {
                if (c.getComponentID() == id)
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* inner = find (*child))
                        return inner;
                return nullptr;
            };
            return find (root);
        };

        // ---- #318: About › the version line is text that can be selected and copied
        {
            auto about = MainComponent::makeAboutWindow();
            auto* line = dynamic_cast<juce::TextEditor*> (findId (*about, "about.version"));
            check ("318 the version line is a text box", line != nullptr);
            if (line != nullptr)
            {
                line->selectAll();
                check ("318 read-only, and its whole text selects", line->isReadOnly() && line->getHighlightedText() == line->getText()
                           && line->getText().contains (JUCE_APPLICATION_VERSION_STRING), line->getHighlightedText());
                check ("318 inside the window", line->getHeight() >= 18 && line->getWidth() >= 200);
            }
        }
        // ---- #298: Manage shortcuts › "Find by keys": the actions a key combination runs, in every place
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, 620);
            juce::String countText;
            const auto ids = findShortcutForCheck (*panel, keys::Chord { keys::space, keys::none }, &countText);
            check ("298 Space lists Play / stop", ids.contains ("transport.playStop"), ids.joinIntoString (", "));
            keys::KeyMap map;
            bool all = ! ids.isEmpty();
            for (const auto& id : ids)
            {
                const auto& chords = map.chordsFor (id.toStdString());
                all = all && std::find (chords.begin(), chords.end(), keys::Chord { keys::space, keys::none }) != chords.end();
            }
            check ("298 and only actions on Space", all, countText);
            const auto none = findShortcutForCheck (*panel, keys::Chord { keys::f12, (std::uint8_t) (keys::ctrl | keys::alt | keys::shift) }, &countText);
            check ("298 an unused combination lists nothing and says so", none.isEmpty() && countText.isNotEmpty(), countText);
        }
        // ---- #351: the command palette › a row's right-click › "Change shortcut...", which opens Manage shortcuts waiting for keys
        {
            keys::KeyMap map;
            std::vector<PaletteItem> items;
            for (auto& e : actionSearchEntries (map))
                items.push_back ({ e, [] { return true; } });
            ActionSearchOverlay palette (std::move (items));
            palette.setSize (1200, 800);
            std::string asked;
            palette.onChangeShortcut = [&asked] (const std::string& id) { asked = id; };
            palette.setQueryAndSelectForCheck ("pattern.next", 0);
            const auto shownId = palette.selectedId();
            const auto menu = palette.rowMenuForCheck (0);
            bool ran = false;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text == tr ("Change shortcut...") && it.getItem().action != nullptr)
                {
                    it.getItem().action();
                    ran = true;
                }
            check ("351 an action's row has Change shortcut... and it names the row's action", ran && ! shownId.empty() && asked == shownId,
                   juce::String (shownId) + " / " + juce::String (asked));
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, 620);
            const auto said = changeShortcutForCheck (*panel, "pattern.next", keys::Chord { keys::space, keys::none });
            check ("351 Manage shortcuts opens on it, waiting for keys, and warns about a clash", said != "not catching" && said.contains ("Space"), said);
        }
        // ---- #302: Settings › General › "Mouse wheel on knobs and faders": Always (FL) / Only with Ctrl / Never
        {
            juce::Component knob;
            knob.setBounds (0, 0, 40, 40);
            const auto event = [&knob] (juce::ModifierKeys mods) {
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto t = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, { 20.0f, 20.0f }, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &knob, &knob, t, { 20.0f, 20.0f }, t, 1, false);
            };
            juce::MouseWheelDetails notch {};
            notch.deltaY = (float) ui::wheelNotchSize();
            ui::ValueSpec spec;
            spec.minimum = 0.0;
            spec.maximum = 1.0;
            const auto before = knobwheel::mode();
            const auto moves = [&] (int mode, bool ctrl) {
                knobwheel::mode() = mode;
                return ui::wheelValue (0.5, event (ctrl ? juce::ModifierKeys::ctrlModifier : juce::ModifierKeys()), notch, spec).has_value();
            };
            check ("302 Always: the wheel turns a knob, with or without Ctrl (FL)", moves (knobwheel::always, false) && moves (knobwheel::always, true));
            check ("302 Only with Ctrl", ! moves (knobwheel::withCtrl, false) && moves (knobwheel::withCtrl, true));
            check ("302 Never", ! moves (knobwheel::never, false) && ! moves (knobwheel::never, true));
            knobwheel::mode() = knobwheel::withCtrl;
            const auto plain = ui::wheelValue (0.5, event (juce::ModifierKeys::ctrlModifier), notch, spec);
            knobwheel::mode() = knobwheel::always;
            const auto normal = ui::wheelValue (0.5, event ({}), notch, spec);
            check ("302 in Only with Ctrl, Ctrl turns at the normal speed", plain && normal && std::abs (*plain - *normal) < 1.0e-9);
            knobwheel::mode() = before;
            check ("302 the default is Always", GeneralOptions {}.knobWheel == knobwheel::always);
        }
        // ---- #320: a linked Playlist track's effects list has the Mixer's "FX" switch; Alt+click deletes a slot (LYNX extra)
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            song.channels[0].mixerTrack = 3;
            song.mixer[3].effects.push_back (makeEffectSlot (EffectKind::compressor));
            song.mixer[3].effects.push_back (makeEffectSlot (EffectKind::delay));
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.track = 0;
            c.length = 4 * ppq;
            song.playlist.push_back (c);
            song.playlistTracks.resize (2);
            song.playlistTracks[0].height = 70;
            engine.setSong (song);
            PlaylistComponent pl (engine);
            pl.setBounds (0, 0, 1400, 500);
            pl.setVisible (true);
            engine.dispatchPendingMessages();
            PlaylistComponent::answerLinkConfirmation = [] (const autolink::Report&) { return true; };
            const auto insertsWere = std::exchange (PlaylistComponent::showTrackInserts, true);
            pl.runAction ("playlist.linkTracks");
            PlaylistComponent::answerLinkConfirmation = nullptr;
            engine.dispatchPendingMessages();
            const auto insert = engine.getSong().playlistTracks.empty() ? -1 : engine.getSong().playlistTracks[0].mixerTrack;
            if (insert > 0) // (the link may give the track another insert than the channel's: the two effects go there)
                engine.editSong ([insert] (Song& s) {
                    s.mixer[(std::size_t) insert].effects = { makeEffectSlot (EffectKind::compressor), makeEffectSlot (EffectKind::delay) };
                });
            engine.dispatchPendingMessages();
            const auto list = pl.insertsListForSnapshot (0);
            check ("320 the linked track shows its effects list", insert > 0 && ! list.isEmpty() && engine.getSong().mixer[(std::size_t) insert].effects.size() == 2,
                   list.toString() + " insert " + juce::String (insert));
            const auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const auto click = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                const auto down = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
                pl.mouseMove (juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, p.toFloat(), now, 1, false));
                pl.mouseDown (juce::MouseEvent (source, p.toFloat(), down, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, p.toFloat(), now, 1, false));
                pl.mouseUp (juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, p.toFloat(), now, 1, false));
                engine.dispatchPendingMessages();
            };
            if (insert > 0 && ! list.isEmpty())
            {
                const juce::Point<int> fxSwitch { list.getRight() - 8, list.getY() + 2 * trackinserts::rowHeight + 6 }; // (the add row, after 2 effects)
                click (fxSwitch, {});
                // (round 190to: FL's per-insert effects switch: off bypasses the chain, the slots keep their own switches)
                check ("320 the FX switch turns the insert's effects off", ! mixerops::effectsPlaying (engine.getSong(), insert)
                                                                            && mixerops::anyEffectEnabled (engine.getSong(), insert));
                click (fxSwitch, {});
                const auto& fx = engine.getSong().mixer[(std::size_t) insert].effects;
                check ("320 and on again", fx.size() == 2 && fx[0].enabled && fx[1].enabled);
                const auto shownBefore = messages::shown ("DeletePlugin");
                messages::setShown ("DeletePlugin", false); // (no confirmation box in the check: "Remember my choice" ticked)
                const auto extraWas = std::exchange (slotaltclick::deletes(), true);
                click ({ list.getX() + 40, list.getY() + 6 }, juce::ModifierKeys::altModifier);
                check ("320 Alt+click on the first effect deletes it (extra on)", engine.getSong().mixer[(std::size_t) insert].effects.size() == 1
                           && engine.getSong().mixer[(std::size_t) insert].effects[0].kind == EffectKind::delay);
                slotaltclick::deletes() = extraWas;
                messages::setShown ("DeletePlugin", shownBefore);
            }
            check ("320 the extra is off by default (FL opens the effect on an Alt+click)", ! extras::defaultOn ("mixer.altClickDeletes"));
            PlaylistComponent::showTrackInserts = insertsWere;
        }
        // ---- #273: the Select tool resizes a clip from its edge only with the LYNX extra (FL 2026's only selects)
        for (const auto extraOn : { false, true })
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.track = 0;
            c.length = 4 * ppq;
            song.playlist.push_back (c);
            engine.setSong (song);
            PlaylistComponent pl (engine);
            pl.setBounds (0, 0, 1400, 500);
            pl.setVisible (true);
            pl.setViewForSnapshot (240.0, 0, 0);
            pl.setToolForSnapshot (EditTool::lasso);
            const auto r = pl.clipBoundsForSnapshot (0);
            const auto was = std::exchange (gesture::selectToolResizes(), extraOn);
            const auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const juce::Point<int> from { r.getRight() - 2, r.getCentreY() }, to { r.getRight() + 120, r.getCentreY() };
            const auto ev = [&] (juce::Point<int> p, bool down, bool dragged) {
                return juce::MouseEvent (source, p.toFloat(), down ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         &pl, &pl, now, from.toFloat(), now, 1, dragged);
            };
            pl.mouseMove (ev (from, false, false));
            pl.mouseDown (ev (from, true, false));
            pl.mouseDrag (ev ((from + to) / 2, true, true));
            pl.mouseDrag (ev (to, true, true));
            pl.mouseUp (ev (to, false, true));
            engine.dispatchPendingMessages();
            const auto length = engine.getSong().playlist.empty() ? 0 : engine.getSong().playlist[0].length;
            check (extraOn ? "273 extra on: the Select tool's drag on the clip's edge resizes it" : "273 extra off (FL): the Select tool's drag on the edge only selects",
                   extraOn ? length > 4 * ppq : length == 4 * ppq, juce::String (length));
            gesture::selectToolResizes() = was;
        }
        check ("273 the extra is off by default", ! extras::defaultOn ("editing.selectToolResizes") && ! gesture::selectToolResizes());
        return result;
    }

    // --quickwins190srshot <prefix>: the quick wins' pictures at 100 % and 150 %
    bool runQuickWins190srShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto both = [&prefix] (juce::Component& c, const juce::String& name, juce::Rectangle<int> area = {}) {
            const auto r = area.isEmpty() ? c.getLocalBounds() : area;
            savePng (c.createComponentSnapshot (r, true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (r, true, 1.5f), prefix + "-" + name + "@150.png");
        };
        {
            auto about = MainComponent::makeAboutWindow();
            std::function<juce::Component* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Component* {
                if (c.getComponentID() == "about.version")
                    return &c;
                for (auto* ch : c.getChildren())
                    if (auto* f = find (*ch))
                        return f;
                return nullptr;
            };
            if (auto* line = dynamic_cast<juce::TextEditor*> (find (*about)))
                line->selectAll();
            both (*about, "318-about");
        }
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, 620);
            findShortcutForCheck (*panel, keys::Chord { keys::space, keys::none });
            both (*panel, "298-find-by-keys");
        }
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, 620);
            changeShortcutForCheck (*panel, "pattern.next", keys::Chord {});
            both (*panel, "351-change-shortcut-waiting");
        }
        {
            AudioEngine engine (false);
            auto panel = makeSettingsPanel (engine, SettingsPage::general, false, {});
            panel->setSize (760, 700);
            settingsShowPageForSnapshot (*panel, SettingsPage::general);
            settingsFindForSnapshot (*panel, tr ("Mouse wheel on knobs and faders"));
            both (*panel, "302-settings-general");
        }
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.track = 0;
            c.length = 4 * ppq;
            song.playlist.push_back (c);
            song.playlistTracks.resize (2);
            song.playlistTracks[0].height = 70;
            engine.setSong (song);
            PlaylistComponent pl (engine);
            pl.setBounds (0, 0, 1000, 300);
            pl.setVisible (true);
            PlaylistComponent::answerLinkConfirmation = [] (const autolink::Report&) { return true; };
            const auto insertsWere = std::exchange (PlaylistComponent::showTrackInserts, true);
            pl.runAction ("playlist.linkTracks");
            PlaylistComponent::answerLinkConfirmation = nullptr;
            if (const auto insert = engine.getSong().playlistTracks[0].mixerTrack; insert > 0)
                engine.editSong ([insert] (Song& s) {
                    s.mixer[(std::size_t) insert].effects = { makeEffectSlot (EffectKind::compressor), makeEffectSlot (EffectKind::delay) };
                });
            engine.dispatchPendingMessages();
            both (pl, "320-track-fx-switch", { 0, 0, 520, 160 });
            PlaylistComponent::showTrackInserts = insertsWere;
        }
        return true;
    }
