#pragma once

// Round 190xh (0.1.35, audit W2 gap #2): the spectral front-end of LYNX's smart tools — key, chords, tempo and onsets
// read the audio through these features. LYNX's own implementations of published methods (each cited where it is
// built, in AudioFeatures.cpp); no JUCE, no allocation-free promise (analysis runs on a worker, never on the audio
// thread).
//
//  - a mono reader over a stereo or mono buffer (no copy);
//  - magnitude spectra of Hann-windowed frames, two real frames per complex FFT;
//  - spectral peaks, the tuning of the recording (cents off A440) and the harmonic pitch class profile (HPCP) per frame,
//    with a separate bass profile;
//  - an onset strength curve (log-filtered spectral flux with a maximum filter, "SuperFlux", and adaptive whitening).

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace lynx::features
{
// A mono view of a buffer: left only, or the mean of left and right.
struct Mono
{
    const float* left = nullptr;
    const float* right = nullptr; // nullptr = mono
    std::size_t frames = 0;
    double sampleRate = 44100.0;
    float at (std::size_t i) const noexcept { return right != nullptr ? 0.5f * (left[i] + right[i]) : left[i]; }
};

// Returns true to stop a long analysis (Cancel); may be empty.
using Cancelled = std::function<bool()>;

// Magnitude spectra of frames of `size` (a power of two) every `hop` frames from `first` to `last`, Hann-windowed and
// zero-padded at the end; `bins` = size / 2 + 1 bins per frame. `visit (frameIndex, magnitudes)` is called in order.
// Returns false when cancelled.
bool spectra (const Mono& audio, std::size_t first, std::size_t last, int size, int hop,
              const std::function<void (std::size_t, const std::vector<float>&)>& visit, const Cancelled& cancelled = {});

// --- pitch ------------------------------------------------------------------------------------------------------------
struct Peak
{
    float hz = 0.0f, magnitude = 0.0f;
};

// The local maxima of one magnitude spectrum between `minHz` and `maxHz` (frequency and height by parabolic
// interpolation on the dB scale), the strongest `maxPeaks` of those above `floorRatio` of the frame's highest one.
std::vector<Peak> peaks (const std::vector<float>& magnitudes, double sampleRate, int fftSize, double minHz, double maxHz,
                         int maxPeaks = 60, float floorRatio = 1.0e-3f);

// The tuning of a set of peaks: their deviation from the equal-tempered A440 grid (−50 … +50 cents), the circular mean
// weighted by magnitude.
double tuningCents (const std::vector<std::vector<Peak>>& frames);

struct ChromaOptions
{
    int fftSize = 8192, hop = 4096;      // at 44.1 kHz: 5.4 Hz resolution, a frame every 93 ms
    double minHz = 80.0, maxHz = 5000.0; // the peaks read for the profile
    int harmonics = 4;                   // each peak also counts for the notes it may be harmonic 2..n of
    double harmonicDecay = 0.6;          // ... with this weight per step
    double windowSemitones = 4.0 / 3.0;  // the cos² weighting window around each pitch class
    double bassMinHz = 40.0, bassMaxHz = 250.0; // the bass profile (no harmonics)
    bool squareMagnitude = true;         // a peak counts with its energy (else its amplitude)
    bool estimateTuning = true;
    double maxSeconds = 0.0;             // 0: the whole buffer
    double startSeconds = 0.0;
};

struct Chroma
{
    double hopSeconds = 0.0;
    double tuningCents = 0.0;
    // per frame, C first: the harmonic pitch class profile and the bass profile (not normalised), and the frame's level
    std::vector<std::array<float, 12>> pitch, bass;
    std::vector<float> level;
};

// The HPCP of every frame (Gómez 2006, "Tonal description of music audio signals", PhD thesis, UPF, ch. 3: spectral
// peaks, a cos² window of 4/3 semitone around each pitch class, harmonic weighting; the reference pitch from the
// recording's tuning). Empty when cancelled or too short.
Chroma chroma (const Mono& audio, const ChromaOptions& options = {}, const Cancelled& cancelled = {});

// --- onsets -----------------------------------------------------------------------------------------------------------
struct FluxOptions
{
    double framesPerSecond = 200.0; // the curve's rate (the hop is rounded to whole samples)
    double windowSeconds = 0.0232;  // the frame (a power of two of samples nearest this: 1024 at 44.1 / 48 kHz)
    int bandsPerOctave = 24;
    double minHz = 30.0, maxHz = 17000.0;
    int maxFilterBands = 3;    // the previous frame's maximum over this many neighbouring bands (vibrato, slides)
    int lagFrames = 2;         // the difference is taken against this many frames back
    bool whiten = true;        // adaptive whitening (each bin divided by its own decaying peak)
    double whitenSeconds = 2.0;  // ... the peak falls by 60 dB over this
    double whitenFloor = 1.0e-4; // ... and never below this
};

struct Flux
{
    double hopSeconds = 0.0;
    double latencySeconds = 0.0; // the curve's peak comes this early: an onset is at i * hopSeconds + latencySeconds
    std::vector<float> curve;    // one value per hop
};

// SuperFlux (Böck & Widmer 2013, "Maximum filter vibrato suppression for onset detection", DAFx-13): a logarithmic
// filterbank of the magnitude spectrum, log(1 + x), the positive difference against a maximum-filtered earlier frame,
// summed over the bands; with adaptive whitening first (Stowell & Plumbley 2007, "Adaptive whitening for improved
// real-time audio onset detection", ICMC).
Flux flux (const Mono& audio, const FluxOptions& options = {}, const Cancelled& cancelled = {});

// Peak picking of an onset curve (Böck, Krebs & Schedl 2012, "Evaluating the online capabilities of onset detection
// methods", ISMIR: a local maximum over [−preMax, +postMax], above the mean over [−preAvg, +postAvg] by `delta`, at
// least `combine` after the last one). Indices into the curve.
struct PickOptions
{
    double preMax = 0.03, postMax = 0.03, preAvg = 0.10, postAvg = 0.07; // seconds
    double delta = 1.0;      // in units of the curve
    double combine = 0.03;   // seconds
};
std::vector<std::size_t> pickPeaks (const std::vector<float>& curve, double hopSeconds, const PickOptions& options);
} // namespace lynx::features
