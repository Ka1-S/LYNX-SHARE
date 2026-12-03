    // Round 190uf (Discord, sidthenugget, 0.1.32: "stretched clips don't loop properly in latest" — "fill one or 2 bars,
    // stretch the clip 3-4 times and you will see there is a big gap between where it should loop (bar 3)").
    // FL 2026 (/R renders and a live look, 12-02; docs/analise/REA_rodada190uf.md): a pattern clip made longer than its
    // pattern plays and shows the pattern once, the rest empty. LYNX's "Stretched pattern clips loop their pattern" (on by
    // default) repeats the pattern every pattern length, FL's length: the notes' end rounded up to whole bars, or a length
    // set for the pattern. The cause: a track clip drawn with the pencil (as long as the last clip resized on its track) and
    // the Simple layout's empty 4-bar clip took that drawn length as the pattern's SET length, so 2 bars written into an
    // 8-bar clip repeated after 8 bars. Now such a length is a draft (Pattern::draftLength): it holds while the clip is
    // empty and gives way to the notes' length once there are notes.
    // Checks (Linux and Windows; no window is opened): (1) render-based repeat positions against FL's rule for patterns of
    // 1, 1.5, 2 and 3 bars, a note tail across the bar line, a set length, step-only notes, a drawn track clip and the
    // Simple layout's clip, each stretched 3-4x; with the option off, FL's own: once (FL 2026 /R); (2) the Playlist draws
    // the notes where they play (a snapshot, one track per case); (3) the reporter's gestures through the real
    // Playlist (pencil, edge drag) and Piano roll (pencil) on a track whose clips own their notes; (4) the project file, an
    // .flp export (FL reads a clip without a section as its pattern's length: a stretched clip now carries its section, as
    // FL writes one) and import, and the copy for 0.1.32.
    // Included in the app class of Main.cpp; --round190uftest <report> [<shot prefix>] and --selftest "round190uf".
    juce::String round190ufCheck (juce::String& log, const juce::String& shots = {})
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
        const auto loopWas = stretchedClipsLoop();
        const auto layoutBefore = layoutstyle::current();
        const auto trackOnlyBefore = trackonly::enabled();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        trackonly::setEnabled (false);
        setStretchedClipsLoop (true);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        constexpr double sampleRate = 44100.0, bpm = 120.0;
        constexpr std::int64_t beat = ppq;
        const auto barOf = [] (const Song& s) { return s.barTicks(); };

        // A song with one hi-hat channel (LYNX's Hat: a short burst, no sample to load), 120 BPM, Song mode, no pattern
        const auto baseSong = [&] {
            auto s = Song::makeDefault();
            s.bpm = bpm;
            s.channels.edit().clear();
            ChannelDef hat;
            hat.instrument = InstrumentKind::hat;
            hat.name = "Hat";
            hat.mixerTrack = 0;
            s.channels.push_back (hat);
            s.patterns.clear();
            s.playlist.clear();
            s.mode = PlayMode::song;
            s.currentPattern = 0;
            return s;
        };
        // notes on beats 0 .. beats-1 (a quarter note's first half each; the last one `lastLength` beats), keys rising
        const auto beatNotes = [] (Pattern& p, int beats, double lastLength = 0.5, bool steps = false) {
            for (int b = 0; b < beats; ++b)
            {
                Note n;
                n.key = 60 + b % 12;
                n.start = (std::int64_t) b * beat;
                n.length = steps ? ticksPerStep : (std::int64_t) std::llround ((b == beats - 1 ? lastLength : 0.5) * (double) beat);
                n.velocity = 0.8f;
                n.channel = 0;
                p.notes.push_back (n);
            }
            p.sortNotes();
        };
        // FL's rule, written out apart from LYNX's code: the pattern's length in beats (a set length, else the notes' end
        // rounded up to whole 4-beat bars), and the beats of a clip that sound (once with the option off, as FL plays it)
        const auto flBeats = [] (int noteBeats, double lastLength, int setBars) {
            if (setBars > 0)
                return setBars * 4;
            const auto end = (double) (noteBeats - 1) + lastLength;
            return std::max (4, (int) std::ceil (end / 4.0 - 1e-9) * 4);
        };
        const auto expectedBeats = [] (int noteBeats, int periodBeats, int clipBeats, bool loops) {
            juce::String s;
            for (int k = 0; k < clipBeats; ++k)
                s << ((loops ? k % periodBeats : k) < noteBeats ? "x" : ".");
            return s;
        };
        // render the song offline from its start: which beats sound (a burst within 40 ms of the beat)
        const auto renderBeats = [&] (const Song& song, int clipBeats, int fromBeat = 0) {
            AudioEngine engine (false);
            engine.setSong (song);
            settle (20);
            std::vector<float> left;
            AudioEngine::RenderOptions o;
            o.seconds = (double) (fromBeat + clipBeats) * 60.0 / bpm + 0.3;
            o.sampleRate = sampleRate;
            o.pluginWarmUp = false;
            o.capture = [&left] (const float* l, const float*, int n) { left.insert (left.end(), l, l + n); };
            engine.renderOffline (o);
            juce::String s;
            for (int k = fromBeat; k < fromBeat + clipBeats; ++k)
            {
                const auto from = (std::size_t) ((double) k * 60.0 / bpm * sampleRate), to = from + (std::size_t) (0.04 * sampleRate);
                float peak = 0.0f;
                for (auto i = from; i < to && i < left.size(); ++i)
                    peak = std::max (peak, std::abs (left[i]));
                s << (peak > 0.01f ? "x" : ".");
            }
            return s;
        };

        // ---- (1) the cases: notes on the first beats, the clip stretched 3-4x; render-based repeat positions
        struct Case
        {
            juce::String name;
            int noteBeats;
            double lastLength;
            int setBars;
            bool steps;
            int draft; // 0: an FL pattern; 1: a track clip the pencil drew 8 bars long; 2: the Simple layout's empty 4 bars
            int clipBeats;
        };
        const std::vector<Case> cases {
            { "1 bar of notes, clip 4x", 4, 0.5, 0, false, 0, 16 },
            { "1.5 bars of notes (2-bar pattern), clip 3x", 6, 0.5, 0, false, 0, 24 },
            { "2 bars of notes, clip 4x", 8, 0.5, 0, false, 0, 32 },
            { "3 bars of notes, clip 4x", 12, 0.5, 0, false, 0, 48 },
            { "2 bars of notes in a pattern set to 4 bars, clip 3x", 8, 0.5, 4, false, 0, 48 },
            { "2 bars, the last note's tail across bar 3 (3-bar pattern), clip 8 bars", 8, 1.5, 0, false, 0, 32 },
            { "step sequencer only (1 bar of steps), clip 4x", 4, 0.5, 0, true, 0, 16 },
            { "track clip drawn 8 bars long, 2 bars written, clip 16 bars", 8, 0.5, 0, false, 1, 64 },
            { "Simple layout's empty 4-bar clip, 2 bars written, clip 12 bars", 8, 0.5, 0, false, 2, 48 },
        };
        // builds the case's song: its clip on track `track` from `startBeat`
        const auto caseSong = [&] (const Case& c, Song& s, int track, int startBeat) {
            const auto bar = barOf (s);
            int pattern = -1;
            if (c.draft == 1)
            {
                while ((int) s.playlistTracks.size() <= track)
                    s.playlistTracks.push_back ({});
                auto& t = s.playlistTracks[(std::size_t) track];
                t.mode = PlaylistTrackMode::instrument;
                t.channel = 0;
                t.ownClips = true;
                pattern = trackclips::newClip (s, track, 8 * bar); // (the pencil after an 8-bar clip was resized there)
            }
            else if (c.draft == 2)
            {
                simpletracks::Request q;
                q.kind = simpletracks::Kind::instrument;
                q.name = "Keys";
                ChannelDef hat;
                hat.instrument = InstrumentKind::hat;
                q.channel = hat;
                q.emptyBars = 4; // (SimpleWorkflow's "Instrument": a pattern to write into, round 190ds)
                const auto before = s.playlist.size();
                const auto r = simpletracks::addTrack (s, q);
                pattern = r.pattern;
                // the clip the call placed, moved to this case's row (the layout keeps one track per instrument)
                if (s.playlist.size() > before)
                    s.playlist.edit().erase (s.playlist.edit().begin() + (std::ptrdiff_t) before, s.playlist.edit().end());
            }
            else
            {
                Pattern p;
                p.name = c.name.toStdString();
                p.lengthTicks = (std::int64_t) c.setBars * bar;
                s.patterns.push_back (p);
                pattern = (int) s.patterns.size() - 1;
            }
            auto& p = s.patterns[(std::size_t) pattern];
            const auto endBefore = notesEnd (p);
            beatNotes (p, c.noteBeats, c.lastLength, c.steps);
            if (c.draft == 2) // (the Simple track's own channel)
                for (auto& n : p.notes.edit())
                    n.channel = (int) s.channels.size() - 1;
            growSetLengthToNotes (p, endBefore, bar); // (what the Piano roll's edits do, round 190ra)
            Clip clip;
            clip.kind = ClipKind::pattern;
            clip.pattern = pattern;
            clip.track = track;
            clip.start = (std::int64_t) startBeat * beat;
            clip.length = (std::int64_t) c.clipBeats * beat;
            s.playlist.push_back (clip);
            return pattern;
        };
        for (const auto& c : cases)
        {
            auto song = baseSong();
            const auto pattern = caseSong (c, song, 0, 0);
            const auto period = flBeats (c.noteBeats, c.lastLength, c.setBars);
            const auto length = song.patterns[(std::size_t) pattern].effectiveLength (song.meter());
            check (c.name + ": the pattern is " + juce::String (period / 4.0, 1) + " bars (FL's length)", length == (std::int64_t) period * beat,
                   juce::String ((double) length / (double) barOf (song), 2) + " bars");
            const auto want = expectedBeats (c.noteBeats, period, c.clipBeats, true);
            const auto got = renderBeats (song, c.clipBeats);
            check (c.name + ": the render repeats every " + juce::String (period) + " beats", got == want, "want " + want + " got " + got);
            if (c.draft == 0)
            {
                setStretchedClipsLoop (false);
                const auto once = renderBeats (song, c.clipBeats);
                setStretchedClipsLoop (true);
                const auto fl = expectedBeats (c.noteBeats, period, c.clipBeats, false);
                check (c.name + ": option off plays the pattern once, as FL 2026 renders it", once == fl, "want " + fl + " got " + once);
            }
        }
        {
            // a drawn clip that is still empty keeps its drawn length (the Piano roll and the Playlist show 8 bars to write into)
            auto s = baseSong();
            PlaylistTrack t;
            t.mode = PlaylistTrackMode::instrument;
            t.channel = 0;
            t.ownClips = true;
            s.playlistTracks = { t };
            const auto p = trackclips::newClip (s, 0, 8 * barOf (s));
            check ("an empty drawn clip keeps its drawn length (a draft)", s.patterns[(std::size_t) p].draftLength
                                                                             && s.patterns[(std::size_t) p].effectiveLength (s.meter()) == 8 * barOf (s));
            // a length the user picks is the pattern's own (the Channel rack's Length, the pattern menu)
            beatNotes (s.patterns[(std::size_t) p], 8);
            s.patterns[(std::size_t) p].lengthTicks = 8 * barOf (s);
            s.patterns[(std::size_t) p].draftLength = false;
            check ("a length chosen for it is kept (8 bars, 2 written)", s.patterns[(std::size_t) p].effectiveLength (s.meter()) == 8 * barOf (s));
        }

        // ---- (2) the Playlist draws the notes where they play: one track per case (the first six as FL's live look,
        // gui.flp), a snapshot, a mark per beat
        {
            auto song = baseSong();
            std::vector<int> rows;
            for (std::size_t k = 0; k < cases.size(); ++k)
            {
                while (song.playlistTracks.size() <= k)
                    song.playlistTracks.push_back ({});
                caseSong (cases[k], song, (int) k, 0);
                rows.push_back ((int) k);
            }
            AudioEngine offline (false);
            offline.setSong (song);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            closeModals();
            ui.selectTabForSnapshot (2);
            auto& pl = ui.getPlaylistForSnapshot();
            pl.setBounds (0, 0, 1500, 820);
            constexpr double pxPerBar = 48.0; // 12 px a beat (FL 2026's default zoom in the live look, for the side-by-side)
            pl.setViewForSnapshot (pxPerBar, 0, 0);
            settle (40);
            const auto picture = pl.createComponentSnapshot (pl.getLocalBounds(), true, 1.0f);
            if (shots.isNotEmpty())
            {
                savePng (picture, shots + "-01-playlist.png");
                savePng (pl.createComponentSnapshot (pl.getLocalBounds(), true, 1.5f), shots + "-01-playlist@150.png");
            }
            const juce::Image::BitmapData px (picture, juce::Image::BitmapData::readOnly);
            const auto& s = offline.getSong();
            for (std::size_t k = 0; k < cases.size(); ++k)
            {
                const auto& c = cases[k];
                int clipIndex = -1;
                for (std::size_t i = 0; i < s.playlist.size(); ++i)
                    if (s.playlist[i].track == (int) k)
                        clipIndex = (int) i;
                const auto r = clipIndex >= 0 ? pl.clipBoundsForSnapshot (clipIndex) : juce::Rectangle<int>();
                if (r.isEmpty() || r.getBottom() > picture.getHeight())
                {
                    check (c.name + ": the clip is drawn", false, r.toString());
                    continue;
                }
                // the clip's body under its name strip; its background = its most common colour
                const auto top = r.getY() + juce::jmax (10, r.getHeight() / 3), bottom = r.getBottom() - 2;
                std::map<juce::uint32, int> counts;
                for (int y = top; y < bottom; ++y)
                    for (int x = r.getX() + 2; x < juce::jmin (r.getRight() - 2, picture.getWidth()); x += 3)
                        ++counts[px.getPixelColour (x, y).getARGB()];
                juce::uint32 bg = 0;
                int most = -1;
                for (const auto& [colour, n] : counts)
                    if (n > most)
                        most = n, bg = colour;
                const auto bgc = juce::Colour (bg);
                const auto far = [&bgc] (juce::Colour p) {
                    return std::abs ((int) p.getRed() - (int) bgc.getRed()) + std::abs ((int) p.getGreen() - (int) bgc.getGreen())
                           + std::abs ((int) p.getBlue() - (int) bgc.getBlue()) > 60;
                };
                const auto beatPx = pxPerBar / 4.0;
                juce::String drawn;
                for (int b = 0; b < c.clipBeats; ++b)
                {
                    const auto x0 = r.getX() + (int) std::lround (b * beatPx);
                    int hits = 0;
                    for (int x = x0 + 1; x <= x0 + 5 && x < r.getRight() - 1; ++x)
                        for (int y = top; y < bottom; ++y)
                            hits += far (px.getPixelColour (x, y)) ? 1 : 0;
                    drawn << (hits >= 2 ? "x" : ".");
                }
                // what the clip should show at each beat's first pixels: a note of the pass covers that point (a long
                // note's tail reaches into the next beat)
                const auto period = flBeats (c.noteBeats, c.lastLength, c.setBars);
                juce::String want;
                for (int b = 0; b < c.clipBeats; ++b)
                {
                    const auto local = (double) (b % period) + 2.0 / 12.0; // (the probed columns: 1-5 px of 12 a beat)
                    bool covered = false;
                    for (int k = 0; k < c.noteBeats; ++k)
                    {
                        const auto length = c.steps ? 0.25 : (k == c.noteBeats - 1 ? c.lastLength : 0.5);
                        covered = covered || (local >= (double) k && local < (double) k + length);
                    }
                    want << (covered ? "x" : ".");
                }
                check (c.name + ": the Playlist draws the notes where they play", drawn == want, "want " + want + " drawn " + drawn);
            }
        }

        // ---- (3) the reporter's gestures: a track whose clips own their notes (the Pattern layout; Track-only and the
        // Simple layout draw the same way). Pencil: clip A; its edge dragged to 8 bars; pencil: clip B (8 bars, as the last
        // one resized there); 8 notes drawn in B with the Piano roll's pencil (2 bars); B's edge dragged to 16 bars.
        {
            auto song = baseSong();
            PlaylistTrack t;
            t.mode = PlaylistTrackMode::instrument;
            t.channel = 0;
            t.ownClips = true;
            t.name = "Hat";
            song.playlistTracks = { t };
            Pattern keep; // (a song keeps one pattern: an ordinary one, not on the Playlist)
            keep.name = "Pattern 1";
            song.patterns.push_back (keep);
            AudioEngine offline (false);
            offline.setSong (song);
            offline.setSelectedChannel (0);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            closeModals();
            ui.selectTabForSnapshot (2);
            auto& pl = ui.getPlaylistForSnapshot();
            pl.setBounds (0, 0, 1500, 600);
            constexpr double pxPerBar = 32.0; // (A, the gap and B stretched to 16 bars fit the view)
            pl.setViewForSnapshot (pxPerBar, 0, 0);
            pl.setToolForSnapshot (EditTool::pencil);
            settle (30);
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            auto& mouse = static_cast<juce::Component&> (pl);
            const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const auto event = [&source, &pl] (juce::Point<int> p, juce::ModifierKeys mods, juce::Point<int> downAt) {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, downAt.toFloat(), now, 1, false);
            };
            const auto press = [&] (juce::Point<int> a, juce::Point<int> b) {
                mouse.mouseDown (event (a, left, a));
                if (b != a)
                {
                    mouse.mouseDrag (event (a + (b - a) / 2, left, a));
                    mouse.mouseDrag (event (b, left, a));
                }
                mouse.mouseUp (event (b, {}, a));
                offline.dispatchPendingMessages();
                settle (20);
            };
            const auto row = pl.trackRowForSnapshot (0);
            const auto y = row.getCentreY();
            const auto& s = offline.getSong();
            const auto bar = barOf (s);
            // calibrate: the pencil at x = 400 draws clip A; the grid's x of tick 0 from where it landed
            press ({ 400, y }, { 400, y });
            check ("gesture: the pencil draws a clip on the track", s.playlist.size() == 1, juce::String ((int) s.playlist.size()));
            if (s.playlist.size() == 1)
            {
                const auto a = s.playlist[0];
                const auto ra = pl.clipBoundsForSnapshot (0);
                const auto x0 = ra.getX() - (int) std::lround ((double) a.start / (double) bar * pxPerBar);
                const auto xOf = [&] (std::int64_t tick) { return x0 + (int) std::lround ((double) tick / (double) bar * pxPerBar); };
                check ("gesture: clip A is one bar (an empty track clip's first length)", a.length == bar && s.patterns[(std::size_t) a.pattern].trackClip,
                       juce::String ((double) a.length / (double) bar, 2));
                // A's right edge dragged to 8 bars
                press ({ ra.getRight() - 2, y }, { xOf (a.start + 8 * bar), y });
                check ("gesture: A's edge dragged to 8 bars", s.playlist[0].length == 8 * bar, juce::String ((double) s.playlist[0].length / (double) bar, 2));
                // the pencil on the empty track after A: clip B, as long as A was made (round 190ne)
                const auto bStart = a.start + 10 * bar;
                press ({ xOf (bStart) + 4, y }, { xOf (bStart) + 4, y });
                int b = -1;
                for (std::size_t i = 0; i < s.playlist.size(); ++i)
                    if (s.playlist[i].start >= bStart - bar)
                        b = (int) i;
                check ("gesture: the pencil draws clip B, 8 bars long (the last length resized there)", b >= 0 && s.playlist[(std::size_t) b].length == 8 * bar,
                       b >= 0 ? juce::String ((double) s.playlist[(std::size_t) b].length / (double) bar, 2) : juce::String ("none"));
                if (b >= 0)
                {
                    const auto clipB = s.playlist[(std::size_t) b];
                    const auto pb = clipB.pattern;
                    // 8 notes on the beats of B's first 2 bars with the Piano roll's pencil (B is the current pattern)
                    check ("gesture: B is the pattern the Piano roll edits", s.currentPattern == pb, juce::String (s.currentPattern) + " / " + juce::String (pb));
                    {
                        PianoRollComponent roll (offline);
                        roll.setBounds (0, 0, 1200, 520);
                        roll.setVisible (true);
                        roll.setPixelsPerTickForTests (0.1);
                        roll.setToolForSnapshot (EditTool::pencil);
                        offline.sendChangeMessage();
                        offline.dispatchPendingMessages();
                        roll.setViewForTests (0.0, 14, 60); // (C5 in the middle of the view, the bars from the start)
                        log << "     Piano roll: C5 at " << roll.pointForSnapshot (60, 0).toString() << " in " << roll.getLocalBounds().toString() << "\n";
                        for (int k = 0; k < 8; ++k)
                        {
                            const auto at = roll.pointForSnapshot (60, (std::int64_t) k * beat);
                            roll.pressForSnapshot (at);
                            roll.releaseForSnapshot (at);
                            offline.dispatchPendingMessages();
                        }
                    }
                    const auto& pat = s.patterns[(std::size_t) pb];
                    std::int64_t end = 0;
                    for (const auto& n : pat.notes)
                        end = std::max (end, n.start + n.length);
                    check ("gesture: the Piano roll's pencil wrote 8 notes in B's first 2 bars", pat.notes.size() == 8 && end <= 2 * bar,
                           juce::String ((int) pat.notes.size()) + " notes, end " + juce::String ((double) end / (double) bar, 2) + " bars");
                    check ("gesture: B's pattern is now 2 bars long (its notes), so it repeats at bar 3",
                           pat.effectiveLength (s.meter()) == 2 * bar, juce::String ((double) pat.effectiveLength (s.meter()) / (double) bar, 2) + " bars");
                    check ("gesture: writing into B left its 8-bar clip as drawn", s.playlist[(std::size_t) b].length == 8 * bar,
                           juce::String ((double) s.playlist[(std::size_t) b].length / (double) bar, 2));
                    // B's right edge dragged to 16 bars (8 repeats of its 2 bars)
                    const auto rb = pl.clipBoundsForSnapshot (b);
                    press ({ rb.getRight() - 2, y }, { xOf (clipB.start + 16 * bar), y });
                    check ("gesture: B's edge dragged to 16 bars", s.playlist[(std::size_t) b].length == 16 * bar,
                           juce::String ((double) s.playlist[(std::size_t) b].length / (double) bar, 2));
                    // where B sounds: every 2 bars, no gap from bar 3 (FL's length of its notes)
                    auto alone = s;
                    alone.playlist = { s.playlist[(std::size_t) b] };
                    alone.playlist.edit()[0].start = 0;
                    const auto got = renderBeats (alone, 64);
                    const auto want = expectedBeats (8, 8, 64, true);
                    check ("gesture: B's render repeats its 2 bars from bar 3 on, no gap", got == want, "want " + want + " got " + got);
                    if (shots.isNotEmpty())
                    {
                        pl.setViewForSnapshot (pxPerBar, 0, 0);
                        settle (40);
                        savePng (pl.createComponentSnapshot ({ 0, 0, pl.getWidth(), juce::jmin (pl.getHeight(), row.getBottom() + 40) }, true, 1.0f), shots + "-02-gestures.png");
                        savePng (pl.createComponentSnapshot ({ 0, 0, pl.getWidth(), juce::jmin (pl.getHeight(), row.getBottom() + 40) }, true, 1.5f), shots + "-02-gestures@150.png");
                    }
                    // the project file: B keeps its notes' length; an empty drawn clip stays a draft; an older LYNX reads the same
                    const auto json = ProjectFile::toJson (s);
                    juce::String error;
                    const auto back = ProjectFile::fromJson (json, error);
                    check ("file: B reopens 2 bars long", back && back->patterns[(std::size_t) pb].effectiveLength (back->meter()) == 2 * bar);
                    const auto copy = olderlynx::forRelease (s, "0.1.32");
                    const auto old = juce::JSON::parse (copy.json);
                    check ("file: the copy for 0.1.32 gives B the automatic length (0.1.32 then repeats it at bar 3 too)",
                           copy.ok && ! old["patterns"][pb].hasProperty ("length") && ! old["patterns"][pb].hasProperty ("draftLength"),
                           juce::JSON::toString (old["patterns"][pb], true).substring (0, 160));
                }
            }
            closeModals();
        }
        {
            // the file keeps a draft as it is (empty or written); the copy for 0.1.32 plays the same
            auto s = baseSong();
            PlaylistTrack t;
            t.mode = PlaylistTrackMode::instrument;
            t.channel = 0;
            t.ownClips = true;
            s.playlistTracks = { t };
            const auto empty = trackclips::newClip (s, 0, 8 * barOf (s));
            const auto filled = trackclips::newClip (s, 0, 8 * barOf (s));
            beatNotes (s.patterns[(std::size_t) filled], 8);
            juce::String error;
            const auto back = ProjectFile::fromJson (ProjectFile::toJson (s), error);
            check ("file: an empty drawn clip reopens as a draft of 8 bars", back && back->patterns[(std::size_t) empty].draftLength
                                                                                && back->patterns[(std::size_t) empty].effectiveLength (back->meter()) == 8 * barOf (s));
            check ("file: a filled drawn clip reopens as it was (a draft, 2 bars: its notes)", back && back->patterns[(std::size_t) filled].draftLength
                                                                                                   && back->patterns == s.patterns
                                                                                                   && back->patterns[(std::size_t) filled].effectiveLength (back->meter()) == 2 * barOf (s));
            const auto old = juce::JSON::parse (olderlynx::forRelease (s, "0.1.32").json);
            check ("file: the copy for 0.1.32 keeps the empty clip's drawn length, gives the filled one the automatic length",
                   (juce::int64) old["patterns"][empty].getProperty ("length", 0) == 8 * barOf (s) && ! old["patterns"][filled].hasProperty ("length")
                       && ! old["patterns"][empty].hasProperty ("draftLength") && ! old["patterns"][filled].hasProperty ("draftLength"));
        }

        // ---- (4) .flp: FL reads a pattern clip without a section (start/end −1) as its pattern's length (FL 2026 /R, 12-02:
        // a 4-bar clip of a 1-bar pattern written that way rendered 1 bar; a 1-bar clip of a 2-bar pattern played 2 bars).
        // A clip at its pattern's own length keeps FL's "no section"; any other clip carries its section, as FL saves one.
        {
            auto s = baseSong();
            const auto bar = barOf (s);
            for (int k = 0; k < 3; ++k)
            {
                Pattern p;
                p.name = "P" + std::to_string (k + 1);
                beatNotes (p, 8); // 2 bars
                s.patterns.push_back (p);
            }
            const auto add = [&s] (int pattern, std::int64_t start, std::int64_t length, std::int64_t offset) {
                Clip c;
                c.kind = ClipKind::pattern;
                c.pattern = pattern;
                c.track = pattern;
                c.start = start;
                c.length = length;
                c.offset = offset;
                s.playlist.push_back (c);
            };
            add (0, 0, 2 * bar, 0);   // the pattern's own length
            add (1, 0, 8 * bar, 0);   // stretched 4x
            add (2, 0, bar, 0);       // made shorter
            flpexport::Report report;
            const auto bytes = flpexport::exportFlp (s, {}, report);
            const auto project = flp::parseProject (bytes);
            juce::StringArray sections;
            for (const auto& arr : project.arrangements)
                for (const auto& it : arr.items)
                    if (it.kind == flp::PlaylistItem::Kind::pattern)
                        sections.add (juce::String (it.index) + ":" + juce::String (it.patternStartTick) + "/" + juce::String (it.patternEndTick) + " len " + juce::String (it.length));
            const auto flPpq = (std::int64_t) project.header.ppq;
            const auto itemOf = [&project] (int index) -> const flp::PlaylistItem* {
                for (const auto& arr : project.arrangements)
                    for (const auto& it : arr.items)
                        if (it.kind == flp::PlaylistItem::Kind::pattern && it.index == index)
                            return &it;
                return nullptr;
            };
            const auto* own = itemOf (1);
            const auto* stretched = itemOf (2);
            const auto* shorter = itemOf (3);
            check (".flp: a clip at its pattern's length has no section (FL's own way)", own != nullptr && own->patternStartTick == -1 && own->patternEndTick == -1,
                   sections.joinIntoString (", "));
            check (".flp: a stretched clip carries its section 0 .. 8 bars (FL then plays it 8 bars long)",
                   stretched != nullptr && stretched->patternStartTick == 0 && stretched->patternEndTick == (std::int32_t) (8 * 4 * flPpq), sections.joinIntoString (", "));
            check (".flp: a shortened clip carries its section 0 .. 1 bar", shorter != nullptr && shorter->patternStartTick == 0
                                                                               && shorter->patternEndTick == (std::int32_t) (4 * flPpq), sections.joinIntoString (", "));
            // and back: the import gives the same clips (start, length, offset)
            const auto again = importFlp (project);
            juce::StringArray clips;
            bool same = again.playlist.size() == s.playlist.size();
            for (const auto& c : again.playlist)
            {
                clips.add (juce::String (c.pattern) + ":" + juce::String ((double) c.length / (double) bar, 2) + "/" + juce::String (c.offset));
                bool found = false;
                for (const auto& o : s.playlist)
                    found = found || (o.start == c.start && o.length == c.length && o.offset == c.offset && o.track == c.track);
                same = same && found;
            }
            check (".flp: the import gives the same clips back", same, clips.joinIntoString (", "));
            // the pattern lengths survive the trip (automatic: from the notes)
            check (".flp: the stretched clip's pattern is still 2 bars after the trip (it repeats at bar 3)",
                   again.patterns.size() >= 2 && again.patterns[1].effectiveLength (again.meter()) == 2 * bar);
        }

        setStretchedClipsLoop (loopWas);
        layoutstyle::setCurrent (layoutBefore);
        trackonly::setEnabled (trackOnlyBefore);
        closeModals();
        return result;
#endif
    }
