#pragma once

// Round 190ko: the short-time Fourier frame both of LYNX's spectral effects run on (core/Timeprism.h, core/Harmonia.h).
// A stereo pair is transformed as one complex signal (left = real, right = imaginary), so one complex FFT per hop
// gives both channels' spectra. Hann analysis and synthesis windows, a hop of a quarter frame (the windows' squared sum
// is constant, 1.5, and is divided out), frame sizes 256 … 4096. All memory is taken in prepare(); process() does not
// allocate. LYNX's own code.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/Simd.h"
#ifndef LYNX_SPECTRAL_SSE
 #define LYNX_SPECTRAL_SSE 1 // round 191a-C: Fft::run's stages from len 4 on in SSE (sse2neon on ARM64); 0 = the scalar loop
#endif

namespace lynx::spectral
{
using cpx = std::complex<float>;
constexpr double pi = 3.14159265358979323846;

// in-place radix-2 FFT of a power-of-two size with its own tables
class Fft
{
public:
    void prepare (int size)
    {
        n = size;
        twiddle.resize ((std::size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
            twiddle[(std::size_t) i] = std::polar (1.0f, (float) (-2.0 * pi * i / n));
        rev.resize ((std::size_t) n);
        int bits = 0;
        while ((1 << bits) < n)
            ++bits;
        stageCount = bits; // round 191k-A (butterflyPart)
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                r |= ((i >> b) & 1) << (bits - 1 - b);
            rev[(std::size_t) i] = r;
        }
        // round 191a-C: the bit-reversal's swaps (i < rev[i], in run()'s order) as a list
        swaps.clear();
        for (int i = 0; i < n; ++i)
            if (i < rev[(std::size_t) i])
                swaps.push_back ({ i, rev[(std::size_t) i] });
        // round 191a-C: each stage's twiddles (half ≥ 2) in run()'s vector order, two butterflies per 8 floats:
        // (wr, wr, wr', wr') and (−wi, wi, −wi', wi') of twiddle j·step and (j + 1)·step
        lanes.assign ((std::size_t) std::max (0, 4 * n), 0.0f);
        std::size_t at = 0;
        for (int len = 4; len <= n; len <<= 1)
        {
            const int half = len >> 1, step = n / len;
            for (int j = 0; j < half; j += 2)
            {
                const auto& t0 = twiddle[(std::size_t) (j * step)];
                const auto& t1 = twiddle[(std::size_t) ((j + 1) * step)];
                const float w[8] = { t0.real(), t0.real(), t1.real(), t1.real(), -t0.imag(), t0.imag(), -t1.imag(), t1.imag() };
                std::copy (w, w + 8, lanes.begin() + (std::ptrdiff_t) at);
                at += 8;
            }
        }
    }
    int size() const noexcept { return n; }
    // forward (e^-iωt); inverse = conjugate twiddles, unscaled
    void run (cpx* a, bool inverse) const noexcept
    {
       #if LYNX_SPECTRAL_SSE
        for (const auto& sw : swaps) // (round 191a-C: the same swaps in the same order, without the test per index)
            std::swap (a[sw.first], a[sw.second]);
       #else
        for (int i = 0; i < n; ++i)
            if (i < rev[(std::size_t) i])
                std::swap (a[i], a[rev[(std::size_t) i]]);
       #endif
        // (round 190wv, W4 P15: the product written out — the same ac − bd, ad + bc as std::complex's, without its
        //  NaN recovery call, which finite audio never takes — and the direction chosen once per stage: the same bits)
        const float sign = inverse ? -1.0f : 1.0f;
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len >> 1, step = n / len;
           #if LYNX_SPECTRAL_SSE
            if (half >= 2)
                break; // (the stages from len 4 on: below)
            if (n >= 4)
            {
                // round 191a-C: the first stage (len 2, twiddle 0) two butterflies per vector, as the stages below:
                // U = (u, u'), X = (x, x') gathered from a[i], a[i + 1], a[i + 2], a[i + 3], the results put back
                const auto& t = twiddle[0];
                const float wr = t.real(), wi = sign * t.imag();
                const auto w1 = _mm_set1_ps (wr), w2 = _mm_setr_ps (-wi, wi, -wi, wi);
                float* const f = reinterpret_cast<float*> (a);
                for (int i = 0; i < n; i += 4)
                {
                    const auto p = _mm_loadu_ps (f + 2 * i), q = _mm_loadu_ps (f + 2 * i + 4);
                    const auto u = _mm_shuffle_ps (p, q, _MM_SHUFFLE (1, 0, 1, 0));
                    const auto x = _mm_shuffle_ps (p, q, _MM_SHUFFLE (3, 2, 3, 2));
                    const auto xs = _mm_shuffle_ps (x, x, _MM_SHUFFLE (2, 3, 0, 1));
                    const auto v = _mm_add_ps (_mm_mul_ps (x, w1), _mm_mul_ps (xs, w2));
                    const auto sum = _mm_add_ps (u, v), dif = _mm_sub_ps (u, v);
                    _mm_storeu_ps (f + 2 * i, _mm_shuffle_ps (sum, dif, _MM_SHUFFLE (1, 0, 1, 0)));
                    _mm_storeu_ps (f + 2 * i + 4, _mm_shuffle_ps (sum, dif, _MM_SHUFFLE (3, 2, 3, 2)));
                }
                continue;
            }
           #endif
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const auto& t = twiddle[(std::size_t) (j * step)];
                    const float wr = t.real(), wi = sign * t.imag();
                    const auto u = a[i + j], x = a[i + j + half];
                    const cpx v (x.real() * wr - x.imag() * wi, x.real() * wi + x.imag() * wr);
                    a[i + j] = u + v;
                    a[i + j + half] = u - v;
                }
        }
       #if LYNX_SPECTRAL_SSE
        // Round 191a-C (CPU, the same bits): the stages from len 4 on, two butterflies per vector (a complex pair is
        // re, im, re', im'). Each lane runs the scalar butterfly's float operations: v = x·W1 + swap (x)·W2 gives
        // re = xr·wr + xi·(−wi) = xr·wr − xi·wi and im = xi·wr + xr·wi (= xr·wi + xi·wr: an add is exact in either
        // order); the inverse's sign · wi is W2 with its signs flipped. Then u + v, u − v as std::complex adds them.
        float* const f = reinterpret_cast<float*> (a);
        const auto flip = _mm_set1_ps (inverse ? -0.0f : 0.0f);
        const float* tab = lanes.data();
        for (int len = 4; len <= n; len <<= 1)
        {
            const int half = len >> 1;
            for (int i = 0; i < n; i += len)
            {
                const float* w = tab;
                for (int j = 0; j < half; j += 2, w += 8)
                {
                    const auto w1 = _mm_loadu_ps (w), w2 = _mm_xor_ps (_mm_loadu_ps (w + 4), flip);
                    float* const pu = f + 2 * (i + j);
                    float* const px = f + 2 * (i + j + half);
                    const auto x = _mm_loadu_ps (px), u = _mm_loadu_ps (pu);
                    const auto xs = _mm_shuffle_ps (x, x, _MM_SHUFFLE (2, 3, 0, 1));
                    const auto v = _mm_add_ps (_mm_mul_ps (x, w1), _mm_mul_ps (xs, w2));
                    _mm_storeu_ps (pu, _mm_add_ps (u, v));
                    _mm_storeu_ps (px, _mm_sub_ps (u, v));
                }
            }
            tab += 4 * half;
        }
       #endif
    }

