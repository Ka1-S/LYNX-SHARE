#include "core/EmberClassic.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>

#include "core/FastMath.h"
#include "core/Simd.h"

namespace lynx::emberclassic
{
namespace
{
#include "core/EmberClassicTables.inc"

constexpr double pi = 3.141592653589793;
constexpr int osFactor = 4;
constexpr int cutHalf = 15;
constexpr int osTaps[2] { 59, 19 };            // N = 4k + 3: the centre index (N − 1) / 2 is odd
constexpr double osBeta[2] { 9.0, 8.5 };

double besselI0 (double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 50; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < 1e-12 * sum)
            break;
    }
    return sum;
}

double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }

// The five styles' constants, fitted on the official trial (REA_rodada136 §1; tmp/vox136/lab). Style A is the one
// every state of her corpus uses; E, N, T, P are fitted the same way on the same signal set (round 138: started from
// A's constants with each style's measured colour FIR; mean null over the stairs, bursts and takes at drive 0 … 6:
// E −16.3, N −16.6, T −12.1, P −12.5 dB, from −8.9 … −9.5 with A's curve; A: −25.2 dB). Round 165: each style's
// measured Punish law (the small-signal gain Punish adds at drive 0 … 10, within 0.03 – 0.14 dB of the trial).
const StyleModel styleTable[styleCount] {
    StyleModel { -0.255358, 3.28943, 9.75, -1.14311, 424.977, -0.326658, 1090.62, -0.367324, 0.539481, 1.51943, 1.53834, 2.58446, -0.356477, -1.10167, 69.6495, 124.432, 16.5416,
                 { -0.050348522, 0.45404479, 0.79960583, -0.25489203, 0.00071080674, 0.13172658, -0.18265066, 0.1758486, -0.13859833, 0.089003814, -0.046502489, 0.012880354, 0.0057738622, -0.013574345, 0.012208355, -0.0082160702 }, 13.830, 0.4057 },
    StyleModel { -1.75235, 3.28943, 9.75, 1.11786, 1115.83, 0.0747911, 9922.27, 2.51661, 0.451642, 7.54995, 0.882348, 7.96975, -0.172261, -1.54865, 64.4605, 53.2492, 8.13625,
                 { -0.10601218, 0.88559837, 0.52104064, -0.59799496, 0.51338433, -0.44356996, 0.3946877, -0.32920235, 0.27590921, -0.21574306, 0.16618424, -0.11710939, 0.082003896, -0.04956957, 0.029232918, -0.011986428 }, 14.012, 0.4787 }, // E
    StyleModel { -0.350645, 3.28943, 9.75, -1.63499, 632.752, 1.62653, 1283.86, 0.729425, 0.742618, 5.08067, 1.10494, 5.74673, -0.154669, -1.96319, 28.2141, 36.5461, 13.2041,
                 { -0.057462716, 0.51475856, 0.59565603, -0.1951887, 0.20100539, -0.16211082, 0.1583298, -0.12293189, 0.11337933, -0.08247574, 0.070085289, -0.045254, 0.03620832, -0.01890969, 0.013629928, -0.0037943876 }, 14.139, 0.1029 }, // N
    StyleModel { -0.0156997, 3.28943, 9.75, -0.875387, 42.6041, -2.6432, 5406.14, 2.39267, 0.237349, 2.3023, 1.07218, 4.50339, -0.380718, -2.98134, 127.063, 102.321, 25.3318,
                 { -0.095832879, 0.81800219, 0.58278911, -0.55857331, 0.43114637, -0.35812354, 0.31761663, -0.26122303, 0.22193496, -0.17084589, 0.13440571, -0.092138368, 0.067173398, -0.038256847, 0.024569006, -0.0080880511 }, 14.017, 0.5118 }, // T
    StyleModel { 0.703021, 3.28943, 9.75, -0.757538, 174.47, 4.1792, 1155.66, 1.21455, 0.203818, 3.41136, 1.40577, 2.1345, -0.476152, -2.62538, 94.3472, 69.8909, 39.9236,
                 { -0.07587156, 0.67775215, 0.59516886, -0.39260415, 0.32049256, -0.26406084, 0.24365413, -0.19383356, 0.17184911, -0.12649202, 0.10493743, -0.067138583, 0.053183781, -0.026498863, 0.020158807, -0.0039552972 }, 13.924, 0.7414 }, // P
};

// analog biquad (b2 s² + b1 s + b0) / (a2 s² + a1 s + a0), s = j·f in Hz → digital by the bilinear transform
// prewarped at `hz`
void bilinear (Biquad& f, double sr, double hz, double b2, double b1, double b0, double a2, double a1, double a0) noexcept
{
    const double k = hz / std::tan (pi * hz / sr); // s = k (1 − z⁻¹) / (1 + z⁻¹)
    const double k2 = k * k;
    f.set (b2 * k2 + b1 * k + b0, 2.0 * (b0 - b2 * k2), b2 * k2 - b1 * k + b0,
           a2 * k2 + a1 * k + a0, 2.0 * (a0 - a2 * k2), a2 * k2 - a1 * k + a0);
}

