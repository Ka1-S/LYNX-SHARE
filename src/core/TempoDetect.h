#pragma once

// Tempo detection of audio (FL's audio clip "Detect tempo", behaviour from its manual; the method is LYNX's own,
// REA round 153). Since round 190xh (0.1.35, audit W2 gap #2): three onset curves (spectral flux of the whole band, of
// the bass and of the highs, core/AudioFeatures), their autocorrelations, tempo candidates from a comb over the whole
// band's (and their 2:1, 3:2, 4:3 relatives), each scored on how the three curves agree with it (the bass's pulse, a
// backbeat, what lies between the beats) and a preference for tempos near 120 BPM — the weights fitted to labelled
// recordings kept apart from the test set; then a fine reading over many beats and a snap to the sample's length when
// the sample is a loop of whole beats.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace lynx
{
struct SampleData;
}

namespace lynx::tempodetect
{
struct Options
{
    double minBpm = 70.0, maxBpm = 180.0; // the range the result is folded into
    bool wholeBpm = false;                // FL 2024's "ignore decimals": round the result to a whole BPM
    bool snapToLength = true;             // a loop of whole beats: the tempo that fits its length exactly
    std::function<bool()> cancelled;      // (a worker's Cancel) true: stop, no result
};

struct Result
{
    double bpm = 0.0;        // 0 = no tempo found (silence, too short, no pulse)
    double confidence = 0.0; // 0..1: how much the pulse stands out (a clear beat vs none; gates loop tempo sync)
    double certainty = 0.0;  // 0..1: how sure the detector is of this tempo against its half / double / 2:3 relatives
    double beats = 0.0;      // the sample's length in beats at `bpm`
};

// `left` / `right` (right may be null = mono) with `frames` frames at `sampleRate`.
Result detect (const float* left, const float* right, std::size_t frames, double sampleRate, const Options& options = {});

// The detector before round 190xh (one band-energy curve, a comb with a mild preference for the middle of the range;
// GiantSteps tempo Acc1 48.7 %): kept for comparisons (tests, tools/loop_accuracy.cpp). `cancelled` is not read.
Result detectLegacy (const float* left, const float* right, std::size_t frames, double sampleRate, const Options& options = {});

// The onset-strength curve (one value per hop of `hopSeconds`), exposed for tests.
std::vector<float> onsetCurve (const float* left, const float* right, std::size_t frames, double sampleRate, double hopSeconds);

// "Fit to tempo" of a whole sample (issue #32 #7): clipops::fitBeats with the WAV's ACID beats, else the tempo detected
// in it (samples up to 2 minutes), else its power-of-two length at `bpm`. 0 for no sample.
float fitBeatsOf (const SampleData* sample, double bpm);
} // namespace lynx::tempodetect
