// Round 190xy (issue #367): the audio clip tools "Tame sibilance..." and "Level the clip..." (core/ClipTools.h).
//   - synthetic "s" / "sh" bursts on a voiced tone (and quiet hiss in the pauses, which must not count): detection
//     precision / recall per burst and per frame;
//   - LYNX's own speech voice (core/Speech.h) saying words with and without esses: the words with an ess are found,
//     the others are left alone;
//   - levelling: phrases 20 dB apart ridden to the target; the error is measured on the processed audio again;
//   - the lane: what the engine plays (clipenv::gainAt) is within the tolerance of the wanted dips; boosts move into the
//     clip volume; an existing lane is kept under the new dips.
// LYNX_190XY_REPORT=1 prints the figures (the round's report).
#include "core/ClipEnvelope.h"
#include "core/ClipTools.h"
#include "core/Speech.h"

namespace c190xy
{
struct Rng
{
    std::uint32_t s = 190u;
    float next() noexcept // −1..1
    {
        s = s * 1664525u + 1013904223u;
        return (float) ((double) (s >> 8) / 8388608.0 - 1.0);
    }
};

// a 2nd-order band pass (RBJ, constant peak gain) for shaping noise
struct Bp
{
    double b0 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Bp (double hz, double q, double rate)
    {
        const auto w = 2.0 * 3.14159265358979 * hz / rate, alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
        b0 = alpha / a0;
        b2 = -alpha / a0;
        a1 = -2.0 * std::cos (w) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    float run (float x) noexcept
    {
        const auto y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        return (float) y;
    }
};

struct Burst
{
    double start, end;
    bool sibilant; // an ess to find (false: a distractor that must not be found)
};

// 12 s at 44.1 kHz: a voiced "vowel" tone (150 Hz with harmonics to ~3 kHz, about −15 dBFS RMS) in four phrases, and
// bursts of band-passed noise (esses round 6.5 kHz, shes round 4.5 kHz), 25…160 ms:
//  - 10 esses where the voice stops for them (as speech does), 6…20 dB under the vowel: to find;
//  - 6 esses over the held vowel (singing, a bleed), 4…10 dB under it: to find;
//  The last phrase (9.2…11.6 s, three esses over the vowel) is 18 dB quieter than the rest.
//  - not esses, never to find: 2 quiet esses (32 dB under the vowel on their own, 28 dB under it on the tone: nothing to
//    tame), a breath-like low noise (0.3…1.2 kHz) in a pause, and a hiss at −66 dBFS everywhere.
struct Take
{
    std::vector<float> audio;
    std::vector<Burst> bursts;
    double rate = 44100.0;
};

Take synthetic()
{
    Take t;
    const auto n = (std::size_t) (12.0 * t.rate);
    t.audio.assign (n, 0.0f);
    Rng rng;
    const std::pair<double, double> phrases[] { { 0.3, 2.6 }, { 3.0, 5.4 }, { 6.1, 8.7 }, { 9.2, 11.6 } };
    // start, length, centre Hz, level under the vowel (dB), over the vowel (else the vowel stops), to find
    struct Spec { double at, length, hz, under; bool over, sib; };
    const Spec specs[] {
        { 0.5, 0.12, 6500, 6, false, true },   { 1.1, 0.06, 7000, 10, false, true }, { 1.8, 0.16, 6000, 14, false, true },
        { 2.3, 0.03, 8000, 8, false, true },   { 3.2, 0.10, 4500, 6, false, true },  { 3.9, 0.08, 6500, 20, false, true },
        { 4.6, 0.14, 7500, 12, false, true },  { 5.1, 0.05, 6500, 16, false, true }, { 6.3, 0.09, 6500, 10, false, true },
        { 7.0, 0.12, 5500, 18, false, true },
        { 7.8, 0.06, 7000, 4, true, true },    { 8.3, 0.11, 6500, 8, true, true },   { 9.4, 0.15, 6500, 6, true, true },
        { 10.0, 0.07, 7000, 10, true, true },  { 10.6, 0.10, 7500, 4, true, true },  { 11.2, 0.04, 6500, 8, true, true },
        { 1.45, 0.08, 6500, 32, false, false }, { 4.2, 0.08, 6500, 28, true, false }, // quiet: nothing to tame
        { 5.6, 0.25, 700, 6, false, false },  // a breath in a pause (low noise)
    };
    // the vowel (silent where an ess replaces it: 5 ms fades)
    std::vector<float> vowelGain (n, 1.0f);
    for (const auto& sp : specs)
        if (! sp.over && sp.hz > 2000.0)
        {
            const auto first = (std::size_t) (sp.at * t.rate), count = (std::size_t) (sp.length * t.rate);
            for (std::size_t k = 0; k < count && first + k < n; ++k)
                vowelGain[first + k] = 1.0f - (float) std::min ({ 1.0, (double) k / (0.005 * t.rate), (double) (count - k) / (0.005 * t.rate) });
        }
    double phase = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto s = (double) i / t.rate;
        auto inPhrase = false;
        for (const auto& [a, b] : phrases)
            inPhrase = inPhrase || (s >= a && s < b);
        float v = 0.0f;
        if (inPhrase)
        {
            phase += 150.0 * (1.0 + 0.03 * std::sin (2.0 * 3.14159265 * 0.7 * s)) / t.rate;
            for (int h = 1; h <= 20; ++h)
                v += (float) (std::sin (2.0 * 3.14159265358979 * phase * h) / (double) (h * h));
            v *= 0.125f * vowelGain[i];
        }
        t.audio[i] = v + 0.0005f * rng.next(); // hiss ≈ −66 dBFS RMS
    }
    // the vowel's RMS (for the levels under it)
    const auto vowelRms = 0.125 * std::sqrt (0.5 * (1.0 + 1.0 / 16.0 + 1.0 / 81.0 + 1.0 / 256.0 + 1.0 / 625.0 + 1.0 / 1296.0));
    for (const auto& sp : specs)
    {
        Bp bp (sp.hz, 1.2, t.rate), bp2 (sp.hz * 1.25, 1.2, t.rate);
        // (the two band passes on white noise of RMS 0.577: about 0.41 × that; scaled to the wanted RMS)
        const auto gain = (float) (vowelRms * std::pow (10.0, -sp.under / 20.0) / (0.577 * 0.41));
        const auto first = (std::size_t) (sp.at * t.rate), count = (std::size_t) (sp.length * t.rate);
        for (std::size_t k = 0; k < count && first + k < n; ++k)
        {
            const auto edge = std::min ({ 1.0, (double) k / (0.005 * t.rate), (double) (count - k) / (0.005 * t.rate) });
            const auto x = rng.next();
            t.audio[first + k] += (float) edge * gain * (bp.run (x) + 0.7f * bp2.run (x));
        }
        t.bursts.push_back ({ sp.at, sp.at + sp.length, sp.sib });
    }
    // the last phrase sung 18 dB quieter, its esses with it: they are judged against that phrase, not the loud ones
    for (auto i = (std::size_t) (9.0 * t.rate); i < (std::size_t) (11.8 * t.rate) && i < n; ++i)
        t.audio[i] *= 0.125893f;
    return t;
}

struct Score
{
    int found = 0, missed = 0, falseRegions = 0, distractorHits = 0;
    double framePrecision = 0.0, frameRecall = 0.0;
    double precision() const noexcept { return found + falseRegions > 0 ? (double) found / (double) (found + falseRegions) : 1.0; }
    double recall() const noexcept { return found + missed > 0 ? (double) found / (double) (found + missed) : 1.0; }
};

Score score (const std::vector<lynx::cliptools::Region>& regions, const std::vector<Burst>& truth, const lynx::cliptools::SibilanceFeatures& f,
             float sensitivity)
{
    Score s;
    const auto overlap = [] (double a0, double a1, double b0, double b1) { return std::max (0.0, std::min (a1, b1) - std::max (a0, b0)); };
    for (const auto& b : truth)
    {
        auto hit = false;
        for (const auto& r : regions)
            hit = hit || overlap (r.start, r.end, b.start, b.end) > 0.0;
        if (b.sibilant)
            (hit ? s.found : s.missed)++;
        else if (hit)
            ++s.distractorHits;
    }
    for (const auto& r : regions)
    {
        auto real = false;
        for (const auto& b : truth)
            real = real || (b.sibilant && overlap (r.start, r.end, b.start - 0.01, b.end + 0.01) > 0.0);
        if (! real)
            ++s.falseRegions;
    }
    // per frame: counted frames inside an ess (±1 frame) / all counted; ess frames counted / all ess frames
    int tp = 0, fp = 0, fn = 0;
    for (std::size_t i = 0; i < f.size(); ++i)
    {
        const auto t0 = (double) i * f.hopSeconds, t1 = t0 + f.hopSeconds;
        auto inside = false, core = false;
        for (const auto& b : truth)
            if (b.sibilant)
            {
                inside = inside || overlap (t0, t1, b.start - f.hopSeconds, b.end + f.hopSeconds) > 0.0;
                core = core || (t0 >= b.start + f.hopSeconds && t1 <= b.end - f.hopSeconds);
            }
        const auto counted = lynx::cliptools::sibilantFrame (f, i, sensitivity);
        if (counted && inside)
            ++tp;
        else if (counted)
            ++fp;
        if (core && ! counted)
            ++fn;
    }
    s.framePrecision = tp + fp > 0 ? (double) tp / (double) (tp + fp) : 1.0;
    s.frameRecall = tp + fn > 0 ? (double) tp / (double) (tp + fn) : 1.0;
    return s;
}

bool report() { return std::getenv ("LYNX_190XY_REPORT") != nullptr; }
} // namespace c190xy

