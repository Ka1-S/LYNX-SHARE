// Round 190zu-B (0.1.35 engine part 10, 190zq owner decision 3): General's percussive law at revision 23, made "nothing worse";
// the attack detector and the splice made cheaper, exactly.

namespace stretch190zub
{
// The attack detector as it was before round 190zu-B (TimeStretch.cpp at bab6425adb), the reference of the exact rewrite
struct ReferenceEnvelope
{
    static constexpr int hop = 16, width = 64;
    std::vector<float> rms;

    explicit ReferenceEnvelope (const std::vector<float>& x)
    {
        const auto n = (long) x.size();
        rms.resize ((std::size_t) (n / hop + 1));
        for (std::size_t k = 0; k < rms.size(); ++k)
        {
            const auto from = (long) k * hop - width / 2;
            double e = 0.0;
            for (long i = std::max (0L, from); i < std::min (n, from + width); ++i)
                e += (double) x[(std::size_t) i] * x[(std::size_t) i];
            rms[k] = (float) std::sqrt (e / width);
        }
    }
};

inline std::vector<long> referenceDetectAttacks (const float* mono, long frames, double sampleRate, double minRiseDb)
{
    // An attack = the (high-passed) RMS envelope rising by at least `minRiseDb` within ~3 ms over its level just before, above an
    // absolute floor; at most one per 50 ms (the strongest).
    std::vector<long> found;
    if (frames < 256)
        return found;

    // the envelope of the first difference: attacks carry high frequencies, the low-frequency tail of the previous hit
    // (a kick, a bass) does not mask them
    std::vector<float> slope ((std::size_t) frames);
    slope[0] = mono[0];
    for (long i = 1; i < frames; ++i)
        slope[(std::size_t) i] = mono[i] - mono[i - 1];
    const ReferenceEnvelope env (slope);
    const auto& r = env.rms;
    const auto peak = *std::max_element (r.begin(), r.end());
    if (peak <= 0.0f)
        return found;

    const auto floorLevel = peak * 0.02f; // −34 dB below the loudest moment
    const auto riseFactor = (float) std::pow (10.0, minRiseDb / 20.0);
    const auto ahead = std::max (1L, (long) (sampleRate * 0.003) / ReferenceEnvelope::hop);
    const auto behind = std::max (1L, (long) (sampleRate * 0.010) / ReferenceEnvelope::hop);
    const auto minGap = (long) (sampleRate * 0.05);

    struct Candidate
    {
        long frame;
        float rise;
    };
    std::vector<Candidate> candidates;
    for (long k = behind; k + ahead < (long) r.size(); ++k)
    {
        // level before: the maximum over the previous 10 ms (a decaying tail is not an attack)
        float before = 0.0f;
        for (long j = k - behind; j < k; ++j)
            before = std::max (before, r[(std::size_t) j]);
        const auto after = r[(std::size_t) (k + ahead)];
        if (after < floorLevel)
            continue;
        const auto rise = after / std::max (before, peak * 1e-4f);
        if (rise >= riseFactor)
            candidates.push_back ({ k * ReferenceEnvelope::hop, rise });
    }

    // keep the strongest of each cluster, at least `minGap` apart
    std::sort (candidates.begin(), candidates.end(), [] (const Candidate& a, const Candidate& b) { return a.rise > b.rise; });
    for (const auto& c : candidates)
        if (std::none_of (found.begin(), found.end(), [&] (long f) { return std::abs (f - c.frame) < minGap; }))
            found.push_back (c.frame);
    std::sort (found.begin(), found.end());

    // to the sample: the first 8-frame step whose level reaches half the attack's peak (the time map is exact only at
    // the real start of the attack; the envelope frame can be a few ms early)
    const auto look = (long) (sampleRate * 0.012);
    for (auto& f : found)
    {
        const auto from = std::max (0L, f - (long) (sampleRate * 0.002));
        const auto to = std::min (frames - 8, f + look);
        double peakStep = 0.0;
        for (long i = from; i < to; i += 8)
        {
            double e = 0.0;
            for (long j = i; j < i + 8; ++j)
                e = std::max (e, (double) std::abs (mono[j]));
            peakStep = std::max (peakStep, e);
        }
        for (long i = from; i < to; i += 8)
        {
            double e = 0.0;
            long at = i;
            for (long j = i; j < i + 8; ++j)
                if (std::abs (mono[j]) > e)
                {
                    e = std::abs (mono[j]);
                    at = j;
                }
            if (e >= 0.5 * peakStep)
            {
                f = at;
                break;
            }
        }
    }
    return found;
}

// Test signals: noise hits (a drum loop's stand-in), a harmonic tone with gated notes, the two mixed, silence-ish
inline lynx::SampleData signal190zub (int kind, double rate, double seconds, std::uint32_t seed)
{
    lynx::SampleData s;
    s.sampleRate = rate;
    const auto n = (long) (rate * seconds);
    for (long i = 0; i < n; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const auto t = (double) i / rate;
        const auto noise = (double) (seed >> 8) / 8388608.0 - 1.0;
        const auto hits = 0.6 * std::exp (-60.0 * std::fmod (t, 0.25)) * noise;
        double tone = 0.0;
        for (int h = 1; h <= 5; ++h)
            tone += std::sin (2.0 * 3.141592653589793 * 196.0 * h * t) / h;
        const auto notes = std::fmod (t, 0.25) < 0.18 ? 0.25 * tone : 0.0;
        const auto sparse = 0.5 * std::exp (-60.0 * std::fmod (t, 0.8)) * noise;
        double v = 0.0;
        switch (kind)
        {
            case 0: v = hits; break;
            case 1: v = 0.2 * tone; break;
            case 2: v = notes + sparse; break; // (mostly tonal attacks, a hit now and then: a full mix's stand-in)
            default: v = 1e-6 * noise; break;
        }
        s.left.push_back ((float) v);
        if (kind == 0)
            s.right.push_back ((float) (0.8 * v));
    }
    return s;
}
} // namespace stretch190zub

