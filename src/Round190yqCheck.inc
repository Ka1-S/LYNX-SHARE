    // Round 190yq (0.1.35, audit batch B13 "UI text and window behaviour" + B5 docs): FL's Picker panel › Show empty
    // patterns (off: blank patterns are left out of the Picker, as FL), the row under the mouse lit in LYNX's own lists
    // (ui/RowHover.h; the Shortcuts list here), Edison's Trim (Ctrl+Del) and Insert silence (Ins) keys in the Audio editor's
    // menu, and FL's rescan hint in the Plugin manager. Included in the app class of Main.cpp; --round190yqtest <report>
    // [<shot prefix>] and --selftest "round190yq". Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String yqShots;
    void yqSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (yqShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (yqShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190yqCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        yqShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto findItem = [] (const juce::PopupMenu& menu, const juce::String& text) {
            std::optional<juce::PopupMenu::Item> found;
            std::function<void (const juce::PopupMenu&)> walk = [&] (const juce::PopupMenu& m) {
                for (juce::PopupMenu::MenuItemIterator it (m); it.next() && ! found;)
                {
                    const auto& item = it.getItem();
                    if (item.subMenu != nullptr)
                        walk (*item.subMenu);
                    else if (item.text.upToFirstOccurrenceOf ("\t", false, false) == text)
                        found = item;
                }
            };
            walk (menu);
            return found;
        };

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (findItem);
        log << "the window part skipped on this platform (the check pumps the message queue)\n";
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
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto layoutBefore = layoutstyle::current();
        const auto showEmptyBefore = PatternPicker::showEmptyPatterns;

        // ---- FL's Picker panel › Show empty patterns (ledger C-patterns 6d1565; FL captures 190yq g05-g12)
        {
            AudioEngine offline (false);
            auto song = makeNewProject();
            song.patterns.resize (5);
            song.patterns[0].name = "Pattern 1";
            Note n;
            song.patterns[0].notes.push_back (n);
            song.patterns[1].name = "Pattern 2"; // empty, its number for a name: hidden
            song.patterns[2].name = "Zed";       // empty but renamed: listed
            song.patterns[3].name = "Pattern 4"; // empty: hidden
            song.patterns[4].name = "Pattern 5"; // empty: hidden
            song.currentPattern = 0;
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            MainComponent ui (offline, false);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            ui.setSize (1400, 820);
            const auto pump = [&] {
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                settle (40);
            };
            ui.selectTabForSnapshot (2);
            pump();
            auto& picker = ui.getPickerForSnapshot();
            picker.setView (0);
            PatternPicker::showEmptyPatterns = false;
            picker.repaint();
            pump();
            const auto hidden = picker.listedRowsForSnapshot();
            check ("Show empty patterns off: the Picker lists the pattern with notes and the renamed one", hidden == 2, juce::String (hidden));
            check ("the empty Pattern 2 is not listed", picker.rowCentreForSnapshot (1) < 0);
            const auto menuOff = picker.pickerMenu();
            const auto itemOff = findItem (menuOff, tr ("Show empty patterns"));
            check ("the Picker menu has FL's Show empty patterns, unticked", itemOff.has_value() && ! itemOff->isTicked);
            const auto pickerArea = [&picker] { return picker.getLocalBounds().withHeight (juce::jmin (picker.getHeight(), 300)); };
            yqSnap (picker, pickerArea(), "picker-empty-hidden");
            if (itemOff && itemOff->action)
                itemOff->action();
            pump();
            const auto shownRows = picker.listedRowsForSnapshot();
            check ("ticked: every pattern is listed", PatternPicker::showEmptyPatterns && shownRows == 5, juce::String (shownRows));
            check ("ticked in the menu now", [&] { const auto i = findItem (picker.pickerMenu(), tr ("Show empty patterns")); return i && i->isTicked; }());
            yqSnap (picker, pickerArea(), "picker-empty-shown");
            PatternPicker::showEmptyPatterns = false;
            offline.editSong ([] (Song& s) { s.currentPattern = 3; }, false); // the empty pattern being edited stays listed (FL g09)
            pump();
            picker.repaint();
            pump();
            check ("the current empty pattern stays listed", picker.rowCentreForSnapshot (3) >= 0 && picker.listedRowsForSnapshot() == 3,
                   juce::String (picker.listedRowsForSnapshot()));
        }
        PatternPicker::showEmptyPatterns = showEmptyBefore;
        layoutstyle::setCurrent (layoutBefore);

        // ---- the row under the mouse in the Shortcuts list (audit K-feedback 2456cc, ui/RowHover.h)
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (760, 520);
            panel->setVisible (true);
            panel->addToDesktop (0);
            settle (60);
            juce::ListBox* list = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (list == nullptr)
                        list = dynamic_cast<juce::ListBox*> (child);
                    if (list == nullptr)
                        find (*child);
                }
            };
            find (*panel);
            auto* peer = panel->getPeer();
            check ("the Shortcuts list is on the desktop", list != nullptr && peer != nullptr);
            if (list != nullptr && peer != nullptr && list->getListBoxModel() != nullptr && list->getListBoxModel()->getNumRows() > 6)
            {
                const auto pixelOf = [&] (int row) {
                    const auto r = list->getRowPosition (row, true);
                    const auto im = list->createComponentSnapshot (r, true, 1.0f);
                    return im.getPixelAt (2, 2);
                };
                const auto before = pixelOf (4);
                const auto other = pixelOf (2); // (the same alternate-row shade as row 4)
                // (whether the injected move reaches the list at all: on a CI desktop the window may not get it, rollup 190yq
                // Windows run 49198516692; then the hover itself is not what failed)
                struct Count final : juce::MouseListener
                {
                    int moves = 0;
                    void mouseMove (const juce::MouseEvent&) override { ++moves; }
                    void mouseEnter (const juce::MouseEvent&) override { ++moves; }
                } count;
                list->addMouseListener (&count, true);
                const auto centre = list->getRowPosition (4, true).getCentre().withX (40);
                const auto at = peer->globalToLocal (list->localPointToGlobal (centre.toFloat()) * juce::Desktop::getInstance().getGlobalScaleFactor()); // (round 192b: unscaled, as a peer takes them)
                peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at, {}, 1.0f, 0.0f, juce::Time::currentTimeMillis(), {}, 0);
                settle (60);
                list->removeMouseListener (&count);
                const auto lit = pixelOf (4);
                if (count.moves == 0)
                    log << "the Shortcuts list: the injected mouse move did not reach the window on this desktop (hover not checked)\n";
                else if (list->getScreenBounds().contains (juce::Desktop::getMousePosition()))
                    log << "the Shortcuts list: the desktop's own pointer is over the list (its moves win; hover not checked)\n";
                else
                {
                    check ("the row under the mouse is lit, the others not", lit != before && pixelOf (2) == other && before == other,
                           lit.toDisplayString (false) + " / " + before.toDisplayString (false));
                    yqSnap (*panel, {}, "shortcuts-row-hover");
                    const auto away = peer->globalToLocal (list->localPointToGlobal (juce::Point<float> (40.0f, -30.0f)) * juce::Desktop::getInstance().getGlobalScaleFactor());
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, away, {}, 1.0f, 0.0f, juce::Time::currentTimeMillis() + 50, {}, 0);
                    settle (60);
                    check ("the mouse gone: no row lit", pixelOf (4) == before);
                }
            }
            else
                log << "the Shortcuts list: too few rows to check the hover\n";
            panel->removeFromDesktop();
        }

        // ---- Edison's keys in the Audio editor's Edit menu (ledger C-audioEditor f94f7e, Edison_x64.dll WTrimMenu / WSilenceMenu)
        {
            AudioEngine offline (false);
            audioedit::Document doc;
            doc.title = "Tone";
            doc.audio.sampleRate = 44100.0;
            doc.audio.channels.assign (2, std::vector<float> ((std::size_t) 44100, 0.0f));
            if (auto editor = makeAudioEditorForSnapshot (offline, std::move (doc), false))
            {
                editor->setSize (1100, 560);
                const auto menu = audioEditorMainMenuForSnapshot (*editor);
                const auto trim = findItem (menu, tr ("Trim (keep the selection)"));
                const auto silence = findItem (menu, tr ("Insert silence..."));
                check ("Trim shows Edison's Ctrl+Del", trim && trim->text.endsWith ("\tCtrl+Del"), trim ? trim->text : juce::String());
                check ("Insert silence shows Edison's Ins", silence && silence->text.endsWith ("\tIns"), silence ? silence->text : juce::String());
            }
        }

        // ---- FL's rescan hint on the Plugin manager's Rescan all (ledger C-pluginManager 40b5b3, PluginManager.exe)
        {
            AudioEngine offline (false);
            auto panel = makePluginManagerPanel (offline, false);
            panel->setSize (900, 560);
            juce::String tip;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* b = dynamic_cast<juce::Button*> (child); b != nullptr && b->getTooltip() == tr ("Rescan all plugins, even if they were already scanned before"))
                        tip = b->getTooltip();
                    find (*child);
                }
            };
            find (*panel);
            check ("Rescan all carries FL's hint", tip.isNotEmpty());
        }
        juce::ignoreUnused (settle);
        return result;
#endif
    }
