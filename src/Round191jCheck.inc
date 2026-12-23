    // Round 191j (0.1.35, issues #532 / #533 / #531). Included in the app class of Main.cpp; --round191jtest <report> and
    // --selftest "round191j". Leaves no window or menu behind.
    //  A. #532, JUCE fix 470 (Linux / BSD): a folder with names that are not UTF-8 (the Latin-1 / CP1252 names that made
    //     0.1.34 write past its heap blocks at every start) is listed without them, its other names whole; under ASan the
    //     old listing is a heap-buffer-overflow here.
    //  B. #533, JUCE fix 471: a shortcut pressed in an open menu closes the menu and reaches the window (LYNX's key map:
    //     Ctrl+Z, F9), a plain key stays the menu's, the extra off (FL's way) keeps every key in the menu.
    //  C. #531: the Note inspector shows FL's "Infinite" for a note of no length; its Infinite button and a typed length of
    //     0 make one, a typed length makes it an ordinary note again (one undo step each).
    juce::String round191jCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        // (as round 191d-A's check: the selftest has no message pump on macOS, and juce::detail::dispatchNextMessageOnSystemQueue
        // exists only in JUCE's Linux and Windows message loops)
        (void) check;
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
            juce::PopupMenu::dismissAllActiveMenus();
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (40);
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        // ---- A. #532: names that are not UTF-8 in a folder listing (fix 470)
#if JUCE_LINUX
        {
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx191j-names-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
            dir.createDirectory();
            const std::string base = dir.getFullPathName().toStdString() + "/";
            // the reporter's kind of names (a Windows / older Linux disk): 0xE0 + ASCII decoded as the text's end, so the whole
            // rest of the name went past the block; a long one makes the overflow large
            const std::string bad[] = { "Voil\xe0 take 01 (very long name, far past the decoded part of it).wav", "\x80 euro folder", "Caf\xe9.wav",
                                        "\xc0\x80 overlong.wav", "\xed\xa0\x80 surrogate.wav", "\xf4\x90\x80\x80 past U+10FFFF.wav", "cut \xe1\x80" };
            const std::string good[] = { "ok.wav", "Voil\xc3\xa0 take.wav", "\xe2\x82\xac euro.wav", "\xf0\x9f\x8e\xb5 note.wav" };
            int made = 0;
            for (const auto& name : bad)
                if (const auto fd = ::open ((base + name).c_str(), O_CREAT | O_WRONLY, 0644); fd >= 0)
                {
                    ::close (fd);
                    ++made;
                }
            for (const auto& name : good)
                if (const auto fd = ::open ((base + name).c_str(), O_CREAT | O_WRONLY, 0644); fd >= 0)
                    ::close (fd);
            juce::StringArray names;
            for (int pass = 0; pass < 20; ++pass) // (a few passes: the old overflow did not always abort at once)
            {
                names.clear();
                for (const auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, false, "*"))
                    names.add (f.getFileName());
                for (const auto& entry : juce::RangedDirectoryIterator (dir, false, "*.wav"))
                    (void) entry.getFile().hasFileExtension ("wav"); // (the crash's own path: the Browser's indexer)
            }
            names.sort (false);
            juce::StringArray expected;
            for (const auto& name : good)
                expected.add (juce::String::fromUTF8 (name.data(), (int) name.size()));
            expected.sort (false);
            check ("A.1 #532: a folder listing skips the names that are not UTF-8 and keeps the others whole (no heap overflow)",
                   made == (int) std::size (bad) && names == expected, juce::String (made) + " bad names made; listed: " + names.joinIntoString (" | "));
            for (const auto& name : bad)
                ::unlink ((base + name).c_str());
            for (const auto& name : good)
                ::unlink ((base + name).c_str());
            dir.deleteRecursively();
        }
#else
        log << "A. skipped (fix 470 is Linux / BSD only: Windows lists names in UTF-16)\n";
