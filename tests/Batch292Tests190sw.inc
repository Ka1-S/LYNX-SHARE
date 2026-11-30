// Round 190sw (0.1.33): issue #292 the routing cables beside the Playlist (core/RoutingCables.h), issue #322 macOS's menu bar
// (core/MacMenuBar.h) and issue #289 the hardware outputs export's channels (core/HardwareOutput.h hardwareExportLayout). The
// view, the menu model and the export itself are checked in the app: --batch292test190sw (src/Batch292Check190sw.inc).
#include "core/HardwareOutput.h"
#include "core/MacMenuBar.h"
#include "core/RoutingCables.h"

namespace batch292_190sw
{
// 8 inserts: 1 Kick, 2 Snare -> 3 Drum bus (off the Master), 4 Lead vocal (sends 5 Reverb -6 dB, 6 Delay pre-fader, a
// sidechain link to 7 Bass), 8 sends into 4. Playlist: track 0 linked to 4 (audio), track 1 linked to 3, track 2 unassigned
// with a clip of a channel on 1, track 3 with clips of channels on 1 and 2.
inline lynx::Song song()
{
    using namespace lynx;
    Song s;
    s.mixer = Song::defaultMixer (8);
    s.mixer[1].sends = { { 3, 1.0f, false } };
    s.mixer[2].sends = { { 3, 1.0f, false } };
    s.mixer[1].toMaster = s.mixer[2].toMaster = false;
    s.mixer[4].sends = { { 5, 0.5f, false }, { 6, 0.25f, true }, { 7, 0.0f, false } };
    s.mixer[4].masterLevel = 0.8f;
    s.mixer[8].sends = { { 4, 1.0f, false } };
    s.playlistTracks.resize (6);
    s.playlistTracks[0].mode = PlaylistTrackMode::audio;
    s.playlistTracks[0].mixerTrack = 4;
    s.playlistTracks[1].mode = PlaylistTrackMode::audio;
    s.playlistTracks[1].mixerTrack = 3;
    ChannelDef kick, snare;
    kick.mixerTrack = 1;
    snare.mixerTrack = 2;
    s.channels = { kick, snare };
    s.patterns.resize (2);
    s.patterns[0].notes.push_back ({});
    s.patterns[0].notes.back().channel = 0;
    s.patterns[0].notes.back().length = ppq;
    s.patterns[1].notes = s.patterns[0].notes;
    s.patterns[1].notes.push_back (s.patterns[0].notes.front());
    s.patterns[1].notes.back().channel = 1;
    Clip a;
    a.kind = ClipKind::pattern;
    a.pattern = 0;
    a.track = 2;
    a.length = 4 * ppq;
    Clip b = a;
    b.pattern = 1;
    b.track = 3;
    s.playlist = { a, b };
    return s;
}
} // namespace batch292_190sw

TEST (issue292_190sw_a_linked_track_shows_its_inserts_routes)
{
    using namespace lynx::routecables;
    const auto s = batch292_190sw::song();
    const auto source = sourceOf (s, 0);
    CHECK (source.linked && source.inserts == std::vector<int> { 4 });
    const auto c = cablesOf (s, 0);
    // out: the Master, the sends in order (the level-0 one a sidechain, the pre-fader one marked), then in: insert 8
    CHECK (c.size() == 5);
    CHECK (c[0] == (Cable { Kind::master, 0, 0.8f, false }));
    CHECK (c[1] == (Cable { Kind::send, 5, 0.5f, false }));
    CHECK (c[2] == (Cable { Kind::send, 6, 0.25f, true }));
    CHECK (c[3] == (Cable { Kind::sidechain, 7, 0.0f, false }));
    CHECK (c[4].kind == Kind::receive && c[4].insert == 8 && ! c[4].outgoing());
    CHECK (c[3].outgoing() && c[0].outgoing());
}

TEST (issue292_190sw_a_bus_track_shows_what_comes_in)
{
    using namespace lynx::routecables;
    const auto s = batch292_190sw::song();
    const auto c = cablesOf (s, 1); // insert 3: the Master, and 1 and 2 coming in
    CHECK (c.size() == 3);
    CHECK (c[0].kind == Kind::master);
    CHECK (c[1].kind == Kind::receive && c[1].insert == 1);
    CHECK (c[2].kind == Kind::receive && c[2].insert == 2);
}

