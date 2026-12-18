#include "core/VoiceMatch.h"
#include "core/VoxStrip.h"

#include <algorithm>
#include <complex>
#include <cmath>
#include <cstring>
#ifdef LYNX_LAB190IQ
 #include <cstdio>
 #include <cstdlib>
#endif
#include <iterator>
#include <limits>
#include <mutex>

namespace lynx::vmatch
{
namespace
{
constexpr double pi = 3.141592653589793;
constexpr double refRate = 48000.0; // the rate the calibration was measured at

inline double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }
inline double gainToDb (double g) noexcept { return 20.0 * std::log10 (std::max (g, 1e-12)); }
inline double coefMs (double ms, double sr) noexcept { return ms <= 0.0 ? 1.0 : 1.0 - std::exp (-1000.0 / (ms * sr)); }
inline double roundTo (double v, double step) noexcept { return std::round (v / step) * step; }

// piecewise-linear lookup in a sorted table
double interp (const float* xs, const float* ys, std::size_t N, double x) noexcept
{
    if (x <= xs[0])
        return ys[0];
    if (x >= xs[N - 1])
        return ys[N - 1];
    const auto* it = std::upper_bound (xs, xs + N, (float) x);
    const auto i = (std::size_t) (it - xs) - 1;
    const auto t = (x - xs[i]) / (xs[i + 1] - xs[i]);
    return ys[i] + t * (ys[i + 1] - ys[i]);
}

// bilinear transform of an analog biquad (n2 s^2 + n1 s + n0) / (s^2 + d1 s + d0) with s = K (1 - z^-1) / (1 + z^-1)
void bilinear (const double n[3], const double d[2], double K, Biquad& b) noexcept
{
    const double K2 = K * K;
    const double b0 = n[0] * K2 + n[1] * K + n[2], b1 = 2.0 * (n[2] - n[0] * K2), b2 = n[0] * K2 - n[1] * K + n[2];
    const double a0 = K2 + d[0] * K + d[1], a1 = 2.0 * (d[1] - K2), a2 = K2 - d[0] * K + d[1];
    b.set (b0, b1, b2, a0, a1, a2);
}

double biquadMagnitude (const Biquad& b, double w) noexcept
{
    const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
    const double nr = b.b0 + b.b1 * c1 + b.b2 * c2, ni = -(b.b1 * s1 + b.b2 * s2);
    const double dr = 1.0 + b.a1 * c1 + b.a2 * c2, di = -(b.a1 * s1 + b.a2 * s2);
    return std::sqrt ((nr * nr + ni * ni) / std::max (dr * dr + di * di, 1e-300));
}
} // namespace

namespace echannel
{
namespace
{
#include "core/VoiceMatchTables.inc"

constexpr double gainNodes[21] = { -15, -13.5, -12, -10.5, -9, -7.5, -6, -4.5, -3, -1.5, 0, 1.5, 3, 4.5, 6, 7.5, 9, 10.5, 12, 13.5, 15 };

// Catmull-Rom over the gain nodes of one segment ([-15,-7.5], [-7.5,0], [0,7.5], [7.5,15]: the band's law changes
// slope at the segment ends, measured), `at(i)` = the feature vector of gain node i
template <typename At>
void gainInterp (double g, At at, double out[5]) noexcept
{
    g = std::clamp (g, -15.0, 15.0);
    const int seg = g < -7.5 ? 0 : (g < 0.0 ? 1 : (g < 7.5 ? 2 : 3));
    const int lo = seg * 5, hi = lo + 5; // node indexes of the segment ends
    int i = std::clamp ((int) std::floor ((g + 15.0) / 1.5), lo, hi - 1);
    const double t = (g - gainNodes[i]) / 1.5;
    double p0[5], p1[5], p2[5], p3[5];
    at (i, p1);
    at (i + 1, p2);
    if (i > lo) at (i - 1, p0); else for (int k = 0; k < 5; ++k) p0[k] = 2 * p1[k] - p2[k];
    if (i + 2 <= hi) at (i + 2, p3); else for (int k = 0; k < 5; ++k) p3[k] = 2 * p2[k] - p1[k];
    const double t2 = t * t, t3 = t2 * t;
    for (int k = 0; k < 5; ++k)
    {
        const double m1 = 0.5 * (p2[k] - p0[k]), m2 = 0.5 * (p3[k] - p1[k]);
        out[k] = (2 * t3 - 3 * t2 + 1) * p1[k] + (t3 - 2 * t2 + t) * m1 + (-2 * t3 + 3 * t2) * p2[k] + (t3 - t2) * m2;
    }
}

struct Axis { int i; double t; };
Axis axis (const float* nodes, std::size_t N, double x) noexcept
{
    int i = 0;
    while (i < (int) N - 2 && x > nodes[i + 1])
        ++i;
    const double t = std::clamp ((x - nodes[i]) / (nodes[i + 1] - nodes[i]), 0.0, 1.0);
    return { i, t };
}

// the analog-domain biquad (normalised features x reference frequency) of one band, and its reference frequency
bool bandAnalog (int band, const Settings& s, double n[3], double d[2], double& wref) noexcept
{
    double g = 0.0, f = 0.0, q = 0.0;
    bool bell = false;
    switch (band)
    {
        case 0: g = s.lfGain; f = roundTo (std::clamp (s.lfHz, 30.0, 450.0), 1.0); bell = s.lfBell; break;
        case 1: g = s.lmfGain; f = roundTo (std::clamp (s.lmfKHz, 0.2, 2.5), 0.01) * 1000.0; q = s.lmfQ; break;
        case 2: g = s.hmfGain; f = roundTo (std::clamp (s.hmfKHz, 0.6, 7.0), 0.01) * 1000.0; q = s.hmfQ; break;
        default: g = s.hfGain; f = roundTo (std::clamp (s.hfKHz, 1.5, 16.0), 0.01) * 1000.0; bell = s.hfBell; break;
    }
    g = roundTo (g, 0.1);
    if (std::abs (g) < 0.05)
        return false;
    double u[5];
    if (band == 0 || band == 3)
    {
        const bool lo = band == 0;
        const float* feat = lo ? lfFeat : hfFeat;
        const double lw = lo ? interp (lfLawText, lfLawLogW, std::size (lfLawText), f) : interp (hfLawText, hfLawLogW, std::size (hfLawText), f);
        wref = std::exp (lw);
        const auto ax = lo ? axis (lfNodeLogW, std::size (lfNodeLogW), lw) : axis (hfNodeLogW, std::size (hfNodeLogW), lw);
        const int nf = (int) (lo ? std::size (lfNodeLogW) : std::size (hfNodeLogW)), type = bell ? 1 : 0;
        gainInterp (g, [&] (int gi, double* o) {
            const float* a = feat + ((type * 21 + gi) * nf + ax.i) * 5;
            for (int k = 0; k < 5; ++k)
                o[k] = (1 - ax.t) * a[k] + ax.t * a[5 + k];
        }, u);
    }
    else
    {
        const bool lo = band == 1;
        const float* feat = lo ? lmfFeat : hmfFeat;
        const double lw = lo ? interp (lmfLawText, lmfLawLogW, std::size (lmfLawText), f) : interp (hmfLawText, hmfLawLogW, std::size (hmfLawText), f);
        wref = std::exp (lw);
        const auto ax = lo ? axis (lmfNodeLogW, std::size (lmfNodeLogW), lw) : axis (hmfNodeLogW, std::size (hmfNodeLogW), lw);
        const auto aq = lo ? axis (lmfQv, std::size (lmfQv), dialFromQ (roundTo (q, 0.01))) : axis (hmfQv, std::size (hmfQv), dialFromQ (roundTo (q, 0.01)));
        const int nf = (int) (lo ? std::size (lmfNodeLogW) : std::size (hmfNodeLogW)), nq = (int) std::size (lmfQv);
        gainInterp (g, [&] (int gi, double* o) {
            for (int k = 0; k < 5; ++k)
                o[k] = 0.0;
            for (int df = 0; df < 2; ++df)
                for (int dq = 0; dq < 2; ++dq)
                {
                    const double w = (df ? ax.t : 1 - ax.t) * (dq ? aq.t : 1 - aq.t);
                    const float* a = feat + ((gi * nf + ax.i + df) * nq + aq.i + dq) * 5;
                    for (int k = 0; k < 5; ++k)
                        o[k] += w * a[k];
                }
        }, u);
    }
    n[0] = u[0];
    n[1] = u[1] * wref;
    n[2] = u[2] * wref * wref;
    d[0] = u[3] * wref;
    d[1] = u[4] * wref * wref;
    return true;
}

// At other sample rates the 48 kHz analog-domain response is kept at the band's own frequency: the prototype is
// scaled so that bilinear(K = 2 sr) maps that frequency where bilinear(K = 96000) mapped it at 48 kHz [model]
double rateScale (double wref, double sr) noexcept
{
    if (std::abs (sr - refRate) < 1.0)
        return 1.0;
    const double f0 = refRate / pi * std::atan (wref / (2.0 * refRate)); // the band's frequency in Hz (48 kHz design)
    const double fs = std::min (f0, 0.45 * sr);
    return (2.0 * sr * std::tan (pi * fs / sr)) / (2.0 * refRate * std::tan (pi * fs / refRate)) * (fs / f0);
}

// ---- round 148: the "4K" console's EQ and filters ([EXEC] SSL 4K E, official Complete Access trial, impulse responses
// at 48 kHz with the VCA and auto make-up off, three colours x every band at 8 gains, 4–5 frequencies and 5 Qs;
// tmp/vox148/k4: k4camp.py, k4eq.py, k4fit2.py, k4tables.py; REA_rodada148 §2). Each band is one second-order
// section whose (frequency, gain, Q) follow the dials by the fitted tables: the shelves are bilinear sections at 48 kHz
// (re-warped to keep their frequency at other rates), the bells follow the analog prototype's magnitude up to Nyquist
// (magnitude-matched), the filters are 12 dB/oct.
namespace k4
{
#include "core/Console4KTables.inc"

double lerp (double a, double b, double t) noexcept { return a + (b - a) * t; }

// position of x among sorted nodes (log axis when `logAxis`): index of the lower node and the fraction, clamped
Axis nodeAt (const float* nodes, int n, double x, bool logAxis) noexcept
{
    int i = 0;
    while (i < n - 2 && x > nodes[i + 1])
        ++i;
    const double a = logAxis ? std::log ((double) nodes[i]) : (double) nodes[i], b = logAxis ? std::log ((double) nodes[i + 1]) : (double) nodes[i + 1];
    const double v = logAxis ? std::log (std::max (x, 1e-9)) : x;
    return { i, std::clamp ((v - a) / (b - a), 0.0, 1.0) };
}

// one section from a row of 8 gain nodes { ratio, gain dB, Q }: piecewise linear between the nodes; between −2 and +2
// dB the ±2 node's frequency and Q with the gain scaled toward 0
void fromGainRow (const float (*row)[3], double g, double out[3]) noexcept
{
    g = std::clamp (g, -15.0, 15.0);
    if (std::abs (g) < 2.0)
    {
        const auto* nd = row[g < 0.0 ? 3 : 4];
        out[0] = nd[0];
        out[1] = nd[1] * std::abs (g) / 2.0;
        out[2] = nd[2];
        return;
    }
    const auto ax = nodeAt (gainNode, 8, g, false);
    for (int k = 0; k < 3; ++k)
        out[k] = lerp (row[ax.i][k], row[ax.i + 1][k], ax.t);
}

// a bilinear section from the analog (n2 s² + n1 s + n0) / (d2 s² + d1 s + d0), s normalised to w0 (rad/s), at the
// 48 kHz calibration; at other rates w0 is re-warped so the section's frequency stays where it was at 48 kHz
void bilinearAt (const double n[3], const double d[3], double f0, double sr, Biquad& b) noexcept
{
    double fd = refRate / pi * std::atan (pi * f0 / refRate); // the digital frequency f0 lands on at 48 kHz
    fd = std::min (fd, 0.495 * sr);
    const double w0 = 2.0 * sr * std::tan (pi * fd / sr);
    const double c = 2.0 * sr / w0, c2 = c * c;
    b.set (n[0] * c2 + n[1] * c + n[2], 2.0 * (n[2] - n[0] * c2), n[0] * c2 - n[1] * c + n[2],
           d[0] * c2 + d[1] * c + d[2], 2.0 * (d[2] - d[0] * c2), d[0] * c2 - d[1] * c + d[2]);
}

void shelf (bool low, double f0, double db, double q, double sr, Biquad& b) noexcept
{
    const double A = std::pow (10.0, db / 40.0), sa = std::sqrt (A) / q;
    if (low)
    {
        const double n[3] { A, A * sa, A * A }, d[3] { A, sa, 1.0 };
        bilinearAt (n, d, f0, sr, b);
    }
    else
    {
        const double n[3] { A * A, A * sa, A }, d[3] { 1.0, sa, A };
        bilinearAt (n, d, f0, sr, b);
    }
}

constexpr float qNode[5] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f };

// ---- round 190lb: the SSL 4K G's Pink colour ([EXEC] black-box, its trial's impulse grid; BLACKBOX_rodada190lb §2).
// Every band is one second-order section whose frequency, gain and Q move with the dial's gain (proportional Q: wide
// at small gains, narrower at full gain; the frequency rises with the gain); boost and cut mirror each other.
#include "core/Console4KPinkTables.inc"

double tableAt (const float* xs, const float* ys, int n, double x) noexcept;

// one { f0 or ratio, |gain|, Q } from a row of three |gain| nodes: under the first node its frequency and Q with the
// gain scaled toward 0; between nodes the frequency (log), gain and Q interpolate
void pinkGainRow (const float (*row)[3], const float* gainNodes, double a, double out[3]) noexcept
{
    if (a <= gainNodes[0])
    {
        out[0] = row[0][0];
        out[1] = row[0][1] * a / gainNodes[0];
        out[2] = row[0][2];
        return;
    }
    const auto ax = nodeAt (gainNodes, 3, a, false);
    out[0] = std::exp (lerp (std::log ((double) row[ax.i][0]), std::log ((double) row[ax.i + 1][0]), ax.t));
    out[1] = lerp (row[ax.i][1], row[ax.i + 1][1], ax.t);
    out[2] = lerp (row[ax.i][2], row[ax.i + 1][2], ax.t);
}

bool pinkBand (int which, const Settings& s, double sr, Biquad& out) noexcept
{
    double g = 0.0, f = 0.0, q = 1.5, maxDb = 18.0;
    switch (which)
    {
        case 0: g = s.lfGain; f = std::clamp (s.lfHz, 30.0, 450.0); break;
        case 1: g = s.lmfGain; f = std::clamp (s.lmfKHz, 0.2, 2.5) * 1000.0; q = s.lmfQ; maxDb = 22.0; break;
        case 2: g = s.hmfGain; f = std::clamp (s.hmfKHz, 0.6, 7.0) * 1000.0; q = s.hmfQ; maxDb = 22.0; break;
        default: g = s.hfGain; f = std::clamp (s.hfKHz, 1.5, 16.0) * 1000.0; maxDb = 20.0; break;
    }
    const double a = std::min (std::abs (g), maxDb), sign = g < 0.0 ? -1.0 : 1.0;
    if (a < 0.05)
        return false;
    double v[3], lo[3], hi[3];
    if (which == 1 || which == 2)
    {
        const bool lmf = which == 1;
        const auto& tab = lmf ? pinkLmf : pinkHmf;
        const auto aq = nodeAt (pinkQNode, 3, std::clamp (q, 0.5, 3.0), true);
        pinkGainRow (tab[aq.i], pinkMidGain, a, lo);
        pinkGainRow (tab[aq.i + 1], pinkMidGain, a, hi);
        v[0] = std::exp (lerp (std::log (lo[0]), std::log (hi[0]), aq.t));
        v[1] = lerp (lo[1], hi[1], aq.t);
        v[2] = std::exp (lerp (std::log (lo[2]), std::log (hi[2]), aq.t));
        double hz = lmf ? tableAt (pinkLmfDial, pinkLmfHz, 5, f) : tableAt (pinkHmfDial, pinkHmfHz, 5, f);
        if (lmf && s.lmfDiv3) hz *= pinkDiv3;
        if (! lmf && s.hmfMult3) hz *= pinkMult3;
        voxstrip::matchedPeak (out, sr, hz * v[0], v[2], sign * v[1]);
        return true;
    }
    const bool low = which == 0;
    const auto& tab = low ? pinkLf : pinkHf;
    const auto* gn = low ? pinkLfGain : pinkHfGain;
    const auto af = nodeAt (low ? pinkLfDial : pinkHfDial, 5, f, true);
    pinkGainRow (tab[af.i], gn, a, lo);
    pinkGainRow (tab[af.i + 1], gn, a, hi);
    v[0] = std::exp (lerp (std::log (lo[0]), std::log (hi[0]), af.t));
    v[1] = lerp (lo[1], hi[1], af.t);
    v[2] = lerp (lo[2], hi[2], af.t);
    shelf (low, v[0], sign * v[1], v[2], sr, out);
    return true;
}

bool band (int which, const Settings& s, double sr, Biquad& out) noexcept
{
    if (s.pink)
        return pinkBand (which, s, sr, out);
    const int c = std::clamp (s.colour, 0, 2);
    double g = 0.0, f = 0.0, q = 1.5;
    bool bell = false;
    switch (which)
    {
        case 0: g = s.lfGain; f = std::clamp (s.lfHz, 30.0, 450.0); bell = s.lfBell; break;
        case 1: g = s.lmfGain; f = std::clamp (s.lmfKHz, 0.2, 2.5) * 1000.0; q = s.lmfQ; break;
        case 2: g = s.hmfGain; f = std::clamp (s.hmfKHz, 0.6, 7.0) * 1000.0; q = s.hmfQ; break;
        default: g = s.hfGain; f = std::clamp (s.hfKHz, 1.5, 16.0) * 1000.0; bell = s.hfBell; break;
    }
    g = std::clamp (g, -15.0, 15.0);
    if (std::abs (g) < 0.05)
        return false;
    double v[3];
    if (which == 1 || which == 2)
    {
        const bool lo = which == 1;
        const auto& tab = lo ? lmfBell[c] : hmfBell[c];
        const auto aq = nodeAt (qNode, 5, std::clamp (q, 0.5, 3.0), true);
        double a[3], b[3];
        fromGainRow (tab[aq.i], g, a);
        fromGainRow (tab[aq.i + 1], g, b);
        for (int k = 0; k < 3; ++k)
            v[k] = lerp (a[k], b[k], aq.t);
        const auto* fn = lo ? lmfFreqNode : hmfFreqNode;
        const auto* fr = lo ? lmfFreqRatio[c] : hmfFreqRatio[c];
        const auto af = nodeAt (fn, 4, f, true);
        v[0] *= std::exp (lerp (std::log ((double) fr[af.i]), std::log ((double) fr[af.i + 1]), af.t));
        voxstrip::matchedPeak (out, sr, f * v[0], v[2], v[1]);
        return true;
    }
    const bool lo = which == 0;
    if (bell)
    {
        // the Bell type, measured at one point (100 Hz / 8 kHz, ±10 dB): its frequency ratio and Q, the gain law of the
        // mid bells (Q 1.5) scaled to its own ±10 dB gain [model]
        const auto* bt = lo ? lfbell[c] : hfbell[c];
        double m[3], m10[3];
        fromGainRow (lmfBell[c][2], g, m);
        fromGainRow (lmfBell[c][2], 10.0, m10);
        voxstrip::matchedPeak (out, sr, f * bt[0], bt[2], m[1] * bt[1] / m10[1]);
        return true;
    }
    const auto* fn = lo ? lfFreqNode : hfFreqNode;
    const int nf = lo ? 5 : 4;
    const auto af = nodeAt (fn, nf, f, true);
    double a[3], b[3];
    fromGainRow (lo ? lfShelf[c][af.i] : hfShelf[c][af.i], g, a);
    fromGainRow (lo ? lfShelf[c][af.i + 1] : hfShelf[c][af.i + 1], g, b);
    v[0] = std::exp (lerp (std::log (a[0]), std::log (b[0]), af.t));
    v[1] = lerp (a[1], b[1], af.t);
    v[2] = lerp (a[2], b[2], af.t);
    shelf (lo, f * v[0], v[1], v[2], sr, out);
    return true;
}

double tableAt (const float* xs, const float* ys, int n, double x) noexcept
{
    const auto a = nodeAt (xs, n, x, true);
    return std::exp (lerp (std::log ((double) ys[a.i]), std::log ((double) ys[a.i + 1]), a.t));
}

// round 190lb: the SSL 4K G's filters ([EXEC] K4G_ir: HPF / LPF renders, both colours alike; lab fithp.py / fitlp.py):
// the high-pass is third order (a first-order section and a second-order one, Q ~1: 18 dB/oct), the low-pass a
// second-order section with no bilinear cramping (magnitude-matched); per dial node { f first-order, f second, Q } /
// { f0, Q }
constexpr float g4HpDial[7] = { 14.8f, 36.7f, 86.7f, 146.7f, 233.3f, 312.5f, 350.0f };
constexpr float g4Hp[7][3] = { { 19.3f, 18.4f, 1.004f }, { 42.0f, 41.3f, 0.991f }, { 77.0f, 77.0f, 0.986f }, { 130.1f, 131.7f, 0.984f },
                               { 181.0f, 195.0f, 0.968f }, { 214.0f, 274.7f, 0.937f }, { 278.1f, 433.9f, 0.922f } };
// the 4K E's Black and Orange high-pass (K4E_ir, fitted above its hiss floor: rms 0.02 … 0.28 dB)
constexpr float e4BlHp[7][3] = { { 20.4f, 18.3f, 1.045f }, { 40.3f, 41.1f, 0.972f }, { 64.6f, 79.0f, 0.924f }, { 97.8f, 139.1f, 0.904f },
                                 { 140.8f, 204.1f, 0.904f }, { 186.2f, 278.7f, 0.903f }, { 279.3f, 422.6f, 0.906f } };
constexpr float e4OrHp[7][3] = { { 22.6f, 15.7f, 1.197f }, { 46.0f, 33.6f, 1.119f }, { 78.9f, 63.0f, 1.058f }, { 119.5f, 110.1f, 0.994f },
                                 { 172.1f, 161.7f, 0.992f }, { 232.0f, 219.7f, 0.994f }, { 340.7f, 335.2f, 0.990f } };
constexpr float g4LpDial[7] = { 3.0f, 3.38f, 3.83f, 4.67f, 7.0f, 10.67f, 23.84f };
constexpr float g4Lp[7][2] = { { 3179.7f, 0.708f }, { 3587.8f, 0.707f }, { 4316.5f, 0.706f }, { 5529.3f, 0.704f }, { 7492.4f, 0.702f },
                               { 12298.1f, 0.699f }, { 23686.1f, 0.651f } };

// a digital frequency (Hz at the 48 kHz calibration) re-warped for `sr`: the w0 of a bilinear section
double warped (double f0, double sr) noexcept
{
    const double fd = std::min (refRate / pi * std::atan (pi * f0 / refRate), 0.495 * sr);
    return 2.0 * sr * std::tan (pi * fd / sr);
}

bool g4HighPass (const Settings& s, double sr, Biquad& first, Biquad& second) noexcept
{
    const auto& tab = s.k4g ? g4Hp : s.colour == 2 ? e4OrHp : e4BlHp;
    const auto ax = nodeAt (g4HpDial, 7, std::clamp (s.hpHz, 14.8, 350.0), true);
    const auto at = [&] (int k) { return std::exp (lerp (std::log ((double) tab[ax.i][k]), std::log ((double) tab[ax.i + 1][k]), ax.t)); };
    const double w = warped (at (0), sr), c = 2.0 * sr;
    first.set (c / (c + w), -c / (c + w), 0.0, 1.0, (w - c) / (c + w), 0.0);
    const double n[3] { 1.0, 0.0, 0.0 }, d[3] { 1.0, 1.0 / at (2), 1.0 };
    bilinearAt (n, d, at (1), sr, second);
    return true;
}

// a magnitude-matched second-order low-pass (impulse-invariant poles, numerator fitted to the analog magnitude at DC
// and at the pole frequency)
void matchedLowPass (Biquad& b, double sr, double hz, double q) noexcept
{
    const double w0 = 2.0 * pi * std::min (hz, 0.49 * sr) / sr, zeta = 1.0 / (2.0 * q);
    const double a1 = zeta <= 1.0 ? -2.0 * std::exp (-zeta * w0) * std::cos (std::sqrt (1.0 - zeta * zeta) * w0)
                                  : -2.0 * std::exp (-zeta * w0) * std::cosh (std::sqrt (zeta * zeta - 1.0) * w0);
    const double a2 = std::exp (-2.0 * zeta * w0);
    const double A0 = (1.0 + a1 + a2) * (1.0 + a1 + a2), A1 = (1.0 - a1 + a2) * (1.0 - a1 + a2), A2 = -4.0 * a2;
    const double p1 = std::sin (w0 / 2.0) * std::sin (w0 / 2.0), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    const double R1 = (A0 * p0 + A1 * p1 + A2 * p2) * q * q;
    const double B0 = A0, B1 = std::max ((R1 - B0 * p0) / p1, 0.0);
    const double b0 = 0.5 * (std::sqrt (B0) + std::sqrt (B1)), b1 = std::sqrt (B0) - b0;
    b.set (b0, b1, 0.0, 1.0, a1, a2);
}

bool highPass (const Settings& s, double sr, Biquad& first, Biquad& second) noexcept
{
    if (s.k4g || (s.e18HighPass && s.colour >= 1))
        return s.hpHz > 0.0 && g4HighPass (s, sr, first, second);
    if (s.hpHz < 16.5)
        return false;
    const double f = std::clamp (s.hpHz, 20.0, 350.0);
    const double f0 = tableAt (hpDial, hpF0, 5, f), q = lerp (hpQ[0], hpQ[4], (f - 20.0) / 330.0);
    first.set (1.0, 0.0, 0.0, 1.0, 0.0, 0.0);
    const double n[3] { 1.0, 0.0, 0.0 }, d[3] { 1.0, 1.0 / q, 1.0 };
    bilinearAt (n, d, f0, sr, second);
    return true;
}

bool lowPass (const Settings& s, double sr, Biquad& out) noexcept
{
    if (s.k4g && s.lpKHz > 0.0) // round 190lb
    {
        const auto ax = nodeAt (g4LpDial, 7, std::clamp (s.lpKHz, 3.0, 23.84), true);
        const double f0 = std::exp (lerp (std::log ((double) g4Lp[ax.i][0]), std::log ((double) g4Lp[ax.i + 1][0]), ax.t));
        matchedLowPass (out, sr, f0, lerp (g4Lp[ax.i][1], g4Lp[ax.i + 1][1], ax.t));
        return true;
    }
    if (s.lpKHz <= 0.0 || s.lpKHz >= 15.9)
        return false;
    const double f = std::clamp (s.lpKHz, 3.0, 15.95);
    const double f0 = tableAt (lpDial, lpF0, 5, f);
    const double n[3] { 0.0, 0.0, 1.0 }, d[3] { 1.0, 1.0 / 0.716, 1.0 };
    bilinearAt (n, d, f0, sr, out);
    return true;
}
} // namespace k4
} // namespace

