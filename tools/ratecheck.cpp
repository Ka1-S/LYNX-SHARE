// ratecheck (round 192f, discussion #577): do LYNX's built-in effects and instruments sound the same at every sample rate?
//
// Every unit plays the same signal (a function of time, sampled at each rate) or the same notes at several rates, with its
// default settings and with every control at both ends of its range. The outputs are brought to 48 kHz and compared:
//   level   the whole output's RMS, dB
//   band    the largest difference of a third-octave band (40 Hz - 16 kHz, bands within 45 dB of the loudest), dB
//   env     the largest difference of the level over time (20 ms, within 45 dB of the loudest), dB
//   lag     how much later the second one is, ms (effects; each unit's own reported latency is taken out)
//   cents   the pitch of the strongest partials (instruments)
//   latms   the reported latency at both rates, ms
// The first pair (96 and 192 kHz) shows how much a unit differs anyway; the pairs above 192 kHz are judged against it.
//
//   ratecheck list
//   ratecheck fx|gen|mix [--only <name>] [--rates 96000,192000,352800,384000] [--configs <n>] [--shard i/n] [--fl <FL Data>]
//             [--seconds <s>] [--default-only] [--signal voice] [--stress | --hash | --levels | --reach] > table.tsv
// --levels: per unit, setting and rate: fine, peak, RMS, then peak and mean of the last half second (instruments' notes end at 2.2 s).
// --hash: no comparison, a line per unit, setting and rate with a hash of the raw output: the null test of two builds.
// --where: also where the largest band and level difference is, and how far under the loudest.
// --signal voice: another input for the effects. The usual one holds an exact A, which a pitch corrector leaves as it is, and is loud
// nearly all the time. This one is sung notes 30 cents flat (A3, then G2) and a tone in eight steps from -60 to +6 dB, for what an
// effect decides by its input's pitch or level. The cents column is then the effects' too: the larger one of both notes.
// --reach: no comparison between rates: how far an effect's output at 96 kHz is from following its input's level (the same input
// 20 dB lower, the output 20 dB up again), with the usual signal and with the voice; below -80 dB the level decides nothing.
// --stress: no comparison, only the renders at the rates above 192 kHz (for a sanitizer build) and their number at the end.
// One line per unit, setting and pair of rates: unit, setting, rate a, rate b, level, band, env, lag, cents, lat a, lat b, note.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "CtlAudit.h"
#include "FxAudit.h"
#include "WavReader.h"
#include "core/FlpImport.h"
#if __has_include("core/InnerRate.h") // (the null test builds this file in the base tree too)
 #include "core/InnerRate.h"
#endif
#include "core/MetronomeVoice.h"
#include "core/NativeEngines.h"
#include "core/RackRenderer.h"
#include "core/TimeStretch.h"

namespace fs = std::filesystem;
using namespace lynx;