TEST (c190xy_sibilance_threshold_follows_the_sensitivity)
{
    using namespace lynx::cliptools;
    CHECK (std::abs (ratioThreshold (0.0f) - 0.6f) < 1e-5f && std::abs (ratioThreshold (100.0f) - 0.15f) < 1e-5f);
    CHECK (std::abs (ratioThreshold (50.0f) - 0.3f) < 1e-5f);
    CHECK (ratioThreshold (80.0f) < ratioThreshold (20.0f));
    CHECK (ratioThreshold (std::nanf ("")) == ratioThreshold (50.0f) && ratioThreshold (-5.0f) == ratioThreshold (0.0f));
}

TEST (c190xy_synthetic_esses_on_a_tone_are_found)
{
    using namespace lynx::cliptools;
    const auto take = c190xy::synthetic();
    const auto f = analyseSibilance ({ take.audio.data(), nullptr, (std::int64_t) take.audio.size(), take.rate });
    CHECK (! f.cancelled && f.size() == (take.audio.size() + 220) / 221);
    CHECK (std::abs (f.hopSeconds - 221.0 / 44100.0) < 1e-12);
    const SibilanceOptions o;
    const auto regions = findSibilance (f, o);
    const auto s = c190xy::score (regions, take.bursts, f, o.sensitivity);
    if (c190xy::report())
        std::printf ("  [190xy] synthetic (16 esses: 10 alone, 6 over the vowel; not esses: 2 quiet ones, a breath, hiss), sensitivity %.0f: "
                     "esses found %d / missed %d, false regions %d, non-esses hit %d -> precision %.3f recall %.3f; frames precision %.3f recall %.3f; %d regions\n",
                     (double) o.sensitivity, s.found, s.missed, s.falseRegions, s.distractorHits, s.precision(), s.recall(), s.framePrecision, s.frameRecall,
                     (int) regions.size());
    CHECK (s.recall() >= 0.9);
    CHECK (s.precision() >= 0.95);
    CHECK (s.distractorHits == 0); // (the quiet esses, the breath and the hiss are not to tame)
    CHECK (s.framePrecision >= 0.9);
    // each region is at least 10 ms, ordered, apart, and dips between half and the whole depth
    for (std::size_t i = 0; i < regions.size(); ++i)
    {
        CHECK (regions[i].end - regions[i].start >= 2 * f.hopSeconds - 1e-9);
        CHECK (regions[i].dipDb >= 0.5f * o.depthDb - 1e-4f && regions[i].dipDb <= o.depthDb + 1e-4f);
        if (i > 0)
            CHECK (regions[i].start > regions[i - 1].end);
    }
    // lower sensitivity finds fewer, never more
    SibilanceOptions shy = o;
    shy.sensitivity = 10.0f;
    CHECK (findSibilance (f, shy).size() <= regions.size());
    if (c190xy::report())
        for (const auto sens : { 0.0f, 20.0f, 35.0f, 65.0f, 80.0f, 100.0f })
        {
            SibilanceOptions x = o;
            x.sensitivity = sens;
            const auto r = findSibilance (f, x);
            const auto sx = c190xy::score (r, take.bursts, f, sens);
            std::printf ("  [190xy]   sensitivity %.0f: precision %.3f recall %.3f (frames %.3f / %.3f), non-esses hit %d\n", (double) sens, sx.precision(), sx.recall(),
                         sx.framePrecision, sx.frameRecall, sx.distractorHits);
        }
}