// first-order bilinear shelf: gain `db` below (low) or above (high) `hz`, unity on the other side
template <typename P>
void shelf1 (P& f, double sr, double hz, double db, bool high) noexcept
{
    const auto g = dbToGain (db);
    const auto k = std::tan (pi * std::min (hz, sr * 0.45) / sr);
    double b0, b1;
    if (high) { b0 = g + k; b1 = k - g; }
    else { b0 = 1.0 + g * k; b1 = g * k - 1.0; }
    const double a0 = 1.0 + k, a1 = k - 1.0;
    f.b0 = b0 / a0; f.b1 = b1 / a0; f.a1 = a1 / a0;
}
// round 165 [EXEC trial, REA_rodada165ha §2]: style A with Punish on drives its curve differently (harder negative
// knee, less dynamic bias) — fitted on the trial's renders at drives 1 / 3 / 6 / 10 (stairs, bursts, two takes): mean
// null −10.0 dB with A's own curve → −17.4 dB. The other styles keep their own curve under Punish (not measured yet).
StyleModel punishModelA()
{
    auto m = styleTable[0];
    m.punishLawDb = 13.7233;
    m.punishLawPerUnitDb = 0.346217;
    m.outDb = -0.888831;
    m.cPos = 0.471376;
    m.pPos = 2.69529;
    m.cNeg = 1.11787;
    m.pNeg = 6.67158;
    m.bias = -0.166177;
    m.biasDyn = -0.249233;
    m.envAttackMs = 130.526;
    m.envReleaseMs = 40.9654;
    return m;
}
// round trial187b [EXEC trial, black-box]: the styles at high drive. The table above was fitted at drives 0 … 6; at 8 / 10
// the trial came out quieter than it and with a softer knee (programme level error before: A +0.8, E +5.1, T / P +2.4,
// E with Punish +4.4 dB). A "hot" model per style (and per style with Punish), fitted on the trial's renders at drives
// 8 / 9 / 10 (sweep, stair, drums, music, vocal; Tone, Mix, Low cut, Thump and Steep variants; round tp172d's E 6 / N 8
// takes) with trial187b/fit/emberfit (coordinate descent on the null plus twice the level error, knees ≥ 0.05): the
// curve blends from the table at drive 5 to it at drive 10, and its output trim keeps the table's small-signal gain, so
// round 136 / 165's drive and Punish laws (measured at −70 dBFS) are unchanged. Level error after: within 0.3 dB (E
// with Punish −1.0); fxparity on those takes 3.1 → 3.8, round tp172d's 4.8 → 5.0. Below drive 5 nothing changes.
struct HotModel { double outDb, cPos, pPos, cNeg, pNeg, bias, biasDyn, envAttackMs, envReleaseMs, preLowDb, preHighDb, servo = 0.0; };
constexpr double servoMax = 256.0; // the coupling's bias, in the curve's units (drive 10 with Punish at full scale: about 180)
constexpr double hotFromDrive = 5.0;
constexpr HotModel hotTable[styleCount] {
    { -1.1431, 0.3616, 3.6867, 1.5383, 2.2379, -0.3772, -1.0326, 69.650, 124.432, 0.257, 0.721 }, // A
    { 1.1179, 0.0686, 1.5908, 0.3965, 1.9849, -0.1363, -2.1967, 55.816, 53.249, -1.180, 7.560 }, // E
    { -1.6350, 0.7426, 1.2038, 1.1049, 1.7309, -0.0687, -1.1247, 21.276, 36.546, 0.827, 0.557 }, // N
    { -0.8754, 0.1859, 0.8000, 0.8300, 3.0187, -0.2836, -7.3109, 76.981, 6.906, -2.220, 0.793 }, // T
    { -0.7575, 0.0500, 0.9239, 0.9423, 3.1843, -0.4272, -1.6654, 77.567, 69.891, 0.223, 2.667 }, // P
};
constexpr HotModel hotPunishTable[styleCount] {
    { -0.8888, 0.4714, 1.9697, 1.1179, 2.0146, -0.1238, -0.1292, 130.526, 40.965, -0.327, -0.079 }, // A
    { 1.1179, 0.0500, 7.5499, 0.2492, 11.8895, -0.0689, -2.9887, 64.460, 53.249, 1.163, 0.444 }, // E
    { -1.6350, 0.4480, 3.9332, 0.9944, 1.7588, -0.1014, -1.4262, 22.194, 36.546, 1.730, 1.382 }, // N
    { -0.8754, 0.2302, 0.9660, 0.6969, 1.9523, -0.2115, -6.8423, 127.063, 102.321, -1.284, 2.496 }, // T
    { -0.7575, 0.0636, 3.4114, 1.2090, 2.9207, -0.2295, -5.1214, 94.347, 69.891, 0.179, 2.199 }, // P
};
// round 190ar [EXEC trial, black-box]: the high-drive tables fitted again with the coupling ahead of the curve
// (StyleModel::servo). On a 1 kHz tone at drive 10 the reference's square wave is uneven in styles E, T and P: the
// lower ceiling lasts 67 … 77 % of the period from −21 dBFS up (+0.33 / −0.85 in T, +0.32 / −0.85 in P) and its second
// harmonic stays near −10 dB, where round trial187b's tables went even (±0.42, second harmonic −41 dB at −3 dBFS).
// Fitted with parity190ar/ember/emfit3 (coordinate descent from a zero static bias: the null plus twice the level error
// on round trial187b's takes and round trial190k's stairs), then both ceilings trimmed (T −0.7, P −0.3 dB) so that no
// take's level moves over a score step. Fit error T −3.2 → −6.2, P −2.0 → −5.4, P with Punish −4.8 → −5.9 dB; fxparity
// on the 100 high-drive takes 3.76 → 3.91 (12 up, none down), their null −7.5 → −8.3 dB. Styles A and N, T and E with
// Punish and E keep round trial187b's rows: A and N had no gain, the other three each put one take a score step down.
constexpr HotModel hotTable190[styleCount] {
    { -1.1431, 0.3616, 3.6867, 1.5383, 2.2379, -0.3772, -1.0326, 69.650, 124.432, 0.257, 0.721, 0.00000 }, // A
    { 1.1179, 0.0686, 1.5908, 0.3965, 1.9849, -0.1363, -2.1967, 55.816, 53.249, -1.180, 7.560, 0.00000 }, // E
    { -1.6350, 0.7426, 1.2038, 1.1049, 1.7309, -0.0687, -1.1247, 21.276, 36.546, 0.827, 0.557, 0.00000 }, // N
    { -0.8754, 0.3321, 1.0334, 0.5689, 1.0842, 0.0600, -20.6108, 381.289, 1.394, -2.156, 2.393, 0.23599 }, // T
    { -0.7575, 0.3574, 1.4231, 0.9564, 1.3208, 0.0600, -12.7504, 233.958, 1.763, 0.223, 0.779, 0.66766 }, // P
};
constexpr HotModel hotPunishTable190[styleCount] {
    { -0.8888, 0.4714, 1.9697, 1.1179, 2.0146, -0.1238, -0.1292, 130.526, 40.965, -0.327, -0.079, 0.00000 }, // A
    { 1.1179, 0.0500, 7.5499, 0.2492, 11.8895, -0.0689, -2.9887, 64.460, 53.249, 1.163, 0.444, 0.00000 }, // E
    { -1.6350, 0.4480, 3.9332, 0.9944, 1.7588, -0.1014, -1.4262, 22.194, 36.546, 1.730, 1.382, 0.00000 }, // N
    { -0.8754, 0.2302, 0.9660, 0.6969, 1.9523, -0.2115, -6.8423, 127.063, 102.321, -1.284, 2.496, 0.00000 }, // T
    { -0.7575, 0.5520, 6.8267, 0.6636, 4.7504, 0.0816, -6.6904, 73.932, 1.763, -0.577, 1.579, 0.29524 }, // P
};

