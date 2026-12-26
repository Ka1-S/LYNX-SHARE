#pragma once

// Round 190tb (details pass for 0.1.33, capture 190tb A1 / B1): the readouts FL 2026's hint bar shows while the mouse
// rests on the Playlist and the Piano roll, written the way FL writes them:
//   empty grid / ruler   "34:03:18"              the position under the mouse in bar : step : tick (FL's 96 PPQ, 24 ticks a step)
//   a clip / a note      "1:01:00 for 4:00:00"   its start "for" its length (bars : steps : ticks; the UI translates "for")
//   a key                "B3 / 47"               the note name and FL's key number (= the MIDI number, C5 = 60)
//   the time ruler       "0'22''"                the time at that position, minutes ' seconds ''
// LYNX puts them in the hint's value, before the name FL shows at the right (the track, the clip, the key).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "core/MeterGrid.h"
#include "core/Song.h"

namespace lynx::readout
{
constexpr int flTicksPerStep = 24; // FL's default 96 PPQ: 4 steps a beat

inline std::string bst (int a, int b, int c)
{
    char text[48];
    std::snprintf (text, sizeof (text), "%d:%02d:%02d", a, b, c);
    return text;
}

inline int flTicksInStep (double intoBar) noexcept
{
    return std::clamp ((int) (std::fmod (intoBar, (double) ticksPerStep) * flTicksPerStep / ticksPerStep), 0, flTicksPerStep - 1);
}

// A position: on the song's time line (the Playlist: bars follow the time signature markers) or in a pattern (bars of
// the song's meter, or of its own time signatures `own` (round 193d), from 0).
inline std::string position (const Song& song, double ticks, bool songTime, const std::vector<Marker>* own = nullptr)
{
    ticks = std::max (0.0, ticks);
    int bar = 1;
    double intoBar = 0.0;
    if (songTime)
    {
        const auto b = song.barAt ((std::int64_t) ticks);
        bar = b.number;
        intoBar = std::max (0.0, ticks - (double) b.tick);
    }
    else if (own != nullptr && metergrid::changes (*own))
    {
        const auto b = metergrid::barAt (*own, song.meter(), (std::int64_t) ticks);
        bar = b.number;
        intoBar = std::max (0.0, ticks - (double) b.tick);
    }
    else
    {
        const auto perBar = (double) std::max<std::int64_t> (1, song.meter().bar());
        bar = (int) (ticks / perBar) + 1;
        intoBar = std::fmod (ticks, perBar);
    }
    return bst (bar, (int) (intoBar / ticksPerStep) + 1, flTicksInStep (intoBar));
}

// A length in whole bars : steps : ticks of the song's meter ("4:00:00" = four bars, "0:02:12" = two and a half steps).
inline std::string length (const Song& song, double ticks)
{
    ticks = std::max (0.0, ticks);
    const auto perBar = (double) std::max<std::int64_t> (1, song.meter().bar());
    const auto intoBar = std::fmod (ticks, perBar);
    return bst ((int) (ticks / perBar), (int) (intoBar / ticksPerStep), flTicksInStep (intoBar));
}

// FL's ruler time: "0'22''", "12'05''" (whole seconds).
inline std::string clock (double seconds)
{
    const auto whole = (int) std::floor (std::max (0.0, seconds));
    char text[32];
    std::snprintf (text, sizeof (text), "%d'%02d''", whole / 60, whole % 60);
    return text;
}

// "B3 / 47": the name the caller gives (Settings › Note names) and the key number.
inline std::string key (const std::string& name, int keyNumber) { return name + " / " + std::to_string (keyNumber); }
} // namespace lynx::readout
