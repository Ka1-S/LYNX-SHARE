// Round 190y6 (0.1.35, issue #451): per-row step length in the Channel rack (polyrhythm, a LYNX extra; core/RowGrid.h)
// and FL's own per-row step count, the loop point, counted in the row's steps (core/ChannelLoops.h). The app's
// --selftest ("round190y6") drives the rack.

#include "core/ChannelLoops.h"
#include "core/RowGrid.h"
#include "core/AlsExport.h"
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "core/RackOps.h"

namespace polymeter190y6
{
inline std::vector<std::int64_t> startsOf (const std::vector<lynx::Note>& notes)
{
    std::vector<std::int64_t> out;
    for (const auto& n : notes)
        out.push_back (n.start);
    return out;
}

inline std::vector<std::int64_t> startsOf (const lynx::Pattern& p, int channel)
{
    std::vector<std::int64_t> out;
    for (const auto& n : p.notes)
        if (n.channel == channel)
            out.push_back (n.start);
    std::sort (out.begin(), out.end());
    return out;
}

// a 1-bar pattern: channel 0 a plain FL row (4 on the floor), channel 1 a row of 1/8T steps
inline lynx::Song song()
{
    using namespace lynx;
    Song s;
    s.channels.resize (2);
    s.channels[0].name = "Kick";
    s.channels[1].name = "Hat";
    s.patterns.resize (1);
    s.patterns[0].lengthTicks = 4 * ppq;
    for (int k : { 0, 4, 8, 12 })
        s.patterns[0].toggleStep (0, k);
    return s;
}
} // namespace polymeter190y6

// The rates: whole ticks at 960 PPQ, the tuplets right (1/8T = 2/3 of 1/8, 1/16 5:4 = 4/5 of 1/16), FL's 1/16 = 240
TEST (polymeter190y6_rates)
{
    using namespace lynx;
    CHECK (rowgrid::rates().size() >= 15);
    for (const auto& r : rowgrid::rates())
        CHECK (r.ticks >= rowgrid::minTicks && r.ticks <= rowgrid::maxTicks);
    CHECK (rowgrid::rateName (240) == "1/16" && rowgrid::rateName (320) == "1/8T" && rowgrid::rateName (192) == "1/16 5:4");
    CHECK (rowgrid::rateName (96) == "1/32 5:4" && rowgrid::rateName (640) == "1/4T" && rowgrid::rateName (720) == "1/8D");
    CHECK (3 * 320 == 2 * 480 && 5 * 192 == 4 * 240 && 5 * 96 == 4 * 120); // (the tuplets' law)
    CHECK (rowgrid::rateName (250) == "250 ticks" && rowgrid::rateIndex (250) == -1);
    CHECK (rowgrid::nextRate (240, 1) == 320 && rowgrid::nextRate (240, -1) == 192);
    CHECK (rowgrid::nextRate (60, -1) == 60 && rowgrid::nextRate (1920, 1) == 1920);
    ChannelDef c;
    CHECK (rowgrid::stepTicks (c) == ticksPerStep && ! rowgrid::hasOwnRate (c));
    c.stepTicks = 320;
    CHECK (rowgrid::stepTicks (c) == 320 && rowgrid::hasOwnRate (c));
    c.stepTicks = 5; // (out of range: FL's step)
    CHECK (rowgrid::stepTicks (c) == ticksPerStep);
}

