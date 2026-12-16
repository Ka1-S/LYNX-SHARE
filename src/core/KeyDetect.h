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
#include <vector>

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

// --- round 190zk-C (ledger D-keyDetect:4.0:b54724): the keys a listener would also consider -----------------------------
// A profile detector's errors are mostly the keys next to the answer (the MIREX key score gives them partial credit for
// that reason): the relative key (the same notes), the fifth above and below (one note apart) and the parallel key (the
// same root). `alternatives` lists those of `shown` (the key the panel shows: the detector's, or the loop detector's) in
// the order the detector's correlations rank them, at most `count`, each with its correlation and how close it came to
// the shown key's (1 = as likely, 0 = `spread` or more below it). A result without a key (or without scores) gives none.
enum class Relation { relative, fifthUp, fifthDown, parallel };
struct Alternative
{
    keyfollow::LoopKey key;
    Relation relation = Relation::relative;
    float correlation = 0.0f;
    float closeness = 0.0f; // 0..1
};
std::vector<Alternative> alternatives (const Result& r, const keyfollow::LoopKey& shown, int count = 2, float spread = 0.25f);
// "relative", "fifth up", "fifth down", "parallel" (English; the UI translates them)
const char* relationName (Relation relation) noexcept;
// The key of `relation` to `key` (C major: relative A minor, fifth up G major, fifth down F major, parallel C minor)
keyfollow::LoopKey related (const keyfollow::LoopKey& key, Relation relation) noexcept;

// Round 190zk-C (ledger D-analyseSample:4.0:50b43f): the key per section of a longer recording, to check whether it
// changes (a modulation, a bridge). Sections of `sectionSeconds` (the last one takes the rest when it is shorter than
// half of that); each reads the detector on its own audio. Fewer than two sections: none.
struct Section
{
    double start = 0.0, seconds = 0.0;
    std::optional<keyfollow::LoopKey> key; // nullopt: no pitched content there
    float confidence = 0.0f;
    bool sure = false;
};
std::vector<Section> sections (const features::Mono& audio, double sectionSeconds = 20.0, const Options& options = {},
                               const features::Cancelled& cancelled = {});
} // namespace lynx::keydetect
