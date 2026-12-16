    // Round 190zp-c (0.1.35 UX part 4, sub-round C: keys, windows, accessibility, Touch keyboard, Mixer, Playlist / Piano
    // roll ledger). FL Studio 2026's Touch controller beyond LYNX's keyboard (C-touchKeyboard 1c6fde, evidence in
    // core/TouchPads.h) and its gesture rows named and run (C-touchKeyboard 5dbc8d), plus the other rows of this sub-round
    // (sections below). Included in the app class of Main.cpp; --round190zpctest <report> [<shot prefix>] and --selftest
    // "round190zpc". Opens no menu on screen and leaves no modal behind (CI runs it without LYNX_TEST_MODE). Shots (with a
    // prefix): <prefix>-<name>.png and @150.png.
    juce::String zpcShots;
    void zpcSnap (juce::Component& c, const juce::String& name)
    {
        if (zpcShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
            const juce::File file (zpcShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }
    // a menu drawn as a picture (shots of menus without opening them on screen)
    void zpcSnapMenu (const juce::PopupMenu& menu, const juce::String& name)
    {
        if (zpcShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            lynx::shot::scaleOverride() = scale;
            const auto im = columnMenuImage (menu);
            lynx::shot::scaleOverride() = 0.0f;
            const juce::File file (zpcShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (im.isValid())
                if (auto out = file.createOutputStream())
                    png.writeImageToStream (im, *out);
        }
    }

    juce::String round190zpcCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zpcShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        // a menu's item by its text (recursively), without its key column and accelerator mark
        const auto plain = [] (const juce::String& text) {
            auto t = text.upToFirstOccurrenceOf ("\t", false, false);
            const juce::String mark = juce::String::charToString ((juce::juce_wchar) 1);
            if (const auto at = t.indexOf (" (" + mark); at >= 0)
                t = t.substring (0, at);
            return t.removeCharacters (mark);
        };
        const auto find = [plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto run = [find] (const juce::PopupMenu& menu, const juce::String& text) {
            const auto* item = find (menu, text);
            if (item == nullptr || ! item->isEnabled)
                return false;
            if (item->action)
                item->action();
            return true;
        };
        const auto mouse = [] (juce::Component& c, juce::Point<float> at, bool right, bool shift, int finger = 0) {
            auto mods = juce::ModifierKeys (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier)
                            .withFlags (shift ? juce::ModifierKeys::shiftModifier : 0);
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            juce::ignoreUnused (finger);
            return juce::MouseEvent (source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), at,
                                     juce::Time::getCurrentTime(), 1, false);
        };

        // ---- C-touchKeyboard 1c6fde: FL's Touch pads, rows box, Key size, Keyboard height, Root note, presets (the window)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            engine.setSelectedChannel (0);
            auto panel = makeTouchKeyboardPanelForCheck (engine);
            auto& p = *panel;
            p.setSize (900, 300);
            touchActionForCheck (p, "reset");
            check ("1c6fde FL's defaults: keyboard shown, 1 row, Medium keys, root C5, pads 4 x 4",
                   touchActionForCheck (p, "isPads") == 0 && touchActionForCheck (p, "keyRows") == 1 && touchActionForCheck (p, "keySize") == 3
                       && touchActionForCheck (p, "root") == 60 && touchActionForCheck (p, "columns") == 4 && touchActionForCheck (p, "rows") == 4);
            // Key size: FL's Medium = 42 px white keys (capture tk-09 / tk-02), 5 steps
            const auto keysPart = touchPartForCheck (p, "keys");
            const auto medium = touchActionForCheck (p, "whiteKeys");
            check ("1c6fde Medium: white keys about 42 px wide, as FL 2026 draws them", keysPart != nullptr && std::abs (keysPart->getWidth() / juce::jmax (1, medium) - 42) <= 3,
                   juce::String (medium) + " keys in " + juce::String (keysPart != nullptr ? keysPart->getWidth() : 0));
            auto kbMenu = touchMenuForCheck (p, "keyboard");
            check ("1c6fde the menu: Root note, Key size (5 steps), no Keyboard height with one row",
                   find (kbMenu, tr ("Root note")) != nullptr && find (kbMenu, tr ("Key size")) != nullptr && find (kbMenu, tr ("Extra small")) != nullptr
                       && find (kbMenu, tr ("Extra large")) != nullptr && find (kbMenu, tr ("Keyboard height")) == nullptr);
            check ("1c6fde Root note lists C0 .. B7 (96 notes, C5 ticked)", find (kbMenu, "C0") != nullptr && find (kbMenu, "B7") != nullptr && find (kbMenu, "C8") == nullptr
                                                                              && find (kbMenu, "C5") != nullptr && find (kbMenu, "C5")->isTicked);
            zpcSnapMenu (kbMenu, "touch-keyboard-menu");
            run (kbMenu, tr ("Extra large"));
            const auto large = touchActionForCheck (p, "whiteKeys");
            check ("1c6fde Key size > Extra large: fewer, wider keys", touchActionForCheck (p, "keySize") == 5 && large < medium, juce::String (large));
            run (touchMenuForCheck (p, "keyboard"), tr ("Extra small"));
            check ("1c6fde Key size > Extra small: more, narrower keys", touchActionForCheck (p, "keySize") == 1 && touchActionForCheck (p, "whiteKeys") > medium);
            run (touchMenuForCheck (p, "keyboard"), tr ("Medium"));
            // Root note: the key picked plays C5 (FL: "this will transpose the keyboard"); right-click picks a root
            run (touchMenuForCheck (p, "keyboard"), "C6");
            check ("1c6fde Root note > C6", touchActionForCheck (p, "root") == 72);
            if (auto* keys = touchPartForCheck (p, "keys"))
            {
                // the key C6 (72) is shown when the keyboard starts low enough: play the first C shown and see what sounds
                const auto lowest = touchActionForCheck (p, "lowest");
                const auto ww = (float) keys->getWidth() / (float) juce::jmax (1, touchActionForCheck (p, "whiteKeys"));
                const juce::Point<float> at (ww * 14.5f, (float) keys->getHeight() * 0.8f); // (the C two octaves above the first)
                keys->mouseDown (mouse (*keys, at, false, false));
                const auto held = touchHeldForCheck (*keys);
                check ("1c6fde a key plays key + 60 - root (C6 root: one octave down)", held.size() == 1 && held[0] == lowest + 24 - 12,
                       held.empty() ? juce::String ("none") : juce::String (held[0]) + " for key " + juce::String (lowest));
                keys->mouseUp (mouse (*keys, at, false, false));
                check ("1c6fde released: nothing held", touchHeldForCheck (*keys).empty());
                keys->mouseDown (mouse (*keys, at, true, false));
                check ("1c6fde right-click on a key makes it the root (no note)", touchActionForCheck (p, "root") == lowest + 24 && touchHeldForCheck (*keys).empty(),
                       juce::String (touchActionForCheck (p, "root")));
                keys->mouseUp (mouse (*keys, at, true, false));
            }
            run (touchMenuForCheck (p, "keyboard"), "C5");
            zpcSnap (p, "touch-keyboard");
            // the rows box: two keyboards, the upper one goes on where the lower ends; Keyboard height then in the menu
            if (auto* rows = dynamic_cast<juce::Component*> (touchPartForCheck (p, "keyRows")))
                rows->keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            check ("1c6fde Number of rows = 2: two keyboards", touchActionForCheck (p, "keyRows") == 2 && touchPartForCheck (p, "keys2") != nullptr
                                                                    && touchPartForCheck (p, "keys2")->isVisible());
            check ("1c6fde the upper row starts an octave above the lower one (each row then moves on its own, as FL's)",
                   touchActionForCheck (p, "lowest", 1) == touchActionForCheck (p, "lowest", 0) + 12,
                   juce::String (touchActionForCheck (p, "lowest", 0)) + " / " + juce::String (touchActionForCheck (p, "lowest", 1)));
            if (auto* upper = touchPartForCheck (p, "keys2"))
                upper->mouseDown (mouse (*upper, { 5.0f, 5.0f }, true, false));
            check ("1c6fde touching the upper row makes it the menu's keyboard", touchActionForCheck (p, "currentRow") == 1);
            kbMenu = touchMenuForCheck (p, "keyboard");
            check ("1c6fde with 2 rows the menu has Keyboard height > Full / Half / Quarter",
                   find (kbMenu, tr ("Keyboard height")) != nullptr && find (kbMenu, tr ("Full")) != nullptr && find (kbMenu, tr ("Half")) != nullptr
                       && find (kbMenu, tr ("Quarter")) != nullptr);
            const auto upperBefore = touchPartForCheck (p, "keys2")->getHeight();
            run (kbMenu, tr ("Half"));
            check ("1c6fde Keyboard height > Half: the upper row gets half the room", touchActionForCheck (p, "keyHeight", 1) == 2
                                                                                        && touchPartForCheck (p, "keys2")->getHeight() < upperBefore,
                   juce::String (touchPartForCheck (p, "keys2")->getHeight()) + " < " + juce::String (upperBefore));
            zpcSnapMenu (kbMenu, "touch-keyboard-menu-2rows");
            zpcSnap (p, "touch-keyboard-2rows");
            run (touchMenuForCheck (p, "keyboard"), tr ("Full"));
            touchSetForCheck ("keyRows", 1);
            touchActionForCheck (p, "pads", 0);

            // Touch pads: 4 x 4 of the middle pads (G#4 .. B5), bottom-left the lowest
            touchActionForCheck (p, "pads", 1);
            auto* pads = touchPartForCheck (p, "pads");
            check ("1c6fde Show pads: the pads grid, the title says Touch pads", touchActionForCheck (p, "isPads") == 1 && pads != nullptr && pads->isVisible());
            check ("1c6fde 4 x 4: bottom-left G#4 (56), top-right B5 (71)", touchActionForCheck (p, "padNote", 0, 0) == 56 && touchActionForCheck (p, "padNote", 3, 3) == 71);
            if (pads != nullptr)
            {
                const juce::Point<float> bottomLeft (30.0f, (float) pads->getHeight() - 30.0f);
                pads->mouseDown (mouse (*pads, bottomLeft, false, false));
                const auto held = touchHeldForCheck (*pads);
                check ("1c6fde a touch on the bottom-left pad plays G#4", held.size() == 1 && held[0] == 56, held.empty() ? juce::String ("none") : juce::String (held[0]));
                pads->mouseUp (mouse (*pads, bottomLeft, false, false));
                check ("1c6fde released: nothing held", touchHeldForCheck (*pads).empty());
            }
            check ("1c6fde FL's velocity curve: top soft, bottom full, off = FL's 100", touchpads::velocity (0.0f, 100.0f, true) == 0.0f
                                                                                       && touchpads::velocity (100.0f, 100.0f, true) > 0.99f
                                                                                       && std::abs (touchpads::velocity (0.0f, 100.0f, false) - 100.0f / 128.0f) < 0.01f);
            zpcSnap (p, "touch-pads");
            // grid size: columns 2..16 x rows 1..8, the middle of 128
            if (auto* cols = touchPartForCheck (p, "padColumns"))
                for (int i = 0; i < 20; ++i)
                    cols->keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            if (auto* rws = touchPartForCheck (p, "padRows"))
                for (int i = 0; i < 20; ++i)
                    rws->keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            check ("1c6fde the grid stops at 16 x 8 = all 128 notes", touchActionForCheck (p, "columns") == 16 && touchActionForCheck (p, "rows") == 8
                                                                         && touchActionForCheck (p, "padNote", 0, 0) == 0 && touchActionForCheck (p, "padNote", 7, 15) == 127);
            zpcSnap (p, "touch-pads-16x8");
            touchSetForCheck ("columns", 4);
            touchSetForCheck ("rows", 4);
            touchActionForCheck (p, "pads", 1);
            // edit mode: a click selects, Shift+click adds; the menu acts on the selection
            auto padMenu = touchMenuForCheck (p, "pads");
            check ("1c6fde the pad menu without a selection: Assign note / Half height row / Half width column greyed",
                   find (padMenu, tr ("Assign note")) != nullptr && ! find (padMenu, tr ("Half height row"))->isEnabled
                       && ! find (padMenu, tr ("Half width column"))->isEnabled);
            touchActionForCheck (p, "edit", 1);
            if (pads != nullptr)
            {
                pads->mouseDown (mouse (*pads, { 30.0f, (float) pads->getHeight() - 30.0f }, false, false));
                pads->mouseUp (mouse (*pads, { 30.0f, (float) pads->getHeight() - 30.0f }, false, false));
                check ("1c6fde edit mode: a click selects the pad and plays nothing", touchActionForCheck (p, "selected") == 1 && touchHeldForCheck (*pads).empty());
                pads->mouseDown (mouse (*pads, { (float) pads->getWidth() - 30.0f, 30.0f }, false, true));
                check ("1c6fde Shift+click adds a pad", touchActionForCheck (p, "selected") == 2);
            }
            touchActionForCheck (p, "select", 0, 0);
            padMenu = touchMenuForCheck (p, "pads");
            run (padMenu, "C5");
            check ("1c6fde Assign note > C5: the pad plays C5 now", touchActionForCheck (p, "padNote", 0, 0) == 60);
            run (touchMenuForCheck (p, "pads"), tr ("Half height row"));
            check ("1c6fde Half height row: the selected pad's row is half", touchActionForCheck (p, "rowDiv", 0) == 2);
            run (touchMenuForCheck (p, "pads"), tr ("Half width column"));
            check ("1c6fde Half width column: the selected pad's column is half", touchActionForCheck (p, "colDiv", 0) == 2);
            check ("1c6fde ticked in the menu", find (touchMenuForCheck (p, "pads"), tr ("Half height row"))->isTicked);
            check ("1c6fde Pad color is enabled with a selection", touchPartForCheck (p, "colour") != nullptr && touchPartForCheck (p, "colour")->isEnabled());
            zpcSnapMenu (touchMenuForCheck (p, "pads"), "touch-pads-menu");
            touchSetForCheck ("colour", 0, 0);
            zpcSnap (p, "touch-pads-edited");
            // presets: Save preset as... then the list
            touchActionForCheck (p, "savePreset");
            const auto presets = touchMenuForCheck (p, "preset");
            check ("1c6fde Save preset as... keeps it in the list, ticked", find (presets, tr ("Save preset as...")) != nullptr && find (presets, "Check preset") != nullptr
                                                                                 && find (presets, "Check preset")->isTicked && touchActionForCheck (p, "presetIsCheck") == 1);
            run (touchMenuForCheck (p, "pads"), tr ("Half height row"));
            run (touchMenuForCheck (p, "preset"), "Check preset");
            check ("1c6fde loading the preset brings its layout back", touchActionForCheck (p, "rowDiv", 0) == 2 && touchActionForCheck (p, "padNote", 0, 0) == 60);
            platform::settingsFile ("Touch presets").getChildFile ("Check preset.json").deleteFile();
            check ("1c6fde kept per user, not in the project", platform::settingsFile ("touch-controller.json").existsAsFile());
            touchActionForCheck (p, "edit", 0);
            touchActionForCheck (p, "reset");
            touchActionForCheck (p, "pads", 0);
        }

        // ---- C-touchKeyboard 5dbc8d: the window's gesture rows named and run (audit gestures.tsv, 15 rows)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            engine.setSelectedChannel (0);
            auto keyMenu = touchKeyMenuForCheck (engine);
            check ("5dbc8d key menu: \"Project key\", \"Major\", \"Minor\", \"Other scales\", \"No key\"",
                   find (keyMenu, tr ("Major")) != nullptr && find (keyMenu, tr ("Minor")) != nullptr && find (keyMenu, tr ("Other scales")) != nullptr
                       && find (keyMenu, tr ("No key")) != nullptr);
            bool header = false;
            for (juce::PopupMenu::MenuItemIterator it (keyMenu, false); it.next();)
                header = header || (it.getItem().isSectionHeader && it.getItem().text == tr ("Project key"));
            check ("5dbc8d \"Project key\" heads the menu", header);
            run (keyMenu, "A"); // Major › A (the first A found: Major's)
            check ("5dbc8d Major > A sets the project key", projectkey::get (engine.getSong()).has_value());
            run (touchKeyMenuForCheck (engine), tr ("No key"));
            check ("5dbc8d No key clears it", ! projectkey::get (engine.getSong()).has_value());
            engine.editSong ([] (Song& s) { projectkey::set (s, projectkey::Key { 0, projectkey::commonFirst()[0] }); });
            auto panel = makeTouchKeyboardPanelForCheck (engine);
            panel->setSize (900, 300);
            auto chord = touchMenuForCheck (*panel, "chord:0");
            check ("5dbc8d chord pad menu: \"Edit chord\", \"Root\", \"Chord type\", \"Add a pad\", \"Remove this pad\", \"Back to the key's chords\", \"The song's chords (Chord lane)\"",
                   find (chord, tr ("Root")) != nullptr && find (chord, tr ("Chord type")) != nullptr && find (chord, tr ("Add a pad")) != nullptr
                       && find (chord, tr ("Remove this pad")) != nullptr && find (chord, tr ("Back to the key's chords")) != nullptr
                       && find (chord, tr ("The song's chords (Chord lane)")) != nullptr);
            bool editHeader = false;
            for (juce::PopupMenu::MenuItemIterator it (chord, false); it.next();)
                editHeader = editHeader || (it.getItem().isSectionHeader && it.getItem().text == tr ("Edit chord"));
            check ("5dbc8d \"Edit chord\" heads the pad's items", editHeader);
            if (auto* box = dynamic_cast<juce::ComboBox*> (touchPartForCheck (*panel, "chordSet")))
                check ("5dbc8d chord set box: \"The key's chords\" / \"Project chord set\" (greyed without a set)",
                       box->getItemText (0) == tr ("The key's chords") && box->getItemText (1) == tr ("Project chord set") && ! box->isItemEnabled (2));
            else
                check ("5dbc8d chord set box", false);
            touchSetForCheck ("keyRows", 1);
        }

        // ---- K-layoutPattern 3ef80d: tool windows reopen where they were, per project and per layout style
        {
            const auto settle = [] (int ms) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                   #if JUCE_LINUX || JUCE_WINDOWS
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                   #elif JUCE_MAC
                    for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
                   #endif
                    juce::Thread::sleep (2);
                }
            };
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            const auto before = toolWindowReopener();
            setToolWindowReopener ([&engine] (const juce::String& kind, bool queryOnly) {
                if (kind != "touch-keyboard")
                    return false;
                if (! queryOnly && ! isTouchKeyboardOpen())
                    toggleTouchKeyboard (engine);
                return true;
            });
            const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190zpc-views");
            scratch.createDirectory();
            const auto songA = scratch.getChildFile ("A.lynx"), songB = scratch.getChildFile ("B.lynx");
            if (isTouchKeyboardOpen())
                toggleTouchKeyboard (engine);
            settle (40);
            toolWindowsProjectOpened (songB, 0);
            toolWindowsRemember (songB, 0); // (B was left with no tool window open)
            toolWindowsProjectOpened (songA, 0);
            toggleTouchKeyboard (engine);
            settle (60);
            juce::Rectangle<int> placeA;
            if (auto* w = findToolWindow ("touch-keyboard"))
            {
                const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (w->getBounds());
                const auto area = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1920, 1080);
                w->setBounds (area.getX() + 41, area.getY() + 90, juce::jmin (w->getWidth() + 30, area.getWidth() - 80), w->getHeight());
                placeA = w->getBounds();
            }
            toolWindowsRemember (songA, 0); // (project A goes away with the Touch keyboard open there)
            const auto stateA = toolWindowsState();
            check ("3ef80d the state names the open Touch keyboard and its place", stateA["open"].getArray() != nullptr
                                                                                    && stateA["open"].getArray()->contains ("touch-keyboard")
                                                                                    && stateA["places"]["touch-keyboard"].getArray() != nullptr);
            toolWindowsProjectOpened (songB, 0); // B was left without it: it closes (FL opens a project with its own windows)
            settle (60);
            check ("3ef80d project B, left without it, closes it", ! isTouchKeyboardOpen());
            toolWindowsProjectOpened (songA, 0);
            settle (60);
            auto* back = findToolWindow ("touch-keyboard");
            check ("3ef80d project A again: the Touch keyboard reopens at A's place", back != nullptr && std::abs (back->getX() - placeA.getX()) <= 1
                                                                                       && std::abs (back->getY() - placeA.getY()) <= 1,
                   back != nullptr ? back->getBounds().toString() + " vs " + placeA.toString() : juce::String ("closed"));
            // per layout style: style 2 has no windows of its own yet (nothing opens or closes); its own state then holds
            toolWindowsStyleChanged (0, 2);
            settle (40);
            check ("3ef80d a style never seen with the project keeps what is open", isTouchKeyboardOpen());
            toggleTouchKeyboard (engine); // (closed in style 2)
            settle (40);
            toolWindowsStyleChanged (2, 0);
            settle (60);
            check ("3ef80d back to style 0: its open Touch keyboard comes back", isTouchKeyboardOpen());
            toolWindowsStyleChanged (0, 2);
            settle (60);
            check ("3ef80d style 2 again: closed, as it was left there", ! isTouchKeyboardOpen());
            check ("3ef80d kept in project-views.json per project and style (not in the .lynx)",
                   projectviews::get (songA, "toolWindows.0").getDynamicObject() != nullptr && projectviews::get (songA, "toolWindows.2").getDynamicObject() != nullptr);
            toolWindowsStyleChanged (2, 0);
            settle (40);
            if (isTouchKeyboardOpen())
                toggleTouchKeyboard (engine);
            settle (40);
            toolWindowsProjectOpened ({}, 0);
            setToolWindowReopener (before);
            forgetToolWindowPlace ("touch-keyboard");
            scratch.deleteRecursively();
        }

        // ---- C-mixer f869ab: the Mixer's selection and scroll per project, per user
        {
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            while (song.mixer.size() < 40)
                song.mixer.push_back (MixerTrack {});
            engine.setSong (song);
            MixerComponent mixer (engine);
            mixer.setSize (900, 520);
            mixer.selectTracks ({ 7, 8, 9 }, 8);
            mixer.scrollForCheck ({ 260, 0 });
            const auto state = mixer.viewState();
            MixerComponent other (engine);
            other.setSize (900, 520);
            check ("f869ab the view state restores", other.restoreViewState (state));
            check ("f869ab the selected insert and the selection come back", other.getSelectedTrack() == 8
                                                                                && other.getStripsForSnapshot().getSelection().size() == 3,
                   juce::String (other.getSelectedTrack()));
            check ("f869ab the scroll comes back", other.scrollForCheck().getX() == mixer.scrollForCheck().getX(),
                   juce::String (other.scrollForCheck().getX()) + " vs " + juce::String (mixer.scrollForCheck().getX()));
            juce::DynamicObject::Ptr bad (new juce::DynamicObject());
            bad->setProperty ("selected", 900);
            check ("f869ab a state from a bigger project is ignored", ! other.restoreViewState (juce::var (bad.get())));
            // fdec81 (part): FL's Mixer › View › "Track inspector on left side" (capture mv-toggled-inspectorleft.png)
            auto* fxView = other.getEffectsForSnapshot().findParentComponentOfClass<juce::Viewport>();
            const auto rightX = fxView != nullptr ? fxView->getX() : -1;
            MixerComponent::inspectorLeft = true;
            other.resized();
            const auto leftX = fxView != nullptr ? fxView->getX() : -1;
            check ("fdec81 Track inspector on left side: the effects panel moves to the strips' left", rightX > 0 && leftX == 0,
                   juce::String (rightX) + " -> " + juce::String (leftX));
            zpcSnap (other, "mixer-inspector-left");
            MixerComponent::inspectorLeft = false;
            other.resized();
            juce::String title;
            const auto stripMenu = other.getStripsForSnapshot().menuForPalette (title);
            check ("fdec81 the item is in the Mixer menu's View", find (stripMenu, tr ("Track inspector on left side")) != nullptr);
        }

        // ---- K-a11yKeyboard 8571de (extended): the selected track's header menu, the ruler's menu and the Mixer slot's menu
        // reach the command palette (no mouse needed)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            PlaylistComponent playlist (engine);
            playlist.setSize (1000, 500);
            playlist.selectTracksForSnapshot ({ 2 });
            std::vector<std::pair<juce::String, juce::PopupMenu>> more;
            playlist.moreContextMenusForPalette (more);
            const auto has = [&more] (const juce::String& title) {
                for (const auto& [t, m] : more)
                    if (t == title && m.getNumItems() > 0)
                        return true;
                return false;
            };
            check ("8571de the Playlist gives the selected track's menu (Track 3) and the Ruler's menu to the palette", has (tr ("Track {0}", { juce::String (3) })) && has (tr ("Ruler")),
                   juce::String ((int) more.size()));
            MixerComponent mixer (engine);
            mixer.setSize (900, 520);
            mixer.selectTrack (1);
            engine.editSong ([] (Song& song) {
                if (song.mixer.size() > 1)
                    song.mixer[1].effects.push_back (EffectSlot {});
            });
            mixer.selectSlot (0);
            std::vector<std::pair<juce::String, juce::PopupMenu>> slots;
            mixer.moreContextMenusForPalette (slots);
            check ("8571de the Mixer gives the selected slot's menu to the palette", ! slots.empty() && slots.front().first == tr ("Slot {0}", { juce::String (1) })
                                                                                         && slots.front().second.getNumItems() > 0);
        }

        // ---- K-a11yScreenReader d5a8e4: the Piano roll's notes and the Mixer's effect slots for a screen reader
        {
            const auto settle = [] (int ms) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                   #if JUCE_LINUX || JUCE_WINDOWS
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                   #elif JUCE_MAC
                    for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
                   #endif
                    juce::Thread::sleep (2);
                }
            };
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            if (song.patterns.empty())
                song.patterns.emplace_back();
            song.currentPattern = 0;
            for (int i = 0; i < 4; ++i)
            {
                Note n;
                n.start = i * ppq;
                n.key = 60 + i * 2;
                n.channel = 0;
                song.patterns[0].notes.push_back (n);
            }
            if (song.mixer.size() > 1)
            {
                song.mixer[1].effects.push_back (EffectSlot {});
                song.mixer[1].effects.push_back (EffectSlot {});
                song.mixer[1].effects[1].enabled = false;
            }
            engine.setSong (song);
            engine.setSelectedChannel (0);
            juce::Component holder;
            holder.setSize (1000, 560);
            PianoRollComponent roll (engine);
            roll.setBounds (0, 0, 1000, 300);
            MixerComponent mixer (engine);
            mixer.setBounds (0, 300, 1000, 260);
            holder.addAndMakeVisible (roll);
            holder.addAndMakeVisible (mixer);
            holder.addToDesktop (juce::ComponentPeer::windowIsTemporary);
            holder.setVisible (true);
            roll.runAction ("pianoRoll.zoomAll"); // (the four notes in view)
            settle (60);
            if (auto* handler = roll.getAccessibilityHandler())
            {
                roll.resized(); // (the stand-ins take the notes' places in the zoomed view)
                std::vector<a11y::Node> nodes;
                a11y::walk (*handler, nodes);
                int notes = 0;
                juce::String first, value;
                for (const auto& n : nodes)
                    if (n.role == juce::AccessibilityRole::listItem && notes++ == 0)
                    {
                        first = n.title;
                        value = n.value;
                    }
                check ("d5a8e4 the Piano roll's notes are list items named by their key, with place / length / velocity",
                       notes == 4 && first.isNotEmpty() && roll.a11yNoteCountForCheck() == 4 && value.contains (tr ("bar {0} beat {1}, {2} steps, velocity {3} %", { "1", "1", "1", "78" })),
                       juce::String (notes) + " of " + juce::String (roll.a11yNoteCountForCheck()) + " " + first + " | " + value);
                for (auto* child : handler->getChildren())
                    if (child != nullptr && child->getRole() == juce::AccessibilityRole::listItem && child->getTitle() == first)
                    {
                        child->getActions().invoke (juce::AccessibilityActionType::press);
                        break;
                    }
                check ("d5a8e4 a reader's press selects the note", roll.selectionForTests().size() == 1, juce::String ((int) roll.selectionForTests().size()));
            }
            else
                check ("d5a8e4 the Piano roll has a handler", false);
            mixer.selectTrack (1);
            settle (20);
            if (auto* handler = mixer.getEffectsForSnapshot().getAccessibilityHandler())
            {
                std::vector<a11y::Node> nodes;
                a11y::walk (*handler, nodes);
                int slotsSeen = 0, toggles = 0;
                juce::StringArray values;
                for (const auto& n : nodes)
                    if (n.role == juce::AccessibilityRole::listItem)
                    {
                        ++slotsSeen;
                        toggles += n.toggle ? 1 : 0;
                        values.add (n.value);
                    }
                check ("d5a8e4 the effect slots are list items with On / Off / Empty and a toggle", slotsSeen >= 2 && toggles == slotsSeen && values.contains (tr ("Off"))
                                                                                                        && values.contains (tr ("Empty")),
                       juce::String (slotsSeen) + " " + values.joinIntoString ("|"));
                for (auto* child : handler->getChildren())
                    if (child != nullptr && child->getRole() == juce::AccessibilityRole::listItem && child->getValueInterface() != nullptr
                        && child->getValueInterface()->getCurrentValueAsString() == tr ("Off"))
                    {
                        child->getActions().invoke (juce::AccessibilityActionType::toggle);
                        break;
                    }
                check ("d5a8e4 a reader's toggle switches the slot on", engine.getSong().mixer[1].effects[1].enabled);
            }
            else
                check ("d5a8e4 the effect slots have a handler", false);
            holder.removeFromDesktop();
        }

        // ---- K-consistency ea7f32 / C-hintBar c40e3f / K-docs 7d9424: the Piano roll's keys are key-map actions; its menus
        // and the ghost notes help show the current keys (a remap moves them)
        {
            const keys::KeyMap map (oskeys::Platform::flReference());
            const auto chordOf = [&map] (const char* id) { const auto& c = map.chordsFor (id); return c.empty() ? keys::Chord {} : c.front(); };
            check ("ea7f32 FL's keys are in the key map: Del, Ctrl+G, Ctrl+L, Ctrl+Shift+Left / Right, Alt+V, Ctrl+Alt+V, Ctrl+Alt+Home",
                   map.find (chordOf ("pianoRoll.delete"), keys::Context::pianoRoll, false) == "pianoRoll.delete"
                       && map.find (chordOf ("pianoRoll.glue"), keys::Context::pianoRoll, false) == "pianoRoll.glue"
                       && map.find (chordOf ("pianoRoll.legato"), keys::Context::pianoRoll, false) == "pianoRoll.legato"
                       && map.find (chordOf ("pianoRoll.rotateLeft"), keys::Context::pianoRoll, false) == "pianoRoll.rotateLeft"
                       && map.find (chordOf ("pianoRoll.rotateRight"), keys::Context::pianoRoll, false) == "pianoRoll.rotateRight"
                       && map.find (chordOf ("pianoRoll.ghostNotes"), keys::Context::pianoRoll, false) == "pianoRoll.ghostNotes"
                       && map.find (chordOf ("pianoRoll.ghostEditable"), keys::Context::pianoRoll, false) == "pianoRoll.ghostEditable"
                       && map.find (chordOf ("pianoRoll.resizeFromLeft"), keys::Context::pianoRoll, false) == "pianoRoll.resizeFromLeft");
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            PianoRollComponent roll (engine);
            roll.setSize (900, 400);
            const auto before = PianoRollComponent::shortcutText;
            PianoRollComponent::shortcutText = [] (const std::string& id) { return id == "pianoRoll.glue" ? juce::String ("\tJ") : juce::String(); };
            bool joinShowsRemap = false;
            const auto more = roll.moreMenuForSnapshot();
            for (juce::PopupMenu::MenuItemIterator it (more, true); it.next();)
                if (it.getItem().text.startsWith (tr ("Join touching notes")) || it.getItem().text.startsWith (tr ("Glue notes"))
                    || it.getItem().text.startsWith (trc ("@piano roll tools: Glue")))
                    joinShowsRemap = joinShowsRemap || it.getItem().text.endsWith ("\tJ");
            PianoRollComponent::shortcutText = before;
            check ("c40e3f the Piano roll's menus take Join's key from the map (a remap shows)", joinShowsRemap);
            roll.refreshGhostKeys ([] (const std::string& id) { return id == "pianoRoll.ghostNotes" ? juce::String ("Shift+G") : juce::String ("Ctrl+Shift+G"); });
            check ("7d9424 the ghost notes help names the current keys", roll.ghostTipForCheck().contains ("Shift+G") && roll.ghostTipForCheck().contains ("Ctrl+Shift+G")
                                                                         && ! roll.ghostTipForCheck().contains ("Alt+V"),
                   roll.ghostTipForCheck());
            check ("ea7f32 Ctrl+G joins touching notes through the key map action", roll.runAction ("pianoRoll.glue"));
            check ("ea7f32 Alt+V's action toggles the ghost notes", roll.runAction ("pianoRoll.ghostNotes"));
        }

        // ---- K-feedback 0ec299: the effect slots mark where a dragged effect / preset lands and what the drop does
        {
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            if (song.mixer.size() > 1)
                song.mixer[1].effects.push_back (EffectSlot {});
            engine.setSong (song);
            MixerComponent mixer (engine);
            mixer.setSize (1000, 600);
            mixer.selectTrack (1);
            auto& fx = mixer.getEffectsForSnapshot();
            const auto filled = fx.slotBoundsForCheck (0), empty = fx.slotBoundsForCheck (3);
            fx.markDrop (filled.getCentre());
            check ("0ec299 over a filled slot: outlined, \"Replace\"", fx.dropMarkForCheck() == 0 && fx.dropMarkTextForCheck() == tr ("Replace"), fx.dropMarkTextForCheck());
            zpcSnap (fx, "fx-drop-replace");
            fx.markDrop (empty.getCentre());
            check ("0ec299 over an empty slot: \"Add here\"", fx.dropMarkForCheck() == 3 && fx.dropMarkTextForCheck() == tr ("Add here"), fx.dropMarkTextForCheck());
            fx.markDrop (juce::Point<int> (2, fx.getHeight() - 2));
            check ("0ec299 elsewhere: the list, \"First free slot\"", fx.dropMarkForCheck() == -1 && fx.dropMarkTextForCheck() == tr ("First free slot"));
            fx.markDrop (std::nullopt);
            check ("0ec299 the mark goes when the drag leaves", fx.dropMarkForCheck() == -2);
        }

        // ---- C-palette 3a8b63: Custom actions (a named list of palette actions run in order; a key-map action each)
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1400, 860);
            if (isTouchKeyboardOpen())
                toggleTouchKeyboard (engine);
            main->customActionForCheck (0, "Keys on", { "view.touchKeyboard", "custom.1" });
            const auto items = main->paletteItemsForCheck();
            bool listed = false, editor = false;
            for (const auto& item : items)
            {
                listed = listed || (item.entry.id == "custom.1" && juce::String::fromUTF8 (item.entry.text.c_str()) == tr ("Custom: {0}", { "Keys on" }));
                editor = editor || item.entry.id == "customui:edit";
            }
            check ("3a8b63 the palette lists the custom action by its name and \"Custom actions...\"", listed && editor);
            check ("3a8b63 a custom action never holds another (that step is refused when added) and runs the rest", main->runCustomAction (0) && isTouchKeyboardOpen());
            if (isTouchKeyboardOpen())
                toggleTouchKeyboard (engine);
            main->customActionForCheck (0, "Keys on", { "view.touchKeyboard" });
            check ("3a8b63 running it runs its steps (the key-map action custom.1)", main->resolvePaletteEntry ("custom.1").run != nullptr && main->resolvePaletteEntry ("custom.1").run() && isTouchKeyboardOpen());
            if (isTouchKeyboardOpen())
                toggleTouchKeyboard (engine);
            const keys::KeyMap map;
            check ("3a8b63 nine slots in the key map, no keys until one is bound (Manage shortcuts lists them)",
                   keys::findAction ("custom.1") != nullptr && keys::findAction ("custom.9") != nullptr && map.chordsFor ("custom.1").empty());
            auto panel = main->makeCustomActionsPanel();
            check ("3a8b63 the Custom actions window opens", panel != nullptr && panel->getWidth() > 0);
            if (panel != nullptr)
                zpcSnap (*panel, "custom-actions");
            main->customActionForCheck (0, {}, {});
            platform::settingsFile ("custom-actions.json").deleteFile();
        }

        // ---- C-pluginMonitor fb5edd / c01379: the rows' actions (Freeze channel added) and the window's gestures run:
        // open, sort by a header, filter (the empty table's text), Up / Down, the dropout line
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto panel = makePluginMonitorPanel (engine);
            panel->setSize (760, 420);
            const auto text = pluginMonitorTextForCheck (*panel);
            check ("c01379 open: the table has its header and rows", text.upToFirstOccurrenceOf ("\n", false, false).isNotEmpty() && text.containsChar ('\n'));
            const auto sorted = pluginMonitorSortForCheck (*panel, 0);
            const auto sortedPeak = pluginMonitorSortForCheck (*panel, 4);
            check ("c01379 a header click sorts by that column", sorted >= 0 && sortedPeak >= 0 && sorted != sortedPeak,
                   juce::String (sorted) + " / " + juce::String (sortedPeak));
            check ("c01379 a filter with no match says so", pluginMonitorEmptyTextForCheck (*panel, "zzzz-no-such-plugin", false).isNotEmpty());
            pluginMonitorEmptyTextForCheck (*panel, {}, false); // (Find cleared, every source listed: the rows for the keys and menus below)
            pluginMonitorKeyForCheck (*panel, juce::KeyPress (juce::KeyPress::homeKey));
            const auto first = pluginMonitorKeyForCheck (*panel, {});
            pluginMonitorKeyForCheck (*panel, juce::KeyPress (juce::KeyPress::downKey));
            check ("c01379 Home then Down move the selected row", first == 0 && pluginMonitorKeyForCheck (*panel, {}) == 1);
            check ("c01379 the dropout line is empty before any dropout", describeDropouts (engine).isEmpty());
            bool freezeFound = false, openFound = false;
            for (int row = 0; row < 8; ++row)
            {
                const auto menu = pluginMonitorRowMenuForCheck (*panel, row);
                if (const auto* f = find (menu, trc ("@channel: Freeze")))
                    freezeFound = freezeFound || f->isEnabled;
                openFound = openFound || find (menu, tr ("Open")) != nullptr;
            }
            check ("fb5edd a row's menu: Open, Bypass, Show in Mixer and Freeze (an instrument row)", openFound && freezeFound);
            const auto menu0 = pluginMonitorRowMenuForCheck (*panel, 0);
            check ("c01379 the row menu's \"Copy table\", \"Copy row\", \"Bypass\", \"Show in Mixer\"",
                   find (menu0, tr ("Copy table")) != nullptr && find (menu0, tr ("Copy row")) != nullptr && find (menu0, tr ("Bypass")) != nullptr
                       && find (menu0, tr ("Show in Mixer")) != nullptr);
        }

        // ---- C-patterns 6d1565: FL's Picker panel › Tools › Select unused › Patterns / Audio / Automations (FL main form DFM:
        // EEPickerSelectUnused{Patterns,AudioClips,Automations}Menu)
        {
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            ChannelDef audio;
            audio.name = "Unused take";
            audio.instrument = InstrumentKind::audioClip;
            song.channels.push_back (audio);
            Automation lone;
            lone.name = "Lone envelope";
            song.automations.push_back (lone);
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            PatternPicker picker (engine, playlist);
            picker.setSize (150, 500);
            auto menu = picker.pickerMenu();
            const auto audioItem = tr ("Audio ({0})", { "1" }), autoItem = tr ("Automations ({0})", { "1" });
            check ("6d1565 Select unused has Patterns, Audio and Automations", find (menu, audioItem) != nullptr && find (menu, autoItem) != nullptr,
                   audioItem + " / " + autoItem);
            run (menu, audioItem);
            check ("6d1565 Select unused › Audio: the audio view, the unused audio clip channel selected",
                   picker.getView() == 1 && picker.pickedOtherForCheck() == std::vector<int> { (int) engine.getSong().channels.size() - 1 });
            run (picker.pickerMenu(), autoItem);
            check ("6d1565 Select unused › Automations: the automation view, the clip nothing places selected",
                   picker.getView() == 2 && picker.pickedOtherForCheck() == std::vector<int> { (int) engine.getSong().automations.size() - 1 });
            zpcSnap (picker, "picker-unused-automations");
            picker.setView (0);
            check ("6d1565 another view clears it", picker.pickedOtherForCheck().empty());
            // Shift+wheel over a pattern moves it (FL: "otherwise use Shift+mouse wheel")
            engine.editSong ([] (Song& s) {
                while (s.patterns.size() < 2)
                    s.patterns.emplace_back();
                s.patterns[0].name = "First";
                s.patterns[1].name = "Second";
                for (auto& p : s.patterns)
                    if (p.notes.empty())
                        p.notes.push_back (Note {});
            });
            PatternPicker::showEmptyPatterns = true;
            picker.setSize (150, 500);
            const auto y = (float) picker.rowYForSnapshot (1);
            const auto shiftMods = juce::ModifierKeys (juce::ModifierKeys::shiftModifier);
            const juce::MouseEvent wheelAt (juce::Desktop::getInstance().getMainMouseSource(), { 40.0f, y }, shiftMods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                            &picker, &picker, juce::Time::getCurrentTime(), { 40.0f, y }, juce::Time::getCurrentTime(), 0, false);
            juce::MouseWheelDetails up;
            up.deltaX = 0.0f;
            up.deltaY = 0.5f;
            up.isReversed = up.isSmooth = up.isInertial = false;
            picker.mouseWheelMove (wheelAt, up);
            check ("6d1565 Shift+wheel up moves the pattern under the mouse up", engine.getSong().patterns.size() >= 2 && engine.getSong().patterns[0].name == "Second",
                   juce::String (engine.getSong().patterns.size() >= 1 ? engine.getSong().patterns[0].name : std::string()));
            PatternPicker::showEmptyPatterns = false;
        }

        // ---- C-automation 911a61: the control menu's automation / link rows named and run, with their hint-bar texts
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            const AutomationTarget volume { AutomationTargetKind::channelVolume, 0, 0, 0 };
            juce::PopupMenu menu;
            addAutomationItem (menu, engine, volume, true);
            const juce::StringArray rows { tr ("Edit events in the pattern"), tr ("Init song with this position"), tr ("Delete initial value"),
                                           tr ("Create automation clip"), tr ("Edit automation clip..."), tr ("Link to controller..."),
                                           tr ("Override global link..."), tr ("Quick link: move a knob on the controller (LYNX)"),
                                           tr ("Quick global link, for all projects: move a knob on the controller (LYNX)"),
                                           tr ("Link to internal controller"), tr ("(add an Envelope, Formula or Peak Controller first)") };
            juce::StringArray missing, noHint;
            for (const auto& r : rows)
                if (const auto* item = find (menu, r); item == nullptr)
                    missing.add (r);
                else if (ui::menuItemHint (*item).isEmpty() && ! r.startsWith ("(") && ! r.contains ("(LYNX)"))
                    noHint.add (r);
            check ("911a61 the control menu's automation / remote control rows are there", missing.isEmpty(), missing.joinIntoString (" | "));
            check ("911a61 each has its hint-bar text", noHint.isEmpty(), noHint.joinIntoString (" | "));
            bool headers = false;
            for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
                headers = headers || (it.getItem().isSectionHeader && it.getItem().text == tr ("Remote control"));
            check ("911a61 \"Automation\" / \"Remote control\" sections", headers);
            const auto before = (int) engine.getSong().automations.size();
            check ("911a61 Create automation clip adds a clip for the control", run (menu, tr ("Create automation clip")) && (int) engine.getSong().automations.size() == before + 1);
            juce::PopupMenu again;
            addAutomationItem (again, engine, volume, true);
            check ("911a61 Edit automation clip... is enabled once a clip moves the control", find (again, tr ("Edit automation clip...")) != nullptr
                                                                                               && find (again, tr ("Edit automation clip..."))->isEnabled);
            check ("911a61 Init song with this position keeps the value", run (again, tr ("Init song with this position"))
                                                                              && engine.getSong().findInitialValue (volume) >= 0);
            juce::PopupMenu third;
            addAutomationItem (third, engine, volume, true);
            check ("911a61 Delete initial value removes it", run (third, tr ("Delete initial value")) && engine.getSong().findInitialValue (volume) < 0);
            juce::PopupMenu midi;
            addMidiParameterItems (midi, engine, { AutomationTargetKind::channelParam, 0, 0, 0 });
            check ("911a61 the MIDI controller submenu: CC groups, Common controllers, Channel aftertouch, Pitch bend",
                   find (midi, tr ("Common controllers")) != nullptr && find (midi, tr ("Channel aftertouch")) != nullptr && find (midi, tr ("Pitch bend")) != nullptr
                       && find (midi, tr ("MIDI CC {0}-{1}", { "0", "31" })) != nullptr
                       && ui::menuItemHint (*find (midi, tr ("Automate MIDI controller (CC, aftertouch, pitch bend)"))).isNotEmpty());
        }

        // ---- C-customize 8cdf68: the pinned actions' and working time panels' menus named and run
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1400, 860);
            const auto bar = main->pinnedBarMenu();
            check ("8cdf68 the pinned bar menu: \"Pinned actions...\", \"Open the command palette to pin more\", \"Show them as a toolbar panel\"",
                   find (bar, tr ("Pinned actions...")) != nullptr && find (bar, tr ("Open the command palette to pin more")) != nullptr
                       && find (bar, tr ("Show them as a toolbar panel")) != nullptr);
            const auto shownBefore = find (bar, tr ("Show them as a toolbar panel"))->isTicked;
            run (bar, tr ("Show them as a toolbar panel"));
            const auto after = main->pinnedBarMenu();
            check ("8cdf68 Show them as a toolbar panel switches", find (after, tr ("Show them as a toolbar panel")) != nullptr
                                                                    && find (after, tr ("Show them as a toolbar panel"))->isTicked != shownBefore);
            run (after, tr ("Show them as a toolbar panel")); // (back)
            const auto pins = main->pinnedActionsMenuForSnapshot();
            check ("8cdf68 nothing pinned: the menu says how to pin", find (pins, tr ("Nothing pinned: right-click a row of the command palette › Pin to toolbar")) != nullptr
                                                                        && find (pins, tr ("Pinned actions...")) != nullptr);
            const auto work = main->workTimeMenu();
            check ("8cdf68 the working time menu: \"Reset working time...\", \"Project info...\", \"Hide this panel\" under \"Working time\"",
                   find (work, tr ("Reset working time...")) != nullptr && find (work, tr ("Project info...")) != nullptr && find (work, tr ("Hide this panel")) != nullptr);
            check ("8cdf68 the toolbar presets: \"Manage presets...\"", find (main->presetItemsForCheck(), tr ("Manage presets...")) != nullptr);
        }

        // ---- C-videoTracks 2da502: the Video Player's options menu named and run
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto editor = makeVideoPlayerEditor (engine, 0);
            editor->setSize (640, 420);
            const auto menu = videoPlayerOptionsMenuForCheck (*editor);
            juce::StringArray missing;
            for (const auto& r : { tr ("Enable audio"), tr ("Dock control panel"), tr ("Keep aspect ratio"), tr ("Time display"), tr ("Send audio to playlist"),
                                   tr ("Delay playback"), tr ("Delay playback until the song position"), tr ("No delay"), tr ("Locate ffmpeg..."),
                                   tr ("Hours:Minutes:Seconds:Ms") })
                if (find (menu, r) == nullptr)
                    missing.add (r);
            check ("2da502 the Video Player's options: Enable audio, Dock control panel, Keep aspect ratio, Time display, Send audio to playlist, Delay playback (until the song position / No delay), Locate ffmpeg...",
                   missing.isEmpty(), missing.joinIntoString (" | "));
            const auto aspect = find (menu, tr ("Keep aspect ratio"))->isTicked;
            run (menu, tr ("Keep aspect ratio"));
            check ("2da502 Keep aspect ratio switches", find (videoPlayerOptionsMenuForCheck (*editor), tr ("Keep aspect ratio"))->isTicked != aspect);
            const auto dock = find (menu, tr ("Dock control panel"))->isTicked;
            run (videoPlayerOptionsMenuForCheck (*editor), tr ("Dock control panel"));
            check ("2da502 Dock control panel switches", find (videoPlayerOptionsMenuForCheck (*editor), tr ("Dock control panel"))->isTicked != dock);
            check ("2da502 Send audio to playlist is greyed without a video's audio", ! find (menu, tr ("Send audio to playlist"))->isEnabled);
        }

        // ---- D-audioToMidi b6e0c0: Convert to MIDI shows the notes found before adding them
        {
            std::vector<a2m::Note> found;
            for (int i = 0; i < 12; ++i)
            {
                a2m::Note n;
                n.start = i * 0.25;
                n.end = n.start + 0.2;
                n.key = 60 + (i * 5) % 12;
                n.velocity = 0.4f + 0.05f * (float) i;
                found.push_back (n);
            }
            auto window = makeConvertPreviewForCheck (found);
            auto* alert = dynamic_cast<juce::AlertWindow*> (window.get());
            check ("b6e0c0 the preview window: the notes drawn, \"Add notes\" / \"Cancel\"", alert != nullptr && alert->getNumCustomComponents() == 1
                                                                                                  && alert->getNumButtons() == 2
                                                                                                  && alert->getButton (0)->getButtonText() == tr ("Add notes"));
            if (alert != nullptr)
                zpcSnap (*alert, "convert-preview");
            check ("b6e0c0 on by default (the options dialog switches it)", convertPreviewSwitch());
        }

        // ---- C-finishDock 0c4aa9: a look chosen, "Same loudness as with the look" switched, the fade's "{0} s" length
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            FinishDock::Saving saving;
            FinishDock dock (engine, {}, saving);
            dock.setSize (420, 860);
            dock.refresh();
            const auto slotsBefore = (int) engine.getSong().mixer[0].effects.size();
            dock.chooseForCheck (1);
            check ("0c4aa9 choosing a look puts it on the Master", (int) engine.getSong().mixer[0].effects.size() > slotsBefore);
            const auto same = find (dock.hearMenu(), tr ("Same loudness as with the look"));
            const auto was = same != nullptr && same->isTicked;
            run (dock.hearMenu(), tr ("Same loudness as with the look"));
            const auto now = find (dock.hearMenu(), tr ("Same loudness as with the look"));
            check ("0c4aa9 \"Same loudness as with the look\" switches", now != nullptr && now->isTicked != was);
            dock.setFadeForCheck (true, 4.0);
            bool fadeShown = false;
            juce::StringArray boxes;
            std::function<void (juce::Component&)> look = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* box = dynamic_cast<juce::ComboBox*> (child))
                    {
                        boxes.add (box->getText());
                        for (const auto& want : { tr ("{0} s", { juce::String (4) }), tr ("{0} s", { juce::String (4.0) }) })
                            fadeShown = fadeShown || box->getText() == want;
                    }
                    look (*child);
                }
            };
            look (dock);
            check ("0c4aa9 the fade's length reads \"{0} s\"", fadeShown, boxes.joinIntoString (" | "));
            zpcSnap (dock, "finish-dock-look");
        }

        // ---- issue #519: Settings › Theme scrolled with the wheel; the page carries a knob under the still pointer: the page keeps
        // scrolling and the knob stays; after a pause a wheel on the knob turns it and the page stays (JUCE's event order)
        {
            ui::installSliderContract();
            auto page = themeui::makeThemePage();
            page->setSize (560, 320);
            std::vector<juce::Slider*> knobs;
            std::function<void (juce::Component&)> collect = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* sl = dynamic_cast<juce::Slider*> (child); sl != nullptr && sl->getTitle().isNotEmpty())
                        knobs.push_back (sl);
                    collect (*child);
                }
            };
            collect (*page);
            auto* list = knobs.empty() ? nullptr : knobs.front()->findParentComponentOfClass<juce::Viewport>();
            check ("519 the Theme page's Adjustments knobs sit in its scrolling list", list != nullptr && list->canScrollVertically());
            if (list != nullptr && list->canScrollVertically())
            {
                auto& knob = *knobs.front();
                knob.setValue (0.0, juce::dontSendNotification);
                list->setViewPosition (0, 0);
                const juce::MouseWheelDetails notch { 0.0f, -0.05f, false, false, false };
                const auto centre = knob.getLocalBounds().getCentre().toFloat();
                const juce::int64 t0 = 700000;
                ui::sendWheelAsJuceDoes (*list->getViewedComponent(), { 3.0f, 3.0f }, t0, notch, false); // the page scroll starts on blank page
                const auto y1 = list->getViewPositionY();
                ui::sendWheelAsJuceDoes (knob, centre, t0 + 40, notch, true); // the knob arrives under the still pointer (no move)
                const auto y2 = list->getViewPositionY();
                ui::sendWheelAsJuceDoes (knob, centre, t0 + 80, notch, false);
                const auto y3 = list->getViewPositionY();
                check ("519 the page keeps scrolling over the knob it brought under the pointer", y1 > 0 && y2 > y1 && y3 > y2,
                       juce::String (y1) + "->" + juce::String (y2) + "->" + juce::String (y3));
                check ("519 ... and the knob stays put", knob.getValue() == 0.0, juce::String (knob.getValue()));
                ui::sendWheelAsJuceDoes (knob, centre, t0 + 1000, notch, false); // after a pause: a gesture that starts on the knob
                check ("519 after a pause the wheel on the knob turns it", knob.getValue() != 0.0, juce::String (knob.getValue()));
                check ("519 ... and the page stays where it was", list->getViewPositionY() == y3, juce::String (list->getViewPositionY()) + " vs " + juce::String (y3));
            }
        }

        return result;
    }
