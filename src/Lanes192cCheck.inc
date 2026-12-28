    // Round 192c (Discussion 534): the Piano roll's lane under the notes: the channel's Panning, Volume and Pitch always in its
    // list, and the Playlist's automation clips over the pattern, edited there with the Playlist's gestures. Through the
    // main window, the mouse as the user has it. --lanes192ctest <report> [<shot prefix>]; --selftest "lanes192c".
    juce::String lanes192cCheck (juce::String& log, const juce::String& shots = {})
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
        {
            constexpr auto bar = 4 * (std::int64_t) ppq;
            constexpr auto third = (std::int64_t) ppq / 3;
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.playlist.clear();
            song.automations.clear();
            {
                auto& p = song.activePattern();
                p.notes.clear();
                p.events.clear();
                p.lengthTicks = bar;
                for (int i = 0; i < 12; ++i)
                {
                    Note n;
                    n.channel = 0;
                    n.key = 55 + i % 5;
                    n.start = i * third;
                    n.length = third / 2;
                    p.notes.push_back (n);
                }
            }
            const auto pattern = song.currentPattern;
            offline.setSong (song);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            EditorGlobals::get().setGridOption (grid::noneOption);
            ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll, workspace::Panel::playlist });
            Xm190Kit::settle (80);
            Xm190Kit::closeModals();
            auto& roll = ui.getPianoRollForSnapshot();
            auto& playlist = ui.getPlaylistForSnapshot();
            offline.setSelectedChannel (0);
            Xm190Kit::settle (40);
            roll.setViewForTests (0.0, 14, 60);

            // the list as it opens: "Heading: item, item | ..."
            const auto listed = [&roll] {
                juce::String t;
                for (juce::PopupMenu::MenuItemIterator it (*roll.laneBoxForCheck().getRootMenu()); it.next();)
                    if (const auto& item = it.getItem(); item.isSectionHeader)
                        t << (t.isEmpty() ? "" : " | ") << item.text << ":";
                    else if (! item.isSeparator)
                        t << " " << item.text << ",";
                return t;
            };
            const auto section = [&listed] (const juce::String& heading) {
                const auto all = listed();
                return all.contains (heading + ":") ? all.fromFirstOccurrenceOf (heading + ":", false, false).upToFirstOccurrenceOf (" | ", false, false).trim() : juce::String ("(none)");
            };
            const auto pick = [&roll] (const juce::String& text) {
                auto& box = roll.laneBoxForCheck();
                for (int i = 0; i < box.getNumItems(); ++i)
                    if (box.getItemText (i) == text)
                    {
                        box.setSelectedItemIndex (i, juce::sendNotificationSync);
                        Xm190Kit::settle (20);
                        return true;
                    }
                return false;
            };

            // ===== the channel's own controls, with no event anywhere
            const auto laneWas = roll.laneAreaForSnapshot();
            const auto controls = section (tr ("Channel controls"));
            kit.check ("the channel's Panning, Volume and Pitch are in the list with no event yet", juce::StringArray::fromTokens (controls, ",", "").size() == 4, controls);
            kit.check ("no automation clips, no headline for them", section (tr ("Automation clips")) == "(none)", listed());
            kit.check ("the note's velocity is the lane's first choice, as before", roll.laneIdForCheck() == 1, juce::String (roll.laneIdForCheck()));

            // ===== a clip of the Playlist under the notes: the pattern's clip cut at its start, the automation's cut too, over a part of it
            offline.editSong ([&] (Song& s) {
                Automation a;
                a.name = "Kick volume";
                a.target = { AutomationTargetKind::channelVolume, 0, 0, 0 };
                AutomationPoint p, q, r;
                p.tick = 0, p.value = 0.2f;
                q.tick = 2 * ppq, q.value = 0.9f;
                r.tick = 5 * ppq, r.value = 0.4f;
                a.points = std::vector<AutomationPoint> { p, q, r };
                s.automations.push_back (a);
                Clip c;
                c.kind = ClipKind::pattern, c.pattern = pattern, c.track = 2, c.start = bar, c.length = bar - ppq, c.offset = ppq;
                s.playlist.push_back (c);
                Clip d;
                d.kind = ClipKind::automation, d.automation = 0, d.track = 3, d.start = bar, d.length = 2 * ppq, d.offset = ppq;
                s.playlist.push_back (d);
            });
            Xm190Kit::settle (60);
            kit.check ("the clip is in the list under its headline", section (tr ("Automation clips")) == "Kick volume,", listed());
            kit.check ("the lane still shows the note's velocity", roll.laneIdForCheck() == 1 && roll.clipLaneTitleForCheck().isEmpty());
            kit.snap (ui, {}, "lane-velocity");
            kit.check ("the clip can be picked", pick ("Kick volume") && roll.clipLanePiecesForCheck() == 1, roll.clipLaneTitleForCheck());
            kit.check ("the lane says which clip and which place, by the ruler's rule",
                       roll.clipLaneTitleForCheck() == tr ("{0} - Playlist bar {1}, track {2} (the pattern's earliest clip)", { "Kick volume", "2", "3" }), roll.clipLaneTitleForCheck());
            kit.check ("the chooser leaves the curve's first point free", roll.laneBoxForCheck().getRight() <= roll.pointForTests (0, 60).x,
                       juce::String (roll.laneBoxForCheck().getRight()) + ", the pattern starts at " + juce::String (roll.pointForTests (0, 60).x));
            kit.check ("the lane keeps its place and size", roll.laneAreaForSnapshot() == laneWas, roll.laneAreaForSnapshot().toString() + ", was " + laneWas.toString());
            kit.snap (ui, {}, "lane-clip");

            const auto area = roll.laneAreaForSnapshot();
            const auto yOf = [&area] (float v) { return juce::roundToInt ((float) area.getBottom() - 2.0f - v * ((float) area.getHeight() - 8.0f)); };
            const auto xOf = [&roll] (std::int64_t patternTick) { return roll.pointForTests (patternTick, 60).x; };
            const auto points = [&offline] { return offline.getSong().automations[0].points.vec(); };
            const auto told = [&points] {
                juce::String t;
                for (const auto& p : points())
                    t << (juce::int64) p.tick << ":" << juce::String (p.value, 3) << " ";
                return t.trim();
            };
            // each point where the Playlist has it: the same distance from the pattern's clip there, found by the Playlist's own mouse test
            const auto samePlace = [&] {
                const auto s = offline.getSong().playlist.vec();
                const auto origin = roll.clipLanePlaceForCheck().origin;
                const auto patternBox = playlist.clipBoundsForSnapshot (0), clipBox = playlist.clipBoundsForSnapshot (1);
                const auto perTick = playlist.pixelsPerTickForTests();
                const auto list = points();
                int seen = 0;
                for (int i = 0; i < (int) list.size(); ++i)
                {
                    const auto at = s[1].start + list[(std::size_t) i].tick - s[1].offset;
                    if (at < s[1].start || at > s[1].end())
                        continue;
                    const auto tick = (double) origin + ((double) roll.clipLanePointForCheck (i).x - (double) xOf (0)) / roll.pixelsPerTickForTests(); // (read off the lane)
                    const auto x = patternBox.getX() + juce::roundToInt ((tick - (double) s[0].start) * perTick);
                    auto hit = false;
                    for (int y = clipBox.getY(); y < clipBox.getBottom() && ! hit; ++y)
                        hit = playlist.automationPointAtForCheck (1, { x, y }) == i;
                    if (! hit || std::abs (tick - (double) at) > 2.0 / roll.pixelsPerTickForTests())
                        return juce::String ("point ") + juce::String (i) + ": lane tick " + juce::String (tick, 1) + ", clip tick " + juce::String (at);
                    ++seen;
                }
                return seen > 0 ? juce::String() : juce::String ("no point in the clip");
            };
            kit.check ("the points are where the Playlist shows them", samePlace().isEmpty(), samePlace());

            const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const auto drag = [&roll] (std::vector<juce::Point<int>> way, juce::ModifierKeys mods) {
                const auto now = juce::Time::getCurrentTime();
                const auto event = [&] (juce::Point<int> p, bool moved) {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &roll, &roll, now, way.front().toFloat(), now, 1, moved);
                };
                roll.mouseDown (event (way.front(), false));
                for (std::size_t i = 1; i < way.size(); ++i)
                    roll.mouseDrag (event (way[i], true));
                roll.mouseUp (event (way.back(), way.size() > 1));
                Xm190Kit::settle (20);
            };
            const auto undoIn = [&ui] (workspace::Panel panel) {
                ui.workspaceForTest().activate (panel);
                Xm190Kit::settle (20);
                ui.keyPressed (juce::KeyPress ('z', juce::ModifierKeys (juce::ModifierKeys::commandModifier | juce::ModifierKeys::ctrlModifier), 0));
                Xm190Kit::settle (40);
            };

            // ===== one gesture = one undo step, undone from either window
            for (const auto panel : { workspace::Panel::pianoRoll, workspace::Panel::playlist })
            {
                const juce::String in = panel == workspace::Panel::pianoRoll ? " (undo in the Piano roll)" : " (undo in the Playlist)";
                const auto before = told();
                const auto clipsBefore = offline.getSong().playlist.vec();
                const auto x = xOf (2 * ppq + third) + 1;
                drag ({ { x, yOf (0.3f) }, { x + 2, yOf (0.4f) }, { x + 9, yOf (0.6f) }, { x, yOf (0.7f) } }, left);
                kit.check ("a press adds a point and the drag moves it" + in, points().size() == 4, told());
                kit.check ("...no clip gets longer" + in, offline.getSong().playlist.vec() == clipsBefore);
                kit.check ("...the Playlist shows it there too" + in, samePlace().isEmpty(), samePlace());
                undoIn (panel);
                kit.check ("...and one undo takes the whole gesture back" + in, told() == before, told());
                kit.check ("...the lane still shows the clip" + in, roll.clipLaneTitleForCheck().contains ("Kick volume"), roll.clipLaneTitleForCheck());
            }

            // ===== the value under a note's start is the one the engine has when the note sounds
            {
                ui.workspaceForTest().activate (workspace::Panel::pianoRoll); // (for the picture)
                const auto before = points();
                const auto place = roll.clipLanePlaceForCheck();
                const auto wantedAt = [] (int note) { return 0.15f + 0.12f * (float) (note - 3); };
                const auto drawn = [&] (int note) { drag ({ { xOf (note * third) + 1, yOf (wantedAt (note)) } }, left); };
                const auto against = [&] (int from, int to, int without, int slot = 0) { // (what the engine has at the notes' starts, where it isn't the value drawn)
                    juce::String off;
                    const auto state = RackState::build (offline.getSong(), nullptr, 48000.0);
                    for (int i = from; i < to; ++i)
                    {
                        if (i == without)
                            continue;
                        const auto at = place.origin + i * third;
                        RackRenderer renderer;
                        renderer.prepare (48000.0, 64);
                        std::vector<float> l (1), r (1);
                        renderer.process (state.get(), true, (double) at, 1, l.data(), r.data());
                        const auto heard = renderer.automationValueForCheck (slot);
                        if (! (std::abs (heard - wantedAt (i)) < 0.04f)) // (a pixel of the lane, and without snap a pixel beside the note's start)
                            off << "note " << i << ": drawn " << juce::String (wantedAt (i), 3) << ", engine " << juce::String (heard, 3) << "; ";
                    }
                    return off;
                };
                const auto restore = [&] {
                    offline.editSong ([&before] (Song& s) { s.automations[0].points = before; });
                    Xm190Kit::settle (20);
                };

                // no snap: a press is up to a pixel beside the note's start. Note 6 is left out, the clip has a point of its own exactly there: it
                // stays and still decides at its own tick, as in the Playlist
                for (int i = 3; i < 9; ++i) // (the notes under the clip: beats 2 and 3)
                    if (i != 6)
                        drawn (i);
                auto off = against (3, 9, 6);
                kit.check ("a value drawn at each note's start is what the engine has as the note starts, no snap", off.isEmpty(), off + told());
                restore();

                // with a snap each press is on the note's start itself, also where the clip has a point already
                const auto& options = grid::options();
                const auto thirds = std::find_if (options.begin(), options.end(), [] (const grid::Option& o) { return o.kind == grid::Kind::ticks && o.ticks == ppq / 3; });
                kit.check ("the snap has a third of a beat", thirds != options.end());
                EditorGlobals::get().setGridOption ((int) (thirds - options.begin()));
                for (int i = 3; i < 9; ++i)
                    drawn (i);
                off = against (3, 9, -1);
                kit.check ("...and with a snap, also on a point the clip has there", off.isEmpty(), off + told());
                kit.snap (ui, {}, "lane-drawn");
                restore();

                // the clip's first point under a note, the press far from it: no second point on its tick, the note starts with the value drawn
                offline.editSong ([] (Song& s) { auto& f = s.automations[0].points.edit().front(); f.tick = ppq, f.value = 0.6f; });
                Xm190Kit::settle (20);
                drag ({ { xOf (3 * third) + 1, yOf (0.95f) }, { xOf (3 * third) + 2, yOf (wantedAt (3)) } }, left);
                off = against (3, 4, -1);
                kit.check ("...and on the clip's first point", off.isEmpty() && points().size() == before.size(), off + told());
                kit.snap (ui, {}, "lane-first-point");
                undoIn (workspace::Panel::pianoRoll);
                kit.check ("...one step too, on the first point", points().size() == before.size() && std::abs (points().front().value - 0.6f) < 1.0e-4f, told());
                restore();

                // ...and on any other point: that one moves, no second one on its tick with a jump between them
                drag ({ { xOf (6 * third) + 1, yOf (0.1f) }, { xOf (6 * third) + 2, yOf (wantedAt (6)) } }, left);
                off = against (6, 7, -1);
                kit.check ("...and on a later point of the clip", off.isEmpty() && points().size() == before.size(), off + told());
                undoIn (workspace::Panel::pianoRoll);
                kit.check ("...one step too, on a later point", points().size() == before.size() && std::abs (points()[1].value - before[1].value) < 1.0e-4f, told());
                restore();

                // a second automation of the same control (issue #97), its clip started later, over beat 3: the engine takes that one there
                const auto playlistBefore = offline.getSong().playlist.vec();
                offline.editSong ([&] (Song& s) {
                    s.automations.push_back (Automation (s.automations[0]));
                    auto& b = s.automations.back();
                    b.uid = 0, b.name = "Kick volume 2";
                    AutomationPoint low;
                    low.value = 0.05f;
                    b.points = std::vector<AutomationPoint> { low };
                    auto d = s.playlist[1];
                    d.automation = 1, d.track = 5, d.start = bar + ppq, d.length = ppq, d.offset = 0;
                    s.playlist.push_back (d);
                });
                Xm190Kit::settle (120);
                for (int i = 3; i < 6; ++i)
                    drawn (i);
                off = against (3, 6, -1, 1);
                kit.check ("two automations of one control: drawn where this one decides, the engine has it", off.isEmpty(), off + told());
                const auto published = offline.getPublishCount();
                for (int i = 7; i < 9; ++i)
                    drawn (i);
                kit.check ("...where the other one decides nothing is drawn", offline.getPublishCount() == published, told());
                kit.snap (ui, {}, "lane-two-automations");
                offline.editSong ([&] (Song& s) { s.automations.pop_back(), s.playlist = playlistBefore; });
                restore();

                // Performance mode: a clip before the song's start plays only when it is launched
                const auto markersBefore = offline.getSong().markers();
                offline.editSong ([&] (Song& s) {
                    s.performanceMode = true;
                    Marker m;
                    m.tick = 3 * bar, m.action = Marker::songStart;
                    s.markers() = { m };
                });
                Xm190Kit::settle (120);
                kit.check ("Performance mode: a clip that waits for its launch shows no curve", roll.clipLanePiecesForCheck() == 0, juce::String (roll.clipLanePiecesForCheck()));
                offline.editSong ([&] (Song& s) { s.performanceMode = false, s.markers() = markersBefore; });
                Xm190Kit::settle (120);
                kit.check ("...and out of it again its curve", roll.clipLanePiecesForCheck() == 1, juce::String (roll.clipLanePiecesForCheck()));
                EditorGlobals::get().setGridOption (grid::noneOption);
            }

            // ===== beside the clip nothing is drawn, a point stays inside it
            {
                const auto published = offline.getPublishCount();
                drag ({ { xOf (third), yOf (0.5f) }, { xOf (2 * third), yOf (0.8f) } }, left);
                drag ({ { xOf (3 * ppq + third), yOf (0.5f) }, { xOf (3 * ppq + 2 * third), yOf (0.8f) } }, left);
                kit.check ("beside the clip nothing is drawn", offline.getPublishCount() == published, told());
                const auto clipsBefore = offline.getSong().playlist.vec();
                const auto at = roll.clipLanePointForCheck (1).toInt();
                drag ({ at, { at.x + 5, at.y }, { area.getRight() - 3, at.y } }, left);
                kit.check ("a point dragged past the clip's end stops there", points()[1].tick == 3 * ppq && offline.getSong().playlist.vec() == clipsBefore, told());
                undoIn (workspace::Panel::pianoRoll);
                drag ({ roll.clipLanePointForCheck (1).toInt() }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier));
                kit.check ("Alt+click deletes a point", points().size() == 2, told());
                undoIn (workspace::Panel::playlist);
                kit.check ("...one step too", points().size() == 3, told());
            }

            // ===== the MPE tab open (192d): its lanes are the notes', a press there leaves the picked clip alone; closed, the clip is back
            {
                const auto before = told();
                const auto notesBefore = offline.getSong().patterns[(std::size_t) pattern].notes;
                const auto title = roll.clipLaneTitleForCheck();
                const auto at = roll.clipLanePointForCheck (1).toInt();
                roll.setMpeView (true);
                Xm190Kit::settle (20);
                const auto lanes = roll.laneAreaForSnapshot();
                const auto hidden = roll.clipLaneTitleForCheck().isEmpty() && roll.clipLanePiecesForCheck() == 0;
                for (const auto part : { 1, 3, 5 }) // (a press and a drag in the upper, the middle and the lower lane, over the clip)
                {
                    const auto y = lanes.getY() + lanes.getHeight() * part / 6;
                    drag ({ { xOf (ppq + third), y }, { xOf (ppq + 2 * third), y - 6 } }, left);
                }
                drag ({ at }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier));
                const auto unchanged = told() == before;
                offline.editSong ([] (Song& s) { s.playlist.edit()[1].muted = true; }); // (the list is made anew under the tab)
                Xm190Kit::settle (40);
                offline.editSong ([&] (Song& s) { s.playlist.edit()[1].muted = false, s.patterns[(std::size_t) pattern].notes = notesBefore; }); // (the presses drew in the notes' lanes)
                Xm190Kit::settle (40);
                roll.setMpeView (false);
                Xm190Kit::settle (20);
                kit.check ("the MPE tab open: a press in its lanes leaves the picked clip's points alone", unchanged && hidden, told() + ", was " + before + (hidden ? "" : "; the clip's curve still shows"));
                kit.check ("...closed again, the lane shows the clip as before", roll.clipLaneTitleForCheck() == title && title.isNotEmpty(), roll.clipLaneTitleForCheck());
            }

            // ===== the place follows the song position into the pattern's next clip
            offline.editSong ([&] (Song& s) {
                auto c = s.playlist[0], d = s.playlist[1];
                c.start = d.start = 5 * bar;
                c.offset = d.offset = 0;
                c.length = 2 * bar; // (stretched: the pattern twice)
                d.length = 2 * bar;
                s.playlist.push_back (c);
                s.playlist.push_back (d);
            });
            offline.getTransport().positionTicks.store ((double) (6 * bar + 10));
            Xm190Kit::settle (120);
            kit.check ("at the song position: the clip there, the pass that plays",
                       roll.clipLaneTitleForCheck() == tr ("{0} - Playlist bar {1}, track {2} (at the song position)", { "Kick volume", stretchedClipsLoop() ? "7" : "6", "3" }), roll.clipLaneTitleForCheck());
            kit.snap (ui, {}, "lane-position");
            offline.getTransport().positionTicks.store (0.0);

            // ===== a second automation of the same name and control: the list and the lane's title tell them apart
            const auto oneClip = offline.getSong().playlist.vec();
            offline.editSong ([&] (Song& s) {
                s.automations.push_back (Automation (s.automations[0]));
                s.automations.back().uid = 0;
                auto d = s.playlist[1];
                d.automation = 1, d.track = 5, d.start = 0, d.length = bar + ppq;
                s.playlist.push_back (d);
            });
            Xm190Kit::settle (120);
            const auto named = [] (const char* track, const char* inBar) {
                const auto name = tr ("{0} (track {1})", { "Kick volume", track });
                return juce::String (inBar).isEmpty() ? name : tr ("{0} (bar {1})", { name, inBar });
            };
            kit.check ("two clips of one name are told apart by their track", section (tr ("Automation clips")) == named ("4", "") + ", " + named ("6", "") + ",", listed());
            kit.check ("...in the lane's title too", roll.clipLaneTitleForCheck().startsWith (named ("4", "")), roll.clipLaneTitleForCheck());
            kit.snap (ui, {}, "lane-two-of-one-name");
            offline.editSong ([&] (Song& s) { s.playlist[s.playlist.size() - 1].track = s.playlist[1].track; });
            Xm190Kit::settle (120);
            kit.check ("...on one track by the bar as well", section (tr ("Automation clips")) == named ("4", "1") + ", " + named ("4", "2") + ",", listed());
            offline.editSong ([&] (Song& s) { s.playlist = oneClip; });
            Xm190Kit::settle (120);
            kit.check ("one automation used twice is one entry", section (tr ("Automation clips")) == "Kick volume,", listed());

            // ===== the pattern used nowhere: the lane says so, and the list has neither the clips nor their headline
            offline.editSong ([] (Song& s) { s.playlist.erase (std::remove_if (s.playlist.begin(), s.playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::pattern; }), s.playlist.end()); });
            Xm190Kit::settle (60);
            kit.check ("the pattern's clips gone: no curve", roll.clipLanePiecesForCheck() == 0);
            kit.snap (ui, {}, "lane-nowhere");
            roll.setLaneForSnapshot (2);
            kit.check ("another lane picked: no automation clips in the list, no headline", section (tr ("Automation clips")) == "(none)", listed());
            kit.check ("the lane's choice stays, at its place and size", roll.laneIdForCheck() == 2 && roll.laneAreaForSnapshot() == laneWas, juce::String (roll.laneIdForCheck()));
            Xm190Kit::closeModals();
        }
        EditorGlobals::get().setGridOption (gridWas);
        layoutstyle::setCurrent (styleWas);
        Xm190Kit::closeModals();
        return kit.result;
#endif
    }
