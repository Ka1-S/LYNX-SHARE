#pragma once

// Ember Saturator's "Classic" voicing (round 136, vox136): a five-style saturator whose structure and constants were
// measured black-box on the official Soundtoys Decapitator trial (hosted through the VST3 API, fed signals, outputs
// measured; nothing decompiled or copied) so that the projects that used it sound the same through LYNX
// (docs/analise/REA_rodada136.md). LYNX's own code: a pre-emphasised, oversampled asymmetric soft clipper with a
// signal-dependent bias, a de-emphasis and a DC blocker, between the original's measured control laws.
//
//   in ─► Low cut (2nd-order high-pass; Thump = a resonant one) ─► Tone (2nd-order tilt) ─► pre-emphasis ─► drive gain
//      (+ Punish) ─► ×4 oversampled curve (its bias follows the level) ─► de-emphasis ─► DC blocker ─► style FIR
//      ─► High cut (31-tap linear-phase FIR, gentle / steep) ─► mix with the aligned dry input ─► output

#include <array>
#include <vector>

#include "core/Biquad.h"
#include "core/HalfBandBlock.h"
#include "core/MixSuite.h"

namespace lynx::emberclassic
{
constexpr int styleFirTaps = 16;

// one style's fitted constants (the tables live in EmberClassic.cpp)
struct StyleModel
{
    double gain0Db = -2.0, gainPerUnitDb = 3.3; // drive 0 … 10 → curve input gain in dB
    double punishDb = 9.7;
    double outDb = 0.0;                         // output scale after the curve
    // pre-emphasis (undone after the curve): a low shelf and a high shelf (first order)
    double preLowHz = 200.0, preLowDb = 0.0, preHighHz = 3000.0, preHighDb = 0.0;
    // curve: s(v) = v / (1 + |v/c|^p)^(1/p) with its own c, p on each side; y = s(v + b) − s(b)
    double cPos = 1.0, pPos = 2.0, cNeg = 1.0, pNeg = 2.0;
    double bias = 0.0;                          // static bias (even harmonics)
    double biasDyn = 0.0;                       // bias added per unit of the low-passed curve output
    double envAttackMs = 5.0, envReleaseMs = 50.0;
    double dcHz = 13.0;                         // DC blocker after the curve
    std::array<double, styleFirTaps> fir { 1.0 }; // the style's own linear colour (base rate, causal)
    // round 165 [EXEC trial, REA_rodada165ha §1]: Punish's measured law — it adds punishLawDb + punishLawPerUnitDb × drive
    // before the curve (round 136's constant punishDb was fitted on a reading the trial gets wrong right after a toggle)
    double punishLawDb = 14.0, punishLawPerUnitDb = 0.4;
    // round 190ar [EXEC trial, black-box]: the coupling ahead of the curve. Driven hard, the reference's square wave is
    // not half and half: the side with the lower ceiling lasts longer (67 … 77 % of the period in styles E, T and P from
    // −21 dBFS up at drive 10) and the two ceilings keep their sum, so the curve's own output averages to nothing. The
    // bias takes the integral of the curve's output (less its value at rest), `servo` per millisecond, with a slow leak;
    // 0 = no coupling (every round before)
    double servo = 0.0, servoLeakMs = 3000.0;
};

constexpr int styleCount = 5;                   // A, E, N, T, P
const StyleModel& styleModel (int style) noexcept;
// round 165: the constants with Punish on (its measured law; style A also its own fitted curve)
const StyleModel& punishModel (int style) noexcept;

// control laws of the original (normalised 0 … 1 values as its parameters use them)
double driveUnits (float v) noexcept;           // 0 … 10
double toneDb (float v) noexcept;               // −12 … +12
double lowCutHz (float v) noexcept;             // 20 Hz … 1 kHz (log)
double highCutHz (float v) noexcept;            // 1 … 20 kHz (log)
double outputDb (float v) noexcept;             // −24 … 0 dB
int styleOf (float v) noexcept;

// round 165 [EXEC: her 63 saved states]: the reference's Auto moves the Output knob opposite to Drive in its editor
// (−1.6 dB per Drive unit; the audio path itself is unchanged). The Output value (0 … 1) after Drive moves from
// `driveFrom` to `driveTo` (0 … 1), clamped to the knob's range.
constexpr double autoDbPerUnit = -1.6;
float autoOutput (float output, float driveFrom, float driveTo) noexcept;

struct Settings
{
    int style = 0;
    double drive = 0.0;                         // 0 … 10
    bool punish = false, thump = false, steep = false;
    double lowCutHz = 20.0, toneDb = 0.0, highCutHz = 20000.0;
    double mix = 1.0;                           // 0 … 1, linear
    double outputDb = 0.0;
    bool measuredPunish = true;                 // round 165: Punish's measured law (false = round 136's +9.75 dB)
    bool hotCoupling = true;                    // round 190ar: the high-drive tables with the coupling (false = round trial187b's)
    // round 190ym (190yf's D4, EffectSlot::engineRev 10): the curve's two power laws in float with LYNX's own log2 /
    // exp2 (curveFast) instead of four libm pow calls in double per oversampled sample; false = the old law, bit for bit
    bool fastCurve = false;
    bool operator== (const Settings&) const = default;
};

// Round 191a-C (tests): block()'s post-curve loop on both channels at once (on, the default) or channel by channel (off,
// the old way); the samples are the same either way
void setPairedPost (bool on) noexcept;

class Engine
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    // `model` overrides the style's table (the fitting lab); null = the table
    void set (const Settings&, const StyleModel* model = nullptr);
    void process (float* left, float* right, int n) noexcept;
    static int latency() noexcept;              // base-rate samples: Ember's own (mixsuite::Oversampler::latency())

private:
    struct OnePole
    {
        double b0 = 1.0, b1 = 0.0, a1 = 0.0, z[2] {};
        float process (float x, int c) noexcept { const auto y = b0 * x + z[c]; z[c] = b1 * x - a1 * y; return (float) y; }
        void reset() noexcept { z[0] = z[1] = 0.0; }
    };
    // ×4 half-band oversampler (two stages, 59 and 19 taps) — shorter than mixsuite::Oversampler so that it and the
    // High cut's 31-tap FIR fit in Ember's fixed latency
    class Os4
    {
    public:
        Os4();
        void reset() noexcept;
        static int latency() noexcept;      // base-rate samples (34)
        template <typename F>
        float run (float x, F&& f) noexcept
        {
            float a, b, c, d;
            up (st[0], x, a, b);
            // the curve runs on c, then on d (it may keep state): one order on every compiler — Clang's, which builds the
            // shipped Windows and macOS apps; as call arguments, g++ evaluated them the other way round (rollup 0.1.28,
            // owner decision after round 190gp)
            up (st[1], a, c, d);
            const float c0 = f (c);
            const float d0 = f (d);
            const float y0 = down (st[1], c0, d0);
            up (st[1], b, c, d);
            const float c1 = f (c);
            const float d1 = f (d);
            const float y1 = down (st[1], c1, d1);
            return down (st[0], y0, y1);
        }