TEST (issue292_190sw_an_unassigned_track_stands_for_its_clips_insert)
{
    using namespace lynx::routecables;
    const auto s = batch292_190sw::song();
    // track 2 plays only the Kick (insert 1): insert 1's routes (to the bus, no Master)
    const auto one = sourceOf (s, 2);
    CHECK (! one.linked && one.inserts == std::vector<int> { 1 });
    const auto c = cablesOf (s, 2);
    CHECK (c.size() == 1 && c[0].kind == Kind::send && c[0].insert == 3);
    // track 3 plays inserts 1 and 2: a "plays" cable to each, nothing further
    const auto two = cablesOf (s, 3);
    CHECK (two.size() == 2 && two[0] == (Cable { Kind::plays, 1, 1.0f, false }) && two[1].insert == 2);
    // an empty track: no cable
    CHECK (cablesOf (s, 4).empty() && cablesOf (s, 99).empty() && cablesOf (s, -1).empty());
}

TEST (issue292_190sw_rows_lanes_and_the_signature)
{
    using namespace lynx::routecables;
    auto s = batch292_190sw::song();
    const auto any = [] (int) { return true; };
    CHECK (trackOfInsert (s, 4, any) == 0 && trackOfInsert (s, 3, any) == 1 && trackOfInsert (s, 5, any) == -1 && trackOfInsert (s, 0, any) == -1);
    CHECK (trackOfInsert (s, 4, [] (int t) { return t != 0; }) == -1);
    // the shortest cable nearest the headers
    CHECK ((lanes ({ 300, -20, 120 }) == std::vector<int> { 2, 0, 1 }));
    CHECK (lanes ({}).empty());
    const auto before = signature (s);
    CHECK (signature (s) == before);
    s.mixer[4].sends[0].level = 0.6f;
    CHECK (signature (s) != before);
    const auto moved = signature (s);
    s.playlist[0].track = 4;
    CHECK (signature (s) != moved);
    CHECK (! on); // (off by default)
}

TEST (issue322_190sw_the_menu_bar_mode_and_the_shortcut_split)
{
    using namespace lynx::macmenu;
    using lynx::modmap::Os;
    CHECK (mode() == Mode::systemBar); // (the default: macOS's menu bar)
    CHECK (systemBar (Mode::systemBar, Os::mac) && ! windowRow (Mode::systemBar, Os::mac));
    CHECK (systemBar (Mode::both, Os::mac) && windowRow (Mode::both, Os::mac));
    CHECK (! systemBar (Mode::window, Os::mac) && windowRow (Mode::window, Os::mac));
    for (const auto os : { Os::windows, Os::linuxOs })
        for (const auto m : { Mode::systemBar, Mode::both, Mode::window })
            CHECK (! systemBar (m, os) && windowRow (m, os));
    CHECK (clamp (0) == Mode::systemBar && clamp (1) == Mode::both && clamp (2) == Mode::window && clamp (7) == Mode::systemBar && clamp (-1) == Mode::systemBar);
    const auto a = split ("Save\t\xe2\x8c\x98S");
    CHECK (a.title == "Save" && a.shortcut == "\xe2\x8c\x98S");
    const auto b = split ("Undo  \t  Ctrl+Z");
    CHECK (b.title == "Undo" && b.shortcut == "Ctrl+Z");
    const auto c = split ("Pattern");
    CHECK (c.title == "Pattern" && c.shortcut.empty());
}

TEST (issue289_190sw_the_hardware_outputs_files_channels)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.mixer = Song::defaultMixer (6);
    // nothing targeted: the Master's pair
    auto l = hardwareExportLayout (s);
    CHECK (l.channels == 2 && l.masterFirst == 0 && l.masterMode == OutputMode::stereo);
    // a 5.1 bed: inserts 1..6 on outputs 1..6, mono
    for (int t = 1; t <= 6; ++t)
    {
        s.mixer[(std::size_t) t].outputChannel = t - 1;
        s.mixer[(std::size_t) t].outputMode = OutputMode::monoSum;
    }
    l = hardwareExportLayout (s);
    CHECK (l.channels == 6 && l.masterFirst == 0);
    // the Master on 7-8: 8 channels; the Master off: left out
    s.mixer[0].outputChannel = 6;
    l = hardwareExportLayout (s);
    CHECK (l.channels == 8 && l.masterFirst == 6);
    s.mixer[0].outputChannel = outputNone;
    l = hardwareExportLayout (s);
    CHECK (l.channels == 6 && l.masterFirst == -1);
    // a stereo target on 9-10, capped at 8 channels: the file stops at 8
    s.mixer[3].outputChannel = 8;
    s.mixer[3].outputMode = OutputMode::stereo;
    CHECK (hardwareExportLayout (s).channels == 10 && hardwareExportLayout (s, 8).channels == 8);
    CHECK (exportopts::channelCount (exportopts::Channels::hardwareOutputs) == 2);
}