#endif

        // ---- B. #533: a shortcut with a menu open (fix 471)
        {
            const auto keepExtra = inputextras::menuShortcuts;
            struct Keep
            {
                bool extra;
                ~Keep()
                {
                    inputextras::menuShortcuts = extra;
                    MainComponent::actionFilterForCheck = nullptr;
                    MainComponent::keySeenForCheck = nullptr;
                }
            } keep { keepExtra };
            std::vector<std::string> ran;
            MainComponent::actionFilterForCheck = [&ran] (const std::string& id) {
                ran.push_back (id);
                return false; // (seen, not run)
            };
            juce::StringArray seen;
            MainComponent::keySeenForCheck = [&seen] (const juce::KeyPress& key) { seen.add (key.getTextDescription()); };

            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1280, 800);
            ui.setOpaque (true);
            ui.addToDesktop (juce::ComponentPeer::windowIsTemporary);
            ui.setTopLeftPosition (40, 40);
            ui.setVisible (true);
            settle (60);

            const auto ctrlZ = juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0);
            const auto f9 = juce::KeyPress (juce::KeyPress::F9Key);
            const auto plainQ = juce::KeyPress ('q');
            inputextras::menuShortcuts = true;
            check ("B.0 the rule: Ctrl+Z and F9 leave a menu, a plain key does not",
                   ui.menuKeyLeaves (ctrlZ) && ui.menuKeyLeaves (f9) && ! ui.menuKeyLeaves (plainQ));

            // a menu on the window (as a right-click menu), a key pressed in it; returns {menu closed, picked}
            const auto pressInMenu = [&] (const juce::KeyPress& key, bool& closed, bool& keyUsed) {
                juce::PopupMenu menu;
                menu.addItem (1, "Alpha");
                menu.addItem (2, "Beta");
                // (shared: B.2 and B.3 leave the menu open, so its callback runs in closeModals(), after this lambda returned. A
                // reference to a local wrote into the message loop's own frame there: "stack smashing detected" on CI, 191o)
                const auto picked = std::make_shared<int> (-1);
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&ui), [picked] (int r) { *picked = r; });
                auto* m = juce::Component::getCurrentlyModalComponent();
                keyUsed = m != nullptr && m->keyPressed (key);
                // (read at once: the menu's own close is synchronous; on a CI runner, where LYNX is not the foreground
                // app, JUCE's menu timer closes any menu soon after, so a later look would see it closed anyway)
                closed = m != nullptr && juce::Component::getCurrentlyModalComponent() == nullptr;
                settle (80);
                return *picked;
            };

            for (const auto& [key, action, label] : { std::tuple { ctrlZ, std::string ("edit.undo"), juce::String ("Ctrl+Z") },
                                                     std::tuple { f9, std::string(), juce::String ("F9") } })
            {
                ran.clear();
                seen.clear();
                bool closed = false, used = false;
                const auto picked = pressInMenu (key, closed, used);
                const auto reached = seen.contains (key.getTextDescription());
                check ("B.1 " + label + " in an open menu: the menu closes (nothing picked) and the key reaches the window, as with no menu",
                       used && closed && picked == 0 && reached && ! ran.empty() && (action.empty() || ran.front() == action),
                       "closed " + juce::String ((int) closed) + ", picked " + juce::String (picked) + ", keys " + seen.joinIntoString (",")
                           + ", ran " + juce::String (ran.empty() ? "-" : ran.front()));
                closeModals();
            }
            {
                seen.clear();
                bool closed = false, used = false;
                pressInMenu (plainQ, closed, used);
                check ("B.2 a plain key stays the menu's: the menu stays open, the window gets nothing", ! closed && seen.isEmpty(),
                       "closed " + juce::String ((int) closed) + ", keys " + seen.joinIntoString (","));
                closeModals();
            }
            {
                inputextras::menuShortcuts = false;
                ran.clear();
                seen.clear();
                bool closed = false, used = false;
                pressInMenu (ctrlZ, closed, used);
                check ("B.3 the extra off (FL-exact): Ctrl+Z in an open menu does nothing, as in FL Studio", ! closed && seen.isEmpty() && ran.empty(),
                       "closed " + juce::String ((int) closed) + ", keys " + seen.joinIntoString (","));
                closeModals();
                inputextras::menuShortcuts = true;
            }
            closeModals();
            ui.removeFromDesktop();
            settle (20);
        }

        // ---- C. #531: FL's "Infinite" in the Note inspector
        {
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.patterns.clear();
            Pattern p;
            p.name = "Keys";
            for (int k = 0; k < 3; ++k)
            {
                Note n;
                n.key = 48 + 12 * k;
                n.start = (std::int64_t) k * ppq;
                n.length = k == 0 ? ticksPerStep : 12;
                n.held = k == 0; // (note 0: one of no length, as an .flp length 0 note)
                n.velocity = 0.8f;
                p.notes.push_back (n);
            }
            p.sortNotes();
            song.patterns.push_back (p);
            song.currentPattern = 0;
            offline.setSong (song);
            const auto notes = [&offline] { return offline.getSong().patterns[0].notes; };
            const auto find = [] (juce::Component& root, const juce::String& id) -> juce::Component* {
                std::function<juce::Component* (juce::Component&)> walk = [&] (juce::Component& c) -> juce::Component* {
                    if (c.getComponentID() == id)
                        return &c;
                    for (auto* child : c.getChildren())
                        if (auto* f = walk (*child))
                            return f;
                    return nullptr;
                };
                return walk (root);
            };
            const auto lengthText = [&] (juce::Component& inspector) {
                auto* e = dynamic_cast<juce::TextEditor*> (find (inspector, "noteInspector.length"));
                return e != nullptr ? e->getText() : juce::String ("<none>");
            };

            {
                auto inspector = makeNoteInspector (offline, { 0 }, 0);
                auto* button = dynamic_cast<juce::ToggleButton*> (find (*inspector, "noteInspector.infinite"));
                check ("C.1 a note of no length: Length shows FL's \"Infinite\", the Infinite button is on",
                       lengthText (*inspector) == tr ("Infinite") && button != nullptr && button->getToggleState(), lengthText (*inspector));
            }
            {
                auto inspector = makeNoteInspector (offline, { 1 }, 1);
                auto* button = dynamic_cast<juce::ToggleButton*> (find (*inspector, "noteInspector.infinite"));
                auto* apply = dynamic_cast<juce::Button*> (find (*inspector, "noteInspector.apply"));
                const auto before = lengthText (*inspector);
                if (button != nullptr && apply != nullptr)
                {
                    button->triggerClick();
                    settle (20);
                    const auto shown = lengthText (*inspector);
                    apply->triggerClick();
                    settle (20);
                    const auto n = notes()[1];
                    check ("C.2 the Infinite button on a 12-tick note: Length shows \"Infinite\", Apply makes it a note of no length (start, key kept)",
                           ! before.contains (tr ("Infinite")) && shown == tr ("Infinite") && nolength::is (n) && n.start == ppq && n.key == 60,
                           before + " -> " + shown + ", held " + juce::String ((int) n.held) + ", length " + juce::String (n.length));
                }
                else
                    check ("C.2 the Infinite button and Apply exist", false);
            }
            {
                auto inspector = makeNoteInspector (offline, { 2 }, 2);
                auto* e = dynamic_cast<juce::TextEditor*> (find (*inspector, "noteInspector.length"));
                auto* apply = dynamic_cast<juce::Button*> (find (*inspector, "noteInspector.apply"));
                if (e != nullptr && apply != nullptr)
                {
                    e->setText ("0:00:00"); // (FL's gesture: its Duration wheel turned down to 0)
                    apply->triggerClick();
                    settle (20);
                    check ("C.3 a length of 0 typed (FL's Duration at 0): a note of no length", nolength::is (notes()[2]));
                }
                else
                    check ("C.3 the Length field exists", false);
            }
            {
                auto inspector = makeNoteInspector (offline, { 0 }, 0);
                auto* e = dynamic_cast<juce::TextEditor*> (find (*inspector, "noteInspector.length"));
                auto* apply = dynamic_cast<juce::Button*> (find (*inspector, "noteInspector.apply"));
                if (e != nullptr && apply != nullptr)
                {
                    e->setText ("0:00:24");
                    apply->triggerClick();
                    settle (20);
                    const auto n = notes()[0];
                    check ("C.4 a length typed for a note of no length: an ordinary note of that length", ! nolength::is (n) && ! n.held && n.length == 24,
                           "held " + juce::String ((int) n.held) + ", length " + juce::String (n.length));
                }
                else
                    check ("C.4 the Length field exists", false);
            }
            {
                // two notes at once (notes 1 and 2 are of no length now): the button off makes both ordinary, one undo brings them back
                auto inspector = makeNoteInspector (offline, { 1, 2 }, 1);
                auto* button = dynamic_cast<juce::ToggleButton*> (find (*inspector, "noteInspector.infinite"));
                auto* apply = dynamic_cast<juce::Button*> (find (*inspector, "noteInspector.apply"));
                if (button != nullptr && apply != nullptr && button->getToggleState())
                {
                    button->triggerClick();
                    apply->triggerClick();
                    settle (20);
                    const auto off = ! nolength::is (notes()[1]) && ! nolength::is (notes()[2]);
                    offline.undo();
                    const auto back = nolength::is (notes()[1]) && nolength::is (notes()[2]);
                    check ("C.5 two notes: the Infinite button off makes both ordinary notes, one undo makes them notes of no length again", off && back);
                }
                else
                    check ("C.5 the Infinite button shows the two notes' state", false);
            }
        }
        closeModals();
        return result;
