#include "core/VoiceShift.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

#include "core/Effects.h"
#include "core/FxSleep.h" // round 190zq: asleep in silence
#include "core/MixSuite.h"
#include "core/VocalPitch.h"

namespace lynx::voiceshift
{
double pitchSemitones (float v) noexcept { return -12.0 + 24.0 * (double) std::clamp (v, 0.0f, 1.0f); }
double formantSemitones (float v) noexcept { return pitchSemitones (v); }
float semitoneValue (double st) noexcept { return (float) std::clamp ((st + 12.0) / 24.0, 0.0, 1.0); }
Mode modeOf (float v) noexcept { return (Mode) std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * 2.0f), 0, 2); }
double driveAmount (float v) noexcept { return 10.0 * (double) std::clamp (v, 0.0f, 1.0f); }

int midiChannelIndex (float v) noexcept
{
    const auto k = (int) std::lround (std::clamp (v, 0.0f, 1.0f) * 128.0f);
    return k <= 0 ? -1 : k - 1;
}
float midiChannelValue (int channel) noexcept { return channel < 0 ? 0.0f : (float) std::clamp (channel + 1, 0, 128) / 128.0f; }

int latencyFor (double sampleRate) noexcept { return (int) std::ceil (2.0 * sampleRate / minHz) + 4; }

// [EXEC trial, 1 kHz at −18 dBFS] the drive raises the level by ≈ 1.75 dB per step up to ~5, then saturates
// (H2 ≈ −30 dBc at 5, H3 takes over near 10) and the stage pulls the level back above ~6. A tube curve (Ember's biased
// tanh: even and odd harmonics) after a pre-gain of 1.75 dB per step, with that make-down; 0 = clean.
float driveCurve (float x, double amount) noexcept
{
    if (amount <= 0.0)
        return x;
    // round tp172d, measured on the reference's 1 kHz level staircase (refcap0124): the drive adds 1.72 dB of gain per
    // step (+4.3 / +8.6 / +12.9 / +17.2 dB at 2.5 / 5 / 7.5 / 10) while the output it saturates into falls 1.46 dB per
    // step (a 0 dBFS sine comes out at about 2.4 − 1.46 × drive dB RMS before the wet trim): louder and squarer as it
    // goes, never hotter. A soft clipper with a small bias for the tube's even harmonics (its DC is high-passed after)
    const auto g = (float) std::pow (10.0, 1.72 * amount / 20.0);
    // round trial187b (the trial's sung line, music and sweep at Drive 3 / 6 / 10): the ceiling sinks a little faster
    // at the top (−0.025 dB per step², −2.5 dB at 10), where a whole programme came out 2.8 dB loud
    const auto ceiling = (float) std::pow (10.0, (2.4 - 1.46 * amount - 0.025 * amount * amount) / 20.0);
    constexpr float bias = 0.15f;
    const auto shaped = ceiling * (std::tanh (g * x / ceiling + bias) - std::tanh (bias)) / (1.0f - std::tanh (bias) * std::tanh (bias));
    // crossfade from clean over the first step so that 0 → 0.1 does not jump
    const auto w = (float) std::min (1.0, amount);
    return x + w * (shaped - x);
}

static double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }

double tiltDb (double semitones) noexcept
{
    const auto x = std::clamp (semitones, -36.0, 36.0);
    return x >= 0.0 ? 3.2 * std::tanh (x / 4.0) : 0.43 * x;
}

const EffectInfo& info()
{
    static const EffectInfo i { "Voice Shift",
                                { { "Pitch", 0.5f }, { "Formant", 0.5f }, { "Link", 0.0f }, { "Mode", 0.0f }, { "Drive", 0.0f }, { "Mix", 1.0f },
                                  { "MIDI", 0.0f }, { "Law", 1.0f } } };
    return i;
}