double qFromDial (double v) noexcept
{
    v = std::clamp (v, 0.0, 1.0) * 20.0;
    const int i = std::min ((int) v, 19);
    return qText[i] + (v - i) * (qText[i + 1] - qText[i]);
}

double dialFromQ (double q) noexcept
{
    q = std::clamp (q, (double) qText[20], (double) qText[0]);
    for (int i = 0; i < 20; ++i)
        if (q <= qText[i] && q >= qText[i + 1])
            return (i + (qText[i] - q) / (qText[i] - qText[i + 1])) / 20.0;
    return 1.0;
}

// ---- round 190mt: the G-Channel EQ law (Settings::gLaw; REA_rodada190mt §1) ----
// [EXEC] Identified black-box on our own demo-mode impulse responses of the reference (every band alone, two takes per
// probe: shelves at 15 / 14 frequencies × every dB, bells at 11 / 12 frequencies × 20 gains × 10 Qs, the ÷3 / ×3 switches
// on a coarser grid): each band is ONE second-order section (residual −100 … −150 dB) whose poles and zeros move with
// the gain — the bells are peaking sections whose pole / zero Qs follow the gain (proportional Q) and whose centre
// moves with the gain and Q; the LF shelf is (s² + βs + Wz²) / (s² + βs + Wp²) with a shared β of a few kHz (a first-
// order slope below it), the HF shelf its mirror. LYNX keeps each probe's analog prototype (fitted, inverse bilinear at
// 48 kHz) and interpolates ln of its coefficients over frequency (log), gain and Q; other rates keep the band's own
// frequency (rateScale). The numbers are our fits, not vendor data.
namespace gch
{
#include "core/SslGTables.inc"
struct Ax { int i; double t; };
Ax axisOf (const double* xs, int n, double x, bool logx) noexcept
{
    x = std::clamp (x, xs[0], xs[n - 1]);
    int i = 0;
    while (i < n - 2 && x > xs[i + 1])
        ++i;
    const double t = logx ? std::log (x / xs[i]) / std::log (xs[i + 1] / xs[i]) : (x - xs[i]) / (xs[i + 1] - xs[i]);
    return { i, std::clamp (t, 0.0, 1.0) };
}
// a table [frequency][gain][Q][5] (nq = 1: shelves) at (af, ag, aq): multilinear in ln of the coefficients
void lookup (const float* tab, int ng, int nq, Ax af, Ax ag, Ax aq, double u[5]) noexcept
{
    for (int k = 0; k < 5; ++k)
        u[k] = 0.0;
    for (int df = 0; df < 2; ++df)
        for (int dg = 0; dg < 2; ++dg)
            for (int dq = 0; dq < (nq > 1 ? 2 : 1); ++dq)
            {
                const double w = (df ? af.t : 1.0 - af.t) * (dg ? ag.t : 1.0 - ag.t) * (nq > 1 ? (dq ? aq.t : 1.0 - aq.t) : 1.0);
                const float* c = tab + (((af.i + df) * ng + ag.i + dg) * nq + (nq > 1 ? aq.i + dq : 0)) * 5;
                for (int k = 0; k < 5; ++k)
                    u[k] += w * c[k];
            }
    for (int k = 0; k < 5; ++k)
        u[k] = std::exp (u[k]);
}
bool band (int b, const Settings& s, double sampleRate, Biquad& out) noexcept
{
    constexpr int nShelfDb = (int) std::size (gShelfDb), nBellDb = (int) std::size (gBellDb), nBellQ = (int) std::size (gBellQ);
    constexpr int nSubDb = (int) std::size (gSubDb), nSubQ = (int) std::size (gSubQ);
    double u[5];
    const Ax none { 0, 0.0 };
    if (b == 0 || b == 3)
    {
        const double g = std::clamp (b == 0 ? s.lfGain : s.hfGain, -17.0, 17.0);
        if (std::abs (g) < 1e-6)
            return false;
        const auto af = b == 0 ? axisOf (gLfHz, (int) std::size (gLfHz), s.lfHz, true) : axisOf (gHfKHz, (int) std::size (gHfKHz), s.hfKHz, true);
        lookup (b == 0 ? gLf : gHf, nShelfDb, 1, af, axisOf (gShelfDb, nShelfDb, g, false), none, u);
    }
    else
    {
        const bool lo = b == 1, sub = lo ? s.lmfDiv3 : s.hmfMult3;
        const double g = std::clamp (lo ? s.lmfGain : s.hmfGain, -20.0, 20.0), q = lo ? s.lmfQ : s.hmfQ;
        if (std::abs (g) < 1e-6)
            return false;
        const auto af = lo ? axisOf (gLmfKHz, (int) std::size (gLmfKHz), s.lmfKHz, true) : axisOf (gHmfKHz, (int) std::size (gHmfKHz), s.hmfKHz, true);
        if (sub)
            lookup (lo ? gLmfDiv3 : gHmfX3, nSubDb, nSubQ, af, axisOf (gSubDb, nSubDb, g, false), axisOf (gSubQ, nSubQ, q, false), u);
        else
            lookup (lo ? gLmf : gHmf, nBellDb, nBellQ, af, axisOf (gBellDb, nBellDb, g, false), axisOf (gBellQ, nBellQ, q, false), u);
    }
    constexpr double U = 2.0 * pi * 1000.0;
    double n[3] = { u[0], u[1] * U, u[2] * U * U }, d[2] = { u[3] * U, u[4] * U * U };
    const double a = rateScale (std::sqrt (d[1]), sampleRate);
    n[1] *= a; n[2] *= a * a; d[0] *= a; d[1] *= a * a;
    bilinear (n, d, 2.0 * sampleRate, out);
    return true;
}
} // namespace gch

bool bandBiquad (int band, const Settings& s, double sampleRate, Biquad& out)
{
    if (s.model == 1)
        return k4::band (band, s, sampleRate, out);
    if (s.gLaw == 1) // round 190mt: the G-Channel EQ law
        return gch::band (band, s, sampleRate, out);
    double n[3], d[2], wref = 0.0;
    if (! bandAnalog (band, s, n, d, wref))
        return false;
    const double a = rateScale (wref, sampleRate);
    n[1] *= a; n[2] *= a * a; d[0] *= a; d[1] *= a * a;
    bilinear (n, d, 2.0 * sampleRate, out);
    return true;
}

bool highPass (const Settings& s, double sampleRate, Biquad& first, Biquad& second)
{
    if (s.model == 1)
        return k4::highPass (s, sampleRate, first, second);
    if (s.hpHz < 16.5)
        return false;
    // 3rd-order Butterworth in the analog domain (a real pole and a Q = 1 pair at the same frequency), measured
    double w = interp (hpText, hpW, std::size (hpText), roundTo (std::clamp (s.hpHz, 17.0, 350.0), 1.0));
    w *= rateScale (w, sampleRate);
    const double K = 2.0 * sampleRate;
    // first order s / (s + w)
    first.set (K, -K, 0.0, K + w, w - K, 0.0);
    const double n[3] = { 1.0, 0.0, 0.0 }, dd[2] = { w, w * w };
    bilinear (n, dd, K, second);
    return true;
}

