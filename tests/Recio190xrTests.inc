// Round 190xr (0.1.35 batch B10): recording, I/O and collaboration small features. Included at the end of tests.cpp
// (after Comp177Tests.inc: comp177::onTrack).
//
// - FL's Mixer › Disk recording › "Auto name playlist tracks" / "Group loop recorded takes" (REA FUN_0126e690 sets the
//   take's flags, FUN_012aac70 applies them when a later loop pass starts, FUN_012e60f0 copies name + colour)

#include "core/FlTrackMenus.h"
#include "core/TakeRecording.h"
#include "core/DeviceLoss.h"

namespace recio190xr
{
inline lynx::Song songForTakes()
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.mode = PlayMode::song;
    song.bpm = 120.0;
    song.playlist.clear();
    while (song.mixer.size() < 4)
        song.mixer.emplace_back();
    song.mixer[2].name = "Vox";
    return song;
}
} // namespace recio190xr

TEST (recio190xr_loop_takes_group_and_name_as_fl_by_default)
{
    using namespace lynx;
    auto song = recio190xr::songForTakes();
    song.playlistTracks.resize (3);
    song.playlistTracks[0].name = "REC";
    song.playlistTracks[0].colour = 0xFF336699u;
    song.playlistTracks[1].name = "Old name"; // FL's FUN_012e60f0 writes the first pass's name over it
    const auto parts = takes::loopPasses (takes::place (1000.0, 2900.0, 0.04, 0), 1000, 2000);
    CHECK (parts.size() == 3);
    takes::TakeOptions o; // FL 2026's defaults: both on
    CHECK (o.groupPasses && o.namePasses);
    takes::placeTakeClips (song, { { "/rec/a.wav", "a", 2 } }, parts, o);
    CHECK (! song.playlistTracks[0].grouped && song.playlistTracks[1].grouped && song.playlistTracks[2].grouped);
    for (int t = 1; t < 3; ++t)
        CHECK (song.playlistTracks[(std::size_t) t].name == "REC" && song.playlistTracks[(std::size_t) t].colour == 0xFF336699u);
    // the first pass's track keeps what it was
    CHECK (song.playlistTracks[0].name == "REC" && song.playlistTracks[0].colour == 0xFF336699u);
}

TEST (recio190xr_loop_takes_without_group_or_name)
{
    using namespace lynx;
    const auto parts = takes::loopPasses (takes::place (1000.0, 2900.0, 0.04, 0), 1000, 2000);
    // "Group loop recorded takes" off: one track per pass as before, none grouped; names still copied
    {
        auto song = recio190xr::songForTakes();
        song.playlistTracks.resize (1);
        song.playlistTracks[0].name = "REC";
        takes::TakeOptions o;
        o.groupPasses = false;
        takes::placeTakeClips (song, { { "/rec/a.wav", "a", 2 } }, parts, o);
        CHECK (song.playlist.size() == 3);
        for (int t = 0; t < 3; ++t)
            CHECK (comp177::onTrack (song, t).size() == 1 && ! song.playlistTracks[(std::size_t) t].grouped);
        CHECK (song.playlistTracks[1].name == "REC" && song.playlistTracks[2].name == "REC");
    }
    // "Auto name playlist tracks" off: grouped, every track keeps its own name and colour
    {
        auto song = recio190xr::songForTakes();
        song.playlistTracks.resize (3);
        song.playlistTracks[0].name = "REC";
        song.playlistTracks[0].colour = 0xFF336699u;
        song.playlistTracks[2].name = "Kept";
        takes::TakeOptions o;
        o.namePasses = false;
        takes::placeTakeClips (song, { { "/rec/a.wav", "a", 2 } }, parts, o);
        CHECK (song.playlistTracks[1].grouped && song.playlistTracks[2].grouped);
        CHECK (song.playlistTracks[1].name.empty() && song.playlistTracks[1].colour == 0u && song.playlistTracks[2].name == "Kept");
    }
    // a first track without a name: the later passes get that empty name ("Track N"), as FL's copy does
    {
        auto song = recio190xr::songForTakes();
        song.playlistTracks.resize (2);
        song.playlistTracks[1].name = "Named";
        takes::placeTakeClips (song, { { "/rec/a.wav", "a", 2 } }, parts);
        CHECK (song.playlistTracks[1].name.empty());
    }
}

TEST (recio190xr_disk_recording_menu_lists_what_fl_2026_shows)
{
    using namespace lynx;
    const auto shown = fltrackmenus::diskRecordingOptionsShown();
    CHECK (shown == std::vector<std::string> ({ "Auto-unarm", "Auto-create audio clip", "Latency compensation", "Auto name playlist tracks",
                                                "Group loop recorded takes" }));
    // every shown one is in FL's form order
    const auto all = fltrackmenus::diskRecordingOptions();
    std::size_t at = 0;
    for (const auto& s : shown)
    {
        while (at < all.size() && all[at] != s)
            ++at;
        CHECK (at < all.size());
    }
    // (the engine's defaults, FL 2026's globals auto name 1 / group 1, are checked by --selftest: AudioEngine is not in
    // the test binary)
}

