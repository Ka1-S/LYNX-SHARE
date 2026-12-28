// Round 192b: a slow disk that works is not called silent (core/DiskPatience.h).
#include "core/DiskPatience.h"

TEST (diskpatience192b_when_a_disk_counts_as_silent)
{
    using lynx::diskpatience::silent;
    // nothing answered yet: five seconds from the question
    CHECK (! silent (14999, 10000, 0, 5000));
    CHECK (silent (15000, 10000, 0, 5000));
    // it has answered something: fifteen from the last answer
    CHECK (! silent (27999, 10000, 13000, 5000));
    CHECK (silent (28000, 10000, 13000, 5000));
    // an answer from before the question (an earlier question's): counted from the question
    CHECK (! silent (24999, 10000, 9000, 5000));
    CHECK (silent (25000, 10000, 9000, 5000));
    // the other thread's stamp one millisecond ahead of this one's clock: no silence (unsigned, the difference became 49 days)
    CHECK (! silent (13000, 10000, 13001, 5000));
    CHECK (! silent (10000, 10001, 0, 5000));
}