TEST (stretch190zub_detect_attacks_is_the_reference)
{
    using namespace lynx;
    // the rewrite (one envelope for several thresholds, the squares once, a running maximum, the refinement shared between
    // sets) against the detector as it was: every threshold, rate and signal bit for bit
    int sets = 0, attacks = 0, differ = 0;
    for (const double rate : { 22050.0, 44100.0, 48000.0, 96000.0 })
        for (int kind = 0; kind < 4; ++kind)
        {
            const auto s = stretch190zub::signal190zub (kind, rate, 2.0, 190u + (std::uint32_t) kind);
            std::vector<float> mono (s.left);
            if (! s.right.empty())
                for (std::size_t i = 0; i < mono.size(); ++i)
                    mono[i] = 0.5f * (s.left[i] + s.right[i]);
            const std::vector<double> rises { 9.0, 6.0, 12.0, 3.0 };
            const auto all = stretchdetail::detectAttackSets (mono.data(), (long) mono.size(), rate, rises);
            CHECK (all.size() == rises.size());
            for (std::size_t r = 0; r < rises.size() && r < all.size(); ++r)
            {
                const auto ref = stretch190zub::referenceDetectAttacks (mono.data(), (long) mono.size(), rate, rises[r]);
                const auto one = stretchdetail::detectAttacks (mono.data(), (long) mono.size(), rate, rises[r]);
                ++sets;
                attacks += (int) ref.size();
                differ += (ref != one ? 1 : 0) + (ref != all[r] ? 1 : 0);
            }
            // a short sound and an empty one
            for (const long n : { 0L, 100L, 300L })
                differ += stretch190zub::referenceDetectAttacks (mono.data(), n, rate, 9.0) != stretchdetail::detectAttacks (mono.data(), n, rate, 9.0) ? 1 : 0;
        }
    std::printf ("  detectAttacks: %d sets, %d attacks, %d differ\n", sets, attacks, differ);
    CHECK (attacks > 200);
    CHECK (differ == 0);
}

TEST (stretch190zub_channel_revision_in_the_options)
{
    using namespace lynx;
    SamplerSettings sampler;
    CHECK (stretchOptionsOf (sampler, 22).engineRev == 0);
    CHECK (stretchOptionsOf (sampler, StretchOptions::stretchRev).engineRev == StretchOptions::stretchRev);
    CHECK (StretchOptions::stretchRev == 23);
    CHECK (StretchOptions {} == stretchOptionsOf (sampler, 22)); // (an older channel's options: as before)
    // (the cache keys of the methods the revision does not change stay as they were; General's carry it)
    for (const auto method : { StretchMethod::transients, StretchMethod::mono, StretchMethod::beats, StretchMethod::tones, StretchMethod::texture,
                               StretchMethod::complex })
        CHECK (stretchOptionsKey (stretchOptionsOf (sampler, 22), method) == stretchOptionsKey (stretchOptionsOf (sampler, StretchOptions::stretchRev), method));
    CHECK (stretchOptionsKey (stretchOptionsOf (sampler, 22), StretchMethod::general).empty());
    CHECK (stretchOptionsKey (stretchOptionsOf (sampler, StretchOptions::stretchRev), StretchMethod::general) == (generalPercussiveLaw ? "|r23" : "")); // (round 191a-A: the law off)
    // a channel in one of FL's own stretch modes (an .flp import, the FL pitch panel): its options as before at any revision
    for (const int flMode : { -2, -1, 1, 2, 5, 6, 7, 8, 9 })
    {
        SamplerSettings fl;
        fl.flStretchMode = flMode;
        CHECK (stretchOptionsOf (fl, StretchOptions::stretchRev).engineRev == 0);
        CHECK (stretchOptionsOf (fl, StretchOptions::stretchRev) == stretchOptionsOf (fl, 22));
    }
}

