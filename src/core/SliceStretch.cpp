#include "core/SliceStretch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

#include "core/TimeStretch.h"

namespace lynx::slicestretch
{
namespace
{
constexpr double pi = 3.141592653589793;

// a 128-point FFT (radix 2, in place)
void fft128 (std::array<std::complex<double>, 128>& a)
{
    constexpr int n = 128;
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[(std::size_t) i], a[(std::size_t) j]);
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const auto ang = -2.0 * pi / len;
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (int i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0, 0.0);
            for (int k = 0; k < len / 2; ++k)
            {
                const auto u = a[(std::size_t) (i + k)], v = a[(std::size_t) (i + k + len / 2)] * w;
                a[(std::size_t) (i + k)] = u + v;
                a[(std::size_t) (i + k + len / 2)] = u - v;
                w *= wl;
            }
        }
    }
}

float frameAt (const SampleData& s, int channel, std::int64_t i)
{
    const auto* d = channel == 0 || ! s.isStereo() ? s.leftData() : s.rightData();
    return d[i];
}
} // namespace

std::vector<std::int64_t> detectOnsets (const SampleData& sample)
{
    std::vector<std::int64_t> out;
    const auto frames = (std::int64_t) sample.frames();
    const auto rate = sample.sampleRate;
    if (frames < 256 || ! (rate > 0.0))
        return out;
    const auto stereo = sample.isStereo();
    // the analysis copy: normalised to a peak of 1, mono, at 44.1 kHz, high-passed (4 passes; about 30 Hz at −3 dB)
    double peak = 0.0;
    for (std::int64_t i = 0; i < frames; ++i)
    {
        peak = std::max (peak, (double) std::abs (frameAt (sample, 0, i)));
        if (stereo)
            peak = std::max (peak, (double) std::abs (frameAt (sample, 1, i)));
    }
    if (peak <= 0.0)
        return out;
    const auto monoAt = [&] (std::int64_t i) {
        const auto v = stereo ? 0.5 * ((double) frameAt (sample, 0, i) + (double) frameAt (sample, 1, i)) : (double) frameAt (sample, 0, i);
        return v / peak;
    };
    const auto analysisRate = 44100.0;
    const auto n44 = (std::int64_t) std::floor ((double) frames * analysisRate / rate);
    std::vector<double> x ((std::size_t) std::max<std::int64_t> (0, n44) + 128, 0.0);
    for (std::int64_t i = 0; i < n44; ++i)
    {
        const auto t = (double) i * rate / analysisRate;
        const auto k = (std::int64_t) t;
        const auto f = t - (double) k;
        x[(std::size_t) i] = k + 1 < frames ? monoAt (k) * (1.0 - f) + monoAt (k + 1) * f : monoAt (std::min (k, frames - 1));
    }
    {
        const auto r = std::exp (-2.0 * pi * 13.0 / analysisRate); // (one pole at 13 Hz, four times: −3 dB near 30 Hz)
        for (int pass = 0; pass < 4; ++pass)
        {
            double x1 = 0.0, y1 = 0.0;
            for (auto& v : x)
            {
                const auto y = v - x1 + r * y1;
                x1 = v;
                y1 = y;
                v = y;
            }
        }
    }
    // the two bands' values, a 128-point window every 16 samples
    constexpr int hopSize = 16, size = 128;
    std::array<double, size> window {};
    double wsum = 0.0;
    for (int i = 0; i < size; ++i)
        wsum += window[(std::size_t) i] = 0.53836 - 0.46164 * std::cos (2.0 * pi * i / (size - 1));
    const auto hops = (std::int64_t) std::max<std::int64_t> (0, (n44 + hopSize - 1) / hopSize);
    std::vector<double> low ((std::size_t) hops), high ((std::size_t) hops);
    std::array<std::complex<double>, size> buf;
    for (std::int64_t h = 0; h < hops; ++h)
    {
        for (int i = 0; i < size; ++i)
        {
            const auto at = (std::size_t) (h * hopSize + i);
            buf[(std::size_t) i] = { (at < x.size() ? x[at] : 0.0) * window[(std::size_t) i] / wsum, 0.0 };
        }
        fft128 (buf);
        const auto rms = [&buf] (int from, int to) {
            double s = 0.0;
            for (int k = from; k <= to; ++k)
                s += std::norm (buf[(std::size_t) k]);
            return std::sqrt (s / (double) (to - from + 1));
        };
        low[(std::size_t) h] = rms (1, 5);
        high[(std::size_t) h] = rms (6, 63);
    }
    // each band: a peak hold over L hops, instant attack, an exponential release; the onset function its relative rise
    constexpr double hopsPerMs = 2.75625;
    const auto envelopeRise = [&] (const std::vector<double>& v, double releaseMs, double holdMs, double gain, double weight) {
        std::vector<double> d (v.size(), 0.0);
        const auto hold = (std::int64_t) std::lround (hopsPerMs * holdMs);
        const auto decay = std::exp (-1.0 / (hopsPerMs * releaseMs));
        const auto floor = std::pow (10.0, -200.0 / 20.0) / weight;
        double e = 0.0;
        for (std::int64_t h = 0; h < (std::int64_t) v.size(); ++h)
        {
            double m = 0.0;
            for (auto k = std::max<std::int64_t> (0, h - hold + 1); k <= h; ++k)
                m = std::max (m, v[(std::size_t) k]);
            const auto prev = std::max (e, floor);
            e = m >= e ? m : e * decay + m * (1.0 - decay);
            d[(std::size_t) h] = e >= prev ? 5.0 * gain * (e / prev - 1.0) : 0.0;
        }
        return d;
    };
    const auto dl = envelopeRise (low, 15.0, 20.0, 0.9, 1.8);
    const auto dh = envelopeRise (high, 10.0, 15.0, 1.0, 20.345);
    std::vector<double> d ((std::size_t) hops);
    for (std::int64_t h = 0; h < hops; ++h)
        d[(std::size_t) h] = std::max (dl[(std::size_t) h], dh[(std::size_t) h]);
    // picking, then the attack and a zero crossing in the original audio
    const auto ms = [rate] (double v) { return (std::int64_t) std::llround (v * rate * 0.001); };
    const auto zero = 2.0 / 32768.0;
    const auto rmsAt = [&] (std::int64_t i) {
        const auto l = (double) frameAt (sample, 0, i);
        if (! stereo)
            return std::abs (l);
        const auto r = (double) frameAt (sample, 1, i);
        return std::sqrt (0.5 * (l * l + r * r));
    };
    const auto crosses = [&] (int ch, std::int64_t i) {
        const auto v = (double) frameAt (sample, ch, i);
        if (std::abs (v) < zero)
            return true;
        return i > 0 && (v > 0.0) != ((double) frameAt (sample, ch, i - 1) > 0.0);
    };
    const auto lastAllowed = frames - ms (60.0);
    std::int64_t h = 0;
    while (h < hops)
    {
        if (d[(std::size_t) h] < 1.0)
        {
            ++h;
            continue;
        }
        auto coarse = h;
        for (auto k = std::max<std::int64_t> (0, h - 28); k <= h; ++k)
            if (d[(std::size_t) k] > 0.75)
            {
                coarse = k;
                break;
            }
        auto at = std::min (frames - 1, (std::int64_t) std::llround ((double) coarse * hopSize * rate / analysisRate));
        while (at < frames - 1 && rmsAt (at) <= 0.05 * peak)
            ++at;
        // back to a zero crossing within 20 ms: both channels crossing first, else one
        std::int64_t snap = -1;
        for (auto k = at; k >= std::max<std::int64_t> (0, at - ms (20.0)) && snap < 0; --k)
            if (crosses (0, k) && (! stereo || crosses (1, k)))
                snap = k;
        if (snap < 0 && stereo)
            for (auto k = at; k >= std::max<std::int64_t> (0, at - ms (20.0)) && snap < 0; --k)
                if (crosses (0, k) || crosses (1, k))
                    snap = k;
        if (snap >= 0)
            at = snap;
        if (at > lastAllowed)
            break;
        if (out.empty() || at > out.back())
            out.push_back (at);
        // the next search starts 60 ms after this onset (and at least one hop on)
        const auto next = (std::int64_t) std::ceil ((double) (at + ms (60.0)) * analysisRate / rate / hopSize);
        h = std::max (h + 1, next);
    }
    return out;
}

