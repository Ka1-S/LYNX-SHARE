    // Round 190tv (issue #364, QUEUE 0.1.33 item 99; FL 2026 live check 12-02, /mnt/e/lynx-work/tempo364_190tv/MEASUREMENTS.md):
    // FL's tempo display (the digit under the pointer picks the unit a drag or a wheel notch moves; 4 px a unit, Ctrl 16),
    // FL's number wheel on the Channel rack's target mixer track box (8 px a step rounded half to even, Ctrl 32; Shift+wheel
    // two, Alt+wheel the next stop: the Master or the last insert), a wheel spin's notches = one undo step (FL merges notches
    // less than 400 ms apart) and FL's History names ("Knob tweak (tempo)"). Through the real components, off screen; no
    // window is opened. Included in the app class of Main.cpp; --round190tvtest <report> and --selftest "round190tv".
    juce::String round190tvCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-6; };

        // ---- the arithmetic (no UI): FL's measured laws
        {
            using namespace controls;
            bool ok = true;
            // whole number: trunc (px / 4), Ctrl trunc (px / 16); counted from the press, linear
            for (const auto& [px, want] : std::vector<std::pair<double, double>> { { 1, 0 }, { 3, 0 }, { 4, -1 }, { 6, -1 }, { 8, -2 }, { 10, -2 },
                                                                                    { 15, -3 }, { 20, -5 }, { 40, -10 }, { 200, -50 } })
                ok = ok && near (flTempoDrag (130.0, -px, 1.0, false), 130.0 + want);
            check ("tempo drag, whole number: 1 BPM every 4 px, cut toward zero (FL wa1-wa40, wb200)", ok);
            ok = near (flTempoDrag (38.0, 18.0, 1.0, false), 42.0) && near (flTempoDrag (105.0, 12.0, 1.0, false), 108.0);
            check ("tempo drag up: 18 px +4, 12 px +3 (FL wbup18, wb1)", ok);
            ok = true;
            for (const auto& [px, want] : std::vector<std::pair<double, double>> { { 15, 0 }, { 16, -1 }, { 31, -1 }, { 32, -2 }, { 47, -2 }, { 48, -3 },
                                                                                    { 59, -3 }, { 100, -6 } })
                ok = ok && near (flTempoDrag (130.0, -px, 1.0, true), 130.0 + want);
            check ("tempo drag, Ctrl: 1 BPM every 16 px, whole BPMs (FL wc*, wd*, we*)", ok);
            check ("tempo drag, hundredths: 0.01 every 4 px (5 px -0.01, 100 px -0.25), Ctrl every 16 (100 px -0.06)",
                   near (flTempoDrag (131.0, -5, 0.01, false), 130.99) && near (flTempoDrag (130.82, -100, 0.01, false), 130.57)
                       && near (flTempoDrag (130.57, -100, 0.01, true), 130.51) && near (flTempoDrag (130.57, -10, 0.01, true), 130.57));
            check ("tempo drag, tenths / thousandths: 8 px = 2 units (FL z6, z7)",
                   near (flTempoDrag (134.602, -8, 0.1, false), 134.402) && near (flTempoDrag (134.402, -8, 0.001, false), 134.4));
            check ("tempo drag keeps the other digits (130.530 - 4 px on the whole number = 129.530, FL y2)",
                   near (flTempoDrag (130.53, -4, 1.0, false), 129.53) && near (flTempoDrag (130.485, -4, 1.0, false), 129.485));
            check ("tempo drag stays in FL's 10-522 BPM", near (flTempoDrag (11.0, -100, 1.0, false), 10.0) && near (flTempoDrag (520.0, 40, 1.0, false), 522.0));
            check ("tempo digit cells: whole / 0.1 / 0.01 / 0.001 and right of it",
                   flTempoUnitAt (-0.5, 6.0) == 1.0 && flTempoUnitAt (0.0, 6.0) == 0.1 && flTempoUnitAt (5.9, 6.0) == 0.1 && flTempoUnitAt (6.0, 6.0) == 0.01
                       && flTempoUnitAt (12.0, 6.0) == 0.001 && flTempoUnitAt (40.0, 6.0) == 0.001);
            check ("tempo wheel: a unit a notch, Shift two", flTempoWheelStep (1.0, false) == 1.0 && flTempoWheelStep (1.0, true) == 2.0
                                                                 && flTempoWheelStep (0.1, true) == 0.2 && flTempoWheelStep (0.001, false) == 0.001);
            // the number wheel: RoundHalfEven (start + px / 8)
            ok = true;
            for (const auto& [px, want] : std::vector<std::pair<double, double>> { { 3, 16 }, { 4, 16 }, { 6, 15 }, { 7, 15 }, { 8, 15 }, { 13, 14 }, { 16, 14 },
                                                                                    { 30, 12 }, { 60, 8 }, { 63, 8 }, { 69, 7 }, { 70, 7 }, { 104, 3 },
                                                                                    { 105, 3 }, { 111, 2 }, { 112, 2 } })
                ok = ok && digitWheelDrag (16.0, -px, false, 0.0, 500.0) == want;
            check ("target box drag from 16: a step every 8 px, half to even (FL q3-q112)", ok);
            check ("target box drag from 15: 4 px 14, 12 px 14, 20 px 12, 36 px 10 (FL h15_*)",
                   digitWheelDrag (15.0, -4, false, 0, 500) == 14 && digitWheelDrag (15.0, -12, false, 0, 500) == 14
                       && digitWheelDrag (15.0, -20, false, 0, 500) == 12 && digitWheelDrag (15.0, -36, false, 0, 500) == 10);
            check ("target box drag up from the Master: 7 / 14 / 21 / 35 px = 1 / 2 / 3 / 4 (FL qu*)",
                   digitWheelDrag (0.0, 7, false, 0, 500) == 1 && digitWheelDrag (0.0, 14, false, 0, 500) == 2 && digitWheelDrag (0.0, 21, false, 0, 500) == 3
                       && digitWheelDrag (0.0, 35, false, 0, 500) == 4);
            check ("target box Ctrl drag: a step every 32 px (FL qc*, hc*)",
                   digitWheelDrag (16.0, -14, true, 0, 500) == 16 && digitWheelDrag (16.0, -16, true, 0, 500) == 16 && digitWheelDrag (16.0, -28, true, 0, 500) == 15
                       && digitWheelDrag (16.0, -48, true, 0, 500) == 14 && digitWheelDrag (16.0, -56, true, 0, 500) == 14);
            check ("target box drag clamped on start + the whole distance (FL v3, v4)",
                   digitWheelDrag (14.0, 60, false, 0, 16) == 16 && digitWheelDrag (16.0, -176, false, 0, 16) == 0);
            check ("target box wheel: 1, Shift 2, Alt the next stop (8 -> 16 -> 16 -> Master)",
                   flDigitWheelValue (1, 1, 0, 500, 16.0, false, false) == 2 && flDigitWheelValue (5, 1, 0, 500, 16.0, true, false) == 7
                       && flDigitWheelValue (8, 1, 0, 500, 16.0, false, true) == 16 && flDigitWheelValue (16, 1, 0, 500, 16.0, false, true) == 16
                       && flDigitWheelValue (16, -1, 0, 500, 16.0, false, true) == 0 && flDigitWheelValue (0, -1, 0, 500, 16.0, true, true) == 0
                       && flDigitWheelValue (0, -1, 0, 500, 16.0, false, false) == 0);
            check ("FL's History rows in lower case: \"Knob tweak (tempo)\", \"Knob tweak (target mixer track)\"",
                   undonames::inLayout (undonames::Action::tempo, {}, layoutstyle::Style::pattern, true) == "Knob tweak (tempo)"
                       && undonames::inLayout (undonames::Action::channelRoute, {}, layoutstyle::Style::pattern, true) == "Knob tweak (target mixer track)"
                       && undonames::inLayout (undonames::Action::tempo, {}, layoutstyle::Style::pattern, false) == "knob tweak (Tempo)");
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the UI part skipped on this platform (the check pumps the message queue)\n";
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
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (50);
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const auto wheelModeBefore = knobwheel::mode();
        knobwheel::mode() = knobwheel::always;
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);

        AudioEngine offline (false);
        {
            auto s = Song::makeDefault();
            s.mixer = Song::defaultMixer (16);
            s.bpm = 130.0;
            if (! s.channels.empty())
                s.channels[0].mixerTrack = 1;
            offline.setSong (std::move (s));
        }
        MainComponent mainUi (offline, false);
        mainUi.setSize (1600, 900);
        closeModals();
        mainUi.selectTabForSnapshot (0);
        settle (60);

        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto event = [&source] (juce::Component& c, juce::Point<int> p, juce::Point<int> down, juce::ModifierKeys mods) {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down.toFloat(), now, 1, p != down);
        };
        const auto drag = [&] (juce::Component& c, juce::Point<int> at, int pixelsDown, juce::ModifierKeys mods) {
            const juce::ModifierKeys held (mods.getRawFlags() | juce::ModifierKeys::leftButtonModifier);
            c.mouseDown (event (c, at, at, held));
            c.mouseDrag (event (c, at.translated (0, pixelsDown), at, held));
            c.mouseUp (event (c, at.translated (0, pixelsDown), at, mods));
        };
        const auto wheel = [&] (juce::Component& c, juce::Point<int> at, int notches, juce::ModifierKeys mods) {
            for (int n = 0; n < std::abs (notches); ++n)
            {
                juce::MouseWheelDetails w {};
                w.deltaY = notches > 0 ? 0.25f : -0.25f;
                c.mouseWheelMove (event (c, at, at, mods), w);
            }
        };
        const juce::ModifierKeys none, ctrl (juce::ModifierKeys::ctrlModifier), shift (juce::ModifierKeys::shiftModifier),
            alt (juce::ModifierKeys::altModifier);
        const auto setTempo = [&offline] (double bpm) { offline.editSong ([bpm] (Song& s) { s.bpm = bpm; }, false); };
        const auto tempo = [&offline] { return offline.getSong().bpm; };
        const auto position = [&offline] { return offline.getHistoryPosition(); };

        // ---- the tempo display (FL look) through its own mouse handlers
        {
            auto& td = mainUi.getTempoDisplayForCheck();
            if (td.getWidth() < 60 || td.getHeight() < 16)
                td.setSize (96, 30);
            td.look = toolbarlayout::Look::fl;
            (void) td.createComponentSnapshot (td.getLocalBounds()); // (the digit cells come from a paint)
            int firstTenth = -1, firstHundredth = -1, firstThousandth = -1;
            bool ordered = true;
            double last = 1.0;
            for (int x = 0; x < td.getWidth(); ++x)
            {
                const auto u = td.unitAt (x);
                ordered = ordered && u <= last;
                last = u;
                if (u == 0.1 && firstTenth < 0) firstTenth = x;
                if (u == 0.01 && firstHundredth < 0) firstHundredth = x;
                if (u == 0.001 && firstThousandth < 0) firstThousandth = x;
            }
            const auto cellsOk = ordered && firstTenth > 0 && firstHundredth > firstTenth && firstThousandth > firstHundredth
                                 && std::abs ((firstHundredth - firstTenth) - (firstThousandth - firstHundredth)) <= 1
                                 && td.unitAt (td.getWidth() - 1) == 0.001;
            check ("tempo display: the whole number, then one cell per decimal digit, the thousandths to the right edge", cellsOk,
                   juce::String (firstTenth) + " " + juce::String (firstHundredth) + " " + juce::String (firstThousandth) + " of " + juce::String (td.getWidth()));
            const auto cy = td.getHeight() / 2;
            const juce::Point<int> whole (juce::jmax (1, firstTenth - 14), cy), tenth (firstTenth + 1, cy), hundredth (firstHundredth + 1, cy),
                thousandth (firstThousandth + 1, cy);

            setTempo (130.0);
            drag (td, whole, 10, none);
            const auto d10 = tempo();
            setTempo (130.0);
            drag (td, whole, 3, none);
            const auto d3 = tempo();
            setTempo (130.0);
            drag (td, whole, -18, none);
            const auto u18 = tempo();
            check ("tempo drag on the whole number: 10 px down 128, 3 px nothing, 18 px up 134", near (d10, 128.0) && near (d3, 130.0) && near (u18, 134.0),
                   juce::String (d10, 3) + " " + juce::String (d3, 3) + " " + juce::String (u18, 3));
            setTempo (130.0);
            drag (td, whole, 16, ctrl);
            const auto c16 = tempo();
            setTempo (130.0);
            drag (td, whole, 20, shift);
            const auto s20 = tempo();
            check ("tempo drag: Ctrl 16 px = 1 BPM, Shift as without (20 px = 5)", near (c16, 129.0) && near (s20, 125.0),
                   juce::String (c16, 3) + " " + juce::String (s20, 3));
            setTempo (130.0);
            drag (td, hundredth, 20, none);
            const auto h20 = tempo();
            setTempo (130.0);
            drag (td, tenth, 8, none);
            const auto t8 = tempo();
            setTempo (130.0);
            drag (td, thousandth, 8, none);
            const auto m8 = tempo();
            check ("tempo drag on the decimals: hundredths 20 px -0.05, tenths 8 px -0.2, thousandths 8 px -0.002",
                   near (h20, 129.95) && near (t8, 129.8) && near (m8, 129.998),
                   juce::String (h20, 3) + " " + juce::String (t8, 3) + " " + juce::String (m8, 3));
            setTempo (130.53);
            drag (td, whole, 4, none);
            check ("tempo drag keeps the decimals (130.530 -> 129.530)", near (tempo(), 129.53), juce::String (tempo(), 3));

            // the wheel, and a spin = one undo step
            setTempo (130.0);
            settle (450);
            auto before = position();
            wheel (td, hundredth, 3, none);
            const auto spin = tempo();
            const auto afterSpin = position();
            check ("tempo wheel on the hundredths: 3 notches +0.03, one undo step", near (spin, 130.03) && afterSpin == before + 1,
                   juce::String (spin, 3) + ", steps " + juce::String (afterSpin - before));
            check ("its History row: \"Knob tweak (tempo)\"", ui::undoStepName (offline.getHistoryLabel (position()), true) == "Knob tweak (tempo)",
                   ui::undoStepName (offline.getHistoryLabel (position()), true));
            settle (450);
            wheel (td, whole, 1, none);
            wheel (td, tenth, 1, shift);
            wheel (td, thousandth, 1, ctrl);
            const auto after = tempo();
            check ("tempo wheel after a pause: a new step (whole +1, Shift tenths +0.2, thousandths +0.001)",
                   near (after, 131.231) && position() == afterSpin + 1, juce::String (after, 3) + ", steps " + juce::String (position() - afterSpin));
            offline.undo();
            check ("one undo takes the second spin back", near (tempo(), 130.03), juce::String (tempo(), 3));
            setTempo (130.0);
            const auto hint = td.hintAt (hundredth).text;
            check ("the decimals' hint names the digit's step", hint.contains ("0.01") && hint.contains ("0.02"), hint);
        }

        // ---- the Channel rack's target mixer track box
        {
            auto& rack = mainUi.getRackForSnapshot();
            if (rack.getWidth() < 400)
                rack.setSize (900, 400);
            const auto box = rack.routeBoxForCheck (0);
            const auto route = [&offline] { return offline.getSong().channels.empty() ? -1 : offline.getSong().channels[0].mixerTrack; };
            const auto setRoute = [&offline] (int t) { offline.editSong ([t] (Song& s) { s.channels[0].mixerTrack = t; }, false); };
            check ("the box is there", ! box.isEmpty() && ! offline.getSong().channels.empty(), box.toString());
            if (! box.isEmpty() && ! offline.getSong().channels.empty())
            {
                const auto at = box.getCentre();
                settle (450);
                setRoute (1);
                auto before = position();
                wheel (rack, at, 1, none);
                const auto w1 = route();
                wheel (rack, at, 3, none);
                const auto w3 = route();
                check ("wheel: +1, then 3 notches +3 (FL r02, r03), one undo step for the spin (FL u1/u2)", w1 == 2 && w3 == 5 && position() == before + 1,
                       juce::String (w1) + " " + juce::String (w3) + ", steps " + juce::String (position() - before));
                check ("its History row: \"Knob tweak (target mixer track)\"",
                       ui::undoStepName (offline.getHistoryLabel (position()), true) == "Knob tweak (target mixer track)",
                       ui::undoStepName (offline.getHistoryLabel (position()), true));
                wheel (rack, at, 1, shift);
                const auto ws = route();
                wheel (rack, at, 1, ctrl);
                const auto wc = route();
                wheel (rack, at, 1, alt);
                const auto wa = route();
                wheel (rack, at, 1, alt);
                const auto wa2 = route();
                wheel (rack, at, -1, alt);
                const auto wad = route();
                check ("Shift +2, Ctrl +1, Alt the last insert (16, then 16), Alt down the Master (FL r04-r10)",
                       ws == 7 && wc == 8 && wa == 16 && wa2 == 16 && wad == 0,
                       juce::String (ws) + " " + juce::String (wc) + " " + juce::String (wa) + " " + juce::String (wa2) + " " + juce::String (wad));
                settle (450);
                before = position();
                wheel (rack, at, -1, none);
                wheel (rack, at, -1, shift);
                check ("nothing below the Master, and no undo step for it (FL r11, r12, n1/n2)", route() == 0 && position() == before,
                       juce::String (route()) + ", steps " + juce::String (position() - before));
                settle (450);
                setRoute (16);
                drag (rack, at, 4, none);
                const auto d4 = route();
                setRoute (16);
                drag (rack, at, 7, none);
                const auto d7 = route();
                setRoute (15);
                drag (rack, at, 4, none);
                const auto d15 = route();
                setRoute (16);
                drag (rack, at, 60, none);
                const auto d60 = route();
                check ("drag: 8 px a step, half to even (16: 4 px 16, 7 px 15, 60 px 8; 15: 4 px 14)", d4 == 16 && d7 == 15 && d15 == 14 && d60 == 8,
                       juce::String (d4) + " " + juce::String (d7) + " " + juce::String (d15) + " " + juce::String (d60));
                setRoute (16);
                drag (rack, at, 28, ctrl);
                const auto c28 = route();
                setRoute (16);
                drag (rack, at, 16, ctrl);
                const auto c16 = route();
                check ("Ctrl drag: 32 px a step (16: 28 px 15, 16 px 16)", c28 == 15 && c16 == 16, juce::String (c28) + " " + juce::String (c16));
                setRoute (16);
                const auto insertsBefore = (int) offline.getSong().mixer.size();
                wheel (rack, at, 1, none);
                check ("past the last insert the box adds it (LYNX, issue #9; FL 2026 stops at its last insert)",
                       route() == 17 && (int) offline.getSong().mixer.size() > insertsBefore, juce::String (route()));
            }
        }

        closeModals();
        knobwheel::mode() = wheelModeBefore;
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
