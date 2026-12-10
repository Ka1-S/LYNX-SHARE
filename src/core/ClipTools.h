#pragma once

// Two audio clip tools that write the clip's own volume envelope (round 190xy, issue #367; design note
// /mnt/e/lynx-work/issues035_190xm/DESIGN-NOTES.md §#367). LYNX's own, clean-room: the issue's idea only (the REAPER
// scripts it links are GPL-3 and were not read).
//
// - "Tame sibilance...": finds the S / SH / T sounds (per 5 ms frame: the share of the 5–10 kHz band in the frame's
//   energy, and the zero-crossing rate, over a threshold; quiet frames are left alone) and dips the clip's volume there,
//   with a depth, an attack before and a release after each one.
// - "Level the clip...": short-term loudness (BS.1770 K-weighting from core/Loudness.h, 400 ms windows) ridden towards
//   a target, the ride limited to ± a range and smoothed (zero-phase: the ride starts before a loud phrase, as a person
//   riding a fader who knows the take).
//
// Both write the audio clip's volume envelope (core/ClipEnvelope.h). It sits on the clip's voice, before the channel and
// the mixer insert's effects: the clip's pre-FX volume, so a de-esser or a compressor after it has less to do. The
// envelope cannot go above unity (FL's Levels adjustment law); a ride that boosts raises the clip's volume
// (Clip::gain) by the largest boost and writes the rest as dips (planToLane's `boostDb`).
//
// No JUCE. The analysis is the heavy part (filters over every sample): it runs on a worker thread with a progress /
// cancel callback; turning the plan into regions / a ride and into points is cheap (per frame).
// Tests: tests/ClipTools190xyTests.inc.