namespace
{
constexpr double common = 48000.0;
double seconds = 3.0;

struct Sound
{
    std::vector<float> l, r; // at 48 kHz
    double latencyMs = 0.0, cpuMs = 0.0;
    bool finite = true, made = false;
    int latency = 0;
    std::uint64_t hash = 0; // of every output sample's bits
    double peak = 0.0, rms = 0.0, endPeak = 0.0, endMean = 0.0; // --levels: the whole render, and its last half second
};

// ---- the test signal, a function of time (nothing above 16 kHz)
double sincPulse (double t) // a click band-limited to 16 kHz
{
    const double x = 2.0 * 16000.0 * t, w = std::abs (t) < 0.002 ? 0.5 + 0.5 * std::cos (M_PI * t / 0.002) : 0.0;
    return w * (std::abs (x) < 1e-9 ? 1.0 : std::sin (M_PI * x) / (M_PI * x));
}

double fade (double t, double from, double to, double ramp = 0.01)
{
    if (t <= from || t >= to)
        return 0.0;
    const double a = std::min ({ 1.0, (t - from) / ramp, (to - t) / ramp });
    return 0.5 - 0.5 * std::cos (M_PI * a);
}

bool voiceSignal = false; // --signal voice
double inputGain = 1.0;   // --reach

// a sung note: harmonics up to 8 kHz with one formant
double sung (double t, double hz)
{
    double v = 0.0;
    for (int k = 1; k * hz < 8000.0; ++k)
    {
        const double away = (k * hz - 700.0) / 350.0;
        v += 0.12 / k * (1.0 + 5.0 * std::exp (-away * away)) * std::sin (2.0 * M_PI * k * hz * t);
    }
    return v;
}

double voice (double t, bool right)
{
    static const double flat = std::exp2 (-30.0 / 1200.0), a3 = 220.0 * flat, g2 = 440.0 * std::exp2 (-26.0 / 12.0) * flat;
    double v = 0.0;
    if (const double g = fade (t, 0.05, 1.0); g > 0.0)
        v += g * sung (t, a3);
    if (const double g = fade (t, 1.05, 1.7); g > 0.0)
        v += g * sung (t, g2);
    static constexpr double steps[] { -60.0, -45.0, -30.0, -20.0, -12.0, -6.0, 0.0, 6.0 };
    for (int k = 0; k < 8; ++k)
        if (const double g = fade (t, 1.75 + 0.15 * k, 1.9 + 0.15 * k); g > 0.0)
            v += g * std::pow (10.0, steps[k] / 20.0) * (0.6 * std::sin (2.0 * M_PI * 330.0 * t) + 0.25 * std::sin (2.0 * M_PI * 1320.0 * t) + 0.15 * std::sin (2.0 * M_PI * 5280.0 * t));
    return right ? 0.85 * v : v;
}

double programme (double t, bool right, double pitch = 1.0) // pitch: its frequencies times this, its times unchanged
{
    if (voiceSignal)
        return voice (t, right);
    double v = 0.8 * sincPulse (t - 0.02) + 0.5 * sincPulse (t - 2.2);
    if (const double g = fade (t, 0.1, 0.9); g > 0.0)
    {
        const double f = right ? 110.3 : 110.0;
        double s = 0.0;
        for (int k = 1; k * f < 12000.0; ++k)
            s += std::sin (2.0 * M_PI * k * f * pitch * t + (right ? 0.3 : 0.0) * k) / k;
        v += 0.2 * g * s;
    }
    if (const double g = fade (t, 1.0, 1.2); g > 0.0)
        v += 0.5 * g * std::sin (2.0 * M_PI * 1000.0 * pitch * t);
    if (const double g = fade (t, 1.4, 1.8); g > 0.0)
    {
        const double u = t - 1.4, k = std::log (15000.0 / 40.0) / 0.4;
        v += 0.35 * g * std::sin (2.0 * M_PI * 40.0 * pitch * (std::exp (k * u) - 1.0) / k);
    }
    return v;
}

struct Input
{
    std::vector<float> l, r;
};

const Input& input (double rate)
{
    static std::map<std::tuple<int, bool, double>, Input> made;
    auto& in = made[{ (int) rate, voiceSignal, inputGain }];
    if (in.l.empty())
    {
        const auto n = (std::size_t) (seconds * rate);
        in.l.resize (n), in.r.resize (n);
        for (std::size_t i = 0; i < n; ++i)
            in.l[i] = (float) (inputGain * programme ((double) i / rate, false)), in.r[i] = (float) (inputGain * programme ((double) i / rate, true));
    }
    return in;
}

// ---- to 48 kHz: a windowed sinc (0.1 dB down at 18 kHz, silent from 24 kHz on), at output times shifted by `shift` seconds
std::vector<float> toCommon (const std::vector<float>& in, double rate, double shift)
{
    const double fc = 21000.0, half = 40.0 / fc; // seconds each side
    const auto n = (std::size_t) (seconds * common);
    std::vector<float> out (n);
    constexpr int fine = 4096;
    static std::vector<double> kernel = [] {
        std::vector<double> k (80 * fine + 2, 0.0); // x = 2 fc t, from 0 to 80
        for (std::size_t i = 0; i < k.size(); ++i)
        {
            const double x = (double) i / fine, w = x < 80.0 ? 0.42 + 0.5 * std::cos (M_PI * x / 80.0) + 0.08 * std::cos (2.0 * M_PI * x / 80.0) : 0.0;
            k[i] = w * (i == 0 ? 1.0 : std::sin (M_PI * x) / (M_PI * x));
        }
        return k;
    }();
    const double gain = 2.0 * fc / rate;
    for (std::size_t k = 0; k < n; ++k)
    {
        const double t = (double) k / common + shift;
        const auto a = std::max<long long> (0, (long long) std::ceil ((t - half) * rate));
        const auto b = std::min<long long> ((long long) in.size() - 1, (long long) std::floor ((t + half) * rate));
        double s = 0.0;
        for (auto i = a; i <= b; ++i)
        {
            const double x = std::abs (2.0 * fc * ((double) i / rate - t)) * fine;
            const auto j = (std::size_t) x;
            if (j + 1 < kernel.size())
                s += in[(std::size_t) i] * (kernel[j] + (x - (double) j) * (kernel[j + 1] - kernel[j]));
        }
        out[k] = (float) (s * gain);
    }
    return out;
}

// ---- measures
using Cx = std::complex<double>;
void fft (std::vector<Cx>& a, bool back = false)
{
    const auto n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        auto bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        std::vector<Cx> w (len / 2);
        for (std::size_t k = 0; k < len / 2; ++k)
            w[k] = std::polar (1.0, (back ? 2.0 : -2.0) * M_PI * (double) k / (double) len);
        for (std::size_t i = 0; i < n; i += len)
            for (std::size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w[k];
                a[i + k] = u + v, a[i + k + len / 2] = u - v;
            }
    }
    if (back)
        for (auto& v : a)
            v /= (double) n;
}

struct Measured
{
    std::vector<Cx> spectrumL, spectrumR;
    std::vector<double> bands, env;
    double rms = 0.0;
    std::vector<double> peaks; // the strongest partials of the held note, Hz
    std::vector<double> low;   // --signal voice: those of the second note
};

