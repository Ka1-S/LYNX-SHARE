    // Round 190ve (rollup 0.1.34, QUEUE 0.1.34 item 33): JUCE fix 66, the arrow keys scroll a long menu.
    //  JUCE 8.0.4's selectNextItem only highlighted the next row: Down past the last row in view highlighted rows off screen
    //  (any menu or list taller than the screen: a long plugin list, a ComboBox list), and Up past the first one did the same
    //  above. The highlighted row is now brought into view the way the keys' type-to-jump is (JUCE fix 65,
    //  ensureItemComponentIsVisible with wantedY < 0: only the rows scroll, the row ends clear of the scroll zones). Found by
    //  round 190vc (0.1.33); cmake/LynxPatchJuce.cmake, fix 66.
    //  1. a one-column menu of 400 rows: every Down from the first row to the last, the wrap to the first, the wrap back to
    //     the last and Up over 60 rows leave the highlighted row in view; Return picks the row the keys reached;
    //  2. a ComboBox list of 400 rows opened on its selected row 200 (its window cut at the top: its first rows open over the
    //     box, fix 65's case): Down over 60 rows keeps the row in view; Return picks it.
    // Included in the app class of Main.cpp; --round190vetest <report> and --selftest "round190ve".
    juce::String round190veCheck (juce::String& log)
    {
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        (void) check;
        log << "skipped on this platform (the check pumps the message queue)\n";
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
        const auto closeModals = [&settle] {
            juce::PopupMenu::dismissAllActiveMenus();
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (40);
        };
        // the menu window's rows (its children, in order) wholly inside the window and clear of its scroll zones (JUCE's 24 px
        // at the top while rows are hidden above, at the bottom while rows are hidden below), as round 190us measures them
        const auto rowsInView = [] (juce::Component& m) {
            std::pair<int, int> range { -1, -1 };
            const auto n = m.getNumChildComponents();
            auto area = m.getLocalBounds();
            if (n > 0 && ! area.contains (m.getChildComponent (0)->getBounds()))
                area.removeFromTop (24);
            if (n > 0 && ! m.getLocalBounds().contains (m.getChildComponent (n - 1)->getBounds()))
                area.removeFromBottom (24);
            for (int i = 0; i < n; ++i)
                if (area.contains (m.getChildComponent (i)->getBounds()))
                    range = { range.first < 0 ? i : range.first, i };
            return range;
        };
        const auto rangeText = [] (std::pair<int, int> r) { return juce::String (r.first) + ".." + juce::String (r.second); };
        constexpr int rows = 400;
        const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const auto screen = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1024, 720);
        log << "     screen work area " << screen.toString() << "\n";
        closeModals();

        // keys pressed on the open menu window `m`, the row each one should highlight (`expect`, updated); every press whose
        // row is not in view afterwards is counted in `off` (the first few logged)
        struct Walk { int presses = 0, off = 0; juce::String firstOff; };
        const auto press = [&rowsInView, &rangeText] (juce::Component& m, int key, int& expect, Walk& walk) {
            m.keyPressed (juce::KeyPress (key));
            expect = key == juce::KeyPress::downKey ? (expect + 1) % rows : (expect + rows - 1) % rows;
            const auto view = rowsInView (m);
            ++walk.presses;
            if (expect < view.first || expect > view.second)
            {
                if (++walk.off <= 3)
                    walk.firstOff << (walk.firstOff.isEmpty() ? "" : "; ") << "row " << expect << " with " << rangeText (view) << " in view";
            }
        };

        // --- 1. a one-column menu of 400 rows ------------------------------------------------------------------------
        {
            juce::Component host;
            host.setSize (240, 30);
            host.getProperties().set ("lynxOneColumnMenu", true); // (fix 42: not split into FL's two columns)
            host.setOpaque (true);
            host.addToDesktop (juce::ComponentPeer::windowIsTemporary);
            host.setTopLeftPosition (screen.getX() + 40, screen.getY() + 40);
            host.setVisible (true);
            settle (60);
            juce::PopupMenu menu;
            for (int i = 1; i <= rows; ++i)
                menu.addItem (i, "Row " + juce::String (i));
            const auto picked = std::make_shared<int> (-1); // (shared with the menu's callback, which may outlive this block)
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&host).withMaximumNumColumns (1),
                                [picked] (int r) { *picked = r; });
            // (no message loop until the keys are pressed: the timer would highlight the row under the pointer)
            auto* m = juce::Component::getCurrentlyModalComponent();
            const auto shownRows = m != nullptr ? m->getNumChildComponents() : 0;
            const auto start = m != nullptr ? rowsInView (*m) : std::pair<int, int> { -1, -1 };
            check ("1.0 a menu of 400 rows opens in one column, taller than the screen (rows hidden below)",
                   m != nullptr && shownRows == rows && start.first == 0 && start.second > 0 && start.second < rows - 1,
                   m != nullptr ? juce::String (shownRows) + " rows, " + rangeText (start) + " in view, window " + m->getScreenBounds().toString() : juce::String ("no menu"));
            if (m != nullptr && shownRows == rows && start.second > 0 && start.second < rows - 1)
            {
                int expect = -1; // (nothing highlighted yet: the first Down highlights row 0)
                Walk down;
                for (int k = 0; k < rows; ++k)
                    press (*m, juce::KeyPress::downKey, expect, down);
                const auto atLast = rowsInView (*m);
                log << "     Down x " << down.presses << ": row " << expect << ", rows in view " << rangeText (atLast) << ", window "
                    << m->getScreenBounds().toString() << "\n";
                check ("1.1 Down from the first row to the last: the highlighted row is in view after every press (the menu scrolls)",
                       down.off == 0 && expect == rows - 1, juce::String (down.off) + " of " + juce::String (down.presses) + " off screen" + (down.off > 0 ? ": " + down.firstOff : juce::String()));
                Walk wrap;
                press (*m, juce::KeyPress::downKey, expect, wrap);
                check ("1.2 Down on the last row wraps to the first, and the menu scrolls back to the top", wrap.off == 0 && expect == 0,
                       rangeText (rowsInView (*m)) + " in view" + (wrap.off > 0 ? ": " + wrap.firstOff : juce::String()));
                Walk back;
                press (*m, juce::KeyPress::upKey, expect, back);
                check ("1.3 Up on the first row wraps to the last, and the menu scrolls to the bottom", back.off == 0 && expect == rows - 1,
                       rangeText (rowsInView (*m)) + " in view" + (back.off > 0 ? ": " + back.firstOff : juce::String()));
                Walk up;
                for (int k = 0; k < 60; ++k)
                    press (*m, juce::KeyPress::upKey, expect, up);
                check ("1.4 Up over 60 rows past the first row in view: the highlighted row is in view after every press",
                       up.off == 0, juce::String (up.off) + " of " + juce::String (up.presses) + " off screen, row " + juce::String (expect) + ", "
                                        + rangeText (rowsInView (*m)) + " in view" + (up.off > 0 ? ": " + up.firstOff : juce::String()));
                m->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
                settle (80);
                check ("1.5 Return picks the row the keys reached (the rows counted above are the highlighted ones)", *picked == expect + 1,
                       "picked " + juce::String (*picked) + ", expected " + juce::String (expect + 1));
            }
            closeModals();
            host.removeFromDesktop();
        }

        // --- 2. a ComboBox list of 400 rows, opened on its selected row (its window cut at the top) -------------------
        {
            juce::Component host;
            host.setSize (300, 60);
            juce::ComboBox box;
            for (int i = 1; i <= rows; ++i)
                box.addItem ("Choice " + juce::String (i), i);
            box.setSelectedId (rows / 2, juce::dontSendNotification);
            box.setBounds (20, 16, 240, 26);
            host.addAndMakeVisible (box);
            host.setOpaque (true);
            host.addToDesktop (juce::ComponentPeer::windowIsTemporary);
            host.setTopLeftPosition (screen.getX() + 40, screen.getCentreY() - 30);
            host.setVisible (true);
            settle (60);
            box.showPopup();
            auto* m = juce::Component::getCurrentlyModalComponent();
            const auto shownRows = m != nullptr ? m->getNumChildComponents() : 0;
            const auto start = m != nullptr ? rowsInView (*m) : std::pair<int, int> { -1, -1 };
            int expect = rows / 2 - 1; // (the list opens on its selected row: index 199)
            check ("2.0 the list opens on its selected row, rows hidden above and below",
                   m != nullptr && shownRows == rows && start.first > 0 && start.second < rows - 1 && expect >= start.first && expect <= start.second,
                   m != nullptr ? juce::String (shownRows) + " rows, " + rangeText (start) + " in view, window " + m->getScreenBounds().toString() : juce::String ("no list"));
            if (m != nullptr && shownRows == rows && start.first > 0 && start.second < rows - 1)
            {
                Walk down;
                for (int k = 0; k < 60; ++k)
                    press (*m, juce::KeyPress::downKey, expect, down);
                log << "     Down x " << down.presses << ": row " << expect << ", rows in view " << rangeText (start) << " -> " << rangeText (rowsInView (*m))
                    << ", window " << m->getScreenBounds().toString() << "\n";
                check ("2.1 Down over 60 rows past the last row in view: the highlighted row is in view after every press",
                       down.off == 0 && expect > start.second, juce::String (down.off) + " of " + juce::String (down.presses) + " off screen"
                                                                  + (down.off > 0 ? ": " + down.firstOff : juce::String()));
                m->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
                settle (80);
                check ("2.2 Return picks the row the keys reached", box.getSelectedId() == expect + 1 && juce::Component::getCurrentlyModalComponent() == nullptr,
                       "selected " + juce::String (box.getSelectedId()) + ", expected " + juce::String (expect + 1));
            }
            closeModals();
            host.removeFromDesktop();
        }

        closeModals();
        check ("3.0 no menu or window is left open", juce::Component::getCurrentlyModalComponent() == nullptr && juce::PopupMenu::dismissAllActiveMenus() == false);
        return result;
#endif
    }
