#include "core/KeyDetect.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace lynx::keydetect
{
namespace
{
// Key profiles, tonic first. Krumhansl & Kessler 1982 ("Tracing the dynamic changes in perceived tonal organization in a
// spatial representation of musical keys", Psychological Review 89); Temperley 2007 ("Music and Probability", MIT Press);
// Sapp 2011 ("Computational methods for the analysis of musical structure", PhD thesis, Stanford). LYNX's own (round
// 190xh): the mean profile of 200 labelled recordings (GiantSteps key previews, a dev set kept apart from the audit's 40;
// each recording's averaged HPCP turned to its labelled tonic, major and minor apart, scaled to a maximum of 1), averaged
// half and half with Krumhansl–Kessler (scaled the same way) so music outside that corpus keeps a general profile.
// Fitted with /mnt/e/lynx-work/smart035_190xh/tools/evalkey.py; 5-fold cross-validated MIREX 0.673 on the dev set.
struct Pair
{
    std::array<double, 12> major, minor;
};
const Pair kk { { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 },
                { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 } };
const Pair temperley { { 0.748, 0.060, 0.488, 0.082, 0.670, 0.460, 0.096, 0.715, 0.104, 0.366, 0.057, 0.400 },
                       { 0.712, 0.084, 0.474, 0.618, 0.049, 0.460, 0.105, 0.747, 0.404, 0.067, 0.133, 0.330 } };
const Pair sapp { { 2, 0, 1, 0, 1, 1, 0, 2, 0, 1, 0, 1 }, { 2, 0, 1, 1, 0, 1, 0, 2, 1, 0, 0.5, 0.5 } };
const Pair fitted { { 1.0, 0.293, 0.543, 0.324, 0.608, 0.574, 0.321, 0.838, 0.307, 0.544, 0.327, 0.424 },
                    { 1.0, 0.369, 0.474, 0.675, 0.355, 0.511, 0.32, 0.696, 0.503, 0.352, 0.5, 0.408 } };

const Pair& pairOf (Profile p)
{
    switch (p)
    {
        case Profile::krumhansl: return kk;
        case Profile::temperley: return temperley;
        case Profile::sapp: return sapp;
        case Profile::lynx: break;
    }
    return fitted;
}

double correlate (const std::array<double, 12>& x, const std::array<double, 12>& p, int root)
{
    const auto mx = std::accumulate (x.begin(), x.end(), 0.0) / 12.0, my = std::accumulate (p.begin(), p.end(), 0.0) / 12.0;
    double sxy = 0, sxx = 0, syy = 0;
    for (int i = 0; i < 12; ++i)
    {
        const auto a = x[(std::size_t) ((i + root) % 12)] - mx, b = p[(std::size_t) i] - my;
        sxy += a * b, sxx += a * a, syy += b * b;
    }
    return sxx > 0.0 && syy > 0.0 ? sxy / std::sqrt (sxx * syy) : 0.0;
}

int relativeMajorRoot (int root, bool minor) noexcept { return (root + (minor ? 3 : 0)) % 12; }
} // namespace

const std::array<double, 12>& profileMajor (Profile p) { return pairOf (p).major; }
const std::array<double, 12>& profileMinor (Profile p) { return pairOf (p).minor; }

Result detect (const features::Mono& audio, const Options& o, const features::Cancelled& cancelled)
{
    Result out;
    auto co = o.chroma;
    co.maxSeconds = o.maxSeconds;
    const auto c = features::chroma (audio, co, cancelled);
    if (c.pitch.empty())
        return out;
    out.tuningCents = c.tuningCents;
    const auto loudest = *std::max_element (c.level.begin(), c.level.end());
    if (loudest <= 1.0e-9f)
        return out;
    const auto gate = loudest * (float) std::pow (10.0, o.silenceDb / 20.0);
    std::array<double, 12> sum {}, bassSum {};
    std::vector<int> chords; // each sounding frame's three strongest pitch classes (a bit mask)
    for (std::size_t f = 0; f < c.pitch.size(); ++f)
    {
        if (c.level[f] < gate)
            continue;
        {
            auto row = c.pitch[f];
            int mask = 0;
            for (int pick = 0; pick < 3; ++pick)
            {
                const auto i = (int) (std::max_element (row.begin(), row.end()) - row.begin());
                if (row[(std::size_t) i] <= 0.0f)
                    break;
                mask |= 1 << i;
                row[(std::size_t) i] = -1.0f;
            }
            if (mask != 0 && chords.size() < 8 && std::find (chords.begin(), chords.end(), mask) == chords.end())
                chords.push_back (mask);
        }
        // the pitch profile and the bass profile, each scaled to a maximum of 1 in this frame (every moment counts the same)
        const auto addScaled = [&] (std::array<double, 12>& to, const std::array<float, 12>& from) {
            const auto top = (double) *std::max_element (from.begin(), from.end());
            if (top > 0.0)
                for (int i = 0; i < 12; ++i)
                    to[(std::size_t) i] += o.frameNormalise ? from[(std::size_t) i] / top : from[(std::size_t) i];
        };
        addScaled (sum, c.pitch[f]);
        addScaled (bassSum, c.bass[f]);
    }
    const auto total = std::accumulate (sum.begin(), sum.end(), 0.0), bassTotal = std::accumulate (bassSum.begin(), bassSum.end(), 0.0);
    if (total <= 0.0)
        return out;
    std::array<double, 12> x {};
    double mean = 0.0, peak = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        // (both profiles with a sum of 1, the bass's added with its weight: the bass mostly plays the chords' roots;
        // Pauws 2004, "Musical key extraction from audio", ISMIR)
        x[(std::size_t) i] = std::pow (sum[(std::size_t) i] / total + (bassTotal > 0.0 ? o.bassWeight * bassSum[(std::size_t) i] / bassTotal : 0.0), o.compress);
        out.chroma[(std::size_t) i] = (float) (sum[(std::size_t) i] / total);
        mean += out.chroma[(std::size_t) i] / 12.0;
        peak = std::max (peak, (double) out.chroma[(std::size_t) i]);
    }
    // a flat profile (drums, noise): no key
    if (peak - mean < o.minPitched)
        return out;
    const auto& p = pairOf (o.profile);
    int bestIndex = 0;
    for (int k = 0; k < 24; ++k)
    {
        out.scores[(std::size_t) k] = (float) correlate (x, k < 12 ? p.major : p.minor, k % 12);
        if (out.scores[(std::size_t) k] > out.scores[(std::size_t) bestIndex])
            bestIndex = k;
    }
    const keyfollow::LoopKey best { bestIndex % 12, bestIndex >= 12 };
    // the next key of other notes (the relative key shares them: it is not counted against the answer)
    float other = -1.0f;
    for (int k = 0; k < 24; ++k)
        if (k != bestIndex && relativeMajorRoot (k % 12, k >= 12) != relativeMajorRoot (best.root, best.minor))
            other = std::max (other, out.scores[(std::size_t) k]);
    out.key = best;
    out.correlation = out.scores[(std::size_t) bestIndex];
    out.margin = out.correlation - other;
    out.confidence = std::clamp (out.margin * 4.0f, 0.0f, 1.0f);
    // a single note or one held chord tells no key (as the loop detector's rule, round 190kx): at least
    // `minPitchClasses` pitch classes of 5 % each and `minChords` different sets of the three strongest per frame
    int strong = 0;
    for (const auto v : out.chroma)
        strong += v >= 0.05f ? 1 : 0;
    if (strong < o.minPitchClasses || (int) chords.size() < o.minChords)
        out.confidence = std::min (out.confidence, o.sureConfidence * 0.5f);
    out.sure = out.confidence >= o.sureConfidence;
    return out;
}

