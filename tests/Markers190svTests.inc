// Round 190sv (issue #304, yannik): REAPER-style command markers ("!stop", "!pause", "!goto", "!metronome") and the
// =START / =END export range, LYNX extras on top of FL's marker actions (core/MarkerPlan.h)

namespace markers190sv
{
using markers165::bar;
using markers165::marker;

inline lynx::Song song (std::initializer_list<lynx::Marker> list)
{
    auto s = markers165::eightBars();
    for (const auto& m : list)
        s.addMarker (m);
    return s;
}
} // namespace markers190sv

TEST (markers190sv_parse_commands)
{
    using namespace lynx;
    using namespace markers190sv;
    const auto s = song ({ marker (bar (3), Marker::none, "Chorus") });
    CHECK (markers::commandMarkersOn() && markers::rangeMarkersOn()); // (on by default: only such names do anything)
    CHECK (markers::parseCommand (s, "!stop").kind == MarkerCommand::Kind::stop);
    CHECK (markers::parseCommand (s, "  !STOP ").kind == MarkerCommand::Kind::stop); // (case and spaces)
    CHECK (markers::parseCommand (s, "!1016").kind == MarkerCommand::Kind::stop);  // REAPER's Transport: Stop
    CHECK (markers::parseCommand (s, "!pause").kind == MarkerCommand::Kind::pause);
    CHECK (markers::parseCommand (s, "!1008").kind == MarkerCommand::Kind::pause);
    CHECK (markers::parseCommand (s, "!metronome").kind == MarkerCommand::Kind::metronome && markers::parseCommand (s, "!metronome").value == 2);
    CHECK (markers::parseCommand (s, "!metronome on").value == 1 && markers::parseCommand (s, "!metronome off").value == 0);
    CHECK (markers::parseCommand (s, "!40364").kind == MarkerCommand::Kind::metronome);
    const auto gotoBar = markers::parseCommand (s, "!goto 5");
    CHECK (gotoBar.kind == MarkerCommand::Kind::jump && gotoBar.to == bar (5));
    const auto gotoMarker = markers::parseCommand (s, "!jump chorus");
    CHECK (gotoMarker.kind == MarkerCommand::Kind::jump && gotoMarker.to == bar (3));
    // not commands: no '!', an unknown word, a marker that is not there, a bar 0, FL's names
    for (const auto* name : { "stop", "Marker", "!", "!dance", "!goto Bridge", "!goto 0", "!goto", "Start recording" })
        CHECK (markers::parseCommand (s, name).kind == MarkerCommand::Kind::none);
    // the switch
    markers::commandMarkersOn() = false;
    CHECK (markers::parseCommand (s, "!stop").kind == MarkerCommand::Kind::none);
    markers::commandMarkersOn() = true;
    // the hint's text
    std::string arg;
    CHECK (markers::commandText (s, "!goto 5", arg) == "Go to bar {0}" && arg == "5");
    CHECK (markers::commandText (s, "!stop", arg) == "Stop" && arg.empty());
    CHECK (markers::commandText (s, "Chorus", arg).empty());
}

