#pragma once

#include "core/MeterGrid.h"
#include "core/Song.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

// The Piano roll's time selection plays in Pattern mode (round 192e, after issue #558): FL's play start and end come from
// it (FUN_011d4800 -> FUN_00e4e970, tried live, docs/analise/REA_rodada192e.md): the whole pattern, every channel, loops
// inside it; past the pattern's end it is silent. It is no part of the song: exports never see it.
//
// Pattern mode's position runs on, pass after pass, and the renderer folds it into the pattern. So a range loops inside the
// pass that plays and goes on in the next one: the position needs no fold (none is heard) and notes with a Chance or a
// Condition still count their passes.
namespace lynx::patternrange
{
struct Range
{
    std::int64_t from = -1, to = -1; // ticks in the pattern; to <= from: none
    bool active() const noexcept { return from >= 0 && to > from; }
    bool operator== (const Range& o) const noexcept { return from == o.from && to == o.to; }
};

// both ends in one atomic: the audio thread never sees one new and one old
inline std::uint64_t pack (Range r) noexcept
{
    constexpr std::int64_t most = 0x7fffffff;
    return r.active() && r.to <= most ? ((std::uint64_t) r.from << 32) | (std::uint64_t) r.to : 0;
}
inline Range unpack (std::uint64_t v) noexcept
{
    return v == 0 ? Range {} : Range { (std::int64_t) (v >> 32), (std::int64_t) (v & 0xffffffffu) };
}

// The ticks one pass of the pattern takes: its length, or up to the bar line after a range that ends later (nothing plays
// there; whole bars keep the metronome on the beat). `barsFrom`: where those bars are counted from, the pattern's last time
// signature (round 193d).
inline std::int64_t period (Range r, std::int64_t patternLength, std::int64_t barTicks, std::int64_t barsFrom = 0) noexcept
{
    patternLength = std::max<std::int64_t> (1, patternLength);
    if (! r.active() || r.to <= patternLength)
        return patternLength;
    barTicks = std::max<std::int64_t> (1, barTicks);
    if (r.to <= barsFrom)
        return barsFrom;
    return barsFrom + (r.to - barsFrom + barTicks - 1) / barTicks * barTicks;
}
inline std::int64_t period (const Song& song, Range r) noexcept
{
    if (song.patterns.empty())
        return 1;
    const auto& p = song.patterns[(std::size_t) std::clamp (song.currentPattern, 0, (int) song.patterns.size() - 1)];
    const auto last = metergrid::sectionAt (song, p, metergrid::forever);
    return period (r, p.effectiveLength (song.meter()), last.bar(), last.tick);
}

// The loop of the pass that `position` is in: played to `end`, then on from `wrap`, in the next pass.
struct Loop
{
    double start = 0.0, end = 0.0, wrap = 0.0;
    bool active() const noexcept { return end > start; }
};
inline Loop loopAt (Range r, std::int64_t length, double position) noexcept
{
    if (! r.active() || length < r.to)
        return {};
    const auto pass = std::floor (std::max (0.0, position) / (double) length) * (double) length;
    return { pass + (double) r.from, pass + (double) r.to, pass + (double) (length + r.from) };
}

// Where the position goes on when a pass gets another length under a range (the pattern grew, a range past its end came or
// went): the same place in the pattern, in its first pass. Past the new end: the start (FL).
inline double rebased (double position, std::int64_t before, std::int64_t now, bool active) noexcept
{
    const auto local = std::fmod (std::max (0.0, position), (double) std::max<std::int64_t> (1, before));
    return ! active && local >= (double) now ? 0.0 : local;
}

// A recorded tick as it was heard: with the output's delay taken off, an event just after a wrap falls outside the range,
// where nothing played: it belongs to the end of the pass before. (Before the range in the first pass is no such place:
// there playback may run into the range.)
inline double heardTick (Range r, std::int64_t length, double tick) noexcept
{
    if (! r.active() || length < r.to || tick < 0.0)
        return tick;
    const auto local = std::fmod (tick, (double) length);
    if (local < (double) r.to && (local >= (double) r.from || tick < (double) length))
        return tick;
    return std::max (0.0, tick - (double) (length - (r.to - r.from)));
}

// How long a note held from tick `on` to tick `off` sounded: the ticks between the passes that the range left out are none
// of it (a recorded note held across the range's end).
inline double heldTicks (Range r, std::int64_t length, double on, double off) noexcept
{
    const auto held = off - on;
    if (! r.active() || length < r.to || held <= 0.0)
        return held;
    const auto passes = std::floor (off / (double) length) - std::floor (on / (double) length);
    return passes > 0.0 ? std::max (0.0, held - passes * (double) (length - (r.to - r.from))) : held;
}
} // namespace lynx::patternrange
