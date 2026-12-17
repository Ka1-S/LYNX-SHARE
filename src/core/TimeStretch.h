#pragma once

// Pitch-preserving time-stretch, done off the audio thread once per (sample, ratio, method), like FL's "offline"
// modes (docs/analise/REA_rodada3.md §5). Round 160 (docs/analise/REA_rodada160.md) replaced the earlier basic WSOLA
// with Signalsmith Stretch (MIT, third_party/signalsmith) plus LYNX's own transient handling:
//  - ratios within 0.1 % of 1 (e.g. FL's recorded takes, whose stretch time is their own length) are resampled with a
//    windowed sinc instead — at most 1.7 cents of pitch, no stretch artefacts at all;
//  - otherwise the spectral stretcher runs, and the attacks it detects are
//    spliced back unstretched (no smeared or doubled hits, no pre-echo).

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "core/Denormals.h"
#include "core/Instruments.h"

namespace lynx
{
// A warp mode's own settings for one stretch (round 190fm): the channel's WarpModeSettings and, for Beats cut on a grid,
// how many beats the whole source spans (its stretchBeats). Default-constructed = the render before 190fm.
struct StretchOptions
{
    WarpModeSettings modes;
    double sourceBeats = 0.0;
    // round 190zk-C: FL's Slice stretch (3) / Slice map (4) rendered as FL does (core/SliceStretch.h); 0 = not
    int flSliceMode = 0;
    // Round 190zq-C / 190zu-B: the channel's engine revision once it reaches stretchRev (stretchOptionsOf; 0 below it): the
    // stretch laws of that revision read it (round 190zu-B: General's percussive law). stretchRev = the ChannelDef revision
    // they landed with (23, 0.1.35); channels below it and FL imports stretch as before, bit for bit.
    int engineRev = 0;
    static constexpr int stretchRev = 23;
    bool operator== (const StretchOptions&) const = default;
};
// Round 191a-A (the coordinator's STRICT gate on round 190zu-B's General percussive law, 12-17: "no metric of any material
// x phase group worse, or the law is switched off before release"): OFF. On 190zu-B's bank the law was better on every mean,
// but the click probe's real-time transposition rows at 0.5x lost on |formant shift vs Rubber Band R3| (0.067 -> 0.097 st:
// the levelled attacks lower the render's loudest frame towards R3's level, which lets one more frame into the audit's
// formant comparison, gated 25 dB under the louder render); none of the variants that avoid it (expansion only, mild
// compression, no level move at compression, 1.1…1.5x only; round 191a-A's HANDOFF) is free of other losses. Off, a
// revision-23 channel's General stretch renders as revision 22's, bit for bit; true restores 190zu-B's law unchanged.
inline constexpr bool generalPercussiveLaw = false;
// The options a sampler's stretch uses (its warpModes and stretchBeats).
StretchOptions stretchOptionsOf (const SamplerSettings& sampler);
// Round 190zk-C: the same for a channel at engine revision `engineRev`: from 22 an FL project's Slice stretch / Slice map
// (flStretchMode 3 / 4) is rendered by FL's slice law; before, LYNX's stand-in (the transients method) as it was. Round
// 190zq-C: from StretchOptions::stretchRev on, the revision itself (StretchOptions::engineRev) — round 190zu-B: not for a
// channel in one of FL's stretch modes (flStretchMode != 0: an .flp import, the FL pitch panel), which renders as before.
StretchOptions stretchOptionsOf (const SamplerSettings& sampler, int engineRev);
// The part of `options` that changes what `method` renders, as text for cache keys: empty when it renders as the
// defaults do (so every key made before 190fm stays the same).
std::string stretchOptionsKey (const StretchOptions& options, StretchMethod method);

// Whether `method` with `modes` renders a transposition (`semitones`) offline: Beats (round 175a), and under warpLaw Measured
// (round 190ik) Complex Pro (its formants kept) and Texture (each grain resampled, as Live's). Every other mode ignores
// `semitones` (the voice shifts in real time).
bool stretchBakesPitch (StretchMethod method, const WarpModeSettings& modes) noexcept;

// `ratio` = output duration / input duration (2 = twice as long, same pitch).
// `semitones` (Beats and Complex Pro, see stretchBakesPitch; else ignored): Beats resamples each piece by that much,
// offline (Live's clip transpose in Beats mode), the pieces keeping their places on the grid; Complex Pro transposes the
// whole stretch and keeps its formants (round 190ik).
std::shared_ptr<SampleData> timeStretch (const SampleData& input, double ratio, StretchMethod method = StretchMethod::general,
                                         double semitones = 0.0, const StretchOptions& options = {});

// A sample FL's precomputed effects and Trim already cut (core/SamplePrecompute.h) stretched by `ratio`: FL stretches that
// span to TIME, not the whole file (REA round 180d, FUN_00ff0db0 runs before the stretch). Keeps what the sampler needs to
// map its knobs (cropped, cropFrom, cropTo) and scales the span's loop.
std::shared_ptr<SampleData> timeStretchSpan (const SampleData& span, double ratio, StretchMethod method = StretchMethod::general,
                                             double semitones = 0.0, const StretchOptions& options = {});
// What timeStretchSpan carries over from the span to its stretched copy `out` (round 190gn: a copy read back from the
// disk cache gets it the same way)
void copySpanInfo (const SampleData& span, SampleData& out);

// A warp map (round 175a, warp markers M1): source frame → output frame, piecewise linear between its points. Both
// coordinates increase; the first point is (0, 0) and the last (the source's frames, the output's frames). Each segment
// is stretched by its own ratio, with no seam between them.
using StretchMap = std::vector<std::pair<double, double>>;
// The stretch along a warp map (fewer than 3 points, or a segment outside 0.05…20×: timeStretch with the overall ratio).
std::shared_ptr<SampleData> timeStretchMapped (const SampleData& input, const StretchMap& map, StretchMethod method = StretchMethod::general,
                                               double semitones = 0.0, const StretchOptions& options = {});
// A channel's warp markers (sample seconds ↔ content beats) as the map that stretches a source of `frames` frames at
// `sampleRate` to `outFrames`: each sample time lands at its beat, scaled so the whole file fills `outFrames` (beats
// before the first marker and after the last one follow the nearest segment). Empty when the markers give one tempo.
StretchMap warpStretchMap (const std::vector<WarpPoint>& warp, double frames, double sampleRate, double outFrames);
// Where source frame `x` lands on a map (and back); outside it the end segments continue.
double stretchMapOutput (const StretchMap& map, double x) noexcept;
double stretchMapSource (const StretchMap& map, double y) noexcept;

// FL's stretch mode (channel record 0xD7 +0x6C, REA_rodada3 §5.2) → LYNX's method. 0 (Resample) has no
// pitch-preserving stretch; callers keep resampling for it.
StretchMethod stretchMethodForFlMode (int flMode) noexcept;

// A voice's real-time pitch shifter (round 162, issue #9: a sampler stretched keeping its pitch follows the keys like
// FL's Stretch modes — the note transposes the sample and its length stays). The voice reads its source `factor` times
// faster (an exact transposition, as a resampler) and Signalsmith Stretch stretches that back to the source's length
// (pitch kept): measured within 0.05 cent from 55 Hz up, where Signalsmith's own spectral transposition was off by up to
// 30 cents with real-time block sizes. The voice primes it with primeLength (factor) input frames when the note starts,
// so the output is aligned with the source (no latency); then each process() takes the input frames read for n output
// frames (n / factor of them, accumulated by the caller). allocate() on the UI thread; start()/process() never allocate.
class VoicePitchShifter
{
public:
    static constexpr double minFactor = 0.25, maxFactor = 4.0; // ±2 octaves
    // round gaps190kf: an audio clip's own transposition reaches Live's ±48 st Transpose (detail-072: Complex, Tones and
    // Beats in the Clip View): ±4 octaves. Only a clip transposed beyond ±24 st uses it, so every other note keeps the
    // ±2 octave clamp it always had (old projects play bit-identical).
    static constexpr double minClipFactor = 1.0 / 16.0, maxClipFactor = 16.0;

