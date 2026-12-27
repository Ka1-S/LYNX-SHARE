#pragma once

// Round 193c (issue #548): a sample-rate change that takes the sound in blocks, so a file of several hours needs no more
// memory than a short one. A windowed sinc (Kaiser, 128 zero crossings to each side) at the exact ratio of two whole
// rates: the filter of every position between two samples is made once. Flat to 94 % of the lower rate's half, 110 dB down
// at the half. What comes out does not depend on the block sizes. No JUCE: tests/Convert193cTests.inc.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <vector>

namespace lynx
{
class StreamResampler
{
public:
    StreamResampler (int inRate, int outRate, int channels)
        : history ((std::size_t) std::max (1, channels))
    {
        inRate = std::max (1, inRate);
        outRate = std::max (1, outRate);
        const auto g = std::gcd (inRate, outRate);
        up = outRate / g;
        down = inRate / g;
        const auto narrow = std::min (1.0, (double) up / (double) down); // (a lower rate: the band is cut to its half)
        cutoff = narrow * (1.0 - transition / 2.0);
        half = (int) std::ceil ((double) crossings / narrow);
        taps = 2 * half;
        windowScale = 1.0 / bessel (beta);
        if (up <= mostPhases)
        {
            table.resize ((std::size_t) up * (std::size_t) taps);
            for (int p = 0; p < up; ++p)
                makePhase (p, table.data() + (std::size_t) p * (std::size_t) taps);
        }
        else
            one.resize ((std::size_t) taps); // (a rate with no common factor, 44099 Hz: each position's filter as it comes)
    }

    // The frames `frames` more of the source give, appended to `out` (one vector per channel)
    void push (const float* const* in, int frames, std::vector<std::vector<float>>& out)
    {
        if (frames <= 0)
            return;
        for (std::size_t c = 0; c < history.size(); ++c)
        {
            auto& h = history[c];
            if (taken == 0)
                h.assign ((std::size_t) half, in[c][0]); // (before the start: the first sample, no dip)
            h.insert (h.end(), in[c], in[c] + frames);
        }
        if (taken == 0)
            start = -half;
        taken += frames;
        run (out, INT64_MAX);
    }

    // The rest, once the source is over: together frames * outRate / inRate, rounded
    void finish (std::vector<std::vector<float>>& out)
    {
        if (taken == 0)
            return;
        for (auto& h : history)
            h.insert (h.end(), (std::size_t) half + 1, h.back());
        run (out, framesFor (taken, down, up));
    }

    static std::int64_t framesFor (std::int64_t frames, int inRate, int outRate)
    {
        return (std::int64_t) std::llround ((double) frames * (double) outRate / (double) inRate);
    }

private:
    static constexpr int crossings = 128, mostPhases = 1280;
    static constexpr double transition = 0.0555; // of the half rate, for 110 dB
    static constexpr double beta = 0.1102 * (110.0 - 8.7);

    static double bessel (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 200 && term > sum * 1.0e-18; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    }

    // the filter for an output frame phase / up after an input frame: taps for the input frames -half + 1 .. half from it
    void makePhase (int phase, float* into) const
    {
        const auto at = (double) phase / (double) up;
        std::vector<double> w ((std::size_t) taps);
        double sum = 0.0;
        for (int k = 0; k < taps; ++k)
        {
            const auto x = (double) (k - half + 1) - at;
            const auto r = x / (double) half;
            const auto y = 3.14159265358979323846 * cutoff * x;
            const auto s = std::abs (y) < 1.0e-9 ? 1.0 : std::sin (y) / y;
            w[(std::size_t) k] = r * r >= 1.0 ? 0.0 : s * bessel (beta * std::sqrt (1.0 - r * r)) * windowScale;
            sum += w[(std::size_t) k];
        }
        for (int k = 0; k < taps; ++k)
            into[k] = (float) (w[(std::size_t) k] / sum);
    }

    void run (std::vector<std::vector<float>>& out, std::int64_t limit)
    {
        const auto end = start + (std::int64_t) history[0].size();
        for (; made < limit; ++made)
        {
            const auto position = made * (std::int64_t) down;
            const auto frame = position / up;
            if (frame + half >= end)
                break;
            const auto phase = (int) (position % up);
            const float* f = nullptr;
            if (! table.empty())
                f = table.data() + (std::size_t) phase * (std::size_t) taps;
            else
            {
                makePhase (phase, one.data());
                f = one.data();
            }
            const auto first = (std::size_t) (frame - half + 1 - start);
            for (std::size_t c = 0; c < history.size(); ++c)
                out[c].push_back (dot (history[c].data() + first, f, taps));
        }
        // what no later frame needs goes
        const auto need = made * (std::int64_t) down / up - half + 1;
        if (const auto old = std::min<std::int64_t> (need - start, (std::int64_t) history[0].size()); old > 16384)
        {
            for (auto& h : history)
                h.erase (h.begin(), h.begin() + (std::ptrdiff_t) old);
            start += old;
        }
    }

    static float dot (const float* a, const float* b, int n)
    {
        float s[8] {};
        int i = 0;
        for (; i + 8 <= n; i += 8)
            for (int k = 0; k < 8; ++k)
                s[k] += a[i + k] * b[i + k];
        double sum = 0.0;
        for (const auto v : s)
            sum += v;
        for (; i < n; ++i)
            sum += (double) a[i] * b[i];
        return (float) sum;
    }

    std::vector<std::vector<float>> history; // per channel, from input frame `start`
    std::vector<float> table, one;
    std::int64_t start = 0, taken = 0, made = 0;
    int up = 1, down = 1, half = crossings, taps = 2 * crossings;
    double cutoff = 1.0, windowScale = 1.0;
};
} // namespace lynx