StyleModel hotBlend (const StyleModel& b, const HotModel& h, double drive) noexcept
{
    const double w = std::clamp ((drive - hotFromDrive) / (10.0 - hotFromDrive), 0.0, 1.0);
    if (w <= 0.0)
        return b;
    auto m = b;
    const auto mix = [w] (double x, double y) { return x + w * (y - x); };
    m.outDb = mix (b.outDb, h.outDb);
    m.cPos = mix (b.cPos, h.cPos);
    m.pPos = mix (b.pPos, h.pPos);
    m.cNeg = mix (b.cNeg, h.cNeg);
    m.pNeg = mix (b.pNeg, h.pNeg);
    m.bias = mix (b.bias, h.bias);
    m.biasDyn = mix (b.biasDyn, h.biasDyn);
    m.envAttackMs = mix (b.envAttackMs, h.envAttackMs);
    m.envReleaseMs = mix (b.envReleaseMs, h.envReleaseMs);
    m.preLowDb = mix (b.preLowDb, h.preLowDb);
    m.preHighDb = mix (b.preHighDb, h.preHighDb);
    m.servo = mix (b.servo, h.servo);
    // the small-signal gain stays the table's (the measured drive / Punish laws): the output trim makes up the curve's
    // slope at its bias, side'(b) = (1 + |b / c|^p)^(−(1 + p) / p)
    const auto slopeDb = [] (const StyleModel& q) {
        const double c = q.bias >= 0.0 ? q.cPos : q.cNeg, p = q.bias >= 0.0 ? q.pPos : q.pNeg;
        return 20.0 * std::log10 (std::pow (1.0 + std::pow (std::abs (q.bias / c), p), -(1.0 + p) / p));
    };
    m.outDb += (b.outDb + slopeDb (b)) - (m.outDb + slopeDb (m));
    return m;
}
} // namespace

const StyleModel& styleModel (int style) noexcept { return styleTable[std::clamp (style, 0, styleCount - 1)]; }

const StyleModel& punishModel (int style) noexcept
{
    // round 172d [black-box, the trial with Auto off and Output at 0 dB, music and stairs at drives 2 … 8]: E / N / T / P
    // with Punish on saturate much lower than their own curve under the +14 dB law (loud music 1 … 8 dB quieter, T alike
    // at drives 2 / 4 / 8): their curve scales down (knees and bias alike, so the small-signal law above is unchanged)
    static const std::array<StyleModel, styleCount> models = []
    {
        std::array<StyleModel, styleCount> x;
        constexpr double knee[styleCount] = { 1.0, 0.40, 0.90, 0.65, 0.86 };
        for (int i = 0; i < styleCount; ++i)
        {
            x[(size_t) i] = i == 0 ? punishModelA() : styleModel (i);
            x[(size_t) i].cPos *= knee[i];
            x[(size_t) i].cNeg *= knee[i];
            x[(size_t) i].bias *= knee[i]; // the whole curve scales (its envelope too, so biasDyn stays): the slope
                                           // at the bias, the small-signal gain, is the same
        }
        return x;
    }();
    return models[(size_t) std::clamp (style, 0, styleCount - 1)];
}

// [EXEC] the trial's own value → text laws (VST3 parameter read-back, REA_rodada136 §1)
double driveUnits (float v) noexcept { return 10.0 * std::clamp ((double) v, 0.0, 1.0); }
double toneDb (float v) noexcept { return -12.0 + 24.0 * std::clamp ((double) v, 0.0, 1.0); }
double lowCutHz (float v) noexcept { return 20.0 * std::pow (50.0, std::clamp ((double) v, 0.0, 1.0)); }
double highCutHz (float v) noexcept { return 1000.0 * std::pow (20.0, std::clamp ((double) v, 0.0, 1.0)); }
double outputDb (float v) noexcept { return -24.0 + 24.0 * std::clamp ((double) v, 0.0, 1.0); }
int styleOf (float v) noexcept { return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * 4.0f), 0, styleCount - 1); }

float autoOutput (float output, float driveFrom, float driveTo) noexcept
{
    const auto db = outputDb (output) + autoDbPerUnit * (driveUnits (driveTo) - driveUnits (driveFrom));
    return (float) std::clamp ((db + 24.0) / 24.0, 0.0, 1.0);
}

