#include "core/ChordDetect.h"

#include "core/KeyDetect.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace lynx::chorddetect
{
namespace
{
// a moving average over 2k + 1 frames (zeros beyond the ends), per pitch class
void smooth (std::vector<std::array<double, 12>>& rows, std::size_t k)
{
    if (k <= 1 || rows.empty())
        return;
    const auto n = rows.size();
    const auto half = k / 2;
    std::vector<std::array<double, 12>> out (n);
    for (int p = 0; p < 12; ++p)
    {
        std::vector<double> prefix (n + 1, 0.0);
        for (std::size_t i = 0; i < n; ++i)
            prefix[i + 1] = prefix[i] + rows[i][(std::size_t) p];
        for (std::size_t i = 0; i < n; ++i)
        {
            // (a window of k frames centred on i, as numpy's convolve "same")
            const auto a = i >= half ? i - half : 0;
            const auto b = std::min (n, i + (k - half));
            out[i][(std::size_t) p] = (prefix[b] - prefix[a]) / (double) k;
        }
    }
    rows = std::move (out);
}

bool inScale (int chord, const keyfollow::LoopKey& key)
{
    const auto root = chord % 12;
    const auto minor = chord >= 12;
    const auto d = ((root - key.root) % 12 + 12) % 12;
    if (! key.minor)
        return minor ? (d == 2 || d == 4 || d == 9) : (d == 0 || d == 5 || d == 7);
    return minor ? (d == 0 || d == 5 || d == 7) : (d == 3 || d == 7 || d == 8 || d == 10);
}
} // namespace

// Templates over a chromagram with a hidden Markov model and Viterbi decoding: Sheh & Ellis 2003, "Chord segmentation
// and recognition using EM-trained hidden Markov models", ISMIR; Bello & Pickens 2005, "A robust mid-level
// representation for harmonic content in music signals", ISMIR (smoothed chroma, triad templates, a self-transition-heavy
// model); the bass on the chord's root as in Mauch & Dixon 2010, "Simultaneous estimation of chords and musical
// context from audio", IEEE TASLP 18(6). LYNX's own code and parameters (tuned on its own rendered progressions, a dev
// set apart from the audit's).
std::vector<Chord> detect (const float* mono, std::size_t frames, double sampleRate, const Options& o, const features::Cancelled& cancelled)
{
    std::vector<Chord> out;
    const features::Mono audio { mono, nullptr, frames, sampleRate };
    const auto c = features::chroma (audio, o.chroma, cancelled);
    const auto n = c.pitch.size();
    if (n < 2)
        return out;
    const auto hop = c.hopSeconds;
    // each frame's profiles scaled to a maximum of 1, then smoothed
    std::vector<std::array<double, 12>> pitch (n), bass (n);
    for (std::size_t f = 0; f < n; ++f)
    {
        const auto pm = (double) *std::max_element (c.pitch[f].begin(), c.pitch[f].end()) + 1.0e-12;
        const auto bm = (double) *std::max_element (c.bass[f].begin(), c.bass[f].end()) + 1.0e-12;
        for (int p = 0; p < 12; ++p)
        {
            pitch[f][(std::size_t) p] = c.pitch[f][(std::size_t) p] / pm;
            bass[f][(std::size_t) p] = c.bass[f][(std::size_t) p] / bm;
        }
    }
    const auto k = std::max<std::size_t> (1, (std::size_t) std::llround (o.smoothSeconds / hop));
    smooth (pitch, k);
    smooth (bass, k);

    // the key, when clear, favours its scale's chords
    std::optional<keyfollow::LoopKey> key;
    if (o.keyPrior)
        if (const auto r = keydetect::detect (audio, {}, cancelled); r.key && r.sure)
            key = r.key;
    if (cancelled && cancelled())
        return out;

    // scores: 24 triads (C major … B major, C minor … B minor) and "no chord"
    constexpr int states = 25;
    const auto loudest = *std::max_element (c.level.begin(), c.level.end());
    const auto gate = loudest * (float) std::pow (10.0, o.silenceDb / 20.0);
    const auto norm = 1.0 / std::sqrt (3.0);
    std::vector<std::array<double, states>> emit (n);
    for (std::size_t f = 0; f < n; ++f)
    {
        auto& e = emit[f];
        if (c.level[f] < gate || loudest <= 0.0f)
        {
            e.fill (-10.0 / o.temperature);
            e[24] = 10.0 / o.temperature;
            continue;
        }
        double l2 = 0.0, bassSum = 0.0;
        for (int p = 0; p < 12; ++p)
            l2 += pitch[f][(std::size_t) p] * pitch[f][(std::size_t) p], bassSum += bass[f][(std::size_t) p];
        l2 = std::sqrt (l2) + 1.0e-12;
        for (int s = 0; s < 24; ++s)
        {
            const auto root = s % 12;
            const auto third = (root + (s >= 12 ? 3 : 4)) % 12, fifth = (root + 7) % 12;
            auto v = (pitch[f][(std::size_t) root] + pitch[f][(std::size_t) third] + pitch[f][(std::size_t) fifth]) * norm / l2;
            v += o.bassWeight * bass[f][(std::size_t) root] / (bassSum + 1.0e-12);
            if (key && inScale (s, *key))
                v += o.keyBonus;
            e[(std::size_t) s] = v / o.temperature;
        }
        e[24] = o.noChordScore / o.temperature;
    }

    // Viterbi with a self-transition-heavy model
    const auto stay = std::log (o.selfTransition), move = std::log ((1.0 - o.selfTransition) / (states - 1));
    std::vector<std::array<double, states>> score (n);
    std::vector<std::array<std::uint8_t, states>> back (n);
    score[0] = emit[0];
    for (std::size_t f = 1; f < n; ++f)
    {
        if (cancelled && (f & 1023) == 0 && cancelled())
            return {};
        // the best previous state overall (a move from it) against staying
        int bestPrev = 0;
        for (int s = 1; s < states; ++s)
            if (score[f - 1][(std::size_t) s] > score[f - 1][(std::size_t) bestPrev])
                bestPrev = s;
        for (int s = 0; s < states; ++s)
        {
            const auto fromStay = score[f - 1][(std::size_t) s] + stay;
            const auto fromMove = score[f - 1][(std::size_t) bestPrev] + (bestPrev == s ? stay : move);
            if (fromStay >= fromMove)
            {
                score[f][(std::size_t) s] = fromStay + emit[f][(std::size_t) s];
                back[f][(std::size_t) s] = (std::uint8_t) s;
            }
            else
            {
                score[f][(std::size_t) s] = fromMove + emit[f][(std::size_t) s];
                back[f][(std::size_t) s] = (std::uint8_t) bestPrev;
            }
        }
    }
    std::vector<int> path (n);
    path[n - 1] = (int) (std::max_element (score[n - 1].begin(), score[n - 1].end()) - score[n - 1].begin());
    for (auto f = n - 1; f > 0; --f)
        path[f - 1] = back[f][(std::size_t) path[f]];

    // segments (frame f covers [f·hop, (f + 1)·hop), as the analysis frames are centred on f·hop)
    const auto total = (double) frames / sampleRate;
    std::size_t start = 0;
    for (std::size_t f = 1; f <= n; ++f)
        if (f == n || path[f] != path[start])
        {
            Chord ch;
            ch.start = (double) start * hop;
            ch.end = f == n ? total : (double) f * hop;
            if (path[start] < 24)
            {
                ch.root = path[start] % 12;
                ch.minor = path[start] >= 12;
            }
            if (ch.end > ch.start)
                out.push_back (ch);
            start = f;
        }
    return out;
}

std::vector<Chord> toGrid (const std::vector<Chord>& chords, double from, double to, double cellSeconds)
{
    std::vector<Chord> out;
    if (! (cellSeconds > 0.0) || to <= from)
        return out;
    for (auto t = from; t < to - 1.0e-9; t += cellSeconds)
    {
        const auto end = std::min (to, t + cellSeconds);
        // the time each chord (25 = none) covers in the cell
        std::array<double, 25> held {};
        for (const auto& c : chords)
        {
            const auto overlap = std::min (end, c.end) - std::max (t, c.start);
            if (overlap > 0.0)
                held[(std::size_t) (c.root < 0 ? 24 : c.root + (c.minor ? 12 : 0))] += overlap;
        }
        const auto best = (int) (std::max_element (held.begin(), held.end()) - held.begin());
        Chord cell;
        cell.start = t;
        cell.end = end;
        if (best < 24 && held[(std::size_t) best] > 0.0)
        {
            cell.root = best % 12;
            cell.minor = best >= 12;
        }
        if (! out.empty() && out.back().root == cell.root && out.back().minor == cell.minor)
            out.back().end = end;
        else
            out.push_back (cell);
    }
    return out;
}
} // namespace lynx::chorddetect
