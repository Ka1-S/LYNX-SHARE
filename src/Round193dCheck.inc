    // Round 193d, issue #504 (0.1.36): beats, bars, snap, position, metronome and count-in follow the time signature's
    // denominator, also after a change, in the Playlist and in the Piano roll. Included in the app class of Main.cpp;
    // --round193dtest <report> [<shot prefix>] and --selftest "round193d". Lines are read out of the pictures and compared with
    // an oracle of its own (no core/MeterGrid.h), clicks out of what the audio callback plays. The "same:" lines are hashes of
    // songs without a signature change: the round script compares them with the build before.
    juce::String round193dCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        Xm190Kit kit { log, shots };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        Xm190Kit::closeModals();
        const auto styleWas = layoutstyle::current();
        const auto gridWas = EditorGlobals::get().getGridOption();
        constexpr std::int64_t quarter = ppq, whole = (std::int64_t) ppq * 4;
        struct Signature
        {
            std::int64_t tick;
            int n, d;
        };
        using Signatures = std::vector<Signature>;
        const auto marker = [] (const Signature& s) {
            Marker m;
            m.tick = s.tick, m.numerator = s.n, m.denominator = s.d;
            m.name = std::to_string (s.n) + "/" + std::to_string (s.d);
            return m;
        };
        const auto named = [] (const Signatures& list) {
            juce::StringArray t;
            for (const auto& s : list)
                t.add (juce::String (s.n) + "/" + juce::String (s.d) + (s.tick > 0 ? " at " + juce::String ((double) s.tick / (double) quarter) : juce::String()));
            return t.joinIntoString (", ");
        };
        const auto option = [] (grid::Kind kind, int ticks = 0) {
            for (std::size_t i = 0; i < grid::options().size(); ++i)
                if (grid::options()[i].kind == kind && (kind != grid::Kind::ticks || grid::options()[i].ticks == ticks))
                    EditorGlobals::get().setGridOption ((int) i);
        };
        // the oracle: every tick in [0, to) with a line, for a step between lines in each signature
        const auto linesOf = [&] (const Signatures& list, std::int64_t to, const std::function<std::vector<std::int64_t> (const Signature&)>& steps) {
            std::set<std::int64_t> found;
            for (std::size_t i = 0; i < list.size(); ++i)
            {
                const auto end = i + 1 < list.size() ? std::min (to, list[i + 1].tick) : to;
                for (const auto step : steps (list[i]))
                    for (auto t = list[i].tick; t < end; t += step)
                        found.insert (t);
            }
            return found;
        };
        // columns of one pixel row that are darker (or lighter) than both their neighbours
        const auto columnsOf = [] (juce::Component& c, int y, int x0, int x1) {
            const auto im = c.createComponentSnapshot ({ 0, y, c.getWidth(), 1 }, true, 1.0f).convertedToFormat (juce::Image::ARGB);
            const auto light = [&im] (int x) { const auto p = im.getPixelAt (x, 0); return p.getRed() + p.getGreen() + p.getBlue(); };
            std::set<int> found;
            for (int x = x0 + 1; x < x1 - 1; ++x)
                if (const auto a = light (x) - light (x - 1), b = light (x) - light (x + 1); a * b > 0)
                    found.insert (x);
            return found;
        };
        const auto compare = [&] (const juce::String& what, const std::set<int>& got, const std::set<int>& want) {
            juce::StringArray missing, extra;
            for (const auto x : want)
                if (got.count (x) == 0)
                    missing.add (juce::String (x));
            for (const auto x : got)
                if (want.count (x) == 0)
                    extra.add (juce::String (x));
            // (a line on half a pixel may be drawn on the one or the other: a pair one pixel apart is the same line)
            for (int i = missing.size(); --i >= 0;)
                for (const auto by : { -1, 1 })
                    if (const auto at = extra.indexOf (juce::String (missing[i].getIntValue() + by)); at >= 0)
                    {
                        extra.remove (at);
                        missing.remove (i);
                        break;
                    }
            kit.check (what, ! want.empty() && missing.isEmpty() && extra.isEmpty(),
                       juce::String ((int) want.size()) + " lines, missing " + juce::String (missing.size()) + " [" + missing.joinIntoString (" ").substring (0, 60) + "], too many "
                           + juce::String (extra.size()) + " [" + extra.joinIntoString (" ").substring (0, 60) + "]");
        };
        const auto hashOf = [] (const juce::Image& image) {
            const auto im = image.convertedToFormat (juce::Image::ARGB);
            const juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
            std::uint64_t h = 0xcbf29ce484222325ull;
            for (int y = 0; y < d.height; ++y)
                for (int x = 0; x < d.width; ++x)
                    h = (h ^ d.getPixelColour (x, y).getARGB()) * 0x100000001b3ull;
            return juce::String::toHexString ((juce::int64) h);
        };
        const Signatures common { { 0, 4, 4 } }, six { { 0, 6, 8 } }, seven { { 0, 7, 8 } }, half { { 0, 3, 2 } }, sixteenth { { 0, 9, 16 } },
            mid { { 0, 4, 4 }, { 2 * whole, 6, 8 }, { 2 * whole + 4 * 6 * quarter / 2, 7, 8 }, { 2 * whole + 4 * 6 * quarter / 2 + 2 * 7 * quarter / 2, 3, 4 } };
        // (the first signature is the project's own, the others are markers; `own`: all of them markers of the pattern)
        const auto setUp = [&] (AudioEngine& e, const Signatures& list, bool own) {
            auto s = Song::makeDefault();
            s.playlist.clear();
            s.markers().clear();
            s.bpm = 60.0;
            auto& p = s.activePattern();
            p.notes.clear();
            p.autoNotes.clear();
            p.markers.clear();
            p.lengthTicks = 0;
            if (! own)
                s.beatsPerBar = list[0].n, s.beatUnit = list[0].d;
            for (std::size_t i = own ? 0 : 1; i < list.size(); ++i)
                own ? p.markers.push_back (marker (list[i])) : s.addMarker (marker (list[i]));
            s.mode = own ? PlayMode::pattern : PlayMode::song;
            e.setSong (s);
            Xm190Kit::settle (20);
        };

        // ===== the lines, the snap and the position =========================================================================
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
        {
            const juce::String in = style == layoutstyle::Style::clipLaunch ? " (Clip-launch)" : style == layoutstyle::Style::simple ? " (Simple)" : "";
            const juce::String tag = style == layoutstyle::Style::clipLaunch ? "-live" : style == layoutstyle::Style::simple ? "-simple" : "";
            const auto fl = style == layoutstyle::Style::pattern, live = style == layoutstyle::Style::clipLaunch;
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            layoutstyle::setCurrent (style);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (style);
            Xm190Kit::settle (60);
            Xm190Kit::closeModals();
            const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const auto click = [&] (juce::Component& c, juce::Point<int> p) {
                c.mouseDown (Xm190Kit::event (c, p, left));
                c.mouseUp (Xm190Kit::event (c, p, left));
                Xm190Kit::settle (20);
            };
            const auto position = [&] {
                auto& t = offline.getTransport();
                if (const auto asked = t.seekRequest.exchange (-1.0); asked >= 0.0) // (offline: no audio thread takes it there)
                    t.positionTicks.store (asked);
                return t.positionTicks.load();
            };

            // --- without a signature change: the same picture as before (the script compares the hashes of the two builds) ---
            if (shots.isNotEmpty())
            for (const auto& list : { common, Signatures { { 0, 3, 4 } } })
            {
                setUp (offline, list, false);
                offline.editSong ([&] (Song& s) {
                    Clip c;
                    c.start = 5 * quarter, c.length = 9 * quarter;
                    s.playlist.push_back (c);
                }, false);
                for (const auto roundTrip : { 0, 1 })
                {
                    ui.showPanelsForSnapshot ({ roundTrip == 0 ? workspace::Panel::playlist : workspace::Panel::pianoRoll });
                    Xm190Kit::settle (30);
                    for (const auto zoom : { 2.0, 5.0, 11.4, 23.0, 61.0, 300.0 })
                        for (const auto scroll : { 0.0, 7.3 })
                        {
                            juce::Component* c = nullptr;
                            if (roundTrip == 0)
                            {
                                ui.getPlaylistForSnapshot().setViewForSnapshot (zoom * (double) offline.getSong().barTicks() / (double) quarter, 0, 0);
                                ui.getPlaylistForSnapshot().setScrollTickForSnapshot (scroll * (double) quarter);
                                c = &ui.getPlaylistForSnapshot();
                            }
                            else
                            {
                                ui.getPianoRollForSnapshot().setPixelsPerTickForTests (zoom / (double) quarter);
                                ui.getPianoRollForSnapshot().setScrollTicksForTests (scroll * (double) quarter);
                                c = &ui.getPianoRollForSnapshot();
                            }
                            for (const auto scale : { 1.0f, 1.5f })
                                log << "same: " << (roundTrip == 0 ? "Playlist " : "Piano roll ") << named (list) << " zoom " << zoom << " from " << scroll << " at " << (int) (scale * 100.0f) << " %" << in << " = "
                                    << hashOf (c->createComponentSnapshot (c->getLocalBounds(), true, scale)) << "\n";
                        }
                }
            }

            // --- Playlist ---
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            Xm190Kit::settle (40);
            auto& pl = ui.getPlaylistForSnapshot();
            for (const auto& list : { common, six, seven, half, sixteenth, mid })
            {
                setUp (offline, list, false);
                for (const auto perQuarter : { 12.0, 16.0, 24.0, 44.0, 90.0 })
                {
                    pl.setViewForSnapshot (perQuarter * (double) offline.getSong().barTicks() / (double) quarter, 0, 0);
                    pl.setScrollTickForSnapshot (0.0);
                    Xm190Kit::settle (10);
                    const auto grid = pl.gridAreaForSnapshot();
                    const auto pixels = pl.pixelsPerTickForTests();
                    const auto end = (std::int64_t) ((double) grid.getWidth() / pixels) + whole;
                    const auto ticks = linesOf (list, end, [&] (const Signature& s) {
                        const auto beat = whole / s.d, bar = beat * s.n;
                        std::vector<std::int64_t> steps { bar };
                        if ((double) beat * pixels >= (fl ? 11.0 : live ? 6.0 : 8.0))
                        {
                            steps.push_back (beat);
                            if (const auto sub = std::min<std::int64_t> (quarter / 2, beat / 2); fl && sub >= quarter / 4 && (double) sub * pixels >= 10.5)
                                steps.push_back (sub);
                        }
                        return steps;
                    });
                    std::set<int> want;
                    for (const auto t : ticks)
                        if (const auto x = (int) std::floor (pl.xOfTickForSnapshot ((double) t) + 0.001); x > grid.getX() + 2 && x < grid.getRight() - 3)
                            want.insert (x);
                    auto got = columnsOf (pl, pl.trackRowForSnapshot (2).getCentreY(), grid.getX() + 2, grid.getRight() - 2);
                    compare ("#504 Playlist lines, " + named (list) + ", " + juce::String (perQuarter) + " px a quarter note" + in, got, want);
                }
                if (list.size() > 1)
                {
                    pl.setViewForSnapshot (24.0 * 4.0, 0, 0);
                    kit.snap (ui, {}, "504-playlist-mid" + tag);
                    pl.setViewForSnapshot (4.0 * 4.0, 0, 0);
                    kit.snap (ui, {}, "504-playlist-mid-far" + tag);
                }
                else if (list[0].d == 8)
                {
                    pl.setViewForSnapshot (24.0 * (double) offline.getSong().barTicks() / (double) quarter, 0, 0);
                    kit.snap (ui, {}, "504-playlist-" + juce::String (list[0].n) + "-8" + tag);
                }
            }
            // the snap: the ruler's click (the nearest line) and a clip drawn with the pencil (the line before)
            setUp (offline, mid, false);
            pl.setViewForSnapshot (36.0 * 4.0, 0, 0); // (every place below is on screen beside the Pattern layout's picker)
            const auto nearestOf = [&] (const Signatures& list, double t, const std::function<std::int64_t (const Signature&)>& step, bool before) {
                std::int64_t best = 0;
                for (const auto l : linesOf (list, (std::int64_t) t + 2 * whole, [&] (const Signature& s) { return std::vector<std::int64_t> { step (s) }; }))
                    if (before ? (double) l <= t : std::abs ((double) l - t) < std::abs ((double) best - t))
                        best = l;
                return best;
            };
            struct Snap
            {
                const char* name;
                grid::Kind kind;
                int ticks;
                std::function<std::int64_t (const Signature&)> step;
            };
            const Snap snaps[] { { "Bar", grid::Kind::bar, 0, [&] (const Signature& s) { return whole / s.d * s.n; } },
                                 { "Beat", grid::Kind::ticks, ppq, [&] (const Signature& s) { return whole / s.d; } },
                                 { "1/2 beat", grid::Kind::ticks, ppq / 2, [&] (const Signature& s) { return whole / s.d / 2; } },
                                 { "Step", grid::Kind::ticks, ticksPerStep, [] (const Signature&) { return (std::int64_t) ticksPerStep; } } };
            // (in 4/4, in 6/8, in 7/8 past its first bar, in 3/4 after it: quarter notes from the start)
            const double places[] { 5.6, 8.0 + 3.7, 8.0 + 4.35, 8.0 + 12.0 + 3.8, 8.0 + 12.0 + 4.2, 8.0 + 12.0 + 7.0 + 1.6 };
            for (const auto& snap : snaps)
            {
                option (snap.kind, snap.ticks);
                for (const auto q : places)
                {
                    const juce::Point<int> p { (int) std::lround (pl.xOfTickForSnapshot (q * (double) quarter)), PlaylistComponent::rulerTopForSnapshot() + 6 };
                    const auto under = (double) (p.x - pl.gridAreaForSnapshot().getX()) / pl.pixelsPerTickForTests();
                    click (pl, p);
                    const auto want = nearestOf (mid, under, snap.step, false);
                    kit.check ("#504 Playlist, " + juce::String (snap.name) + ", a click on the ruler at quarter " + juce::String (q) + in, std::abs (position() - (double) want) < 0.5,
                               juce::String (position()) + " / want " + juce::String (want));
                }
                if (! live)
                {
                    pl.setToolForSnapshot (EditTool::pencil);
                    offline.editSong ([] (Song& s) { s.playlist.clear(); });
                    const juce::Point<int> p { (int) std::lround (pl.xOfTickForSnapshot ((8.0 + 12.0 + 4.2) * (double) quarter)), pl.trackRowForSnapshot (1).getCentreY() };
                    const auto under = (double) (p.x - pl.gridAreaForSnapshot().getX()) / pl.pixelsPerTickForTests();
                    click (pl, p);
                    const auto want = nearestOf (mid, under, snap.step, true);
                    const auto& clips = offline.getSong().playlist;
                    kit.check ("#504 Playlist, " + juce::String (snap.name) + ", a clip drawn in 7/8" + in, clips.size() == 1 && clips.front().start == want,
                               (clips.empty() ? juce::String ("no clip") : juce::String (clips.front().start)) + " / want " + juce::String (want));
                }
            }
            option (grid::Kind::screen);

            // --- Piano roll ---
            ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
            ui.workspaceForTest().activate (workspace::Panel::pianoRoll);
            Xm190Kit::settle (40);
            auto& roll = ui.getPianoRollForSnapshot();
            for (const auto own : { false, true })
                for (const auto& list : { common, six, seven, sixteenth, mid })
                {
                    if (! own && list.size() > 1)
                        continue; // (the Playlist's markers are not the pattern's)
                    setUp (offline, list, own);
                    const juce::String whose = own ? "the pattern's " : "the project's ";
                    for (const auto perStep : { 3.0, 8.0, 14.0, 24.0 })
                    {
                        roll.setPixelsPerTickForTests (perStep / (double) ticksPerStep);
                        roll.setScrollTicksForTests (0.0);
                        Xm190Kit::settle (10);
                        const auto grid = roll.gridAreaForSnapshot();
                        const auto pixels = roll.pixelsPerTickForTests();
                        const auto ticks = linesOf (list, (std::int64_t) ((double) grid.getWidth() / pixels) + whole, [&] (const Signature& s) {
                            const auto beat = whole / s.d, bar = beat * s.n;
                            auto step = bar;
                            while ((double) step * pixels < 16.0)
                                step *= 2;
                            for (const auto t : { beat, quarter / 4, quarter / 8, quarter / 16 })
                                if ((double) t * pixels >= 16.0 && t < bar)
                                    step = t;
                            return step < beat ? std::vector<std::int64_t> { step, beat } : std::vector<std::int64_t> { step };
                        });
                        std::set<int> want;
                        for (const auto t : ticks)
                            if (const auto x = roll.pointForTests (t, 60).x; x > grid.getX() + 2 && x < grid.getRight() - 3)
                                want.insert (x);
                        compare ("#504 Piano roll lines, " + whose + named (list) + ", " + juce::String (perStep) + " px a step" + in, columnsOf (roll, grid.getCentreY(), grid.getX() + 2, grid.getRight() - 2), want);
                    }
                    if (own && list.size() > 1)
                    {
                        roll.setPixelsPerTickForTests (6.0 / (double) ticksPerStep);
                        kit.snap (ui, {}, "504-roll-mid" + tag);
                        if (auto events = makeEventEditor (offline, { AutomationTargetKind::channelVolume, 0 }))
                        {
                            events->setSize (1100, 360);
                            kit.snap (*events, {}, "504-events-mid" + tag);
                        }
                    }
                    else if (list[0].d == 8)
                    {
                        roll.setPixelsPerTickForTests (10.0 / (double) ticksPerStep);
                        kit.snap (ui, {}, "504-roll-" + juce::String (list[0].n) + "-8" + (own ? "-own" : "") + tag);
                    }
                }
            setUp (offline, mid, true);
            offline.setSelectedChannel (0);
            roll.setPixelsPerTickForTests (8.0 / (double) ticksPerStep);
            roll.setScrollTicksForTests (0.0);
            Xm190Kit::settle (20);
            for (const auto& snap : snaps)
            {
                option (snap.kind, snap.ticks);
                for (const auto q : places)
                {
                    const juce::Point<int> p { roll.pointForTests ((std::int64_t) (q * (double) quarter), 60).x, roll.rulerYForTests() };
                    if (p.x >= roll.gridAreaForSnapshot().getRight())
                        continue;
                    const auto under = (double) (p.x - roll.gridAreaForSnapshot().getX()) / roll.pixelsPerTickForTests();
                    offline.getTransport().positionTicks.store (0.0);
                    offline.editSong ([&] (Song& s) { s.activePattern().lengthTicks = 40 * quarter; }, false);
                    click (roll, p);
                    const auto want = nearestOf (mid, under, snap.step, false);
                    kit.check ("#504 Piano roll, " + juce::String (snap.name) + ", a click on the ruler at quarter " + juce::String (q) + in, std::abs (position() - (double) want) < 0.5,
                               juce::String (position()) + " / want " + juce::String (want));
                }
            }
            option (grid::Kind::screen);

            // --- the position display ---
            auto& time = ui.getTimeDisplayForSnapshot();
            const auto text = [&] (double quarters) {
                offline.getTransport().positionTicks.store (quarters * (double) quarter);
                time.update();
                return time.textForSnapshot();
            };
            for (const auto own : { true, false })
            {
                setUp (offline, mid, own);
                offline.editSong ([&] (Song& s) {
                    if (own)
                        s.activePattern().lengthTicks = 40 * quarter;
                    Clip c;
                    c.start = 60 * quarter, c.length = whole;
                    s.playlist.push_back (c);
                }, false);
                Xm190Kit::settle (20);
                // 4/4 at 5.5; 6/8's second bar, its fourth eighth; 7/8's first bar, its last eighth; its second bar; 3/4
                const std::pair<double, std::pair<const char*, const char*>> wants[] { { 5.5, { "2:07:00", "2 : 2 : 3" } }, { 12.5, { "4:07:00", "4 : 4 : 1" } }, { 23.25, { "7:14:00", "7 : 7 : 2" } },
                                                                                     { 23.5, { "8:01:00", "8 : 1 : 1" } }, { 28.0, { "9:05:00", "9 : 2 : 1" } } };
                for (const auto& [at, want] : wants)
                {
                    const auto t = text (at);
                    kit.check ("#504 the position in " + juce::String (own ? "Pattern" : "Song") + " mode, " + juce::String (at) + " quarter notes in" + in, t == want.first || t == want.second,
                               t + " / want " + want.first + " or " + want.second);
                }
                // the count-in's length and its display: a bar of the signature there
                const std::pair<double, std::int64_t> bars[] { { 4.0, whole }, { 8.0, 3 * quarter }, { 20.0, 7 * quarter / 2 }, { 27.0, 3 * quarter } };
                for (const auto& [at, length] : bars)
                    kit.check ("#504 a count-in bar in " + juce::String (own ? "Pattern" : "Song") + " mode at " + juce::String (at) + in, countInLength (offline.getSong(), 1, (std::int64_t) (at * (double) quarter)) == length,
                               juce::String (countInLength (offline.getSong(), 1, (std::int64_t) (at * (double) quarter))) + " / want " + juce::String (length));
                if (fl) // the record quantise (the main snap) is the grid the editor draws there: Beat is an eighth in 6/8, a quarter in 4/4
                {
                    const auto optionWas = EditorGlobals::get().getGridOption();
                    for (std::size_t i = 0; i < grid::options().size(); ++i)
                        if (grid::options()[i].kind == grid::Kind::ticks && grid::options()[i].ticks == ppq)
                            EditorGlobals::get().setGridOption ((int) i);
                    for (const auto& [at, beat] : { std::pair<double, std::int64_t> { 4.0, quarter }, { 8.0, quarter / 2 } })
                    {
                        offline.getTransport().positionTicks.store (at * (double) quarter);
                        const auto until = juce::Time::getMillisecondCounter() + 2000;
                        while (offline.getRecordOptions().quantise != beat && juce::Time::getMillisecondCounter() < until)
                            Xm190Kit::settle (40); // (the window's timer sets it)
                        kit.check ("#504 the record quantise in " + juce::String (own ? "Pattern" : "Song") + " mode at " + juce::String (at), offline.getRecordOptions().quantise == beat,
                                   juce::String (offline.getRecordOptions().quantise) + " / want " + juce::String (beat));
                    }
                    EditorGlobals::get().setGridOption (optionWas);
                }
                if (fl)
                {
                    offline.getTransport().countIn.store (3.0 * (double) quarter);
                    const auto shown = text (8.0);
                    offline.getTransport().countIn.store (0.0);
                    kit.check ("#504 REC IN counts eighths in 6/8, " + juce::String (own ? "Pattern" : "Song") + " mode", shown.retainCharacters ("0123456789") == "6", shown);
                }
            }

            Xm190Kit::closeModals();
        }
        EditorGlobals::get().setGridOption (gridWas);
        layoutstyle::setCurrent (styleWas);

        // ===== a pattern's length: whole bars of its own last signature; a project from before keeps the length it had =======
        {
            AudioEngine offline (false);
            const auto lengthWith = [&] (std::int64_t noteEnd, const Signatures& list) {
                setUp (offline, list, true);
                offline.editSong ([&] (Song& s) {
                    Note n;
                    n.start = noteEnd - 240, n.length = 240, n.key = 60;
                    s.activePattern().notes.push_back (n);
                }, false);
                return offline.getSong().activePattern().effectiveLength (offline.getSong().meter());
            };
            const auto check = [&] (const juce::String& what, std::int64_t got, std::int64_t want) { kit.check ("#504 the pattern's length: " + what, got == want, juce::String (got) + " / want " + juce::String (want)); };
            check ("6/8, one step", lengthWith (240, six), 3 * quarter);
            check ("7/8, four quarters", lengthWith (4 * quarter, seven), 7 * quarter);
            check ("4/4 then 7/8, a note in the first bar", lengthWith (240, { { 0, 4, 4 }, { whole, 7, 8 } }), whole);
            check ("4/4 then 7/8, a note after it", lengthWith (whole + 240, { { 0, 4, 4 }, { whole, 7, 8 } }), whole + 7 * quarter / 2);
            check ("4/4", lengthWith (240, common), whole);
            // (and that is what an export of the pattern plays)
            {
                exportopts::Options o;
                o.range = exportopts::Range::pattern;
                const auto seconds = [&] (const Signatures& list) {
                    lengthWith (240, list);
                    return exportMusicSeconds (offline.getSong(), o) * offline.getSong().bpm / 60.0;
                };
                const auto inSix = seconds (six), inFour = seconds (common);
                kit.check ("#504 an export of the pattern is as long: 6/8, 4/4", std::abs (inSix - 3.0) < 0.01 && std::abs (inFour - 4.0) < 0.01, juce::String (inSix, 3) + ", " + juce::String (inFour, 3) + " quarter notes / want 3, 4");
            }
            juce::String error;
            auto json = ProjectFile::toJson (offline.getSong());
            lengthWith (240, six);
            json = ProjectFile::toJson (offline.getSong());
            const auto lengthOf = [&error] (const juce::String& text) {
                const auto s = ProjectFile::fromJson (text, error);
                return s ? s->activePattern().effectiveLength (s->meter()) : (std::int64_t) -1;
            };
            check ("saved and opened again", lengthOf (json), 3 * quarter);
            auto old = juce::JSON::parse (json);
            if (auto* patterns = old["patterns"].getArray())
                for (auto& p : *patterns)
                    if (auto* o = p.getDynamicObject())
                        o->removeProperty ("ownBars");
            check ("a project saved before 0.1.36", lengthOf (juce::JSON::toString (old)), whole);
        }

        // ===== the metronome, through the audio callback (60 BPM: a quarter note a second) ====================================
        {
            struct StandIn : juce::AudioIODevice
            {
                StandIn() : juce::AudioIODevice ("round193d", "test") {}
                juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
                juce::StringArray getInputChannelNames() override { return {}; }
                juce::Array<double> getAvailableSampleRates() override { return { 44100.0 }; }
                juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
                int getDefaultBufferSize() override { return 512; }
                juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
                void close() override {}
                bool isOpen() override { return true; }
                void start (juce::AudioIODeviceCallback*) override {}
                void stop() override {}
                bool isPlaying() override { return true; }
                juce::String getLastError() override { return {}; }
                int getCurrentBufferSizeSamples() override { return 512; }
                double getCurrentSampleRate() override { return 44100.0; }
                int getCurrentBitDepth() override { return 32; }
                juce::BigInteger getActiveOutputChannels() const override
                {
                    juce::BigInteger bits;
                    bits.setRange (0, 2, true);
                    return bits;
                }
                juce::BigInteger getActiveInputChannels() const override { return {}; }
                int getOutputLatencyInSamples() override { return 0; }
                int getInputLatencyInSamples() override { return 0; }
            };
            const auto play = [&] (const Signatures& list, bool own, std::int64_t length, double seconds, double from, bool countIn) {
                AudioEngine engine (true, 0, false, true);
                setUp (engine, list, own);
                engine.editSong ([&] (Song& s) {
                    s.activePattern().lengthTicks = length;
                    if (! own)
                    {
                        Clip c;
                        c.start = 80 * quarter, c.length = whole;
                        s.playlist.push_back (c);
                    }
                }, false);
                StandIn device;
                engine.deviceCallback().audioDeviceAboutToStart (&device);
                std::vector<float> l (512), r (512), out;
                juce::AudioIODeviceCallbackContext context;
                float* outs[] = { l.data(), r.data() };
                const auto run = [&] (int blocks, bool keep) {
                    for (int k = 0; k < blocks; ++k)
                    {
                        engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                        if (keep)
                            out.insert (out.end(), l.begin(), l.end());
                        if (k % 64 == 0)
                            engine.dispatchPendingMessages();
                    }
                };
                engine.getTransport().metronome.store (true);
                engine.seek (from * (double) quarter);
                run (20, false);
                if (countIn)
                {
                    auto o = engine.getRecordOptions();
                    o.countInBars = 1, o.recordAudio = false, o.recordNotes = true, o.waitForInput = false, o.askWhatToRecord = false;
                    engine.setRecordOptions (o);
                    engine.setRecording (true);
                    engine.startPlayback();
                }
                else
                    engine.play();
                run ((int) (seconds * 44100.0 / 512.0), true);
                engine.stop();
                engine.setRecording (false);
                engine.deviceCallback().audioDeviceStopped();
                return out;
            };
            // the clicks, in 1/100 quarter notes from the first, "!" = a louder one (the bar's first beat)
            const auto told = [] (const std::vector<float>& x) {
                std::vector<std::pair<int, float>> found;
                auto quiet = 100000;
                for (std::size_t i = 0; i < x.size(); ++i)
                    if (std::abs (x[i]) < 1.0e-4f)
                        ++quiet;
                    else
                    {
                        if (quiet > 2205)
                            found.push_back ({ (int) i, 0.0f });
                        quiet = 0;
                        found.back().second = std::max (found.back().second, std::abs (x[i]));
                    }
                auto loudest = 0.0f;
                for (const auto& f : found)
                    loudest = std::max (loudest, f.second);
                juce::StringArray t;
                for (const auto& f : found)
                    t.add (juce::String (juce::roundToInt ((double) (f.first - found.front().first) / 441.0)) + (f.second > loudest * 0.9f ? "!" : ""));
                return t.joinIntoString (" ");
            };
            const auto hear = [&] (const juce::String& what, const std::vector<float>& x, const juce::String& want) { kit.check ("#504 the metronome, " + what, told (x) == want, told (x) + " / want " + want); };
            hear ("a 6/8 pattern", play (six, true, 0, 4.3, 0.0, false), "0! 50 100 150 200 250 300! 350 400");
            hear ("a 7/8 pattern starts each pass with its bar", play (seven, true, 0, 4.8, 0.0, false), "0! 50 100 150 200 250 300 350! 400 450");
            hear ("a pattern of 2/4 and 3/8", play ({ { 0, 2, 4 }, { 2 * quarter, 3, 8 } }, true, 7 * quarter / 2, 5.8, 0.0, false), "0! 100 200! 250 300 350! 450 550!");
            hear ("a one-beat pattern clicks each pass", play ({ { 0, 1, 4 } }, true, quarter, 3.3, 0.0, false), "0! 100! 200! 300!");
            hear ("a change in the Playlist", play ({ { 0, 2, 4 }, { 2 * quarter, 3, 8 } }, false, 0, 3.8, 0.0, false), "0! 100 200! 250 300 350!");
            hear ("a count-in at a 6/8 pattern", play (six, true, 0, 3.8, 0.0, true), "0! 50 100 150 200 250 300! 350");
            hear ("a count-in to 6/8 after 4/4 in the Playlist", play ({ { 0, 4, 4 }, { whole, 6, 8 } }, false, 0, 3.8, 4.0, true), "0! 50 100 150 200 250 300! 350");
            for (const auto own : { false, true })
                for (const auto countIn : { false, true })
                {
                    const auto x = play (own ? Signatures { { 0, 3, 4 } } : common, false, own ? 5 * quarter : 0, 7.0, 0.0, countIn);
                    std::uint64_t h = 0xcbf29ce484222325ull;
                    for (const auto v : x)
                    {
                        std::uint32_t u = 0;
                        std::memcpy (&u, &v, sizeof u);
                        h = (h ^ u) * 0x100000001b3ull;
                    }
                    log << "same: metronome " << (own ? "3/4" : "4/4") << (countIn ? ", count-in" : "") << " = " << juce::String::toHexString ((juce::int64) h) << " (" << told (x) << ")\n";
                }
            {
                // (Pattern mode without signatures of its own, a set length of five beats: the clicks run on over the passes)
                const auto x = play ({ { 0, 0, 4 } }, true, 5 * quarter, 9.3, 0.0, false);
                hear ("Pattern mode without signatures: as before", x, "0! 100 200 300 400! 500 600 700 800! 900");
                std::uint64_t h = 0xcbf29ce484222325ull;
                for (const auto v : x)
                {
                    std::uint32_t u = 0;
                    std::memcpy (&u, &v, sizeof u);
                    h = (h ^ u) * 0x100000001b3ull;
                }
                log << "same: metronome, Pattern mode = " << juce::String::toHexString ((juce::int64) h) << "\n";
            }
        }
        Xm190Kit::closeModals();
        return kit.result;
