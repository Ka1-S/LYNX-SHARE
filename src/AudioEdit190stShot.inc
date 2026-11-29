// Round 190st (audio editing block B: issues #314, #316, #339, #340, #291): Playlist shots of one audio clip project.
// LYNX --audioedit190stshot <prefix> <project.lynx> [pixelsPerBar] [trackHeight]: the Playlist (1400 x 260) with the
// project's first track as tall as asked and the waveforms loaded, written to <prefix>-playlist.png. No window, nothing
// saved.

static bool runAudioEdit190stShot (const juce::String& prefix, const juce::File& project, double pixelsPerBar, int trackHeight)
{
    using namespace lynx;
    juce::String error;
    auto song = ProjectFile::load (project, error);
    if (! song)
    {
        std::cerr << "audioedit190stshot: " << error << "\n";
        return false;
    }
    if (song->playlistTracks.empty())
        song->playlistTracks.resize (1);
    song->playlistTracks[0].height = trackHeight;
    AudioEngine shotEngine (false);
    shotEngine.setSong (std::move (*song));
    PlaylistComponent playlist (shotEngine);
    playlist.setBounds (0, 0, 1400, 260);
    playlist.setVisible (true);
    playlist.setViewForSnapshot (pixelsPerBar, 0, 0);
    shotEngine.dispatchPendingMessages();
    playlist.createComponentSnapshot (playlist.getLocalBounds()); // (starts the waveform's analysis)
    ui::WaveformCache::getInstance()->waitUntilIdle (20000);
    playlist.repaint();
    shotEngine.dispatchPendingMessages();
    savePng (shot::snapshot (playlist, playlist.getLocalBounds()), prefix + "-playlist.png");
    // the geometry the mocks and the checks draw on: the first clip's bounds and the x of every half second of the song
    juce::String geometry;
    const auto clip = playlist.clipBoundsForSnapshot (0);
    geometry << "clip " << clip.getX() << " " << clip.getY() << " " << clip.getWidth() << " " << clip.getHeight() << "\n";
    const auto& shotSong = shotEngine.getSong();
    for (int half = 0; half <= 40; ++half)
        geometry << "sec " << juce::String (half * 0.5, 1) << " " << juce::String (playlist.xOfTickForSnapshot (half * 0.5 * shotSong.bpm / 60.0 * (double) ppq), 2) << "\n";
    juce::File (prefix + "-geometry.txt").replaceWithText (geometry);
    return true;
}