bool lowPass (const Settings& s, double sampleRate, Biquad& out)
{
    if (s.model == 1)
        return k4::lowPass (s, sampleRate, out);
    if (s.lpKHz <= 0.0)
        return false;
    const double f = roundTo (std::clamp (s.lpKHz, 3.0, 19.5), 0.1) * 1000.0;
    // the table holds (n2, n1, n0, d1, d0) per displayed frequency
    constexpr auto count = std::size (lpText);
    std::size_t i = 0;
    while (i < count - 2 && f > lpText[i + 1])
        ++i;
    const double t = std::clamp ((f - lpText[i]) / (lpText[i + 1] - lpText[i]), 0.0, 1.0);
    double c[5];
    for (int k = 0; k < 5; ++k)
        c[k] = (1 - t) * lpCoef[i * 5 + k] + t * lpCoef[(i + 1) * 5 + k];
    double n[3] = { c[0], c[1], c[2] }, d[2] = { c[3], c[4] };
    const double a = rateScale (std::sqrt (std::max (d[1], 1.0)), sampleRate);
    n[1] *= a; n[2] *= a * a; d[0] *= a; d[1] *= a * a;
    bilinear (n, d, 2.0 * sampleRate, out);
    return true;
}

double responseDb (const Settings& s, double sampleRate, double hz)
{
    const double w = 2.0 * pi * hz / sampleRate;
    double m = 1.0;
    Biquad a, b;
    if (highPass (s, sampleRate, a, b))
        m *= biquadMagnitude (a, w) * biquadMagnitude (b, w);
    if (lowPass (s, sampleRate, a))
        m *= biquadMagnitude (a, w);
    if (s.eqOn)
        for (int band = 0; band < 4; ++band)
            if (bandBiquad (band, s, sampleRate, a))
                m *= biquadMagnitude (a, w);
    return gainToDb (m);
}

// ---- dynamics ----
namespace
{
#include "core/VoiceMatchDynamics.inc"

double softplus (double o, double k) noexcept { return o > 30.0 * k ? o : k * std::log1p (std::exp (o / k)); }

// ---- round 148: the "4K" console's dynamics, in the same feedback model ([EXEC] SSL 4K E trial; REA_rodada148 §2)
#include "core/Console4KDynamics.inc"

double rowInterp (const double* xs, int n, const double* rows, int stride, int k, double x) noexcept
{
    if (x <= xs[0]) return rows[k];
    for (int i = 0; i < n - 1; ++i)
        if (x <= xs[i + 1])
        {
            const double t = (x - xs[i]) / (xs[i + 1] - xs[i]);
            return rows[i * stride + k] + t * (rows[(i + 1) * stride + k] - rows[i * stride + k]);
        }
    return rows[(n - 1) * stride + k];
}

CompLaw k4CompLaw (const Settings& s) noexcept
{
    CompLaw c {};
    const double r = std::max (1.0, s.compRatio);
    const double u = r > 1e6 ? 1.0 : 1.0 - 1.0 / r;
    const double thr = std::clamp (s.compThreshold, -20.0, 10.0);
    constexpr int nT = (int) std::size (k4Thr), nU = (int) std::size (k4U);
    int ti = 0;
    while (ti < nT - 2 && thr < k4Thr[ti + 1]) ++ti;
    const double tt = std::clamp ((k4Thr[ti] - thr) / (k4Thr[ti] - k4Thr[ti + 1]), 0.0, 1.0);
    const double uu = std::max (u, k4U[0]);
    int ui = 0;
    while (ui < nU - 2 && uu > k4U[ui + 1]) ++ui;
    const double tu = std::clamp ((uu - k4U[ui]) / (k4U[ui + 1] - k4U[ui]), 0.0, 1.0);
    auto bil = [&] (const double* g, int stride, int k) {
        auto at = [&] (int a, int b) { return g[(a * nU + b) * stride + k]; };
        return (1 - tt) * ((1 - tu) * at (ti, ui) + tu * at (ti, ui + 1)) + tt * ((1 - tu) * at (ti + 1, ui) + tu * at (ti + 1, ui + 1));
    };
    // below the lowest measured ratio (1.8) the slope and make-up fade to 0 at 1:1
    const double fade = u < k4U[0] ? u / k4U[0] : 1.0;
    c.thresholdOffset = bil (k4Static, 3, 0);
    c.knee = std::max (0.2, bil (k4Static, 3, 1));
    // round tp172c4: the slope blends geometrically (log slope), not linearly: the infinity nodes' slopes are ~100 x the
    // 9.3:1 ones, so a plain blend made a 10:1 dial act like ~100:1 (the 4K E trial's S4: 6 dB too deep)
    {
        auto w = [&] (int a, int b) { return std::log (std::max (1e-6, k4Static[(a * nU + b) * 3 + 2])); };
        c.slope = std::exp ((1 - tt) * ((1 - tu) * w (ti, ui) + tu * w (ti, ui + 1)) + tt * ((1 - tu) * w (ti + 1, ui) + tu * w (ti + 1, ui + 1))) * fade;
    }
    // the automatic make-up (measured at -60 dBFS) and its offset: [EXEC] +-6 dB of offset moves the make-up by
    // 1.15 / 1.37 / 1.88 dB at 2.9:1 / 5:1 / inf:1 (never below 0)
    double mk = bil (k4Makeup, 1, 0) * fade;
    const double per = u <= 0.655 ? 0.192 * u / 0.655 : (u <= 0.8 ? 0.192 + (u - 0.655) / 0.145 * 0.036 : 0.228 + (u - 0.8) / 0.2 * 0.085);
    mk = std::max (0.0, mk + per * std::clamp (s.makeupOffsetDb, -12.0, 12.0));
    c.makeup = s.autoMakeup ? mk : 0.0;
    // attack: fast = instant (the fit's floor, 0.05 ms); otherwise the console's own time, longer for deeper settings
    c.attackFastMs = 0.05;
    c.attackSlowMs = std::exp (k4AttackLaw[0] + k4AttackLaw[1] * u + k4AttackLaw[2] * thr);
    const double rel = std::clamp (s.compRelease, 0.1, 4.0);
    const double* knobs = s.compFast ? k4RelKnobFast : k4RelKnobSlow;
    const double* rows = s.compFast ? k4RelFast : k4RelSlow;
    const int nk = s.compFast ? (int) std::size (k4RelKnobFast) : (int) std::size (k4RelKnobSlow);
    c.release1Fraction = rowInterp (knobs, nk, rows, 3, 0, rel);
    c.release1Ms = rowInterp (knobs, nk, rows, 3, 1, rel);
    c.releaseMs = rowInterp (knobs, nk, rows, 3, 2, rel);
    c.detectorAttackMs = 0.021;
    c.detectorReleaseMs = 0.064;
    return c;
}

// [EXEC] the 4K's expander / gate on 1 kHz stairs and bursts: threshold about 23.3 dB under the console's scale, the
// expander 1.13 dB of reduction per dB below it, the range dial's depth 5 / 10 / 20 / 40 -> 7.8 / 17.1 / 26.7 / 47.3 dB,
// opening within half a millisecond, closing over 117 ms x (release / 0.1 s)^0.58 (gate) and 21 ms x (release / 0.1 s)^0.6
// (expander); the gate's hysteresis was not measured (round 123's 3.9 dB kept) [model]
GateLaw k4GateLaw (const Settings& s) noexcept
{
    GateLaw g {};
    static constexpr double dial[5] { 0.0, 5.0, 10.0, 20.0, 40.0 }, depth[5] { 0.0, 7.8, 17.1, 26.7, 47.3 };
    g.range = knobInterp (dial, depth, 5, std::clamp (s.expRange, 0.0, 40.0));
    g.threshold = std::clamp (s.expThreshold, -30.0, 10.0) - 23.3;
    g.attackMs = s.expFast ? 0.05 : 0.3;
    const double rel = std::clamp (s.expRelease, 0.1, 4.0) / 0.1;
    g.releaseMs = s.gate ? 117.0 * std::pow (rel, 0.58) : 21.0 * std::pow (rel, 0.6);
    g.detectorReleaseMs = 50.92;
    g.slope = 1.13;
    g.knee = 0.297;
    g.hysteresis = 3.859;
    g.gate = s.gate;
    return g;
}

CompLaw lawOf (const Settings& s) noexcept { return s.model == 1 ? k4CompLaw (s) : compLaw (s); }
GateLaw gateOf (const Settings& s) noexcept { return s.model == 1 ? k4GateLaw (s) : gateLaw (s); }

// the 4K's mic pre ([EXEC] 1 kHz / 100 Hz stairs at Mic 0 … 50 dB, level-compensated by the console): the drive is
// 0.744 dB per Mic dB into a curve that first expands a little (+0.5 … 0.8 dB just before it saturates) and then clips
// at 3.9 (+11.8 dB over full scale at the curve's input), with a slight asymmetry (H2 −40 … −75 dBc); Pre In alone −0.27 dB
double micPre (double x, double drive, double inv) noexcept
{
    constexpr double c = 3.901, p = 23.49, b = 0.0264, a = 0.0230;
    auto curve = [] (double u) { const double v = u + a * u * u * u; return v / std::pow (1.0 + std::pow (std::abs (v / c), p), 1.0 / p); };
    static const double off = curve (b);
    return 0.96939 * (curve (x * drive + b) - off) * inv; // 0.96939 = −0.27 dB
}

// the Analogue VCA ([EXEC] 1 kHz at −30 … −6 dBFS: H2 −77 … −57 dBc, H3 −107 … −66 dBc, level unchanged): x + 0.0089 x² +
// 0.018 x³, the terms easing off above −10 dBFS
double vcaColour (double x) noexcept
{
    const double e = 1.0 / (1.0 + 2.5 * x * x);
    return x + (0.0089 * x * x + 0.018 * x * x * x) * e;
}
} // namespace

double compStaticGainDb (const Settings& s, double sineDbfs)
{
    // iterate the feedback loop to its fixed point for a steady sine (peak detector on the output)
    const auto law = lawOf (s);
    double gr = 0.0;
    for (int it = 0; it < 200; ++it)
    {
        const double o = sineDbfs - gr - (s.compThreshold + law.thresholdOffset);
        const double target = law.slope * softplus (o, law.knee);
        gr += 0.3 * (target - gr);
    }
    return law.makeup - gr;
}

double compMakeupDb (const Settings& s) noexcept
{
    return s.compRatio > 1.0 ? lawOf (s).makeup : 0.0;
}

void Channel::prepare (double sampleRate) noexcept
{
    sr = sampleRate;
    vcaHp.filter (sr, 1, 3.0, 0.7071); // round 148: the 4K VCA's coupling high-pass
    designedOnce = false;
    reset();
}

void Channel::reset() noexcept
{
    hp1.reset(); hp2.reset(); lp.reset(); vcaHp.reset();
    for (auto& b : bands)
        b.reset();
    for (auto& c : sc)
    {
        c.hp1.reset(); c.hp2.reset(); c.lp.reset();
        for (auto& b : c.bands)
            b.reset();
    }
    env = gr = gr1 = yl = yr = genv = ggr = 0.0;
    gateOpen = false;
}

void Channel::design (const Settings& s) noexcept
{
    const auto eq = [] (const Settings& a, const Settings& b) {
        return a.hpHz == b.hpHz && a.lpKHz == b.lpKHz && a.lfGain == b.lfGain && a.lfHz == b.lfHz && a.lfBell == b.lfBell
            && a.lmfGain == b.lmfGain && a.lmfKHz == b.lmfKHz && a.lmfQ == b.lmfQ && a.hmfGain == b.hmfGain && a.hmfKHz == b.hmfKHz
            && a.hmfQ == b.hmfQ && a.hfGain == b.hfGain && a.hfKHz == b.hfKHz && a.hfBell == b.hfBell
            && a.model == b.model && a.colour == b.colour
            && a.pink == b.pink && a.lmfDiv3 == b.lmfDiv3 && a.hmfMult3 == b.hmfMult3 && a.k4g == b.k4g && a.e18HighPass == b.e18HighPass // round 190lb
            && a.gLaw == b.gLaw; // round 190mt
    };
    if (designedOnce && eq (s, designed))
        return;
    designed = s;
    designedOnce = true;
    Biquad a, b;
    hpOn = highPass (s, sr, a, b);
    if (hpOn) { hp1.b0 = a.b0; hp1.b1 = a.b1; hp1.b2 = a.b2; hp1.a1 = a.a1; hp1.a2 = a.a2; hp2.b0 = b.b0; hp2.b1 = b.b1; hp2.b2 = b.b2; hp2.a1 = b.a1; hp2.a2 = b.a2; }
    lpOn = lowPass (s, sr, a);
    if (lpOn) { lp.b0 = a.b0; lp.b1 = a.b1; lp.b2 = a.b2; lp.a1 = a.a1; lp.a2 = a.a2; }
    for (int i = 0; i < 4; ++i)
    {
        bandOn[i] = bandBiquad (i, s, sr, a);
        if (bandOn[i]) { bands[i].b0 = a.b0; bands[i].b1 = a.b1; bands[i].b2 = a.b2; bands[i].a1 = a.a1; bands[i].a2 = a.a2; }
    }
    const auto coefs = [] (Biquad& to, const Biquad& from) { to.b0 = from.b0; to.b1 = from.b1; to.b2 = from.b2; to.a1 = from.a1; to.a2 = from.a2; };
    for (auto& c : sc) // round 165: the side chain's copies
    {
        coefs (c.hp1, hp1); coefs (c.hp2, hp2); coefs (c.lp, lp);
        for (int i = 0; i < 4; ++i)
            coefs (c.bands[i], bands[i]);
    }
}

