    // Round 190tb (0.1.33 details pass). Included in the app class of Main.cpp; --details190tbtest <report> and --selftest
    // "details190tb". From the round's FL 2026 captures (docs/analise/DETAILS-0.1.33.md): the hint bar's readouts over the
    // Piano roll and the Playlist (position, "start for length", key and number, ruler time), FL's pointers (the hand on the
    // Piano roll ruler, the channel button, a mixer fader, a Browser entry; the up-down arrow on the tempo and the mixer
    // track number), and FL's arrows (alone they scroll; Shift moves the selection; the LYNX extra and the Clip-launch
    // layout keep the old move).
    juce::String details190tbCheck (juce::String& log)
    {
        using namespace lynx;
        using Panel = workspace::Panel;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            bool moves = arrowkeys::plainMoves();
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                arrowkeys::setPlainMoves (moves);
            }
        } keep;
        const SelfTestPatternLayout patternLayout; // (round 193d: so are the arrows, whatever ran before)
        arrowkeys::setPlainMoves (false);

        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        ui.setVisible (true);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        const auto settle = [&] {
            for (int k = 0; k < 3; ++k)
                offline.dispatchPendingMessages();
        };
        // a song: the Synth channel with one bar-long B3 (key 47) at the pattern's start, its pattern as a 4-bar clip on track 1
        auto song = Song::makeDefault();
        const auto bar = song.meter().bar();
        constexpr int synth = 4;
        Note n;
        n.channel = synth;
        n.key = 47;
        n.start = 0;
        n.length = bar;
        song.patterns[0].notes.push_back (n);
        Clip clip;
        clip.kind = ClipKind::pattern;
        clip.pattern = 0;
        clip.track = 0;
        clip.start = 0;
        clip.length = 4 * bar;
        song.playlist.push_back (clip);
        offline.setSong (song);
        settle();
        // the Synth's note (the default pattern's steps are the Kick's, Clap's and Hat's; edits may reorder the notes)
        const auto synthNote = [&offline] {
            const auto& notes = offline.getSong().patterns[0].notes;
            for (int i = 0; i < (int) notes.size(); ++i)
                if (notes[(std::size_t) i].channel == synth)
                    return i;
            return -1;
        };

        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto move = [&] (juce::Component& c, juce::Point<int> p) {
            const auto now = juce::Time::getCurrentTime();
            c.mouseMove (juce::MouseEvent (source, p.toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p.toFloat(), now, 0, false));
        };
        const auto pointerOf = [] (juce::Component& c) { return c.getLookAndFeel().getMouseCursorFor (c); };
        using Cursor = juce::MouseCursor;
        // the first point of `area` (every 3 px) whose hint text says `words`, with the deepest component there
        const auto findHint = [&] (juce::Component& in, const juce::String& words) -> std::pair<juce::Component*, juce::Point<int>> {
            for (int y = 1; y < in.getHeight(); y += 3)
                for (int x = 1; x < in.getWidth(); x += 3)
                {
                    const auto at = ui.getLocalPoint (&in, juce::Point<int> (x, y));
                    auto* c = ui.getComponentAt (at);
                    if (c == nullptr || ! (c == &in || in.isParentOf (c)))
                        continue;
                    const auto local = c->getLocalPoint (&ui, at);
                    if (ui::hintFor (c, local).text.contains (words))
                        return { c, local };
                }
            return { nullptr, {} };
        };

        // ---- Piano roll: readouts, the ruler's hand, the arrows
        {
            ui.selectTabForSnapshot (1);
            offline.setSelectedChannel (synth); // (the tab picks the channel with the most notes: the Kick)
            settle();
            auto& roll = ui.getPianoRollForSnapshot();
            roll.setViewForTests (0.0, 14, 47);
            settle();
            const auto noteAt = roll.pointForTests (bar / 2, 47);
            const auto noteHint = ui::hintFor (&roll, noteAt);
            check ("pr_note_readout", noteHint.value.startsWith ("1:01:00 for 1:00:00") && noteHint.value.contains (" / 47"), noteHint.value);
            const auto gridAt = roll.pointForTests (bar / 2 + ticksPerStep / 2, 55);
            const auto gridHint = ui::hintFor (&roll, gridAt);
            check ("pr_grid_readout", gridHint.value.startsWith ("1:09:") && gridHint.value.contains (" / 55"),
                   gridHint.value + " | " + gridHint.text + " @" + gridAt.toString());
            const juce::Point<int> rulerAt (roll.pointForTests (bar, 47).x, roll.rulerYForTests());
            const auto rulerHint = ui::hintFor (&roll, rulerAt);
            check ("pr_ruler_readout", rulerHint.value.startsWith ("2:01:00") && rulerHint.value.contains ("''"), rulerHint.value);
            move (roll, rulerAt);
            check ("pr_ruler_pointer_hand", pointerOf (roll) == Cursor (Cursor::PointingHandCursor));
            move (roll, noteAt);
            check ("pr_note_pointer_move", pointerOf (roll) == Cursor (Cursor::UpDownLeftRightResizeCursor));

            // the arrows: one note selected
            const auto keyOfNote = [&] {
                const auto i = synthNote();
                roll.setSelectionForSnapshot ({ i }); // (selected again before every key)
                return i < 0 ? -1 : offline.getSong().patterns[0].notes[(std::size_t) i].key;
            };
            keyOfNote();
            const auto y0 = roll.scrollYForTests();
            roll.keyForTests (juce::KeyPress (juce::KeyPress::upKey));
            settle();
            check ("pr_up_scrolls_three_rows", keyOfNote() == 47 && roll.scrollYForTests() == juce::jmax (0, y0 - 3 * 14),
                   juce::String (keyOfNote()) + " " + juce::String (y0) + " -> " + juce::String (roll.scrollYForTests()));
            const auto x0 = roll.scrollTicksForTests();
            roll.keyForTests (juce::KeyPress (juce::KeyPress::rightKey));
            settle();
            check ("pr_right_scrolls", offline.getSong().patterns[0].notes[(std::size_t) synthNote()].start == 0 && roll.scrollTicksForTests() > x0);
            roll.keyForTests (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0));
            settle();
            check ("pr_shift_up_transposes", keyOfNote() == 48, juce::String (keyOfNote()));
            arrowkeys::setPlainMoves (true);
            roll.keyForTests (juce::KeyPress (juce::KeyPress::upKey));
            settle();
            check ("pr_up_with_extra_transposes", keyOfNote() == 49, juce::String (keyOfNote()));
            arrowkeys::setPlainMoves (false);
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            roll.keyForTests (juce::KeyPress (juce::KeyPress::upKey));
            settle();
            check ("pr_up_clip_launch_transposes", keyOfNote() == 50, juce::String (keyOfNote()));
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
        }

        // ---- Playlist: readouts on a clip, the grid and the ruler; Down scrolls a track
        {
            ui.selectTabForSnapshot (2);
            settle();
            auto& list = ui.getPlaylistForSnapshot();
            const auto clipBox = list.clipBoundsForSnapshot (0);
            const auto clipHint = ui::hintFor (&list, clipBox.getCentre());
            check ("pl_clip_readout", clipHint.value.startsWith ("1:01:00 for 4:00:00"), clipHint.value);
            const juce::Point<int> gridAt ((int) list.xOfTickForSnapshot ((double) (2 * bar)) + 2, list.trackYForSnapshot (3) + 4);
            const auto gridHint = ui::hintFor (&list, gridAt);
            check ("pl_grid_readout", gridHint.value.startsWith ("3:01:") && gridHint.value.contains ("Track 4"), gridHint.value);
            const auto y0 = list.scrollYForCheck();
            list.keyForTests (juce::KeyPress (juce::KeyPress::downKey));
            settle();
            check ("pl_down_scrolls", list.scrollYForCheck() > y0, juce::String (y0) + " -> " + juce::String (list.scrollYForCheck()));
        }

        // ---- pointers: the channel button, a mixer fader, the tempo, a Browser entry
        {
            ui.selectTabForSnapshot (0);
            settle();
            auto& rack = ui.getRackForSnapshot();
            if (const auto [c, p] = findHint (rack, "open/close the editor"); c != nullptr)
            {
                move (*c, p);
                check ("rack_channel_button_hand", pointerOf (*c) == Cursor (Cursor::PointingHandCursor));
            }
            else
                check ("rack_channel_button_found", false);
            if (const auto [c, p] = findHint (rack, "Target mixer track"); c != nullptr)
            {
                move (*c, p);
                check ("rack_mixer_track_updown", pointerOf (*c) == Cursor (Cursor::UpDownResizeCursor));
            }
            else
                check ("rack_mixer_track_found", false);

            ui.selectTabForSnapshot (3);
            settle();
            auto& mixer = ui.getMixerForSnapshot();
            if (const auto [c, p] = findHint (mixer, "Volume - [LMB] drag"); c != nullptr)
            {
                move (*c, p);
                check ("mixer_fader_hand", pointerOf (*c) == Cursor (Cursor::PointingHandCursor));
            }
            else
                check ("mixer_fader_found", false);

            if (auto* tempo = ui.toolbarPartForSnapshot ("tempo"); tempo != nullptr)
                check ("tempo_updown", pointerOf (*tempo) == Cursor (Cursor::UpDownResizeCursor));
            else
                check ("tempo_found", false);

            ui.showPanelsForSnapshot ({ Panel::browser });
            ui.waitForBrowserForSnapshot();
            settle();
            auto& browser = ui.getBrowserForSnapshot();
            if (const auto [c, p] = findHint (browser, "Plugin database"); c != nullptr)
            {
                move (*c, p);
                check ("browser_entry_hand", pointerOf (*c) == Cursor (Cursor::PointingHandCursor));
            }
            else
                check ("browser_entry_found", false);
        }
        return result;
    }