    // Round 191k-A: run() in pieces, for a frame whose work is spread over a hop (Stft's deferred mode). The swaps are
    // swapPart's units [from, to) (in run()'s order); the butterflies are stagePart's: stage s (len 2 << s) has n / 2 of
    // them, unit b = (b / half) · len + b % half as run() numbers them. The butterflies of one stage touch disjoint
    // elements and each runs run()'s float operations, so any cut gives run()'s bits. A cut inside a stage must be even
    // (run() takes two butterflies per vector).
    int swapUnits() const noexcept { return (int) swaps.size(); }
    int butterflyUnits() const noexcept { return stageCount * (n / 2); }
    void swapPart (cpx* a, int from, int to) const noexcept
    {
        for (int u = from; u < to; ++u)
            std::swap (a[swaps[(std::size_t) u].first], a[swaps[(std::size_t) u].second]);
    }
    void butterflyPart (cpx* a, bool inverse, int from, int to) const noexcept
    {
        const int perStage = n / 2;
        while (from < to)
        {
            const int s = from / perStage, b0 = from - s * perStage, b1 = std::min (to - s * perStage, perStage);
            stagePart (a, s, inverse, b0, b1);
            from = s * perStage + b1;
        }
    }

private:
    void stagePart (cpx* a, int s, bool inverse, int b0, int b1) const noexcept
    {
        const int len = 2 << s, half = len >> 1, step = n / len;
        const float sign = inverse ? -1.0f : 1.0f;
       #if LYNX_SPECTRAL_SSE
        float* const f = reinterpret_cast<float*> (a);
        if (half == 1 && n >= 4)
        {
            // run()'s first stage: the vector at a[2b] holds butterflies b and b + 1
            const auto& t = twiddle[0];
            const float wr = t.real(), wi = sign * t.imag();
            const auto w1 = _mm_set1_ps (wr), w2 = _mm_setr_ps (-wi, wi, -wi, wi);
            for (int b = b0; b < b1; b += 2)
            {
                const int i = 2 * b;
                const auto p = _mm_loadu_ps (f + 2 * i), q = _mm_loadu_ps (f + 2 * i + 4);
                const auto u = _mm_shuffle_ps (p, q, _MM_SHUFFLE (1, 0, 1, 0));
                const auto x = _mm_shuffle_ps (p, q, _MM_SHUFFLE (3, 2, 3, 2));
                const auto xs = _mm_shuffle_ps (x, x, _MM_SHUFFLE (2, 3, 0, 1));
                const auto v = _mm_add_ps (_mm_mul_ps (x, w1), _mm_mul_ps (xs, w2));
                const auto sum = _mm_add_ps (u, v), dif = _mm_sub_ps (u, v);
                _mm_storeu_ps (f + 2 * i, _mm_shuffle_ps (sum, dif, _MM_SHUFFLE (1, 0, 1, 0)));
                _mm_storeu_ps (f + 2 * i + 4, _mm_shuffle_ps (sum, dif, _MM_SHUFFLE (3, 2, 3, 2)));
            }
            return;
        }
        if (half >= 2)
        {
            // run()'s vector stages: lanes from 2 · len − 8 on (each earlier stage took 4 · half floats); the range
            // walked group by group as run() walks it (no division per butterfly)
            const auto flip = _mm_set1_ps (inverse ? -0.0f : 0.0f);
            const float* tab = lanes.data() + (std::size_t) (2 * len - 8);
            // pairs of butterflies j, j + 1 from pu (u) and pu + 2 · half floats (x), twiddles from w
            const auto pairs = [half, flip] (float* pu, const float* w, int count) noexcept {
                float* px = pu + 2 * half;
                for (; count > 0; --count, pu += 4, px += 4, w += 8)
                {
                    const auto w1 = _mm_loadu_ps (w), w2 = _mm_xor_ps (_mm_loadu_ps (w + 4), flip);
                    const auto x = _mm_loadu_ps (px), u = _mm_loadu_ps (pu);
                    const auto xs = _mm_shuffle_ps (x, x, _MM_SHUFFLE (2, 3, 0, 1));
                    const auto v = _mm_add_ps (_mm_mul_ps (x, w1), _mm_mul_ps (xs, w2));
                    _mm_storeu_ps (pu, _mm_add_ps (u, v));
                    _mm_storeu_ps (px, _mm_sub_ps (u, v));
                }
            };
            const int g = b0 / half, j = b0 - g * half;
            float* fu = f + 2 * (g * len);
            int left = b1 - b0;
            if (j > 0)
            {
                const int k = std::min (half - j, left);
                pairs (fu + 2 * j, tab + (std::size_t) (4 * j), k / 2);
                left -= k, fu += 2 * len;
            }
            for (; left >= half; left -= half, fu += 2 * len)
                pairs (fu, tab, half / 2);
            if (left > 0)
                pairs (fu, tab, left / 2);
            return;
        }
       #endif
        int g = b0 / half, j = b0 - g * half;
        for (int left = b1 - b0; left > 0; ++g, j = 0)
        {
            const int jEnd = std::min (half, j + left), i = g * len;
            left -= jEnd - j;
            for (; j < jEnd; ++j)
            {
                const auto& t = twiddle[(std::size_t) (j * step)];
                const float wr = t.real(), wi = sign * t.imag();
                const auto u = a[i + j], x = a[i + j + half];
                const cpx v (x.real() * wr - x.imag() * wi, x.real() * wi + x.imag() * wr);
                a[i + j] = u + v;
                a[i + j + half] = u - v;
            }
        }
    }

