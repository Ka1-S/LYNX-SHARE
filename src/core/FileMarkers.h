#pragma once

// Issue #316 (round 190st): a WAV's cue points and regions on a Playlist audio clip. FL 2026 (live check 190st, raw/fl-04,
// fl-07c; the owner's decisions of 2026-11-29 in DESIGN.md):
//  - FL draws each cue point on the clip as a 4 x 4 px flag on the body's top row, with a 1 px dark line through the
//    body under the waveform: orange (#dda770) for a marker, blue (#6da7e0) for a region's start, darker blue (#4d87c1,
//    mirrored) for its end. No names on the clip.
//  - its clip menu › Region › Select region lists "Full" and every cue point by its label.
//  - LYNX extras: the hint bar names the flag under the mouse (playlist.fileMarkerHints) and the clip menu's
//    "Copy file markers to the Playlist" adds them as Playlist markers.
// The cue points come from SampleData::fileMarkers (core/AudioEdit decodeWavExtras). No JUCE.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "core/Instruments.h"
#include "core/Song.h"

namespace lynx::filemarkers
{
// LYNX extra "playlist.fileMarkerHints" (on: hint text only): the hint bar names the cue point under the mouse
inline bool hintsOn = true;

inline constexpr unsigned markerColour = 0xffdda770u, regionStartColour = 0xff6da7e0u, regionEndColour = 0xff4d87c1u;
inline constexpr unsigned lineColour = 0xff202c33u; // (on FL's #29363d body: a shade darker than the body)

// One region of "Select region": [first, end) frames, its label ("" = unnamed: "Region N" in the menu). A plain cue
// point runs to the next cue point's start (or the file's end); a region (an ltxt length) to its own end (round 167x's
// rule for the starts, REA_rodada190dz: a pick sets the clip to the region).
struct Region
{
    std::int64_t first = 0, end = 0;
    std::string name;
    bool operator== (const Region&) const = default;
};

inline std::vector<Region> regions (std::vector<SampleData::FileMarker> cues, std::int64_t frames)
{
    std::stable_sort (cues.begin(), cues.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    std::vector<Region> out;
    for (std::size_t i = 0; i < cues.size(); ++i)
    {
        const auto first = std::clamp<std::int64_t> (cues[i].start, 0, frames);
        auto end = frames;
        if (cues[i].isRegion())
            end = std::clamp<std::int64_t> (cues[i].end, first, frames);
        else
            for (auto j = i + 1; j < cues.size(); ++j)
                if (cues[j].start > cues[i].start)
                {
                    end = std::clamp<std::int64_t> (cues[j].start, first, frames);
                    break;
                }
        if (end > first)
            out.push_back ({ first, end, cues[i].name });
    }
    return out;
}

// A cue point where the clip plays it: the Playlist tick of its start (and of a region's end), from the clip's own
// timing (`tickOf` maps a file frame to the song tick it plays at, or NaN outside what plays)
struct Flag
{
    double tick = 0.0, endTick = -1.0; // endTick >= 0: a region whose end plays too
    SampleData::FileMarker marker;
};

template <typename TickOf>
std::vector<Flag> flags (const std::vector<SampleData::FileMarker>& cues, TickOf&& tickOf)
{
    std::vector<Flag> out;
    for (const auto& m : cues)
    {
        const auto t = tickOf ((double) m.start);
        const auto e = m.isRegion() ? tickOf ((double) m.end) : std::nan ("");
        if (std::isfinite (t) || std::isfinite (e))
            out.push_back ({ std::isfinite (t) ? t : -1.0, std::isfinite (e) ? e : -1.0, m });
    }
    return out;
}

// m:ss.mmm (the hint bar's file time: "0:01.000")
inline std::string timeText (double seconds)
{
    seconds = std::max (0.0, seconds);
    const auto ms = (long long) std::llround (seconds * 1000.0);
    char text[32];
    std::snprintf (text, sizeof (text), "%lld:%02lld.%03lld", ms / 60000, (ms / 1000) % 60, ms % 1000);
    return text;
}

// "Copy file markers to the Playlist": a plain Playlist marker per cue point that plays (its start's tick, rounded),
// named by its label (unnamed: `unnamed` + its number, FL's "Marker N"); one already there (same tick and name) is not
// added twice. Returns the markers added (sorted into `markers`).
inline int copyToSong (std::vector<Marker>& markers, const std::vector<Flag>& flags, const std::string& unnamed)
{
    int added = 0, number = 0;
    for (const auto& f : flags)
    {
        ++number;
        if (f.tick < 0.0)
            continue;
        Marker m;
        m.tick = (std::int64_t) std::llround (f.tick);
        m.name = f.marker.name.empty() ? unnamed + " " + std::to_string (number) : f.marker.name;
        if (std::any_of (markers.begin(), markers.end(), [&m] (const Marker& x) { return x.tick == m.tick && x.name == m.name && ! x.isSignature(); }))
            continue;
        markers.push_back (m);
        ++added;
    }
    std::stable_sort (markers.begin(), markers.end(), [] (const Marker& a, const Marker& b) { return a.tick < b.tick; });
    return added;
}
} // namespace lynx::filemarkers