// The pure expansion: wrap inside the pattern, notes past the cycle don't play, a repeat cut at the pattern's end
TEST (polymeter190y6_expand_row)
{
    using namespace lynx;
    using namespace polymeter190y6;
    // 3 steps of 1/8T (one on step 0 and 2) over one bar: a cycle of 960 ticks, 4 times
    const auto notes = rowgrid::stepsToNotes ({ true, false, true }, 1, 320, 3, 4 * ppq);
    CHECK ((startsOf (notes) == std::vector<std::int64_t> { 0, 640, 960, 1600, 1920, 2560, 2880, 3520 }));
    for (const auto& n : notes)
        CHECK (n.channel == 1 && n.length == 320);
    // 15 steps of 1/8T in a 2-bar pattern (the issue's first lane): the cycle is 4800 ticks, 15 steps then step 1 again
    std::vector<bool> fifteen (15, false);
    fifteen[0] = fifteen[14] = true;
    const auto lane = rowgrid::stepsToNotes (fifteen, 0, 320, 15, 8 * ppq);
    CHECK ((startsOf (lane) == std::vector<std::int64_t> { 0, 4480, 4800 }));
    // a note past the cycle is dropped; a note that runs past the pattern's end is cut on its repeats
    Note a;
    a.start = 0;
    a.length = 1000;
    Note late;
    late.start = 2000;
    const auto out = rowgrid::expandRow ({ a, late }, 1500, 3500);
    CHECK ((startsOf (out) == std::vector<std::int64_t> { 0, 1500, 3000 }));
    CHECK (out[0].length == 1000 && out[1].length == 1000 && out[2].length == 500);
    // cycle 0 or the whole pattern: as they are
    CHECK (rowgrid::expandRow ({ a, late }, 0, 3500).size() == 2 && rowgrid::expandRow ({ a, late }, 3500, 3500).size() == 2);
    // polymeter across rows: 3 against 4 (FL steps), the LCM of 12 steps repeats the same picture
    const auto three = rowgrid::stepsToNotes ({ true, false, false }, 0, 240, 3, 12 * 240);
    const auto four = rowgrid::stepsToNotes ({ true, false, false, false }, 0, 240, 4, 12 * 240);
    CHECK (three.size() == 4 && four.size() == 3);
}

// A row's steps on its own grid: toggling, the rack's preview test, the step-channel rule of FL's loop types
TEST (polymeter190y6_steps_on_own_grid)
{
    using namespace lynx;
    auto s = polymeter190y6::song();
    auto& p = s.patterns[0];
    p.toggleStep (1, 3, false, 320);
    CHECK (p.hasStep (1, 3, 320) && ! p.hasStep (1, 3)); // (FL's step 3 is at 720)
    CHECK (polymeter190y6::startsOf (p, 1) == std::vector<std::int64_t> { 960 });
    CHECK (std::any_of (p.notes.begin(), p.notes.end(), [] (const Note& n) { return n.channel == 1 && n.length == 320; })); // (one step of the row)
    // FL's rule would show it as a miniature (a 320-tick note); on its own grid it is a step
    CHECK (showsNotePreview (p, 1) && ! showsNotePreview (p, 1, 320) && ! showsNotePreview (p, 1, false, 320));
    p.toggleStep (1, 3, false, 320);
    CHECK (! p.hasStep (1, 3, 320) && polymeter190y6::startsOf (p, 1).empty());
    // the fill / rotate / rhythm tools on its grid
    fillEverySteps (p, 1, 3, 12, 0, 320);
    CHECK ((polymeter190y6::startsOf (p, 1) == std::vector<std::int64_t> { 0, 960, 1920, 2880 }));
    rotateSteps (p, 1, 1, 12, 320);
    CHECK ((polymeter190y6::startsOf (p, 1) == std::vector<std::int64_t> { 320, 1280, 2240, 3200 }));
    setStepRhythm (p, 1, { true, true }, 4, 320);
    CHECK ((polymeter190y6::startsOf (p, 1) == std::vector<std::int64_t> { 0, 320, 640, 960, 1280, 2240, 3200 }));
    CHECK (notesInStep (p, 1, 4, 320).size() == 1 && notesInStep (p, 1, 5, 320).empty());
}