keyfollow::Detection asDetection (const Result& r)
{
    keyfollow::Detection d;
    d.key = r.key;
    d.correlation = r.correlation;
    d.margin = r.margin;
    d.sure = r.sure;
    d.chroma.assign (r.chroma.begin(), r.chroma.end());
    return d;
}

// --- round 190zk-C ------------------------------------------------------------------------------------------------------
keyfollow::LoopKey related (const keyfollow::LoopKey& key, Relation relation) noexcept
{
    const auto at = [] (int v) { return ((v % 12) + 12) % 12; };
    switch (relation)
    {
        case Relation::relative: return { at (key.root + (key.minor ? 3 : 9)), ! key.minor };
        case Relation::fifthUp: return { at (key.root + 7), key.minor };
        case Relation::fifthDown: return { at (key.root + 5), key.minor };
        case Relation::parallel: return { key.root, ! key.minor };
    }
    return key;
}

const char* relationName (Relation relation) noexcept
{
    switch (relation)
    {
        case Relation::relative: return "relative";
        case Relation::fifthUp: return "fifth up";
        case Relation::fifthDown: return "fifth down";
        case Relation::parallel: return "parallel";
    }
    return "";
}

std::vector<Alternative> alternatives (const Result& r, const keyfollow::LoopKey& shown, int count, float spread)
{
    std::vector<Alternative> out;
    if (! r.key || count <= 0)
        return out;
    const auto scoreOf = [&r] (const keyfollow::LoopKey& k) { return r.scores[(std::size_t) ((k.minor ? 12 : 0) + ((k.root % 12) + 12) % 12)]; };
    const auto base = scoreOf (shown);
    for (const auto rel : { Relation::relative, Relation::fifthUp, Relation::fifthDown, Relation::parallel })
    {
        Alternative a;
        a.key = related (shown, rel);
        a.relation = rel;
        a.correlation = scoreOf (a.key);
        a.closeness = spread > 0.0f ? std::clamp (1.0f - (base - a.correlation) / spread, 0.0f, 1.0f) : 0.0f;
        out.push_back (a);
    }
    // (stable: equal correlations keep the order above, the usual confusions first)
    std::stable_sort (out.begin(), out.end(), [] (const Alternative& a, const Alternative& b) { return a.correlation > b.correlation; });
    if ((int) out.size() > count)
        out.resize ((std::size_t) count);
    return out;
}

