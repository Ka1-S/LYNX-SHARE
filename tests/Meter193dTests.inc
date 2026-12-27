// Round 193d, issue #504 (core/MeterGrid.h): the time signature's beats, bars, lines, snaps and time segments, also after a
// change in the middle; without a change everything counts as before.
#include "core/HoverReadout.h"
#include "core/MeterGrid.h"
#include "core/NoteEdit.h"
#include "core/PatternRange.h"
#include "core/RackOps.h"
#include "core/Recorder.h"

namespace s193d
{
using namespace lynx;
using Line = std::pair<std::int64_t, int>;
constexpr std::int64_t q = ppq, w = 4 * (std::int64_t) ppq;
Marker sign (std::int64_t tick, int n, int d)
{
    Marker m;
    m.tick = tick, m.numerator = n, m.denominator = d;
    return m;
}
// 4/4, 6/8 at bar 3 (four bars), 7/8 (two bars and an eighth: the last one cut short), 3/4
const std::vector<Marker> mixed { sign (2 * w, 6, 8), sign (2 * w + 12 * q, 7, 8), sign (2 * w + 12 * q + 7 * q + q / 2, 3, 4) };
} // namespace s193d

TEST (meter193dBars)
{
    using namespace s193d;
    // without a change: bar n starts at (n - 1) * bar, by arithmetic as by the walk
    for (const auto meter : { Meter (4, 4), Meter (3, 4), Meter (6, 8), Meter (7, 8), Meter (9, 16), Meter (3, 2) })
        for (const std::int64_t tick : { (std::int64_t) 0, (std::int64_t) 1, meter.bar() - 1, meter.bar(), 37 * meter.bar() + 5, 1000 * meter.bar() - 1 })
        {
            const auto a = metergrid::barAt ({}, meter, tick);
            const auto b = metergrid::barsBetween ({}, meter, tick, tick + 1).front();
            CHECK (a.tick == b.tick && a.length == b.length && a.number == b.number && a.beat == b.beat && a.whole == b.whole && a.index == b.index && a.group == b.group);
            CHECK (a.number == (int) (tick / meter.bar()) + 1 && a.length == meter.bar() && a.beat == meter.beat() && a.index == a.number - 1 && a.group == a.index / 4);
        }
    // with changes: numbers run on, the cut bar counts as one, beats are the denominator's, groups of four start again
    const auto bars = metergrid::barsBetween (mixed, { 4, 4 }, 0, 2 * w + 30 * q);
    CHECK (bars.size() == 13);
    CHECK (bars[2].tick == 2 * w && bars[2].length == 3 * q && bars[2].beat == q / 2 && bars[2].index == 0 && bars[2].group == 1 && bars[2].number == 3);
    CHECK (bars[6].tick == 2 * w + 12 * q && bars[6].beat == q / 2 && bars[6].length == 7 * q / 2 && bars[6].group == 2);
    CHECK (bars[8].length == q / 2 && bars[8].whole == 7 * q / 2 && bars[8].number == 9);
    CHECK (bars[9].tick == 2 * w + 19 * q + q / 2 && bars[9].beat == q && bars[9].length == 3 * q && bars[9].index == 0 && bars[9].number == 10 && bars[9].group == 3);
    Song song;
    song.addMarker (mixed[0]);
    CHECK (song.barAt (2 * w + 3 * q).number == 4 && song.barAt (2 * w + 3 * q).beat == q / 2);
    const auto s = metergrid::sectionAt (mixed, { 4, 4 }, 2 * w - 1), t = metergrid::sectionAt (mixed, { 4, 4 }, 2 * w);
    CHECK (s.tick == 0 && s.end == 2 * w && s.beat() == q && t.tick == 2 * w && t.beat() == q / 2 && t.bar() == 3 * q);
}

