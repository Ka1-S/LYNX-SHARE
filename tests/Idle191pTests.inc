// Round 191p (the 0.1.35 idle regression vs 0.1.34): the toolbar's RAM readout listed every process of the system every
// 2 s to find LYNX's helpers (on Windows ~23 M cycles a listing: 0.3 % of a core with the empty project at rest). It now
// lists again only when the tree can have changed (core/TreeListing.h). The readout end to end (a program started through
// juce::ChildProcess, JUCE fix 510's count, lists again; nothing started, no listing) is the self-test "round191p".

#include "core/TreeListing.h"

TEST (idle191p_tree_listed_at_the_first_read)
{
    CHECK (lynx::treelisting::due (false, false, 0, 0, 0));
}

TEST (idle191p_tree_not_listed_again_at_rest)
{
    // the old cadence (every 2 s) and anything under the quiet interval: no listing while nothing started
    for (const std::uint32_t ms : { 0u, 2001u, 10000u, lynx::treelisting::quietMs - 1 })
        CHECK (! lynx::treelisting::due (true, false, 7, 7, ms));
}

TEST (idle191p_tree_listed_after_a_start_at_once)
{
    CHECK (lynx::treelisting::due (true, false, 8, 7, 0));
    CHECK (lynx::treelisting::due (true, false, 0, 0xffffffffu, 5)); // (the count wrapped)
}

TEST (idle191p_tree_listed_on_the_quiet_interval_and_when_fresh)
{
    CHECK (lynx::treelisting::due (true, false, 3, 3, lynx::treelisting::quietMs));
    CHECK (lynx::treelisting::due (true, true, 3, 3, 0)); // (the memory breakdown)
    CHECK (lynx::treelisting::quietMs >= 10000);       // (a listing costs ~6.5 ms on Windows: at most 0.065 % of a core)
}
