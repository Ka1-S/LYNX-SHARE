// Round 190y0 (issue #426, LYNX extra): razor edits (REAPER) on chosen tracks, core/RangeEdit.h. Round 190pa's tests
// (AutoModes190paTests.inc) cover pattern clips and lanes; these cover audio and automation clips cut at the range's
// edges, partial clips on either side and inside, the copy by drag (Ctrl+drag), the switches per layout and the undo step
// names. The app's --selftest ("round190y0") drives the gestures in the Playlist.

#include "core/RangeEdit.h"
#include "core/UndoNames.h"

namespace razor190y0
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

// track 0: a pattern clip over bars 0-16 (crosses both edges of the range [4, 8))
// track 1: an audio clip over bars 2-10, its audio from bar 1 on, fades of a bar (crosses both edges)
// track 2: an automation clip over bars 0-8 (crosses the left edge, ends on the right one)
// track 3: a pattern clip over bars 5-6 (inside)
// track 4: a pattern clip over bars 4-8 (outside the range's tracks)
inline lynx::Song mixedSong()
{
    using namespace lynx;
    Song s;
    s.patterns.resize (2);
    s.channels.resize (1);
    Automation a;
    a.name = "Cutoff";
    a.target = { AutomationTargetKind::mixerVolume, 1, 0, 0 };
    a.points = { { 0, 0.0f, 0.0f }, { 8 * bar, 1.0f, 0.0f } };
    s.automations.push_back (a);
    s.playlistTracks.resize (5);
    s.playlist.push_back (make (ClipKind::pattern, 0, 0, 16 * bar, 0));
    auto audio = make (ClipKind::audio, 1, 2 * bar, 8 * bar, 0);
    audio.offset = 1 * bar;
    audio.fadeIn = audio.fadeOut = 1 * bar;
    s.playlist.push_back (audio);
    s.playlist.push_back (make (ClipKind::automation, 2, 0, 8 * bar, 0));
    s.playlist.push_back (make (ClipKind::pattern, 3, 5 * bar, 1 * bar, 1));
    s.playlist.push_back (make (ClipKind::pattern, 4, 4 * bar, 4 * bar, 1));
    return s;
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

inline lynx::TrackRange range0to3() { return lynx::rangeedit::fromCorners (4 * bar, 8 * bar, 0, 3); }
} // namespace razor190y0

// Delete: each kind of clip is cut at the edges, the parts inside go, what lies outside keeps its place and its audio
TEST (razor190y0_delete_cuts_audio_pattern_and_automation_clips_at_the_edges)
{
    using namespace lynx;
    using namespace razor190y0;
    auto s = mixedSong();
    CHECK (rangeedit::clearRange (s, range0to3()) == 4);
    const auto t0 = on (s, 0), t1 = on (s, 1), t2 = on (s, 2), t3 = on (s, 3), t4 = on (s, 4);
    CHECK (t0.size() == 2 && t0[0].start == 0 && t0[0].length == 4 * bar && t0[1].start == 8 * bar && t0[1].length == 8 * bar
           && t0[1].offset == 8 * bar && t0[1].kind == ClipKind::pattern);
    // the audio clip: its left piece keeps the fade-in and the audio it played, the right one the fade-out
    CHECK (t1.size() == 2);
    if (t1.size() == 2)
    {
        CHECK (t1[0].kind == ClipKind::audio && t1[0].channel == 0 && t1[0].start == 2 * bar && t1[0].length == 2 * bar && t1[0].offset == 1 * bar);
        CHECK (t1[0].fadeIn == 1 * bar && t1[0].fadeOut == 0);
        CHECK (t1[1].start == 8 * bar && t1[1].length == 2 * bar && t1[1].offset == 7 * bar); // (the audio of bar 8 is still bar 7 of the file)
        CHECK (t1[1].fadeOut == 1 * bar && t1[1].fadeIn == 0);
    }
    // the automation clip ends on the right edge: only its left part stays, on its own automation
    CHECK (t2.size() == 1 && t2[0].kind == ClipKind::automation && t2[0].automation == 0 && t2[0].start == 0 && t2[0].length == 4 * bar);
    CHECK (s.automations[0].points == mixedSong().automations[0].points); // (a clip's curve is not a lane: untouched)
    CHECK (t3.empty());                                                    // (inside: gone)
    CHECK (t4.size() == 1 && t4[0].start == 4 * bar && t4[0].length == 4 * bar); // (another track: untouched)
}