    int n = 0, stageCount = 0;
    std::vector<cpx> twiddle;
    std::vector<int> rev;
    std::vector<float> lanes; // round 191a-C: the vector stages' twiddles (prepare)
    std::vector<std::pair<int, int>> swaps; // round 191a-C: the bit-reversal's swaps (prepare)
};

// Splits the packed transform Z of (l + i r) into the two real signals' half spectra (bins 0 … n/2)
inline void unpack (const cpx* z, int n, cpx* left, cpx* right) noexcept
{
    for (int k = 0; k <= n / 2; ++k)
    {
        const auto a = z[k], b = std::conj (z[(n - k) & (n - 1)]);
        left[k] = 0.5f * (a + b);
        right[k] = cpx (0.0f, -0.5f) * (a - b);
    }
}
// the reverse: two half spectra → the packed full spectrum of (l + i r)
inline void pack (const cpx* left, const cpx* right, int n, cpx* z) noexcept
{
    for (int k = 0; k <= n / 2; ++k)
    {
        const auto zl = left[k], zr = right[k];
        z[k] = zl + cpx (0.0f, 1.0f) * zr;
        if (k > 0 && k < n / 2)
            z[n - k] = std::conj (zl) + cpx (0.0f, 1.0f) * std::conj (zr);
    }
}