// The loop point counts the row's own steps: the engine's expansion (the pattern compiler's snapshot) plays the wrap
TEST (polymeter190y6_loop_in_row_steps)
{
    using namespace lynx;
    using namespace polymeter190y6;
    auto s = song();
    rowgrid::setRate (s, 1, 192); // 1/16 5:4
    auto& p = s.patterns[0];
    p.toggleStep (1, 0, false, 192);
    p.toggleStep (1, 3, false, 192);
    channelloops::setSetting (p, 1, 5); // 5 quintuplet sixteenths = one beat
    p.loopOn = true;
    p.loopMode = RackLoopMode::advanced;
    const auto unit = rowgrid::stepTicks (s, 1);
    CHECK (unit == 192);
    CHECK (channelloops::loopLength (p, 1, 5, p.effectiveLength (s.meter()), s.meter(), unit) == 960);
    // FL's reading of the same entry: 5 FL steps
    CHECK (channelloops::loopLength (p, 1, 5, p.effectiveLength (s.meter()), s.meter()) == 1200);
    auto played = s;
    channelloops::expandSong (played);
    CHECK ((startsOf (played.patterns[0], 1) == std::vector<std::int64_t> { 0, 576, 960, 1536, 1920, 2496, 2880, 3456 }));
    CHECK ((startsOf (played.patterns[0], 0) == std::vector<std::int64_t> { 0, 960, 1920, 2880 })); // (the FL row as it was)
    CHECK (! played.patterns[0].loopOn);
    // Burn to pattern: the same notes, the loop point "Don't loop"
    auto burnt = s;
    CHECK (channelloops::burnChannel (burnt.patterns[0], 1, burnt.meter(), unit));
    CHECK (startsOf (burnt.patterns[0], 1) == startsOf (played.patterns[0], 1));
    CHECK (channelloops::storedSetting (burnt.patterns[0], 1) == ChannelLoop::dontLoop);
    // "Loop step channels": the row counts as a step channel on its own grid
    auto steps = s;
    steps.patterns[0].channelLoops.clear();
    steps.patterns[0].loopMode = RackLoopMode::steps;
    CHECK (channelloops::effectiveSetting (steps.patterns[0], 1, unit) == ChannelLoop::nextBar);
    CHECK (channelloops::effectiveSetting (steps.patterns[0], 1) == ChannelLoop::dontLoop); // (FL's grid: not a step row)
    // "Set to next beat": the nearest whole count of the row's steps
    CHECK (channelloops::nextBoundarySteps (p, 1, ChannelLoop::nextBeat, s.meter(), unit) == 5);
    CHECK (channelloops::nextBoundarySteps (p, 1, ChannelLoop::nextBar, s.meter(), 320) == 12);
}

// Changing a row's rate keeps its step numbers (the row runs faster / slower), in every pattern; back to 1/16 = 0
TEST (polymeter190y6_set_rate)
{
    using namespace lynx;
    auto s = polymeter190y6::song();
    s.patterns.push_back (s.patterns[0]);
    CHECK (rowgrid::setRate (s, 0, 320));
    CHECK (s.channels[0].stepTicks == 320);
    for (const auto& p : s.patterns)
    {
        CHECK ((polymeter190y6::startsOf (p, 0) == std::vector<std::int64_t> { 0, 1280, 2560, 3840 }));
        for (const auto& n : p.notes)
            CHECK (n.length == 320);
    }
    CHECK (! rowgrid::setRate (s, 0, 320));
    CHECK (rowgrid::setRate (s, 0, ticksPerStep) && s.channels[0].stepTicks == 0);
    CHECK ((polymeter190y6::startsOf (s.patterns[0], 0) == std::vector<std::int64_t> { 0, 960, 1920, 2880 }));
    CHECK (s.patterns[0].notes[0].length == ticksPerStep);
    CHECK (! rowgrid::setRate (s, 7, 320)); // (no such channel)
}

// .lynx: saved when set, absent otherwise; FL's song is untouched by the field (bit-identical saves of every project)
TEST (polymeter190y6_flatten_for_fl)
{
    using namespace lynx;
    using namespace polymeter190y6;
    // a loop that fills whole FL steps (3 x 1/8T = 4 FL steps) goes as FL steps; the notes stay where they are
    {
        auto s = song();
        rowgrid::setRate (s, 1, 320);
        auto& p = s.patterns[0];
        p.toggleStep (1, 0, false, 320);
        channelloops::setSetting (p, 1, 3);
        p.loopOn = true;
        p.loopMode = RackLoopMode::advanced;
        auto played = s;
        channelloops::expandSong (played);
        CHECK (rowgrid::flattenToFlSteps (s) == 1);
        CHECK (s.channels[1].stepTicks == 0 && channelloops::storedSetting (s.patterns[0], 1) == 4);
        auto again = s;
        channelloops::expandSong (again);
        CHECK (startsOf (again.patterns[0], 1) == startsOf (played.patterns[0], 1));
    }
    // a loop FL's steps can't hold (5 x 1/8T = 6.67 FL steps): its repeats become notes, "Don't loop"
    {
        auto s = song();
        rowgrid::setRate (s, 1, 320);
        auto& p = s.patterns[0];
        p.toggleStep (1, 1, false, 320);
        channelloops::setSetting (p, 1, 5);
        p.loopOn = true;
        p.loopMode = RackLoopMode::advanced;
        auto played = s;
        channelloops::expandSong (played);
        CHECK (rowgrid::flattenToFlSteps (s) == 1);
        CHECK (channelloops::storedSetting (s.patterns[0], 1) == ChannelLoop::dontLoop);
        CHECK (startsOf (s.patterns[0], 1) == startsOf (played.patterns[0], 1));
        CHECK ((startsOf (s.patterns[0], 1) == std::vector<std::int64_t> { 320, 1920, 3520 }));
    }
    // a song without such rows is untouched
    auto plain = song();
    const auto before = plain;
    CHECK (rowgrid::flattenToFlSteps (plain) == 0);
    CHECK (plain.patterns[0].notes.size() == before.patterns[0].notes.size() && startsOf (plain.patterns[0], 0) == startsOf (before.patterns[0], 0));
    CHECK (plain.patterns[0].channelLoops == before.patterns[0].channelLoops);
}

