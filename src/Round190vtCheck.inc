    // Round 190vt (0.1.34 beta; round 190vp's REA quick wins, /mnt/e/lynx-work/rea034_190vp/GAPS.md §A): the small FL-exact
    // (Pattern layout), Live-exact (Clip-launch) and FL Studio Mobile-exact (Simple) gaps, through the real components, off
    // screen. Included in the app class of Main.cpp; --round190vttest <report> [<shot prefix>] and --selftest "round190vt".
    // `shots`: the changed menus as pictures, <prefix>-<name>.png (@150 with LYNX_SHOT_SCALE=1.5 LYNX_SHOT_SUFFIX=@150).
    juce::String round190vtCheck (juce::String& log, const juce::String& shots = {})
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
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (40);
        };
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        const auto rows = [&plain] (const juce::PopupMenu& menu) {
            juce::StringArray out;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                const auto& item = it.getItem();
                out.add (item.isSeparator ? juce::String ("-") : item.isSectionHeader ? "#" + plain (item.text) : plain (item.text));
            }
            return out;
        };
        const auto find = [&plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto run = [&find, &settle] (const juce::PopupMenu& menu, const juce::String& text) {
            const auto* item = find (menu, text);
            if (item == nullptr || item->action == nullptr || ! item->isEnabled)
                return false;
            item->action();
            settle (30);
            return true;
        };
        const auto before = [] (const juce::StringArray& list, const juce::String& a, const juce::String& b) {
            const auto i = list.indexOf (a), j = list.indexOf (b);
            return i >= 0 && j >= 0 && i < j;
        };
        const auto shootMenu = [&shots] (const juce::String& name, const juce::PopupMenu& menu) {
            if (shots.isNotEmpty())
                saveMenus (juce::StringArray { name }, std::vector<juce::PopupMenu> { menu }, shots + "-" + name + ".png");
        };
        const auto shoot = [&shots] (juce::Component& c, const juce::String& name) {
            if (shots.isNotEmpty())
                savePng (shot::snapshot (c), shots + "-" + name + ".png");
        };
        const auto layoutBefore = layoutstyle::current();
        const juce::ScopedValueSetter<bool> shownForShots (ui::showingForShots(), true);
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round190vt");
        dir.deleteRecursively();
        dir.createDirectory();

        // =========================================== the FL (Pattern) layout ===========================================
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        {
            AudioEngine offline (false);
            {
                auto song = Song::makeDefault();
                song.patterns.resize (2);
                song.patterns[0].name = "Beat";
                song.patterns[1].name = "Bass";
                song.currentPattern = 0;
                song.playlist.clear();
                const auto bar = song.barTicks();
                for (int k = 0; k < 4; ++k)
                {
                    Clip c;
                    c.kind = ClipKind::pattern;
                    c.pattern = k < 3 ? 0 : 1;
                    c.track = k;
                    c.start = (std::int64_t) (8 + k * 4) * bar;
                    c.length = bar;
                    song.playlist.push_back (c);
                }
                while (song.channels.size() < 4)
                    song.channels.push_back (song.channels.empty() ? ChannelDef() : song.channels.back());
                for (int k = 0; k < 4; ++k)
                    song.channels[(std::size_t) k].name = "Ch " + std::to_string (k + 1);
                while (song.mixer.size() < 6)
                    song.mixer.emplace_back();
                song.mixer[3].name = "Bass";
                offline.setSong (std::move (song));
            }
            offline.setSelectedChannel (0);
            MainComponent mainUi (offline, false);
            mainUi.setSize (1600, 900);
            closeModals();

            // ---- QW-F2 / QW-F4: Patterns › Select in playlist, Open in project browser (Ctrl+Shift+P)
            {
                const auto menu = mainUi.patternMenuForSnapshot();
                shootMenu ("patterns-menu", menu);
                const auto list = rows (menu);
                log << "     Patterns: " << list.joinIntoString (" | ") << "\n";
                check ("F2 Patterns: Select in playlist after Next empty pattern (no naming), before Rename and color... (FL's order)",
                       before (list, tr ("Next empty pattern (no naming)"), tr ("Select in playlist")) && before (list, tr ("Select in playlist"), tr ("Rename and color...")));
                check ("F4 Patterns: Open in project browser after Color, before Transpose... (FL's order)",
                       before (list, tr ("Color"), tr ("Open in project browser")) && before (list, tr ("Open in project browser"), tr ("Transpose...")));
                const auto* open = find (menu, tr ("Open in project browser"));
                check ("F4 the item shows FL's key Ctrl+Shift+P", open != nullptr && open->text.contains ("Ctrl+Shift+P"), open != nullptr ? open->text : juce::String());
                run (menu, tr ("Select in playlist"));
                const auto& sel = mainUi.getPlaylistForSnapshot().getSelectedClips();
                check ("F2 Select in playlist: the pattern's 3 clips selected, the Playlist shown",
                       sel.size() == 3u && mainUi.getWorkspaceForSnapshot().isPanelVisible (workspace::Panel::playlist), juce::String ((int) sel.size()));
                ui::clearPostedHint();
                const auto both = mainUi.selectPatternsInPlaylist ({ 0, 1 }, true);
                const auto zoomHint = ui::postedHint(); // (the Playlist's Shift+5 posts FL's "Zoom level N"; the view may glide there)
                check ("F2 from the picker (two patterns) with Shift: their 4 clips selected and zoomed on",
                       both == 4 && mainUi.getPlaylistForSnapshot().getSelectedClips().size() == 4u && zoomHint.has_value()
                           && zoomHint->text.startsWith (tr ("Zoom level")),
                       juce::String (both) + " picked, " + juce::String ((int) mainUi.getPlaylistForSnapshot().getSelectedClips().size())
                           + " selected, hint: " + (zoomHint.has_value() ? zoomHint->text : juce::String ("none"))); // (round 190wt: why, when it fails)
                // round 190zg (ledger rack-0004, FL's channel menu from the Playlist picker): an audio clip's channel has
                // "Select in playlist" too: its clips selected (Shift: zoomed on)
                {
                    offline.editSongStructural ([bar = offline.getSong().barTicks()] (Song& s) {
                        ChannelDef audio;
                        audio.name = "Take 190zg";
                        audio.instrument = InstrumentKind::audioClip;
                        s.channels.push_back (audio);
                        for (int k = 0; k < 2; ++k)
                        {
                            Clip c;
                            c.kind = ClipKind::audio;
                            c.channel = (int) s.channels.size() - 1;
                            c.track = 5;
                            c.start = (std::int64_t) (2 + k * 2) * bar;
                            c.length = bar;
                            s.playlist.push_back (c);
                        }
                    });
                    const auto audioChannel = (int) offline.getSong().channels.size() - 1;
                    const auto picked = mainUi.getPlaylistForSnapshot().selectChannelClips (audioChannel, false);
                    check ("190zg rack-0004: Select in playlist for an audio clip's channel selects its 2 clips",
                           picked == 2 && mainUi.getPlaylistForSnapshot().getSelectedClips().size() == 2u, juce::String (picked));
                    offline.editSongStructural ([audioChannel] (Song& s) {
                        s.playlist.erase (std::remove_if (s.playlist.begin(), s.playlist.end(),
                                                          [audioChannel] (const Clip& c) { return c.kind == ClipKind::audio && c.channel == audioChannel; }),
                                          s.playlist.end());
                        s.channels.pop_back();
                    });
                    mainUi.getPlaylistForSnapshot().selectPatternClips ({}); // (none: the selection cleared)
                }
                mainUi.getWorkspaceForSnapshot().hide (workspace::Panel::browser);
                mainUi.runActionForSnapshot ("pattern.openInBrowser");
                settle (30);
                check ("F4 Ctrl+Shift+P: the Browser shown on its project tab",
                       mainUi.getWorkspaceForSnapshot().isPanelVisible (workspace::Panel::browser)
                           && mainUi.getBrowserForSnapshot().getTab() == (int) BrowserComponent::projectTab);
                closeModals();
            }

            // ---- QW-F5: Channel rack menu › Create layer with selected channels
            {
                offline.setChannelSelection ({ 1, 2 }, 1);
                const auto menu = mainUi.getPanelMenuForSnapshot (workspace::Panel::channelRack);
                shootMenu ("rack-menu", menu);
                const auto list = rows (menu);
                check ("F5 Channel rack menu: Create layer with selected channels, after Select unused channels, before Group selected...",
                       before (list, tr ("Select unused channels"), tr ("Create layer with selected channels"))
                           && before (list, tr ("Create layer with selected channels"), tr ("Group selected...")));
                const auto count = offline.getSong().channels.size();
                check ("F5 run with channels 2 and 3 selected", run (menu, tr ("Create layer with selected channels")));
                const auto& song = offline.getSong();
                const auto ok = song.channels.size() == count + 1 && song.channels[3].instrument == InstrumentKind::layer
                                && song.channels[3].layer.children == std::vector<int> { 1, 2 } && song.channels[4].name == "Ch 4";
                check ("F5 a Layer channel after the last selected one, its children the selected channels; it is selected", ok
                           && offline.getSelectedChannel() == 3);
                offline.undo();
                settle (20);
                check ("F5 one undo step", offline.getSong().channels.size() == count);
                offline.setChannelSelection ({}, 0);
            }

            // ---- QW-F12: the Mixer title bar's "+" (Add a new track after the selected track)
            {
                auto& mixer = mainUi.getMixerForSnapshot();
                auto& add = mixer.getTitleTools().addAfter;
                offline.sendChangeMessage(); // (the main window's "Auto select linked modules" follows F5's channel selection now, not
                settle (40);                 // on the next edit: it would select channel 1's insert again after the + click)
                mixer.selectTrack (2);
                settle (20);
                const auto size = offline.getSong().mixer.size();
                check ("F12 the + button is on, before the layout box", add.isEnabled() && add.getX() < mixer.getLayoutBox().getX() + 1);
                check ("F12 its hint is FL's", add.getTooltip() == tr ("Add a new track after the selected track"));
                add.triggerClick();
                settle (40);
                const auto& song = offline.getSong();
                // (mixerops::insertTracks: the mixer grows by one, or keeps its count when its last insert was a blank one)
                check ("F12 a blank insert 3 after the selected insert 2, selected; Bass moved to 4",
                       song.mixer.size() >= size && song.mixer.size() <= size + 1 && song.mixer[4].name == "Bass" && song.mixer[3].effects.empty()
                           && mixer.getSelectedTrack() == 3,
                       lynx::utf8text::toJuce (song.mixer[3].name) + " / " + lynx::utf8text::toJuce (song.mixer[4].name) + " / "
                           + juce::String ((int) song.mixer.size()) + " of " + juce::String ((int) size)
                           + " / selected " + juce::String (mixer.getSelectedTrack()));
                mixer.selectTrack (0);
                settle (20);
                check ("F12 greyed with the Master selected", ! add.isEnabled());
                if (shots.isNotEmpty())
                {
                    mixer.selectTrack (2);
                    mainUi.getWorkspaceForSnapshot().show (workspace::Panel::mixer);
                    settle (40);
                    shoot (mainUi, "mixer-window");
                }
            }

            // ---- QW-F13: the Piano roll's Tools labels
            {
                auto& roll = mainUi.getPianoRollForSnapshot();
                const auto list = rows (roll.toolsMenuForSnapshot());
                shootMenu ("pianoroll-tools", roll.toolsMenuForSnapshot());
                check ("F13 Tools: FL's \"Randomize...\" and \"Glue\"", list.contains (tr ("Randomize...")) && list.contains (trc ("@piano roll tools: Glue")),
                       list.joinIntoString (" | "));
            }

            // ---- QW-F15: View › Key labels
            {
                auto& roll = mainUi.getPianoRollForSnapshot();
                const auto modeBefore = notenames::keyLabels.load();
                const auto whiteBefore = notenames::whiteKeysOnly.load();
                notenames::keyLabels.store ((int) notenames::KeyLabels::root);
                notenames::whiteKeysOnly.store (true); // (FL's defaults)
                const auto view = rows (roll.getViewMenuForSnapshot());
                check ("F15 View: Key labels after Keyboard style", before (view, tr ("Keyboard style"), tr ("Key labels")));
                roll.setScaleForSnapshot (0, 0);
                auto menu = roll.keyLabelsMenuForSnapshot();
                shootMenu ("pianoroll-key-labels", menu);
                const auto list = rows (menu);
                const auto* root = find (menu, tr ("Root notes"));
                const auto* high = find (menu, tr ("Highlighted notes"));
                auto* white = find (menu, tr ("White notes only"));
                check ("F15 Key labels: None, All notes, Root notes, Highlighted notes, -, White notes only",
                       list.joinIntoString ("|") == tr ("None") + "|" + tr ("All notes") + "|" + tr ("Root notes") + "|" + tr ("Highlighted notes") + "|-|" + tr ("White notes only"),
                       list.joinIntoString (" | "));
                check ("F15 Root notes ticked; Highlighted greyed without scale highlighting; White notes only ticked and greyed in Root notes (FL 2026)",
                       root != nullptr && root->isTicked && high != nullptr && ! high->isEnabled && white != nullptr && ! white->isEnabled && white->isTicked);
                run (menu, tr ("All notes"));
                menu = roll.keyLabelsMenuForSnapshot();
                white = find (menu, tr ("White notes only"));
                check ("F15 All notes: White notes only on, now enabled (the white keys named)",
                       notenames::keyLabelMode() == notenames::KeyLabels::all && white != nullptr && white->isEnabled && white->isTicked && ! notenames::everyKeyNamed());
                run (menu, tr ("White notes only"));
                check ("F15 White notes only off: every key named (= LYNX's \"Note names on every key\")", ! notenames::whiteKeysOnly.load() && notenames::everyKeyNamed());
                menu = roll.keyLabelsMenuForSnapshot();
                run (menu, tr ("White notes only"));
                check ("F15 White notes only on again", notenames::whiteKeysOnly.load());
                roll.setScaleForSnapshot (2, 1);
                menu = roll.keyLabelsMenuForSnapshot();
                check ("F15 Highlighted notes on with a chosen scale", run (menu, tr ("Highlighted notes")) && notenames::keyLabelMode() == notenames::KeyLabels::highlighted);
                roll.setBounds (0, 0, 1200, 700);
                settle (20);
                shoot (roll, "pianoroll-highlighted-white");
                const auto image = shot::snapshot (roll);
                check ("F15 the Piano roll paints with every mode", image.isValid());
                for (const auto m : { notenames::KeyLabels::none, notenames::KeyLabels::all, notenames::KeyLabels::root })
                {
                    notenames::keyLabels.store ((int) m);
                    roll.repaint();
                    if (! shot::snapshot (roll).isValid())
                        check ("F15 paint", false);
                }
                roll.setScaleForSnapshot (0, 0);
                notenames::keyLabels.store (modeBefore);
                notenames::whiteKeysOnly.store (whiteBefore);
            }
            closeModals();
        }

        // ---- QW-F1: the Browser's Delete file... question with "Remember my choice"
        {
            AudioEngine offline (false);
            MainComponent mainUi (offline, false);
            mainUi.setSize (1400, 800);
            closeModals();
            auto& browser = mainUi.getBrowserForSnapshot();
            const auto shownBefore = messages::shown ("BrowserDeleteFile");
            const auto listed = std::any_of (messages::all().begin(), messages::all().end(), [] (const messages::Entry& e) { return juce::String (e.id) == "BrowserDeleteFile"; });
            check ("F1 Manage messages lists the Browser's delete question (FL's BrowserDeleteFile)", listed);
            messages::setShown ("BrowserDeleteFile", true);
            const auto a = dir.getChildFile ("delete-me-a.txt"), b = dir.getChildFile ("delete-me-b.txt");
            a.replaceWithText ("a");
            b.replaceWithText ("b");
            const auto fileMenu = [&] (const juce::File& f) -> juce::PopupMenu {
                const auto menu = browser.buildFileMenu (f);
                if (const auto* sub = find (menu, tr ("File")); sub != nullptr && sub->subMenu != nullptr)
                    return *sub->subMenu;
                return {};
            };
            run (fileMenu (a), tr ("Delete file..."));
            settle (60);
            auto* modal = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
            juce::ToggleButton* remember = nullptr;
            if (modal != nullptr)
            {
                std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                    if (auto* t = dynamic_cast<juce::ToggleButton*> (&c); t != nullptr && t->getButtonText() == tr ("Remember my choice"))
                        remember = t;
                    for (auto* k : c.getChildren())
                        walk (*k);
                };
                walk (*modal);
                if (shots.isNotEmpty())
                    savePng (shot::snapshot (*modal), shots + "-browser-delete-question.png");
            }
            check ("F1 Delete file... asks, with \"Remember my choice\"", modal != nullptr && remember != nullptr);
            if (modal != nullptr)
                modal->exitModalState (0);
            settle (40);
            check ("F1 closed (Cancel): the file stays, the question stays on", a.existsAsFile() && messages::shown ("BrowserDeleteFile"));
#if JUCE_LINUX // (the Delete itself moves the files to the trash; on Windows they would land in the Recycle Bin of the PC running it)
            if (! juce::File ("~/.Trash").isDirectory() && ! juce::File ("~/.local/share/Trash/files").isDirectory())
                juce::File ("~/.local/share/Trash/files").createDirectory(); // (a fresh HOME has none: JUCE's moveToTrash needs one)
            run (fileMenu (a), tr ("Delete file..."));
            settle (60);
            modal = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
            remember = nullptr;
            if (modal != nullptr)
            {
                std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                    if (auto* t = dynamic_cast<juce::ToggleButton*> (&c); t != nullptr && t->getButtonText() == tr ("Remember my choice"))
                        remember = t;
                    for (auto* k : c.getChildren())
                        walk (*k);
                };
                walk (*modal);
                if (remember != nullptr)
                    remember->setToggleState (true, juce::sendNotificationSync);
                modal->exitModalState (1);
            }
            settle (80);
            check ("F1 Delete with Remember ticked: deleted, and the question is off", ! a.existsAsFile() && ! messages::shown ("BrowserDeleteFile"));
            closeModals();
            run (fileMenu (b), tr ("Delete file..."));
            settle (80);
            check ("F1 remembered: the next Delete file... deletes without asking", juce::Component::getCurrentlyModalComponent() == nullptr && ! b.existsAsFile());
            closeModals();
