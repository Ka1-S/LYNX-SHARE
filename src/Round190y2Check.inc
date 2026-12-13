    // Round 190y2 (0.1.35, issue #426 part 2: razor edits): a range's stretch (REAPER: Alt+drag of an edge), several ranges
    // at once (Shift+drag adds one), Live's names for a time selection's steps, and round 190xw's leftovers (Live's new set's
    // A Reverb / B Delay returns on a new Clip-launch song; the Simple track menu's Duplicate track, BandLab's).
    // Included in the app class of Main.cpp; --round190y2test <report> [<shot prefix>] and --selftest "round190y2". Opens
    // no dialog or menu on screen (the track menu's item is run from the built menu). Shots (with a prefix):
    // <prefix>-<name>.png and @150.png.
    juce::String y2Shots;
    void y2Snap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (y2Shots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (y2Shots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190y2Check (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        y2Shots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto bar = (std::int64_t) 4 * ppq;

        // ---- the file: the other ranges are saved and read back; a copy for 0.1.34 drops them (no window needed)
        {
            auto s = Song::makeDefault();
            s.trackRange = rangeedit::fromCorners (0, 2 * bar, 0, 1);
            s.moreRanges = { rangeedit::fromCorners (4 * bar, 6 * bar, 2, 2) };
            juce::String error;
            const auto back = ProjectFile::fromJson (ProjectFile::toJson (s), error);
            check ("the file keeps every range", back.has_value() && back->trackRange == s.trackRange && back->moreRanges == s.moreRanges, error);
            const auto older = olderlynx::forRelease (s, "0.1.33"); // (the newest older release with a step)
            check ("a copy for 0.1.33 drops the others, keeps the first", older.ok && ! older.json.contains ("moreRanges") && older.json.contains ("trackRange"), older.error);
            const auto oldest = olderlynx::forRelease (s, "0.1.30");
            check ("a copy for 0.1.30 drops both", oldest.ok && ! oldest.json.contains ("moreRanges") && ! oldest.json.contains ("trackRange"), oldest.error);
            s.trackRange = {};
            const auto lone = ProjectFile::fromJson (ProjectFile::toJson (s), error);
            check ("no first range: no others read", lone.has_value() && lone->moreRanges.empty());
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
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
        const auto layoutBefore = layoutstyle::current();
        const auto extraBefore = rangeedit::patternLayoutOn();
        const auto razorBefore = rangeedit::razorSwitch();
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1400, 820);
            const auto pump = [&] {
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                settle (40);
            };
            // a pattern clip on tracks 1 and 2 (bars 1-9), an automation clip on track 3 (bars 1-9)
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.playlist.clear();
            for (int t = 0; t < 2; ++t)
            {
                Clip c;
                c.kind = ClipKind::pattern;
                c.pattern = 0;
                c.track = t;
                c.start = 0;
                c.length = 8 * bar;
                song.playlist.push_back (c);
            }
            {
                Automation a;
                a.name = "Master volume";
                a.target = { AutomationTargetKind::mixerVolume, 0, 0, 0 };
                a.points = { { 0, 0.2f, 0.0f }, { 8 * bar, 0.9f, 0.0f } };
                song.automations.push_back (a);
                Clip c;
                c.kind = ClipKind::automation;
                c.automation = (int) song.automations.size() - 1;
                c.track = 2;
                c.start = 0;
                c.length = 8 * bar;
                song.playlist.push_back (c);
            }
            offline.setSong (song);
            const auto to = [&] (layoutstyle::Style style) {
                layoutstyle::setCurrent (style);
                ui.setLayoutStyle (style);
                pump();
            };
            auto& pl = ui.getPlaylistForSnapshot();
            const auto onTrack = [&offline] (int track) {
                std::vector<Clip> out;
                for (const auto& c : offline.getSong().playlist)
                    if (c.track == track)
                        out.push_back (c);
                std::sort (out.begin(), out.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
                return out;
            };
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto event = [&] (juce::Point<int> p, juce::ModifierKeys mods, juce::Point<int> down, bool dragged) {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, down.toFloat(), now, 1, dragged);
            };
            const auto gesture = [&] (juce::Point<int> a, juce::Point<int> b, juce::ModifierKeys mods) {
                const auto held = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
                pl.mouseDown (event (a, held, a, false));
                if (a != b)
                    pl.mouseDrag (event (b, held, a, true));
                pl.mouseUp (event (b, mods, a, a != b));
                pump();
            };
            constexpr double ppb = 60.0; // (pixels per bar: 20 bars in sight)
            const auto x = [&pl] (double b) { return pl.headerWidthForSnapshot() + (int) std::lround (b * ppb) + 2; };
            const auto y = [&pl] (int t) { return pl.trackRowForSnapshot (t).getCentreY(); };
            const auto lastStep = [&offline] {
                return offline.getHistoryPosition() > 0 ? ui::undoStepName (offline.getHistoryLabel (offline.getHistoryPosition()), true) : juce::String();
            };
            const auto clipsArea = [&ui, &pl] { return ui.getLocalArea (&pl, juce::Rectangle<int> (0, 0, pl.getWidth(), juce::jmin (pl.getHeight(), 330))); };
            const auto ranges = [&offline] { return rangeedit::rangesOf (offline.getSong()); };
            const juce::ModifierKeys alt (juce::ModifierKeys::altModifier), shift (juce::ModifierKeys::shiftModifier), ctrl (juce::ModifierKeys::ctrlModifier);

            // ---- the Pattern layout without the extra: Alt+drag is FL's (no range, no stretch step)
            to (layoutstyle::Style::pattern);
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            rangeedit::patternLayoutOn() = false;
            rangeedit::razorSwitch() = false;
            pl.refreshViewOptions();
            pl.setViewForSnapshot (ppb, 0, 0);
            pl.setToolForSnapshot (EditTool::pencil);
            pump();
            {
                const auto before = offline.getSong().playlist;
                const auto steps = offline.getHistoryPosition();
                gesture ({ x (8.0) - 1, y (0) }, { x (12.0), y (0) }, alt);
                check ("Pattern: Alt+drag at a clip's end draws or stretches no range", ranges().empty() && (offline.getHistoryPosition() == steps || lastStep() != tr ("Stretch range")),
                       lastStep());
                gesture ({ x (2.0), y (0) }, { x (5.0), y (1) }, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier));
                check ("Pattern: Ctrl+Alt+Shift+drag adds no range without the extra", ranges().empty());
                offline.editSong ([&before] (Song& s) { s.playlist = before; }, false);
                pump();
            }
            // with the extra on: the range's edge stretches it here too
            rangeedit::patternLayoutOn() = true;
            pl.refreshViewOptions();
            pump();
            {
                pl.setTrackRangeForSnapshot (rangeedit::fromCorners (2 * bar, 4 * bar, 0, 1));
                pump();
                gesture ({ x (4.0), y (0) }, { x (6.0), y (0) }, alt);
                const auto r = offline.getSong().trackRange;
                check ("Pattern with the extra: Alt+drag of the edge stretches (FL's wording)", r.from == 2 * bar && r.to == 6 * bar && lastStep() == "Playlist stretch range",
                       juce::String (r.from) + ".." + juce::String (r.to) + " " + lastStep());
                offline.undo();
                pump();
                pl.setTrackRangeForSnapshot ({});
            }
            rangeedit::patternLayoutOn() = false;
            pl.refreshViewOptions();

            // ---- the Simple layout: stretch, several ranges
            to (layoutstyle::Style::simple);
            pl.refreshViewOptions();
            pl.setViewForSnapshot (ppb, 0, 0);
            pl.setToolForSnapshot (EditTool::lasso);
            pump();
            check ("Simple: range edits on", pl.rangeEditsOn());
            {
                // Alt+drag of a range's right edge: bars 3-5 of tracks 1-3 play twice as long (3-7), one step "Stretch range"
                pl.setTrackRangeForSnapshot (rangeedit::fromCorners (2 * bar, 4 * bar, 0, 2));
                pump();
                const auto patterns = offline.getSong().patterns.size();
                const auto steps = offline.getHistoryPosition();
                {
                    // the preview, mid-drag (the shot): the old span faint, the new one hatched
                    const auto held = alt.withFlags (juce::ModifierKeys::leftButtonModifier);
                    const juce::Point<int> a { x (4.0), y (0) }, b { x (6.0), y (0) };
                    pl.mouseDown (event (a, held, a, false));
                    pl.mouseDrag (event (b, held, a, true));
                    pump();
                    y2Snap (ui, clipsArea(), "simple-stretch-drag");
                    pl.mouseUp (event (b, alt, a, true));
                    pump();
                }
                const auto r = offline.getSong().trackRange;
                check ("Alt+drag of the edge stretches the range", r.from == 2 * bar && r.to == 6 * bar && r.tracks == std::vector<int> ({ 0, 1, 2 }),
                       juce::String (r.from) + ".." + juce::String (r.to));
                check ("one undo step: Stretch range", offline.getHistoryPosition() == steps + 1 && lastStep() == tr ("Stretch range"), lastStep());
                const auto t0 = onTrack (0);
                const auto& s = offline.getSong();
                check ("the pattern clip is cut, its middle stretched over what followed (REAPER)", t0.size() == 3 && t0[0].length == 2 * bar && t0[1].start == 2 * bar && t0[1].length == 4 * bar
                                                                               && t0[2].start == 6 * bar && t0[2].offset == 6 * bar && t0[2].length == 2 * bar,
                       juce::String ((int) t0.size()));
                check ("the stretched middle plays a stretched copy of the pattern", s.patterns.size() == patterns + 1 && t0.size() == 3 && t0[1].pattern == (int) patterns,
                       juce::String ((int) s.patterns.size()));
                const auto a2 = onTrack (2);
                check ("the automation clip stretches too", a2.size() == 3 && a2[1].kind == ClipKind::automation && a2[1].start == 2 * bar && a2[1].length == 4 * bar,
                       juce::String ((int) a2.size()));
                y2Snap (ui, clipsArea(), "simple-stretched");
                layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
                check ("its Live-layout name", lastStep() == "Change Clip Length", lastStep());
                layoutstyle::setCurrent (layoutstyle::Style::simple);
                offline.undo();
                pump();
                check ("undo takes the stretch back", onTrack (0).size() == 1 && offline.getSong().patterns.size() == patterns);

                // a plain drag of the edge still only moves it (190y0)
                pl.setTrackRangeForSnapshot (rangeedit::fromCorners (2 * bar, 4 * bar, 0, 1));
                pump();
                const auto clipsBefore = offline.getSong().playlist;
                gesture ({ x (4.0), y (0) }, { x (6.0), y (0) }, {});
                check ("a plain edge drag resizes, changes no clip", offline.getSong().trackRange.to == 6 * bar && offline.getSong().playlist == clipsBefore);
            }
            {
                // several ranges: the Razor switch on, a drag draws one, Shift+drag adds another
                pl.setTrackRangeForSnapshot ({});
                pl.setRazorSwitch (true);
                pump();
                gesture ({ x (1.0), y (0) }, { x (3.0), y (0) }, {});
                gesture ({ x (5.0), y (1) }, { x (7.0), y (2) }, shift);
                const auto set = ranges();
                check ("Shift+drag adds a second range", set.size() == 2 && set[0] == rangeedit::fromCorners (1 * bar, 3 * bar, 0, 0)
                                                             && set[1] == rangeedit::fromCorners (5 * bar, 7 * bar, 1, 2),
                       juce::String ((int) set.size()));
                check ("the song keeps the second in moreRanges", offline.getSong().moreRanges.size() == 1);
                y2Snap (ui, clipsArea(), "simple-two-ranges");
                pl.setRazorSwitch (false);
                // Ctrl+Alt+Shift+drag adds one with the switch off too
                gesture ({ x (10.0), y (0) }, { x (11.0), y (0) }, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier));
                check ("Ctrl+Alt+Shift+drag adds a third", ranges().size() == 3, juce::String ((int) ranges().size()));
                pl.setRangeSetForSnapshot (set);
                pump();

                // Delete: every range in one step
                pl.rangeCommand (PlaylistComponent::RangeCommand::clear);
                pump();
                check ("Delete clears both ranges in one step", onTrack (0).size() == 2 && onTrack (1).size() == 2 && onTrack (2).size() == 2 && lastStep() == tr ("Delete range"),
                       juce::String ((int) onTrack (0).size()) + "/" + juce::String ((int) onTrack (1).size()) + " " + lastStep());
                offline.undo();
                pump();

                // a drag inside one moves them all
                gesture ({ x (2.0), y (0) }, { x (4.0), y (0) }, {});
                const auto moved = ranges();
                check ("a drag moves every range", moved.size() == 2 && moved[0].from == 3 * bar && moved[1].from == 7 * bar && lastStep() == tr ("Move range"),
                       juce::String ((int) moved.size()) + " " + lastStep());
                check ("the clips went with them", onTrack (0).size() == 3 && onTrack (1).size() == 2 && onTrack (1).back().start == 7 * bar && onTrack (1).back().offset == 5 * bar,
                       juce::String ((int) onTrack (0).size()) + "/" + juce::String ((int) onTrack (1).size()));
                offline.undo();
                pump();
                pl.setRangeSetForSnapshot (set);
                pump();

                // Ctrl+drag copies them all, the sources stay
                gesture ({ x (2.0), y (0) }, { x (12.0), y (0) }, ctrl);
                check ("Ctrl+drag copies every range", onTrack (0).size() == 2 && onTrack (0).front().length == 8 * bar && onTrack (1).size() == 2 && lastStep() == tr ("Copy range"),
                       juce::String ((int) onTrack (0).size()) + " " + lastStep());
                offline.undo();
                pump();
                pl.setRangeSetForSnapshot (set);
                pump();

                // Alt+drag of one edge stretches every range by the same factor, one step
                gesture ({ x (3.0), y (0) }, { x (5.0), y (0) }, alt);
                const auto stretched = ranges();
                check ("Alt+drag stretches every range", stretched.size() == 2 && stretched[0] == rangeedit::fromCorners (1 * bar, 5 * bar, 0, 0)
                                                             && stretched[1] == rangeedit::fromCorners (5 * bar, 9 * bar, 1, 2) && lastStep() == tr ("Stretch range"),
                       juce::String ((int) stretched.size()) + " " + lastStep());
                y2Snap (ui, clipsArea(), "simple-two-stretched");
                offline.undo();
                pump();
                pl.setTrackRangeForSnapshot ({});
            }

            // ---- the Simple track menu: BandLab's Duplicate track (a Simple track, as 190xw's check makes one)
            {
                auto s = offline.getSong();
                simpletracks::Request request;
                request.kind = simpletracks::Kind::voice; // (no channel needed)
                const auto added = simpletracks::addTrack (s, request);
                offline.setSong (s);
                pump();
                check ("a Simple track for the menu", added.ok());
                const auto track = juce::jmax (0, added.track);
                const auto menu = pl.trackMenuForCheck (track);
                std::function<void()> duplicate;
                for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
                    if (plain (it.getItem().text) == tr ("Duplicate track"))
                        duplicate = it.getItem().action;
                check ("the Simple track menu has Duplicate track", duplicate != nullptr);
                const auto tracks = offline.getSong().playlistTracks.size();
                const auto steps = offline.getHistoryPosition();
                if (duplicate != nullptr)
                {
                    duplicate();
                    pump();
                    const auto& after = offline.getSong();
                    check ("it adds a copy right under it, one undo step", after.playlistTracks.size() == tracks + 1 && offline.getHistoryPosition() == steps + 1
                                                                                && simpletracks::kindOf (after, track + 1).has_value(),
                           juce::String ((int) after.playlistTracks.size()) + " / " + juce::String ((int) tracks));
                    y2Snap (ui, ui.getLocalArea (&pl, juce::Rectangle<int> (0, 0, pl.getWidth(), juce::jmin (pl.getHeight(), 420))), "simple-duplicated-track");
                    offline.undo();
                    pump();
                    check ("undo takes it back", offline.getSong().playlistTracks.size() == tracks);
                }
            }

            // ---- the Clip-launch layout: a new song has Live's A Reverb / B Delay returns
            to (layoutstyle::Style::clipLaunch);
            {
                auto empty = Song::makeDefault();
                empty.playlist.clear();
                ui.startNewProjectForSnapshot (empty);
                pump();
                const auto& s = offline.getSong();
                const auto returns = sessionmixer::returnsOf (s);
                check ("a new Clip-launch song has two returns", returns.size() == 2, juce::String ((int) returns.size()));
                if (returns.size() == 2)
                {
                    const auto& a = s.mixer[(std::size_t) returns[0]];
                    const auto& b = s.mixer[(std::size_t) returns[1]];
                    check ("A Reverb", a.name == "Reverb" && a.effects.size() == 1 && a.effects[0].kind == EffectKind::atrium, juce::String (a.name));
                    check ("B Delay", b.name == "Delay" && b.effects.size() == 1 && b.effects[0].kind == EffectKind::echoform, juce::String (b.name));
                    check ("their letters A and B", sessionmixer::returnLetter (s, returns[0]) == "A" && sessionmixer::returnLetter (s, returns[1]) == "B");
                }
                ui.resetLayoutForStyle(); // (the layout's first look, as Design190oo's new-project shots)
                pump();
                if (auto* grid = ui.getClipGridForSnapshot()) // (the Session mixer's columns, as the grid's timer sets them on screen)
                    syncClipGridMixerForSnapshot (*grid);
                pump();
                y2Snap (ui, {}, "cliplaunch-new-set");
            }
            to (layoutstyle::Style::pattern);
            {
                auto empty = Song::makeDefault();
                empty.playlist.clear();
                ui.startNewProjectForSnapshot (empty);
                pump();
                check ("a new Pattern song has no returns (FL)", sessionmixer::returnsOf (offline.getSong()).empty());
            }
        }
        rangeedit::patternLayoutOn() = extraBefore;
        rangeedit::razorSwitch() = razorBefore;
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