        // Round 190gp: run() over a block, stage by stage (core/HalfBandBlock.h): the same samples, `f` called on the
        // same values in the same order as n calls of run() — the even sample, then the odd one, on every compiler
        // (rollup 0.1.28, owner decision: Clang's order, the Windows and macOS builds'; g++ used to call them the other
        // way round, as call arguments)
        template <typename F>
        void process (float* x, int n, F&& f) noexcept
        {
            constexpr int block = 64;
            std::array<float, 2 * block> twice;
            std::array<float, 4 * block> four;
            for (int start = 0; start < n; start += block)
            {
                const int m = std::min (block, n - start);
                halfband::upBlock (st[0], x + start, m, twice.data());
                halfband::upBlock (st[1], twice.data(), 2 * m, four.data());
                for (int i = 0; i < 4 * m; i += 2)
                {
                    four[(std::size_t) i] = f (four[(std::size_t) i]);
                    four[(std::size_t) i + 1] = f (four[(std::size_t) i + 1]);
                }
                halfband::downBlock (st[1], four.data(), 2 * m, twice.data());
                halfband::downBlock (st[0], twice.data(), m, x + start);
            }
        }

        // Round 190zk (CPU, the same samples): two channels' oversamplers in step, block by block — each one's stages and
        // curve calls as process() runs them (its samples in the same order, its own state), so `f2 (a, b)` may work out
        // channel a's and channel b's curve at oversampled sample i together
        template <typename F2>
        static void processPair (Os4& oa, Os4& ob, float* xa, float* xb, int n, F2&& f2) noexcept
        {
            constexpr int block = 64;
            std::array<float, 2 * block> twiceA, twiceB;
            std::array<float, 4 * block> fourA, fourB;
            for (int start = 0; start < n; start += block)
            {
                const int m = std::min (block, n - start);
                halfband::upBlock (oa.st[0], xa + start, m, twiceA.data());
                halfband::upBlock (oa.st[1], twiceA.data(), 2 * m, fourA.data());
                halfband::upBlock (ob.st[0], xb + start, m, twiceB.data());
                halfband::upBlock (ob.st[1], twiceB.data(), 2 * m, fourB.data());
                for (int i = 0; i < 4 * m; ++i)
                    f2 (fourA[(std::size_t) i], fourB[(std::size_t) i]);
                halfband::downBlock (oa.st[1], fourA.data(), 2 * m, twiceA.data());
                halfband::downBlock (oa.st[0], twiceA.data(), m, xa + start);
                halfband::downBlock (ob.st[1], fourB.data(), 2 * m, twiceB.data());
                halfband::downBlock (ob.st[0], twiceB.data(), m, xb + start);
            }
        }