#endif
    }

    // Round 193d, 0.1.36 item 12: the Playlist's toolbar (repaired in round 192e, whose check runs in English) in every
    // language, and that what it leaves out can be reached. --round193dbars <report> [<shot prefix>], --selftest "round193dbars".
    juce::String round193dToolbarCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        Xm190Kit kit { log, shots };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        Xm190Kit::closeModals();
        const auto styleWas = layoutstyle::current();
        const auto languageWas = i18n::current();
        using GridView = PlaylistArea::GridView;
        const struct { const char* name; layoutstyle::Style style; GridView view; } layouts[] = { { "Pattern", layoutstyle::Style::pattern, GridView::beside },
                                                                                                  { "Simple", layoutstyle::Style::simple, GridView::beside },
                                                                                                  { "Clip-launch-arrangement", layoutstyle::Style::clipLaunch, GridView::song },
                                                                                                  { "Clip-launch-both", layoutstyle::Style::clipLaunch, GridView::beside } };
        // every item's text of a menu and its submenus
        const std::function<void (const juce::PopupMenu&, juce::StringArray&)> texts = [&texts] (const juce::PopupMenu& menu, juce::StringArray& out) {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                out.add (it.getItem().text.upToFirstOccurrenceOf ("\t", false, false));
                if (it.getItem().subMenu != nullptr)
                    texts (*it.getItem().subMenu, out);
            }
        };
        for (const auto& language : i18n::languages())
        {
            if (const juce::String id (language.id); shots.isEmpty() && id != "de" && id != "ru" && id != "ja") // (the self-test: three, the round's script all)
                continue;
            i18n::apply (language.id);
            for (const auto& layout : layouts)
            {
                layoutstyle::setCurrent (layout.style);
                AudioEngine offline (false);
                offline.setSong (Song::makeDefault());
                MainComponent ui (offline, false);
                ui.setSize (1600, 700);
                ui.setLayoutStyle (layout.style);
                if (layout.style == layoutstyle::Style::clipLaunch)
                    ui.setClipGridView (layout.view);
                Xm190Kit::settle (40);
                Xm190Kit::closeModals();
                ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
                auto& workspace = ui.workspaceForTest();
                auto& pl = ui.getPlaylistForSnapshot();
                auto& strip = const_cast<ToolStrip&> (pl.toolsForSnapshot());
                juce::StringArray bad, lost;
                const auto what = juce::String (language.id) + ", " + layout.name;
                // (LYNX's own pixels: 800 and 1280 px at 200 % are 400 and 640, 1000 at 150 % 667, 1179 at 150 % 786)
                for (const auto width : { 400, 533, 640, 667, 786, 800, 960, 1000, 1200, 1366, 1600 })
                {
                    ui.setSize (width, 700);
                    Xm190Kit::settle (8);
                    if (! pl.isShowing() && ! pl.isVisible())
                    {
                        lost.add (juce::String (width) + ": no Playlist");
                        continue;
                    }
                    std::vector<juce::Rectangle<int>> at;
                    for (const auto* item : pl.toolbarItemsForCheck())
                        at.push_back (workspace.getLocalArea (item, item->getLocalBounds()));
                    const auto buttons = workspace.titleButtonsForCheck (workspace::Panel::playlist);
                    for (std::size_t i = 0; i < at.size(); ++i)
                    {
                        for (const auto& b : buttons)
                            if (at[i].intersects (b))
                                bad.add (juce::String (width) + ": an item under a window button");
                        for (std::size_t j = i + 1; j < at.size(); ++j)
                            if (at[i].intersects (at[j]))
                                bad.add (juce::String (width) + ": two items overlap");
                    }
                    // everything the toolbar has is on it, or in "More tools" beside it
                    const auto more = strip.isVisible() && strip.getWidth() > 0 && strip.moreButtonForSnapshot().isVisible();
                    // (or, where not even that button fits, in the panel's own menu)
                    juce::StringArray inMenu;
                    if (more)
                        texts (strip.moreToolsMenu(), inMenu);
                    else if (pl.mainMenu != nullptr)
                        texts (pl.mainMenu(), inMenu);
                    for (const auto& s : inMenu)
                        if (s.trim().endsWithIgnoreCase ("on/off")) // (an item with a tick says it twice)
                            bad.add (juce::String (width) + ": \"" + s + "\"");
                    juce::StringArray shown;
                    if (strip.isVisible() && strip.getWidth() > 0)
                        for (const auto* child : strip.getChildren())
                            if (child->isVisible())
                                shown.add (const_cast<juce::Component*> (child)->getTitle() + "|" + (dynamic_cast<const juce::SettableTooltipClient*> (child) != nullptr ? const_cast<juce::SettableTooltipClient*> (dynamic_cast<const juce::SettableTooltipClient*> (child))->getTooltip() : juce::String()));
                    juce::StringArray gone;
                    for (const auto tool : strip.toolList())
                    {
                        const auto name = tr (editToolInfo (tool).name);
                        auto there = inMenu.contains (name);
                        for (const auto& s : shown)
                            there = there || s.contains (name);
                        if (! there)
                            gone.add (name);
                    }
                    auto boxes = 0;
                    for (const auto* item : pl.toolbarItemsForCheck())
                        boxes += dynamic_cast<const juce::ComboBox*> (item) != nullptr ? 1 : 0;
                    const auto listed = (inMenu.contains (tr ("Arrangement")) ? 1 : 0) + (inMenu.contains (tr ("Snap")) ? 1 : 0);
                    if (boxes + listed < 2)
                        gone.add ("(" + juce::String (2 - boxes - listed) + " of the arrangement and snap lists)");
                    if (! gone.isEmpty())
                        lost.add (juce::String (width) + " (" + juce::String (pl.getWidth()) + " px of Playlist): " + gone.joinIntoString (", "));
                    if (shots.isNotEmpty() && (juce::String (language.id) == "en" || juce::String (language.id) == "de" || juce::String (language.id) == "ja") && (width == 400 || width == 640 || width == 800 || width == 1000))
                    {
                        const auto image = ui.createComponentSnapshot (ui.getLocalBounds(), true, 2.0f);
                        const juce::File file (shots + "-toolbar-" + language.id + "-" + layout.name + "-" + juce::String (width * 2) + "@200.png");
                        file.deleteFile();
                        juce::PNGImageFormat png;
                        if (auto out = file.createOutputStream())
                            png.writeImageToStream (image, *out);
                    }
                }
                kit.check ("toolbar, " + what + ": nothing under the window's buttons, nothing on top of each other", bad.isEmpty(), bad.joinIntoString ("; ").substring (0, 500));
                kit.check ("toolbar, " + what + ": every tool on it, under \"More tools\" or in the panel's menu", lost.isEmpty(), lost.joinIntoString ("; ").substring (0, 700));
                Xm190Kit::closeModals();
            }
        }
        i18n::apply (languageWas);
        layoutstyle::setCurrent (styleWas);
        return kit.result;
#endif
    }