TEST (meter193dLinesAndSnap)
{
    using namespace s193d;
    // the snap: without a change the same numbers as before
    for (const std::int64_t step : { (std::int64_t) 1, (std::int64_t) 80, (std::int64_t) 240, (std::int64_t) 320, q, w, 2 * w })
        for (const auto tick : { -3.5, 0.0, 0.4, 119.9, 120.0, 479.99, 480.0, 5000.5, 123456.7 })
        {
            const auto s = metergrid::sectionAt ({}, { 4, 4 }, (std::int64_t) std::floor (tick));
            CHECK (metergrid::lineBefore (s, tick, step) == noteedit::snapDown (tick, step));
            CHECK (metergrid::lineNearest (s, tick, step) == noteedit::snapRound (tick, step));
        }
    // after 7/8 a beat is counted from its start, and nothing rounds past the next signature
    const auto third = 2 * w + 12 * q + 7 * q + q / 2; // (3/4 starts off the quarter grid)
    CHECK (metergrid::lineBefore (metergrid::sectionAt (mixed, { 4, 4 }, third + q + 10), (double) (third + q + 10), q) == third + q);
    CHECK (metergrid::lineNearest (metergrid::sectionAt (mixed, { 4, 4 }, third - 100), (double) (third - 100), 7 * q / 2) == third);
    CHECK (noteedit::screenStep (20.0 / (double) (q / 2), 3 * q, 16.0, q / 2) == q / 2 && noteedit::screenStep (20.0 / (double) q, w) == q);

    // the lines, each with its level
    std::vector<std::pair<std::int64_t, int>> lines;
    const auto collect = [&] (const std::vector<Marker>& m, Meter base, std::int64_t from, std::int64_t to, std::int64_t step) {
        lines.clear();
        metergrid::forEachLine (m, base, from, to, [step] (const metergrid::Section& s) { return step > 0 ? step : s.beat(); }, [&] (std::int64_t t, int level) { lines.push_back ({ t, level }); });
    };
    collect ({}, { 4, 4 }, 100, 2 * w, 240);
    CHECK (lines.size() == 33 && lines.front() == Line (0, 0) && lines[1].second == 2 && lines[4].second == 1 && lines[16].second == 0);
    collect ({}, { 6, 8 }, 0, 3 * q - 1, 0);
    CHECK (lines.size() == 6 && lines[0].second == 0 && lines[1] == Line (q / 2, 1) && lines[5].first == 5 * q / 2);
    collect ({}, { 6, 8 }, 0, q - 1, q / 3); // (a step the beat is no multiple of: both, in order)
    CHECK (lines.size() == 4 && lines[1].first == q / 3 && lines[2] == Line (q / 2, 1) && lines[3].first == 2 * q / 3);
    collect (mixed, { 4, 4 }, 0, third + 3 * q, 0);
    for (std::size_t i = 1; i < lines.size(); ++i)
        CHECK (lines[i].first > lines[i - 1].first);
    CHECK (lines.size() == 8 + 24 + 15 + 4 && lines.back() == Line (third + 3 * q, 0));

    // the time segments: every other one, started again and turned where the signature changes
    std::vector<std::pair<std::int64_t, std::int64_t>> dark;
    const auto segments = [&] (const std::vector<Marker>& m, std::int64_t from, std::int64_t to, int bars) {
        dark.clear();
        metergrid::forEachDarkSegment (m, { 4, 4 }, from, to, [bars] (const metergrid::Section& s) { return s.bar() * bars; }, [&] (std::int64_t a, std::int64_t b) { dark.push_back ({ a, b }); });
    };
    segments ({}, 0, 16 * w, 4);
    CHECK (dark.size() == 2 && dark[0] == std::pair (4 * w, 8 * w) && dark[1] == std::pair (12 * w, 16 * w));
    segments (mixed, 0, third + 3 * q - 1, 4);
    CHECK (dark.size() == 2 && dark[0] == std::pair (2 * w, 2 * w + 12 * q) && dark[1] == std::pair (third, third + 12 * q));
}

TEST (meter193dLengthsAndTimes)
{
    using namespace s193d;
    Pattern p;
    CHECK (p.effectiveLength ({ 4, 4 }) == w && p.effectiveLength ({ 6, 8 }) == 3 * q);
    Note n;
    n.start = 0, n.length = 240;
    p.notes.push_back (n);
    p.markers = { sign (0, 7, 8) };
    CHECK (p.effectiveLength ({ 4, 4 }) == 7 * q / 2);
    p.projectBars = true; // (a project from before 0.1.36 keeps its length)
    CHECK (p.effectiveLength ({ 4, 4 }) == w);
    noteedit::addPatternSignatureChange (p, w, -1, 6, 8, { 4, 4 });
    CHECK (! p.projectBars && p.effectiveLength ({ 4, 4 }) == w); // (a bar of the last signature's start at least)
    p.lengthTicks = 5 * q; // (a set length stays)
    CHECK (p.effectiveLength ({ 4, 4 }) == 5 * q);

    // a pass under a time range past the end: up to the bar of the last signature
    CHECK (patternrange::period ({ 0, 5 * q }, w, 3 * q, w) == w + 3 * q && patternrange::period ({ 0, w + 4 * q }, w, 3 * q, w) == w + 6 * q);
    CHECK (patternrange::period ({ 0, 5 * q }, w, w) == 2 * w && patternrange::period ({ 0, 3 * q }, 2 * q, 3 * q, w) == w);

    // a set length that grows with the notes ends on one of its own bars
    Pattern g;
    g.markers = { sign (0, 7, 8) };
    g.lengthTicks = 7 * q / 2;
    n.start = 4 * q;
    g.notes.push_back (n);
    CHECK (growSetLengthToNotes (g, 0, w) && g.lengthTicks == 7 * q);

    // the count-in: a bar of the signature there, the pattern's own in Pattern mode
    Song song;
    song.patterns.resize (1);
    song.addMarker (sign (w, 6, 8));
    song.patterns[0].markers = { sign (0, 7, 8) };
    song.mode = PlayMode::song;
    CHECK (countInLength (song, 2, 0) == 2 * w && countInLength (song, 1, w + 10) == 3 * q);
    song.mode = PlayMode::pattern;
    CHECK (countInLength (song, 1, 0) == 7 * q / 2 && countInLength (song, 0, 0) == 0);

    // times as text, there and back; without a change noteedit's own
    for (std::int64_t tick = 0; tick < 2 * w + 40 * q; tick += 233)
    {
        std::int64_t back = -1;
        CHECK (metergrid::formatPosition ({}, { 4, 4 }, tick) == noteedit::formatTime (tick, { 4, 4 }));
        CHECK (metergrid::parsePosition (metergrid::formatPosition (mixed, { 4, 4 }, tick), mixed, { 4, 4 }, back) && back == tick);
    }
    CHECK (metergrid::formatPosition (mixed, { 4, 4 }, 2 * w + 3 * q + 250) == "4:2:10");
    std::int64_t none = 77;
    CHECK (! metergrid::parsePosition ("4:13:0", mixed, { 4, 4 }, none) && ! metergrid::parsePosition ("x", mixed, { 4, 4 }, none)); // (6/8 has 12 steps)
    CHECK (readout::position (song, (double) (7 * q / 2 + 240), false, &song.patterns[0].markers) == "2:02:00");
}
