#pragma once

#include "core/MeterGrid.h"
#include "core/Song.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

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

// The ranges a recording was played under, for a recorded tick as it was heard. A pass is entered by a wrap, from the range's end to
// its start: with the output's delay taken off, an event just after that falls before the start, where nothing played, and belongs to
// the end of the pass before; one stamped a hair past the end belongs to the start of the next. What counts is the range of that wrap:
// one that moved ahead since then is run into, and the notes on the way to it were heard where they are.
class Played
{
public:
    void reset (Range r) { changes.assign (1, { r, -1.0 }); }
    void change (Range r, double tick) // from this transport tick on
    {
        if (changes.empty() || ! (changes.back().range == r))
            changes.push_back ({ r, std::max (0.0, tick) });
    }
    Range now() const noexcept { return changes.empty() ? Range {} : changes.back().range; }

    // `length`: the ticks of one pass
    double heard (std::int64_t length, double tick) const noexcept
    {
        if (tick < 0.0 || length <= 0)
            return tick;
        const auto pass = std::floor (tick / (double) length);
        const auto local = tick - pass * (double) length;
        // (the ticks a wrap leaves out: the few past the range's end were stamped before the block of the wrap, all others with the
        // output's delay taken off after it)
        const auto across = [tick] (const Wrap& w, double past) {
            return past < std::min (0.5 * w.gap, 120.0) ? tick + w.gap : std::max (0.0, tick - w.gap);
        };
        if (const auto w = wrapInto (length, pass); w.active() && local < (double) w.range.from)
            return across (w, local + (double) length - w.left);
        if (const auto w = wrapInto (length, pass + 1.0); w.active() && local >= w.left)
            return across (w, local - w.left);
        return tick;
    }

    // How long a note held from tick `on` to tick `off` sounded: the ticks between the passes that the ranges left out are none of it
    double held (std::int64_t length, double on, double off) const noexcept
    {
        auto played = off - on;
        if (length <= 0 || played <= 0.0)
            return played;
        const auto last = std::floor (off / (double) length);
        for (auto pass = std::floor (on / (double) length) + 1.0; pass <= last && pass < 1.0e6; pass += 1.0)
            played -= wrapInto (length, pass).gap;
        return std::max (0.0, played);
    }

private:
    struct Change
    {
        Range range;
        double tick;
    };
    struct Wrap
    {
        Range range;
        double left = 0.0; // where the pass before ended: the range's end, or further on where playback was when it came
        double gap = 0.0;  // the ticks from there to the range's start in this pass
        bool active() const noexcept { return range.active(); }
    };
    Wrap wrapInto (std::int64_t length, double pass) const noexcept
    {
        if (pass < 1.0)
            return {};
        const auto line = pass * (double) length;
        const Change* c = nullptr;
        for (const auto& x : changes)
            if (x.tick < line)
                c = &x;
        if (c == nullptr || ! c->range.active() || length < c->range.to)
            return {};
        const auto set = c->tick - (line - (double) length); // (in the pass before)
        const auto left = std::max ((double) c->range.to, set);
        return { c->range, left, (double) length - left + (double) c->range.from };
    }
    std::vector<Change> changes;
};
} // namespace lynx::patternrange