void Channel::process (float* l, float* r, int n, const Settings& s) noexcept
{
    design (s);
    const double inG = dbToGain (roundTo (s.inputDb, 0.1)), outG = dbToGain (roundTo (s.outputDb, 0.1)) * (s.phase ? -1.0 : 1.0);
    const auto law = lawOf (s);
    const bool compOn = s.dynOn && s.compRatio > 1.0005;
    const double cA = coefMs (s.compFast ? law.attackFastMs : law.attackSlowMs, sr), cR = coefMs (law.releaseMs, sr), cR1 = coefMs (law.release1Ms, sr);
    const double frac = law.release1Fraction;
    const double dA = coefMs (law.detectorAttackMs, sr), dR = coefMs (law.detectorReleaseMs, sr);
    const double makeup = s.dynOn ? dbToGain (law.makeup) : 1.0;
    const auto gl = gateOf (s);
    const bool gateOn = s.dynOn && gl.range > 0.05;
    const double gA = coefMs (gl.attackMs, sr), gR = coefMs (gl.releaseMs, sr), gD = coefMs (gl.detectorReleaseMs, sr);
    float maxComp = 0.0f, maxGate = 0.0f;
    // round 148: the 4K's mic pre and compressor mix
    const bool micOn = s.model == 1 && s.pre;
    const double micDrive = dbToGain (0.744 * std::clamp (s.micDb, 0.0, 50.0)), micInv = 1.0 / micDrive;
    const double mix = std::clamp (s.compMix, 0.0, 1.0);
    const bool mixed = s.model == 1 && mix < 0.9995;
    // [EXEC] the 4K's hiss between impulses: -106.6 dBFS rms with the Analogue VCA, -104.2 dBFS with the mic pre in
    // (white, the two channels independent [model]), before the output trim
    const double hiss = s.model != 1 ? 0.0 : std::sqrt ((s.vca ? 2.188e-11 : 0.0) + (s.pre ? 3.802e-11 : 0.0));
    auto gauss = [] (std::uint32_t& st) noexcept {
        double sum = 0.0;
        for (int k = 0; k < 4; ++k)
        {
            st ^= st << 13; st ^= st >> 17; st ^= st << 5;
            sum += (double) (st >> 8) * (1.0 / 16777216.0);
        }
        return (sum - 2.0) * 1.7320508;
    };

    auto filters = [this] (double& a, double& b) {
        if (hpOn)
        {
            a = hp2.process (hp1.process ((float) a, 0), 0);
            b = hp2.process (hp1.process ((float) b, 1), 1);
        }
        if (lpOn)
        {
            a = lp.process ((float) a, 0);
            b = lp.process ((float) b, 1);
        }
    };
    auto eq = [this] (double& a, double& b) {
        for (int i = 0; i < 4; ++i)
            if (bandOn[i])
            {
                a = bands[i].process ((float) a, 0);
                b = bands[i].process ((float) b, 1);
            }
    };

    // round 165: EQ to the dynamics' side chain (model 0) — the detectors hear the filtered / equalised signal, the
    // audio goes through the dynamics without them (the filters stay at the input when split)
    const bool eqSc = s.eqToSidechain && s.model == 0;
    auto sideChain = [this, &s] (ScChain& c, double a, double b) {
        if (! s.filtersBeforeDynamics)
        {
            if (hpOn) { a = c.hp2.process (c.hp1.process ((float) a, 0), 0); b = c.hp2.process (c.hp1.process ((float) b, 1), 1); }
            if (lpOn) { a = c.lp.process ((float) a, 0); b = c.lp.process ((float) b, 1); }
        }
        if (s.eqOn)
            for (int k = 0; k < 4; ++k)
                if (bandOn[k]) { a = c.bands[k].process ((float) a, 0); b = c.bands[k].process ((float) b, 1); }
        return std::max (std::abs (a), std::abs (b));
    };

    for (int i = 0; i < n; ++i)
    {
        double a = l[i], b = r[i];
        if (micOn) // the 4K's mic pre sees the input before its trim ([EXEC] the drive does not follow the trim)
        {
            a = micPre (a, micDrive, micInv);
            b = micPre (b, micDrive, micInv);
        }
        a *= inG;
        b *= inG;
        if (eqSc ? s.filtersBeforeDynamics : (s.filtersBeforeDynamics || s.dynamicsAfterEq))
            filters (a, b);
        if (! eqSc && s.dynamicsAfterEq && s.eqOn)
            eq (a, b);

        if (gateOn)
        {
            const double lev = eqSc ? sideChain (sc[0], a, b) : std::max (std::abs (a), std::abs (b));
            genv = lev > genv ? lev : genv + gD * (lev - genv);
            const double levDb = gainToDb (genv);
            double target;
            if (gl.gate)
            {
                if (levDb >= gl.threshold) gateOpen = true;
                else if (levDb < gl.threshold - gl.hysteresis) gateOpen = false;
                target = gateOpen ? 0.0 : gl.range;
            }
            else
            {
                const double u = gl.threshold - levDb;
                target = std::min (gl.range, gl.slope * (u > 30.0 * gl.knee ? u : gl.knee * std::log1p (std::exp (u / gl.knee))));
            }
            ggr += (target < ggr ? gA : gR) * (target - ggr); // less reduction = opening (attack), more = closing (release)
            const double g = dbToGain (-ggr);
            a *= g;
            b *= g;
            maxGate = std::max (maxGate, (float) ggr);
        }
        if (compOn)
        {
            // feedback compressor: the detector hears the compressor's own output (the previous sample)
            const double det = eqSc ? sideChain (sc[1], yl, yr) : std::max (std::abs (yl), std::abs (yr));
            env += (det > env ? dA : dR) * (det - env);
            const double o = gainToDb (env) - (s.compThreshold + law.thresholdOffset);
            const double target = law.slope * softplus (o, law.knee);
            gr1 += (target > gr1 ? cA : cR1) * (target - gr1);
            gr += (target > gr ? cA : cR) * (target - gr);
            const double grNow = frac * gr1 + (1.0 - frac) * gr;
            const double g = dbToGain (-grNow);
            yl = a * g;
            yr = b * g;
            if (mixed) // round 148: the 4K's mix blends the reduction in dB ([EXEC] 50 % = half the dB at every level)
            {
                const double gm = dbToGain (-grNow * mix);
                a *= gm;
                b *= gm;
            }
            else
            {
                a = yl;
                b = yr;
            }
            maxComp = std::max (maxComp, (float) (frac * gr1 + (1.0 - frac) * gr));
        }
        if (s.model == 1 && s.vca)
        {
            // [EXEC] pink noise through the VCA: a coupling high-pass (2nd order, ~3 Hz: 25 deg at 10 Hz, -2.8 dB at 3 Hz)
            a = vcaHp.process ((float) vcaColour (a), 0);
            b = vcaHp.process ((float) vcaColour (b), 1);
        }
        a *= makeup;
        b *= makeup;

        if (! s.dynamicsAfterEq && ! eqSc)
        {
            if (! s.filtersBeforeDynamics)
                filters (a, b);
            if (s.eqOn)
                eq (a, b);
        }
        if (hiss > 0.0)
        {
            a += hiss * gauss (noise[0]);
            b += hiss * gauss (noise[1]);
        }
        if (s.k4g) // round 190lb: the SSL 4K G's output ceiling (its renders clip at 1.1108, both polarities)
        {
            a = std::clamp (a, -k4::pinkCeiling, k4::pinkCeiling);
            b = std::clamp (b, -k4::pinkCeiling, k4::pinkCeiling);
        }
        l[i] = (float) (a * outG);
        r[i] = (float) (b * outG);
    }
    lastComp = maxComp;
    lastGate = maxGate;
}
} // namespace echannel

// ================================================================== split-band de-esser
// [EXEC] Fitted on the official DeEsser trial (her state and sweeps of threshold -40 .. -5 dB and frequency 2.5 .. 14.4
// kHz; 6 kHz sine stairs, pink noise, her takes; tools/fxmeasure/py/vm123/decfg.py): the side chain is a 4th-order
// high-pass (two Butterworth sections) or a band-pass at the dial's frequency, an energy (power) detector with a
// 0.3 ms attack and a 12 ms release, a 7.1 : 1 soft-knee (1.26 dB) gain computer 0.6 dB below the dial; Split
// attenuates only what lies above a first-order crossover at 0.33 x the dial's frequency (so the attenuation of a
// sibilant floors near -11 dB: no range control), Wideband the whole signal. Her state: null -38 / -50 / -44 dB.
namespace deesser
{
namespace
{
constexpr double thrOffset = -0.6009, thrSlope = -0.0097, ratio = 7.1171, knee = 1.2597, attackMs = 0.3027, releaseMs = 12.1503;
constexpr double splitK = 0.3306, splitExp = 0.0491, scK = 1.0120, scExp = -0.0353;
// round 165 [EXEC] (DeEsser 17.1 trial, tone stairs, thresholds −10 … −60): the reduction stops at 25.6 dB (wide band);
// BandPass is the HighPass side chain followed by a 4th-order low-pass (two 2nd-order sections, Q 0.68) at 1.8435 x the
// frequency (x (f / 5506)^-0.139: 1.75 x at 8 kHz: 9 … 14 kHz within 0.2 dB, 2 dB at 16 kHz): the trial's BandPass needs 0.3 / 0.7 / 1.8 / 4.4 / 11.9 dB more than its HighPass at 4.5 / 5.5 / 7 / 9 /
// 12 kHz (dial 5506 Hz), this low-pass 0.06 dB rms from that (round 123's band-pass, Q 1.3 + 3.9 dB, was up to 8 dB off,
// and the translator read every BandPass state as HighPass)
constexpr double maxReductionDb = 25.6, bpLpK = 1.8435, bpLpExp = -0.139, bpLpQ = 0.68;

void rbj (Biquad& b, int type, double f, double q, double sr) noexcept
{
    const double w = 2.0 * pi * std::min (f, sr * 0.49) / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
    if (type == 0) b.set ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al); // high-pass
    else if (type == 2) b.set ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + al, -2 * cw, 1 - al); // low-pass
    else b.set (al, 0.0, -al, 1 + al, -2 * cw, 1 - al);                                     // band-pass (0 dB peak)
}
} // namespace

void DeEsser::prepare (double sampleRate) noexcept
{
    sr = sampleRate;
    designedHz = -1.0;
    reset();
}

void DeEsser::reset() noexcept
{
    sc1.reset();
    sc2.reset();
    bp1.reset();
    bp2.reset();
    lpX[0] = lpX[1] = lpY[0] = lpY[1] = 0.0;
    env = gr = 0.0;
}

void DeEsser::design (const Settings& s) noexcept
{
    const double f = std::clamp (s.hz, 2000.0, 16000.0);
    if (f == designedHz && s.bandPass == designedBp)
        return;
    designedHz = f;
    designedBp = s.bandPass;
    const double rel = f / 5506.0;
    const double fsc = f * scK * std::pow (rel, scExp);
    rbj (sc1, 0, fsc, 0.70710678, sr);
    sc2.b0 = sc1.b0; sc2.b1 = sc1.b1; sc2.b2 = sc1.b2; sc2.a1 = sc1.a1; sc2.a2 = sc1.a2;
    rbj (bp1, 2, f * bpLpK * std::pow (rel, bpLpExp), bpLpQ, sr);
    bp2.b0 = bp1.b0; bp2.b1 = bp1.b1; bp2.b2 = bp1.b2; bp2.a1 = bp1.a1; bp2.a2 = bp1.a2;
    const double k = std::tan (pi * std::min (f * splitK * std::pow (rel, splitExp), 0.45 * sr) / sr);
    lpB = k / (1.0 + k);
    lpA = (k - 1.0) / (k + 1.0);
}

void DeEsser::process (float* l, float* r, int n, const Settings& s) noexcept
{
    design (s);
    const double T = std::clamp (s.thresholdDb, -80.0, 0.0);
    const double thr = T + thrOffset + thrSlope * (T + 24.2);
    const double aA = coefMs (attackMs, sr), aR = coefMs (releaseMs, sr), out = dbToGain (s.outputDb);
    double maxGr = 0.0, maxO = -200.0;
    for (int i = 0; i < n; ++i)
    {
        double a = sc2.process (sc1.process (l[i], 0), 0), b = sc2.process (sc1.process (r[i], 1), 1);
        if (s.bandPass)
        {
            a = bp2.process (bp1.process ((float) a, 0), 0);
            b = bp2.process (bp1.process ((float) b, 1), 1);
        }
        const double p = 0.5 * (a * a + b * b);
        env += (p > env ? aA : aR) * (p - env);
        const double o = 10.0 * std::log10 (std::max (env, 1e-24)) - thr;
        maxO = std::max (maxO, o);
        gr = std::min (maxReductionDb, (1.0 - 1.0 / ratio) * (o > 30.0 * knee ? o : knee * std::log1p (std::exp (o / knee))));
        const double g = dbToGain (-gr);
        maxGr = std::max (maxGr, gr);
        if (s.listen)
        {
            l[i] = (float) (a * out);
            r[i] = (float) (b * out);
            continue;
        }
        double x[2] = { l[i], r[i] };
        for (int c = 0; c < 2; ++c)
        {
            if (s.wideband)
                x[c] *= g;
            else
            {
                const double lo = lpB * (x[c] + lpX[c]) - lpA * lpY[c];
                lpX[c] = x[c];
                lpY[c] = lo;
                x[c] = lo + (x[c] - lo) * g;
            }
        }
        l[i] = (float) (x[0] * out);
        r[i] = (float) (x[1] * out);
    }
    last = (float) maxGr;
    lastDet = (float) (maxO + T); // where the energy sits against the threshold dial: reduction starts at T
}
} // namespace deesser