    VoicePitchShifter();
    ~VoicePitchShifter();
    VoicePitchShifter (const VoicePitchShifter&) = delete;
    VoicePitchShifter& operator= (const VoicePitchShifter&) = delete;

    void allocate (double sampleRate, StretchMethod method);
    bool ready() const noexcept;
    int primeLength (double factor) const noexcept;
    int maxPrimeLength() const noexcept { return primeLength (minFactor); } // the longest: the lowest transposition
    int maxClipPrimeLength() const noexcept { return primeLength (minClipFactor); } // (round gaps190kf: a clip's −48 st)
    // `l`/`r` (r may equal l): primeLength (factor) frames of the transposed source from the note's start
    void start (const float* l, const float* r, int frames) noexcept;
    void process (const float* inL, const float* inR, int inFrames, float* outL, float* outR, int outFrames) noexcept;
    // the stretcher's output latency (frames): how far its output lags, in output frames (issue #187: a voice whose input
    // rate changes keeps its content aligned by this much times the change)
    int outputLatency() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// Round 190gn (A1, memory): the rack's stock of fresh voice pitch shifters. A sampler that keeps its pitch used to make
// all of its 8 shifters when it was built (~0.75 MB each: FL's Thief, 29 such channels, 174 MB); now it makes only the
// ones the song can use at once (RackState's song analysis) and takes any further one from this stock the first time
// its voices need it, keeping it from then on. A shifter from the stock is in exactly the state of one made at build
// time (VoicePitchShifter::allocate is deterministic: a fixed seed and a silent run), so a voice sounds the same
// whichever way its shifter came. Two kinds, by the method's analysis block (100 / 80 ms).
//  - make(): any thread but the audio thread (several at once: it touches no shared state);
//  - take(): the audio thread, lock-free and allocation-free (nullptr when the stock is empty — the voice then plays
//    resampled, as one past the 8th always did, and the miss is counted); an offline stock (export) makes one instead;
//  - topUp(): any thread but the audio thread; refills the stock to its live reserve (shifterstock::topUpAll() for
//    every rack's stock: the engine calls it from its message-thread timer).
class ShifterStock
{
public:
    static constexpr int kinds = 2, capacity = 128;
    static int kindOf (StretchMethod method) noexcept
    {
        return method == StretchMethod::transients || method == StretchMethod::beats ? 1 : 0;
    }