std::string paramText (int param, float v)
{
    char t[32];
    switch (param)
    {
        case pitch:
        case formant: std::snprintf (t, sizeof t, "%+.1f st", pitchSemitones (v)); return t;
        case link: return v >= 0.5f ? "On" : "Off";
        case mode:
        {
            static const char* const n[3] { "Transpose", "Quantize", "Robot" };
            return n[(int) modeOf (v)];
        }
        case drive: std::snprintf (t, sizeof t, "%.1f", driveAmount (v)); return t;
        case mix: std::snprintf (t, sizeof t, "%.0f%%", 100.0 * std::clamp (v, 0.0f, 1.0f)); return t;
        case law: return v >= 0.5f ? "Measured" : "Classic";
        case midi:
        {
            const auto c = midiChannelIndex (v);
            if (c < 0)
                return "Off";
            std::snprintf (t, sizeof t, "Channel %d", c + 1);
            return t;
        }
        default: std::snprintf (t, sizeof t, "%.2f", (double) v); return t;
    }
}

namespace
{
// round 190ho [black-box, the trial187b sung line at Formant −6 against the reference]: the detector calls a sung note
// voiced some 20 ms after it starts; until then round 190dp's measured path read its start as unvoiced, at the formant
// factor — the note's own fundamental moved down by the Formant shift (170 Hz at −6 st: about 120 Hz), a low thump at
// every onset (under 130 Hz −27.5 dB at the onsets of the line, the reference −38.7 dB). Revision 1 watches the level
// instead, which rises at once: after a rise of `riseDb` (a 1 ms against a 30 ms follower) out of near-silence (the
// slow follower under `quietDb`), for `plainMs` the unvoiced grains placed keep the source's formants
// (Psola::setUnvoicedPlain); by then the detector has decided and the voiced grains take over. Measured on the line:
// the onsets come out at −40.5 dB (15 ms was enough there, 8 ms was not)
struct OnsetLaw
{
    double riseDb = 12.0, plainMs = 60.0, fastMs = 1.0, slowMs = 30.0, floorDb = -60.0, quietDb = -60.0;
};

OnsetLaw onsetLaw() noexcept
{
    OnsetLaw o;
   #ifdef LYNX_LAB190HO
    if (const char* e = std::getenv ("VS_RISE")) o.riseDb = std::atof (e);
    if (const char* e = std::getenv ("VS_WIN")) o.plainMs = std::atof (e);
    if (const char* e = std::getenv ("VS_FAST")) o.fastMs = std::atof (e);
    if (const char* e = std::getenv ("VS_SLOW")) o.slowMs = std::atof (e);
    if (const char* e = std::getenv ("VS_QUIET")) o.quietDb = std::atof (e);
   #endif
    return o;
}

// round trial187b [black-box, the trial's renders of a vocal on the left only / a vocal left and music right / a vocal
// and its 23 ms echo]: the reference shifts each channel on its own (a voice on the left leaves the right silent; the
// left comes out the same whatever plays on the right), so each channel has its own detector and shifter here (they
// shared the mid's marks). With the same voice on both sides its two outputs still differ once anything is shifted:
// the right one runs about 1.25 ms behind (a constant 60 samples at 48 kHz with Formant −3; L / R correlation 1.0 at
// 0 / 0, about 0 when shifted), which keeps a shifted voice wide rather than in the centre
constexpr double rightLagMs = 1.25;

class Shifter final : public Effect
{
public:
    Shifter() : dry ((std::size_t) (2 * dryRing), 0.0f), lagLine ((std::size_t) lagRing, 0.0f) {}

    void prepare (double sampleRate) noexcept override
    {
        sr = std::clamp (sampleRate > 0.0 ? sampleRate : 44100.0, 8000.0, 192000.0);
        hop = std::max (16, (int) std::lround (128.0 * sr / 44100.0));
        latency = std::min (latencyFor (sr), dryRing - 1);
        for (auto& v : voices)
        {
            v.det.prepare (sr, minHz, maxHz, hop);
            v.det.setThreshold (0.15f);
            v.psola.prepare (sr, sr / minHz, latency);
            v.psola.setMarkLag (v.det.windowCentre());
        }
        rightLag = std::clamp ((int) std::lround (rightLagMs * 0.001 * sr), 0, lagRing - 1);
        dcA = (float) std::exp (-2.0 * 3.14159265358979323846 * 10.0 / sr);
        restGuard.prepare (sr); // round 190zq
        reset();
    }