// .flp export: FL's rows only (no field for a step length), the notes where LYNX plays them; the import plays the same
TEST (polymeter190y6_flp_export_unrolls)
{
    using namespace lynx;
    using namespace polymeter190y6;
    auto s = song();
    s.channels[0].instrument = InstrumentKind::sampler; // (FL's Sampler: written as FL's own channel)
    s.channels[1].instrument = InstrumentKind::sampler;
    rowgrid::setRate (s, 1, 192);
    auto& p = s.patterns[0];
    for (int k : { 0, 2, 3 })
        p.toggleStep (1, k, false, 192);
    channelloops::setSetting (p, 1, 7); // 7 x 192 = 1344 ticks: not whole FL steps
    p.loopOn = true;
    p.loopMode = RackLoopMode::advanced;
    Clip c;
    c.kind = ClipKind::pattern;
    c.pattern = 0;
    c.length = 4 * ppq;
    s.playlist.push_back (c);
    auto played = s;
    channelloops::expandSong (played);
    flpexport::Options options;
    flpexport::Report report;
    const auto bytes = flpexport::exportFlp (s, options, report);
    CHECK (! bytes.empty());
    CHECK (std::any_of (report.notes.begin(), report.notes.end(), [] (const std::string& n) { return n.find ("Step lengths: 1 ") == 0; }));
    {
        auto again = importFlp (flp::parseProject (bytes));
        channelloops::expandSong (again);
        int hat = -1;
        for (int i = 0; i < (int) again.channels.size(); ++i)
            if (again.channels[(std::size_t) i].name == "Hat")
                hat = i;
        CHECK (hat >= 0 && ! again.patterns.empty());
        if (hat >= 0 && ! again.patterns.empty())
        {
            CHECK (startsOf (again.patterns[0], hat) == startsOf (played.patterns[0], 1));
            CHECK (again.channels[(std::size_t) hat].stepTicks == 0);
        }
    }
}

// .als export: the rack's loops (FL's, and the rows' own) are written out as notes in the MIDI clip
TEST (polymeter190y6_als_export_unrolls)
{
    using namespace lynx;
    auto s = polymeter190y6::song();
    rowgrid::setRate (s, 1, 320);
    auto& p = s.patterns[0];
    p.toggleStep (1, 0, false, 320);
    channelloops::setSetting (p, 1, 3);
    p.loopOn = true;
    p.loopMode = RackLoopMode::advanced;
    Clip c;
    c.kind = ClipKind::pattern;
    c.pattern = 0;
    c.length = 4 * ppq;
    s.playlist.push_back (c);
    const auto out = exportAls (s);
    CHECK (! out.bytes.empty());
    CHECK (std::any_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("Channel rack loops: 1 ") == 0; }));
    // a set without loops gets no such line (and no copy)
    auto plain = polymeter190y6::song();
    plain.playlist.push_back (c);
    const auto plainOut = exportAls (plain);
    CHECK (std::none_of (plainOut.notes.begin(), plainOut.notes.end(), [] (const std::string& n) { return n.find ("Channel rack loops") == 0; }));
}