#endif
    }

    // --round191jshot <prefix>: the LYNX side of the #531 pair shot (100 % and 150 %): the Note inspector of a note of no length
    // (FL: "Step properties", Duration "Infinite") and of an ordinary 12-tick note (FL: Duration 0:00:12)
    bool runRound191jShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        AudioEngine offline (false);
        auto song = Song::makeDefault();
        song.patterns.clear();
        Pattern p;
        p.name = "Keys";
        for (int k = 0; k < 2; ++k)
        {
            Note n;
            n.key = 36; // (FL's shot: inf531.flp's note, C3 at 1:03:00; FL's 0:00:12 = 12 of FL's 96 ticks a beat)
            n.start = (std::int64_t) k * 4 * ppq + 2 * ticksPerStep;
            n.length = k == 0 ? ticksPerStep : ppq / 8;
            n.held = k == 0;
            n.velocity = 100.0f / 128.0f;
            p.notes.push_back (n);
        }
        p.sortNotes();
        song.patterns.push_back (p);
        song.currentPattern = 0;
        offline.setSong (song);
        bool ok = true;
        for (const auto& [index, name] : { std::pair { 0, juce::String ("infinite") }, std::pair { 1, juce::String ("12ticks") } })
        {
            auto inspector = makeNoteInspector (offline, { index }, index);
            if (inspector == nullptr)
                return false;
            savePng (shot::snapshot (*inspector), prefix + "-" + name + ".png");
            savePng (inspector->createComponentSnapshot (inspector->getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
            ok = ok && juce::File (prefix + "-" + name + ".png").existsAsFile();
        }
        return ok;
    }
