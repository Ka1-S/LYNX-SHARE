// Round 190y2 (issue #426, part 2, LYNX extra): razor edits' stretch (REAPER's "Stretch razor selection area: Alt left
// drag either edge") and several ranges at once (REAPER's "Add to existing razor selection area"), core/RangeEdit.h.
// The app's --selftest ("round190y2") drives the gestures in the Playlist.

#include "core/RangeEdit.h"
#include "core/UndoNames.h"

namespace razor190y2
{
constexpr std::int64_t bar = 4 * lynx::ppq;

inline lynx::Clip make (lynx::ClipKind kind, int track, std::int64_t start, std::int64_t length, int index = 0)
{
    lynx::Clip c;
    c.kind = kind;
    c.track = track;
    c.start = start;
    c.length = length;
    if (kind == lynx::ClipKind::pattern)
        c.pattern = index;
    else if (kind == lynx::ClipKind::audio)
        c.channel = index;
    else
        c.automation = index;
    return c;
}

inline std::vector<lynx::Clip> on (const lynx::Song& s, int track)
{
    std::vector<lynx::Clip> out;
    for (const auto& c : s.playlist)
        if (c.track == track)
            out.push_back (c);
    std::sort (out.begin(), out.end(), [] (const lynx::Clip& a, const lynx::Clip& b) { return a.start < b.start; });
    return out;
}

// track 0: pattern "Beat" (notes at 0 and bar 1, 4 bars long) over bars 0-4, again over bars 8-12
// track 1: an audio clip over bars 2-10 (its audio from bar 1 on); track 4: another clip of the same sample
// track 2: an automation clip over bars 0-8 (a ramp 0 -> 1 over 8 bars)
// track 3: an automation lane (a ramp 0 -> 1 over 16 bars)
inline lynx::Song song()
{
    using namespace lynx;
    Song s;
    s.patterns.resize (1);
    s.patterns[0].name = "Beat";
    s.patterns[0].lengthTicks = 4 * bar;
    {
        auto& notes = s.patterns[0].notes.edit();
        Note a;
        a.start = 0;
        a.length = ppq / 4;
        Note b;
        b.start = bar;
        b.length = bar;
        b.key = 64;
        notes.push_back (a);
        notes.push_back (b);
    }
    s.channels.resize (1);
    Automation clipCurve;
    clipCurve.name = "Cutoff";
    clipCurve.target = { AutomationTargetKind::mixerVolume, 1, 0, 0 };
    clipCurve.points = { { 0, 0.0f, 0.0f }, { 8 * bar, 1.0f, 0.0f } };
    s.automations.push_back (clipCurve);
    Automation lane;
    lane.name = "Lane";
    lane.target = { AutomationTargetKind::mixerVolume, 2, 0, 0 };
    lane.points = { { 0, 0.0f, 0.0f }, { 16 * bar, 1.0f, 0.0f } };
    s.automations.push_back (lane);
    s.playlistTracks.resize (5);
    s.playlistTracks[3].lanes.push_back ({ 1, 0 });
    s.playlist.push_back (make (ClipKind::pattern, 0, 0, 4 * bar, 0));
    s.playlist.push_back (make (ClipKind::pattern, 0, 8 * bar, 4 * bar, 0));
    auto audio = make (ClipKind::audio, 1, 2 * bar, 8 * bar, 0);
    audio.offset = 1 * bar;
    s.playlist.push_back (audio);
    s.playlist.push_back (make (ClipKind::automation, 2, 0, 8 * bar, 0));
    s.playlist.push_back (make (ClipKind::audio, 4, 0, 4 * bar, 0));
    return s;
}
} // namespace razor190y2

