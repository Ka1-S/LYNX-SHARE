    // Round 190zx (0.1.35 polish and small leftovers): issue #525 (tab / segment buttons keep the theme's rounded corners
    // unless a neighbour really touches them), the Touch keyboard's "Plays: ..." label whole, FL's Options › "Enable MIDI
    // remote control" (the inputs released while off), the Loop Browser's gesture rows (audit C-loopBrowser eee64a) and
    // Recent downloads' (C-recentDownloads f3bb83) named and run, issue #526 (Browser drags onto the Drum Rack and FPC). Included in the app class of Main.cpp; --round190zxtest
    // <report> and --selftest "round190zx". Opens nothing on screen and leaves no modal behind (CI runs it without
    // LYNX_TEST_MODE); the settings files it touches are put back.
    juce::String round190zxCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto plain = [] (const juce::String& text) {
            auto t = text.upToFirstOccurrenceOf ("\t", false, false);
            const juce::String mark = juce::String::charToString ((juce::juce_wchar) 1);
            if (const auto at = t.indexOf (" (" + mark); at >= 0)
                t = t.substring (0, at);
            return t.removeCharacters (mark);
        };
        const auto findItem = [plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto runItem = [findItem] (const juce::PopupMenu& menu, const juce::String& text) {
            if (const auto* item = findItem (menu, text); item != nullptr && item->isEnabled && item->action)
            {
                item->action();
                return true;
            }
            return false;
        };
        // a button marked joined to a neighbour (square corners on that side) must have one touching it there: #525's
        // tabs stood 4 px apart with both sides square
        const auto looseJoins = [] (juce::Component& root) {
            juce::StringArray bad;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& parent) {
                for (auto* child : parent.getChildren())
                {
                    if (auto* b = dynamic_cast<juce::Button*> (child); b != nullptr && b->isVisible())
                    {
                        const auto r = b->getBounds();
                        const auto touches = [&] (bool right) {
                            for (auto* other : parent.getChildren())
                                if (other != b && other->isVisible() && dynamic_cast<juce::Button*> (other) != nullptr)
                                {
                                    const auto o = other->getBounds();
                                    if (o.getY() < r.getBottom() && r.getY() < o.getBottom()
                                        && std::abs (right ? o.getX() - r.getRight() : r.getX() - o.getRight()) <= 1)
                                        return true;
                                }
                            return false;
                        };
                        if ((b->isConnectedOnLeft() && ! touches (false)) || (b->isConnectedOnRight() && ! touches (true)))
                            bad.add (b->getButtonText().isNotEmpty() ? b->getButtonText() : b->getName());
                    }
                    walk (*child);
                }
            };
            walk (root);
            return bad;
        };

        // ---- issue #525: Customize's tabs (Toolbar / Pinned actions / Track header / Menus)
        {
            toolbar::CustomizePanel panel (toolbarlayout::Layout::makeDefault());
            panel.setSize (760, 640);
            int tabs = 0, square = 0;
            for (auto* c : panel.getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c))
                    for (const auto* name : { "Toolbar", "Pinned actions", "Track header", "Menus" })
                        if (b->getButtonText() == tr (name))
                        {
                            ++tabs;
                            square += b->getConnectedEdgeFlags() != 0 ? 1 : 0;
                        }
            check ("525 Customize's four tabs are rounded on every side (none joined)", tabs == 4 && square == 0,
                   juce::String (tabs) + " tabs, " + juce::String (square) + " with square sides");
            const auto bad = looseJoins (panel);
            check ("525 Customize: no button joined to a neighbour that is not there", bad.isEmpty(), bad.joinIntoString (", "));
        }

        // ---- the Touch keyboard window: its segment rows joined only where they touch, "Plays: <channel>" whole
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            engine.editSong ([] (Song& s) {
                if (! s.channels.empty())
                    s.channels[0].name = "Kick drum 808";
            });
            engine.setSelectedChannel (0);
            auto panel = makeTouchKeyboardPanelForCheck (engine);
            auto& p = *panel;
            touchActionForCheck (p, "reset");
            for (const auto width : { 900, 1280 }) // (the window's smallest width, 900, and a wider one)
            {
                p.setSize (width, 300);
                auto* label = dynamic_cast<juce::Label*> (touchPartForCheck (p, "target"));
                const auto text = label != nullptr ? label->getText() : juce::String();
                const auto need = label != nullptr ? textcache::stringWidth (label->getFont(), text) + (float) label->getBorderSize().getLeftAndRight() : 0.0f;
                check ("touch keyboard " + juce::String (width) + " px: \"Plays: ...\" names the whole channel",
                       label != nullptr && text.contains ("Kick drum 808") && need <= (float) label->getWidth() + 0.5f,
                       text + ": needs " + juce::String (need, 1) + " px, has " + juce::String (label != nullptr ? label->getWidth() : 0));
                const auto bad = looseJoins (p);
                check ("touch keyboard " + juce::String (width) + " px: segment buttons joined only where they touch", bad.isEmpty(), bad.joinIntoString (", "));
            }
        }

        // ---- FL's Options › "Enable MIDI remote control": on by default; off closes every MIDI input (FL's manual: "the
        // device you use for remote control will be released for use in other applications"); written only when off
        {
            prefs::MidiPrefs on;
            check ("remote control: on by default, not written then", on.remoteControl && on.toText().find ("remoteControl") == std::string::npos);
            auto off = on;
            off.remoteControl = false;
            const auto text = off.toText();
            check ("remote control: off is saved and read back", text.find ("remoteControl=0") != std::string::npos && ! prefs::MidiPrefs::fromText (text).remoteControl);
            const std::vector<prefs::MidiPort> ports { { "in-1", "Keys 49" }, { "in-2", "Pads" } };
            const auto closed = prefs::planMidiInputs (off, ports, { "in-1", "in-2" }, { "in-1", "in-2" });
            check ("remote control off: both open inputs close", closed.close.size() == 2 && closed.open.empty());
            const auto opened = prefs::planMidiInputs (on, ports, { "in-1", "in-2" }, {});
            check ("remote control on again: they open (each input's Enabled kept)", opened.open.size() == 2);

            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            const auto optionsIndex = juce::jmax (0, main->getMenuNamesForSnapshot().indexOf (tr ("Options")));
            const auto options = main->getMenuForSnapshot (optionsIndex);
            const auto* item = findItem (options, tr ("Enable MIDI remote control"));
            check ("remote control: in the Options menu, ticked", item != nullptr && item->isTicked);
            const auto before = engine.getMidiPrefs();
            runItem (options, tr ("Enable MIDI remote control"));
            const auto afterOff = engine.getMidiPrefs().remoteControl;
            const auto options2 = main->getMenuForSnapshot (optionsIndex);
            const auto* item2 = findItem (options2, tr ("Enable MIDI remote control"));
            runItem (options2, tr ("Enable MIDI remote control"));
            check ("remote control: the item switches it off and on", ! afterOff && item2 != nullptr && ! item2->isTicked && engine.getMidiPrefs().remoteControl);
            engine.setMidiPrefs (before); // (the user's file as it was)
        }

        // a folder of this check's own (the user's settings files it changes are put back at the end)
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190zx-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        folder.createDirectory();
        const auto foldersFile = PluginHost::settingsFolder().getChildFile ("browser-folders.txt");
        const auto hadFolders = foldersFile.existsAsFile();
        const auto oldFolders = hadFolders ? foldersFile.loadFileAsString() : juce::String();
        const auto readPrefsBefore = BrowserComponent::readPrefs;

        // ---- C-loopBrowser eee64a: the Loop Browser's gesture rows (filter, Loop Types › All Loops, Scale › Only keys close
        // to the project key, Places › Show All, favourites, Reset the keyword layout, drag; Loop Starter's own
        // menu is round 190zc-W's check)
        {
            const auto library = folder.getChildFile ("Loop Packs");
            for (const auto* name : { "Keys/Dark Piano 90 Am.wav", "Keys/Piano Happy 120 Cmaj.wav", "Drums/Trap Beat 140 bpm.wav", "Synths/Pluck Arp 128 Em.wav" })
            {
                const auto f = library.getChildFile (name);
                f.getParentDirectory().createDirectory();
                writeWaveDemo (f, 120.0);
            }
            PluginHost::settingsFolder().createDirectory();
            foldersFile.replaceWithText (library.getFullPathName());
            BrowserComponent::readPrefs = false;
            AudioEngine engine (false);
            engine.setSong (Song::makeDefault());
            BrowserComponent browser (engine, BrowserComponent::Role::samples);
            browser.setSize (340, 620);
            browser.setLoopsShown (true);
            // (only this check's library: the Places list also holds FL's packs where FL Studio is installed)
            const auto places = browser.loopPlaces();
            for (int i = 0; i < places.size(); ++i)
                if (places[i] == library || library.isAChildOf (places[i]) || places[i].isAChildOf (library))
                    browser.setLoopPlace (i);
            browser.loadLoopsForSnapshot();
            const auto all = browser.numLoopsShownForSnapshot();
            check ("eee64a loops listed", all == 4, juce::String (all));
            auto f = browser.loopFilter();
            f.keywords = { "piano" };
            browser.setLoopFilter (f);
            check ("eee64a filter: a keyword button narrows the list", browser.numLoopsShownForSnapshot() == 2, juce::String (browser.numLoopsShownForSnapshot()));
            auto types = browser.buildLoopTypesMenu();
            runItem (types, tr ("Audio Loops"));
            types = browser.buildLoopTypesMenu();
            const auto narrowed = browser.loopFilter().types != loopkeys::allTypes;
            check ("eee64a Loop Types › All Loops: every type again", narrowed && runItem (types, tr ("All Loops")) && browser.loopFilter().types == loopkeys::allTypes);
            engine.editSong ([] (Song& s) { projectkey::set (s, projectkey::Key { 9, 0 }); }); // (A minor)
            auto scale = browser.buildLoopScaleMenu();
            check ("eee64a Scale › Only keys close to the project key (within two semitones)",
                   runItem (scale, tr ("Only keys close to the project key (within two semitones)")) && browser.buildLoopScaleMenu().getNumItems() > 0);
            scale = browser.buildLoopScaleMenu();
            runItem (scale, tr ("Only keys close to the project key (within two semitones)")); // (off again)
            browser.setLoopPlace (0);
            browser.setLoopPlace (-1);
            check ("eee64a Places › Show All", browser.loopPlaceName() == tr ("Show All"), browser.loopPlaceName());
            browser.setStarred (library.getChildFile ("Keys/Dark Piano 90 Am.wav"), true);
            f = browser.loopFilter();
            f.favouritesOnly = true;
            browser.setLoopFilter (f);
            check ("eee64a favourite: the starred loop alone with Favorites", browser.numLoopsShownForSnapshot() == 1, juce::String (browser.numLoopsShownForSnapshot()));
            juce::Image ghost;
            const auto drag = browser.dragForCheck (library.getChildFile ("Keys/Dark Piano 90 Am.wav"), ghost);
            check ("eee64a drag: a loop row drags its file with a ghost picture", drag.startsWith (juce::String (BrowserComponent::dragDescription) + "|")
                                                                                 && drag.endsWith ("Dark Piano 90 Am.wav") && ghost.isValid() && ghost.getWidth() >= 80, drag);
            browser.setStarred (library.getChildFile ("Keys/Dark Piano 90 Am.wav"), false);
            f.favouritesOnly = false;
            f.keywords.clear();
            browser.setLoopFilter (f);
            auto layout = browser.loopLayout();
            layout.swap (loopkeys::Category::instrument, 0, 1);
            browser.setLoopLayout (layout);
            const auto moved = browser.loopLayout() != loopkeys::Layout::defaults();
            browser.setLoopLayout (loopkeys::Layout::defaults()); // ("Reset the keyword layout")
            check ("eee64a Reset the keyword layout", moved && browser.loopLayout() == loopkeys::Layout::defaults());
            browser.setLoopsShown (false);
        }

        // ---- C-recentDownloads f3bb83: list (newest first), the Analyse button's row, drag with its ghost
        {
            const auto downloads = folder.getChildFile ("Downloads");
            downloads.createDirectory();
            writeWaveDemo (downloads.getChildFile ("older take.wav"), 120.0);
            downloads.getChildFile ("older take.wav").setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::hours (2));
            writeWaveDemo (downloads.getChildFile ("new beat.wav"), 120.0);
            recentdownloads::testFolders() = { downloads };
            {
                AudioEngine engine (false);
                engine.setSong (Song::makeDefault());
                BrowserComponent browser (engine);
                browser.setSize (340, 620);
                browser.openRecentDownloadsForCheck();
                const auto labels = browser.rowLabelsForCheck();
                int newest = -1, older = -1;
                for (int i = 0; i < labels.size(); ++i)
                {
                    if (newest < 0 && labels[i].contains ("new beat"))
                        newest = i;
                    if (older < 0 && labels[i].contains ("older take"))
                        older = i;
                }
                check ("f3bb83 Recent downloads lists the files, newest first", newest >= 0 && older > newest, labels.joinIntoString (" | "));
                juce::Image ghost;
                const auto drag = browser.dragForCheck ({}, ghost); // (the selected row: the newest download)
                check ("f3bb83 drag: the selected download drags its file with a ghost picture",
                       drag == juce::String (BrowserComponent::dragDescription) + "|" + downloads.getChildFile ("new beat.wav").getFullPathName() && ghost.isValid(), drag);
                const auto byName = browser.dragForCheck (downloads.getChildFile ("older take.wav"), ghost);
                check ("f3bb83 drag: any download row drags its own file", byName.endsWith ("older take.wav"), byName);
            }
            recentdownloads::testFolders().clear();
        }

        // ---- issue #526: a sample dragged from the Browser (the app's own drag, synthesized here as the Browser starts it:
        // "lynx-arquivo|<file>") onto a Drum Rack pad loads it there, one undo step; the empty rack takes it; FPC (and the
        // other editors that take files from the system: Slicex, DirectWave, Fruity Slicer) answer the same drag
        {
            const auto wav = folder.getChildFile ("526 snare.wav");
            writeWaveDemo (wav, 120.0);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            engine.editSong ([] (Song& s) {
                if (s.channels.empty())
                    s.channels.resize (1);
                s.channels[0].name = "Drum Rack";
                s.channels[0].instrument = InstrumentKind::patcher;
                s.channels[0].patcher = rack::makeDrumRack();
            });
            engine.dispatchPendingMessages();
            auto view = RackWindows::makeChannelView (engine, 0, true);
            view->setSize (720, 230);
            juce::Component source; // (the Browser's tree row stands here)
            const auto drag = [&] (const juce::File& f, juce::Point<int> at) {
                return juce::DragAndDropTarget::SourceDetails (juce::var (juce::String (BrowserComponent::dragDescription) + "|" + f.getFullPathName()), &source, at);
            };
            const auto padKey = rack::drumFirstPad + 2; // (D1)
            const auto padArea = view->padBounds (padKey);
            check ("526 the Drum Rack shows pad D1", ! padArea.isEmpty());
            check ("526 a Browser sample over a pad is welcome", view->isInterestedInDragSource (drag (wav, padArea.getCentre())));
            check ("526 a Browser file that is not a sample is not", ! view->isInterestedInDragSource (drag (folder.getChildFile ("notes.txt"), padArea.getCentre())));
            view->itemDropped (drag (wav, padArea.getCentre()));
            engine.dispatchPendingMessages();
            const auto filled = [&engine] {
                const auto* r = rack::rackOf (engine.getSong().channels[0].patcher);
                return r != nullptr ? rack::filledPadKeys (*r) : std::vector<int> {};
            };
            const auto keys = filled();
            check ("526 the dropped sample is on the pad it was dropped on", keys.size() == 1 && keys[0] == padKey, juce::String ((int) keys.size()));
            engine.undo();
            engine.dispatchPendingMessages();
            check ("526 one undo step takes it off again", filled().empty());
            view->itemDropped (drag (wav, { 2, 2 })); // (outside the pads: the selected / first free pad)
            engine.dispatchPendingMessages();
            check ("526 a drop on the rack outside the pads fills a pad", filled().size() == 1);

            engine.editSong ([] (Song& s) {
                s.channels.resize (2);
                s.channels[1].name = "FPC";
                s.channels[1].instrument = InstrumentKind::fpc;
            });
            auto fpc = makeFpcEditor (engine, [] (Song& s) -> ChannelDef* { return s.channels.size() > 1 ? &s.channels[1] : nullptr; }, 1);
            fpc->setSize (900, 520);
            auto* target = dynamic_cast<juce::DragAndDropTarget*> (fpc.get());
            check ("526 FPC answers the Browser's drag (it took only files from the system)",
                   target != nullptr && target->isInterestedInDragSource (drag (wav, { 200, 300 })));
        }

        BrowserComponent::readPrefs = readPrefsBefore;
        if (hadFolders)
            foldersFile.replaceWithText (oldFolders);
        else
            foldersFile.deleteFile();
        folder.deleteRecursively();
        return result;
    }

    // --round190zxshot <prefix> (round 190zx): the LYNX side of the pair shots (FL captures in /mnt/e/lynx-work/polish035_190zx/raw):
    // the Piano roll at each Grid contrast / Invert grid / Time segments choice, the Time signature change window, the Gate
    // knob's menu with FL's Set submenu, Customize's tabs and the Touch keyboard's toolbar. <prefix>-<name>.png (+ @150 for
    // the panels).
    bool runRound190zxShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto save = [&prefix] (juce::Component& c, const juce::String& name) {
            savePng (shot::snapshot (c), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
        };
        // the Piano roll (Synth Bass-like notes over four bars, 1100 x 520 as the other Piano roll shots)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            engine.editSong ([] (Song& s) {
                auto& p = s.activePattern();
                p.notes.clear();
                const int keys[] { 72, 67, 64, 60, 57, 55, 76, 72 };
                for (int i = 0; i < 8; ++i)
                {
                    Note n;
                    n.start = (std::int64_t) (i / 2) * s.barTicks();
                    n.length = s.barTicks();
                    n.key = keys[i];
                    n.channel = 0;
                    p.notes.push_back (n);
                }
            });
            engine.setSelectedChannel (0);
            engine.dispatchPendingMessages();
            PianoRollComponent roll (engine);
            roll.setBounds (0, 0, 1100, 520);
            roll.setVisible (true);
            engine.sendChangeMessage();
            engine.dispatchPendingMessages();
            roll.scrollToNotes (true);
            const auto contrast = PianoRollComponent::gridContrast;
            const auto invert = PianoRollComponent::invertGrid;
            const auto segments = PianoRollComponent::timeSegments;
            const auto one = [&] (int c, bool inv, int seg, const juce::String& name) {
                PianoRollComponent::gridContrast = c;
                PianoRollComponent::invertGrid = inv;
                PianoRollComponent::timeSegments = seg;
                roll.repaint();
                save (roll, "pr-" + name);
            };
            one (1, true, 3, "00-default");
            one (0, true, 3, "gc-low");
            one (2, true, 3, "gc-high");
            one (1, false, 3, "invert-off");
            one (1, true, 0, "ts-none");
            one (1, true, 1, "ts-beats");
            one (1, true, 2, "ts-bars");
            one (1, true, 4, "ts-markers");
            PianoRollComponent::gridContrast = contrast;
            PianoRollComponent::invertGrid = invert;
            PianoRollComponent::timeSegments = segments;
        }
        // the Time signature change window
        {
            auto window = PianoRollComponent::makeSignatureWindow (4, 4, nullptr);
            window->setVisible (true);
            save (*window, "timesig");
        }
        // the Gate knob's menu (FL: Reset, Set > 1/4 step .. 4 steps, ...)
        {
            ui::ValueSpec spec;
            spec.name = "Synth Bass - " + tr ("Gate: long notes are cut to this length (Off = no limit)");
            spec.maximum = 1446.0;
            spec.defaultValue = 1446.0;
            for (const auto& [name, beats] : std::initializer_list<std::pair<const char*, double>> {
                     { "1/4 step", 1.0 / 16.0 }, { "1/2 step", 1.0 / 8.0 }, { "1 step", 0.25 }, { "2 steps", 0.5 }, { "3 steps", 0.75 }, { "4 steps", 1.0 } })
                spec.presets.push_back ({ tr (name), (double) channelmisc::flTimeKnobValue (beats) });
            juce::Component holder;
            juce::PopupMenu menu;
            ui::addValueItems (menu, holder, nullptr, spec, 1446.0, [] (double) {});
            savePng (columnMenuImage (menu), prefix + "-gate-menu.png");
            juce::PopupMenu set;
            for (const auto& [name, value] : spec.presets)
                set.addItem (name, true, false, [] {});
            savePng (columnMenuImage (set), prefix + "-gate-set-submenu.png");
        }
        // Customize's tabs (#525) and the Touch keyboard's toolbar ("Plays: ...")
        {
            toolbar::CustomizePanel panel (toolbarlayout::Layout::makeDefault());
            panel.setSize (760, 640);
            save (panel, "customize");
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            engine.editSong ([] (Song& s) {
                if (! s.channels.empty())
                    s.channels[0].name = "Kick drum 808";
            });
            engine.setSelectedChannel (0);
            auto keyboard = makeTouchKeyboardPanelForCheck (engine);
            touchActionForCheck (*keyboard, "reset");
            keyboard->setSize (900, 300);
            touchPartForCheck (*keyboard, "target");
            save (*keyboard, "touch-keyboard");
        }
        return true;
    }
