    // Round 190ut (0.1.33): issues #389 and #390 (yannikthegenius) and queue item 132 (round 190up's follow-up). FL Studio
    // 2026 checked live (raw/ of /mnt/e/lynx-work/small3_190ut, docs/analise/REA_rodada190ut.md):
    //  - #389: an audio track linked to Insert 1: the Playlist LED mutes the Playlist track only and the Mixer's switch the
    //    insert only, both ways (b05-b08). FL keeps two mutes. With LYNX's "Link Playlist tracks to mixer tracks" a track
    //    has one mute: the header's M is lit by either, sets both, and the Mixer's switch carries the track along
    //    (autolink::followMutes), so they agree; without the switch FL's two mutes stay apart;
    //  - #390: a knob or mute switch of a channel of a multi-selection changes that channel only, with every modifier
    //    (c04-c10): two LYNX extras (core/RackGroup.h): Shift+drag (on), the plain gestures (off);
    //  - item 132: the Playlist's Ctrl+click selects a clip alone, Ctrl+Shift+click toggles, Ctrl+drag from a clip draws a
    //    box, a Shift box adds or takes out as its first clip was (e01-e11, f01); Shift on empty space paints with the Draw
    //    tool (f02) and slices along a slanted line with the Slice tool (g14), whose Shift+click cuts nothing (g02, g10).
    // Included in the app class of Main.cpp; --round190uttest <report> [<shot prefix>] and --selftest "round190ut".
    juce::String round190utCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        const auto motionWas = std::exchange (ui::motion::enabled(), false);
        const auto modsWere = juce::ModifierKeys::currentModifiers;
        const auto layoutWas = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const auto shiftDragWas = rackgroup::shiftDrag();
        const auto plainWas = rackgroup::plainGestures();
        rackgroup::shiftDrag() = true;
        rackgroup::plainGestures() = false;

        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto ev = [&] (juce::Component& c, juce::Point<int> p, juce::ModifierKeys mods, juce::Point<int> down, bool dragged) {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down.toFloat(), now, 1, dragged);
        };
        const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
        const auto shift = left.withFlags (juce::ModifierKeys::shiftModifier);
        const auto ctrl = left.withFlags (juce::ModifierKeys::commandModifier); // (FL's Ctrl: Cmd on a Mac, ui/FlMods.h)
        const auto ctrlShift = ctrl.withFlags (juce::ModifierKeys::shiftModifier);
        const auto alt = left.withFlags (juce::ModifierKeys::altModifier);
        const auto click = [&] (juce::Component& c, juce::Point<int> p, juce::ModifierKeys mods) {
            c.mouseDown (ev (c, p, mods, p, false));
            c.mouseUp (ev (c, p, mods.withoutMouseButtons(), p, false));
        };
        const auto dragFrom = [&] (juce::Component& c, juce::Point<int> a, juce::Point<int> b, juce::ModifierKeys mods) {
            c.mouseDown (ev (c, a, mods, a, false));
            for (int i = 1; i <= 8; ++i)
                c.mouseDrag (ev (c, a + (b - a) * i / 8, mods, a, true));
            c.mouseUp (ev (c, b, mods.withoutMouseButtons(), a, true));
        };
        const auto shot = [&] (juce::Component& c, const juce::String& name, std::optional<juce::Rectangle<int>> area = {}) {
            if (shots.isNotEmpty())
                savePng (shot::snapshot (c, area), shots + "-" + name + ".png");
        };

        // --- the extras: listed, their defaults, their key map actions ----------------------------------------------------
        for (const auto* id : { "rack.shiftDragSelection", "rack.selectionControls" })
        {
            const extras::Item* item = nullptr;
            for (const auto& i : extras::items)
                if (i.id == id)
                    item = &i;
            check (juce::String ("Settings › LYNX extras lists ") + id + " under Channel Rack", item != nullptr && item->section == "Channel Rack");
            check (juce::String (id) + ": its key map action exists (Manage shortcuts)", keys::findAction (id) != nullptr);
        }
        check ("Shift+drag is on by default (FL's Shift does nothing on these knobs), off in FL-exact",
               extras::defaultOn ("rack.shiftDragSelection") && ! extras::flExactOn ("rack.shiftDragSelection"));
        check ("the plain gestures are off by default and in FL-exact (they change FL's drag and click)",
               ! extras::defaultOn ("rack.selectionControls") && ! extras::flExactOn ("rack.selectionControls"));

        // --- #389: the linked header's M and the Mixer's switch ---------------------------------------------------------
        {
            auto song = Song::makeDefault();
            song.bpm = 130.0;
            song.playlist.clear();
            for (int t = 0; t < 3 && t < (int) song.patterns.size(); ++t)
            {
                Clip c;
                c.kind = ClipKind::pattern;
                c.track = t;
                c.pattern = t;
                c.start = 0;
                c.length = song.barTicks();
                song.playlist.push_back (c);
            }
            autolink::setOn (song, true);
            AudioEngine engine (false);
            engine.setSong (song);
            engine.dispatchPendingMessages();
            const auto insert = autolink::linkedInsertOf (engine.getSong(), 0);
            check ("#389 Track 1 is linked to a mixer track (the switch on)", insert > 0 && insert < (int) engine.getSong().mixer.size(), juce::String (insert));
            if (insert > 0 && insert < (int) engine.getSong().mixer.size())
            {
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1100, 420);
                playlist.setVisible (true);
                playlist.setViewForSnapshot (120.0, 0, 0);
                engine.dispatchPendingMessages();
                MixerStrips strips (engine);
                strips.setBounds (0, 0, 1100, 640);
                strips.setVisible (true);
                engine.dispatchPendingMessages();
                const auto states = [&] {
                    return juce::String ("insert ") + (engine.getSong().mixer[(std::size_t) insert].muted ? "muted" : "on") + ", track "
                           + (engine.getSong().isTrackMuted (0) ? "muted" : "on");
                };
                const auto both = [&] (bool muted) { return engine.getSong().mixer[(std::size_t) insert].muted == muted && engine.getSong().isTrackMuted (0) == muted; };
                const auto led = playlist.trackLedForSnapshot (0);
                check ("#389 the linked header shows M", ! led.isEmpty(), led.toString());
                const auto header = juce::Rectangle<int> (0, playlist.trackYForSnapshot (0) - 2, 420, playlist.trackYForSnapshot (2) - playlist.trackYForSnapshot (0));
                const auto mixerShot = [&] (const juce::String& name) {
                    const auto mute = strips.muteAreaForSnapshot (insert);
                    shot (strips, name, juce::Rectangle<int> (0, 0, juce::jmin (strips.getWidth(), mute.getRight() + 160), strips.getHeight()));
                };
                shot (playlist, "389-01-header-before", header);
                click (playlist, led.getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 M on the linked header mutes the mixer track and the Playlist track (one undo step)", both (true), states());
                shot (playlist, "389-02-header-m-on", header);
                mixerShot ("389-02-mixer-after-m");
                // the Mixer's switch unmutes the insert: the track follows, M goes out (the video: M stayed lit)
                click (strips, strips.muteAreaForSnapshot (insert).getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 the Mixer's switch unmutes both: M and the switch agree", both (false), states());
                shot (playlist, "389-03-header-after-mixer-unmute", header);
                mixerShot ("389-03-mixer-unmuted");
                click (strips, strips.muteAreaForSnapshot (insert).getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 the Mixer's switch mutes both: M lights", both (true), states());
                shot (playlist, "389-04-header-after-mixer-mute", header);
                click (playlist, led.getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 M unmutes both", both (false), states());
                engine.undo();
                engine.dispatchPendingMessages();
                check ("#389 undo brings both back muted (one step)", both (true), states());
                engine.undo();
                engine.dispatchPendingMessages();
                check ("#389 undo again: both unmuted (the Mixer's click was one step too)", both (false), states());
                // a Playlist track muted on its own (an FL project's track mute): M is lit, one click unmutes both
                engine.editSong ([] (Song& s) { s.playlistTracks[0].muted = true; });
                check ("#389 a Playlist solo / FL's own track mute leaves the mixer track alone",
                       ! engine.getSong().mixer[(std::size_t) insert].muted && engine.getSong().isTrackMuted (0), states());
                click (playlist, led.getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 ... and M (lit by it) unmutes it", both (false), states());
                // issue #265's track (a clip that plays through another insert) mutes with it
                {
                    const auto other = insert + 5 < (int) engine.getSong().mixer.size() ? insert + 5 : insert - 1;
                    engine.editSong ([other] (Song& song2) {
                        if (! song2.channels.empty())
                            song2.channels[0].mixerTrack = other;
                    });
                    click (strips, strips.muteAreaForSnapshot (insert).getCentre(), left);
                    engine.dispatchPendingMessages();
                    check ("#389 / #265 the Mixer's switch mutes the Playlist track too (its clips through other inserts go quiet)", both (true), states());
                    click (strips, strips.muteAreaForSnapshot (insert).getCentre(), left);
                    engine.dispatchPendingMessages();
                }
                // saved and opened again: both states as they were
                {
                    engine.editSong ([insert] (Song& s) {
                        s.mixer[(std::size_t) insert].muted = true;
                        s.playlistTracks[0].muted = true;
                    });
                    juce::String error;
                    const auto again = ProjectFile::fromJson (ProjectFile::toJson (engine.getSong()), error);
                    check ("#389 .lynx keeps both mutes and the switch", again.has_value() && again->mixer[(std::size_t) insert].muted && again->isTrackMuted (0)
                                                                          && again->linkTracksToMixer, error);
                    flpexport::Options options;
                    flpexport::Report report;
                    const auto flp = importFlp (flp::parseProject (flpexport::exportFlp (engine.getSong(), options, report)));
                    const auto flInsert = autolink::linkedInsertOf (flp, 0) > 0 ? autolink::linkedInsertOf (flp, 0) : insert;
                    check ("#389 an .flp keeps the Playlist track's mute and the mixer track's (FL's two mutes)",
                           flp.isTrackMuted (0) && flInsert < (int) flp.mixer.size() && flp.mixer[(std::size_t) flInsert].muted,
                           juce::String (flInsert));
                    engine.editSong ([insert] (Song& s) {
                        s.mixer[(std::size_t) insert].muted = false;
                        s.playlistTracks[0].muted = false;
                    });
                }
                // the switch off: FL's own audio / instrument track, its LED and the Mixer's switch apart (FL b05-b08)
                engine.editSong ([] (Song& s) { s.linkTracksToMixer = false; });
                engine.dispatchPendingMessages();
                playlist.setViewForSnapshot (120.0, 0, 0);
                const auto flLed = playlist.trackLedForSnapshot (0);
                click (playlist, flLed.getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 switch off (FL): the LED mutes the Playlist track only",
                       engine.getSong().isTrackMuted (0) && ! engine.getSong().mixer[(std::size_t) insert].muted, states());
                shot (playlist, "389-05-fl-led-off", header);
                click (strips, strips.muteAreaForSnapshot (insert).getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 switch off (FL): the Mixer's switch mutes the insert only, the track stays as it was",
                       engine.getSong().isTrackMuted (0) && engine.getSong().mixer[(std::size_t) insert].muted, states());
                click (playlist, flLed.getCentre(), left);
                engine.dispatchPendingMessages();
                check ("#389 switch off (FL): the LED unmutes the track, the insert stays muted (FL b07, b08)",
                       ! engine.getSong().isTrackMuted (0) && engine.getSong().mixer[(std::size_t) insert].muted, states());
                mixerShot ("389-06-fl-mixer-stays-muted");
            }
        }

        // --- item 132: FL's Playlist selection and Slice tool -----------------------------------------------------------
        {
            auto song = Song::makeDefault();
            song.bpm = 130.0;
            song.playlist.clear();
            song.mode = PlayMode::song;
            const auto bar = song.barTicks();
            // the FL session's layout (raw/d02): A, B, C on Track 1 (bars 1, 3, 5), D, E on Track 2 (bars 2, 4), F, G on Track 3
            const std::vector<std::pair<int, int>> layout { { 0, 0 }, { 0, 2 }, { 0, 4 }, { 1, 1 }, { 1, 3 }, { 2, 0 }, { 2, 2 } };
            const auto clips = [&] {
                std::vector<Clip> out;
                for (const auto& [track, at] : layout)
                {
                    Clip c;
                    c.kind = ClipKind::pattern;
                    c.pattern = 0;
                    c.track = track;
                    c.start = at * bar;
                    c.length = bar;
                    out.push_back (c);
                }
                return out;
            };
            song.playlist = clips();
            AudioEngine engine (false);
            engine.setSong (song);
            engine.dispatchPendingMessages();
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1100, 420);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (120.0, 0, 0);
            engine.dispatchPendingMessages();
            constexpr int A = 0, B = 1, C = 2, D = 3, E = 4, F = 5, G = 6;
            using V = std::vector<int>;
            const auto sel = [&] {
                auto s = playlist.getSelectedClips();
                std::sort (s.begin(), s.end());
                s.erase (std::unique (s.begin(), s.end()), s.end());
                return s;
            };
            const auto names = [] (const V& s) {
                juce::String out;
                for (auto i : s)
                    out << (out.isEmpty() ? "" : ",") << juce::String::charToString ((juce::juce_wchar) ('A' + i));
                return out.isEmpty() ? juce::String ("none") : out;
            };
            const auto reset = [&] (V selection) {
                engine.editSong ([&] (Song& s) { s.playlist = clips(); }, false);
                engine.dispatchPendingMessages();
                playlist.selectClipsForSnapshot (selection);
            };
            const auto at = [&] (int clip) { return playlist.clipBoundsForSnapshot (clip).getCentre().translated (0, 4); };
            const auto rowY = [&] (int track) { return playlist.trackYForSnapshot (track) + 14; };
            const auto xAt = [&] (double bars) { return playlist.clipBoundsForSnapshot (A).getX() + juce::roundToInt (bars * 120.0); };
            const auto grid = juce::Rectangle<int> (0, playlist.trackYForSnapshot (0) - 30, 1000, playlist.trackYForSnapshot (4) - playlist.trackYForSnapshot (0) + 40);
            const auto hintWith = [&] (juce::Point<int> p, juce::ModifierKeys mods) {
                juce::ModifierKeys::currentModifiers = mods.withoutMouseButtons();
                const auto h = playlist.hintAt (p);
                juce::ModifierKeys::currentModifiers = modsWere;
                return h.text;
            };

            playlist.setToolForSnapshot (EditTool::lasso);
            reset ({});
            click (playlist, at (A), left);
            check ("132 Select: a click selects the clip (FL e01)", sel() == V { A }, names (sel()));
            click (playlist, at (B), shift);
            check ("132 Select: Shift+click adds (FL e02)", sel() == V { A, B }, names (sel()));
            click (playlist, at (C), ctrl);
            check ("132 Select: Ctrl+click selects that clip alone (FL e03; LYNX toggled before)", sel() == V { C }, names (sel()));
            shot (playlist, "132-01-ctrl-click-alone", grid);
            reset ({ A, B });
            click (playlist, at (B), ctrlShift);
            check ("132 Select: Ctrl+Shift+click takes a selected clip out (FL e04)", sel() == V { A }, names (sel()));
            click (playlist, at (D), ctrlShift);
            check ("132 Select: Ctrl+Shift+click adds an unselected one (FL e05)", sel() == V { A, D }, names (sel()));
            reset ({ A, B });
            click (playlist, at (B), shift);
            check ("132 Select: Shift+click takes a selected clip out (FL e06)", sel() == V { A }, names (sel()));
            reset ({ B });
            dragFrom (playlist, { xAt (3.5), rowY (0) }, at (A), shift);
            check ("132 Select: a Shift box whose first clip was selected takes its clips out (FL e07: B -> none)", sel().empty(), names (sel()));
            shot (playlist, "132-02-shift-box-takes-out", grid);
            reset ({ B });
            dragFrom (playlist, { xAt (1.5), rowY (0) }, at (C), shift);
            check ("132 Select: ... also to the right (FL e08: B -> none)", sel().empty(), names (sel()));
            reset ({ A });
            dragFrom (playlist, { xAt (1.5), rowY (0) }, at (C), shift);
            check ("132 Select: a Shift box whose first clip was unselected adds (FL e09: A -> A,B,C)", sel() == V { A, B, C }, names (sel()));
            reset ({ C });
            {
                const auto before = engine.getSong().playlist;
                dragFrom (playlist, at (A), { xAt (3.5), rowY (1) }, ctrl);
                check ("132 Select: Ctrl+drag from a clip draws a new box, nothing moves (FL e10: C -> A,B,D,E)",
                       sel() == V { A, B, D, E } && engine.getSong().playlist.size() == before.size() && engine.getSong().playlist[0].start == 0, names (sel()));
                shot (playlist, "132-03-ctrl-drag-box", grid);
            }
            reset ({ C });
            dragFrom (playlist, at (A), { xAt (3.5), rowY (1) }, shift);
            check ("132 Select: Shift+drag from a clip draws a box that adds, nothing moves (FL e11: C -> A,B,C,D,E)", sel() == V { A, B, C, D, E }, names (sel()));
            check ("132 hint: the Select tool's Shift adds or takes out", hintWith ({ xAt (1.5), rowY (0) }, shift) == tr ("[LMB] drag draws a selection box  [Shift] adds or takes out"),
                   hintWith ({ xAt (1.5), rowY (0) }, shift));

            playlist.setToolForSnapshot (EditTool::pencil);
            reset ({ A });
            click (playlist, at (C), ctrl);
            check ("132 Draw: Ctrl+click selects that clip alone (FL f01)", sel() == V { C }, names (sel()));
            reset ({});
            dragFrom (playlist, { xAt (0.2), rowY (3) }, { xAt (4.2), rowY (3) }, shift);
            {
                int onTrack4 = 0;
                for (const auto& c : engine.getSong().playlist)
                    onTrack4 += c.track == 3 ? 1 : 0;
                check ("132 Draw: Shift+drag on empty space paints clips (FL f02; LYNX drew a box before)", onTrack4 >= 3, juce::String (onTrack4));
                shot (playlist, "132-04-draw-shift-paints", grid);
            }
            check ("132 hint: Draw + Shift over empty space paints", hintWith ({ xAt (6.5), rowY (3) }, shift) == actionHint (gesture::Action::paint, true),
                   hintWith ({ xAt (6.5), rowY (3) }, shift));

            playlist.setToolForSnapshot (EditTool::knife);
            reset ({});
            const auto count = [&] { return (int) engine.getSong().playlist.size(); };
            click (playlist, at (B), left);
            check ("132 Slice: a click cuts the clip there (FL g01)", count() == 8, juce::String (count()));
            reset ({});
            click (playlist, at (C), shift);
            check ("132 Slice: a Shift+click cuts nothing (FL g02, g10)", count() == 7, juce::String (count()));
            reset ({});
            dragFrom (playlist, { xAt (1.5), rowY (2) }, { xAt (1.8), rowY (1) - 6 }, shift);
            check ("132 Slice: Shift+drag from empty space slices along a slanted line, no selection box (FL g14; LYNX drew a box before)",
                   count() == 8 && sel().empty(), juce::String (count()) + " clips, " + names (sel()));
            check ("132 hint: Slice + Shift over empty space slices", hintWith ({ xAt (1.5), rowY (2) }, shift) == actionHint (gesture::Action::slice, true),
                   hintWith ({ xAt (1.5), rowY (2) }, shift));
            reset ({});
            dragFrom (playlist, at (A), { xAt (3.5), rowY (1) }, ctrl);
            check ("132 Slice: Ctrl+drag draws a selection box (FL g15)", sel() == V { A, B, D, E } && count() == 7, names (sel()));
            shot (playlist, "132-05-slice-ctrl-box", grid);
        }

        // --- #390: the Channel rack's knobs and mute switches on a multi-selection --------------------------------------
        {
            auto song = Song::makeDefault();
            AudioEngine engine (false);
            engine.setSong (song);
            engine.dispatchPendingMessages();
            const auto channels = (int) engine.getSong().channels.size();
            check ("#390 the default song has at least three channels", channels >= 3, juce::String (channels));
            if (channels >= 3)
            {
                ChannelRackComponent rack (engine);
                rack.setBounds (0, 0, 900, 360);
                rack.setVisible (true);
                engine.dispatchPendingMessages();
                const auto vol = [&] (int c) { return (double) engine.getSong().channels[(std::size_t) c].volume; };
                const auto pan = [&] (int c) { return (double) engine.getSong().channels[(std::size_t) c].pan; };
                const auto resetLevels = [&] {
                    engine.editSong ([] (Song& s) {
                        for (auto& c : s.channels)
                        {
                            c.volume = 0.78f;
                            c.pan = 0.0f;
                            c.muted = false;
                        }
                    }, false);
                    engine.setChannelSelection ({ 0, 2 }, 0);
                    engine.dispatchPendingMessages();
                };
                const auto up = [&] (juce::Point<int> p) { return p.translated (0, -30); };
                const auto rackShot = [&] (const juce::String& name) { shot (rack, name, juce::Rectangle<int> (0, 0, 420, rack.rowTopForSnapshot (juce::jmin (channels, 5)) + 6)); };
                resetLevels();
                rackShot ("390-01-selection");
                dragFrom (rack, rack.volumeKnobForTests (0), up (rack.volumeKnobForTests (0)), left);
                check ("#390 a plain drag turns that channel's volume only, as FL 2026 (c04)", vol (0) > 0.79 && std::abs (vol (2) - 0.78) < 1e-4,
                       juce::String (vol (0), 3) + " / " + juce::String (vol (2), 3));
                rackShot ("390-02-plain-drag-one");
                resetLevels();
                dragFrom (rack, rack.volumeKnobForTests (0), up (rack.volumeKnobForTests (0)), shift);
                check ("#390 Shift+drag (LYNX extra, on): every selected channel's volume moves by the same amount",
                       vol (0) > 0.79 && std::abs ((vol (2) - 0.78) - (vol (0) - 0.78)) < 1e-4 && std::abs (vol (1) - 0.78) < 1e-4,
                       juce::String (vol (0), 3) + " / " + juce::String (vol (1), 3) + " / " + juce::String (vol (2), 3));
                rackShot ("390-03-shift-drag-all");
                resetLevels();
                dragFrom (rack, rack.panKnobForTests (2), up (rack.panKnobForTests (2)), shift);
                check ("#390 Shift+drag on a pan knob: both selected channels pan", pan (2) != 0.0 && std::abs (pan (0) - pan (2)) < 1e-4 && pan (1) == 0.0,
                       juce::String (pan (0), 3) + " / " + juce::String (pan (2), 3));
                resetLevels();
                dragFrom (rack, rack.volumeKnobForTests (1), up (rack.volumeKnobForTests (1)), shift);
                check ("#390 Shift+drag on a channel outside the selection: that channel only", vol (1) > 0.79 && std::abs (vol (0) - 0.78) < 1e-4);
                resetLevels();
                click (rack, rack.muteSwitchForTests (0), left);
                check ("#390 the mute switch mutes that channel only (FL c08)", engine.getSong().channels[0].muted && ! engine.getSong().channels[2].muted);
                check ("#390 hint: a selected channel's knob names Shift+drag",
                       rack.hintAt (rack.volumeKnobForTests (0)).text.contains (tr ("[Shift][LMB] drag: every selected channel")), rack.hintAt (rack.volumeKnobForTests (0)).text);

                // the plain gestures (LYNX extra, off by default)
                check ("#390 the key map action switches the plain gestures on", workflowextras::runAction ("rack.selectionControls") && rackgroup::plainGestures());
                resetLevels();
                dragFrom (rack, rack.volumeKnobForTests (2), up (rack.volumeKnobForTests (2)), left);
                check ("#390 extra on: a plain drag moves every selected channel", vol (2) > 0.79 && std::abs (vol (0) - vol (2)) < 1e-4 && std::abs (vol (1) - 0.78) < 1e-4,
                       juce::String (vol (0), 3) + " / " + juce::String (vol (2), 3));
                click (rack, rack.muteSwitchForTests (0), left);
                check ("#390 extra on: the mute switch mutes every selected channel", engine.getSong().channels[0].muted && engine.getSong().channels[2].muted
                                                                                      && ! engine.getSong().channels[1].muted);
                rackShot ("390-04-extra-mute-all");
                click (rack, rack.muteSwitchForTests (2), left);
                check ("#390 extra on: and unmutes them", ! engine.getSong().channels[0].muted && ! engine.getSong().channels[2].muted);
                click (rack, rack.volumeKnobForTests (0), alt);
                check ("#390 extra on: Alt+click resets every selected channel's volume", std::abs (vol (0) - 0.78) < 1e-4 && std::abs (vol (2) - 0.78) < 1e-4,
                       juce::String (vol (0), 3) + " / " + juce::String (vol (2), 3));
                click (rack, rack.muteSwitchForTests (0), ctrl);
                check ("#390 extra on: Ctrl+click on the switch is still FL's solo", ! engine.getSong().channels[0].muted && engine.getSong().channels[1].muted);
                check ("#390 the key map action switches them off again", workflowextras::runAction ("rack.selectionControls") && ! rackgroup::plainGestures());
                check ("#390 the Shift+drag extra switches off and on", workflowextras::runAction ("rack.shiftDragSelection") && ! rackgroup::shiftDrag()
                                                                        && workflowextras::runAction ("rack.shiftDragSelection") && rackgroup::shiftDrag());
            }
        }

        rackgroup::shiftDrag() = shiftDragWas;
        rackgroup::plainGestures() = plainWas;
        layoutstyle::setCurrent (layoutWas);
        ui::motion::enabled() = motionWas;
        juce::ModifierKeys::currentModifiers = modsWere;
        return result;
    }