// Alt+drag of the right edge, twice as long: the audio piece is stretched (a variant: its clip stretch and the audio it
// starts at scale), what lay where it lands goes, the clip's piece before the range stays, other clips of the sample keep theirs
TEST (razor190y2_stretch_audio_twice_as_long)
{
    using namespace lynx;
    using namespace razor190y2;
    auto s = song();
    const auto r = rangeedit::fromCorners (4 * bar, 8 * bar, 1, 1);
    const auto out = rangeedit::stretchRange (s, r, 4 * bar, 12 * bar);
    CHECK (out.from == 4 * bar && out.to == 12 * bar && out.tracks == r.tracks);
    const auto t1 = on (s, 1);
    CHECK (t1.size() == 2);
    if (t1.size() == 2)
    {
        CHECK (t1[0].start == 2 * bar && t1[0].length == 2 * bar && t1[0].stretch == 1.0 && t1[0].offset == 1 * bar);
        CHECK (t1[1].start == 4 * bar && t1[1].length == 8 * bar && std::abs (t1[1].stretch - 2.0) < 1.0e-9);
        CHECK (t1[1].offset == 6 * bar && t1[1].offsetFraction == 0.0f); // (bar 3 of the file, at half speed: 6 stretched bars in)
        CHECK (t1[1].channel == 0 && t1[1].kind == ClipKind::audio);
    }
    const auto t4 = on (s, 4);
    CHECK (t4.size() == 1 && t4[0].stretch == 1.0 && t4[0].length == 4 * bar); // (the sample's other clip)
    CHECK (on (s, 0).size() == 2 && on (s, 2).size() == 1);                     // (the other tracks)
}

// Pattern pieces play a stretched copy of their pattern: notes, length; the source pattern and its other clips stay
TEST (razor190y2_stretch_pattern_scales_its_notes)
{
    using namespace lynx;
    using namespace razor190y2;
    auto s = song();
    const auto patternsBefore = s.patterns.size();
    rangeedit::stretchRange (s, rangeedit::fromCorners (0, 4 * bar, 0, 0), 0, 8 * bar);
    CHECK (s.patterns.size() == patternsBefore + 1);
    const auto t0 = on (s, 0);
    CHECK (t0.size() == 2);
    if (t0.size() == 2)
    {
        CHECK (t0[0].start == 0 && t0[0].length == 8 * bar && t0[0].pattern == (int) patternsBefore && t0[0].offset == 0);
        // the range grew over bars 4-8 only: the clip at bar 8 is untouched
        CHECK (t0[1].start == 8 * bar && t0[1].length == 4 * bar && t0[1].pattern == 0);
    }
    const auto& made = s.patterns.back();
    CHECK (made.name == "Beat #2" && made.lengthTicks == 8 * bar && ! made.draftLength);
    CHECK (made.notes.size() == 2 && made.notes[0].start == 0 && made.notes[0].length == ppq / 2 && made.notes[1].start == 2 * bar
           && made.notes[1].length == 2 * bar && made.notes[1].key == 64);
    CHECK (s.patterns[0].notes.size() == 2 && s.patterns[0].notes[1].start == bar && s.patterns[0].lengthTicks == 4 * bar); // (the source)

    // half as long: the copy's notes at half their times; the span the range leaves (bars 2-4) is empty
    auto h = song();
    const auto half = rangeedit::stretchRange (h, rangeedit::fromCorners (0, 4 * bar, 0, 0), 0, 2 * bar);
    CHECK (half.to == 2 * bar);
    const auto h0 = on (h, 0);
    CHECK (h0.size() == 2 && h0[0].length == 2 * bar && h0[1].start == 8 * bar);
    CHECK (h.patterns.back().notes[1].start == bar / 2 && h.patterns.back().lengthTicks == 2 * bar);
}

// Automation clip pieces play a stretched copy of their automation; the range's automation lanes have their curve
// inside scaled (REAPER: envelopes are stretched with the media)
TEST (razor190y2_stretch_automation_clips_and_lanes)
{
    using namespace lynx;
    using namespace razor190y2;
    auto s = song();
    const auto automationsBefore = s.automations.size();
    rangeedit::stretchRange (s, rangeedit::fromCorners (4 * bar, 8 * bar, 2, 3), 4 * bar, 12 * bar);
    const auto t2 = on (s, 2);
    CHECK (t2.size() == 2 && t2[1].start == 4 * bar && t2[1].length == 8 * bar && t2[1].automation == (int) automationsBefore
           && t2[1].offset == 8 * bar);
    CHECK (s.automations.size() == automationsBefore + 1 && s.automations.back().points.back().tick == 16 * bar);
    CHECK (s.automations[0].points.back().tick == 8 * bar); // (the source curve)
    // the lane: bar 4's value stays at bar 4, bar 6's (0.375) is at bar 8 now, bar 8's (0.5) at bar 12
    const auto& lane = s.automations[1];
    CHECK (std::abs (lane.valueAt (4.0 * bar) - 0.25f) < 1.0e-3f);
    CHECK (std::abs (lane.valueAt (8.0 * bar) - 0.375f) < 1.0e-3f);
    CHECK (std::abs (lane.valueAt (11.5 * bar) - 0.5f) < 2.0e-2f);
    CHECK (std::abs (lane.valueAt (2.0 * bar) - 0.125f) < 1.0e-3f); // (before the range: as it was)
}

