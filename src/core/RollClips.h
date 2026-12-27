#pragma once

// Round 192c (Discussion 534, LYNX extra): the Playlist's automation clips in the Piano roll's lane. Which place of the pattern in
// the Playlist the lane shows, which automation clips play over it, and where each stands on the pattern's timeline. The
// curves stay the Playlist's: the same points, the same value (Automation::playAt) at the same song tick. Pure, no JUCE.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx::rollclips
{
// One pass of a pattern clip: pattern tick t is heard at song tick origin + t, for t in [from, to)
struct Place
{
    int clip = -1; // the pattern clip (Song::playlist); -1: the pattern has none
    std::int64_t origin = 0, from = 0, to = 0;
    bool atPosition = false; // the song position is in that clip (else it is the pattern's earliest)
    bool operator== (const Place&) const = default;
    bool valid() const noexcept { return clip >= 0 && to > from; }
};

// The ruler's rule (transportedit::patternSeekTarget): the clip the song position is in, the upper track first; else the
// pattern's earliest. Of a clip that loops its pattern, the pass the position is in, else the first.
inline Place placeOf (const Song& song, int pattern, double transportTick)
{
    Place out;
    if (pattern < 0 || pattern >= (int) song.patterns.size())
        return out;
    const auto inSong = transportTick >= 0.0 ? std::fmod (transportTick, (double) std::max<std::int64_t> (1, song.songLength())) : -1.0;
    int at = -1, earliest = -1;
    for (int i = 0; i < (int) song.playlist.size(); ++i)
    {
        const auto& c = song.playlist[(std::size_t) i];
        if (c.kind != ClipKind::pattern || c.pattern != pattern || c.length <= 0)
            continue;
        if (inSong >= (double) c.start && inSong < (double) c.end() && (at < 0 || c.track < song.playlist[(std::size_t) at].track))
            at = i;
        if (earliest < 0 || c.start < song.playlist[(std::size_t) earliest].start
            || (c.start == song.playlist[(std::size_t) earliest].start && c.track < song.playlist[(std::size_t) earliest].track))
            earliest = i;
    }
    out.clip = at >= 0 ? at : earliest;
    out.atPosition = at >= 0;
    if (out.clip < 0)
        return out;
    const auto& c = song.playlist[(std::size_t) out.clip];
    const auto passes = clipPasses (c, song.patterns[(std::size_t) pattern].effectiveLength (song.meter()));
    auto pass = passes.loops ? passes.first : 0;
    if (passes.loops && at >= 0)
        pass = std::clamp ((std::int64_t) std::floor ((inSong - (double) c.start + (double) c.offset) / (double) passes.length), passes.first, passes.last);
    const auto skipped = passes.loops ? pass * passes.length : 0;
    out.origin = c.start - c.offset + skipped;
    out.from = std::max<std::int64_t> (0, c.offset - skipped);
    out.to = c.offset + c.length - skipped;
    if (passes.loops)
        out.to = std::min (out.to, passes.length);
    return out;
}

// Where an automation's curve comes from in [from, to) (song ticks): the clip that plays there
struct Piece
{
    int clip = -1;
    std::int64_t from = 0, to = 0;
    bool endHeard = true; // false: on its last tick another automation's clip decides already
    bool operator== (const Piece&) const = default;
};

struct Lane
{
    int automation = -1;
    std::uint64_t uid = 0;
    std::string name;
    std::vector<Piece> pieces; // in order, none over another
    std::vector<Piece> covered; // where one of its clips lies, but another automation of the same control decides
    AutomationTarget target;
    int track = -1;          // its first clip over the place, in the Playlist's order (lanesAt; -1: none there)
    std::int64_t start = 0;  // that clip's start
};

// zoneEnd: Song::performanceZoneEnd() (a clip before it plays only when it is launched)
inline bool plays (const Song& song, const Clip& c, std::int64_t zoneEnd) noexcept
{
    return c.kind == ClipKind::automation && c.automation >= 0 && c.automation < (int) song.automations.size() && c.length > 0 && ! c.muted
           && ! song.isTrackMuted (c.track) && c.start >= zoneEnd;
}

// an automation lane of a Playlist track draws it: its clips are silent. As in the engine, a lane without points or on a muted
// track draws nothing, and the clips play
inline bool ownsALane (const Song& song, int automation) noexcept
{
    if (automation < 0 || automation >= (int) song.automations.size() || song.automations[(std::size_t) automation].points.empty())
        return false;
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        if (const auto& lanes = song.playlistTracks[(std::size_t) t].lanes;
            std::any_of (lanes.begin(), lanes.end(), [automation] (const auto& l) { return l.automation == automation; }) && ! song.isTrackMuted (t))
            return true;
    return false;
}

// The automations whose clips decide `automation`'s control together (issue #97: the clip that started last), `automation` among
// them, as RackState::build groups them: by the target or a link to it. One with links of its own has several controls and stays alone.
inline std::vector<int> sharing (const Song& song, int automation, std::int64_t zoneEnd)
{
    const auto count = (int) song.automations.size();
    const auto inZone = [&] (int i) {
        return zoneEnd > 0 && std::any_of (song.playlist.begin(), song.playlist.end(), [&] (const Clip& c) { return c.automation == i && c.start < zoneEnd && plays (song, c, 0); });
    };
    const auto& a = song.automations[(std::size_t) automation];
    std::vector<int> out;
    const auto alone = ! a.links.empty() || a.target.kind == AutomationTargetKind::none || inZone (automation);
    for (int i = 0; i < count; ++i)
    {
        const auto& b = song.automations[(std::size_t) i];
        if (i != automation
            && (alone || b.muted || b.isLive()
                || ! (b.links.empty() ? b.target == a.target && ! inZone (i)
                                      : std::any_of (b.links.begin(), b.links.end(), [&a] (const auto& l) { return l.target == a.target; }))
                || ownsALane (song, i))) // (last: it looks through every track, and a lane is worked out at each paint)
            continue;
        out.push_back (i);
    }
    return out;
}

// The automation's pieces over the place. Clips that lie over each other: the one that started last, as the engine plays them
// (RackRenderer's automationValueAt), also when that one is another automation's of the same control.
inline Lane laneOf (const Song& song, const Place& place, int automation)
{
    Lane out;
    if (automation < 0 || automation >= (int) song.automations.size())
        return out;
    const auto& a = song.automations[(std::size_t) automation];
    out.automation = automation;
    out.uid = a.uid;
    out.name = a.name;
    out.target = a.target;
    if (! place.valid() || a.muted)
        return out;
    const auto from = place.origin + place.from, to = place.origin + place.to;
    const auto zoneEnd = song.performanceZoneEnd();
    const auto group = sharing (song, automation, zoneEnd);
    std::vector<int> clips;
    std::vector<std::int64_t> edges { from, to };
    for (int i = 0; i < (int) song.playlist.size(); ++i)
        if (const auto& c = song.playlist[(std::size_t) i]; plays (song, c, zoneEnd) && c.start < to && c.end() > from
                                                            && std::find (group.begin(), group.end(), c.automation) != group.end())
        {
            clips.push_back (i);
            edges.push_back (std::max (from, c.start));
            edges.push_back (std::min (to, c.end()));
        }
    std::sort (edges.begin(), edges.end());
    for (std::size_t k = 0; k + 1 < edges.size(); ++k)
    {
        if (edges[k] == edges[k + 1])
            continue;
        int playing = -1, own = -1; // (of all, of this automation)
        for (const auto i : clips)
            if (const auto& c = song.playlist[(std::size_t) i]; c.start <= edges[k] && c.end() > edges[k])
            {
                const auto later = [&] (int than) { // (two that start together: the lower automation's, as in the engine)
                    if (than < 0)
                        return true;
                    const auto& d = song.playlist[(std::size_t) than];
                    return c.start != d.start ? c.start > d.start : c.automation < d.automation;
                };
                if (later (playing))
                    playing = i;
                if (c.automation == automation && later (own))
                    own = i;
            }
        if (own < 0)
            continue;
        auto& list = own == playing ? out.pieces : out.covered;
        if (! list.empty() && list.back().clip == own && list.back().to == edges[k])
            list.back().to = edges[k + 1];
        else
            list.push_back ({ own, edges[k], edges[k + 1] });
        list.back().endHeard = std::none_of (clips.begin(), clips.end(), [&] (int i) {
            const auto& c = song.playlist[(std::size_t) i];
            return c.automation != automation && c.start <= edges[k + 1] && c.end() > edges[k + 1];
        });
    }
    return out;
}

// Where the automation of `lane` is now (the song edited meanwhile: others added or deleted before it), -1 = gone
inline int find (const Song& song, const Lane& lane) noexcept
{
    const auto count = (int) song.automations.size();
    const auto same = [&] (int i) { return song.automations[(std::size_t) i].target == lane.target; };
    if (lane.uid != 0)
        for (int i = 0; i < count; ++i)
            if (song.automations[(std::size_t) i].uid == lane.uid)
                return i;
    if (lane.automation >= 0 && lane.automation < count && same (lane.automation))
        return lane.automation;
    for (int i = 0; i < count; ++i)
        if (same (i) && song.automations[(std::size_t) i].name == lane.name)
            return i;
    return -1;
}

// The automations whose clips play over the place, in the Playlist's order (upper track first, then the earlier). Not
// those without points of their own to edit: a live source's, the tempo markers', an automation lane's (its clips are
// silent). Without their pieces: laneOf has them.
inline std::vector<Lane> lanesAt (const Song& song, const Place& place)
{
    std::vector<Lane> out;
    if (! place.valid())
        return out;
    std::vector<int> order;
    const auto from = place.origin + place.from, to = place.origin + place.to, zoneEnd = song.performanceZoneEnd();
    for (int i = 0; i < (int) song.playlist.size(); ++i)
        if (const auto& c = song.playlist[(std::size_t) i]; plays (song, c, zoneEnd) && c.start < to && c.end() > from)
            order.push_back (i);
    std::stable_sort (order.begin(), order.end(), [&song] (int x, int y) {
        const auto &a = song.playlist[(std::size_t) x], &b = song.playlist[(std::size_t) y];
        return a.track != b.track ? a.track < b.track : a.start < b.start;
    });
    for (const auto i : order)
    {
        const auto automation = song.playlist[(std::size_t) i].automation;
        const auto& a = song.automations[(std::size_t) automation];
        if (a.muted || a.isLive() || a.tempoMarkers || a.points.empty() || ownsALane (song, automation)
            || std::any_of (out.begin(), out.end(), [automation] (const Lane& l) { return l.automation == automation; }))
            continue;
        out.push_back (laneOf (song, {}, automation));
        out.back().track = song.playlist[(std::size_t) i].track;
        out.back().start = song.playlist[(std::size_t) i].start;
    }
    return out;
}

// What a list has to add to a lane's name so that no other of `lanes` reads the same: nothing, the track, or the bar as well
enum class NameNeeds { nothing, track, trackAndBar };
inline NameNeeds nameNeeds (const std::vector<Lane>& lanes, const Lane& lane) noexcept
{
    auto needs = NameNeeds::nothing;
    if (lane.track < 0)
        return needs;
    for (const auto& l : lanes)
        if (l.automation != lane.automation && l.name == lane.name)
        {
            if (l.track == lane.track)
                return NameNeeds::trackAndBar;
            needs = NameNeeds::track;
        }
    return needs;
}

// the part at a song tick where one of its clips lies under another automation's
inline bool isCovered (const Lane& lane, double songTick) noexcept
{
    return std::any_of (lane.covered.begin(), lane.covered.end(), [songTick] (const Piece& p) { return songTick >= (double) p.from && songTick < (double) p.to; });
}

// the piece at a song tick (its end counts where no other begins, so a point on a clip's last tick is reached)
inline const Piece* pieceAt (const Lane& lane, double songTick) noexcept
{
    const Piece* ending = nullptr;
    for (const auto& p : lane.pieces)
    {
        if (songTick >= (double) p.from && songTick < (double) p.to)
            return &p;
        if (songTick == (double) p.to && p.endHeard)
            ending = &p;
    }
    return ending;
}

inline std::int64_t songTickOf (const Song& song, const Piece& piece, std::int64_t pointTick) noexcept
{
    const auto& c = song.playlist[(std::size_t) piece.clip];
    return c.start + pointTick - c.offset;
}
inline std::int64_t pointTickOf (const Song& song, const Piece& piece, std::int64_t songTick) noexcept
{
    const auto& c = song.playlist[(std::size_t) piece.clip];
    return songTick - c.start + c.offset;
}

// the clip's value at a song tick, as it plays (the LFO and the MIN / MAX knobs in it)
inline float valueAt (const Song& song, const Lane& lane, const Piece& piece, double songTick) noexcept
{
    const auto& c = song.playlist[(std::size_t) piece.clip];
    return song.automations[(std::size_t) lane.automation].playAt (songTick - (double) c.start + (double) c.offset, songTick);
}
} // namespace lynx::rollclips
