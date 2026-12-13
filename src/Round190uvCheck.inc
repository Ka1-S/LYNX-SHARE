    // Round 190uv (issue #393, stabbing-emoji: on a Mac the Browser's search said "Search (Ctrl+F)", Settings and other texts
    // "Ctrl+..."). Included in the app class of Main.cpp; --round190uvtest <report> [<shot prefix>] and --selftest "round190uv".
    // The live app's texts formatted for macOS, Windows and Linux (i18n::setKeyTextOs: what tr(), the menus and the key texts
    // write; core/KeyText.h), in English and the 14 tables:
    //   1. the Browser's search placeholder: the key map's key ("Search (Ctrl+F)"; on a Mac "Search (⌘F)"), a rebind shows
    //      the new key, an unbound action no key;
    //   2. texts naming gestures and the keys a window reads itself: no "Ctrl" / "Strg" / "Alt" left on a Mac, exactly the
    //      table's text on Windows and Linux;
    //   3. texts naming an action's key (trKeys): the key map's key on each platform (#378's moved keys: Play / pause ⇧⌘Space,
    //      no Metronome key on a Mac);
    //   4. every main menu's key column and the F1 sheet's keys as drawn: no Windows key name on a Mac;
    //   5. MIDI Map Mode's texts on a Mac name no ⌘M (macOS's Minimize);
    //   6. issue #395: the command palette's footer: each action, then its key as a key cap ("Pick: [Up / Down]", on a Mac
    //      "[↑ / ↓]"), the item count on the right ("1539 items", "1 item"); shots at 100 / 150 / 200 %.
    juce::String round190uvCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        using modmap::Os;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        const auto hasWord = [] (const juce::String& s, const char* w) { return s.containsWholeWord (w); };
        const auto osName = [] (Os os) { return os == Os::mac ? juce::String ("macOS") : os == Os::windows ? juce::String ("Windows") : juce::String ("Linux"); };
        const auto cmd = juce::String::fromUTF8 ("\xe2\x8c\x98");

        const auto languageWas = i18n::current();
        const auto* mapWas = ui::keytext::liveMap();
        const auto osWas = keytext::displayOs();

        AudioEngine offline (false);
        offline.setSong (Song::makeDefault());
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        for (int k = 0; k < 3; ++k)
            offline.dispatchPendingMessages();
        auto& browser = ui.getBrowserForSnapshot();

        juce::StringArray languages { "en" };
        for (const auto& l : i18n::languages())
            if (juce::String (l.id) != "en")
                languages.add (l.id);
        check ("15 interface languages", languages.size() == 15, juce::String (languages.size()));

        // the texts of part 2 (English keys; the tables translate them): gestures and keys a window reads itself
        const char* const gestureTexts[] = {
            "Every tool: right-click deletes, Alt ignores the grid, Ctrl+drag selects",
            "[RMB] delete  [Ctrl][LMB] select  [Alt] no snap",
            "[LMB] drag  [Ctrl] fine  [Wheel] step  [Alt][LMB] reset  [2xLMB] type  [RMB] menu",
            "drag (Ctrl: fine), wheel, Alt+click resets",
            "Find a setting (Ctrl+F)",
            "Ctrl+F finds a setting on every page and outlines it; Enter goes to the next match.",
            "Moves the item up in the menu (Alt+Up)",
            "Range on {0} track(s): Delete, Ctrl+X / C / V, Ctrl+B duplicates, Ctrl+E splits; right-click for more; Esc clears it",
            "Click selects the insert (Ctrl+click or Ctrl+Shift+click: add or remove, Ctrl+drag across: range), right-click opens its menu; {0}/{1} moves the selection",
            "Ctrl+drag selects notes; hold Alt while dragging to move without snapping.",
            "Turns them only with Ctrl held",
            "Apply (Ctrl+Enter)",
        };

        for (const auto os : { Os::windows, Os::linuxOs, Os::mac })
        {
            i18n::setKeyTextOs (os);
            const keys::KeyMap platformMap (oskeys::Platform { os, os == Os::linuxOs ? oskeys::Desktop::other : oskeys::Desktop::none });
            ui::keytext::setKeyMap (&platformMap);
            int languagesOk = 0, gesturesOk = 0;
            juce::String firstBad, firstGestureBad;
            for (const auto& lang : languages)
            {
                i18n::apply (lang);
                // 1. the Browser's placeholder
                browser.refreshKeyTexts();
                const auto shown = browser.searchPlaceholderForSnapshot();
                const auto key = juce::String::fromUTF8 (keytext::actionLabel (platformMap, "browser.search", os).c_str());
                const auto expectedKey = os == Os::mac ? cmd + "F" : juce::String ("Ctrl+F");
                const auto ok = key == expectedKey && shown.contains (expectedKey) && shown == trKeys ("Search ({0})", { key }) && ! shown.contains ("{0}")
                                && (os != Os::mac || (! hasWord (shown, "Ctrl") && ! hasWord (shown, "Strg")));
                if (ok)
                    ++languagesOk;
                else if (firstBad.isEmpty())
                    firstBad = lang + ": " + shown;
                // 2. gestures: the Mac's names there, the table's text elsewhere
                bool allGestures = true;
                for (const auto* english : gestureTexts)
                {
                    const auto text = tr (english);
                    const auto e = juce::String::fromUTF8 (english);
                    const auto bad = os == Os::mac ? ((hasWord (e, "Ctrl") && (hasWord (text, "Ctrl") || hasWord (text, "Strg"))) || (hasWord (e, "Alt") && hasWord (text, "Alt")))
                                                   : text.contains (cmd) || text.contains (juce::String::fromUTF8 ("\xe2\x8c\xa5"));
                    if (bad)
                    {
                        allGestures = false;
                        if (firstGestureBad.isEmpty())
                            firstGestureBad = lang + ": " + text;
                    }
                }
                gesturesOk += allGestures ? 1 : 0;
            }
            check ("1 " + osName (os) + ": the Browser's search placeholder names " + (os == Os::mac ? cmd + "F" : juce::String ("Ctrl+F")) + " in all 15 languages",
                   languagesOk == languages.size(), firstBad);
            check ("2 " + osName (os) + ": gesture and window-key texts use the platform's names in all 15 languages", gesturesOk == languages.size(), firstGestureBad);

            i18n::apply ("en");
            browser.refreshKeyTexts();
            const auto english = browser.searchPlaceholderForSnapshot();
            check ("1 " + osName (os) + ": English placeholder", english == (os == Os::mac ? "Search (" + cmd + "F)" : juce::String ("Search (Ctrl+F)")), english);
            if (os == Os::mac && shots.isNotEmpty())
            {
                // (the Browser's top as a Mac shows it, drawn here)
                ui.showPanelsForSnapshot ({ workspace::Panel::browser });
                for (int k = 0; k < 3; ++k)
                    offline.dispatchPendingMessages();
                browser.setBounds (0, 0, 360, 520);
                const auto picture = browser.createComponentSnapshot ({ 0, 0, 360, 120 }, true, 1.5f);
                juce::File file (shots + "-browser-search-mac.png");
                file.deleteFile();
                juce::FileOutputStream stream (file);
                juce::PNGImageFormat().writeImageToStream (picture, stream);
                check ("shot " + file.getFileName(), file.existsAsFile());
            }

            // 1. a rebind and an unbound action
            {
                keys::KeyMap mine (oskeys::Platform { os, oskeys::Desktop::none });
                mine.setChords ("browser.search", { { 'B', (std::uint8_t) (keys::ctrl | keys::alt) } });
                ui::keytext::setKeyMap (&mine);
                browser.refreshKeyTexts();
                const auto rebound = browser.searchPlaceholderForSnapshot();
                const auto want = os == Os::mac ? "Search (" + juce::String::fromUTF8 ("\xe2\x8c\xa5") + cmd + "B)" : juce::String ("Search (Ctrl+Alt+B)");
                check ("1 " + osName (os) + ": the user's own key (Ctrl+Alt+B) shows", rebound == want, rebound);
                mine.setChords ("browser.search", {});
                browser.refreshKeyTexts();
                check ("1 " + osName (os) + ": no key: no brackets", browser.searchPlaceholderForSnapshot() == "Search", browser.searchPlaceholderForSnapshot());
                ui::keytext::setKeyMap (&platformMap);
            }

            // 3. texts with an action's key
            {
                const auto pause = ui::keytext::action ("transport.pause");
                const auto metronome = ui::keytext::action ("transport.metronome");
                check ("3 " + osName (os) + ": Play / pause's key", pause == (os == Os::mac ? juce::String::fromUTF8 ("\xe2\x87\xa7") + cmd + "Space" : juce::String ("Ctrl+Space")), pause);
                check ("3 " + osName (os) + ": Metronome's key", metronome == (os == Os::mac ? juce::String() : juce::String ("Ctrl+M")), metronome);
                const auto save = trKeys ("LYNX backs your work up by itself. Click to save the project ({0})", { ui::keytext::action ("file.save") });
                check ("3 " + osName (os) + ": the save status hint", save.endsWith (os == Os::mac ? "(" + cmd + "S)" : juce::String ("(Ctrl+S)")), save);
                const auto undo = trKeys ("On, as in FL Studio: {0} keeps stepping back. Off: {0} undoes, and pressed again it redoes", { ui::keytext::action ("edit.undo") });
                check ("3 " + osName (os) + ": Settings' alternate undo tooltip", ! undo.contains ("{0}") && undo.contains (os == Os::mac ? cmd + "Z" : juce::String ("Ctrl+Z")), undo);
                const auto panels = trKeys ("{0} Playlist   {1} Channel Rack   {2} Piano Roll   {3} Mixer   {4} Browser",
                                            { ui::keytext::action ("panel.playlist"), ui::keytext::action ("panel.channelRack"), ui::keytext::action ("panel.pianoRoll"),
                                              ui::keytext::action ("panel.mixer"), ui::keytext::action ("panel.browser") });
                check ("3 " + osName (os) + ": the empty desktop's panel keys", panels.startsWith ("F5 Playlist") && panels.contains (os == Os::mac ? juce::String::fromUTF8 ("\xe2\x8c\xa5" "F8 Browser") : juce::String ("Alt+F8 Browser")), panels);
            }

            // 4. the main menus' key columns as drawn, the F1 sheet
            {
                juce::StringArray bad;
                int keysSeen = 0;
                std::function<void (const juce::PopupMenu&)> walk = [&] (const juce::PopupMenu& menu) {
                    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    {
                        const auto& item = it.getItem();
                        if (item.subMenu != nullptr)
                            walk (*item.subMenu);
                        auto keyText = item.text.fromFirstOccurrenceOf ("\t", false, false);
                        if (keyText.isEmpty())
                            keyText = item.shortcutKeyDescription;
                        if (keyText.isEmpty())
                            continue;
                        ++keysSeen;
                        const auto drawn = ui::keytext::chordText (keyText); // (what ui/Theme.cpp draws)
                        if (os == Os::mac ? (hasWord (drawn, "Ctrl") || hasWord (drawn, "Alt")) : drawn != keyText)
                            bad.add (item.text.upToFirstOccurrenceOf ("\t", false, false) + " = " + drawn);
                    }
                };
                for (int i = 0; i < 16; ++i)
                    walk (ui.getMenuForSnapshot (i));
                check ("4 " + osName (os) + ": every main menu key as drawn uses the platform's names (" + juce::String (keysSeen) + " keys)", bad.isEmpty() && keysSeen > 40,
                       bad.joinIntoString (" | ").substring (0, 300));
                juce::StringArray sheetBad;
                for (const auto& row : keys::sheet::rows())
                {
                    const auto text = juce::String::fromUTF8 (keys::sheet::keysText (row, platformMap, keytext::displayOs()).c_str());
                    if (os == Os::mac && (hasWord (text, "Ctrl") || hasWord (text, "Alt")))
                        sheetBad.add (text);
                }
                check ("4 " + osName (os) + ": the F1 sheet's keys", sheetBad.isEmpty(), sheetBad.joinIntoString (" | "));
                const auto menuKey = ui::keytext::chordText ("Ctrl+Shift+J");
                check ("4 " + osName (os) + ": a menu row's key (Crop Clip)", menuKey == (os == Os::mac ? juce::String::fromUTF8 ("\xe2\x87\xa7") + cmd + "J" : juce::String ("Ctrl+Shift+J")), menuKey);
            }

            // 6. issue #395: the command palette's footer: "Pick: [Up / Down]   Run: [Enter]   Close: [Esc]", the count on the right
            {
                std::vector<PaletteItem> items;
                for (auto& e : actionSearchEntries (platformMap))
                    items.push_back ({ e, [] { return true; } });
                const auto total = (int) items.size();
                ActionSearchOverlay palette (std::move (items));
                palette.setSize (1200, 800);
                palette.setQuery ({});
                const auto footer = palette.footerForCheck();
                const auto want = os == Os::mac ? juce::String::fromUTF8 ("Pick: [\xe2\x86\x91 / \xe2\x86\x93]   Run: [\xe2\x86\xa9]   Close: [\xe2\x8e\x8b] | ")
                                                : juce::String ("Pick: [Up / Down]   Run: [Enter]   Close: [Esc] | ");
                check ("6 " + osName (os) + ": the palette's footer: actions, then their keys as caps, the count on the right (#395)",
                       footer == want + juce::String (palette.matchCount()) + " items" && palette.matchCount() == total, footer);
                palette.setQuery ("zzqqxxnothing");
                check ("6 " + osName (os) + ": no match: 0 items", palette.footerForCheck().endsWith ("| 0 items"), palette.footerForCheck());
                palette.setQuery ("browser.search");
                check ("6 " + osName (os) + ": one match: \"1 item\"", palette.matchCount() != 1 || palette.footerForCheck().endsWith ("| 1 item"),
                       juce::String (palette.matchCount()) + ": " + palette.footerForCheck());
                i18n::apply ("de");
                palette.setQuery ({});
                const auto german = palette.footerForCheck();
                check ("6 " + osName (os) + ": German footer", german.startsWith (juce::String::fromUTF8 ("Wählen: [")) && german.contains (juce::String::fromUTF8 (" Einträge")), german);
                i18n::apply ("en");
                palette.setQuery ({});
                if (shots.isNotEmpty() && os != Os::linuxOs)
                    for (const auto scale : { 1.0f, 1.5f, 2.0f })
                    {
                        // the palette's lower part, at 100 / 150 / 200 %
                        const auto picture = palette.createComponentSnapshot ({ 0, 520, 1200, 280 }, true, scale);
                        juce::File file (shots + "-palette-footer-" + (os == Os::mac ? "mac" : "win") + "-" + juce::String (juce::roundToInt (scale * 100)) + ".png");
                        file.deleteFile();
                        juce::FileOutputStream stream (file);
                        juce::PNGImageFormat().writeImageToStream (picture, stream);
                        check ("shot " + file.getFileName(), file.existsAsFile());
                    }
            }

            // 5. MIDI Map Mode on a Mac: no ⌘M (macOS's Minimize)
            {
                const auto midi = oskeysui::withoutMacMidiMapKey (tr ("MIDI Map Mode: map MIDI controls to clips, scenes, buttons and controls (Ctrl+M)"));
                check ("5 " + osName (os) + ": MIDI Map Mode's tooltip", os == Os::mac ? ! midi.contains (cmd + "M") && ! midi.contains ("Ctrl+M") : midi.endsWith ("(Ctrl+M)"), midi);
            }
        }

        // back as it was
        i18n::setKeyTextOs (osWas);
        i18n::apply (languageWas);
        ui::keytext::setKeyMap (mapWas);
        return result;
    }