// The left edge: the end stays, the start moves; a stretch keeps within what the audio allows (Clip::stretch 0.01..100)
TEST (razor190y2_stretch_left_edge_and_limits)
{
    using namespace lynx;
    using namespace razor190y2;
    const auto r = rangeedit::fromCorners (4 * bar, 8 * bar, 1, 1);
    const auto span = rangeedit::stretchedSpan (r, 2.0, false);
    CHECK (span.from == 0 && span.to == 8 * bar);
    auto s = song();
    rangeedit::stretchRange (s, r, span.from, span.to);
    const auto t1 = on (s, 1);
    // (the piece before the range was trimmed: the stretched piece covers bars 0-8, the piece after it stays)
    CHECK (t1.size() == 2 && t1[0].start == 0 && t1[0].length == 8 * bar && std::abs (t1[0].stretch - 2.0) < 1.0e-9 && t1[1].start == 8 * bar);

    auto l = song();
    for (auto& c : l.playlist)
        if (c.kind == ClipKind::audio && c.track == 1)
            c.stretch = 50.0;
    const auto limits = rangeedit::stretchLimits (l, r);
    CHECK (std::abs (limits.second - 2.0) < 1.0e-9 && std::abs (limits.first - 0.001) < 1.0e-9);
    const rangeedit::RangeSet set { r };
    CHECK (std::abs (rangeedit::stretchFactor (l, set, 0, true, 40 * bar) - 2.0) < 1.0e-9); // (10x asked, 2x allowed)
    CHECK (std::abs (rangeedit::stretchFactor (l, set, 0, true, 6 * bar) - 0.5) < 1.0e-9);
    // a left edge never goes before the song's start; a range never shorter than the given minimum
    CHECK (std::abs (rangeedit::stretchFactor (song(), set, 0, false, -40 * bar) - 2.0) < 1.0e-9);
    CHECK (std::abs (rangeedit::stretchFactor (song(), set, 0, true, 4 * bar, bar) - 0.25) < 1.0e-9);
    // nothing to do
    auto n = song();
    CHECK (rangeedit::stretchRange (n, r, r.from, r.to) == r && n.playlist == song().playlist);
    CHECK (rangeedit::stretchRanges (n, set, 1.0, true) == set && n.playlist == song().playlist);
}

// A set of ranges is kept normalised: spans that overlap or touch on a track join; tracks with the same span form one
// range; a lane span inside its track's span is held by it
TEST (razor190y2_range_sets_are_normalised)
{
    using namespace lynx;
    using namespace razor190y2;
    using rangeedit::fromCorners;
    // the same span on tracks 0 and 2, drawn apart: one range over both
    auto n = rangeedit::normalised ({ fromCorners (0, 2 * bar, 0, 0), fromCorners (0, 2 * bar, 2, 2) });
    CHECK (n.size() == 1 && n[0].tracks == std::vector<int> ({ 0, 2 }));
    // overlapping on track 1: joined; touching on track 3: joined
    n = rangeedit::normalised ({ fromCorners (0, 4 * bar, 1, 1), fromCorners (2 * bar, 6 * bar, 1, 1), fromCorners (0, bar, 3, 3), fromCorners (bar, 2 * bar, 3, 3) });
    CHECK (n.size() == 2 && n[0].from == 0 && n[0].to == bar * 2 && n[0].tracks == std::vector<int> ({ 3 }) && n[1].to == 6 * bar
           && n[1].tracks == std::vector<int> ({ 1 }));
    // a gap stays a gap
    n = rangeedit::addRange ({ fromCorners (0, bar, 0, 1) }, fromCorners (2 * bar, 3 * bar, 0, 1));
    CHECK (n.size() == 2 && n[0].to == bar && n[1].from == 2 * bar);
    // a lane span inside its track's span goes; outside it, it stays a lane range
    n = rangeedit::normalised ({ fromCorners (0, 4 * bar, 3, 3), fromCorners (bar, 2 * bar, 3, 3, 1), fromCorners (6 * bar, 7 * bar, 3, 3, 1) });
    CHECK (n.size() == 2 && n[0].laneAutomation == -1 && n[1].laneAutomation == 1 && n[1].from == 6 * bar);
    // empty ranges go
    CHECK (rangeedit::normalised ({ {}, fromCorners (bar, bar, 0, 0) }).empty());

    // the song holds the first in trackRange, the others in moreRanges
    auto s = song();
    rangeedit::setRanges (s, { fromCorners (4 * bar, 6 * bar, 2, 2), fromCorners (0, 2 * bar, 0, 1) });
    CHECK (s.trackRange == fromCorners (0, 2 * bar, 0, 1) && s.moreRanges.size() == 1 && s.moreRanges[0] == fromCorners (4 * bar, 6 * bar, 2, 2));
    CHECK (rangeedit::rangesOf (s).size() == 2);
    rangeedit::setRanges (s, {});
    CHECK (s.trackRange.empty() && s.moreRanges.empty() && rangeedit::rangesOf (s).empty());
}

