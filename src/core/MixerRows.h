#pragma once

// Round 190so: the Playlist's mixer rows and wide track meters (LYNX extras; FL 2026 has neither: its Playlist shows only
// clip tracks, and its track header levels are a 9 px stereo bar, round 190w).
//
//  - Mixer rows (issue #294, yannikthegenius: the Master as a row of the Playlist; kainproctor on Discord 11-25: "main sends
//    in the bottom of the playlist just like in Live and Bitwig so we wouldn't open a mixer every time"). A section at the
//    bottom of the Playlist, under the clip tracks, with one row per return insert and the Master last, as Live's and
//    Bitwig's arrangements keep their return / effect tracks and the Master there. A row is a mixer insert seen from the
//    Playlist: its name and colour, a level meter with the dB scale and the peak, mute, solo and its volume. It holds no
//    clips (FL keeps clips on Playlist tracks).
//  - Returns: the inserts the Session mixer shows as returns (MixerTrack::liveReturn: Live's return tracks, Insert Return
//    Track), and the FL-style send targets: an insert that another insert sends to while that one still goes to the Master
//    (a parallel send, as a reverb or delay bus is fed). A bus that its sources reach only through it (their Master route
//    off: a group) is not a return. Side-chain links (level 0) don't count.
//  - Wide meters (issue #295): the header level column widened to a stereo meter with the dB scale and the peak value
//    (REAPER's track meter), on rows tall enough to read it; shorter rows keep the bars without the scale.
//
// No JUCE: tests/PlaylistView190soTests.inc.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx::mixerrows
{
// Settings › LYNX extras "Master and return rows at the bottom of the Playlist" (ui-options.txt playlistMixerRows), off by
// default: it takes room from the clip tracks (the owner's reply on #294). Also in the Playlist menu › View.
inline bool shown = false;
// which rows (the section's right-click menu): the returns, the Master
inline bool returnsShown = true;
inline bool masterShown = true;
// Issue #410 (round 190vm, yannikthegenius): where the section sits and how it scrolls (the section's right-click menu;
// ui-options.txt mixerRowsTop / mixerRowsPinned / mixerRowsRowHeight). At the bottom (Live's and Bitwig's place, the
// default) or at the top, under the ruler's lanes. Pinned (the default): it stays in view while the tracks scroll; unpinned:
// it scrolls with the tracks, after the last one (bottom) or before the first one (top), and takes no room when scrolled
// away. Row height: 24…120 px (48 by default); dragging the section's divider when unpinned sets it.
inline bool atTop = false;
inline bool pinned = true;
inline int rowHeight = 48;
constexpr int minRowHeight = 24, maxRowHeight = 120;
inline int clampRowHeight (int h) noexcept { return std::clamp (h, minRowHeight, maxRowHeight); }

inline bool validInsert (const Song& song, int insert) noexcept { return insert > 0 && insert < (int) song.mixer.size(); }

// Whether insert `insert` is a return (see above).
inline bool isReturn (const Song& song, int insert) noexcept
{
    if (! validInsert (song, insert))
        return false;
    const auto& target = song.mixer[(std::size_t) insert];
    if (target.current)
        return false;
    if (target.liveReturn)
        return true;
    for (int i = 1; i < (int) song.mixer.size(); ++i)
    {
        if (i == insert)
            continue;
        const auto& from = song.mixer[(std::size_t) i];
        if (from.current || ! from.toMaster)
            continue;
        for (const auto& s : from.sends)
            if (s.target == insert && s.level > 0.0f)
                return true;
    }
    return false;
}

// The section's rows, top to bottom: the returns in mixer order, then the Master (insert 0), as Live and Bitwig order them.
inline std::vector<int> rows (const Song& song, bool returns = returnsShown, bool master = masterShown)
{
    std::vector<int> out;
    if (returns)
        for (int i = 1; i < (int) song.mixer.size(); ++i)
            if (isReturn (song, i))
                out.push_back (i);
    if (master && ! song.mixer.empty())
        out.push_back (0);
    return out;
}

// The rows the section shows while its switch is on (issue #294, round 192e): with nothing of the user's choice in this song
// (the Master hidden, and no return here), the Master, so the switch and the menus never say "on" over a section that isn't
// there.
inline std::vector<int> shownRows (const Song& song)
{
    auto out = rows (song);
    if (out.empty() && ! song.mixer.empty())
        out.push_back (0);
    return out;
}
} // namespace lynx::mixerrows

namespace lynx::widemeter
{
// Settings › LYNX extras "Wide track meters with the dB scale" (ui-options.txt playlistWideMeters), off by default: the
// header column gets wider (FL's is 9 px). Also in the Playlist menu › View › Track headers.
inline bool on = false;

inline constexpr int width = 40;         // px at 100 %: the column (FL's 9 px selection strip is part of it)
inline constexpr int scaleFrom = 44;     // a row this tall or taller draws the dB scale beside the bars
inline constexpr int valueFrom = 26;     // ... and this tall or taller the peak value above them
inline constexpr float floorDb = -60.0f; // the scale's bottom and top: the Mixer's (-60..+6 dB)
inline constexpr float topDb = 6.0f;
// REAPER's track meter marks (issue #295's picture): every 12 dB from -6
inline constexpr float marks[] = { -6.0f, -18.0f, -30.0f, -42.0f, -54.0f };

// A level (dBFS) as a position 0..1 on the bar, as the thin header meter and the Mixer place it.
inline float position (float db) noexcept
{
    if (! std::isfinite (db))
        return 0.0f;
    return std::clamp ((db - floorDb) / (topDb - floorDb), 0.0f, 1.0f);
}

inline float gainToDb (float gain) noexcept { return gain > 1.0e-6f ? 20.0f * std::log10 (gain) : -INFINITY; }

// The peak value's text: one decimal ("-6.4"), "+0.3" over 0 dB, "-inf" for silence (REAPER's form).
inline std::string peakText (float gain)
{
    const auto db = gainToDb (gain);
    if (! std::isfinite (db) || db <= -99.95f)
        return "-inf";
    char text[16];
    std::snprintf (text, sizeof (text), db > 0.05f ? "+%.1f" : "%.1f", std::fabs (db) < 0.05f ? 0.0 : (double) db);
    return text;
}

// The highest peak since the last reset (a press on the value): it only rises until then.
struct PeakMax
{
    float gain = 0.0f;
    bool take (float g) noexcept
    {
        if (g <= gain)
            return false;
        gain = g;
        return true;
    }
};
} // namespace lynx::widemeter