TEST (c190xy_quiet_hiss_and_a_plain_tone_are_not_esses)
{
    using namespace lynx::cliptools;
    const double rate = 48000.0;
    std::vector<float> audio ((std::size_t) (3.0 * rate));
    c190xy::Rng rng;
    for (std::size_t i = 0; i < audio.size(); ++i)
    {
        const auto s = (double) i / rate;
        audio[i] = s < 1.5 ? 0.3f * (float) std::sin (2.0 * 3.14159265 * 440.0 * s) : 0.0008f * rng.next(); // a tone, then hiss alone
    }
    const auto f = analyseSibilance ({ audio.data(), nullptr, (std::int64_t) audio.size(), rate });
    CHECK (findSibilance (f, {}).empty());
    SibilanceOptions eager;
    eager.sensitivity = 100.0f;
    CHECK (findSibilance (f, eager).empty()); // (the hiss alone sits 50 dB under the tone: the gate)
    // silence and nothing
    std::vector<float> none (4800, 0.0f);
    CHECK (findSibilance (analyseSibilance ({ none.data(), nullptr, 4800, rate }), eager).empty());
    CHECK (analyseSibilance ({ nullptr, nullptr, 0, rate }).size() == 0);
    // a rate too low for the band: nothing counts
    std::vector<float> low (8000, 0.1f);
    CHECK (findSibilance (analyseSibilance ({ low.data(), nullptr, 8000, 8000.0 }), eager).empty());
}

