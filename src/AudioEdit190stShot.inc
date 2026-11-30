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
    for (const auto& ch : song->channels) // (the samples the clips play: a WAV's cue points are read with it, issue #316)
        if (! ch.samplePath.empty())
            shotEngine.getSampleLibrary().load (juce::String::fromUTF8 (ch.samplePath.c_str()));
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

    // 6. (rollup 0.1.33 step 9: round 190sr's #349 join marks through round 190st's cuts) audio clips on tracks 1 and 3 cut by
    // FL's vertical drag over both tracks, then by Shift's slanted line: every cut side is marked "joined seamlessly" (FL's
    // declicker choice 1) with no fade, and the pieces continue each other's audio
    for (const bool slanted : { false, true })
    {
        auto audioSong = song;
        audioSong.playlist.clear();
        ChannelDef channel;
        channel.name = "Audio";
        channel.instrument = InstrumentKind::audioClip;
        audioSong.channels.push_back (channel);
        for (const int t : { 0, 2 })
        {
            Clip c;
            c.kind = ClipKind::audio;
            c.channel = (int) audioSong.channels.size() - 1;
            c.track = t;
            c.start = 0;
            c.length = 4 * bar;
            audioSong.playlist.push_back (c);
        }
        engine.setSong (audioSong);
        engine.dispatchPendingMessages();
        const auto aFrom = juce::Point<int> (xOf (bar), row (0)), aTo = juce::Point<int> (xOf (2 * bar), row (2));
        const auto mods = slanted ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier)
                                  : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        pl.mouseDown (mouseOn (pl, aFrom, mods, aFrom));
        pl.mouseDrag (mouseOn (pl, aTo, mods, aFrom));
        pl.mouseUp (mouseOn (pl, aTo, slanted ? juce::ModifierKeys (juce::ModifierKeys::shiftModifier) : juce::ModifierKeys(), aFrom));
        const auto& cut = engine.getSong().playlist;
        int pairs = 0;
        bool marks = true, seamless = true;
        for (const auto& left : cut)
            for (const auto& right : cut)
                if (&left != &right && left.track == right.track && left.end() == right.start)
                {
                    ++pairs;
                    marks = marks && clipops::declickChoice (left, 1) == clipops::declickJoined && clipops::declickChoice (right, 0) == clipops::declickJoined
                            && left.effectiveFadeOut() == 0 && right.effectiveFadeIn() == 0;
                    seamless = seamless && right.offset == left.offset + left.length;
                }
        const auto what = juce::String (slanted ? "Shift's slanted cut" : "the vertical cut over tracks 1-3");
        check ("349 x 340 " + what + " cut both audio clips", cut.size() == 4 && pairs == 2, juce::String ((int) cut.size()) + " clips, " + juce::String (pairs) + " joins");
        check ("349 x 340 " + what + ": every cut side is marked joined seamlessly, with no fade", pairs == 2 && marks);
        check ("349 x 340 " + what + ": the pieces continue the audio", pairs == 2 && seamless);
    }

    sliceextras::escapeCancels = escBefore;
    sliceextras::hoverLine = hoverBefore;
    layoutstyle::setCurrent (layoutBefore);
    // #316, #314, #291 (round 190st's second part)
    const auto second = audioedit190stStretchCheck (log, shotPrefix);
    return result == "OK" ? second : result;
}