// ================================================================== round 148: single-vocal de-esser
// [EXEC] FabFilter Pro-DS, Single Vocal, wide band, her two states (threshold -43.7 / -36 dB, range 6 dB, look-ahead
// 12 ms, band 7 … 14 kHz): latency 720 samples at 48 kHz (15 ms); the static law GR = range (L - thr + 4.1) /
// (0.1 - thr) from thr + 3.9 dB on, hysteresis down to thr - 4.1 dB; the band 4th-order high-pass x 4th-order low-pass;
// pink noise never triggers it, a steady bright tone does unless a lower tone was already there. The relative test,
// the detector and gain times and the look-ahead were fitted to its gain envelopes on 8 kHz steps and her three takes
// (tmp/vm124x/pds: pds_fit.py, proto_ds.cpp; 0.06–0.19 dB RMS over all 2 ms frames of her takes). Times in ms.
namespace vocalds
{
namespace
{
// round 148's timing, kept by the reference's Allround mode
constexpr double detAttackMs = 0.01, detReleaseMs = 1.71, gainAttackMs = 2.95, gainReleaseMs = 1.765;
constexpr double extraAheadMs = 0.08;
// Single Vocal keeps round 148's fit (round tp172b3: a gate fitted on the whole Pro-DS bank closed on steady white
// noise as the reference does, but cost 1 point on the vocal itself)
constexpr double sDetReleaseMs = 1.71, sGainAttackMs = 2.95, sGainReleaseMs = 1.765;
constexpr double ratioMs = 0.2683, openRatioDb = -7.054, closeRatioDb = -2.263;
constexpr double openDb = 3.9, closeDb = -4.1;
constexpr double lawOffsetDb = 4.1, spanDb = 0.0, spanScale = 1.0;
// round tp172b3 [EXEC] (the Pro-DS trial bank, 264 Allround renders: white-noise stairs, vocal, drums, bursts and sweeps
// over threshold −60 … −10, range 3 … 30 dB, high-pass 3 … 12 kHz, low-pass 8 … 18 kHz, wide and split band; fitted on
// the 5 ms gain trajectories, full band and above 4 kHz): Allround reads the band level as a density, + allroundBw ×
// 10 log10 (7 kHz / the band's width), with its law's offset allroundOffsetDb (round 148's span, 0.1 − threshold)
constexpr double allroundOffsetDb = 5.3, allroundBw = 0.72; // (bank fit 6.34; 5.3 keeps the measured 7 kHz sine point, -4.5 dB at -18 dBFS, within 0.6 dB)
double pole (double ms, double sr) noexcept { return ms <= 0.0 ? 0.0 : std::exp (-1.0 / (ms * 0.001 * sr)); }
// round 190iq [EXEC] (refcap030: the Pro-DS trial's `ess` probe — a 500 Hz body under 5 … 9 kHz bursts of rising level
// and a band sweep — at 35 settings, both modes): timing revision 1 of the Allround law. The reference's gain on the
// body moves later and releases slower than tp172b's timing, whose gain led it by ~5 ms at the default 10 ms look-ahead;
// fitted on the Allround renders' gain trajectories (0.25 ms steps; Nelder-Mead from tp172b's timing,
// /mnt/e/lynx-work/parity190iq/hush/fit.py): 0.73 → 0.30 dB rms. The gain looks 1.0945 × the dial − 4.85 ms ahead (≈ 6.1 ms
// at 10 ms; never below 0) and releases 3.3 times slower. Single Vocal keeps round 148's timing in both revisions (the same
// timing cost its vocal / drum programme files a step: its own gate opens ~10 ms after the burst, a different model)
struct Timing190iq
{
    double detAttackMs, detReleaseMs, gainAttackMs, gainReleaseMs, aheadScale, aheadOffsetMs;
};
#ifdef LYNX_LAB190IQ
 #define TIMING_190IQ_CONSTEXPR static
#else
 #define TIMING_190IQ_CONSTEXPR constexpr
#endif
TIMING_190IQ_CONSTEXPR Timing190iq timingAll190iq { 0.0084, 1.4611, 2.9413, 5.8197, 1.0945, -4.8461 };
// round 190js [EXEC] (refcap030's `ess` probe, Single Vocal: a 500 Hz body at -14 dBFS under 5 … 9 kHz bursts of rising
// level, a sweep of band tones and a long burst alone): Single Vocal's revision 1. The reference leaves a burst alone until
// it stands out from the body by a margin (+5 dB: nothing; +11 dB: the whole range at every threshold), ignores band
// tones at the body's level, decides late (the reduction starts ~20 ms after the burst minus the look-ahead) and then
// holds a steady reduction; alone, a burst follows a level law steeper than round 148's. The stand-out test compares the
// signal above a split (0.567 x the band's high-pass, 4th-order) with the body below it from 200 Hz up — round 148's test
// (the band against everything under the high-pass) counted a burst's own lower half as the body, and a kick drum's low
// end hid the cymbals (tp172b's drums). Fitted by Nelder-Mead on the 27 Single Vocal ess renders (5 ms windows, full
// band and above 4 kHz; /mnt/e/lynx-work/parity190js/hush/fitsv.py): 3.05 → 0.50 dB rms; the body's 200 Hz high-pass and
// the law offset (9.65 → 9.0) then chosen on the parity score of tp172b's drums / vocal and refcap030's mix / stim
// renders (hush/svscore.py). Fields: ratio ms, open / close dB, gate delay ms, gain attack / release ms, law offset dB,
// span scale, detector release ms, split, body high-pass Hz.
struct Vocal190js
{
    double ratioMs, openRatioDb, closeRatioDb, gateDelayMs, gainAttackMs, gainReleaseMs, lawOffsetDb, spanScale, detReleaseMs;
    double splitRatio; // the stand-out test's split: the band's high-pass x this (the signal above it against the signal below)
    double bodyLowHz;  // the body (the signal below the split) starts here (2nd-order high-pass; 0 = from DC)
};
#ifdef LYNX_LAB190JS
 #define VOCAL_190JS_CONSTEXPR static
#else
 #define VOCAL_190JS_CONSTEXPR constexpr
#endif
VOCAL_190JS_CONSTEXPR Vocal190js vocal190js { 4.85, 8.19, 7.57, 1.57, 6.21, 20.4, 9.0, 1.11, 0.50, 0.567, 200.0 };
} // namespace

void DeEsser::prepare (double sampleRate) noexcept
{
#ifdef LYNX_LAB190IQ
    if (const char* e = std::getenv ("LYNX_LAB_IQA"))
        std::sscanf (e, "%lf,%lf,%lf,%lf,%lf,%lf", &timingAll190iq.detAttackMs, &timingAll190iq.detReleaseMs, &timingAll190iq.gainAttackMs,
                     &timingAll190iq.gainReleaseMs, &timingAll190iq.aheadScale, &timingAll190iq.aheadOffsetMs);
#endif
#ifdef LYNX_LAB190JS
    if (const char* e = std::getenv ("LYNX_LAB_SV"))
        std::sscanf (e, "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &vocal190js.ratioMs, &vocal190js.openRatioDb, &vocal190js.closeRatioDb,
                     &vocal190js.gateDelayMs, &vocal190js.gainAttackMs, &vocal190js.gainReleaseMs, &vocal190js.lawOffsetDb,
                     &vocal190js.spanScale, &vocal190js.detReleaseMs, &vocal190js.splitRatio, &vocal190js.bodyLowHz);
#endif
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    latency = std::clamp ((int) std::lround (0.015 * sr), 1, ring / 2);
    designedHp = designedLp = designedSplit = -1.0;
    reset();
}

void DeEsser::reset() noexcept
{
    for (auto* b : { &hp1, &hp2, &lp1, &lp2, &low1, &low2, &split1, &split2, &bhp1, &bhp2, &blp1, &blp2, &blow1, &blow2,
                     &shi1, &shi2, &slo1, &slo2, &bshi1, &bshi2, &bslo1, &bslo2 })
        b->reset();
    eh = qh = ql = sm = 0.0;
    beh = bqh = bql = bsm = 0.0;
    open = bopen = false;
    blevel.fill (-300.0f);
    bratio.fill (-300.0f);
    dl.fill (0.0f);
    dr.fill (0.0f);
    level.fill (-300.0f);
    ratio.fill (-300.0f);
    pos = 0;
    last = 0.0f;
}

void DeEsser::design (const Settings& s) noexcept
{
    const double h = std::clamp (s.hpHz, 1000.0, sr * 0.45), lo = std::clamp (s.lpHz, h, sr * 0.45);
    if (h == designedHp && lo == designedLp)
        return;
    designedHp = h;
    designedLp = lo;
    // 4th-order Butterworth sections (Q 0.5412 / 1.3066)
    hp1.filter (sr, 1, h, 0.54119610); hp2.filter (sr, 1, h, 1.30656296);
    lp1.filter (sr, 0, lo, 0.54119610); lp2.filter (sr, 0, lo, 1.30656296);
    low1.filter (sr, 0, h, 0.54119610); low2.filter (sr, 0, h, 1.30656296);
    split1.filter (sr, 0, h, 0.70710678); split2 = split1;
    bhp1 = hp1; bhp2 = hp2; blp1 = lp1; blp2 = lp2; blow1 = low1; blow2 = low2;
    for (auto* b : { &bhp1, &bhp2, &blp1, &blp2, &blow1, &blow2 })
        b->reset();
}

void DeEsser::process (float* l, float* r, int n, const Settings& s) noexcept
{
    design (s);
    if (s.vocalRevision >= 1 && s.gate) // round 190js: the stand-out test's split (4th-order Butterworth both ways)
    {
        const double f = std::clamp (designedHp * vocal190js.splitRatio, 200.0, sr * 0.45);
        if (f != designedSplit)
        {
            designedSplit = f;
            shi1.filter (sr, 1, f, 0.54119610); shi2.filter (sr, 1, f, 1.30656296);
            slo1.filter (sr, 0, f, 0.54119610); slo2.filter (sr, 0, f, 1.30656296);
            sbody.filter (sr, 1, std::clamp (vocal190js.bodyLowHz, 10.0, f), 0.70710678);
            bshi1 = shi1; bshi2 = shi2; bslo1 = slo1; bslo2 = slo2; bsbody = sbody;
            for (auto* b : { &shi1, &shi2, &slo1, &slo2, &bshi1, &bshi2, &bslo1, &bslo2, &sbody, &bsbody })
                b->reset();
        }
    }
    const bool t1 = s.timing >= 1 && ! s.gate; // round 190iq: timing revision 1 (the Allround law only)
    const bool v1 = s.vocalRevision >= 1 && s.gate; // round 190js: Single Vocal's revision 1
    const auto& T = timingAll190iq;
    const auto& V = vocal190js;
    const double ca = pole (t1 ? T.detAttackMs : detAttackMs, sr);
    const double cr = pole (t1 ? T.detReleaseMs : v1 ? V.detReleaseMs : s.gate ? sDetReleaseMs : detReleaseMs, sr);
    const double ga = pole (t1 ? T.gainAttackMs : v1 ? V.gainAttackMs : s.gate ? sGainAttackMs : gainAttackMs, sr);
    const double gr = pole (t1 ? T.gainReleaseMs : v1 ? V.gainReleaseMs : s.gate ? sGainReleaseMs : gainReleaseMs, sr);
    const double cq = pole (v1 ? V.ratioMs : ratioMs, sr);
    const double openR = v1 ? V.openRatioDb : openRatioDb, closeR = v1 ? V.closeRatioDb : closeRatioDb;
    const double thr = std::clamp (s.thresholdDb, -60.0, 0.0), range = std::clamp (s.rangeDb, 0.0, 24.0);
    const double span = s.gate ? std::max (1.0, spanDb + (v1 ? V.spanScale : spanScale) * (0.1 - thr)) : 0.1 - thr;
    const double laAdj = s.gate ? (v1 ? V.lawOffsetDb : lawOffsetDb)
                                : allroundOffsetDb + allroundBw * 10.0 * std::log10 (7000.0 / std::max (100.0, designedLp - designedHp));
    const double aheadMs = t1 ? T.aheadScale * (s.lookahead ? std::clamp (s.lookaheadMs, 0.0, 15.0) : 0.0) + T.aheadOffsetMs
                              : (s.lookahead ? std::clamp (s.lookaheadMs, 0.0, 15.0) + extraAheadMs : 0.0);
    const int ahead = std::clamp ((int) std::lround (aheadMs * 0.001 * sr), 0, latency);
    // round 190js: Single Vocal's revision decides on the stand-out test this many samples after the sample played now
    // (its ratio is read at now + ahead − gateDelay, never older than the ring holds)
    const int gateShift = v1 ? std::clamp (ahead - (int) std::lround (V.gateDelayMs * 0.001 * sr), -(ring - latency - 64), latency) : 0;
    constexpr std::int64_t m = ring - 1;
    float maxGr = 0.0f, maxDet = -300.0f;
    // round 165x: the reference's link (two lanes when the channels hear different signals)
    const double lk = std::clamp (s.link, 0.0, 1.0), lm = lk >= 1.0 ? std::clamp (s.linkOnly, 0.0, 1.0) : 0.0;
    const bool pro = s.proLink && (lk < 1.0 || lm > 0.0), perChannel = pro && lm <= 0.0, sideLane = pro && lm > 0.0 && s.linkSide;
    const bool two = perChannel || sideLane;
    for (int i = 0; i < n; ++i)
    {
        const float a = l[i], b = r[i];
        double x = 0.5 * ((double) a + (double) b); // the mid signal (her states: stereo link 100 %, mid)
        double xb = x;
        if (perChannel)
        {
            x = (1.0 - 0.5 * lk) * a + 0.5 * lk * b;
            xb = 0.5 * lk * a + (1.0 - 0.5 * lk) * b;
        }
        else if (sideLane) // round 165x [EXEC]: each channel detects on (1 − m) mid ∓ m side (L −, R +)
        {
            const double sd = 0.5 * ((double) a - (double) b);
            xb = (1.0 - lm) * x + lm * sd;
            x = (1.0 - lm) * x - lm * sd;
        }
        const double h = lp2.process (lp1.process (hp2.process (hp1.process ((float) x, 0), 0), 0), 0);
        const double lw = low2.process (low1.process ((float) x, 0), 0);
        const double ph = h * h, pl = lw * lw;
        eh = ph > eh ? ca * eh + (1.0 - ca) * ph : cr * eh + (1.0 - cr) * ph;
        if (v1) // round 190js: above the split against below it
        {
            const double a1 = shi2.process (shi1.process ((float) x, 0), 0);
            double b1 = slo2.process (slo1.process ((float) x, 0), 0);
            if (vocal190js.bodyLowHz > 0.0) b1 = sbody.process ((float) b1, 0);
            qh = cq * qh + (1.0 - cq) * a1 * a1;
            ql = cq * ql + (1.0 - cq) * b1 * b1;
        }
        else
        {
            qh = cq * qh + (1.0 - cq) * ph;
            ql = cq * ql + (1.0 - cq) * pl;
        }
        const auto w = (std::size_t) (pos & m);
        level[w] = (float) (10.0 * std::log10 (2.0 * eh + 1e-30));
        ratio[w] = (float) (10.0 * std::log10 ((qh + 1e-30) / (ql + 1e-30)));
        if (two)
        {
            const double hb = blp2.process (blp1.process (bhp2.process (bhp1.process ((float) xb, 0), 0), 0), 0);
            const double lb = blow2.process (blow1.process ((float) xb, 0), 0);
            const double pbh = hb * hb, pbl = lb * lb;
            beh = pbh > beh ? ca * beh + (1.0 - ca) * pbh : cr * beh + (1.0 - cr) * pbh;
            if (v1)
            {
                const double a1 = bshi2.process (bshi1.process ((float) xb, 0), 0);
                double b1 = bslo2.process (bslo1.process ((float) xb, 0), 0);
                if (vocal190js.bodyLowHz > 0.0) b1 = bsbody.process ((float) b1, 0);
                bqh = cq * bqh + (1.0 - cq) * a1 * a1;
                bql = cq * bql + (1.0 - cq) * b1 * b1;
            }
            else
            {
                bqh = cq * bqh + (1.0 - cq) * pbh;
                bql = cq * bql + (1.0 - cq) * pbl;
            }
            blevel[w] = (float) (10.0 * std::log10 (2.0 * beh + 1e-30));
            bratio[w] = (float) (10.0 * std::log10 ((bqh + 1e-30) / (bql + 1e-30)));
        }
        dl[w] = a;
        dr[w] = b;
        // the sample played now entered `latency` samples ago; its gain looks `ahead` samples past it
        const auto now = pos - latency;
        double gainDb = 0.0;
        if (now >= 0)
        {
            const double la = level[(std::size_t) ((now + ahead) & m)], rr = ratio[(std::size_t) ((now + gateShift) & m)];
            if (! s.gate)
                open = true;
            else if (! open && la >= thr + openDb && rr >= openR)
                open = true;
            else if (open && (la < thr + closeDb || rr < closeR))
                open = false;
            const double t = open ? std::clamp (range * (la + laAdj - thr) / span, 0.0, range) : 0.0;
            sm = t > sm ? ga * sm + (1.0 - ga) * t : gr * sm + (1.0 - gr) * t;
            gainDb = -sm;
            maxDet = std::max (maxDet, (float) la);
            if (two)
            {
                const double lb = blevel[(std::size_t) ((now + ahead) & m)], rb = bratio[(std::size_t) ((now + gateShift) & m)];
                if (! s.gate)
                    bopen = true;
                else if (! bopen && lb >= thr + openDb && rb >= openR)
                    bopen = true;
                else if (bopen && (lb < thr + closeDb || rb < closeR))
                    bopen = false;
                const double tb = bopen ? std::clamp (range * (lb + laAdj - thr) / span, 0.0, range) : 0.0;
                bsm = tb > bsm ? ga * bsm + (1.0 - ga) * tb : gr * bsm + (1.0 - gr) * tb;
                maxDet = std::max (maxDet, (float) lb);
            }
        }
        const auto rd = (std::size_t) (std::max<std::int64_t> (now, 0) & m);
        const float da = now >= 0 ? dl[rd] : 0.0f, db = now >= 0 ? dr[rd] : 0.0f;
        const auto g = (float) std::pow (10.0, gainDb / 20.0);
        if (pro && ! s.listen)
        {
            // round 165x: the change of the band (the whole signal, or above the split) per the reference's link
            const double g0 = g, g1 = two ? std::pow (10.0, -bsm / 20.0) : g0;
            double ba = da, bb = db, pa = da, pb = db;
            if (! s.wideband)
            {
                const auto la2 = split1.process (da, 0), lb2 = split2.process (db, 1);
                ba = da - la2;
                bb = db - lb2;
            }
            double oa, ob;
            if (perChannel) { oa = (g0 - 1.0) * ba; ob = (g1 - 1.0) * bb; }
            else if (! s.linkSide)
            {
                const double mid = 0.5 * (ba + bb);
                oa = (g0 - 1.0) * ((1.0 - lm) * ba + lm * mid);
                ob = (g0 - 1.0) * ((1.0 - lm) * bb + lm * mid);
            }
            else // and processes (1 − m) itself ± m side (L +, R −)
            {
                const double sd = 0.5 * (ba - bb);
                oa = (g0 - 1.0) * ((1.0 - lm) * ba + lm * sd);
                ob = (g1 - 1.0) * ((1.0 - lm) * bb - lm * sd);
            }
            l[i] = (float) (pa + oa);
            r[i] = (float) (pb + ob);
            maxGr = std::max (maxGr, (float) std::max (sm, bsm));
            ++pos;
            continue;
        }
        if (s.listen)
        {
            l[i] = lp2.process (lp1.process (hp2.process (hp1.process (da, 1), 1), 1), 1); // (the band, on the spare state)
            r[i] = l[i];
        }
        else if (s.wideband)
        {
            l[i] = da * g;
            r[i] = db * g;
        }
        else
        {
            // split [model]: only the part above the high-pass is turned down (complementary 2nd-order split)
            const auto la2 = split1.process (da, 0), lb2 = split2.process (db, 1);
            l[i] = la2 + (da - la2) * g;
            r[i] = lb2 + (db - lb2) * g;
        }
        maxGr = std::max (maxGr, (float) sm);
        ++pos;
    }
    last = maxGr;
    lastDet = maxDet;
}
} // namespace vocalds

