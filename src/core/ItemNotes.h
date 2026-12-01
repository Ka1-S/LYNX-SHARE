#pragma once

// The Notes window's texts (round 190tj, issue #358; LYNX extra, REAPER SWS's Notes window: "Project notes", "Track notes",
// "Item notes", marker notes). FL Studio has one text per project, Project info's Comments (.flp 0xC3; REA rounds 81 and
// 167g): no notes on Playlist tracks, Mixer inserts, markers or clips. So:
//
//   Project       Song::info.comments, the same text as Project info's Comments and the Lyrics panel: it goes to and
//                 comes from .flp as FL's Comments
//   Track         PlaylistTrack::notes            .lynx "playlistTrackNotes"  [[track, text]...]
//   Mixer insert  MixerTrack::notes               .lynx mixer track "notes"
//   Marker        Marker::notes (Playlist markers) .lynx arrangement "markerNotes" [[marker, text]...]
//   Clip          Clip::note → Song::clipNotes    .lynx "playlistClipNotes" [[clip, text]...] next to each clip list
//
// Every per-item text is saved apart from its item, so an older LYNX opens the items as before and skips the notes; the
// "Save a copy for 0.1.32" step drops them with one line (ProjectDowngrade). Nothing here plays: a note never reaches
// the audio thread.