TEST (stretch190zub_flatness_meter)
{
    using namespace lynx;
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto noise = stretch190zub::signal190zub (0, rate, 1.0, 7u);
        const auto tone = stretch190zub::signal190zub (1, rate, 1.0, 7u);
        warpengine::FlatnessMeter meter (rate);
        const auto hit = meter.at (noise.left.data(), (long) noise.left.size(), 0);
        const auto tonal = meter.at (tone.left.data(), (long) tone.left.size(), (long) (rate * 0.3));
        CHECK (hit >= 0.03);
        CHECK (tonal <= 0.003);
        CHECK (meter.at (noise.left.data(), (long) noise.left.size(), 0) == hit); // (the same frame, the same value)
    }
}

TEST (stretch190zub_general_percussive_law)
{
    using namespace lynx;
    SamplerSettings s;
    const auto now = stretchOptionsOf (s, StretchOptions::stretchRev), before = stretchOptionsOf (s, 22);
    const auto rms = [] (const std::vector<float>& x) {
        double e = 0.0;
        for (const auto v : x)
            e += (double) v * v;
        return std::sqrt (e / (double) std::max<std::size_t> (1, x.size()));
    };
    for (const double rate : { 44100.0, 48000.0 })
    {
        const auto hits = stretch190zub::signal190zub (0, rate, 3.0, 11u);  // (a drum loop: every attack a hit)
        const auto tone = stretch190zub::signal190zub (1, rate, 3.0, 11u);  // (no attacks)
        const auto mixed = stretch190zub::signal190zub (2, rate, 3.0, 11u); // (mostly tonal attacks: not percussive)
        for (const auto ratio : { 0.5, 0.8, 1.25, 2.0, 0.95, 1.05 })
        {
            const auto inBand = ratio > 0.9 && ratio < 1.1;
            const auto a = timeStretch (hits, ratio, StretchMethod::general, 0.0, before), b = timeStretch (hits, ratio, StretchMethod::general, 0.0, now);
            const auto c = timeStretch (tone, ratio, StretchMethod::general, 0.0, before), d = timeStretch (tone, ratio, StretchMethod::general, 0.0, now);
            const auto e = timeStretch (mixed, ratio, StretchMethod::general, 0.0, before), f = timeStretch (mixed, ratio, StretchMethod::general, 0.0, now);
            CHECK (a != nullptr && b != nullptr && c != nullptr && d != nullptr && e != nullptr && f != nullptr);
            if (a == nullptr || b == nullptr || c == nullptr || d == nullptr || e == nullptr || f == nullptr)
                continue;
            CHECK ((a->left != b->left) == (generalPercussiveLaw && ! inBand)); // (inside 0.9…1.1x: as before; round 191a-A: the law off, as before)
            CHECK (b->left.size() == a->left.size() && b->right.size() == a->right.size());
            CHECK (c->left == d->left);
            CHECK (e->left == f->left);
            // the level (each spliced region's original moved towards the stretched signal's energy there): at least as near
            // the source's as revision 22's (here 0.5x: +2.45 -> +1.42 dB; 2x: -2.24 -> -2.14 dB)
            const auto db = 20.0 * std::log10 (rms (b->left) / rms (hits.left)), was = 20.0 * std::log10 (rms (a->left) / rms (hits.left));
            CHECK (std::abs (db) <= std::abs (was) + 0.02);
            // the same render twice: bit for bit
            const auto again = timeStretch (hits, ratio, StretchMethod::general, 0.0, now);
            CHECK (again != nullptr && again->left == b->left && again->right == b->right);
        }
        // a warp map whose segments stay inside the band: as before; one leaving it: the law
        StretchMap inside { { 0.0, 0.0 }, { rate, rate * 1.05 }, { rate * 3.0, rate * 3.05 } };
        StretchMap outside { { 0.0, 0.0 }, { rate, rate * 1.05 }, { rate * 3.0, rate * 4.05 } };
        const auto m1 = timeStretchMapped (hits, inside, StretchMethod::general, 0.0, before), m2 = timeStretchMapped (hits, inside, StretchMethod::general, 0.0, now);
        const auto m3 = timeStretchMapped (hits, outside, StretchMethod::general, 0.0, before), m4 = timeStretchMapped (hits, outside, StretchMethod::general, 0.0, now);
        CHECK (m1 != nullptr && m2 != nullptr && m3 != nullptr && m4 != nullptr);
        if (m1 != nullptr && m2 != nullptr && m3 != nullptr && m4 != nullptr)
        {
            CHECK (m1->left == m2->left);
            CHECK ((m3->left != m4->left) == generalPercussiveLaw);
            CHECK (m3->left.size() == m4->left.size());
        }
    }
}
