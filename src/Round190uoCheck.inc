    // Round 190uo (issue #383, yannikthegenius: "If you click slightly too high, this will result moving the whole view"):
    // the overview strip right above the Playlist's and the Piano roll's ruler jumped the view to a plain click outside
    // its window. FL 2026 (live look 12-03, Thief, Playlist and Piano roll; docs/analise/REA_rodada190uo.md): a plain
    // click on the strip, inside or outside the window, leaves the view where it is (≤ 2 px); only holding the button
    // outside the window creeps the view towards the press; dragging the window scrolls, its edges zoom; under the 19 px
    // strip a 2 px band takes clicks and does nothing, then the ruler. Now a press outside the window moves nothing until
    // it becomes a drag (gesture::overviewPressBecomesDrag, 4 px); the Piano roll gets the Playlist's 2 px band (190rs).
    // Checks (Linux and Windows; no window is opened), on the real Playlist and Piano roll: a plain click outside the
    // window, one with a 2 px wobble, a click inside, a click on an edge: the view stays; a drag from outside jumps there
    // and follows; a drag of the window scrolls; a drag of an edge zooms; a double-click still shows everything; the band
    // is neither the strip nor the ruler; a ruler click still sets the song position. Shots of both editors' tops.
    // Included in the app class of Main.cpp; --round190uotest <report> [<shot prefix>] and --selftest "round190uo".
    juce::String round190uoCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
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
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };
        const auto savePng = [] (const juce::Image& image, const juce::String& file) {
            juce::File (file).deleteFile();
            juce::FileOutputStream stream { juce::File (file) };
            juce::PNGImageFormat().writeImageToStream (image, stream);
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);

        // a song of 64 bars: one pattern of 4 bars of notes, 16 clips of it in a row
        auto song = Song::makeDefault();
        song.bpm = 120.0;
        song.mode = PlayMode::song;
        const auto bar = song.barTicks();
        song.patterns.clear();
        song.playlist.clear();
        {
            Pattern p;
            p.name = "Keys";
            for (int b = 0; b < 16 * 4; ++b) // (16 bars of quarter notes: the Piano roll's content is wider than its view)
            {
                Note n;
                n.key = 60 + b % 12;
                n.start = (std::int64_t) b * ppq;
                n.length = ppq / 2;
                n.velocity = 0.8f;
                n.channel = 0;
                p.notes.push_back (n);
            }
            p.sortNotes();
            song.patterns.push_back (p);
        }
        song.currentPattern = 0;
        for (int k = 0; k < 4; ++k)
        {
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.track = k % 3;
            c.start = (std::int64_t) k * 16 * bar;
            c.length = 16 * bar;
            song.playlist.push_back (c);
        }
        AudioEngine offline (false);
        offline.setSong (song);
        offline.setSelectedChannel (0);
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        closeModals();

        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        // a press at `a`, moves through `path`, a release at the last point (the strip's own coordinates)
        const auto gesture = [&] (OverviewBar& strip, juce::Point<int> a, std::vector<juce::Point<int>> path) {
            const auto event = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &strip, &strip, now, a.toFloat(), now, 1, false);
            };
            auto& c = static_cast<juce::Component&> (strip);
            c.mouseDown (event (a, left));
            for (const auto& p : path)
                c.mouseDrag (event (p, left));
            c.mouseUp (event (path.empty() ? a : path.back(), {}));
            settle (15);
        };

        struct Editor
        {
            juce::String name;
            juce::Component* view = nullptr;
            OverviewBar* strip = nullptr;
            std::function<double()> scroll, length; // the view's first tick and its visible ticks
            std::function<void()> zoomIn;           // a view narrower than the content, scrolled to its start
            std::function<void()> settleView;       // a view glide (Animations on) ends at once
            int rulerTop = 0;
        };
        auto& pl = ui.getPlaylistForSnapshot();
        auto& roll = ui.getPianoRollForSnapshot();
        std::vector<Editor> editors;
        editors.push_back ({ "Playlist", &pl, &pl.overviewForSnapshot(), [&pl] { return pl.viewNowForTests().scroll; },
                             [&pl] { return (double) pl.gridAreaForSnapshot().getWidth() / pl.viewNowForTests().pixelsPerUnit; },
                             [&pl] { pl.setViewForSnapshot (64.0, 0, 0); }, [&pl] { pl.settleViewForSnapshot(); }, pl.rulerTopForSnapshot() });
        editors.push_back ({ "Piano roll", &roll, &roll.overviewForSnapshot(), [&roll] { return roll.scrollTicksForTests(); },
                             [&roll] { return (double) roll.gridAreaForSnapshot().getWidth() / roll.pixelsPerTickForTests(); },
                             [&roll] { roll.setPixelsPerTickForTests (192.0 / (double) ppq); roll.setScrollTicksForTests (0.0); }, [&roll] { roll.settleViewForSnapshot(); }, roll.rulerTopForSnapshot() });

        ui.selectTabForSnapshot (2);
        pl.setBounds (0, 0, 1500, 600);
        roll.setBounds (0, 0, 1500, 600);
        settle (40);

        for (auto& ed : editors)
        {
            auto& strip = *ed.strip;
            ed.zoomIn();
            ed.view->repaint();
            settle (30);
            // the strip learns the view in the editor's paint: paint once off screen
            (void) ed.view->createComponentSnapshot ({ 0, 0, ed.view->getWidth(), 120 }, true, 1.0f);
            const auto win = strip.windowAreaForSnapshot();
            const auto y = strip.getHeight() / 2;
            const auto s0 = ed.scroll(), len0 = ed.length();
            log << "  " << ed.name << ": strip " << strip.getBounds().toString() << ", window " << win.toString() << ", view "
                << juce::String (s0, 0) << " + " << juce::String (len0, 0) << " ticks of " << juce::String (strip.getTotal(), 0) << "\n";
            check (ed.name + ": the window is narrower than the strip (the test can click outside it)", win.getRight() < (float) strip.getWidth() - 200.0f,
                   win.toString());
            const auto outside = juce::Point<int> ((int) win.getRight() + 150, y);
            const auto same = [&] { return std::abs (ed.scroll() - s0) < 1e-6 && std::abs (ed.length() - len0) < 1e-6; };
            const auto restore = [&] {
                ed.settleView();
                ed.zoomIn();
                (void) ed.view->createComponentSnapshot ({ 0, 0, ed.view->getWidth(), 120 }, true, 1.0f);
            };

            gesture (strip, outside, {});
            check (ed.name + ": a plain click outside the window leaves the view (issue #383; FL 2026: ≤ 2 px)", same(),
                   juce::String (ed.scroll(), 0) + " vs " + juce::String (s0, 0));
            gesture (strip, outside, { outside.translated (1, 0), outside.translated (2, 1), outside.translated (-1, 0) });
            check (ed.name + ": ... also with a 2 px wobble while pressed", same(), juce::String (ed.scroll(), 0));
            gesture (strip, { (int) win.getCentreX(), y }, {});
            check (ed.name + ": a click inside the window leaves it", same());
            gesture (strip, { (int) win.getRight() - 1, y }, {});
            check (ed.name + ": a click on its right edge leaves the zoom", same());
            gesture (strip, { (int) win.getX() + 1, strip.getHeight() - 1 }, {});
            check (ed.name + ": a click on the strip's last row leaves it", same());

            // a drag from outside: the window centres on the press, then follows the mouse
            gesture (strip, outside, { outside.translated (3, 0), outside.translated (10, 0), outside.translated (30, 0) });
            const auto unitsPerPx = strip.getTotal() / (double) juce::jmax (1, strip.getWidth());
            const auto want = juce::jlimit (0.0, juce::jmax (0.0, strip.getTotal() - len0), (outside.x + 30) * unitsPerPx - len0 / 2.0);
            check (ed.name + ": a drag that starts outside jumps there and follows (LYNX's, kept)", std::abs (ed.scroll() - want) < 2.0 * unitsPerPx + 1.0,
                   juce::String (ed.scroll(), 0) + " want " + juce::String (want, 0));
            check (ed.name + ": ... at the same zoom", std::abs (ed.length() - len0) < 1e-6 * len0 + 1e-6);
            restore();

            // the window dragged 40 px: the view moves 40 strip pixels
            const auto w2 = strip.windowAreaForSnapshot();
            const auto c = juce::Point<int> ((int) w2.getCentreX(), y);
            gesture (strip, c, { c.translated (2, 0), c.translated (20, 0), c.translated (40, 0) });
            check (ed.name + ": dragging the window scrolls (FL)", std::abs ((ed.scroll() - s0) - 40.0 * unitsPerPx) < 2.0 * unitsPerPx + 1.0,
                   juce::String ((ed.scroll() - s0) / unitsPerPx, 1) + " px");
            restore();

            // the right edge dragged 60 px: the view shows more (zoom out), from the same start
            const auto w3 = strip.windowAreaForSnapshot();
            const auto edge = juce::Point<int> ((int) std::round (w3.getRight()), y);
            gesture (strip, edge, { edge.translated (10, 0), edge.translated (60, 0) });
            check (ed.name + ": dragging the window's edge zooms (FL)", ed.length() > len0 * 1.1 && std::abs (ed.scroll() - s0) < unitsPerPx + 1.0,
                   juce::String (len0, 0) + " -> " + juce::String (ed.length(), 0));
            restore();

            // a double-click: everything (LYNX's own; FL 2026 does nothing there)
            {
                const auto now = juce::Time::getCurrentTime();
                auto& sc = static_cast<juce::Component&> (strip);
                sc.mouseDoubleClick (juce::MouseEvent (source, outside.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &strip, &strip, now, outside.toFloat(), now, 2, false));
                settle (15);
                ed.settleView();
                check (ed.name + ": a double-click still shows everything (LYNX's)", ed.length() > len0 * 1.5, juce::String (ed.length(), 0));
                restore();
            }

            // the 2 px band between the strip and the ruler: no strip, no ruler (FL 2026: a click there does nothing)
            {
                const auto bandY = ed.rulerTop - 1;
                const auto x = strip.getX() + (int) win.getRight() + 150;
                auto* hit = ed.view->getComponentAt (juce::Point<int> (x, bandY));
                check (ed.name + ": the strip ends 2 px above the ruler (FL 2026: 19 px strip, 2 px band, ruler)",
                       strip.getBottom() == ed.rulerTop - 2, juce::String (strip.getBottom()) + " / ruler " + juce::String (ed.rulerTop));
                check (ed.name + ": the band takes the press (no strip, no ruler)", hit != nullptr && hit != &strip && hit != ed.view,
                       hit == nullptr ? juce::String ("none") : hit == ed.view ? juce::String ("the editor") : juce::String ("a child"));
            }
        }

        // the ruler right under the strip still sets the song position (the Playlist)
        {
            ui.selectTabForSnapshot (2);
            editors[0].zoomIn();
            (void) pl.createComponentSnapshot ({ 0, 0, pl.getWidth(), 120 }, true, 1.0f);
            offline.getTransport().positionTicks = 0.0;
            pl.setToolForSnapshot (EditTool::pencil); // (FL's default tool: a ruler click is the song position)
            const auto at = juce::Point<int> (pl.gridAreaForSnapshot().getX() + 64 * 8 + 5, pl.rulerTopForSnapshot() + 4); // (bar 9 at 64 px a bar)
            const auto now = juce::Time::getCurrentTime();
            auto& c = static_cast<juce::Component&> (pl);
            c.mouseDown (juce::MouseEvent (source, at.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, at.toFloat(), now, 1, false));
            c.mouseUp (juce::MouseEvent (source, at.toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, at.toFloat(), now, 1, false));
            offline.dispatchPendingMessages();
            settle (20);
            // (the engine takes the jump on its audio thread: the request it got, and the Playlist's playhead)
            const auto asked = offline.getTransport().seekRequest.load();
            const auto drawn = pl.playheadTickForSnapshot();
            check ("Playlist: a click on the ruler's top row sets the song position",
                   asked >= (double) (8 * bar) - 1.0 && asked < (double) (9 * bar) && std::abs (drawn - asked) < 1.0,
                   juce::String (asked / (double) bar, 2) + " bars, playhead " + juce::String (drawn / (double) bar, 2));
            offline.getTransport().seekRequest = -1.0;
            offline.getTransport().positionTicks = 0.0;
        }

        if (shots.isNotEmpty())
            for (auto& ed : editors)
            {
                ed.zoomIn();
                (void) ed.view->createComponentSnapshot ({ 0, 0, ed.view->getWidth(), 120 }, true, 1.0f);
                const auto top = juce::Rectangle<int> (0, 0, ed.view->getWidth(), ed.rulerTop + 40);
                const auto file = shots + (ed.name == "Playlist" ? "-playlist" : "-pianoroll");
                savePng (ed.view->createComponentSnapshot (top, true, 1.0f), file + "-top.png");
                savePng (ed.view->createComponentSnapshot (top, true, 1.5f), file + "-top@150.png");
            }

        // PR #386 (TheAifam5): the Flatpak's plugin extension folders join the defaults only inside a Flatpak
        {
            const auto folders = platform::standardPluginFolders();
            juce::StringArray extension;
            for (int i = 0; i < folders.getNumPaths(); ++i)
                if (folders[i].getFullPathName().startsWith ("/app/extensions/"))
                    extension.add (folders[i].getFullPathName());
            if (flatpak::running())
                log << "  (in a Flatpak: extension folders " << extension.joinIntoString (", ") << ")\n";
            else
                check ("PR #386: outside a Flatpak the default plugin folders are the native ones (no /app/extensions)", extension.isEmpty(),
                       extension.joinIntoString (", "));
        }

        layoutstyle::setCurrent (layoutBefore);
        closeModals();
        return result;
#endif
    }