#endif
            messages::setShown ("BrowserDeleteFile", shownBefore);
        }

        // ---- QW-F7 / F8 / F9: Chop › Chop into regions, Trim outside selection; Reverse's hint
        {
            const auto wav = audioedit190stWriteMarkersWav (dir.getChildFile ("markers.wav")); // (cue points 1 s, 3 s, the region 4..6 s)
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.bpm = 120.0;
            song.playlist.clear();
            ChannelDef ch;
            ch.name = "markers";
            ch.instrument = InstrumentKind::audioClip;
            ch.samplePath = wav.getFullPathName().toStdString();
            song.channels.push_back (ch);
            Clip c;
            c.kind = ClipKind::audio;
            c.channel = (int) song.channels.size() - 1;
            c.track = 0;
            c.length = 16 * ppq; // (8 s at 120 BPM)
            song.playlist.push_back (c);
            Clip c2 = c;
            c2.track = 1;
            song.playlist.push_back (c2);
            engine.setSong (song);
            engine.getSampleLibrary().load (wav.getFullPathName());
            PlaylistComponent pl (engine);
            pl.setBounds (0, 0, 1400, 300);
            pl.setVisible (true);
            engine.dispatchPendingMessages();
            pl.selectForSnapshot ({});
            const auto menu = pl.audioClipMenuForSnapshot (0);
            const auto* chopItem = find (menu, tr ("Chop"));
            check ("F7 the audio clip menu's Chop", chopItem != nullptr && chopItem->subMenu != nullptr);
            if (chopItem != nullptr && chopItem->subMenu != nullptr)
            {
                const auto& chop = *chopItem->subMenu;
                shootMenu ("audio-clip-chop", chop);
                const auto list = rows (chop);
                log << "     Chop: " << list.joinIntoString (" | ") << "\n";
                check ("F7 / F8 Chop: Chop into regions, Trim outside selection, then FL's Time based group",
                       list.indexOf (tr ("Chop into regions")) == 0 && before (list, tr ("Chop into regions"), tr ("Trim outside selection"))
                           && before (list, tr ("Trim outside selection"), "#" + tr ("Time based")));
                const auto* trim = find (chop, tr ("Trim outside selection"));
                check ("F8 Trim outside selection greyed without a time selection", trim != nullptr && ! trim->isEnabled);
                check ("F7 Chop into regions on a file with cue points", run (chop, tr ("Chop into regions")));
                const auto& s = engine.getSong();
                std::vector<std::int64_t> starts;
                for (const auto& x : s.playlist)
                    if (x.track == 0)
                        starts.push_back (x.start);
                std::sort (starts.begin(), starts.end());
                // the cue points at 1 s, 3 s, the region 4..6 s, at 120 BPM (1 s = 2 beats)
                check ("F7 the clip cut at 1, 3, 4 and 6 s: five pieces", starts == std::vector<std::int64_t> { 0, 2 * ppq, 6 * ppq, 8 * ppq, 12 * ppq },
                       juce::String ((int) starts.size()));
                engine.undo();
                engine.dispatchPendingMessages();
                check ("F7 one undo step", engine.getSong().playlist.size() == 2u);
            }
            engine.editSong ([] (Song& s) {
                s.loopStart = 4 * ppq;
                s.loopEnd = 10 * ppq;
            });
            {
                int clipOnTrack1 = -1;
                for (int i = 0; i < (int) engine.getSong().playlist.size(); ++i)
                    if (engine.getSong().playlist[(std::size_t) i].track == 1)
                        clipOnTrack1 = i;
                const auto m2 = pl.audioClipMenuForSnapshot (clipOnTrack1);
                if (const auto* chopItem2 = find (m2, tr ("Chop")); chopItem2 != nullptr && chopItem2->subMenu != nullptr)
                    check ("F8 Trim outside selection with a time selection", run (*chopItem2->subMenu, tr ("Trim outside selection")));
                const Clip* trimmed = nullptr;
                for (const auto& x : engine.getSong().playlist)
                    if (x.track == 1)
                        trimmed = &x;
                check ("F8 only the part inside the selection stays (2 to 5 s)", trimmed != nullptr && trimmed->start == 4 * ppq && trimmed->length == 6 * ppq
                                                                                  && trimmed->offset == 4 * ppq);
            }
            ui::clearPostedHint();
            pl.selectForSnapshot ({ 0 });
            pl.runAction ("playlist.reverseClips");
            const auto hint = ui::postedHint();
            check ("F9 Reverse selected audio clips posts its hint (FL #20225)", hint.has_value() && hint->text == tr ("Reverse selected audio clips"));
        }

        // ---- QW-F6: DirectWave's Up / Down pick the zone
        {
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            ChannelDef dw;
            dw.name = "DirectWave";
            dw.instrument = InstrumentKind::directwave;
            song.channels.push_back (dw);
            offline.setSong (song);
            const auto channel = (int) offline.getSong().channels.size() - 1;
            auto panel = makeChannelSettingsPanel (offline, channel);
            juce::Component frame;
            frame.setSize (panel->getWidth(), panel->getHeight());
            frame.addAndMakeVisible (*panel);
            offline.dispatchPendingMessages();
            juce::String zones;
            for (int k = 0; k < 3; ++k)
            {
                const auto f = dir.getChildFile ("zone" + juce::String (k) + ".wav");
                audioedit190stWriteMarkersWav (f);
                zones = directWaveEditorTest (*panel, "add " + f.getFullPathName());
            }
            offline.dispatchPendingMessages();
            log << "     DirectWave: " << zones << "\n";
            if (zones.startsWith ("no DirectWave editor") || zones.getIntValue() < 3)
                log << "     (F6 skipped: no DirectWave editor here: " << zones << ")\n";
            else
            {
                directWaveEditorTest (*panel, "select 0");
                const auto d1 = directWaveEditorTest (*panel, "key down");
                const auto d2 = directWaveEditorTest (*panel, "key down shift");
                const auto d3 = directWaveEditorTest (*panel, "key up");
                const auto d4 = directWaveEditorTest (*panel, "key up");
                const auto d5 = directWaveEditorTest (*panel, "key up");
                check ("F6 Down: zone 2; Shift+Down: zones 2-3; Up: zone 2; Up, Up: zone 1 (stays)",
                       d1 == "1 1" && d2 == "2 1,2" && d3 == "1 1" && d4 == "0 0" && d5 == "0 0", d1 + " / " + d2 + " / " + d3 + " / " + d4 + " / " + d5);
            }
        }

        // ---- QW-F10: Export › Split mixer tracks › Master / Current
        {
            auto song = Song::makeDefault();
            ChannelDef ch;
            ch.name = "Lead";
            ch.instrument = InstrumentKind::synth;
            ch.mixerTrack = 2;
            song.channels = { ch };
            Pattern p;
            Note n;
            n.channel = 0;
            n.key = 60;
            n.length = ppq;
            p.notes.push_back (n);
            song.patterns = { p };
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.length = 4 * ppq;
            song.playlist = { c };
            const auto current = mixerops::addCurrentTrack (song);
            song.mixer[(std::size_t) current].effects.push_back (makeEffectSlot (EffectKind::delay));
            exportopts::Options o;
            o.stems = exportopts::Stems::mixerTracks;
            o.stemsIncludeMaster = true;
            o.stemsIncludeCurrent = true;
            o.currentSource = 2;
            const auto plan = planStemExport (song, o, dir.getChildFile ("song.wav"));
            juce::StringArray names;
            const StemPlan::Item* currentItem = nullptr;
            for (const auto& item : plan.items)
            {
                names.add (item.name);
                if (item.name == "Current")
                    currentItem = &item;
            }
            check ("F10 the plan: Master, Current, then the inserts", names.size() >= 3 && names[0] == "Master" && names[1] == "Current", names.joinIntoString (", "));
            check ("F10 the Current stem plays insert 2 through the Current track's effects", currentItem != nullptr && currentItem->track == -1
                                                                                                && ! currentItem->song.mixer[2].effects.empty()
                                                                                                && currentItem->song.mixer[2].effects.back().kind == EffectKind::delay);
            check ("F10 the file count counts it", exportopts::fileCount (song, o) == (int) plan.items.size());
            o.stemsIncludeCurrent = false;
            check ("F10 off (the default): no Current stem", planStemExport (song, o, dir.getChildFile ("song.wav")).items.size() == plan.items.size() - 1);
        }

        // ---- QW-F14: the Riff machine's steps in FL's order, with FL's captions as hints
        {
            AudioEngine offline (false);
            auto panel = makeNoteToolPanel (offline, NoteTool::riffMachine, {}, ppq / 4);
            std::vector<juce::Label*> labels;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                if (auto* l = dynamic_cast<juce::Label*> (&c))
                    labels.push_back (l);
                for (auto* k : c.getChildren())
                    walk (*k);
            };
            walk (*panel);
            juce::Label* mirror = nullptr;
            juce::Label* levels = nullptr;
            for (auto* l : labels)
            {
                if (l->getText() == tr ("4. Mirror"))
                    mirror = l;
                if (l->getText() == tr ("5. Humanize levels"))
                    levels = l;
            }
            check ("F14 step 4 Mirror, step 5 Humanize levels (FL's order)", mirror != nullptr && levels != nullptr && mirror->getY() < levels->getY());
            check ("F14 FL's captions as hints", mirror != nullptr && mirror->getTooltip() == tr ("Flips / mirrors") && levels != nullptr
                                                     && levels->getTooltip() == tr ("Humanizes note levels"));
            if (shots.isNotEmpty())
            {
                panel->setBounds (panel->getBounds());
                shoot (*panel, "riff-machine");
            }
        }

        // =========================================== the Clip-launch layout ===========================================
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setVisible (true);
            const auto shownBefore = DetailView::shownSetting;
            const auto devicesBefore = DetailView::devicesPage;
            DetailView::shownSetting = true;
            DetailView::devicesPage = true;
            ui.setClipLaunchWorkflow (true);
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            const auto bar = 4 * ppq;
            offline.editSong ([bar] (Song& s) {
                if (s.channels.size() < 1)
                    s.channels.resize (1);
                s.channels[0].name = "Keys";
                s.channels[0].instrument = InstrumentKind::synth;
                s.channels[0].mixerTrack = 2;
                if (s.mixer.size() < 4)
                    s.mixer.resize (4);
                s.mixer[2].name = "Keys";
                s.mixer[2].effects.clear();
                for (auto kind : { EffectKind::eq, EffectKind::compressor })
                    s.mixer[2].effects.push_back (makeEffectSlot (kind));
                if (s.patterns.empty())
                    s.patterns.emplace_back();
                s.patterns[0].notes.clear();
                for (int i = 0; i < 4; ++i) // (the clip's notes tell the Device View the track's instrument, as round 190ce's check)
                {
                    Note n;
                    n.channel = 0;
                    n.key = 60 + i;
                    n.start = i * (bar / 4);
                    n.length = bar / 8;
                    s.patterns[0].notes.push_back (n);
                }
                s.patterns[0].lengthTicks = bar;
                s.playlistTracks.resize (std::max<std::size_t> (s.playlistTracks.size(), 3));
                s.playlistTracks[1].name = "Keys";
                Clip clip;
                clip.pattern = 0;
                clip.length = bar;
                launcher::setClip (s, 1, 0, clip);
                s.playlist.clear();
                for (int t = 0; t < 3; ++t)
                {
                    Clip a;
                    a.kind = ClipKind::pattern;
                    a.pattern = 0;
                    a.track = t;
                    a.start = t * bar;
                    a.length = bar;
                    s.playlist.push_back (a);
                }
            }, false);
            settle (40);
            ui.resized();

            // ---- QW-L1: Rename Device (Ctrl+R)
            if (auto* detail = ui.getDetailViewForSnapshot())
            {
                detail->showSelection (1, 0);
                detail->setPage (DetailView::Page::devices);
                settle (40);
                const auto menu = detail->cardMenuForSnapshot (1); // (card 0 the instrument, 1 the EQ)
                shootMenu ("device-menu", menu);
                const auto list = rows (menu);
                const auto* rename = find (menu, tr ("Rename"));
                check ("L1 the device menu: Rename (Ctrl+R) after Copy", rename != nullptr && rename->text.contains ("Ctrl+R") && before (list, tr ("Copy"), tr ("Rename")),
                       list.joinIntoString (" | "));
                detail->selectCardForCheck (1);
                settle (20);
                const auto keyed = detail->keyOnChainForCheck (juce::KeyPress ('r', juce::ModifierKeys::commandModifier, 0));
                auto* box = detail->renameBoxForCheck();
                check ("L1 Ctrl+R opens the name box on the selected device", keyed && box != nullptr);
                if (box != nullptr)
                {
                    box->setText ("Bright EQ", false);
                    if (shots.isNotEmpty())
                        shoot (*detail, "device-rename");
                    box->onReturnKey();
                }
                settle (40);
                check ("L1 Enter names the device (the slot's own name)", offline.getSong().mixer[2].effects[0].title == "Bright EQ");
                offline.undo();
                settle (20);
                check ("L1 one undo step", offline.getSong().mixer[2].effects[0].title.empty());
            }
            else
                check ("L1 the Clip-launch layout has its Device View", false);

            // ---- QW-L2: Optimize Arrangement Height (H), a toggle; the heights are the song's
            {
                auto& pl = ui.getPlaylistForSnapshot();
                const auto heights = [&offline] {
                    std::vector<int> h;
                    for (int t = 0; t < 3; ++t)
                        h.push_back (t < (int) offline.getSong().playlistTracks.size() ? offline.getSong().playlistTracks[(std::size_t) t].height : 0);
                    return h;
                };
                const auto first = heights();
                if (shots.isNotEmpty())
                {
                    ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
                    settle (40);
                    shoot (ui, "arrangement-before-h");
                }
                const auto optimized = pl.optimizeArrangementHeight();
                if (shots.isNotEmpty())
                {
                    settle (40);
                    shoot (ui, "arrangement-after-h");
                }
                const auto after = heights();
                check ("L2 H: the three tracks get one taller height", optimized && after[0] > 0 && after[0] == after[1] && after[1] == after[2] && after != first,
                       juce::String (after[0]));
                const auto restored = ! pl.optimizeArrangementHeight();
                check ("L2 H again: the earlier heights back", restored && heights() == first);
                pl.optimizeArrangementHeight();
                offline.undo();
                settle (20);
                check ("L2 one undo step", heights() == first);
            }
            ui.setClipLaunchWorkflow (false);
            DetailView::shownSetting = shownBefore;
            DetailView::devicesPage = devicesBefore;
            closeModals();
        }

        // =========================================== the Simple layout ===========================================
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.selectTabForSnapshot (2);
            ui.setLayoutStyle (layoutstyle::Style::simple);
            offline.dispatchPendingMessages();
            auto* simple = ui.getSimpleWorkflowForSnapshot();
            check ("S the Simple workflow", simple != nullptr);
            if (simple != nullptr)
            {
                simple->addDrumsForSnapshot ({}, true);
                offline.dispatchPendingMessages();
                simple->hideChooser();
                int drums = -1;
                for (int t = 0; t < (int) offline.getSong().playlistTracks.size() && drums < 0; ++t)
                    if (simpletracks::kindOf (offline.getSong(), t) == simpletracks::Kind::drums)
                        drums = t;
                ui.getPlaylistForSnapshot().selectTrack (drums);
                offline.dispatchPendingMessages();

                // ---- QW-S1: Unsolo all
                {
                    auto menu = ui.getPlaylistForSnapshot().trackMenuForSnapshot (drums);
                    const auto* unsolo = find (menu, tr ("Unsolo all"));
                    check ("S1 the track menu: Unsolo all after Reset all tracks, greyed with nothing soloed",
                           unsolo != nullptr && ! unsolo->isEnabled && before (rows (menu), tr ("Reset all tracks (level and pan)"), tr ("Unsolo all")));
                    const auto insert = simpletracks::insertOf (offline.getSong(), drums);
                    offline.editSong ([insert] (Song& s) { s.mixer[(std::size_t) insert].solo = true; });
                    menu = ui.getPlaylistForSnapshot().trackMenuForSnapshot (drums);
                    shootMenu ("simple-track-menu", menu);
                    check ("S1 with a soloed track: Unsolo all clears it", run (menu, tr ("Unsolo all")) && ! mixerops::anySolo (offline.getSong()));
                }

                // ---- QW-S2: Rotate left / right on a Drum Machine row
                if (auto* dock = simple->dockForSnapshot(); dock != nullptr && dock->stepsRowsForCheck() > 0)
                {
                    const auto pattern = dock->stepsPatternForCheck();
                    const auto row = simplesteps::kitRows (offline.getSong(), drums)[0];
                    const auto steps = dock->stepsCountForCheck();
                    offline.editSong ([pattern, row] (Song& s) {
                        auto& p = s.patterns[(std::size_t) pattern];
                        p.notes.erase (std::remove_if (p.notes.begin(), p.notes.end(), [row] (const Note& n) { return n.channel == row; }), p.notes.end());
                    });
                    for (const auto step : { 0, 4 })
                        dock->stepsClickForCheck (0, step);
                    dock->stepsClickForCheck (0, steps - 1);
                    offline.dispatchPendingMessages();
                    auto menu = dock->stepsRowMenuForCheck (0);
                    shootMenu ("simple-drum-row-menu", menu);
                    // (round 190yv added the fills and Clear row below a separator: audit C-simpleDrumMachine 23729a)
                    check ("S2 the row menu: Rotate left, Rotate right", rows (menu).joinIntoString ("|") == tr ("Rotate left") + "|" + tr ("Rotate right") + "|-|" + tr ("Fill each 2 steps") + "|" + tr ("Fill each 4 steps") + "|" + tr ("Clear row"));
                    run (menu, tr ("Rotate right"));
                    const auto& p = offline.getSong().patterns[(std::size_t) pattern];
                    check ("S2 Rotate right: steps 1, 5 and the last move to 2, 6 and 1", p.hasStep (row, 1) && p.hasStep (row, 5) && p.hasStep (row, 0)
                                                                                                 && ! p.hasStep (row, 4) && ! p.hasStep (row, steps - 1));
                    menu = dock->stepsRowMenuForCheck (0);
                    run (menu, tr ("Rotate left"));
                    const auto& q = offline.getSong().patterns[(std::size_t) pattern];
                    check ("S2 Rotate left: back", q.hasStep (row, 0) && q.hasStep (row, 4) && q.hasStep (row, steps - 1) && ! q.hasStep (row, 1));
                }
                else
                    check ("S2 the Drum Machine tab", false);
            }

            // ---- QW-S3: the Tools guide's Simple rows
            {
                juce::StringArray missing;
                for (const auto* id : { "simple.keyboard", "simple.editor", "simple.effects", "simple.pads", "simple.drumMachine", "simple.controls",
                                        "simple.tuner", "simple.lyrics", "simple.automation", "simple.sections", "simple.starters" })
                    if (toolsguide::findItem (id) == nullptr)
                        missing.add (id);
                check ("S3 the Tools guide has a row for each Simple part (11)", missing.isEmpty(), missing.joinIntoString (", "));
            }
            closeModals();
        }

        layoutstyle::setCurrent (layoutBefore);
        dir.deleteRecursively();
        return result;
#endif
    }
