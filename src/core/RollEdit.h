#pragma once
#include "core/Song.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// Shift+drag where notes meet: the ones ending there grow as the ones starting there shrink, in any row (so chords too)
namespace lynx::rolledit
{
struct Join
{
    std::vector<int> left, right; // notes ending at the join, notes starting at it
    bool valid() const { return ! left.empty() && ! right.empty(); }
};

// The join at the right (or left) edge of `hit`. `only`, when not empty, limits it to those notes
inline Join find (const std::vector<Note>& notes, int hit, bool onRight, const std::vector<int>& only = {})
{
    const auto& a = notes[(std::size_t) hit];
    const auto tick = onRight ? a.start + a.length : a.start;
    Join join;
    for (int i = 0; i < (int) notes.size(); ++i)
    {
        if (! only.empty() && std::find (only.begin(), only.end(), i) == only.end())
            continue;
        const auto& n = notes[(std::size_t) i];
        if (n.start + n.length == tick)
            join.left.push_back (i);
        else if (n.start == tick)
            join.right.push_back (i);
    }
    return join;
}

// Moves the join to `tick`; `picked` holds the left notes first, `lefts` of them. Every note keeps at least
// `minimum` (or its own length, if shorter)
inline void moveJoin (std::vector<Note>& picked, std::size_t lefts, std::int64_t tick, std::int64_t minimum)
{
    const auto from = picked[lefts].start;
    auto lowest = from - picked[0].length, highest = from + picked[lefts].length;
    for (std::size_t i = 0; i < picked.size(); ++i)
    {
        const auto& n = picked[i];
        const auto keep = std::min<std::int64_t> (minimum, n.length);
        if (i < lefts)
            lowest = i == 0 ? n.start + keep : std::max<std::int64_t> (lowest, n.start + keep);
        else
            highest = i == lefts ? n.start + n.length - keep : std::min<std::int64_t> (highest, n.start + n.length - keep);
    }
    const auto to = std::clamp<std::int64_t> (tick, lowest, highest);
    for (std::size_t i = 0; i < picked.size(); ++i)
    {
        auto& n = picked[i];
        if (i < lefts)
            n.length = to - n.start;
        else
        {
            n.length = n.start + n.length - to;
            n.start = to;
        }
    }
}
} // namespace lynx::rolledit
