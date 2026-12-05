#pragma once

// Diptych (round 190vk, issue #398): LYNX's stereo "dimension" chorus. Two bucket-brigade delay lines, swept by ONE
// triangle LFO in opposite phase (line A at base + offset + d(t), line B at base − offset − d(t)), give width with very
// little pitch wobble: the sweeps are short and slow (a few cents at most) and every pitch rise on one side meets a fall
// on the other.
// Clean-room LYNX design from public descriptions only (docs/analise/REA_rodada190vk.md): the dimension unit's block
// structure (two companded BBD lines with pre / de-emphasis, an opposite sweep, four buttons that may be combined, a
// mono / stereo input switch) and the published BBD modelling papers. No third-party plugin's code, data or presets.
//
// One line, per sample (both lines alike, each with its own compander, as the hardware's pair):
//   x → input gain → [compressor 2:1] → [pre-emphasis +12 dB shelf] → [anti-alias low-pass, 4th order] →
//   [BBD: charge limit = an asymmetric soft saturation (ADAA), the delay (Hermite read), the clock-dependent loss, its noise] →
//   [reconstruction low-pass, 4th order] → [de-emphasis] → [expander 1:2] → DC block → 1 / input gain
// Outputs (the cross-mix matrix): L = dryL + wet · (A − c · B) / (1 + c), R = dryR + wet · (B − c · A) / (1 + c), c the
// cross-mix (the division keeps the effect's part no louder than one line, whatever c). At cross = 100 %
// (a fresh instance) the mono sum (L + R) / 2 is exactly the dry signal: the effect lives only in the side channel.
//
// The compander: the compressor's gain is √(ref / e(x)) (e = the full-wave rectified average, one time constant both ways,
// as an NE570-type detector), so a level L dB above ref leaves at L / 2; the expander's gain is e(z) / ref, which undoes
// it exactly in steady state (unit test: tests/Diptych190vkTests.inc). What the BBD stage does in between (its filters,
// its clipping, its noise) makes the expander mistrack a little: that is the breathing and the "dirt" a hotter Input gives.
// The compressor's gain stops at +24 dB, so below its floor the expander works downwards and the line's noise falls with
// the signal (and is shut off entirely under −150 dBFS: the tail ends at true zero).
//
// Header-only DSP, no allocation after construction; the Effect wrapper is in core/MixSuite.cpp (core/DiptychSuite.inc).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace lynx::diptych
{
enum Param { mode, input, mix, cross, noise, inputMode, output, count };

// ---- the modes ------------------------------------------------------------------------------------------------------
// Buttons 1 … 4 and the combinations the dimension units allow (1+4, 2+4, 3+4). LYNX's own values (no unit was
// measured): each button deeper than the last; a combination runs at the faster rate, sweeps the two depths added and
// sits deeper (button 4's base plus the other button's sweep). Peak pitch deviation = 2 · sweep · rate (triangle):
// 0.5 cent (1) … 7.3 cents (3+4).
// The two lines sit apart about the base: line A at base + offset + d(t), line B at base − offset − d(t), offset =
// ½ (1 ms + sweep) — so the lines still move in exact opposition (their sum is always 2 · base) but never pass through
// each other: the time between them stays between 1 ms and 1 ms + 2 · sweep, and the stereo image never collapses to mono
// twice per LFO cycle (it would at offset 0, where both lines meet at the sweep's centre).
struct ModeSpec
{
    const char* name;
    double rateHz;  // the LFO
    double baseMs;  // the lines' common centre
    double sweepMs; // each line's sweep, peak to peak
};
inline constexpr ModeSpec modes[] { { "1", 0.25, 3.0, 0.6 }, { "2", 0.25, 3.5, 1.2 }, { "3", 0.35, 4.0, 1.8 }, { "4", 0.5, 4.5, 2.4 },
                                    { "1+4", 0.5, 5.1, 3.0 }, { "2+4", 0.5, 5.7, 3.6 }, { "3+4", 0.5, 6.3, 4.2 } };
inline double offsetMs (const ModeSpec& m) noexcept { return 0.5 * (1.0 + m.sweepMs); }
inline constexpr int modeCount = 7;

// ---- the knob laws (every parameter 0..1) ---------------------------------------------------------------------------
inline int modeOf (float v) noexcept { return std::clamp ((int) std::lround ((double) v * (modeCount - 1)), 0, modeCount - 1); }
inline float modeValue (int m) noexcept { return (float) std::clamp (m, 0, modeCount - 1) / (float) (modeCount - 1); }
inline double inputDb (float v) noexcept { return -12.0 + 36.0 * (double) std::clamp (v, 0.0f, 1.0f); } // −12 … +24 dB
inline float inputValue (double db) noexcept { return (float) std::clamp ((db + 12.0) / 36.0, 0.0, 1.0); }
inline double outputDb (float v) noexcept { return -12.0 + 24.0 * (double) std::clamp (v, 0.0f, 1.0f); } // ±12 dB
inline float outputValue (double db) noexcept { return (float) std::clamp ((db + 12.0) / 24.0, 0.0, 1.0); }
inline bool monoInput (float v) noexcept { return v >= 0.5f; }
// Mix: 0 = dry only, 50 % = dry and wet both at full level (a fresh instance), 100 % = wet only
inline double dryGain (float v) noexcept { return std::min (1.0, 2.0 * (1.0 - (double) std::clamp (v, 0.0f, 1.0f))); }
inline double wetGain (float v) noexcept { return std::min (1.0, 2.0 * (double) std::clamp (v, 0.0f, 1.0f)); }
// Noise: the line's hiss before the expander, 0 … −46 dBFS rms (the expander then lowers it with the signal)
inline double noiseRms (float v) noexcept { return 0.005 * (double) std::clamp (v, 0.0f, 1.0f); }

// ---- the fixed design values ------------------------------------------------------------------------------------------
constexpr double compRef = 0.1;        // the rectified average where the compander's gain is 0 dB (a sine of −16 dBFS peak)
constexpr double compMaxGain = 15.848931924611133; // +24 dB
constexpr double detectorSeconds = 0.012;
constexpr double emphasisLowHz = 1600.0, emphasisHighHz = 6400.0; // the +12 dB shelf (de-emphasis: its exact inverse)
constexpr double filterHz = 10000.0;   // the BBD's anti-alias and reconstruction low-passes (Butterworth, 4th order)
constexpr int bbdStages = 1024;        // the clock: f = stages / (2 · delay)
constexpr double clockLossDivider = 6.0; // the transfer loss: a one-pole low-pass at f_clock / 6
constexpr double clipBias = 0.05;      // the charge limit's asymmetry (a little 2nd harmonic), in units of the headroom
constexpr double smoothSeconds = 0.02, delaySmoothSeconds = 0.08;
constexpr double silentFloor = 3.1622776601683795e-8; // −150 dBFS: under it the line's noise is off

// The charge limit: h · f (u / h) with f (u) = u / √(1 + u²) (smooth and odd; its harmonics fall off geometrically,
// unlike a clipped cubic), shifted by the bias. First-order anti-derivative anti-aliasing (ADAA): f's antiderivative is
// √(1 + u²), so y = (F (v) − F (v₀)) / (v − v₀) = (v + v₀) / (√(1 + v²) + √(1 + v₀²)) — the same value with no cancellation,
// exact for v = v₀ too (no ill-conditioned branch)
constexpr double clipHeadroom = 2.0;  // the line's level where the curve has bent by 3 dB
inline double clip (double u) noexcept { return u / std::sqrt (1.0 + u * u); }
inline double clipRoot (double u) noexcept { return std::sqrt (1.0 + u * u); }

// The compander alone (two detectors, a pair of gains), for the line and for the round-trip test
struct Compander
{
    double k = 0.0;            // the detector's one-pole coefficient
    double envIn = 0.0, envOut = 0.0;
    void prepare (double rate) noexcept { k = 1.0 - std::exp (-1.0 / (detectorSeconds * rate)); }
    void reset() noexcept { envIn = envOut = 0.0; }
    // 2:1 compression of x; returns the gain applied
    double compressGain (double x) noexcept
    {
        envIn += (std::abs (x) - envIn) * k;
        const auto floorLevel = compRef / (compMaxGain * compMaxGain);
        return std::sqrt (compRef / std::max (envIn, floorLevel));
    }
    // 1:2 expansion of z (the line's output)
    double expandGain (double z) noexcept
    {
        envOut += (std::abs (z) - envOut) * k;
        return std::min (envOut / compRef, compMaxGain);
    }
};

class Engine
{
public:
    static constexpr int lineSize = 4096; // 2^12: the longest delay, 11 ms (3+4), is 2112 samples at 192 kHz (+ the read's 4 taps)

    void prepare (double sampleRate) noexcept
    {
        rate = sampleRate > 0.0 ? sampleRate : 48000.0;
        smoothK = 1.0 - std::exp (-1.0 / (smoothSeconds * rate));
        delayK = 1.0 - std::exp (-1.0 / (delaySmoothSeconds * rate));
        for (auto& c : companders)
            c.prepare (rate);
        designFilters();
        dcK = 1.0 - std::exp (-2.0 * 3.14159265358979323846 * 8.0 / rate);
        lossChunk = std::max (8, (int) std::lround (rate / 3000.0));
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : lines)
            l.fill (0.0f);
        write = 0;
        phase = 0.0;
        for (auto& c : companders)
            c.reset();
        for (auto& s : st)
            clearLine (s);
        seed = 0x2545f491u;
        primed = false;
        lossCount = 0;
        silent = 0;
        asleep = false;
        meterIn = meterOut = meterLine = 0.0f;
        meterComp = 0.0f;
    }

    // a tail of this many samples settles to zero after the input stops (the longest delay plus the detectors)
    int tailSamples() const noexcept { return (int) std::lround ((0.4 + 0.012) * rate); }

    void process (float* l, float* r, int n, const float* p) noexcept
    {
        const auto& m = modes[modeOf (p[mode])];
        const auto target = Targets {
            std::pow (10.0, inputDb (p[input]) / 20.0), std::pow (10.0, outputDb (p[output]) / 20.0), dryGain (p[mix]),
            wetGain (p[mix]), (double) std::clamp (p[cross], 0.0f, 1.0f), monoInput (p[inputMode]) ? 1.0 : 0.0,
            noiseRms (p[noise]) * 1.7320508075688772 /* uniform's peak for that rms */, m.baseMs * 1.0e-3 * rate,
            0.5 * m.sweepMs * 1.0e-3 * rate, m.rateHz / rate, offsetMs (m) * 1.0e-3 * rate };
        if (! primed)
        {
            now = target;
            primed = true;
        }

        // a silent input after the tail: nothing to do (the output is the silent input), the LFO keeps its time
        bool quiet = true;
        for (int i = 0; i < n && quiet; ++i)
            quiet = l[i] == 0.0f && r[i] == 0.0f;
        if (quiet)
        {
            silent += n;
            if (asleep || silent > tailSamples())
            {
                if (! asleep)
                    sleep();
                phase = std::fmod (phase + now.inc * n, 1.0);
                now = target;
                meterIn = meterOut = meterLine = 0.0f;
                meterComp = 0.0f;
                return;
            }
        }
        else
        {
            silent = 0;
            asleep = false;
        }

        float peakIn = 0.0f, peakOut = 0.0f, peakLine = 0.0f;
        double compDb = 0.0;
        for (int i = 0; i < n; ++i)
        {
            // the smoothed settings (no zipper on any knob, a mode change glides)
            now.in += (target.in - now.in) * smoothK;
            now.out += (target.out - now.out) * smoothK;
            now.dry += (target.dry - now.dry) * smoothK;
            now.wet += (target.wet - now.wet) * smoothK;
            now.cross += (target.cross - now.cross) * smoothK;
            now.mono += (target.mono - now.mono) * smoothK;
            now.noise += (target.noise - now.noise) * smoothK;
            now.base += (target.base - now.base) * delayK;
            now.half += (target.half - now.half) * delayK;
            now.offset += (target.offset - now.offset) * delayK;
            now.inc += (target.inc - now.inc) * delayK;

            const double xl = l[i], xr = r[i];
            const auto mid = 0.5 * (xl + xr);
            const auto dryL = xl + (mid - xl) * now.mono, dryR = xr + (mid - xr) * now.mono;
            peakIn = std::max (peakIn, (float) std::max (std::abs (dryL), std::abs (dryR)) * (float) now.in);

            // one triangle, two opposite sweeps
            if (! lfoHeld)
                phase += now.inc;
            if (phase >= 1.0)
                phase -= 1.0;
            const auto tri = phase < 0.5 ? 4.0 * phase - 1.0 : 3.0 - 4.0 * phase; // −1 … 1
            delays[0] = now.base + now.offset + now.half * tri;
            delays[1] = now.base - now.offset - now.half * tri;

            if (--lossCount <= 0) // (a running count, so the output never depends on the block size)
            {
                lossCount = lossChunk;
                updateLoss();
            }

            double wetOut[2];
            const double feed[2] { dryL * now.in, dryR * now.in };
            for (int k = 0; k < 2; ++k)
            {
                auto& s = st[(std::size_t) k];
                auto& c = companders[(std::size_t) k];
                const auto g = c.compressGain (feed[k]);
                if (k == 0)
                    compDb = g;
                auto u = feed[k] * g;
                u = s.pre.run (u);
                u = s.aa1.run (u);
                u = s.aa2.run (u);
                // the charge limit (ADAA; at twice the rate below 80 kHz), its level going to the meter
                peakLine = std::max (peakLine, (float) std::abs (u));
                const auto y = oversample ? saturate2x (s, u) : saturate (s, u);
                // the line: write, then read the delayed charge
                lines[(std::size_t) k][(std::size_t) write] = (float) y;
                auto z = read (k, delays[k] - wetLatency);
                // the clock-dependent transfer loss, then the line's noise (shut off on a silent input)
                s.loss += (z - s.loss) * s.lossK;
                z = s.loss;
                if (c.envIn > silentFloor && now.noise > 0.0)
                    z += now.noise * nextNoise();
                z = s.rc1.run (z);
                z = s.rc2.run (z);
                z = s.de.run (z);
                z *= c.expandGain (z);
                // DC block (the bias), then back to the input's level
                s.dc += (z - s.dc) * dcK;
                wetOut[k] = (z - s.dc) / now.in;
            }
            write = (write + 1) & (lineSize - 1);

            const auto wet = now.wet / (1.0 + now.cross); // (|A − c · B| / (1 + c) never exceeds the louder line)
            const auto outL = (dryL * now.dry + wet * (wetOut[0] - now.cross * wetOut[1])) * now.out;
            const auto outR = (dryR * now.dry + wet * (wetOut[1] - now.cross * wetOut[0])) * now.out;
            l[i] = (float) outL;
            r[i] = (float) outR;
            peakOut = std::max (peakOut, std::max (std::abs (l[i]), std::abs (r[i])));
        }
        flushDenormals();
        meterIn = peakIn;
        meterOut = peakOut;
        meterLine = peakLine;
        meterComp = (float) (20.0 * std::log10 (std::max (compDb, 1.0e-6)));
    }

    // ---- read-outs (the editor's meters and the tests) -------------------------------------------------------------
    float inputPeak() const noexcept { return meterIn; }      // after the Input gain, linear
    float outputPeak() const noexcept { return meterOut; }
    float companderDb() const noexcept { return meterComp; }  // line A's compressor gain at the block's end (+ = boost)
    float linePeak() const noexcept { return meterLine; }     // the level reaching the charge limit (1 = its knee)
    double delaySamples (int line) const noexcept { return delays[(std::size_t) std::clamp (line, 0, 1)]; }
    double lfoPhase() const noexcept { return phase; }
    bool sleeping() const noexcept { return asleep; }
    // tests and measurements: the LFO stands still (fixed delays, so a tone's spectrum stays a line)
    void holdLfo (bool hold) noexcept { lfoHeld = hold; }

private:
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;
        double run (double x) noexcept
        {
            const auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    struct FirstOrder
    {
        double b0 = 1.0, b1 = 0.0, a1 = 0.0, z = 0.0;
        double run (double x) noexcept
        {
            const auto y = b0 * x + z;
            z = b1 * x - a1 * y;
            return y;
        }
    };
    static constexpr int halfTaps = 6; // the half-band's odd taps on each side (23 taps in all, Kaiser β 7)
    struct Oversampler
    {
        static constexpr int inSize = 16, midSize = 16;
        std::array<double, inSize> in {};
        std::array<double, midSize> mid {}, side {};
        int inAt = 0, midAt = 0;
    };
    struct Line
    {
        Oversampler os;
        FirstOrder pre, de;
        Biquad aa1, aa2, rc1, rc2;
        double lastClipIn = clipBias, lastClipRoot = clipRoot (clipBias), loss = 0.0, lossK = 1.0, dc = 0.0;
    };
    struct Targets
    {
        double in = 1.0, out = 1.0, dry = 1.0, wet = 1.0, cross = 1.0, mono = 0.0, noise = 0.0, base = 0.0, half = 0.0, inc = 0.0, offset = 0.0;
    };

    static double biasOut() noexcept { return clip (clipBias); }

    void designFilters() noexcept
    {
        // the half-band (windowed sinc, Kaiser): odd taps h[2j + 1] = sin (π (2j + 1) / 2) / (π (2j + 1)) · w, centre 0.5
        {
            constexpr double pi = 3.14159265358979323846, beta = 7.0;
            const auto i0 = [] (double x) {
                double sum = 1.0, term = 1.0;
                for (int k = 1; k < 40; ++k)
                {
                    term *= (x / (2.0 * k)) * (x / (2.0 * k));
                    sum += term;
                }
                return sum;
            };
            const auto half = 2 * halfTaps - 1; // the outermost odd tap
            for (int j = 0; j < halfTaps; ++j)
            {
                const auto m = 2 * j + 1;
                const auto r = (double) m / (double) (half + 1);
                const auto w = i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0 (beta);
                hb[(std::size_t) j] = std::sin (pi * m / 2.0) / (pi * m) * w;
            }
            double sum = 0.0; // the odd taps of one side sum to ¼ (DC gain 1 both ways; the centre stays exactly ½)
            for (const auto h : hb)
                sum += h;
            for (auto& h : hb)
                h *= 0.25 / sum;
            oversample = rate < 80000.0;
            // the wet path's own delay: the up-sampler's centre and the down-sampler's, halfTaps samples each
            wetLatency = oversample ? 2.0 * halfTaps : 0.0;
        }
        constexpr double pi = 3.14159265358979323846;
        const auto warp = [this] (double hz) { return 2.0 * rate * std::tan (pi * std::min (hz, 0.45 * rate) / rate); };
        // pre-emphasis: H(s) = (w2 / w1) (s + w1) / (s + w2), bilinear; the de-emphasis is its exact digital inverse
        const auto K = 2.0 * rate, w1 = warp (emphasisLowHz), w2 = warp (emphasisHighHz), g = w2 / w1;
        FirstOrder pre;
        pre.b0 = g * (K + w1) / (K + w2);
        pre.b1 = g * (w1 - K) / (K + w2);
        pre.a1 = (w2 - K) / (K + w2);
        FirstOrder de;
        de.b0 = 1.0 / pre.b0;
        de.b1 = pre.a1 / pre.b0;
        de.a1 = pre.b1 / pre.b0;
        // the 4th-order Butterworth low-pass as two cookbook sections (Q 0.5412, 1.3066)
        const auto fc = std::min (filterHz, 0.42 * rate);
        const auto lp = [&] (double q) {
            Biquad b;
            const auto w = 2.0 * pi * fc / rate, cw = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            b.b0 = b.b2 = (1.0 - cw) * 0.5 / a0;
            b.b1 = (1.0 - cw) / a0;
            b.a1 = -2.0 * cw / a0;
            b.a2 = (1.0 - al) / a0;
            return b;
        };
        for (auto& s : st)
        {
            s.pre = pre;
            s.de = de;
            s.aa1 = s.rc1 = lp (0.54119610014619698);
            s.aa2 = s.rc2 = lp (1.3065629648763766);
        }
    }

    // the charge limit at the running rate
    static double saturate (Line& s, double u) noexcept
    {
        const auto v = u * (1.0 / clipHeadroom) + clipBias, root = clipRoot (v);
        const auto y = ((v + s.lastClipIn) / (root + s.lastClipRoot) - biasOut()) * clipHeadroom;
        s.lastClipIn = v;
        s.lastClipRoot = root;
        return y;
    }

    // ... at twice the rate: a half-band up-sampler (zero-stuffed, polyphase: the even output is the delayed input, the
    // odd one the symmetric taps), the curve on both, a half-band down-sampler. The line's signal is low-passed at 10 kHz
    // before it, so the half-band only has to pass 0 … 10 kHz and stop the images and harmonics above fs − 10 kHz; what
    // folds between 10 kHz and fs / 2 is removed by the reconstruction filter
    double saturate2x (Line& s, double u) noexcept
    {
        auto& o = s.os;
        o.in[(std::size_t) o.inAt] = u;
        const auto x = [&o] (int back) { return o.in[(std::size_t) ((o.inAt - back) & (Oversampler::inSize - 1))]; };
        // the centre is halfTaps input samples back; the odd sample sits half-way to the next one
        double odd = 0.0;
        for (int j = 0; j < halfTaps; ++j)
            odd += hb[(std::size_t) j] * (x (halfTaps + j) + x (halfTaps - 1 - j));
        const auto even = x (halfTaps);
        o.inAt = (o.inAt + 1) & (Oversampler::inSize - 1);
        const auto y0 = saturate (s, even), y1 = saturate (s, 2.0 * odd);
        // the down-sampler: centre tap ½ on an even sample, the odd taps on the odd ones half a sample either side of it
        o.mid[(std::size_t) o.midAt] = y0;
        o.side[(std::size_t) o.midAt] = y1;
        const auto m = [&o] (int back) { return o.mid[(std::size_t) ((o.midAt - back) & (Oversampler::midSize - 1))]; };
        const auto sd = [&o] (int back) { return o.side[(std::size_t) ((o.midAt - back) & (Oversampler::midSize - 1))]; };
        double out = 0.5 * m (halfTaps);
        for (int j = 0; j < halfTaps; ++j)
            out += hb[(std::size_t) j] * (sd (halfTaps + 1 + j) + sd (halfTaps - j));
        o.midAt = (o.midAt + 1) & (Oversampler::midSize - 1);
        return out;
    }

    void updateLoss() noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        for (int k = 0; k < 2; ++k)
        {
            const auto seconds = std::max (delays[(std::size_t) k], 1.0) / rate;
            const auto fc = std::min ((double) bbdStages / (2.0 * seconds) / clockLossDivider, 0.45 * rate);
            st[(std::size_t) k].lossK = 1.0 - std::exp (-2.0 * pi * fc / rate);
        }
    }

    // 4-point Hermite read `d` samples behind the sample just written
    double read (int k, double d) const noexcept
    {
        d = std::clamp (d, 1.0, (double) lineSize - 4.0);
        const auto whole = (int) d;
        const auto t = d - whole;
        const auto& b = lines[(std::size_t) k];
        const auto at = [&] (int back) { return (double) b[(std::size_t) ((write - back) & (lineSize - 1))]; };
        const auto ym1 = at (whole - 1), y0 = at (whole), y1 = at (whole + 1), y2 = at (whole + 2);
        const auto c1 = 0.5 * (y1 - ym1), c2 = ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym1) + 1.5 * (y0 - y1);
        return ((c3 * t + c2) * t + c1) * t + y0;
    }

    double nextNoise() noexcept
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return (double) seed * (2.0 / 4294967296.0) - 1.0;
    }

    void flushDenormals() noexcept
    {
        const auto tiny = [] (double& v) { if (std::abs (v) < 1.0e-30) v = 0.0; };
        for (auto& s : st)
        {
            for (auto* b : { &s.aa1, &s.aa2, &s.rc1, &s.rc2 })
            {
                tiny (b->z1);
                tiny (b->z2);
            }
            tiny (s.pre.z);
            tiny (s.de.z);
            tiny (s.loss);
            tiny (s.dc);
        }
        for (auto& c : companders)
        {
            tiny (c.envIn);
            tiny (c.envOut);
        }
    }

    // a line's running state back to rest (its coefficients stay)
    static void clearLine (Line& s) noexcept
    {
        for (auto* b : { &s.aa1, &s.aa2, &s.rc1, &s.rc2 })
            b->z1 = b->z2 = 0.0;
        s.pre.z = s.de.z = 0.0;
        s.loss = s.dc = 0.0;
        s.lastClipIn = clipBias;
        s.lastClipRoot = clipRoot (clipBias);
        s.os = {};
    }

    // after the tail: every state at rest, so the next sound starts from silence and the idle blocks cost nothing
    void sleep() noexcept
    {
        for (auto& line : lines)
            line.fill (0.0f);
        for (auto& s : st)
            clearLine (s);
        for (auto& c : companders)
            c.reset();
        asleep = true;
    }

    double rate = 48000.0, smoothK = 0.0, delayK = 0.0, dcK = 0.0, phase = 0.0, wetLatency = 0.0;
    bool oversample = true;
    std::array<double, halfTaps> hb {};
    int lossChunk = 16, lossCount = 0;
    std::array<std::array<float, lineSize>, 2> lines {};
    int write = 0;
    std::array<Compander, 2> companders {};
    std::array<Line, 2> st {};
    std::array<double, 2> delays { 0.0, 0.0 };
    Targets now {};
    bool primed = false, asleep = false, lfoHeld = false;
    long long silent = 0;
    std::uint32_t seed = 0x2545f491u;
    float meterIn = 0.0f, meterOut = 0.0f, meterLine = 0.0f, meterComp = 0.0f;
};
} // namespace lynx::diptych