std::vector<std::int64_t> slicesOf (const SampleData& sample)
{
    std::vector<std::int64_t> starts;
    for (const auto m : sample.markerStarts)
        if (m >= 0 && m < (std::int64_t) sample.frames())
            starts.push_back (m);
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
    if (starts.size() >= 2)
        return starts;
    starts = detectOnsets (sample);
    if (starts.empty() && sample.frames() > 0)
        starts.push_back (0); // (no onset: one slice, the whole sample)
    return starts;
}

void declickTail (float* channel, std::int64_t frames, double sampleRate)
{
    if (channel == nullptr || frames <= 0 || ! (sampleRate > 0.0))
        return;
    auto last = frames - 1;
    while (last >= 0 && channel[last] == 0.0f)
        --last;
    if (last < 0)
        return;
    const auto n = std::max<std::int64_t> (1, std::llround (sampleRate * 0.04 * 0.5));
    const auto from = std::max<std::int64_t> (0, last - n + 1);
    const auto count = last - from + 1;
    double lp = 0.0;
    for (std::int64_t i = 0; i < count; ++i)
    {
        const auto a = std::min (1.0, 2.0 / sampleRate * std::pow (22050.0, (double) i / (double) n));
        auto& v = channel[from + i];
        lp += a * ((double) v - lp);
        v = (float) ((double) v - lp);
    }
    const auto fade = std::min (count, (std::int64_t) std::llround (sampleRate * 0.001));
    for (std::int64_t j = 0; j < fade; ++j)
    {
        const auto g = 0.5 + 0.5 * std::cos (pi * (double) (j + 1) / (double) fade); // 1 → 0 at the last sample
        channel[last - fade + 1 + j] = (float) ((double) channel[last - fade + 1 + j] * g);
    }
}

