#pragma once

// Issue #292 (yannikthegenius, round 190sw): routing cables beside the Playlist's tracks, a LYNX extra (off by default).
//
// FL Studio draws routing cables only in its Mixer (the selected track's routes under the strips). REAPER's "Graphical
// Sends" script (the issue's link) draws them in a gutter left of the track headers: the selected track's sends,
// receives and its master / parent send as cables between sockets, one per track, with an arrow into the destination.
// LYNX does the same for the selected Playlist track (ui/RoutingCablesView.h):
//  - the track stands for its mixer insert: the insert it is linked to (audio and instrument tracks), else the one insert
//    its clips play through (FL's unassigned tracks: each clip plays through its channels' inserts). Clips heard through
//    several inserts: one "plays" cable to each, nothing further;
//  - from that insert: its route to the Master, its sends (pre-fader ones too), its sidechain links (a level-0 send:
//    FL's "Sidechain to this track"); into it: the inserts that send to it and the sidechain links it takes;
//  - each other end is a row that shows that insert: a Playlist track linked to it, or a Master / return row at the bottom
//    of the Playlist (#294); an insert with no row is a small numbered tag at the gutter's foot.
// Off by default (the owner's brief for #292, 2026-11-29): the gutter takes 40 px of the Playlist's width. Off, nothing
// is laid out or painted. View only: no file, gesture or sound changes.
//
// No JUCE: tests in tests/Batch292Tests190sw.inc.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/PlaylistOps.h"
#include "core/Song.h"

namespace lynx::routecables
{
// Settings › LYNX extras "Routing cables beside the Playlist tracks (LYNX)" (ui-options.txt routingCables), also in the
// Playlist menu › View
inline bool on = false;
inline constexpr int gutterWidth = 40; // px at 100 %

enum class Kind : std::uint8_t
{
    master,      // the insert's route to the Master (or the track's clips heard on the Master directly)
    send,        // a send to another insert (level > 0)
    sidechain,   // a sidechain link to another insert (a level-0 send: that insert's compressors listen)
    receive,     // another insert sends into this one
    sidechainIn, // another insert's sidechain link into this one
    plays        // the track's clips play through that insert (a track heard through several inserts)
};

struct Cable
{
    Kind kind = Kind::send;
    int insert = 0;      // the other end (0 = the Master)
    float level = 1.0f;  // linear gain of the route (sends, receives, the Master route); 0 for sidechain links
    bool pre = false;    // a pre-fader send (MixerSend::pre)