// ---- the ×4 oversampler (same half-band polyphase scheme as mixsuite::Oversampler, shorter filters)
Engine::Os4::Os4()
{
    for (int k = 0; k < 2; ++k)
    {
        auto& stage = st[(std::size_t) k];
        const int n = osTaps[k], c = (n - 1) / 2;
        const auto i0b = besselI0 (osBeta[k]);
        double sum = 0.0;
        std::array<double, 32> h {};
        for (int j = 0; 2 * j < n; ++j)
        {
            const int t = 2 * j - c;
            const auto r = (double) t / c;
            const auto w = besselI0 (osBeta[k] * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
            h[(std::size_t) j] = std::sin (0.5 * pi * t) / (0.5 * pi * t) * w;
            sum += h[(std::size_t) j];
        }
        stage.taps = (n + 1) / 2;
        for (int j = 0; j < stage.taps; ++j)
            stage.coef[(std::size_t) j] = (float) (h[(std::size_t) j] * 0.5 / sum);
        stage.centreDelay = (c - 1) / 2;
    }
}

void Engine::Os4::reset() noexcept
{
    for (auto& s : st)
    {
        s.upHist.fill (0.0f);
        s.evenHist.fill (0.0f);
        s.oddHist.fill (0.0f);
        s.upPos = s.downPos = 0;
    }
    pad.fill (0.0f);
    padPos = 0;
}

// raw path: stage 1 (59 taps) 29 base samples, stage 2 (19 taps) 9 samples at 2× = 4.5 → 33.5, plus the half sample
// of the 4× → base alignment: 34 [EXEC: impulse test in tests/VoiceMatch136Tests.inc]
int Engine::Os4::latency() noexcept { return 34; }

void Engine::Os4::up (Stage& s, float x, float& a, float& b) noexcept
{
    const int L = s.taps;
    s.upPos = s.upPos == 0 ? L - 1 : s.upPos - 1;
    s.upHist[(std::size_t) s.upPos] = s.upHist[(std::size_t) (s.upPos + L)] = x;
    const float* hist = s.upHist.data() + s.upPos;
    float acc = 0.0f;
    for (int j = 0; j < L; ++j)
        acc += s.coef[(std::size_t) j] * hist[j];
    a = 2.0f * acc;
    b = hist[s.centreDelay];
}

float Engine::Os4::down (Stage& s, float a, float b) noexcept
{
    const int L = s.taps;
    s.downPos = s.downPos == 0 ? L - 1 : s.downPos - 1;
    s.evenHist[(std::size_t) s.downPos] = s.evenHist[(std::size_t) (s.downPos + L)] = a;
    s.oddHist[(std::size_t) s.downPos] = s.oddHist[(std::size_t) (s.downPos + L)] = b;
    const float* even = s.evenHist.data() + s.downPos;
    float acc = 0.0f;
    for (int j = 0; j < L; ++j)
        acc += s.coef[(std::size_t) j] * even[j];
    return acc + 0.5f * s.oddHist[(std::size_t) (s.downPos + s.centreDelay + 1)];
}

int Engine::latency() noexcept { return mixsuite::Oversampler::latency(); }

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    wet.assign ((size_t) maxBlock, 0.0f);
    wet2.assign ((size_t) maxBlock, 0.0f);
    for (auto& c : ch)
    {
        c.dry.assign ((size_t) latency(), 0.0f);
        c.wetPad.assign ((size_t) std::max (1, latency() - Os4::latency() - cutHalf), 0.0f);
    }
    design();
    reset();
}

void Engine::reset() noexcept
{
    lowCut.reset();
    tone.reset();
    for (auto* p : { &preLow, &preHigh, &postLow, &postHigh }) p->reset();
    for (auto& c : ch)
    {
        c.dcX = c.dcY = 0.0;
        c.env = 0.0;
        c.servo = 0.0;
        c.os.reset();
        std::fill (c.dry.begin(), c.dry.end(), 0.0f);
        std::fill (c.wetPad.begin(), c.wetPad.end(), 0.0f);
        c.padPos = 0;
        c.dryPos = c.stylePos = c.cutPos = 0;
    }
    styleRing.fill (0.0);
    cutRing.fill (0.0f);
}

void Engine::set (const Settings& settings, const StyleModel* model)
{
    s = settings;
    if (model != nullptr)
        m = *model;
    else
    {
        const bool p = s.punish && s.measuredPunish;
        const int st = std::clamp (s.style, 0, styleCount - 1);
        const auto& hot = s.hotCoupling ? (p ? hotPunishTable190 : hotTable190)[st] : (p ? hotPunishTable : hotTable)[st];
        m = hotBlend (p ? punishModel (st) : styleModel (st), hot, s.drive);
    }
    design();
}