    explicit ShifterStock (double sampleRate, bool offline = false);
    ~ShifterStock();
    ShifterStock (const ShifterStock&) = delete;
    ShifterStock& operator= (const ShifterStock&) = delete;

    double sampleRate() const noexcept { return rate; }
    bool offline() const noexcept { return makesOnDemand; }
    // a fresh shifter of that kind (not from the stock)
    std::unique_ptr<VoicePitchShifter> make (int kind) const;
    // the longest priming a shifter of that kind takes (VoicePitchShifter::maxPrimeLength)
    int maxPrimeLength (int kind) const;
    int maxClipPrimeLength (int kind) const; // (round gaps190kf: VoicePitchShifter::maxClipPrimeLength)

    // keep `count` fresh shifters of that kind ready (RackState::build sets it for each rack it builds); topUp() makes
    // what is missing. liveReserve: a chord a keyboard plays beyond the song (refilled 30 times a second)
    static constexpr int liveReserve = 4;
    void setReserve (int kind, int count);
    void topUp();
    std::unique_ptr<VoicePitchShifter> take (int kind) noexcept;

    int ready (int kind) const noexcept;  // fresh ones in the stock now
    int missed() const noexcept { return misses.load (std::memory_order_relaxed); }
    int handedOut() const noexcept { return taken.load (std::memory_order_relaxed); }

private:
    double rate;
    bool makesOnDemand;
    FloatMode mode = FloatMode::current(); // the building thread's: every shifter is made in it, wherever make() runs
    std::array<std::array<std::atomic<VoicePitchShifter*>, capacity>, kinds> slots {};
    std::array<int, kinds> wanted {};
    std::mutex fill; // topUp() / reserve() (never the audio thread)
    std::atomic<int> misses { 0 }, taken { 0 };
};

namespace shifterstock
{
// every live rack's stock refilled to its reserve (message thread; cheap when nothing was taken)
void topUpAll();
// the stocks register themselves (weakly) for topUpAll
void enlist (const std::shared_ptr<ShifterStock>& stock);
// LYNX_SHIFTER_STRICT=1 (the null tests): even an offline stock never makes one on the audio thread's demand, so a
// render proves the song analysis gave every voice its shifter (ShifterStock::missed() stays 0)
bool strict() noexcept;
// Whether RackState::build plans the shifters by the song (default; LYNX_SHIFTER_STOCK=0 or setPlanned (false): every
// keep-pitch sampler makes its 8 up front, as before round 190gn — the A/B of the null tests)
bool planned() noexcept;
void setPlanned (bool on) noexcept;
} // namespace shifterstock

namespace stretchdetail
{
// Exposed for the tests: attack positions (frames) found in a mono signal, strongest-first filtering already applied.
std::vector<long> detectAttacks (const float* mono, long frames, double sampleRate, double minRiseDb);
// Round 190zu-B: the attacks at several thresholds from one envelope (each set = detectAttacks at that threshold, bit for bit)
std::vector<std::vector<long>> detectAttackSets (const float* mono, long frames, double sampleRate, const std::vector<double>& minRisesDb);
// Where LYNX's Beats warp mode cuts the audio (round 175a, N4): the attacks, each moved to where it rises fastest.
// `measured` false: the Classic law's cut, the start of the 10 ms window before the steepest rise (round 190gx)
std::vector<long> beatsCuts (const float* mono, long frames, double sampleRate, bool measured = true);
// The cuts of a Beats law (round 190ik): Classic and Measured as beatsCuts; PitchAware = Measured's cuts made pitch aware
// (core/WarpEngines' pitchAwareCuts: legato pitch steps added, glide / vibrato cuts dropped)
std::vector<long> beatsCutsOfLaw (const float* mono, long frames, double sampleRate, int beatsLaw);
// Texture's grain scatter seed for a source of `frames` frames (round 190ik: a fixed sequence, the same render each time)
std::uint32_t textureSeed (long frames) noexcept;
// The ratio band that is resampled instead of stretched.
constexpr double resampleTolerance = 0.001;

// The spectral stretcher's analysis block and interval, and the attack splicing (0 dB = none).
struct Preset
{
    double blockSeconds, intervalSeconds, attackRiseDb, holdSeconds;
};
Preset presetFor (StretchMethod method) noexcept;
// The same with a channel's grain sizes (round 190fm): Tones and Texture scale the block by size / Live's default size
// (clamped to 10…250 ms); every other method, and the default sizes, give presetFor (method) exactly.
Preset presetFor (StretchMethod method, const WarpModeSettings& modes) noexcept;
// Beats cut on a grid (round 190fm, Preserve 1 bar … 1/32): the source frames where the output reaches every multiple
// of `divisionBeats` (output frame = beats × outFrames / sourceBeats), mapped back through `toSource`; strictly
// increasing, inside (0, frames).
std::vector<long> gridCuts (long frames, long outFrames, double sourceBeats, double divisionBeats, const std::function<double (double)>& toSource);
// The note value of Preserve index 0…5 in beats (1 bar = 4 beats … 1/32 = 0.125); 0 for Transients.
double preserveDivisionBeats (int preserve) noexcept;
// Beats' Transient Envelope (round 190fm; law measured on Live 12.4's renders in round 190gx): the gain `sinceEnd`
// frames after a piece's own end (unity before it), an exponential decay with beatsEnvelopeSeconds' time constant;
// envelope 0…100 (100 = 1 everywhere).
float beatsEnvelopeGain (float envelope, long sinceEnd, double sampleRate) noexcept;
double beatsEnvelopeSeconds (float envelope) noexcept;
// The Classic law's Transient Envelope (before round 190gx): the gain at output frame i of a piece's slot of `span`
// frames, (1 − i/span)^k with k = 4 (1 − e) / max (e, 0.02)
float beatsEnvelopeGainClassic (float envelope, long i, long span) noexcept;
// Back-and-forth and Forward fill from this far before a transient piece's end (round 190gx; Live's reversed reading
// mirrors 21.5 ms (voice) and 30 ms (drum loop) before the next transient; 20 ms matched the renders best).
inline constexpr double beatsTurnSeconds = 0.020;
// The spectral stretch with a given preset (no near-unity shortcut).
std::shared_ptr<SampleData> stretchWith (const SampleData& input, double ratio, const Preset& preset);

// Round 190un (issue #381): a stretch its caller may give up (the live engine's deferred renders, core/StretchDefer.h).
// While a CancelScope lives on a thread, the long loops of the stretches made there stop early once `flag` turns true;
// what they return then is incomplete and the caller throws it away (cancelled() tells it so). Without a scope nothing
// changes: every render is the same, bit for bit.
class CancelScope
{
public:
    explicit CancelScope (const std::atomic<bool>* flag) noexcept;
    ~CancelScope();
    CancelScope (const CancelScope&) = delete;
    CancelScope& operator= (const CancelScope&) = delete;

private:
    const std::atomic<bool>* previous;
};
bool cancelled() noexcept;
} // namespace stretchdetail
} // namespace lynx