TEST (c190xy_stereo_reverse_and_cancel)
{
    using namespace lynx::cliptools;
    const auto take = c190xy::synthetic();
    const auto mono = analyseSibilance ({ take.audio.data(), nullptr, (std::int64_t) take.audio.size(), take.rate });
    const auto stereo = analyseSibilance ({ take.audio.data(), take.audio.data(), (std::int64_t) take.audio.size(), take.rate });
    CHECK (stereo.size() == mono.size() && findSibilance (stereo, {}) == findSibilance (mono, {}));
    // backwards: the same esses, mirrored
    auto back = mono;
    reverse (back);
    const auto forward = findSibilance (mono, {}), mirrored = findSibilance (back, {});
    CHECK (forward.size() == mirrored.size());
    if (! forward.empty() && forward.size() == mirrored.size())
    {
        const auto total = (double) mono.size() * mono.hopSeconds;
        CHECK (std::abs ((total - forward.front().end) - mirrored.back().start) < 0.011);
    }
    // a cancel stops at the first progress call
    int calls = 0;
    const auto cut = analyseSibilance ({ take.audio.data(), nullptr, (std::int64_t) take.audio.size(), take.rate }, [&calls] (double) { ++calls; return false; });
    CHECK (cut.cancelled && calls == 1);
    const auto cutLevel = analyseLevel ({ take.audio.data(), nullptr, (std::int64_t) take.audio.size(), take.rate }, [] (double) { return false; });
    CHECK (cutLevel.cancelled);
    double last = -1.0;
    auto rising = true;
    analyseLevel ({ take.audio.data(), nullptr, (std::int64_t) take.audio.size(), take.rate }, [&] (double p) { rising = rising && p > last && p <= 1.0; last = p; return true; });
    CHECK (rising && last > 0.8);
}

