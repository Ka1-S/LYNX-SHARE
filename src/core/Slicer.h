#pragma once

// Transient detection for slicing loops: the Channel Rack's "Slice sample", Slice to Drum Rack, Slice to New MIDI Track
// and Fruity Slicer (LYNX's own detector; Slicex and Granulizer use FL's law, core/FlAutoSlicer). Since round 190xh:
// core/OnsetDetect.

#include <vector>

#include "core/Instruments.h"
#include "core/OnsetDetect.h"

namespace lynx
{
// Slice starts, as fractions of the sample (the first is always 0). `sensitivity` 0..1:
// higher = more slices. At most `maxSlices` (the strongest hits when there are more).
std::vector<float> detectSlices (const SampleData& sample, float sensitivity = 0.5f, int maxSlices = 64);

// Round 190zk-C (slice preview before the slices are made): the onset curve of `sample` once, then the slices for any
// sensitivity from it. detectSlices (s, x, n) == detectSlices (s, sliceCurve (s), x, n), exactly.
onsetdetect::Curve sliceCurve (const SampleData& sample, const features::Cancelled& cancelled = {});
std::vector<float> detectSlices (const SampleData& sample, const onsetdetect::Curve& curve, float sensitivity, int maxSlices = 64);
} // namespace lynx
