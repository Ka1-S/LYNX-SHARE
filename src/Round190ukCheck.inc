    // Round 190uk (issue #378, stabbing-emoji): the keys each system keeps (core/OsKeys.h) reach it. Included in the app class
    // of Main.cpp; --round190uktest <report> [<shot prefix>] and --selftest "round190uk".
    //  1. every platform's default key map (Windows, macOS, Linux and its GNOME / KDE desktops): no default key is one the
    //     platform keeps (but Alt+F4 = File › Exit, FL's own, and ⌘, = Settings), FL Studio for Mac's ⌥⌘Q quantize and the
    //     moved keys are bound, a migrated keys.json keeps the user's keys and moves the old defaults;
    //  2. this platform: the main window gives each reserved key back (not used) with every panel focused, the typing
    //     keyboard off and on, and runs Exit for Alt+F4; a secondary window gives Alt+F4 back (the system closes it); a key
    //     the user bound himself stays his; the Shortcut manager warns before assigning a reserved key; no main menu item
    //     shows a reserved key;
    //  3. macOS's key monitor's decisions (checked on every platform with the macOS table; on a Mac also its NSEvent
    //     reading and the monitor installed).
    juce::String round190ukCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        using Panel = workspace::Panel;
        using oskeys::Desktop;
        using oskeys::Job;
        using oskeys::Os;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        const auto u8 = [] (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); };
        const auto keysOf = [&] (const keys::KeyMap& m, const char* id) {
            juce::StringArray out;
            for (const auto& c : m.chordsFor (id))
                out.add (u8 (oskeys::rawText (oskeys::rawOf (c, m.platform().os), m.platform().os)));
            return out.joinIntoString (" ");
        };
        const auto has = [] (const keys::KeyMap& m, const char* id, keys::Chord c) {
            const auto& list = m.chordsFor (id);
            return std::find (list.begin(), list.end(), c) != list.end();
        };
        using keys::Chord;
        constexpr auto ctrl = keys::ctrl, shift = keys::shift, alt = keys::alt;

        // --- 1. the default key maps -------------------------------------------------------------------------------------
        const oskeys::Platform platforms[] = { { Os::windows, Desktop::none }, { Os::mac, Desktop::none }, { Os::linuxOs, Desktop::other },
                                               { Os::linuxOs, Desktop::gnome }, { Os::linuxOs, Desktop::kde } };
        for (const auto& p : platforms)
        {
            const keys::KeyMap m (p);
            const juce::String name (oskeys::platformName (p));
            juce::StringArray bad;
            for (const auto& a : keys::actions())
                for (const auto& c : m.chordsFor (a.id))
                    if (const auto* r = oskeys::reservedChord (c, p); r != nullptr && ! r->flKeeps && (r->lynxAction == nullptr || std::string (r->lynxAction) != a.id))
                        bad.add (juce::String (a.id) + " " + u8 (oskeys::rawText (oskeys::rawOf (c, p.os), p.os)) + " (" + r->what + ")");
            check (name + ": no default key is one the system keeps", bad.isEmpty(), bad.joinIntoString (", "));
            check (name + ": the defaults clash nowhere", m.conflicts().empty());
            check (name + ": FL's Alt+F4 is File > Exit", has (m, "file.exit", { keys::f4, alt }), keysOf (m, "file.exit"));
            check (name + ": the reference keys elsewhere stay FL's (F5..F9, Ctrl+S, Space)",
                   has (m, "panel.playlist", { keys::f5 }) && has (m, "panel.mixer", { keys::f9 }) && has (m, "file.save", { 'S', ctrl })
                       && has (m, "transport.playStop", { keys::space }));
        }
        {
            const keys::KeyMap mac ({ Os::mac, Desktop::none });
            check ("macOS: Quick quantize is FL for Mac's Cmd+Opt+Q", has (mac, "pianoRoll.quickQuantize", { 'Q', (std::uint8_t) (ctrl | alt) })
                                                                       && ! has (mac, "pianoRoll.quickQuantize", { 'Q', ctrl }),
                   keysOf (mac, "pianoRoll.quickQuantize"));
            check ("macOS: the Playlist's quantize too", has (mac, "playlist.quantizeStarts", { 'Q', (std::uint8_t) (ctrl | alt) }), keysOf (mac, "playlist.quantizeStarts"));
            check ("macOS: Stop sound is Shift+Cmd+H (Cmd+H hides)", has (mac, "tools.stopSound", { 'H', (std::uint8_t) (ctrl | shift) }), keysOf (mac, "tools.stopSound"));
            check ("macOS: Play / pause is Shift+Cmd+Space (Cmd+Space is Spotlight)", has (mac, "transport.pause", { keys::space, (std::uint8_t) (ctrl | shift) }),
                   keysOf (mac, "transport.pause"));
            check ("macOS: Undo history Shift+Opt+Cmd+H, Master export Shift+Opt+Cmd+M",
                   has (mac, "edit.history", { 'H', (std::uint8_t) (ctrl | shift | alt) }) && has (mac, "file.exportMaster", { 'M', (std::uint8_t) (ctrl | shift | alt) }));
            check ("macOS: Metronome and Import MIDI have no key (Cmd+M minimizes, Shift+Cmd+M is Export MIDI)",
                   mac.chordsFor ("transport.metronome").empty() && mac.chordsFor ("pianoRoll.importMidi").empty() && has (mac, "file.exportMidi", { 'M', (std::uint8_t) (ctrl | shift) }));
            check ("macOS: Cmd+, opens Settings, F11 stays Project info (FL for Mac's)", has (mac, "view.settings", { ',', ctrl }) && has (mac, "view.projectInfo", { keys::f11 }));
            const keys::KeyMap gnome ({ Os::linuxOs, Desktop::gnome }), kde ({ Os::linuxOs, Desktop::kde });
            check ("GNOME: the Browser is Shift+Alt+F8, the Touch keyboard Shift+Alt+F7 (mutter moves / resizes windows with Alt+F7 / F8)",
                   has (gnome, "panel.browser", { keys::f8, (std::uint8_t) (alt | shift) }) && has (gnome, "view.touchKeyboard", { keys::f7, (std::uint8_t) (alt | shift) }),
                   keysOf (gnome, "panel.browser") + " / " + keysOf (gnome, "view.touchKeyboard"));
            check ("GNOME: Capture MIDI has no key (Ctrl+Shift+Alt+R records the screen)", gnome.chordsFor ("record.captureMidi").empty());
            check ("KDE: Ctrl+Shift+F4, Ctrl+Shift+F12, Ctrl+Shift+Alt+L (Ctrl+F4 / Ctrl+F12 / Ctrl+Alt+L are Plasma's)",
                   has (kde, "pattern.nextEmptyNoName", { keys::f4, (std::uint8_t) (ctrl | shift) }) && has (kde, "view.closeUnfocusedWindows", { keys::f12, (std::uint8_t) (ctrl | shift) })
                       && has (kde, "view.detailToggle", { 'L', (std::uint8_t) (ctrl | shift | alt) }));
            const keys::KeyMap win ({ Os::windows, Desktop::none }), fl (oskeys::Platform::flReference());
            bool same = true;
            for (const auto& a : keys::actions())
                same = same && win.chordsFor (a.id) == a.defaults;
            check ("Windows: every default is FL's", same);

            // keys.json: an old file (no "$keymap") naming FL's defaults where macOS's moved: those move; the user's keys stay
            keys::KeyMap old ({ Os::mac, Desktop::none });
            std::vector<std::string> errors;
            const auto loaded = old.loadJson ("{\"pianoRoll.quickQuantize\": [\"Ctrl+Q\"], \"tools.stopSound\": \"Ctrl+H\", \"transport.metronome\": [\"Ctrl+M\"],"
                                              " \"pattern.next\": [\"Ctrl+Shift+F9\"]}",
                                              &errors);
            check ("keys.json of an older LYNX: read", loaded && errors.empty());
            check ("... its FL defaults moved (Cmd+Opt+Q, Shift+Cmd+H, no Metronome key)",
                   old.isDefault ("pianoRoll.quickQuantize") && old.isDefault ("tools.stopSound") && old.isDefault ("transport.metronome"),
                   keysOf (old, "pianoRoll.quickQuantize") + " / " + keysOf (old, "tools.stopSound"));
            check ("... the user's own key kept", has (old, "pattern.next", { keys::f9, (std::uint8_t) (ctrl | shift) }));
            const auto saved = old.overridesJson();
            check ("... saved with \"$keymap\": 2", saved.find ("\"$keymap\": \"2\"") != std::string::npos && saved.find ("pattern.next") != std::string::npos);
            keys::KeyMap now ({ Os::mac, Desktop::none });
            now.loadJson ("{\"$keymap\": \"2\", \"pianoRoll.quickQuantize\": [\"Ctrl+Q\"]}");
            check ("a file of this version keeps the user's Cmd+Q (his choice)", has (now, "pianoRoll.quickQuantize", { 'Q', ctrl }) && ! now.isDefault ("pianoRoll.quickQuantize"));
            keys::KeyMap taken ({ Os::mac, Desktop::none });
            taken.setChords ("transport.metronome", { { 'H', (std::uint8_t) (ctrl | shift) } });
            check ("a moved default the user took (Shift+Cmd+H for Metronome) stays his: Stop sound goes without it",
                   taken.chordsFor ("tools.stopSound").empty() && has (taken, "transport.metronome", { 'H', (std::uint8_t) (ctrl | shift) }));
        }

        // --- 3. macOS's key monitor (its table, on every platform) -----------------------------------------------------------
        {
            const auto was = oskeys::keymapPlatform();
            const auto hooksWere = oskeysui::currentHooks();
            oskeys::setKeymapPlatform ({ Os::mac, Desktop::none });
            std::vector<Job> done;
            oskeysui::performedForCheck = [&done] (Job j) { done.push_back (j); };
            bool userHasH = false;
            auto h = hooksWere;
            h.userBinds = [&userHasH] (const Chord& c) { return userHasH && c == Chord { 'H', ctrl }; };
            oskeysui::setHooks (h);
            struct Case
            {
                oskeys::Raw raw;
                bool taken;
                Job job;
                const char* what;
            };
            const auto cmd = [] (int key, bool shiftKey = false, bool option = false, bool control = false) { return oskeys::Raw { key, shiftKey, control, option, true, false }; };
            const Case cases[] = {
                { cmd ('Q'), true, Job::quit, "Cmd+Q quits (the save question)" },
                { cmd ('H'), true, Job::hide, "Cmd+H hides" },
                { cmd ('H', false, true), true, Job::hideOthers, "Opt+Cmd+H hides the others" },
                { cmd ('M'), true, Job::minimise, "Cmd+M minimizes" },
                { cmd ('M', false, true), true, Job::minimiseAll, "Opt+Cmd+M minimizes all" },
                { cmd ('W'), true, Job::closeWindow, "Cmd+W closes the window" },
                { cmd ('`'), true, Job::cycleWindows, "Cmd+` switches windows" },
                { cmd ('F', false, false, true), true, Job::fullScreen, "Ctrl+Cmd+F full screen" },
                { { 'F', false, false, false, false, true }, true, Job::fullScreen, "Fn+F full screen" },
                { cmd (','), false, Job::none, "Cmd+, stays LYNX's Settings key" },
                { cmd (keys::space), false, Job::none, "Cmd+Space (Spotlight: the system's, never seen)" },
                { cmd ('S'), false, Job::none, "Cmd+S is LYNX's" },
                { cmd ('Q', false, true), false, Job::none, "Opt+Cmd+Q is LYNX's (Quick quantize)" },
                { cmd ('H', true), false, Job::none, "Shift+Cmd+H is LYNX's (Stop sound)" },
            };
            for (const auto& c : cases)
            {
                done.clear();
                const auto took = oskeysui::takeMacKey (c.raw);
                check ("macOS key monitor: " + juce::String (c.what), took == c.taken && (c.taken ? done.size() == 1 && done.front() == c.job : done.empty()));
            }
            userHasH = true;
            done.clear();
            check ("macOS key monitor: Cmd+H the user gave an action himself stays his", ! oskeysui::takeMacKey (cmd ('H')) && done.empty());
            oskeysui::performedForCheck = nullptr;
            oskeysui::setHooks (hooksWere);
            oskeys::setKeymapPlatform (was);
#if JUCE_MAC
            const auto raw = [] (const char* chars, unsigned long flags, unsigned short code) { return oskeysui::macRawForCheck (chars, flags, code); };
            constexpr unsigned long fShift = 1ul << 17, fControl = 1ul << 18, fOption = 1ul << 19, fCommand = 1ul << 20, fFunction = 1ul << 23;
            check ("macOS: an NSEvent's Cmd+Q", raw ("q", fCommand, 12) == cmd ('Q'));
            check ("macOS: Opt+Cmd+H", raw ("h", fCommand | fOption, 4) == cmd ('H', false, true));
            check ("macOS: Ctrl+Cmd+F", raw ("f", fCommand | fControl, 3) == cmd ('F', false, false, true));
            check ("macOS: Fn+F", raw ("f", fFunction, 3) == oskeys::Raw { 'F', false, false, false, false, true });
            check ("macOS: Shift+Cmd+3 (characters '#')", raw ("#", fCommand | fShift, 20) == cmd ('3', true));
            check ("macOS: Cmd+Space, F11 (Fn set by macOS: dropped)", raw (" ", fCommand, 0x31) == cmd (keys::space) && raw ("", fFunction, 0x67) == oskeys::Raw { keys::f11 });
            check ("macOS: the key monitor is installed", oskeysui::installMacKeyMonitor() && oskeysui::macKeyMonitorInstalled());
#endif
        }

        // --- 2. this platform, through the main window -------------------------------------------------------------------
        const auto host = oskeys::keymapPlatform();
        log << "this platform: " << oskeys::platformName (host) << "\n";
        check ("the key map's platform is this one", host == oskeys::hostPlatform(), oskeys::platformName (oskeys::hostPlatform()));
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (shots);
        log << "the main window's part skipped on this platform (the check pumps the message queue)\n";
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
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                MainComponent::actionFilterForCheck = nullptr;
                MainComponent::exitForCheck = nullptr;
            }
        } keep;
        std::vector<std::string> ran;
        MainComponent::actionFilterForCheck = [&ran] (const std::string& id) {
            ran.push_back (id);
            return false; // (seen, not run)
        };
        int exits = 0;
        MainComponent::exitForCheck = [&exits] { ++exits; };

        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        settle (30);
        const Panel panels[] = { Panel::playlist, Panel::channelRack, Panel::pianoRoll, Panel::mixer, Panel::browser };
        ui.showPanelsForSnapshot ({ Panel::playlist, Panel::channelRack, Panel::pianoRoll, Panel::mixer, Panel::browser });
        settle (30);

        const auto keyPressOf = [] (const oskeys::Raw& r) -> std::optional<juce::KeyPress> {
            if (r.fn || r.command)
                return std::nullopt; // (the Windows / Super key and macOS's Fn never reach an app's key events this way)
            int code = r.key;
            struct Pair { int key, juce; };
            static const Pair specials[] = {
                { keys::space, juce::KeyPress::spaceKey }, { keys::enter, juce::KeyPress::returnKey }, { keys::escape, juce::KeyPress::escapeKey },
                { keys::tab, juce::KeyPress::tabKey }, { keys::backspace, juce::KeyPress::backspaceKey }, { keys::del, juce::KeyPress::deleteKey },
                { keys::up, juce::KeyPress::upKey }, { keys::down, juce::KeyPress::downKey }, { keys::left, juce::KeyPress::leftKey },
                { keys::right, juce::KeyPress::rightKey }, { keys::home, juce::KeyPress::homeKey }, { keys::end, juce::KeyPress::endKey },
            };
            for (const auto& p : specials)
                if (p.key == r.key)
                    code = p.juce;
            if (r.key >= keys::f1 && r.key <= keys::f12)
                code = juce::KeyPress::F1Key + (r.key - keys::f1);
            const auto mods = (r.control ? juce::ModifierKeys::ctrlModifier : 0) | (r.shift ? juce::ModifierKeys::shiftModifier : 0)
                              | (r.alt ? juce::ModifierKeys::altModifier : 0);
            return juce::KeyPress (code, juce::ModifierKeys (mods), 0);
        };

        // every reserved key, every panel focused, the typing keyboard off and on
        int pressed = 0;
        juce::StringArray wrong;
        for (const auto& r : oskeys::reservedKeys (host))
        {
            if (r.flKeeps)
                continue;
            const auto press = keyPressOf (r.key);
            if (! press.has_value())
                continue;
            for (const auto piano : { false, true })
            {
                ui.setTypingPianoForTest (piano);
                for (const auto panel : panels)
                {
                    ui.workspaceForTest().activate (panel);
                    settle (5);
                    ran.clear();
                    const auto used = ui.keyPressed (*press);
                    ++pressed;
                    const auto expected = r.lynxAction != nullptr ? std::vector<std::string> { r.lynxAction } : std::vector<std::string> {};
                    if (used != (r.lynxAction != nullptr) || ran != expected)
                        wrong.add (u8 (oskeys::rawText (r.key, host.os)) + " (" + r.what + ") piano " + (piano ? "on" : "off") + " panel " + juce::String ((int) panel)
                                   + (used ? " used" : "") + (ran.empty() ? juce::String() : " ran " + juce::String (ran.front())));
                }
            }
        }
        ui.setTypingPianoForTest (false);
        check ("the main window gives every reserved key back (or runs Exit for Alt+F4), typing keyboard off and on, every panel: "
                   + juce::String (pressed) + " presses",
               wrong.isEmpty() && pressed > 0, wrong.joinIntoString ("; ").substring (0, 600));

        // Alt+F4 in the main window: File > Exit (its save question); in a secondary window the system closes that window
        {
            ran.clear();
            const juce::KeyPress altF4 (juce::KeyPress::F4Key, juce::ModifierKeys::altModifier, 0);
            const auto used = ui.keyPressed (altF4);
            check ("Alt+F4 in the main window runs File > Exit", used && ran == std::vector<std::string> { "file.exit" });
            MainComponent::actionFilterForCheck = nullptr; // (now really run: exitForCheck stands in for the quit)
            exits = 0;
            ui.keyPressed (altF4);
            check ("... which asks to quit (as the window's close button does)", exits == 1);
            MainComponent::actionFilterForCheck = [&ran] (const std::string& id) {
                ran.push_back (id);
                return false;
            };
            ran.clear();
            check ("Alt+F4 in a secondary window is the system's (that window closes)", ! ui.keyFromSecondaryWindow (altF4) && ran.empty());
            const auto exitText = [&] {
                const auto menu = ui.getMenuForSnapshot (0);
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    if (it.getItem().text.startsWith (tr ("Exit")))
                        return it.getItem().text;
                return juce::String();
            }();
            check ("File > Exit shows its key", exitText.contains ("F4"), exitText);
        }

        // a reserved key the user bound himself stays his
        {
            const oskeys::Reserved* pick = nullptr;
            // (round 190xd, ASan selftest: the table outlives `pick`; it pointed into a temporary freed at the loop's end)
            const auto reservedTable = oskeys::reservedKeys (host);
            for (const auto& r : reservedTable)
                if (pick == nullptr && r.lynxAction == nullptr && ! r.flKeeps && keyPressOf (r.key).has_value() && oskeys::chordOf (r.key, host.os).isValid())
                    pick = &r;
            if (pick != nullptr)
            {
                // (the table is kept: reservedKeys builds a new vector each call)
                const auto picked = *pick;
                const auto chord = oskeys::chordOf (picked.key, host.os);
                auto& map = ui.keyMapForCheck();
                const auto before = map.chordsFor ("transport.metronome");
                map.setChords ("transport.metronome", { chord });
                ran.clear();
                const auto used = ui.keyPressed (*keyPressOf (picked.key));
                check ("a reserved key the user gave an action himself runs it (" + u8 (oskeys::rawText (picked.key, host.os)) + ")",
                       used && ran == std::vector<std::string> { "transport.metronome" });
                map.setChords ("transport.metronome", before);
                map.resetToDefaults();
            }
        }
        MainComponent::actionFilterForCheck = nullptr;

        // the Shortcut manager warns before a reserved key is assigned
        {
            const oskeys::Reserved* pick = nullptr;
            const auto table = oskeys::reservedKeys (host);
            for (const auto& r : table)
                if (pick == nullptr && r.lynxAction == nullptr && ! r.flKeeps && oskeys::chordOf (r.key, host.os).isValid())
                    pick = &r;
            if (pick != nullptr)
            {
                auto panel = makeShortcutManagerPanel (false);
                panel->setSize (900, 620);
                const auto chord = oskeys::chordOf (pick->key, host.os);
                const auto message = changeShortcutForCheck (*panel, "transport.metronome", chord);
                check ("Shortcut manager: " + u8 (oskeys::rawText (pick->key, host.os)) + " is assigned only after a warning naming \"" + tr (pick->what) + "\"",
                       message.contains (tr (pick->what)) && message != "not catching", message);
                if (shots.isNotEmpty())
                {
                    const auto picture = panel->createComponentSnapshot (panel->getLocalBounds(), true, 1.0f);
                    const juce::File file (shots + "-shortcut-warning.png");
                    file.deleteFile();
                    juce::FileOutputStream stream (file);
                    juce::PNGImageFormat().writeImageToStream (picture, stream);
                }
                auto panel2 = makeShortcutManagerPanel (false);
                panel2->setSize (900, 620);
                const auto free = changeShortcutForCheck (*panel2, "transport.metronome", { keys::f9, (std::uint8_t) (shift | alt) });
                check ("... a free key gets no warning", free.isEmpty(), free);
            }
        }

        // no main menu item shows a key the system keeps (Exit's Alt+F4 and Settings' Cmd+, are their jobs)
        {
            juce::StringArray shown;
            std::function<void (const juce::PopupMenu&, const juce::String&)> walk = [&] (const juce::PopupMenu& menu, const juce::String& where) {
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                {
                    const auto& item = it.getItem();
                    if (item.subMenu != nullptr)
                        walk (*item.subMenu, where + " > " + item.text);
                    auto keyText = item.text.fromFirstOccurrenceOf ("\t", false, false);
                    if (keyText.isEmpty())
                        keyText = item.shortcutKeyDescription;
                    if (keyText.isEmpty())
                        continue;
                    const auto plain = keyText.replace (juce::String::fromUTF8 ("\xe2\x8c\x98"), "Ctrl+").replace (juce::String::fromUTF8 ("\xe2\x8c\xa5"), "Alt+")
                                           .replace ("++", "+").replace ("Strg", "Ctrl").trim();
                    // (issue #393: a Mac menu writes "⇧⌘S", the others "Ctrl+Shift+S"; core/KeyText.h reads both)
                    auto c = std::optional<keys::Chord> (keytext::parseLabel (keyText.trim().toStdString(), keytext::displayOs()));
                    if (! c->isValid())
                        c = keys::parseChord (plain.toStdString());
                    if (c.has_value() && c->isValid())
                        if (const auto* r = oskeys::reservedChord (*c, host); r != nullptr && ! r->flKeeps && r->lynxAction == nullptr)
                            shown.add (where + " > " + item.text.upToFirstOccurrenceOf ("\t", false, false) + " (" + keyText + ": " + r->what + ")");
                }
            };
            int menus = 0;
            for (int i = 0; i < 16; ++i) // (File, Edit, Add, Patterns, View, Options, Tools, Help...; an index past them is empty)
                if (const auto menu = ui.getMenuForSnapshot (i); menu.getNumItems() > 0)
                {
                    walk (menu, "menu " + juce::String (i));
                    ++menus;
                }
            log << "     (" << menus << " menu indices walked)\n";
            check ("no main menu item shows a key the system keeps", shown.isEmpty(), shown.joinIntoString ("; "));
        }
        check ("Clip-launch's MIDI Map Mode text: unchanged off macOS",
               oskeysui::withoutMacMidiMapKey ("MIDI Map Mode (Ctrl+M)") == (host.os == Os::mac ? "MIDI Map Mode" : "MIDI Map Mode (Ctrl+M)"));
        return result;
#endif
    }