TEST (c190xy_speech_voice_words_with_esses)
{
    // LYNX's own speech voice: words with an S / SH / Z sound, and words without one, a pause between them
    using namespace lynx::cliptools;
    const char* withEss[] { "sun", "mass", "see", "shop", "this", "passing", "rose", "sister" };
    const char* without[] { "moon", "lamb", "low", "rain", "blue", "door", "mother", "hello" };
    std::vector<float> audio;
    std::vector<c190xy::Burst> words;
    const double rate = 44100.0;
    lynx::speech::Settings settings;
    settings.personality = 0;
    settings.pitch = 120;
    for (int i = 0; i < 8; ++i)
        for (const auto* word : { withEss[i], without[i] })
        {
            settings.text = word;
            const auto r = lynx::speech::render (settings, rate);
            const auto start = (double) audio.size() / rate;
            audio.insert (audio.end(), r.samples.begin(), r.samples.end());
            words.push_back ({ start, (double) audio.size() / rate, word == withEss[i] });
            audio.insert (audio.end(), (std::size_t) (0.35 * rate), 0.0f);
        }
    const auto f = analyseSibilance ({ audio.data(), nullptr, (std::int64_t) audio.size(), rate });
    const auto regions = findSibilance (f, {});
    int sibWords = 0, sibFound = 0, plainWords = 0, plainHit = 0, regionsInEssWords = 0;
    for (const auto& w : words)
    {
        auto hit = false;
        for (const auto& r : regions)
            hit = hit || (r.end > w.start && r.start < w.end);
        if (c190xy::report() && hit != w.sibilant)
        {
            const auto pair = (std::size_t) (&w - words.data()) / 2;
            const char* name = w.sibilant ? withEss[pair] : without[pair];
            std::printf ("  [190xy]   speech: \"%s\" at %.2f s %s\n", name, w.start, hit ? "hit" : "missed");
        }
        if (w.sibilant)
        {
            ++sibWords;
            sibFound += hit ? 1 : 0;
        }
        else
        {
            ++plainWords;
            plainHit += hit ? 1 : 0;
        }
    }
    for (const auto& r : regions)
        for (const auto& w : words)
            if (w.sibilant && r.end > w.start && r.start < w.end)
            {
                ++regionsInEssWords;
                break;
            }
    const auto precision = regions.empty() ? 1.0 : (double) regionsInEssWords / (double) regions.size();
    const auto recall = (double) sibFound / (double) sibWords;
    if (c190xy::report())
        std::printf ("  [190xy] speech voice (8 words with an ess, 8 without): ess words found %d / %d, plain words hit %d / %d, regions %d "
                     "(%d in ess words) -> precision %.3f recall %.3f\n",
                     sibFound, sibWords, plainHit, plainWords, (int) regions.size(), regionsInEssWords, precision, recall);
    CHECK (recall >= 0.75);
    CHECK (precision >= 0.85);
    CHECK (plainHit <= 1);
}

