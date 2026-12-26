    // Round 190tc (0.1.33, FL parity block D part 1): the real components, off screen. Included in the app class of Main.cpp;
    // --flparity190tctest <report> [shot prefix] and --selftest "flparity190tc".
    //   1 notes of no length: FL's 7 px pills in the Piano roll (imported steps on a Sampler and a generator, a slide of no
    //     length), Discard lengths (Shift+D, FL's Edit menu place; the selection, all notes when none), Shrink to grid kept
    //     with no key, one undo step, kept in a .lynx
    //   2 the Playlist track menu's "Show ghost notes" (FL's place, ticked; off = that track's clips give no ghosts; the
    //     selected tracks together; kept in a .lynx)
    //   3 Shift+5 zooms the tracks too (FL's level rule: the selected clips' tracks fit, at most level 132, centred; the hint)
    //   4 the automation clip window's Target links panel (rows, Remove, Add mode, Locate, Animate, Convert, Select)
    //   5 a middle-click on a filled mixer slot: FL's "Plugin name" box; the name shown, kept in a .lynx and an .flp
    juce::String flParity190tcCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto motionWas = ui::motion::enabled();
        ui::motion::enabled() = false;
        const juce::ScopeGuard motionBack { [motionWas] { ui::motion::enabled() = motionWas; } };
        juce::String result = "OK";
        const auto modalsAtStart = juce::ModalComponentManager::getInstance()->getNumModalComponents(); // (rollup 0.1.33 step 19)
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        const auto styleWas = layoutstyle::current();
        const juce::ScopeGuard styleBack { [styleWas] { layoutstyle::setCurrent (styleWas); } };
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const auto folder = juce::File::createTempFile ("flparity190tc");
        folder.createDirectory();
        const juce::ScopeGuard folderGone { [folder] { folder.deleteRecursively(); } };
        const auto shoot = [&shots] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (shots.isEmpty())
                return;
            savePng (c.createComponentSnapshot (area, true, 1.0f), shots + "-" + name + ".png");
            savePng (c.createComponentSnapshot (area, true, 1.5f), shots + "-" + name + "@150.png");
        };
        const auto itemText = [] (const juce::PopupMenu::Item& item) {
            return item.text.upToFirstOccurrenceOf ("\t", false, false).removeCharacters (juce::String ("&") + juce::String::charToString ((juce::juce_wchar) 1));
        };
        // the menu's rows (separators as "-"), the ticked state and the key text of each
        struct Row { juce::String text, key; bool ticked = false, separator = false; std::function<void()> action; };
        const auto rowsOf = [&itemText] (const juce::PopupMenu& menu) {
            std::vector<Row> rows;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                const auto& item = it.getItem();
                rows.push_back ({ item.isSeparator ? juce::String ("-") : itemText (item), item.text.fromFirstOccurrenceOf ("\t", false, false),
                                  item.isTicked, item.isSeparator, item.action });
            }
            return rows;
        };
        const auto indexOf = [] (const std::vector<Row>& rows, const juce::String& text) {
            for (int i = 0; i < (int) rows.size(); ++i)
                if (rows[(std::size_t) i].text == text)
                    return i;
            return -1;
        };
        const auto pump = [] (AudioEngine& engine, int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                engine.dispatchPendingMessages();
#if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#elif JUCE_MAC
                // (rollup 0.1.33 step 26) macOS: JUCE's messages come from a CFRunLoop source (as stab190rpCheck's pump). Without
                // this the Plugin name box's answer stayed queued past the check and ran in a later check's pump, after this
                // check's Mixer and engine were deleted (macOS CI "Killed: 9" from step 19 on)
                lynx::macpump::deliverQueued(); // (round 192b: every waiting source, platform/MacMessagePump.h)
#endif
                juce::Thread::sleep (5);
            } while (juce::Time::getMillisecondCounter() < end);
        };

#if JUCE_MAC
        check ("the checks' pump delivers messages while another source always waits (round 192b)", macpump::oldPump() || macpump::deliversBesideBusySource());
