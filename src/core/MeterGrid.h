#pragma once

// The grid of a time signature and its changes (issue #504, round 193d): the Playlist's from the song's markers, the Piano
// roll's from the pattern's own, one rule for what is drawn, what snaps, what the position says and what the metronome clicks.
// FL Studio's (docs/analise/REA_rodada193d.md): a beat is a 1/denominator note, a bar `numerator` of them, and every line,
// snap step and time segment is counted from the last signature change, not from the start.

#include "core/Song.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace lynx::metergrid
{
constexpr std::int64_t forever = std::numeric_limits<std::int64_t>::max();

// One signature and where it holds: [tick, end)
struct Section
{
    std::int64_t tick = 0, end = forever;
    int beats = 4, unit = 4;
    std::int64_t beat() const noexcept { return std::max<std::int64_t> (1, (std::int64_t) ppq * 4 / std::max (1, unit)); }
    std::int64_t bar() const noexcept { return std::max<std::int64_t> (1, (std::int64_t) ppq * 4 * std::max (1, beats) / std::max (1, unit)); }
};

inline bool changes (const std::vector<Marker>& markers) noexcept
{
    return std::any_of (markers.begin(), markers.end(), [] (const Marker& m) { return m.isSignature(); });
}

// The signature in force at `tick` (before the start: the first one's); `markers` in order, `base` = the project's signature
inline Section sectionAt (const std::vector<Marker>& markers, Meter base, std::int64_t tick) noexcept
{
    Section s { 0, forever, std::max (1, base.beats), meterUnit (base.unit) };
    tick = std::max<std::int64_t> (0, tick);
    for (const auto& m : markers)
    {
        if (! m.isSignature())
            continue;
        if (m.tick > tick)
        {
            s.end = m.tick;
            break;
        }
        s.tick = std::max<std::int64_t> (0, m.tick), s.beats = m.numerator, s.unit = m.denominator;
    }
    return s;
}
inline Section sectionAt (const Song& song, std::int64_t tick) { return sectionAt (song.markers(), song.meter(), tick); }
inline Section sectionAt (const Song& song, const Pattern& pattern, std::int64_t tick) { return sectionAt (pattern.markers, song.meter(), tick); }

// The last line at or before `tick` / the line nearest to it, `step` ticks apart from the section's start. The start of the
// next signature is a line as well.
inline std::int64_t lineBefore (const Section& s, double tick, std::int64_t step) noexcept
{
    if (step <= 1)
        return (std::int64_t) std::floor (tick);
    return s.tick + (std::int64_t) std::floor ((tick - (double) s.tick) / (double) step) * step;
}
inline std::int64_t lineNearest (const Section& s, double tick, std::int64_t step) noexcept
{
    if (step <= 1)
        return (std::int64_t) std::floor (tick + 0.5);
    const auto line = s.tick + (std::int64_t) std::floor ((tick - (double) s.tick) / (double) step + 0.5) * step;
    if (s.end != forever && (line >= s.end || (double) s.end - tick <= tick - (double) line)) // (what it cuts short may be nearer to it)
        return s.end;
    return line;
}

// The bars that play in [from, to)
std::vector<Bar> barsBetween (const std::vector<Marker>& markers, Meter base, std::int64_t from, std::int64_t to);
inline Bar barAt (const std::vector<Marker>& markers, Meter base, std::int64_t tick)
{
    tick = std::max<std::int64_t> (0, tick);
    if (! changes (markers)) // (arithmetic: asked at every frame)
    {
        const auto bar = Section { 0, forever, std::max (1, base.beats), meterUnit (base.unit) }.bar();
        const auto index = tick / bar;
        Bar b { index * bar, bar, (int) index + 1 };
        b.beat = Section { 0, forever, std::max (1, base.beats), meterUnit (base.unit) }.beat(), b.whole = bar, b.index = (int) index, b.group = (int) (index / 4);
        return b;
    }
    const auto bars = barsBetween (markers, base, tick, tick + 1);
    return bars.empty() ? Bar {} : bars.front();
}

// The grid's lines in [from, to], left to right: fn (tick, level) with level 0 a bar, 1 a beat, 2 a step. `stepOf (section)`:
// the ticks between two step lines there; the beats are drawn too when the steps are finer (1/3 beat in x/8 misses them).
template <typename StepOf, typename Fn>
void forEachLine (const std::vector<Marker>& markers, Meter base, std::int64_t from, std::int64_t to, StepOf&& stepOf, Fn&& fn)
{
    from = std::max<std::int64_t> (0, from);
    for (auto s = sectionAt (markers, base, from); s.tick <= to; s = sectionAt (markers, base, s.end))
    {
        const auto step = std::max<std::int64_t> (1, stepOf (s)), beat = s.beat(), bar = s.bar();
        const auto beatsApart = step < beat && beat % step != 0;
        const auto start = std::max (from, s.tick) - s.tick;
        auto nextStep = start / step * step, nextBeat = beatsApart ? start / beat * beat : forever;
        for (;;)
        {
            const auto at = std::min (nextStep, nextBeat);
            if (s.tick + at > to || s.tick + at >= s.end)
                break;
            const auto intoBar = at % bar;
            fn (s.tick + at, intoBar == 0 ? 0 : intoBar % beat == 0 ? 1 : 2);
            if (nextStep == at)
                nextStep += step;
            if (nextBeat == at)
                nextBeat += beat;
        }
        if (s.end == forever)
            break;
    }
}

// The dark ones of FL's time segments (every other one) in [from, to]: fn (start, end). They start again at a signature
// change, where the shade turns too. `lengthOf (section)`: a beat, a bar or four bars.
template <typename LengthOf, typename Fn>
void forEachDarkSegment (const std::vector<Marker>& markers, Meter base, std::int64_t from, std::int64_t to, LengthOf&& lengthOf, Fn&& fn)
{
    std::int64_t before = 0; // the segments of the sections before
    for (auto s = sectionAt (markers, base, 0); s.tick <= to; s = sectionAt (markers, base, s.end))
    {
        const auto length = std::max<std::int64_t> (1, lengthOf (s));
        for (auto k = std::max<std::int64_t> (0, from - s.tick) / length; s.tick + k * length <= to && s.tick + k * length < s.end; ++k)
            if (((before + k) & 1) != 0)
                fn (s.tick + k * length, std::min (s.end, s.tick + (k + 1) * length));
        if (s.end == forever)
            break;
        before += (s.end - s.tick + length - 1) / length;
    }
}

// The length a pattern takes from what is in it when it has signatures of its own: whole bars of the last one, counted
// from it, never before the pattern's last marker (FL FUN_012d17a0; a Loop length marker, 11, does not count)
inline std::int64_t automaticLength (const std::vector<Marker>& markers, Meter base, std::int64_t content) noexcept
{
    std::int64_t last = 0;
    for (const auto& m : markers)
        if (m.action != Marker::loopLength)
            last = std::max (last, m.tick);
    const auto s = sectionAt (markers, base, last);
    const auto bar = s.bar();
    const auto whole = content > s.tick ? s.tick + (content - s.tick + bar - 1) / bar * bar : s.tick;
    return std::max ({ bar, last, whole });
}

// "2:01:000" (noteedit::formatTime) with the bars of a pattern's own signatures, and back
std::string formatPosition (const std::vector<Marker>& markers, Meter base, std::int64_t tick);
bool parsePosition (const std::string& text, const std::vector<Marker>& markers, Meter base, std::int64_t& tick);
} // namespace lynx::metergrid
