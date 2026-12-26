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
                for (const char* id : { "view.mixer", "view.channelRack", "view.playlist", "view.pianoRoll", "view.browser" })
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
                    named.pins = { { "view.mixer", "A name of my own that is far too long for the row", true }, { "file.save", "Save", true } };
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
            const juce::String longText = tr ("Tools for the clips: [LMB] draws, [Shift][LMB] copies, [RMB] deletes") + " " + juce::String::repeatedString ("and more words that the bar has no room for, ", 8) + "the end";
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
                PlaylistComponent alone (offline);
                alone.setBounds (0, 0, 1400, 700);
                alone.setVisible (true);
                alone.setViewForSnapshot (800.0, 0, 0);
                alone.hoverFadeForSnapshot (clip, 0);
                const auto report = alone.scrollFramesCheck ({}, {}, "274");
                kit.check ("#274 scrolled with the mouse over the clip: every frame has the handle where a press finds it", report.contains ("result=OK") || report.contains ("result=SKIPPED"),
                           report.trim().replace ("\n", "; ").substring (0, 700));
            }
            Xm190Kit::closeModals();
        }

        // ===== the Playlist's toolbar keeps clear of its window's buttons, in every layout (item 12) ========================
        // (widths as LYNX lays them out: 800 px at 200 % is 400, 1600 px at 100 % is 1600)
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1600, 700);
            ui.setLayoutStyle (style);
            Xm190Kit::settle (60);
            Xm190Kit::closeModals();
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            auto& workspace = ui.workspaceForTest();
            auto& pl = ui.getPlaylistForSnapshot();
            juce::StringArray bad;
            const auto name = juce::String (style == layoutstyle::Style::pattern ? "Pattern" : style == layoutstyle::Style::simple ? "Simple" : "Clip-launch");
            for (const auto width : { 400, 457, 533, 600, 640, 667, 683, 800, 853, 933, 1000, 1067, 1200, 1280, 1366, 1600 })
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
                if (buttons.empty())
                    bad.add (juce::String (width) + ": no window buttons");
                if (width == 400 || width == 667 || width == 1000 || width == 1600)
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
                            return h->getTitle();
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