// Round 190st: issues #339 / #340 through the real Playlist, off screen (--audioedit190sttest <report> [shotPrefix], and
// --selftest "audioedit190st"). The Slice tool (EditTool::knife) on three tracks with clips on the first and the third:
// the hover line where a click would cut, FL's vertical held line over the press's to the pointer's tracks and its cut at
// the pointer's x (FL 2026 live check raw/g-s*), Shift's slanted line, Escape dropping the cut, and both extras off.
juce::String audioedit190stCheck (juce::String& log, const juce::String& shotPrefix = {})
{
    using namespace lynx;
    juce::String result = "OK";
    const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
        if (! ok && result == "OK")
            result = "ERROR " + what;
    };
    const auto mouseOn = [] (juce::Component& target, juce::Point<int> p, juce::ModifierKeys mods, juce::Point<int> down) {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, down.toFloat(), now, 1, false);
    };
    const auto layoutBefore = layoutstyle::current();
    const auto escBefore = sliceextras::escapeCancels, hoverBefore = sliceextras::hoverLine;
    layoutstyle::setCurrent (layoutstyle::Style::pattern);
    sliceextras::escapeCancels = sliceextras::hoverLine = true;
    const auto bar = (std::int64_t) 4 * ppq;

    AudioEngine engine (false);
    auto song = Song::makeDefault();
    song.playlist.clear();
    for (const int t : { 0, 2 })
    {
        Clip c;
        c.kind = ClipKind::pattern;
        c.pattern = 0;
        c.track = t;
        c.start = 0;
        c.length = 4 * bar;
        song.playlist.push_back (c);
    }
    engine.setSong (song);
    PlaylistComponent pl (engine);
    pl.setBounds (0, 0, 1400, 420);
    pl.setVisible (true);
    pl.setViewForSnapshot (280.0, 0, 0);
    pl.setToolForSnapshot (EditTool::knife);
    engine.dispatchPendingMessages();
    const auto row = [&] (int track) { return pl.trackRowForSnapshot (track).getCentreY(); };
    const auto xOf = [&] (double ticks) { return (int) std::lround (pl.xOfTickForSnapshot (ticks)); };
    const auto clips = [&] { return (int) engine.getSong().playlist.size(); };
    const auto starts = [&] (int track) {
        juce::StringArray s;
        for (const auto& c : engine.getSong().playlist)
            if (c.track == track)
                s.add (juce::String (c.start));
        s.sort (true);
        return s.joinIntoString (",");
    };
    const auto shoot = [&] (const juce::String& name) {
        if (shotPrefix.isNotEmpty())
        {
            pl.repaint();
            engine.dispatchPendingMessages();
            savePng (shot::snapshot (pl, pl.getLocalBounds()), shotPrefix + name);
        }
    };
    const auto pixel = [&] (int x, int y) {
        const auto im = pl.createComponentSnapshot ({ x, y, 1, 1 }, true, 1.0f);
        return im.getPixelAt (0, 0).getARGB() & 0xffffffu;
    };

    // 1. hover (LYNX extra): the line at the x a click cuts at (snapped as the click: between beats 5 and 6 here)
    const auto hoverAt = juce::Point<int> (xOf (bar + ppq + ppq / 4.0), row (1));
    pl.sliceHoverForSnapshot (hoverAt);
    const auto hx = pl.sliceHoverXForSnapshot();
    check ("340 hover line on, near the mouse", hx >= xOf (bar + ppq) && hx <= xOf (bar + 2 * ppq), juce::String (hx));
    shoot ("-340-hover.png");
    sliceextras::hoverLine = false;
    pl.sliceHoverForSnapshot (hoverAt + juce::Point<int> (30, 0));
    check ("340 hover line off with its switch", pl.sliceHoverXForSnapshot() < 0);
    sliceextras::hoverLine = true;

    // 2. FL's held line: pressed on track 1, dragged to track 3 at another x — vertical at the pointer, blue
    const auto from = juce::Point<int> (xOf (bar), row (0)), to = juce::Point<int> (xOf (2 * bar), row (2));
    pl.mouseDown (mouseOn (pl, from, juce::ModifierKeys::leftButtonModifier, from));
    pl.mouseDrag (mouseOn (pl, to, juce::ModifierKeys::leftButtonModifier, from));
    check ("340 slicing while held", pl.slicingForSnapshot());
    check ("340 no hover line while held", pl.sliceHoverXForSnapshot() < 0);
    {
        const auto p1 = pixel (to.x, row (1)), p0 = pixel (from.x, row (1));
        check ("340 the held line is FL's blue at the pointer's x on the track between", p1 == (sliceextras::lineColour & 0xffffffu),
               juce::String::toHexString ((int) p1));
        check ("340 and not at the press's x (vertical, not slanted)", p0 != (sliceextras::lineColour & 0xffffffu));
    }
    shoot ("-340-held.png");
    pl.mouseUp (mouseOn (pl, to, juce::ModifierKeys(), from));
    check ("340 the release cuts the clips of tracks 1 and 3 at the pointer's x", clips() == 4 && starts (0) == "0," + juce::String (2 * bar)
                                                                                     && starts (2) == "0," + juce::String (2 * bar),
           starts (0) + " | " + starts (2));

    // 3. Shift: the slanted line from the press point (FL's Shift), the cut where it crosses each track's middle
    engine.setSong (song);
    engine.dispatchPendingMessages();
    const auto sTo = juce::Point<int> (xOf (3 * bar), row (2));
    pl.mouseDown (mouseOn (pl, from, juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier, from));
    pl.mouseDrag (mouseOn (pl, sTo, juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier, from));
    shoot ("-340-held-shift.png");
    pl.mouseUp (mouseOn (pl, sTo, juce::ModifierKeys::shiftModifier, from));
    check ("340 Shift cuts along the slanted line", starts (0) == "0," + juce::String (bar) && starts (2) == "0," + juce::String (3 * bar),
           starts (0) + " | " + starts (2));

    // 4. #339: Escape while held drops the cut; the release then changes nothing
    engine.setSong (song);
    engine.dispatchPendingMessages();
    pl.mouseDown (mouseOn (pl, from, juce::ModifierKeys::leftButtonModifier, from));
    pl.mouseDrag (mouseOn (pl, to, juce::ModifierKeys::leftButtonModifier, from));
    const auto took = pl.sliceKeyForSnapshot (juce::KeyPress (juce::KeyPress::escapeKey));
    check ("339 Escape is taken while the Slice tool is held", took && ! pl.slicingForSnapshot());
    shoot ("-339-after-escape.png");
    pl.mouseUp (mouseOn (pl, to, juce::ModifierKeys(), from));
    check ("339 and the release cuts nothing", clips() == 2, juce::String (clips()));
    // with the switch off Escape is left alone (FL) and the release cuts
    sliceextras::escapeCancels = false;
    pl.mouseDown (mouseOn (pl, from, juce::ModifierKeys::leftButtonModifier, from));
    pl.mouseDrag (mouseOn (pl, to, juce::ModifierKeys::leftButtonModifier, from));
    pl.sliceKeyForSnapshot (juce::KeyPress (juce::KeyPress::escapeKey));
    check ("339 off: still slicing after Escape", pl.slicingForSnapshot());
    pl.mouseUp (mouseOn (pl, to, juce::ModifierKeys(), from));
    check ("339 off: the release cuts as FL", clips() == 4, juce::String (clips()));

    sliceextras::escapeCancels = escBefore;
    sliceextras::hoverLine = hoverBefore;
    layoutstyle::setCurrent (layoutBefore);
    return result;
}