// Round 191k-A: unpack() / pack() over the bins [k0, k1) (each bin's operations as theirs: the deferred frame's pieces)
inline void unpackPart (const cpx* z, int n, cpx* left, cpx* right, int k0, int k1) noexcept
{
    for (int k = k0; k < k1; ++k)
    {
        const auto a = z[k], b = std::conj (z[(n - k) & (n - 1)]);
        left[k] = 0.5f * (a + b);
        right[k] = cpx (0.0f, -0.5f) * (a - b);
    }
}
inline void packPart (const cpx* left, const cpx* right, int n, cpx* z, int k0, int k1) noexcept
{
    for (int k = k0; k < k1; ++k)
    {
        const auto zl = left[k], zr = right[k];
        z[k] = zl + cpx (0.0f, 1.0f) * zr;
        if (k > 0 && k < n / 2)
            z[n - k] = std::conj (zl) + cpx (0.0f, 1.0f) * std::conj (zr);
    }
}

// The stereo STFT: feed samples, a callback edits each frame's two half spectra (bins 0 … size/2) in place.
// Latency: size samples (the output of a frame is complete once the next frames have overlapped it).
class Stft
{
public:
    void prepare (int frameSize)
    {
        size = frameSize;
        hop = size / 4;
        fft.prepare (size);
        window.resize ((std::size_t) size);
        for (int i = 0; i < size; ++i)
            window[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / size));
        // (round 191k-A: the deferred mode keeps two frames of input, so a frame's samples stay while it is worked on)
        inL.assign ((std::size_t) size * (deferred ? 2 : 1), 0.0f);
        inR.assign ((std::size_t) size * (deferred ? 2 : 1), 0.0f);
        outL.assign ((std::size_t) size * 2, 0.0f);
        outR.assign ((std::size_t) size * 2, 0.0f);
        work.assign ((std::size_t) size, {});
        specL.assign ((std::size_t) size / 2 + 1, {});
        specR.assign ((std::size_t) size / 2 + 1, {});
        reset();
    }
    void reset() noexcept
    {
        std::fill (inL.begin(), inL.end(), 0.0f);
        std::fill (inR.begin(), inR.end(), 0.0f);
        std::fill (outL.begin(), outL.end(), 0.0f);
        std::fill (outR.begin(), outR.end(), 0.0f);
        fill = 0;
        readPos = 0;
        pending = {}; // (round 191k-A)
    }
    int frameSize() const noexcept { return size; }
    int hopSize() const noexcept { return hop; }
    int bins() const noexcept { return size / 2 + 1; }
    int latency() const noexcept { return deferred ? size + hop : size; }

    // Round 191k-A (EffectSlot::engineRev 32, owner decision A2): the deferred mode. process() works a whole frame — the
    // window, two FFTs, the owner's spectral edit and the overlap-add — in the one sample where its hop ends, so a host
    // block that holds that sample costs ~88x the others (Timeprism at Ultra, 128-sample blocks). Deferred, a frame
    // starts where process() would run it and is worked on in pieces while the next hop comes in: at the end of every
    // call the share of the hop that has gone by, and what is left at the next hop's start. Its output is overlap-added
    // one hop later than process() adds it, so it is complete before it is read: the transform's latency is size + hop,
    // and every output sample is process()'s, one hop later, bit for bit (the same operations in the same order: a
    // frame's pieces never overlap the next frame's, and the input is kept for two frames). Set before prepare().
    //
    // The owner (Job) splits its spectral edit into passes over the bins: begin (zero) at the frame's start (its settings
    // then: the frame process() would run in that call; zero: a frame of zeros from skipDeferred()), passes(), passUnits (i) (bins), passCost (i) (a guess of the
    // instructions per bin, to share the work evenly), pass (L, R, i, k0, k1), end() once the frame is done. A pass
    // given L == nullptr is a frame of zeros skipped by skipDeferred(): only what moves with time alone.
    void setDeferred (bool on) noexcept { deferred = on; }
    bool isDeferred() const noexcept { return deferred; }

    template <typename Job>
    void processDeferred (float* l, float* r, int n, Job& job) noexcept
    {
        const int ring = size * 2;
        for (int i = 0; i < n; ++i)
        {
            inL[(std::size_t) fill] = l[i];
            inR[(std::size_t) fill] = r[i];
            if (++fill == ring)
                fill = 0;
            const auto o = (std::size_t) readPos;
            l[i] = outL[o];
            r[i] = outR[o];
            outL[o] = 0.0f;
            outR[o] = 0.0f;
            if (++readPos == ring)
                readPos = 0;
            if (++sinceHop >= hop)
            {
                sinceHop = 0;
                if (pending.active)
                    advance (job, -1);
                startFrame (job, false);
            }
        }
        if (pending.active)
            advance (job, pending.costTotal * sinceHop / hop);
    }

    // Round 191k-A: the frame being worked on, finished now (its owner leaves this transform or resets it: what the
    // frame moves in the owner — its counters, its clocks — moves as it would have below 32, where the frame ran whole at
    // its hop; its output is not wanted)
    template <typename Job>
    void finishDeferred (Job& job) noexcept
    {
        if (pending.active)
            advance (job, -1);
    }

    // Round 191k-A: skip() for the deferred mode (the same proof): the frame being worked on and those the n samples
    // would start are frames of zeros, whose data work would add ±0 onto +0; the owner's passes run with L == nullptr.
    template <typename Job>
    void skipDeferred (int n, Job& job) noexcept
    {
        const int ring = size * 2;
        if (pending.active)
            pending.zero = true;
        while (n > 0)
        {
            const int step = std::min (n, hop - sinceHop);
            fill = (int) (((std::int64_t) fill + step) % ring);
            readPos = (int) (((std::int64_t) readPos + step) % ring);
            sinceHop += step;
            n -= step;
            if (sinceHop >= hop)
            {
                sinceHop = 0;
                if (pending.active)
                    advance (job, -1);
                // a frame of zeros: its time-only moves at once (nothing runs between its start and its end but its own
                // passes, so their order is the one a pending frame's would have; it writes nothing)
                job.begin (true);
                for (int p = 0, np = job.passes(); p < np; ++p)
                    job.pass (nullptr, nullptr, p, 0, job.passUnits (p));
                job.end();
            }
        }
    }

    // Round 190zk (exact sleep, core/FxSleep.h): n samples through process() of an Stft whose input ring and output
    // accumulator hold nothing but zeros and whose input stays zeros (its owner's proof): the frames would transform
    // zeros into zeros (sums and products of ±0) and overlap-add them onto +0, which stays +0, so only the ring
    // positions and the hop counter move, as process() moves them. Returns the number of frames process() would have run.
    int skip (int n) noexcept
    {
        fill = (int) (((std::int64_t) fill + n) % size);
        readPos = (int) (((std::int64_t) readPos + n) % ((std::int64_t) size * 2));
        const auto t = (std::int64_t) sinceHop + n;
        sinceHop = (int) (t % hop);
        return (int) (t / hop);
    }

    // processes n samples in place; onFrame (cpx* left, cpx* right) edits the half spectra
    template <typename F>
    void process (float* l, float* r, int n, F&& onFrame) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            // the input history: the newest `size` samples, written at `fill` (a ring)
            inL[(std::size_t) fill] = l[i];
            inR[(std::size_t) fill] = r[i];
            fill = (fill + 1) % size;
            // the output: read the accumulator, clear behind
            const auto o = (std::size_t) readPos;
            l[i] = outL[o];
            r[i] = outR[o];
            outL[o] = 0.0f;
            outR[o] = 0.0f;
            readPos = (readPos + 1) % (size * 2);
            if (++sinceHop >= hop)
            {
                sinceHop = 0;
                frame (onFrame);
            }
        }
    }