TEST (markers190sv_playback)
{
    using namespace lynx;
    using namespace markers190sv;
    using markers165::play;
    using markers165::range;
    using markers165::operator+;
    // !pause at bar 3: playback stops there, as FL's Marker pause
    {
        const auto r = play (song ({ marker (bar (3), Marker::none, "!pause") }), 400);
        CHECK (r.paused && r.at == (double) bar (3) && r.beats == range (0, 8));
    }
    // !stop at bar 3: stops there too (the UI then goes back as Stop does: Transport::markerStops)
    {
        const auto s = song ({ marker (bar (3), Marker::none, "!stop") });
        const auto plan = makeMarkerPlan (s);
        CHECK (plan.count == 1 && plan.jumps[0].kind == MarkerJump::Kind::stop && plan.jumps[0].at == bar (3));
        const auto r = play (s, 400);
        CHECK (r.paused && r.beats == range (0, 8));
    }
    // !goto 7 at bar 3: bars 1-2, then 7-8
    {
        const auto r = play (song ({ marker (bar (3), Marker::none, "!goto 7") }), 1000);
        CHECK (markers165::startsWith (r.beats, range (0, 8) + range (24, 32)));
    }
    // !goto Outro (a marker's name) at bar 2
    {
        const auto r = play (song ({ marker (bar (2), Marker::none, "!goto outro"), marker (bar (6), Marker::none, "Outro") }), 1000);
        CHECK (markers165::startsWith (r.beats, range (0, 4) + range (20, 32)));
    }
    // !metronome: a switch in the table at the marker, no jump (to = 0 off, 1 on, 2 the other way)
    {
        const auto plan = makeMarkerPlan (song ({ marker (bar (2), Marker::none, "!metronome off"), marker (bar (4), Marker::none, "!metronome") }));
        CHECK (plan.count == 2 && plan.jumps[0].kind == MarkerJump::Kind::metronome && plan.jumps[0].to == 0 && plan.jumps[1].to == 2);
        const auto step = markerStep (plan, (double) bar (2) - 10.0, 512, 0.1, -1.0);
        CHECK (step.jump == &plan.jumps[0] && step.samples == 100);
    }
    // off: nothing in the table; FL's own actions are as before
    markers::commandMarkersOn() = false;
    CHECK (makeMarkerPlan (song ({ marker (bar (3), Marker::none, "!stop") })).count == 0);
    markers::commandMarkersOn() = true;
    // a marker with an FL action keeps it, whatever its name
    {
        const auto plan = makeMarkerPlan (song ({ marker (bar (3), Marker::markerSkip, "!stop"), marker (bar (5), Marker::none, "End") }));
        CHECK (plan.count == 1 && plan.jumps[0].kind == MarkerJump::Kind::jump && plan.jumps[0].to == bar (5));
    }
}

TEST (markers190sv_export_range)
{
    using namespace lynx;
    using namespace markers190sv;
    // =START at bar 2, =END at bar 6: the song's export is bars 2-5
    auto s = song ({ marker (bar (2), Marker::none, "=START"), marker (bar (6), Marker::none, "=end") });
    CHECK (markers::rangeMarkerStart (s) == bar (2) && markers::rangeMarkerEnd (s) == bar (6));
    auto spans = exportopts::exportSpans (s);
    CHECK (spans.size() == 1 && spans[0].first == bar (2) && spans[0].second == bar (6));
    exportopts::Options o;
    o.range = exportopts::Range::song;
    std::int64_t music = 0, loop = 0;
    const auto render = exportopts::makeRenderSong (s, o, 0, music, loop);
    CHECK (music == bar (6) - bar (2));
    // =END alone; =END after the song's end (the render goes on to it)
    s = song ({ marker (bar (5), Marker::none, "=END") });
    spans = exportopts::exportSpans (s);
    CHECK (spans.size() == 1 && spans[0].first == 0 && spans[0].second == bar (5));
    s = song ({ marker (bar (11), Marker::none, "=END") });
    spans = exportopts::exportSpans (s);
    CHECK (spans.size() == 1 && spans[0].second == bar (11));
    // the command markers are not in the export (it plays straight through)
    s = song ({ marker (bar (3), Marker::none, "!goto 7") });
    s.exportMarkers = true;
    spans = exportopts::exportSpans (s);
    CHECK (spans.size() == 1 && spans[0].first == 0 && spans[0].second == bar (9));
    // with FL's Start marker and a Marker skip (exportMarkers on): cut to =START / =END after FL's spans
    s = song ({ marker (bar (2), Marker::none, "=START"), marker (bar (3), Marker::markerSkip), marker (bar (5), Marker::none, "Here"),
                marker (bar (7), Marker::none, "=END") });
    s.exportMarkers = true;
    spans = exportopts::exportSpans (s);
    CHECK (spans.size() == 2 && spans[0] == std::make_pair (bar (2), bar (3)) && spans[1] == std::make_pair (bar (5), bar (7)));
    // the switch off: the whole song, as before
    markers::rangeMarkersOn() = false;
    s = song ({ marker (bar (2), Marker::none, "=START") });
    spans = exportopts::exportSpans (s);
    CHECK (spans.size() == 1 && spans[0].first == 0 && spans[0].second == bar (9));
    markers::rangeMarkersOn() = true;
    // no such markers: unchanged
    s = song ({ marker (bar (2), Marker::none, "Verse") });
    spans = exportopts::exportSpans (s);
    CHECK (spans.size() == 1 && spans[0].first == 0 && spans[0].second == bar (9));
}