void Engine::design()
{
    // [EXEC] Low cut: a 2nd-order high-pass at the knob's frequency, Q 0.847; Thump raises its Q to 1.51 (the bump
    // sits at the corner). Max error 0.1–0.4 dB over 20 Hz … 1 kHz (REA_rodada136 §1.2).
    const double fc = std::clamp (s.lowCutHz, 10.0, sr * 0.4), q = s.thump ? 1.5133 : 0.8466;
    bilinear (lowCut, sr, fc, 1.0 / (fc * fc), 0.0, 0.0, 1.0 / (fc * fc), 1.0 / (q * fc), 1.0);
    // [EXEC] Tone: a 2nd-order tilt: poles fixed (494.6 Hz, Q 0.352), zeros at 494.6 · 10^(−0.9946 t / 20) Hz, the
    // highs at +0.3935 t dB (t > 0) / +1.5885 t dB (t < 0); within 0.25 dB over ±12 dB
    {
        const double t = std::clamp (s.toneDb, -12.0, 12.0), fp = 494.569, qq = 0.3520;
        const double fz = fp * std::pow (10.0, -t * 0.9946 / 20.0);
        const double g = dbToGain ((t > 0 ? 0.3935 : 1.5885) * t);
        bilinear (tone, sr, 1000.0, g, g * fz / qq, g * fz * fz, 1.0, fp / qq, fp * fp);
    }

    shelf1 (preLow, sr, m.preLowHz, m.preLowDb, false);
    shelf1 (preHigh, sr, m.preHighHz, m.preHighDb, true);
    shelf1 (postLow, sr, m.preLowHz, -m.preLowDb, false);
    shelf1 (postHigh, sr, m.preHighHz, -m.preHighDb, true);

    // [EXEC] High cut: the measured 31-tap linear-phase FIR, interpolated between the grid points of the knob
    {
        const double v = std::clamp (std::log (std::clamp (s.highCutHz, 1000.0, 20000.0) / 1000.0) / std::log (20.0), 0.0, 1.0)
                         * (highCutGrid - 1);
        const int k0 = std::min ((int) v, highCutGrid - 2);
        const double a = v - k0;
        const auto& t0 = highCutTaps[s.steep ? 1 : 0][k0];
        const auto& t1 = highCutTaps[s.steep ? 1 : 0][k0 + 1];
        for (int i = 0; i <= cutHalf; ++i)
        {
            const auto c = (float) ((1.0 - a) * t0[i] + a * t1[i]);
            cut[(size_t) (cutHalf + i)] = c;
            cut[(size_t) (cutHalf - i)] = c;
        }
    }

    {
        const double mi = std::clamp (s.mix, 0.0, 1.0) * (dryMixSteps - 1);
        const double oi = std::clamp (-s.outputDb, 0.0, 24.0) / 2.0;
        const int m0 = std::min ((int) mi, dryMixSteps - 2), o0 = std::min ((int) oi, dryOutSteps - 2);
        const double fm = mi - m0, fo = oi - o0;
        const double db = (1 - fm) * ((1 - fo) * dryGainDb[m0][o0] + fo * dryGainDb[m0][o0 + 1])
                          + fm * ((1 - fo) * dryGainDb[m0 + 1][o0] + fo * dryGainDb[m0 + 1][o0 + 1]);
        dryGain = dbToGain (db);
    }
    const double osr = sr * osFactor; // the curve (and the bias envelope) runs at 4×
    const double drive = std::clamp (s.drive, 0.0, 10.0);
    const double punish = ! s.punish ? 0.0 : s.measuredPunish ? m.punishLawDb + m.punishLawPerUnitDb * drive : m.punishDb;
    gain = dbToGain (m.gain0Db + m.gainPerUnitDb * drive + punish);
    out = dbToGain (m.outDb);
    dcA = std::exp (-2.0 * pi * m.dcHz / sr);
    envA = std::exp (-1.0 / (std::max (m.envAttackMs, 0.01) * 0.001 * osr));
    envR = std::exp (-1.0 / (std::max (m.envReleaseMs, 0.01) * 0.001 * osr));
    // round 190ar: the coupling's integrator (per sample at the curve's rate), its leak and the curve's output at rest
    servoK = std::max (m.servo, 0.0) * 1000.0 / osr;
    servoLeak = 1000.0 / (std::max (m.servoLeakMs, 1.0) * osr);
    {
        const double c = m.bias >= 0.0 ? m.cPos : m.cNeg, p = m.bias >= 0.0 ? m.pPos : m.pNeg;
        servoRest = m.bias / std::pow (1.0 + std::pow (std::abs (m.bias / c), p), 1.0 / p);
    }
}

float Engine::curve (float v, double& env, double& servo) const noexcept
{
    // the bias follows the curve's own low-passed output (a coupling capacitor charged by the asymmetric current:
    // "blocking" distortion), with separate charge / discharge times [model fitted to the trial, §1.3]
    const double b = m.bias + m.biasDyn * env - servo; // (servo stays 0 without the coupling)
    auto side = [this] (double x) noexcept
    {
        const double c = x >= 0.0 ? m.cPos : m.cNeg, p = x >= 0.0 ? m.pPos : m.pNeg;
        return x / std::pow (1.0 + std::pow (std::abs (x / c), p), 1.0 / p);
    };
    const double z = side ((double) v + b);
    const double y = z - side (b);
    env = y + (y > env ? envA : envR) * (env - y);
    if (servoK > 0.0) // round 190ar: the coupling charges with the curve's output (bounded: a stuck input cannot run it away)
        servo = std::clamp (servo + servoK * (z - servoRest) - servoLeak * servo, -servoMax, servoMax);
    return (float) y;
}

namespace
{
// round 190ym: log2 of a positive normal float: the exponent, then the atanh series of the mantissa folded into
// [√½, √2) (|s| <= 0.1716, to s^9: under 2e-8 absolute). LYNX's own textbook series, as core/FastMath.h's double one
inline float log2Fast (float x) noexcept
{
    auto u = fastmath::detail::bitsOf (x);
    int e = (int) (u >> 23) - 127;
    float m = fastmath::detail::floatFromBits ((u & 0x7fffffu) | 0x3f800000u);
    if (m > 1.41421356f)
    {
        m *= 0.5f;
        ++e;
    }
    const float t = (m - 1.0f) / (m + 1.0f), t2 = t * t;
    return (float) e + t * (2.88539008f + t2 * (0.961796694f + t2 * (0.577078016f + t2 * (0.412198583f + t2 * 0.320598898f))));
}
inline float exp2Fast (float y) noexcept { return fastmath::expf (std::clamp (y, -125.0f, 126.0f) * 0.693147181f); }
} // namespace

// round 190ym: the same curve with each x / (1 + |x / c|^p)^(1 / p) as x · 2^(−log2 (1 + 2^(p · log2 |x / c|)) / p) in
// float (relative error ~1e-6 against the double libm law; |x / c| under 1e-20 is the curve's unit slope)
float Engine::curveFast (float v, double& env, double& servo) const noexcept
{
    const double b = m.bias + m.biasDyn * env - servo;
    auto side = [this] (double xd) noexcept
    {
        const float x = (float) xd;
        const float c = x >= 0.0f ? (float) m.cPos : (float) m.cNeg, p = x >= 0.0f ? (float) m.pPos : (float) m.pNeg;
        const float a = std::abs (x / c);
        if (a < 1.0e-20f)
            return (double) x;
        const float t = exp2Fast (p * log2Fast (a));
        return (double) (x * exp2Fast (-log2Fast (1.0f + t) / p));
    };
    const double z = side ((double) v + b);
    const double y = z - side (b);
    env = y + (y > env ? envA : envR) * (env - y);
    if (servoK > 0.0)
        servo = std::clamp (servo + servoK * (z - servoRest) - servoLeak * servo, -servoMax, servoMax);
    return (float) y;
}