// ================================================================== electro-optical leveler
// [EXEC] Fitted on the official CLA-2A trial (tools/fxmeasure/py/vm123: sine stairs at 100 Hz … 10 kHz, 1 kHz bursts,
// a 1 kHz tone with a quiet pink probe at five levels, pink noise, her takes; dynfit "cla5"). A feedback leveler: the
// side chain hears the cell's output through a peaking emphasis (+9.4 dB at 9 kHz); the cell's conductance C follows
// the light — C = ((level - Yt) / Y0)^gamma above a threshold — with an attack in the log domain that speeds up with C,
// a hyperbolic release (dC/dt = -a C^n: about half the reduction back in 60 ms, the rest over seconds) and a slow
// second conductance; the audio sees g = 1 / (1 + C) with a high-frequency bypass that opens under reduction (the
// measured tilt: up to +7 dB at 20 kHz), then the gain dial's make-up, a little 2nd / 3rd harmonic, and the unit's
// idle response (a 4 Hz high-pass and a 0.7 dB dip around 12 kHz, measured).
namespace opto
{
namespace
{
#include "core/VoiceMatchOpto.inc"
// round 165w [EXEC] (REA_rodada165w §2): the measured release — fitted on the trial's gain recovery (1 kHz bursts of 0.1 …
// 10 s at −24 … 0 dBFS, then a −40 dBFS probe for 25 s; Compress at peak reduction 46 / 62.6 / 80, Limit at 62.6). The
// trial recovers the same after 0.5, 2 or 10 s of reduction (no long memory) and is back within 0.1 dB after ≈ 10 s;
// round 123's slow conductance kept ≈ 0.8 dB for many seconds. Each conductance releases as dC/dt = −a Cⁿ − b C.
// round 165x: the fast cell's attack is part of the law — round 123's log-domain approach (tau / (1 + C)^beta), or the
// measured one: a linear-domain approach (tau / (1 + C)^beta) whose rise is limited to rate · (1 + C)^rateBeta per ms,
// and the fast cell's drive capped at ctMax; the slow cell takes its own cap (ctMaxSlow), in Limit through a low-pass (slowLpMs), so
// Limit's steep cell still builds the deep slow reduction of round 152a's stairs without slamming the onset
struct ReleaseLaw
{
    double a, n, share, slowAttackMs, a2, n2, b, b2;
    double attackTauMs = attackMs, attackPow = attackBeta, rate = 0.0, ratePow = 0.0, ctMax = 0.0, ctMaxSlow = 0.0, slowLpMs = 0.0; // rate 0: round 123's
    bool linearAttack = false;
};
constexpr ReleaseLaw release123 { releaseA, releaseN, slowShare, attackSlowMs, releaseA2, releaseN2, 0.0, 0.0 };
// fitted (glowfit, Nelder-Mead on 18 trajectories, 10 ms windows, the first 3 s of each recovery weighted ×10): rms 0.61 →
// 0.24 dB overall, the recovery 0.03 … 0.15 dB rms (round 123: 0.08 … 0.84); held out, round 152's 0.5 s stairs (falling
// half, Compress 46 / 62.6 / 80): 0.52 / 0.76 / 0.65 → 0.35 / 0.39 / 0.45 dB
// round 165x [EXEC] (REA_rodada165x §1): the attack fitted (attfit, Nelder-Mead, 1 ms windows of the first 100 ms of
// 30 onsets: 1 kHz bursts 0 / −6 / −12 / −24 dBFS and a −12 → 0 dBFS step, Compress and Limit at 46 / 62.6 / 80), then
// checked against round 165w's recoveries and round 152a's Limit stairs. The trial lets the transient through: its gain
// falls ≈ 2 dB per ms whatever the drive (−0.9 / −2.9 / −4.8 / −7.9 / −13 dB at 0 / 1 / 2 / 4 / 10 ms in Limit 80); the
// round-123 attack clamped Limit within the first millisecond. The slow cell's drive is capped (ctMaxSlow); in Limit it
// is also smoothed (slowLpMs: the steep cell's rectified drive, averaged, builds the stairs' deep slow reduction —
// in Compress the smoothing would deepen the recovery after loud bursts). First 50 ms of the 30 onsets: rms
// 2.36 → 0.91 dB overall (Limit 80 at 0 dBFS: 14.8 → 2.2 dB)
constexpr ReleaseLaw release165 { 3.77134, 1.8446, 0.626219, 4622.87, 8.63099, 3.36638, 4.51261, 0.337878,
                                  66.76061, 1.484398, 0.2006814, 0.3369957, 45.57088, 250.0, 48.29348, true };
// round 190dm [EXEC]: the cell's memory (Settings::memory) — an exposure state E (0 … 1) charges towards the light
// (drive / (1 + drive)) with expChargeMs while lit and fades with expDecayMs; both conductances release
// (1 + expGain · E^expPow) times slower. Fitted on an FG-2A-type reference's 1 kHz tone bursts (2 ms … 5 s, then a −40 dBFS
// probe) at five settings (docs/PARITY.md "Round 190dm")
struct ExposureLaw
{
    ReleaseLaw rl;
    double expChargeMs, expDecayMs, expGain, expPow;
};
// fitted (optofit, Nelder-Mead from round 123's law, the mean gain error over 2 ms frames of the tc probe at D / S1 / X1 / X2):
// 0.94 → 0.57 dB (D 0.77 → 0.29, S1 1.01 → 0.79, X1 1.31 → 0.72, X2 0.69 → 0.48). Recovery after a 10 ms burst: 0.07 dB left
// at 1.1 s (the reference 0.09, round 123's law 1.17); after 2 s: 1.29 dB (the reference 2.00, round 123's 1.70)
// round 190fx [EXEC]: the even side-chain weighting (Settings::scWeighting) — a high and a low peaking filter in place of the
// emphasis, fitted on the 100 Hz / 1 kHz / 8 kHz stairs and the pink stairs of three optical references (docs/PARITY.md
// "Round 190fx")
#ifdef LYNX_LAB190FX
 #include <cstdio>
 #include <cstdlib>
 #define SC_WEIGHTING_CONSTEXPR static
#else
 #define SC_WEIGHTING_CONSTEXPR constexpr
#endif
struct ScWeighting
{
    double highHz, highQ, highDb, lowHz, lowQ, lowDb;
};
SC_WEIGHTING_CONSTEXPR ScWeighting scWeighting190fx { 4560.0, 0.38, 1.5, 225.0, 0.59, 2.5 };
constexpr ExposureLaw exposure190dm { { 36.271937, 1.541935, 0.574018, 24369.555222, 11.544317, 2.599897, 0.100913, 0.054922 },
                                      393.962736, 2439.62311, 4.239615, 1.232323 };
} // namespace

// Round 191g-A (Glow Leveler, EffectSlot::engineRev 28): the biquad at `rate` whose level in Hz is the 48 kHz design's
// of the cookbook peaking filter (hz, q, db): its five coefficients (out: b0, b1, b2, a1, a2, a0 = 1) fitted by Nelder–Mead
// (from the cookbook design at `rate`, four restarts of at most 2000 steps) to the 48 kHz level at 40 log-spaced points
// from 50 Hz to min (16 kHz, 0.45 · rate), poles and zeros kept inside the unit circle (minimum phase, as the cookbook
// filter). The 48 kHz design's bilinear squeeze near its Nyquist is part of the voicing, so that is the response kept; a
// biquad at 96 kHz cannot follow it above ~16 kHz, and a fit up to 19 kHz traded 7–8 kHz for it. fxprobe's sweep
// (20 Hz … 15 kHz) then differs from 48 kHz's by at most 0.12 / 0.31 dB at 44.1 / 96 kHz (was 0.38 / 1.18 dB at 14.5 kHz),
// and no frequency moved further from it than 0.02 dB (a peaking filter refitted as (hz, q, db) left 0.42 dB at 7.2 kHz).
static void fitBiquad48 (double hz, double q, double db, double rate, double* out) noexcept
{
    constexpr int points = 40, dims = 5;
    const auto cookbook = [hz, q, db] (double sr, double* x) noexcept { // x: b0, b1, b2, a1, a2 (a0 = 1)
        const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * std::min (hz, 0.45 * sr) / sr, al = std::sin (w) / (2.0 * q),
                     cw = std::cos (w), a0 = 1.0 + al / A;
        x[0] = (1.0 + al * A) / a0, x[1] = -2.0 * cw / a0, x[2] = (1.0 - al * A) / a0, x[3] = -2.0 * cw / a0, x[4] = (1.0 - al / A) / a0;
    };
    const auto levelDb = [] (const double* x, std::complex<double> z) noexcept {
        const auto z2 = z * z;
        return 10.0 * std::log10 (std::max (std::norm ((x[0] + x[1] * z + x[2] * z2) / (1.0 + x[3] * z + x[4] * z2)), 1e-24));
    };
    const double top = std::min (16000.0, 0.45 * rate);
    std::complex<double> zr[points];
    double want[points], x48[dims];
    cookbook (48000.0, x48);
    for (int i = 0; i < points; ++i)
    {
        const double at = 50.0 * std::pow (top / 50.0, (double) i / (points - 1));
        want[i] = levelDb (x48, std::polar (1.0, -2.0 * pi * at / 48000.0));
        zr[i] = std::polar (1.0, -2.0 * pi * at / rate);
    }
    // a second-order polynomial 1 + c1 z + c2 z² with both roots inside the unit circle
    const auto inside = [] (double c1, double c2) noexcept { return std::abs (c2) < 0.999 && std::abs (c1) < 1.0 + c2 - 1e-6; };
    const auto cost = [&] (const double* x) noexcept {
        if (! inside (x[3], x[4]) || x[0] == 0.0 || ! inside (x[1] / x[0], x[2] / x[0]))
            return 1e30;
        double e = 0.0;
        for (int i = 0; i < points; ++i)
        {
            const auto d = levelDb (x, zr[i]) - want[i];
            e += d * d;
        }
        return e;
    };
    double x[dims];
    cookbook (rate, x);
    for (int restart = 0; restart < 4; ++restart)
    {
        double v[dims + 1][dims], c[dims + 1];
        for (int k = 0; k <= dims; ++k)
        {
            for (int j = 0; j < dims; ++j)
                v[k][j] = x[j] + (k == j + 1 ? 0.02 : 0.0);
            c[k] = cost (v[k]);
        }
        for (int it = 0; it < 2000; ++it)
        {
            int order[dims + 1];
            for (int k = 0; k <= dims; ++k)
                order[k] = k;
            std::sort (order, order + dims + 1, [&] (int a, int b) { return c[a] < c[b]; });
            const int worst = order[dims];
            if (c[worst] - c[order[0]] < 1e-14)
                break;
            double mid[dims] {};
            for (int k = 0; k < dims; ++k)
                for (int j = 0; j < dims; ++j)
                    mid[j] += v[order[k]][j] / dims;
            const auto along = [&] (double t, double* o) { for (int j = 0; j < dims; ++j) o[j] = mid[j] + t * (v[worst][j] - mid[j]); };
            double r[dims], e[dims];
            along (-1.0, r);
            const auto cr = cost (r);
            if (cr < c[order[0]])
            {
                along (-2.0, e);
                const auto ce = cost (e);
                if (ce < cr) { std::copy (e, e + dims, v[worst]); c[worst] = ce; }
                else { std::copy (r, r + dims, v[worst]); c[worst] = cr; }
            }
            else if (cr < c[order[dims - 1]])
            {
                std::copy (r, r + dims, v[worst]);
                c[worst] = cr;
            }
            else
            {
                along (0.5, e);
                const auto ck = cost (e);
                if (ck < c[worst]) { std::copy (e, e + dims, v[worst]); c[worst] = ck; }
                else
                    for (int k = 1; k <= dims; ++k) // shrink towards the best
                    {
                        for (int j = 0; j < dims; ++j)
                            v[order[k]][j] = v[order[0]][j] + 0.5 * (v[order[k]][j] - v[order[0]][j]);
                        c[order[k]] = cost (v[order[k]]);
                    }
            }
        }
        const int best = (int) (std::min_element (c, c + dims + 1) - c);
        std::copy (v[best], v[best] + dims, x);
    }
    std::copy (x, x + dims, out);
}

// Round 191g-A: the refitted side-chain filter (Settings::rateSideChain) of input (hz, q, db) at the running rate, through
// the instance's memo m and a process-wide table (the fit takes 2–4 ms: it runs in prepare(), once per rate and filter)
void Leveler::fittedPeaking (FitMemo& m, double hz, double q, double db) noexcept
{
    if (m.rate == sr && m.in[0] == hz && m.in[1] == q && m.in[2] == db)
        return;
    struct Entry { double rate = 0.0, in[3] {}, out[5] {}; };
    static std::mutex lock;
    static Entry table[32];
    static int used = 0, replaced = 0;
    const std::lock_guard<std::mutex> hold (lock);
    m.rate = sr;
    m.in[0] = hz, m.in[1] = q, m.in[2] = db;
    for (int k = 0; k < used; ++k)
        if (table[k].rate == sr && table[k].in[0] == hz && table[k].in[1] == q && table[k].in[2] == db)
        {
            std::copy (table[k].out, table[k].out + 5, m.out);
            return;
        }
    fitBiquad48 (hz, q, db, sr, m.out);
    auto& e = table[used < 32 ? used++ : replaced++ % 32];
    e.rate = sr;
    e.in[0] = hz, e.in[1] = q, e.in[2] = db;
    std::copy (m.out, m.out + 5, e.out);
}

void Leveler::prepare (double sampleRate) noexcept
{
    sr = sampleRate;
    reset();
    if (sr != 48000.0 && sr > 0.0)
    {
        const auto& w = scWeighting190fx;
        const double in[5][3] { { scHz, scQ, scDb }, { scHz172, scQ172, scDb172 }, { scLowHz172, scLowQ172, scLowDb172 },
                                { w.highHz, w.highQ, w.highDb }, { w.lowHz, w.lowQ, w.lowDb } };
        for (int k = 0; k < 5; ++k)
            fittedPeaking (scFit[k], in[k][0], in[k][1], in[k][2]);
    }
}

// Round 190yu: the idle filter (3rd order, measured at 48 kHz) at the running rate: read as the bilinear transform
// (K = 2 · 48000) of an analog filter and transformed again at K = 2 · sr, which is the substitution
// z48⁻¹ = (α + z⁻¹) / (1 + α z⁻¹), α = (K48 − K) / (K48 + K). Its response in Hz then stays within 0.04 dB of the
// 48 kHz one at 44.1 kHz and 0.16 dB at 96 kHz (20 Hz … 20 kHz); the 48 kHz coefficients run at 96 kHz were 1.2 dB
// low at 20 Hz (the 4 Hz high pass an octave up) and 0.35 dB high around 10 kHz.
const double* Leveler::idleFor (const Settings& s, bool numerator) noexcept
{
    if (! s.rateIdle || sr == 48000.0 || sr <= 0.0)
        return numerator ? idleB : idleA;
    if (idleRate != sr)
    {
        idleRate = sr;
        const double k48 = 2.0 * 48000.0, k = 2.0 * sr, al = (k48 - k) / (k48 + k);
        const auto map = [al] (const double* c, double* out)
        {
            for (int j = 0; j < 4; ++j)
                out[j] = 0.0;
            for (int kk = 0; kk < 4; ++kk)
            {
                double p[4] { 1.0, 0.0, 0.0, 0.0 }; // (al + w)^kk (1 + al w)^(3 - kk), coefficients of w^0 … w^3
                int deg = 0;
                for (int m = 0; m < 3; ++m)
                {
                    const double c0 = m < kk ? al : 1.0, c1 = m < kk ? 1.0 : al; // multiply by (c0 + c1 w)
                    for (int j = deg + 1; j >= 0; --j)
                        p[j] = (j <= deg ? p[j] * c0 : 0.0) + (j > 0 ? p[j - 1] * c1 : 0.0);
                    ++deg;
                }
                for (int j = 0; j < 4; ++j)
                    out[j] += c[kk] * p[j];
            }
        };
        map (idleB, idleMB);
        map (idleA, idleMA);
        const double a0 = idleMA[0];
        for (int j = 0; j < 4; ++j)
        {
            idleMB[j] /= a0;
            idleMA[j] /= a0;
        }
    }
    return numerator ? idleMB : idleMA;
}

void Leveler::reset() noexcept
{
    cf = cs = el = mem = ctl = exposure = 0.0;
    for (int c = 0; c < 2; ++c)
    {
        yc[c] = fx1[c] = fy1[c] = xp[c] = 0.0;
        for (int k = 0; k < 4; ++k)
            tx[c][k] = ty[c][k] = 0.0;
    }
    sc.reset();
    sc172.reset();
    scLow172.reset();
    scHigh190.reset();
    scLow190.reset();
    // round 190lf: the cell law's state
    ccf = ccs = cc3 = cexp = cenv = 0.0;
    for (int c = 0; c < 2; ++c)
    {
        cyp[c] = chx[c] = chy[c] = 0.0;
        for (auto* f : { &cellLow, &cellHigh })
            f->x1[c] = f->x2[c] = f->y1[c] = f->y2[c] = 0.0;
    }
}

void Leveler::process (float* l, float* r, int n, const Settings& s) noexcept
{
    if (s.cellLaw == 1)
    {
        processCell (l, r, n, s);
        return;
    }
    const double dt = 1.0 / sr;
    if (scDesignedRate != sr || scDesignedFit != s.rateSideChain)
    {
        scDesignedRate = sr;
        scDesignedFit = s.rateSideChain;
        const bool fit = s.rateSideChain && sr != 48000.0; // round 191g-A (revision 28): the 48 kHz response in Hz
        const auto peaking = [this, fit] (Biquad& f, double hz, double q, double db, int memo)
        {
            if (fit)
            {
                auto& m = scFit[memo];
                fittedPeaking (m, hz, q, db);
                f.set (m.out[0], m.out[1], m.out[2], 1.0, m.out[3], m.out[4]);
                return;
            }
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * std::min (hz, 0.45 * sr) / sr, al = std::sin (w) / (2.0 * q), cw = std::cos (w);
            f.set (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
        };
        peaking (sc, scHz, scQ, scDb, 0);
        peaking (sc172, scHz172, scQ172, scDb172, 1);
        peaking (scLow172, scLowHz172, scLowQ172, scLowDb172, 2);
#ifdef LYNX_LAB190FX
        if (const char* e = std::getenv ("LYNX_LAB_SCW"))
            std::sscanf (e, "%lf,%lf,%lf,%lf,%lf,%lf", &scWeighting190fx.highHz, &scWeighting190fx.highQ, &scWeighting190fx.highDb,
                         &scWeighting190fx.lowHz, &scWeighting190fx.lowQ, &scWeighting190fx.lowDb);
#endif
        const auto& w = scWeighting190fx;
        peaking (scHigh190, w.highHz, w.highQ, w.highDb, 3);
        peaking (scLow190, w.lowHz, w.lowQ, w.lowDb, 4);
        // the 1 kHz gain of the emphasis it replaces minus its own (dB), so the level laws fitted at 1 kHz hold
        const auto magDb = [this] (const Biquad& f, double hz)
        {
            const double w1 = 2.0 * pi * hz / sr, c1 = std::cos (w1), c2 = std::cos (2.0 * w1), s1 = std::sin (w1), s2 = std::sin (2.0 * w1);
            const double nr = f.b0 + f.b1 * c1 + f.b2 * c2, ni = -(f.b1 * s1 + f.b2 * s2);
            const double dr = 1.0 + f.a1 * c1 + f.a2 * c2, di = -(f.a1 * s1 + f.a2 * s2);
            return 10.0 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di));
        };
        scShift190 = magDb (sc, 1000.0) - magDb (scHigh190, 1000.0) - magDb (scLow190, 1000.0);
    }
    const bool even = s.scWeighting == 1 && ! (s.limit && s.measured); // round 190fx (the measured Limit keeps its emphasis)
    const bool ml = s.limit && s.measured; // round 152: the measured Limit law
    const bool wideSc = s.measuredRelease && ! s.limit; // round 172d: Compress's refitted side chain
    const double shift = sensitivityDb (s.peakReduction, s.hiFreq) + (even ? scShift190 : wideSc ? scShift172 : 0.0) + (s.limit ? (ml ? limitShiftDb152 : limitShiftDb) : 0.0);
    const double Y0 = dbToGain (y0Db + shift), Yt = dbToGain (ytDb + shift), gam = s.limit ? (ml ? limitGamma152 : limitGamma) : gamma;
    const double ff = ml ? limitFeedForward : 0.0, gFloor = ml ? dbToGain (-limitFloorDb) : 0.0;
    const double mk = dbToGain (makeupDb (s.gain) + idleMakeupDb + (s.measured && s.autoMakeup ? autoMakeupDb (s.peakReduction) - autoMakeupDb (s.makeupRef) : 0.0));
    const bool memory = s.memory && ! s.limit; // round 190dm: the cell's memory (Compress)
    const auto& rl = memory ? exposure190dm.rl : s.measuredRelease ? release165 : release123;
    const double eUp = memory ? 1.0 - std::exp (-dt * 1000.0 / exposure190dm.expChargeMs) : 0.0;
    const double eDn = memory ? 1.0 - std::exp (-dt * 1000.0 / exposure190dm.expDecayMs) : 0.0;
    const double cA = 1.0 - std::exp (-dt * 1000.0 / rl.slowAttackMs), mUp = 1.0 - std::exp (-dt * 1000.0 / memUpMs), mDn = 1.0 - std::exp (-dt * 1000.0 / memDownMs);
    const double slowLp = rl.slowLpMs > 0.0 && ml ? 1.0 - std::exp (-dt * 1000.0 / rl.slowLpMs) : 1.0; // (Limit only)
    const double K = 2.0 * sr;
    // the idle response measured at 48 kHz; other rates take its bilinear analog prototype (approximate; round 190yu:
    // from Settings::rateIdle, before that the 48 kHz coefficients ran at every rate)
    const double* tb = idleFor (s, true);
    const double* ta = idleFor (s, false);
    double maxGr = 0.0;
    // round 191g-A (CPU, the same bits): the block's deepest reduction for the meter, −gainToDb (g), worked out only for a
    // g within 1e-9 of the smallest so far: a g above that is 8.7e-9 dB less reduction, ~10^5 times any log10's error,
    // so its −gainToDb (g) is below the maximum already held and max() would keep that maximum
    double gMin = std::numeric_limits<double>::infinity();
    for (int i = 0; i < n; ++i)
    {
        const auto scSample = [&] (int c)
        {
            const auto x = (float) (yc[c] + ff * xp[c]);
            if (even)
                return (double) scLow190.process (scHigh190.process (x, c), c);
            return (double) (wideSc ? scLow172.process (sc172.process (x, c), c) : sc.process (x, c));
        };
        const double e0 = scSample (0), e1 = scSample (1);
        el = std::max (std::abs (e0), std::abs (e1)); // the light follows the drive within the sample (fitted)
        double ct = (el > Yt ? std::pow ((el - Yt) / Y0, gam) : 0.0) * (1.0 + memGain * mem);
        const double ctf = (1.0 - rl.share) * (rl.ctMax > 0.0 ? std::min (ct, rl.ctMax) : ct);
        const double cts0 = rl.share * (rl.ctMaxSlow > 0.0 ? std::min (ct, rl.ctMaxSlow) : ct);
        if (slowLp < 1.0)
            ctl += slowLp * (cts0 - ctl);
        else
            ctl = cts0;
        const double cts = ctl;
        double slow = 1.0;
        if (memory) // round 190dm: the exposure charges while the cell is lit and slows both releases
        {
            const double lit = ct / (1.0 + ct);
            exposure += (lit > exposure ? eUp : eDn) * (lit - exposure);
            slow = 1.0 + exposure190dm.expGain * std::pow (exposure, exposure190dm.expPow);
        }
        if (ctf > cf && rl.rate > 0.0)
        {
            // round 165x: the measured attack (round 123's log-domain approach, or a linear one; the rise rate-limited)
            double up;
            if (rl.linearAttack)
                up = cf + (ctf - cf) * (1.0 - std::exp (-dt * 1000.0 * std::pow (1.0 + cf, rl.attackPow) / rl.attackTauMs));
            else
            {
                double cd = std::log1p (cf);
                cd += (std::log1p (ctf) - cd) * (1.0 - std::exp (-dt * 1000.0 * std::pow (1.0 + cf, rl.attackPow) / rl.attackTauMs));
                up = std::expm1 (cd);
            }
            cf = std::min (up, cf + rl.rate * dt * 1000.0 * std::pow (1.0 + cf, rl.ratePow));
        }
        else if (ctf > cf)
        {
            double cd = std::log1p (cf);
            cd += (std::log1p (ctf) - cd) * (1.0 - std::exp (-dt * 1000.0 * std::pow (1.0 + cf, attackBeta) / attackMs));
            cf = std::expm1 (cd);
        }
        else if (memory)
            cf = std::max (ctf, cf - dt * (rl.a * std::pow (cf, rl.n) + rl.b * cf) / slow);
        else
            cf = std::max (ctf, cf - dt * (rl.a * std::pow (cf, rl.n) + rl.b * cf));
        if (cts > cs)
            cs += (cts - cs) * cA;
        else if (memory)
            cs = std::max (cts, cs - dt * (rl.a2 * std::pow (cs, rl.n2) + rl.b2 * cs) / slow);
        else
            cs = std::max (cts, cs - dt * (rl.a2 * std::pow (cs, rl.n2) + rl.b2 * cs));
        const double g = std::max (gFloor, 1.0 / (1.0 + cf + cs));
        mem += ((1.0 - g) > mem ? mUp : mDn) * ((1.0 - g) - mem);
        const double gp = g + (1.0 - g) * (tiltC0 - tiltC1 * g);
        const double wz = 2.0 * pi * tiltHz * (1.0 + g);
        const double a0 = 1.0 + K * gp / wz, b0 = g * (1.0 + K / wz) / a0, b1 = g * (1.0 - K / wz) / a0, a1 = (1.0 - K * gp / wz) / a0;
        float* ch[2] = { &l[i], &r[i] };
        for (int c = 0; c < 2; ++c)
        {
            const double x = *ch[c];
            xp[c] = x;
            const double y = b0 * x + b1 * fx1[c] - a1 * fy1[c];
            fx1[c] = x;
            fy1[c] = y;
            yc[c] = y;
            double o = y * mk;
            o = o + h2 * o * o + h3 * o * o * o;
            for (int j = 3; j > 0; --j) { tx[c][j] = tx[c][j - 1]; ty[c][j] = ty[c][j - 1]; }
            tx[c][0] = o;
            const double t = tb[0] * tx[c][0] + tb[1] * tx[c][1] + tb[2] * tx[c][2] + tb[3] * tx[c][3] - ta[1] * ty[c][1] - ta[2] * ty[c][2] - ta[3] * ty[c][3];
            ty[c][0] = t;
            *ch[c] = (float) t;
        }
        if (g <= gMin * (1.0 + 1e-9))
        {
            gMin = std::min (gMin, g);
            maxGr = std::max (maxGr, -gainToDb (g));
        }
    }
    last = (float) maxGr;
}
namespace
{
// round 190lf [EXEC] (docs/analise/REA_rodada190lf_dyn.md §1): the cell law (Settings::cellLaw = 1), LYNX's compact opto
// behaviour model. Per sample: the side chain hears the cell's output (feedback; in Limit plus a share of the input)
// through a low and a high peaking filter, the louder channel's level |sc| · 10^(shift / 20) (shift: the peak
// reduction dial's and the Hi Freq dial's laws, below) held by the light's persistence (a peak hold releasing with
// envMs) is u, and lights the cell above u = 1: C* = (u − 1)^gamma. A fast and a slow
// conductance share C* (1 − share, share; a third, very fast one share3 of it): each charges towards its part (the fast one in the log1p domain at
// (1 + C)^beta / tau), and releases as dC/dt = −(a Cⁿ + b C) / (1 + mg · E), E an exposure (0 … 1) that charges while the
// cell is lit and fades slowly — the longer and harder it was lit, the slower it recovers. The audio sees
// g = 1 / (1 + Cf + Cs) (Limit: floored), its band above tiltHz (first order) reduced less (× min (hmax, g^−kappa)), then
// the gain dial's make-up, the small 2nd / 3rd harmonic and the unit's idle response of the Opto classic voicing.
// Every constant is fitted on our own probes (waves2_190lf/dyn/lab/fit2a.py; tables written by lab/gen2a.py).
struct CellLaw
{
    double gamma, gammaLimit, feedForward, floorDb, tauA, beta, a, n, b, share, tauAs, a2, n2, b2, mg, mchMs, mdcMs;
    double lowHz, lowQ, lowDb, highHz, highQ, highDb, highDbSlope, tiltHz, kappa, hmaxDb, limitShift, envMs;
    double share3, att3Ms, rel3Ms; // a third, very fast conductance (one-pole attack / release) taking share3 of C*
    double lowDbSlope;             // the low filter's gain per 50 of the Hi Freq dial away from 50 (as highDbSlope)
};
// fit2a:begin (CELL190LF: lab/gen2a.py)
constexpr CellLaw cell190lf { 2.99579, 3.41216, 0.0590878, 29.5474, 62.4002, 0.364894, 0.978602, 2.90891, 6.9967, 0.240615, 1578.64, 55.4413, 4.83264, 0.258853, 1.82323, 343.78, 86.7507,
                              86.091, 0.482178, 4.08894, 8007.81, 0.936114, 8.06835, -0.400425, 20000, 1.66958, 17.2213, 2.18174, 1.81797, 0, 0.5, 10, -1.71018 };
constexpr double cellPrKnob[] { 0, 30, 46, 60, 70, 80, 90, 100 };
constexpr double cellPrShift[] { -60, -5, 17.9491, 29.3419, 37.824, 42.789, 45.602, 48.4861 };
constexpr double cellHfKnob[] { 0, 20, 50, 100 };
constexpr double cellHfShift[] { -3.2, -4.05829, 0, 5.41484 };
constexpr double cellGainKnob[] { 0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100 };
constexpr double cellGainDb[] { -56.219, -34.954, -18.053, -2.544, 8.477, 16.908, 24.746, 29.768, 33.784, 35.289, 38.799 };
// fit2a:end
void cellPeak (double sr, double hz, double q, double db, double& b0, double& b1, double& b2, double& a1, double& a2) noexcept
{
    const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * std::min (hz, 0.45 * sr) / sr, al = std::sin (w) / (2.0 * q), cw = std::cos (w), a0 = 1.0 + al / A;
    b0 = (1.0 + al * A) / a0; b1 = -2.0 * cw / a0; b2 = (1.0 - al * A) / a0; a1 = -2.0 * cw / a0; a2 = (1.0 - al / A) / a0;
}
} // namespace