    private:
        struct Stage
        {
            int taps = 0, centreDelay = 0, upPos = 0, downPos = 0;
            std::array<float, 32> coef {};
            std::array<float, 64> upHist {}, evenHist {}, oddHist {};
        };
        static void up (Stage&, float x, float& a, float& b) noexcept;
        static float down (Stage&, float a, float b) noexcept;
        std::array<Stage, 2> st;
        std::array<float, 8> pad {};
        int padPos = 0;
    };
    struct Channel
    {
        double dcX = 0.0, dcY = 0.0, env = 0.0, servo = 0.0;
        Os4 os;
        std::vector<float> dry;                 // delay line of the dry input (latency samples)
        std::vector<float> wetPad;              // the wet path's pad up to the latency
        // (the style / High cut rings are the engine's styleRing / cutRing: round 191a-C)
        int dryPos = 0, stylePos = 0, cutPos = 0, padPos = 0;
    };
    static constexpr int maxBlock = 2048;
    void design();
    void block (float* left, float* right, int n) noexcept;
    float curve (float v, double& env, double& servo) const noexcept;
    float curveFast (float v, double& env, double& servo) const noexcept;
    // round 190zk: curveFast on both channels at once (its four curve sides in the four lanes of one vector)
    void curveFastPair (float& va, double& envA, double& servoA, float& vb, double& envB, double& servoB) const noexcept;

    double sr = 48000.0;
    Settings s;
    StyleModel m;
    Biquad lowCut, tone;
    OnePole preLow, preHigh, postLow, postHigh;
    std::array<float, 31> cut {};               // High cut taps (linear phase, centre at 15)
    double gain = 1.0, out = 1.0, dcA = 0.0, envA = 0.0, envR = 0.0, dryGain = 1.0, servoK = 0.0, servoLeak = 0.0, servoRest = 0.0;
    std::array<Channel, 2> ch;
    // The style FIR's and the High cut's rings of both channels, interleaved: channel c's sample at ring position p is
    // [2p + c]. (Round 190zk: each ring twice over, [p] = [p + 64], so a tap run reads one piece; the style ring holds the
    // floats as doubles, the values its double taps multiplied.) Round 191a-C: interleaved, so that with both channels at
    // the same position (always, unless a block ran one channel alone) one vector load reads both channels' tap
    alignas (16) std::array<double, 256> styleRing {};
    alignas (16) std::array<float, 256> cutRing {};
    std::vector<float> wet, wet2;
    // round 191a-C: block()'s post-curve part (High cut, DC, style FIR, High cut FIR, dry mix) on both channels at once
    void postPair (float* left, float* right, int n, double wetMix, double dryMix, int lat) noexcept;
};
} // namespace lynx::emberclassic
