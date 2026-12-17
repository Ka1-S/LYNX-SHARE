// Round 190zv-A (B-LiveAutoFilterLegacy, B-LiveAutoFilter): Live's Auto Filter modulation laws (core/LiveAutoFilter.h) in
// the Peak Controller and the Filter at EffectSlot::engineRev 24, the translator's hidden law, revisions below 24 unchanged.

#include "core/LiveAutoFilter.h"

namespace live190zva
{
// a Peak Controller / Filter slot run over `blocks` blocks of `n` samples of a stereo input, playing from song position 0
struct Out
{
    std::vector<float> l, r;
    std::vector<float> control; // controlOutput (0 / 2) after each block
};
inline Out run (const lynx::EffectSlot& slot, const std::vector<float>& inL, const std::vector<float>& inR, int n, int output = 0,
                const std::vector<lynx::EffectParams>* perBlock = nullptr)
{
    Out o;
    auto fx = lynx::makeEffect (slot);
    if (fx == nullptr)
        return o;
    fx->setEngineRev (slot.engineRev);
    fx->prepare (48000.0);
    fx->reset();
    fx->setPlaying (true);
    std::vector<float> l ((std::size_t) n), r ((std::size_t) n);
    int b = 0;
    for (std::size_t pos = 0; pos + (std::size_t) n <= inL.size(); pos += (std::size_t) n, ++b)
    {
        std::copy (inL.begin() + (std::ptrdiff_t) pos, inL.begin() + (std::ptrdiff_t) pos + n, l.begin());
        std::copy (inR.begin() + (std::ptrdiff_t) pos, inR.begin() + (std::ptrdiff_t) pos + n, r.begin());
        fx->setSongPosition ((double) pos / 48000.0 * 2.0 * (double) lynx::ppq); // 120 BPM: 2 beats a second
        const auto& p = perBlock != nullptr && b < (int) perBlock->size() ? (*perBlock)[(std::size_t) b] : slot.params;
        fx->process (l.data(), r.data(), n, p, 120.0);
        o.l.insert (o.l.end(), l.begin(), l.end());
        o.r.insert (o.r.end(), r.begin(), r.end());
        o.control.push_back (fx->controlOutput (output));
    }
    return o;
}
inline std::vector<float> noise (std::size_t count, std::uint32_t seed)
{
    std::vector<float> v (count);
    for (auto& x : v)
    {
        seed = seed * 1664525u + 1013904223u;
        x = (float) ((double) (seed >> 8) / 8388608.0 - 1.0) * 0.3f;
    }
    return v;
}
// the Peak Controller's LFO period in samples at 120 BPM / 48 kHz for its speed value (PeakController::periodBeats)
inline double periodSamples (float speed)
{
    const auto raw = 200.0 + std::clamp ((double) speed, 0.0, 1.0) * 65336.0;
    return std::max (3.0 / 96.0, (std::pow (1001.0, raw / 65536.0) - 1.0) * 0.128) * 24000.0;
}
} // namespace live190zva

TEST (live190zva_follower_attack_release_and_its_prediction)
{
    using namespace lynx;
    // [MEASURED] the legacy device's follower: attack / release one-pole with the device's ms, then the 36 ms smoother
    liveaf::Follower f;
    f.set (6.0, 200.0, liveaf::legacySmoothMs, 48000.0);
    std::vector<float> half (48, 0.5f), quiet (48, 0.0f);
    f.process (half.data(), half.data(), 48); // 1 ms of a 0.5 level
    CHECK (std::abs (f.level - 0.5 * (1.0 - std::exp (-1.0 / 6.0))) < 1.0e-9);
    for (int k = 0; k < 2000; ++k)
        f.process (half.data(), quiet.data(), 48); // (max of |L|, |R|: 0.5)
    CHECK (std::abs (f.level - 0.5) < 1.0e-9 && std::abs (f.smooth - 0.5) < 1.0e-6);
    // release: 200 ms to 1 / e
    for (int k = 0; k < 200; ++k)
        f.process (quiet.data(), quiet.data(), 48);
    CHECK (std::abs (f.level - 0.5 * std::exp (-1.0)) < 1.0e-6);
    // the prediction n samples on = the smoother run on while the stage before it holds its level
    auto g = f;
    g.release = 0.0; // (held)
    std::vector<float> zeros (256, 0.0f);
    g.process (zeros.data(), zeros.data(), 256);
    CHECK (std::abs (f.predict (256) - g.smooth) < 1.0e-12);
}