Measured measure (const Sound& s, bool pitch)
{
    Measured m;
    std::size_t n = 1;
    while (n < s.l.size() * 2)
        n <<= 1;
    m.spectrumL.assign (n, {}), m.spectrumR.assign (n, {});
    double e = 0.0;
    for (std::size_t i = 0; i < s.l.size(); ++i)
    {
        m.spectrumL[i] = s.l[i], m.spectrumR[i] = s.r[i];
        e += (double) s.l[i] * s.l[i] + (double) s.r[i] * s.r[i];
    }
    m.rms = std::sqrt (e / (2.0 * (double) std::max<std::size_t> (1, s.l.size())));
    fft (m.spectrumL), fft (m.spectrumR);
    for (double f = 40.0; f < 16000.0; f *= std::pow (2.0, 1.0 / 3.0))
    {
        double b = 0.0;
        for (auto k = (std::size_t) (f / 1.1225 / common * (double) n); k < (std::size_t) (f * 1.1225 / common * (double) n); ++k)
            b += std::norm (m.spectrumL[k]) + std::norm (m.spectrumR[k]);
        m.bands.push_back (b);
    }
    const std::size_t hop = 480, win = 960;
    for (std::size_t at = 0; at + win <= s.l.size(); at += hop)
    {
        double b = 0.0;
        for (std::size_t i = at; i < at + win; ++i)
            b += (double) s.l[i] * s.l[i] + (double) s.r[i] * s.r[i];
        m.env.push_back (b / win);
    }
    auto partials = [&s] (std::size_t from, std::size_t used) {
        std::vector<double> peaks;
        const std::size_t len = 32768;
        std::vector<Cx> a (len);
        for (std::size_t i = 0; i < used; ++i)
            a[i] = (double) (s.l[from + i] + s.r[from + i]) * (0.5 - 0.5 * std::cos (2.0 * M_PI * (double) i / (double) used));
        fft (a);
        std::vector<std::pair<double, double>> found;
        for (std::size_t k = 20; k + 1 < len / 3; ++k)
        {
            const double x = std::abs (a[k - 1]), y = std::abs (a[k]), z = std::abs (a[k + 1]);
            if (y > x && y >= z && y > 1e-6)
            {
                const double lx = std::log (x + 1e-20), ly = std::log (y), lz = std::log (z + 1e-20), d = lx - 2.0 * ly + lz;
                found.push_back ({ y, ((double) k + (d != 0.0 ? 0.5 * (lx - lz) / d : 0.0)) * common / (double) len });
            }
        }
        std::sort (found.begin(), found.end(), [] (const auto& p, const auto& q) { return p.first > q.first; });
        for (std::size_t i = 0; i < std::min<std::size_t> (6, found.size()); ++i)
            peaks.push_back (found[i].second);
        return peaks;
    };
    if (pitch && s.l.size() > 48000)
        m.peaks = partials (9600, 32768);
    if (pitch && voiceSignal && s.l.size() > 82000)
        m.low = partials (57600, 23040);
    return m;
}

double db (double power) { return 10.0 * std::log10 (std::max (power, 1e-30)); }

// the largest difference; `where`: which one it is, and how far under the loudest both are there (dB)
double largest (const std::vector<double>& a, const std::vector<double>& b, std::string* where = nullptr, bool band = false)
{
    double top = 0.0, d = 0.0;
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i)
        top = std::max ({ top, a[i], b[i] });
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i)
        if (std::max (a[i], b[i]) > top * std::pow (10.0, -4.5))
            if (const double v = db (std::max (b[i], top * 1e-7)) - db (std::max (a[i], top * 1e-7)); std::abs (v) > std::abs (d))
            {
                d = v;
                if (where != nullptr)
                {
                    char text[80];
                    if (band)
                        std::snprintf (text, sizeof text, "%.0f Hz (%.0f / %.0f)", 40.0 * std::pow (2.0, (double) i / 3.0), db (a[i]) - db (top), db (b[i]) - db (top));
                    else
                        std::snprintf (text, sizeof text, "%.2f s (%.0f / %.0f)", (double) i * 0.01, db (a[i]) - db (top), db (b[i]) - db (top));
                    *where = text;
                }
            }
    return d;
}

// how much later b is, ms (the strongest point of the cross-correlation)
double lagMs (const Measured& a, const Measured& b)
{
    std::vector<Cx> c (a.spectrumL.size());
    for (std::size_t i = 0; i < c.size(); ++i)
        c[i] = b.spectrumL[i] * std::conj (a.spectrumL[i]) + b.spectrumR[i] * std::conj (a.spectrumR[i]);
    fft (c, true);
    std::size_t best = 0;
    for (std::size_t i = 0; i < c.size(); ++i)
        if (c[i].real() > c[best].real())
            best = i;
    const double x = c[(best + c.size() - 1) % c.size()].real(), y = c[best].real(), z = c[(best + 1) % c.size()].real(), d = x - 2.0 * y + z;
    const double at = (best > c.size() / 2 ? (double) best - (double) c.size() : (double) best) + (d != 0.0 ? 0.5 * (x - z) / d : 0.0);
    return at / common * 1000.0;
}

double cents (const std::vector<double>& a, const std::vector<double>& b)
{
    std::vector<double> all;
    for (const double f : a)
    {
        double best = 1e9;
        for (const double g : b)
            if (const double c = 1200.0 * std::log2 (g / f); std::abs (c) < std::abs (best))
                best = c;
        if (best < 1e8)
            all.push_back (best);
    }
    if (all.empty())
        return 0.0;
    std::sort (all.begin(), all.end(), [] (double p, double q) { return std::abs (p) < std::abs (q); });
    return all[all.size() / 2];
}
double cents (const Measured& a, const Measured& b)
{
    const double high = cents (a.peaks, b.peaks), low = cents (a.low, b.low);
    return std::abs (low) > std::abs (high) ? low : high;
}

