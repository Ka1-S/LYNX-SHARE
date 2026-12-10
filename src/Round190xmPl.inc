    // Round 190xm, part "pl" (see Round190xmCheck.inc): the Playlist's mouse, wheel and zoom, through the real component off
    // screen (a standalone AudioEngine + PlaylistComponent): #484 the Slice line at the pointer and the cut at the line,
    // #485 no edge grip with the Slice tool, #488 / #489 the Simple layout's wheel a track a notch, #490 the vertical zoom
    // keeping the hovered track's top (LYNX extra), #439 the paint stroke in every direction, #431 the song position past
    // the song's end, #477 right-click deletes in every layout (LYNX extra). Included in the app class of Main.cpp. Every menu it opens is closed again.
    void round190xmPl (Xm190Kit& kit)
    {
        using namespace lynx;
        const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        const auto right = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
        const auto notch = [] (float deltaY) {
            juce::MouseWheelDetails w {};
            w.deltaY = deltaY; // (one notch of a Linux mouse wheel: JUCE's X11 peer gives 50/256)
            return w;
        };
        constexpr float down = -50.0f / 256.0f, up = 50.0f / 256.0f;
        struct Keep
        {
            layoutstyle::Style layout = layoutstyle::current();
            bool motion = ui::motion::enabled();
            int grid = EditorGlobals::get().getGridOption();
            bool wheel = plmouse::simpleWheelByTrack, zoomTop = plmouse::zoomKeepsTrackTop, rightDeletes = plmouse::rightClickDeletesEverywhere;
            ~Keep()
            {
                layoutstyle::setCurrent (layout);
                ui::motion::enabled() = motion;
                EditorGlobals::get().setGridOption (grid);
                plmouse::simpleWheelByTrack = wheel;
                plmouse::zoomKeepsTrackTop = zoomTop;
                plmouse::rightClickDeletesEverywhere = rightDeletes;
            }
        } keep;
        ui::motion::enabled() = false; // (the wheel jumps: no glide to wait for)
        const auto bar = (std::int64_t) 4 * ppq;
        // a song of `tracks` tracks, a `bars`-bar clip of pattern 0 on each, track t's from bar t * startBarStep
        const auto songWith = [bar] (int tracks, std::int64_t bars, int startBarStep) {
            auto song = Song::makeDefault();
            song.playlist.clear();
            for (int t = 0; t < tracks; ++t)
            {
                Clip c;
                c.kind = ClipKind::pattern;
                c.pattern = 0;
                c.track = t;
                c.start = bar * t * startBarStep;
                c.length = bar * bars;
                song.playlist.push_back (c);
            }
            return song;
        };
        const auto clipsOn = [] (const Song& s, int track) {
            std::vector<std::int64_t> starts;
            for (const auto& c : s.playlist)
                if (c.track == track)
                    starts.push_back (c.start);
            std::sort (starts.begin(), starts.end());
            return starts;
        };

        // ===== #484: the Slice line at the pointer's tip, the cut at the line (deepest zoom, 8 px a tick) ================
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            EditorGlobals::get().setGridOption (grid::noneOption); // (the reporter's "No snap")
            AudioEngine engine (false);
            engine.setSong (songWith (1, 4, 0));
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 500);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (maxPixelsPerTick * (double) bar, 1, 0); // (bar 2 at the left: inside the clip)
            playlist.setToolForSnapshot (EditTool::knife);
            const auto y = playlist.trackRowForSnapshot (0).getCentreY();
            const auto x0 = playlist.headerWidthForSnapshot() + 400;
            for (const auto alt : { false, true })
            {
                int worst = 0, onTick = 0, exact = 0;
                for (int x = x0; x < x0 + 64; ++x)
                {
                    playlist.mouseMove (Xm190Kit::event (playlist, { x, y }, alt ? juce::ModifierKeys (juce::ModifierKeys::altModifier) : juce::ModifierKeys()));
                    const auto line = playlist.sliceHoverXForSnapshot();
                    worst = juce::jmax (worst, std::abs (line - x));
                    const auto v = playlist.viewForSnapshot();
                    const auto tick = (x - playlist.headerWidthForSnapshot()) / v.pixelsPerTick + v.scrollTicks;
                    if (std::abs (tick - std::round (tick)) < 1.0e-6)
                    {
                        ++onTick;
                        exact += line == x ? 1 : 0;
                    }
                }
                kit.check (juce::String ("#484 ") + (alt ? "Alt (no snap)" : "No snap") + ", 8 px a tick: the line is never more than half a tick from the pointer",
                           worst <= (int) (maxPixelsPerTick / 2.0), "worst " + juce::String (worst) + " px");
                kit.check (juce::String ("#484 ") + (alt ? "Alt" : "No snap") + ": on a tick the line is at the pointer's pixel", onTick > 0 && exact == onTick,
                           juce::String (exact) + " / " + juce::String (onTick));
            }
            // a click moved by 2 px before the release (a hand on the mouse): the cut lands on the line drawn at the release
            const auto x = x0 + 13;
            playlist.mouseMove (Xm190Kit::event (playlist, { x + 2, y }, {}));
            const auto line = playlist.sliceHoverXForSnapshot();
            kit.snap (playlist, { line - 120, y - 60, 240, 120 }, "484-slice-line-deep-zoom");
            playlist.mouseDown (Xm190Kit::event (playlist, { x, y }, left));
            playlist.mouseDrag (Xm190Kit::event (playlist, { x + 2, y }, left));
            playlist.mouseUp (Xm190Kit::event (playlist, { x + 2, y }, {}));
            std::int64_t cut = -1;
            for (const auto& c : engine.getSong().playlist)
                if (c.start > 0)
                    cut = c.start;
            const auto cutX = cut >= 0 ? (int) std::lround (playlist.xOfTickForSnapshot ((double) cut)) : -1;
            kit.check ("#484 the click's cut is where the line was drawn at the release", engine.getSong().playlist.size() == 2 && cutX == line,
                       "line x " + juce::String (line) + ", cut at x " + juce::String (cutX) + " (tick " + juce::String (cut) + ")");
            EditorGlobals::get().setGridOption (keep.grid);
        }

        // ===== #485: the edge grip only for the tools that resize there (Draw, Paint) ====================================
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            auto song = songWith (1, 2, 0);
            auto second = song.playlist.front();
            second.start = 2 * bar; // (two clips end to end: a slice's two pieces)
            song.playlist.push_back (second);
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1000, 300);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (160.0, 0, 0);
            const auto r = playlist.clipBoundsForSnapshot (0);
            const auto edge = juce::Point<int> (r.getRight() - 2, r.getCentreY() + 4);
            juce::StringArray shown;
            for (const auto tool : { EditTool::pencil, EditTool::brush, EditTool::lasso, EditTool::knife, EditTool::eraser, EditTool::mute, EditTool::slip, EditTool::zoom })
            {
                playlist.setToolForSnapshot (tool);
                playlist.mouseMove (Xm190Kit::event (playlist, edge, {}));
                if (playlist.edgeGripForCheck())
                    shown.add (juce::String ((int) tool));
                if (tool == EditTool::knife)
                    kit.snap (playlist, r.withWidth (r.getWidth() * 2).expanded (8), "485-slice-at-a-cut-no-grip");
                if (tool == EditTool::pencil)
                    kit.snap (playlist, r.withWidth (r.getWidth() * 2).expanded (8), "485-draw-at-a-cut-grip");
            }
            kit.check ("#485 the edge grip shows for Draw and Paint only (not Select, Slice, Erase, Mute, Slip, Zoom)",
                       shown.joinIntoString (",") == juce::String ((int) EditTool::pencil) + "," + juce::String ((int) EditTool::brush),
                       "tools " + shown.joinIntoString (","));
        }

        // ===== #488 / #489: the Simple layout's wheel, one track a notch, its top at the pane's top =======================
        {
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            AudioEngine engine (false);
            engine.setSong (songWith (14, 1, 1));
            PlaylistComponent playlist (engine);
            playlist.setSimpleHeaders (true);
            playlist.setBounds (0, 0, 1200, 600);
            playlist.setVisible (true);
            playlist.setTrackHeightsForCheck ({ 1, 4, 7 }, 170); // (mixed heights, as the reporter's)
            playlist.setTrackHeightsForCheck ({ 2, 9 }, 60);
            const auto top = playlist.tracksTopForSnapshot();
            const auto at = juce::Point<int> (playlist.headerWidthForSnapshot() + 300, top + 100);
            const auto firstShown = [&] { return playlist.trackAtYForSnapshot (top); };
            const auto aligned = [&] { return playlist.trackYForSnapshot (firstShown()) == top; };
            playlist.setScrollYForSnapshot (0);
            juce::StringArray seen { juce::String (firstShown()) };
            bool allAligned = true;
            for (int n = 0; n < 6; ++n)
            {
                playlist.mouseWheelMove (Xm190Kit::event (playlist, at, {}), notch (down));
                seen.add (juce::String (firstShown()));
                allAligned = allAligned && aligned();
                if (n == 2)
                    kit.snap (playlist, {}, "488-simple-wheel-aligned");
            }
            kit.check ("#489 each notch down shows the next track at the top", seen.joinIntoString (",") == "0,1,2,3,4,5,6", seen.joinIntoString (","));
            kit.check ("#488 with mixed track heights every notch leaves a track's top at the pane's top", allAligned);
            juce::StringArray back;
            for (int n = 0; n < 6; ++n)
            {
                playlist.mouseWheelMove (Xm190Kit::event (playlist, at, {}), notch (up));
                back.add (juce::String (firstShown()));
                allAligned = allAligned && aligned();
            }
            kit.check ("#489 each notch up goes back one track, aligned", back.joinIntoString (",") == "5,4,3,2,1,0" && allAligned, back.joinIntoString (","));
            // from an unaligned place (the scroll bar, a trackpad) the next notch aligns again
            playlist.setScrollYForSnapshot (playlist.trackYForSnapshot (1) - top + 37);
            playlist.mouseWheelMove (Xm190Kit::event (playlist, at, {}), notch (down));
            kit.check ("#488 a notch from between two tops lands on the next top", aligned() && firstShown() == 2, "track " + juce::String (firstShown()));
            // the switch off: the fixed pixel step of before (two default rows)
            plmouse::simpleWheelByTrack = false;
            playlist.setScrollYForSnapshot (0);
            playlist.mouseWheelMove (Xm190Kit::event (playlist, at, {}), notch (down));
            const auto freeStep = playlist.scrollYForCheck();
            plmouse::simpleWheelByTrack = keep.wheel;
            kit.check ("#489 the extra off: the wheel scrolls freely (two default rows a notch)", freeStep == 2 * playlist.heightOfForCheck (0),
                       juce::String (freeStep) + " px, a row " + juce::String (playlist.heightOfForCheck (0)));
        }
        // the Pattern layout keeps FL's pixel scroll
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            engine.setSong (songWith (30, 1, 1));
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1200, 500);
            playlist.setVisible (true);
            playlist.setScrollYForSnapshot (0);
            playlist.mouseWheelMove (Xm190Kit::event (playlist, { playlist.headerWidthForSnapshot() + 300, 300 }, {}), notch (down));
            kit.check ("#488 the Pattern layout's wheel is unchanged (two rows of pixels, FL)", playlist.scrollYForCheck() == 2 * playlist.heightOfForCheck (0),
                       juce::String (playlist.scrollYForCheck()) + " px");
        }

        // ===== #490: Alt+wheel with the extra on keeps the hovered track's top in place ================================
        for (const auto simple : { false, true })
        {
            layoutstyle::setCurrent (simple ? layoutstyle::Style::simple : layoutstyle::Style::pattern);
            AudioEngine engine (false);
            engine.setSong (songWith (12, 1, 1));
            PlaylistComponent playlist (engine);
            playlist.setSimpleHeaders (simple);
            playlist.setBounds (0, 0, 1200, 600);
            playlist.setVisible (true);
            playlist.setScrollYForSnapshot (0);
            const auto alt = juce::ModifierKeys (juce::ModifierKeys::altModifier);
            const auto layout = juce::String (simple ? "Simple" : "Pattern");
            for (const auto on : { true, false })
            {
                plmouse::zoomKeepsTrackTop = on;
                playlist.setScrollYForSnapshot (playlist.trackYForSnapshot (1) - playlist.tracksTopForSnapshot() + 20); // (track 2 in the middle)
                const auto row = playlist.trackRowForSnapshot (2);
                const auto topBefore = row.getY();
                const auto heightBefore = row.getHeight();
                playlist.mouseWheelMove (Xm190Kit::event (playlist, { playlist.headerWidthForSnapshot() + 200, row.getCentreY() }, alt), notch (up));
                const auto after = playlist.trackRowForSnapshot (2);
                if (on)
                    kit.check ("#490 " + layout + ", extra on: Alt+wheel up grows the hovered track downwards, its top stays",
                               after.getHeight() > heightBefore && after.getY() == topBefore,
                               "top " + juce::String (topBefore) + " -> " + juce::String (after.getY()) + ", height " + juce::String (heightBefore) + " -> "
                                   + juce::String (after.getHeight()));
                else
                    kit.check ("#490 " + layout + ", extra off (FL): the zoom centres on the mouse, the top moves up", after.getHeight() > heightBefore && after.getY() < topBefore,
                               "top " + juce::String (topBefore) + " -> " + juce::String (after.getY()));
                playlist.resetTrackZoomForSnapshot();
            }
            plmouse::zoomKeepsTrackTop = keep.zoomTop;
        }

        // ===== #439: Draw + Shift+drag paints left and right on its first track (and the Paint tool; FL, round 190xt) ====================================
        for (const auto tool : { EditTool::pencil, EditTool::brush })
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            engine.setSong (songWith (1, 1, 0)); // (a one-bar clip of pattern 0 on the first track; the strokes go on empty tracks)
            for (int i = 0; i < (int) grid::options().size(); ++i) // (Bar snap: the copies a bar apart, on whole bars)
                if (grid::options()[(std::size_t) i].kind == grid::Kind::bar)
                    EditorGlobals::get().setGridOption (i);
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 900);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (60.0, 0, 0);
            playlist.setToolForSnapshot (tool);
            const auto mods = tool == EditTool::pencil ? juce::ModifierKeys (juce::ModifierKeys::shiftModifier) : juce::ModifierKeys();
            const auto press = left.withFlags (mods.getRawFlags());
            const auto xOfBar = [&] (double b) { return (int) std::lround (playlist.xOfTickForSnapshot (b * (double) bar)); };
            const auto yOf = [&] (int track) { return playlist.trackRowForSnapshot (track).getCentreY(); };
            const auto name = juce::String (tool == EditTool::pencil ? "Draw+Shift" : "Paint");
            // leftwards on track 3, from bar 9 to bar 5
            playlist.mouseDown (Xm190Kit::event (playlist, { xOfBar (8.5), yOf (3) }, press));
            for (double b = 8.3; b >= 4.2; b -= 0.4)
                playlist.mouseDrag (Xm190Kit::event (playlist, { xOfBar (b), yOf (3) }, press));
            playlist.mouseUp (Xm190Kit::event (playlist, { xOfBar (4.2), yOf (3) }, mods));
            const auto row3 = clipsOn (engine.getSong(), 3);
            kit.check ("#439 " + name + ": a stroke to the left paints every bar it crosses", row3 == std::vector<std::int64_t> ({ 4 * bar, 5 * bar, 6 * bar, 7 * bar, 8 * bar }),
                       juce::String ((int) row3.size()) + " clips");
            // straight down from track 4 to track 8 at bar 3, then up from track 12 to track 9 at bar 6
            playlist.mouseDown (Xm190Kit::event (playlist, { xOfBar (2.5), yOf (4) }, press));
            for (int t = 5; t <= 8; ++t)
                playlist.mouseDrag (Xm190Kit::event (playlist, { xOfBar (2.5), yOf (t) }, press));
            playlist.mouseUp (Xm190Kit::event (playlist, { xOfBar (2.5), yOf (8) }, mods));
            playlist.mouseDown (Xm190Kit::event (playlist, { xOfBar (5.5), yOf (12) }, press));
            for (int t = 11; t >= 9; --t)
                playlist.mouseDrag (Xm190Kit::event (playlist, { xOfBar (5.5), yOf (t) }, press));
            playlist.mouseUp (Xm190Kit::event (playlist, { xOfBar (5.5), yOf (9) }, mods));
            // round 190xt (FL 2026 on screen): the stroke keeps its first track — straight down / up paints nothing more,
            // the first clip stays alone on its track
            bool downOk = clipsOn (engine.getSong(), 4) == std::vector<std::int64_t> ({ 2 * bar }), upOk = clipsOn (engine.getSong(), 12) == std::vector<std::int64_t> ({ 5 * bar });
            for (int t = 5; t <= 8; ++t)
                downOk = downOk && clipsOn (engine.getSong(), t).empty();
            for (int t = 9; t <= 11; ++t)
                upOk = upOk && clipsOn (engine.getSong(), t).empty();
            kit.check ("#439 " + name + ": a stroke straight down keeps its first track (FL)", downOk);
            kit.check ("#439 " + name + ": a stroke straight up keeps its first track (FL)", upOk);
            // a diagonal stroke paints along the first track only (FL): from track 1 at bar 10 down to track 3 at bar 14
            playlist.mouseDown (Xm190Kit::event (playlist, { xOfBar (9.5), yOf (1) }, press));
            for (int k = 1; k <= 8; ++k)
                playlist.mouseDrag (Xm190Kit::event (playlist, { xOfBar (9.5 + k * 0.45), yOf (1 + k / 4) }, press));
            playlist.mouseUp (Xm190Kit::event (playlist, { xOfBar (13.1), yOf (3) }, mods));
            const auto lateOn = [&] (int t) {
                std::vector<std::int64_t> out;
                for (const auto start : clipsOn (engine.getSong(), t))
                    if (start >= 9 * bar)
                        out.push_back (start);
                return out;
            };
            const auto diagonalOk = lateOn (1) == std::vector<std::int64_t> ({ 9 * bar, 10 * bar, 11 * bar, 12 * bar, 13 * bar }) && lateOn (2).empty() && lateOn (3).empty();
            kit.check ("#439 " + name + ": a diagonal stroke paints along its first track only (FL)", diagonalOk,
                       juce::String ((int) lateOn (1).size()) + " on its track");
            // rightwards stays as it was (end to end on the grid)
            playlist.mouseDown (Xm190Kit::event (playlist, { xOfBar (10.5), yOf (14) }, press));
            for (double b = 10.9; b <= 13.6; b += 0.4)
                playlist.mouseDrag (Xm190Kit::event (playlist, { xOfBar (b), yOf (14) }, press));
            playlist.mouseUp (Xm190Kit::event (playlist, { xOfBar (13.6), yOf (14) }, mods));
            kit.check ("#439 " + name + ": a stroke to the right still paints end to end",
                       clipsOn (engine.getSong(), 14) == std::vector<std::int64_t> ({ 10 * bar, 11 * bar, 12 * bar, 13 * bar }));
            if (tool == EditTool::pencil)
                kit.snap (playlist, {}, "439-paint-every-direction");
            EditorGlobals::get().setGridOption (keep.grid);
        }

        // ===== #431: a click on the ruler past the song's end puts the song position there (FL); Play starts from the start
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            struct StandIn final : juce::AudioIODevice
            {
                StandIn() : juce::AudioIODevice ("round190xm", "test") {}
                juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
                juce::StringArray getInputChannelNames() override { return {}; }
                juce::Array<double> getAvailableSampleRates() override { return { 44100.0 }; }
                juce::Array<int> getAvailableBufferSizes() override { return { 256 }; }
                int getDefaultBufferSize() override { return 256; }
                juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
                void close() override {}
                bool isOpen() override { return true; }
                void start (juce::AudioIODeviceCallback*) override {}
                void stop() override {}
                bool isPlaying() override { return true; }
                juce::String getLastError() override { return {}; }
                int getCurrentBufferSizeSamples() override { return 256; }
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
            StandIn device;
            AudioEngine engine (true, 0, false, true); // (ready to play, no device: driven by hand)
            auto song = songWith (1, 4, 0);            // (the song ends at bar 5)
            song.mode = PlayMode::song;
            engine.setSong (song);
            engine.dispatchPendingMessages();
            engine.deviceCallback().audioDeviceAboutToStart (&device);
            std::vector<float> l (256), r (256);
            juce::AudioIODeviceCallbackContext context;
            float* outs[] = { l.data(), r.data() };
            const auto block = [&] { engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context); };
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 400);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (60.0, 0, 0);
            const auto at = juce::Point<int> ((int) std::lround (playlist.xOfTickForSnapshot (8.0 * (double) bar)) + 1, playlist.markerTagYForSnapshot() - 4);
            playlist.mouseDown (Xm190Kit::event (playlist, at, left));
            playlist.mouseUp (Xm190Kit::event (playlist, at, {}));
            block(); // (stopped: the audio thread takes the position)
            playlist.frameStepForSnapshot();
            const auto shown = engine.songPlayheadTicks();
            kit.check ("#431 stopped: a ruler click at bar 9 of a 4-bar song puts and shows the song position there (FL)",
                       std::abs (shown - 8.0 * (double) bar) < 1.0 && std::abs (engine.getTransport().positionTicks.load() - 8.0 * (double) bar) < 1.0,
                       "shown " + juce::String (shown / (double) bar, 3) + " bars");
            kit.snap (playlist, { 0, 0, 1400, 200 }, "431-position-past-the-end");
            engine.play();
            engine.dispatchPendingMessages();
            block();
            block();
            const auto playing = engine.getTransport().positionTicks.load();
            kit.check ("#431 Play from there starts at the song's start at once (FL)", playing >= 0.0 && playing < (double) bar / 4.0,
                       juce::String (playing / (double) bar, 3) + " bars");
            engine.stop();
            engine.dispatchPendingMessages();
            block();
        }

        // ===== #477: right-click deletes Playlist clips in every layout (LYNX extra, off by default) ======================
        for (const auto style : { layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
        {
            layoutstyle::setCurrent (style);
            AudioEngine engine (false);
            engine.setSong (songWith (3, 2, 2));
            PlaylistComponent playlist (engine);
            playlist.setSimpleHeaders (style == layoutstyle::Style::simple);
            if (style == layoutstyle::Style::clipLaunch)
                playlist.setLiveStyle (true);
            playlist.setBounds (0, 0, 1200, 500);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (120.0, 0, 0);
            const auto layout = juce::String (style == layoutstyle::Style::simple ? "Simple" : "Clip-launch");
            const auto body = [&] (int clip) { return playlist.clipBoundsForSnapshot (clip).getCentre(); };
            const auto rightClick = [&] (juce::Point<int> p) {
                playlist.mouseDown (Xm190Kit::event (playlist, p, right));
                playlist.mouseUp (Xm190Kit::event (playlist, p, {}));
                // (the menu's window is made in the press; asked at once: on a bare X server a menu opened while the app
                // is not yet the foreground one closes itself in its first timer tick)
                const auto menu = juce::PopupMenu::dismissAllActiveMenus();
                Xm190Kit::settle (30);
                Xm190Kit::closeModals();
                return menu;
            };
            plmouse::rightClickDeletesEverywhere = false;
            const auto menuOff = rightClick (body (0));
            kit.check ("#477 " + layout + ", extra off: a right click on a clip opens its menu (Live / BandLab)", menuOff && engine.getSong().playlist.size() == 3,
                       juce::String ((int) engine.getSong().playlist.size()) + " clips");
            plmouse::rightClickDeletesEverywhere = true;
            const auto icon = playlist.clipMenuButtonForCheck (0);
            const auto menuIcon = ! icon.isEmpty() && rightClick (icon.getCentre());
            kit.check ("#477 " + layout + ", extra on: the clip's menu icon still opens its menu", menuIcon && engine.getSong().playlist.size() == 3);
            const auto menuBody = rightClick (body (0));
            kit.check ("#477 " + layout + ", extra on: a right click on a clip deletes it (FL)", ! menuBody && engine.getSong().playlist.size() == 2,
                       juce::String ((int) engine.getSong().playlist.size()) + " clips");
            plmouse::rightClickDeletesEverywhere = keep.rightDeletes;
        }
    }
