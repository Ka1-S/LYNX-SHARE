#pragma once

// Round 190ko: the short-time Fourier frame both of LYNX's spectral effects run on (core/Timeprism.h, core/Harmonia.h).
// A stereo pair is transformed as one complex signal (left = real, right = imaginary), so one complex FFT per hop
// gives both channels' spectra. Hann analysis and synthesis windows, a hop of a quarter frame (the windows' squared sum
// is constant, 1.5, and is divided out), frame sizes 256 … 4096. All memory is taken in prepare(); process() does not
// allocate. LYNX's own code.

#include <algorithm>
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

private:
    int n = 0;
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
        inL.assign ((std::size_t) size, 0.0f);
        inR.assign ((std::size_t) size, 0.0f);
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
    }
    int frameSize() const noexcept { return size; }
    int hopSize() const noexcept { return hop; }
    int bins() const noexcept { return size / 2 + 1; }
    int latency() const noexcept { return size; }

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