    bool outgoing() const noexcept { return kind == Kind::master || kind == Kind::send || kind == Kind::sidechain || kind == Kind::plays; }
    bool operator== (const Cable&) const = default;
};

// What a Playlist track stands for: its linked insert, else the inserts its clips play through (0 = the Master).
struct Source
{
    std::vector<int> inserts;
    bool linked = false;
};

inline bool validInsert (const Song& song, int insert) noexcept { return insert > 0 && insert < (int) song.mixer.size(); }

inline Source sourceOf (const Song& song, int track)
{
    Source s;
    if (track < 0 || track >= (int) song.playlistTracks.size())
        return s;
    if (const auto linked = autolink::linkedInsertOf (song, track); linked >= 0 && linked < (int) song.mixer.size())
    {
        s.inserts = { linked };
        s.linked = true;
        return s;
    }
    const auto r = trackmodes::routeSummary (song, track);
    for (const auto i : r.inserts)
        if (i == 0 || validInsert (song, i))
            s.inserts.push_back (i);
    return s;
}

// The cables of insert `insert` (> 0): out first (the Master, then the sends in the insert's order), then in (ascending).
inline std::vector<Cable> cablesOfInsert (const Song& song, int insert)
{
    std::vector<Cable> out;
    if (! validInsert (song, insert))
        return out;
    const auto& m = song.mixer[(std::size_t) insert];
    if (m.toMaster)
        out.push_back ({ Kind::master, 0, m.masterLevel, false });
    for (const auto& s : m.sends)
        if (validInsert (song, s.target) && s.target != insert)
            out.push_back ({ s.level > 0.0f ? Kind::send : Kind::sidechain, s.target, s.level, s.pre });
    for (int x = 1; x < (int) song.mixer.size(); ++x)
        if (x != insert)
            for (const auto& s : song.mixer[(std::size_t) x].sends)
                if (s.target == insert)
                    out.push_back ({ s.level > 0.0f ? Kind::receive : Kind::sidechainIn, x, s.level, s.pre });
    return out;
}

// The cables of Playlist track `track` (see above).
inline std::vector<Cable> cablesOf (const Song& song, int track)
{
    const auto s = sourceOf (song, track);
    if (s.inserts.size() == 1)
    {
        if (s.inserts.front() == 0)
            return { Cable { Kind::master, 0, 1.0f, false } };
        return cablesOfInsert (song, s.inserts.front());
    }
    std::vector<Cable> out;
    for (const auto i : s.inserts)
        out.push_back ({ i == 0 ? Kind::master : Kind::plays, i, 1.0f, false });
    return out;
}

// The first Playlist track linked to insert `insert` (-1: none). `usable` (optional) says which tracks may stand for it
// (the ones the Playlist shows).
template <typename Usable>
int trackOfInsert (const Song& song, int insert, Usable&& usable)
{
    if (! validInsert (song, insert))
        return -1;
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        if (autolink::linkedInsertOf (song, t) == insert && usable (t))
            return t;
    return -1;
}

// Lanes (the vertical runs in the gutter): cable k of `spans` (its vertical length in px) gets lane result[k], 0 nearest
// the headers. Shorter cables run nearer the headers, so the longer ones go around them, as REAPER's script nests them.
inline std::vector<int> lanes (const std::vector<int>& spans)
{
    std::vector<int> order (spans.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = (int) i;
    std::stable_sort (order.begin(), order.end(), [&spans] (int a, int b) {
        const auto sa = spans[(std::size_t) a] < 0 ? -spans[(std::size_t) a] : spans[(std::size_t) a];
        const auto sb = spans[(std::size_t) b] < 0 ? -spans[(std::size_t) b] : spans[(std::size_t) b];
        return sa < sb;
    });
    std::vector<int> lane (spans.size(), 0);
    for (std::size_t k = 0; k < order.size(); ++k)
        lane[(std::size_t) order[k]] = (int) k;
    return lane;
}

// A hash of everything the cables are drawn from (the routes, the links, the channels' inserts): the view repaints when it
// changes.
inline std::uint64_t signature (const Song& song)
{
    std::uint64_t h = 1469598103934665603ull;
    const auto mix = [&h] (std::uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    mix (song.mixer.size());
    for (const auto& m : song.mixer)
    {
        mix (m.toMaster ? 1u : 2u);
        mix ((std::uint64_t) (m.masterLevel * 10000.0f));
        mix (m.sends.size());
        for (const auto& s : m.sends)
        {
            mix ((std::uint64_t) s.target);
            mix ((std::uint64_t) (s.level * 10000.0f));
            mix (s.pre ? 3u : 4u);
        }
        mix (m.colour);
        mix (std::hash<std::string>() (m.name));
    }
    mix (song.playlistTracks.size());
    for (const auto& t : song.playlistTracks)
    {
        mix ((std::uint64_t) t.mode);
        mix ((std::uint64_t) (t.mixerTrack + 1));
        mix ((std::uint64_t) (t.channel + 1));
    }
    for (const auto& c : song.channels)
        mix ((std::uint64_t) (c.mixerTrack + 1));
    mix (song.playlist.size()); // (an unassigned track's clips decide its inserts)
    for (const auto& c : song.playlist)
        mix ((std::uint64_t) (c.track * 131071 + c.pattern * 31 + c.channel + 7));
    return h;
}
} // namespace lynx::routecables