// ---- the renders
int stressed = 0; // (--stress: the renders that made a sound)
bool stress = false, hashes = false, places = false, levels = false, reach = false;
int blockFor (double rate) { return std::clamp ((int) std::lround (512.0 * rate / 96000.0), 64, 2048); }
double msNow() { return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

Sound finish (std::vector<float>& l, std::vector<float>& r, double rate, int latency, double began, bool compare)
{
    Sound s;
    s.made = true;
    s.cpuMs = msNow() - began;
    s.latencyMs = latency * 1000.0 / rate;
    s.latency = latency;
    if (levels)
    {
        const auto end = l.size() - std::min (l.size(), (std::size_t) (0.5 * rate));
        double sum = 0.0, mean = 0.0;
        for (std::size_t i = 0; i < l.size(); ++i)
        {
            const double x = l[i], y = r[i], top = std::max (std::abs (x), std::abs (y));
            s.finite = s.finite && std::isfinite (x) && std::isfinite (y);
            s.peak = std::max (s.peak, top);
            sum += x * x + y * y;
            if (i >= end)
                s.endPeak = std::max (s.endPeak, top), mean += 0.5 * (x + y);
        }
        s.rms = std::sqrt (sum / (2.0 * (double) std::max<std::size_t> (1, l.size())));
        s.endMean = mean / (double) std::max<std::size_t> (1, l.size() - end);
        return s;
    }
    if (hashes)
    {
        s.hash = 14695981039346656037ull;
        for (const auto* side : { &l, &r })
            for (const auto v : *side)
            {
                std::uint32_t bits = 0;
                std::memcpy (&bits, &v, 4);
                s.hash = (s.hash ^ bits) * 1099511628211ull;
            }
        return s;
    }
    for (std::size_t i = 0; i < l.size(); ++i)
        if (! std::isfinite (l[i]) || ! std::isfinite (r[i]))
        {
            s.finite = false;
            return s;
        }
    if (compare)
        s.l = toCommon (l, rate, latency / rate), s.r = toCommon (r, rate, latency / rate);
    return s;
}

Sound renderEffect (const EffectSlot& asked, double rate, bool compare)
{
    auto slot = asked;
#if __has_include("core/InnerRate.h")
    auto fx = innerrate::around (makeEffect (slot), innerrate::halvings (slot, rate));
#else
    auto fx = makeEffect (slot);
#endif
    if (fx == nullptr)
        return {};
    const auto began = msNow();
    fx->prepare (rate);
    const auto& in = input (rate);
    auto l = in.l, r = in.r;
    const int n = (int) l.size(), block = blockFor (rate);
    std::vector<float> spare (2048 * 6);
    std::array<NoteMask, 1024> held;
    held.fill ({ 1ull << 60, (1ull << (64 - 64)) | (1ull << (67 - 64)) | (1ull << (71 - 64)) });
    const double ticks = 2.0 * ppq / rate; // 120 BPM
    for (int at = 0; at < n; at += block)
    {
        const int len = std::min (block, n - at);
        std::fill (spare.begin(), spare.end(), 0.0f);
        fx->setSendOutput (spare.data(), spare.data() + 2048);
        fx->setExtraOutput (0, spare.data() + 4096, spare.data() + 6144);
        fx->setExtraOutput (1, spare.data() + 8192, spare.data() + 10240);
        fx->setSongPosition (at * ticks);
        fx->setPlaying (true);
        fx->setHeldNotes (held.data(), (int) held.size());
        if (slot.kind == EffectKind::pitchCorrect)
            for (const auto key : { 60, 64, 67, 71 })
                fx->midiNote (key, 100, 0);
        fx->setSidechain (in.r.data() + at, in.l.data() + at);
        fx->setSidechain2 (in.l.data() + at, in.r.data() + at);
        // (--stress: the tempo moves too, every tenth of a second)
        fx->process (l.data() + at, r.data() + at, len, slot.params, stress ? 60.0 + 25.0 * ((int) (at / rate * 10.0) % 5) : 120.0);
    }
    return finish (l, r, rate, fx->latencySamples(), began, compare);
}

ctlaudit::Samples sampleReader;

Sound renderInstrument (const ChannelDef& channel, double rate, bool compare)
{
    ctlaudit::Pattern p = ctlaudit::patternFor (channel.instrument);
    p.rate = rate;
    const auto began = msNow();
    ctlaudit::Player player (channel, p, sampleReader);
    auto* in = player.inst();
    if (in == nullptr)
        return {};
    const auto n = (std::size_t) (seconds * rate);
    std::vector<float> l (n, 0.0f), r (n, 0.0f);
    const bool drums = p.keys.size() != 4;
    struct Event { double at; int key; bool on; };
    std::vector<Event> events;
    if (drums)
        for (std::size_t i = 0; i < 8; ++i)
            events.push_back ({ 0.02 + 0.3 * (double) i, p.keys[i % p.keys.size()], true }), events.push_back ({ 0.12 + 0.3 * (double) i, p.keys[i % p.keys.size()], false });
    else
        events = { { 0.02, 57, true }, { 1.1, 57, false }, { 1.3, 72, true }, { 1.6, 72, false }, { 1.7, 40, true }, { 2.2, 40, false } };
    std::size_t next = 0;
    const int block = blockFor (rate);
    for (std::size_t at = 0; at < n;)
    {
        while (next < events.size() && (double) at >= std::floor (events[next].at * rate))
        {
            if (events[next].on)
                in->noteOn (events[next].key, 0.8f);
            else
                in->noteOff (events[next].key);
            ++next;
        }
        auto len = std::min<std::size_t> ((std::size_t) block, n - at);
        if (next < events.size())
            len = std::min (len, (std::size_t) std::floor (events[next].at * rate) - at);
        in->render (l.data() + at, r.data() + at, (int) len, 1.0f, 1.0f);
        at += len;
    }
    return finish (l, r, rate, in->latencySamples(), began, compare);
}

// ---- the mixer path: a song through RackRenderer (tracks, EQ, sends, latency compensation, clips, stretch, automation)
struct MixCase
{
    std::string name;
    Song song;
    double fileRate = 48000.0; // the audio clip's file
    bool click = false;        // the metronome alone, at 120 BPM
};

Sound renderMix (const MixCase& m, double rate, bool compare)
{
    const auto began = msNow();
    const RackState::SampleProvider provider = [&m] (const std::string&) {
        static std::map<int, std::shared_ptr<const SampleData>> made;
        auto& s = made[(int) m.fileRate];
        if (s == nullptr)
        {
            auto d = std::make_shared<SampleData>();
            const auto& in = input (m.fileRate);
            d->left = in.l, d->right = in.r, d->sampleRate = m.fileRate;
            s = d;
        }
        return s;
    };
    RackState::Factories factories;
    factories.samples = provider;
    factories.stretchedSamples = [&provider] (const std::string& path, double ratio, StretchMethod method, double semitones, const StretchMap&, const StretchOptions& options) -> std::shared_ptr<const SampleData> {
        return timeStretch (*provider (path), ratio, method, semitones, options); // (as the app's, without its cache)
    };
    auto rack = RackState::build (m.song, nullptr, rate, factories);
    auto renderer = std::make_unique<RackRenderer>();
    renderer->prepare (rate, 2048);
    auto live = std::make_unique<LiveEventQueue>();
    const auto n = (std::size_t) (seconds * rate);
    const int block = blockFor (rate);
    std::vector<float> l (n + (std::size_t) block), r (n + (std::size_t) block), clickL ((std::size_t) block), clickR ((std::size_t) block);
    const auto tps = ticksPerSample (m.song.bpm, rate);
    const auto tick = metronome::fallbackSound (metronome::defaultSound);
    metronome::Voice voice;
    voice.setOutputRate (rate);
    long long beat = 0;
    for (std::size_t at = 0; at < n; at += (std::size_t) block)
    {
        if (m.click)
        {
            for (int i = 0; i < block; ++i)
            {
                if ((double) (at + (std::size_t) i) >= (double) beat * 0.5 * rate)
                    voice.trigger (&tick, beat++ % 4 == 0);
                clickL[(std::size_t) i] = clickR[(std::size_t) i] = 0.0f;
                voice.next (1.0f, clickL[(std::size_t) i], clickR[(std::size_t) i]);
            }
            renderer->setMetronomeInput (clickL.data(), clickR.data(), 0);
        }
        renderer->process (rack.get(), true, (double) at * tps, block, l.data() + at, r.data() + at, live.get(), nullptr);
    }
    l.resize (n), r.resize (n);
    // (no latency is taken out: every path of the song is compensated to the same one, which has to be the same time at each rate)
    return finish (l, r, rate, 0, began, compare);
}

std::vector<MixCase> mixCases()
{
    MixCase base;
    auto& s = base.song;
    s.bpm = 120.0;
    s.mode = PlayMode::song;
    s.mixer = Song::defaultMixer (4);
    ChannelDef c;
    c.instrument = InstrumentKind::audioClip;
    c.samplePath = "a.wav";
    c.volume = audioClipUnityVolume;
    c.sampler.declickMode = audioClipDeclickMode;
    c.mixerTrack = 1;
    s.channels = { c };
    s.patterns.emplace_back();
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 0;
    clip.length = ppq * 6;
    s.playlist = { clip };

    std::vector<MixCase> all;
    auto add = [&] (const std::string& name, auto change) { auto m = base; m.name = name; change (m); all.push_back (m); };
    auto put = [] (Song& song, int track, EffectKind kind) { auto e = song.mixer[(std::size_t) track].effects; std::vector<EffectSlot> v (e.begin(), e.end()); v.push_back (makeEffectSlot (kind)); song.mixer[(std::size_t) track].effects = v; };
    add ("audio clip, 48 kHz file", [] (MixCase&) {});
    add ("audio clip, 44.1 kHz file", [] (MixCase& m) { m.fileRate = 44100.0; });
    add ("audio clip, 192 kHz file", [] (MixCase& m) { m.fileRate = 192000.0; });
    add ("audio clip, 352.8 kHz file", [] (MixCase& m) { m.fileRate = 352800.0; });
    add ("audio clip, 384 kHz file", [] (MixCase& m) { m.fileRate = 384000.0; });
    add ("clip fades and pan", [] (MixCase& m) { auto& k = m.song.playlist[0]; k.fadeIn = ppq, k.fadeOut = ppq * 2, k.length = ppq * 5, k.pan = -0.4f; });
    add ("clip reversed", [] (MixCase& m) { m.song.playlist[0].reversed = true; });
    add ("clip +3 semitones", [] (MixCase& m) { m.song.playlist[0].pitch = 3.0f; });
    add ("clip reversed, +3 semitones", [] (MixCase& m) { auto& k = m.song.playlist[0]; k.pitch = 3.0f, k.reversed = true; });
    add ("stretch x1.3, resampled", [] (MixCase& m) { m.song.channels[0].sampler.stretchBeats = 7.8f; });
    for (int method = 0; method < stretchMethodCount; ++method)
        add ("stretch x1.3, +5 semitones, method " + std::to_string (method), [method] (MixCase& m) { auto& p = m.song.channels[0].sampler; p.stretchBeats = 7.8f, p.keepPitch = true, p.stretchMethod = (StretchMethod) method, p.stretchPitch = 5.0f; });
    add ("track EQ, three bands", [] (MixCase& m) { m.song.mixer[1].eq.gainDb = { 9.0f, -9.0f, 9.0f }; });
    add ("track EQ, 16 kHz shelf", [] (MixCase& m) { m.song.mixer[1].eq.gainDb = { 0.0f, 12.0f, 12.0f }; m.song.mixer[1].eq.hz = { 40.0f, 12000.0f, 16000.0f }; });
    add ("fader, pan, separation", [] (MixCase& m) { auto& t = m.song.mixer[1]; t.volume = 0.5f, t.pan = 0.3f, t.stereo = 0.5f; });
    add ("send, two paths to Master", [] (MixCase& m) { m.song.mixer[1].sends = { { 2, 0.7f, false } }; });
    // two paths, one through the Limiter (its look-ahead delays it): added, then subtracted. The first has to sound, the
    // second to be silent, which it only is when the other path is delayed by exactly the same
    for (const bool inverted : { false, true })
        add (std::string ("latency compensation: a path through the Limiter ") + (inverted ? "minus" : "plus") + " a dry one", [put, inverted] (MixCase& m) {
            m.song.mixer[1].sends = { { 2, 0.25f, false }, { 3, 0.25f, false } };
            m.song.mixer[1].toMaster = false;
            put (m.song, 2, EffectKind::limiter);
            m.song.mixer[3].invertPhase = inverted;
        });
    add ("volume automation", [] (MixCase& m) {
        Automation a;
        a.target.kind = AutomationTargetKind::mixerVolume;
        a.target.index = 1;
        AutomationPoint p, q;
        p.tick = 0, p.value = 0.1f, q.tick = ppq * 6, q.value = 0.9f;
        a.points = { p, q };
        m.song.automations = { a };
        Clip k;
        k.kind = ClipKind::automation, k.automation = 0, k.track = 1, k.length = ppq * 6;
        m.song.playlist.push_back (k);
    });
    auto notes = [] (MixCase& m) {
        auto& ch = m.song.channels[0];
        ch.instrument = InstrumentKind::sampler;
        for (int i = 0; i < 4; ++i)
        {
            Note note;
            note.channel = 0, note.start = i * ppq, note.length = ppq * 3 / 4, note.key = 48 + 7 * i, note.velocity = 0.8f;
            m.song.patterns[0].notes.push_back (note);
        }
        auto& k = m.song.playlist[0];
        k.kind = ClipKind::pattern, k.pattern = 0;
    };
    add ("sampler notes at four pitches", notes);
    add ("sampler notes, 384 kHz file", [notes] (MixCase& m) { notes (m); m.fileRate = 384000.0; });
    add ("metronome", [] (MixCase& m) { m.click = true; m.song.playlist.clear(); });
    return all;
}

// ---- the table
std::vector<double> rates { 96000.0, 192000.0, 352800.0, 384000.0 };
bool defaultOnly = false;
int maxConfigs = 0;

std::string clean (std::string s)
{
    for (auto& c : s)
        if (c == '\t' || c == '\n')
            c = ' ';
    return s;
}

template <typename Def, typename Render>
void compareAll (const std::string& unit, const std::string& setting, const Def& def, const Render& render, bool pitch)
{
    if (stress)
    {
        for (const double rate : rates)
            if (rate > 192000.0)
            {
                const auto s = render (def, rate, false);
                stressed += s.made ? 1 : 0;
                if (s.made && ! s.finite)
                    std::printf ("%s\t%s\t%.0f\tNONFINITE\n", unit.c_str(), setting.c_str(), rate);
            }
        std::fflush (stdout);
        return;
    }
    if (levels)
    {
        for (const double rate : rates)
        {
            const auto s = render (def, rate, false);
            std::printf ("%s\t%s\t%.0f\t%d\t%.6f\t%.6f\t%.6f\t%.6f\n", unit.c_str(), setting.c_str(), rate, (int) (s.made && s.finite), s.peak, s.rms, s.endPeak, s.endMean);
        }
        std::fflush (stdout);
        return;
    }
    if (hashes)
    {
        for (const double rate : rates)
        {
            const auto s = render (def, rate, false);
            std::printf ("%s\t%s\t%.0f\t%d\t%d\t%016llx\n", unit.c_str(), setting.c_str(), rate, (int) s.made, s.latency, (unsigned long long) s.hash);
        }
        std::fflush (stdout);
        return;
    }
    if (reach)
    {
        const bool asked = voiceSignal;
        std::printf ("%s\t%s", unit.c_str(), setting.c_str());
        for (const bool sungOne : { false, true })
        {
            voiceSignal = sungOne;
            const auto full = render (def, 96000.0, true);
            inputGain = 0.1;
            const auto less = render (def, 96000.0, true);
            inputGain = 1.0;
            double sum = 0.0, apart = 0.0;
            for (std::size_t i = 0; i < std::min (full.l.size(), less.l.size()); ++i)
                for (const auto side : { &Sound::l, &Sound::r })
                {
                    const double a = (full.*side)[i], b = 10.0 * (less.*side)[i];
                    sum += a * a, apart += (a - b) * (a - b);
                }
            std::printf ("\t%.1f", ! full.finite || ! less.finite ? 999.0 : sum < 1e-9 ? -999.0 : 10.0 * std::log10 (std::max (1e-20, apart / sum)));
        }
        voiceSignal = asked;
        std::printf ("\n");
        std::fflush (stdout);
        return;
    }
    std::map<double, Sound> sounds;
    std::map<double, Measured> measured;
    for (const double rate : rates)
    {
        sounds[rate] = render (def, rate, true);
        if (sounds[rate].made && sounds[rate].finite)
            measured[rate] = measure (sounds[rate], pitch);
    }
    auto pair = [&] (double a, double b) {
        const auto &x = sounds[a], &y = sounds[b];
        std::printf ("%s\t%s\t%.0f\t%.0f\t", unit.c_str(), setting.c_str(), a, b);
        if (! x.made || ! y.made || ! x.finite || ! y.finite)
        {
            std::printf ("0\t0\t0\t0\t0\t0\t0\t0\t0\t%s\n", ! x.made || ! y.made ? "not made" : ! x.finite && ! y.finite ? "not finite at both" : ! y.finite ? "NOT FINITE" : "not finite at the lower rate");
            return;
        }
        const auto &m = measured[a], &o = measured[b];
        const bool quietA = m.rms < 1e-5, quietB = o.rms < 1e-5;
        if (quietA && quietB)
        {
            std::printf ("0\t0\t0\t0\t0\t%.3f\t%.3f\t%.0f\t%.0f\tsilent\n", x.latencyMs, y.latencyMs, x.cpuMs, y.cpuMs);
            return;
        }
        std::string at, when;
        if (places)
            largest (m.bands, o.bands, &at, true), largest (m.env, o.env, &when);
        std::printf ("%.2f\t%.2f\t%.2f\t%.3f\t%.1f\t%.3f\t%.3f\t%.0f\t%.0f\t%s%s\n", 20.0 * std::log10 (std::max (o.rms, 1e-9) / std::max (m.rms, 1e-9)), largest (m.bands, o.bands), largest (m.env, o.env),
                     pitch ? 0.0 : lagMs (m, o), pitch ? cents (m, o) : 0.0, x.latencyMs, y.latencyMs, x.cpuMs, y.cpuMs, quietA ? "silent at the lower rate" : quietB ? "SILENT" : "", places ? ("band " + at + ", env " + when).c_str() : "");
    };
    const double base = rates.size() > 1 ? rates[1] : rates[0];
    pair (rates[0], base);
    for (std::size_t i = 2; i < rates.size(); ++i)
        pair (base, rates[i]);
    std::fflush (stdout);
}

natives::FlAccess flAccess (const std::string& data)
{
    auto local = [] (std::string p) {
        std::replace (p.begin(), p.end(), '\\', '/');
        return existingPathIgnoringCase (p);
    };
    auto read = [local] (const std::string& p) {
        std::ifstream f (local (p), std::ios::binary);
        return std::vector<std::uint8_t> { std::istreambuf_iterator<char> (f), {} };
    };
    natives::FlAccess fl;
    if (data.empty())
        return fl;
    fl.roots.data = fs::path (data).string();
    fl.roots.factoryData = fs::path (data).parent_path().string();
    fl.fileExists = [local] (const std::string& p) { return fs::is_regular_file (local (p)); };
    fl.readFile = read;
    fl.listPresets = [local] (const std::string& folder) {
        std::vector<std::string> out;
        std::error_code ec;
        for (const auto& e : fs::recursive_directory_iterator (local (folder), ec))
            if (e.is_regular_file())
                out.push_back (e.path().string());
        std::sort (out.begin(), out.end());
        return out;
    };
    fl.saveEmbedded = [] (const std::vector<std::uint8_t>& wav, const std::string& name) {
        const auto path = (fs::temp_directory_path() / ("lynx-ratecheck-" + std::to_string (wav.size()) + "-" + std::to_string (name.size()) + ".wav")).string();
        std::ofstream (path, std::ios::binary).write ((const char*) wav.data(), (std::streamsize) wav.size());
        return path;
    };
    return fl;
}

bool takes (std::size_t i, std::size_t all) // --configs: evenly over a unit's settings
{
    return maxConfigs <= 0 || all <= (std::size_t) maxConfigs || i * (std::size_t) maxConfigs / all != (i + 1) * (std::size_t) maxConfigs / all;
}
} // namespace