// Copy by drag (Ctrl+drag): the source stays, the copy holds the cut pieces with their kind, audio offset and automation
TEST (razor190y0_copy_by_drag_keeps_the_source)
{
    using namespace lynx;
    using namespace razor190y0;
    auto s = mixedSong();
    const auto r = range0to3();
    const auto copied = rangeedit::copyRangeTo (s, r, 12 * bar, 0);
    CHECK (copied.from == 16 * bar && copied.to == 20 * bar && copied.tracks == r.tracks);
    const auto t1 = on (s, 1), t2 = on (s, 2), t3 = on (s, 3);
    CHECK (t1.size() == 2 && t1[0].start == 2 * bar && t1[0].length == 8 * bar && t1[0].fadeIn == 1 * bar); // (the source)
    if (t1.size() == 2)
        CHECK (t1[1].kind == ClipKind::audio && t1[1].start == 16 * bar && t1[1].length == 4 * bar && t1[1].offset == 3 * bar
               && t1[1].fadeIn == 0 && t1[1].fadeOut == 0 && t1[1].uid == 0);
    CHECK (t2.size() == 2 && t2[1].kind == ClipKind::automation && t2[1].automation == 0 && t2[1].start == 16 * bar && t2[1].offset == 4 * bar);
    CHECK (t3.size() == 2 && t3[0].start == 5 * bar && t3[1].start == 17 * bar && t3[1].length == 1 * bar);
    const auto t0 = on (s, 0); // (the long clip stays whole, the copy of its bars 4-8 follows it at bar 16)
    CHECK (t0.size() == 2 && t0[0].start == 0 && t0[0].length == 16 * bar && t0[1].start == 16 * bar && t0[1].offset == 4 * bar);
    CHECK (on (s, 4).size() == 1);

    // a copy that lands over its own source: taken first, laid after (REAPER trims what lies behind the copy)
    auto o = mixedSong();
    rangeedit::copyRangeTo (o, r, 2 * bar, 0);
    const auto o3 = on (o, 3);
    CHECK (o3.size() == 2 && o3[0].start == 5 * bar && o3[1].start == 7 * bar);

    // a copy one track down: the clips move down, a lane stays out (a lane is its own track's parameter)
    auto d = mixedSong();
    const auto lower = rangeedit::copyRangeTo (d, rangeedit::fromCorners (4 * bar, 8 * bar, 1, 1), 0, 2);
    CHECK (lower.tracks == std::vector<int> ({ 3 }) && lower.laneAutomation == -1);
    const auto d3 = on (d, 3); // (track 3's own clip inside [4, 8) was cleared, the audio piece laid)
    CHECK (d3.size() == 1 && d3[0].kind == ClipKind::audio && d3[0].start == 4 * bar && d3[0].offset == 3 * bar);
    CHECK (on (d, 1).size() == 1 && on (d, 1)[0].length == 8 * bar); // (the source)

    // nothing to do
    auto n = mixedSong();
    CHECK (rangeedit::copyRangeTo (n, r, 0, 0) == r && n.playlist == mixedSong().playlist);
    CHECK (rangeedit::copyRangeTo (n, {}, 4 * bar, 0).empty() && n.playlist == mixedSong().playlist);
}

