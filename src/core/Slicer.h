#pragma once

// Transient detection for slicing loops: the Channel Rack's "Slice sample", Slice to Drum Rack, Slice to New MIDI Track
// and Fruity Slicer (LYNX's own detector; Slicex and Granulizer use FL's law, core/FlAutoSlicer). Since round 190xh:
// core/OnsetDetect.

#include <vector>

#include "core/Instruments.h"

namespace lynx
{
// Slice starts, as fractions of the sample (the first is always 0). `sensitivity` 0..1:
// higher = more slices. At most `maxSlices` (the strongest hits when there are more).
std::vector<float> detectSlices (const SampleData& sample, float sensitivity = 0.5f, int maxSlices = 64);
} // namespace lynx