namespace
{
// Round 190zk (CPU, the same bits): log2Fast / exp2Fast / fastmath::expf on four lanes — every lane runs the scalar
// functions' own float operations in their order (no fused multiply-add anywhere in LYNX's builds), so each lane's result
// is the scalar one's bits
inline __m128 log2Fast4 (__m128 x) noexcept
{
    const auto u = _mm_castps_si128 (x);
    auto e = _mm_sub_epi32 (_mm_srli_epi32 (u, 23), _mm_set1_epi32 (127));
    auto m = _mm_castsi128_ps (_mm_or_si128 (_mm_and_si128 (u, _mm_set1_epi32 (0x7fffff)), _mm_set1_epi32 (0x3f800000)));
    const auto big = _mm_cmpgt_ps (m, _mm_set1_ps (1.41421356f));
    m = _mm_or_ps (_mm_and_ps (big, _mm_mul_ps (m, _mm_set1_ps (0.5f))), _mm_andnot_ps (big, m));
    e = _mm_sub_epi32 (e, _mm_castps_si128 (big)); // (++e where the mantissa was folded: the mask is −1)
    const auto one = _mm_set1_ps (1.0f);
    const auto t = _mm_div_ps (_mm_sub_ps (m, one), _mm_add_ps (m, one)), t2 = _mm_mul_ps (t, t);
    auto q = _mm_add_ps (_mm_set1_ps (0.412198583f), _mm_mul_ps (t2, _mm_set1_ps (0.320598898f)));
    q = _mm_add_ps (_mm_set1_ps (0.577078016f), _mm_mul_ps (t2, q));
    q = _mm_add_ps (_mm_set1_ps (0.961796694f), _mm_mul_ps (t2, q));
    q = _mm_add_ps (_mm_set1_ps (2.88539008f), _mm_mul_ps (t2, q));
    return _mm_add_ps (_mm_cvtepi32_ps (e), _mm_mul_ps (t, q));
}
inline __m128 expf4 (__m128 y) noexcept
{
    y = _mm_min_ps (_mm_max_ps (y, _mm_set1_ps (-87.0f)), _mm_set1_ps (88.0f));
    const auto t = _mm_mul_ps (y, _mm_set1_ps (1.44269504088896341f));
    const auto big = _mm_set1_ps (12582912.0f);
    const auto k = _mm_sub_ps (_mm_add_ps (t, big), big);
    const auto f = _mm_sub_ps (t, k);
    auto p = _mm_set1_ps (0.00015345808058040214f);
    p = _mm_add_ps (_mm_mul_ps (p, f), _mm_set1_ps (0.0013399931188867002f));
    p = _mm_add_ps (_mm_mul_ps (p, f), _mm_set1_ps (0.009618488971821895f));
    p = _mm_add_ps (_mm_mul_ps (p, f), _mm_set1_ps (0.05550328777060705f));
    p = _mm_add_ps (_mm_mul_ps (p, f), _mm_set1_ps (0.24022646890497418f));
    p = _mm_add_ps (_mm_mul_ps (p, f), _mm_set1_ps (0.6931472057372039f));
    p = _mm_add_ps (_mm_mul_ps (p, f), _mm_set1_ps (1.0000000005541934f));
    const auto scale = _mm_castsi128_ps (_mm_slli_epi32 (_mm_add_epi32 (_mm_cvttps_epi32 (k), _mm_set1_epi32 (127)), 23));
    return _mm_mul_ps (p, scale);
}
inline __m128 exp2Fast4 (__m128 y) noexcept
{
    y = _mm_min_ps (_mm_max_ps (y, _mm_set1_ps (-125.0f)), _mm_set1_ps (126.0f));
    return expf4 (_mm_mul_ps (y, _mm_set1_ps (0.693147181f)));
}
} // namespace

// Round 190zk: curveFast's side () on four values at once (channel a: v + b, b; channel b: v + b, b), then each channel's
// envelope and servo in its own order — the same operations as two curveFast calls, so the same bits
void Engine::curveFastPair (float& va, double& envA_, double& servoA, float& vb, double& envB_, double& servoB) const noexcept
{
    const double ba = m.bias + m.biasDyn * envA_ - servoA;
    const double bb = m.bias + m.biasDyn * envB_ - servoB;
    alignas (16) float xs[4] = { (float) ((double) va + ba), (float) ba, (float) ((double) vb + bb), (float) bb };
    const auto x = _mm_load_ps (xs);
    const auto pos = _mm_cmpge_ps (x, _mm_setzero_ps());
    const auto c = _mm_or_ps (_mm_and_ps (pos, _mm_set1_ps ((float) m.cPos)), _mm_andnot_ps (pos, _mm_set1_ps ((float) m.cNeg)));
    const auto p = _mm_or_ps (_mm_and_ps (pos, _mm_set1_ps ((float) m.pPos)), _mm_andnot_ps (pos, _mm_set1_ps ((float) m.pNeg)));
    const auto a = _mm_andnot_ps (_mm_set1_ps (-0.0f), _mm_div_ps (x, c)); // (std::abs: the sign bit cleared)
    const auto tiny = _mm_cmplt_ps (a, _mm_set1_ps (1.0e-20f));
    const auto t = exp2Fast4 (_mm_mul_ps (p, log2Fast4 (a)));
    const auto l = log2Fast4 (_mm_add_ps (_mm_set1_ps (1.0f), t));
    const auto neg = _mm_xor_ps (l, _mm_set1_ps (-0.0f)); // (−log2Fast (…): the sign flipped)
    const auto r = _mm_mul_ps (x, exp2Fast4 (_mm_div_ps (neg, p)));
    alignas (16) float rs[4];
    _mm_store_ps (rs, _mm_or_ps (_mm_and_ps (tiny, x), _mm_andnot_ps (tiny, r)));
    const auto one = [this] (double z, double sideB, double& env, double& servo) noexcept
    {
        const double y = z - sideB;
        env = y + (y > env ? envA : envR) * (env - y);
        if (servoK > 0.0)
            servo = std::clamp (servo + servoK * (z - servoRest) - servoLeak * servo, -servoMax, servoMax);
        return (float) y;
    };
    va = one ((double) rs[0], (double) rs[1], envA_, servoA);
    vb = one ((double) rs[2], (double) rs[3], envB_, servoB);
}

