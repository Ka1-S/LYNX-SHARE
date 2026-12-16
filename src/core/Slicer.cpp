#include "core/Slicer.h"

#include "core/AudioFeatures.h"
#include "core/OnsetDetect.h"

#include <algorithm>
#include <cmath>

namespace lynx
{
namespace
{
bool sliceable (const SampleData& sample) noexcept
{
    return sample.frames() >= 2048 && sample.sampleRate > 0.0;
}

features::Mono monoOf (const SampleData& sample) noexcept
{
    return { sample.leftData(), sample.isStereo() ? sample.rightData() : nullptr, sample.frames(), sample.sampleRate };
}
} // namespace

onsetdetect::Curve sliceCurve (const SampleData& sample, const features::Cancelled& cancelled)
{
    if (! sliceable (sample))
        return {};
    return onsetdetect::curveOf (monoOf (sample), {}, cancelled);
}

std::vector<float> detectSlices (const SampleData& sample, const onsetdetect::Curve& curve, float sensitivity, int maxSlices)
{
    std::vector<float> slices { 0.0f };
    const auto frames = sample.frames();
    if (! sliceable (sample) || maxSlices <= 1)
        return slices;
    // round 190xh (audit W2 gap #2): SuperFlux onsets with adaptive whitening (core/OnsetDetect) instead of the energy
    // rise of 5 ms windows: E-GMD drum grooves, onset F1 at ± 25 ms 0.44 -> 0.83 (dev set)
    onsetdetect::Options o;
    o.sensitivity = std::clamp (sensitivity, 0.0f, 1.0f);
    auto onsets = onsetdetect::pick (monoOf (sample), curve, o);
    // the first slice is the sample's start: an onset within 30 ms of it is that slice
    const auto skip = (std::int64_t) std::llround (0.03 * sample.sampleRate);
    onsets.erase (std::remove_if (onsets.begin(), onsets.end(), [skip] (const onsetdetect::Onset& x) { return x.frame < skip; }), onsets.end());
    // more hits than slices: the strongest ones
    for (const auto& x : onsetdetect::strongest (std::move (onsets), (std::size_t) (maxSlices - 1)))
        slices.push_back ((float) ((double) x.frame / (double) frames));
    return slices;
}

std::vector<float> detectSlices (const SampleData& sample, float sensitivity, int maxSlices)
{
    if (! sliceable (sample) || maxSlices <= 1)
        return { 0.0f };
    return detectSlices (sample, sliceCurve (sample), sensitivity, maxSlices);
}
} // namespace lynx