// FL's step edit keys (manual "Step edit"): Number pad * skips forward (a rest), / steps back, * with a key held makes
// the held note longer; the sustain pedal skips like *
TEST (recio190xr_step_edit_skip_back_and_longer_notes)
{
    using namespace lynx;
    Pattern pat;
    stepedit::Writer w;
    const std::int64_t step = 24;
    w.reset (0);
    // a note, released: the position moves on a step
    w.play ({ 0, 60, 0.8f, true }, pat, step);
    CHECK (w.play ({ 0, 60, 0.8f, false }, pat, step) && w.getPosition() == step);
    // skip with nothing held: a rest, the pattern is untouched
    CHECK (! w.skip (pat, step) && w.getPosition() == 2 * step && pat.notes.size() == 1);
    // a note held through two skips is three steps long; its release moves on past its end
    w.play ({ 0, 64, 0.8f, true }, pat, step);
    CHECK (w.skip (pat, step) && w.skip (pat, step));
    CHECK (pat.notes.size() == 2 && pat.notes[1].key == 64 && pat.notes[1].start == 2 * step && pat.notes[1].length == 3 * step);
    CHECK (w.play ({ 0, 64, 0.8f, false }, pat, step) && w.getPosition() == 5 * step);
    // a chord held while skipping: every held note grows, the first note does not
    w.play ({ 0, 67, 0.8f, true }, pat, step);
    w.play ({ 0, 71, 0.8f, true }, pat, step);
    w.skip (pat, step);
    for (const auto& n : pat.notes)
        if (n.key == 67 || n.key == 71)
            CHECK (n.start == 5 * step && n.length == 2 * step);
    CHECK (pat.notes[0].length == step);
    w.play ({ 0, 67, 0.8f, false }, pat, step);
    CHECK (w.play ({ 0, 71, 0.8f, false }, pat, step) && w.getPosition() == 7 * step);
    // back: one step, then a note there replaces the same key ("Replace an existing note or fill a missed step")
    CHECK (w.back (step) && w.getPosition() == 6 * step);
    const auto count = pat.notes.size();
    w.play ({ 0, 72, 0.8f, true }, pat, step);
    w.play ({ 0, 72, 0.8f, false }, pat, step);
    CHECK (pat.notes.size() == count + 1 && w.getPosition() == 7 * step);
    // back stops at the start
    w.reset (step / 2);
    CHECK (w.back (step) && w.getPosition() == 0 && ! w.back (step));
    // a key held before step edit started does not grow when skipped (it was never written)
    w.reset (0);
    Pattern empty;
    CHECK (! w.skip (empty, step) && empty.notes.empty() && w.getPosition() == step);
    // the sustain pedal's queue entry is a skip, not a note
    const stepedit::Played pedal { -1, 0, 0.0f, true, true };
    CHECK (pedal.skip && pedal.channel < 0);
}

TEST (recio190xr_step_edit_keys_are_fl_numpad_keys)
{
    using namespace lynx;
    const keys::KeyMap m;
    const auto has = [&m] (const char* id, keys::Chord c) {
        const auto& list = m.chordsFor (id);
        return std::find (list.begin(), list.end(), c) != list.end();
    };
    CHECK (has ("record.stepSkip", { keys::numpadMultiply }) && has ("record.stepBack", { keys::numpadDivide }));
    // Alt+* / Alt+/ stay the marker jumps
    CHECK (has ("transport.nextMarker", { keys::numpadMultiply, keys::alt }) && has ("transport.previousMarker", { keys::numpadDivide, keys::alt }));
    CHECK (m.conflicts().empty());
}

// row 633: PipeWire opened with no session manager never calls back; told once per opening, after 1.5 s without a block
TEST (recio190xr_silent_device_is_told_once_per_opening)
{
    using namespace lynx::deviceloss;
    SilenceWatch w;
    const Device pw { "PipeWire", "Built-in Audio" };
    CHECK (! w.update (pw, true, 0.0, 1000.0));  // opened
    CHECK (! w.update (pw, true, 0.0, 2000.0));  // 1 s: still waiting
    CHECK (w.update (pw, true, 0.0, 2600.0));    // 1.6 s without a block: say so
    CHECK (! w.update (pw, true, 0.0, 9000.0));  // once
    CHECK (! w.update (pw, false, 0.0, 9500.0)); // stopped (Settings › Audio), then started again: a new opening
    CHECK (! w.update (pw, true, 0.0, 10000.0));
    CHECK (w.update (pw, true, 0.0, 11600.0));
    SilenceWatch running;
    CHECK (! running.update (pw, true, 500.0, 1000.0));
    CHECK (! running.update (pw, true, 1010.0, 1500.0)); // a block came: nothing to say, ever, for this opening
    CHECK (! running.update (pw, true, 1010.0, 9000.0));
    const Device other { "ALSA", "hw:1" };
    CHECK (! running.update (other, true, 1010.0, 9000.0)); // another device: a new opening
    CHECK (running.update (other, true, 1010.0, 10600.0));
    CHECK (! running.update ({}, true, 0.0, 20000.0)); // none open
}