TEST (c190xy_levelling_rides_phrases_to_the_target)
{
    using namespace lynx::cliptools;
    // four phrases of a voiced tone at −30, −14, −22 and −10 dBFS, pauses of 0.3 s and 1.5 s between
    const double rate = 48000.0;
    std::vector<float> audio ((std::size_t) (14.0 * rate), 0.0f);
    struct P { double a, b, db; };
    const P phrases[] { { 0.5, 3.0, -30 }, { 3.3, 6.0, -14 }, { 7.5, 10.0, -22 }, { 10.3, 13.5, -10 } };
    c190xy::Rng rng;
    for (std::size_t i = 0; i < audio.size(); ++i)
    {
        const auto s = (double) i / rate;
        float v = 0.0002f * rng.next();
        for (const auto& p : phrases)
            if (s >= p.a && s < p.b)
            {
                const auto syll = 0.75 + 0.25 * std::sin (2.0 * 3.14159265 * 3.0 * s); // syllables: ±2.5 dB
                v += (float) (std::pow (10.0, p.db / 20.0) * 1.41 * syll * std::sin (2.0 * 3.14159265 * 200.0 * s));
            }
        audio[i] = v;
    }
    const AudioView view { audio.data(), nullptr, (std::int64_t) audio.size(), rate };
    const auto f = analyseLevel (view);
    CHECK (! f.cancelled && f.size() == audio.size() / 960 + (audio.size() % 960 != 0 ? 1 : 0));
    const auto before = shortTerm (f);
    CHECK (before.integratedLufs > -30.0f && before.integratedLufs < -10.0f);
    LevelOptions o;
    o.targetLufs = -18.0f;
    o.rangeDb = 9.0f;
    o.smoothMs = 300.0f;
    const auto ride = levelRide (before, o);
    CHECK (ride.size() == f.size());
    auto inRange = true;
    for (auto v : ride)
        inRange = inRange && std::abs (v) <= o.rangeDb + 1e-4f;
    CHECK (inRange);
    const auto errBefore = levelError (f, before, {}, o.targetLufs);
    const auto errAfter = levelError (f, before, ride, o.targetLufs);
    // measured again on the processed audio (the ride applied sample by sample, as the engine plays it)
    std::vector<float> out (audio);
    const auto curve = levelCurve (ride, f.hopSeconds);
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] *= std::pow (10.0f, curve.at ((double) i / rate) / 20.0f);
    const auto again = shortTerm (analyseLevel ({ out.data(), nullptr, (std::int64_t) out.size(), rate }));
    double sum = 0.0;
    int count = 0;
    double phraseMean[4] {};
    int phraseCount[4] {};
    for (std::size_t k = 0; k < again.size(); ++k)
        if (levelVoiced (before, k))
        {
            sum += std::abs (again.lufs[k] - o.targetLufs);
            ++count;
            const auto s = ((double) k + 0.5) * f.hopSeconds;
            for (int p = 0; p < 4; ++p)
                if (s >= phrases[p].a + 0.4 && s < phrases[p].b - 0.4)
                {
                    phraseMean[p] += again.lufs[k];
                    ++phraseCount[p];
                }
        }
    const auto errAudio = count > 0 ? sum / count : 99.0;
    double after[4] {};
    for (int p = 0; p < 4; ++p)
        after[p] = phraseCount[p] > 0 ? phraseMean[p] / phraseCount[p] : 0.0;
    const auto spreadBefore = 20.0; // (−30 … −10 dBFS)
    const auto spreadAfter = std::max ({ after[0], after[1], after[2], after[3] }) - std::min ({ after[0], after[1], after[2], after[3] });
    if (c190xy::report())
        for (int p = 0; p < 4; ++p)
            std::printf ("  [190xy]   phrase %d (%.0f dBFS): %.1f LUFS after\n", p + 1, phrases[p].db, after[p]);
    if (c190xy::report())
        std::printf ("  [190xy] levelling 4 phrases (-30/-14/-22/-10 dBFS), target %.0f LUFS, range +-%.0f dB: mean |error| before %.2f LU, after %.2f LU "
                     "(steps) / %.2f LU (processed audio); phrase spread %.1f -> %.1f dB; clip loudness %.1f -> %.1f LUFS\n",
                     (double) o.targetLufs, (double) o.rangeDb, (double) errBefore, (double) errAfter, errAudio, spreadBefore, spreadAfter,
                     (double) before.integratedLufs, (double) again.integratedLufs);
    CHECK (errAfter < 0.5f * errBefore);
    CHECK (errAudio < 3.0);
    // the three phrases the range reaches end within 1 LU of the target; the quiet one is raised by the whole range
    CHECK (std::abs (after[1] - o.targetLufs) < 1.0 && std::abs (after[2] - o.targetLufs) < 1.0 && std::abs (after[3] - o.targetLufs) < 1.0);
    CHECK (after[0] < o.targetLufs - 1.0 && spreadAfter < 0.5 * spreadBefore);
    // the long pause (1.5 s) is not raised more than the smoothing time away from the voice; nothing at all when
    // everything is silent
    for (std::size_t k = 0; k < ride.size(); ++k)
    {
        const auto s = ((double) k + 0.5) * f.hopSeconds;
        if (s > 6.6 && s < 6.9)
            CHECK (ride[k] <= 1e-4f);
    }
    std::vector<float> silent (48000, 0.0f);
    const auto quiet = levelRide (shortTerm (analyseLevel ({ silent.data(), nullptr, 48000, rate })), o);
    CHECK (std::all_of (quiet.begin(), quiet.end(), [] (float v) { return v == 0.0f; }));
    // a gain on every step lowers the short-term loudness by as much
    std::vector<float> minus6 (f.size(), -6.0f);
    const auto lower = shortTerm (f, minus6);
    CHECK (std::abs ((lower.integratedLufs - before.integratedLufs) + 6.0f) < 0.05f);
    // the K-weighting is BS.1770's: a 1 kHz sine of −20 dBFS RMS in one channel reads −20.0 LUFS (its +0.69 dB at 1 kHz
    // cancels the −0.691)
    std::vector<float> sine (96000);
    for (std::size_t i = 0; i < sine.size(); ++i)
        sine[i] = (float) (0.1 * 1.41421356 * std::sin (2.0 * 3.14159265358979 * 1000.0 * (double) i / rate));
    const auto k = shortTerm (analyseLevel ({ sine.data(), nullptr, 96000, rate }));
    CHECK (std::abs (k.integratedLufs + 20.0f) < 0.1f);
}

