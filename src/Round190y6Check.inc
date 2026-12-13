    // Round 190y6 (0.1.35, issue #451): a Channel rack row's own step length (polyrhythm, a LYNX extra: FL 2026 has none;
    // core/RowGrid.h) and FL's per-row step count, the loop point, counted in the row's steps. Included in the app class of
    // Main.cpp; --round190y6test <report> [<shot prefix>] and --selftest "round190y6". Opens no dialog or menu on screen
    // (the step-length menu is built and its item run). Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String round190y6Check (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto startsOf = [] (const Pattern& p, int channel) {
            std::vector<std::int64_t> out;
            for (const auto& n : p.notes)
                if (n.channel == channel)
                    out.push_back (n.start);
            std::sort (out.begin(), out.end());
            return out;
        };

        // ---- the file: the length is saved and read back; a copy for an older release plays the same on FL's grid
        {
            auto s = Song::makeDefault();
            if (s.channels.size() < 2)
                s.channels.resize (2);
            rowgrid::setRate (s, 1, 320);
            auto& p = s.patterns[0];
            p.notes.erase (std::remove_if (p.notes.begin(), p.notes.end(), [] (const Note& n) { return n.channel == 1; }), p.notes.end());
            p.toggleStep (1, 0, false, 320);
            p.toggleStep (1, 3, false, 320);
            channelloops::setSetting (p, 1, 5);
            p.loopOn = true;
            p.loopMode = RackLoopMode::advanced;
            juce::String error;
            const auto back = ProjectFile::fromJson (ProjectFile::toJson (s), error);
            check ("the file keeps a row's step length", back.has_value() && back->channels[1].stepTicks == 320 && back->channels[0].stepTicks == 0, error);
            check ("a row on FL's step saves no field", ! ProjectFile::toJson (Song::makeDefault()).contains ("stepTicks"));
            auto played = s;
            channelloops::expandSong (played);
            const auto older = olderlynx::forRelease (s, olderlynx::releases()[0]);
            bool named = false;
            for (const auto& l : older.lost)
                named = named || juce::String (l.text).contains ("own step length");
            check ("a copy for " + olderlynx::releases()[0] + " drops the field and says so", older.ok && ! older.json.contains ("stepTicks") && named, older.error);
            if (const auto copy = ProjectFile::fromJson (older.json, error))
            {
                auto again = *copy;
                channelloops::expandSong (again);
                check ("... and plays the row's notes where they played", startsOf (again.patterns[0], 1) == startsOf (played.patterns[0], 1));
            }
            else
                check ("the copy reads back", false, error);
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the window part skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto offeredBefore = rowgrid::offered();
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1400, 820);
            ui.setVisible (true);
            const auto settle = [&offline] (int ms) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                do
                {
                    for (int k = 0; k < 4; ++k)
                        offline.dispatchPendingMessages();
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (2);
                } while (juce::Time::getMillisecondCounter() < end);
            };
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            auto song = makeNewProject();
            if (song.channels.size() < 3)
                song.channels.resize (3);
            song.patterns.resize (juce::jmax ((std::size_t) 1, song.patterns.size()));
            song.currentPattern = 0;
            auto& p0 = song.patterns[0];
            p0.notes.clear();
            p0.lengthTicks = 4 * ppq;
            for (int k : { 0, 4, 8, 12 })
                p0.toggleStep (0, k);
            offline.setSong (song);
            ui.selectTabForSnapshot (0);
            settle (300);
            auto& rack = ui.getRackForSnapshot();
            rowgrid::offered() = true;
            rack.repaint();
            settle (60);
            check ("FL's rows only: no step-length column", ! rack.rateColumnShownForTests());

            // the menu: FL's step ticked; 1/8T from it
            const auto menu = rack.rateMenuForTests (1);
            juce::StringArray items;
            std::function<void()> eighthTriplet;
            int headers = 0;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                const auto& item = it.getItem();
                if (item.isSectionHeader)
                {
                    ++headers;
                    continue;
                }
                items.add (item.text + (item.isTicked ? " *" : ""));
                if (item.text == "1/8T")
                    eighthTriplet = item.action;
            }
            check ("the step-length menu: straight, triplets, dotted, quintuplets; FL's step ticked", headers == 4 && items.size() >= 15
                       && items.contains ("1/16 - FL's step *") && eighthTriplet != nullptr, items.joinIntoString (" | "));
            if (eighthTriplet)
                eighthTriplet();
            settle (60);
            check ("1/8T from the menu: the row's length", offline.getSong().channels[1].stepTicks == 320);
            check ("... and the column shows (a row has a length of its own)", rack.rateColumnShownForTests());

            // the cells: at their real duration; step 3 of 1/8T starts where FL's step 4 does (beat 2)
            const auto fl4 = rack.stepBoundsForTests (0, 4);
            const auto t3 = rack.rowStepBoundsForTests (1, 3);
            const auto t0 = rack.rowStepBoundsForTests (1, 0);
            const auto f0 = rack.stepBoundsForTests (0, 0);
            check ("a 1/8T cell spans 4/3 of FL's", std::abs ((rack.rowStepBoundsForTests (1, 1).getX() - t0.getX()) * 3 - (rack.stepBoundsForTests (0, 1).getX() - f0.getX()) * 4) <= 3,
                   juce::String (t0.toString()) + " / " + f0.toString());
            check ("1/8T step 4 lines up with FL's step 5", std::abs (t3.getX() - fl4.getX()) <= 1, t3.toString() + " / " + fl4.toString());

            // a click on a cell: a step of the row's length there
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto event = [&] (juce::Point<int> pt, juce::ModifierKeys mods) {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, pt.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &rack, &rack, now, pt.toFloat(), now, 1, false);
            };
            const auto click = [&] (juce::Point<int> pt) {
                rack.mouseDown (event (pt, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)));
                rack.mouseUp (event (pt, juce::ModifierKeys()));
                settle (40);
            };
            click (t3.getCentre());
            {
                const auto& p = offline.getSong().patterns[0];
                const auto hit = std::find_if (p.notes.begin(), p.notes.end(), [] (const Note& n) { return n.channel == 1 && n.start == 960; });
                check ("a click on 1/8T step 4: a note at beat 2, one 1/8T long", hit != p.notes.end() && hit->length == 320);
            }
            click (rack.rowStepBoundsForTests (1, 0).getCentre());
            click (rack.rowStepBoundsForTests (1, 7).getCentre());
            check ("the row's steps on its grid", (startsOf (offline.getSong().patterns[0], 1) == std::vector<std::int64_t> { 0, 960, 2240 }));

            // the loop point counts the row's steps (Advanced looping, 5 steps of 1/8T = 1600 ticks)
            offline.editSong ([] (Song& s) {
                auto& p = s.patterns[0];
                p.loopOn = true;
                p.loopMode = RackLoopMode::advanced;
                channelloops::setSetting (p, 1, 5);
            });
            settle (60);
            {
                auto played = offline.getSong();
                channelloops::expandSong (played);
                check ("a loop of 5 steps of 1/8T repeats every 1600 ticks", (startsOf (played.patterns[0], 1) == std::vector<std::int64_t> { 0, 960, 1600, 2560, 3200 }),
                       juce::String ((int) startsOf (played.patterns[0], 1).size()));
                check ("FL's row plays as before", (startsOf (played.patterns[0], 0) == std::vector<std::int64_t> { 0, 960, 1920, 2880 }));
            }
            // a second row of 1/16 5:4 against it (the issue's picture: lanes of different lengths and rates)
            offline.editSong ([] (Song& s) {
                rowgrid::setRate (s, 2, 192);
                auto& p = s.patterns[0];
                for (int k : { 0, 2, 5 })
                    p.toggleStep (2, k, false, 192);
                channelloops::setSetting (p, 2, 7);
            });
            settle (60);
            rack.repaint();
            settle (80);
            if (shots.isNotEmpty())
            {
                const auto area = rack.getLocalBounds().withHeight (juce::jmin (rack.getHeight(), 260));
                checkTextFit (rack, "round190y6-rack");
                savePng (rack.createComponentSnapshot (area, true, 1.0f), shots + "-rack.png");
                savePng (rack.createComponentSnapshot (area, true, 1.5f), shots + "-rack@150.png");
                savePng (ui.createComponentSnapshot (ui.getLocalBounds(), true, 1.0f), shots + "-desktop.png");
            }
            else
            {
                const auto im = rack.createComponentSnapshot (rack.getLocalBounds().withHeight (juce::jmin (rack.getHeight(), 200)), true, 1.0f);
                check ("the rack paints with rows of their own length", im.isValid() && im.getWidth() > 0);
            }

            // the wheel on the column: one rate at a time
            const auto box = rack.rateBoxBoundsForTests (1);
            check ("the column has a box per row", ! box.isEmpty(), box.toString());
            {
                juce::MouseWheelDetails wheel {};
                wheel.deltaY = 0.25f;
                rack.mouseWheelMove (event (box.getCentre(), juce::ModifierKeys()), wheel);
                settle (40);
                const auto now = offline.getSong().channels[1].stepTicks;
                check ("the wheel moves to the next length", now == rowgrid::nextRate (320, 1), juce::String (now));
                wheel.deltaY = -0.25f;
                rack.mouseWheelMove (event (box.getCentre(), juce::ModifierKeys()), wheel);
                settle (40);
                check ("... and back", offline.getSong().channels[1].stepTicks == 320, juce::String (offline.getSong().channels[1].stepTicks));
            }

            // the extra's switch: off, nothing offers a length (the rows that have one keep playing it)
            rowgrid::offered() = false;
            offline.editSong ([] (Song& s) { s.patterns[0].loopOn = false; });
            settle (40);
            check ("the switch off: no column", ! rack.rateColumnShownForTests());
            check ("... the rows keep their lengths", offline.getSong().channels[1].stepTicks == 320 && offline.getSong().channels[2].stepTicks == 192);
            rowgrid::offered() = true;
            check ("no menu or window left open", juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0
                                                     && juce::PopupMenu::dismissAllActiveMenus() == false);
            offline.setSong (makeNewProject());
            settle (40);
        }
        rowgrid::offered() = offeredBefore;
        return result;
#endif
    }