    void reset() noexcept override
    {
        for (auto& v : voices)
        {
            v.det.reset();
            v.psola.reset();
            v.sung = -1.0;
            v.wanted = v.shift = 0.0;
            v.unvoicedFor = 1e9;
            v.fast = v.slow = v.plainLeft = 0.0;
            v.target = -1;
        }
        std::fill (dry.begin(), dry.end(), 0.0f);
        std::fill (lagLine.begin(), lagLine.end(), 0.0f);
        dryPos = 0;
        still = 1.0;
        apart = 0.0;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
        restGuard.reset(); // round 190zq
        quietRun = 0;
    }

    void setHeldNotes (const NoteMask* channels, int count) noexcept override
    {
        held = channels;
        heldCount = count;
    }
    bool followsHeldNotes() const noexcept override { return true; } // (round 190kz)
    bool followsHeldNotesWith (const EffectParams& p) const noexcept override { return midiChannelIndex (p[midi]) >= 0; } // (process())

    // Round 190zq (exact sleep, core/FxSleep.h): from a reset, or after a tail that atRest() found back at zero (the dry
    // and lag rings +0.0f, each voice's detector and shifter ready to idle: vocal::PitchDetector::idleReady,
    // Psola::idleReadyShifted), zeros in leave the rings as they are and write +0.0f, so once the guard has seen zeros in
    // and out for its hold with the same settings and tempo a block of zeros is skipped. What moves with time alone is
    // carried on with the loop's own operations (rest()): each voice's onset followers, its detector (idle: unvoiced
    // estimates), the shift glide and the ratio it gives the shifter, the shifter's marks and grain schedule (idleShifted),
    // the crossfades (still / apart), the drive's DC high-pass, the ring positions and the meters. Held MIDI notes enter
    // through the block's own pitch (worked out above it), as when it runs.
    void process (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept override
    {
        // round 137: the highest note held on the MIDI channel replaces the Pitch knob (relative to C4) / the robot note
        int midiNote = -1;
        if (const auto ch = midiChannelIndex (p[midi]); ch >= 0 && held != nullptr && ch < heldCount)
            for (int k = 127; k >= 0 && midiNote < 0; --k)
                if ((held[ch][(std::size_t) (k >> 6)] >> (k & 63)) & 1u)
                    midiNote = k;
        meterMidi.store (midiNote < 0 ? 0.0f : (float) midiNote, std::memory_order_relaxed);
        const auto robotAt = midiNote >= 0 ? (double) midiNote : robotNote;
        const auto pitchSt = midiNote >= 0 ? (modeOf (p[mode]) == Mode::robot ? 0.0 : std::clamp ((double) midiNote - robotNote, -24.0, 24.0))
                                           : pitchSemitones (p[pitch]);
        const auto formantSt = formantSemitones (p[formant]);
        const auto linked = p[link] >= 0.5f;
        const auto md = modeOf (p[mode]);
        const auto amount = driveAmount (p[drive]);
        const auto wet = std::clamp (p[mix], 0.0f, 1.0f);
        const bool measured = p[law] >= 0.5f; // round 190dp
        // round 190ho: the Measured law's revision 1 (the onset gate below)
        const bool rev1 = measured && p[revision] >= 0.5f;
        const auto ol = onsetLaw();
        const auto aFast = 1.0 - std::exp (-1.0 / (ol.fastMs * 0.001 * sr)), aSlow = 1.0 - std::exp (-1.0 / (ol.slowMs * 0.001 * sr));
        const auto rise = dbToGain (ol.riseDb), floorGain = dbToGain (ol.floorDb), quiet = dbToGain (ol.quietDb);
        const auto plainFor = ol.plainMs * 0.001 * sr;
        const auto stereo = r != nullptr && r != l;
        const int channels = stereo ? 2 : 1;
        // Quantize: "as quickly as possible" — a 2 ms glide between notes, only to avoid clicks
        const auto glide = 1.0 - std::exp (-1.0 / (0.002 * sr));
        const auto fShift = std::exp2 (formantSt / 12.0);
        // round tp172d slice 11 / trial187b: nothing to shift (Transpose at Pitch 0 / Formant 0, no MIDI note) = the input itself,
        // delayed — the reference nulls its input there within its level trim (−15 dB on a sung line), while the
        // overlap-add left a sung note up to half a period off its input; the switch fades over 20 ms
        const bool unshifted = md == Mode::transpose && midiNote < 0 && std::abs (pitchSt) < 1e-6 && std::abs (formantSt) < 1e-6;
        const auto fade = 1.0 - std::exp (-1.0 / (0.02 * sr));

        fxsleep::Pass restPass (restGuard, l, stereo ? r : l, n, p, bpm); // (mono: the one channel twice)
        if (restPass.skip())
        {
            rest (n, channels, stereo, pitchSt, formantSt, linked, md, amount, measured, rev1, aFast, aSlow, rise, floorGain, quiet,
                  plainFor, glide, fShift, unshifted, fade);
            return;
        }
        const bool quietIn = fxsleep::zeros (l, stereo ? r : l, n); // (round 190zq: a tail's zeros in, counted below)

        for (int i = 0; i < n; ++i)
        {
            auto clean = [] (float v) { return std::isfinite (v) ? v : 0.0f; };
            const float xin[2] { clean (l[i]), clean (stereo ? r[i] : l[i]) };
            float y[2] { 0.0f, 0.0f };
            double shifted = 0.0; // how far the voice is moved (semitones of pitch or formant), for the right lag
            for (int c = 0; c < channels; ++c)
            {
                auto& v = voices[(std::size_t) c];
                v.psola.setUnvoicedShift (measured);
                if (rev1)
                {
                    const auto mag = std::abs ((double) xin[c]);
                    v.fast += aFast * (mag - v.fast);
                    v.slow += aSlow * (mag - v.slow);
                    if (v.fast > floorGain && v.fast > rise * v.slow && v.slow < quiet && v.unvoicedFor > 0.0)
                        v.plainLeft = plainFor;
                    v.plainLeft = std::max (0.0, v.plainLeft - 1.0);
                }
                v.psola.setUnvoicedPlain (rev1 && v.plainLeft > 0.0);
                if (v.det.push (xin[c]))
                {
                    const auto& e = v.det.estimate();
                    if (e.voiced && e.hz > 0.0)
                    {
                        v.psola.setPitch (e.period, true);
                        v.sung = vocal::hzToNote (e.hz);
                        v.unvoicedFor = 0.0;
                        if (md == Mode::quantize)
                        {
                            v.target = vocal::nearestNote (v.sung, 0xfff, v.target, 0.03);
                            v.wanted = (double) v.target - v.sung;
                        }
                        else if (md == Mode::robot)
                        {
                            v.target = (int) robotAt;
                            v.wanted = robotAt - v.sung;
                        }
                        else
                        {
                            v.target = -1;
                            v.wanted = 0.0;
                        }
                    }
                    else
                    {
                        v.psola.setPitch (0.0, false);
                        v.unvoicedFor += (double) hop / sr;
                        if (v.unvoicedFor > 0.06)
                        {
                            v.sung = -1.0;
                            v.target = -1;
                        }
                    }
                }
                v.shift += (md == Mode::transpose ? 1.0 : glide) * (v.wanted - v.shift);
                const auto semis = std::clamp (v.shift + pitchSt, -24.0, 24.0);
                // round 190zk (CPU, the same bits): the ratio and the tilt's gain kept from the last sample while their
                // input holds (a steady shift: every sample of Transpose); the same functions of the same values
                if (! (semis == v.ratioKey))
                {
                    v.ratioKey = semis;
                    v.ratioOf = std::exp2 (semis / 12.0);
                }
                const auto ratio = v.ratioOf;
                v.psola.setShift (ratio, linked ? ratio * fShift : fShift);
                v.psola.process (&xin[c], &y[c], 1);
                // round tp172d, measured on the reference's Pitch and Formant sweeps (refcap0124): its voice gets louder
                // as the pitch moves up against the formants (and quieter going down), where the overlap-add here keeps
                // the level — the tilt is matched before the drive, which hears it too. Round trial187b (the trial's
                // sung line at Pitch ±12 / +5 / −7, Formant ±6): the rise levels off going up (+2.6 / +3.1 / +3.0 dB
                // at +5 / +6 / +12 st, 3.2 tanh (x / 4)) and keeps falling 0.43 dB per semitone going down (−2.5 /
                // −3.8 / −5.4 dB at −6 / −9 / −12); round tp172d's straight 0.36 dB per semitone was 1.3 dB loud at ±12
                const auto formantTotal = linked ? semis + formantSt : formantSt;
                if (const auto tilt = semis - formantTotal; ! (tilt == v.tiltKey))
                {
                    v.tiltKey = tilt;
                    v.tiltOf = (float) dbToGain (tiltDb (tilt));
                }
                y[c] *= v.tiltOf;
                shifted = std::max (shifted, std::abs (semis) + std::abs (formantTotal));
            }

            const auto w = (std::size_t) (dryPos & (dryRing - 1));
            const auto rd = (std::size_t) ((dryPos - latency) & (dryRing - 1));
            dry[w] = xin[0];
            dry[w + dryRing] = xin[1];
            const auto d0 = dry[rd], d1 = dry[rd + dryRing];
            ++dryPos;

            still += ((unshifted ? 1.0 : 0.0) - still) * fade;
            if (still > 1e-6)
            {
                y[0] = (float) (y[0] + still * (d0 - y[0]));
                y[1] = (float) (y[1] + still * (d1 - y[1]));
            }
            if (stereo)
            {
                // the right channel's lag, faded in over the first half semitone of shift
                apart += (std::min (1.0, shifted / 0.5) * (1.0 - still) - apart) * fade;
                lagLine[(std::size_t) (lagPos & (lagRing - 1))] = y[1];
                const auto late = lagLine[(std::size_t) ((lagPos - rightLag) & (lagRing - 1))];
                ++lagPos;
                y[1] = (float) (y[1] + apart * (late - y[1]));
            }
            if (amount > 0.0)
                for (int c = 0; c < channels; ++c)
                {
                    // the tube's asymmetry leaves a DC offset: a 10 Hz high-pass after it
                    const auto sh = driveCurve (y[c], amount);
                    dcY[c] = sh - dcX[c] + dcA * dcY[c];
                    dcX[c] = sh;
                    y[c] = dcY[c];
                }

            // round tp172d: the reference's wet voice sits 2.7 dB under its input (measured at every level)
            constexpr float wetTrim = 0.733f;
            l[i] = d0 + wet * (wetTrim * y[0] - d0);
            if (stereo)
                r[i] = d1 + wet * (wetTrim * y[1] - d1);
        }
        const auto& v0 = voices[0];
        meterSung.store ((float) v0.sung, std::memory_order_relaxed);
        meterOut.store (v0.sung > 0.0 ? (float) (v0.sung + v0.shift + pitchSt) : -1.0f, std::memory_order_relaxed);
        // round 190zq: after a tail, checked twice a second of zeros in (atRest() scans the rings)
        if (! quietIn)
            quietRun = 0;
        else if ((quietRun += n) >= (std::int64_t) (0.5 * sr) && ! restGuard.isClean())
        {
            quietRun = 0;
            if (atRest())
                restGuard.rested();
        }
    }

    float controlOutput (int o) const noexcept override
    {
        const auto v = (o == 0 ? meterSung : o == 2 ? meterMidi : meterOut).load (std::memory_order_relaxed);
        return std::clamp (v, 0.0f, 127.0f) / 127.0f;
    }

    int latencySamples() const noexcept override { return latency; }

private:
    // round 190zq: the whole state a block of zeros in would leave as it is, but for what rest() carries on
    bool atRest() const noexcept
    {
        const auto zero = [] (const std::vector<float>& v) { return fxsleep::zeros (v.data(), v.data() + v.size() / 2, (int) (v.size() / 2)); };
        if (! zero (dry) || ! zero (lagLine))
            return false;
        for (const auto& v : voices)
            if (! v.det.idleReady() || ! v.psola.idleReadyShifted())
                return false;
        return true;
    }

    // round 190zq: a skipped block of n samples (see process()): the per-sample loop on +0.0f in, from a state atRest()
    // describes, without what only shapes the output (+0.0f): the same statements on the state, in the same order
    void rest (int n, int channels, bool stereo, double pitchSt, double formantSt, bool linked, Mode md, double amount, bool measured,
               bool rev1, double aFast, double aSlow, double rise, double floorGain, double quiet, double plainFor, double glide,
               double fShift, bool unshifted, double fade) noexcept
    {
        const auto sh = driveCurve (0.0f, amount); // (the drive of y = +0.0f)
        // the whole block at once per voice when nothing its shifter is given moves inside it: the shift at its fixed
        // point (the glide's step leaves it as it is), no onset window running (plainLeft 0 stays 0) and the fast follower
        // at or under the onset floor (it only falls with zeros in, so the onset test stays false and the estimates'
        // times inside the block do not matter: they are counted after)
        bool batch = true;
        for (int c = 0; c < channels && batch; ++c)
        {
            const auto& v = voices[(std::size_t) c];
            batch = v.shift + (md == Mode::transpose ? 1.0 : glide) * (v.wanted - v.shift) == v.shift
                    && (! rev1 || (v.plainLeft == 0.0 && ! (v.fast > floorGain)));
        }
        if (batch)
        {
            double shifted = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                auto& v = voices[(std::size_t) c];
                v.psola.setUnvoicedShift (measured);
                if (rev1)
                    for (int i = 0; i < n; ++i)
                    {
                        const auto mag = 0.0;
                        v.fast += aFast * (mag - v.fast);
                        v.slow += aSlow * (mag - v.slow);
                    }
                v.psola.setUnvoicedPlain (false);
                for (int k = v.det.idle (n); k > 0; --k) // (unvoiced estimates)
                {
                    v.psola.setPitch (0.0, false);
                    v.unvoicedFor += (double) hop / sr;
                    if (v.unvoicedFor > 0.06)
                    {
                        v.sung = -1.0;
                        v.target = -1;
                    }
                }
                const auto semis = std::clamp (v.shift + pitchSt, -24.0, 24.0);
                if (! (semis == v.ratioKey))
                {
                    v.ratioKey = semis;
                    v.ratioOf = std::exp2 (semis / 12.0);
                }
                const auto ratio = v.ratioOf;
                v.psola.setShift (ratio, linked ? ratio * fShift : fShift);
                v.psola.idleShifted (n);
                const auto formantTotal = linked ? semis + formantSt : formantSt;
                shifted = std::max (shifted, std::abs (semis) + std::abs (formantTotal));
            }
            for (int i = 0; i < n; ++i)
            {
                still += ((unshifted ? 1.0 : 0.0) - still) * fade;
                if (stereo)
                    apart += (std::min (1.0, shifted / 0.5) * (1.0 - still) - apart) * fade;
                if (amount > 0.0)
                    for (int c = 0; c < channels; ++c)
                    {
                        dcY[c] = sh - dcX[c] + dcA * dcY[c];
                        dcX[c] = sh;
                    }
            }
        }
        for (int i = 0, perSample = batch ? 0 : n; i < perSample; ++i)
        {
            double shifted = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                auto& v = voices[(std::size_t) c];
                v.psola.setUnvoicedShift (measured);
                if (rev1)
                {
                    const auto mag = 0.0; // (std::abs of +0.0f)
                    v.fast += aFast * (mag - v.fast);
                    v.slow += aSlow * (mag - v.slow);
                    if (v.fast > floorGain && v.fast > rise * v.slow && v.slow < quiet && v.unvoicedFor > 0.0)
                        v.plainLeft = plainFor;
                    v.plainLeft = std::max (0.0, v.plainLeft - 1.0);
                }
                v.psola.setUnvoicedPlain (rev1 && v.plainLeft > 0.0);
                if (v.det.idle (1) > 0) // (an estimate: unvoiced, the detector being ready to idle)
                {
                    v.psola.setPitch (0.0, false);
                    v.unvoicedFor += (double) hop / sr;
                    if (v.unvoicedFor > 0.06)
                    {
                        v.sung = -1.0;
                        v.target = -1;
                    }
                }
                v.shift += (md == Mode::transpose ? 1.0 : glide) * (v.wanted - v.shift);
                const auto semis = std::clamp (v.shift + pitchSt, -24.0, 24.0);
                if (! (semis == v.ratioKey))
                {
                    v.ratioKey = semis;
                    v.ratioOf = std::exp2 (semis / 12.0);
                }
                const auto ratio = v.ratioOf;
                v.psola.setShift (ratio, linked ? ratio * fShift : fShift);
                v.psola.idleShifted (1);
                const auto formantTotal = linked ? semis + formantSt : formantSt; // (the tilt's gain is a cache of its key)
                shifted = std::max (shifted, std::abs (semis) + std::abs (formantTotal));
            }
            still += ((unshifted ? 1.0 : 0.0) - still) * fade;
            if (stereo)
                apart += (std::min (1.0, shifted / 0.5) * (1.0 - still) - apart) * fade;
            if (amount > 0.0)
                for (int c = 0; c < channels; ++c)
                {
                    dcY[c] = sh - dcX[c] + dcA * dcY[c];
                    dcX[c] = sh;
                }
        }
        dryPos += n;
        if (stereo)
            lagPos += n;
        const auto& v0 = voices[0];
        meterSung.store ((float) v0.sung, std::memory_order_relaxed);
        meterOut.store (v0.sung > 0.0 ? (float) (v0.sung + v0.shift + pitchSt) : -1.0f, std::memory_order_relaxed);
    }