#endif

        // ---- 1. notes of no length --------------------------------------------------------------------------------------
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            offline.editSong ([] (Song& song) {
                song.channels.resize (2);
                song.channels[0].instrument = InstrumentKind::sampler;
                song.channels[0].name = "Sampler";
                song.channels[1].instrument = InstrumentKind::threeosc;
                song.channels[1].name = "3x Osc";
                auto& p = song.patterns[0];
                Note step;
                step.start = 4 * ticksPerStep, step.key = 60, step.channel = 0;
                nolength::make (step);
                Note plain;
                plain.start = 8 * ticksPerStep, plain.length = 3 * ticksPerStep, plain.key = 62, plain.channel = 0;
                Note slide;
                slide.start = 14 * ticksPerStep, slide.key = 64, slide.channel = 0, slide.slide = true;
                stepslide::make (slide);
                Note gen = step;
                gen.channel = 1, gen.key = 55;
                p.notes = { step, plain, slide, gen };
                p.sortNotes();
            });
            offline.setSelectedChannel (0);
            PianoRollComponent roll (offline);
            roll.setVisible (true);
            roll.setBounds (0, 0, 1000, 500);
            const auto notes = [&offline] { return offline.getSong().patterns[0].notes.vec(); };
            const auto find = [&notes] (int key) { const auto n = notes(); const auto it = std::find_if (n.begin(), n.end(), [key] (const Note& x) { return x.key == key; }); return it != n.end() ? *it : Note {}; };
            for (const auto zoom : { 0.1, 0.4 })
            {
                roll.setViewForTests (0.0, 18, 60);
                roll.setPixelsPerTickForTests (zoom);
                const auto pill = roll.noteRectForTests (find (60));
                const auto note = roll.noteRectForTests (find (62));
                check ("a step of no length is FL's 7 px pill at " + juce::String (zoom) + " px per tick", juce::approximatelyEqual (pill.getWidth(), 7.0f), pill.toString());
                check ("...the generator's step too", juce::approximatelyEqual (roll.noteRectForTests (find (55)).getWidth(), 7.0f));
                check ("an ordinary note keeps its length at " + juce::String (zoom), note.getWidth() > 7.0f, note.toString());
                if (zoom == 0.1)
                    shoot (roll, roll.getLocalBounds(), "1-pills-before");
            }
            // FL's Edit menu: "Discard lengths  Shift+D" right after "Transpose one octave down"
            {
                const auto rows = rowsOf (roll.editMenuForSnapshot());
                const auto at = indexOf (rows, tr ("Discard lengths"));
                check ("Edit › Discard lengths after Transpose one octave down", at > 0 && rows[(std::size_t) at - 1].text == tr ("Transpose one octave down"),
                       juce::String (at));
                const auto* action = keys::findAction ("pianoRoll.discardLengths");
                check ("Discard lengths is Shift+D (the key map's)", action != nullptr && action->defaults.size() == 1 && action->defaults[0].key == 'D'
                       && action->defaults[0].mods == keys::shift);
                const auto more = rowsOf (roll.moreMenuForSnapshot());
                const auto shrink = indexOf (more, tr ("Shrink to grid"));
                check ("Shrink to grid stays, with no key", shrink >= 0 && more[(std::size_t) shrink].key.isEmpty(), shrink >= 0 ? more[(std::size_t) shrink].key : juce::String());
            }
            // the selection
            {
                const auto n = notes();
                const auto it = std::find_if (n.begin(), n.end(), [] (const Note& x) { return x.key == 62; });
                roll.setSelectionForSnapshot ({ (int) (it - n.begin()) });
                check ("Shift+D runs Discard lengths", roll.keyForTests (juce::KeyPress ('D', juce::ModifierKeys::shiftModifier, 0)) || roll.runAction ("pianoRoll.discardLengths"));
                offline.dispatchPendingMessages();
                check ("the selected note has no length", nolength::is (find (62)) && find (62).start == 8 * ticksPerStep, juce::String (find (62).length));
                check ("the others as they were", ! nolength::is (Note {}) && find (55).channel == 1 && nolength::is (find (60)));
                offline.undo();
                check ("one undo step", ! nolength::is (find (62)) && find (62).length == 3 * ticksPerStep, juce::String (find (62).length));
            }
            // nothing selected: every note of the channel (FL: raw/d5); the other channel's note stays
            {
                roll.setSelectionForSnapshot ({});
                roll.runAction ("pianoRoll.discardLengths");
                offline.dispatchPendingMessages();
                check ("none selected: all the channel's notes", nolength::is (find (60)) && nolength::is (find (62)) && nolength::is (find (64)));
                roll.setPixelsPerTickForTests (0.1);
                shoot (roll, roll.getLocalBounds(), "1-pills-after-discard");
            }
            // kept in a .lynx
            {
                const auto file = folder.getChildFile ("nolength.lynx");
                juce::String error;
                const auto saved = ProjectFile::save (offline.getSong(), file, error);
                const auto back = ProjectFile::load (file, error);
                int kept = 0;
                if (back)
                    for (const auto& n : back->patterns[0].notes)
                        kept += nolength::is (n) ? 1 : 0;
                check ("notes of no length kept in a .lynx", saved && back && kept == 4, juce::String (kept) + " " + error);
            }
        }

        // ---- 2-5 in the main window -------------------------------------------------------------------------------------
        AudioEngine offline (false);
        MainComponent main (offline, false);
        main.setSize (1600, 900);
        main.setVisible (true);
        main.setLayoutStyle (layoutstyle::Style::pattern);
        const auto bar = (std::int64_t) 4 * ppq;
        offline.editSong ([bar] (Song& s) {
            s = Song::makeDefault();
            s.mode = PlayMode::song;
            s.playlistRowHeight = polish::flRowHeightForZoom (5); // (Thief's: 26 px)
            s.channels.resize (2);
            s.patterns.resize (3);
            s.patterns[0].notes = { { 0, ppq, 0, 60 }, { ppq, ppq, 0, 62 } };
            s.patterns[1].notes = { { 0, ppq, 0, 67 }, { 2 * ppq, ppq, 0, 69 } };
            s.patterns[2].notes = { { 0, ppq, 1, 48 } };
            for (int t = 0; t < 16; ++t)
            {
                Clip c;
                c.pattern = t == 0 ? 0 : t == 1 ? 1 : 2, c.track = t, c.start = 0, c.length = bar;
                s.playlist.push_back (c);
            }
            s.mixer.resize (std::max<std::size_t> (s.mixer.size(), 3));
            s.mixer[1].effects = { makeEffectSlot (EffectKind::fruitySoftClipper) };
            s.mixer[1].effects[0].look = 1; // (a Master look's slot: written to FL as FL's own plugin)
            s.mixer[1].name = "Insert 1";
        });
        offline.dispatchPendingMessages();
        auto& playlist = main.getPlaylistForSnapshot();

        // 2. Show ghost notes
        {
            const auto rows = rowsOf (playlist.trackMenuForSnapshot (1));
            const auto at = indexOf (rows, tr ("Show ghost notes"));
            check ("track menu: Show ghost notes, ticked", at >= 0 && rows[(std::size_t) at].ticked, juce::String (at));
            check ("FL's place: after Unmute all clips and a line, a line after it", at >= 2 && rows[(std::size_t) at - 1].separator
                   && rows[(std::size_t) at - 2].text == tr ("Unmute all clips") && at + 1 < (int) rows.size() && rows[(std::size_t) at + 1].separator);
            const auto before = polish::clipGhostNotes (offline.getSong(), 0, 0).size();
            if (at >= 0 && rows[(std::size_t) at].action)
                rows[(std::size_t) at].action();
            offline.dispatchPendingMessages();
            const auto& s = offline.getSong();
            check ("off: the track's clips give no ghosts (FL: on each of its pattern clips)", before > 0 && s.playlist[1].ghostsHidden && ! s.playlist[0].ghostsHidden
                   && polish::clipGhostNotes (s, 0, 0).empty(), juce::String ((int) before));
            const auto again = rowsOf (playlist.trackMenuForSnapshot (1));
            const auto at2 = indexOf (again, tr ("Show ghost notes"));
            check ("the item shows it off", at2 >= 0 && ! again[(std::size_t) at2].ticked);
            if (shots.isNotEmpty())
                saveMenus (juce::StringArray { tr ("Track") }, std::vector<juce::PopupMenu> { playlist.trackMenuForSnapshot (2) }, shots + "-2-track-menu.png");
            const auto file = folder.getChildFile ("ghosts.lynx");
            juce::String error;
            const auto saved = ProjectFile::save (offline.getSong(), file, error);
            const auto back = ProjectFile::load (file, error);
            const auto hiddenOf = [] (const Song& song, int track) {
                return std::any_of (song.playlist.begin(), song.playlist.end(), [track] (const Clip& c) { return c.track == track && c.ghostsHidden; });
            };
            check ("kept in a .lynx", saved && back && hiddenOf (*back, 1) && ! hiddenOf (*back, 0), error);
            {
                flpexport::Options options;
                flpexport::Report report;
                const auto flp = flp::parseProject (flpexport::exportFlp (offline.getSong(), options, report));
                FlpImportOptions o;
                const auto again = importFlp (flp, o);
                check ("kept in an .flp (FL's clip record +0x24)", hiddenOf (again, 1) && ! hiddenOf (again, 0));
            }
            offline.undo();
            check ("one undo step", ! hiddenOf (offline.getSong(), 1));
        }

        // 3. Shift+5: the tracks zoom too
        {
            const auto gridH = playlist.gridAreaForSnapshot().getHeight();
            const auto expect = [gridH] (int span) { return juce::jmin (132, polish::flZoomForRowHeight ((gridH - 26) / span)); };
            playlist.selectClipsForSnapshot ({ 5 });
            playlist.zoomToSelectionForSnapshot();
            const auto oneRow = playlist.trackHeightForSnapshot (5);
            check ("one clip: FL's top level 132 (280 px rows at 100 %)", oneRow == polish::flRowHeightForZoom (expect (1)) && expect (1) == 132,
                   juce::String (oneRow) + " vs " + juce::String (polish::flRowHeightForZoom (expect (1))));
            const auto top = playlist.trackYForSnapshot (5) - playlist.gridAreaForSnapshot().getY();
            check ("the track centred", std::abs (top - (gridH - oneRow) / 2) <= 2, juce::String (top));
            shoot (playlist, playlist.getLocalBounds(), "3-shift5-one-clip");
            // clips on 3 tracks spanning 5 (the empty ones count)
            playlist.selectClipsForSnapshot ({ 2, 4, 6 });
            playlist.zoomToSelectionForSnapshot();
            const auto five = playlist.trackHeightForSnapshot (3);
            check ("a span of 5 tracks fits (FL's level, the empty tracks count)", five == polish::flRowHeightForZoom (expect (5))
                   && 5 * five <= gridH - 26, juce::String (five) + " vs " + juce::String (polish::flRowHeightForZoom (expect (5))));
            // 14 tracks
            std::vector<int> fourteen;
            for (int i = 1; i <= 14; ++i)
                fourteen.push_back (i);
            playlist.selectClipsForSnapshot (fourteen);
            playlist.zoomToSelectionForSnapshot();
            const auto fourteenRow = playlist.trackHeightForSnapshot (7);
            check ("14 tracks fit", fourteenRow == polish::flRowHeightForZoom (expect (14)), juce::String (fourteenRow) + " vs " + juce::String (polish::flRowHeightForZoom (expect (14))));
            shoot (playlist, playlist.getLocalBounds(), "3-shift5-14-tracks");
            playlist.selectClipsForSnapshot ({});
        }

        // 4. Target links
        {
            offline.editSong ([bar] (Song& s) {
                Automation a;
                a.name = "Crash reverb";
                a.target = { AutomationTargetKind::mixerVolume, 1, 0, 0 };
                a.points = { { 0, 0.2f }, { bar, 0.9f } };
                s.automations.push_back (a);
                cliplinks::link (s, 0, { AutomationTargetKind::channelVolume, 1, 0, 0 }, false);
                Clip c;
                c.kind = ClipKind::automation, c.automation = 0, c.track = 15, c.start = bar, c.length = bar;
                s.playlist.push_back (c);
            });
            offline.dispatchPendingMessages();
            openAutomationEditor (offline, 0);
            pump (offline, 50);
            auto state = targetLinksState (0);
            check ("the panel lists the clip's two targets", state.rows == 2 && state.selected == 0, juce::String (state.rows));
            if (auto* panel = targetLinksPanelOf (0); panel != nullptr && panel->getParentComponent() != nullptr)
            {
                auto& page = *panel->getParentComponent();
                shoot (page, page.getLocalBounds(), "4-target-links");
            }
            pressTargetLinksButton (0, 1, 1); // x on the second row
            offline.dispatchPendingMessages();
            pump (offline, 20);
            check ("Remove target link", targetLinksState (0).rows == 1 && cliplinks::drives (offline.getSong().automations[0], { AutomationTargetKind::mixerVolume, 1, 0, 0 }));
            offline.undo();
            pump (offline, 20);
            check ("its undo", targetLinksState (0).rows == 2);
            auto* modal = juce::ModalComponentManager::getInstance();
            const auto modalsBefore = modal->getNumModalComponents();
            pressTargetLinksButton (0, 0); // + : add mode
            check ("+ stays down (add mode)", targetLinksState (0).adding);
            // (rollup 0.1.33 step 19) outside test mode FL's "Add target links mode" notice opens, modal: CI runs the self-test so,
            // and the notice left open sat on top of the later checks' windows (the menu sweep's choosers): it is FL's, then OK
            pump (offline, 20);
            if (modal->getNumModalComponents() > modalsBefore)
            {
                auto* notice = dynamic_cast<juce::AlertWindow*> (modal->getModalComponent (0));
                check ("outside test mode: FL's notice \"Add target links mode\"", notice != nullptr && notice->getName() == tr ("Add target links mode"),
                       modal->getModalComponent (0) != nullptr ? modal->getModalComponent (0)->getName() : juce::String());
                if (modal->getModalComponent (0) != nullptr)
                    modal->getModalComponent (0)->exitModalState (1);
                pump (offline, 20);
            }

            pressTargetLinksButton (0, 4, 0);
            check ("Animate greyed while adding", ! targetLinksState (0).animating);
            pressTargetLinksButton (0, 0);
            check ("+ again ends it", ! targetLinksState (0).adding);
            const auto before = offline.currentTargetValue ({ AutomationTargetKind::mixerVolume, 1, 0, 0 });
            pressTargetLinksButton (0, 4, 0); // Animate
            check ("Animate moves the control", targetLinksState (0).animating);
            pump (offline, 600);
            const auto after = offline.currentTargetValue ({ AutomationTargetKind::mixerVolume, 1, 0, 0 });
#if JUCE_MAC
            if (targetLinksState (0).animating || std::abs (after - before) >= 1.0e-3f)
                macDiagDump ("tc-animate-LATE");
#endif
            check ("...and back", ! targetLinksState (0).animating && std::abs (after - before) < 1.0e-3f, juce::String (before) + " " + juce::String (after));
            check ("Locate: the Mixer on the target's insert", main.getMixerForSnapshot().getStripsForSnapshot().getSelectedTrack() == 1);
            pressTargetLinksButton (0, 6); // Select automation clips in the playlist
            check ("Select automation clips in the playlist", playlist.clipSelectionForTests() == std::vector<int> { (int) offline.getSong().playlist.size() - 1 });
            closeAutomationEditors();
        }

        // 5. a middle-click on a filled slot: FL's "Plugin name" box
        {
            main.selectTabForSnapshot (3);
            main.getMixerForSnapshot().selectTrack (1);
            pump (offline, 30);
            // (rollup 0.1.33 step 26) the box cancels itself on any keyboard focus change (FL's: a click elsewhere): the focus and
            // window messages the earlier sections queued are let through first (on macOS the pump turns the run loop only from
            // step 26 on, so they arrived here, while the box was open: step 26's first macOS run had "the slot's name" fail)
            pump (offline, 300);
            auto& panel = main.getMixerForSnapshot().getEffectsForSnapshot();
            const auto row = panel.slotBoundsForCheck (0);
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const auto at = row.getCentre().toFloat();
            const auto e = juce::MouseEvent (source, at, juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             &panel, &panel, now, at, now, 1, false);
            panel.mouseDown (e);
            panel.mouseUp (e);
            pump (offline, 30);
            auto* box = ui::InlineTypeInHolder::get().box.get();
            check ("middle-click: FL's Plugin name box", box != nullptr && box->getParentComponent() != nullptr);
            juce::TextEditor* editor = nullptr;
            if (box != nullptr)
                for (auto* c : box->getChildren())
                    if (auto* t = dynamic_cast<juce::TextEditor*> (c))
                        editor = t;
            check ("prefilled with the slot's name", editor != nullptr && editor->getText().isNotEmpty(), editor != nullptr ? editor->getText() : juce::String());
            if (box != nullptr && shots.isNotEmpty() && box->getParentComponent() != nullptr)
            {
                auto* host = box->getParentComponent();
                shoot (*host, box->getBounds().expanded (260, 60).constrainedWithin (host->getLocalBounds()), "5-plugin-name-box");
            }
            // (what the box was at Return: for the report when the name does not arrive)
            const auto stillOpen = box != nullptr && ui::InlineTypeInHolder::get().box.get() == box && ! box->isFinished();
            const auto* focused = juce::Component::getCurrentlyFocusedComponent();
            const auto focusName = focused == nullptr ? juce::String ("nothing")
                                   : focused == editor ? juce::String ("the box's editor")
                                                       : juce::String (typeid (*focused).name()) + " \"" + focused->getName() + "\"";
            if (editor != nullptr && editor->onReturnKey)
            {
                editor->setText ("1 My EQ", false);
                editor->onReturnKey();
            }
            // the answer comes from the message loop: wait for it (at most 2 s)
            const auto hasName = [&offline] {
                const auto& song = offline.getSong();
                return song.mixer.size() > 1 && ! song.mixer[1].effects.empty() && song.mixer[1].effects[0].title == "1 My EQ";
            };
            for (int k = 0; k < 100 && ! hasName(); ++k)
                pump (offline, 20);
            const auto& s = offline.getSong();
            const auto found = s.mixer.size() > 1 && ! s.mixer[1].effects.empty() ? juce::String (s.mixer[1].effects[0].title) : juce::String ("(no slot)");
#if JUCE_MAC
            const auto inTime = hasName();
            if (! inTime)
                macDiagDump ("tc-name-LATE");
            if (! inTime && macDiagFolder().isNotEmpty())
                juce::File (macDiagFolder()).getChildFile ("diag.txt").appendText ("the name after every source was served: \"" + juce::String (s.mixer[1].effects[0].title) + "\"\n");
#endif
            check ("the slot's name", hasName(),
                   "expected \"1 My EQ\", found \"" + found + "\"; at Return the box was " + (stillOpen ? "open" : "already closed (cancelled)")
                       + ", the keyboard focus on " + focusName + " (off screen: always nothing); the box now " + (ui::InlineTypeInHolder::get().box == nullptr ? "gone" : "still there"));
            check ("shown in the slot", quickpick::slotName (offline, s.mixer[1].effects[0]) == "1 My EQ");
            const auto file = folder.getChildFile ("slot.lynx");
            juce::String error;
            const auto saved = ProjectFile::save (s, file, error);
            const auto back = ProjectFile::load (file, error);
            check ("kept in a .lynx", saved && back && back->mixer.size() > 1 && ! back->mixer[1].effects.empty() && back->mixer[1].effects[0].title == "1 My EQ", error);
            flpexport::Options options;
            flpexport::Report report;
            const auto flp = flp::parseProject (flpexport::exportFlp (s, options, report));
            bool named = false;
            for (const auto& m : flp.mixer)
                for (const auto& slot : m.slots)
                    named = named || slot.name == "1 My EQ";
            check ("written as FL's slot name (0xCB)", named);
            offline.undo();
            pump (offline, 10);
            check ("one undo step", offline.getSong().mixer[1].effects[0].title.empty());

            // (rollup 0.1.33 step 26) the box answers later, from the message loop: a panel deleted before the answer arrives
            // is left alone (macOS CI: that answer wrote through the deleted panel's engine and ended the app)
            {
                const auto steps = offline.getHistoryPosition();
                auto gone = std::make_unique<EffectsPanel> (offline);
                gone->setTrack (1);
                gone->setBounds (0, 0, 300, 400);
                gone->renameSlotInPlace (0);
                auto* late = ui::InlineTypeInHolder::get().box.get();
                juce::TextEditor* lateEditor = nullptr;
                if (late != nullptr)
                    for (auto* c : late->getChildren())
                        if (auto* t = dynamic_cast<juce::TextEditor*> (c))
                            lateEditor = t;
                if (lateEditor != nullptr && lateEditor->onReturnKey)
                {
                    lateEditor->setText ("2 Late", false);
                    lateEditor->onReturnKey(); // (the answer is queued)
                }
                gone.reset(); // (the panel goes before the answer runs)
                pump (offline, 30);
                check ("a box answered after its panel was deleted changes nothing",
                       lateEditor != nullptr && offline.getHistoryPosition() == steps && offline.getSong().mixer[1].effects[0].title.empty()
                           && ui::InlineTypeInHolder::get().box == nullptr);
            }
        }
        {
            // (rollup 0.1.33 step 19) the check leaves no modal window for the self-test's later checks
            auto* modal = juce::ModalComponentManager::getInstance();
            for (int round = 0; round < 8 && modal->getNumModalComponents() > modalsAtStart; ++round)
            {
                if (auto* top = modal->getModalComponent (0))
                    top->exitModalState (0);
                pump (offline, 20);
            }
            check ("no modal window left behind", modal->getNumModalComponents() <= modalsAtStart, juce::String (modal->getNumModalComponents()));
        }
#if JUCE_MAC
        if (macDiagFolder().isNotEmpty() && juce::SystemStats::getEnvironmentVariable ("LYNX_MACDIAG_STOP", {}) == "tc")
        {
            juce::File (macDiagFolder()).getChildFile ("diag.txt").appendText ("flparity190tc=" + result + "\n");
            std::_Exit (0);
        }
#endif
        return result;
    }
