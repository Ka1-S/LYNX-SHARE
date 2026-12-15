// Round 190yz (sub-round dspfix): Lattice Mod's bounded tap glide (EffectSlot::engineRev 19, fxaudit's click on Delay sync),
// LYNX Utility's Live controls (Phase L / R, Width, Bass Mono + frequency, Live's balance law: hidden parameters 7 … 12,
// Effects.h namespace utilstage) and the Pitch shift's reported delay against the measured one.

#include <limits>

#include "core/AlsDevices.h"
#include "core/EchoSuite.h"
#include "core/FruityBasicFx.h"

namespace dspfix190yz
{
// a stereo programme: a 220 Hz sine on the left, a 330 Hz one on the right, a 40 Hz sine on the side (L − R) and noise
inline void programme (std::vector<float>& l, std::vector<float>& r, double fs, std::uint32_t seed = 7u)
{
    for (std::size_t i = 0; i < l.size(); ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const auto t = (double) i / fs;
        const auto nz = (float) ((double) (seed >> 8) / 8388608.0 - 1.0) * 0.05f;
        const auto side = (float) (0.2 * std::sin (2.0 * 3.14159265358979 * 40.0 * t));
        l[i] = (float) (0.3 * std::sin (2.0 * 3.14159265358979 * 220.0 * t)) + side + nz;
        r[i] = (float) (0.3 * std::sin (2.0 * 3.14159265358979 * 330.0 * t)) - side + nz;
    }
}
inline std::vector<float> run (lynx::EffectSlot slot, std::vector<float> l, std::vector<float> r, std::vector<float>* rOut = nullptr,
                               double fs = 48000.0, int block = 512)
{
    auto fx = lynx::makeEffect (slot);
    fx->prepare (fs);
    for (std::size_t at = 0; at < l.size(); at += (std::size_t) block)
    {
        const auto n = (int) std::min<std::size_t> ((std::size_t) block, l.size() - at);
        fx->process (l.data() + at, r.data() + at, n, slot.params, 120.0);
    }
    if (rOut != nullptr)
        *rOut = r;
    return l;
}
inline double sinePower (const std::vector<float>& x, double hz, double fs, std::size_t from)
{
    double c = 0.0, s = 0.0;
    for (std::size_t i = from; i < x.size(); ++i)
        c += x[i] * std::cos (2.0 * 3.14159265358979 * hz * (double) i / fs), s += x[i] * std::sin (2.0 * 3.14159265358979 * hz * (double) i / fs);
    return 2.0 * std::sqrt (c * c + s * s) / (double) (x.size() - from);
}
} // namespace dspfix190yz

TEST (dspfix190yz_utility_before_its_live_controls_plays_and_saves_as_before)
{
    using namespace lynx;
    // a Utility with every Live control unused: the matrix path as before (bit for bit), nothing new saved
    auto slot = makeEffectSlot (EffectKind::utility);
    CHECK (savedEffectParamCount (slot) == 6);
    slot.params[0] = 0.62f, slot.params[1] = 0.4f, slot.params[2] = 0.7f, slot.params[3] = 0.55f, slot.params[4] = 0.45f, slot.params[5] = 0.8f;
    std::vector<float> l (6000), r (6000), outR;
    dspfix190yz::programme (l, r, 48000.0);
    const auto outL = dspfix190yz::run (slot, l, r, &outR);
    const auto gain = std::pow (10.0f, (slot.params[0] - 0.5f) * 48.0f / 20.0f); // (Effects.cpp utilityGainDb: ±24 dB)
    const auto pan = slot.params[1] * 2.0f - 1.0f;
    const auto gl = gain * (pan > 0.0f ? 1.0f - pan : 1.0f), gr = gain * (pan < 0.0f ? 1.0f + pan : 1.0f);
    const auto m = [] (float v) { return v * 4.0f - 2.0f; };
    bool same = true;
    for (std::size_t i = 0; i < l.size(); ++i)
    {
        const auto a = l[i], b = r[i];
        same = same && outL[i] == (m (slot.params[2]) * a + m (slot.params[3]) * b) * gl && outR[i] == (m (slot.params[4]) * a + m (slot.params[5]) * b) * gr;
    }
    CHECK (same);
    CHECK (savedEffectParamCount (slot) == 6);
    // in use: saved up to the last one set
    slot.params[(std::size_t) utilstage::width] = utilstage::storedOf (0.5f);
    CHECK (savedEffectParamCount (slot) == (std::size_t) utilstage::width + 1);
    CHECK (! alsdev::liveUtilityOf (slot).has_value()); // (not read back as a plain Live Utility)
}

