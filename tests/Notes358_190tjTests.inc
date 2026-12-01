// Round 190tj (issue #358): the Notes window's texts (core/ItemNotes.h). The window, the .lynx round trip and the copy for
// 0.1.32 are checked in the app (src/Notes190tjCheck.inc, --notes190tjtest and --selftest "notes190tj").

#include <cstddef>
#include <map>
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "core/ItemNotes.h"

namespace
{
lynx::Song notes190tjSong()
{
    using namespace lynx;
    auto song = Song::makeDefault();
    const auto bar = song.meter().bar();
    song.playlistTracks.resize (4);
    song.playlistTracks[1].name = "Bass";
    for (int i = 0; i < 3; ++i)
    {
        Clip c;
        c.kind = ClipKind::pattern;
        c.pattern = 0;
        c.track = i;
        c.start = i * bar;
        c.length = bar;
        song.playlist.push_back (c);
    }
    Marker verse;
    verse.tick = 0;
    verse.name = "Verse";
    song.addMarker (verse);
    Marker sig;
    sig.tick = 2 * bar;
    sig.numerator = 3;
    sig.denominator = 4;
    song.addMarker (sig);
    Marker chorus;
    chorus.tick = 4 * bar;
    chorus.name = "Chorus";
    song.addMarker (chorus);
    return song;
}
} // namespace

// Clip stays its size (the note index sits in the padding after `kind`)
TEST (notes190tj_clip_keeps_its_size)
{
    CHECK (sizeof (lynx::Clip) == 144);
    CHECK (offsetof (lynx::Clip, note) == 38);
}

TEST (notes190tj_get_set_every_kind)
{
    using namespace lynx;
    using itemnotes::Kind;
    auto song = notes190tjSong();
    itemnotes::set (song, { Kind::project, 0 }, "Mix at -14 LUFS");
    itemnotes::set (song, { Kind::track, 1 }, "Keep the sub mono");
    itemnotes::set (song, { Kind::insert, 2 }, "Sidechain from the kick");
    itemnotes::set (song, { Kind::marker, 0 }, "Verse: half the drums");
    itemnotes::set (song, { Kind::clip, 2 }, "Try a fill here");
    CHECK (song.info.comments == "Mix at -14 LUFS"); // (the project notes ARE FL's Comments)
    CHECK (itemnotes::get (song, { Kind::project, 0 }) == "Mix at -14 LUFS");
    CHECK (song.playlistTracks[1].notes == "Keep the sub mono");
    CHECK (song.mixer[2].notes == "Sidechain from the kick");
    CHECK (song.markers()[0].notes == "Verse: half the drums");
    CHECK (itemnotes::clipNote (song, song.playlist[2]) == "Try a fill here");
    CHECK (itemnotes::get (song, { Kind::clip, 2 }) == "Try a fill here");
    CHECK (itemnotes::get (song, { Kind::clip, 1 }).empty());
    CHECK (itemnotes::anyItemNote (song));
    // nothing for an item that is not there (and nothing written)
    itemnotes::set (song, { Kind::track, 900 }, "x");
    itemnotes::set (song, { Kind::clip, -1 }, "x");
    CHECK (itemnotes::get (song, { Kind::insert, 9999 }).empty());
    CHECK (! itemnotes::valid (song, { Kind::marker, 1 })); // (a time signature change is not a marker here)
    CHECK (itemnotes::kindFromId (itemnotes::kindId (Kind::insert)) == Kind::insert);
    CHECK (itemnotes::kindFromId ("nonsense") == Kind::project);
}

// SWS's rule: the marker at or before the play cursor; time signature changes are skipped
TEST (notes190tj_marker_at_the_playhead)
{
    using namespace lynx;
    auto song = notes190tjSong();
    const auto bar = song.meter().bar();
    CHECK (itemnotes::markerAt (song, 0) == 0);
    CHECK (itemnotes::markerAt (song, 3 * bar) == 0); // (bar 3 is the 3/4 change: still the Verse)
    CHECK (itemnotes::markerAt (song, 4 * bar) == 2);
    CHECK (itemnotes::markerAt (song, 400 * bar) == 2);
    Song empty = Song::makeDefault();
    CHECK (itemnotes::markerAt (empty, 100) == -1);
}

// A copy of a clip shares the text until one of them is edited; an empty text takes the note away; compact drops what no
// clip uses
TEST (notes190tj_clip_copies_share_until_edited)
{
    using namespace lynx;
    auto song = notes190tjSong();
    itemnotes::setClipNote (song, 0, "Original");
    auto copy = std::as_const (song.playlist)[0];
    copy.start += 8 * song.meter().bar();
    song.playlist.push_back (copy);
    const int c = (int) song.playlist.size() - 1;
    CHECK (itemnotes::uses (song, song.playlist[0].note) == 2);
    CHECK (itemnotes::clipNote (song, song.playlist[(std::size_t) c]) == "Original");
    itemnotes::setClipNote (song, c, "The copy's own");
    CHECK (itemnotes::clipNote (song, song.playlist[0]) == "Original");
    CHECK (itemnotes::clipNote (song, song.playlist[(std::size_t) c]) == "The copy's own");
    CHECK (song.playlist[0].note != song.playlist[(std::size_t) c].note);
    // an edit of a note only one clip uses changes it in place
    const auto entries = song.clipNotes.size();
    itemnotes::setClipNote (song, 0, "Original, edited");
    CHECK (song.clipNotes.size() == entries);
    CHECK (itemnotes::clipNote (song, song.playlist[0]) == "Original, edited");
    itemnotes::setClipNote (song, 0, "");
    CHECK (song.playlist[0].note == 0);
    itemnotes::compact (song);
    CHECK (song.clipNotes.size() == 1);
    CHECK (itemnotes::clipNote (song, song.playlist[(std::size_t) c]) == "The copy's own");
    CHECK (! itemnotes::clipNote (song, song.playlist[1]).size());
}

// A paste into another project carries the text (copies keep sharing one entry there)
TEST (notes190tj_cross_project_paste_carries_clip_notes)
{
    using namespace lynx;
    auto from = notes190tjSong();
    itemnotes::setClipNote (from, 1, "Carried along");
    auto to = Song::makeDefault();
    to.clipNotes.push_back ("Already here");
    std::map<std::uint16_t, std::uint16_t> map;
    const auto a = itemnotes::carry (from, to, from.playlist[1].note, map);
    const auto b = itemnotes::carry (from, to, from.playlist[1].note, map);
    CHECK (a == 2 && b == 2 && to.clipNotes.size() == 2 && to.clipNotes[1] == "Carried along");
    CHECK (itemnotes::carry (from, to, 0, map) == 0);
    CHECK (itemnotes::carry (from, to, 77, map) == 0);
}

// .flp keeps the project notes as FL's Comments both ways (0xC3, CR line breaks); the per-item notes have no FL place
TEST (notes190tj_flp_keeps_project_notes_as_comments)
{
    using namespace lynx;
    auto song = notes190tjSong();
    itemnotes::set (song, { itemnotes::Kind::project, 0 }, "First line\nSecond line");
    itemnotes::set (song, { itemnotes::Kind::track, 1 }, "Track note (LYNX only)");
    flpexport::Options options;
    flpexport::Report report;
    const auto project = flp::parseProject (flpexport::exportFlp (song, options, report));
    CHECK (project.comments == "First line\rSecond line"); // (FL's own line breaks)
    const auto back = importFlp (project);
    CHECK (back.info.comments == "First line\nSecond line");
    CHECK (! itemnotes::anyItemNote (back));
}