TEST (live190zva_legacy_lfo_grid_and_lead)
{
    using namespace lynx;
    // a square's edge at sample 72000 (1.5 s): a straight ramp from +10 to +110 [MEASURED f11, every edge alike]
    const auto square = [] (double m) { return m < 72000.0 ? 1.0 : 0.0; };
    CHECK (liveaf::legacyLfo (square, 72010.0, 48000.0, liveaf::leadFree48) == 1.0);
    CHECK (std::abs (liveaf::legacyLfo (square, 72060.0, 48000.0, liveaf::leadFree48) - 0.5) < 1.0e-12);
    CHECK (liveaf::legacyLfo (square, 72110.0, 48000.0, liveaf::leadFree48) == 0.0);
    // the saws and the synced rate read 90 samples on: the same edge one grid step earlier
    CHECK (std::abs (liveaf::legacyLfo (square, 71960.0, 48000.0, liveaf::leadLate48) - 0.5) < 1.0e-12);
    // a sine: within its sample-to-sample change of the wave 104 samples back (the grid's glide)
    const auto sine = [] (double m) { return std::sin (2.0 * 3.141592653589793 * m / 48000.0); };
    for (const double m : { 1000.0, 23456.0, 40000.5 })
        CHECK (std::abs (liveaf::legacyLfo (sine, m, 48000.0, liveaf::leadFree48) - sine (m - 104.0)) < 0.002);
    // the law's stored values
    CHECK (liveaf::lawOf (liveaf::lawValue (liveaf::legacySynced)) == liveaf::legacySynced && liveaf::lawOf (0.0f) == liveaf::none);
    CHECK (std::abs (liveaf::secondsOf (liveaf::secondsValue (0.2)) - 0.2) < 1.0e-7);
}

TEST (live190zva_svf_is_the_cookbook_filter_at_a_fixed_cutoff)
{
    using namespace lynx;
    const auto x = live190zva::noise (9600, 7u);
    for (const int type : { 0, 1, 2 })
    {
        Biquad b;
        b.filter (48000.0, type, 1000.0, 6.5);
        liveaf::Svf s;
        s.set (48000.0, 1000.0, 6.5);
        double worst = 0.0;
        for (const auto v : x)
            worst = std::max (worst, std::abs ((double) b.process (v, 0) - s.process (v, 0, type)));
        CHECK (worst < 1.0e-6);
    }
}

TEST (live190zva_peak_controller_law_only_from_revision_24)
{
    using namespace lynx;
    auto slot = makeEffectSlot (EffectKind::peakController);
    auto& p = slot.params;
    p[0] = 0.0f, p[1] = 1.0f, p[2] = 0.5f, p[3] = 0.5f, p[4] = 0.0f, p[5] = 1.0f, p[6] = 0.5f, p[7] = 0.3f, p[8] = 0.0f, p[9] = 0.0f;
    p[10] = 0.0f, p[11] = 0.0f;
    const auto inL = live190zva::noise (48000, 3u), inR = live190zva::noise (48000, 5u);
    auto plain = slot;
    plain.engineRev = 22;
    auto withLaw = plain;
    withLaw.params[liveaf::lawParam] = liveaf::lawValue (liveaf::autoFilter2);
    withLaw.params[liveaf::attackParam] = liveaf::secondsValue (0.001);
    withLaw.params[liveaf::releaseParam] = liveaf::secondsValue (0.2);
    // below 24 the hidden law changes nothing, bit for bit
    const auto a = live190zva::run (plain, inL, inR, 256), b = live190zva::run (withLaw, inL, inR, 256);
    CHECK (a.control == b.control && a.l == b.l);
    // at 24 the LFO (output 2) stands for the last sample of the next block: AutoFilter2 reads its wave there as it is
    withLaw.engineRev = 24;
    const auto c = live190zva::run (withLaw, inL, inR, 256, 2);
    const auto period = live190zva::periodSamples (p[7]);
    double worst = 0.0;
    for (std::size_t k = 0; k < c.control.size(); ++k)
    {
        const auto m = (double) (k + 2) * 256.0 - 1.0;
        const auto want = 0.5 * (std::sin (2.0 * 3.141592653589793 * m / period) + 1.0);
        worst = std::max (worst, std::abs ((double) c.control[k] - want));
    }
    CHECK (worst < 1.0e-5);
    // the audio passes untouched
    CHECK (std::equal (c.l.begin(), c.l.end(), inL.begin()));
}