void Leveler::processCell (float* l, float* r, int n, const Settings& s) noexcept
{
    const auto& c = cell190lf;
    const double dt = 1.0 / sr;
    const double hf = std::clamp (s.hiFreq, 0.0, 100.0);
    const double highDb = c.highDb + c.highDbSlope * (hf - 50.0) / 50.0, lowDb = c.lowDb + c.lowDbSlope * (hf - 50.0) / 50.0;
    if (cellRate != sr || cellHiFreq != hf) // the filters follow the Hi Freq dial
    {
        cellRate = sr;
        cellHiFreq = hf;
        cellPeak (sr, c.lowHz, c.lowQ, lowDb, cellLow.b0, cellLow.b1, cellLow.b2, cellLow.a1, cellLow.a2);
        cellPeak (sr, c.highHz, c.highQ, highDb, cellHigh.b0, cellHigh.b1, cellHigh.b2, cellHigh.a1, cellHigh.a2);
    }
    const double shift = table (cellPrKnob, cellPrShift, (int) std::size (cellPrKnob), std::clamp (s.peakReduction, 0.0, 100.0))
                       + table (cellHfKnob, cellHfShift, (int) std::size (cellHfKnob), hf) + (s.limit ? c.limitShift : 0.0);
    const double K = dbToGain (shift), gam = s.limit ? c.gammaLimit : c.gamma, ff = s.limit ? c.feedForward : 0.0;
    const double gFloor = s.limit ? dbToGain (-c.floorDb) : 0.0;
    const double eUp = 1.0 - std::exp (-dt * 1000.0 / c.mchMs), eDn = 1.0 - std::exp (-dt * 1000.0 / c.mdcMs);
    const double envR = std::exp (-dt * 1000.0 / c.envMs);
    const double a3 = 1.0 - std::exp (-dt * 1000.0 / c.att3Ms), r3 = 1.0 - std::exp (-dt * 1000.0 / c.rel3Ms);
    const double cAs = 1.0 - std::exp (-dt * 1000.0 / c.tauAs), hpc = std::exp (-2.0 * pi * c.tiltHz / sr), hmax = dbToGain (c.hmaxDb);
    // the measured level at 1 kHz (the idle response's mid-band loss given back, as the Opto classic voicing does)
    const double mk = dbToGain (table (cellGainKnob, cellGainDb, (int) std::size (cellGainKnob), std::clamp (s.gain, 0.0, 100.0)) + idleMakeupDb
                                + (s.autoMakeup ? autoMakeupDb (s.peakReduction) - autoMakeupDb (s.makeupRef) : 0.0));
    const auto bq = [] (Peak2& f, double x, int ch) noexcept
    {
        const double y = f.b0 * x + f.b1 * f.x1[ch] + f.b2 * f.x2[ch] - f.a1 * f.y1[ch] - f.a2 * f.y2[ch];
        f.x2[ch] = f.x1[ch]; f.x1[ch] = x; f.y2[ch] = f.y1[ch]; f.y1[ch] = y;
        return y;
    };
    const double* tb = idleFor (s, true); // (round 190yu: Settings::rateIdle)
    const double* ta = idleFor (s, false);
    double maxGr = 0.0;
    for (int i = 0; i < n; ++i)
    {
        float* ch[2] = { &l[i], &r[i] };
        double u = 0.0;
        for (int k = 0; k < 2; ++k)
            u = std::max (u, std::abs (bq (cellHigh, bq (cellLow, cyp[k] + ff * *ch[k], k), k)));
        cenv = std::max (u * K, cenv * envR);
        u = cenv;
        const double ct = u > 1.0 ? std::pow (u - 1.0, gam) : 0.0;
        const double t3 = c.share3 * ct, tf = (1.0 - c.share) * (1.0 - c.share3) * ct, ts = c.share * (1.0 - c.share3) * ct;
        cc3 += (t3 > cc3 ? a3 : r3) * (t3 - cc3);
        const double lit = ct / (1.0 + ct);
        cexp += (lit > cexp ? eUp : eDn) * (lit - cexp);
        const double slow = 1.0 + c.mg * cexp;
        if (tf > ccf)
        {
            double cd = std::log1p (ccf);
            cd += (std::log1p (tf) - cd) * (1.0 - std::exp (-dt * 1000.0 * std::pow (1.0 + ccf, c.beta) / c.tauA));
            ccf = std::expm1 (cd);
        }
        else
            ccf = std::max (tf, ccf - dt * (c.a * std::pow (ccf, c.n) + c.b * ccf) / slow);
        if (ts > ccs)
            ccs += (ts - ccs) * cAs;
        else
            ccs = std::max (ts, ccs - dt * (c.a2 * std::pow (ccs, c.n2) + c.b2 * ccs) / slow);
        const double g = std::max (gFloor, 1.0 / (1.0 + ccf + ccs + cc3));
        const double h = std::min (hmax, std::pow (g, -c.kappa));
        for (int k = 0; k < 2; ++k)
        {
            const double y = g * *ch[k];
            cyp[k] = y;
            const double hp = hpc * (chy[k] + y - chx[k]);
            chx[k] = y;
            chy[k] = hp;
            double o = (y + (h - 1.0) * hp) * mk;
            o = o + h2 * o * o + h3 * o * o * o;
            for (int j = 3; j > 0; --j) { tx[k][j] = tx[k][j - 1]; ty[k][j] = ty[k][j - 1]; }
            tx[k][0] = o;
            const double t = tb[0] * tx[k][0] + tb[1] * tx[k][1] + tb[2] * tx[k][2] + tb[3] * tx[k][3] - ta[1] * ty[k][1] - ta[2] * ty[k][2] - ta[3] * ty[k][3];
            ty[k][0] = t;
            *ch[k] = (float) t;
        }
        maxGr = std::max (maxGr, -gainToDb (g));
    }
    last = (float) maxGr;
}
} // namespace opto