// Round 190st: issues #316 (a WAV's cue points), #314 (stretch markers) and #291 (the stretch grip) through the real
// Playlist, off screen, on an 8 s WAV written here (clicks every half second; cue points "test1" at 1 s, "test2" at 3 s,
// the region "verse" 4..6 s, as REAPER and FL write them). Part of --audioedit190sttest / --selftest "audioedit190st".
juce::File audioedit190stWriteMarkersWav (const juce::File& file)
{
    juce::MemoryOutputStream o;
    const auto put32 = [&o] (std::uint32_t v) { o.writeInt ((int) v); };
    const auto put16 = [&o] (std::uint16_t v) { o.writeShort ((short) v); };
    const int rate = 44100, frames = rate * 8;
    juce::MemoryOutputStream data;
    for (int i = 0; i < frames; ++i)
    {
        const auto t = (double) i / rate;
        const auto ph = i % (rate / 2);
        const auto v = 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t)
                       + (ph < 4000 ? 0.7 * std::exp (-ph / 400.0) * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * t) : 0.0);
        const auto sample = (short) juce::jlimit (-32767, 32767, (int) std::lround (v * 32767.0));
        data.writeShort (sample);
        data.writeShort (sample);
    }
    juce::MemoryOutputStream cue, adtl;
    struct Point { std::uint32_t id, at, length; const char* name; };
    const Point points[] = { { 1, (std::uint32_t) rate, 0, "test1" }, { 2, (std::uint32_t) rate * 3, 0, "test2" }, { 3, (std::uint32_t) rate * 4, (std::uint32_t) rate * 2, "verse" } };
    cue.writeInt (3);
    adtl.write ("adtl", 4);
    for (const auto& p : points)
    {
        cue.writeInt ((int) p.id);
        cue.writeInt ((int) p.at);
        cue.write ("data", 4);
        cue.writeInt (0);
        cue.writeInt (0);
        cue.writeInt ((int) p.at);
        const auto len = (int) std::strlen (p.name) + 1 + 4;
        adtl.write ("labl", 4);
        adtl.writeInt (len);
        adtl.writeInt ((int) p.id);
        adtl.write (p.name, std::strlen (p.name) + 1);
        if (len & 1)
            adtl.writeByte (0);
        if (p.length > 0)
        {
            adtl.write ("ltxt", 4);
            adtl.writeInt (20);
            adtl.writeInt ((int) p.id);
            adtl.writeInt ((int) p.length);
            adtl.write ("rgn ", 4);
            for (int k = 0; k < 8; ++k)
                adtl.writeByte (0);
        }
    }
    const auto chunk = [&o] (const char* tag, const juce::MemoryOutputStream& body) {
        o.write (tag, 4);
        o.writeInt ((int) body.getDataSize());
        o.write (body.getData(), body.getDataSize());
        if (body.getDataSize() & 1)
            o.writeByte (0);
    };
    juce::MemoryOutputStream fmt;
    fmt.writeShort (1);
    fmt.writeShort (2);
    fmt.writeInt (rate);
    fmt.writeInt (rate * 4);
    fmt.writeShort (4);
    fmt.writeShort (16);
    juce::MemoryOutputStream body;
    body.write ("WAVE", 4);
    {
        const auto inner = [&body] (const char* tag, const juce::MemoryOutputStream& b) {
            body.write (tag, 4);
            body.writeInt ((int) b.getDataSize());
            body.write (b.getData(), b.getDataSize());
            if (b.getDataSize() & 1)
                body.writeByte (0);
        };
        inner ("fmt ", fmt);
        inner ("data", data);
        inner ("cue ", cue);
        inner ("LIST", adtl);
    }
    chunk ("RIFF", body);
    juce::ignoreUnused (put32, put16);
    file.replaceWithData (o.getData(), o.getDataSize());
    return file;
}

