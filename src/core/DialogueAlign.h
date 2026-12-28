#pragma once

// Dialogue and vocal alignment (round 174d, ADR; rebuilt in round 192f for #550): time-aligns a recorded take to a guide
// (the original line, the lead vocal), offline. LYNX's own algorithm. Both signals become frames every 10 ms (30 ms Hann
// windows, 24 mel bands in dB above the recording's own noise floor): the spectrum's smoothed shape, its change and the
// level. Dynamic time warping finds the cheapest path, where leaving the present offset costs something, so held notes,
// noise and a take that is already in time keep their own timing. Between the guide's events (syllables starting,
// ending, changing) the offset runs straight. The map gives a take time for each guide time.
// Timing only: nothing of the guide's pitch, level or tone goes into the take. The take is rendered along the map by the
// Vocal stretch (core/TimeStretch), or only moved when one offset fits all of it.
// No JUCE here (tests/Video174dTests.inc, tests/VocalAlign192fTests.inc).

#include <atomic>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace lynx::align
{
struct Options
{
    double maxShift = 1.0;   // seconds the take may run ahead of / behind the guide anywhere (the DTW band)
    double maxRate = 2.0;    // the warp's local speed stays in [1 / maxRate, maxRate]
    double smoothing = 0.02; // seconds of path smoothing
    double strength = 1.0;   // 0 = no change, 1 = follow the guide fully
    // sync points the user set by hand: (guide seconds, take seconds) that belong together. The path goes through each and is
    // matched section by section between them, each looking maxShift beyond the offsets of its two ends; outwards it changes the
    // map up to where that agrees with the one without the point. In order in both,
    // and no faster than maxRate from one to the next; one that is not is left out (Map::fixed has those that hold).
    std::vector<std::pair<double, double>> fixed;
    const std::atomic<bool>* stop = nullptr; // true: give up soon, the map is empty then (a window that closes)
};

struct Map
{
    std::vector<std::pair<double, double>> points; // (guide seconds, take seconds), increasing in both
    std::vector<float> loud; // per point: how loud the take is there (0 ... 1, its own level), from align()
    std::vector<std::pair<double, double>> fixed; // the sync points it goes through, exactly
    double takeAt (double guideSeconds) const noexcept;
    bool empty() const noexcept { return points.size() < 2; }
};

// Mono signals at `sampleRate`
Map align (const std::vector<float>& guide, const std::vector<float>& take, double sampleRate, const Options& options = {});

// The same in two steps, for one guide and many takes: a signal's frames, most of the work (nullptr: `stop` turned true)
struct Track;
std::shared_ptr<const Track> analysed (const std::vector<float>& signal, double sampleRate, const std::atomic<bool>* stop = nullptr);
Map align (const Track& guide, const Track& take, const Options& options = {});

// How late the whole take would be if one offset had to do, looked for up to `most` seconds either way: to tell the user
// that a take lies further off than Options::maxShift lets align() look. 0 unless that offset lies beyond `within` seconds
// and fits clearly better than every one inside. ONLY for telling: nothing may use it to decide what is aligned, or how much.
double furtherOff (const Track& guide, const Track& take, double within, double most = 2.0, const std::atomic<bool>* stop = nullptr);
// The take rendered along the map: `outLength` samples (the guide's length), sample i plays the take at map.takeAt (i / sr)
std::vector<float> warp (const std::vector<float>& take, double sampleRate, const Map& map, std::size_t outLength);

// How late the take is as a whole (seconds, negative = early): the middle of its offsets, weighted by its own loudness
double lateness (const Map& map);

// What the user asks of a finished map (round 192f, Vocal Align's controls): no new analysis
struct Shape
{
    double tightness = 1.0; // the share of the differences beside the lateness that goes (the lateness always goes)
    double maxRate = 2.0;   // as Options::maxRate
    double most = 0.0;      // seconds nothing moves further than, beyond what the sync points beside it ask for (0: as the map has it; align() itself looks at least 80 ms far)
    std::vector<std::pair<double, double>> keep; // guide seconds where the take stays where it was recorded
    // (Map::fixed holds at any tightness, which works as ever from syncReach seconds away)
};
constexpr double syncReach = 0.3;
Map shaped (const Map& map, const Shape& shape);

// The same map with as few points as stay within `tolerance` seconds of it (about one per event: warp markers)
Map simplified (const Map& map, double tolerance);
constexpr double hopSeconds = 0.010;
} // namespace lynx::align