#include "core/Song.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace lynx::cliptools
{
// The audio to analyse: one or two channels, `frames` samples each, at `rate`
struct AudioView
{
    const float* left = nullptr;
    const float* right = nullptr; // null: mono
    std::int64_t frames = 0;
    double rate = 44100.0;
};

// Progress 0..1; return false to cancel (the analysis then returns what it has, marked cancelled)
using Progress = std::function<bool (double)>;

// ---- sibilance ------------------------------------------------------------------------------------------------------
inline constexpr double sibilanceHop = 0.005; // seconds per frame
inline constexpr double sibilanceLowHz = 5000.0, sibilanceHighHz = 10000.0;

struct SibilanceFeatures
{
    std::vector<float> ratio;   // per frame: the 5–10 kHz band's share of the frame's energy (0..1; 3 frames centred)
    std::vector<float> zcr;     // per frame: zero crossings per second
    std::vector<float> levelDb; // per frame: RMS of the whole band (dBFS; −120 for silence)
    std::vector<float> bandDb;  // per frame: RMS of the 5–10 kHz band (dBFS)
    float loudDb = -120.0f;     // the voice's loud level: the 95th percentile of the frames above −70 dBFS
    std::vector<float> refDb;   // per frame: the voice's level around it (the loudest frame within ±0.75 s), kept
                                // within 20 dB under loudDb and not over it: a quiet passage's esses are judged
                                // against that passage
    double hopSeconds = sibilanceHop; // a frame's exact length (a whole number of samples)
    bool cancelled = false;
    std::size_t size() const noexcept { return ratio.size(); }
};

SibilanceFeatures analyseSibilance (const AudioView& audio, const Progress& progress = {});

struct SibilanceOptions
{
    float sensitivity = 50.0f; // 0..100: higher finds more (a lower band share counts)
    float depthDb = 6.0f;      // the dip on a strong ess (a borderline one gets half), 1..24 dB
    float attackMs = 5.0f;     // the ramp down before each ess, 0..50 ms
    float releaseMs = 40.0f;   // the ramp back up after it, 5..200 ms
    bool operator== (const SibilanceOptions&) const = default;
};

// What a frame needs at `sensitivity` (0..100; higher finds more):
//  (a) an ess on its own (the voice stops for it, as speech does): the band's share at least ratioThreshold (0.60 …
//      0.15, 0.30 at the default 50), at least 3000 zero crossings per second, and the band no more than
//      relativeDb + 10 under the voice's level around it (refDb; quieter ones need no taming);
//  (b) an ess over a held vowel (singing, a bleed): the band no more than relativeDb (8 … 20 dB, 14 at 50) under the
//      voice's level around it, and at least 5 % of the frame's energy.
// Frames under −60 dBFS never count.
float ratioThreshold (float sensitivity) noexcept;
float relativeDb (float sensitivity) noexcept;
inline constexpr float sibilanceZcr = 3000.0f; // crossings per second an ess on its own has at least
inline constexpr float overVoiceShare = 0.05f; // (b)'s share floor

struct Region
{
    double start = 0.0, end = 0.0; // seconds into the analysed audio
    float dipDb = 0.0f;            // how deep this one is dipped (positive dB)
    bool operator== (const Region&) const = default;
};

// A clip that plays its audio backwards: the frames in the order it plays them
void reverse (SibilanceFeatures& features);

// The esses: frames over the threshold joined across gaps up to 10 ms, at least 10 ms long
std::vector<Region> findSibilance (const SibilanceFeatures& features, const SibilanceOptions& options);
// Is frame `i` an ess at `sensitivity` (for the preview's marks and the tests)?
bool sibilantFrame (const SibilanceFeatures& features, std::size_t i, float sensitivity) noexcept;

// ---- levelling ------------------------------------------------------------------------------------------------------
inline constexpr double levelHop = 0.02;   // seconds per ride step
inline constexpr double levelWindow = 0.4; // BS.1770's momentary block, centred on each step

struct LevelFeatures
{
    std::vector<double> blockMs; // per step: the K-weighted mean square of its 20 ms (channels summed, BS.1770)
    double hopSeconds = levelHop; // a step's exact length (a whole number of samples)
    bool cancelled = false;
    std::size_t size() const noexcept { return blockMs.size(); }
};

LevelFeatures analyseLevel (const AudioView& audio, const Progress& progress = {});

void reverse (LevelFeatures& features);

// The loudness the ride follows: per step the 400 ms around it, with `gainDb` (per step; empty = none) applied to the
// audio first: the clip's volume and its envelope as they are, or a ride to check
struct ShortTerm
{
    std::vector<float> lufs;         // −120 = silence
    float integratedLufs = -120.0f;  // gated (BS.1770: −70 absolute, −10 LU relative; 400 ms blocks, 75 % overlap)
    std::size_t size() const noexcept { return lufs.size(); }
};
ShortTerm shortTerm (const LevelFeatures& features, const std::vector<float>& gainDb = {});

struct LevelOptions
{
    float targetLufs = -18.0f; // where the ride takes the voice
    float rangeDb = 6.0f;      // the most it rides up or down, 1..18 dB
    float smoothMs = 400.0f;   // how slowly the ride moves, 50..2000 ms
    bool operator== (const LevelOptions&) const = default;
};

// Steps the ride follows: louder than −70 LUFS and than 20 LU under the clip's loudness (pauses and breaths are not)
inline constexpr float levelGateLu = 20.0f;
bool levelVoiced (const ShortTerm& loudness, std::size_t i) noexcept;
// The ride in dB per step (each within ± rangeDb): voiced steps go towards the target; pauses under 0.5 s hold the ride
// across, longer ones are never raised; then smoothed forwards and backwards
std::vector<float> levelRide (const ShortTerm& loudness, const LevelOptions& options);
// Mean |loudness − target| over the steps `before` counts as voiced, measured again with `gainDb` (per step) applied
float levelError (const LevelFeatures& features, const ShortTerm& before, const std::vector<float>& gainDb, float targetLufs);

// ---- the gain curve and the envelope ----------------------------------------------------------------------------------
// A gain in dB over time: `db[k]` at `origin + k · step` seconds into the analysed audio, linear between (the ends hold)
struct GainCurve
{
    double origin = 0.0; // the time of db[0]
    double step = 0.001;
    std::vector<float> db;
    float at (double seconds) const noexcept;
    bool empty() const noexcept { return db.empty(); }
};

// The esses' dips at 1 ms steps over `seconds` (0 dB elsewhere; where two ramps meet the deeper wins)
GainCurve sibilanceCurve (const std::vector<Region>& regions, const SibilanceOptions& options, double seconds);
// The ride as a curve: step k at the centre of its `hopSeconds`
GainCurve levelCurve (const std::vector<float>& ride, double hopSeconds);

// The envelope's value (0..1, ClipEnvelope's volume law) of a gain in dB, and back (never above unity: 0 dB)
float valueOfDb (float db) noexcept;
float dbOfValue (float value) noexcept;

// What a tool writes into the clip: its new volume lane, and the clip volume to add (dB, ≥ 0) where the ride boosts
struct LanePlan
{
    std::vector<AutomationPoint> points;
    float boostDb = 0.0f;
    float lowestDb = 0.0f; // the deepest point of the new lane (for the dialog's summary)
};

// The new volume lane over clip ticks [firstTick, lastTick]: the clip's current lane (`existing`, empty = flat) plus
// `addDb (tick)`, sampled every `gridTicks` (and at the existing points), boosts moved into `boostDb`, then thinned to
// the fewest points that stay within `toleranceDb` of it as the engine plays it (linear in the envelope's value).
LanePlan planToLane (const std::vector<AutomationPoint>& existing, std::int64_t firstTick, std::int64_t lastTick,
                     const std::function<float (double tick)>& addDb, double gridTicks, float toleranceDb = 0.1f);

// The clip volume after adding `db` to `gain` (Clip::gain, linear), within FL's handle range (−96.1 … +36 dB)
float raisedGain (float gain, float db) noexcept;
} // namespace lynx::cliptools
