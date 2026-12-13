#pragma once

// Round 190xh (0.1.35, audit W2 gap #2): the key of audio, for Analyse sample, the clip menu's Loop key › Detect, the
// Browser's loop analysis and the Simple layout's drops. LYNX's own implementation of the profile method (references in
// KeyDetect.cpp): the recording's harmonic pitch class profile (core/AudioFeatures: spectral peaks, tuning, harmonic
// weighting), averaged over the audio, correlated with major and minor key profiles on the 12 roots.
//
// It always names the most likely key when the audio has pitched content, with a confidence; `sure` says whether the
// confidence is high enough to act on without asking (the panels show "unsure" otherwise). Drums, noise and silence
// get no key.

#include <array>
#include <optional>

#include "core/AudioFeatures.h"
#include "core/KeyFollow.h"

namespace lynx::keydetect
{
enum class Profile
{
    krumhansl, // Krumhansl & Kessler 1982
    temperley, // Temperley 2007 (Kostka–Payne corpus)
    sapp,      // Sapp 2011, simple weights
    lynx       // LYNX's own (round 190xh): fitted to labelled recordings (a dev set kept apart from the test set)
};

struct Options
{
    Profile profile = Profile::lynx;
    double maxSeconds = 240.0;      // the audio read (from the start); long songs rarely change their key's evidence after it
    features::ChromaOptions chroma;
    bool frameNormalise = true;     // each frame's profile scaled to a maximum of 1 before averaging (every moment counts the same)
    double silenceDb = -50.0;       // frames this far under the loudest are left out
    double bassWeight = 0.5;        // the bass profile added with this weight (each frame's maximum 1, as the pitch profile)
    double compress = 1.0;          // the averaged profile raised to this power (1: none)
    double minPitched = 0.02;       // the profile's peak over its mean, relative: below = no pitched content (no key)
    float sureConfidence = 0.35f;   // `sure` from this confidence on
    int minPitchClasses = 4;        // fewer pitch classes of 5 % each: not sure (a note, an interval)
    int minChords = 2;              // fewer different sets of the three strongest pitch classes: not sure (one held chord)
};

struct Result
{
    std::optional<keyfollow::LoopKey> key; // nullopt: no pitched content
    float confidence = 0.0f;               // 0..1: how far the best key stands above the next one of other notes
    bool sure = false;                     // confidence >= Options::sureConfidence
    float correlation = 0.0f, margin = 0.0f;
    std::array<float, 24> scores {};       // the 24 keys' correlations: C major … B major, then C minor … B minor
    std::array<float, 12> chroma {};       // the averaged profile, C first, sum 1
    double tuningCents = 0.0;
};

Result detect (const features::Mono& audio, const Options& options = {}, const features::Cancelled& cancelled = {});

// The profile values (major then minor, tonic first): tests and the accuracy tool.
const std::array<double, 12>& profileMajor (Profile p);
const std::array<double, 12>& profileMinor (Profile p);

// The key detector's answer in keyfollow's form (correlation, margin, chroma; the key even when not sure).
keyfollow::Detection asDetection (const Result& r);
} // namespace lynx::keydetect
