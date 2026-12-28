// Round 193c (Q11, Disc. #404 follow-up): free sections. A section made from a time selection is exactly the selection,
// on whole bars or not (a cue starts where the picture does); Alt while resizing leaves the end where it is dropped; and a
// section that is not on whole bars, or goes to a place that is not a bar line, moves and copies with its time only: no
// signature change is put inside a bar, so the bar lines after it stay where they were.

#include "core/SectionOps.h"
#include "core/Sections.h"

TEST (round193c_free_sections_from_a_time_selection)
{
    using namespace lynx;
    const std::int64_t beat = (std::int64_t) ppq, bar = 4 * beat;
    Song song;
    song.bpm = 120.0;
    song.patterns.resize (1);
    // exact: the selection as it is (bar 2, beat 2 to bar 3, beat 3)
    CHECK (sections::addRange (song, bar + beat, 2 * bar + 2 * beat, "Cue", true) == 0);
    CHECK (song.sections()[0].start == bar + beat && song.sections()[0].length == bar + beat);
    // the old way still snaps to bars (from markers, the "+")
    Song snapped = Song();
    snapped.patterns.resize (1);
    CHECK (sections::addRange (snapped, bar + beat, 2 * bar + 2 * beat, "Cue") == 0);
    CHECK (snapped.sections()[0].start == bar && snapped.sections()[0].length == 2 * bar);
    // a free resize keeps the end where it is dropped; a plain one goes to the nearest bar line
    CHECK (sections::resize (song, 0, 3 * bar + 3, true) && song.sections()[0].end() == 3 * bar + 3);
    CHECK (sections::resize (song, 0, 4 * bar + beat) && song.sections()[0].end() == 4 * bar);
    // a free resize can't go past the next section or before its own start
    CHECK (sections::addRange (song, 5 * bar, 6 * bar, "Next", true) == 1);
    CHECK (sections::resize (song, 0, 7 * bar, true) && song.sections()[0].end() == 5 * bar);
    CHECK (sections::resize (song, 0, 0, true) && song.sections()[0].length == 1);
}

TEST (round193c_free_section_moves_without_cutting_a_bar)
{
    using namespace lynx;
    const std::int64_t beat = (std::int64_t) ppq, bar = 4 * beat, three = 3 * beat;
    // two bars of 4/4 (A, on whole bars), then 3/4 from tick 2 bars on; B is a free section of two beats there
    Song song;
    song.bpm = 120.0;
    song.patterns.resize (1);
    song.addMarker ({ 2 * bar, "3/4", 3, 4 });
    song.sections() = { { 0, 2 * bar, "A", 0, 1 }, { 2 * bar, 2 * beat, "B", 0, 2 } };
    // A goes after B: the place (two beats into a 3/4 bar) is not a bar line, so A goes with its time only
    CHECK (sections::move (song, 0, 2));
    CHECK (song.sections().size() == 2 && song.sections()[0].name == "B" && song.sections()[1].start == 2 * beat);
    // every bar is a whole bar of its meter: none is cut short by a change put inside a bar
    const auto bars = song.barsBetween (0, 2 * beat + 2 * bar + 3 * three);
    CHECK (! bars.empty());
    for (const auto& b : bars)
        CHECK (b.length == three);
    for (const auto& m : song.markers())
        CHECK (! m.isSignature() || song.barAt (m.tick).tick == m.tick);
    // on whole bars and to a bar line, A keeps its own meter where it lands, as before
    Song whole;
    whole.bpm = 120.0;
    whole.patterns.resize (1);
    whole.addMarker ({ 2 * bar, "3/4", 3, 4 });
    whole.sections() = { { 0, 2 * bar, "A", 0, 1 }, { 2 * bar, 2 * three, "B", 0, 2 } };
    CHECK (sections::move (whole, 0, 2));
    const auto again = whole.barsBetween (0, 2 * three + 2 * bar);
    CHECK (again.size() == 4 && again[0].length == three && again[1].length == three && again[2].length == bar && again[3].length == bar);
}
