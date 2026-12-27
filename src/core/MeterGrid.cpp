#include "core/MeterGrid.h"

#include "core/NoteEdit.h"

#include <cstdio>

namespace lynx::metergrid
{
std::vector<Bar> barsBetween (const std::vector<Marker>& list, Meter base, std::int64_t from, std::int64_t to)
{
    std::vector<Bar> bars;
    Section section { 0, forever, std::max (1, base.beats), std::max (1, base.unit) };
    std::int64_t tick = 0;
    int number = 1, index = 0, groups = 0; // `index`: bars since the signature began; `groups`: FL's 4-bar groups before it
    std::size_t next = 0;

    while (tick < to)
    {
        // time signature changes falling at the start of this bar apply to it
        while (next < list.size() && (! list[next].isSignature() || list[next].tick <= tick))
        {
            if (list[next].isSignature())
            {
                section.beats = list[next].numerator, section.unit = list[next].denominator;
                groups += (index + 3) / 4;
                index = 0;
            }
            ++next;
        }

        // the next change cuts this bar short and starts a new one there
        const auto length = section.bar();
        const auto end = next < list.size() ? std::min (tick + length, list[next].tick) : tick + length;

        if (end > from)
        {
            Bar bar { tick, end - tick, number };
            bar.beat = section.beat(), bar.whole = length, bar.index = index, bar.group = groups + index / 4;
            bars.push_back (bar);
        }
        tick = end, ++number, ++index;

        // no changes ahead: the rest is arithmetic (avoids walking bar by bar up to `from`)
        if (tick < from && next >= list.size())
        {
            const auto skip = (from - tick) / length;
            tick += skip * length;
            number += (int) skip, index += (int) skip;
        }
    }
    return bars;
}

std::string formatPosition (const std::vector<Marker>& markers, Meter base, std::int64_t tick)
{
    if (! changes (markers))
        return noteedit::formatTime (tick, base);
    tick = std::max<std::int64_t> (0, tick);
    const auto bar = barAt (markers, base, tick);
    const auto into = tick - bar.tick;
    char text[64];
    std::snprintf (text, sizeof (text), "%d:%lld:%lld", bar.number, (long long) (into / ticksPerStep + 1), (long long) (into % ticksPerStep));
    return text;
}

bool parsePosition (const std::string& text, const std::vector<Marker>& markers, Meter base, std::int64_t& tick)
{
    if (! changes (markers))
        return noteedit::parseTime (text, base, tick);
    // the same words and limits, in bars of 99999 steps: the steps are then held against the bar they name
    constexpr int wide = 100000;
    std::int64_t read = 0;
    if (! noteedit::parseTime (text, Meter (wide, 16), read))
        return false;
    const auto number = (int) std::min<std::int64_t> (read / (wide * (std::int64_t) ticksPerStep), 100000) + 1;
    const auto into = read % (wide * (std::int64_t) ticksPerStep);
    std::int64_t last = 0;
    for (const auto& m : markers)
        if (m.isSignature())
            last = std::max (last, m.tick);
    const auto after = barAt (markers, base, last); // (past the last change: arithmetic)
    if (number >= after.number)
    {
        if (into >= after.whole)
            return false;
        tick = after.tick + (std::int64_t) (number - after.number) * after.whole + into;
        return true;
    }
    for (const auto& bar : barsBetween (markers, base, 0, last))
        if (bar.number == number)
        {
            if (into >= bar.length)
                return false;
            tick = bar.tick + into;
            return true;
        }
    return false;
}
} // namespace lynx::metergrid