#include "core/Song.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace lynx::itemnotes
{
enum class Kind : int { project, track, insert, marker, clip };
inline constexpr int kindCount = 5;

// What the window edits: the kind and the item's index (Playlist track, Mixer insert, marker of the current arrangement,
// clip of Song::playlist); −1 = none of that kind is selected. Project needs no index.
struct Target
{
    Kind kind = Kind::project;
    int index = -1;
    bool operator== (const Target&) const = default;
};

inline const char* kindId (Kind k) noexcept
{
    switch (k)
    {
        case Kind::track: return "track";
        case Kind::insert: return "insert";
        case Kind::marker: return "marker";
        case Kind::clip: return "clip";
        case Kind::project: break;
    }
    return "project";
}

inline Kind kindFromId (const std::string& id) noexcept
{
    for (int k = 0; k < kindCount; ++k)
        if (id == kindId ((Kind) k))
            return (Kind) k;
    return Kind::project;
}

// The marker the notes of a playhead at `tick` belong to: the last Playlist marker at or before it (SWS: the marker at
// the play / edit cursor). Time signature changes are not markers here. −1 = none.
inline int markerAt (const Song& song, std::int64_t tick)
{
    const auto& markers = song.markers();
    int found = -1;
    for (int i = 0; i < (int) markers.size(); ++i)
    {
        const auto& m = markers[(std::size_t) i];
        if (m.tick > tick)
            break;
        if (! m.isSignature())
            found = i;
    }
    return found;
}

inline bool valid (const Song& song, Target t) noexcept
{
    switch (t.kind)
    {
        case Kind::project: return true;
        case Kind::track: return t.index >= 0 && t.index < (int) song.playlistTracks.size();
        case Kind::insert: return t.index >= 0 && t.index < (int) song.mixer.size();
        case Kind::marker: return t.index >= 0 && t.index < (int) song.markers().size() && ! song.markers()[(std::size_t) t.index].isSignature();
        case Kind::clip: return t.index >= 0 && t.index < (int) song.playlist.size();
    }
    return false;
}

inline const std::string& clipNote (const Song& song, const Clip& c) noexcept
{
    static const std::string none;
    return c.note > 0 && c.note <= song.clipNotes.size() ? song.clipNotes[(std::size_t) c.note - 1] : none;
}

inline std::string get (const Song& song, Target t)
{
    if (! valid (song, t))
        return {};
    const auto i = (std::size_t) t.index;
    switch (t.kind)
    {
        case Kind::project: return song.info.comments;
        case Kind::track: return song.playlistTracks[i].notes;
        case Kind::insert: return song.mixer[i].notes;
        case Kind::marker: return song.markers()[i].notes;
        case Kind::clip: return clipNote (song, song.playlist[i]);
    }
    return {};
}

// How many clips (every clip list: the Playlist, the other arrangements, stored track versions, the clip grid) use entry
// `note` (1-based)
inline int uses (const Song& song, std::uint16_t note)
{
    int n = 0;
    song.forEachClipList ([&] (const auto& clips) {
        for (const auto& c : clips)
            n += c.note == note ? 1 : 0;
    });
    return n;
}

// Drops the entries no clip uses and numbers the rest again (in place of the order of first use)
inline void compact (Song& song)
{
    std::vector<std::uint16_t> remap (song.clipNotes.size() + 1, 0);
    std::vector<std::string> kept;
    const auto visit = [&] (std::vector<Clip>& clips) {
        for (auto& c : clips)
        {
            if (c.note == 0 || c.note > song.clipNotes.size() || song.clipNotes[(std::size_t) c.note - 1].empty())
            {
                c.note = 0;
                continue;
            }
            if (remap[c.note] == 0)
            {
                kept.push_back (song.clipNotes[(std::size_t) c.note - 1]);
                remap[c.note] = (std::uint16_t) kept.size();
            }
            c.note = remap[c.note];
        }
    };
    // (only lists that hold a note are written to: the undo history keeps sharing the others, core/CowVector.h)
    const auto anyNote = [] (const auto& clips) { return std::any_of (clips.begin(), clips.end(), [] (const Clip& c) { return c.note != 0; }); };
    if (anyNote (std::as_const (song.playlist)))
        visit (song.playlist.edit());
    for (std::size_t i = 0; i < song.arrangements.size(); ++i)
        if ((int) i != song.currentArrangement && anyNote (song.arrangements[i].clips.vec()))
            visit (song.arrangements[i].clips.edit());
    if (song.clipGrid)
        visit (song.clipGrid->clips);
    for (auto& t : song.playlistTracks)
        for (std::size_t v = 0; v < t.versions.size(); ++v)
            if ((int) v != t.activeVersion)
                visit (t.versions[v].clips);
    song.clipNotes = std::move (kept);
}

// Sets clip `index`'s text: an entry only this clip uses is changed in place; a shared one (a copy of the clip) gives the
// clip its own; an empty text takes the clip's note away
inline void setClipNote (Song& song, int index, const std::string& text)
{
    if (index < 0 || index >= (int) song.playlist.size())
        return;
    const auto current = std::as_const (song.playlist)[(std::size_t) index].note;
    const auto own = current > 0 && current <= song.clipNotes.size() && uses (song, current) == 1;
    if (text.empty())
    {
        song.playlist[(std::size_t) index].note = 0;
        if (own)
            song.clipNotes[(std::size_t) current - 1].clear();
        return;
    }
    if (own)
    {
        song.clipNotes[(std::size_t) current - 1] = text;
        return;
    }
    if (song.clipNotes.size() >= 0xffff)
        compact (song);
    if (song.clipNotes.size() >= 0xffff)
        return; // (65535 different clip notes in use: no room for one more)
    song.clipNotes.push_back (text);
    song.playlist[(std::size_t) index].note = (std::uint16_t) song.clipNotes.size();
}

inline void set (Song& song, Target t, const std::string& text)
{
    if (! valid (song, t))
        return;
    const auto i = (std::size_t) t.index;
    switch (t.kind)
    {
        case Kind::project: song.info.comments = text; break;
        case Kind::track: song.playlistTracks[i].notes = text; break;
        case Kind::insert: song.mixer[i].notes = text; break;
        case Kind::marker: song.markers()[i].notes = text; break;
        case Kind::clip: setClipNote (song, t.index, text); break;
    }
}

// Whether the project holds a per-item note (track, insert, marker or clip; the project notes are FL's Comments)
inline bool anyItemNote (const Song& song)
{
    const auto clipHas = [&song] (const auto& clips) {
        return std::any_of (clips.begin(), clips.end(), [&song] (const Clip& c) { return ! clipNote (song, c).empty(); });
    };
    bool clips = false;
    song.forEachClipList ([&] (const auto& list) { clips = clips || clipHas (list); });
    const auto& mixer = song.mixer.vec();
    return clips || std::any_of (song.playlistTracks.begin(), song.playlistTracks.end(), [] (const PlaylistTrack& t) { return ! t.notes.empty(); })
           || std::any_of (mixer.begin(), mixer.end(), [] (const MixerTrack& t) { return ! t.notes.empty(); })
           || std::any_of (song.arrangements.begin(), song.arrangements.end(), [] (const Arrangement& a) {
                  return std::any_of (a.markers.begin(), a.markers.end(), [] (const Marker& m) { return ! m.notes.empty(); });
              });
}

// A clip copied into another song (cross-project paste, track import): its note's text goes along as an entry of `to`.
// `map` (from's 1-based entry → to's) is shared by one paste so copies keep sharing their text.
template <typename Map>
std::uint16_t carry (const Song& from, Song& to, std::uint16_t note, Map& map)
{
    if (note == 0 || note > from.clipNotes.size() || from.clipNotes[(std::size_t) note - 1].empty())
        return 0;
    if (auto it = map.find (note); it != map.end())
        return it->second;
    if (to.clipNotes.size() >= 0xffff)
        return 0;
    to.clipNotes.push_back (from.clipNotes[(std::size_t) note - 1]);
    return map[note] = (std::uint16_t) to.clipNotes.size();
}
} // namespace lynx::itemnotes
