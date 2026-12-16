#pragma once

// Round 190xh (0.1.35, audit W2 gap #2): onsets (the starts of hits and notes) for LYNX's own slicers — the Channel
// Rack's "Slice sample", Slice to Drum Rack, the Playlist's "Slice to New MIDI Track", Fruity Slicer's slicing and the
// Audio editor's Auto-slice. FL's own auto-slicer law (core/FlAutoSlicer: Slicex on load, Granulizer) is not this one.
// The curve is SuperFlux with adaptive whitening (core/AudioFeatures); the peaks are picked against a moving mean with a
// threshold the sensitivity sets.

#include <cstdint>
#include <vector>

#include "core/AudioFeatures.h"

namespace lynx::onsetdetect
{
struct Options
{
    float sensitivity = 0.5f;      // 0..1: higher = more onsets (softer hits kept)
    double minGapSeconds = 0.03;   // two onsets at least this far apart
    features::FluxOptions flux;
    double leadSeconds = 0.002;    // each onset placed this much before the attack (a slice keeps its whole attack)
    // (round 190xh) each onset moved to where its attack begins in the samples: within half an analysis window of the
    // curve's peak, the loudest moment, then back to where the level rises past `refineRise` of the way from the floor
    // before it (0: off; the curve's own timing then, which runs early on the first hit after a silence)
    double refineRise = 0.35;
};

struct Onset
{
    std::int64_t frame = 0;
    float strength = 0.0f; // the curve's height there, relative to its scale (about 0..2)
};

// Onsets of `audio` (ascending frames; the first may be > 0). Empty for silence or when cancelled.
std::vector<Onset> detect (const features::Mono& audio, const Options& options = {}, const features::Cancelled& cancelled = {});

// Round 190zk-C (slice preview): detect() in two steps, so a dialog that moves the sensitivity picks again on the same
// curve without computing it again. detect (a, o) == pick (a, curveOf (a, o), o), exactly. `options.flux` is read by
// curveOf only; pick reads the rest.
struct Curve
{
    features::Flux flux;
    double scale = 0.0; // the mean of the curve's strongest 5 %; 0 = silence
};
Curve curveOf (const features::Mono& audio, const Options& options = {}, const features::Cancelled& cancelled = {});
std::vector<Onset> pick (const features::Mono& audio, const Curve& curve, const Options& options = {});

// The strongest `count` of `onsets`, in time order (a slicer with a fixed number of pads keeps the clearest hits
// rather than the first ones).
std::vector<Onset> strongest (std::vector<Onset> onsets, std::size_t count);

// The threshold the sensitivity gives, in units of the curve's scale (exposed for tests and the accuracy tool).
double thresholdFor (float sensitivity) noexcept;
} // namespace lynx::onsetdetect