    struct Voice
    {
        vocal::PitchDetector det;
        vocal::Psola psola;
        double sung = -1.0, wanted = 0.0, shift = 0.0, unvoicedFor = 1e9;
        double fast = 0.0, slow = 0.0, plainLeft = 0.0; // round 190ho: the level rise at a sung onset
        int target = -1;
        // round 190zk: exp2 (ratioKey / 12) and the tilt's gain at tiltKey, while the key holds (NaN: none yet)
        double ratioKey = std::numeric_limits<double>::quiet_NaN(), ratioOf = 1.0;
        double tiltKey = std::numeric_limits<double>::quiet_NaN();
        float tiltOf = 1.0f;
    };
    static constexpr int dryRing = 16384, lagRing = 1024;
    double sr = 44100.0;
    int hop = 128, latency = 1264, rightLag = 60;
    std::array<Voice, 2> voices;
    std::vector<float> dry, lagLine;
    std::int64_t dryPos = 0, lagPos = 0;
    double still = 1.0, apart = 0.0;
    float dcA = 0.999f, dcX[2] {}, dcY[2] {};
    std::atomic<float> meterSung { -1.0f }, meterOut { -1.0f }, meterMidi { 0.0f };
    const NoteMask* held = nullptr;
    int heldCount = 0;
    fxsleep::Guard restGuard; // round 190zq: core/FxSleep.h
    std::int64_t quietRun = 0; // round 190zq: samples of zeros in since the last sound (or the last rest check)
};
} // namespace

std::unique_ptr<Effect> make()
{
    auto e = std::make_unique<Shifter>();
    e->prepare (44100.0);
    return e;
}
} // namespace lynx::voiceshift