TEST (c190xy_lane_plays_the_wanted_dips)
{
    using namespace lynx::cliptools;
    // two esses: 6 dB and 3 dB, 5 ms attack, 40 ms release, over 2 s; one tick = 0.5 ms
    std::vector<Region> regions { { 0.40, 0.52, 6.0f }, { 1.20, 1.25, 3.0f } };
    SibilanceOptions o;
    const auto curve = sibilanceCurve (regions, o, 2.0);
    CHECK (curve.db.size() == 2001);
    CHECK (curve.at (0.30) == 0.0f && std::abs (curve.at (0.45) + 6.0f) < 1e-5f && std::abs (curve.at (0.4 - 0.0025) + 3.0f) < 0.05f);
    CHECK (std::abs (curve.at (0.52 + 0.02) + 3.0f) < 0.05f && curve.at (0.60) == 0.0f && std::abs (curve.at (1.22) + 3.0f) < 1e-5f);
    const std::int64_t first = 1000, last = first + 4000; // (the clip's content: ticks 1000 … 5000)
    const auto secondsOf = [&] (double tick) { return (tick - (double) first) * 0.0005; };
    const auto plan = planToLane ({}, first, last, [&] (double tick) { return curve.at (secondsOf (tick)); }, 2.0, 0.1f);
    CHECK (plan.boostDb == 0.0f && std::abs (plan.lowestDb + 6.0f) < 0.01f);
    CHECK (plan.points.size() >= 6 && plan.points.size() <= 24);
    CHECK (plan.points.front().tick == first && plan.points.back().tick == last);
    lynx::ClipEnvelope env;
    env.volume = plan.points;
    auto worst = 0.0f;
    for (double t = (double) first; t <= (double) last; t += 1.0)
    {
        const auto played = 20.0f * std::log10 (std::max (1e-6f, lynx::clipenv::gainAt (env, t)));
        worst = std::max (worst, std::abs (played - curve.at (secondsOf (t))));
    }
    if (c190xy::report())
        std::printf ("  [190xy] lane: %d points for 2 dips over 2 s, worst error as played %.3f dB\n", (int) plan.points.size(), (double) worst);
    CHECK (worst < 0.12f);
    // value <-> dB
    CHECK (valueOfDb (0.0f) == 1.0f && valueOfDb (3.0f) == 1.0f && std::abs (dbOfValue (valueOfDb (-6.0f)) + 6.0f) < 1e-3f);
    CHECK (std::abs (dbOfValue (valueOfDb (-24.0f)) + 24.0f) < 1e-2f && dbOfValue (0.0f) == -100.0f);
}

TEST (c190xy_boosts_go_to_the_clip_volume_and_old_lanes_stay)
{
    using namespace lynx::cliptools;
    // a ride from +4 dB to −2 dB: the clip volume takes +4, the lane the rest (0 … −6)
    const auto plan = planToLane ({}, 0, 1000, [] (double t) { return (float) (4.0 - 6.0 * t / 1000.0); }, 1.0, 0.05f);
    CHECK (std::abs (plan.boostDb - 4.0f) < 1e-3f && std::abs (plan.lowestDb + 6.0f) < 1e-3f);
    CHECK (std::abs (dbOfValue (plan.points.front().value)) < 1e-3f);
    CHECK (std::abs (raisedGain (1.0f, plan.boostDb) - std::pow (10.0f, 0.2f)) < 1e-4f);
    CHECK (raisedGain (60.0f, 12.0f) <= std::pow (10.0f, 1.8f) + 1e-3f && raisedGain (1.0f, -200.0f) > 0.0f);
    // the clip's own lane (a −3 dB step in the middle) stays under a new dip
    std::vector<lynx::AutomationPoint> old (3);
    old[0].tick = 0;
    old[0].value = 1.0f;
    old[1].tick = 500;
    old[1].value = valueOfDb (-3.0f);
    old[2].tick = 1000;
    old[2].value = valueOfDb (-3.0f);
    const auto both = planToLane (old, 0, 1000, [] (double t) { return t >= 700.0 && t <= 800.0 ? -6.0f : 0.0f; }, 1.0, 0.05f);
    lynx::ClipEnvelope env;
    env.volume = both.points;
    const auto dbAt = [&] (double t) { return 20.0f * std::log10 (lynx::clipenv::gainAt (env, t)); };
    CHECK (std::abs (dbAt (600.0) - 20.0f * std::log10 (lynx::clipenv::gainAt (lynx::ClipEnvelope { old, {}, 1 }, 600.0))) < 0.06f);
    CHECK (std::abs (dbAt (750.0) + 9.0f) < 0.06f && std::abs (dbAt (900.0) + 3.0f) < 0.06f);
    CHECK (both.boostDb == 0.0f);
}