// Move / copy / delete / duplicate / split act on every range of the set; a range may land where another one was
TEST (razor190y2_commands_act_on_every_range)
{
    using namespace lynx;
    using namespace razor190y2;
    using rangeedit::fromCorners;
    const rangeedit::RangeSet set { fromCorners (0, 2 * bar, 0, 0), fromCorners (4 * bar, 6 * bar, 1, 1) };

    // delete
    auto d = song();
    CHECK (rangeedit::clearRanges (d, set) == 2);
    CHECK (on (d, 0).size() == 2 && on (d, 0)[0].start == 2 * bar && on (d, 0)[0].offset == 2 * bar);
    CHECK (on (d, 1).size() == 2 && on (d, 1)[0].length == 2 * bar && on (d, 1)[1].start == 6 * bar);

    // move 8 bars later: both go, by the same amount
    auto m = song();
    const auto moved = rangeedit::moveRanges (m, set, 8 * bar, 0);
    CHECK (moved.size() == 2 && moved[0].from == 8 * bar && moved[1].from == 12 * bar);
    const auto m1 = on (m, 1);
    CHECK (m1.size() == 3 && m1[2].start == 12 * bar && m1[2].length == 2 * bar && m1[2].offset == 3 * bar);
    const auto m0 = on (m, 0);
    CHECK (m0.size() == 3 && m0[0].start == 2 * bar && m0[1].start == 8 * bar && m0[1].pattern == 0 && m0[1].offset == 0 && m0[1].length == 2 * bar);

    // two ranges on one track, the first moved onto the second's place: the second's content was taken first
    auto o = song();
    rangeedit::moveRanges (o, { fromCorners (0, 2 * bar, 0, 0), fromCorners (8 * bar, 10 * bar, 0, 0) }, 8 * bar, 0);
    const auto o0 = on (o, 0);
    CHECK (o0.size() == 4 && o0[0].start == 2 * bar && o0[1].start == 8 * bar && o0[1].offset == 0 && o0[2].start == 10 * bar
           && o0[2].offset == 2 * bar && o0[3].start == 16 * bar && o0[3].offset == 0);

    // copy by drag keeps the sources
    auto c = song();
    rangeedit::copyRangesTo (c, set, 16 * bar, 0);
    CHECK (on (c, 0).size() == 3 && on (c, 0)[0].length == 4 * bar && on (c, 0)[2].start == 16 * bar);
    CHECK (on (c, 1).size() == 2 && on (c, 1)[0].length == 8 * bar && on (c, 1)[1].start == 20 * bar);

    // duplicate: the whole set again right after its last end (bars 0-6 -> 6-12)
    auto u = song();
    const auto dup = rangeedit::duplicateRanges (u, set);
    CHECK (dup.size() == 2 && dup[0].from == 6 * bar && dup[1].from == 10 * bar);
    CHECK (on (u, 1).back().start == 10 * bar && on (u, 1).back().length == 2 * bar);

    // split at every range's edges
    auto p = song();
    CHECK (rangeedit::splitAtRanges (p, set) == 3); // (track 0: at bar 2; track 1: at bars 4 and 6)

    // copy and paste of the set: each part keeps its place
    auto q = song();
    const auto clip = rangeedit::copyRanges (q, set);
    CHECK (clip.parts.size() == 2 && clip.parts[1].at == 4 * bar && clip.parts[1].track == 1 && ! clip.empty());
    const auto pasted = rangeedit::pasteRanges (q, 20 * bar, 2, clip);
    CHECK (pasted.size() == 2 && pasted[0].from == 20 * bar && pasted[0].tracks == std::vector<int> ({ 2 }) && pasted[1].from == 24 * bar
           && pasted[1].tracks == std::vector<int> ({ 3 }));
    CHECK (on (q, 3).size() == 1 && on (q, 3)[0].kind == ClipKind::audio && on (q, 3)[0].start == 24 * bar);
}