std::shared_ptr<SampleData> render (const SampleData& sample, double ratio, int mode, const Stretcher& stretcher)
{
    const auto frames = (std::int64_t) sample.frames();
    if ((mode != 3 && mode != 4) || frames <= 0 || ! (ratio > 0.0) || ! (sample.sampleRate > 0.0))
        return nullptr;
    const auto stretchRatio = std::clamp (ratio, 0.1, 10.0); // (Slice map places its slices with the ratio unclamped)
    const auto place = mode == 4 ? ratio : stretchRatio;
    const auto newLen = std::max<std::int64_t> (1, std::llround ((double) frames * place));
    const auto starts = slicesOf (sample);
    const auto stereo = sample.isStereo();
    auto out = std::make_shared<SampleData>();
    out->sampleRate = sample.sampleRate;
    out->left.assign ((std::size_t) newLen, 0.0f);
    if (stereo)
        out->right.assign ((std::size_t) newLen, 0.0f);
    const auto spill = (std::int64_t) std::llround (0.01 * sample.sampleRate);
    const auto stretch = stretcher ? stretcher : Stretcher ([] (const SampleData& in, std::int64_t to) {
        return timeStretch (in, (double) to / (double) std::max<std::size_t> (1, in.frames()), StretchMethod::general);
    });
    for (std::size_t k = 0; k < starts.size(); ++k)
    {
        if (k > 0 && starts[k] == starts[k - 1])
            continue;
        const auto srcStart = starts[k];
        const auto srcLen = (k + 1 < starts.size() ? starts[k + 1] : frames) - srcStart;
        if (srcLen <= 0)
            continue;
        const auto newStart = (std::int64_t) ((double) srcStart * place);
        const auto nextStart = k + 1 < starts.size() ? (std::int64_t) ((double) starts[k + 1] * place) : newLen;
        if (newStart >= newLen)
            break;
        auto slot = std::max<std::int64_t> (1, nextStart - newStart);
        if (slot < srcLen)
            slot += std::min (srcLen - slot, spill);
        slot = std::min (slot, newLen - newStart);
        // the source slice (its end declicked before a stretch, the last slice excepted)
        SampleData part;
        part.sampleRate = sample.sampleRate;
        const auto take = mode == 4 ? std::min (srcLen, slot) : srcLen;
        part.left.assign (sample.leftData() + srcStart, sample.leftData() + srcStart + take);
        if (stereo)
            part.right.assign (sample.rightData() + srcStart, sample.rightData() + srcStart + take);
        std::vector<float> l, r;
        if (mode == 3 && take != slot)
        {
            if (k + 1 < starts.size())
            {
                declickTail (part.left.data(), (std::int64_t) part.left.size(), part.sampleRate);
                if (stereo)
                    declickTail (part.right.data(), (std::int64_t) part.right.size(), part.sampleRate);
            }
            if (const auto s = stretch (part, slot); s != nullptr && s->frames() > 0)
            {
                l.assign (s->leftData(), s->leftData() + std::min<std::int64_t> ((std::int64_t) s->frames(), slot));
                if (stereo)
                    r.assign (s->isStereo() ? s->rightData() : s->leftData(), (s->isStereo() ? s->rightData() : s->leftData()) + std::min<std::int64_t> ((std::int64_t) s->frames(), slot));
            }
            l.resize ((std::size_t) slot, 0.0f); // (a short result is zero-padded)
            if (stereo)
                r.resize ((std::size_t) slot, 0.0f);
        }
        else
        {
            l = std::move (part.left);
            if (stereo)
                r = std::move (part.right);
        }
        declickTail (l.data(), (std::int64_t) l.size(), sample.sampleRate);
        if (stereo)
            declickTail (r.data(), (std::int64_t) r.size(), sample.sampleRate);
        for (std::size_t i = 0; i < l.size() && newStart + (std::int64_t) i < newLen; ++i)
        {
            out->left[(std::size_t) newStart + i] += l[i];
            if (stereo)
                out->right[(std::size_t) newStart + i] += r[i];
        }
    }
    return out;
}
} // namespace lynx::slicestretch
