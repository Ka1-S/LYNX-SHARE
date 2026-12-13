#pragma once

// Round 190xh (0.1.35, audit W2 gap #2): chords of audio, for the Chord lane's "Detect chords from the selected audio
// clip" / the clip menu's "Detect chords to the Chord lane". LYNX's own implementation of the template + hidden Markov
// model method (references in ChordDetect.cpp): per frame the harmonic pitch class profile and the bass profile
// (core/AudioFeatures), smoothed; each of the 24 major / minor triads (and "no chord") scored by its match with the
// profile and the bass on its root; the best path through them with a strong preference to stay on a chord (Viterbi);
// when the audio's key is clear, its scale's chords are a little more likely.

#include <cstddef>
#include <vector>

#include "core/AudioFeatures.h"

namespace lynx::chorddetect
{
struct Options
{
    features::ChromaOptions chroma { 8192, 2048 }; // a frame every 46 ms at 44.1 kHz
    double smoothSeconds = 0.3;   // the profiles' moving average
    double bassWeight = 0.3;      // the bass profile's share on a chord's root
    double silenceDb = -40.0;     // frames this far under the loudest: no chord
    double noChordScore = 0.5;    // "no chord" wins where no triad matches better than this
    double temperature = 0.1;     // the scores' scale in the model (lower: the profile counts more against staying)
    double selfTransition = 0.95; // the chance to stay on a chord from one frame to the next
    bool keyPrior = true;         // the detected key's scale chords (I ii iii IV V vi / i III iv v VI VII) a little more likely
    double keyBonus = 0.03;       // ... by this much of the score
};

struct Chord
{
    double start = 0.0, end = 0.0; // seconds
    int root = -1;                 // 0 = C … 11 = B; -1 = no chord
    bool minor = false;
};

// The chords of mono audio, in time order, gapless from 0 to its end (no-chord spans included, root -1). Empty when
// too short or cancelled.
std::vector<Chord> detect (const float* mono, std::size_t frames, double sampleRate, const Options& options = {},
                           const features::Cancelled& cancelled = {});

// One chord per cell of `cellSeconds` from `from` to `to`: the chord (or no chord) heard longest in it; equal neighbours
// merged. The Chord lane's bar / half-bar / beat resolutions.
std::vector<Chord> toGrid (const std::vector<Chord>& chords, double from, double to, double cellSeconds);
} // namespace lynx::chorddetect