juce::String audioedit190stStretchCheck (juce::String& log, const juce::String& shotPrefix)
{
    using namespace lynx;
    juce::String result = "OK";
    const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
        if (! ok && result == "OK")
            result = "ERROR " + what;
    };
    const auto mouseOn = [] (juce::Component& target, juce::Point<int> p, juce::ModifierKeys mods, juce::Point<int> down, int clicks = 1) {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, down.toFloat(), now, clicks, false);
    };
    const auto menuTexts = [] (const juce::PopupMenu& m) {
        juce::StringArray t;
        for (juce::PopupMenu::MenuItemIterator it (m, true); it.next();)
            t.add (it.getItem().text);
        return t;
    };
    const auto subMenu = [] (const juce::PopupMenu& m, const juce::String& text) -> const juce::PopupMenu* {
        for (juce::PopupMenu::MenuItemIterator it (m, true); it.next();)
            if (it.getItem().text == text && it.getItem().subMenu != nullptr)
                return it.getItem().subMenu.get();
        return nullptr;
    };
    const auto layoutBefore = layoutstyle::current();
    const auto stretchBefore = EditorGlobals::get().stretchOnResize;
    const auto gripBefore = stretchgrip::patternOn, gripOtherBefore = stretchgrip::otherOn;
    layoutstyle::setCurrent (layoutstyle::Style::pattern);
    EditorGlobals::get().stretchOnResize = false;

    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-audioedit190st");
    dir.createDirectory();
    const auto wav = audioedit190stWriteMarkersWav (dir.getChildFile ("markers.wav"));
    AudioEngine engine (false);
    const auto sample = engine.getSampleLibrary().load (wav.getFullPathName());
    check ("316 the WAV's cue points are read with their labels", sample != nullptr && sample->fileMarkers.size() == 3
               && sample->fileMarkers[0].name == "test1" && sample->fileMarkers[2].name == "verse" && sample->fileMarkers[2].end == 6 * 44100,
           sample != nullptr ? juce::String ((int) sample->fileMarkers.size()) : "no sample");
    auto song = Song::makeDefault();
    song.bpm = 120.0;
    song.playlist.clear();
    ChannelDef ch;
    ch.name = "markers";
    ch.instrument = InstrumentKind::audioClip;
    ch.samplePath = wav.getFullPathName().toStdString();
    song.channels.push_back (ch);
    const auto channel = (int) song.channels.size() - 1;
    Clip c;
    c.kind = ClipKind::audio;
    c.channel = channel;
    c.track = 0;
    c.length = 16 * ppq; // (8 s at 120 BPM)
    song.playlist.push_back (c);
    if (song.playlistTracks.empty())
        song.playlistTracks.resize (1);
    song.playlistTracks[0].height = 90;
    engine.setSong (song);
    PlaylistComponent pl (engine);
    pl.setBounds (0, 0, 1400, 260);
    pl.setVisible (true);
    pl.setViewForSnapshot (280.0, 0, 0);
    engine.dispatchPendingMessages();
    pl.createComponentSnapshot (pl.getLocalBounds());
    ui::WaveformCache::getInstance()->waitUntilIdle (20000);
    const auto xOf = [&] (double seconds) { return (int) std::lround (pl.xOfTickForSnapshot (seconds * 2.0 * ppq)); };
    const auto bounds = pl.clipBoundsForSnapshot (0);
    const auto bodyTop = bounds.getY() + 13;
    const auto pixel = [&] (int x, int y) {
        const auto im = pl.createComponentSnapshot ({ x, y, 1, 1 }, true, 1.0f);
        return im.getPixelAt (0, 0).getARGB() & 0xffffffu;
    };
    const auto shoot = [&] (const juce::String& name) {
        if (shotPrefix.isNotEmpty())
        {
            pl.repaint();
            engine.dispatchPendingMessages();
            savePng (shot::snapshot (pl, pl.getLocalBounds()), shotPrefix + name);
        }
    };

    // ---- #316
    const auto flags = pl.fileFlagsForSnapshot (0);
    check ("316 three flags on the clip, the region's end too", flags.size() == 3 && flags[2].endTick >= 0.0, juce::String ((int) flags.size()));
    {
        juce::String seen;
        bool marker = false, start = false, end = false;
        for (int dy = 0; dy < 4; ++dy)
        {
            marker = marker || pixel (xOf (1.0), bodyTop + dy) == (filemarkers::markerColour & 0xffffffu);
            start = start || pixel (xOf (4.0), bodyTop + dy) == (filemarkers::regionStartColour & 0xffffffu);
            end = end || pixel (xOf (6.0) - 1, bodyTop + dy) == (filemarkers::regionEndColour & 0xffffffu); // (left of its line, as FL)
            seen << juce::String::toHexString ((int) pixel (xOf (1.0), bodyTop + dy)) << " ";
        }
        check ("316 FL's orange flag on the marker, blue on the region's start, darker blue on its end", marker && start && end, seen);
    }
    shoot ("-316-flags.png");
    {
        const auto h = pl.hintAt ({ xOf (1.0) + 1, bodyTop + 30 });
        check ("316 the hint bar names the marker (LYNX extra)", h.text.contains ("test1") && h.text.contains ("0:01.000"), h.text);
        const auto r = pl.hintAt ({ xOf (6.0), bodyTop + 30 });
        check ("316 and the region with its span", r.text.contains ("verse") && r.text.contains ("0:04.000") && r.text.contains ("0:06.000"), r.text);
        filemarkers::hintsOn = false;
        check ("316 no name with its switch off", ! pl.hintAt ({ xOf (1.0) + 1, bodyTop + 30 }).text.contains ("test1"));
        filemarkers::hintsOn = true;
    }
    {
        const auto menu = pl.getClipMenuForSnapshot (0);
        const auto* regions = subMenu (menu, tr ("Select region"));
        const auto names = regions != nullptr ? menuTexts (*regions) : juce::StringArray();
        check ("316 Select region lists the labels, as FL", names.contains ("test1") && names.contains ("test2") && names.contains ("verse"),
               names.joinIntoString (", "));
        check ("316 the clip menu copies them to the Playlist (LYNX extra)", menuTexts (menu).contains (tr ("Copy file markers to the Playlist")));
        const auto* stretchMenu = subMenu (menu, tr ("Stretch markers"));
        const auto items = stretchMenu != nullptr ? menuTexts (*stretchMenu) : juce::StringArray();
        check ("314 the clip menu's Stretch markers submenu", items.contains (tr ("Edit stretch markers")) && items.contains (tr ("Add markers at transients"))
                   && items.contains (tr ("Auto-warp")) && items.contains (tr ("Quantize audio")) && items.contains (tr ("Remove all stretch markers")),
               items.joinIntoString (", "));
        juce::StringArray top;
        for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
            top.add (it.getItem().text);
        check ("314 Auto-warp and Quantize audio moved into it", ! top.contains (tr ("Auto-warp")) && ! top.contains (tr ("Quantize audio")) && top.contains (tr ("Stretch markers")));
        if (shotPrefix.isNotEmpty())
        {
            saveMenus ({ tr ("Select region") }, { regions != nullptr ? *regions : juce::PopupMenu() }, shotPrefix + "-316-select-region.png");
            saveMenus ({ tr ("Stretch markers") }, { stretchMenu != nullptr ? *stretchMenu : juce::PopupMenu() }, shotPrefix + "-314-stretch-menu.png");
            saveMenus ({ tr ("Audio clip") }, { menu }, shotPrefix + "-314-316-clip-menu.png");
        }
    }
    pl.copyFileMarkersForSnapshot (0);
    {
        const auto& markers = engine.getSong().markers();
        const auto has = [&markers] (const char* name, std::int64_t tick) {
            return std::any_of (markers.begin(), markers.end(), [&] (const Marker& m) { return m.name == name && std::abs (m.tick - tick) <= 1; });
        };
        check ("316 Copy file markers: Playlist markers at 1 s, 3 s and 4 s (beats 2, 6, 8)", has ("test1", 2 * ppq) && has ("test2", 6 * ppq) && has ("verse", 8 * ppq),
               juce::String ((int) markers.size()));
    }

    // ---- #314: Edit stretch markers (nothing moves), a marker by key at the mouse, then dragged, slid, removed
    engine.editSong ([] (Song& s) { s.markers().clear(); });
    engine.editSong ([] (Song& s) { clipwarp::beginEdit (s, 0, 8.0); });
    engine.dispatchPendingMessages();
    check ("314 Edit stretch markers: the start and the end, the clip's length unchanged", pl.warpMarkersForSnapshot (0).size() == 2
               && engine.getSong().playlist[0].length == 16 * ppq);
    pl.mouseMove (mouseOn (pl, { xOf (2.0), bodyTop + 30 }, {}, { xOf (2.0), bodyTop + 30 }));
    pl.runAction ("playlist.addStretchMarker");
    auto markers = pl.warpMarkersForSnapshot (0);
    check ("314 the key adds a marker at the mouse, on the beat it plays", markers.size() == 3 && std::abs (markers[1].seconds - 2.0) < 0.01
               && std::abs (markers[1].beats - 4.0) < 0.01, markers.size() == 3 ? juce::String (markers[1].seconds, 3) : juce::String ((int) markers.size()));
    // the speed readout while the mouse is on the flag
    const auto flagAt = juce::Point<int> ((int) std::lround (pl.xOfTickForSnapshot (warpedit::clipTickOfBeat (engine.getSong().playlist[0], 4.0))), bodyTop + 2);
    pl.mouseMove (mouseOn (pl, flagAt, {}, flagAt));
    check ("314 pointing at a flag shows the speeds (LYNX extra)", pl.warpHoverClipForSnapshot() == 0);
    // a plain drag: the marker and its audio to beat 3.5 (both sides stretch)
    const auto to = juce::Point<int> ((int) std::lround (pl.xOfTickForSnapshot (3.5 * ppq)), flagAt.y);
    pl.mouseDown (mouseOn (pl, flagAt, juce::ModifierKeys::leftButtonModifier, flagAt));
    pl.mouseDrag (mouseOn (pl, to, juce::ModifierKeys::leftButtonModifier, flagAt));
    shoot ("-314-dragging.png");
    pl.mouseUp (mouseOn (pl, to, {}, flagAt));
    markers = pl.warpMarkersForSnapshot (0);
    check ("314 a drag moves the marker to beat 3.5", markers.size() == 3 && std::abs (markers[1].beats - 3.5) < 0.01 && std::abs (markers[1].seconds - 2.0) < 0.01,
           markers.size() == 3 ? juce::String (markers[1].beats, 3) : juce::String());
    pl.mouseMove (mouseOn (pl, to, {}, to));
    shoot ("-314-speeds.png");
    // Shift + drag: the marker stays on its beat, the audio slides under it (half a beat later = a quarter second earlier audio)
    const auto slideTo = to + juce::Point<int> ((int) std::lround (pl.xOfTickForSnapshot (ppq / 2.0) - pl.xOfTickForSnapshot (0.0)), 0);
    const auto shift = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier;
    pl.mouseDown (mouseOn (pl, to, shift, to));
    pl.mouseDrag (mouseOn (pl, slideTo, shift, to));
    pl.mouseUp (mouseOn (pl, slideTo, juce::ModifierKeys::shiftModifier, to));
    markers = pl.warpMarkersForSnapshot (0);
    check ("314 Shift + drag slides the audio under the marker", markers.size() == 3 && std::abs (markers[1].beats - 3.5) < 0.01 && markers[1].seconds < 1.95,
           markers.size() == 3 ? juce::String (markers[1].seconds, 3) : juce::String());
    // the layouts' words: Live's in Clip-launch, the same markers
    layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
    {
        const auto menu = pl.getClipMenuForSnapshot (0);
        check ("314 Clip-launch says Warp markers, on the same data", subMenu (menu, tr ("Warp markers")) != nullptr && pl.warpMarkersForSnapshot (0).size() == 3);
    }
    layoutstyle::setCurrent (layoutstyle::Style::simple);
    check ("314 Simple keeps them too", pl.warpMarkersForSnapshot (0).size() == 3 && subMenu (pl.getClipMenuForSnapshot (0), tr ("Stretch markers")) != nullptr);
    layoutstyle::setCurrent (layoutstyle::Style::pattern);
    // a double click on the flag removes it
    const auto flagNow = juce::Point<int> ((int) std::lround (pl.xOfTickForSnapshot (warpedit::clipTickOfBeat (engine.getSong().playlist[0], 3.5))), bodyTop + 2);
    pl.mouseDoubleClick (mouseOn (pl, flagNow, juce::ModifierKeys::leftButtonModifier, flagNow, 2));
    check ("314 a double click on a flag removes it", pl.warpMarkersForSnapshot (0).size() == 2, juce::String ((int) pl.warpMarkersForSnapshot (0).size()));

    // ---- #291: the stretch grip (off in the Pattern layout by default, so switched on here)
    engine.editSong ([] (Song& s) { s.channels.back().sampler.warp.clear(); });
    engine.dispatchPendingMessages();
    const auto lengthNow = [&] { return engine.getSong().playlist[0].length; };
    const auto band = [&] { return pl.gripBandForSnapshot (0); };
    const auto at = [&] (double ticks) { return juce::Point<int> ((int) std::lround (pl.xOfTickForSnapshot (ticks)), (int) band().getCentreY()); };
    EditorGlobals::get().stretchOnResize = true;
    const auto before = lengthNow();
    pl.mouseWheelMove (mouseOn (pl, at (4.0 * ppq), {}, at (4.0 * ppq)), [] { juce::MouseWheelDetails w {}; w.deltaY = 0.2f; return w; }());
    check ("291 off in the Pattern layout: the wheel doesn't stretch", lengthNow() == before);
    stretchgrip::patternOn = true;
    shoot ("-291-grip.png");
    const auto g0 = at (4.0 * ppq), g1 = at (3.75 * ppq);
    pl.mouseDown (mouseOn (pl, g0, juce::ModifierKeys::leftButtonModifier, g0));
    check ("291 a press on the grip grabs it", pl.gripDraggingForSnapshot());
    pl.mouseDrag (mouseOn (pl, g1, juce::ModifierKeys::leftButtonModifier, g0));
    shoot ("-291-dragging.png");
    pl.mouseUp (mouseOn (pl, g1, {}, g0));
    check ("291 beat 4 dropped on beat 3.75: 16 beats -> 15", lengthNow() == 15 * ppq, juce::String (lengthNow()));
    const auto beforeWheel = lengthNow();
    pl.mouseWheelMove (mouseOn (pl, at (3.75 * ppq), {}, at (3.75 * ppq)), [] { juce::MouseWheelDetails w {}; w.deltaY = 0.2f; return w; }());
    check ("291 a wheel notch over the grip: one grid step longer at the mouse", lengthNow() > beforeWheel, juce::String (beforeWheel) + " -> " + juce::String (lengthNow()));
    pl.selectClipsForSnapshot ({ 0 });
    const auto beforeKey = lengthNow();
    pl.runAction ("playlist.stretchShorter");
    check ("291 the unbound key: one grid step shorter at the end", lengthNow() < beforeKey, juce::String (beforeKey) + " -> " + juce::String (lengthNow()));

    stretchgrip::patternOn = gripBefore;
    stretchgrip::otherOn = gripOtherBefore;
    EditorGlobals::get().stretchOnResize = stretchBefore;
    layoutstyle::setCurrent (layoutBefore);
    dir.deleteRecursively();
    return result;
}
