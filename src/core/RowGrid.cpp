#include "core/RowGrid.h"

#include <algorithm>
#include <cmath>

#include "core/ChannelLoops.h"

namespace lynx::rowgrid
{
const std::vector<Rate>& rates()
{
    static const std::vector<Rate> list {
        { 8 * ticksPerStep, "1/2", 0 },  { 4 * ticksPerStep, "1/4", 0 },  { 2 * ticksPerStep, "1/8", 0 },
        { ticksPerStep, "1/16", 0 },     { ticksPerStep / 2, "1/32", 0 }, { ticksPerStep / 4, "1/64", 0 },
        { 1280, "1/2T", 1 },             { 640, "1/4T", 1 },              { 320, "1/8T", 1 },
        { 160, "1/16T", 1 },             { 80, "1/32T", 1 },
        { 1440, "1/4D", 2 },             { 720, "1/8D", 2 },              { 360, "1/16D", 2 },
        { 384, "1/8 5:4", 3 },           { 192, "1/16 5:4", 3 },          { 96, "1/32 5:4", 3 },
    };
    return list;
}

int stepTicks (const Song& song, int channel) noexcept
{
    return channel >= 0 && channel < (int) song.channels.size() ? stepTicks (song.channels[(std::size_t) channel]) : ticksPerStep;
}

bool anyOwnRate (const Song& song) noexcept
{
    return std::any_of (song.channels.begin(), song.channels.end(), [] (const ChannelDef& c) { return hasOwnRate (c); });
}

std::string rateName (int ticks)
{
    if (const auto i = rateIndex (ticks); i >= 0)
        return rates()[(std::size_t) i].name;
    return std::to_string (ticks) + " ticks";
}

int rateIndex (int ticks) noexcept
{
    const auto& list = rates();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].ticks == ticks)
            return (int) i;
    return -1;
}

int nextRate (int ticks, int direction) noexcept
{
    std::vector<int> sorted;
    for (const auto& r : rates())
        sorted.push_back (r.ticks);
    std::sort (sorted.begin(), sorted.end());
    if (direction > 0)
    {
        const auto it = std::upper_bound (sorted.begin(), sorted.end(), ticks);
        return it != sorted.end() ? *it : sorted.back();
    }
    const auto it = std::lower_bound (sorted.begin(), sorted.end(), ticks);
    return it != sorted.begin() ? *(it - 1) : sorted.front();
}

std::vector<int> units (const Song& song)
{
    if (! anyOwnRate (song))
        return {};
    std::vector<int> out;
    out.reserve (song.channels.size());
    for (const auto& c : song.channels)
        out.push_back (stepTicks (c));
    return out;
}

std::vector<Note> expandRow (const std::vector<Note>& rowNotes, std::int64_t cycle, std::int64_t patternLength)
{
    std::vector<Note> out;
    if (cycle <= 0 || cycle >= patternLength)
    {
        out = rowNotes;
    }
    else
    {
        out.reserve (rowNotes.size() * (std::size_t) std::max<std::int64_t> (1, patternLength / cycle + 1));
        for (const auto& n : rowNotes)
        {
            if (n.start >= cycle) // (FL plays only the notes before the loop point)
                continue;
            for (std::int64_t offset = 0; n.start + offset < patternLength; offset += cycle)
            {
                auto copy = n;
                copy.start += offset;
                if (offset > 0)
                    copy.length = std::min (copy.length, patternLength - copy.start);
                out.push_back (copy);
            }
        }
    }
    std::stable_sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    return out;
}

std::vector<Note> stepsToNotes (const std::vector<bool>& steps, int channel, int unit, int count, std::int64_t patternLength)
{
    unit = unit > 0 ? unit : ticksPerStep;
    if (count <= 0 || count > (int) steps.size())
        count = (int) steps.size();
    std::vector<Note> row;
    for (int k = 0; k < count; ++k)
        if (steps[(std::size_t) k])
        {
            Note n;
            n.start = (std::int64_t) k * unit;
            n.length = unit;
            n.channel = channel;
            row.push_back (n);
        }
    return expandRow (row, (std::int64_t) count * unit, patternLength);
}

bool setRate (Song& song, int channel, int ticks)
{
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    auto& c = song.channels[(std::size_t) channel];
    const auto from = stepTicks (c);
    const auto to = ticks >= minTicks && ticks <= maxTicks ? ticks : ticksPerStep;
    const auto stored = to == ticksPerStep ? 0 : to;
    if (from == to)
    {
        const auto changed = c.stepTicks != stored;
        c.stepTicks = stored;
        return changed;
    }
    c.stepTicks = stored;
    const auto scale = [from, to] (std::int64_t t) { return (t * to + from / 2) / from; };
    for (auto& p : song.patterns)
    {
        if (std::none_of (p.notes.begin(), p.notes.end(), [channel] (const Note& n) { return n.channel == channel; }))
            continue;
        for (auto& n : p.notes.edit())
            if (n.channel == channel)
            {
                n.start = scale (n.start);
                n.length = std::max<std::int64_t> (1, scale (n.length));
            }
        p.sortNotes();
    }
    return true;
}

int flattenToFlSteps (Song& song)
{
    int rows = 0;
    for (int c = 0; c < (int) song.channels.size(); ++c)
    {
        auto& def = song.channels[(std::size_t) c];
        if (! hasOwnRate (def))
        {
            def.stepTicks = 0; // (an out-of-range value: FL's step already)
            continue;
        }
        const auto unit = stepTicks (def);
        for (auto& p : song.patterns)
        {
            if (! p.loopOn)
                continue;
            const auto meter = song.meter();
            const auto patternLength = p.effectiveLength (meter);
            const auto setting = channelloops::effectiveSetting (p, c, unit);
            if (setting == ChannelLoop::dontLoop)
                continue;
            const auto played = [patternLength] (std::int64_t l) { return l > 0 && l < patternLength ? l : 0; };
            const auto lynxLength = played (channelloops::loopLength (p, c, setting, patternLength, meter, unit));
            // what FL would play: a stored count of row steps that fills whole FL steps goes as FL steps; Step / Beat / Bar
            // as they are; a row without a stored point gets FL's own default for its loop type (its notes, FL's step)
            const auto stored = channelloops::hasStoredSetting (p, c);
            auto flSetting = stored ? setting : channelloops::effectiveSetting (p, c);
            auto exact = true;
            if (stored && setting > 0)
            {
                exact = ((std::int64_t) setting * unit) % ticksPerStep == 0;
                flSetting = (int) ((std::int64_t) setting * unit / ticksPerStep);
            }
            const auto flLength = played (channelloops::loopLength (p, c, flSetting, patternLength, meter));
            if (exact && flLength == lynxLength)
            {
                if (stored && flSetting != setting)
                    channelloops::setSetting (p, c, flSetting);
            }
            else
                channelloops::burnChannel (p, c, meter, unit);
        }
        def.stepTicks = 0;
        ++rows;
    }
    return rows;
}
} // namespace lynx::rowgrid
