    // Round 190y0 (0.1.35, issue #426: razor edits, REAPER's; and two fix-ups of round 190xw's layout model: FL's Channel
    // rack stays closed outside the Pattern layout, a new song in the Clip-launch layout opens in Live's Session view).
    // Included in the app class of Main.cpp; --round190y0test <report> [<shot prefix>] and --selftest "round190y0". Opens
    // no dialog or menu on screen. Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String y0Shots;
    void y0Snap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (y0Shots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (y0Shots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190y0Check (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        y0Shots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        const auto has = [&plain] (const juce::PopupMenu& menu, const juce::String& text) {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (plain (it.getItem().text) == text)
                    return true;
            return false;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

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
            const auto bar = (std::int64_t) 4 * ppq;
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
            auto& tools = pl.toolStripForCheck();
            const auto onTrack = [&offline] (int track) {
                std::vector<Clip> out;
                for (const auto& c : offline.getSong().playlist)
                    if (c.track == track)
                        out.push_back (c);
                std::sort (out.begin(), out.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
                return out;
            };
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto gesture = [&] (juce::Point<int> a, juce::Point<int> b, juce::ModifierKeys mods) {
                const auto now = juce::Time::getCurrentTime();
                const auto pa = a.toFloat(), pb = b.toFloat();
                const auto held = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
                pl.mouseDown (juce::MouseEvent (source, pa, held, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, pa, now, 1, false));
                if (a != b)
                    pl.mouseDrag (juce::MouseEvent (source, pb, held, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, pa, now, 1, true));
                pl.mouseUp (juce::MouseEvent (source, pb, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, pa, now, 1, a != b));
                pump();
            };
            constexpr double ppb = 60.0; // (pixels per bar: 20 bars in sight)
            const auto x = [&pl] (double b) { return pl.headerWidthForSnapshot() + (int) std::lround (b * ppb) + 2; };
            const auto y = [&pl] (int t) { return pl.trackRowForSnapshot (t).getCentreY(); };
            const auto lastStep = [&offline] {
                return offline.getHistoryPosition() > 0 ? ui::undoStepName (offline.getHistoryLabel (offline.getHistoryPosition()), true) : juce::String();
            };
            const auto clipsArea = [&ui, &pl] { return ui.getLocalArea (&pl, juce::Rectangle<int> (0, 0, pl.getWidth(), juce::jmin (pl.getHeight(), 330))); };

            // ---- part A1: FL's Channel rack stays closed outside the Pattern layout (190xw shots: it floated over the
            // Simple tracks and Live's Session)
            to (layoutstyle::Style::pattern);
            ui.showPanelsForSnapshot ({ workspace::Panel::browser, workspace::Panel::playlist, workspace::Panel::channelRack });
            pump();
            check ("the Pattern layout shows FL's Channel rack when opened", ui.panelShownForCheck (workspace::Panel::channelRack));
            to (layoutstyle::Style::simple);
            check ("A1: Simple leaves the Channel rack closed", ! ui.panelShownForCheck (workspace::Panel::channelRack));
            y0Snap (ui, {}, "simple-new-song");
            to (layoutstyle::Style::pattern);
            check ("back in Pattern the user can open it", (ui.showPanelsForSnapshot ({ workspace::Panel::playlist, workspace::Panel::channelRack }), pump(), ui.panelShownForCheck (workspace::Panel::channelRack)));

            // ---- part A2: a new song in the Clip-launch layout opens in Session, as Live 12's new set (190xw l05)
            to (layoutstyle::Style::clipLaunch);
            check ("A1: Clip-launch leaves the Channel rack closed", ! ui.panelShownForCheck (workspace::Panel::channelRack));
            check ("A2: a new song shows Live's Session view", ui.shownGridViewForCheck() == PlaylistArea::GridView::grid && ui.projectGridViewForCheck() == -1);
            check ("A2: the panel says Session", ui.playlistTitleForCheck() == "Session", ui.playlistTitleForCheck());
            y0Snap (ui, {}, "cliplaunch-new-song");
            {
                ProjectFile::WindowLayout older; // (a project saved before 190xw: no view of its own)
                older.clipLaunchView = -1;
                ui.applyProjectWindowLayout (older);
                pump();
                check ("an opened project without a view keeps LYNX's Both", ui.shownGridViewForCheck() == PlaylistArea::GridView::beside);
            }
            ui.startNewProjectForSnapshot (song);
            pump();
            check ("File > New: Session again", ui.shownGridViewForCheck() == PlaylistArea::GridView::grid && ui.projectGridViewForCheck() == -1);
            check ("the user can still open the Channel rack", (ui.showPanelsForSnapshot ({ workspace::Panel::playlist, workspace::Panel::channelRack }), pump(), ui.panelShownForCheck (workspace::Panel::channelRack)));

            // ---- part B, the Pattern layout: FL's strip and gestures without the extra
            to (layoutstyle::Style::pattern);
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            rangeedit::patternLayoutOn() = false;
            rangeedit::razorSwitch() = true; // (even switched on, it is not offered here)
            pl.refreshViewOptions();
            pl.setViewForSnapshot (ppb, 0, 0);
            pl.setToolForSnapshot (EditTool::pencil);
            pump();
            check ("Pattern: no Razor switch on FL's strip", ! tools.isRazorOffered() && ! tools.razorButtonForCheck().isVisible() && ! tools.isCompact());
            check ("Pattern: the strip's tools as before", tools.toolList().size() == editTools().size() - 1, juce::String ((int) tools.toolList().size()));
            {
                const auto before = offline.getSong().playlist;
                gesture ({ x (2.0), y (0) }, { x (5.0), y (1) }, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::altModifier));
                check ("Pattern: Ctrl+Alt+drag draws no range without the extra", offline.getSong().trackRange.empty());
                gesture ({ x (2.0), y (0) }, { x (5.0), y (1) }, {});
                check ("Pattern: a plain drag on a clip is FL's (no range; the switch is not offered)", offline.getSong().trackRange.empty());
                offline.editSong ([&before] (Song& s) { s.playlist = before; }, false);
                pump();
            }
            y0Snap (ui, ui.getLocalArea (&pl, juce::Rectangle<int> (0, 0, pl.getWidth(), 40)), "pattern-strip-fl");
            rangeedit::patternLayoutOn() = true;
            pl.refreshViewOptions();
            pump();
            check ("Pattern with the extra: the Razor switch at the strip's end", tools.isRazorOffered() && tools.razorButtonForCheck().isVisible());
            y0Snap (ui, ui.getLocalArea (&pl, juce::Rectangle<int> (0, 0, pl.getWidth(), 40)), "pattern-strip-extra");
            rangeedit::patternLayoutOn() = false;
            rangeedit::razorSwitch() = false;
            pl.refreshViewOptions();

            // ---- the Simple layout: ranges always, the Razor switch on its short tool set
            to (layoutstyle::Style::simple);
            pl.refreshViewOptions();
            pl.setViewForSnapshot (ppb, 0, 0);
            pl.setToolForSnapshot (EditTool::lasso);
            pump();
            check ("Simple: range edits on", pl.rangeEditsOn());
            check ("Simple: the Razor switch shows", tools.isRazorOffered() && tools.razorButtonForCheck().isVisible() && tools.isCompact());
            check ("Simple: More tools lists Razor edits", has (tools.moreToolsMenu(), tr ("Razor edits")));
            {
                // the switch off: a plain drag over a clip is the Select tool's (no range)
                gesture ({ x (2.0), y (0) }, { x (5.0), y (1) }, {});
                check ("Simple, switch off: a drag draws no range", offline.getSong().trackRange.empty());
                pl.setTrackRangeForSnapshot ({});
                pl.setRazorSwitch (true);
                pump();
                check ("the switch lights", tools.isRazorOn() && rangeedit::razorSwitch());
                // a drag over the clips of tracks 1-2, bars 3-6: a range over just those tracks, its edges on the grid
                gesture ({ x (2.0), y (0) }, { x (5.0), y (1) }, {});
                const auto r = offline.getSong().trackRange;
                check ("Razor: a drag over clips draws a range", r.from == 2 * bar && r.to == 5 * bar && r.tracks == std::vector<int> ({ 0, 1 }),
                       juce::String (r.from) + ".." + juce::String (r.to) + " tracks " + juce::String ((int) r.tracks.size()));
                y0Snap (ui, clipsArea(), "simple-razor-range");
                y0Snap (ui, ui.getLocalArea (&pl, juce::Rectangle<int> (0, 0, pl.getWidth(), 40)), "simple-strip-razor-on");

                // Ctrl+drag inside it: a copy 8 bars later, the source kept, one step "Copy range"
                const auto steps = offline.getHistoryPosition();
                gesture ({ x (3.0), y (0) }, { x (11.0), y (0) }, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier));
                const auto t0 = onTrack (0);
                check ("Ctrl+drag copies: the source stays", t0.size() == 2 && t0.front().start == 0 && t0.front().length == 8 * bar, juce::String ((int) t0.size()));
                check ("the copy lies at bars 11-14", t0.size() == 2 && t0.back().start == 10 * bar && t0.back().offset == 2 * bar && t0.back().length == 3 * bar);
                check ("one undo step: Copy range", offline.getHistoryPosition() == steps + 1 && lastStep() == tr ("Copy range"), lastStep());
                check ("the range follows the copy", offline.getSong().trackRange.from == 10 * bar && offline.getSong().trackRange.to == 13 * bar);
                y0Snap (ui, clipsArea(), "simple-razor-copied");
                offline.undo();
                pump();
                check ("undo takes the copy back", onTrack (0).size() == 1 && offline.getSong().trackRange.from == 2 * bar);

                // a plain drag inside it moves: the clips are cut at its edges, one step "Move range"
                gesture ({ x (3.0), y (0) }, { x (9.0), y (0) }, {});
                const auto m0 = onTrack (0);
                check ("a drag inside moves it", m0.size() == 3 && m0[0].length == 2 * bar && m0[1].start == 5 * bar && m0[2].start == 8 * bar && m0[2].offset == 2 * bar,
                       juce::String ((int) m0.size()));
                check ("one undo step: Move range", lastStep() == tr ("Move range"), lastStep());
                offline.undo();
                pump();

                // a drag of its right edge moves that edge (REAPER), the tracks stay; no clip changes
                {
                    pl.setTrackRangeForSnapshot (rangeedit::fromCorners (2 * bar, 5 * bar, 0, 1));
                    pump();
                    const auto clipsBefore = offline.getSong().playlist;
                    gesture ({ x (5.0), y (0) }, { x (7.0), y (0) }, {});
                    const auto e = offline.getSong().trackRange;
                    check ("an edge's drag resizes the range", e.from == 2 * bar && e.to == 7 * bar && e.tracks == std::vector<int> ({ 0, 1 }),
                           juce::String (e.from) + ".." + juce::String (e.to));
                    check ("and changes no clip", offline.getSong().playlist == clipsBefore);
                }

                // Delete, Split, Cut, Paste, Duplicate: one named step each; the automation clip on track 3 follows
                pl.setTrackRangeForSnapshot (rangeedit::fromCorners (2 * bar, 5 * bar, 0, 2));
                pump();
                pl.rangeCommand (PlaylistComponent::RangeCommand::clear);
                pump();
                const auto a2 = onTrack (2);
                check ("Delete cuts the automation clip too", a2.size() == 2 && a2[0].kind == ClipKind::automation && a2[0].length == 2 * bar && a2[1].start == 5 * bar
                                                                  && a2[1].offset == 5 * bar, juce::String ((int) a2.size()));
                check ("one undo step: Delete range", lastStep() == tr ("Delete range"), lastStep());
                layoutstyle::setCurrent (layoutstyle::Style::pattern);
                check ("its FL-layout name", lastStep() == "Playlist delete range", lastStep());
                layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
                check ("its Live-layout name", lastStep() == "Delete Clip(s)", lastStep());
                layoutstyle::setCurrent (layoutstyle::Style::simple);
                offline.undo();
                pump();
                pl.rangeCommand (PlaylistComponent::RangeCommand::split);
                pump();
                check ("Split at the edges: one step", onTrack (0).size() == 3 && onTrack (2).size() == 3 && lastStep() == tr ("Split at the range's edges"), lastStep());
                offline.undo();
                pump();
                pl.rangeCommand (PlaylistComponent::RangeCommand::copy);
                const auto copiedSet = pl.rangeClipboardForCheck(); // (round 190y2: a copy of the set, here one range)
                const auto copied = copiedSet.parts.size() == 1 ? copiedSet.parts.front().clip : rangeedit::RangeClip {};
                check ("Ctrl+C keeps every kind", copied.clips.size() == 3 && std::count_if (copied.clips.begin(), copied.clips.end(), [] (const Clip& c) { return c.kind == ClipKind::automation; }) == 1);
                pl.setTrackRangeForSnapshot (rangeedit::fromCorners (10 * bar, 11 * bar, 0, 2));
                pl.rangeCommand (PlaylistComponent::RangeCommand::paste);
                pump();
                check ("Ctrl+V lays it at the range: one step Paste range", lastStep() == tr ("Paste range") && onTrack (2).size() == 2 && onTrack (2).back().start == 10 * bar
                                                                               && onTrack (2).back().kind == ClipKind::automation, lastStep());
                offline.undo();
                pump();
                pl.setTrackRangeForSnapshot (rangeedit::fromCorners (2 * bar, 5 * bar, 0, 2));
                pl.rangeCommand (PlaylistComponent::RangeCommand::duplicate);
                pump();
                check ("Duplicate: one step", lastStep() == tr ("Duplicate range"), lastStep());
                offline.undo();
                pump();
                pl.rangeCommand (PlaylistComponent::RangeCommand::cut);
                pump();
                check ("Cut: one step", lastStep() == tr ("Cut range"), lastStep());
                offline.undo();
                pump();

                // a click without a drag stays the tool's click (the Select tool: no range, nothing moved)
                pl.setTrackRangeForSnapshot ({});
                const auto startsOf = [&offline] {
                    std::vector<std::pair<std::int64_t, std::int64_t>> out;
                    for (const auto& c : offline.getSong().playlist)
                        out.push_back ({ c.start, c.length });
                    return out;
                };
                const auto clicks = startsOf();
                gesture ({ x (1.0), y (0) }, { x (1.0) + 1, y (0) }, {});
                check ("Razor on, a click: no range, nothing moved", offline.getSong().trackRange.empty() && startsOf() == clicks);
                pl.setRazorSwitch (false);
            }

            // ---- the Clip-launch Arrangement: Live's own time selection (a plain drag on empty space), no switch; Ctrl+drag copies
            to (layoutstyle::Style::clipLaunch);
            ui.setClipGridView (PlaylistArea::GridView::song);
            pl.refreshViewOptions();
            pl.setViewForSnapshot (ppb, 0, 0);
            pl.setToolForSnapshot (EditTool::lasso);
            pump();
            check ("Clip-launch: no Razor switch (Live has none)", ! tools.isRazorOffered());
            {
                gesture ({ x (10.0), y (0) }, { x (12.0), y (1) }, {});
                const auto r = offline.getSong().trackRange;
                check ("Live's time selection over two tracks", r.from == 10 * bar && r.to == 12 * bar && r.tracks.size() == 2,
                       juce::String (r.from) + ".." + juce::String (r.to));
                pl.setTrackRangeForSnapshot (rangeedit::fromCorners (2 * bar, 4 * bar, 0, 1));
                pump();
                y0Snap (ui, clipsArea(), "cliplaunch-range");
                gesture ({ x (3.0), y (0) }, { x (11.0), y (0) }, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier));
                check ("Ctrl+drag copies the selection (Live)", onTrack (0).size() == 2 && onTrack (0).back().start == 10 * bar && onTrack (0).front().length == 8 * bar,
                       juce::String ((int) onTrack (0).size()));
                check ("its Live name", lastStep() == "Drop Clip(s)", lastStep());
                offline.undo();
                pump();
                pl.setTrackRangeForSnapshot ({});
            }
            to (layoutstyle::Style::pattern);
        }
        rangeedit::patternLayoutOn() = extraBefore;
        rangeedit::razorSwitch() = razorBefore;
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