std::vector<Section> sections (const features::Mono& audio, double sectionSeconds, const Options& options, const features::Cancelled& cancelled)
{
    std::vector<Section> out;
    if (! (audio.sampleRate > 0.0) || ! (sectionSeconds > 0.0) || audio.frames == 0)
        return out;
    const auto total = (double) audio.frames / audio.sampleRate;
    auto n = (int) std::floor (total / sectionSeconds);
    if (total - n * sectionSeconds >= 0.5 * sectionSeconds)
        ++n;
    if (n < 2)
        return out;
    auto o = options;
    o.maxSeconds = sectionSeconds * 1.5 + 1.0;
    for (int i = 0; i < n; ++i)
    {
        if (cancelled && cancelled())
            return {};
        Section s;
        s.start = i * sectionSeconds;
        s.seconds = i + 1 < n ? sectionSeconds : total - s.start;
        const auto from = std::min (audio.frames, (std::size_t) std::llround (s.start * audio.sampleRate));
        const auto to = std::min (audio.frames, (std::size_t) std::llround ((s.start + s.seconds) * audio.sampleRate));
        features::Mono part { audio.left + from, audio.right != nullptr ? audio.right + from : nullptr, to - from, audio.sampleRate };
        const auto k = detect (part, o, cancelled);
        s.key = k.key;
        s.confidence = k.confidence;
        s.sure = k.sure;
        out.push_back (s);
    }
    return out;
}
} // namespace lynx::keydetect
