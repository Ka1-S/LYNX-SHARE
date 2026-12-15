#include "core/OnsetDetect.h"

#include <algorithm>
#include <cmath>

namespace lynx::onsetdetect
{
double thresholdFor (float sensitivity) noexcept
{
    // geometric: 0 → 0.30, 0.5 → 0.055, 1 → 0.01 of the curve's scale (0.05–0.08 measured best on drum grooves, round 190xh)
    const auto s = std::clamp ((double) sensitivity, 0.0, 1.0);
    return 0.3 * std::pow (0.01 / 0.3, s);
}

std::vector<Onset> strongest (std::vector<Onset> onsets, std::size_t count)
{
    if (onsets.size() <= count)
        return onsets;
    std::stable_sort (onsets.begin(), onsets.end(), [] (const Onset& a, const Onset& b) { return a.strength > b.strength; });
    onsets.resize (count);
    std::sort (onsets.begin(), onsets.end(), [] (const Onset& a, const Onset& b) { return a.frame < b.frame; });
    return onsets;
}

Curve curveOf (const features::Mono& audio, const Options& o, const features::Cancelled& cancelled)
{
    Curve c;
    c.flux = features::flux (audio, o.flux, cancelled);
    if (c.flux.curve.size() < 8)
        return c;
    // the curve's scale: the mean of its strongest 5 % (one loud hit does not set it, a quiet take is read as loud)
    auto sorted = c.flux.curve;
    const auto top = std::max<std::size_t> (1, sorted.size() / 20);
    std::nth_element (sorted.begin(), sorted.begin() + (std::ptrdiff_t) (sorted.size() - top), sorted.end());
    double scale = 0.0;
    for (auto i = sorted.size() - top; i < sorted.size(); ++i)
        scale += sorted[i];
    scale /= (double) top;
    c.scale = scale;
    return c;
}

std::vector<Onset> detect (const features::Mono& audio, const Options& o, const features::Cancelled& cancelled)
{
    return pick (audio, curveOf (audio, o, cancelled), o);
}

std::vector<Onset> pick (const features::Mono& audio, const Curve& c, const Options& o)
{
    std::vector<Onset> out;
    const auto& f = c.flux;
    if (f.curve.size() < 8)
        return out;
    const auto scale = c.scale;
    if (scale <= 1.0e-9)
        return out;
    features::PickOptions p;
    p.delta = thresholdFor (o.sensitivity) * scale;
    p.combine = o.minGapSeconds;
    const auto rate = audio.sampleRate > 0.0 ? audio.sampleRate : 44100.0;
    const auto last = (std::int64_t) audio.frames - 1;
    // the attack: the level in blocks of ~0.7 ms (their peak), the loudest block near the curve's peak, then back to where
    // the level first rose past refineRise of the way from the floor before it (Bello et al. 2005, "A tutorial on onset
    // detection in music signals", IEEE TSAP 13(5): onset time vs. the transient's start)
    const auto attackOf = [&] (std::int64_t at) {
        const auto block = std::max<std::int64_t> (8, (std::int64_t) std::llround (0.000725 * rate));
        const auto half = (std::int64_t) std::llround (0.5 * o.flux.windowSeconds * rate);
        const auto level = [&] (std::int64_t b) {
            float m = 0.0f;
            for (auto k = b * block; k < (b + 1) * block && k <= last; ++k)
                m = std::max (m, std::abs (audio.at ((std::size_t) std::max<std::int64_t> (0, k))));
            return m;
        };
        const auto from = std::max<std::int64_t> (0, (at - half) / block), to = std::min (last / block, (at + half) / block);
        auto peakBlock = from;
        auto peak = 0.0f;
        for (auto b = from; b <= to; ++b)
            if (const auto v = level (b); v > peak)
                peak = v, peakBlock = b;
        auto floor = peak;
        for (auto b = std::max<std::int64_t> (0, peakBlock - 2 * half / block); b < peakBlock; ++b)
            floor = std::min (floor, level (b));
        const auto rise = floor + (float) o.refineRise * (peak - floor);
        auto b = peakBlock;
        while (b > 0 && b > peakBlock - 2 * half / block && level (b - 1) > rise)
            --b;
        return b * block;
    };
    for (const auto i : features::pickPeaks (f.curve, f.hopSeconds, p))
    {
        auto seconds = (double) i * f.hopSeconds + f.latencySeconds;
        if (o.refineRise > 0.0)
            seconds = (double) attackOf ((std::int64_t) std::llround (seconds * rate)) / rate;
        seconds -= o.leadSeconds;
        const auto frame = std::clamp<std::int64_t> ((std::int64_t) std::llround (seconds * rate), 0, last);
        if (out.empty() || frame > out.back().frame)
            out.push_back ({ frame, (float) (f.curve[i] / scale) });
    }
    return out;
}
} // namespace lynx::onsetdetect