namespace
{
std::atomic<bool> pairedPost { true }; // round 191a-C (tests)
} // namespace

void setPairedPost (bool on) noexcept { pairedPost.store (on, std::memory_order_relaxed); }

void Engine::process (float* left, float* right, int n) noexcept
{
    for (int off = 0; off < n; off += maxBlock)
        block (left != nullptr ? left + off : nullptr, right != nullptr ? right + off : nullptr, std::min (maxBlock, n - off));
}

void Engine::block (float* left, float* right, int n) noexcept
{
    float* io[2] { left, right };
    const int lat = latency();
    // [EXEC] the Output knob scales the wet path; the dry part of the Mix follows it partly (dryGainDb, measured)
    const double trim = dbToGain (s.outputDb), wetMix = s.mix * trim, dryMix = (1.0 - s.mix) * dryGain;
    // Round 190zk (CPU, the same samples): with both channels and the fast curve, their oversampled curves run side by
    // side (Os4::processPair, curveFastPair); each channel's filters, oversampler and curve state see what they saw
    const bool pair = s.fastCurve && left != nullptr && right != nullptr;
    if (pair)
    {
        for (int c = 0; c < 2; ++c)
        {
            float* x = io[c];
            auto& w = c == 0 ? wet : wet2;
            for (int i = 0; i < n; ++i)
            {
                float v = lowCut.process (x[i], c);
                v = tone.process (v, c);
                v = preLow.process (v, c);
                v = preHigh.process (v, c);
                w[(size_t) i] = (float) (v * gain);
            }
        }
        auto& a = ch[0];
        auto& b = ch[1];
        Os4::processPair (a.os, b.os, wet.data(), wet2.data(), n,
                          [this, &a, &b] (float& va, float& vb) noexcept { curveFastPair (va, a.env, a.servo, vb, b.env, b.servo); });
        // round 191a-C: both channels' rings at one position (the case unless a block ran one channel alone): the rest of
        // the block on both at once
        if (a.stylePos == b.stylePos && a.cutPos == b.cutPos && pairedPost.load (std::memory_order_relaxed))
        {
            postPair (left, right, n, wetMix, dryMix, lat);
            return;
        }
    }
    for (int c = 0; c < 2; ++c)
    {
        if (io[c] == nullptr) continue;
        auto& k = ch[(size_t) c];
        float* x = io[c];
        if (pair)
        {
            if (c == 1)
                std::copy (wet2.begin(), wet2.begin() + n, wet.begin());
        }
        else
            for (int i = 0; i < n; ++i)
            {
                float v = lowCut.process (x[i], c);
                v = tone.process (v, c);
                v = preLow.process (v, c);
                v = preHigh.process (v, c);
                wet[(size_t) i] = (float) (v * gain);
            }
        if (pair)
            ; // (the curves ran above)
        else if (s.fastCurve) // round 190ym (engineRev 10)
        {
            auto f = [this, &k] (float v) noexcept { return curveFast (v, k.env, k.servo); };
            k.os.process (wet.data(), n, f);
        }
        else
        {
            auto f = [this, &k] (float v) noexcept { return curve (v, k.env, k.servo); };
            k.os.process (wet.data(), n, f); // (round 190gp: block by block, the same samples as run() on each)
        }
        for (int i = 0; i < n; ++i)
        {
            float v = postLow.process (wet[(size_t) i], c);
            v = postHigh.process (v, c);
            const double y0 = v - k.dcX + dcA * k.dcY; // DC blocker
            k.dcX = v;
            k.dcY = y0;
            // pad to Ember's latency (the oversampler and the High cut take less)
            const float y = k.wetPad[(size_t) k.padPos];
            k.wetPad[(size_t) k.padPos] = (float) y0;
            k.padPos = (k.padPos + 1) % (int) k.wetPad.size();
            // style FIR (causal) then the High cut FIR (centre 15)
            styleRing[(size_t) (2 * k.stylePos + c)] = styleRing[(size_t) (2 * (k.stylePos + 64) + c)] = (double) (float) y;
            double acc = 0.0;
            const double* sh = styleRing.data() + 2 * (k.stylePos + 64) + c; // (sh[−2j] = the ring's (stylePos − j) & 63)
            for (int j = 0; j < styleFirTaps; ++j) acc += m.fir[(size_t) j] * sh[-2 * j];
            k.stylePos = (k.stylePos + 1) & 63;
            cutRing[(size_t) (2 * k.cutPos + c)] = cutRing[(size_t) (2 * (k.cutPos + 64) + c)] = (float) acc;
            double w = 0.0;
            const float* chh = cutRing.data() + 2 * (k.cutPos + 64) + c;
            for (int j = 0; j < 2 * cutHalf + 1; ++j) w += cut[(size_t) j] * chh[-2 * j];
            k.cutPos = (k.cutPos + 1) & 63;
            // dry: the input delayed by the wet path's latency
            const float d = k.dry[(size_t) k.dryPos];
            k.dry[(size_t) k.dryPos] = x[i];
            k.dryPos = (k.dryPos + 1) % lat;
            x[i] = (float) (wetMix * w * out + dryMix * d);
        }
    }
}