// Stretch of a set: each range by the same factor, from the side that stays
TEST (razor190y2_stretch_of_a_set)
{
    using namespace lynx;
    using namespace razor190y2;
    using rangeedit::fromCorners;
    auto s = song();
    const rangeedit::RangeSet set { fromCorners (0, 4 * bar, 0, 0), fromCorners (4 * bar, 8 * bar, 1, 1) };
    const auto ratio = rangeedit::stretchFactor (s, set, 1, true, 10 * bar);
    CHECK (std::abs (ratio - 1.5) < 1.0e-9);
    const auto out = rangeedit::stretchRanges (s, set, ratio, true);
    CHECK (out.size() == 2 && out[0].from == 0 && out[0].to == 6 * bar && out[1].from == 4 * bar && out[1].to == 10 * bar);
    CHECK (on (s, 0)[0].length == 6 * bar && s.patterns.size() == 2);
    const auto t1 = on (s, 1);
    CHECK (t1.size() == 2 && t1[1].start == 4 * bar && t1[1].length == 6 * bar && std::abs (t1[1].stretch - 1.5) < 1.0e-9);
}

// The undo name of a stretch in each layout
TEST (razor190y2_stretch_undo_name)
{
    using namespace lynx;
    using undonames::Action;
    const auto n = undonames::names (Action::rangeStretch);
    CHECK (std::string (n.fl) == "playlist stretch range" && std::string (n.lynx) == "Stretch range" && n.live != nullptr);
    CHECK (undonames::inLayout (Action::rangeStretch, {}, layoutstyle::Style::pattern, true) == "Playlist stretch range");
    CHECK (undonames::inLayout (Action::rangeStretch, {}, layoutstyle::Style::simple, false).empty());
    // Live's names for a time selection over tracks, as its Undo History shows them (round 190y2's capture)
    const auto live = [] (Action a) { return undonames::inLayout (a, {}, layoutstyle::Style::clipLaunch, false); };
    CHECK (live (Action::rangeDelete) == "Delete Clip(s)" && live (Action::rangeCut) == "Cut Clip(s)" && live (Action::rangePaste) == "Paste Clip(s)");
    CHECK (live (Action::rangeDuplicate) == "Duplicate Clip(s)" && live (Action::rangeSplit) == "Split");
    CHECK (live (Action::rangeMove) == "Drop Clip(s)" && live (Action::rangeCopy) == "Drop Clip(s)");
}

// Round 190y2 (190xw's leftover): a new Clip-launch song gets Live's new set's returns, A Reverb and B Delay, their
// devices translated by the .als import (core/LiveNewSet.h)
#include "core/LiveNewSet.h"

TEST (razor190y2_live_new_set_returns)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    const auto inserts = song.mixer.size();
    CHECK (livenewset::addReturns (song) == 2);
    const auto returns = sessionmixer::returnsOf (song);
    CHECK (returns.size() == 2);
    if (returns.size() != 2)
        return;
    CHECK (song.mixer.size() == inserts + 2);
    const auto& a = song.mixer[(std::size_t) returns[0]];
    const auto& b = song.mixer[(std::size_t) returns[1]];
    CHECK (a.name == "Reverb" && a.liveReturn && a.effects.size() == 1 && a.effects[0].kind == EffectKind::atrium);
    CHECK (b.name == "Delay" && b.liveReturn && b.effects.size() == 1 && b.effects[0].kind == EffectKind::echoform);
    CHECK (sessionmixer::returnLetter (song, returns[0]) == "A" && sessionmixer::returnLetter (song, returns[1]) == "B");
    // wet only, as Live's return devices (Dry/Wet 100 %); nothing sends to them, so the song sounds as before
    CHECK (a.effects[0].params[0] > 0.99f);
    for (const auto& m : song.mixer)
        for (const auto& send : m.sends)
            CHECK (send.target != returns[0] && send.target != returns[1]);
    // a song with a return keeps its own
    CHECK (livenewset::addReturns (song) == 0 && sessionmixer::returnsOf (song).size() == 2);
}
