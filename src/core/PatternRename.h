#pragma once

// Issues #563 / #557 (round 194t, LYNX extra, on by default; owner decision via the coordinator 12-28): renaming a pattern
// renames the Playlist track that holds only that pattern's clips. FL Studio keeps the two apart (checked in FL 2026.1.7 on
// 12-28: Pattern 1 renamed "bass" with F2, its track stays "Track 1"), so FL-exact turns this off.
// A track is renamed only while its name is still its default ("Track N", or none) or the pattern's old name: a name the
// user typed is never touched. Settings › LYNX extras, ui-options.txt "patternRenamesTrack".
//
// No JUCE: tests/Round194tTests.inc.

#include <algorithm>
#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx::patternrename
{
// "Renaming a pattern renames its Playlist track" (LYNX extra, on by default)
inline bool& renamesTrack() noexcept
{
    static bool on = true;
    return on;
}

// The Playlist tracks that hold clips of pattern `pattern` and nothing else (at least one clip each)
inline std::vector<int> tracksOf (const Song& song, int pattern)
{
    std::vector<int> only, other;
    for (const auto& c : song.playlist)
    {
        if (c.track < 0)
            continue;
        auto& list = (c.kind == ClipKind::pattern && c.pattern == pattern) ? only : other;
        list.push_back (c.track);
    }
    std::vector<int> out;
    for (const auto t : only)
        if (std::find (other.begin(), other.end(), t) == other.end() && std::find (out.begin(), out.end(), t) == out.end())
            out.push_back (t);
    std::sort (out.begin(), out.end());
    return out;
}

// True when track `track` still has a name nobody chose: none, "Track N", or the pattern's old name
inline bool nameFollowsPattern (const Song& song, int track, const std::string& oldPatternName)
{
    const auto& name = track < (int) song.playlistTracks.size() ? song.playlistTracks[(std::size_t) track].name : std::string {};
    return name.empty() || name == "Track " + std::to_string (track + 1) || name == oldPatternName;
}

// Renames pattern `pattern`; with the extra on, its tracks too (see above). The number of tracks renamed.
inline int rename (Song& song, int pattern, const std::string& name)
{
    if (pattern < 0 || pattern >= (int) song.patterns.size())
        return 0;
    const auto old = song.patterns[(std::size_t) pattern].name;
    song.patterns[(std::size_t) pattern].name = name;
    if (! renamesTrack() || name == old || name.empty())
        return 0;
    int renamed = 0;
    for (const auto t : tracksOf (song, pattern))
        if (nameFollowsPattern (song, t, old))
        {
            if (t >= (int) song.playlistTracks.size())
                song.playlistTracks.resize ((std::size_t) t + 1);
            song.playlistTracks[(std::size_t) t].name = name;
            ++renamed;
        }
    return renamed;
}
} // namespace lynx::patternrename