// Round 191a-C (CPU, the same samples): block()'s loop after the curve, for both channels at once — lane 0 = channel 0
// (wet), lane 1 = channel 1 (wet2). Each lane runs the per-channel loop's operations in its order (the one-pole filters,
// the DC blocker, the style FIR summed from tap 0, the High cut's float products summed in double from tap 0, the mix);
// SSE2's packed double / float arithmetic rounds each lane as the scalar instructions do (no fused multiply-add), so
// every sample is the same bits. The pad and dry rings stay per channel.
void Engine::postPair (float* left, float* right, int n, double wetMix, double dryMix, int lat) noexcept
{
    auto& a = ch[0];
    auto& b = ch[1];
    const auto lb0 = _mm_set1_pd (postLow.b0), lb1 = _mm_set1_pd (postLow.b1), la1 = _mm_set1_pd (postLow.a1);
    const auto hb0 = _mm_set1_pd (postHigh.b0), hb1 = _mm_set1_pd (postHigh.b1), ha1 = _mm_set1_pd (postHigh.a1);
    auto zl = _mm_loadu_pd (postLow.z), zh = _mm_loadu_pd (postHigh.z);
    auto dcX = _mm_set_pd (b.dcX, a.dcX), dcY = _mm_set_pd (b.dcY, a.dcY);
    const auto dca = _mm_set1_pd (dcA), wm = _mm_set1_pd (wetMix), dm = _mm_set1_pd (dryMix), og = _mm_set1_pd (out);
    alignas (16) double fir2[styleFirTaps][2];
    for (int j = 0; j < styleFirTaps; ++j)
        fir2[j][0] = fir2[j][1] = m.fir[(size_t) j];
    alignas (16) float cut4[2 * cutHalf + 1][4];
    for (int j = 0; j < 2 * cutHalf + 1; ++j)
        cut4[j][0] = cut4[j][1] = cut4[j][2] = cut4[j][3] = cut[(size_t) j];
    const int padSize = (int) a.wetPad.size();
    int pos = a.stylePos; // (= every ring position of both channels)
    double* const sr2 = styleRing.data();
    float* const cr2 = cutRing.data();
    for (int i = 0; i < n; ++i)
    {
        // postLow, postHigh (OnePole::process: y = b0·x + z, z = b1·x − a1·y, the float of y)
        auto x = _mm_cvtps_pd (_mm_setr_ps (wet[(size_t) i], wet2[(size_t) i], 0.0f, 0.0f));
        auto y = _mm_add_pd (_mm_mul_pd (lb0, x), zl);
        zl = _mm_sub_pd (_mm_mul_pd (lb1, x), _mm_mul_pd (la1, y));
        x = _mm_cvtps_pd (_mm_cvtpd_ps (y));
        y = _mm_add_pd (_mm_mul_pd (hb0, x), zh);
        zh = _mm_sub_pd (_mm_mul_pd (hb1, x), _mm_mul_pd (ha1, y));
        const auto v = _mm_cvtps_pd (_mm_cvtpd_ps (y));
        // DC blocker
        const auto y0 = _mm_add_pd (_mm_sub_pd (v, dcX), _mm_mul_pd (dca, dcY));
        dcX = v;
        dcY = y0;
        // pad to Ember's latency
        alignas (16) float y0f[4];
        _mm_store_ps (y0f, _mm_cvtpd_ps (y0));
        const float ya = a.wetPad[(size_t) a.padPos], yb = b.wetPad[(size_t) b.padPos];
        a.wetPad[(size_t) a.padPos] = y0f[0];
        b.wetPad[(size_t) b.padPos] = y0f[1];
        a.padPos = (a.padPos + 1) % padSize;
        b.padPos = (b.padPos + 1) % padSize;
        // style FIR (causal)
        const auto yy = _mm_set_pd ((double) yb, (double) ya);
        _mm_store_pd (sr2 + 2 * pos, yy);
        _mm_store_pd (sr2 + 2 * (pos + 64), yy);
        auto acc = _mm_setzero_pd();
        const double* sh = sr2 + 2 * (pos + 64);
        for (int j = 0; j < styleFirTaps; ++j)
            acc = _mm_add_pd (acc, _mm_mul_pd (_mm_load_pd (fir2[j]), _mm_load_pd (sh - 2 * j)));
        // the High cut FIR (centre 15): float products, summed in double
        const auto accf = _mm_cvtpd_ps (acc);
        _mm_store_sd ((double*) (void*) (cr2 + 2 * pos), _mm_castps_pd (accf));
        _mm_store_sd ((double*) (void*) (cr2 + 2 * (pos + 64)), _mm_castps_pd (accf));
        auto w = _mm_setzero_pd();
        const float* chh = cr2 + 2 * (pos + 64);
        for (int j = 0; j < 2 * cutHalf + 1; ++j)
        {
            const auto h = _mm_castpd_ps (_mm_load_sd ((const double*) (const void*) (chh - 2 * j)));
            w = _mm_add_pd (w, _mm_cvtps_pd (_mm_mul_ps (_mm_load_ps (cut4[j]), h)));
        }
        pos = (pos + 1) & 63;
        // dry: the input delayed by the wet path's latency
        const float da = a.dry[(size_t) a.dryPos], db = b.dry[(size_t) b.dryPos];
        a.dry[(size_t) a.dryPos] = left[i];
        b.dry[(size_t) b.dryPos] = right[i];
        a.dryPos = (a.dryPos + 1) % lat;
        b.dryPos = (b.dryPos + 1) % lat;
        const auto mix = _mm_add_pd (_mm_mul_pd (_mm_mul_pd (wm, w), og), _mm_mul_pd (dm, _mm_set_pd ((double) db, (double) da)));
        alignas (16) float o[4];
        _mm_store_ps (o, _mm_cvtpd_ps (mix));
        left[i] = o[0];
        right[i] = o[1];
    }
    _mm_storeu_pd (postLow.z, zl);
    _mm_storeu_pd (postHigh.z, zh);
    alignas (16) double t[2];
    _mm_store_pd (t, dcX);
    a.dcX = t[0];
    b.dcX = t[1];
    _mm_store_pd (t, dcY);
    a.dcY = t[0];
    b.dcY = t[1];
    a.stylePos = b.stylePos = a.cutPos = b.cutPos = pos;
}
} // namespace lynx::emberclassic