TEST (dspfix190yz_utility_live_controls)
{
    using namespace lynx;
    namespace u = utilstage;
    const double fs = 48000.0;
    std::vector<float> l (48000), r (48000);
    dspfix190yz::programme (l, r, fs);
    const auto plain = makeEffectSlot (EffectKind::utility);
    // the texts and the knob laws (0 = Live's default: 100 %, 120 Hz)
    CHECK (u::widthOf (0.0f) == 1.0 && std::abs (u::bassHzOf (0.0f) - 120.0) < 1e-3);
    CHECK (formatEffectParam (EffectKind::utility, u::width, u::widthDefaultKnob, 120.0) == "100 %");
    CHECK (formatEffectParam (EffectKind::utility, u::bassHz, u::bassDefaultKnob(), 120.0) == "120 Hz");
    CHECK (formatEffectParam (EffectKind::utility, u::phaseL, 1.0f, 120.0) == "On");
    CHECK (std::string (hiddenEffectParamName (EffectKind::utility, u::bassHz)) == "Bass Mono freq");
    {
        auto s = plain;
        s.params[(std::size_t) u::liveBalance] = 1.0f;
        s.params[1] = 0.75f;
        CHECK (formatEffectParam (EffectKind::utility, 1, 0.75f, 120.0, s.params) == "25R");
    }
    // Phase L: the left side inverted, the right as it was
    {
        auto s = plain;
        s.params[(std::size_t) u::phaseL] = 1.0f;
        std::vector<float> outR;
        const auto outL = dspfix190yz::run (s, l, r, &outR);
        double e = 0.0;
        for (std::size_t i = 0; i < l.size(); ++i)
            e = std::max ({ e, (double) std::abs (outL[i] + l[i]), (double) std::abs (outR[i] - r[i]) });
        CHECK (e < 1e-6);
    }
    // Width 0 %: mono; 200 %: the side doubled
    for (const float knob : { 0.0f, 0.5f })
    {
        auto s = plain;
        s.params[(std::size_t) u::width] = u::storedOf (knob);
        std::vector<float> outR;
        const auto outL = dspfix190yz::run (s, l, r, &outR);
        double e = 0.0;
        for (std::size_t i = 0; i < l.size(); ++i)
        {
            const auto mid = 0.5 * (l[i] + r[i]), side = 0.5 * (l[i] - r[i]) * u::widthOfKnob (knob);
            e = std::max ({ e, std::abs (outL[i] - (mid + side)), std::abs (outR[i] - (mid - side)) });
        }
        CHECK (e < 1e-5);
    }
    // Live's balance law at +0.5 (Live: L × 0.541, R × 1.307, measured 190cw r15)
    {
        auto s = plain;
        s.params[(std::size_t) u::liveBalance] = 1.0f;
        s.params[1] = 0.75f;
        std::vector<float> outR;
        const auto outL = dspfix190yz::run (s, l, r, &outR);
        CHECK (std::abs (outL[1000] / l[1000] - 0.5412) < 1e-3 && std::abs (outR[1000] / r[1000] - 1.3066) < 1e-3);
    }
    // Bass Mono at 120 Hz: the 40 Hz side gone (> 20 dB), the mid's 220 / 330 Hz untouched, the side above it kept
    {
        auto s = plain;
        s.params[(std::size_t) u::bassMono] = 1.0f;
        std::vector<float> outR;
        const auto outL = dspfix190yz::run (s, l, r, &outR);
        std::vector<float> sideIn (l.size()), sideOut (l.size()), midIn (l.size()), midOut (l.size());
        for (std::size_t i = 0; i < l.size(); ++i)
            sideIn[i] = 0.5f * (l[i] - r[i]), sideOut[i] = 0.5f * (outL[i] - outR[i]), midIn[i] = 0.5f * (l[i] + r[i]), midOut[i] = 0.5f * (outL[i] + outR[i]);
        const auto at40 = dspfix190yz::sinePower (sideOut, 40.0, fs, 9600) / dspfix190yz::sinePower (sideIn, 40.0, fs, 9600);
        const auto at220 = dspfix190yz::sinePower (sideOut, 220.0, fs, 9600) / dspfix190yz::sinePower (sideIn, 220.0, fs, 9600);
        CHECK (20.0 * std::log10 (at40) < -20.0);
        CHECK (std::abs (20.0 * std::log10 (at220)) < 1.5);
        bool midSame = true;
        for (std::size_t i = 0; i < l.size(); ++i)
            midSame = midSame && std::abs (midOut[i] - midIn[i]) < 1e-6f;
        CHECK (midSame);
    }
}