// Copy by drag on tracks with lanes: the lane's piece goes along in time (REAPER's envelopes in the media lane)
TEST (razor190y0_copy_by_drag_takes_the_lanes_along)
{
    using namespace lynx;
    using namespace razor190y0;
    Song s;
    s.patterns.resize (1);
    s.playlistTracks.resize (2);
    s.playlist.push_back (make (ClipKind::pattern, 0, 0, 16 * bar, 0));
    Automation a;
    a.name = "Lane";
    a.target = { AutomationTargetKind::mixerVolume, 1, 0, 0 };
    a.points = { { 0, 0.0f, 0.0f }, { 16 * bar, 1.0f, 0.0f } };
    s.automations.push_back (a);
    s.playlistTracks[0].lanes.push_back ({ 0, 0 });
    const auto r = rangeedit::fromCorners (4 * bar, 8 * bar, 0, 0);
    rangeedit::copyRangeTo (s, r, 8 * bar, 0);
    CHECK (std::abs (s.automations[0].valueAt (14.0 * bar) - 0.375f) < 1.0e-5f); // (bar 6's value, copied to bar 14)
    CHECK (std::abs (s.automations[0].valueAt (6.0 * bar) - 0.375f) < 1.0e-5f);  // (the source curve as it was)
    CHECK (std::abs (s.automations[0].valueAt (2.0 * bar) - 0.125f) < 1.0e-5f);
    const auto t0 = on (s, 0);
    // (the clip's bars 12-16 replaced by the copy of bars 4-8)
    CHECK (t0.size() == 2 && t0[0].start == 0 && t0[0].length == 12 * bar && t0[1].start == 12 * bar && t0[1].length == 4 * bar && t0[1].offset == 4 * bar);
}

// Move: audio and automation pieces go with the range; the clips are cut at its edges, the rest stays
TEST (razor190y0_move_carries_audio_and_automation_pieces)
{
    using namespace lynx;
    using namespace razor190y0;
    auto s = mixedSong();
    const auto moved = rangeedit::moveRange (s, range0to3(), 12 * bar, 0);
    CHECK (moved.from == 16 * bar && moved.to == 20 * bar);
    const auto t1 = on (s, 1), t2 = on (s, 2), t3 = on (s, 3);
    CHECK (t1.size() == 3 && t1[0].length == 2 * bar && t1[1].start == 8 * bar && t1[2].start == 16 * bar && t1[2].offset == 3 * bar
           && t1[2].kind == ClipKind::audio && t1[2].channel == 0);
    CHECK (t2.size() == 2 && t2[0].length == 4 * bar && t2[1].start == 16 * bar && t2[1].kind == ClipKind::automation && t2[1].offset == 4 * bar);
    CHECK (t3.size() == 1 && t3[0].start == 17 * bar);
    // moved down one track: the audio piece lands on track 2 over the automation clip's piece there
    auto d = mixedSong();
    const auto down = rangeedit::moveRange (d, rangeedit::fromCorners (4 * bar, 8 * bar, 1, 1), 0, 1);
    CHECK (down.tracks == std::vector<int> ({ 2 }));
    const auto d2 = on (d, 2);
    CHECK (d2.size() == 2 && d2[0].kind == ClipKind::automation && d2[0].length == 4 * bar && d2[1].kind == ClipKind::audio && d2[1].start == 4 * bar);
    CHECK (on (d, 1).size() == 2); // (the audio clip's outer pieces stay)
}

