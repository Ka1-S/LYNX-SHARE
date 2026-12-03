    // Round 190up (PR #384, DERALKERAL: "Piano roll: Shift+click adds, and a View option for the Shift selection box").
    // FL 2026's Piano roll, checked live in round 190up (shots raw/f04-f21, g02-g07, h0-h2 of /mnt/e/lynx-work/pr384_190up):
    //  - Select tool: a click selects the note alone; Shift+click adds an unselected note and TAKES OUT a selected one;
    //    Shift+click on empty space keeps the selection; a plain click there clears it; a Shift box adds its notes or
    //    takes them out, as the first note it takes in was; Shift+press on a note and drag draws the box (nothing moves);
    //  - every tool: Ctrl+click selects that note alone (also when it is selected); Ctrl+Shift+click toggles it;
    //    Ctrl+drag from a note draws a box;
    //  - Draw tool: Shift+click on empty space adds a note (stretch mode), Shift+press on a note drags a copy.
    // So the PR's "Shift+click only adds" changes FL's Shift: it is now part of the PR's opt-in LYNX extra (View menu and
    // Settings › LYNX extras, "pianoRoll.shiftSelectsInDraw", off), with the PR's "Shift selects with the Draw tool".
    // Included in the app class of Main.cpp; --round190uptest <report> [<shot prefix>] and --selftest "round190up".
    juce::String round190upCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        const auto motionWas = std::exchange (ui::motion::enabled(), false);
        const auto extraWas = std::exchange (PianoRollComponent::shiftSelectsInDraw, false);
        const auto modsWere = juce::ModifierKeys::currentModifiers;

        // --- the extra: listed, off by default and in FL-exact, kept under the PR's key ------------------------------------
        {
            const extras::Item* item = nullptr;
            for (const auto& i : extras::items)
                if (i.id == "pianoRoll.shiftSelectsInDraw")
                    item = &i;
            check ("Settings › LYNX extras lists \"Shift selects with the Draw tool too, and only adds (LYNX)\"",
                   item != nullptr && item->title == "Shift selects with the Draw tool too, and only adds (LYNX)" && item->section == "Piano Roll");
            check ("the extra is off by default and in FL-exact", ! extras::defaultOn ("pianoRoll.shiftSelectsInDraw") && ! extras::flExactOn ("pianoRoll.shiftSelectsInDraw"));
            check ("the extra is kept as ui-options.txt prShiftSelectInDraw (the PR's key)", item != nullptr && extras::uiKeyOf (*item) == "prShiftSelectInDraw");
            check ("its key map action exists (Manage shortcuts)", keys::findAction ("pianoRoll.shiftSelectsInDraw") != nullptr);
        }

        const auto bar = (std::int64_t) 4 * ppq;
        const auto beat = (std::int64_t) ppq;
        // the FL session's four notes (FL names, C5 = 60): A C#5, B G#4 (bar 1), C D#4, D G#4 (bar 2)
        const std::vector<std::pair<std::int64_t, int>> layout { { beat / 2, 61 }, { 2 * beat, 56 }, { bar + beat / 2, 51 }, { bar + 2 * beat + beat / 2, 56 } };
        const auto fourNotes = [&] {
            std::vector<Note> notes;
            for (const auto& [start, key] : layout)
            {
                Note n;
                n.channel = 0;
                n.start = start;
                n.length = beat / 2;
                n.key = key;
                notes.push_back (n);
            }
            return notes;
        };
        AudioEngine engine (false);
        {
            auto song = Song::makeDefault();
            song.currentPattern = 0;
            song.patterns.front().notes = fourNotes();
            engine.setSong (song);
        }
        engine.setSelectedChannel (0);
        engine.dispatchPendingMessages();
        PianoRollComponent roll (engine);
        roll.setBounds (0, 0, 1100, 460);
        roll.setVisible (true);
        roll.setViewForTests (0.0, 18, 56); // (FL's 18 px rows in the session)
        engine.dispatchPendingMessages();

        const auto notes = [&engine] { return engine.getSong().patterns.front().notes; };
        const auto reset = [&] (std::vector<int> selection) {
            engine.editSong ([&] (Song& s) { s.patterns.front().notes = fourNotes(); }, false);
            engine.dispatchPendingMessages();
            roll.setSelectionForSnapshot (selection);
        };
        const auto sel = [&roll] {
            auto s = roll.selectionForTests();
            std::sort (s.begin(), s.end());
            return s;
        };
        const auto names = [] (const std::vector<int>& s) {
            juce::String out;
            for (auto i : s)
                out << (out.isEmpty() ? "" : ",") << juce::String::charToString ((juce::juce_wchar) ('A' + i));
            return out.isEmpty() ? juce::String ("none") : out;
        };
        const auto at = [&] (int note) { // the middle of note A..D
            const auto& [start, key] = layout[(std::size_t) note];
            return roll.pointForTests (start + beat / 4, key);
        };
        const auto empty = roll.pointForTests (3 * beat + beat / 4, 58); // (no note there; in the grid, under the ruler)
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto ev = [&] (juce::Point<int> p, juce::ModifierKeys mods, juce::Point<int> down, bool dragged) {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &roll, &roll, now, down.toFloat(), now, 1, dragged);
        };
        const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
        const auto shift = left.withFlags (juce::ModifierKeys::shiftModifier);
        const auto ctrl = left.withFlags (juce::ModifierKeys::commandModifier); // (FL's Ctrl: Cmd on a Mac, ui/FlMods.h)
        const auto ctrlShift = ctrl.withFlags (juce::ModifierKeys::shiftModifier);
        const auto click = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
            roll.mouseDown (ev (p, mods, p, false));
            roll.mouseUp (ev (p, mods.withoutMouseButtons(), p, false));
            engine.dispatchPendingMessages();
        };
        const auto dragFrom = [&] (juce::Point<int> a, juce::Point<int> b, juce::ModifierKeys mods) {
            roll.mouseDown (ev (a, mods, a, false));
            for (int i = 1; i <= 6; ++i)
                roll.mouseDrag (ev (a + (b - a) * i / 6, mods, a, true));
            roll.mouseUp (ev (b, mods.withoutMouseButtons(), a, true));
            engine.dispatchPendingMessages();
        };
        const auto shot = [&] (const juce::String& name) {
            if (shots.isNotEmpty())
                savePng (shot::snapshot (roll), shots + "-" + name + ".png");
        };
        const auto hintWith = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
            juce::ModifierKeys::currentModifiers = mods.withoutMouseButtons();
            const auto h = roll.hintAt (p);
            juce::ModifierKeys::currentModifiers = modsWere;
            return h.text;
        };
        using V = std::vector<int>;
        constexpr int A = 0, B = 1, C = 2, D = 3;
        // a box from the empty space above-left of `first` to below-right of `last` (the box meets `first` first)
        const auto boxOver = [&] (int first, int last, juce::ModifierKeys mods) {
            const auto a = at (first) + juce::Point<int> (-30, -12), b = at (last) + juce::Point<int> (30, 12);
            dragFrom (a, b, mods);
        };

        // --- FL's Select tool (the default: the extra off) -------------------------------------------------------------------
        roll.setToolForSnapshot (EditTool::lasso);
        reset ({});
        click (at (A), left);
        check ("Select: a click selects the note alone (FL f04)", sel() == V { A }, names (sel()));
        shot ("01-select-click-a");
        click (at (B), shift);
        check ("Select: Shift+click adds an unselected note (FL f05)", sel() == V { A, B }, names (sel()));
        shot ("02-select-shift-click-b");
        click (at (B), shift);
        check ("Select: Shift+click takes a selected note out, as FL 2026 (f06; the PR's add-only is the extra)", sel() == V { A }, names (sel()));
        shot ("03-select-shift-click-b-again");
        click (empty, shift);
        check ("Select: Shift+click on empty space keeps the selection (FL f07)", sel() == V { A }, names (sel()));
        click (empty, left);
        check ("Select: a click on empty space clears the selection (FL f12)", sel().empty(), names (sel()));
        reset ({ A, B });
        boxOver (B, C, shift);
        check ("Select: a Shift box whose first note was selected takes its notes out (FL g03: A,B -> A)", sel() == V { A }, names (sel()));
        shot ("04-select-shift-box-takes-out");
        reset ({ A });
        boxOver (B, C, shift);
        check ("Select: a Shift box whose first note was unselected adds its notes", sel() == V { A, B, C }, names (sel()));
        reset ({ C });
        boxOver (B, C, ctrlShift);
        check ("Ctrl+Shift box: the first note unselected adds, the selected one stays (FL h1: C -> B,C)", sel() == V { B, C }, names (sel()));
        reset ({ A });
        {
            const auto before = notes();
            dragFrom (at (D), at (D) + juce::Point<int> (80, 30), shift);
            check ("Select: Shift+press on a note and drag draws the box, nothing moves (FL g04: A -> A,D)",
                   sel() == V { A, D } && notes() == before, names (sel()));
        }

        // --- Ctrl, in the Select and the Draw tool ---------------------------------------------------------------------------
        for (const auto tool : { EditTool::lasso, EditTool::pencil })
        {
            const juce::String t (tool == EditTool::lasso ? "Select" : "Draw");
            roll.setToolForSnapshot (tool);
            reset ({ A });
            click (at (C), ctrl);
            check (t + ": Ctrl+click selects the note alone (FL f08, f14)", sel() == V { C }, names (sel()));
            if (tool == EditTool::pencil)
                shot ("05-draw-ctrl-click-c");
            click (at (C), ctrl);
            check (t + ": Ctrl+click on the selected note keeps it selected alone (FL f15)", sel() == V { C }, names (sel()));
            click (at (B), ctrlShift);
            check (t + ": Ctrl+Shift+click adds an unselected note (FL f16)", sel() == V { B, C }, names (sel()));
            click (at (B), ctrlShift);
            check (t + ": Ctrl+Shift+click takes a selected note out (FL f17)", sel() == V { C }, names (sel()));
            const auto before = notes();
            dragFrom (at (A), at (B) + juce::Point<int> (20, 10), ctrl);
            check (t + ": Ctrl+drag from a note draws a new box, nothing moves (FL f18: C -> A,B)", sel() == V { A, B } && notes() == before, names (sel()));
        }

        // --- the Draw tool's Shift: FL's stretch mode and copy --------------------------------------------------------------
        roll.setToolForSnapshot (EditTool::pencil);
        reset ({});
        click (empty, shift);
        check ("Draw: Shift+click on empty space adds a note (FL f19)", notes().size() == 5);
        shot ("06-draw-shift-click-adds");
        reset ({});
        click (at (B), shift);
        check ("Draw: Shift+click on a note makes a copy (FL f20, \"piano roll clone note\")", notes().size() == 5);
        check ("hint: Draw + Shift over empty space tells the note it adds, not a selection box",
               hintWith (empty, shift) == actionHint (gesture::Action::create, false), hintWith (empty, shift));
        roll.setToolForSnapshot (EditTool::lasso);
        reset ({});
        check ("hint: the Select tool says Shift adds or takes out (FL's toggle)",
               hintWith (empty, shift) == tr ("[LMB] drag draws a selection box  [Shift] adds or takes out"), hintWith (empty, shift));

        // --- the LYNX extra on: the PR's behaviour -----------------------------------------------------------------------
        check ("View menu: the extra's item, unticked", [&] {
            const auto menu = roll.getViewMenuForSnapshot();
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text.startsWith (tr ("Shift selects with the Draw tool too, and only adds (LYNX)")))
                    return ! it.getItem().isTicked;
            return false;
        }());
        check ("View menu item switches it on (runAction)", roll.runAction ("pianoRoll.shiftSelectsInDraw") && PianoRollComponent::shiftSelectsInDraw);
        if (shots.isNotEmpty())
            saveMenus (juce::StringArray { tr ("View") }, std::vector<juce::PopupMenu> { roll.getViewMenuForSnapshot() }, shots + "-07-view-menu.png");
        reset ({ A, B });
        click (at (B), shift);
        check ("extra on, Select: Shift+click on a selected note keeps it (the PR: only adds)", sel() == V { A, B }, names (sel()));
        click (at (C), shift);
        check ("extra on, Select: Shift+click adds", sel() == V { A, B, C }, names (sel()));
        click (at (B), ctrlShift);
        check ("extra on: Ctrl+Shift+click still takes a note out", sel() == V { A, C }, names (sel()));
        reset ({ A, B });
        boxOver (B, C, shift);
        check ("extra on, Select: a Shift box only adds", sel() == V { A, B, C }, names (sel()));
        roll.setToolForSnapshot (EditTool::pencil);
        reset ({ A });
        click (empty, shift);
        check ("extra on, Draw: Shift+click on empty space adds no note and keeps the selection", notes().size() == 4 && sel() == V { A }, names (sel()));
        click (at (C), shift);
        check ("extra on, Draw: Shift+click on a note adds it to the selection, no copy", notes().size() == 4 && sel() == V { A, C }, names (sel()));
        reset ({});
        dragFrom (at (B) + juce::Point<int> (-30, -12), at (C) + juce::Point<int> (30, 12), shift);
        check ("extra on, Draw: Shift+drag draws a selection box, no note", notes().size() == 4 && sel() == V { B, C }, names (sel()));
        shot ("08-extra-draw-shift-box");
        check ("extra on, hint: Draw + Shift says selection box", hintWith (empty, shift) == actionHint (gesture::Action::boxSelect, false), hintWith (empty, shift));
        roll.setToolForSnapshot (EditTool::brush);
        reset ({});
        click (empty, shift);
        check ("extra on, Paint: Shift keeps FL's Paint (a note, no box)", notes().size() == 5);
        check ("View menu item switches it off again", roll.runAction ("pianoRoll.shiftSelectsInDraw") && ! PianoRollComponent::shiftSelectsInDraw);

        PianoRollComponent::shiftSelectsInDraw = extraWas;
        ui::motion::enabled() = motionWas;
        juce::ModifierKeys::currentModifiers = modsWere;
        return result;
    }
