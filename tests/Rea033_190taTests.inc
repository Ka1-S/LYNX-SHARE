// Round 190ta (0.1.33 REA gap-hunt of FL Studio 2026 and Live 12): the small FL-exact gaps it fixed. The menus themselves
// are checked in the app: --rea190tatest (src/Rea190taCheck.inc). Evidence: docs/analise/COVERAGE-0.1.33-TECH.md.
#include "core/NoteEdit.h"
#include "core/MarkerPlan.h"

TEST (rea190ta_pattern_markers_add_one_every_bars)
{
    using namespace lynx::noteedit;
    const lynx::Meter meter (4, 4);
    const auto bar = meter.bar();
    // the whole pattern (no time selection): 8 bars, every 2 bars -> bars 1, 3, 5, 7, named by their bar number
    lynx::Pattern p;
    CHECK (addPatternMarkersEvery (p, 2, -1, -1, 8 * bar, meter) == 4);
    REA167K_REQUIRE (p.markers.size() == 4);
    CHECK (p.markers[0].tick == 0 && p.markers[0].name == "1");
    CHECK (p.markers[3].tick == 6 * bar && p.markers[3].name == "7");
    CHECK (p.markers[1].action == 0 && ! p.markers[1].isSignature());
    // again: every bar line already has its marker -> skipped; every bar adds only the even ones
    CHECK (addPatternMarkersEvery (p, 2, -1, -1, 8 * bar, meter) == 0);
    CHECK (addPatternMarkersEvery (p, 1, -1, -1, 8 * bar, meter) == 4 && p.markers.size() == 8);
    // a time selection [1.5 bars, 4 bars): the bar lines 2 and 3 only (a line before the selection's start is not used)
    lynx::Pattern q;
    CHECK (addPatternMarkersEvery (q, 1, bar + bar / 2, 4 * bar, 8 * bar, meter) == 2);
    REA167K_REQUIRE (q.markers.size() == 2);
    CHECK (q.markers[0].tick == 2 * bar && q.markers[0].name == "3" && q.markers[1].tick == 3 * bar);
    // an empty pattern (length 0) still gets its first bar
    lynx::Pattern e;
    CHECK (addPatternMarkersEvery (e, 4, -1, -1, 0, meter) == 1 && e.markers[0].name == "1");
    // 3/4: the bars are three beats long
    lynx::Pattern w;
    CHECK (addPatternMarkersEvery (w, 1, -1, -1, 3 * lynx::Meter (3, 4).bar(), lynx::Meter (3, 4)) == 3);
    CHECK (w.markers[2].tick == 2 * lynx::Meter (3, 4).bar());
}

TEST (rea190ta_pattern_markers_add_two)
{
    using namespace lynx::noteedit;
    const auto bar = lynx::Meter (4, 4).bar();
    lynx::Pattern p;
    // no time selection: nothing (FL greys the item)
    CHECK (addPatternMarkerPair (p, -1, -1, "Verse") == 0 && addPatternMarkerPair (p, bar, bar, "Verse") == 0 && p.markers.empty());
    // FL 2026 (live 11-30): "<base> - start" at the selection's start, "<base> - end" at its end, plain markers
    CHECK (addPatternMarkerPair (p, bar, 4 * bar + 37, "Verse") == 2);
    REA167K_REQUIRE (p.markers.size() == 2);
    CHECK (p.markers[0].tick == bar && p.markers[0].name == "Verse - start" && p.markers[0].action == 0);
    CHECK (p.markers[1].tick == 4 * bar + 37 && p.markers[1].name == "Verse - end");
    // an empty base: "start" / "end"; added where markers already are (FL stacks them)
    CHECK (addPatternMarkerPair (p, bar, 4 * bar + 37, "") == 2 && p.markers.size() == 4);
    CHECK (std::count_if (p.markers.begin(), p.markers.end(), [] (const lynx::Marker& m) { return m.name == "start"; }) == 1);
    CHECK (std::count_if (p.markers.begin(), p.markers.end(), [bar] (const lynx::Marker& m) { return m.tick == bar; }) == 2);
}

TEST (rea190ta_song_markers_add_two)
{
    auto s = lynx::Song::makeDefault();
    s.markers().clear();
    s.loopStart = s.loopEnd = 0;
    const auto bar = s.barTicks();
    CHECK (lynx::markers::addPair (s, "Chorus") == 0 && s.markers().empty()); // (no time selection)
    s.loopStart = 2 * bar;
    s.loopEnd = 6 * bar;
    CHECK (lynx::markers::addPair (s, "Chorus") == 2);
    REA167K_REQUIRE (s.markers().size() == 2);
    CHECK (s.markers()[0].tick == 2 * bar && s.markers()[0].name == "Chorus - start" && s.markers()[1].name == "Chorus - end" && s.markers()[1].tick == 6 * bar);
}