// Split at the edges, and Ctrl+C / Ctrl+V of a mixed range
TEST (razor190y0_split_and_paste_mixed_clips)
{
    using namespace lynx;
    using namespace razor190y0;
    auto s = mixedSong();
    CHECK (rangeedit::splitAtRange (s, range0to3()) == 5); // (pattern 2, audio 2, automation 1: it ends on the right edge)
    const auto t1 = on (s, 1);
    CHECK (t1.size() == 3 && t1[1].start == 4 * bar && t1[1].length == 4 * bar && t1[1].offset == 3 * bar && t1[1].kind == ClipKind::audio);
    CHECK (t1[0].fadeIn == 1 * bar && t1[2].fadeOut == 1 * bar);
    CHECK (on (s, 4).size() == 1 && on (s, 3).size() == 1);

    auto p = mixedSong();
    const auto copy = rangeedit::copyRange (p, range0to3());
    CHECK (copy.clips.size() == 4 && copy.trackCount == 4 && copy.length == 4 * bar);
    const auto count = [&copy] (ClipKind k) { return std::count_if (copy.clips.begin(), copy.clips.end(), [k] (const Clip& c) { return c.kind == k; }); };
    CHECK (count (ClipKind::pattern) == 2 && count (ClipKind::audio) == 1 && count (ClipKind::automation) == 1);
    int skipped = -1;
    const auto pasted = rangeedit::pasteRange (p, 24 * bar, 0, copy, &skipped);
    CHECK (skipped == 0 && pasted.from == 24 * bar && pasted.tracks == std::vector<int> ({ 0, 1, 2, 3 }));
    const auto p1 = on (p, 1);
    CHECK (p1.size() == 2 && p1[1].start == 24 * bar && p1[1].offset == 3 * bar && p1[1].kind == ClipKind::audio);
    const auto p3 = on (p, 3);
    CHECK (p3.size() == 2 && p3[1].start == 25 * bar); // (a clip inside keeps its place in the range)
    // a paste onto tracks without a pattern / channel / automation of that index lays nothing invalid
    auto bad = copy;
    bad.clips[0].pattern = 99;
    auto q = mixedSong();
    rangeedit::pasteRange (q, 24 * bar, 0, bad);
    CHECK (std::none_of (q.playlist.begin(), q.playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::pattern && c.pattern == 99; }));
}

// Where ranges and the Razor switch are offered: the Pattern layout only with its extra (FL's gestures otherwise), the
// Simple layout always, the Clip-launch layout's own plain drag (Live) without the switch
TEST (razor190y0_switches_per_layout)
{
    using namespace lynx::rangeedit;
    const auto extraBefore = patternLayoutOn();
    const auto razorBefore = razorSwitch();
    patternLayoutOn() = false;
    razorSwitch() = true;
    CHECK (! editsOn (Layout::pattern) && ! razorOffered (Layout::pattern) && ! razorDrawing (Layout::pattern));
    CHECK (editsOn (Layout::simple) && razorOffered (Layout::simple) && razorDrawing (Layout::simple));
    CHECK (editsOn (Layout::clipLaunch) && ! razorOffered (Layout::clipLaunch) && ! razorDrawing (Layout::clipLaunch));
    patternLayoutOn() = true;
    CHECK (editsOn (Layout::pattern) && razorOffered (Layout::pattern) && razorDrawing (Layout::pattern));
    razorSwitch() = false;
    CHECK (! razorDrawing (Layout::pattern) && ! razorDrawing (Layout::simple) && editsOn (Layout::simple));
    patternLayoutOn() = extraBefore;
    razorSwitch() = razorBefore;
}

// Every range command is one undo step with its own name: FL's Playlist wording in the Pattern layout, Live's in
// Clip-launch, LYNX's own in Simple
TEST (razor190y0_undo_steps_are_named)
{
    using namespace lynx;
    using undonames::Action;
    for (const auto a : { Action::rangeDelete, Action::rangeCut, Action::rangePaste, Action::rangeMove, Action::rangeCopy, Action::rangeDuplicate, Action::rangeSplit })
    {
        const auto n = undonames::names (a);
        CHECK (n.fl != nullptr && std::string (n.fl).rfind ("playlist ", 0) == 0 && std::string (n.fl).find ("range") != std::string::npos);
        CHECK (n.live != nullptr && n.lynx != nullptr);
        CHECK (undonames::inLayout (a, {}, layoutstyle::Style::simple, false).empty()); // (LYNX's own, translated by the UI)
    }
    CHECK (std::string (undonames::names (Action::rangeDelete).lynx) == "Delete range");
    CHECK (std::string (undonames::names (Action::rangeCopy).lynx) == "Copy range");
    CHECK (undonames::inLayout (Action::rangeMove, {}, layoutstyle::Style::pattern, true) == "Playlist move range");
    CHECK (undonames::inLayout (Action::rangeSplit, {}, layoutstyle::Style::clipLaunch, false) == "Split");
    CHECK (undonames::names (Action::clipMove).lynx == nullptr); // (the others keep describeChange's name)
}