int main (int argc, char** argv)
{
    std::string what = argc > 1 ? argv[1] : "", only, flData;
    int shard = 1, shards = 1;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--only") only = next();
        else if (a == "--fl") flData = next();
        else if (a == "--configs") maxConfigs = std::atoi (next().c_str());
        else if (a == "--seconds") seconds = std::clamp (std::atof (next().c_str()), 0.5, 30.0);
        else if (a == "--default-only") defaultOnly = true;
        else if (a == "--stress") stress = true;
        else if (a == "--hash") hashes = true;
        else if (a == "--levels") levels = true;
        else if (a == "--where") places = true;
        else if (a == "--reach") reach = true;
        else if (a == "--signal") voiceSignal = next() == "voice";
        else if (a == "--shard") std::sscanf (next().c_str(), "%d/%d", &shard, &shards);
        else if (a == "--rates")
        {
            rates.clear();
            std::stringstream s (next());
            for (std::string v; std::getline (s, v, ',');)
                rates.push_back (std::atof (v.c_str()));
        }
        else what.clear();
    }
    if (what == "list") // every unit: "fx<tab>name" or "gen<tab>name"
    {
        for (int k = 0; k <= (int) lastEffectKind; ++k)
            if ((EffectKind) k != EffectKind::plugin)
                std::printf ("fx\t%s\n", clean (effectInfo ((EffectKind) k).name).c_str());
        for (const auto& e : natives::instrumentEngines())
            std::printf ("gen\t%s\n", clean (e.name).c_str());
        return 0;
    }
    if ((what != "fx" && what != "gen" && what != "mix") || rates.size() < 2 || shard < 1 || shard > shards)
    {
        std::printf ("ratecheck fx|gen|mix [--only <name>] [--rates a,b,..] [--configs n] [--shard i/n] [--fl <FL Data>] [--seconds s] [--default-only] [--signal voice] [--stress | --hash | --levels | --reach]\n");
        return 2;
    }
    const auto fl = flAccess (flData);
    ctlaudit::flAccess = flData.empty() ? nullptr : &fl;
    sampleReader = [] (const std::string& path) -> std::shared_ptr<const SampleData> {
        auto p = path;
        std::replace (p.begin(), p.end(), '\\', '/');
        return tools::readWav (existingPathIgnoringCase (p));
    };
    std::printf ("#unit\tsetting\ta\tb\tlevel\tband\tenv\tlag\tcents\tlata\tlatb\tcpua\tcpub\tnote\n");
    int count = 0;
    if (what == "mix")
    {
        for (const auto& m : mixCases())
            if (only.empty() || only == m.name)
            {
                std::fprintf (stderr, "%s\n", m.name.c_str());
                compareAll ("mixer", m.name, m, renderMix, false);
                // a clip backwards and / or transposed: every rate against the exact result (the signal computed that way)
                if (m.name.rfind ("clip reversed", 0) == 0 || m.name.rfind ("clip +3", 0) == 0)
                {
                    const auto asked = rates;
                    rates = { 1.0, 1.0, 44100.0, 48000.0, 96000.0, 192000.0, 352800.0, 384000.0 };
                    compareAll ("mixer, against the exact result", m.name, m, [] (const MixCase& c, double rate, bool compare) {
                        if (rate > 1.0)
                            return renderMix (c, rate, compare);
                        const auto& clip = c.song.playlist[0];
                        Sound ideal;
                        ideal.made = true;
                        const auto n = (std::size_t) (seconds * common);
                        for (std::size_t i = 0; i < n; ++i)
                        {
                            const auto t = clip.reversed ? seconds - (double) (i + 1) / common : (double) i / common;
                            ideal.l.push_back ((float) programme (t, false, std::exp2 (clip.pitch / 12.0)));
                            ideal.r.push_back ((float) programme (t, true, std::exp2 (clip.pitch / 12.0)));
                        }
                        return ideal;
                    }, false);
                    rates = asked;
                }
                // the stretcher works at the FILE's rate: the same sound from files at each rate, played at 96 kHz
                // (88.2 and 176.4 too, as a control for 352.8: a note at a band's edge moves the same way in all three)
                if (m.name.rfind ("stretch", 0) == 0)
                {
                    const auto asked = rates;
                    if (! hashes && ! stress && ! levels)
                        rates.insert (rates.end(), { 88200.0, 176400.0 });
                    compareAll ("mixer, by the file's rate", m.name, m, [] (MixCase c, double rate, bool compare) { c.fileRate = rate; return renderMix (c, 96000.0, compare); }, false);
                    rates = asked;
                }
            }
        return 0;
    }
    if (what == "fx")
    {
        for (int k = 0; k <= (int) lastEffectKind; ++k)
        {
            const auto kind = (EffectKind) k;
            const std::string name = clean (effectInfo (kind).name);
            if (kind == EffectKind::plugin || (! only.empty() && only != name) || count++ % shards != shard - 1)
                continue;
            auto slot = makeEffectSlot (kind);
            if (natives::effectEngine (kind) != nullptr)
                if (const auto made = natives::makeSlot (kind, fl, 120.0))
                    slot = *made;
            std::fprintf (stderr, "%s\n", name.c_str());
            compareAll (name, "default", slot, renderEffect, voiceSignal);
            if (defaultOnly)
                continue;
            const auto controls = fxaudit::controlsOf (slot);
            for (std::size_t c = 0; c < controls.size() * 2; ++c)
                if (takes (c, controls.size() * 2))
                {
                    auto s = slot;
                    fxaudit::setValue (s, controls[c / 2].param, (float) (c % 2));
                    compareAll (name, clean (controls[c / 2].name) + " = " + clean (fxaudit::textOf (s, controls[c / 2].param, (float) (c % 2))), s, renderEffect, voiceSignal);
                }
        }
    }
    else
        for (const auto& e : natives::instrumentEngines())
        {
            const std::string name = clean (e.name);
            if ((! only.empty() && only != name) || count++ % shards != shard - 1)
                continue;
            std::fprintf (stderr, "%s\n", name.c_str());
            const auto channel = natives::makeChannel (e.kind, fl);
            if (! channel)
            {
                std::printf ("%s\tdefault\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0\tneeds FL's files\n", name.c_str());
                continue;
            }
            compareAll (name, "default", *channel, renderInstrument, true);
            if (defaultOnly)
                continue;
            const auto controls = ctlaudit::editorControls (*channel);
            for (std::size_t c = 0; c < controls.size() * 2; ++c)
                if (takes (c, controls.size() * 2))
                {
                    auto d = *channel;
                    const auto& k = controls[c / 2];
                    const float v = c % 2 == 0 ? k.low : k.high;
                    if (! k.set (d, v))
                        continue;
                    char text[32];
                    std::snprintf (text, sizeof text, " = %g", v);
                    compareAll (name, clean (k.name) + text, d, renderInstrument, true);
                }
        }
    if (stress)
        std::printf ("STRESS %d renders\n", stressed); // (none: nothing was tested)
    return 0;
}