TEST (live190zva_filter_live_law_glides_with_the_state_variable_filter)
{
    using namespace lynx;
    auto slot = makeEffectSlot (EffectKind::filter);
    auto& p = slot.params;
    p[0] = 0.0f, p[1] = 0.6f, p[2] = 0.7f, p[3] = 1.0f, p[4] = 0.0f;
    p[filterLiveLaw] = 1.0f, p[filterLiveGain] = 0.5f;
    const auto inL = live190zva::noise (256 * 40, 11u), inR = live190zva::noise (256 * 40, 13u);
    std::vector<EffectParams> moving (40, p);
    for (int b = 0; b < 40; ++b)
        moving[(std::size_t) b][1] = 0.6f + 0.004f * (float) b;
    // revision 22: the cookbook biquad stepping per block, as before; 24 at a fixed cutoff: the same response
    auto old = slot;
    old.engineRev = 22;
    auto now = slot;
    now.engineRev = 24;
    const auto a = live190zva::run (old, inL, inR, 256), b = live190zva::run (now, inL, inR, 256);
    double worst = 0.0;
    for (std::size_t i = 0; i < a.l.size(); ++i)
        worst = std::max (worst, (double) std::abs (a.l[i] - b.l[i]));
    CHECK (worst < 1.0e-5);
    // a moving cutoff at 24: the state-variable filter, its cutoff gliding sample by sample from the block before's value
    const auto c = live190zva::run (now, inL, inR, 256, 0, &moving);
    liveaf::Svf s;
    // (the Filter's own scales: Live's Q 0.5 … 48 and the cutoff 20 Hz … 20 kHz, both log, in float)
    const auto logRange = [] (float v, float lo, float hi) { return lo * std::pow (hi / lo, std::clamp (v, 0.0f, 1.0f)); };
    const auto q = (double) logRange (p[2], 0.5f, 48.0f);
    s.set (48000.0, logRange (moving[0][1], 20.0f, 20000.0f), q);
    double from = moving[0][1], err = 0.0;
    for (int blk = 0; blk < 40; ++blk)
    {
        const double to = moving[(std::size_t) blk][1];
        for (int i = 0; i < 256; ++i)
        {
            if (from != to)
                s.setCutoff (48000.0, 20.0 * std::pow (1000.0, std::clamp (liveaf::glide (from, to, i, 256), 0.0, 1.0)));
            const auto k = (std::size_t) (blk * 256 + i);
            const auto want = (inL[k] + ((float) s.process (inL[k], 0, 0) - inL[k]) * 1.0f) * 1.0f;
            err = std::max (err, (double) std::abs (want - c.l[k]));
        }
        from = to;
    }
    CHECK (err < 1.0e-6);
}

TEST (live190zva_translator_sets_the_law)
{
    using namespace lynx;
    using namespace lynx::alsdev;
    // the older device at 1 Hz: legacy law with its rate in Hz; its follower's attack / release as the device's own
    const auto legacy = als190ed::translate (als190ek::autoFilterAt1Hz (12.0, 0, 30.0));
    CHECK (legacy && legacy->modulator);
    if (legacy && legacy->modulator)
    {
        const auto& c = legacy->modulator->controller;
        CHECK (liveaf::lawOf (c.params[liveaf::lawParam]) == liveaf::legacyFree);
        CHECK (std::abs (liveaf::secondsOf (c.params[liveaf::attackParam]) - 0.006) < 1.0e-6 && std::abs (liveaf::secondsOf (c.params[liveaf::releaseParam]) - 0.2) < 1.0e-6);
        CHECK (c.engineRev >= 24);
    }
    // AutoFilter2: its own law, the release scaled as measured
    const auto newer = als190ed::translate (als190ek::autoFilter2 (0.5, 0, 0.5));
    CHECK (newer && newer->modulator && liveaf::lawOf (newer->modulator->controller.params[liveaf::lawParam]) == liveaf::autoFilter2);
    if (newer && newer->modulator)
        CHECK (std::abs (liveaf::secondsOf (newer->modulator->controller.params[liveaf::releaseParam]) - 0.25 * liveaf::af2ReleaseScale) < 1.0e-6);
}