TEST (dspfix190yz_lattice_delay_sync_change_glides_without_a_click)
{
    using namespace lynx;
    const double fs = 48000.0;
    // a steady pad, Delay sync switched from free (10 ms) to 1/1 (2 s at 120 BPM) half-way, as fxaudit plays it
    std::vector<float> in (96000);
    for (std::size_t i = 0; i < in.size(); ++i)
        in[i] = (float) (0.25 * std::sin (2.0 * 3.14159265358979 * 220.0 * (double) i / fs) + 0.15 * std::sin (2.0 * 3.14159265358979 * 331.0 * (double) i / fs));
    const auto render = [&] (int rev, double* stepAfter, double* stepBefore) {
        auto slot = makeEffectSlot (EffectKind::latticeMod);
        slot.engineRev = rev;
        auto fx = makeEffect (slot);
        fx->prepare (fs);
        std::vector<float> l = in, r = in;
        auto p = slot.params;
        for (std::size_t at = 0; at < l.size(); at += 512)
        {
            if (at == 48128)
                p[(std::size_t) echosuite::lattice::delaySync] = 6.5f / 17.0f; // (1/1)
            fx->process (l.data() + at, r.data() + at, (int) std::min<std::size_t> (512, l.size() - at), p, 120.0);
        }
        double a = 0.0, b = 0.0;
        for (std::size_t i = 1; i < l.size(); ++i)
            (i > 48128 && i < 48128 + 4096 ? a : b) = std::max (i > 48128 && i < 48128 + 4096 ? a : b, (double) std::abs (l[i] - l[i - 1]));
        *stepAfter = a, *stepBefore = b;
        return l;
    };
    double old1, old0, new1, new0;
    const auto before = render (16, &old1, &old0), after = render (19, &new1, &new0);
    CHECK (std::equal (before.begin(), before.begin() + 48128, after.begin())); // (the same until the change)
    CHECK (old1 > 3.0 * old0);   // revision 16: the read heads sweep the line at ~10x (fxaudit's click)
    CHECK (new1 < 1.5 * new0);   // revision 19: no step larger than the pad's own
    CHECK (makeEffectSlot (EffectKind::latticeMod).engineRev >= 19);
}

TEST (dspfix190yz_pitch_shift_reported_delay_is_the_measured_one)
{
    using namespace lynx;
    // an impulse through the default Pitch shift (0 st, 60 ms window): it arrives where the slot reports, at each rate
    for (const double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const auto slot = makeEffectSlot (EffectKind::pitchShift);
        auto fx = makeEffect (slot);
        fx->prepare (fs);
        std::vector<float> l (16384, 0.0f), r (16384, 0.0f);
        l[100] = r[100] = 1.0f;
        for (std::size_t at = 0; at < l.size(); at += 256)
            fx->process (l.data() + at, r.data() + at, 256, slot.params, 120.0);
        const auto peak = std::max_element (l.begin(), l.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); }) - l.begin();
        CHECK (std::abs ((int) peak - 100 - fx->latencySamples()) <= 1);
        CHECK (fx->latencySamples() > 0);
    }
}

TEST (dspfix190yz_frequency_shifter_text_follows_its_range)
{
    using namespace lynx;
    // FL's new instance: +200 Hz in the 200 Hz range (the evidence sub-round measured +200 Hz; the text read 20000.0 Hz)
    auto slot = makeEffectSlot (EffectKind::flFrequencyShifter);
    CHECK (formatEffectParam (EffectKind::flFrequencyShifter, 2, slot.params[2], 120.0, slot.params) == "200.0 Hz (200 Hz range)");
    CHECK (formatEffectParam (EffectKind::flFrequencyShifter, 2, 0.5f, 120.0, slot.params) == "0.0 Hz (200 Hz range)");
    slot.params[8] = 0.0f; // 20 kHz
    CHECK (formatEffectParam (EffectKind::flFrequencyShifter, 2, 1.0f, 120.0, slot.params) == "20000.0 Hz (20 kHz range)");
    CHECK (formatEffectParam (EffectKind::flFrequencyShifter, 2, 0.0f, 120.0, slot.params) == "-20000.0 Hz (20 kHz range)");
}

TEST (dspfix190yz_panomatic_lfo_starts_one_fl_call_on)
{
    using namespace lynx;
    // revision 19: the LFO and its gain ramps start where FL's are after its mixer's first 512-frame call on silence,
    // so each block plays what the block after it played before (FL's render test "Fruity PanOMatic.flp")
    auto slot = makeEffectSlot (EffectKind::fruityPanOMatic);
    flbasic::panOMaticToParams ({ 128, 256, 0, 1, 128, 50000 }, slot.params.data()); // (LFO on the pan, full amount, fast)
    const auto render = [&] (int rev) {
        auto s = slot;
        s.engineRev = rev;
        auto fx = makeEffect (s);
        fx->prepare (44100.0);
        std::vector<float> l (512 * 12, 0.5f), r (512 * 12, 0.5f);
        for (std::size_t at = 0; at < l.size(); at += 512)
            fx->process (l.data() + at, r.data() + at, 512, s.params, 120.0);
        l.insert (l.end(), r.begin(), r.end());
        return l;
    };
    const auto before = render (16), after = render (19);
    const std::size_t half = 512 * 12;
    bool shifted = true, moved = false;
    for (std::size_t i = 0; i + 512 < half; ++i)
    {
        shifted = shifted && after[i] == before[i + 512] && after[half + i] == before[half + i + 512];
        moved = moved || after[i] != before[i];
    }
    CHECK (shifted);
    CHECK (moved);
}
