    // Round 192e (reported issues for 0.1.36). Included in the app class of Main.cpp; --issues192etest <report> [<shot
    // prefix>] and --selftest "issues192e". Every part goes the way the user went: a key through MainComponent::keyPressed,
    // a file through the Playlist's drop, a click through its mouseDown. Leaves no window or menu behind.
    juce::String issues192eCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        Xm190Kit kit { log, shots };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        Xm190Kit::closeModals();
        const auto styleWas = layoutstyle::current();
        const auto gridWas = EditorGlobals::get().getGridOption();
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            Xm190Kit::settle (60);
            Xm190Kit::closeModals();

            // ===== #551: Shift+D (Discard lengths) with the typing keyboard on, as LYNX starts =================================
            {
                ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
                ui.workspaceForTest().activate (workspace::Panel::pianoRoll);
                Xm190Kit::settle (40);
                const auto notes = [&offline] { return offline.getSong().activePattern().notes.vec(); };
                const auto key = [&ui] (char letter) {
                    ui.keyPressed (juce::KeyPress (letter, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), (juce::juce_wchar) letter));
                    Xm190Kit::settle (30);
                };
                const auto setNotes = [&offline] {
                    offline.editSong ([] (Song& s) {
                        auto& p = s.activePattern();
                        Note a, b;
                        a.start = 0, a.length = 3 * ticksPerStep, a.key = 60, a.channel = 0;
                        b.start = 8 * ticksPerStep, b.length = ticksPerStep / 2, b.key = 64, b.channel = 0;
                        p.notes = { a, b };
                    });
                    offline.setSelectedChannel (0);
                    Xm190Kit::settle (30);
                };
                const auto lengths = [&notes] {
                    juce::String t;
                    for (const auto& n : notes())
                        t << (nolength::is (n) ? juce::String ("none") : juce::String (n.length)) << " ";
                    return t.trim();
                };
                for (const auto piano : { false, true })
                {
                    ui.setTypingPianoForTest (piano);
                    const juce::String with = piano ? ", typing keyboard on" : ", typing keyboard off";
                    EditorGlobals::get().setGridOption (grid::noneOption);
                    setNotes();
                    key ('D');
                    kit.check ("#551 Shift+D without snap: notes of no length" + with, lengths() == "none none", lengths());
                    // FL sets the snap's length, shorter notes grow to it (the reporter's video: 1/3 beat after 1/4 beat)
                    for (std::size_t i = 0; i < grid::options().size(); ++i)
                        if (grid::options()[i].kind == grid::Kind::ticks)
                        {
                            EditorGlobals::get().setGridOption ((int) i);
                            setNotes();
                            key ('D');
                            const auto want = juce::String (grid::options()[i].ticks);
                            kit.check ("#551 Shift+D with snap " + juce::String (grid::options()[i].name) + ": that length" + with, lengths() == want + " " + want, lengths());
                        }
                }
                kit.snap (ui, {}, "551-discard");
                // the other Shift + letter keys that did nothing with the typing keyboard on
                setNotes();
                ui.setTypingPianoForTest (true);
                std::vector<std::string> ran;
                MainComponent::actionFilterForCheck = [&ran] (const std::string& id) {
                    ran.push_back (id);
                    return false;
                };
                for (const auto& [letter, id] : std::vector<std::pair<char, std::string>> { { 'C', "pianoRoll.selectByColour" }, { 'I', "pianoRoll.invertSelection" }, { 'G', "pianoRoll.groupNotes" } })
                {
                    ran.clear();
                    key (letter);
                    kit.check (juce::String ("#551 Shift+") + letter + " with the typing keyboard on", ran == std::vector<std::string> { id }, ran.empty() ? juce::String ("(nothing)") : juce::String (ran.front()));
                }
                MainComponent::actionFilterForCheck = nullptr;
                Xm190Kit::closeModals();
            }

            // ===== #554: a sample dropped in the Playlist is what the next click places =========================================
            {
                EditorGlobals::get().setGridOption (grid::screenOption);
                ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
                const auto folder = juce::File::createTempFile ("lynx192e");
                folder.createDirectory();
                const auto wave = [&folder] (const juce::String& name) {
                    const auto file = folder.getChildFile (name);
                    juce::AudioBuffer<float> tone (1, 24000);
                    for (int i = 0; i < tone.getNumSamples(); ++i)
                        tone.setSample (0, i, 0.2f * std::sin ((float) i * 0.03f));
                    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
                    juce::WavAudioFormat wav;
                    if (std::unique_ptr<juce::AudioFormatWriter> writer (stream != nullptr ? wav.createWriterFor (stream.get(), 48000.0, 1, 16, {}, 0) : nullptr); writer != nullptr)
                    {
                        stream.release();
                        writer->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
                    }
                    return file.getFullPathName();
                };
                const auto one = wave ("one.wav"), two = wave ("two.wav"), three = wave ("three.wav");
                auto& pl = ui.getPlaylistForSnapshot();
                pl.setToolForSnapshot (EditTool::pencil);
                Xm190Kit::settle (40);
                const auto place = [&pl] (int bar, int track) {
                    return juce::Point<int> ((int) pl.xOfTickForSnapshot ((double) bar * 4 * ppq) + 3, pl.trackRowForSnapshot (track).getCentreY());
                };
                const auto drop = [&] (juce::StringArray files, juce::Point<int> p) {
                    pl.filesDropped (files, p.x, p.y);
                    Xm190Kit::settle (60);
                };
                const auto clickAt = [&] (juce::Point<int> p) {
                    const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                    pl.mouseDown (Xm190Kit::event (pl, p, left));
                    pl.mouseUp (Xm190Kit::event (pl, p, left));
                    Xm190Kit::settle (40);
                };
                const auto last = [&offline] {
                    const auto& s = offline.getSong();
                    if (s.playlist.empty())
                        return juce::String ("(no clip)");
                    const auto& c = s.playlist.back();
                    return c.kind == ClipKind::audio && c.channel >= 0 && c.channel < (int) s.channels.size() ? lynx::utf8text::toJuce (s.channels[(std::size_t) c.channel].name)
                                                                                                             : juce::String ("(not audio)");
                };
                const auto clips = [&offline] { return (int) offline.getSong().playlist.size(); };
                drop ({ one }, place (0, 0));
                const auto afterDrop = clips();
                const auto channels = (int) offline.getSong().channels.size();
                clickAt (place (4, 2));
                kit.check ("#554 a click after the drop places the dropped sample", clips() == afterDrop + 1 && last() == "one", last());
                kit.check ("#554 ...on the same channel (no new one)", (int) offline.getSong().channels.size() == channels);
                kit.snap (ui, {}, "554-after-click");
                // ===== #557: F4 is FL's "next empty pattern", with a track selected too: its box says so ======================
                {
                    ui.keyPressed (juce::KeyPress (juce::KeyPress::F4Key));
                    auto* box = juce::Component::getCurrentlyModalComponent();
                    kit.check ("#557 F4's box says that it names the next empty pattern", box != nullptr && box->getName() == tr ("Next empty pattern (and name it)"),
                               box != nullptr ? box->getName() : juce::String ("(no box)"));
                    Xm190Kit::closeModals();
                }
                drop ({ two, three }, place (0, 3));
                clickAt (place (4, 6));
                kit.check ("#554 two files dropped: the last one", last() == "three", last());
                // undone: its channel is gone, a click places the pattern again
                while (offline.canUndo() && (int) offline.getSong().channels.size() > channels)
                    offline.undo();
                Xm190Kit::settle (30);
                clickAt (place (6, 7));
                kit.check ("#554 the drop undone: the pattern again", ! offline.getSong().playlist.empty() && offline.getSong().playlist.back().kind == ClipKind::pattern, last());

                // ===== #557: the track's own rename window suggests the name in its header; OK without typing renames nothing ===
                {
                    const auto track = 20, unnamed = 21;
                    offline.editSong ([track] (Song& s) {
                        while ((int) s.mixer.size() <= 8 && trackmodes::addMixerTrack (s) > 0) {}
                        s.mixer[8].name = "Insert 8";
                        if ((int) s.playlistTracks.size() <= track + 1)
                            s.playlistTracks.resize ((std::size_t) track + 2);
                        trackmodes::linkToMixerTrack (s, track, 8);
                    });
                    const auto trackOf = [&offline] (int t) { return offline.getSong().playlistTracks[(std::size_t) t]; };
                    const auto names = [&] { return juce::String (trackOf (track).name) + " | " + juce::String (offline.getSong().mixer[8].name); };
                    // the window from the track's menu; `typed` empty: OK as it opened. Answers with the name it suggested
                    const auto rename = [&] (int t, const juce::String& typed) {
                        auto menu = pl.trackMenuForCheck (t);
                        const auto entry = tr ("Rename, color and icon...");
                        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                            if ((it.getItem().text == entry || it.getItem().text == theme::mnemonic (entry, 'R')) && it.getItem().action)
                            {
                                it.getItem().action();
                                break;
                            }
                        auto* box = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
                        auto* editor = box != nullptr ? box->getTextEditor ("name") : nullptr;
                        if (editor == nullptr)
                            return juce::String ("(no window)");
                        const auto suggested = editor->getText();
                        if (typed.isNotEmpty())
                            editor->setText (typed, false);
                        box->exitModalState (1);
                        Xm190Kit::settle (40);
                        return suggested;
                    };
                    kit.check ("#557 a linked track carries its insert's name", trackOf (track).name == "Insert 8" && trackOf (track).mixerTrack == 8, names());
                    auto suggested = rename (track, {});
                    kit.check ("#557 its rename window suggests that name", suggested == "Insert 8", suggested);
                    kit.check ("#557 ...left as it is: both keep it, still linked", names() == "Insert 8 | Insert 8" && trackOf (track).mixerTrack == 8, names());
                    suggested = rename (track, "Reference");
                    kit.check ("#557 a new name goes to the track and its insert", names() == "Reference | Reference" && trackOf (track).mixerTrack == 8, names());
                    // the insert gives its name up: the header shows "Track 21", and so does the window
                    offline.editSong ([] (Song& s) { s.mixer[8].name = "Insert 8"; });
                    const auto header = tr ("Track {0}", { juce::String (track + 1) });
                    kit.check ("#557 the insert without its name: the track has none either", trackOf (track).name.empty(), names());
                    suggested = rename (track, {});
                    kit.check ("#557 ...the window suggests what the header shows", suggested == header, suggested);
                    kit.check ("#557 ...left as it is: neither the track nor its insert is renamed", names() == " | Insert 8", names());
                    offline.editSong ([] (Song& s) { s.mixer[8].name = "Drums"; });
                    kit.check ("#557 ...and the track still follows its insert", names() == "Drums | Drums", names());
                    suggested = rename (unnamed, {});
                    kit.check ("#557 an unnamed track of its own stays unnamed", suggested == tr ("Track {0}", { juce::String (unnamed + 1) }) && trackOf (unnamed).name.empty(),
                               suggested + ": " + juce::String (trackOf (unnamed).name));
                }
                folder.deleteRecursively();
                Xm190Kit::closeModals();
            }

            // ===== #552: a pin's menu opens at the pin ==========================================================================
            {
                ui.addToDesktop (0);
                ui.setVisible (true);
                const auto layoutWas = ui.getToolbarLayoutForSnapshot();
                auto layout = layoutWas;
                layout.pins.clear();
                for (const char* id : { "panel.mixer", "panel.channelRack", "panel.playlist", "panel.pianoRoll", "panel.browser" })
                    layout.pins.push_back ({ id, std::string ("Pin ") + id, true });
                ui.setToolbarLayoutForSnapshot (layout);
                Xm190Kit::settle (60);
                ui.refreshPinStatesForSnapshot();
                auto& bar = ui.pinnedBarForSnapshot();
                kit.check ("#552 the pinned row shows", bar.isShowing());
                for (int chip = 0; chip < 5; ++chip)
                {
                    const auto at = bar.chipBounds (chip);
                    if (at.isEmpty())
                        continue;
                    const auto area = ui.pinMenuOptionsForCheck (bar.pinIndexOf (chip)).getTargetScreenArea();
                    const auto mouse = juce::Desktop::getMousePosition();
                    kit.check ("#552 pin " + juce::String (chip + 1) + ": its menu opens at it", area == bar.localAreaToGlobal (at) || (area.isEmpty() && area.getPosition() == mouse),
                               area.toString() + " chip " + bar.localAreaToGlobal (at).toString() + " bar " + bar.getScreenBounds().toString());
                }
                kit.snap (ui, bar.getBounds().expanded (4, 2).getIntersection (ui.getLocalBounds()), "552-row");

                // ===== #553: a pin's tooltip =======================================================================================
                {
                    auto named = ui.getToolbarLayoutForSnapshot();
                    named.pinKeys = false; // (as the reporter: no shortcuts in the row)
                    named.pins = { { "panel.mixer", "A name of my own that is far too long for the row", true }, { "file.save", "Save", true } };
                    ui.setToolbarLayoutForSnapshot (named);
                    Xm190Kit::settle (40);
                    ui.refreshPinStatesForSnapshot();
                    const auto& map = ui.getKeyMapForSnapshot();
                    for (int chip = 0; chip < 2; ++chip)
                    {
                        const auto id = named.pins[(std::size_t) chip].id;
                        juce::Rectangle<int> target;
                        const auto tip = bar.quickTipAt (bar.chipBounds (chip).getCentre(), target);
                        const auto* action = keys::findAction (id);
                        kit.check ("#553 the check's action exists", action != nullptr, juce::String (id));
                        const auto keyText = map.chordsFor (id).empty() ? juce::String() : juce::String (keys::displayString (map.chordsFor (id).front()));
                        kit.check ("#553 pin " + juce::String (chip + 1) + ": its whole name, the function's name and the shortcut",
                                   tip.startsWith (lynx::utf8text::toJuce (named.pins[(std::size_t) chip].name)) && action != nullptr && tip.contains (tr (action->description))
                                       && keyText.isNotEmpty() && tip.fromFirstOccurrenceOf ("\t", false, false) == keyText && target == bar.chipBounds (chip), tip.replace ("\t", " | "));
                        const auto size = ui::quickTipSize (tip);
                        juce::Image im (juce::Image::ARGB, size.getWidth(), size.getHeight(), true);
                        juce::Graphics g (im);
                        ui::paintQuickTip (g, size.toFloat(), tip);
                        if (shots.isNotEmpty())
                            if (auto out = juce::File (shots + "-553-tip" + juce::String (chip + 1) + ".png").createOutputStream())
                                juce::PNGImageFormat().writeImageToStream (im, *out);
                    }
                    juce::Rectangle<int> none;
                    kit.check ("#553 no tooltip beside the pins", bar.quickTipAt ({ bar.getWidth() - 2, 2 }, none).isEmpty());
                }
                ui.setToolbarLayoutForSnapshot (layoutWas);
                Xm190Kit::settle (30);
                ui.removeFromDesktop();
                Xm190Kit::closeModals();
            }
        }
        // ===== #296: a held shortcut shows the full hint of what is under the mouse ==========================================
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1200, 700);
            Xm190Kit::settle (40);
            Xm190Kit::closeModals();
            const auto* action = keys::findAction ("help.fullHint");
            kit.check ("#296 Manage shortcuts lists it, with a key of its own", action != nullptr && ! action->defaults.empty());
            const auto& map = ui.getKeyMapForSnapshot();
            const auto chords = map.chordsFor ("help.fullHint");
            if (! chords.empty())
                for (const auto& a : keys::actions())
                    if (std::string (a.id) != "help.fullHint")
                        for (const auto& c : map.chordsFor (a.id))
                            kit.check ("#296 its key is free", ! (c == chords.front()), a.id);
            const juce::String longText = juce::String ("Tools for the clips: [LMB] draws, [Shift][LMB] copies, [RMB] deletes") + " " + juce::String::repeatedString ("and more words that the bar has no room for, ", 8) + "the end";
            ui::Hint under { longText, "50 %", false, false };
            auto down = true;
            ui.hoveredHintForCheck = [&under] { return under; };
            ui.keyDownForCheck = [&down] (int) { return down; };
            const auto song = offline.getPublishCount();
            const juce::KeyPress held (juce::KeyPress::F1Key, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), 0);
            const auto shown = [&ui] { return ui.heldHintForCheck(); };
            ui.keyPressed (held);
            kit.check ("#296 held: the whole text shows, its last words too", shown().startsWith (ui::plainHint (longText).substring (0, 40)) && shown().contains ("the end") && shown().contains ("50 %"), shown());
            ui.keyPressed (held); // (the key repeats while it is held)
            ui.updateHeldHint();
            kit.check ("#296 ...and stays while it is held", shown().contains ("the end"), shown());
            under = { "Another control", {}, false, false };
            ui.updateHeldHint();
            kit.check ("#296 the pointer goes to another control: its hint", shown() == "Another control", shown());
            under = {};
            ui.updateHeldHint();
            kit.check ("#296 nothing under the pointer: no bubble", shown().isEmpty(), shown());
            under = { "Another control", {}, false, false };
            ui.updateHeldHint();
            down = false;
            ui.updateHeldHint();
            kit.check ("#296 let go: the bubble goes", shown().isEmpty(), shown());
            ui.updateHeldHint();
            kit.check ("#296 ...and nothing else changed", shown().isEmpty() && offline.getPublishCount() == song && ! offline.canUndo(), shown());
            Xm190Kit::closeModals();
        }

        // ===== #294: the Master and return rows, their setting and the menus say the same ====================================
        {
            const auto rowsWas = mixerrows::shown, masterWas = mixerrows::masterShown, returnsWas = mixerrows::returnsShown;
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1400, 800);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            Xm190Kit::settle (40);
            Xm190Kit::closeModals();
            auto& pl = ui.getPlaylistForSnapshot();
            const auto rowsOn = [&pl] {
                auto* rows = pl.getMixerRowsForSnapshot();
                return rows != nullptr && rows->isVisible() && ! rows->insertsShown().empty();
            };
            const auto isOn = [] { return workflowextras::extraOn ("playlist.mixerRows").value_or (false); };
            // the item of the track header's menu: its tick, and a way to run it
            const auto item = [&pl] {
                juce::PopupMenu menu = pl.trackMenuForCheck (3);
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    if (it.getItem().text.startsWith (tr ("Master and return rows at the bottom of the Playlist (LYNX)")))
                        return std::make_pair (it.getItem().isTicked, it.getItem().action);
                return std::make_pair (false, std::function<void()>());
            };
            workflowextras::setExtra ("playlist.mixerRows", false);
            Xm190Kit::settle (20);
            auto page = makeExtrasPage (offline, {}, false);
            page->setBounds (0, 0, 700, 700);
            page->setVisible (true);
            const auto pageSays = [&page] {
                juce::Component* found = nullptr;
                std::function<void (juce::Component&)> walk = [&walk, &found] (juce::Component& c) {
                    if (c.getComponentID() == "playlist.mixerRows")
                        found = &c;
                    for (auto* child : c.getChildren())
                        walk (*child);
                };
                walk (*page);
                auto* toggle = dynamic_cast<juce::ToggleButton*> (found);
                return toggle != nullptr && toggle->getToggleState();
            };
            const auto agree = [&] (const juce::String& when, bool on) {
                Xm190Kit::settle (20);
                kit.check ("#294 " + when + ": the rows, the setting, the open Settings page and the track menu all say " + (on ? "on" : "off"),
                           rowsOn() == on && isOn() == on && pageSays() == on && item().first == on,
                           juce::String ("rows ") + (rowsOn() ? "1" : "0") + " setting " + (isOn() ? "1" : "0") + " page " + (pageSays() ? "1" : "0") + " menu " + (item().first ? "1" : "0"));
            };
            kit.check ("#294 the track header's menu has the rows' switch", item().second != nullptr);
            if (const auto run = item().second)
                run();
            else
                workflowextras::setExtra ("playlist.mixerRows", true);
            agree ("switched on from the track menu", true);
            kit.snap (ui, {}, "294-rows");
            workflowextras::setExtra ("playlist.mixerRows", false); // (what "Hide the mixer rows" runs)
            agree ("hidden from the rows' own menu", false);
            if (const auto run = item().second)
                run();
            else
                workflowextras::setExtra ("playlist.mixerRows", true);
            agree ("back from the track menu", true);
            // the Master hidden in a song that has a return, then a song without one: the rows stayed on with nothing to show
            mixerrows::masterShown = false;
            offline.editSong ([] (Song& s) { s.mixer[5].liveReturn = true; });
            pl.refreshViewOptions();
            agree ("with the Master hidden and a return", true);
            offline.setSong (Song::makeDefault());
            pl.refreshViewOptions();
            agree ("then a song without returns", true);
            page.reset();
            workflowextras::setExtra ("playlist.mixerRows", rowsWas);
            mixerrows::masterShown = masterWas;
            mixerrows::returnsShown = returnsWas;
            Xm190Kit::closeModals();
        }

        // ===== #274: the gain handle is in the middle of what shows of the clip, at every scroll position ====================
        {
            const auto followWas = cliphandle::gainFollowsView();
            AudioEngine offline (false);
            {
                auto song = Song::makeDefault();
                ChannelDef audio;
                const auto bar = (int) song.barTicks();
                audio.name = "808";
                song.channels.push_back (audio);
                Clip c;
                c.kind = ClipKind::audio;
                c.channel = (int) song.channels.size() - 1;
                c.track = 1;
                c.start = 2 * bar;
                c.length = 4 * bar;
                song.playlist.push_back (c);
                offline.setSong (song);
            }
            MainComponent ui (offline, false);
            ui.setSize (1400, 800);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            Xm190Kit::settle (40);
            Xm190Kit::closeModals();
            auto& pl = ui.getPlaylistForSnapshot();
            const auto clip = (int) offline.getSong().playlist.size() - 1;
            pl.setViewForSnapshot (800.0, 0, 0); // (the clip: 3200 px)
            const auto left = (float) pl.headerWidthForSnapshot(), right = (float) pl.gridAreaForHints().getRight();
            workflowextras::setExtra ("playlist.gainHandleFollowsView", true);
            juce::StringArray bad;
            for (int step = 0; step <= 40; ++step)
            {
                pl.setScrollTickForSnapshot (((double) step * 0.15) * (double) offline.getSong().barTicks());
                const auto box = pl.clipBoundsForSnapshot (clip).toFloat();
                const auto from = juce::jmax (box.getX(), left), to = juce::jmin (box.getRight(), right);
                const auto handle = pl.gainHandleForSnapshot (clip);
                if (to - from < 30.0f ? ! handle.isEmpty() : std::abs (handle.getCentreX() - (from + to) * 0.5f) > 1.0f)
                    bad.add (juce::String (step) + ": " + juce::String (handle.getCentreX(), 0) + " for " + juce::String ((from + to) * 0.5f, 0));
            }
            kit.check ("#274 the handle is in the middle of the clip's visible part at 41 scroll positions", bad.isEmpty(), bad.joinIntoString (", "));
            pl.setViewForSnapshot (96.0, 0, 0);
            const auto whole = pl.gainHandleForSnapshot (clip);
            workflowextras::setExtra ("playlist.gainHandleFollowsView", false);
            kit.check ("#274 the whole clip in view: where FL has it", whole == pl.gainHandleForSnapshot (clip) && ! whole.isEmpty());
            workflowextras::setExtra ("playlist.gainHandleFollowsView", followWas);
            // the LYNX extra: the gain at the right end of the title bar, in view, dragged as the handle is
            {
                const auto inTitleWas = cliphandle::gainInTitle();
                pl.setViewForSnapshot (800.0, 0, 0);
                pl.setScrollTickForSnapshot (3.0 * (double) offline.getSong().barTicks());
                const auto left1 = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                const auto now = [&offline, clip] { return offline.getSong().playlist[(std::size_t) clip]; };
                const auto dragUp = [&] (juce::Point<int> from) {
                    pl.mouseDown (Xm190Kit::event (pl, from, left1));
                    pl.mouseDrag (Xm190Kit::event (pl, from.translated (0, -40), left1));
                    pl.mouseUp (Xm190Kit::event (pl, from.translated (0, -40), left1));
                    Xm190Kit::settle (30);
                };
                workflowextras::setExtra ("playlist.clipGainInTitle", false);
                kit.check ("#274 off (FL): no number in the title bar", pl.gainReadoutForCheck (clip).isEmpty());
                workflowextras::setExtra ("playlist.clipGainInTitle", true);
                const auto number = pl.gainReadoutForCheck (clip);
                kit.check ("#274 on: the number is in the title bar's visible part", ! number.isEmpty() && pl.gridAreaForHints().toFloat().contains (number)
                                                                                       && number.getBottom() <= (float) pl.clipBoundsForSnapshot (clip).getY() + 13.0f, number.toString());
                const auto before = now();
                pl.hoverFadeForSnapshot (clip, 0);
                kit.snap (ui, {}, "274-gain-in-title");
                dragUp (number.getCentre().toInt());
                kit.check ("#274 on: a drag on it changes the gain and leaves the clip there", now().gain > before.gain && now().start == before.start && now().track == before.track,
                           juce::String (before.gain, 3) + " -> " + juce::String (now().gain, 3));
                workflowextras::setExtra ("playlist.clipGainInTitle", inTitleWas);
            }
            // the picture of a scroll step is shifted, not painted again: what is drawn in the middle of the view (or at its left
            // edge, the clip's menu button) went along with the clip until the mouse moved, away from where a press finds it
            {
                // (against the same scroll without the mouse over the clip: only what the hover draws counts here)
                const auto scrolled = [&] (int hovered) {
                    PlaylistComponent alone (offline);
                    alone.setBounds (0, 0, 1400, 700);
                    alone.setVisible (true);
                    alone.setViewForSnapshot (800.0, 0, 0);
                    alone.hoverFadeForSnapshot (hovered, 0);
                    return alone.scrollFramesCheck ({}, {}, hovered >= 0 ? "274-hover" : "274-plain");
                };
                const auto differ = [] (const juce::String& report) {
                    return report.contains ("result=SKIPPED") ? 0 : report.contains (", differ: ") ? report.fromFirstOccurrenceOf (", differ: ", false, false).getIntValue() : -1;
                };
                const auto plain = scrolled (-1), hover = scrolled (clip);
                kit.check ("#274 scrolled with the mouse over the clip: every frame has the handle where a press finds it", differ (hover) >= 0 && differ (hover) == differ (plain),
                           "with: " + hover.trim().replace ("\n", "; ").substring (0, 700) + " | without: " + plain.trim().replace ("\n", "; ").substring (0, 700));
            }
            Xm190Kit::closeModals();
        }

        // ===== #277 and #291: an audio clip zoomed in to its samples, and stretched around the song position =================
        {
            const auto stretchWas = EditorGlobals::get().stretchOnResize;
            const auto gripWas = stretchgrip::patternOn;
            const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-issues192e-sine.wav");
            wav.deleteFile();
            {
                juce::WavAudioFormat format;
                std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (wav), 48000.0, 1, 24, {}, 0));
                juce::AudioBuffer<float> buffer (1, 48000 * 8);
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                    buffer.setSample (0, i, 0.5f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * (float) i / 48000.0f));
                if (writer != nullptr)
                    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
            }
            AudioEngine offline (false);
            const auto setClip = [&offline, &wav] (std::int64_t start, std::int64_t length) {
                auto song = Song::makeDefault();
                song.mode = PlayMode::song;
                song.bpm = 120.0;
                ChannelDef audio;
                audio.name = "Sine";
                audio.instrument = InstrumentKind::audioClip;
                audio.samplePath = wav.getFullPathName().toStdString();
                song.channels.push_back (audio);
                Clip c;
                c.kind = ClipKind::audio;
                c.channel = (int) song.channels.size() - 1;
                c.track = 1;
                c.start = start;
                c.length = length;
                song.playlist = { c };
                offline.setSong (song);
            };
            setClip (4 * ppq, 16 * ppq);
            MainComponent ui (offline, false);
            ui.setSize (1400, 800);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            Xm190Kit::settle (40);
            Xm190Kit::closeModals();
            auto& pl = ui.getPlaylistForSnapshot();
            const auto path = wav.getFullPathName();
            offline.getSampleLibrary().load (path);
            const auto ready = [&] { return ui::WaveformCache::getInstance()->find (path, [&] { return offline.getSampleLibrary().findLoaded (path); }) != nullptr; };
            for (int i = 0; i < 100 && ! ready(); ++i)
                Xm190Kit::settle (50);
            kit.check ("#277 the sine's waveform is ready", ready());

            // ---- #277: the middle line over the samples
            {
                const auto picture = [&] (int law, double perBar, double scroll) { // 0 as in FL, 1 soft, 2 off
                    workflowextras::setExtra ("playlist.softMiddleLine", law == 1);
                    workflowextras::readUiOption ("hideMiddleLine", law == 2);
                    pl.setViewForSnapshot (perBar, 0, 0);
                    pl.setScrollTickForSnapshot (scroll);
                    pl.refreshViewOptions();
                    const auto body = pl.clipBoundsForSnapshot (0).withTrimmedTop (14).reduced (0, 3).getIntersection (pl.gridAreaForHints()).reduced (4, 0);
                    return pl.createComponentSnapshot (body, true, 1.0f).convertedToFormat (juce::Image::ARGB);
                };
                const auto light = [] (const juce::Image& i, int x, int y) { return i.getPixelAt (x, y).getPerceivedBrightness(); };
                const auto deep = maxPixelsPerTick * (double) offline.getSong().barTicks();
                const auto fl = picture (0, deep, 6.0 * ppq), soft = picture (1, deep, 6.0 * ppq), off = picture (2, deep, 6.0 * ppq);
                int row = -1, most = 0;
                for (int y = 0; y < fl.getHeight(); ++y)
                {
                    int n = 0;
                    for (int x = 0; x < fl.getWidth(); ++x)
                        n += std::abs (light (fl, x, y) - light (off, x, y)) > 0.05f ? 1 : 0;
                    if (n > most)
                        most = n, row = y;
                }
                kit.check ("#277 As in FL draws the line, Off does not", row >= 0 && most > fl.getWidth() / 2, "row " + juce::String (row) + ", " + juce::String (most) + " px of " + juce::String (fl.getWidth()));
                double line = 0.0, faint = 0.0, wave = 0.0;
                if (row >= 0)
                    for (int x = 0; x < fl.getWidth(); ++x)
                    {
                        // (away from the wave, where only the line is on that row)
                        if (std::abs (light (off, x, row) - light (off, x, juce::jmax (0, row - 1))) < 0.01f && std::abs (light (off, x, row) - light (off, x, juce::jmin (fl.getHeight() - 1, row + 1))) < 0.01f)
                        {
                            line += std::abs (light (fl, x, row) - light (off, x, row));
                            faint += std::abs (light (soft, x, row) - light (off, x, row));
                        }
                        for (int y = 0; y < fl.getHeight(); ++y)
                            if (std::abs (y - row) > 2)
                                wave += std::abs (light (soft, x, y) - light (fl, x, y));
                    }
                kit.check ("#277 Soft: the line at about a third of FL's", line > 0.0 && faint / line > 0.25 && faint / line < 0.45, juce::String (line > 0.0 ? faint / line : 0.0, 3));
                kit.check ("#277 Soft: the samples' own line is stronger", wave > 1.0, juce::String (wave, 2));
                // zoomed out, Soft is FL's picture to the pixel
                const auto flWide = picture (0, 96.0, 0.0), softWide = picture (1, 96.0, 0.0);
                auto same = flWide.getBounds() == softWide.getBounds();
                for (int y = 0; same && y < flWide.getHeight(); ++y)
                    for (int x = 0; same && x < flWide.getWidth(); ++x)
                        same = flWide.getPixelAt (x, y) == softWide.getPixelAt (x, y);
                kit.check ("#277 zoomed out, Soft and As in FL are the same picture", same);
                for (const auto law : { 0, 1, 2 })
                {
                    picture (law, deep, 6.0 * ppq);
                    kit.snap (ui, {}, "277-line-" + juce::String (law == 0 ? "fl" : law == 1 ? "soft" : "off"));
                }
                workflowextras::readUiOption ("hideMiddleLine", false);
                workflowextras::setExtra ("playlist.softMiddleLine", true);
            }

            // ---- #291: with "Stretch from the song position" the audio under the pin stays, the clip stretches around it
            {
                const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                const auto clip = [&offline] { return offline.getSong().playlist[0]; };
                // which tick of the unstretched audio plays at song tick `tick`
                const auto audioAt = [&clip] (double tick) {
                    const auto c = clip();
                    return ((double) c.offset + (double) c.offsetFraction + tick - (double) c.start);
                };
                const auto fresh = [&] (double start, double length, double position) {
                    setClip ((std::int64_t) std::llround (start * ppq), (std::int64_t) std::llround (length * ppq));
                    EditorGlobals::get().stretchOnResize = true;
                    stretchgrip::patternOn = true;
                    pl.setViewForSnapshot (200.0, 0, 0);
                    pl.setScrollTickForSnapshot (0.0);
                    pl.setPlayheadForSnapshot (position * ppq);
                    Xm190Kit::settle (20);
                };
                const auto at = [&pl] (double beat) { return juce::Point<int> ((int) std::lround (pl.xOfTickForSnapshot (beat * ppq)), (int) pl.gripBandForSnapshot (0).getCentreY()); };
                const auto dragBeat = [&] (double from, double to) {
                    const auto a = at (from), b = at (to);
                    pl.mouseDown (Xm190Kit::event (pl, a, left));
                    pl.mouseDrag (Xm190Kit::event (pl, b, left));
                    pl.mouseUp (Xm190Kit::event (pl, b, left));
                    Xm190Kit::settle (20);
                };
                const auto told = [&clip] { return "start " + juce::String ((double) clip().start / ppq, 4) + ", length " + juce::String ((double) clip().length / ppq, 4); };
                const auto held = [&] (double position, double audioBefore, double ratio) { return std::abs (audioAt (position * ppq) / ratio - audioBefore * ppq) < 0.01; };

                fresh (4, 16, 12);
                dragBeat (16, 15);
                kit.check ("#291 off: the start stays (as before)", clip().start == 4 * ppq && clip().length < 16 * ppq, told());

                pl.runAction ("playlist.stretchFromPosition");
                fresh (4, 16, 12);
                kit.snap (ui, {}, "291-pin");
                kit.check ("#291 the pin's hint says what it does",
                           pl.hintAt (at (12.0)).text.contains (tr ("Pin at the song position: the audio here stays while you stretch the clip on either side; move the song position to move the pin")), pl.hintAt (at (12.0)).text);
                dragBeat (16, 15);
                kit.check ("#291 pin at beat 12, beat 16 dropped on 15: from 6 to 18", clip().start == 6 * ppq && clip().length == 12 * ppq, told());
                kit.check ("#291 the audio at the pin stays", held (12.0, 8.0, 0.75), juce::String (audioAt (12.0 * ppq) / ppq, 4));
                kit.snap (ui, {}, "291-pin-dragged");
                fresh (4, 16, 12);
                dragBeat (8, 9);
                kit.check ("#291 the same from the pin's left side: beat 8 dropped on 9", clip().start == 6 * ppq && clip().length == 12 * ppq, told());

                fresh (4, 16, 12);
                juce::MouseWheelDetails up {};
                up.deltaY = 0.2f;
                for (const auto beat : { 16.0, 8.0 })
                {
                    fresh (4, 16, 12);
                    pl.mouseWheelMove (Xm190Kit::event (pl, at (beat), {}), up);
                    const auto ratio = (double) clip().stretch;
                    kit.check ("#291 the wheel at beat " + juce::String ((int) beat) + ": longer on both sides of the pin", clip().start < 4 * ppq && clip().start + clip().length > 20 * ppq && held (12.0, 8.0, ratio), told());
                }
                fresh (4, 16, 12);
                pl.selectClipsForSnapshot ({ 0 });
                pl.runAction ("playlist.stretchShorter");
                kit.check ("#291 the key: shorter on both sides of the pin", clip().start > 4 * ppq && clip().start + clip().length < 20 * ppq && held (12.0, 8.0, (double) clip().stretch), told());

                // longer than the room before the pin: the song starts at 0, the audio before it is cut, the pin still holds
                fresh (1, 8, 4);
                dragBeat (6, 8);
                kit.check ("#291 no room on the left: cut at the song's start, the end where it belongs", clip().start == 0 && clip().length == 14 * ppq && held (4.0, 3.0, 2.0), told());

                fresh (4, 16, 2);
                dragBeat (16, 15);
                kit.check ("#291 the song position outside the clip: from its start", clip().start == 4 * ppq && clip().length < 16 * ppq, told());

                // where the switch is found
                auto menu = false;
                for (auto* child : pl.getChildren())
                    if (auto* b = dynamic_cast<IconButton*> (child); b != nullptr && ui::quickTipOf (*b).upToFirstOccurrenceOf ("\t", false, false) == tr ("Stretch audio when resizing audio clips"))
                        menu = b->onRightClick != nullptr;
                kit.check ("#291 STRETCH has a right-click menu", menu);
                auto found = false;
                for (const auto& item : ui.paletteItemsFullForCheck())
                    found = found || (juce::String (item.entry.also).contains ("anchor") && juce::String (item.entry.also).contains ("pin") && juce::String (item.entry.english).containsIgnoreCase ("stretch"));
                kit.check ("#291 the search field finds it under anchor and pin", found);
                if (juce::String (workflowextras::uiOptionsText()).contains ("stretchFromPosition=1"))
                    pl.runAction ("playlist.stretchFromPosition");
            }
            EditorGlobals::get().stretchOnResize = stretchWas;
            stretchgrip::patternOn = gripWas;
            Xm190Kit::closeModals();
            wav.deleteFile();
        }

        // ===== #558: Ctrl+B in the Piano roll and the Playlist, FL's rule (FL 2026 live, REA_rodada192e.md) ================
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
        {
            const auto live = style == layoutstyle::Style::clipLaunch;
            const juce::String in = live ? " (Clip-launch: as before)" : style == layoutstyle::Style::simple ? " (Simple)" : "";
            const auto step = (std::int64_t) ticksPerStep;
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (style);
            ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
            ui.workspaceForTest().activate (workspace::Panel::pianoRoll);
            Xm190Kit::settle (60);
            Xm190Kit::closeModals();
            auto& roll = ui.getPianoRollForSnapshot();
            const auto cmd = [] (char letter) { return juce::KeyPress (letter, juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0); };
            const auto fresh = [&] (std::initializer_list<std::pair<std::int64_t, std::int64_t>> notes) { // (start, length in steps)
                offline.editSong ([&] (Song& s) {
                    auto& p = s.activePattern();
                    p.lengthTicks = 0, p.draftLength = false;
                    p.notes.clear();
                    for (const auto& [start, length] : notes)
                    {
                        Note n;
                        n.start = start * step, n.length = length * step, n.key = 60 + (int) start % 12, n.channel = 0;
                        p.notes.push_back (n);
                    }
                });
                offline.setSelectedChannel (0);
                Xm190Kit::settle (30);
                roll.keyForTests (cmd ('d')); // (nothing selected, no range)
            };
            // "0 6 | 7 13": the starts in steps, the selected ones after the bar; then the range
            const auto told = [&] {
                const auto notes = offline.getSong().activePattern().notes.vec();
                const auto chosen = roll.selectionForTests();
                juce::String rest, selected;
                for (int i = 0; i < (int) notes.size(); ++i)
                    (std::find (chosen.begin(), chosen.end(), i) != chosen.end() ? selected : rest) << juce::String ((double) notes[(std::size_t) i].start / (double) step) << " ";
                const auto [from, to] = roll.timeSelectionForTests();
                juce::StringArray parts { rest.trim(), "|", selected.trim(), from >= 0 ? "[" + juce::String ((double) from / (double) step) + ".." + juce::String ((double) to / (double) step) + "]" : juce::String() };
                parts.removeEmptyStrings();
                return parts.joinIntoString (" ");
            };
            const auto select = [&] (std::vector<int> which) { roll.setSelectionForSnapshot (which); };
            const auto expect = [&] (const juce::String& what, const juce::String& fl, const juce::String& before) {
                const auto want = live ? before : fl;
                kit.check ("#558 Piano roll, " + what + in, told() == want, told() + " / want " + want);
            };

            fresh ({ { 0, 1 }, { 6, 1 } });
            select ({ 0, 1 });
            roll.keyForTests (cmd ('b'));
            expect ("two notes over 7 steps: the copy right after them", "0 6 | 7 13", "0 6 | 16 22");
            roll.setViewForTests (0.0, 14, 66); // (the picture shows the notes)
            if (! live)
                kit.snap (ui, {}, "558-roll-after" + juce::String (style == layoutstyle::Style::simple ? "-simple" : ""));
            roll.keyForTests (cmd ('b'));
            expect ("...and again", "0 6 7 13 | 14 20", "0 6 16 22 | 32 38");
            const auto picture = [&] (const juce::String& name) {
                kit.snap (ui, {}, name + (live ? "-live" : style == layoutstyle::Style::simple ? "-simple" : ""));
            };
            picture ("558-roll-again");
            offline.undo();
            Xm190Kit::settle (30);
            kit.check ("#558 Piano roll, one undo step" + in, offline.getSong().activePattern().notes.size() == 4);
            fresh ({ { 0, 1 }, { 5, 3 } });
            roll.keyForTests (cmd ('b'));
            expect ("nothing selected: all the notes", "0 5 | 8 13", "0 5 | 16 21");
            fresh ({ { 0, 1 }, { 6, 1 }, { 20, 2 } });
            select ({ 1 });
            roll.keyForTests (cmd ('b'));
            expect ("one of three", "0 6 20 | 7", "0 6 20 | 22");
            if (! live) // (the Clip-launch layout never read the range)
            {
                fresh ({ { 0, 1 }, { 6, 1 }, { 20, 2 } });
                select ({ 0 });
                roll.setTimeSelection (8 * step, 16 * step);
                roll.keyForTests (cmd ('b'));
                expect ("a range, the selected note outside it: by the range's length", "0 6 20 | 8 [16..24]", {});
                roll.keyForTests (cmd ('b'));
                expect ("...and again, the range moved on", "0 6 8 20 | 16 [24..32]", {});
                fresh ({ { 0, 1 }, { 6, 4 }, { 12, 1 } });
                roll.setTimeSelection (8 * step, 16 * step);
                picture ("558-roll-time");
                roll.keyForTests (cmd ('b'));
                picture ("558-roll-time-after");
                expect ("a range, nothing selected: the notes it touches", "0 6 12 | 14 20 [16..24]", {});
                fresh ({ { 0, 1 } });
                roll.setTimeSelection (8 * step, 16 * step);
                roll.keyForTests (cmd ('b'));
                expect ("an empty range, nothing selected: nothing", "0 | [8..16]", {});
            }
            // a copy that would hide on a note of its key goes one step further (FL 2026 live), whatever the snap; not on another key
            {
                const auto snapWas = EditorGlobals::get().getGridOption();
                for (std::size_t i = 0; i < grid::options().size(); ++i)
                    if (grid::options()[i].kind == grid::Kind::bar)
                        EditorGlobals::get().setGridOption ((int) i);
                fresh ({ { 0, 1 }, { 12, 1 }, { 13, 1 } }); // (12: the key of 0; 13: another)
                select ({ 0 });
                roll.setTimeSelection (16 * step, 28 * step);
                roll.keyForTests (cmd ('b'));
                if (! live)
                    expect ("a copy right on a note of its key: one step further", "0 12 13 | 13 [28..40]", {});
                EditorGlobals::get().setGridOption (snapWas);
            }
            // a range drawn on the ruler selects the notes it touches, Del takes them and leaves the range (FL 2026 live)
            {
                fresh ({ { 0, 1 }, { 12, 8 }, { 20, 1 }, { 40, 1 } });
                roll.setViewForTests (0.0, 14, 66);
                const auto ctrlLeft = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier | juce::ModifierKeys::ctrlModifier);
                const auto on = [&] (std::int64_t at) { return juce::Point<int> (roll.pointForTests (at, 60).x, roll.rulerYForTests()); };
                const auto from = on (16 * step + step / 4), to = on (31 * step + step / 2);
                const auto published = offline.getPublishCount();
                roll.mouseDown (Xm190Kit::event (roll, from, ctrlLeft));
                const auto dragged = [&] (juce::Point<int> p) { // (with the press's place: a drag, not a click)
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), ctrlLeft, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &roll, &roll, now, from.toFloat(), now, 1, true);
                };
                roll.mouseDrag (dragged (to));
                roll.mouseUp (dragged (to));
                Xm190Kit::settle (30);
                kit.check ("#558 ...and changes nothing in the song, and starts nothing" + in, offline.getPublishCount() == published && ! offline.getTransport().playing.load());
                const auto chosen = told().upToFirstOccurrenceOf (" [", false, false);
                kit.check ("#558 a range drawn on the ruler takes the note it starts in" + in, chosen == (live ? "0 12 40 | 20" : "0 40 | 12 20"), told());
                kit.snap (ui, {}, "558-roll-range" + juce::String (live ? "-live" : style == layoutstyle::Style::simple ? "-simple" : ""));
                const auto range = roll.timeSelectionForTests();
                roll.keyForTests (juce::KeyPress (juce::KeyPress::deleteKey));
                Xm190Kit::settle (30);
                kit.check ("#558 ...Del takes the selected notes and leaves the range" + in,
                           offline.getSong().activePattern().notes.size() == (live ? 3u : 2u) && range.first >= 0 && roll.timeSelectionForTests() == range, told());
            }
            // Ctrl+A makes the range too (the whole pattern): select all + duplicate repeats on the bar line
            fresh ({ { 0, 1 }, { 6, 1 } });
            roll.keyForTests (cmd ('a'));
            expect ("Ctrl+A: the notes and the pattern's time", "| 0 6 [0..16]", "| 0 6");
            roll.keyForTests (cmd ('b'));
            expect ("Ctrl+A, Ctrl+B: a bar later", "0 6 | 16 22 [16..32]", "0 6 | 16 22");
            // a key marker then goes to the playhead / the view, not to the range's start at bar 1 (FL 2026 live)
            fresh ({ { 0, 1 }, { 38, 1 } });
            roll.setTimeSelection (0, 48 * step);
            const auto withRange = roll.markerKeyTickForTests();
            roll.setTimeSelection (-1, -1);
            kit.check ("#558 a range from bar 1 is no place for a key marker" + in, withRange == roll.markerKeyTickForTests(), juce::String (withRange));
            roll.setTimeSelection (16 * step, 48 * step);
            kit.check ("#558 ...one from bar 2 is" + in, roll.markerKeyTickForTests() == 16 * step, juce::String (roll.markerKeyTickForTests()));
            fresh ({ { 0, 1 }, { 6, 1 } });
            roll.keyForTests (cmd ('a'));
            [&] (auto& r) { // (LYNX's own tools use a drawn range only; not in the code before the fix)
                if constexpr (requires { r.drawnTimeSelection(); })
                {
                    kit.check ("#558 Generate does not take Ctrl+A's range" + in, r.drawnTimeSelection().first < 0);
                    r.setTimeSelection (step, 2 * step);
                    kit.check ("#558 ...but a drawn one" + in, r.drawnTimeSelection() == std::pair { step, 2 * step });
                }
            }(roll);

            // the Playlist
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            Xm190Kit::settle (40);
            auto& pl = ui.getPlaylistForSnapshot();
            const auto freshClips = [&] (std::initializer_list<std::pair<std::int64_t, std::int64_t>> clips, std::int64_t from, std::int64_t to) {
                offline.editSong ([&] (Song& s) {
                    s.playlist.clear();
                    for (const auto& [start, length] : clips)
                    {
                        Clip c;
                        c.start = start * step, c.length = length * step;
                        s.playlist.push_back (c);
                    }
                    s.loopStart = from * step, s.loopEnd = to * step;
                });
                Xm190Kit::settle (30);
            };
            const auto toldClips = [&] {
                const auto& song = offline.getSong();
                const auto chosen = pl.clipSelectionForTests();
                juce::String rest, selected;
                for (int i = 0; i < (int) song.playlist.size(); ++i)
                    (std::find (chosen.begin(), chosen.end(), i) != chosen.end() ? selected : rest) << juce::String ((double) song.playlist[(std::size_t) i].start / (double) step) << " ";
                juce::StringArray parts { rest.trim(), "|", selected.trim(), song.hasLoop() ? "[" + juce::String ((double) song.loopStart / (double) step) + ".." + juce::String ((double) song.loopEnd / (double) step) + "]" : juce::String() };
                parts.removeEmptyStrings();
                return parts.joinIntoString (" ");
            };
            const auto expectClips = [&] (const juce::String& what, const juce::String& fl, const juce::String& before) {
                const auto want = live ? before : fl;
                kit.check ("#558 Playlist, " + what + in, toldClips() == want, toldClips() + " / want " + want);
            };
            freshClips ({ { 0, 9 }, { 64, 9 } }, 0, 0);
            pl.selectClipsForSnapshot ({ 0 });
            pl.keyForTests (cmd ('b'));
            expectClips ("a clip of 9 steps: the copy right after it", "0 64 | 9", "0 64 | 16");
            kit.snap (ui, {}, juce::String ("558-playlist-after") + (live ? "-live" : style == layoutstyle::Style::simple ? "-simple" : ""));
            pl.keyForTests (cmd ('b'));
            expectClips ("...and again", "0 9 64 | 18", "0 16 64 | 32");
            freshClips ({ { 0, 9 }, { 64, 9 } }, 32, 64);
            pl.selectClipsForSnapshot ({ 0 });
            picture ("558-playlist-time");
            pl.keyForTests (cmd ('b'));
            picture ("558-playlist-time-after");
            if (! live)
                expectClips ("a range, the selected clip outside it: by the range's length", "0 64 | 32 [64..96]", {});
            freshClips ({ { 0, 9 }, { 40, 9 } }, 32, 64);
            pl.selectClipsForSnapshot ({});
            pl.keyForTests (cmd ('b'));
            expectClips ("a range, nothing selected: the clips in it", "0 40 | 72 [64..96]", "0 40 | 72 [64..96]");
            offline.undo();
            Xm190Kit::settle (30);
            kit.check ("#558 Playlist, one undo step, the range too" + in, offline.getSong().playlist.size() == 2 && offline.getSong().loopStart == 32 * step);
            freshClips ({ { 0, 9 }, { 64, 9 } }, 0, 0);
            pl.keyForTests (cmd ('a'));
            expectClips ("Ctrl+A: the clips and the time up to the last clip's end", "| 0 64 [0..73]", "| 0 64 [0..80]");
        }

        // ===== issue #565: a range drawn on the ruler, FL's rule (FL's code and the reporter's video, REA_rodada192e.md) ====
        // Past the left end it stops at the start; both its edges go to the grid line nearest to the pointer.
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
        {
            const auto live = style == layoutstyle::Style::clipLaunch;
            const juce::String in = live ? " (Clip-launch: as before)" : style == layoutstyle::Style::simple ? " (Simple)" : "";
            const auto bar = (std::int64_t) 4 * ppq;
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.activePattern().notes.clear();
            offline.setSong (song);
            layoutstyle::setCurrent (style); // (the check before left the Clip-launch layout, which this window didn't see)
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (style);
            const auto snapWas = EditorGlobals::get().getGridOption();
            const auto option = [] (grid::Kind kind, int ticks = 0) {
                for (std::size_t i = 0; i < grid::options().size(); ++i)
                    if (grid::options()[i].kind == kind && (kind != grid::Kind::ticks || grid::options()[i].ticks == ticks))
                        EditorGlobals::get().setGridOption ((int) i);
            };
            const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier | juce::ModifierKeys::ctrlModifier);
            const auto leftAlt = left.withFlags (juce::ModifierKeys::altModifier);
            const auto draw = [&] (juce::Component& c, juce::Point<int> from, juce::Point<int> to, juce::ModifierKeys down, juce::ModifierKeys then) {
                const auto event = [&] (juce::Point<int> p, juce::ModifierKeys mods, bool dragged) {
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from.toFloat(), now, 1, dragged);
                };
                c.mouseDown (event (from, down, false));
                c.mouseDrag (event (to, then, true));
                c.mouseUp (event (to, then, true));
                Xm190Kit::settle (20);
            };
            struct Case
            {
                const char* what;
                double from, to;        // in grid cells; `to` below 0: past the left end
                std::pair<int, int> fl; // the range in cells
                std::pair<int, int> rollLive, playlistLive;
            };
            const Case cases[] {
                { "a bit right of both lines", 2.3, 4.3, { 2, 4 }, { 2, 5 }, { 2, 4 } },
                { "a bit left of both lines", 1.7, 3.7, { 2, 4 }, { 1, 4 }, { 1, 4 } },
                { "from right to left", 4.3, 1.7, { 2, 4 }, { 1, 5 }, { 2, 4 } },
                { "from right to left past the left end", 2.7, -0.5, { 0, 3 }, { 0, 3 }, { 0, 2 } },
                { "both edges at one line: none", 1.7, 2.2, { -1, -1 }, { 1, 3 }, { 1, 2 } },
            };
            const auto cells = [] (std::pair<std::int64_t, std::int64_t> r, std::int64_t grid) {
                return r.second <= r.first ? juce::String ("none") : juce::String ((double) r.first / (double) grid, 3) + ".." + juce::String ((double) r.second / (double) grid, 3);
            };
            const auto run = [&] (const juce::String& editor, juce::Component& c, const std::function<int (double)>& xOf, int y, const std::function<std::pair<std::int64_t, std::int64_t>()>& range,
                                  const std::function<void (double)>& zoom, const std::function<double()>& perTick, bool isRoll) {
                struct Snap
                {
                    const char* name;
                    grid::Kind kind;
                    int ticks;
                    double pixelsPerBar;
                };
                for (const auto& s : { Snap { "Bar", grid::Kind::bar, 0, 150.0 }, Snap { "Beat", grid::Kind::ticks, ppq, 600.0 }, Snap { "Step", grid::Kind::ticks, ticksPerStep, 760.0 },
                                       Snap { "1/3 beat", grid::Kind::ticks, ppq / 3, 760.0 }, Snap { "Line", grid::Kind::screen, 0, 300.0 }, Snap { "Line, zoomed out", grid::Kind::screen, 0, 30.0 } })
                {
                    option (s.kind, s.ticks);
                    zoom (s.pixelsPerBar / (double) bar);
                    Xm190Kit::settle (20);
                    const auto step = s.kind == grid::Kind::bar ? bar : s.kind == grid::Kind::ticks ? (std::int64_t) s.ticks
                                      : isRoll ? noteedit::screenStep (perTick(), bar) : noteedit::flLineStep (perTick(), 4, 4);
                    for (const auto& k : cases)
                    {
                        const auto from = juce::Point<int> (xOf (k.from * (double) step), y);
                        const auto to = juce::Point<int> (k.to < 0.0 ? xOf (0.0) - 20 : xOf (k.to * (double) step), y);
                        if (std::abs (from.x - to.x) < 4)
                        {
                            kit.check ("#565 " + editor + ", " + s.name + ": the check's zoom shows its cells" + in, false, juce::String (step));
                            continue;
                        }
                        draw (c, from, to, left, left);
                        const auto want = live ? (isRoll ? k.rollLive : k.playlistLive) : k.fl;
                        const auto got = range();
                        const auto good = want.first < 0 ? got.second <= got.first : got == std::pair { want.first * step, want.second * step };
                        kit.check ("#565 " + editor + ", " + s.name + ", " + k.what + in, good, cells (got, step) + " / want " + (want.first < 0 ? juce::String ("none") : juce::String (want.first) + ".." + juce::String (want.second)));
                    }
                }
                // Alt held, and no snap: free, to the tick under the pointer
                option (grid::Kind::bar);
                zoom (150.0 / (double) bar);
                const auto near = [&] (std::int64_t tick, int x) { return std::abs ((double) tick - (double) (x - xOf (0.0)) / perTick()) <= 1.0 / perTick(); };
                const auto a = juce::Point<int> (xOf (1.3 * (double) bar), y), b = juce::Point<int> (xOf (3.3 * (double) bar), y), out = juce::Point<int> (xOf (0.0) - 20, y);
                draw (c, a, b, leftAlt, leftAlt);
                kit.check ("#565 " + editor + ", Alt held: free" + in, near (range().first, a.x) && near (range().second, b.x), cells (range(), bar));
                draw (c, a, out, leftAlt, leftAlt);
                kit.check ("#565 " + editor + ", Alt held, past the left end" + in, range().first == 0 && near (range().second, a.x), cells (range(), bar));
                if (! live)
                {
                    draw (c, a, b, left, leftAlt); // (FL keeps the first edge where the press put it)
                    kit.check ("#565 " + editor + ", Alt held after the press: the start snapped, the end free" + in, range().first == bar && near (range().second, b.x), cells (range(), bar));
                }
                option (grid::Kind::none);
                draw (c, a, b, left, left);
                kit.check ("#565 " + editor + ", no snap: free" + in, near (range().first, a.x) && near (range().second, b.x), cells (range(), bar));
                draw (c, a, out, left, left);
                kit.check ("#565 " + editor + ", no snap, past the left end" + in, range().first == 0 && near (range().second, a.x), cells (range(), bar));
                // LYNX's "Events": an edge near the pointer first, else the nearest line
                if (! live)
                {
                    option (grid::Kind::nearest);
                    const auto edge = juce::Point<int> (xOf (1.4 * (double) bar) + 4, y), line = juce::Point<int> (xOf (3.9 * (double) bar), y);
                    draw (c, edge, line, left, left);
                    const auto grid = isRoll ? noteedit::screenStep (perTick(), bar) : noteedit::flLineStep (perTick(), 4, 4);
                    kit.check ("#565 " + editor + ", Events: a start near an edge takes it, the end the nearest line" + in,
                               range() == std::pair { bar * 14 / 10, noteedit::snapRound ((double) (line.x - xOf (0.0)) / perTick(), grid) }, cells (range(), bar));
                }
            };

            // The same rule for the ruler's click (the song position and FL's paste anchor) and for Shift+drag of a range
            const auto position = [&] {
                const auto asked = offline.getTransport().seekRequest.load();
                return asked >= 0.0 ? asked : offline.getTransport().positionTicks.load();
            };
            const auto arrive = [&] { // (offline: no audio thread takes the position there)
                auto& transport = offline.getTransport();
                if (const auto asked = transport.seekRequest.exchange (-1.0); asked >= 0.0)
                    transport.positionTicks.store (asked);
            };
            const auto plain = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const auto key = [] (char letter) { return juce::KeyPress (letter, juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0); };
            const auto clicks = [&] (const juce::String& editor, juce::Component& c, const std::function<int (double)>& xOf, int y, const std::function<double()>& perTick, bool isRoll,
                                     const std::function<void()>& copyFirst, const std::function<void()>& paste, const std::function<std::int64_t()>& pastedAt, const std::function<void (std::int64_t, std::int64_t)>& setRange) {
                for (const auto kind : { grid::Kind::bar, grid::Kind::screen })
                {
                    option (kind);
                    const juce::String name = kind == grid::Kind::bar ? ", Bar" : ", Line";
                    const auto click = [&] (double cell, double to, juce::ModifierKeys mods) { draw (c, { xOf (cell * (double) bar), y }, { xOf (to * (double) bar), y }, mods, mods), arrive(); };
                            const auto step = kind == grid::Kind::bar ? bar : isRoll ? noteedit::screenStep (perTick(), bar) : noteedit::flLineStep (perTick(), 4, 4);
                    const auto lineAt = [&] (double t) { return (double) noteedit::snapRound ((double) (xOf (t * (double) bar) - xOf (0.0)) / perTick(), step); };
                    for (const auto t : { 2.3, 2.7, 0.3, 2.31, 2.69 })
                    {
                        click (t, t, plain);
                        kit.check ("#565 " + editor + name + ", a click at bar " + juce::String (1.0 + t, 2) + ": the position goes to the nearest line" + in,
                                   std::abs (position() - lineAt (t)) < 0.001, juce::String (position() / (double) bar, 3) + " / want " + juce::String (lineAt (t) / (double) bar, 3));
                    }
                    click (1.3, 4.7, plain);
                    kit.check ("#565 " + editor + name + ", dragged on: the nearest line there" + in, std::abs (position() - lineAt (4.7)) < 0.001, juce::String (position() / (double) bar, 3));
                    copyFirst();
                    click (2.7, 2.7, plain);
                    paste();
                    kit.check ("#565 " + editor + name + ", Ctrl+V with nothing selected lands where the click put the position" + in, (double) pastedAt() == lineAt (2.7),
                               juce::String ((double) pastedAt() / (double) bar, 3) + " / want " + juce::String (lineAt (2.7) / (double) bar, 3));
                    copyFirst();
                    click (2.7, 2.7, plain);
                    setRange (5 * bar, 7 * bar);
                    if (style != layoutstyle::Style::simple) // (Simple pastes at the playhead: core/PastePlace.h)
                    {
                        paste();
                        kit.check ("#565 " + editor + name + ", Ctrl+V with a range: at its start" + in, pastedAt() == 5 * bar, juce::String ((double) pastedAt() / (double) bar, 3));
                    }
                    setRange (-1, -1);
                }
                option (grid::Kind::bar);
                draw (c, { xOf (2.3 * (double) bar), y }, { xOf (2.3 * (double) bar), y }, plain.withFlags (juce::ModifierKeys::altModifier), plain.withFlags (juce::ModifierKeys::altModifier));
                kit.check ("#565 " + editor + ", a click with Alt: free" + in, std::abs (position() - (double) (xOf (2.3 * (double) bar) - xOf (0.0)) / perTick()) <= 1.0 / perTick(), juce::String (position() / (double) bar, 3));
            };

            // Shift+drag of a range and the right button on one (FL's one handler for both rulers: FUN_00e56bf0, FUN_00e57670)
            const auto rangeGestures = [&] (const juce::String& editor, juce::Component& c, const std::function<int (double)>& xOf, int y, const std::function<double()>& perTick, bool isRoll,
                                            const std::function<std::pair<std::int64_t, std::int64_t>()>& range, const std::function<void (std::int64_t, std::int64_t)>& setRange) {
                option (grid::Kind::bar);
                const auto at = [&] (double b) { return juce::Point<int> (xOf (b * (double) bar), y); };
                const auto out = at (0.0).translated (-20, 0);
                const auto shift = plain.withFlags (juce::ModifierKeys::shiftModifier), right = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
                const auto start = 2 * bar + bar / 4, end = 4 * bar + bar / 4;
                std::function<void()> held; // (just before the button is let go)
                const auto go = [&] (std::vector<juce::Point<int>> way, juce::ModifierKeys mods, bool withRange = true) { // from bar 3.25 to 5.25
                    setRange (withRange ? start : -1, withRange ? end : -1);
                    Xm190Kit::settle (20);
                    const auto event = [&] (juce::Point<int> p, bool dragged) {
                        const auto now = juce::Time::getCurrentTime();
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, way.front().toFloat(), now, 1, dragged);
                    };
                    c.mouseDown (event (way.front(), false));
                    for (std::size_t i = 1; i < way.size(); ++i)
                        c.mouseDrag (event (way[i], true));
                    if (held)
                        held();
                    c.mouseUp (event (way.back(), way.size() > 1));
                    Xm190Kit::settle (20);
                    return range();
                };
                const auto same = [&] (const juce::String& what, std::pair<std::int64_t, std::int64_t> got, std::int64_t from, std::int64_t to) {
                    kit.check ("#565 " + editor + ", " + what + in, got == std::pair { from, to }, cells (got, bar) + " / want " + cells ({ from, to }, bar));
                };
                const auto moved = [&] (const juce::String& what, std::vector<juce::Point<int>> way, std::int64_t from) { same ("Shift+drag, " + what, go (std::move (way), shift), from, from + 2 * bar); };
                moved ("less than half a bar over a line: it stays", { at (3.9), at (4.3) }, start);
                moved ("more than half a bar inside one: a bar on, its offset kept", { at (3.1), at (3.7) }, start + bar);
                moved ("to the left", { at (3.7), at (3.1) }, start - bar);
                moved ("in two moves", { at (3.1), at (3.7), at (5.2) }, start + 2 * bar);
                moved ("from outside it", { at (5.0), at (6.0) }, start + bar);
                moved ("past the left end: from the start", { at (3.0), out }, 0);
                moved ("past the left end and back: whole bars from the start", { at (3.0), out, at (3.0) }, 2 * bar);
                moved ("a click: it stays", { at (3.1) }, start);
                const auto free = [&] (double b0, double b1) { return (double) (at (b1).x - at (b0).x) / perTick(); };
                auto got = go ({ at (3.0), at (3.3) }, shift.withFlags (juce::ModifierKeys::altModifier));
                kit.check ("#565 " + editor + ", Shift+Alt+drag: free" + in, std::abs ((double) got.first - (double) start - free (3.0, 3.3)) <= 1.0 && got.second - got.first == end - start, cells (got, bar));
                if (! isRoll || ! live)
                    same ("Shift+drag with no range: draws one", go ({ at (2.0), at (5.0) }, shift, false), 2 * bar, 5 * bar);

                same ("right-drag near its end: the end moves", go ({ at (3.9), at (5.7) }, right), start, 6 * bar);
                same ("right-drag near its start: the start moves", go ({ at (2.6), at (0.7) }, right), bar, end);
                same ("right-drag of the end past the start: they change places", go ({ at (3.9), at (1.3) }, right), bar, start);
                same ("right-drag past the left end: from the start", go ({ at (2.6), out }, right), 0, end);
                same ("right-drag from outside it", go ({ at (6.0), at (7.0) }, right), start, 7 * bar);
                same ("a right click: the edge nearer to it goes there", go ({ at (3.7) }, right), start, 4 * bar);
                // past the middle, with a line on the other side of it nearest: FL picks the edge by that line (FUN_00e56bf0), the
                // Clip-launch layout by the pointer itself
                same ("a right click past the middle of it", go ({ at (3.33) }, right), live ? start : 3 * bar, live ? 3 * bar : end);
                same ("right-drag from past the middle of it", go ({ at (3.33), at (5.7) }, right), live ? start : end, 6 * bar);
                got = go ({ at (3.9), at (5.3) }, right.withFlags (juce::ModifierKeys::altModifier));
                kit.check ("#565 " + editor + ", Alt + right-drag: free" + in, got.first == start && std::abs ((double) got.second - (double) (at (5.3).x - at (0.0).x) / perTick()) <= 1.0 / perTick(), cells (got, bar));
                if (! isRoll)
                    return;

                same ("right-drag with no range: draws one", go ({ at (2.0), at (5.0) }, right, false), 2 * bar, live ? 6 * bar : 5 * bar);
                same ("a right click with no range: none", go ({ at (3.7) }, right, false), -1, -1);
                // it plays at once, and let go the position outside it goes to its start (Pattern mode; not in Clip-launch)
                offline.getTransport().seekRequest.store (-1.0);
                offline.getTransport().positionTicks.store (3.0 * (double) bar);
                const auto published = offline.getPublishCount();
                patternrange::Range during;
                held = [&] { during = offline.patternRange(); offline.getTransport().seekRequest.store (-1.0); };
                go ({ at (3.1), at (4.1), at (5.1) }, shift);
                kit.check ("#565 Piano roll, Shift+drag: it plays there already" + in, live ? ! during.active() : during.from == start + 2 * bar && during.to == end + 2 * bar, juce::String (during.from));
                kit.check ("#565 Piano roll, let go: the position goes to its start" + in, offline.getTransport().seekRequest.load() == (live ? -1.0 : (double) (start + 2 * bar)),
                           juce::String (offline.getTransport().seekRequest.load() / (double) bar));
                offline.getTransport().seekRequest.store (-1.0);
                go ({ at (3.9), at (5.7) }, right);
                kit.check ("#565 Piano roll, right-drag: a position inside stays" + in, offline.getTransport().seekRequest.load() < 0.0);
                kit.check ("#565 Piano roll, no undo step for either" + in, offline.getPublishCount() == published);
                held = {};
                // a marker's right click opens its menu, with a range too, and leaves the range alone
                offline.editSong ([&] (Song& s) {
                    Marker m;
                    m.name = "A";
                    m.tick = 3 * bar;
                    s.activePattern().markers.push_back (m);
                });
                Xm190Kit::settle (20);
                Xm190Kit::closeModals();
                got = go ({ at (3.0).translated (10, 0) }, right);
                const auto menu = juce::PopupMenu::dismissAllActiveMenus();
                Xm190Kit::closeModals();
                kit.check ("#565 Piano roll, a right click on a marker: its menu, the range stays" + in, menu && got == std::pair { start, end }, cells (got, bar));
                offline.editSong ([] (Song& s) { s.activePattern().markers.clear(); });
                Xm190Kit::settle (20);
            };

            ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
            ui.workspaceForTest().activate (workspace::Panel::pianoRoll);
            offline.editSong ([&] (Song& s) {
                Note n;
                n.start = bar * 14 / 10, n.length = bar / 4, n.key = 60, n.channel = 0;
                s.activePattern().notes.push_back (n);
            });
            offline.setSelectedChannel (0);
            Xm190Kit::settle (60);
            Xm190Kit::closeModals();
            auto& roll = ui.getPianoRollForSnapshot();
            const auto rollZoom = roll.pixelsPerTickForTests();
            roll.setScrollTicksForTests (0.0);
            run ("Piano roll", roll, [&] (double t) { return roll.pointForTests ((std::int64_t) t, 60).x; }, roll.rulerYForTests(), [&] { return roll.timeSelectionForTests(); },
                 [&] (double p) { roll.setPixelsPerTickForTests (p); roll.setScrollTicksForTests (0.0); }, [&] { return roll.pixelsPerTickForTests(); }, true);
            if (! live) // the range past the left end, by eye
            {
                option (grid::Kind::bar);
                draw (roll, { roll.pointForTests (bar * 27 / 10, 60).x, roll.rulerYForTests() }, { roll.pointForTests (0, 60).x - 20, roll.rulerYForTests() }, left, left);
                kit.snap (ui, {}, juce::String ("565-roll-past-the-left-end") + (style == layoutstyle::Style::simple ? "-simple" : ""));
            }
            roll.setTimeSelection (-1, -1);
            offline.editSong ([] (Song& s) { s.mode = PlayMode::pattern; });
            roll.setPixelsPerTickForTests (150.0 / (double) bar);
            roll.setScrollTicksForTests (0.0);
            Xm190Kit::settle (30);
            clicks ("Piano roll", roll, [&] (double t) { return roll.pointForTests ((std::int64_t) t, 60).x; }, roll.rulerYForTests(), [&] { return roll.pixelsPerTickForTests(); }, true,
                    [&] {
                        offline.editSong ([&] (Song& s) {
                            Note n;
                            n.length = bar / 8, n.key = 60, n.channel = 0;
                            s.activePattern().lengthTicks = 8 * bar;
                            s.activePattern().notes.clear();
                            s.activePattern().notes.push_back (n);
                        });
                        Xm190Kit::settle (20);
                        roll.setSelectionForSnapshot ({ 0 });
                        roll.keyForTests (key ('c'));
                        roll.setSelectionForSnapshot ({});
                    },
                    [&] { roll.keyForTests (key ('v')), Xm190Kit::settle (20); },
                    [&] {
                        const auto chosen = roll.selectionForTests();
                        const auto notes = offline.getSong().activePattern().notes.vec();
                        return chosen.size() == 1 && notes.size() == 2 ? notes[(std::size_t) chosen.front()].start : (std::int64_t) -1;
                    },
                    [&] (std::int64_t from, std::int64_t to) { roll.setTimeSelection (from, to); });
            rangeGestures ("Piano roll", roll, [&] (double v) { return roll.pointForTests ((std::int64_t) v, 60).x; }, roll.rulerYForTests(), [&] { return roll.pixelsPerTickForTests(); }, true,
                           [&] { return roll.timeSelectionForTests(); }, [&] (std::int64_t from, std::int64_t to) { roll.setTimeSelection (from, to); });
            roll.setTimeSelection (-1, -1);
            roll.setPixelsPerTickForTests (rollZoom);

            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            Xm190Kit::settle (40);
            auto& pl = ui.getPlaylistForSnapshot();
            offline.editSong ([&] (Song& s) {
                s.playlist.clear();
                Clip c;
                c.start = bar * 14 / 10, c.length = bar / 4;
                s.playlist.push_back (c);
            });
            Xm190Kit::settle (30);
            run ("Playlist", pl, [&] (double t) { return (int) pl.xOfTickForSnapshot (t); }, PlaylistComponent::rulerTopForSnapshot() + 6,
                 [&] { return std::pair { offline.getSong().loopStart, offline.getSong().loopEnd }; }, [&] (double p) { pl.setViewForSnapshot (p * (double) bar, 0, 0); },
                 [&] { return pl.pixelsPerTickForTests(); }, false);
            const auto setRange = [&] (std::int64_t from, std::int64_t to) {
                offline.editSong ([&] (Song& s) { s.loopStart = std::max<std::int64_t> (0, from), s.loopEnd = std::max<std::int64_t> (0, to); });
                Xm190Kit::settle (20);
            };
            setRange (0, 0);
            pl.setViewForSnapshot (150.0, 0, 0);
            Xm190Kit::settle (20);
            clicks ("Playlist", pl, [&] (double t) { return (int) pl.xOfTickForSnapshot (t); }, PlaylistComponent::rulerTopForSnapshot() + 6, [&] { return pl.pixelsPerTickForTests(); }, false,
                    [&] {
                        offline.editSong ([&] (Song& s) {
                            Clip c;
                            c.length = bar / 2;
                            s.playlist.clear();
                            s.playlist.push_back (c);
                        });
                        Xm190Kit::settle (20);
                        pl.selectClipsForSnapshot ({ 0 });
                        pl.keyForTests (key ('c'));
                        pl.selectClipsForSnapshot ({});
                    },
                    [&] { // (Simple's ghost waits for a click or Enter, under the mouse wherever that is: off, it pastes at once)
                        const juce::ScopedValueSetter<bool> atOnce (pastepreview::enabled, false);
                        pl.keyForTests (key ('v')), Xm190Kit::settle (20);
                    },
                    [&] {
                        const auto chosen = pl.clipSelectionForTests();
                        const auto& s = offline.getSong();
                        return chosen.size() == 1 && s.playlist.size() == 2 ? s.playlist[(std::size_t) chosen.front()].start : (std::int64_t) -1;
                    },
                    setRange);
            rangeGestures ("Playlist", pl, [&] (double v) { return (int) pl.xOfTickForSnapshot (v); }, PlaylistComponent::rulerTopForSnapshot() + 6, [&] { return pl.pixelsPerTickForTests(); }, false,
                           [&] { return std::pair { offline.getSong().loopStart, offline.getSong().loopEnd }; }, setRange);
            setRange (0, 0);
            EditorGlobals::get().setGridOption (snapWas);
            Xm190Kit::closeModals();
        }

        // ===== the Piano roll's time selection plays and loops in Pattern mode, as FL's (after #558) ========================
        // Everything goes through the editor and the audio callback; the device is driven by hand (120 BPM, 44.1 kHz).
        {
            struct StandIn : juce::AudioIODevice
            {
                explicit StandIn (int samples) : juce::AudioIODevice ("round192e", "test"), block (samples) {}
                juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
                juce::StringArray getInputChannelNames() override { return {}; }
                juce::Array<double> getAvailableSampleRates() override { return { 44100.0 }; }
                juce::Array<int> getAvailableBufferSizes() override { return { block }; }
                int getDefaultBufferSize() override { return block; }
                juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
                void close() override {}
                bool isOpen() override { return true; }
                void start (juce::AudioIODeviceCallback*) override {}
                void stop() override {}
                bool isPlaying() override { return true; }
                juce::String getLastError() override { return {}; }
                int getCurrentBufferSizeSamples() override { return block; }
                double getCurrentSampleRate() override { return 44100.0; }
                int getCurrentBitDepth() override { return 32; }
                juce::BigInteger getActiveOutputChannels() const override
                {
                    juce::BigInteger bits;
                    bits.setRange (0, 2, true);
                    return bits;
                }
                juce::BigInteger getActiveInputChannels() const override { return {}; }
                int getOutputLatencyInSamples() override { return 0; }
                int getInputLatencyInSamples() override { return 0; }
                int block;
            };
            const auto bar = Song::makeDefault().barTicks();
            constexpr double tps = 120.0 * ppq / (60.0 * 44100.0);
            struct Rig
            {
                // (`aside`: another channel is the selected one, as the selected one is never rendered ahead)
                Rig (int samples, layoutstyle::Style style, std::vector<Note> notes, std::int64_t length, bool aside = false)
                    : device (samples), engine (true, 0, false, true), l ((std::size_t) samples), r ((std::size_t) samples)
                {
                    auto s = Song::makeDefault();
                    s.playlist.clear();
                    s.patterns.resize (1);
                    s.bpm = 120.0;
                    s.mode = PlayMode::pattern;
                    ChannelDef synth;
                    synth.name = "Sine";
                    synth.instrument = InstrumentKind::synth;
                    synth.synth.osc[0].wave = Waveform::sine;
                    synth.synth.cutoff = 18000.0f;
                    synth.synth.release = 0.05f;
                    synth.mixerTrack = 0;
                    s.channels.clear();
                    s.channels.push_back (synth);
                    if (aside)
                    {
                        s.mixer = Song::defaultMixer (5);
                        s.channels[0].mixerTrack = 5;
                        synth.name = "Selected";
                        synth.mixerTrack = 1;
                        s.channels.push_back (synth);
                    }
                    s.patterns[0].lengthTicks = length;
                    s.patterns[0].notes.clear();
                    for (auto& n : notes)
                        s.patterns[0].notes.push_back (n);
                    auto other = s.patterns[0];
                    other.name = "Other";
                    s.patterns.push_back (std::move (other));
                    engine.setSong (s);
                    ui = std::make_unique<MainComponent> (engine, false);
                    ui->setSize (1600, 900);
                    ui->setLayoutStyle (style);
                    layoutstyle::setCurrent (style); // (the check before may have left another one, which this window didn't see)
                    ui->showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
                    ui->workspaceForTest().activate (workspace::Panel::pianoRoll);
                    engine.setSelectedChannel (aside ? 1 : 0);
                    Xm190Kit::settle (40);
                    Xm190Kit::closeModals();
                    engine.deviceCallback().audioDeviceAboutToStart (&device);
                }
                PianoRollComponent& roll() { return ui->getPianoRollForSnapshot(); }
                void play (int samples) // (rendered on to the end of `out`)
                {
                    juce::AudioIODeviceCallbackContext context;
                    float* outs[] = { l.data(), r.data() };
                    for (int done = 0, k = 0; done < samples; done += device.block, ++k)
                    {
                        engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, device.block, context);
                        out.insert (out.end(), l.begin(), l.end());
                        if (k % 64 == 0)
                            engine.dispatchPendingMessages();
                    }
                }
                double at() const { return engine.getTransport().positionTicks.load(); }
                StandIn device;
                AudioEngine engine;
                std::unique_ptr<MainComponent> ui;
                std::vector<float> l, r, out;
            };
            const auto note = [] (std::int64_t start, std::int64_t length, int key) {
                Note n;
                n.channel = 0, n.start = start, n.length = length, n.key = key;
                return n;
            };
            // the part rendered ahead played most blocks, from the ring or (the rig doesn't wait for the thread) inside the callback
            const auto renderedAhead = [] (const renderahead::Stats* st) {
                return st != nullptr && st->aheadChannels.load() > 0 && st->fromRing.load() + st->inline_.load() > st->blocks.load() / 2;
            };
            const auto aheadText = [] (const renderahead::Stats* st) {
                return st == nullptr ? juce::String ("none")
                                     : juce::String ((juce::int64) st->fromRing.load()) + " from the ring and " + juce::String ((juce::int64) st->inline_.load()) + " in the callback of "
                                           + juce::String ((juce::int64) st->blocks.load()) + ", " + juce::String (st->aheadChannels.load()) + " channels";
            };
            // where sound begins after at least 50 ms of silence
            const auto onsets = [] (const std::vector<float>& x) {
                std::vector<int> found;
                auto quiet = 4000;
                for (std::size_t i = 0; i < x.size(); ++i)
                    if (std::abs (x[i]) < 1.0e-4f)
                        ++quiet;
                    else
                    {
                        if (quiet > 2205)
                            found.push_back ((int) i);
                        quiet = 0;
                    }
                return found;
            };
            const auto joined = [] (const std::vector<int>& v) {
                juce::StringArray s;
                for (const auto i : v)
                    s.add (juce::String (i));
                return s.joinIntoString (" ");
            };
            const auto steepest = [] (const std::vector<float>& x, int from, int to) {
                auto most = 0.0f;
                for (int i = std::max (1, from); i < std::min ((int) x.size(), to); ++i)
                    most = std::max (most, std::abs (x[(std::size_t) i] - x[(std::size_t) i - 1]));
                return most;
            };
            const auto inside = [] (double tick, std::int64_t length, std::int64_t from, std::int64_t to) {
                const auto local = std::fmod (tick, (double) length);
                return local >= (double) from - 0.1 && local <= (double) to + 0.1;
            };
            constexpr std::int64_t from = 960, to = 2640; // (1680 ticks: 38587.5 samples, a pass ends inside a block and between two samples)
            constexpr int pass = 38588;
            const std::vector<Note> notes { note (from, 120, 60), note (to, 120, 72) }; // (the second right at the end: never heard)

            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple })
                for (const auto block : { 64, 512, 4096 })
                    for (const auto ahead : { false, true })
                    {
                        if (style == layoutstyle::Style::simple && (block != 512 || ahead))
                            continue;
                        const juce::String in = juce::String (style == layoutstyle::Style::simple ? ", Simple" : "") + ", blocks of " + juce::String (block) + (ahead ? ", rendered ahead" : "");
                        Rig rig (block, style, notes, 2 * bar, ahead);
                        rig.engine.setRenderAheadAlways (ahead);
                        rig.engine.markSaved();
                        const auto undo = rig.engine.canUndo();
                        rig.roll().setTimeSelection (from, to);
                        Xm190Kit::settle (30);
                        kit.check ("range: drawing one is no change of the project" + in, ! rig.engine.isModified() && rig.engine.canUndo() == undo);
                        rig.engine.play();
                        rig.play (4 * 44100);
                        const auto n = (int) rig.out.size();
                        const auto want = (double) from + (double) (n % pass) * tps;
                        kit.check ("range: played to the sample from its start to its end" + in, std::abs (std::fmod (rig.at(), 2.0 * (double) bar) - want) < 0.001,
                                   juce::String (std::fmod (rig.at(), 2.0 * (double) bar), 4) + " / want " + juce::String (want, 4));
                        const auto starts = onsets (rig.out);
                        auto even = starts.size() == (std::size_t) ((n - 1) / pass + 1);
                        for (std::size_t i = 1; i < starts.size(); ++i)
                            even = even && std::abs (starts[i] - starts[i - 1] - pass) <= 32;
                        kit.check ("range: its first note at every pass, the one at its end never" + in, even, joined (starts));

                        // the tempo changes while it plays
                        rig.engine.editSong ([] (Song& s) { s.bpm = 93.0; });
                        rig.engine.dispatchPendingMessages();
                        rig.out.clear();
                        auto kept = true;
                        for (int k = 0; k < 40; ++k)
                        {
                            rig.play (4096);
                            kept = kept && inside (rig.at(), 2 * bar, from, to);
                        }
                        if (const auto* st = rig.engine.renderAheadStats(); ahead) // (else the line above says nothing about it)
                            kit.check ("range: most of it was played by the part rendered ahead" + in, renderedAhead (st), aheadText (st));
                        const auto slower = onsets (rig.out);
                        const auto slowPass = (int) std::ceil ((double) (to - from) / (93.0 * ppq / (60.0 * 44100.0)));
                        kit.check ("range: with another tempo too" + in, kept && slower.size() >= 3 && std::abs (slower.back() - slower[slower.size() - 2] - slowPass) <= 32,
                                   joined (slower) + " / passes of " + juce::String (slowPass));
                    }

            // a range changed around the position while it plays: not one sample differs from the range that was there before
            {
                const std::vector<Note> held { note (from, 4 * 960, 60) };
                Rig a (512, layoutstyle::Style::pattern, held, 2 * bar), b (512, layoutstyle::Style::pattern, held, 2 * bar);
                a.roll().setTimeSelection (from, to);
                b.roll().setTimeSelection (from, 5 * 960);
                a.engine.play(), b.engine.play();
                a.play (22050), b.play (22050);
                a.roll().setTimeSelection (from, 5 * 960);
                a.play (3 * 44100), b.play (3 * 44100);
                kit.check ("range: made longer while it plays, nothing is heard of the change", a.out == b.out && inside (a.at(), 2 * bar, from, 5 * 960),
                           juce::String (std::abs (a.at() - b.at())));
                // shorter, the position past its end: back to its start at once
                const auto before = b.at();
                b.roll().setTimeSelection (from, from + 240);
                b.play (512);
                kit.check ("range: made shorter behind the position, on from its start", inside (b.at(), 2 * bar, from, from + 240), juce::String (before) + " -> " + juce::String (b.at()));
                // and gone: the pattern plays on from there, to its own end
                b.roll().setTimeSelection (-1, -1);
                b.play (44100);
                kit.check ("range: gone, the pattern plays on", ! inside (b.at(), 2 * bar, from, from + 240) && b.engine.getTransport().playing.load(), juce::String (b.at()));
            }

            // a long note held over the range's end: let go there without a click, once per pass
            {
                Rig rig (512, layoutstyle::Style::pattern, { note (from, 6 * 960, 48) }, 2 * bar);
                // (3x Osc, whose notes are released there as at every jump; LYNX Synth cuts its own, in the Playlist's loop too)
                rig.engine.editSong ([] (Song& s) {
                    auto c = natives::makeChannel (InstrumentKind::threeosc, {});
                    c->mixerTrack = 0;
                    s.channels[0] = *c;
                });
                Xm190Kit::settle (30);
                rig.roll().setTimeSelection (from, to);
                rig.engine.play();
                rig.play (5 * pass);
                const auto level = [&] (int k) {
                    auto most = 0.0f;
                    for (int i = k * pass + pass / 2; i < (k + 1) * pass - 512; ++i)
                        most = std::max (most, std::abs (rig.out[(std::size_t) i]));
                    return most;
                };
                const auto steady = steepest (rig.out, pass / 2, pass - 512);
                const auto atWrap = std::max (steepest (rig.out, pass - 64, pass + 4410), steepest (rig.out, 3 * pass - 64, 3 * pass + 4410));
                kit.check ("range: a note held over its end is let go there, no click", level (0) > 0.01f && atWrap < 3.0f * steady,
                           juce::String (atWrap, 5) + " against " + juce::String (steady, 5));
                kit.check ("range: ...and does not pile up", level (4) < 1.05f * level (0) && level (4) > 0.95f * level (0), juce::String (level (0), 4) + " " + juce::String (level (4), 4));
            }

            // past the pattern's end: silence, no second round of the pattern; it goes on in the next pass
            for (const auto ahead : { false, true })
            {
                Rig rig (512, layoutstyle::Style::pattern, { note (0, 120, 60) }, bar, ahead);
                rig.engine.setRenderAheadAlways (ahead);
                rig.roll().setTimeSelection (0, 2 * bar);
                rig.engine.play();
                rig.play (9 * 44100);
                const auto starts = onsets (rig.out);
                kit.check (juce::String ("range: longer than the pattern, the rest is silent") + (ahead ? ", rendered ahead" : ""), starts.size() == 3 && std::abs (starts[1] - starts[0] - 4 * 44100) <= 32, joined (starts));
                if (ahead)
                    kit.check ("range: longer than the pattern, played by the part rendered ahead", renderedAhead (rig.engine.renderAheadStats()), aheadText (rig.engine.renderAheadStats()));
            }

            // Stop goes to its start; another pattern keeps it; Song mode takes no notice; closing the Piano roll ends it
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple })
            {
                const juce::String in = style == layoutstyle::Style::simple ? " (Simple)" : "";
                Rig rig (512, style, notes, 2 * bar);
                auto& roll = rig.roll();
                const auto tell = [&] { return juce::String (rig.at()) + ", range " + juce::String (roll.timeSelectionForTests().first) + ".." + juce::String (roll.timeSelectionForTests().second); };
                roll.setTimeSelection (from, to);
                rig.play (512);
                kit.check ("range: stopped, the position goes to its start" + in, std::abs (rig.at() - (double) from) < 0.001, tell());
                rig.ui->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
                rig.play (3 * 44100);
                kit.check ("range: Space plays it" + in, rig.engine.getTransport().playing.load() && inside (rig.at(), 2 * bar, from, to), tell());
                rig.ui->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
                rig.play (1024);
                kit.check ("range: stopping goes back to its start" + in, ! rig.engine.getTransport().playing.load() && std::abs (rig.at() - (double) from) < 0.001, tell());
                rig.engine.editSong ([] (Song& s) { s.currentPattern = 1; }, false);
                Xm190Kit::settle (30);
                kit.check ("range: another pattern keeps it" + in, roll.timeSelectionForTests() == std::pair { from, to }, tell());
                rig.engine.editSong ([] (Song& s) { s.mode = PlayMode::song; }, false);
                rig.engine.seek (0.0);
                rig.engine.play();
                Xm190Kit::settle (30);
                auto past = false;
                for (int k = 0; k < 40; ++k)
                {
                    rig.play (2048);
                    past = past || rig.at() > (double) to + 100.0;
                }
                kit.check ("range: Song mode takes no notice of it" + in, past, tell());
                rig.engine.editSong ([] (Song& s) { s.mode = PlayMode::pattern; }, false);
                Xm190Kit::settle (30);
                rig.play (512);
                kit.check ("range: back in Pattern mode, on from its start" + in, inside (rig.at(), 2 * bar, from, from + 120), tell());
                rig.play (3 * 44100);
                kit.check ("range: ...and it loops" + in, inside (rig.at(), 2 * bar, from, to), tell());
                kit.snap (*rig.ui, {}, "range-playing" + juce::String (style == layoutstyle::Style::simple ? "-simple" : ""));
                roll.setViewForTests ((double) (3 * bar), 14, 66); // (scrolled away: still in the strip above and the toolbar's slider)
                kit.snap (*rig.ui, {}, "range-scrolled" + juce::String (style == layoutstyle::Style::simple ? "-simple" : ""));
                rig.ui->workspaceForTest().hide (workspace::Panel::pianoRoll);
                Xm190Kit::settle (300);
                rig.ui->showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
                Xm190Kit::settle (30);
                kit.check ("range: closing the Piano roll ends it" + in, roll.timeSelectionForTests().first < 0, tell());
                rig.play (2 * 44100);
                auto left = false;
                for (int k = 0; k < 40; ++k)
                {
                    rig.play (2048);
                    left = left || ! inside (rig.at(), 2 * bar, from, to);
                }
                kit.check ("range: ...and the whole pattern plays" + in, left, tell());
                roll.setTimeSelection (from, to);
                rig.ui->setLayoutStyle (style == layoutstyle::Style::simple ? layoutstyle::Style::pattern : layoutstyle::Style::simple);
                Xm190Kit::settle (30);
                kit.check ("range: another layout ends it" + in, roll.timeSelectionForTests().first < 0, tell());
                rig.engine.stop();
                rig.play (512);
            }

            // the range goes on through every control lane, behind the values, in the grid's colour; Clip-launch has none
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
            {
                const auto live = style == layoutstyle::Style::clipLaunch;
                const juce::String in = live ? " (Clip-launch: none)" : style == layoutstyle::Style::simple ? " (Simple)" : "";
                Rig rig (512, style, { note (from + 600, 120, 60), note (to + 600, 120, 60) }, 2 * bar);
                auto& roll = rig.roll();
                const auto extraWas = PianoRollComponent::stackedLanesExtra;
                const auto savedWas = PianoRollComponent::stackedLanesSaved;
                PianoRollComponent::stackedLanesExtra = true;
                if (style == layoutstyle::Style::pattern)
                    roll.addStackedLaneForSnapshot (PianoRollComponent::lanePan); // (a second lane above the bottom one)
                roll.setViewForTests (0.0, 14, 66);
                juce::StringArray wrong;
                auto seen = 0;
                for (int id = 1; id <= PianoRollComponent::laneLast; ++id)
                {
                    roll.setLaneForSnapshot (id);
                    const auto shot = [&] { return roll.createComponentSnapshot (roll.getLocalBounds(), true, 1.0f).convertedToFormat (juce::Image::ARGB); };
                    roll.setTimeSelectionForTests (-1, -1);
                    const auto without = shot();
                    roll.setTimeSelectionForTests (from, to);
                    const auto with = shot();
                    const auto x0 = roll.pointForTests (from, 66).x, x1 = roll.pointForTests (to, 66).x, bar0 = roll.pointForTests (from + 600, 66).x;
                    const auto change = [&] (int x, int y) {
                        const auto a = without.getPixelAt (x, y), b = with.getPixelAt (x, y);
                        return std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue());
                    };
                    for (const auto& [area, lane] : roll.laneAreasForTests())
                    {
                        ++seen;
                        auto in0 = 0, all = 0, out0 = 0;
                        for (int y = area.getY() + 2; y < area.getBottom(); ++y)
                            for (int x = area.getX(); x < area.getRight() - 1; ++x)
                                if (x > x0 + 1 && x < x1 - 1)
                                    ++all, in0 += change (x, y) > 0 ? 1 : 0;
                                else if (x < x0 - 1 || x > x1 + 1)
                                    out0 += change (x, y) > 0 ? 1 : 0;
                        // (an empty place of the lane against an empty white row of the grid: the same field, so the same shade)
                        const auto x = x0 + 7, y = area.getBottom() - 5;
                        const auto field = change (x, y);
                        if (live ? in0 + out0 != 0 : out0 != 0 || field < 6 || in0 < all * 85 / 100)
                            wrong.add ("lane " + juce::String (lane) + ": " + juce::String (in0) + " of " + juce::String (all) + " inside, " + juce::String (out0) + " outside, field " + juce::String (field));
                        if (! live && lane == PianoRollComponent::laneVelocity)
                        {
                            const auto stem = change (bar0, y);
                            kit.check ("range: in the velocity lane it lies behind the bars" + in, stem * 2 < field, juce::String (stem) + " on a bar, " + juce::String (field) + " beside it");
                            auto same = false;
                            const auto grid = roll.gridAreaForSnapshot();
                            for (int gy = grid.getY() + 3; gy < grid.getBottom() - 3 && ! same; ++gy)
                                same = without.getPixelAt (x, gy) == without.getPixelAt (x, y) && with.getPixelAt (x, gy) == with.getPixelAt (x, y);
                            kit.check ("range: ...in the grid's colour" + in, same, with.getPixelAt (x, y).toDisplayString (true));
                        }
                    }
                }
                kit.check ("range: it goes on through every control lane" + in, wrong.isEmpty() && seen >= PianoRollComponent::laneLast, juce::String (seen) + " lanes; " + wrong.joinIntoString ("; ").substring (0, 600));
                roll.setLaneForSnapshot (PianoRollComponent::laneVelocity);
                if (! live)
                    kit.snap (*rig.ui, {}, "range-lanes" + juce::String (style == layoutstyle::Style::simple ? "-simple" : ""));
                rig.ui = nullptr;
                PianoRollComponent::stackedLanesExtra = extraWas;
                PianoRollComponent::stackedLanesSaved = savedWas;
            }

            // the playhead inside the range, in a window on the screen (LYNX_SCREEN_SHOT: a command that writes the screen to {file})
            {
                Rig rig (512, layoutstyle::Style::pattern, notes, 2 * bar);
                auto& roll = rig.roll();
                rig.ui->addToDesktop (0);
                rig.ui->setTopLeftPosition (0, 0);
                rig.ui->setVisible (true);
                rig.ui->toFront (true);
                roll.setViewForTests (0.0, 14, 66);
                roll.setTimeSelection (from, to);
                rig.engine.play();
                std::vector<double> line;
                auto near = true;
                for (const auto samples : { 10240, 20480, 14336 }) // (the pass is 38587 samples: twice in the first one, once after the jump back)
                {
                    rig.play (samples);
                    Xm190Kit::settle (250); // (the window moves its line by itself)
#if JUCE_MAC
                    roll.frameStepForSnapshot(); // (no message loop there in a check)
#endif
                    line.push_back (roll.playheadForSnapshot());
                    near = near && std::abs (line.back() - std::fmod (rig.at(), (double) (2 * bar))) < 60.0;
                    if (const auto command = juce::SystemStats::getEnvironmentVariable ("LYNX_SCREEN_SHOT", {}); command.isNotEmpty() && kit.shots.isNotEmpty())
                    {
                        juce::ChildProcess grab;
                        if (grab.start (command.replace ("{file}", kit.shots + "-range-line-" + juce::String ((int) line.size()) + ".png")))
                            grab.waitForProcessToFinish (15000);
                    }
                }
                const auto shown = roll.isShowing();
                kit.check ("range: the playhead runs inside it and goes back to its start", ! shown || (near && line[0] > (double) from && line[1] > line[0] && line[1] < (double) to && line[2] > (double) from && line[2] < line[1]),
                           (shown ? juce::String() : juce::String ("no screen; ")) + juce::String (line[0]) + " " + juce::String (line[1]) + " " + juce::String (line[2]) + ", range " + juce::String (from) + ".." + juce::String (to));
                rig.engine.stop();
                rig.ui->removeFromDesktop();
                rig.ui = nullptr;
            }

            // the Playlist's time selection takes the song position to its start (FL 2026 live: bar 3, after Ctrl+B bar 5)
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
            {
                const auto live = style == layoutstyle::Style::clipLaunch;
                const juce::String in = live ? " (Clip-launch: it stays)" : style == layoutstyle::Style::simple ? " (Simple)" : "";
                Rig rig (512, style, notes, 2 * bar);
                rig.ui->showPanelsForSnapshot ({ workspace::Panel::playlist });
                auto& pl = rig.ui->getPlaylistForSnapshot();
                rig.engine.editSong ([&] (Song& s) {
                    s.mode = PlayMode::song;
                    Clip c;
                    c.length = 2 * bar;
                    s.playlist.push_back (c);
                    c.start = 8 * bar;
                    s.playlist.push_back (c);
                });
                Xm190Kit::settle (40);
                pl.setViewForSnapshot (80.0, 0, 0);
                const auto ctrlLeft = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier | juce::ModifierKeys::ctrlModifier);
                const auto rightButton = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
                const auto draw = [&] (std::int64_t a, std::int64_t b, juce::ModifierKeys mods, bool render) { // (a drag on the ruler, let go)
                    const auto on = [&] (std::int64_t t) {
                        return juce::Point<int> (pl.gridAreaForSnapshot().getX() + (int) (((double) t - pl.scrollTicksForSnapshot()) * pl.pixelsPerTickForTests()), PlaylistComponent::rulerTopForSnapshot() + 6);
                    };
                    const auto down = on (a + bar / 50), up = on (b);
                    const auto event = [&] (juce::Point<int> p, bool dragged) {
                        const auto now = juce::Time::getCurrentTime();
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, down.toFloat(), now, 1, dragged);
                    };
                    pl.mouseDown (event (down, false));
                    pl.mouseDrag (event (up, true));
                    pl.mouseUp (event (up, true));
                    Xm190Kit::settle (30);
                    if (render)
                        rig.play (512);
                };
                const auto tell = [&] {
                    const auto& s = rig.engine.getSong();
                    return "at bar " + juce::String (rig.at() / (double) bar + 1.0, 3) + ", range " + juce::String ((double) s.loopStart / (double) bar + 1.0, 3) + ".." + juce::String ((double) s.loopEnd / (double) bar + 1.0, 3);
                };
                draw (2 * bar, 4 * bar, ctrlLeft, true);
                const auto first = rig.engine.getSong().loopStart, length = rig.engine.getSong().loopEnd - first;
                kit.check ("range: drawn in the Playlist, the song position goes to its start" + in, length > 0 && first > 0 && std::abs (rig.at() - (live ? 0.0 : (double) first)) < 0.001, tell());
                kit.snap (*rig.ui, {}, "range-playlist" + juce::String (live ? "-live" : style == layoutstyle::Style::simple ? "-simple" : ""));
                pl.selectClipsForSnapshot ({ 0 });
                pl.keyForTests (juce::KeyPress ('b', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
                Xm190Kit::settle (30);
                rig.play (512);
                kit.check ("range: Ctrl+B in the Playlist takes it on" + in, rig.engine.getSong().loopStart == first + length && std::abs (rig.at() - (live ? 0.0 : (double) (first + length))) < 0.001, tell());
                kit.snap (*rig.ui, {}, "range-playlist-dup" + juce::String (live ? "-live" : style == layoutstyle::Style::simple ? "-simple" : ""));
                if (live)
                    continue;
                // while it plays: inside the new range nothing jumps, Stop goes back to its start
                rig.ui->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
                rig.play (44100);
                const auto before = rig.at();
                draw (3 * bar, 7 * bar, ctrlLeft, true);
                const auto start = rig.engine.getSong().loopStart;
                kit.check ("range: drawn around the position while it plays, no jump" + in, rig.at() > before && rig.at() < before + 60.0 && start < (std::int64_t) before, tell());
                draw (6 * bar, 8 * bar, ctrlLeft, true);
                const auto later = rig.engine.getSong().loopStart;
                kit.check ("range: drawn after the position while it plays, on from its start" + in, rig.at() >= (double) later && rig.at() < (double) later + 60.0, tell());
                rig.ui->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
                rig.play (1024);
                kit.check ("range: stopping goes back to its start, Song mode" + in, ! rig.engine.getTransport().playing.load() && std::abs (rig.at() - (double) later) < 0.001, tell());

                // recording (Loop record on, as LYNX starts): a range drawn behind the position does not take the take back
                const auto clear = [&] { rig.engine.editSong ([] (Song& s) { s.loopStart = s.loopEnd = 0; }, false); };
                clear();
                rig.engine.seek ((double) (5 * bar));
                rig.engine.setRecording (true);
                rig.engine.play();
                rig.play (22050);
                Xm190Kit::settle (30);
                const auto recorded = rig.at();
                draw (2 * bar, 4 * bar, ctrlLeft, true);
                rig.play (44100);
                Xm190Kit::settle (30);
                rig.play (512);
                const auto after = rig.at();
                kit.check ("recording: a range drawn behind the position does not move it" + in, rig.engine.getSong().hasLoop() && after > recorded + 1900.0 && after < recorded + 2100.0,
                           "from bar " + juce::String (recorded / (double) bar + 1.0, 3) + ", " + tell());
                pl.selectClipsForSnapshot ({ 0 });
                pl.keyForTests (juce::KeyPress ('b', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
                Xm190Kit::settle (30);
                rig.play (22050);
                kit.check ("recording: nor does Ctrl+B" + in, rig.at() > after + 900.0 && rig.at() < after + 1100.0, tell());
                // one ahead loops when playback gets there; the recording over, the one behind does too
                rig.engine.setRecording (false);
                Xm190Kit::settle (60);
                rig.play (1024);
                kit.check ("recording: over, the range loops" + in, rig.engine.getSong().hasLoop() && inside (rig.at(), 1000 * bar, rig.engine.getSong().loopStart, rig.engine.getSong().loopEnd), tell());
                rig.engine.stop();
                rig.play (512);

                // audio being recorded: no range is drawn at all
                [&] (auto& engine) {
                    if constexpr (requires { engine.pretendAudioTakesForTests (true); })
                    {
                        clear();
                        engine.pretendAudioTakesForTests (true);
                        draw (2 * bar, 4 * bar, ctrlLeft, false);
                        const auto left = engine.getSong().hasLoop();
                        draw (2 * bar, 4 * bar, rightButton, false);
                        kit.check ("recording audio: the ruler draws no range" + in, ! left && ! engine.getSong().hasLoop(), tell());
                        {
                            engine.editSong ([] (Song& s) { s.mode = PlayMode::pattern; }, false);
                            auto& roll = rig.roll();
                            roll.setViewForTests (0.0, 40, 66);
                            const auto a = juce::Point<int> (roll.pointForTests (960, 60).x, roll.rulerYForTests()), b = juce::Point<int> (roll.pointForTests (2880, 60).x, roll.rulerYForTests());
                            auto none = true;
                            const auto drag = [&] {
                                const auto now = juce::Time::getCurrentTime();
                                const juce::MouseEvent moved (juce::Desktop::getInstance().getMainMouseSource(), b.toFloat(), ctrlLeft, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &roll, &roll, now, a.toFloat(), now, 1, true);
                                roll.mouseDown (Xm190Kit::event (roll, a, ctrlLeft));
                                roll.mouseDrag (moved);
                                roll.mouseUp (moved);
                                none = roll.timeSelectionForTests().first < 0;
                            };
                            drag();
                            const auto refused = none;
                            engine.pretendAudioTakesForTests (false);
                            drag();
                            kit.check ("recording audio: nor does the Piano roll's" + in, refused && ! none);
                            roll.setTimeSelection (-1, -1);
                            engine.editSong ([] (Song& s) { s.mode = PlayMode::song; }, false);
                        }
                        engine.pretendAudioTakesForTests (false);
                    }
                    else
                        kit.check ("recording audio: the ruler draws no range" + in, false, "not in this build");
                }(rig.engine);

                // Pattern mode plays: the right button draws one and leaves it on, the left button goes to Song mode (FL)
                clear();
                rig.engine.editSong ([] (Song& s) { s.mode = PlayMode::pattern; }, false);
                rig.engine.seek (0.0);
                rig.engine.play();
                rig.play (22050);
                const auto pattern = rig.at();
                draw (2 * bar, 4 * bar, rightButton, true);
                kit.check ("range: the right button leaves Pattern mode on, without a jump" + in,
                           rig.engine.getSong().hasLoop() && rig.engine.getSong().mode == PlayMode::pattern && rig.at() > pattern && rig.at() < pattern + 60.0, tell());
                draw (2 * bar, 4 * bar, ctrlLeft, true);
                kit.check ("range: the left button goes to Song mode, on from its start" + in, rig.engine.getSong().mode == PlayMode::song && inside (rig.at(), 1000 * bar, 2 * bar, 2 * bar + 60), tell());
                rig.engine.stop();
                rig.play (512);
            }

            // Where a take ends up when the time selection moves in the middle of it (Song mode, Loop record on): an input with a
            // click in the middle of every beat through the audio callback the takes read, and the same with played notes. The
            // file has every click once, in order, and each click lies on the Playlist at the place where the song was
            // heard when it came in, to the sample; every note is there once, at its place.
            {
                struct Microphone final : StandIn // (two inputs; the check calls the engine's callback itself)
                {
                    using StandIn::StandIn;
                    juce::StringArray getInputChannelNames() override { return { "In 1", "In 2" }; }
                    juce::BigInteger getActiveInputChannels() const override { return getActiveOutputChannels(); }
                };
                struct MicrophoneType final : juce::AudioIODeviceType
                {
                    MicrophoneType() : juce::AudioIODeviceType ("192e microphone") {}
                    void scanForDevices() override {}
                    juce::StringArray getDeviceNames (bool) const override { return juce::StringArray ("192e microphone"); }
                    int getDefaultDeviceIndex (bool) const override { return 0; }
                    int getIndexOfDevice (juce::AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
                    bool hasSeparateInputsAndOutputs() const override { return false; }
                    juce::AudioIODevice* createDevice (const juce::String&, const juce::String&) override { return new Microphone (512); }
                };
                static constexpr std::int64_t barSamples = 88200, beatSamples = barSamples / 4;
                struct Leg { double after, at; }; // from `after` bars into the recording on, the song is heard from bar `at` on
                enum class Move { drawn, ctrlB, set }; // (set: the loop region changed by something else than the ruler)
                struct Case
                {
                    const char* name;
                    Move move;
                    int before, beforeTo; // the time selection the recording starts with, in bars (0 0: none)
                    int to, toEnd;        // the new one (drawn, set)
                    double when;          // bars into the recording
                    int bars;
                    std::vector<Leg> audio, played; // (drawn while audio records: refused)
                    layoutstyle::Style style = layoutstyle::Style::pattern;
                };
                const std::vector<Leg> on { { 0, 4 } }, ahead { { 0, 4 }, { 4, 6 } }, second { { 0, 4 }, { 2, 4 }, { 6, 6 } }, secondOn { { 0, 4 }, { 2, 4 } };
                const std::vector<Case> cases {
                    { "drawn behind the position", Move::drawn, 0, 0, 2, 4, 1.25, 4, on, on },
                    { "drawn ahead of it", Move::drawn, 0, 0, 6, 8, 1.25, 6, on, ahead },
                    { "Ctrl+B", Move::ctrlB, 4, 6, 0, 0, 1.25, 6, ahead, ahead },
                    { "Ctrl+B in the second pass", Move::ctrlB, 4, 6, 0, 0, 2.75, 7, second, second },
                    { "set behind the position", Move::set, 0, 0, 2, 4, 1.25, 4, on, on },
                    { "set behind it in the second pass", Move::set, 4, 6, 2, 4, 2.75, 5, secondOn, secondOn },
                    { "set ahead of it", Move::set, 0, 0, 6, 8, 1.25, 6, ahead, ahead },
                    { "Ctrl+B (Simple)", Move::ctrlB, 4, 6, 0, 0, 1.25, 6, ahead, {}, layoutstyle::Style::simple },
                };
                const auto takesFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-192e-takes", {});
                const auto ctrlLeft = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier | juce::ModifierKeys::ctrlModifier);
                for (const auto& c : cases)
                    for (const auto audio : { true, false })
                    {
                        const auto& legs = audio ? c.audio : c.played;
                        if (legs.empty())
                            continue;
                        const auto what = "recording " + juce::String (audio ? "audio" : "notes") + ", the time selection " + c.name + ": ";
                        Rig rig (512, c.style, {}, bar);
                        auto& engine = rig.engine;
                        rig.ui->showPanelsForSnapshot ({ workspace::Panel::playlist });
                        auto& pl = rig.ui->getPlaylistForSnapshot();
                        engine.editSong ([&] (Song& s) { // (a clip of the empty pattern 2 for Ctrl+B; the take goes into pattern 1)
                            s.mode = PlayMode::song;
                            Clip clip;
                            clip.pattern = 1;
                            clip.start = 4 * bar;
                            clip.length = bar;
                            clip.track = 20;
                            s.playlist.push_back (clip);
                            s.loopStart = c.before * bar;
                            s.loopEnd = c.beforeTo * bar;
                            if (s.mixer.size() < 2)
                                s.mixer.resize (2);
                            s.mixer[1].monitor = InputMonitor::off;
                            s.mixer[1].recordSource = RecordSource::externalInput;
                        });
                        pl.setViewForSnapshot (80.0, 0, 0);
                        engine.setRecordingTarget (takesFolder, "192e");
                        auto o = engine.getRecordOptions();
                        o.loopRecord = o.recordNotes = o.recordAudio = true;
                        o.mode = RecordMode::overdub;
                        o.quantise = 0;
                        o.countInBars = o.preRollBars = o.postRollBars = 0;
                        o.punchLoopRegion = o.waitForInput = o.recordingMarkers = o.lastLoopPassPlays = o.compensateOutput = false;
                        engine.setRecordOptions (o);

                        auto& devices = engine.getDeviceManager();
                        devices.addAudioDeviceType (std::make_unique<MicrophoneType>());
                        devices.setCurrentAudioDeviceType ("192e microphone", false);
                        auto setup = devices.getAudioDeviceSetup();
                        setup.outputDeviceName = setup.inputDeviceName = "192e microphone";
                        setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
                        setup.inputChannels.setRange (0, 2, true);
                        setup.outputChannels.setRange (0, 2, true);
                        const auto error = devices.setAudioDeviceSetup (setup, false);
                        auto* microphone = devices.getCurrentAudioDevice();
                        if (microphone == nullptr)
                        {
                            kit.check (what + "an input to record from", false, error);
                            continue;
                        }
                        engine.deviceCallback().audioDeviceAboutToStart (microphone);
                        Xm190Kit::settle (30);
                        if (audio)
                        {
                            engine.setInsertInput (1, 0, false);
                            engine.setInsertArmed (1, true);
                        }
                        engine.seek ((double) (4 * bar));
                        rig.play (512);
                        engine.setRecording (true);
                        engine.timerCallbackForTests(); // (the file is ready before Play)
                        engine.play();

                        // the song position `n` samples into the recording
                        const auto heard = [&] (double n) {
                            auto leg = legs.front();
                            for (const auto& l : legs)
                                if (n + 0.25 >= l.after * (double) barSamples)
                                    leg = l;
                            return (leg.at + n / (double) barSamples - leg.after) * (double) bar;
                        };
                        const auto level = [] (std::int64_t click) { return 0.2f + 0.02f * (float) click; };
                        std::vector<float> in (512), silence (512);
                        std::int64_t fed = 0;
                        const auto inject = [&] (int key, bool on2) { // (played at the position the last callback left)
                            const auto clock = engine.liveClock();
                            auto m = on2 ? juce::MidiMessage::noteOn (1, key, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, key);
                            m.setTimeStamp ((clock.timeMs + (rig.at() - clock.tick) / std::max (1.0e-6, clock.ticksPerMs)) / 1000.0);
                            engine.injectMidiInput (m);
                        };
                        std::vector<double> playedAt; // the ticks the notes were played at
                        const auto record = [&] (std::int64_t until) {
                            juce::AudioIODeviceCallbackContext context;
                            const float* ins[] = { in.data(), silence.data() };
                            float* outs[] = { rig.l.data(), rig.r.data() };
                            for (int k = 1; fed < until; ++k)
                            {
                                std::fill (in.begin(), in.end(), 0.0f);
                                for (std::int64_t i = 0; i < 512; ++i)
                                    if ((fed + i) % beatSamples == beatSamples / 2)
                                        in[(std::size_t) i] = level ((fed + i) / beatSamples);
                                engine.deviceCallback().audioDeviceIOCallbackWithContext (ins, 2, outs, 2, 512, context);
                                const auto was = fed;
                                fed += 512;
                                if (! audio)
                                {
                                    const auto into = [] (std::int64_t n) { return n % beatSamples; };
                                    if (into (was) < beatSamples / 2 && into (fed) >= beatSamples / 2)
                                    {
                                        inject (40 + (int) playedAt.size(), true);
                                        playedAt.push_back (heard ((double) fed));
                                    }
                                    else if (into (was) < beatSamples * 3 / 4 && into (fed) >= beatSamples * 3 / 4 && ! playedAt.empty())
                                        inject (39 + (int) playedAt.size(), false);
                                }
                                if (k % 8 == 0)
                                {
                                    engine.timerCallbackForTests();
                                    engine.dispatchPendingMessages();
                                }
                            }
                        };
                        record ((std::int64_t) (c.when * (double) barSamples));
                        if (c.move == Move::drawn)
                        {
                            const auto place = [&] (std::int64_t t) {
                                return juce::Point<int> (pl.gridAreaForSnapshot().getX() + (int) (((double) t - pl.scrollTicksForSnapshot()) * pl.pixelsPerTickForTests()), PlaylistComponent::rulerTopForSnapshot() + 6);
                            };
                            const auto down = place (c.to * bar + bar / 50), up = place (c.toEnd * bar);
                            const auto event = [&] (juce::Point<int> p, bool dragged) {
                                const auto now = juce::Time::getCurrentTime();
                                return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), ctrlLeft, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, down.toFloat(), now, 1, dragged);
                            };
                            pl.mouseDown (event (down, false));
                            pl.mouseDrag (event (up, true));
                            pl.mouseUp (event (up, true));
                        }
                        else if (c.move == Move::ctrlB)
                        {
                            for (std::size_t i = 0; i < engine.getSong().playlist.size(); ++i)
                                if (engine.getSong().playlist[i].track == 20)
                                    pl.selectClipsForSnapshot ({ (int) i });
                            pl.keyForTests (juce::KeyPress ('b', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
                        }
                        else
                            engine.editSong ([&] (Song& s) { s.loopStart = c.to * bar, s.loopEnd = c.toEnd * bar; }, false);
                        Xm190Kit::settle (20);
                        const auto moved = engine.getSong().loopStart;
                        record (c.bars * barSamples);
                        engine.stop();
                        rig.play (512);
                        for (int k = 0; k < 4; ++k)
                        {
                            engine.timerCallbackForTests();
                            engine.dispatchPendingMessages();
                        }
                        Xm190Kit::settle (60);
                        engine.setRecording (false);
                        const auto& s = engine.getSong();
                        kit.check (what + "it moved, or was refused", audio && c.move == Move::drawn ? ! s.hasLoop() : moved == (c.move == Move::ctrlB ? c.beforeTo : c.to) * bar,
                                   juce::String (s.loopStart / bar) + ".." + juce::String (s.loopEnd / bar));

                        juce::StringArray wrong;
                        if (audio)
                        {
                            std::vector<int> made;
                            for (int k = 0; k < (int) s.channels.size(); ++k)
                                if (s.channels[(std::size_t) k].instrument == InstrumentKind::audioClip)
                                    made.push_back (k);
                            std::vector<std::vector<float>> file;
                            double fileRate = 0.0;
                            if (made.size() == 1)
                                takes::readWav (s.channels[(std::size_t) made[0]].samplePath, file, &fileRate);
                            std::vector<std::int64_t> found;
                            auto levels = true;
                            if (! file.empty())
                                for (std::size_t i = 0; i < file[0].size(); ++i)
                                    if (std::abs (file[0][i]) > 0.01f)
                                    {
                                        levels = levels && std::abs (file[0][i] - level ((std::int64_t) found.size())) < 1.0e-3f;
                                        found.push_back ((std::int64_t) i);
                                    }
                            auto inOrder = levels && found.size() == (std::size_t) c.bars * 4;
                            for (std::size_t k = 0; k < found.size(); ++k)
                                inOrder = inOrder && found[k] == (std::int64_t) k * beatSamples + beatSamples / 2;
                            kit.check (what + "one file with every click once, in order, to the sample", inOrder && std::abs (fileRate - 44100.0) < 0.1,
                                       juce::String (made.size()) + " files, " + juce::String (found.size()) + " clicks of " + juce::String (c.bars * 4) + (levels ? "" : ", levels differ")
                                           + (engine.getLastRecordingError().isNotEmpty() ? ", " + engine.getLastRecordingError() : juce::String()));
                            const auto latency = (double) engine.currentLatency().total();
                            for (std::size_t k = 0; k < found.size(); ++k)
                            {
                                const auto want = heard ((double) found[k] - latency);
                                auto times = 0;
                                auto at = -1.0;
                                for (const auto& clip : s.playlist)
                                    if (clip.kind == ClipKind::audio && ! made.empty() && clip.channel == made[0])
                                    {
                                        const auto tick = (double) found[k] * tps - (double) clip.offset - (double) clip.offsetFraction;
                                        if (tick >= 0.0 && tick < (double) clip.length)
                                            ++times, at = (double) clip.start + tick;
                                    }
                                if (times != 1 || std::abs (at - want) > 0.5 * tps)
                                    wrong.add ("click " + juce::String ((int) k + 1) + " x" + juce::String (times) + " at bar " + juce::String (at / (double) bar + 1.0, 4) + ", heard at " + juce::String (want / (double) bar + 1.0, 4));
                            }
                            kit.check (what + "every click lies where it was heard, to the sample", ! found.empty() && wrong.isEmpty(), wrong.joinIntoString ("; ").substring (0, 700));
                        }
                        else
                        {
                            // (Windows stamps MIDI in whole milliseconds and LYNX takes the time of arrival there: a beat's quarter)
                            const auto near = midiin::coarseStamps() ? 240.0 : 1.0;
                            for (std::size_t k = 0; k < playedAt.size(); ++k)
                            {
                                auto times = 0;
                                auto at = -1.0;
                                for (const auto& clip : s.playlist)
                                    if (clip.kind == ClipKind::pattern && clip.pattern == 0)
                                        for (const auto& n : s.patterns[0].notes)
                                            if (n.key == 40 + (int) k && n.start >= clip.offset && n.start < clip.offset + clip.length)
                                                ++times, at = (double) (clip.start + n.start - clip.offset);
                                if (times != 1 || std::abs (at - playedAt[k]) > near)
                                    wrong.add ("note " + juce::String ((int) k + 1) + " x" + juce::String (times) + " at bar " + juce::String (at / (double) bar + 1.0, 4) + ", played at " + juce::String (playedAt[k] / (double) bar + 1.0, 4));
                            }
                            kit.check (what + "every note is there once, where it was played", playedAt.size() == (std::size_t) c.bars * 4 && s.patterns[0].notes.size() == playedAt.size() && wrong.isEmpty(),
                                       juce::String (s.patterns[0].notes.size()) + " notes of " + juce::String (playedAt.size()) + "; " + wrong.joinIntoString ("; ").substring (0, 700));
                        }
                        engine.setInsertArmed (1, false);
                        rig.ui = nullptr;
                        devices.closeAudioDevice();
                    }
                takesFolder.deleteRecursively();
            }

            // issue #547: a MIDI controller linked to the channel's pitch, turned while the note sounds, from the message to the sound: the
            // slide of 5 semitones ends that much higher
            {
                auto held = note (0, bar, 60), slid = note (bar / 4, bar / 4, 65);
                slid.slide = true;
                Rig rig (512, layoutstyle::Style::pattern, { held, slid }, bar);
                auto s = rig.engine.getSong();
                if (const auto made = natives::makeChannel (InstrumentKind::threeosc, {}))
                    s.channels[0] = *made;
                s.channels[0].mixerTrack = 0;
                s.midiLinks.push_back ({ 20, 0, { AutomationTargetKind::channelParam, 0, 0, channelPitchParam } });
                rig.engine.setSong (s);
                Xm190Kit::settle (30);
                const auto before = rig.engine.getSong().channels[0].sampler.pitch;
                rig.engine.play();
                rig.play (16 * 512);
                rig.engine.injectControllerForTest (20, 0, 65); // (1.13 semitones up, before the slide starts at 22050)
                rig.play (140 * 512);
                rig.engine.stop();
                const auto knob = (rig.engine.getSong().channels[0].sampler.pitch - before) * 100.0;
                auto best = 0.0, at = -1.0e9;
                for (int c = 350; c <= 750 && (int) rig.out.size() >= 78000; c += 5)
                {
                    const auto hz = 440.0 * std::exp2 ((60.0 - 69.0 + c / 100.0) / 12.0);
                    double re = 0.0, im = 0.0;
                    for (int i = 50000; i < 78000; ++i)
                    {
                        const auto w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i - 50000) / 28000.0), p = juce::MathConstants<double>::twoPi * hz * i / 44100.0;
                        re += w * rig.out[(std::size_t) i] * std::cos (p), im += w * rig.out[(std::size_t) i] * std::sin (p);
                    }
                    if (const auto level = std::hypot (re, im); level > best)
                        best = level, at = c;
                }
                kit.check ("#547 a linked controller turned while the note sounds: the slide ends at its key plus the pitch",
                           knob > 100.0 && best > 1.0 && std::abs (at - (500.0 + knob)) <= 10.0,
                           "knob " + juce::String (knob, 1) + " cents, slide ends " + juce::String (at, 0) + " cents above the note, level " + juce::String (best, 2));
                rig.ui = nullptr;
            }

            // an export of the pattern, from the same engine, has nothing of it
            {
                const auto render = [&] (bool ranged) {
                    AudioEngine offline (false);
                    auto s = Song::makeDefault();
                    s.playlist.clear();
                    s.mode = PlayMode::pattern;
                    s.patterns.resize (1);
                    s.patterns[0].lengthTicks = 2 * bar;
                    s.patterns[0].notes.clear();
                    for (int k = 0; k < 8; ++k)
                        s.patterns[0].notes.push_back (note (k * 960, 240, 60));
                    offline.setSong (s);
                    MainComponent ui (offline, false);
                    ui.setSize (1600, 900);
                    ui.setLayoutStyle (layoutstyle::Style::pattern);
                    ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
                    Xm190Kit::settle (40);
                    if (ranged)
                        ui.getPianoRollForSnapshot().setTimeSelection (from, to);
                    Xm190Kit::settle (30);
                    std::vector<float> x;
                    AudioEngine::RenderOptions o;
                    o.seconds = 4.0;
                    o.capture = [&x] (const float* left, const float*, int count) { x.insert (x.end(), left, left + count); };
                    offline.renderOffline (o);
                    return x;
                };
                const auto plain = render (false), ranged = render (true);
                kit.check ("range: an export takes no notice of it", ! plain.empty() && plain == ranged && ! onsets (plain).empty());
            }
        }

        // ===== the Playlist's toolbar keeps clear of its window's buttons, in every layout (item 12) ========================
        // (widths as LYNX lays them out: 800 px at 200 % is 400, 1600 px at 100 % is 1600; 0.1.35.1's Windows captures: 900, 1000,
        // 1300 and 1400 px at 125 % are 720, 800, 1040 and 1120, at 150 % 1179 px, the smallest window, is 786)
        using GridView = PlaylistArea::GridView;
        const struct { const char* name; layoutstyle::Style style; GridView view; } layouts[] = { { "Pattern", layoutstyle::Style::pattern, GridView::beside },
                                                                                                  { "Simple", layoutstyle::Style::simple, GridView::beside },
                                                                                                  { "Clip-launch-arrangement", layoutstyle::Style::clipLaunch, GridView::song },
                                                                                                  { "Clip-launch-both", layoutstyle::Style::clipLaunch, GridView::beside } };
        for (const auto& layout : layouts)
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1600, 700);
            ui.setLayoutStyle (layout.style);
            if (layout.style == layoutstyle::Style::clipLaunch) // (its Session view has no Playlist toolbar)
                ui.setClipGridView (layout.view);
            Xm190Kit::settle (60);
            Xm190Kit::closeModals();
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            auto& workspace = ui.workspaceForTest();
            auto& pl = ui.getPlaylistForSnapshot();
            juce::StringArray bad;
            const juce::String name (layout.name);
            for (const auto width : { 400, 457, 533, 600, 640, 667, 683, 720, 786, 800, 853, 933, 1000, 1040, 1067, 1120, 1200, 1280, 1366, 1600 })
            {
                ui.setSize (width, 700);
                Xm190Kit::settle (12);
                const auto buttons = workspace.titleButtonsForCheck (workspace::Panel::playlist);
                const auto items = pl.toolbarItemsForCheck();
                std::vector<juce::Rectangle<int>> at;
                for (const auto* item : items)
                    at.push_back (workspace.getLocalArea (item, item->getLocalBounds()));
                for (std::size_t i = 0; i < at.size(); ++i)
                {
                    for (const auto& b : buttons)
                        if (at[i].intersects (b))
                            bad.addIfNotAlreadyThere (juce::String (width) + ": an item at " + at[i].toString() + " under the button at " + b.toString());
                    for (std::size_t j = i + 1; j < at.size(); ++j)
                        if (at[i].intersects (at[j]))
                            bad.addIfNotAlreadyThere (juce::String (width) + ": two items overlap at " + at[j].toString());
                }
                auto arrangementShown = false;
                for (std::size_t i = 0; i < at.size(); ++i)
                    if (auto* box = dynamic_cast<juce::ComboBox*> (const_cast<juce::Component*> (items[i])); box != nullptr) // (JUCE's getTooltip isn't const)
                    {
                        const auto wide = juce::String (width) + ": a box of " + juce::String (at[i].getWidth()) + " px";
                        if (at[i].getWidth() < 46) // (its icon, 7 + 16 px, and its arrow, 14 + 7 px, with some air)
                            bad.add (wide + ", its icon on its arrow");
                        if (! box->getTooltip().contains (tr ("Arrangement (as in FL, a project can have several)")))
                            continue;
                        // the Arrangement box: a few letters of its name (or all of a short one), or no text and the name in the tooltip
                        arrangementShown = true;
                        const auto text = box->getText();
                        for (auto* child : box->getChildren())
                            if (auto* label = dynamic_cast<juce::Label*> (child))
                            {
                                const auto letters = [label] (const juce::String& t) { return juce::GlyphArrangement::getStringWidth (label->getFont(), t); };
                                const auto room = (float) label->getBorderSize().subtractedFrom (label->getLocalBounds()).getWidth();
                                if (label->isVisible() && room < juce::jmin (letters (text), letters (text.substring (0, 3) + "...")))
                                    bad.add (wide + " with " + juce::String (room, 1) + " px for its text: only dots");
                                if (! label->isVisible() && ! box->getTooltip().startsWith (text + "\n"))
                                    bad.add (wide + " without text or the name in its tooltip");
                            }
                    }
                if (! arrangementShown && (width == 786 || width == 1000)) // (the smallest window at 150 %, and 1000 px at 100 %)
                    bad.add (juce::String (width) + ": no Arrangement box");
                if (buttons.empty())
                    bad.add (juce::String (width) + ": no window buttons");
                if (width >= 1000 && items.empty()) // (there is room: nothing at all would be a check that sees nothing)
                    bad.add (juce::String (width) + ": no tools");
                if (width == 400 || width == 667 || width == 786 || width == 800 || width == 1000 || width == 1600)
                    kit.snap (ui, {}, "toolbar-" + name + "-" + juce::String (width));
            }
            kit.check ("toolbar " + name + ": no tool under the Playlist window's buttons, 400 to 1600 wide", bad.isEmpty(), bad.joinIntoString ("; ").substring (0, 900));
            Xm190Kit::closeModals();
        }

        // ===== the empty Playlist's card: its buttons go to a second row instead of being cut ("O...") ======================
        {
            const auto text = tr ("Open an .flp project...");
            juce::Component host, view;
            host.setSize (700, 500);
            host.addAndMakeVisible (view);
            onboardui::EmptyHintCard card (onboarding::EmptyHint::playlist, { { tr ("Channel Rack (F6)"), [] {}, "a" }, { tr ("Open a demo song"), [] {}, "b" }, { text, [] {}, "c" } });
            for (const auto width : { 300, 360, 420, 480, 560, 700 })
            {
                view.setBounds (0, 0, width, 500);
                card.attachTo (&view);
                card.place();
                auto whole = true;
                juce::String detail;
                for (auto* child : card.getChildren())
                    if (auto* b = dynamic_cast<juce::TextButton*> (child))
                    {
                        const auto need = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body), b->getButtonText())) + 16;
                        whole = whole && b->getWidth() >= need && card.getLocalBounds().contains (b->getBounds());
                        detail << b->getBounds().toString() << " needs " << need << "; ";
                    }
                kit.check ("the empty Playlist's card, " + juce::String (width) + " wide: every button whole", whole, detail);
                kit.snap (host, {}, "card-" + juce::String (width));
            }
            // a short view (900 x 640 px at 150 %: some 230 of them): the buttons never on the text, nothing outside the card
            for (const auto width : { 284, 304, 360, 560 })
                for (const auto height : { 150, 200, 230, 260, 300 })
                {
                    view.setBounds (0, 0, width, height);
                    card.attachTo (&view);
                    card.place();
                    if (! card.isVisible())
                        continue;
                    auto top = card.getHeight();
                    auto inside = true;
                    for (auto* child : card.getChildren())
                        if (auto* b = dynamic_cast<juce::TextButton*> (child))
                            top = juce::jmin (top, b->getY()), inside = inside && card.getLocalBounds().contains (b->getBounds());
                    kit.check ("the empty Playlist's card in " + juce::String (width) + " x " + juce::String (height) + ": the buttons under its text", inside && top >= card.textBottom(),
                               "text to " + juce::String (card.textBottom()) + ", buttons from " + juce::String (top) + ", card " + juce::String (card.getHeight()) + " high");
                    if (width == 304)
                        kit.snap (host, {}, "card-short-" + juce::String (height));
                }
            card.attachTo (nullptr);
        }

        // ===== #182: the letter that opened a submenu, typed again, goes on in the menu above ================================
        {
            ui::installTypeAhead();
            juce::Component owner;
            owner.setBounds (60, 60, 300, 200);
            owner.addToDesktop (0);
            owner.setVisible (true);
            Xm190Kit::settle (40);
            const auto highlighted = [] {
                if (auto* window = juce::Component::getCurrentlyModalComponent())
                    for (auto* child : window->getChildren())
                        if (auto* h = child->getAccessibilityHandler(); h != nullptr && h->hasFocus (false))
                            return h->getTitle().removeCharacters ("\x01"); // (the underlined letter's mark, theme::mnemonic)
                return juce::String ("(none)");
            };
            const auto letter = [] (char c) {
                if (auto* window = juce::Component::getCurrentlyModalComponent())
                    window->keyPressed (juce::KeyPress (c, {}, (juce::juce_wchar) c));
            };
            int picked = 0;
            // as the track menu of the report: "Performance settings" has the accelerator, "Pin to top" has none
            const auto open = [&owner, &picked] (bool submenuHasIt) {
                Xm190Kit::closeModals();
                juce::PopupMenu menu, sub;
                sub.addSectionHeader ("Press");
                sub.addItem ("Retrigger", [&picked] { picked = 1; });
                sub.addItem (submenuHasIt ? "Poly" : "Latch", [&picked] { picked = 2; });
                menu.addItem (theme::mnemonic ("Rename", 'R'), [&picked] { picked = 3; });
                menu.addSubMenu (theme::mnemonic ("Performance settings", 'P'), sub);
                menu.addItem (theme::mnemonic ("Size", 'S'), [&picked] { picked = 4; });
                menu.addItem ("Pin to top", [&picked] { picked = 5; });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner));
            };
            // (no message loop while the menu is open: one of an app that isn't in the foreground closes itself)
            open (false);
            letter ('p');
            kit.check ("#182 P opens Performance settings, as its underlined letter says", highlighted() == "Retrigger", highlighted());
            letter ('p');
            kit.check ("#182 P again: Pin to top", highlighted() == "Pin to top", highlighted());
            letter ('p');
            kit.check ("#182 P a third time: Performance settings", highlighted() == "Performance settings", highlighted());
            open (true);
            letter ('p');
            letter ('p');
            kit.check ("#182 a submenu with an item of that letter keeps it", highlighted() == "Poly", highlighted());
            Xm190Kit::closeModals();
            kit.check ("#182 the letters ran nothing", picked == 0, juce::String (picked));
        }
        EditorGlobals::get().setGridOption (gridWas);
        layoutstyle::setCurrent (styleWas);
        Xm190Kit::closeModals();
        return kit.result;
#endif
    }