private:
    template <typename F>
    void frame (F& onFrame) noexcept
    {
        // (round 190wv: the rings read in their two straight runs instead of a division per sample; the same bits)
        for (int j = 0, s = fill; j < size; ++j)
        {
            work[(std::size_t) j] = cpx (inL[(std::size_t) s] * window[(std::size_t) j], inR[(std::size_t) s] * window[(std::size_t) j]);
            if (++s == size)
                s = 0;
        }
        fft.run (work.data(), false);
        unpack (work.data(), size, specL.data(), specR.data());
        onFrame (specL.data(), specR.data());
        pack (specL.data(), specR.data(), size, work.data());
        fft.run (work.data(), true);
        // overlap-add: the frame's first sample lands `size` samples after the oldest input sample it holds, i.e. the
        // output is the input delayed by exactly `size` samples when nothing is changed
        const auto scale = 1.0f / ((float) size * 1.5f);
        for (int j = 0, o = readPos; j < size; ++j)
        {
            const auto w = window[(std::size_t) j] * scale;
            outL[(std::size_t) o] += work[(std::size_t) j].real() * w;
            outR[(std::size_t) o] += work[(std::size_t) j].imag() * w;
            if (++o == size * 2)
                o = 0;
        }
    }

    // ---- round 191k-A: the deferred frame ----
    enum Stage { windowIn, swapsFwd, flyFwd, unpackSpec, ownerPass, packSpec, swapsInv, flyInv, overlapAdd };
    struct Piece
    {
        Stage stage = windowIn;
        int units = 0, cost = 1, pass = 0; // cost: per unit (a quarter instruction); pass: the owner's pass or the FFT stage
    };
    static constexpr int maxPieces = 48; // window, 2 × (swaps + up to 13 FFT stages), unpack, pack, overlap-add, the owner's passes
    struct Pending
    {
        bool active = false, zero = false;
        int start = 0, olaAt = 0;          // the frame's oldest input sample, its first output sample (ring positions)
        int count = 0, piece = 0, unit = 0; // the pieces, the one being worked on, its next unit
        std::int64_t costDone = 0, costTotal = 0;
        std::array<Piece, maxPieces> pieces {};
    };

    template <typename Job>
    void startFrame (Job& job, bool zero) noexcept
    {
        auto& f = pending;
        f.active = true;
        f.zero = zero;
        f.start = (fill + size) % (size * 2); // (fill − size: the oldest of the newest `size` samples)
        f.olaAt = (readPos + hop) % (size * 2);
        f.count = f.piece = f.unit = 0;
        f.costDone = f.costTotal = 0;
        job.begin (zero);
        const auto add = [&f] (Stage st, int units, int cost, int pass = 0) {
            if (units > 0 && f.count < maxPieces)
                f.pieces[(std::size_t) f.count++] = { st, units, std::max (cost, 1), pass };
        };
        if (zero) // (a frame of zeros, finished at the next hop: only the owner's passes, each whole, with no spectrum)
        {
            for (int p = 0, np = std::min (job.passes(), maxPieces); p < np; ++p)
                f.pieces[(std::size_t) f.count++] = { ownerPass, job.passUnits (p), 1, p };
            return;
        }
        // (the costs: a quarter instruction per unit, measured with LYNX's x86-64 build; each FFT stage its own piece,
        // as the first stages cost more per butterfly)
        const auto stageCost = [] (int s) { return s == 0 ? 44 : s == 1 ? 54 : s == 2 ? 45 : s == 3 ? 41 : s == 4 ? 39 : 37; };
        const int perStage = size / 2, stages = fft.butterflyUnits() / std::max (perStage, 1);
        add (windowIn, size, 52);
        add (swapsFwd, fft.swapUnits(), 48);
        for (int s = 0; s < stages; ++s)
            add (flyFwd, perStage, stageCost (s), s);
        add (unpackSpec, bins(), 148);
        for (int p = 0, np = std::min (job.passes(), maxPieces - 2 * stages - 7); p < np; ++p)
            add (ownerPass, job.passUnits (p), 4 * job.passCost (p), p);
        add (packSpec, bins(), 188);
        add (swapsInv, fft.swapUnits(), 48);
        for (int s = 0; s < stages; ++s)
            add (flyInv, perStage, stageCost (s), s);
        add (overlapAdd, size, 76);
        for (int i = 0; i < f.count; ++i)
            f.costTotal += (std::int64_t) f.pieces[(std::size_t) i].units * f.pieces[(std::size_t) i].cost;
    }

    // works on the frame until `target` of its cost is done (−1: to its end, then end())
    template <typename Job>
    void advance (Job& job, std::int64_t target) noexcept
    {
        auto& f = pending;
        const bool all = target < 0;
        while (f.piece < f.count && (all || f.costDone < target))
        {
            const auto& pc = f.pieces[(std::size_t) f.piece];
            int to = pc.units;
            if (! all)
            {
                // the units that reach the target, in steps of 16 (even cuts inside an FFT stage)
                const auto need = (target - f.costDone + pc.cost - 1) / pc.cost;
                to = (int) std::min<std::int64_t> (pc.units, (std::int64_t) f.unit + ((need + 15) / 16) * 16);
            }
            run (job, pc, f.unit, to);
            f.costDone += (std::int64_t) (to - f.unit) * pc.cost;
            f.unit = to;
            if (f.unit >= pc.units)
                ++f.piece, f.unit = 0;
        }
        if (f.piece >= f.count)
        {
            f.active = false;
            job.end();
        }
    }

    template <typename Job>
    void run (Job& job, const Piece& pc, int from, int to) noexcept
    {
        auto& f = pending;
        if (f.zero)
        {
            if (pc.stage == ownerPass)
                job.pass (nullptr, nullptr, pc.pass, from, to);
            return;
        }
        const int ring = size * 2;
        cpx* const z = work.data();
        cpx* const sl = specL.data();
        cpx* const sr = specR.data();
        switch (pc.stage)
        {
            case windowIn:
            {
                const float* const il = inL.data();
                const float* const ir = inR.data();
                const float* const win = window.data();
                for (int j = from, s = (f.start + from) % ring; j < to; ++j)
                {
                    z[j] = cpx (il[s] * win[j], ir[s] * win[j]);
                    if (++s == ring)
                        s = 0;
                }
                break;
            }
            case swapsFwd:
            case swapsInv: fft.swapPart (z, from, to); break;
            case flyFwd: fft.butterflyPart (z, false, pc.pass * (size / 2) + from, pc.pass * (size / 2) + to); break;
            case flyInv: fft.butterflyPart (z, true, pc.pass * (size / 2) + from, pc.pass * (size / 2) + to); break;
            case unpackSpec: unpackPart (z, size, sl, sr, from, to); break;
            case ownerPass: job.pass (sl, sr, pc.pass, from, to); break;
            case packSpec: packPart (sl, sr, size, z, from, to); break;
            case overlapAdd:
            {
                const auto scale = 1.0f / ((float) size * 1.5f);
                float* const ol = outL.data();
                float* const orr = outR.data();
                const float* const win = window.data();
                for (int j = from, o = (f.olaAt + from) % ring; j < to; ++j)
                {
                    const auto w = win[j] * scale;
                    ol[o] += z[j].real() * w;
                    orr[o] += z[j].imag() * w;
                    if (++o == ring)
                        o = 0;
                }
                break;
            }
        }
    }

    bool deferred = false;
    Pending pending;
    Fft fft;
    int size = 0, hop = 0, fill = 0, readPos = 0, sinceHop = 0;
    std::vector<float> window, inL, inR, outL, outR;
    std::vector<cpx> work, specL, specR;
};

// a small deterministic random generator (no allocation, same sequence on every platform)
struct Rand
{
    std::uint32_t s = 0x12345678u;
    std::uint32_t next() noexcept
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    float uni() noexcept { return (float) (next() >> 8) * (1.0f / 16777216.0f); } // 0 … 1
    float bi() noexcept { return 2.0f * uni() - 1.0f; }
};
} // namespace lynx::spectral
