#include "core/ChannelLoops.h"

#include <algorithm>

#include "core/RowGrid.h"

namespace lynx::channelloops
{
namespace
{
const ChannelLoop* findEntry (const Pattern& pattern, int channel) noexcept
{
    for (const auto& l : pattern.channelLoops)
        if (l.channel == channel)
            return &l;
    return nullptr;
}

// FL's step channel (FUN_01001570: no note of its own length): the rack shows it as steps
bool isStepChannel (const Pattern& pattern, int channel, int unit) noexcept
{
    return std::none_of (pattern.notes.begin(), pattern.notes.end(), [channel, unit] (const Note& n) {
        return n.channel == channel && ! rowgrid::isRowStep (n, unit); // (round 190y6: on the row's own grid)
    });
}

bool hasNotes (const Pattern& pattern, int channel) noexcept
{
    return std::any_of (pattern.notes.begin(), pattern.notes.end(), [channel] (const Note& n) { return n.channel == channel; });
}

} // namespace

int storedSetting (const Pattern& pattern, int channel) noexcept
{
    const auto* e = findEntry (pattern, channel);
    return e != nullptr ? e->setting : ChannelLoop::dontLoop;
}

bool hasStoredSetting (const Pattern& pattern, int channel) noexcept { return findEntry (pattern, channel) != nullptr; }

void setSetting (Pattern& pattern, int channel, int setting)
{
    for (auto& l : pattern.channelLoops)
        if (l.channel == channel)
        {
            l.setting = setting;
            return;
        }
    pattern.channelLoops.push_back ({ channel, setting });
}

int effectiveSetting (const Pattern& pattern, int channel, int unit) noexcept
{
    if (! pattern.loopOn)
        return ChannelLoop::dontLoop;
    if (const auto* e = findEntry (pattern, channel))
        return e->setting;
    // FL fills in "Bar" for the channels the type loops when it is switched on (FUN_01045450)
    if (pattern.loopMode == RackLoopMode::all || (pattern.loopMode == RackLoopMode::steps && isStepChannel (pattern, channel, unit)))
        return ChannelLoop::nextBar;
    return ChannelLoop::dontLoop;
}

std::int64_t lastTick (const Pattern& pattern, int channel) noexcept
{
    std::int64_t last = -1;
    for (const auto& n : pattern.notes)
        if (n.channel == channel && ! n.muted)
            last = std::max (last, n.start + std::max<std::int64_t> (n.length - 1, 0));
    return last;
}

namespace
{
std::int64_t boundaryAfter (std::int64_t last, int setting, Meter meter, int step = ticksPerStep) noexcept
{
    last = std::max<std::int64_t> (last, 0);
    const auto unit = setting == ChannelLoop::nextStep ? (std::int64_t) step
                    : setting == ChannelLoop::nextBeat ? meter.beat() // (round 190fg: the meter's beat, FL's steps per beat)
                                                       : meter.bar();
    return (last / unit + 1) * unit;
}
} // namespace

std::int64_t loopLength (const Pattern& pattern, int channel, int setting, std::int64_t patternLength, Meter meter, int unit) noexcept
{
    if (setting == ChannelLoop::dontLoop || patternLength <= 0)
        return 0;
    std::int64_t length = setting > 0 ? (std::int64_t) setting * unit
                                      : boundaryAfter (lastTick (pattern, channel), setting, meter, unit);
    length = std::min (length, patternLength);
    return length > 0 ? length : patternLength;
}

int nextBoundarySteps (const Pattern& pattern, int channel, int boundary, Meter meter, int unit) noexcept
{
    const auto ticks = boundaryAfter (lastTick (pattern, channel), boundary == ChannelLoop::nextBar ? ChannelLoop::nextBar : ChannelLoop::nextBeat, meter);
    unit = unit > 0 ? unit : ticksPerStep;
    return (int) std::max<std::int64_t> (1, (ticks + unit / 2) / unit); // (a row's own step: the nearest whole count)
}

void expandChannel (Pattern& pattern, int channel, std::int64_t length, std::int64_t patternLength)
{
    if (length <= 0 || length >= patternLength)
        return;
    std::vector<Note> source;
    std::vector<Note> kept;
    kept.reserve (pattern.notes.size());
    for (const auto& n : pattern.notes)
        (n.channel != channel ? kept : source).push_back (n);
    // (round 190y6: the row's repeats from the pure expansion, rowgrid::expandRow; FL plays only the notes before the
    // loop point, FUN_01064140)
    for (auto& n : rowgrid::expandRow (source, length, patternLength))
        kept.push_back (std::move (n));
    pattern.notes = std::move (kept);
    pattern.sortNotes();
}

void expandPattern (Pattern& pattern, Meter meter, const std::vector<int>& units)
{
    if (! pattern.loopOn)
        return;
    const auto patternLength = pattern.effectiveLength (meter);
    // one pass: each channel's last tick, then its loop length (O(notes), not O(channels × notes); the engine
    // snapshot runs this on every edit)
    int maxChannel = -1;
    for (const auto& n : pattern.notes)
        maxChannel = std::max (maxChannel, n.channel);
    if (maxChannel < 0)
    {
        pattern.loopOn = false;
        return;
    }
    std::vector<std::int64_t> last ((std::size_t) maxChannel + 1, -1);
    std::vector<char> present ((std::size_t) maxChannel + 1, 0), notStep ((std::size_t) maxChannel + 1, 0);
    for (const auto& n : pattern.notes)
    {
        if (n.channel < 0)
            continue;
        present[(std::size_t) n.channel] = 1;
        if (! rowgrid::isRowStep (n, rowgrid::unitOf (units, n.channel))) // as isStepChannel
            notStep[(std::size_t) n.channel] = 1;
        if (! n.muted)
            last[(std::size_t) n.channel] = std::max (last[(std::size_t) n.channel], n.start + std::max<std::int64_t> (n.length - 1, 0));
    }
    std::vector<std::int64_t> length ((std::size_t) maxChannel + 1, 0);
    bool any = false;
    for (int c = 0; c <= maxChannel; ++c)
    {
        if (! present[(std::size_t) c])
            continue;
        const auto* entry = findEntry (pattern, c);
        const auto setting = entry != nullptr ? entry->setting
                           : pattern.loopMode == RackLoopMode::all || (pattern.loopMode == RackLoopMode::steps && ! notStep[(std::size_t) c])
                               ? (int) ChannelLoop::nextBar
                               : (int) ChannelLoop::dontLoop; // = effectiveSetting
        std::int64_t l = 0;
        if (setting != ChannelLoop::dontLoop && patternLength > 0)
        {
            const auto unit = rowgrid::unitOf (units, c); // (round 190y6: the row's own step)
            l = setting > 0 ? (std::int64_t) setting * unit : boundaryAfter (last[(std::size_t) c], setting, meter, unit);
            l = std::min (l, patternLength);
            if (l <= 0)
                l = patternLength;
        }
        if (l > 0 && l < patternLength)
        {
            length[(std::size_t) c] = l;
            any = true;
        }
    }
    if (any)
    {
        std::vector<Note> out;
        out.reserve (pattern.notes.size() * 2);
        for (const auto& n : pattern.notes)
        {
            const auto l = n.channel >= 0 ? length[(std::size_t) n.channel] : 0;
            if (l <= 0)
            {
                out.push_back (n);
                continue;
            }
            if (n.start >= l) // FL plays only the notes before the loop point (FUN_01064140)
                continue;
            for (std::int64_t offset = 0; n.start + offset < patternLength; offset += l)
            {
                auto copy = n;
                copy.start += offset;
                if (offset > 0)
                    copy.length = std::min (copy.length, patternLength - copy.start);
                out.push_back (copy);
            }
        }
        pattern.notes = std::move (out);
        pattern.sortNotes();
    }
    if (pattern.setLength() <= 0) // (round 190uf: a draft length with notes is automatic)
        pattern.lengthTicks = patternLength, pattern.draftLength = false; // the repeats never make an automatic length longer
    pattern.loopOn = false;
}

void expandSong (Song& song)
{
    const auto units = rowgrid::units (song); // (round 190y6: empty while no row has a step length of its own)
    for (auto& p : song.patterns)
        expandPattern (p, song.meter(), units);
}

std::vector<int> loopingChannels (const Pattern& pattern, Meter meter, const std::vector<int>& units)
{
    std::vector<int> out;
    if (! pattern.loopOn)
        return out;
    const auto patternLength = pattern.effectiveLength (meter);
    std::vector<int> channels;
    for (const auto& n : pattern.notes)
        if (std::find (channels.begin(), channels.end(), n.channel) == channels.end())
            channels.push_back (n.channel);
    std::sort (channels.begin(), channels.end());
    for (auto c : channels)
    {
        const auto unit = rowgrid::unitOf (units, c);
        const auto length = loopLength (pattern, c, effectiveSetting (pattern, c, unit), patternLength, meter, unit);
        if (length > 0 && length < patternLength)
            out.push_back (c);
    }
    return out;
}

bool burnChannel (Pattern& pattern, int channel, Meter meter, int unit)
{
    if (! pattern.loopOn || ! hasNotes (pattern, channel))
        return false;
    const auto setting = effectiveSetting (pattern, channel, unit);
    if (setting == ChannelLoop::dontLoop)
        return false;
    const auto patternLength = pattern.effectiveLength (meter);
    const auto length = loopLength (pattern, channel, setting, patternLength, meter, unit);
    const auto auto_ = pattern.setLength() <= 0; // (round 190uf: setLength)
    if (length > 0 && length < patternLength)
        expandChannel (pattern, channel, length, patternLength);
    // (FL's burn: the loop point becomes "Don't loop", FUN_012cf150)
    setSetting (pattern, channel, ChannelLoop::dontLoop);
    if (auto_ && pattern.effectiveLength (meter) != patternLength)
        pattern.lengthTicks = patternLength, pattern.draftLength = false;
    return true;
}

int burnChannels (Pattern& pattern, const std::vector<int>& channels, Meter meter, const std::vector<int>& units)
{
    int burnt = 0;
    const auto list = channels.empty() ? loopingChannels (pattern, meter, units) : channels;
    for (auto c : list)
        if (burnChannel (pattern, c, meter, rowgrid::unitOf (units, c)))
            ++burnt;
    return burnt;
}

std::string settingText (int setting)
{
    switch (setting)
    {
        case ChannelLoop::dontLoop: return "...";
        case ChannelLoop::nextStep: return "Step";
        case ChannelLoop::nextBeat: return "Beat";
        case ChannelLoop::nextBar: return "Bar";
        default: return std::to_string (setting);
    }
}

void removeChannel (Pattern& pattern, int channel)
{
    auto& loops = pattern.channelLoops;
    loops.erase (std::remove_if (loops.begin(), loops.end(), [channel] (const ChannelLoop& l) { return l.channel == channel; }), loops.end());
    for (auto& l : loops)
        if (l.channel > channel)
            --l.channel;
}

void remapChannels (Pattern& pattern, const std::vector<int>& newIndexOf)
{
    for (auto& l : pattern.channelLoops)
        if (l.channel >= 0 && l.channel < (int) newIndexOf.size())
            l.channel = newIndexOf[(std::size_t) l.channel];
}
} // namespace lynx::channelloops