TEST (rea190ta_pattern_markers_delete_in_the_time_selection)
{
    using namespace lynx::noteedit;
    const auto bar = lynx::Meter (4, 4).bar();
    lynx::Pattern p;
    for (int i = 0; i < 4; ++i)
        addPatternMarker (p, { i * bar, std::to_string (i), 0, 4 });
    // [1 bar, 3 bars): the markers at bars 2 and 3 go, the end is not included
    CHECK (deletePatternMarkersIn (p, bar, 3 * bar) == 2);
    REA167K_REQUIRE (p.markers.size() == 2);
    CHECK (p.markers[0].tick == 0 && p.markers[1].tick == 3 * bar);
    // nothing in the selection: nothing goes
    CHECK (deletePatternMarkersIn (p, bar, 2 * bar) == 0 && p.markers.size() == 2);
    // no time selection: every marker goes (FL: "If no selection is made then all markers are deleted")
    CHECK (deletePatternMarkersIn (p, -1, -1) == 2 && p.markers.empty());
}

#include "core/RackSelection190ta.h"
#include "core/Timecode.h"

TEST (rea190ta_piano_roll_time_around_and_moved)
{
    using namespace lynx::noteedit;
    const auto bar = lynx::Meter (4, 4).bar();
    std::vector<lynx::Note> notes (3);
    notes[0].start = bar;
    notes[0].length = bar / 2;
    notes[1].start = 3 * bar;
    notes[1].length = bar;
    notes[2].start = 0;
    notes[2].length = 0; // (a step note counts one tick)
    CHECK (spanOf (notes, { 0, 1 }) == std::make_pair (bar, 4 * bar));
    CHECK ((spanOf (notes, { 2 }) == std::pair<std::int64_t, std::int64_t> (0, 1)));
    CHECK (spanOf (notes, {}).first < 0 && spanOf (notes, { 7 }).first < 0);
    CHECK (movedTimeSelection (bar, 3 * bar, 1) == std::make_pair (3 * bar, 5 * bar));
    CHECK (movedTimeSelection (2 * bar, 3 * bar, -1) == std::make_pair (bar, 2 * bar));
    CHECK (movedTimeSelection (bar, 3 * bar, -1).first < 0); // (not before the pattern's start)
    CHECK (movedTimeSelection (-1, -1, 1).first < 0 && movedTimeSelection (bar, bar, 1).first < 0);
}

TEST (rea190ta_rack_selection_items)
{
    using namespace lynx;
    Song s = Song::makeDefault();
    while (s.channels.size() < 4)
        s.channels.push_back (s.channels.front());
    while (s.mixer.size() < 8)
        s.mixer.push_back (s.mixer.back());
    for (int c = 0; c < 4; ++c)
        s.channels[(std::size_t) c].mixerTrack = c == 3 ? 0 : 6 - c; // 6, 5, 4, Master
    racksel190ta::setMuted (s, { 1, 3, 9 }, true);
    CHECK (! s.channels[0].muted && s.channels[1].muted && ! s.channels[2].muted && s.channels[3].muted);
    racksel190ta::setSwingMix (s, { 0, 2 }, 1.5f);
    CHECK (s.channels[0].swingMix == 1.0f && s.channels[2].swingMix == 1.0f);
    racksel190ta::setSwingMix (s, { 0 }, 0.5f);
    CHECK (s.channels[0].swingMix == 0.5f);
    racksel190ta::colourAll (s, { 0, 1 }, 0xff112233u);
    CHECK (s.channels[0].colour == 0xff112233u && s.channels[1].colour == 0xff112233u && s.channels[2].colour != 0xff112233u);
    // gradient: rack order whatever the selection's order; the ends are the two colours
    racksel190ta::gradient (s, { 2, 0, 1 }, 0xff000000u, 0xffffffffu);
    CHECK (s.channels[0].colour == mixerops::gradientColourStep (0xff000000u, 0xffffffffu, 0, 3));
    CHECK (s.channels[2].colour == mixerops::gradientColourStep (0xff000000u, 0xffffffffu, 2, 3));
    // the mixer tracks of the selected channels: each once, sorted, the Master too
    CHECK ((racksel190ta::mixerTracksOf (s, { 3, 0, 1 }) == std::vector<int> { 0, 5, 6 }));
    CHECK (racksel190ta::mixerTracksOf (s, {}).empty());
}

TEST (rea190ta_smpte_rates_with_fl_words)
{
    using namespace lynx::timecode;
    CHECK (rateCount == 13);
    CHECK (std::string (rates[5].name) == "30" && std::string (rates[11].name) == "72"); // (the saved / old indexes stay)
    CHECK (menuLabel (12) == "SMPTE 120 fps" && rates[12].nominal == 120 && ! rates[12].dropFrame);
    CHECK (menuLabel (0) == "SMPTE 23.976 fps" && menuLabel (3) == "SMPTE 29.97 fps (drop)" && menuLabel (4) == "SMPTE 29.97 (non-drop)");
    CHECK (menuLabel (8) == "SMPTE 59.94 fps (drop)" && menuLabel (9) == "SMPTE 59.94 (non-drop)");
    CHECK (format (3600.0, 12) == "01:00:00:00" && format (0.5, 12) == "00:00:00:60");
}
