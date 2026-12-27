// Round 192f: alsPointTicks (core/AlsImport.h) = the scan it replaces: at every tick, is there a point of the envelope whose
// place in the pass, rounded to a tick, is this one. The import writes an event there whatever the value does.
namespace als192f
{
bool asTheScan (const std::vector<std::pair<double, float>>& points, double from, double to, std::int64_t t0)
{
    const auto ticksOf = [] (double beats) { return (std::int64_t) std::llround (std::clamp (std::isfinite (beats) ? beats : 0.0, -1e9, 1e9) * lynx::ppq); };
    const auto ticks = lynx::alsPointTicks (points, from, t0);
    if (ticks.size() != points.size() || ! std::is_sorted (ticks.begin(), ticks.end()))
        return false;
    const auto t1 = t0 + ticksOf (to - from);
    for (auto t = t0 - 3; t <= t1 + 3; ++t)
        if (std::binary_search (ticks.begin(), ticks.end(), t)
            != std::any_of (points.begin(), points.end(), [&] (const auto& p) { return ticksOf (p.first - from) + t0 == t; }))
            return false;
    return true;
}
} // namespace als192f

TEST (als192f_an_envelopes_points_are_found_as_the_scan_found_them)
{
    using als192f::asTheScan;
    const auto tick = 1.0 / lynx::ppq;
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    for (const std::int64_t t0 : { (std::int64_t) 0, (std::int64_t) 17, (std::int64_t) 7680 })
        for (const double from : { 0.0, 0.25, 1.0 / 3.0 })
        {
            CHECK (asTheScan ({}, from, from + 2.0, t0));
            CHECK (asTheScan ({ { from + 1.0, 0.1f }, { from + 1.0, 0.9f }, { from + 1.0, 0.5f } }, from, from + 2.0, t0)); // at the very same place
            CHECK (asTheScan ({ { from + 1.0, 0.1f }, { from + 1.0 + 1e-9, 0.9f }, { from + 1.0 + 0.49 * tick, 0.2f }, { from + 1.0 + 0.5 * tick, 0.4f },
                                { from + 1.0 + 0.51 * tick, 0.3f }, { from + 1.0 + tick, 0.8f } }, from, from + 2.0, t0)); // very close together, on both sides of a half tick
            CHECK (asTheScan ({ { from, 0.1f }, { from + 0.4 * tick, 0.3f }, { from + 2.0 - 0.4 * tick, 0.7f }, { from + 2.0, 0.9f } }, from, from + 2.0, t0)); // the clip's edges
            CHECK (asTheScan ({ { from - 0.6 * tick, 0.1f }, { from - 0.4 * tick, 0.2f }, { from + 2.0 + 0.4 * tick, 0.8f }, { from + 9.0, 0.9f } }, from, from + 2.0, t0)); // just and far outside
            CHECK (asTheScan ({ { from + 1.5, 0.1f }, { from + 0.5, 0.9f }, { nan, 0.4f }, { 1e300, 0.2f } }, from, from + 2.0, t0)); // out of order, no numbers
        }
    std::mt19937 rng (1920);
    int differ = 0;
    for (int k = 0; k < 3000; ++k)
    {
        const auto from = (double) (rng() % 1000) / 960.0, to = from + (double) (1 + rng() % 1500) / 960.0;
        std::vector<std::pair<double, float>> points;
        auto at = from - 0.2;
        for (int i = 0, n = (int) (rng() % 40); i < n; ++i, at += rng() % 3 == 0 ? 0.0 : (double) (rng() % 20000) / 200000.0)
            points.push_back ({ at, 0.5f });
        differ += asTheScan (points, from, to, (std::int64_t) (rng() % 5000)) ? 0 : 1;
    }
    CHECK (differ == 0);
}