// ================================================================== program-dependent peak compressor
// [EXEC] Fitted on the official Renaissance Compressor trial at her state (-15 dB, 2.95:1, 0.5 ms, 160 ms, ARC, Warm,
// Electro) on 1 kHz stairs, tone bursts, pink noise and her takes (dynfit "rc2"): a 64-sample (1.33 ms at 48 kHz)
// delay of the audio against the detector, a linked peak detector (9 ms release), a 21.7 dB-wide soft knee 2.8 dB
// under the threshold, a fast gain path (attack 2.1 x the knob, release 25 ms) and a slow "program" path that
// charges in ~220 ms and releases at a constant rate in linear gain (3.8 /s x 160 ms / the release knob) — so short
// peaks recover in milliseconds and long phrases slowly (its ARC / Electro behaviour at her state). Her takes:
// null -26 dB (stairs and bursts -40 … -50 dB). [model] The knob laws away from her state, ARC / manual, Opto and
// Smooth are not separated yet (REA_rodada123 §3).
namespace progcomp
{
namespace
{
#include "core/RCompStatic.inc"
constexpr double thrOffset = -2.8056, kneeDb = 21.7431, ratioScale = 1.3191, attackScale = 2.1395, fastReleaseMs = 24.5151;
constexpr double slowChargeMs = 222.5718, slowRate = 3.8413, slowShape = -1.1528, detectorReleaseMs = 9.2761;
} // namespace

double measuredStaticDelta (double ratio, double over) noexcept
{
    // bilinear in (ln ratio, level over the threshold); 1 : 1 = no correction, past the last column the last value
    constexpr int nr = (int) std::size (rcStaticRatios), nc = (int) std::size (rcStaticDelta[0]);
    if (ratio <= 1.0 || over <= rcStaticOver0)
        return 0.0;
    const double c = std::min ((over - rcStaticOver0) / rcStaticStep, (double) (nc - 1));
    const int c0 = std::min ((int) c, nc - 2);
    const double cf = c - c0;
    const auto at = [&] (int k) { return rcStaticDelta[k][c0] + (rcStaticDelta[k][c0 + 1] - rcStaticDelta[k][c0]) * cf; };
    const double lr = std::log (ratio);
    if (lr <= std::log (rcStaticRatios[0]))
        return at (0) * lr / std::log (rcStaticRatios[0]);
    for (int k = 0; k + 1 < nr; ++k)
        if (lr <= std::log (rcStaticRatios[k + 1]))
        {
            const double f = (lr - std::log (rcStaticRatios[k])) / (std::log (rcStaticRatios[k + 1]) - std::log (rcStaticRatios[k]));
            return at (k) + (at (k + 1) - at (k)) * f;
        }
    return at (nr - 1);
}

void Compressor::prepare (double sampleRate) noexcept
{
    sr = sampleRate;
    delayLen = std::clamp ((int) std::lround (lookahead * sr / 48000.0), 1, (int) dl.size() - 1);
    reset();
}

void Compressor::reset() noexcept
{
    dl.fill (0.0f);
    dr.fill (0.0f);
    pos = 0;
    env = grf = grs = 0.0;
}

void Compressor::process (float* l, float* r, int n, const Settings& s) noexcept
{
    const double T = s.thresholdDb + thrOffset, R = 1.0 + (std::max (1.0, s.ratio) - 1.0) * (s.smooth && ! s.measuredStatic ? 1.0 : ratioScale), W = kneeDb;
    const double aA = coefMs (std::max (0.01, s.attackMs) * attackScale, sr), sC = coefMs (slowChargeMs, sr);
    const double fR = coefMs (s.manual ? std::max (1.0, s.releaseMs) : fastReleaseMs, sr);
    const double shape = s.opto ? -slowShape : slowShape;
    const double dR = coefMs (detectorReleaseMs, sr), relK = 160.0 / std::max (1.0, s.releaseMs), dt = 1.0 / sr;
    const double makeup = s.gainDb, trim = dbToGain (s.trimDb);
    // round 150: below 1 : 1 the reference expands — the slope per ratio measured at 0.90 / 0.79 / 0.50 : 1 (0.18 / 0.40 /
    // 0.90 dB per dB over the threshold), interpolated on the ratio control's own scale (1.00 at 0.625, 0.5 at 1)
    const bool expand = s.ratio < 0.999;
    double expSlope = 0.0;
    if (expand)
    {
        const double v = 0.625 + 0.375 * std::log (std::max (0.5, s.ratio)) / std::log (0.5);
        static constexpr double at[4] { 0.625, 0.68, 0.75, 1.0 }, sl[4] { 0.0, 0.179, 0.403, 0.902 };
        int k = 0;
        while (k < 2 && v > at[k + 1]) ++k;
        expSlope = sl[k] + (sl[k + 1] - sl[k]) * std::clamp ((v - at[k]) / (at[k + 1] - at[k]), 0.0, 1.0);
    }
    const double Te = s.thresholdDb - 2.28, We = 4.55;
    const int N = (int) dl.size();
    const bool corrected = s.measuredStatic && ! expand && s.ratio > 1.0;
    double maxGr = 0.0, extreme = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double a = std::max (std::abs ((double) l[i]), std::abs ((double) r[i]));
        env = a > env ? a : env + dR * (a - env);
        const double x = gainToDb (env), o = x - T;
        if (expand)
        {
            // round 150 [EXEC] the reference's ratios below 1: an upward expansion above the threshold (2.3 dB lower,
            // a 4.6 dB knee), its slope measured per ratio (REA_rodada150 §6); the boost grows with the attack
            const double oe = x - Te;
            const double b = 2.0 * oe < -We ? 0.0 : (2.0 * std::abs (oe) <= We ? expSlope * (oe + We / 2.0) * (oe + We / 2.0) / (2.0 * We) : expSlope * oe);
            grf += (-b < grf ? aA : fR) * (-b - grf);
            grs = 0.0;
        }
        else
        {
        double y;
        if (2.0 * o < -W) y = x;
        else if (2.0 * std::abs (o) <= W) y = x + (1.0 / R - 1.0) * (o + W / 2.0) * (o + W / 2.0) / (2.0 * W);
        else y = T + o / R;
        // round 152: the measured static curve (a correction over the threshold as the trial measured it)
        const double target = std::max (0.0, x - y - (corrected ? measuredStaticDelta (s.ratio, x - s.thresholdDb) : 0.0));
        grf += (target > grf ? aA : fR) * (target - grf);
        if (s.manual)
            grs = 0.0;
        else if (grf > grs)
            grs += sC * (grf - grs);
        else
        {
            double gs = dbToGain (-grs);
            gs += slowRate * relK * (1.0 + shape * (1.0 - gs)) * dt;
            grs = gs >= 1.0 ? 0.0 : -gainToDb (gs);
            grs = std::max (grs, grf);
        }
        }
        const double gr = expand ? grf : std::max (grf, grs);
        maxGr = std::max (maxGr, gr);
        if (std::abs (gr) > std::abs (extreme)) extreme = gr;
        const double g = (dbToGain (makeup - gr) * s.mix + (1.0 - s.mix)) * trim;
        dl[(std::size_t) pos] = l[i];
        dr[(std::size_t) pos] = r[i];
        int rd = pos - delayLen;
        if (rd < 0) rd += N;
        l[i] = (float) (dl[(std::size_t) rd] * g);
        r[i] = (float) (dr[(std::size_t) rd] * g);
        if (++pos == N) pos = 0;
    }
    last = (float) maxGr;
    change = (float) -extreme;
}

// ================================================================== round 190mg: the Renaissance law
// [REA] structure of the reference's DSP and control code (docs/analise/REA_rodada190mg_ren.md §1), [EXEC] every constant
// below fitted on LYNX's own demo-mode probes (1 kHz stairs at 11 ratios / 3 thresholds, tone bursts at Manual / ARC ×
// Electro / Opto and 5 release / 3 attack settings, 50 / 100 Hz tones at Warm / Smooth; ren/fit): the probes' sample
// ESR is −50 … −85 dB. Per sample: a linked peak detector (Smooth: also three first-order all-passes of the input, the
// largest magnitude), its maximum over a look-ahead window, a gain computer in linear gain g = 1 / (1 + x / T) bent by
// c g² (1 − g), a one-pole smoother on it (attack; release time shaped by the slow follower's depth, faster while the
// gain sits under its slow follower), the gain's floor a (ratio law), the 0 dBFS limiter, two boxcars over the gain,
// the audio and the dry path delayed by the window.
namespace
{
// static law (fitstatic2.py): ln (a + f3) = f0 + f1 u + f2 u², u = ln ratio (ratio > 1); below 1 : 1 a = e^(e0 (1 − ratio))
constexpr double renF0 = 0.00615309, renF1 = -2.99994666, renF2 = 0.43417198, renF3 = 0.00620109, renE0 = 5.5452;
// threshold shift at low ratios: max (0, s0 − s1 ratio) dB; curve bend c (compressing / expanding)
constexpr double renS0 = 25.0, renS1 = 20.0, renBendComp = 1.5, renBendExp = 1.25;
// dynamics (fitdyn.py on 16 burst / tone probes, sample ESR −78 … −94 dB; fitlim.py on the limiter probes, −76 … −97 dB):
// attack / release knob scales, the program-dependent exponent (ARC / Manual) and offset, the slow follower's fall / rise,
// the release shape (1 − v⁴)⁴ with its floor, the limiter's recovery (× 5 in Manual), its +24 dB cap, the all-passes
constexpr double renAttackK = 1.0, renReleaseK = 0.9998, renPdrArc = 0.003911, renPdrManual = 0.0003532, renPdrOffset = 0.003941;
constexpr double renSlowFallMs = 149.58, renSlowRiseMs = 56.24, renReleaseFloorMs = 0.002, renShapePow = 4.0, renShapeExp = 4.0;
constexpr double renLimitMs = 1.5, renLimitManual = 5.0, renLimitMax = 16.0, renMixMs = 10.0;
constexpr double renAllPassHz[3] { 49.50, 130.74, 280.18 };
constexpr double renBoxShare = 0.42; // the first boxcar's share of the window (the second: the rest + 1)
constexpr double renFix = 1073741824.0; // 2^30: the boxcars' fixed point
inline double renCoef (double ms, double sr) noexcept { return ms <= 0.0 ? 0.0 : std::exp (-1000.0 / (ms * sr)); }
} // namespace

double renFloor (double ratio) noexcept
{
    if (ratio < 1.0)
        return std::exp (renE0 * (1.0 - std::max (0.5, ratio)));
    const double u = std::log (ratio);
    return std::max (0.0, std::exp (renF0 + renF1 * u + renF2 * u * u) - renF3);
}

double renShiftDb (double ratio) noexcept { return std::max (0.0, renS0 - renS1 * ratio); }

double renStaticGain (double x, double thresholdDb, double ratio) noexcept
{
    const double a = renFloor (ratio), c = a < 1.0 ? renBendComp : renBendExp;
    double g = 1.0 / (1.0 + x / dbToGain (thresholdDb + renShiftDb (ratio)));
    g = std::min (1.0, g + c * g * g * (1.0 - g));
    return (1.0 - a) * g + a;
}

int Renaissance::windowFor (double sampleRate) noexcept { return sampleRate < 64000.0 ? 64 : sampleRate < 128000.0 ? 128 : 256; }

void Renaissance::prepare (double sampleRate) noexcept
{
    sr = sampleRate;
    win = windowFor (sr);
    boxA = (int) std::lround (renBoxShare * win);
    boxB = win + 1 - boxA;
    for (int k = 0; k < 3; ++k)
    {
        const double t = std::tan (3.14159265358979323846 * std::min (renAllPassHz[k], 0.45 * sr) / sr);
        apc[k] = (t - 1.0) / (t + 1.0);
    }
    tRelease = -1.0;
    reset();
}

void Renaissance::reset() noexcept
{
    std::memset (apx, 0, sizeof (apx));
    std::memset (apy, 0, sizeof (apy));
    qh = qt = n0 = 0;
    s = q = 1.0;
    lim = renLimitMax;
    b1.fill ((std::int64_t) renFix);
    b2.fill ((std::int64_t) renFix);
    sum1 = (std::int64_t) renFix * boxA;
    sum2 = (std::int64_t) renFix * boxB;
    p1 = p2 = 0;
    dl.fill (0.0f);
    dr.fill (0.0f);
    dp = 0;
    started = false;
    last = change = 0.0f;
}

void Renaissance::process (float* l, float* r, int n, const RenSettings& st) noexcept
{
    // round 190mt: the RVox type releases like the Opto mode ([EXEC] fast out of deep reduction, slow near none)
    const bool opto = st.opto || st.voxCurve;
    const int mode = (st.manual ? 1 : 0) | (opto ? 2 : 0);
    if (st.releaseMs != tRelease || mode != tMode)
    {
        // the release coefficient = relT[q] · pdrT[min (s, q)]: the time constant set by the slow follower's position
        // (Electro: faster towards no reduction, Opto: the reverse), times the program-dependent factor
        tRelease = st.releaseMs;
        tMode = mode;
        const double d = st.manual ? renPdrManual : renPdrArc;
        for (int k = 0; k < tableSize; ++k)
        {
            // read at 256 steps, truncated (the reference's tables; the probes' ESR is 15 … 20 dB better than with a
            // continuous law)
            const double v = opto ? 1.0 - k / 256.0 : k / 256.0;
            const double tau = std::max (renReleaseFloorMs, std::max (1.0, st.releaseMs) * renReleaseK * std::pow (1.0 - std::pow (v, renShapePow), renShapeExp));
            pdrT[(std::size_t) k] = std::exp2 (-d / ((double) k / (tableSize - 1) + renPdrOffset));
            relT[(std::size_t) k] = renCoef (tau, sr) / pdrT[(std::size_t) k];
        }
    }
    const auto at = [] (double u) noexcept { return (std::size_t) std::clamp ((int) (u * (tableSize - 1)), 0, tableSize - 1); };
    const double ratio = std::clamp (st.ratio, 0.5, 50.0);
    const double a = st.voxCurve ? 0.0 : renFloor (ratio), bend = st.voxCurve ? 0.0 : (a < 1.0 ? renBendComp : renBendExp);
    // round 190mt: the RVox type's curve 1 / (1 + p (1/t − 0.1)) (no threshold shift; 0.1 fitted on our stair probes at
    // thresholds −24 / −12 dB: the curve is the vocal compressor's t / (p (1 − t) + t) family, a little deeper)
    const double invT = st.voxCurve ? 1.0 / dbToGain (st.thresholdDb) - 0.1 : 1.0 / dbToGain (st.thresholdDb + renShiftDb (ratio));
    const double aC = renCoef (std::max (0.01, st.attackMs) * renAttackK, sr), qF = renCoef (renSlowFallMs, sr), qR = renCoef (renSlowRiseMs, sr);
    const double makeup = dbToGain (st.gainDb), ceiling = 1.0 / makeup;
    const double lR = renCoef (renLimitMs * (st.manual ? renLimitManual : 1.0), sr), mC = renCoef (renMixMs, sr);
    const double trim = dbToGain (st.trimDb), wetT = trim * std::clamp (st.mix, 0.0, 1.0), dryT = trim * (1.0 - std::clamp (st.mix, 0.0, 1.0));
    if (! started)
    {
        wetG = wetT;
        dryG = dryT;
        started = true;
    }
    const int nap = st.smooth ? 3 : 0;
    const double invB = 1.0 / boxB;
    double minG = 1e9, maxG = 0.0;
    for (int i = 0; i < n; ++i)
    {
        // linked peak detector (Smooth: with the all-passed copies)
        double x = 0.0;
        const float in[2] { l[i], r[i] };
        for (int ch = 0; ch < 2; ++ch)
        {
            const double v = in[ch];
            double m = std::abs (v);
            for (int k = 0; k < nap; ++k)
            {
                const double y = apc[k] * (v - apy[ch][k]) + apx[ch][k];
                apx[ch][k] = v;
                apy[ch][k] = y;
                m = std::max (m, std::abs (y));
            }
            x = std::max (x, m);
        }
        // its maximum over the window
        while (qt != qh && qv[(std::size_t) ((qt - 1) & (cap - 1))] <= x)
            --qt;
        qv[(std::size_t) (qt & (cap - 1))] = x;
        qi[(std::size_t) (qt & (cap - 1))] = n0;
        ++qt;
        if (qi[(std::size_t) (qh & (cap - 1))] <= n0 - win)
            ++qh;
        if (qh >= cap) // the same slots (cap is a power of two): the positions stay small
        {
            qh -= cap;
            qt -= cap;
        }
        ++n0;
        if (n0 >= (1 << 30)) // keep the counters small (the queue's indices move with it)
        {
            for (int k = qh; k != qt; ++k)
                qi[(std::size_t) (k & (cap - 1))] -= (1 << 29);
            n0 -= (1 << 29);
        }
        const double peak = qv[(std::size_t) (qh & (cap - 1))];
        // the limiter on the same peak: instant down, one pole up
        // (its target at most 16 = +24 dB: the expansion's boost passes under the ceiling)
        const double lt = peak * renLimitMax > ceiling ? ceiling / peak : renLimitMax;
        lim = std::min (lt, (lim - lt) * lR + lt);
        // the curve gain and its smoother
        double g = 1.0 / (1.0 + peak * invT);
        g = std::min (1.0, g + bend * g * g * (1.0 - g));
        const double co = g < s ? aC : relT[at (q)] * pdrT[at (std::min (s, q))];
        s = (s - g) * co + g;
        q = (q - s) * (s < q ? qF : qR) + s;
        const double G = std::min ((1.0 - a) * s + a, st.limiter ? lim : 1e9);
        // two boxcars (exact running sums in fixed point)
        const auto gi = (std::int64_t) std::llround (std::min (G, 64.0) * renFix);
        sum1 += gi - b1[(std::size_t) p1];
        b1[(std::size_t) p1] = gi;
        if (++p1 == boxA) p1 = 0;
        const auto m1 = (std::int64_t) std::llround ((double) sum1 / boxA);
        sum2 += m1 - b2[(std::size_t) p2];
        b2[(std::size_t) p2] = m1;
        if (++p2 == boxB) p2 = 0;
        const double Gs = (double) sum2 * invB / renFix;
        minG = std::min (minG, Gs);
        maxG = std::max (maxG, Gs);
        // the audio (wet and dry) delayed by the window
        const float xl = dl[(std::size_t) dp], xr = dr[(std::size_t) dp];
        dl[(std::size_t) dp] = l[i];
        dr[(std::size_t) dp] = r[i];
        if (++dp == win) dp = 0;
        wetG = (wetG - wetT) * mC + wetT;
        dryG = (dryG - dryT) * mC + dryT;
        const double w = makeup * Gs * wetG + dryG;
        l[i] = (float) (xl * w);
        r[i] = (float) (xr * w);
    }
    const double redDb = minG < 1.0 ? -gainToDb (minG) : 0.0, boostDb = maxG > 1.0 ? gainToDb (maxG) : 0.0;
    last = (float) redDb;
    change = (float) (boostDb > redDb ? boostDb : -redDb);
}
} // namespace progcomp
} // namespace lynx::vmatch

// round tp172c: the modern console channel strip (Ridge Strip, "Modern" voicing)
namespace lynx::vmatch
{
#include "core/ConsoleStrip2.inc"
} // namespace lynx::vmatch
