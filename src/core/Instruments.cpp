#include "core/FruityDance.h"
#include "core/FruitySlicer.h"
#include "core/Instruments.h"
#include "core/HostSlide.h"
#include "core/HostTimelineScope.h"
#include "core/SynthParams.h"
#include "core/FpcInstrument.h"
#include "core/ControlSurface.h"
#include "core/VoltageController.h"
#include "core/Vfx.h"
#include "core/VideoPlayer.h"
#include "core/MidiOut.h"
#include "core/Scheduler.h"
#include "core/ClipOps.h"
#include "core/ClipEnvelope.h"
#include "core/ChannelPoly.h"
#include "core/Simd.h"

#include "core/DirectWave.h"
#include "core/FlSynths.h"
#include "core/DetMath.h" // round 190zq-A2
#include "core/FlResampler.h"
#include "core/FlSettings.h"
#include "core/TimeStretch.h"
#include "core/FlVoiceProcessor.h"
#include "core/DrumSynthLive.h"
#include "core/Gms.h"
#include "core/Harmless.h"
#include "core/Morphine.h"
#include "core/SytrusEngine.h"
#include "core/Harmor.h"
#include "core/MiniSynth.h"
#include "core/PocketSuperSaw.h"
#include "core/FmSynth.h"
#include "core/physmod/LynxModel.h"
#include "core/WavetableSynth.h"
#include "core/Braid.h"
#include "core/SimSynth.h"
#include "core/Wasp.h"
#include "core/Plucked.h"
#include "core/SoundFont.h"
#include "core/BeepMap.h"
#include "core/Sawer.h"
#include "core/FlmPad.h"
#include "core/Drumaxx.h"
#include "core/Granulizer.h"
#include "core/WaveTraveller.h"
#include "core/SlicexInstrument.h"
#include "core/Slayer.h"
#include "core/Ogun.h"
#include "core/TransistorBass.h"
#include "core/Dx10.h"
#include "core/Kepler.h"
#include "core/PoiZone.h"
#include "core/BassDrum.h"
#include "core/FruitKick.h"
#include "core/LynxDrums.h"
#include "core/Toxic.h"
#include "core/ThreeOsc.h"
#include "core/PhysicalModels.h"

#include <algorithm>
#include <limits>
#include <utility>
#include <atomic>

#include <cmath>
#include <complex>

namespace lynx
{
namespace
{
// An audio clip voice's fade gain at its position: FL's S curve (shape bits), with its tension, as FL's voices compute it (a
// fade of N samples: x = (i + 1) / (N + 1), REA round 180d), or straight fades (FL's shape 1, and projects from before it).
// A comp crossfade (shape bits 3 / 4, round 177c) is the equal-power curve, which wins over the others and has no tension.
float clipFadeGainOf (float elapsed, float remaining, float in, float out, std::uint8_t shape, float inTension, float outTension) noexcept
{
    auto gain = 1.0f;
    if (in > 0.0f && elapsed < in && (shape & 8) != 0)
        gain *= clipops::equalPowerCurve (elapsed / in);
    else if (in > 0.0f && elapsed < in)
    {
        const auto y = (shape & 1) != 0 ? clipops::crossfadeCurve ((elapsed + 1.0f) / (in + 1.0f)) : elapsed / in;
        gain *= inTension != 0.0f ? clipops::fadeTensionCurve (y, inTension) : y;
    }
    if (out > 0.0f && remaining < out && (shape & 16) != 0)
        gain *= clipops::equalPowerCurve (std::max (0.0f, remaining) / out);
    else if (out > 0.0f && remaining < out)
    {
        const auto y = (shape & 2) != 0 ? clipops::crossfadeCurve (std::max (0.0f, remaining) / (out + 1.0f)) : std::max (0.0f, remaining) / out;
        gain *= outTension != 0.0f ? clipops::fadeTensionCurve (y, outTension) : y;
    }
    return gain;
}

// 1 / channelGain at FL's default channel volume (10000 of 12800)
float audioClipUnity() noexcept
{
    static const float unity = 1.0f / channelGain (10000.0f / 12800.0f);
    return unity;
}
} // namespace

namespace
{
constexpr double twoPi = 6.283185307179586;

// Per-sample factor for an exponential decay that drops 60 dB in `seconds`.
float decayCoefficient (double seconds, double sampleRate) noexcept
{
    return (float) std::exp (std::log (0.001) / (seconds * sampleRate));
}

// In-place complex radix-2 FFT (wavetables for the spectral oscillator)
void fftInPlace (std::vector<std::complex<double>>& a, bool inverse)
{
    const auto n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        auto bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const auto w = std::polar (1.0, (inverse ? 2.0 : -2.0) * twoPi / 2.0 / (double) len);
        for (std::size_t i = 0; i < n; i += len)
        {
            std::complex<double> wn (1.0, 0.0);
            for (std::size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * wn;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                wn *= w;
            }
        }
    }
}

double midiToHz (int key) noexcept
{
    return 440.0 * std::pow (2.0, (key - 69) / 12.0);
}

// ---------------------------------------------------------------------------
// Drums: each hit takes a voice; a few voices allow short overlaps.

struct DrumVoice
{
    bool active = false;
    float level = 0.0f;     // amplitude envelope
    float velocity = 0.0f;
    double phase = 0.0;
    double pitchEnv = 0.0;  // kick/snare: pitch envelope
    float filterState = 0.0f;
    float lastNoise = 0.0f;
    float lastHighPass = 0.0f;
    int age = 0;            // samples since the hit
    float panL = 1.0f, panR = 1.0f; // the note's own pan (issue #63)
    double pitchRatio = 1.0;        // the note's fine pitch
    Noise noise;                    // round 190yu (ChannelDef::engineRev 18): the voice's own noise (snare / hat / clap)
};

void voicePan (float pan, float& left, float& right) noexcept;

class DrumInstrument final : public Instrument
{
public:
    // Round 190sy: the numbers below were constants until the drums got an editor; they are the channel's values now
    // (core/LynxDrums.h), and their defaults are the old constants, converted exactly (bit-identical renders)
    explicit DrumInstrument (InstrumentKind k) : kind (k)
    {
        for (int i = 0; i < lynxdrums::paramCount; ++i)
            values[(std::size_t) i].store (lynxdrums::defaultValue (k, i));
    }

    void prepare (double sr) noexcept override
    {
        sampleRate = sr;
        taken = 0; // (the coefficients follow the new rate)
        take();
        allNotesOff();
    }

    // UI thread: the channel's values; the audio thread takes them at its next call
    void configure (const ChannelDef& channel, double) noexcept override
    {
        bool changed = false;
        for (int i = 0; i < lynxdrums::paramCount; ++i)
        {
            const auto d = lynxdrums::defaultValue (kind, i);
            if (! std::isfinite (d))
                continue;
            const auto v = lynxdrums::value (channel, i);
            if (values[(std::size_t) i].exchange (v) != v)
                changed = true;
        }
        if (changed)
            version.fetch_add (1);
        sampleExact.store (channel.engineRev >= 18, std::memory_order_relaxed); // (round 190yu, see render)
    }

    // automation and links (AutomationTargetKind::channelParam with the parameter's index), 0…1 over its range
    void setParameter (int index, float value01) noexcept override
    {
        const auto* p = findEngineParam (lynxdrums::params (kind), index);
        if (p == nullptr || ! std::isfinite (value01))
            return;
        values[(std::size_t) index].store (p->raw (value01));
        version.fetch_add (1);
    }

    void noteOn (int, float velocity) noexcept override
    {
        take();
        // Steals the oldest voice if all are busy.
        DrumVoice* target = &voices[0];

        for (auto& v : voices)
        {
            if (! v.active)
            {
                target = &v;
                break;
            }

            if (v.age > target->age)
                target = &v;
        }

        *target = {};
        if (sampleExact.load (std::memory_order_relaxed)) // round 190yu: the voice's noise starts from a draw of the instrument's generator at the hit
        {
            noiseGen.next();
            target->noise.state = noiseGen.state | 1u;
        }
        target->active = true;
        target->level = 1.0f;
        target->velocity = velocity;
        target->pitchEnv = 1.0;
        // issue #63: the note's pan and fine pitch (the Channel Rack's graph editor / the piano roll); centred notes
        // stay bit for bit as before
        if (nextPan != 0.0f)
            voicePan (nextPan, target->panL, target->panR);
        if (nextCents != 0.0f)
            target->pitchRatio = std::pow (2.0, (double) nextCents / 1200.0);
        nextPan = nextCents = 0.0f;
    }

    void setNextNoteExpression (float pan, float cents, bool) noexcept override
    {
        nextPan = std::isfinite (pan) ? std::clamp (pan, -1.0f, 1.0f) : 0.0f;
        nextCents = std::isfinite (cents) ? std::clamp (cents, -4800.0f, 4800.0f) : 0.0f;
    }

    void noteOff (int) noexcept override {} // drums play until the end of the decay

    void allNotesOff() noexcept override
    {
        for (auto& v : voices)
            v.active = false;
    }

    // Round 190yu (ChannelDef::engineRev 18): a voice ends at the sample its level falls below 0.0005 (before: at the
    // end of the host's block, so it sounded on for up to a block and the next hit's noise started further along the
    // shared generator), and each voice draws its noise from its own generator (before: the voices took turns on the
    // instrument's one, a block each, so overlapping hits shared the noise by block). Every host block size then gives
    // the same samples (Kick ESR −72.6 dB, Snare / Hat / Clap +2 … +3 dB between blocks 32 and 512 before).
    void render (float* left, float* right, int n, float gl, float gr) noexcept override
    {
        take();
        exactVoices = sampleExact.load (std::memory_order_relaxed);
        // Round 190yu (revision 18): the noise's high pass keeps its corner in Hz (the Tone coefficient is the one at
        // 44.1 kHz: a^(44100 / rate)) and the white noise keeps its level per Hz (× √(rate / 44100)); before, both were
        // per sample, so at 96 kHz the corner sat an octave higher and the noise 3.4 dB lower in every band
        if (! exactVoices)
            hpCoef = settings.highPass, noiseGain = 1.0f;
        else if (hpFrom != settings.highPass || hpRate != sampleRate)
        {
            hpFrom = settings.highPass, hpRate = sampleRate;
            hpCoef = (float) std::pow ((double) settings.highPass, 44100.0 / sampleRate);
            noiseGain = (float) std::sqrt (sampleRate / 44100.0);
        }
        const auto level = settings.level;
        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            // round 190yy: the loop is built per drum and revision (the same samples; no switch or revision test per sample)
            switch (kind)
            {
                case InstrumentKind::kick: exactVoices ? voiceLoop<InstrumentKind::kick, true> (v, left, right, n, gl, gr, level)
                                                       : voiceLoop<InstrumentKind::kick, false> (v, left, right, n, gl, gr, level); break;
                case InstrumentKind::snare: exactVoices ? voiceLoop<InstrumentKind::snare, true> (v, left, right, n, gl, gr, level)
                                                        : voiceLoop<InstrumentKind::snare, false> (v, left, right, n, gl, gr, level); break;
                case InstrumentKind::hat: exactVoices ? voiceLoop<InstrumentKind::hat, true> (v, left, right, n, gl, gr, level)
                                                      : voiceLoop<InstrumentKind::hat, false> (v, left, right, n, gl, gr, level); break;
                case InstrumentKind::clap: exactVoices ? voiceLoop<InstrumentKind::clap, true> (v, left, right, n, gl, gr, level)
                                                       : voiceLoop<InstrumentKind::clap, false> (v, left, right, n, gl, gr, level); break;
                default:
                    for (int i = 0; i < n; ++i)
                    {
                        const auto s = nextSample (v) * v.velocity * level; // (Level 100 % = × 1: exact)
                        left[i] += s * gl * v.panL;
                        right[i] += s * gr * v.panR;
                        if (exactVoices && v.level < 0.0005f)
                            break;
                    }
                    break;
            }

            if (v.level < 0.0005f)
                v.active = false;
        }
    }

    std::uint8_t transportNeeds() const noexcept override { return transportNone; } // (round 190zj: reads no transport call)
    bool idle() const noexcept override
    {
        return std::none_of (voices.begin(), voices.end(), [] (const auto& v) { return v.active; });
    }
    int voicesSounding() const noexcept override // (issue #496)
    {
        return (int) std::count_if (voices.begin(), voices.end(), [] (const auto& v) { return v.active; });
    }

private:
    // one voice over a block (round 190yy): nextSample's arithmetic for drum K at revision 18 or later (Exact) or before,
    // on copies of the voice and of the settings it reads (the output's float stores cannot alias them, so they stay in
    // registers), written back after the block
    template <InstrumentKind K, bool Exact>
    void voiceLoop (DrumVoice& voice, float* left, float* right, int n, float gl, float gr, float level) noexcept
    {
        DrumVoice v = voice;
        auto gen = noiseGen;
        const auto minHz = settings.minHz;
        const auto sweep = sweepHz;
        const auto rate = sampleRate;
        const auto tau = twoPi;
        const auto body = settings.body;
        const auto snap = settings.snap;
        const auto spread = settings.spreadMs;
        const auto burstEnd = burstMs;
        const auto down = decay;
        const auto pitchDown = pitchDecay;
        const auto hp = hpCoef;
        const auto gain = noiseGain;
        const auto highPassOf = [hp] (DrumVoice& d, float x) noexcept { // (highPass)
            const auto y = hp * (d.filterState + x - d.lastNoise);
            d.lastNoise = x;
            d.filterState = y;
            return y;
        };
        const auto source = [&] () noexcept { return Exact ? gain * v.noise.next() : gen.next(); };
        for (int i = 0; i < n; ++i)
        {
            float out;
            if constexpr (K == InstrumentKind::kick)
            {
                const auto hz = (minHz + sweep * v.pitchEnv) * v.pitchRatio;
                v.phase += tau * hz / rate;
                out = (float) std::sin (v.phase) * v.level;
            }
            else if constexpr (K == InstrumentKind::snare)
            {
                const auto hz = (minHz + sweep * v.pitchEnv) * v.pitchRatio;
                v.phase += tau * hz / rate;
                const auto tone = (float) std::sin (v.phase) * (float) v.pitchEnv;
                const auto noise = highPassOf (v, source());
                out = (body * tone + snap * noise) * v.level;
            }
            else if constexpr (K == InstrumentKind::hat)
                out = 0.8f * highPassOf (v, source()) * v.level;
            else
            {
                const auto ms = v.age * 1000.0 / rate;
                const auto burst = ms < burstEnd ? (float) std::exp (-std::fmod (ms, spread) / 2.0) : 1.0f;
                const auto hpOut = highPassOf (v, source()); // (bandPass)
                const auto band = 0.5f * (hpOut + v.lastHighPass);
                v.lastHighPass = hpOut;
                out = 0.8f * band * v.level * burst;
            }
            v.level *= down;
            v.pitchEnv *= pitchDown;
            ++v.age;
            const auto s = out * v.velocity * level;
            left[i] += s * gl * v.panL;
            right[i] += s * gr * v.panR;
            if (Exact && v.level < 0.0005f)
                break;
        }
        voice = v;
        noiseGen = gen;
    }

    float nextSample (DrumVoice& v) noexcept
    {
        float out = 0.0f;

        switch (kind)
        {
            case InstrumentKind::kick:
            {
                const auto hz = (settings.minHz + sweepHz * v.pitchEnv) * v.pitchRatio; // sweep Max → Min (155 → 45 Hz)
                v.phase += twoPi * hz / sampleRate;
                out = (float) std::sin (v.phase) * v.level;
                break;
            }

            case InstrumentKind::snare:
            {
                const auto hz = (settings.minHz + sweepHz * v.pitchEnv) * v.pitchRatio; // (240 → 180 Hz)
                v.phase += twoPi * hz / sampleRate;
                const auto tone = (float) std::sin (v.phase) * (float) v.pitchEnv;
                const auto noise = highPass (v, exactVoices ? noiseGain * v.noise.next() : noiseGen.next());
                out = (settings.body * tone + settings.snap * noise) * v.level; // (Body 50 %, Snap 70 %)
                break;
            }

            case InstrumentKind::hat:
                out = 0.8f * highPass (v, exactVoices ? noiseGain * v.noise.next() : noiseGen.next()) * v.level;
                break;

            case InstrumentKind::clap:
            {
                // A few short snaps (Snaps, Spread ms apart; 3 × 10 ms) followed by a tail: mimics several hands.
                const auto ms = v.age * 1000.0 / sampleRate;
                const auto burst = ms < burstMs ? (float) std::exp (-std::fmod (ms, settings.spreadMs) / 2.0) : 1.0f;
                out = 0.8f * bandPass (v, exactVoices ? noiseGain * v.noise.next() : noiseGen.next()) * v.level * burst;
                break;
            }

            case InstrumentKind::synth:
            case InstrumentKind::sampler:
            case InstrumentKind::audioClip:
            case InstrumentKind::plugin:
            case InstrumentKind::controller:
            case InstrumentKind::midiOut:
            case InstrumentKind::layer:
            case InstrumentKind::dashboard:
            case InstrumentKind::voltage:
            case InstrumentKind::vfx:
            case InstrumentKind::videoplayer:
            case InstrumentKind::patcher:
            case InstrumentKind::sakura:
            case InstrumentKind::drumpad:
            case InstrumentKind::boobass:
            case InstrumentKind::drumsynth:
            case InstrumentKind::harmless:
            case InstrumentKind::sytrus:
            case InstrumentKind::harmor:
            case InstrumentKind::gms:
            case InstrumentKind::morphine:
            case InstrumentKind::ogun:
            case InstrumentKind::minisynth:
            case InstrumentKind::dx10:
            case InstrumentKind::kepler:
            case InstrumentKind::keplerExo:
            case InstrumentKind::poizone:
            case InstrumentKind::fruitkick:
            case InstrumentKind::bassdrum:
            case InstrumentKind::toxic:
            case InstrumentKind::threeosc:
            case InstrumentKind::autogun:
            case InstrumentKind::transistorbass:
            case InstrumentKind::simsynth:
            case InstrumentKind::wasp:
            case InstrumentKind::plucked:
            case InstrumentKind::beepmap:
            case InstrumentKind::sawer:
            case InstrumentKind::flkeys:
            case InstrumentKind::granulizer:
            case InstrumentKind::wavetraveller:
            case InstrumentKind::fruityslicer:
            case InstrumentKind::slicex:
            case InstrumentKind::fpc:
            case InstrumentKind::pocketSuperSaw:
            case InstrumentKind::tetra:
            case InstrumentKind::helix:
            case InstrumentKind::braid:
            case InstrumentKind::lynxModel:
            case InstrumentKind::drumaxx:
            case InstrumentKind::slayer:
            case InstrumentKind::fruitydance:
            case InstrumentKind::directwave:
            case InstrumentKind::soundfont:
                break;
        }

        v.level *= decay;
        v.pitchEnv *= pitchDecay;
        ++v.age;
        return out;
    }

    // Simple 1st-order high-pass (difference), good enough for cymbal noise (Tone: the coefficient, 0.85 by default).
    float highPass (DrumVoice& v, float x) const noexcept
    {
        const auto y = hpCoef * (v.filterState + x - v.lastNoise); // (settings.highPass before revision 18)
        v.lastNoise = x;
        v.filterState = y;
        return y;
    }

    // Cheap band-pass: high-pass followed by a two-point average.
    float bandPass (DrumVoice& v, float x) const noexcept
    {
        const auto hp = highPass (v, x);
        const auto y = 0.5f * (hp + v.lastHighPass);
        v.lastHighPass = hp;
        return y;
    }

    // (audio thread) the values the UI or automation sent since the last call, and the coefficients they give
    void take() noexcept
    {
        const auto now = version.load();
        if (now == taken)
            return;
        taken = now;
        for (int i = 0; i < lynxdrums::paramCount; ++i)
            lynxdrums::applyValue (kind, settings, i, values[(std::size_t) i].load());
        decay = decayCoefficient (settings.ampDecayMs / 1000.0, sampleRate);
        pitchDecay = decayCoefficient (settings.pitchDecayMs / 1000.0, sampleRate);
        sweepHz = settings.maxHz - settings.minHz;
        burstMs = (double) settings.snaps * settings.spreadMs;
    }

    InstrumentKind kind;
    double sampleRate = 44100.0;
    float decay = 0.999f;
    double pitchDecay = 0.999;
    lynxdrums::Settings settings;
    double sweepHz = 110.0, burstMs = 30.0;
    std::array<std::atomic<float>, lynxdrums::paramCount> values {};
    std::atomic<std::uint32_t> version { 1 };
    std::uint32_t taken = 0;
    std::array<DrumVoice, 4> voices {};
    Noise noiseGen;
    float nextPan = 0.0f, nextCents = 0.0f;
    std::atomic<bool> sampleExact { false }; // round 190yu: the channel's revision is 18 or later (configure)
    bool exactVoices = false;                // (the audio thread's copy, taken at each render)
    float hpCoef = 0.85f, noiseGain = 1.0f, hpFrom = -1.0f; // (round 190yu: the noise's high pass and level at the rate)
    double hpRate = 0.0;
};

// Per-voice pan gains (constant power, 1 at center).
void voicePan (float pan, float& left, float& right) noexcept
{
    const auto angle = (std::clamp (pan, -1.0f, 1.0f) + 1.0f) * 0.25f * 3.14159265f;
    left = std::cos (angle) * 1.41421356f;
    right = std::sin (angle) * 1.41421356f;
}

// ---------------------------------------------------------------------------
// Simple polyphonic synth: sawtooth with low-pass and AR envelope.

// ---------------------------------------------------------------------------
// Modulation envelopes (cutoff and pitch), per voice: 0 attack, 1 hold, 2 decay,
// 3 sustain, 4 release. Straight segments (tension 0, the FL default; REA_rodada3 §1.5).

struct ModState
{
    float level = 0.0f;
    float releaseStep = 0.0f; // fixed on note release: from the current level down to 0
    int stage = 0, held = 0;
    // Toxic shape: samples left in the current 128-sample block, elapsed time and the block's target/coefficient
    int blockLeft = 0;
    double elapsed = 0.0;
    float target = 0.0f, coefficient = 0.0f;
};

struct ModCoefficients
{
    bool active = false, toxic = false;
    float amount = 0.0f, attackStep = 1.0f, decayStep = 1.0f, releasePerLevel = 1.0f, sustain = 0.0f;
    float toxicAttack = 0.0f, toxicDecay = 0.0f, toxicRelease = 0.0f; // per-sample coefficients
    int holdSamples = 0;

    static ModCoefficients make (const ModEnvelope& e, double sampleRate) noexcept
    {
        ModCoefficients c;
        c.active = e.amount != 0.0f;
        c.amount = e.amount;
        if (e.shape == 1)
        {
            // REA_rodada33 §2.1–2.2: times in seconds (floor 0.001), sustain level as is
            auto seconds = [] (float t) { return std::max (t, 0.001f); };
            c.toxic = true;
            c.attackStep = seconds (e.attack); // the attack stage lasts while elapsed < A
            c.sustain = e.sustain;
            c.toxicAttack = (float) (8.82 / ((double) seconds (e.attack) * 39.441975 * sampleRate));
            c.toxicDecay = (float) (8.82 / ((double) seconds (e.decay) * sampleRate));
            c.toxicRelease = (float) (8.82 / ((double) seconds (e.release) * sampleRate));
            return c;
        }
        c.attackStep = (float) (1.0 / (std::max (0.0005, (double) e.attack) * sampleRate));
        c.holdSamples = (int) (std::max (0.0f, e.hold) * sampleRate);
        c.sustain = std::clamp (e.sustain, 0.0f, 1.0f);
        c.decayStep = (float) ((1.0 - c.sustain) / (std::max (0.0005, (double) e.decay) * sampleRate)); // from 1 to sustain
        c.releasePerLevel = (float) (1.0 / (std::max (0.002, (double) e.release) * sampleRate));
        return c;
    }

    void advance (ModState& m) const noexcept
    {
        if (toxic)
        {
            // stage chosen at each block start (released → 0, attack → 5 while elapsed < A, else decay → S + 1e-7);
            // one-pole step every sample, clipped at 1
            if (--m.blockLeft < 0)
            {
                m.blockLeft = 127;
                if (m.stage == 4)
                    m.target = 0.0f, m.coefficient = toxicRelease;
                else if ((double) attackStep <= m.elapsed)
                    m.target = sustain + 1.0e-7f, m.coefficient = toxicDecay;
                else
                    m.target = 5.0f, m.coefficient = toxicAttack;
                m.elapsed += 128.0 / 44100.0;
            }
            m.level = std::min (1.0f, (m.target - m.level) * m.coefficient + m.level);
            return;
        }
        switch (m.stage)
        {
            case 0:
                m.level += attackStep;
                if (m.level >= 1.0f) { m.level = 1.0f; m.stage = 1; }
                break;
            case 1:
                if (++m.held >= holdSamples) m.stage = 2;
                break;
            case 2:
                m.level -= decayStep;
                if (m.level <= sustain) { m.level = sustain; m.stage = 3; }
                break;
            case 3: break;
            default: m.level = std::max (0.0f, m.level - m.releaseStep); break;
        }
    }

    void release (ModState& m) const noexcept
    {
        m.stage = 4;
        m.releaseStep = m.level * releasePerLevel;
    }
};

// Channel LFO, advanced on the control tick.
struct LfoState
{
    double phase = 0.0;
    float fade = 0.0f;
    double delayLeft = 0.0; // samples
};

struct LfoCoefficients
{
    bool active = false;
    float amount = 0.0f;
    double increment = 0.0; // cycles per sample
    double delaySamples = 0.0;
    float fadeStep = 1.0f;   // per sample
    int shape = 0;
    bool global = false;
    double cyclesPerTick = 0.0; // global: phase = song position (ticks) × this

    static LfoCoefficients make (const ChannelLfo& l, double sampleRate, double bpm) noexcept
    {
        LfoCoefficients c;
        c.active = l.amount != 0.0f;
        c.amount = l.amount;
        const auto unit = l.sync ? 60.0 / std::max (1.0, bpm) : 1.0; // beats -> seconds
        c.increment = 1.0 / (std::max (0.005, (double) l.period * unit) * sampleRate);
        const auto timeUnit = l.secondsTiming ? 1.0 : unit;
        c.delaySamples = std::max (0.0, (double) l.delay * timeUnit * sampleRate);
        c.fadeStep = l.attack > 0.0f ? (float) (1.0 / ((double) l.attack * timeUnit * sampleRate)) : 1.0f;
        c.shape = std::clamp (l.shape, 0, 2);
        c.global = l.global;
        // period in beats (synced) or in seconds converted via BPM
        const auto periodBeats = l.sync ? std::max (0.005, (double) l.period) : std::max (0.005, (double) l.period) * std::max (1.0, bpm) / 60.0;
        c.cyclesPerTick = 1.0 / (periodBeats * ppq);
        return c;
    }

    // `songTicks`: song position (a global LFO starts at its phase; delay and fade-in stay per note)
    void start (LfoState& s, double songTicks = 0.0) const noexcept
    {
        s = { 0.0, fadeStep >= 1.0f ? 1.0f : 0.0f, delaySamples };
        if (global)
        {
            s.phase = songTicks * cyclesPerTick;
            s.phase -= std::floor (s.phase);
        }
    }

    // advances `n` samples and returns the output (±1, fade-in already applied)
    float tick (LfoState& s, int n) const noexcept
    {
        if (s.delayLeft > 0.0)
        {
            s.delayLeft -= n;
            return 0.0f;
        }

        s.phase += increment * n;
        s.phase -= std::floor (s.phase);
        s.fade = std::min (1.0f, s.fade + fadeStep * (float) n);
        const auto p = s.phase;
        float value = 0.0f;

        switch (shape)
        {
            case 1: value = (float) (p < 0.25 ? 4.0 * p : p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0); break;
            case 2: value = p < 0.5 ? 1.0f : -1.0f; break;
            default: value = (float) std::sin (6.283185307179586 * p); break;
        }

        return value * s.fade;
    }
};

// "TPT" SVF low-pass coefficients (stable at any cutoff), shared by the synth and the sampler.
// The same filter gives all four responses (mode: 0 low-pass, 1 band-pass, 2 high-pass,
// 3 band-stop), like the LP/BP/HP/BS types of FL's channel filter.
struct SvfCoefficients
{
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 2.0f;
    int mode = 0;
    // 4-pole ladder (Toxic Biohazard, REA_rodada26 §2): f = 2fc/fs, k = 3.6f − 1.6f² − 1, p = (k + 1)/2, feedback
    // res·R(u) with u = (log2 fc − 5)/9; stages s = (x + x_prev)·p − k·s_prev; input saturated by
    // v·(1 − 3a + 4a² − 2a³), a = min(|v|/15, 1). (FL builds its table for 44.1 kHz; LYNX keeps fc in Hz at any rate.)
    bool ladder = false;
    float lp = 0.0f, lk = 0.0f, feedback = 0.0f;

    void setLadder (double cutoffHz, float resonance, double sampleRate, int filterMode) noexcept
    {
        ladder = true;
        mode = std::clamp (filterMode, 0, 2);
        const auto fc = std::clamp (cutoffHz, 32.0, 16384.0 * sampleRate / 44100.0);
        const auto f = 2.0 * fc / sampleRate;
        const auto kk = 3.6 * f - 1.6 * f * f - 1.0, p = (kk + 1.0) / 2.0;
        const auto u = std::clamp ((std::log2 (fc) - 5.0) / 9.0, 0.0, 1.0);
        const auto r = 1.96 * std::pow (1.0 - u, 1.5)
                       + 0.98 * (0.95 * std::exp ((1.0 - p) * 1.386249) + (u > 0.7 ? 8.0 / 9.0 * (u - 0.7) * (u - 0.7) : 0.0));
        lp = (float) p;
        lk = (float) kk;
        feedback = (float) (std::clamp (resonance, 0.0f, 1.0f) * r);
    }

    // state: s1…s4 and the previous input of each stage
    float processLadder (float in, std::array<float, 8>& st) const noexcept
    {
        auto v = in - feedback * st[3];
        const auto a = std::min (std::abs (v) / 15.0f, 1.0f);
        v *= 1.0f - 3.0f * a + 4.0f * a * a - 2.0f * a * a * a;
        auto x = v;
        for (int i = 0; i < 4; ++i)
        {
            const auto s = (x + st[(std::size_t) i + 4]) * lp - lk * st[(std::size_t) i];
            st[(std::size_t) i + 4] = x;
            st[(std::size_t) i] = s;
            x = s;
        }
        switch (mode)
        {
            case 1: return st[2] - st[3];
            case 2: return v - st[3];
            default: return st[3];
        }
    }

    void set (double cutoffHz, float resonance, double sampleRate, int filterMode = 0, bool useLadder = false) noexcept
    {
        if (useLadder)
        {
            setLadder (cutoffHz, resonance, sampleRate, filterMode);
            return;
        }
        ladder = false;
        const auto fc = std::clamp (cutoffHz, 20.0, sampleRate * 0.45);
        const auto g = (float) std::tan (3.14159265358979 * fc / sampleRate);
        k = 2.0f - 1.9f * std::clamp (resonance, 0.0f, 1.0f); // 2 = no resonance
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        mode = std::clamp (filterMode, 0, 3);
    }

    float process (float in, float& low, float& band) const noexcept
    {
        const auto v3 = in - low;
        const auto v1 = a1 * band + a2 * v3;
        const auto v2 = low + a2 * band + a3 * v3;
        band = 2.0f * v1 - band;
        low = 2.0f * v2 - low;

        switch (mode)
        {
            case 1: return v1;
            case 2: return in - k * v1 - v2;
            case 3: return in - k * v1;
            default: return v2;
        }
    }
};

// Kepler's chorus (REA_rodada26 §3): mono input → high-pass (0.5 Hz) → two RBJ low-passes (7 kHz, Q 0.707) →
// one delay line read by two taps (L and R LFO phases) with Catmull-Rom interpolation → 1-pole low-pass 7 kHz →
// equal-power mix (m → 0.5). Delay = base + depth·w(LFO), smoothed by s = 1 − 0.1^(20/fs). Noise/gate not modelled.
class KeplerChorus
{
public:
    void prepare (double sr) noexcept
    {
        sampleRate = sr;
        smooth = 1.0 - std::pow (0.1, 20.0 / sr);
        const auto th = std::tan (3.141592653589793 * 0.5 / sr);
        hpB = 1.0 / (1.0 + th);
        hpA = (1.0 - th) / (1.0 + th);
        const auto tl = std::tan (3.141592653589793 * 7000.0 / sr);
        lpB = tl / (1.0 + tl);
        lpA = (1.0 - tl) / (1.0 + tl);
        const auto w0 = 2.0 * 3.141592653589793 * 7000.0 / sr, alpha = std::sin (w0) / (2.0 * 0.707), a0 = 1.0 + alpha;
        bq = { (1.0 - std::cos (w0)) / 2.0 / a0, (1.0 - std::cos (w0)) / a0, (1.0 - std::cos (w0)) / 2.0 / a0,
               -2.0 * std::cos (w0) / a0, (1.0 - alpha) / a0 };
        reset();
    }

    void reset() noexcept
    {
        line.fill (0.0f);
        write = 0;
        phase = 0.0f;
        delay = { 0.01, 0.01 };
        mix = 0.0;
        outputGain = 0.0;
        hpX = hpY = 0.0;
        biquad = {};
        post = {};
    }

    // in place on a mono-summed signal; left/right receive the stereo result
    void process (float* left, float* right, int n, int mode) noexcept
    {
        const auto rate = mode == 3 ? 8.0 : mode == 2 ? 0.6 : 0.4;
        const auto offset = mode == 3 ? 0.0286111f : 0.5f;
        const auto base = mode == 3 ? 0.00285 : 0.00108, depth = mode == 3 ? 0.00052 : 0.00415;
        const auto increment = (float) (rate / sampleRate);
        for (int i = 0; i < n; ++i)
        {
            const double dry = 0.5 * ((double) left[i] + right[i]);
            // pre-filter (high-pass, then two low-pass biquads) into the delay line
            const auto hp = hpB * (dry - hpX) + hpA * hpY;
            hpX = dry;
            hpY = hp;
            auto x = hp;
            for (auto& st : biquad)
            {
                const auto y = bq[0] * x + st[0];
                st[0] = bq[1] * x - bq[3] * y + st[1];
                st[1] = bq[2] * x - bq[4] * y;
                x = y;
            }
            line[(std::size_t) write] = (float) x;

            mix += (0.5 - mix) * smooth;
            outputGain += (1.0 - outputGain) * smooth; // the unit fades in after it starts (§3.3 step 10)
            const auto wetGain = std::sqrt (mix), dryGain = std::sqrt (1.0 - mix);
            for (int c = 0; c < 2; ++c)
            {
                auto ph = phase + (c == 1 ? offset : 0.0f);
                ph -= std::floor (ph);
                const double w = mode == 3 ? (std::sin (2.0 * 3.141592653589793 * ph) + 1.0) / 2.0
                                 : ph < 0.25f ? 2.0 * ph + 0.5 : ph < 0.75f ? 1.5 - 2.0 * ph : 2.0 * ph - 1.5;
                auto& d = delay[(std::size_t) c];
                d += (base + depth * w - d) * smooth;
                const auto samples = d * sampleRate;
                const auto whole = (int) samples;
                const auto t = samples - whole;
                auto tap = [&] (int back) { return (double) line[(std::size_t) ((write - back) & mask)]; };
                const auto y0 = tap (whole - 1), y1 = tap (whole), y2 = tap (whole + 1), y3 = tap (whole + 2);
                const auto wet = y1 + 0.5 * t * (y2 - y0 + t * (2.0 * y0 - 5.0 * y1 + 4.0 * y2 - y3 + t * (3.0 * (y1 - y2) + y3 - y0)));
                auto& p = post[(std::size_t) c];
                const auto filtered = lpB * (wet + p[0]) + lpA * p[1];
                p[0] = wet;
                p[1] = filtered;
                (c == 0 ? left : right)[i] = (float) ((filtered * wetGain + dry * dryGain) * outputGain);
            }
            phase += increment;
            if (phase >= 1.0f)
                phase -= 1.0f;
            write = (write + 1) & mask;
        }
    }

private:
    static constexpr int size = 32768, mask = size - 1;
    double sampleRate = 44100.0, smooth = 0.001;
    double hpB = 1.0, hpA = 0.0, lpB = 0.5, lpA = 0.0;
    std::array<double, 5> bq {};
    std::array<std::array<double, 2>, 2> biquad {}, post {};
    double hpX = 0.0, hpY = 0.0, mix = 0.0, outputGain = 0.0;
    std::array<double, 2> delay { 0.01, 0.01 };
    std::array<float, size> line {};
    int write = 0;
    float phase = 0.0f; // float32 LFO phase, as in FL (§3.5)
};


// ---------------------------------------------------------------------------
// Round 190gp: four synth voices side by side, in SSE2 registers (core/Simd.h: SSE2 on x86-64, NEON through sse2neon on
// ARM64, with its IEEE-exact division): each lane does a voice's own scalar arithmetic, operation for operation (no
// FMA: -ffp-contract=off; a branch becomes a select of both results, which leaves the chosen one unchanged; a double
// lane pair is two __m128d), and the voices are added to the output one after another in voice order, as the voice
// loop adds them. So the samples are the same, bit for bit (tests: SynthLanes190gpTests.inc). (GCC's own 32-byte
// vector types lower double compares lane by lane through the integer unit on SSE2: slower than the voice loop.)
namespace lanes
{
#define LYNX_LANES_INLINE [[gnu::always_inline]] inline
struct I4
{
    union { __m128i v; std::int32_t e[4]; };
    LYNX_LANES_INLINE std::int32_t& operator[] (int j) noexcept { return e[j]; }
    LYNX_LANES_INLINE std::int32_t operator[] (int j) const noexcept { return e[j]; }
};
struct F4
{
    union { __m128 v; float e[4]; };
    LYNX_LANES_INLINE float& operator[] (int j) noexcept { return e[j]; }
    LYNX_LANES_INLINE float operator[] (int j) const noexcept { return e[j]; }
};
struct D4 // (also the mask of a double compare: each lane all ones or all zeros)
{
    union { __m128d p[2]; double e[4]; };
    LYNX_LANES_INLINE double& operator[] (int j) noexcept { return e[j]; }
    LYNX_LANES_INLINE double operator[] (int j) const noexcept { return e[j]; }
};
using L4 = D4;

LYNX_LANES_INLINE F4 mk (__m128 v) noexcept { F4 r; r.v = v; return r; }
LYNX_LANES_INLINE I4 mk (__m128i v) noexcept { I4 r; r.v = v; return r; }
LYNX_LANES_INLINE D4 mk (__m128d lo, __m128d hi) noexcept { D4 r; r.p[0] = lo; r.p[1] = hi; return r; }
LYNX_LANES_INLINE F4 f4 (float x) noexcept { return mk (_mm_set1_ps (x)); }
LYNX_LANES_INLINE D4 d4 (double x) noexcept { return mk (_mm_set1_pd (x), _mm_set1_pd (x)); }
LYNX_LANES_INLINE I4 i4 (std::int32_t x) noexcept { return mk (_mm_set1_epi32 (x)); }

LYNX_LANES_INLINE F4 operator+ (F4 a, F4 b) noexcept { return mk (_mm_add_ps (a.v, b.v)); }
LYNX_LANES_INLINE F4 operator- (F4 a, F4 b) noexcept { return mk (_mm_sub_ps (a.v, b.v)); }
LYNX_LANES_INLINE F4 operator* (F4 a, F4 b) noexcept { return mk (_mm_mul_ps (a.v, b.v)); }
LYNX_LANES_INLINE F4& operator+= (F4& a, F4 b) noexcept { return a = a + b; }
LYNX_LANES_INLINE F4& operator-= (F4& a, F4 b) noexcept { return a = a - b; }
LYNX_LANES_INLINE F4& operator*= (F4& a, F4 b) noexcept { return a = a * b; }
LYNX_LANES_INLINE I4 operator< (F4 a, F4 b) noexcept { return mk (_mm_castps_si128 (_mm_cmplt_ps (a.v, b.v))); }
LYNX_LANES_INLINE I4 operator>= (F4 a, F4 b) noexcept { return mk (_mm_castps_si128 (_mm_cmpge_ps (a.v, b.v))); }

LYNX_LANES_INLINE D4 operator+ (D4 a, D4 b) noexcept { return mk (_mm_add_pd (a.p[0], b.p[0]), _mm_add_pd (a.p[1], b.p[1])); }
LYNX_LANES_INLINE D4 operator- (D4 a, D4 b) noexcept { return mk (_mm_sub_pd (a.p[0], b.p[0]), _mm_sub_pd (a.p[1], b.p[1])); }
LYNX_LANES_INLINE D4 operator* (D4 a, D4 b) noexcept { return mk (_mm_mul_pd (a.p[0], b.p[0]), _mm_mul_pd (a.p[1], b.p[1])); }
LYNX_LANES_INLINE D4 operator/ (D4 a, D4 b) noexcept { return mk (_mm_div_pd (a.p[0], b.p[0]), _mm_div_pd (a.p[1], b.p[1])); }
LYNX_LANES_INLINE D4& operator+= (D4& a, D4 b) noexcept { return a = a + b; }
LYNX_LANES_INLINE L4 operator< (D4 a, D4 b) noexcept { return mk (_mm_cmplt_pd (a.p[0], b.p[0]), _mm_cmplt_pd (a.p[1], b.p[1])); }
LYNX_LANES_INLINE L4 operator> (D4 a, D4 b) noexcept { return mk (_mm_cmpgt_pd (a.p[0], b.p[0]), _mm_cmpgt_pd (a.p[1], b.p[1])); }
LYNX_LANES_INLINE L4 operator>= (D4 a, D4 b) noexcept { return mk (_mm_cmpge_pd (a.p[0], b.p[0]), _mm_cmpge_pd (a.p[1], b.p[1])); }

LYNX_LANES_INLINE I4 operator- (I4 a, I4 b) noexcept { return mk (_mm_sub_epi32 (a.v, b.v)); }
LYNX_LANES_INLINE I4& operator-= (I4& a, I4 b) noexcept { return a = a - b; }
LYNX_LANES_INLINE I4 operator| (I4 a, I4 b) noexcept { return mk (_mm_or_si128 (a.v, b.v)); }
LYNX_LANES_INLINE I4 operator== (I4 a, I4 b) noexcept { return mk (_mm_cmpeq_epi32 (a.v, b.v)); }
LYNX_LANES_INLINE I4 operator> (I4 a, I4 b) noexcept { return mk (_mm_cmpgt_epi32 (a.v, b.v)); }
LYNX_LANES_INLINE I4 operator<= (I4 a, I4 b) noexcept { return mk (_mm_xor_si128 (_mm_cmpgt_epi32 (a.v, b.v), _mm_set1_epi32 (-1))); }

LYNX_LANES_INLINE F4 select (I4 m, F4 a, F4 b) noexcept
{
    const auto k = _mm_castsi128_ps (m.v);
    return mk (_mm_or_ps (_mm_and_ps (k, a.v), _mm_andnot_ps (k, b.v)));
}
LYNX_LANES_INLINE I4 select (I4 m, I4 a, I4 b) noexcept { return mk (_mm_or_si128 (_mm_and_si128 (m.v, a.v), _mm_andnot_si128 (m.v, b.v))); }
LYNX_LANES_INLINE D4 select (L4 m, D4 a, D4 b) noexcept
{
    return mk (_mm_or_pd (_mm_and_pd (m.p[0], a.p[0]), _mm_andnot_pd (m.p[0], b.p[0])), _mm_or_pd (_mm_and_pd (m.p[1], a.p[1]), _mm_andnot_pd (m.p[1], b.p[1])));
}
// a double compare's lanes as a float / int mask, and back
LYNX_LANES_INLINE I4 narrow (L4 m) noexcept
{
    return mk (_mm_castps_si128 (_mm_shuffle_ps (_mm_castpd_ps (m.p[0]), _mm_castpd_ps (m.p[1]), _MM_SHUFFLE (2, 0, 2, 0))));
}
LYNX_LANES_INLINE L4 widen (I4 m) noexcept { return mk (_mm_castsi128_pd (_mm_unpacklo_epi32 (m.v, m.v)), _mm_castsi128_pd (_mm_unpackhi_epi32 (m.v, m.v))); }
LYNX_LANES_INLINE F4 toFloat (D4 x) noexcept { return mk (_mm_movelh_ps (_mm_cvtpd_ps (x.p[0]), _mm_cvtpd_ps (x.p[1]))); }
LYNX_LANES_INLINE F4 abs (F4 x) noexcept { return mk (_mm_and_ps (x.v, _mm_castsi128_ps (_mm_set1_epi32 (0x7fffffff)))); }
LYNX_LANES_INLINE bool any (I4 m) noexcept { return _mm_movemask_ps (_mm_castsi128_ps (m.v)) != 0; }

// SynthInstrument::polyBlep, lane by lane (the divisions only when a lane is next to a discontinuity, as there)
LYNX_LANES_INLINE F4 polyBlep (D4 t, D4 dt) noexcept
{
    const auto before = narrow (t < dt), after = narrow (t > d4 (1.0) - dt);
    if (! any (before | after))
        return f4 (0.0f);
    const auto a = t / dt;
    const auto b = (t - d4 (1.0)) / dt;
    const auto low = toFloat (a + a - a * a - d4 (1.0));
    const auto high = toFloat (b * b + b + b + d4 (1.0));
    return select (before, low, select (after, high, f4 (0.0f)));
}

// Round 190zf (ChannelDef::engineRev 20): SynthInstrument::blep4Tail / polyBlep4 / blamp4Tail / polyBlamp4, lane by
// lane, in the same double arithmetic and order as there (both ways give the same samples). The polynomials are only
// evaluated when a lane is within two samples of a step or corner.
LYNX_LANES_INLINE D4 blep4Tail (D4 y) noexcept
{
    const auto c = d4 (-1.0) + y * (d4 (5.0 / 3.0) + y * (d4 (-0.25) + y * (d4 (-2.0 / 3.0) + y * d4 (0.25))));
    const auto u = d4 (2.0) - y;
    const auto u2 = u * u;
    return select (y < d4 (1.0), c, u2 * (d4 (1.0) - u2) * d4 (1.0 / 12.0));
}
LYNX_LANES_INLINE D4 polyBlep4Near (D4 t, D4 dt, L4 after, L4 before) noexcept
{
    if (any (mk (_mm_and_si128 (narrow (after).v, narrow (before).v)))) // (a lane within two samples of both ends: a step above fs / 4)
        return select (after, blep4Tail (t / dt), d4 (0.0)) - select (before, blep4Tail ((d4 (1.0) - t) / dt), d4 (0.0));
    const auto v = blep4Tail (select (after, t, d4 (1.0) - t) / dt); // (each lane's one tail)
    return select (after, v, d4 (0.0)) - select (before, v, d4 (0.0));
}
LYNX_LANES_INLINE D4 polyBlep4 (D4 t, D4 dt) noexcept
{
    const auto w = dt + dt;
    const auto after = t < w, before = t > d4 (1.0) - w;
    if (! any (narrow (after) | narrow (before)))
        return d4 (0.0);
    return polyBlep4Near (t, dt, after, before);
}
LYNX_LANES_INLINE D4 blamp4Tail (D4 y) noexcept
{
    const auto c = d4 (8.0 / 45.0) + y * (d4 (-0.5) + y * (d4 (5.0 / 12.0) + y * (d4 (-1.0 / 24.0) + y * (d4 (-1.0 / 12.0) + y * d4 (1.0 / 40.0)))));
    const auto u = d4 (2.0) - y;
    return select (y < d4 (1.0), c, u * u * u * (u * u * d4 (1.0 / 120.0) - d4 (1.0 / 72.0)));
}
LYNX_LANES_INLINE D4 polyBlamp4Near (D4 t, D4 dt, L4 after, L4 before) noexcept
{
    D4 out;
    if (any (mk (_mm_and_si128 (narrow (after).v, narrow (before).v))))
        out = select (after, blamp4Tail (t / dt), d4 (0.0)) + select (before, blamp4Tail ((d4 (1.0) - t) / dt), d4 (0.0));
    else
    {
        const auto v = blamp4Tail (select (after, t, d4 (1.0) - t) / dt);
        out = select (after, v, d4 (0.0)) + select (before, v, d4 (0.0));
    }
    return out;
}
// (returns whether a lane is near a corner: without one the triangle needs no correction)
LYNX_LANES_INLINE bool polyBlamp4 (D4 t, D4 dt, D4& out) noexcept
{
    const auto w = dt + dt;
    const auto after = t < w, before = t > d4 (1.0) - w;
    if (! any (narrow (after) | narrow (before)))
    {
        out = d4 (0.0);
        return false;
    }
    out = polyBlamp4Near (t, dt, after, before);
    return true;
}

// SynthInstrument::oscillator for the shapes without state or tables (sine, triangle, saw, square)
template <bool law20>
LYNX_LANES_INLINE F4 oscillator (Waveform w, D4 phase, D4 dt) noexcept
{
    const auto firstHalf = phase < d4 (0.5);
    switch (w)
    {
        case Waveform::sine:
        {
            const auto x = toFloat (select (firstHalf, phase, phase - d4 (1.0))) * f4 (2.0f);
            const auto y = f4 (4.0f) * x * (f4 (1.0f) - abs (x));
            return f4 (0.225f) * (y * abs (y) - y) + y;
        }
        case Waveform::triangle:
            if constexpr (law20)
            {
                const auto naive = select (firstHalf, d4 (4.0) * phase - d4 (1.0), d4 (3.0) - d4 (4.0) * phase);
                D4 a, b;
                const auto nearA = polyBlamp4 (phase, dt, a);
                const auto nearB = polyBlamp4 (select (firstHalf, phase + d4 (0.5), phase - d4 (0.5)), dt, b);
                return toFloat (nearA || nearB ? naive + d4 (8.0) * dt * (a - b) : naive);
            }
            else
                return toFloat (select (firstHalf, d4 (4.0) * phase - d4 (1.0), d4 (3.0) - d4 (4.0) * phase));
        case Waveform::saw:
            if constexpr (law20)
                return toFloat (d4 (2.0) * phase - d4 (1.0) - polyBlep4 (phase, dt));
            else
                return toFloat (d4 (2.0) * phase - d4 (1.0)) - polyBlep (phase, dt);
        case Waveform::square:
        {
            if constexpr (law20)
            {
                const auto s = select (firstHalf, d4 (1.0), d4 (-1.0)) + polyBlep4 (phase, dt);
                return toFloat (s - polyBlep4 (select (firstHalf, phase + d4 (0.5), phase - d4 (0.5)), dt));
            }
            auto s = select (narrow (firstHalf), f4 (1.0f), f4 (-1.0f));
            s += polyBlep (phase, dt);
            s -= polyBlep (select (firstHalf, phase + d4 (0.5), phase - d4 (0.5)), dt);
            return s;
        }
        default: return f4 (0.0f);
    }
}

// one oscillator of the voice loop: its phase step (std::min (0.49, …)), its value × its level, the phase advanced and
// wrapped
// (`unit`: every lane's pitch factor and the pitch wheel are exactly 1, so × them changes no bit and is left out)
template <bool law20>
LYNX_LANES_INLINE F4 advance (Waveform w, float level, D4& phase, D4 phaseDelta, double ratio, D4 pitchMul, D4 bend, bool unit) noexcept
{
    auto delta = phaseDelta * d4 (ratio);
    if (! unit)
        delta = delta * pitchMul * bend;
    delta = select (delta < d4 (0.49), delta, d4 (0.49));
    const auto value = f4 (level) * oscillator<law20> (w, phase, delta);
    phase += delta;
    phase = select (phase >= d4 (1.0), phase - d4 (1.0), phase);
    return value;
}
// (round 190zf: the same with the phase step computed once for the block — nothing glides and the pitch factors are 1,
// so every sample's step is that one, bit for bit)
template <bool law20>
LYNX_LANES_INLINE F4 advanceFixed (Waveform w, float level, D4& phase, D4 delta) noexcept
{
    const auto value = f4 (level) * oscillator<law20> (w, phase, delta);
    phase += delta;
    phase = select (phase >= d4 (1.0), phase - d4 (1.0), phase);
    return value;
}
// one oscillator's values for `m` samples with a fixed phase step (the shape's switch taken once, not per sample): the
// values advanceFixed gives sample by sample, bit for bit
template <bool law20>
inline void oscChunk (Waveform w, float level, D4& phase, D4 delta, F4* out, int m) noexcept
{
    switch (w)
    {
        case Waveform::sine: for (int q = 0; q < m; ++q) out[q] = advanceFixed<law20> (Waveform::sine, level, phase, delta); break;
        case Waveform::triangle: for (int q = 0; q < m; ++q) out[q] = advanceFixed<law20> (Waveform::triangle, level, phase, delta); break;
        case Waveform::saw: for (int q = 0; q < m; ++q) out[q] = advanceFixed<law20> (Waveform::saw, level, phase, delta); break;
        case Waveform::square: for (int q = 0; q < m; ++q) out[q] = advanceFixed<law20> (Waveform::square, level, phase, delta); break;
        default: for (int q = 0; q < m; ++q) out[q] = advanceFixed<law20> (w, level, phase, delta); break;
    }
}
// the phase step advance() computes for a lane group whose pitch does not move in the block
LYNX_LANES_INLINE D4 fixedDelta (D4 phaseDelta, double ratio) noexcept
{
    const auto delta = phaseDelta * d4 (ratio);
    return select (delta < d4 (0.49), delta, d4 (0.49));
}

// SvfCoefficients::process (the four responses)
LYNX_LANES_INLINE F4 svf (int mode, F4 in, F4& lo, F4& bp, F4 a1, F4 a2, F4 a3, F4 k) noexcept
{
    const auto v3 = in - lo;
    const auto v1 = a1 * bp + a2 * v3;
    const auto v2 = lo + a2 * bp + a3 * v3;
    bp = f4 (2.0f) * v1 - bp;
    lo = f4 (2.0f) * v2 - lo;
    switch (mode)
    {
        case 1: return v1;
        case 2: return in - k * v1 - v2;
        case 3: return in - k * v1;
        default: return v2;
    }
}

// the 3-band tone control
LYNX_LANES_INLINE F4 bands (F4 x, F4& st0, F4& st1, F4 c0, F4 c1, F4 g0, F4 g1, F4 g2) noexcept
{
    st0 += c0 * (x - st0);
    st1 += c1 * (x - st1);
    return st0 * g0 + (st1 - st0) * g1 + (x - st1) * g2;
}
#undef LYNX_LANES_INLINE
} // namespace lanes

std::atomic<bool> synthLanesFlag { true };

struct SynthVoice
{
    float panL = 1.0f, panR = 1.0f;
    double glideRatio = 1.0;  // multiplies the frequency every sample during a slide
    int glideLeft = 0;
    bool active = false;
    bool releasing = false;
    int key = 0;
    float velocity = 0.0f;
    float level = 0.0f;       // envelope
    int stage = 0;            // 0 attack, 1 decay, 2 sustain, 3 release
    double phaseDelta = 0.0;  // of the fundamental (each oscillator multiplies it)
    std::array<double, 3> phase {};
    float low = 0.0f, band = 0.0f; // filter states
    float lowR = 0.0f, bandR = 0.0f; // right-side filter (only with per-oscillator pan)
    std::array<std::array<float, 8>, 2> ladder {}; // ladder filter states (left, right)

    std::array<ModState, 2> mod {}; // filter, pitch
    std::array<LfoState, lfoTargets> lfo {};
    float lfoGain = 1.0f, lfoGainStep = 0.0f; // volume LFO, ramped between ticks
    float basePan = 0.0f;                     // note pan (the pan LFO adds to it)
    float cents = 0.0f;                       // the note's fine pitch (a VFX may move it while it sounds)
    SvfCoefficients filter; // this voice's (only with a cutoff envelope)
    double pitchMul = 1.0;
    float fmLevel = 1.0f;   // FM index envelope (1 -> fmSustain)
    double sweep = 1.0;     // s of the pitch sweep (1 -> 0)
    float tone[2][2] {};    // states of the two low-passes of the 3-band tone control (per side)
    int controlCountdown = 0;
    int age = 0;
    std::uint32_t noteId = 0; // the note it plays (round 190ej): only that note's end releases it
    Noise noise;              // round 190zu-A (ChannelDef::engineRev 23): the voice's own noise oscillator
};

// Settings exchange without blocking the audio thread: the UI writes under a short flag and audio
// only copies when it can grab the flag (if it can't, it uses the old settings for this block).
template <typename T>
class SettingsMailbox
{
public:
    void write (const T& value) noexcept
    {
        while (busy.test_and_set (std::memory_order_acquire)) {}
        pending = value;
        dirty = true;
        busy.clear (std::memory_order_release);
    }

    bool read (T& out) noexcept
    {
        if (busy.test_and_set (std::memory_order_acquire))
            return false;

        const auto changed = dirty;

        if (changed)
        {
            out = pending;
            dirty = false;
        }

        busy.clear (std::memory_order_release);
        return changed;
    }

private:
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
    T pending {};
    bool dirty = false;
};

class SynthInstrument final : public Instrument
{
public:
    SynthInstrument()
    {
        for (auto& k : automatedKnobs)
            k.store (std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
    }

    void prepare (double sr) noexcept override
    {
        sampleRate = sr;
        lastPhaseDelta = 0.0;
        if (fl.on) // (round 191v)
            fl.S.setRate (sr);
        chorusUnit.prepare (sr);
        updateCoefficients();
        allNotesOff();
    }

    void configure (const ChannelDef& channel, double songBpm) noexcept override
    {
        blep4Law.store (channel.engineRev >= 20, std::memory_order_relaxed); // round 190zf (see blep4Tail)
        voiceNoise.store (channel.engineRev >= 23, std::memory_order_relaxed); // round 190zu-A (see noiseNow)
        bpm.store (std::max (1.0, songBpm)); // first: the synced LFO uses it when reading the settings
        channelPitch.store (channel.sampler.pitch * 100.0f); // the channel's PITCH knob (issue #14)
        updateFrames (channel.synth);
        // an automated knob (issue #152, round 190he) keeps the automation's value until its Song value changes (the
        // knob turned by hand, a MIDI link), as the Sampler's (issue #12)
        for (int k = 0; k < synthparam::count; ++k)
        {
            const auto now = synthparam::get (channel.synth, k);
            if (! (configuredKnobs[(std::size_t) k] == now))
            {
                configuredKnobs[(std::size_t) k] = now;
                automatedKnobs[(std::size_t) k].store (std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
            }
        }
        {
            FlLayer layer; // (round 191v: FL's voice processor, SynthSettings::flVoice)
            if (channel.synth.flVoiceOn)
            {
                const auto& f = channel.synth.flVoice;
                std::array<std::uint8_t, flvp::snapshotSize> snap {};
                std::memcpy (snap.data(), f.data(), 85 * 4);
                std::memcpy (snap.data() + 0x15c, &f[85], 4);
                std::memcpy (snap.data() + 0x160, &f[86], 4);
                std::memcpy (snap.data() + 0x168, &f[87], 4);
                const auto ppq = std::clamp ((int) f[88], 24, 3840);
                layer.on = true;
                layer.S.build (snap.data(), ppq, std::max (1.0, songBpm));
                layer.ticksPerSecond = (double) ppq * std::max (1.0, songBpm) / 60.0;
            }
            if (layer.on || flConfigured)
                flMailbox.write (layer);
            flConfigured = layer.on;
        }
        if (const auto& l = channel.misc.levels; l.modX != 0.0f || l.modY != 0.0f) // Levels adjustment Mod X / Y (round 190dz)
        {
            auto adjusted = channel.synth;
            adjusted.cutoff = adjustedCutoff (adjusted.cutoff, l.modX);
            adjusted.resonance = adjustedResonance (adjusted.resonance, l.modY);
            mailbox.write (adjusted);
        }
        else
            mailbox.write (channel.synth);
    }

    ~SynthInstrument() override
    {
        delete incomingFrames.exchange (nullptr);
        delete retiredFrames.exchange (nullptr);
        delete activeFrames;
    }

    void startModulation (SynthVoice& v, float pan) noexcept
    {
        v.basePan = pan;
        v.lfoGain = 1.0f;
        v.lfoGainStep = 0.0f;
        v.sweep = 1.0;
        std::fill (&v.tone[0][0], &v.tone[0][0] + 4, 0.0f);
        v.controlCountdown = 0;

        for (std::size_t i = 0; i < lfoTargets; ++i)
            if (lfos[i].active)
                lfos[i].start (v.lfo[i], songTicks);
    }

    std::uint8_t transportNeeds() const noexcept override { return transportPosition; } // (round 190zj: only setSongPosition)
    void setSongPosition (double ticks) noexcept override { songTicks = ticks; }

    // an automation clip / a modulator on one of LYNX Synth's knobs (core/SynthParams.h, issue #152). Audio thread.
    void setParameter (int index, float value) noexcept override
    {
        if (! synthparam::valid (index) || ! std::isfinite (value))
            return;
        auto& slot = automatedKnobs[(std::size_t) synthparam::indexOf (index)];
        if (slot.load (std::memory_order_relaxed) == value)
            return;
        slot.store (value, std::memory_order_relaxed);
        automatedGeneration.fetch_add (1, std::memory_order_release);
    }

    // the Song's settings (configure's mailbox) with the automated knobs on top; coefficients only when something changed
    void pullSettings() noexcept
    {
        if (flMailbox.read (fl) && fl.on) // (round 191v)
            fl.S.setRate (sampleRate);
        const auto fresh = mailbox.read (settings);
        const auto generation = automatedGeneration.load (std::memory_order_acquire);
        if (! fresh && generation == appliedGeneration)
            return;
        appliedGeneration = generation;
        for (int k = 0; k < synthparam::count; ++k)
            if (const auto v = automatedKnobs[(std::size_t) k].load (std::memory_order_relaxed); ! std::isnan (v))
                synthparam::set (settings, k, v);
        updateCoefficients();
    }

    // portamento: the voice starts at `from` and glides to `to` over the porta time (channel porta,
    // inverted by the note)
    void glide (SynthVoice& v, double from, double to) noexcept
    {
        const auto steps = (int) (settings.portaBeats * 60.0 / bpm.load() * sampleRate);
        const auto on = settings.porta != nextPorta;

        if (! on || settings.portaBeats <= 0.0f || from <= 0.0 || steps < 1)
        {
            v.phaseDelta = to;
            v.glideLeft = 0;
            return;
        }

        v.phaseDelta = from;
        v.glideRatio = std::pow (to / from, 1.0 / steps); // linear in semitones, like FL
        v.glideLeft = steps;
    }

    void noteOn (int key, float velocity) noexcept override
    {
        pullSettings();

        if (settings.mono)
        {
            // mono channel (polyphony 1 in FL): the sounding voice changes note without resetting phase or filter;
            // the envelopes restart from the current level
            SynthVoice* sounding = nullptr;

            for (auto& v : voices)
                if (v.active && (sounding == nullptr || v.age < sounding->age))
                    sounding = &v;

            if (sounding != nullptr)
            {
                for (auto& v : voices)
                    if (&v != sounding)
                        v.active = false;

                auto& v = *sounding;
                v.key = key;
                v.noteId = startingNoteId();
                v.velocity = velocity;
                v.releasing = false;
                v.stage = 0;
                v.age = 0;
                const auto cents = nextCents + channelPitch.load (std::memory_order_relaxed);
                const auto target = midiToHz (key) / sampleRate * std::pow (2.0, cents / 1200.0);
                v.cents = cents;
                glide (v, v.phaseDelta, target);
                lastPhaseDelta = target;
                for (auto& m : v.mod)
                    m = { m.level, 0.0f, 0, 0 };
                v.fmLevel = 1.0f;
                voicePan (nextPan, v.panL, v.panR);
                startModulation (v, nextPan);
                flStart (v);
                nextPan = nextCents = 0.0f;
        nextPorta = false;
                return;
            }
        }

        SynthVoice* target = &voices[0];

        for (auto& v : voices)
        {
            if (! v.active)
            {
                target = &v;
                break;
            }

            if (v.age > target->age)
                target = &v;
        }

        *target = {};
        if (voiceNoise.load (std::memory_order_relaxed)) // (round 190zu-A: its own noise, seeded from the channel's generator)
        {
            noise.next();
            target->noise.state = noise.state | 1u;
        }
        target->active = true;
        target->key = key;
        target->noteId = startingNoteId();
        target->velocity = velocity;
        const auto cents = nextCents + channelPitch.load (std::memory_order_relaxed);
        const auto delta = midiToHz (key) / sampleRate * std::pow (2.0, cents / 1200.0);
        target->cents = cents;
        glide (*target, lastPhaseDelta, delta); // with porta, starts from the previous note's pitch
        lastPhaseDelta = delta;
        voicePan (nextPan, target->panL, target->panR);
        startModulation (*target, nextPan);
        flStart (*target);
        nextPan = nextCents = 0.0f;
        nextPorta = false;
    }

    void pitchBend (float semitones) noexcept override
    {
        bendMul = std::isfinite (semitones) ? std::exp2 ((double) std::clamp (semitones, -48.0f, 48.0f) / 12.0) : 1.0;
    }

    void setNextNoteExpression (float pan, float cents, bool porta) noexcept override
    {
        nextPan = pan;
        nextCents = cents;
        nextPorta = porta;
    }

    // a VFX changes a sounding note (round 164b): its fine pitch, pan or volume
    void voiceProperty (int key, int prop, float value) noexcept override
    {
        if (! std::isfinite (value))
            return;
        for (auto& v : voices)
            if (v.active && ! v.releasing && v.key == key)
            {
                if (prop == (int) vfx::Prop::pitch && v.phaseDelta > 0.0)
                {
                    v.phaseDelta *= std::exp2 ((double) (value - v.cents) / 1200.0);
                    v.cents = value;
                }
                else if (prop == (int) vfx::Prop::pan)
                {
                    v.basePan = std::clamp (value, -1.0f, 1.0f);
                    voicePan (v.basePan, v.panL, v.panR);
                }
                else if (prop == (int) vfx::Prop::velocity)
                    v.velocity = std::clamp (value, 0.0f, 1.0f);
            }
    }

    bool followsSlides() const noexcept override { return true; } // (round 168l: a Mono channel's notes)
    void slideTo (int key, float cents, float samples) noexcept override
    {
        const auto target = midiToHz (key) / sampleRate * std::pow (2.0, (cents + channelPitch.load (std::memory_order_relaxed)) / 1200.0);
        const auto steps = std::max (1, (int) samples);
        const auto& shift = HostSlide::pendingShift(); // (issue #547: only the notes of the slide note's colour, a chord by one interval)

        for (auto& v : voices)
            if (v.active && ! v.releasing && v.phaseDelta > 0.0 && (! shift.on || shift.moves (v.key)))
            {
                const auto to = shift.on ? midiToHz (v.key) / sampleRate * std::pow (2.0, (double) (v.cents + shift.cents) / 1200.0) : target;
                v.glideRatio = std::pow (to / v.phaseDelta, 1.0 / steps);
                v.glideLeft = steps; // the voice keeps its original key: its "off" is what ends the note
            }
    }

    void noteOff (int key) noexcept override
    {
        // (round 190ej: the note's own voice, as FL's generators end it)
        for (auto& v : voices)
            if (v.active && ! v.releasing && endsVoice (v.key, v.noteId, key))
            {
                v.releasing = true;
                // round 191v: with FL's volume envelope on (the Envelope tab), its release ends the voice, as on FL's own
                // generators (LYNX's envelope holds its level meanwhile); off, LYNX's own release does (3x Osc would
                // start its 10 ms end fade at once: LYNX Synth's envelope is its own, as a plugin's)
                const auto flVolume = fl.on && fl.S.recs[1].enabled != 0;
                if (! flVolume)
                    v.stage = 3;
                for (std::size_t e = 0; e < 2; ++e)
                    modEnv[e].release (v.mod[e]);
                if (fl.on)
                {
                    auto& pr = flProcs[(std::size_t) (&v - voices.data())];
                    if (flVolume)
                        pr.release (fl.S);
                    else
                        for (std::size_t k = 2; k < 5; ++k)
                            pr.arts[k].release (fl.S.recs[k]);
                }
            }
    }

    void allNotesOff() noexcept override
    {
        for (auto& v : voices)
            v.active = false;
    }

    void render (float* left, float* right, int n, float gl, float gr) noexcept override
    {
        pullSettings();
        // new spectrum frames (built in configure): the old set goes back for the other thread to free
        if (retiredFrames.load() == nullptr)
            if (auto* frames = incomingFrames.exchange (nullptr))
            {
                retiredFrames.store (activeFrames); // a set with count 0 stays active as "static spectrum"
                activeFrames = frames;
                evolving = frames->count > 1;
            }

        // Kepler chorus: voices without the channel's volume/pan → chorus (mono in, stereo out) → volume/pan
        if (settings.chorus > 0)
        {
            const auto anyActive = std::any_of (voices.begin(), voices.end(), [] (const SynthVoice& v) { return v.active; });
            if (anyActive)
                chorusTail = (int) (0.05 * sampleRate); // the delay (≤ 5.2 ms) and filters ring a little after the last voice
            for (int done = 0; done < n; done += scratchSize)
            {
                const auto m = std::min (scratchSize, n - done);
                std::fill (scratchL.begin(), scratchL.begin() + m, 0.0f);
                std::fill (scratchR.begin(), scratchR.begin() + m, 0.0f);
                renderVoices (scratchL.data(), scratchR.data(), m, 1.0f, 1.0f);
                chorusUnit.process (scratchL.data(), scratchR.data(), m, settings.chorus);
                for (int i = 0; i < m; ++i)
                {
                    left[done + i] += scratchL[(std::size_t) i] * gl;
                    right[done + i] += scratchR[(std::size_t) i] * gr;
                }
            }
            if (! anyActive)
                chorusTail = std::max (0, chorusTail - n);
            return;
        }
        renderVoices (left, right, n, gl, gr);
    }

    // the control "tick" of voice `v` at sample `i` of the block (every 16 samples): pitch, filter, volume and pan
    // (round 190gp: one function for the voice loop and the four-lane one, so both run the same code)
    [[gnu::always_inline]] inline void controlTick (SynthVoice& v, int i) noexcept
    {
        v.controlCountdown = 16;
        auto semitones = modEnv[1].active ? modEnv[1].amount * v.mod[1].level : 0.0f;
        auto octaves = modEnv[0].active ? modEnv[0].amount * v.mod[0].level : 0.0f;
        octaves += settings.keyTrack * (float) (v.key - 48) / 12.0f;

        if (lfos[lfoPitch].active)
            semitones += lfos[lfoPitch].amount * lfos[lfoPitch].tick (v.lfo[lfoPitch], 16);
        if (settings.vibratoCents > 0.0f) // 6 Hz global phase, depth × r², r = 3·age/fs ≤ 1
        {
            const auto r = std::min (1.0, 3.0 * (v.age + 1) / sampleRate);
            const auto phase = vibratoPhase + 6.0 * i / sampleRate;
            semitones += (float) (settings.vibratoCents / 100.0 * r * r * std::sin (2.0 * 3.141592653589793 * phase));
        }
        if (lfos[lfoCutoff].active)
            octaves += lfos[lfoCutoff].amount * lfos[lfoCutoff].tick (v.lfo[lfoCutoff], 16);
        if (lfos[lfoVolume].active)
        {
            const auto target = std::max (0.0f, 1.0f + lfos[lfoVolume].amount * lfos[lfoVolume].tick (v.lfo[lfoVolume], 16));
            v.lfoGainStep = (target - v.lfoGain) / 16.0f;
        }
        if (lfos[lfoPan].active)
            voicePan (v.basePan + lfos[lfoPan].amount * lfos[lfoPan].tick (v.lfo[lfoPan], 16), v.panL, v.panR);

        v.pitchMul = semitones != 0.0f ? std::exp2 (semitones / 12.0) : 1.0;
        if (settings.sweep > 0.0f)
        {
            const auto s2 = v.sweep * v.sweep;
            v.pitchMul *= 1.0 + settings.sweep * s2 * s2;
            v.sweep *= sweepCoeff;
        }
        if (fl.on) // (round 191v: FL's pitch articulator)
            v.pitchMul *= flPitch[(std::size_t) (&v - voices.data())];

        if (filterModulated)
            v.filter.set (settings.cutoff * std::exp2 (octaves), settings.resonance, sampleRate, settings.filterType, settings.ladder);
    }

    // Round 190gp: can the active voices run side by side this block? Not with what keeps state across voices or reads
    // tables (noise, spectral shapes, the evolving spectrum), FM's phase wrap, the ladder filter or Harmless' tremolo:
    // those blocks run voice by voice. (Both ways give the same samples; this one costs about half.)
    bool lanesFit() const noexcept
    {
        if (! synthLanesFlag.load (std::memory_order_relaxed) || evolving || settings.fm > 0.0f || settings.ladder
            || settings.stereoTremolo > 0.0f)
            return false;
        for (const auto& osc : settings.osc)
            if (osc.level > 0.0f && osc.wave != Waveform::sine && osc.wave != Waveform::triangle && osc.wave != Waveform::saw
                && osc.wave != Waveform::square)
                return false;
        if (filterModulated) // (each voice's own filter: one response for all the lanes)
            for (const auto& v : voices)
                if (v.active && (v.filter.ladder || v.filter.mode != sharedFilter.mode))
                    return false;
        return sharedFilter.mode >= 0 && sharedFilter.mode <= 3;
    }

    // Up to four voices (`count`, in voice order) through the voice loop's arithmetic side by side, then added to the
    // output in voice order. The voices' state is loaded into lanes and stored back as the voice loop leaves it.
    template <bool law20>
    void renderVoiceGroup (SynthVoice* const* group, int count, float* __restrict left, float* __restrict right, int n, float gl,
                           float gr) noexcept
    {
        using namespace lanes;
        F4 level, velocity, lfoGain, lfoGainStep, panL, panR, low, band, lowR, bandR, tone00, tone01, tone10, tone11;
        F4 a1, a2, a3, kk;
        I4 stage, glideLeft, countdown;
        D4 phaseDelta, glideRatio, pitchMul, phase0, phase1, phase2;
        std::array<int, 4> age {};
        for (int j = 0; j < 4; ++j)
        {
            const auto& v = *group[j < count ? j : 0]; // (an unused lane copies the first voice; its results are dropped)
            level[j] = v.level;
            velocity[j] = v.velocity;
            lfoGain[j] = v.lfoGain;
            lfoGainStep[j] = v.lfoGainStep;
            panL[j] = v.panL;
            panR[j] = v.panR;
            low[j] = v.low;
            band[j] = v.band;
            lowR[j] = v.lowR;
            bandR[j] = v.bandR;
            tone00[j] = v.tone[0][0];
            tone01[j] = v.tone[0][1];
            tone10[j] = v.tone[1][0];
            tone11[j] = v.tone[1][1];
            const auto& f = filterModulated ? v.filter : sharedFilter;
            a1[j] = f.a1;
            a2[j] = f.a2;
            a3[j] = f.a3;
            kk[j] = f.k;
            stage[j] = v.stage;
            glideLeft[j] = v.glideLeft;
            countdown[j] = j < count ? v.controlCountdown : std::numeric_limits<std::int32_t>::max() / 2;
            phaseDelta[j] = v.phaseDelta;
            glideRatio[j] = v.glideRatio;
            pitchMul[j] = v.pitchMul;
            phase0[j] = v.phase[0];
            phase1[j] = v.phase[1];
            phase2[j] = v.phase[2];
            age[(std::size_t) j] = v.age;
        }

        const auto sustain = f4 (settings.sustain), attack = f4 (attackStep), decay = f4 (decayCoeff), release = f4 (releaseCoeff);
        const auto bend = d4 (bendMul);
        // (round 190gp: without modulation the voices' pitch factors stay where they are; all 1 and no pitch bend: the
        // phase steps skip two exact × 1 per oscillator. Nothing gliding: the glide is skipped, as it would change nothing)
        auto unitPitch = ! modulated && bendMul == 1.0;
        auto anyGlide = false;
        for (int j = 0; j < count; ++j)
        {
            unitPitch = unitPitch && group[j]->pitchMul == 1.0;
            anyGlide = anyGlide || group[j]->glideLeft > 0;
        }
        const auto& osc = settings.osc;
        const int mode = sharedFilter.mode;
        const auto summed = osc3Modulates ? 2 : 3;
        // round 190zf (CPU, every revision): no pitch modulation, no pitch wheel, nothing gliding — each oscillator's phase
        // step is the same at every sample of the block: computed here once (the same value advance() computes)
        const auto fixedPitch = unitPitch && ! anyGlide;
        D4 fixedStep[3];
        if (fixedPitch)
            for (std::size_t o = 0; o < 3; ++o)
                fixedStep[o] = lanes::fixedDelta (phaseDelta, ratios[o]);
        const auto bandGain0 = f4 (settings.bandGain[0]), bandGain1 = f4 (settings.bandGain[1]), bandGain2 = f4 (settings.bandGain[2]);
        const auto toneC0 = f4 (toneCoeff[0]), toneC1 = f4 (toneCoeff[1]);
        const auto gainL = f4 (gl), gainR = f4 (gr);

        constexpr int chunk = 64;
        alignas (16) float outL[4 * chunk], outR[4 * chunk];
        F4 oscValues[3][chunk]; // (round 190zf: with a fixed pitch, each oscillator's values for the chunk, see oscChunk)
        for (int base = 0; base < n; base += chunk)
        {
            const auto m = std::min (chunk, n - base);
            if (fixedPitch)
            {
                D4* phases[3] { &phase0, &phase1, &phase2 };
                for (std::size_t o = 0; o < 3; ++o)
                    if (osc[o].level > 0.0f)
                        lanes::oscChunk<law20> (osc[o].wave, osc[o].level, *phases[o], fixedStep[o], oscValues[o], m);
            }
            for (int q = 0; q < m; ++q)
            {
                const auto i = base + q;
                // ADSR envelope (the voice loop's switch: each stage's result, the lane's own stage picked)
                {
                    auto attacked = level + attack;
                    const auto peaked = attacked >= f4 (1.0f);
                    attacked = select (peaked, f4 (1.0f), attacked);
                    auto decayed = sustain + (level - sustain) * decay;
                    const auto settled = decayed - sustain < f4 (0.001f);
                    decayed = select (settled, sustain, decayed);
                    const auto released = level * release;
                    const auto s0 = stage == i4 (0), s1 = stage == i4 (1), s2 = stage == i4 (2);
                    level = select (s0, attacked, select (s1, decayed, select (s2, level, released)));
                    stage = select (s0, select (peaked, i4 (1), i4 (0)), select (s1, select (settled, i4 (2), i4 (1)), stage));
                }
                if (anyGlide)
                {
                    const auto gliding = glideLeft > i4 (0);
                    phaseDelta = select (widen (gliding), phaseDelta * glideRatio, phaseDelta);
                    glideLeft = select (gliding, glideLeft - i4 (1), glideLeft);
                }

                if (modulated)
                {
                    for (int j = 0; j < count; ++j)
                        for (std::size_t e = 0; e < 2; ++e)
                            if (modEnv[e].active)
                                modEnv[e].advance (group[j]->mod[e]);
                    countdown -= i4 (1);
                    if (const auto due = countdown <= i4 (0); any (due))
                        for (int j = 0; j < count; ++j)
                            if (due[j] != 0)
                            {
                                auto& v = *group[j];
                                v.lfoGain = lfoGain[j];
                                v.age = age[(std::size_t) j] + i;
                                controlTick (v, i);
                                countdown[j] = v.controlCountdown;
                                pitchMul[j] = v.pitchMul;
                                panL[j] = v.panL;
                                panR[j] = v.panR;
                                lfoGainStep[j] = v.lfoGainStep;
                                if (filterModulated)
                                {
                                    a1[j] = v.filter.a1;
                                    a2[j] = v.filter.a2;
                                    a3[j] = v.filter.a3;
                                    kk[j] = v.filter.k;
                                }
                            }
                    lfoGain += lfoGainStep;
                }

                auto sum = f4 (0.0f), sumR = f4 (0.0f), modulator = f4 (0.0f);
                // (round 190zf: with a fixed pitch the values come from oscValues, made for the chunk above)
#define LYNX_SYNTH_STEP(o, phase) \
    (fixedPitch ? oscValues[o][q] : lanes::advance<law20> (osc[o].wave, osc[o].level, phase, phaseDelta, ratios[o], pitchMul, bend, unitPitch))
                if (osc3Modulates && osc[2].level > 0.0f) // (AM only here: FM blocks run voice by voice)
                    modulator = LYNX_SYNTH_STEP (2, phase2);
                if (osc[0].level > 0.0f)
                {
                    const auto value = LYNX_SYNTH_STEP (0, phase0);
                    sum += value * f4 (oscPanL[0]);
                    sumR += value * f4 (oscPanR[0]);
                }
                if (osc[1].level > 0.0f)
                {
                    const auto value = LYNX_SYNTH_STEP (1, phase1);
                    sum += value * f4 (oscPanL[1]);
                    sumR += value * f4 (oscPanR[1]);
                }
                if (summed == 3 && osc[2].level > 0.0f)
                {
                    const auto value = LYNX_SYNTH_STEP (2, phase2);
                    sum += value * f4 (oscPanL[2]);
                    sumR += value * f4 (oscPanR[2]);
                }
#undef LYNX_SYNTH_STEP

                if (settings.am)
                {
                    const auto factor = settings.ring ? f4 (1.0f - osc[2].level) + modulator : f4 (1.0f) - modulator;
                    sum *= factor;
                    sumR *= factor;
                }

                // the SVF (SvfCoefficients::process)
                auto outLeft = lanes::svf (mode, sum, low, band, a1, a2, a3, kk);
                auto outRight = ! stereoOscillators ? outLeft : lanes::svf (mode, sumR, lowR, bandR, a1, a2, a3, kk);

                if (useBands)
                {
                    outLeft = lanes::bands (outLeft, tone00, tone01, toneC0, toneC1, bandGain0, bandGain1, bandGain2);
                    outRight = stereoOscillators ? lanes::bands (outRight, tone10, tone11, toneC0, toneC1, bandGain0, bandGain1, bandGain2) : outLeft;
                }

                const auto s = f4 (0.3f) * level * velocity * lfoGain;
                const auto contributionL = outLeft * s * gainL * panL * f4 (1.0f); // (× the tremolo's 1)
                const auto contributionR = outRight * s * gainR * panR * f4 (1.0f);
                std::memcpy (outL + 4 * q, &contributionL, sizeof (contributionL));
                std::memcpy (outR + 4 * q, &contributionR, sizeof (contributionR));
            }
            // the voices into the output one after another, in voice order (as the voice loop adds them)
            for (int q = 0; q < m; ++q)
                for (int j = 0; j < count; ++j)
                {
                    left[base + q] += outL[4 * q + j];
                    right[base + q] += outR[4 * q + j];
                }
        }

        for (int j = 0; j < count; ++j)
        {
            auto& v = *group[j];
            v.level = level[j];
            v.lfoGain = lfoGain[j];
            v.lfoGainStep = lfoGainStep[j];
            v.panL = panL[j];
            v.panR = panR[j];
            v.low = low[j];
            v.band = band[j];
            v.lowR = lowR[j];
            v.bandR = bandR[j];
            v.tone[0][0] = tone00[j];
            v.tone[0][1] = tone01[j];
            v.tone[1][0] = tone10[j];
            v.tone[1][1] = tone11[j];
            v.stage = stage[j];
            v.glideLeft = glideLeft[j];
            if (modulated)
                v.controlCountdown = countdown[j];
            v.phaseDelta = phaseDelta[j];
            v.pitchMul = pitchMul[j];
            v.phase[0] = phase0[j];
            v.phase[1] = phase1[j];
            v.phase[2] = phase2[j];
            v.age = age[(std::size_t) j] + n;
            if (v.stage == 3 && v.level < 0.0005f)
                v.active = false;
        }
    }

    template <bool law20>
    void renderVoiceLanes (float* __restrict left, float* __restrict right, int n, float gl, float gr) noexcept
    {
        std::array<SynthVoice*, 4> group {};
        int count = 0;
        for (auto& v : voices)
            if (v.active)
            {
                group[(std::size_t) count++] = &v;
                if (count == 4)
                {
                    renderVoiceGroup<law20> (group.data(), 4, left, right, n, gl, gr);
                    count = 0;
                }
            }
        if (count == 1) // (one voice: the voice loop is quicker than four lanes with three idle; two already gain)
            renderVoice<law20> (*group[0], left, right, n, gl, gr);
        else if (count > 0)
            renderVoiceGroup<law20> (group.data(), count, left, right, n, gl, gr);
        // global free-running phases (Harmless tremolo and vibrato), as renderVoices ends
        tremoloPhase += 2.5 * n / sampleRate;
        tremoloPhase -= std::floor (tremoloPhase);
        vibratoPhase += 6.0 * n / sampleRate;
        vibratoPhase -= std::floor (vibratoPhase);
    }

    // (round 190ge: the output buffers never overlap this instrument's state — the scratch ones are written only through
    // these pointers here — so `__restrict` lets the compiler keep the settings in registers through the sample loop
    // instead of reading them again after every store; the same arithmetic, the same samples)
    // one voice over the block, added to the output (round 190gp: on its own, for the voice loop and a lone voice of
    // the four-lane one)
    template <bool law20>
    void renderVoice (SynthVoice& v, float* __restrict left, float* __restrict right, int n, float gl, float gr) noexcept
    {
        noiseNow = voiceNoise.load (std::memory_order_relaxed) ? &v.noise : &noise; // (round 190zu-A)
        // round 190zf (CPU, every revision): no modulation and nothing gliding — the oscillators' phase steps are the same
        // at every sample of the block (the expression below, evaluated once)
        const auto fixedPitch = ! modulated && v.glideLeft <= 0;
        std::array<double, 3> fixedStep {};
        if (fixedPitch)
            for (std::size_t o = 0; o < 3; ++o)
                fixedStep[o] = std::min (0.49, v.phaseDelta * ratios[o] * v.pitchMul * bendMul);
        // round 191a (perf gate automation@128, CPU only): with a fixed pitch, no FM / AM and the shapes without state or
        // tables, each oscillator's values for up to 64 samples are worked out first — the same calls with the same phase
        // and step, in the same order per oscillator — and the sample loop then reads them: the shape's switch is taken
        // once per oscillator and chunk instead of per sample, every value and every sum the same bits
        const auto basicShape = [] (Waveform w) { return w == Waveform::sine || w == Waveform::triangle || w == Waveform::saw || w == Waveform::square; };
        const auto chunked = fixedPitch && ! osc3Modulates && ! evolving
                             && (settings.osc[0].level <= 0.0f || basicShape (settings.osc[0].wave))
                             && (settings.osc[1].level <= 0.0f || basicShape (settings.osc[1].wave))
                             && (settings.osc[2].level <= 0.0f || basicShape (settings.osc[2].wave));
        constexpr int valueChunk = 64;
        float oscValues[3][valueChunk];
        int chunkBase = 0, chunkEnd = 0;
        for (int i = 0; i < n; ++i)
        {
            if (evolving) // evolving spectrum: the two frames around the note's age
            {
                const auto t = v.age / sampleRate;
                const auto x = std::min ((double) (activeFrames->count - 1), (activeFrames->count - 1) * std::sqrt (t / activeFrames->span));
                const auto k = std::min ((int) x, activeFrames->count - 2);
                frameA = &activeFrames->tables[(std::size_t) k];
                frameB = &activeFrames->tables[(std::size_t) k + 1];
                frameMix = (float) (x - k);
            }
            // ADSR envelope
            switch (v.stage)
            {
                case 0:
                    v.level += attackStep;
                    if (v.level >= 1.0f) { v.level = 1.0f; v.stage = 1; }
                    break;
                case 1:
                    v.level = settings.sustain + (v.level - settings.sustain) * decayCoeff;
                    if (v.level - settings.sustain < 0.001f) { v.level = settings.sustain; v.stage = 2; }
                    break;
                case 2: break;
                default: v.level *= releaseCoeff; break;
            }

            if (v.glideLeft > 0)
            {
                v.phaseDelta *= v.glideRatio;
                --v.glideLeft;
            }

            if (modulated)
            {
                for (std::size_t e = 0; e < 2; ++e)
                    if (modEnv[e].active)
                        modEnv[e].advance (v.mod[e]);

                // every 16 samples (the control "tick"): pitch, filter, volume and pan
                if (--v.controlCountdown <= 0)
                    controlTick (v, i);

                v.lfoGain += v.lfoGainStep;
            }

            float sum = 0.0f, sumR = 0.0f, modulator = 0.0f;
            double fmShift = 0.0;

            // AM/FM: osc 3 is not summed, it modulates (first, so FM shifts the phase of osc 1 + 2)
            if (osc3Modulates)
            {
                const auto& osc = settings.osc[2];
                if (osc.level > 0.0f)
                {
                    const auto delta = fixedPitch ? fixedStep[2] : std::min (0.49, v.phaseDelta * ratios[2] * v.pitchMul * bendMul);
                    modulator = osc.level * oscillator<law20> (osc.wave, v.phase[2], delta);
                    v.phase[2] += delta;
                    if (v.phase[2] >= 1.0)
                        v.phase[2] -= 1.0;
                }
                if (settings.fm > 0.0f)
                {
                    v.fmLevel = settings.fmSustain + (v.fmLevel - settings.fmSustain) * fmDecayCoeff;
                    fmShift = (double) (settings.fm * v.fmLevel * modulator);
                }
            }

            if (chunked) // (round 191a)
            {
                if (i == chunkEnd)
                {
                    chunkBase = i;
                    const auto m = std::min (valueChunk, n - i);
                    for (std::size_t o = 0; o < 3; ++o)
                        if (const auto& osc = settings.osc[o]; osc.level > 0.0f)
                            oscillatorChunk<law20> (osc.wave, osc.level, v.phase[o], fixedStep[o], oscValues[o], m);
                    chunkEnd = i + m;
                }
                for (std::size_t o = 0; o < 3; ++o)
                {
                    if (settings.osc[o].level <= 0.0f)
                        continue;
                    const auto value = oscValues[o][i - chunkBase];
                    sum += value * oscPanL[o];
                    sumR += value * oscPanR[o];
                }
            }
            else
            {
            // (round 191c: unrolled. With link-time optimisation GCC kept this loop's counter and bound in the registers of
            // the sample index and the output pointers, and moved them out and back around it at every voice and sample:
            // 99 instructions per voice-sample against the plain build's 92 (callgrind --dump-instr, perfbench
            // automation@128: renderVoice +3.6 % under LTO). Unrolled, both builds run the very same 113-instruction
            // body for the three oscillators (callgrind: equal counts block by block) and drop the loop's own work:
            // renderVoice -4.5 % plain, -7.8 % LTO. Same operations in the same order: the same samples.)
            // (round 191e: GCC 13, the Linux release's compiler, does not unroll a loop whose trip count is not a constant
            // (2 or 3 here) for `#pragma GCC unroll`: the CI's LTO build kept the loop and its register moves, 111
            // instructions per voice-sample against 0.1.34's 102, perfbench automation@128 over 0.1.34. For it the three
            // iterations are written out, in the loop's order; GCC 15 unrolls the loop itself into a body 10 instructions
            // shorter than the written-out calls give it (callgrind, automation@128), so other compilers keep the loop.)
            const auto oscAt = [&] (std::size_t o) __attribute__ ((always_inline))
            {
                const auto& osc = settings.osc[o];

                if (osc.level <= 0.0f)
                    return;

                const auto delta = fixedPitch ? fixedStep[o] : std::min (0.49, v.phaseDelta * ratios[o] * v.pitchMul * bendMul);
                auto phase = v.phase[o];
                if (fmShift != 0.0)
                {
                    phase += fmShift;
                    phase -= std::floor (phase);
                }
                const auto value = osc.level * oscillator<law20> (osc.wave, phase, delta);
                sum += value * oscPanL[o];
                sumR += value * oscPanR[o];
                v.phase[o] += delta;
                if (v.phase[o] >= 1.0) // delta < 0.5: at most one wrap (no floor, which is a function call on CPUs without SSE4)
                    v.phase[o] -= 1.0;
            };
#if defined(__GNUC__) && ! defined(__clang__) && __GNUC__ < 14
            oscAt (0);
            oscAt (1);
            if (! osc3Modulates)
                oscAt (2);
#else
#pragma GCC unroll 3
            for (std::size_t o = 0; o < (osc3Modulates ? 2u : 3u); ++o)
                oscAt (o);
#endif
            } // (round 191f: 191a's chunked path above, the per-sample oscillators here)

            if (settings.am) // (o1·g1 + o2·g2)·(1 − g3·o3), REA_rodada6 §3; ring (Sytrus): 1 − g3 + g3·o3, rodada18 §2
            {
                const auto factor = settings.ring ? 1.0f - settings.osc[2].level + modulator : 1.0f - modulator;
                sum *= factor;
                sumR *= factor;
            }

            // resonant low-pass filter (state variable "TPT": stable at any cutoff)
            const auto& f = filterModulated ? v.filter : sharedFilter;
            auto outL = f.ladder ? f.processLadder (sum, v.ladder[0]) : f.process (sum, v.low, v.band);
            auto outR = ! stereoOscillators ? outL : f.ladder ? f.processLadder (sumR, v.ladder[1]) : f.process (sumR, v.lowR, v.bandR);

            if (useBands)
            {
                auto bands = [&] (float x, float* st) {
                    st[0] += toneCoeff[0] * (x - st[0]);
                    st[1] += toneCoeff[1] * (x - st[1]);
                    return st[0] * settings.bandGain[0] + (st[1] - st[0]) * settings.bandGain[1] + (x - st[1]) * settings.bandGain[2];
                };
                outL = bands (outL, v.tone[0]);
                outR = stereoOscillators ? bands (outR, v.tone[1]) : outL;
            }

            const auto s = 0.3f * v.level * v.velocity * v.lfoGain;
            if (settings.stereoTremolo > 0.0f) // rectified 2.5 Hz, L/R a quarter period apart; 0.1 s fade-in per voice
            {
                const auto theta = 2.0 * 3.141592653589793 * (tremoloPhase + 2.5 * i / sampleRate);
                const auto d = (double) settings.stereoTremolo;
                const auto r = std::min (1.0, v.age / std::max (1.0, std::round (0.1 * sampleRate)));
                const auto tl = (float) (1.0 + r * d * (std::abs (1.25 * std::cos (theta)) - 1.0));
                const auto tr = (float) (1.0 + r * d * (std::abs (1.25 * std::sin (theta)) - 1.0));
                left[i] += outL * s * gl * v.panL * tl;
                right[i] += outR * s * gr * v.panR * tr;
            }
            else // (round 190zf, CPU: × 1.0f is exact, so the product without it is the same value)
            {
                left[i] += outL * s * gl * v.panL;
                right[i] += outR * s * gr * v.panR;
            }
            ++v.age;
        }

        if (v.stage == 3 && v.level < 0.0005f)
            v.active = false;
    }

    void renderVoices (float* __restrict left, float* __restrict right, int n, float gl, float gr) noexcept
    {
        // round 190zf: the channel's revision picks the band-limiting law (20 on: 4-point, see blep4Tail)
        const auto law20 = blep4Law.load (std::memory_order_relaxed);
        if (fl.on) // (round 191v: FL's voice processor, voice by voice; it moves the global phases piece by piece)
            return law20 ? renderFlVoices<true> (left, right, n, gl, gr) : renderFlVoices<false> (left, right, n, gl, gr);
        if (lanesFit())
            return law20 ? renderVoiceLanes<true> (left, right, n, gl, gr) : renderVoiceLanes<false> (left, right, n, gl, gr);
        for (auto& v : voices)
            if (v.active)
            {
                if (law20)
                    renderVoice<true> (v, left, right, n, gl, gr);
                else
                    renderVoice<false> (v, left, right, n, gl, gr);
            }
        // global free-running phases (Harmless tremolo and vibrato; round 190zf, CPU: x − floor (x) is x itself below 1,
        // so the floor call only runs on a wrap)
        tremoloPhase += 2.5 * n / sampleRate;
        if (! (tremoloPhase >= 0.0 && tremoloPhase < 1.0))
            tremoloPhase -= std::floor (tremoloPhase);
        vibratoPhase += 6.0 * n / sampleRate;
        if (! (vibratoPhase >= 0.0 && vibratoPhase < 1.0))
            vibratoPhase -= std::floor (vibratoPhase);
    }

    bool idle() const noexcept override
    {
        return chorusTail <= 0 && std::none_of (voices.begin(), voices.end(), [] (const auto& v) { return v.active; });
    }
    int voicesSounding() const noexcept override // (issue #496: the chorus tail is not a voice)
    {
        return (int) std::count_if (voices.begin(), voices.end(), [] (const auto& v) { return v.active; });
    }

private:
    static constexpr int scratchSize = 1024;
    std::array<float, scratchSize> scratchL {}, scratchR {};
    KeplerChorus chorusUnit;
    int chorusTail = 0;
    double tremoloPhase = 0.0, vibratoPhase = 0.0;

    // sine of a 0..1 phase via a refined parabola (error < 0.1%), much cheaper than std::sin
    static float fastSine (double phase) noexcept
    {
        auto x = (float) (phase < 0.5 ? phase : phase - 1.0) * 2.0f; // -1..1 (half cycle = 1)
        const auto y = 4.0f * x * (1.0f - std::abs (x));            // parabola
        return 0.225f * (y * std::abs (y) - y) + y;                  // refinement
    }

    // aliasing correction at discontinuities (polyBLEP)
    static float polyBlep (double t, double dt) noexcept
    {
        if (t < dt)
        {
            t /= dt;
            return (float) (t + t - t * t - 1.0);
        }

        if (t > 1.0 - dt)
        {
            t = (t - 1.0) / dt;
            return (float) (t * t + t + t + 1.0);
        }

        return 0.0f;
    }

    // Round 190zf (ChannelDef::engineRev 20, owner decision 9a of 190yu): a 4-point band-limited step and ramp. The
    // kernel is the mean of the cubic B-spline and the cubic Lagrange interpolators (support ±2 samples): its step
    // residual (×2) for y samples after the step is blep4Tail (y) and −blep4Tail (y) before it; the ramp residual
    // (its integral, even) is blamp4Tail. Against the 2-point law: off-harmonic level of the default patch at C6 / 48 kHz
    // −70.9 → −83 dBc, the harmonics within 0.12 dB up to 10.5 kHz (the B-spline alone: −91.5 dBc, but 1.4 dB duller at
    // 10.5 kHz). The triangle gets the ramp correction at its two corners (naive: −62 dBc at C6). Computed in double;
    // the four-lane path (lanes::polyBlep4 …) does the same operations in the same order.
    static double blep4Tail (double y) noexcept
    {
        if (y < 1.0)
            return -1.0 + y * (5.0 / 3.0 + y * (-0.25 + y * (-2.0 / 3.0 + y * 0.25)));
        const auto u = 2.0 - y;
        const auto u2 = u * u;
        return u2 * (1.0 - u2) * (1.0 / 12.0);
    }
    // (integration 7, round 191b: always inlined. With link-time optimisation GCC kept it a call in renderVoice's sample
    // loop, which the plain build inlines: perfbench automation@128 +2.4 % instructions, the cell over 0.1.34 under LTO)
    [[gnu::always_inline]] static inline double polyBlep4 (double t, double dt) noexcept
    {
        const auto w = dt + dt;
        if (t < w)
        {
            const auto r = blep4Tail (t / dt);
            return t > 1.0 - w ? r - blep4Tail ((1.0 - t) / dt) : r;
        }
        if (t > 1.0 - w)
            return 0.0 - blep4Tail ((1.0 - t) / dt); // (as 0 − tail: the sign of a zero as the lanes' select)
        return 0.0;
    }
    [[gnu::noinline]] static double blamp4Tail (double y) noexcept
    {
        if (y < 1.0)
            return 8.0 / 45.0 + y * (-0.5 + y * (5.0 / 12.0 + y * (-1.0 / 24.0 + y * (-1.0 / 12.0 + y * (1.0 / 40.0)))));
        const auto u = 2.0 - y;
        return u * u * u * (u * u * (1.0 / 120.0) - 1.0 / 72.0);
    }
    static bool polyBlamp4 (double t, double dt, double& out) noexcept
    {
        const auto w = dt + dt;
        const bool after = t < w, before = t > 1.0 - w;
        out = (after ? blamp4Tail (t / dt) : 0.0) + (before ? blamp4Tail ((1.0 - t) / dt) : 0.0);
        return after || before;
    }

    // round 191a: one oscillator's values × its level for m samples at a fixed step (renderVoice's chunked path): the calls
    // renderVoice's sample loop makes, in its order, with the shape known per chunk
    template <bool law20>
    void oscillatorChunk (Waveform w, float level, double& phase, double delta, float* out, int m) noexcept
    {
        const auto run = [&] (auto shape) __attribute__ ((always_inline)) {
            for (int q = 0; q < m; ++q)
            {
                out[q] = level * oscillator<law20> (shape, phase, delta);
                phase += delta;
                if (phase >= 1.0)
                    phase -= 1.0;
            }
        };
        switch (w)
        {
            case Waveform::sine: run (Waveform::sine); break;
            case Waveform::triangle: run (Waveform::triangle); break;
            case Waveform::saw: run (Waveform::saw); break;
            case Waveform::square: run (Waveform::square); break;
            default: run (w); break;
        }
    }

    template <bool law20>
    [[gnu::always_inline]] inline float oscillator (Waveform w, double phase, double dt) noexcept // (round 190ge: in the sample loop, not a call per oscillator per sample)
    {
        switch (w)
        {
            case Waveform::sine: return fastSine (phase);
            case Waveform::triangle:
                if constexpr (law20)
                {
                    const auto naive = phase < 0.5 ? 4.0 * phase - 1.0 : 3.0 - 4.0 * phase;
                    double a, b;
                    const auto nearA = polyBlamp4 (phase, dt, a);
                    const auto nearB = polyBlamp4 (phase < 0.5 ? phase + 0.5 : phase - 0.5, dt, b);
                    return (float) (nearA || nearB ? naive + 8.0 * dt * (a - b) : naive);
                }
                else
                    return (float) (phase < 0.5 ? 4.0 * phase - 1.0 : 3.0 - 4.0 * phase);
            case Waveform::saw:
                if constexpr (law20)
                    return (float) (2.0 * phase - 1.0 - polyBlep4 (phase, dt));
                else
                    return (float) (2.0 * phase - 1.0) - polyBlep (phase, dt);
            case Waveform::square:
            {
                if constexpr (law20)
                {
                    // (CPU: away from both edges, with a margin over the tests' rounding, both corrections are 0)
                    const auto u = phase < 0.5 ? phase : phase - 0.5, w = dt + dt + 1e-9;
                    if (u >= w && u <= 0.5 - w)
                        return phase < 0.5 ? 1.0f : -1.0f;
                    const auto s = (phase < 0.5 ? 1.0 : -1.0) + polyBlep4 (phase, dt);
                    return (float) (s - polyBlep4 (phase < 0.5 ? phase + 0.5 : phase - 0.5, dt));
                }
                auto s = phase < 0.5 ? 1.0f : -1.0f;
                s += polyBlep (phase, dt);
                s -= polyBlep (phase < 0.5 ? phase + 0.5 : phase - 0.5, dt);
                return s;
            }
            case Waveform::noise: return noiseNow->next();
            case Waveform::spectral:
            {
                // the table with harmonics up to 1024 >> j stays below Nyquist: j = lowest level that fits
                int level = 0;
                while (level < wavetableLevels - 1 && (double) (1024 >> level) * dt > 0.5)
                    ++level;
                const auto pos = phase * wavetableSize;
                const auto i = std::min ((int) pos, wavetableSize - 1);
                const auto f = (float) (pos - i);
                auto read = [&] (const Tables& tables) {
                    const auto& t = tables[(std::size_t) level];
                    return t[(std::size_t) i] + f * (t[(std::size_t) i + 1] - t[(std::size_t) i]);
                };
                if (evolving)
                {
                    const auto a = read (*frameA);
                    return a + frameMix * (read (*frameB) - a);
                }
                return read (wavetables);
            }
        }

        return 0.0f;
    }

    // band-limited wavetables of the spectrum (IFFT per level; level j holds harmonics ≤ 1024 >> j)
    static constexpr int wavetableSize = 2048, wavetableLevels = 10;
    using Tables = std::array<std::array<float, wavetableSize + 1>, wavetableLevels>;
    Tables wavetables {};

    // evolving spectrum: `count` snapshots at t_f = span·(f/(count − 1))², harmonic h scaled by 10^(−3t/decay_h)
    struct Frames
    {
        int count = 0;
        double span = 1.0;
        std::vector<Tables> tables;
    };
    static constexpr int frameCount = 8;
    std::atomic<Frames*> incomingFrames { nullptr }, retiredFrames { nullptr };
    Frames* activeFrames = nullptr;              // audio thread only
    bool evolving = false;
    const Tables* frameA = nullptr;
    const Tables* frameB = nullptr;
    float frameMix = 0.0f;
    // configure() side: what the last frames were built from
    std::array<float, SynthSettings::spectrumSize> framedSpectrum {}, framedPhase {}, framedDecay {}, framedTarget {};

    static void fillTables (Tables& tables, const std::array<float, SynthSettings::spectrumSize>& amplitude,
                            const std::array<float, SynthSettings::spectrumSize>& phase, std::vector<std::complex<double>>& bins)
    {
        for (int level = 0; level < wavetableLevels; ++level)
        {
            std::fill (bins.begin(), bins.end(), std::complex<double> {});
            const auto top = std::min (SynthSettings::spectrumSize, 1024 >> level);
            for (int h = 1; h <= top; ++h)
            {
                // a·sin(2π(h·t + φ)) = Im: coefficient −i·a/2·e^(i2πφ) at +h and its conjugate at −h
                const auto a = (double) amplitude[(std::size_t) h - 1] * (2.0 / 3.141592653589793); // 1/n saw = LYNX's ±1 saw
                const auto c = std::polar (a / 2.0, twoPi * phase[(std::size_t) h - 1] - twoPi / 4.0);
                bins[(std::size_t) h] = c;
                bins[(std::size_t) (wavetableSize - h)] = std::conj (c);
            }
            fftInPlace (bins, true);
            auto& t = tables[(std::size_t) level];
            for (int i = 0; i < wavetableSize; ++i)
                t[(std::size_t) i] = (float) bins[(std::size_t) i].real();
            t[(std::size_t) wavetableSize] = t[0];
        }
    }

    // called from configure() (off the audio thread): builds the frames when the evolving spectrum changes
    void updateFrames (const SynthSettings& s)
    {
        delete retiredFrames.exchange (nullptr);
        const auto spectral = std::any_of (s.osc.begin(), s.osc.end(), [] (const SynthOscillator& o) { return o.wave == Waveform::spectral; });
        const auto evolving = spectral && std::any_of (s.spectrumDecay.begin(), s.spectrumDecay.end(), [] (float t) { return t > 0.0f; });
        const auto wasEvolving = std::any_of (framedDecay.begin(), framedDecay.end(), [] (float t) { return t > 0.0f; });
        if (! evolving && ! wasEvolving)
            return;
        if (evolving && framedSpectrum == s.spectrum && framedPhase == s.spectrumPhase && framedDecay == s.spectrumDecay
            && framedTarget == s.spectrumTarget)
            return;
        framedTarget = s.spectrumTarget;
        framedSpectrum = s.spectrum;
        framedPhase = s.spectrumPhase;
        framedDecay = evolving ? s.spectrumDecay : std::array<float, SynthSettings::spectrumSize> {};

        auto* frames = new Frames; // count 0 = back to the static spectrum
        if (evolving)
        {
            frames->count = frameCount;
            frames->span = std::min (60.0, (double) *std::max_element (s.spectrumDecay.begin(), s.spectrumDecay.end()));
            frames->tables.resize ((std::size_t) frameCount);
            std::vector<std::complex<double>> bins ((std::size_t) wavetableSize);
            for (int f = 0; f < frameCount; ++f)
            {
                const auto t = frames->span * std::pow ((double) f / (frameCount - 1), 2.0);
                auto amplitude = s.spectrum;
                for (std::size_t h = 0; h < amplitude.size(); ++h)
                    if (s.spectrumDecay[h] > 0.0f)
                        amplitude[h] = s.spectrumTarget[h]
                                       + (amplitude[h] - s.spectrumTarget[h]) * (float) std::pow (10.0, -3.0 * t / s.spectrumDecay[h]);
                fillTables (frames->tables[(std::size_t) f], amplitude, s.spectrumPhase, bins);
            }
        }
        delete incomingFrames.exchange (frames);
    }
    std::array<float, SynthSettings::spectrumSize> builtSpectrum {}, builtPhase {};
    bool wavetablesBuilt = false;
    std::vector<std::complex<double>> fftBins = std::vector<std::complex<double>> ((std::size_t) wavetableSize);

    void buildWavetables()
    {
        if (wavetablesBuilt && builtSpectrum == settings.spectrum && builtPhase == settings.spectrumPhase)
            return;
        builtSpectrum = settings.spectrum;
        builtPhase = settings.spectrumPhase;
        wavetablesBuilt = true;
        fillTables (wavetables, settings.spectrum, settings.spectrumPhase, fftBins); // bins allocated with the instrument
    }


    void updateCoefficients() noexcept
    {
        if (std::any_of (settings.osc.begin(), settings.osc.end(), [] (const SynthOscillator& o) { return o.wave == Waveform::spectral; }))
            buildWavetables(); // only when the spectrum changes
        attackStep = (float) (1.0 / (std::max (0.0005, (double) settings.attack) * sampleRate));
        decayCoeff = decayCoefficient (std::max (0.001, (double) settings.decay), sampleRate);
        releaseCoeff = decayCoefficient (std::max (0.005, (double) settings.release), sampleRate);

        for (std::size_t o = 0; o < 3; ++o)
        {
            const auto& osc = settings.osc[o];
            ratios[o] = std::pow (2.0, osc.octave + (osc.semitones * 100.0 + osc.detune) / 1200.0);
            const auto p = std::clamp (osc.pan, -1.0f, 1.0f);
            oscPanL[o] = p > 0.0f ? 1.0f - p : 1.0f;
            oscPanR[o] = p < 0.0f ? 1.0f + p : 1.0f;
        }

        stereoOscillators = std::any_of (settings.osc.begin(), settings.osc.end(), [] (const SynthOscillator& o) { return o.pan != 0.0f; });
        osc3Modulates = settings.am || settings.fm > 0.0f;
        fmDecayCoeff = settings.fmDecay > 0.0f ? decayCoefficient (std::max (0.001, (double) settings.fmDecay), sampleRate) : 1.0f;

        sharedFilter.set (settings.cutoff, settings.resonance, sampleRate, settings.filterType, settings.ladder);
        modEnv[0] = ModCoefficients::make (settings.filterEnv, sampleRate);
        modEnv[1] = ModCoefficients::make (settings.pitchEnv, sampleRate);
        auto anyLfo = false;

        for (std::size_t i = 0; i < lfoTargets; ++i)
        {
            lfos[i] = LfoCoefficients::make (settings.lfo[i], sampleRate, bpm.load());
            anyLfo = anyLfo || lfos[i].active;
        }

        filterModulated = modEnv[0].active || lfos[lfoCutoff].active || settings.keyTrack != 0.0f;
        modulated = modEnv[0].active || modEnv[1].active || anyLfo || settings.keyTrack != 0.0f || settings.sweep > 0.0f
                    || settings.vibratoCents > 0.0f;
        sweepCoeff = std::exp (-16.0 / (std::max (0.0005, (double) settings.sweepTime) * sampleRate)); // per 16-sample tick
        useBands = settings.bandGain != std::array<float, 3> { 1.0f, 1.0f, 1.0f };
        toneCoeff[0] = (float) std::min (1.0, 0.025 * 44100.0 / sampleRate); // ≈ 178 Hz (REA_rodada18 §11)
        toneCoeff[1] = (float) std::min (1.0, 0.155 * 44100.0 / sampleRate); // ≈ 1.18 kHz
    }

    double sampleRate = 44100.0;
    SettingsMailbox<SynthSettings> mailbox;
    SynthSettings settings;
    // automated knobs (issue #152): 0…1 or NaN (not automated); the Song values configure last saw (UI thread)
    std::array<std::atomic<float>, synthparam::count> automatedKnobs; // (NaN from the constructor)
    std::array<float, synthparam::count> configuredKnobs { [] {
        std::array<float, synthparam::count> a {};
        a.fill (std::numeric_limits<float>::quiet_NaN());
        return a;
    }() };
    std::atomic<std::uint32_t> automatedGeneration { 0 };
    std::uint32_t appliedGeneration = 0; // audio thread
    float attackStep = 0.01f;
    float decayCoeff = 0.999f;
    float releaseCoeff = 0.999f;
    SvfCoefficients sharedFilter; // without a cutoff envelope, all voices use this one
    std::array<ModCoefficients, 2> modEnv {};
    std::array<LfoCoefficients, lfoTargets> lfos {};
    bool modulated = false, filterModulated = false;
    std::array<double, 3> ratios { 1.0, 1.0, 1.0 };
    std::atomic<double> bpm { 120.0 };
    double lastPhaseDelta = 0.0; // pitch of the last note (where porta starts from)
    double songTicks = 0.0;      // song position in the block (global LFO)
    std::array<float, 3> oscPanL { 1.0f, 1.0f, 1.0f }, oscPanR { 1.0f, 1.0f, 1.0f };
    bool stereoOscillators = false;
    bool osc3Modulates = false; // AM or FM: osc 3 is not summed
    float fmDecayCoeff = 1.0f;
    double sweepCoeff = 1.0;
    bool useBands = false;
    float toneCoeff[2] { 0.025f, 0.155f };
    float nextPan = 0.0f, nextCents = 0.0f;
    std::atomic<float> channelPitch { 0.0f }; // cents
    double bendMul = 1.0; // the pitch wheel (round 162), audio thread
    bool nextPorta = false;
    Noise noise;
    // Round 190zu-A (ChannelDef::engineRev 23): the noise oscillator draws from the voice's own generator (seeded from the
    // channel's at its note on), as 190yu's drums do. Before, the voices rendered one after another per host block and
    // took turns on the channel's one generator, so a noise patch's samples depended on the host's block size (and on
    // where a piece was cut: block 128 against 256, LYNX Synth's noise presets were uncorrelated, +0.9 dB ESR). The old
    // law stays below 23. renderVoice points noiseNow at the voice's or the channel's generator.
    std::atomic<bool> voiceNoise { false };
    Noise* noiseNow = &noise;
    bool flConfigured = false; // (round 191v, message thread: the last configure had FL's voice on)
    std::array<SynthVoice, 16> voices {};
    std::atomic<bool> blep4Law { false }; // round 190zf: the channel's revision is 20 or later (configure)
    // Round 191v: FL's plugin voice processor on the voices (SynthSettings::flVoice, the Envelope / instrument tab): each
    // voice renders alone, then goes through its articulators, FL's channel filter and the ramped pan-law gains
    // (flvp::mixVoice, as 3x Osc), at LYNX's centre level; the articulators step once per FL tick of the song's tempo.
    struct FlLayer
    {
        bool on = false;
        flvp::Settings S {};
        double ticksPerSecond = 0.0;
    };
    SettingsMailbox<FlLayer> flMailbox;
    FlLayer fl;                                // audio thread
    std::array<flvp::Proc, 16> flProcs {};     // one per voice (kept apart: the voice loop's data stays as it was)
    std::array<double, 16> flPitch {};         // the pitch articulator's factor per voice
    double flTickLeft = 0.0;                   // samples to the next FL tick
    static constexpr int flSeg = 256;          // longest piece rendered at once
    std::array<float, flSeg> flL {}, flR {};
    std::array<float, 2 * flSeg> flX {}, flY {};

    void flStart (SynthVoice& v) noexcept
    {
        if (! fl.on)
            return;
        const auto i = (std::size_t) (&v - voices.data());
        flProcs[i].init (fl.S);
        flPitch[i] = 1.0;
    }

    // every voice alone through FL's voice processor, mixed into left / right
    template <bool law20>
    void renderFlVoices (float* __restrict left, float* __restrict right, int n, float gl, float gr) noexcept
    {
        // the channel's volume and pan from the rack's gains (gain·√2·cos/sin of (1 + pan)·π/4), as FL's Sampler voice
        const auto chanVol = (float) std::sqrt (((double) gl * gl + (double) gr * gr) * 0.5);
        auto chanPan = chanVol > 0.0f ? (float) (std::atan2 ((double) gr, (double) gl) * (4.0 / 3.141592653589793) - 1.0) : 0.0f;
        if (std::fabs (chanPan) < 1.0e-6f)
            chanPan = 0.0f;
        const auto finalVol = chanVol * 1.41421356f; // (LYNX's centre level: √2 above FL's pan law's cos(π/4))
        const auto spt = sampleRate / std::max (1.0e-3, fl.ticksPerSecond);
        const flvp::X87Extended precision;
        for (int pos = 0; pos < n;)
        {
            const auto tick = flTickLeft <= 0.0;
            if (tick)
            {
                fl.S.advanceGlobal();
                flTickLeft += spt;
            }
            const auto seg = std::max (1, std::min ({ n - pos, (int) std::ceil (flTickLeft), flSeg }));
            for (std::size_t i = 0; i < voices.size(); ++i)
            {
                auto& v = voices[i];
                if (! v.active)
                    continue;
                auto& pr = flProcs[i];
                if (tick || pr.first > 0)
                {
                    pr.control (fl.S);
                    flPitch[i] = pr.pitch != 0.0f ? std::exp2 ((double) pr.pitch / 1200.0) : 1.0;
                    if (! modulated)
                        v.pitchMul = flPitch[i];
                }
                std::fill (flL.begin(), flL.begin() + seg, 0.0f);
                std::fill (flR.begin(), flR.begin() + seg, 0.0f);
                renderVoice<law20> (v, flL.data(), flR.data(), seg, 1.0f, 1.0f);
                for (int j = 0; j < seg; ++j)
                {
                    flX[(std::size_t) (2 * j)] = flL[(std::size_t) j];
                    flX[(std::size_t) (2 * j + 1)] = flR[(std::size_t) j];
                }
                if (flvp::mixVoice (fl.S, pr, flX.data(), flY.data(), seg, finalVol, chanPan, left + pos, right + pos))
                    v.active = false;
            }
            pos += seg;
            flTickLeft -= seg;
            // the global free-running phases (Harmless tremolo and vibrato), as renderVoices ends a block
            tremoloPhase += 2.5 * seg / sampleRate;
            tremoloPhase -= std::floor (tremoloPhase);
            vibratoPhase += 6.0 * seg / sampleRate;
            vibratoPhase -= std::floor (vibratoPhase);
        }
    }
};

// ---------------------------------------------------------------------------
// Sampler: plays the whole sample on each note (one-shot, like an FL step),
// transposed by the key (60 = original pitch), with FL's sampler interpolation (core/FlResampler.h: 24-point sinc while
// playing, 32-point when exporting, FL's defaults; REA_rodada69 §1).

// Issue #63: a note's Mod X / Y move LYNX's own sampler filter as FL's voice moves its channel filter (REA_rodada76
// §1 / §4): input X = the channel's X + (modX byte − 128) / 128, Y the same with Mod Y. LYNX's cutoff (Hz) and resonance
// go to FL's X / Y through the laws of FL's 12 dB filters (the X → frequency law FlpImport's channelFilterHz uses for
// types 1…5, the Y → Q law of FL's biquads, and the SVF's resonance = (2 − 1/Q) / 1.9 the import maps it with), get the
// note's offsets and come back. A channel at 19.5 kHz or above counts as fully open (FL's X = 1).
namespace notemod
{
constexpr double twoPi = 6.283185307179586;
inline double xOfHz (double hz) noexcept
{
    if (hz >= 19500.0)
        return 1.0;
    return std::log (std::max (1.0e-6, (hz * twoPi / 44100.0 - 0.02) / 0.0596 + 1.0)) / std::log (51.0);
}
inline double hzOfX (double x) noexcept
{
    if (x >= 1.0)
        return 20000.0;
    return std::clamp (((std::pow (51.0, x) - 1.0) * 0.0596 + 0.02) * 44100.0 / twoPi, 20.0, 20000.0);
}
inline double yOfResonance (double res) noexcept
{
    const auto q = 1.0 / std::max (0.1, 2.0 - 1.9 * std::clamp (res, 0.0, 1.0));
    return q <= 0.1 ? 0.0 : std::log ((q - 0.1) / 0.4 + 1.0) / (0.625 * std::log (51.0));
}
inline double resonanceOfY (double y) noexcept
{
    const auto q = y <= 0.0 ? 0.1 : (std::pow (51.0, 0.625 * std::min (y, 1.0)) - 1.0) * 0.4 + 0.1;
    return std::clamp ((2.0 - 1.0 / q) / 1.9, 0.0, 1.0);
}
inline float cutoff (float hz, float offset) noexcept { return offset == 0.0f ? hz : (float) hzOfX (xOfHz (hz) + offset); }
inline float resonance (float res, float offset) noexcept
{
    return offset == 0.0f ? res : (float) resonanceOfY (yOfResonance (res) + offset);
}
} // namespace notemod

struct SamplerVoice
{
    bool active = false;
    double position = 0.0; // read position in region order (reversed voices read the region backwards)
    double rate = 1.0;     // frames per output sample (> 0)
    double rateBpm = 0.0;  // round 190hq: the tempo `rate` was set for (a tempo-synced Resample voice follows the tempo)
    bool reversed = false;
    int loops = 0;         // times the zone loop has wrapped (FL lets taps before the loop start wrap only then)
    flrs::Kernel kernel;
    bool flEnvelope = false; // FL's volume articulator drives the level (the ADSR stays at 1)
    flvp::Art volumeArt;
    double tickLeft = 0.0;   // samples until the next sequencer tick
    float flLevel = 0.0f, flStep = 0.0f; // the level ramps linearly to each tick's value over the tick (FL)
    float velocity = 0.0f;
    float fade = 1.0f;     // < 1 when the voice was stolen (declick)
    bool stolen = false;
    int cutFrames = 0, cutK = 0; // > 0: the stolen voice fades out with FL's declicker (a raised cosine over cutFrames)
    int cutShape = 3;            // FL's release shape: 3 raised cosine, 1 the follower declick (mode 1, "no bleeding")
    float cutCurve = 0.0f;       // the release curve (mode 5: 5)
    float cutC = 0.0f, folL = 0.0f, folR = 0.0f; // shape 1: the follower's coefficient and state per side
    // an audio clip's start declick (round 189i, FL's declicker attack, FUN_00978250): atkShape 2 removes the first frame's
    // step (out = x - x0 * table), 3 a raised-cosine fade in; over atkFrames frames, atkCurve = FL's curve (mode 5)
    int atkFrames = 0, atkK = 0, atkShape = 0;
    float atkCurve = 0.0f, atkX0L = 0.0f, atkX0R = 0.0f;
    bool clipEndHard = false; // the clip's end is a sharp cut (FL: Disabled, a manual side, a seamless join, a fade out)
    bool endHoldNew = false; // that hold began since the voice last rendered (a joined start on that sample ends it)
    int age = 0;
    int key = 60;
    double noteSemitones = 0.0; // its note's pitch at the start (semitones from the sample's own; round 190pi: a chord slide)
    // the key a slide note's key counts from (issue #353): C5 for a note that transposes the sample (a slide to key K
    // goes to K − 60), the note's own key for a slice (its key picks the slice, which plays at the sample's pitch: FL's
    // Fruity Slicer bends it by the slide's interval, K − key, as Slicex does)
    int slideFromKey = 60;
    std::uint32_t noteId = 0; // the note that started it (round 190ej): only that note's end releases it
    float env = 1.0f;      // envelope
    float envStep = 0.0f;  // attack step (> 0) or release step (< 0)
    // FL Studio Mobile's pad envelope (core/FlmPad.h, round 190bs): `env` moves towards padTarget by padRate each sample
    bool padEnv = false;
    float padTarget = 0.0f, padRate = 1.0f;
    int padCount = 0, padLength = 0; // samples played, and the count at which the release starts (0 = never)
    int padDelay = 0;                // samples of silence before the sample starts (a negative Sample Start)
    int stage = 1;         // 0 attack, 1 decay, 2 sustain, 3 release
    double first = 0.0, last = 0.0; // played region: first and last frame (inclusive)
    double regionFirst = 0.0, regionLast = 0.0; // the whole region, before the start offset and slicing (round 190w: the locator)
    float clipElapsed = 0.0f, clipRemaining = 0.0f, fadeIn = 0.0f, fadeOut = 0.0f; // clip fades
    // round 192e (#493): the clip fade's gain going from `reshapeFrom` to the clip's own over `reshapeFrames` samples, after a
    // voice took its whole clip's edges (reshapeClipKey) where the two gains differ; reshapeLeft 0 = none
    float reshapeFrom = 1.0f;
    int reshapeLeft = 0, reshapeFrames = 0;
    std::uint8_t fadeShape = 0; // bit 0 / 1: the fade-in / fade-out is on the S curve (else straight)
    // the clip's envelope (round 190gi): its index in the block's table (−1 = none), the clip tick of the next sample,
    // and the gain / pan gains ramping over 16-sample steps
    std::int32_t envIndex = -1;
    double envTick = 0.0;
    float envGain = 1.0f, envGainStep = 0.0f, envL = 1.0f, envR = 1.0f, envLStep = 0.0f, envRStep = 0.0f;
    int envLeft = 0;
    bool envStarted = false;
    float fadeInTension = 0.0f, fadeOutTension = 0.0f; // FL's raw fade tensions
    float panL = 1.0f, panR = 1.0f;
    double glideRatio = 1.0;
    int glideLeft = 0;
    // FL's stepped slide note (round 190jv, core/HostSlide.h Steps): the speed (or a shifted voice's transposition) times
    // stepRatio at the start of the render call where stepDue reaches 0; the rack starts those calls on the ticks
    double stepRatio = 1.0, stepDue = 0.0, stepEvery = 0.0;
    int stepsLeft = 0;
    float lowL = 0.0f, bandL = 0.0f, lowR = 0.0f, bandR = 0.0f; // channel filter
    std::array<ModState, 2> mod {}; // cutoff and pitch envelopes
    std::array<LfoState, lfoTargets> lfo {};
    float lfoGain = 1.0f, lfoGainStep = 0.0f;
    float basePan = 0.0f;
    float cents = 0.0f; // the note's fine pitch (a VFX may move it while it sounds)
    // the channel's pitch it started with (knob + fine tune + main pitch, cents; NaN = doesn't follow) and how far a
    // live knob or main pitch move has taken it since (round 167a)
    float liveRef = std::numeric_limits<float>::quiet_NaN(), liveApplied = 0.0f;
    // round 190ud (issue #375): started before the rack first told the instrument the channel's pitch (a note of a
    // channel built a moment ago): it takes the next value as the one it started with, instead of never following
    bool liveAnchor = false;
    const SampleData* data = nullptr; // this voice's sample (the chosen zone, in multi-sample)
    float zoneGain = 1.0f;
    double loopStart = 0.0, loopEnd = 0.0; // loopEnd > loopStart: the voice jumps back to the loop start
    bool loopWhileHeld = false;
    SvfCoefficients filter;         // this voice's (with a cutoff envelope, or the note's own Mod X / Y)
    // issue #63: the note's Mod X / Y on LYNX's own sampler, as FL's voice takes them (REA_rodada76 §1): offsets of the
    // channel filter's X / Y, (b − 128) / 128 = modX · 2 − 1 (0 = the note leaves the channel filter as it is)
    float noteCut = 0.0f, noteRes = 0.0f;
    float noteFc = -1.0f, noteQ = -1.0f; int noteType = -1; // the channel values `filter` was last set from
    double pitchMul = 1.0;
    int controlCountdown = 0;
    // FL's native sampler voice (REA_rodada76): the channel's articulators and filter (flvp), the note's initial
    // volume and pan, the stereo gains ramping between ticks, the fast LP's running coefficient, the song tick index
    bool flVoice = false;
    flvp::Proc flProc;
    float initVol = 1.0f, notePan = 0.0f;
    float gL = 0.0f, gR = 0.0f, sL = 0.0f, sR = 0.0f;
    float fcRun = 0.0f, fcSlope = 0.0f;
    std::int64_t tickIndex = 0;
    double nextGap = 0.0;             // samples from this tick to the next one on the song's grid
    int endFade = -1;                 // ≥ 0: past the sample's end, the last frame fading out (FL's 10 ms end fade)
    bool cutAtEnd = false;            // Fruity Slicer: no end fade, the voice ends with its slice
    bool endByDeclicker = false;      // that fade is the declicking mode's release (modes 1–5, round 167k)
    int offFade = -1;                 // ≥ 0: a looping voice fading out after its note-off (the same table)
    bool endHold = false;             // an audio clip's sharp end (engine revision 16): the last frame held, fading by endFade
    float holdL = 0.0f, holdR = 0.0f; // the last frame read
};

// FL's note velocity → initial volume (FLEngine FUN_00d29aa0, REA_rodada76 §1): x = byte·0.01; 1 at x = 1, else
// (exp(x·ln 11) − 1)·0.1 — velocity 100 is unity, 128 ≈ 2.05
inline float flInitVolume (float velocity) noexcept
{
    static const float ln11 = (float) std::log (11.0);
    const auto x = (float) std::nearbyint (std::clamp (velocity, 0.0f, 1.0f) * 128.0f) * 0.01f;
    if (x == 1.0f)
        return 1.0f;
    return (float) ((std::exp ((double) (x * ln11)) - 1.0) * (double) 0.1f);
}

class SamplerInstrument final : public Instrument
{
public:
    // clipMode: Playlist audio clip (no transposition, stops on noteOff; it follows Reverse and the stretch)
    SamplerInstrument (std::shared_ptr<const SampleData> s, bool clip) : sample (std::move (s)), clipMode (clip) {}
    // FL's Sampler and audio clip channels are not plugins: "Reset plugins on transport" leaves their voices alone
    void transportReset() noexcept override { const detmath::Scope ownMathScope (ownMath.load (std::memory_order_relaxed));;}

    // multi-sample: called before the instrument goes to the audio thread
    void setZones (std::vector<LoadedZone> z)
    {
        zones = std::move (z);
        zones.erase (std::remove_if (zones.begin(), zones.end(), [] (const LoadedZone& lz) { return lz.sample == nullptr || lz.sample->frames() < 2; }),
                     zones.end());

        if (sample == nullptr && ! zones.empty())
            sample = zones.front().sample;
    }

    // the zone for the key/velocity; several covering the same note take turns like FPC's "cycle" layers (REA_rodada69
    // §4: among the zones covering the note, in order, the one after the last chosen, wrapping); if none covers it, the
    // one with the nearest root key. The velocity index is FL's round(velocity · 128), at most 127.
    const LoadedZone* zoneFor (int key, float velocity) noexcept
    {
        if (zones.empty())
            return nullptr;

        const auto vel = std::min (127, (int) std::nearbyint (std::clamp (velocity, 0.0f, 1.0f) * 128.0f));
        const LoadedZone* nearest = nullptr;
        int matches[16] {};
        int matchCount = 0, lastAt = -1;

        for (int i = 0; i < (int) zones.size(); ++i)
        {
            const auto& z = zones[(std::size_t) i];
            if (key >= z.zone.lowKey && key <= z.zone.highKey && vel >= z.zone.lowVelocity && vel <= z.zone.highVelocity && matchCount < 16)
            {
                if (i == lastZone)
                    lastAt = matchCount;
                matches[matchCount++] = i;
            }

            if (nearest == nullptr || std::abs (z.zone.rootKey - key) < std::abs (nearest->zone.rootKey - key))
                nearest = &z;
        }

        if (matchCount == 0)
            return nearest;

        const auto pick = matchCount == 1 || lastAt + 1 >= matchCount ? 0 : lastAt + 1;
        lastZone = matches[pick];
        return &zones[(std::size_t) lastZone];
    }

    // round 190zq-A2: from ChannelDef::engineRev 23 the FL resampler's maths (core/FlResampler.cpp: its sinc's seed
    // sines, the kernel's cosines, the cents law's exp) run through core/DetMath.h (the same bits on every OS):
    // each entry point below holds the switch for its thread (configure() sets it from the channel)
    std::atomic<bool> ownMath { false };
    detmath::Scope mathScope() const noexcept { return detmath::Scope (ownMath.load (std::memory_order_relaxed)); }

    void prepare (double sr) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        sampleRate = sr;
        preparedOffline = offlineRendering();
        quality = preparedOffline ? flrs::renderQualityNow().load (std::memory_order_relaxed) : flsettings::options().interpolation.load (std::memory_order_relaxed);
        fadeStep = (float) (1.0 / (0.003 * sr)); // 3 ms
        updateModulation();
        allNotesOff();
    }

    // Fruity Slicer (round 180c): the sampler's voices on the slices of the sample the rack prepared
    bool slicer = false;

    void configure (const ChannelDef& channel, double songBpm) noexcept override
    {
        ownMath.store (channel.engineRev >= 23, std::memory_order_relaxed); // round 190zq-A2: own maths from revision 23 (core/DetMath.h)
        const auto math = mathScope(); // round 190zq-A2
        // a Slicer's slices, key table, PLAY TO END and voice block come from its state, not from the channel (issue
        // #160): every configure takes them from it again. Before, the rack's next edit (a kept instrument is configured
        // with the bare channel) emptied the slice table and every key played the sample from its start. A channel
        // whose state isn't a Slicer's (tests hand a configured one) is taken as it is.
        if (slicer && sample != nullptr)
            if (const auto state = fslicer::parse (channel.pluginState))
            {
                auto def = channel;
                fslicer::configureSampler (def, *state, (std::int64_t) sample->frames());
                configureChannel (def, songBpm);
                return;
            }
        configureChannel (channel, songBpm);
    }

    void configureChannel (const ChannelDef& channel, double songBpm) noexcept
    {
        const auto& s = channel.sampler;
        pitch.store (std::clamp (s.pitch, -24.0f, 24.0f));
        // the knobs an automation clip drives (issue #12, setParameter) keep the automated value until the song's own
        // value changes (the knob turned by hand)
        auto knob = [this] (int k, float natural) {
            if (! (configuredKnobs[(std::size_t) k] == natural))
            {
                configuredKnobs[(std::size_t) k] = natural;
                automatedKnob[(std::size_t) k].store (false, std::memory_order_relaxed);
            }
            if (! automatedKnob[(std::size_t) k].load (std::memory_order_relaxed))
                storeKnob (k, natural);
        };
        knob (samplerparam::attack, s.attack);
        knob (samplerparam::decay, s.decay);
        knob (samplerparam::sustain, s.sustain);
        knob (samplerparam::release, s.release);
        {
            const auto on = s.flmPad.size() == (std::size_t) flmpad::count;
            const auto pad = [&s, on] (int k, float fallback) { return on ? std::clamp (s.flmPad[(std::size_t) k], 0.0f, 1.0f) : fallback; };
            padAttack.store (pad (flmpad::attack, 0.0f));
            padDecay.store (pad (flmpad::decay, 1.0f));
            padSustain.store (pad (flmpad::sustain, 1.0f));
            padRelease.store (pad (flmpad::release, 1.0f));
            padLength.store (pad (flmpad::length, 0.0f));
            padStart.store (pad (flmpad::start, 0.5f));
            padHold.store (pad (flmpad::hold, 0.0f) >= 0.5f);
            padOn.store (on);
        }
        reverse.store (s.reverse);
        cutSelf.store (s.cut);
        useLoops.store (s.useLoopPoints);
        flVelocityLaw.store (s.flVelocityLaw);
        liveVelVol.store (s.liveVelVol);
        clipNoteLegacy.store (s.clipNoteLegacy);
        endReads.store (channel.engineRev >= 16);
        declickMode.store (std::clamp (s.declickMode, 0, 5));
        // with "keep pitch" the sample arrives already stretched (RackState): play at normal speed; the keys then
        // transpose it through each voice's pitch shifter (round 162), so its length stays
        stretchBeats.store (s.keepPitch ? 0.0f : std::max (0.0f, s.stretchBeats));
        warpedTempo.store (s.stretchBeats > 0.0f); // (issue #187: a warped sample follows the playing tempo)
        // keep length (round 163): with "keep pitch" a transposition never changes the length — the keys of a sampler, the
        // pitch knob and the fine tune of a sampler or an audio clip go through each voice's pitch shifter, stretched to
        // the tempo or not
        keyShift.store (s.keepPitch);
        keyShiftMethod.store ((int) s.stretchMethod);
        knob (samplerparam::start, s.regionStart);
        knob (samplerparam::end, s.regionEnd);
        startOffset.store (std::clamp (s.startOffset, 0.0f, 1.0f));
        porta.store (s.porta);
        portaBeats.store (std::max (0.0f, s.portaBeats));
        // (with the Misc tab's Levels adjustment Mod X / Mod Y offsets, round 190dz)
        // Issue #502 (round 190yt, revision 17 on): the offsets also add to the knobs' own automation and to FL's voice
        // (FL FUN_00fea140: Mod X / Y = (knob + offset) / 256 on sampler-type channels; LYNX's FL voice took the knob
        // alone), and an automation clip moves them (setLevelModOffsets). The saved offsets stand until a clip says else.
        const auto onKnobs = channel.engineRev >= 17;
        modOffsetX.store (onKnobs ? channel.misc.levels.modX : 0.0f, std::memory_order_relaxed);
        modOffsetY.store (onKnobs ? channel.misc.levels.modY : 0.0f, std::memory_order_relaxed);
        modOffsetsOnKnobs.store (onKnobs, std::memory_order_relaxed);
        knob (samplerparam::cutoff, adjustedCutoff (s.cutoff, channel.misc.levels.modX));
        knob (samplerparam::resonance, adjustedResonance (s.resonance, channel.misc.levels.modY));
        if (! automatedKnob[(std::size_t) samplerparam::cutoff].load (std::memory_order_relaxed))
            cutoffBase.store (s.cutoff, std::memory_order_relaxed);
        if (! automatedKnob[(std::size_t) samplerparam::resonance].load (std::memory_order_relaxed))
            resonanceBase.store (s.resonance, std::memory_order_relaxed);
        filterType.store (std::clamp (s.filterType, 0, 3));
        outGain.store (samplerGain (s.gainDb));
        bpm.store (std::max (1.0, songBpm)); // before the mailbox: the synced LFO reads it when updating
        {
            Modulation m { { s.filterEnv, s.pitchEnv }, s.lfo };
            if (s.flChannel.size() == 89 || s.flChannel.size() == 90)
            {
                // FL's channel articulators and filter in the plugins' 364-byte snapshot layout (REA_rodada76 §4)
                std::array<std::uint8_t, flvp::snapshotSize> snap {};
                std::memcpy (snap.data(), s.flChannel.data(), 85 * 4);
                std::memcpy (snap.data() + 0x15c, &s.flChannel[85], 4);
                std::memcpy (snap.data() + 0x160, &s.flChannel[86], 4);
                std::memcpy (snap.data() + 0x168, &s.flChannel[87], 4);
                const auto ppq = std::clamp ((int) s.flChannel[88], 24, 3840);
                m.flNative = true;
                m.lynxLevels = s.flVoiceLynxLevels;
                m.fl.build (snap.data(), ppq, std::max (1.0, songBpm));
                m.knobModX = m.fl.modX, m.knobModY = m.fl.modY; // (issue #502: the knobs, before any offset)
                m.ticksPerSecond = (double) ppq * std::max (1.0, songBpm) / 60.0;
            }
            else if (s.flVolumeEnvelope.size() == 18)
            {
                const auto ppq = std::clamp ((int) s.flVolumeEnvelope[17], 24, 3840);
                m.flVolume = true;
                m.volume.build (s.flVolumeEnvelope.data(), ppq, std::max (1.0, songBpm));
                m.ticksPerSecond = (double) ppq * std::max (1.0, songBpm) / 60.0;
            }
            envelopeMailbox.write (m);
        }
        SliceTable table;
        table.count = (int) std::min<std::size_t> (s.slices.size(), table.starts.size());
        for (int i = 0; i < table.count; ++i)
            table.starts[(std::size_t) i] = std::clamp (s.slices[(std::size_t) i], 0.0f, 1.0f);
        table.firstKey = s.sliceFirstKey;
        table.keyed = s.sliceKeys.size() == table.keys.size();
        for (std::size_t k = 0; k < table.keys.size(); ++k)
            table.keys[k] = (std::int16_t) (table.keyed ? std::clamp (s.sliceKeys[k], -1, 32767) : -1);
        table.toEnd = s.slicesToEnd;
        table.cutAtEnd = s.slicesCutAtEnd;
        sliceMailbox.write (table);
        bpm.store (std::max (1.0, songBpm));
    }

    // Sample frames read per output sample (before note tuning). With
    // stretch, the whole sample lasts `stretchBeats` at the current tempo (resampling, like FL's
    // "resample" mode: the pitch follows).
    double baseRate (const SampleData& data) const noexcept
    {
        const auto beats = stretchBeats.load();

        if (beats > 0.0f)
            return (double) data.frames() / ((double) beats * 60.0 / bpm.load() * sampleRate);

        return data.sampleRate * (1.0 / sampleRate);
    }

    void noteOn (int key, float velocity) noexcept override { const auto math = mathScope(); noteOnAt (key, velocity, 0.0); }

    void noteOnAt (int key, float velocity, double startSeconds) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        const auto noteGain = std::exchange (nextGain, 1.0f);
        // this note's clip fades and flags, taken now so a note that does not sound leaves none to the next one
        const auto clipFades = std::exchange (nextClip, {});
        const auto clipShape = std::exchange (nextClipShape, (std::uint16_t) 0);
        const auto clipEnvelope = std::exchange (nextClipEnvelope, -1);
        const auto clipPitch = clipMode ? (double) std::clamp (std::exchange (nextClipPitch, 0.0f), -48.0f, 48.0f) : 0.0; // (round 190hr: Live's ±48 st Transpose; round gaps190kf: the shifter reaches it)
        // FL 2026's clip stretch (round 167l, FL render of a 2 s 440 Hz ramp: ×2 lasts 4 s at 220 Hz in Resample, at
        // 440 Hz in the stretch modes; ×0.5 lasts 1 s): the clip reads its file `stretch` times slower
        const auto clipStretch = clipMode ? (double) std::clamp (std::exchange (nextClipStretch, 1.0f), 0.01f, 100.0f) : 1.0;
        const auto* zone = clipMode && key >= audioClipKeyBase ? nullptr : zoneFor (key, velocity);
        const auto* data = zone != nullptr ? zone->sample.get() : sample.get();
        // Round 190lq (issue #204): a NOTE of an audio clip channel (a step, a Piano roll note, a key played on it; keys below
        // audioClipKeyBase) plays as a Sampler note of the channel: FL 2026's /R renders of the same notes on an audio clip
        // channel and on a Sampler of the same file are bit-identical (round 190lq: the whole sample whatever the note's
        // length, overlapping notes layer, the key transposes it from the root note — A5 740 Hz for 0.6 s, C4 220 Hz for
        // 2 s — and FL's velocity and channel laws: velocity 50 / 100 / 128 = 0.023 / 0.097 / 0.200 for a 0.25 sine).
        // Playlist / session clips (their own keys) and the notes of older LYNX projects (SamplerSettings::
        // clipNoteLegacy: the clip's own pitch, cut at the note's end) keep the clip voice.
        const auto asClip = clipMode && (key >= audioClipKeyBase || clipNoteLegacy.load (std::memory_order_relaxed));

        if (envelopeMailbox.read (modulation))
            updateModulation();

        if (data == nullptr || data->frames() < 2)
            return;

        sliceMailbox.read (slices);
        // audio clips too (the clip menu's Reverse); a reversed clip (FL 2026's clip reverse, key 9) flips it again
        const auto backwards = reverse.load() != (asClip && (clipShape & 4) != 0);
        const auto total = (double) (data->frames() - 1);
        // sample region (the start acts as "start offset"); audio clips use the whole file. `last` is the region's
        // last frame: FL plays until the read position passes it, interpolating with that frame repeated.
        auto knobStart = (double) std::min (regionStart.load(), regionEnd.load()), knobEnd = (double) regionEnd.load();
        if (data->cropped) // FL's precomputed effects cut the region out (core/SamplePrecompute.h): the knobs map into it
        {
            const auto span = std::max (1.0e-9, data->cropTo - data->cropFrom);
            knobStart = std::clamp ((knobStart - data->cropFrom) / span, 0.0, 1.0);
            knobEnd = std::clamp ((knobEnd - data->cropFrom) / span, 0.0, 1.0);
            if (knobEnd >= 1.0 - 1.0e-6)
                knobEnd = 1.0;
        }
        auto first = asClip ? 0.0 : std::floor (total * knobStart);
        auto last = asClip ? total : std::max (first + 1.0, std::floor (total * knobEnd));
        // (the locator counts over the whole region, from before the start offset and across slices; round 190w)
        const auto regionFirst = first, regionLast = last;
        if (const auto offset = (double) startOffset.load (std::memory_order_relaxed); ! asClip && offset > 0.0)
            first += offset * (last - first + 1.0); // FL: a fraction of the region's frames (not floored, FL render §4)
        auto sliced = false;

        // sliced sample: each key from C5 up plays one slice, at the original pitch; Fruity Slicer: the slice FL's key
        // table gives the key (issue #160)
        if (! asClip && slices.count > 0)
        {
            const auto index = ! slices.keyed                                 ? key - slices.firstKey
                               : key >= 0 && key < (int) slices.keys.size() ? (int) slices.keys[(std::size_t) key]
                                                                              : -1;

            if (index < 0 || index >= slices.count)
                return;

            // the starts are fractions of the sample's frame count (p / frames, as every slicer stores them): the
            // nearest frame, as a float a hair under p / frames made every Slicex slice start one frame early (round
            // 170i2, REA_rodada170i §9). Scaling by the last frame's index (frames − 1) instead started every slice in
            // the sample's second half one frame early: notes "1 frame late" against FL from the middle slice on
            // (round 180c's note-timing, fixed in round 188g)
            const auto frames = (double) data->frames();
            first = std::min (total, std::round (frames * slices.starts[(std::size_t) index]));
            last = index + 1 < slices.count && ! slices.toEnd ? std::max (first, std::round (frames * slices.starts[(std::size_t) index + 1]) - 1.0) : total;
            sliced = true;
        }
        const auto base = baseRate (*data) / clipStretch;
        auto startFrame = first + std::max (0.0, startSeconds * sampleRate * base);
        // a resampled (pitched) clip reads its file faster or slower: a start inside it moves with that speed (the
        // Playlist shows the file at that speed too, clipops::framesPerTick)
        if (asClip && ! keyShift.load (std::memory_order_relaxed))
            if (const auto cents = (double) pitch.load() * 100.0 + nextCents; cents != 0.0)
                startFrame = first + std::max (0.0, startSeconds * sampleRate * flrs::speedFor ((float) cents, base));
        if (asClip) // FL starts an audio clip on a whole source frame (round 110 §1: ceil or round fit, floor is 1 late)
            // (engine revision 16, round 190yk: a tie goes to the even frame, as FL's Round — FL /R render flpgen190yk
            // clipoffs: a 125 ms start at 44.1 kHz, frame 5512.5, plays from 5512; LYNX's std::round read 5513. Starts
            // of 1, 3, 5, 7, 13, 241 ticks were already FL's)
            startFrame = endReads.load (std::memory_order_relaxed) ? std::nearbyint (startFrame) : std::round (startFrame);

        if (startFrame >= last + 1.0)
            return;

        if (! asClip && cutSelf.load())
            for (auto& v : voices)
                if (v.active)
                    startCut (v, true); // "cut itself": the previous note fades out quickly

        // (revision 16, round 190yk) a start marked joined seamlessly (bit 10: the right piece of a cut) continues the
        // clip whose end held its last frame on this very sample: that end is cut, as before revision 16, so the two
        // pieces play as the uncut clip, as FL's render of its own Slice tool's cut does
        if (asClip && (clipShape & 1024) != 0)
            for (auto& v : voices)
                if (v.active && v.endHold && v.endHoldNew)
                    v.stolen = true, v.fade = 0.0f;

        SamplerVoice* target = nullptr;

        for (auto& v : voices)
            if (! v.active)
            {
                target = &v;
                break;
            }

        if (target == nullptr)
        {
            // No free voice: steal the oldest.
            target = &voices[0];
            for (auto& v : voices)
                if (v.age > target->age)
                    target = &v;
        }

        // with stretch in FL's Resample mode the note still transposes: pitch and length change together, like tape
        // (FL's manual: "playing a chord plays each note at a different speed"; round 162, issue #9 — LYNX played every
        // key at the sample's own pitch and ignored the pitch knob and the fine tune)
        const auto root = zone != nullptr ? zone->zone.rootKey : 60;
        const auto tune = zone != nullptr ? (double) zone->zone.tune : 0.0;
        // an audio clip has no key: its channel's pitch and fine tune transpose it (round 163 — the Clip properties' and
        // Channel settings' pitch did nothing to clips); Resample changes its speed, "keep pitch" its pitch only
        const auto semitones = asClip ? (double) pitch.load() + nextCents / 100.0
                                      : (sliced ? 0 : key - root) + tune + (double) pitch.load() + nextCents / 100.0;
        const auto attackSeconds = asClip ? 0.0f : attack.load();

        *target = {};
        target->active = true;
        target->key = key;
        target->noteId = startingNoteId();
        // FL plays a Playlist audio clip at unity gain at the channel's default volume (78%): the channel volume
        // curve is relative to that point for clips (REA_rodada89 §4.2 [EXEC]: +5.2 dB at every volume and pan)
        target->velocity = asClip                                           ? velocity * audioClipUnity()
                           : flVelocityLaw.load (std::memory_order_relaxed) ? flInitVolume (velocity)
                           : liveVelVol.load (std::memory_order_relaxed) >= 0.0f ? liveVelocityLevel (velocity)
                                                                            : velocity;
        target->data = data;
        target->zoneGain = (zone != nullptr ? zone->zone.gain : 1.0f) * noteGain;

        // zone loop (DirectWave): only when playing forward and with the loop inside the region
        if (zone != nullptr && zone->zone.loopMode != 0 && ! backwards && zone->zone.loopEnd > zone->zone.loopStart + 16
            && (double) zone->zone.loopEnd <= last && (double) zone->zone.loopStart >= first)
        {
            target->loopStart = (double) zone->zone.loopStart;
            target->loopEnd = (double) zone->zone.loopEnd;
            target->loopWhileHeld = zone->zone.loopMode == 2;
        }
        target->position = startFrame;
        newestVoice = (int) (target - voices.data()); // (the locator follows it, round 190w)
        target->first = first;
        target->regionFirst = regionFirst;
        target->regionLast = regionLast;
        target->last = last;
        target->cutAtEnd = sliced && slices.cutAtEnd;
        target->clipElapsed = clipFades[0];
        target->clipRemaining = clipFades[1];
        target->fadeIn = clipFades[2];
        target->fadeOut = clipFades[3];
        target->reshapeLeft = 0;
        target->fadeShape = (std::uint8_t) (clipShape & (3 | 8 | 16)); // (bits 3 / 4: a comp crossfade, round 177c)
        if (asClip) // (a note of the channel starts as a Sampler note: no clip edges, round 190lq)
            startClipEdges (*target, clipShape, clipFades);
        target->fadeInTension = std::exchange (nextClipTension[0], 0.0f);
        target->fadeOutTension = std::exchange (nextClipTension[1], 0.0f);
        target->envIndex = asClip ? clipEnvelope : -1;
        target->envTick = nextClipEnvTick;
        target->envLeft = 0;
        target->envStarted = false;
        target->envGain = target->envL = target->envR = 1.0f;
        // FL's read speed: the rate ratio at the original pitch, else exp(cents·ln2/1200)·ratio
        target->rate = flrs::speedFor ((float) (semitones * 100.0), base);
        target->noteSemitones = semitones;
        target->slideFromKey = sliced ? key : 60;
        target->reversed = backwards;
        if (asClip && data != nullptr && data->frames() > 0) // the DC a clip holds after its sample (a clip resumed past it)
        {
            const auto end = (std::int64_t) std::min ((double) (data->frames() - 1), last);
            const auto q = (std::size_t) std::clamp<std::int64_t> (backwards ? (std::int64_t) first : end, 0, (std::int64_t) data->frames() - 1);
            target->holdL = data->leftData()[q];
            target->holdR = data->rightData()[q];
        }
        // the render quality is read at each note (round 160): the export engine prepares its instruments before it
        // switches to offline rendering, so a value taken in prepare() kept the playback quality in most exports
        // ...and the playback quality too (round 190bx): FL's Settings › Audio › Mixer › "Resampling quality" applies to the
        // notes played from then on (core/FlSettings.h; 24-point sinc unless changed)
        // (an instrument prepared for an export keeps the export's quality, as before)
        if (! preparedOffline)
            quality = flsettings::options().interpolation.load (std::memory_order_relaxed);
        target->kernel.setQuality (offlineRendering() ? flrs::renderQualityNow().load (std::memory_order_relaxed) : quality);

        // portamento (channel porta, inverted by the note): starts from the previous note's pitch
        // (FL's glide: porta ticks + 1 ticks at 96 PPQ, none under 1 tick; round 168l, core/ChannelPoly.h)
        if (! asClip && (porta.load() != nextPorta) && lastRate != 0.0 && channelpoly::portaTicks (portaBeats.load()) >= 1)
        {
            const auto steps = (int) (channelpoly::glideBeats (portaBeats.load()) * 60.0 / bpm.load() * sampleRate);
            const auto from = std::abs (lastRate);

            if (steps >= 1 && from != 0.0)
            {
                target->glideRatio = std::pow (target->rate / from, 1.0 / steps);
                target->glideLeft = steps;
                target->rate = from;
            }
        }

        if (! asClip)
            lastRate = target->glideLeft > 0 ? target->rate * std::pow (target->glideRatio, target->glideLeft) : target->rate;
        target->env = attackSeconds > 0.0f ? 0.0f : 1.0f;
        target->envStep = attackSeconds > 0.0f ? (float) (1.0 / (attackSeconds * sampleRate)) : 0.0f;
        target->stage = attackSeconds > 0.0f ? 0 : 1;

        // FL Studio Mobile's pad (core/FlmPad.h): the level starts at 0 and takes its first step before the first
        // sample, as FLM's voice does; Sample Start moves the read position (seconds of the file) or delays the voice.
        // An imported FLM audio clip plays the same slot voice (round 190de): its clip channel may carry the envelope too
        target->padEnv = padOn.load (std::memory_order_relaxed);
        target->padDelay = 0;
        if (target->padEnv)
        {
            target->env = 0.0f;
            target->envStep = 0.0f;
            target->stage = 1;
            target->padTarget = 5.0f;
            target->padRate = flmpad::rateAt (flmpad::attackRate (padAttack.load (std::memory_order_relaxed)), sampleRate);
            target->padCount = 0;
            const auto fileRate = base * sampleRate; // the file's frames per second
            target->padLength = (int) ((double) data->frames() * (double) padLength.load (std::memory_order_relaxed) * sampleRate / std::max (1.0, fileRate));
            if (const auto seconds = flmpad::startSeconds (padStart.load (std::memory_order_relaxed)); seconds > 0.0)
                target->position = backwards ? std::max (target->first, target->position - seconds * fileRate)
                                             : std::min (target->last, target->position + seconds * fileRate);
            else if (seconds < 0.0)
                target->padDelay = (int) (-seconds * fileRate / std::max (1.0e-6, target->rate));
            padStep (*target);
        }

        // FL's volume articulator: starts at its initial level and is stepped on the voice's first block (FLEngine
        // FUN_00d24ae0 steps a new voice at once, then once per sequencer tick)
        target->flEnvelope = ! asClip && modulation.flVolume && modulation.ticksPerSecond > 0.0;
        if (target->flEnvelope)
        {
            target->env = 1.0f;
            target->envStep = 0.0f;
            target->stage = 1;
            target->volumeArt.init (modulation.volume);
            target->flLevel = target->volumeArt.val;
            target->flStep = 0.0f;
            target->tickLeft = 0.0;
        }
        // FL's native sampler voice (REA_rodada76): the articulators start, the first render block steps them at once,
        // the following steps fall on the song's tick grid (the tick this note starts on, then round(k · spt))
        target->flVoice = ! asClip && modulation.flNative && modulation.ticksPerSecond > 0.0;
        if (target->flVoice)
        {
            target->flEnvelope = false;
            target->env = 1.0f;
            target->envStep = 0.0f;
            target->stage = 1;
            target->flProc.init (modulation.fl);
            // (round 191v: a LYNX Sampler given FL's voice by its Envelope tab keeps LYNX's velocity law)
            target->initVol = modulation.lynxLevels ? target->velocity : flInitVolume (velocity);
            target->notePan = nextPan;
            // FL's note → voice levels (REA_rodada76 §1): Mod X / Y byte b (128 = centre) → (b − 128) / 128
            target->flProc.noteCut = nextModX * 2.0f - 1.0f;
            target->flProc.noteRes = nextModY * 2.0f - 1.0f;
            const auto spt = sampleRate / modulation.ticksPerSecond;
            target->tickIndex = (std::int64_t) std::nearbyint (songSample / spt);
            target->tickLeft = 0.0;
            target->nextGap = std::max (1.0, (double) flvp::roundEven ((double) (target->tickIndex + 1) * spt) - songSample);
            // the file's own loop (WAV smpl): FL plays it while the note lasts (REA_rodada76 §8)
            if (zone == nullptr && ! backwards && useLoops.load (std::memory_order_relaxed) && data->loopStart >= 0 && data->loopEnd > data->loopStart + 1
                && (double) data->loopStart >= first && (double) data->loopEnd <= last + 1.0)
            {
                target->loopStart = (double) data->loopStart;
                target->loopEnd = (double) data->loopEnd;
                target->loopWhileHeld = false;
            }
        }
        if (! asClip && ! target->flVoice) // issue #63 (FL's voice above takes them as its noteCut / noteRes)
        {
            target->noteCut = nextModX * 2.0f - 1.0f;
            target->noteRes = nextModY * 2.0f - 1.0f;
        }
        voicePan (asClip ? 0.0f : nextPan, target->panL, target->panR);
        target->basePan = asClip ? 0.0f : nextPan;
        target->cents = asClip ? 0.0f : nextCents;
        // (round 190ud, issue #375: an audio clip follows the channel's PITCH too; FL 2026's render of a clip under a PITCH
        // automation step moves at the step, with its speed: docs/analise/REA_rodada190ud.md)
        // A clip on a channel stretched to the tempo in a stretch mode (TIME set, keep pitch) does not follow: FL's render of the same
        // step on such a clip did not move (REA_rodada190ud.md §1; its Sampler notes did not either, which LYNX's do since
        // round 167a: unchanged here)
        const auto follows = ! (asClip && keyShift.load (std::memory_order_relaxed) && warpedTempo.load (std::memory_order_relaxed));
        target->liveRef = follows ? pitch.load() * 100.0f + liveRest : std::numeric_limits<float>::quiet_NaN();
        target->liveAnchor = follows && std::isnan (liveRest);
        if (shaper != nullptr)
            shaper->voiceStarted ((int) (target - voices.data()));

        for (std::size_t i = 0; i < lfoTargets; ++i)
            if (lfos[i].active && ! asClip)
                lfos[i].start (target->lfo[i], songTicks);
        // FL 2026's clip pitch (round 167k, FL render: +3 → 522.5 Hz from 440 Hz, the 2 s clip still 2 s on a channel
        // that resamples): a shift on top of the channel's own pitch, whatever the channel's mode, the length stays
        // (a stretched clip on a channel that keeps the pitch: read slower, shifted back up by the stretch)
        // (round gaps190kf: only a clip whose own Transpose is beyond ±24 st — Live's range, never FL's ±12 — widens the
        // shifter's range; a channel pitch plus a clip pitch that add up beyond ±24 keeps the old clamp)
        wideClipShift = std::abs (clipPitch) > 24.0;
        if (asClip && ! keyShift.load (std::memory_order_relaxed))
            startKeyShift (*target, clipPitch, base, true);
        else
            startKeyShift (*target, semitones + clipPitch + (clipStretch != 1.0 ? 12.0 * std::log2 (clipStretch) : 0.0), base);
        wideClipShift = false;
        // issue #187: a warped voice that plays without a shifter reads at the playing tempo (its pitch follows, as a
        // resampled stretch does); a shifted one keeps its rate and its shifter takes the tempo
        if (tempoC != 1.0 && ! shifts[(std::size_t) (target - voices.data())].on)
            target->rate *= tempoC;
        nextPan = nextCents = 0.0f;
        nextModX = nextModY = 0.5f;
        nextPorta = false;
    }

    // stretch keeping pitch (round 162): each voice's pitch shifter and its source cursor
    static constexpr int keyShiftBlock = 128;
    static constexpr int keyShiftVoices = 8; // shifters per channel (more transposed voices at once play resampled)
    struct KeyShift
    {
        VoicePitchShifter* shifter = nullptr;       // from the pool (prepareKeyShift), while the voice is shifted
        bool on = false;
        bool primed = false;                        // primed in render (a few per block: it costs ~1 ms each)
        SamplerVoice ahead;                         // reads the source primeLength() frames ahead of the voice
        double factor = 1.0, glideRatio = 1.0;      // the note's transposition and its portamento / slide
        // the factor's range: ±2 octaves, or (round gaps190kf) ±4 for a clip transposed beyond ±24 st, Live's ±48 Transpose
        double lowest = VoicePitchShifter::minFactor, highest = VoicePitchShifter::maxFactor;
        float gain = 1.0f; // round gaps190kf: the level law of a clip transposed above +24 st (1 = none)
        int glideLeft = 0;
        std::array<float, keyShiftBlock * 4 + 2> inL {}, inR {}; // the source read `factor` times faster
        std::array<float, keyShiftBlock> outL {}, outR {};
        double owed = 0.0; // input frames owed to the shifter (n / factor per block, the fraction carried)
        double tempoAt = 1.0; // issue #187: the tempo ratio the shifter's alignment is set for (its priming assumes 1)
        int pos = 0, count = 0;
        bool reprime = false; // round 190ud: the channel's pitch moved: start the shifter again where the voice is (render)
    };
    // Stretch keeping pitch (round 162, issue #9): a transposed note reads the stretched sample at its own speed, so it
    // lasts as long as at the root key, and its pitch shifter transposes it (FL's Stretch modes: "pitch changes keep
    // the original duration", the voices of a chord stay in sync). The root key plays the stretched sample untouched.
    // keepRate: only the clip's own pitch is shifted (round 167k); the voice keeps its (resampled) speed
    void startKeyShift (SamplerVoice& v, double semitones, double base, bool keepRate = false) noexcept
    {
        const auto index = (std::size_t) (&v - voices.data());
        auto& ks = shifts[index];
        ks.on = false;
        ks.shifter = nullptr;
        // (issue #187: while the tempo can move, a warped voice that keeps its pitch takes a shifter even untransposed, so a
        // tempo change never changes its pitch)
        const auto followsTempo = tempoMoves && keyShift.load (std::memory_order_relaxed) && warpedTempo.load (std::memory_order_relaxed);
        if ((! keyShift.load (std::memory_order_relaxed) && ! (keepRate && clipShift)) || (std::abs (semitones) < 1.0e-6 && ! followsTempo))
        {
            if (keyShift.load (std::memory_order_relaxed))
                lastFactor = 1.0;
            return;
        }
        // a free shifter: none, or its voice ended or plays unshifted
        for (std::size_t k = 0; k < shifterPool.size() && ks.shifter == nullptr; ++k)
        {
            // (round 190gn: a slot the build left empty takes a fresh shifter from the rack's stock the first time it is
            // reached, and keeps it: the same shifter state as one made at build time, so the same sound)
            if (shifterPool[k] == nullptr && shifterStock != nullptr)
                if ((shifterPool[k] = shifterStock->take (shifterKind)) != nullptr)
                    heldShifters.fetch_add (1, std::memory_order_relaxed);
            if (shifterPool[k] == nullptr || ! shifterPool[k]->ready() || primeL.size() < (std::size_t) shifterPool[k]->maxPrimeLength())
                continue;
            const auto user = shifterUser[k];
            if (user < 0 || (std::size_t) user == index || ! voices[(std::size_t) user].active || shifts[(std::size_t) user].shifter != shifterPool[k].get())
            {
                shifterUser[k] = (int) index;
                ks.shifter = shifterPool[k].get();
            }
        }
        if (ks.shifter == nullptr)
            return; // every shifter busy: this voice plays resampled

        ks.on = true;
        ks.factor = std::exp2 (semitones / 12.0);
        // (round gaps190kf: an audio clip's own Transpose beyond ±24 st takes the shifter's ±48 range; its prime buffer is
        // sized for it, prepareKeyShift)
        const auto wide = clipMode && wideClipShift && primeL.size() >= (std::size_t) ks.shifter->maxClipPrimeLength();
        ks.lowest = wide ? VoicePitchShifter::minClipFactor : VoicePitchShifter::minFactor;
        ks.highest = wide ? VoicePitchShifter::maxClipFactor : VoicePitchShifter::maxFactor;
        ks.glideLeft = 0;
        // portamento: the transposition glides from the previous note's (its length stays)
        if (v.glideLeft > 0 && lastFactor > 0.0)
        {
            ks.glideRatio = std::pow (ks.factor / lastFactor, 1.0 / v.glideLeft);
            ks.glideLeft = v.glideLeft;
            ks.factor = lastFactor;
        }
        lastFactor = std::exp2 (semitones / 12.0);
        if (! keepRate)
        {
            v.rate = base;
            v.glideLeft = 0;
            lastRate = base;
        }

        ks.ahead = v;
        // (round gaps190kf: above +24 st the source is read 8–16 times as fast; the voice's 24-point sinc then spans one
        // or two lobes of its lowered cutoff and dulls the sound — W3 vs Live: −4 dB at +36, −9 dB at +48. Such a clip
        // reads through FL's 512-point sinc instead: few input frames a block, so it costs little)
        // The stretch back by 8–16 times still loses level against Live: W3 (tone, voice, chords; Complex and Tones) +36 st
        // −2.4 dB, +48 st −4.1 dB beyond the ±24 path's own difference: 0.3 dB + 2.1 dB per octave above +24, made up here
        // (fitted on those renders: mean |level| vs Live 0.75 dB as ±24 played them, 0.92 with 2.1 dB / octave alone).
        ks.gain = 1.0f;
        if (wide && std::exp2 (semitones / 12.0) > VoicePitchShifter::maxFactor)
        {
            ks.ahead.kernel.setQuality (9);
            ks.gain = (float) std::pow (10.0, (0.3 + 2.1 * std::log2 (std::exp2 (semitones / 12.0) / VoicePitchShifter::maxFactor)) / 20.0);
        }
        ks.ahead.pitchMul = 1.0;
        ks.primed = false;
        ks.pos = ks.count = 0;
        ks.owed = 0.0;
        ks.tempoAt = 1.0;
    }

    // Round 190ud (issue #375): a shifted voice whose transposition (or, for a clip's own shift, its speed) the channel's
    // pitch moved. The shifter only hears the change in the source it reads next, which comes out after its latency (100 ms
    // analysis blocks: the step was heard 120-160 ms late, FL moves a sounding note at the step), so it starts again from
    // where the voice is, primed with the new value, as a note starting there would. One priming (~1 ms), from the render's
    // budget (a voice past it keeps its old shift for one more block).
    void restartShift (const SamplerVoice& v, KeyShift& ks) noexcept
    {
        const auto kernel = ks.ahead.kernel; // (a wide clip shift's own interpolation, startKeyShift)
        ks.ahead = v;
        ks.ahead.kernel = kernel;
        ks.ahead.pitchMul = 1.0;
        ks.primed = false;
        ks.pos = ks.count = 0;
        ks.owed = 0.0;
        ks.tempoAt = 1.0;
        ks.reprime = false;
    }

    // the transposition the shifter applies now: the note's (gliding), the pitch envelope / LFO and the pitch wheel
    double shiftFactor (const SamplerVoice& v, const KeyShift& ks) const noexcept
    {
        return std::clamp (ks.factor * v.pitchMul * bendMul, ks.lowest, ks.highest);
    }

    // Primes a new shifted voice's shifter with the start of its source (so its output has no latency). A render
    // primes at most two (about 1 ms each); a voice waiting for its turn starts one block later. Exports prime all.
    bool primeKeyShift (const SamplerVoice& v, KeyShift& ks, int& budget) noexcept
    {
        if (ks.primed)
            return true;
        if (budget <= 0)
            return false;
        --budget;
        const auto factor = shiftFactor (v, ks);
        const auto prime = std::min (ks.shifter->primeLength (factor), (int) primeL.size());
        for (int i = 0; i < prime; ++i)
            readAhead (v, ks, factor, primeL[(std::size_t) i], primeR[(std::size_t) i]);
        ks.shifter->start (primeL.data(), primeR.data(), prime);
        ks.primed = true;
        return true;
    }

    // the shifter's source: the stretched sample read at the voice's (untransposed) speed, ahead of the voice
    void readAhead (const SamplerVoice& v, KeyShift& ks, double factor, float& outL, float& outR) noexcept
    {
        auto& a = ks.ahead;
        const auto lastFrame = std::min ((double) (a.data->frames() - 1), a.last);
        const auto looping = a.loopEnd > a.loopStart && (! a.loopWhileHeld || v.stage < 3);
        if (looping && a.position >= a.loopEnd)
        {
            while (a.position >= a.loopEnd)
                a.position = (a.position - a.loopEnd) + a.loopStart;
            ++a.loops;
        }
        if ((double) flrs::wholeFrames (a.position) > lastFrame || a.position < a.first)
            outL = outR = 0.0f;
        else
            readFrame (a, a.data->leftData(), a.data->rightData(), lastFrame, looping, outL, outR, a.rate * factor);
        a.position += a.rate * factor;
    }

    // the next frame of a shifted voice (blocks of keyShiftBlock through its shifter): the transposition, its glide,
    // the pitch envelope / LFO (pitchMul) and the pitch wheel change the shift, never the speed
    void readShifted (const SamplerVoice& v, KeyShift& ks, float& outL, float& outR) noexcept
    {
        if (ks.pos >= ks.count)
        {
            if (ks.glideLeft > 0)
            {
                const auto k = std::min (keyShiftBlock, ks.glideLeft);
                ks.factor *= std::pow (ks.glideRatio, (double) k);
                ks.glideLeft -= k;
            }
            const auto factor = shiftFactor (v, ks);
            ks.owed += keyShiftBlock * tempoC / factor; // (issue #187: the source read tempoC times faster, the pitch kept)
            if (tempoC != ks.tempoAt)
            {
                // issue #187: the shifter's output lags its input by its output latency, in output frames; at another
                // input rate that lag covers another stretch of the source, so the input moves by the difference and the
                // content stays on the beat (measured: without it a 120 → 90 ramp drifted 12 ms early over 8 beats)
                ks.owed += (double) ks.shifter->outputLatency() * (tempoC - ks.tempoAt) / factor;
                ks.tempoAt = tempoC;
            }
            // round gaps190kf: a clip transposed below −24 st owes more input than one buffer holds (−48 st: 16 frames an
            // output frame); the block then goes through the shifter in 2, 4, 8 or 16 equal parts, each with its share of
            // the input (the same ratio). Within ±24 st it is one part, as before.
            const auto owedNow = std::max (0, (int) ks.owed);
            const auto room = (int) ks.inL.size();
            int parts = 1;
            while (parts < 16 && owedNow > parts * room)
                parts *= 2;
            const auto frames = std::clamp (owedNow, 0, parts * room);
            ks.owed -= frames;
            const auto outPart = keyShiftBlock / parts;
            for (int part = 0, done = 0; part < parts; ++part)
            {
                const auto upTo = (int) ((std::int64_t) frames * (part + 1) / parts), n = upTo - done;
                done = upTo;
                for (int i = 0; i < n; ++i)
                    readAhead (v, ks, factor, ks.inL[(std::size_t) i], ks.inR[(std::size_t) i]);
                ks.shifter->process (ks.inL.data(), ks.inR.data(), n, ks.outL.data() + part * outPart, ks.outR.data() + part * outPart, outPart);
            }
            ks.pos = 0;
            ks.count = keyShiftBlock;
        }
        outL = ks.outL[(std::size_t) ks.pos];
        outR = ks.outR[(std::size_t) ks.pos];
        if (ks.gain != 1.0f) // (round gaps190kf: a clip transposed above +24 st, see startKeyShift)
        {
            outL *= ks.gain;
            outR *= ks.gain;
        }
        ++ks.pos;
    }

    void setClipShift (bool on) override { clipShift = on; }

    void setTempoRatio (double ratio, bool moves) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        tempoHooked = true; // (rollup 0.1.30: round 190hq's per-voice rate step below stands down, see render)
        tempoMoves = moves;
        const auto c = warpedTempo.load (std::memory_order_relaxed) && std::isfinite (ratio) && ratio > 0.0 ? std::clamp (ratio, 0.05, 20.0) : 1.0;
        if (c == tempoC)
            return;
        // the voices already sounding: an unshifted one changes its speed by the step (its shifted ones take tempoC at
        // their next shifter block); the step is a block's, never a jump in the read position
        for (auto& v : voices)
            if (v.active && ! shifts[(std::size_t) (&v - voices.data())].on)
                v.rate *= c / tempoC;
        tempoC = c;
    }

    void setNextClipPitch (float semitones) noexcept override { const auto math = mathScope(); nextClipPitch = std::isfinite (semitones) ? semitones : 0.0f; }
    void setNextClipStretch (float stretch) noexcept override { const auto math = mathScope(); nextClipStretch = std::isfinite (stretch) && stretch > 0.0f ? stretch : 1.0f; }

    void useShifterStock (std::shared_ptr<ShifterStock> stock, int makeNow) override
    {
        shifterStock = std::move (stock);
        shiftersNow = std::clamp (makeNow, 0, keyShiftVoices);
    }

    void prepareKeyShift (double sr) override
    {
        if (! keyShift.load() && ! clipShift)
            return;
        // round 190xe: no sample (missing, or read after the open: its channel gets another instrument with it) plays no
        // voice (noteOnAt), so it needs no shifter; its plan counted all 8 for it (no voice length): 2,677 channels of Live's
        // Sample Reference.als held 1.7 GB of shifters and their priming buffers for nothing
        if (sample == nullptr && zones.empty())
            return;
        const auto method = (StretchMethod) keyShiftMethod.load();
        // round 190gn (A1): with the rack's stock (and its rate), only the shifters the song can use at once are made
        // now; the other slots fill from the stock on the audio thread when a voice first reaches them
        if (shifterStock != nullptr && shifterStock->sampleRate() != sr)
            shifterStock = nullptr;
        shifterKind = ShifterStock::kindOf (method);
        const auto now = shifterStock != nullptr ? shiftersNow : keyShiftVoices;
        for (int k = 0; k < keyShiftVoices; ++k)
        {
            auto& shifter = shifterPool[(std::size_t) k];
            shifter = nullptr;
            if (k < now)
            {
                shifter = std::make_unique<VoicePitchShifter>();
                shifter->allocate (sr, method);
            }
        }
        heldShifters.store (now, std::memory_order_relaxed);
        shifterUser.fill (-1);
        // (round gaps190kf: an audio clip's channel primes for its Transpose's −48 st as well)
        const auto prime = (std::size_t) (clipMode ? (shifterPool[0] != nullptr ? shifterPool[0]->maxClipPrimeLength() : shifterStock->maxClipPrimeLength (shifterKind))
                                                   : (shifterPool[0] != nullptr ? shifterPool[0]->maxPrimeLength() : shifterStock->maxPrimeLength (shifterKind)));
        primeL.assign (prime, 0.0f);
        primeR.assign (prime, 0.0f);
    }

    int pitchShiftersHeld() const noexcept override { return heldShifters.load (std::memory_order_relaxed); }

    double longestVoiceSeconds() const noexcept override
    {
        // a note plays its sample once to the end at most (a released note only ends sooner); a loop, zones or an FL
        // Mobile pad (its own envelope and start delay) can hold a voice longer
        const auto* data = sample.get();
        if (data == nullptr || ! zones.empty() || padOn.load() || data->frames() < 2 || sampleRate <= 0.0)
            return std::numeric_limits<double>::infinity();
        if (useLoops.load() && data->loopStart >= 0 && data->loopEnd > data->loopStart)
            return std::numeric_limits<double>::infinity();
        const auto base = baseRate (*data);
        if (! (base > 0.0))
            return std::numeric_limits<double>::infinity();
        // (+ the end fade or the slowest declicking release, 200 ms)
        return (double) data->frames() / (base * sampleRate) + 0.25;
    }

    void pitchBend (float semitones) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        bendMul = clipMode || ! std::isfinite (semitones) ? 1.0 : std::exp2 ((double) std::clamp (semitones, -48.0f, 48.0f) / 12.0);
    }

    // FL's channel PITCH knob is its pitch bend (Misc › pitch bend range): a sounding note follows it, and the main
    // pitch (round 167a, REA_rodada167a §1). A stretched voice that keeps its length moves its transposition instead.
    // Round 190ud (issue #375, FL 2026 renders of a PITCH automation step, REA_rodada190ud.md): audio clips follow it too
    // (FL's clip, like its Sampler note, jumps at the step and plays faster / slower: varispeed); no glide in FL either.
    // Audio thread (the rack calls it before each render); voices only, no lock.
    void setChannelPitchNow (float knob, float rest) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        liveRest = rest;
        liveKnob = knob;
        const auto now = knob + rest;
        if (! std::isfinite (now))
            return;
        const auto shiftsTransposition = keyShift.load (std::memory_order_relaxed);
        for (auto& v : voices)
        {
            if (! v.active)
                continue;
            if (v.liveAnchor) // (started before the first call: what it plays now is where it started)
            {
                v.liveAnchor = false;
                v.liveRef = now;
                v.liveApplied = 0.0f;
                continue;
            }
            if (std::isnan (v.liveRef))
                continue;
            if (const auto want = now - v.liveRef; want != v.liveApplied)
            {
                const auto ratio = std::exp2 ((double) (want - v.liveApplied) / 1200.0);
                const auto before = v.liveApplied;
                v.liveApplied = want;
                auto& ks = shifts[(std::size_t) (&v - voices.data())];
                if (ks.on && shiftsTransposition) // (keep length: the shifter transposes)
                    ks.factor *= ratio;
                else
                {
                    v.rate *= ratio;
                    if (ks.on) // (an audio clip's own shift, its speed the channel's: the shifter's source reads at it too)
                        ks.ahead.rate *= ratio;
                }
                // a jump (a step, a click on the knob: 50 cents or more in one block) is heard at once (restartShift in
                // render); a glide (a knob drag, an automation ramp: small moves every block) goes through the shifter
                // as it always did, smoothly, a shifter's latency late — restarting it every block would chop the sound
                // and cost a priming per block. A voice stretched to the tempo (TIME set) keeps that too: FL's render
                // moved such a voice not at all (REA_rodada190ud.md §1), and FL's Thief automates one (808 Snare)
                if (ks.on && std::abs ((double) (want - before)) >= 50.0 && ! warpedTempo.load (std::memory_order_relaxed))
                    ks.reprime = true;
            }
        }
    }

    // a VFX changes a sounding note (round 164b): its fine pitch, pan or volume
    void voiceProperty (int key, int prop, float value) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        if (! std::isfinite (value))
            return;
        for (auto& v : voices)
            if (v.active && v.stage != 3 && v.key == key)
            {
                if (prop == (int) vfx::Prop::pitch)
                {
                    const auto ratio = std::exp2 ((double) (value - v.cents) / 1200.0);
                    v.rate *= ratio;
                    v.cents = value;
                }
                else if (prop == (int) vfx::Prop::pan)
                {
                    v.basePan = v.notePan = std::clamp (value, -1.0f, 1.0f);
                    voicePan (v.basePan, v.panL, v.panR);
                }
                else if (prop == (int) vfx::Prop::velocity)
                {
                    v.velocity = flVelocityLaw.load (std::memory_order_relaxed) ? flInitVolume (value)
                                 : liveVelVol.load (std::memory_order_relaxed) >= 0.0f ? liveVelocityLevel (value)
                                                                                     : std::clamp (value, 0.0f, 1.0f);
                    if (v.flVoice) // (issue #236: FL's native voice plays InitLevels.Vol · channel volume, the host's Final.Vol)
                        v.initVol = modulation.lynxLevels ? v.velocity : flInitVolume (std::clamp (value, 0.0f, 1.0f));
                }
                else if (prop == (int) vfx::Prop::modX || prop == (int) vfx::Prop::modY) // issue #63: the note's filter
                {
                    const auto offset = std::clamp (value, 0.0f, 1.0f) * 2.0f - 1.0f;
                    auto& to = prop == (int) vfx::Prop::modX ? (v.flVoice ? v.flProc.noteCut : v.noteCut) : (v.flVoice ? v.flProc.noteRes : v.noteRes);
                    if (to != offset)
                    {
                        to = offset;
                        v.noteType = -1; // (its own filter is set again)
                    }
                }
            }
    }

    void setNextNoteExpression (float pan, float cents, bool porta) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        nextPan = pan;
        nextCents = cents;
        nextPorta = porta;
    }

    // issue #63: the note's Mod X / Y (0..1, 0.5 = centre) reach FL's voice filter as the note's Init.FCut / FRes
    void setNextNoteModulation (float modX, float modY) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        nextModX = std::isfinite (modX) ? std::clamp (modX, 0.0f, 1.0f) : 0.5f;
        nextModY = std::isfinite (modY) ? std::clamp (modY, 0.0f, 1.0f) : 0.5f;
    }

    void setNextClipFades (float elapsed, float remaining, float in, float out, std::uint16_t shape, float inTension, float outTension) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        nextClip = { elapsed, remaining, in, out };
        nextClipShape = shape;
        nextClipTension = { inTension, outTension };
    }

    void setNextClipEnvelope (int index, double tick) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        nextClipEnvelope = index;
        nextClipEnvTick = tick;
    }
    void setClipEnvelopes (const std::vector<ClipEnvelope>* table, double ticksPerSample) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        clipEnvelopes = table;
        clipEnvTps = std::isfinite (ticksPerSample) ? std::max (0.0, ticksPerSample) : 0.0;
    }
    // One sample of a voice's clip envelope: every 16 samples the gain and the pan gains are read at the step's end and
    // ramp there (no steps in the sound, and a cost only on voices with an envelope)
    void clipEnvelopeSample (SamplerVoice& v, float& sl, float& sr, float& gain) noexcept
    {
        constexpr int step = 16;
        if (v.envLeft <= 0)
        {
            const ClipEnvelope* e = clipEnvelopes != nullptr && v.envIndex < (int) clipEnvelopes->size() ? &(*clipEnvelopes)[(std::size_t) v.envIndex] : nullptr;
            const auto read = [e] (double tick, float& g, float& l, float& r) {
                g = e != nullptr ? clipenv::gainAt (*e, tick) : 1.0f;
                l = r = 1.0f;
                if (e != nullptr && ! e->pan.empty())
                    voicePan (clipenv::panAt (*e, tick), l, r);
            };
            if (! v.envStarted)
            {
                read (v.envTick, v.envGain, v.envL, v.envR);
                v.envStarted = true;
            }
            float g, l, r;
            read (v.envTick + step * clipEnvTps, g, l, r);
            v.envGainStep = (g - v.envGain) / (float) step;
            v.envLStep = (l - v.envL) / (float) step;
            v.envRStep = (r - v.envR) / (float) step;
            v.envLeft = step;
        }
        gain *= std::max (0.0f, v.envGain);
        sl *= v.envL;
        sr *= v.envR;
        v.envGain += v.envGainStep;
        v.envL += v.envLStep;
        v.envR += v.envRStep;
        v.envTick += clipEnvTps;
        --v.envLeft;
    }

    bool setNextNoteGain (float gain) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        nextGain = gain;
        return true;
    }

    // FL's stepped slide (round 190jv): n + 1 equal steps of the whole move `ratio`, the first at once
    void startSteps (SamplerVoice& v, double ratio, const HostSlide::Steps& stepped, float samples) noexcept
    {
        v.stepsLeft = stepped.ticks + 1;
        v.stepRatio = std::pow (ratio, 1.0 / (double) v.stepsLeft);
        v.stepEvery = (double) std::max (1.0f, samples) * (double) stepped.fraction;
        v.stepDue = 0.0;
        anyStepping = true;
    }
    // at the start of a render call: the steps that are due (a shifted voice steps its transposition)
    void applySteps (int n) noexcept
    {
        for (auto& v : voices)
            if (v.stepsLeft > 0)
            {
                if (! v.active || v.stolen)
                {
                    v.stepsLeft = 0;
                    continue;
                }
                const auto tolerance = 1.0e-3 * v.stepEvery + 1.0e-6;
                auto& ks = shifts[(std::size_t) (&v - voices.data())];
                while (v.stepsLeft > 0 && v.stepDue <= tolerance)
                {
                    if (ks.on)
                        ks.factor *= v.stepRatio;
                    else
                        v.rate *= v.stepRatio;
                    --v.stepsLeft;
                    v.stepDue += v.stepEvery;
                }
                v.stepDue -= (double) n;
            }
    }
    bool anyStepping = false;

    bool followsSlides() const noexcept override { return true; } // (round 168l: a Mono channel's notes)
    void slideTo (int key, float cents, float samples) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        if (clipMode)
            return;

        // (the PITCH knob where it stands now, automated or linked: issue #547)
        const auto knob = std::isfinite (liveKnob) && liveKnob != pitch.load() * 100.0f ? (double) liveKnob / 100.0 : (double) pitch.load();
        const auto slideSemitones = (key - 60) + knob + cents / 100.0;
        const auto steps = std::max (1, (int) samples);
        const auto stepped = HostSlide::pendingSteps(); // (round 190jv: FL's steps on its ticks)
        const auto shift = HostSlide::pendingShift();   // (round 190pi: a chord moves by one interval)

        for (auto& v : voices)
            if (v.active && ! v.stolen && v.rate != 0.0 && v.data != nullptr)
            {
                if (shift.on && ! shift.moves (v.key))
                    continue; // (a note of another colour keeps its pitch, round 190pi)
                // (a slice bends by the slide's interval from its own key, issue #353; FL 2026's renders of Fruity Slicer)
                const auto semitones = shift.on                ? v.noteSemitones + (double) (shift.cents + (std::isnan (v.liveRef) ? 0.0f : v.liveApplied)) / 100.0
                                       : v.slideFromKey == 60 ? slideSemitones
                                                              : (key - v.slideFromKey) + knob + cents / 100.0;
                // a shifted voice (stretch keeping pitch) glides its transposition, not its speed (round 162)
                if (auto& ks = shifts[(std::size_t) (&v - voices.data())]; ks.on)
                {
                    if (stepped.ticks > 0)
                    {
                        ks.glideLeft = 0;
                        startSteps (v, std::exp2 (semitones / 12.0) / ks.factor, stepped, samples);
                        continue;
                    }
                    v.stepsLeft = 0;
                    ks.glideRatio = std::pow (std::exp2 (semitones / 12.0) / ks.factor, 1.0 / steps);
                    ks.glideLeft = steps;
                    continue;
                }
                // (with stretch in Resample mode the speed is relative to the stretched one)
                const auto target = flrs::speedFor ((float) (semitones * 100.0), baseRate (*v.data));
                if (stepped.ticks > 0)
                {
                    v.glideLeft = 0;
                    startSteps (v, target / v.rate, stepped, samples);
                    continue;
                }
                v.stepsLeft = 0;
                v.glideRatio = std::pow (target / v.rate, 1.0 / steps);
                v.glideLeft = steps;
            }
    }

    int keySounding (int key) const noexcept override
    {
        // held (not released), or released and playing on as FL's sampler voice without a volume envelope does (FL's
        // mono-gap render: the taken-over voice is such a one). A voice in its envelope's release counts as ended: FL's
        // law for taking one over is not measured, so a new voice starts there as before revision 17.
        if (clipMode)
            return -1;
        const auto ringsOn = modulation.fl.recs[1].enabled == 0;
        for (const auto& v : voices)
            if (v.active && v.key == key && ! v.stolen
                && (v.stage < 3 || (v.flVoice && ringsOn && ! v.flEnvelope && v.offFade < 0)))
                return 1;
        return 0;
    }
    bool clipSounding (int key) const noexcept override
    {
        // (issue #446, round 190wc: a stolen voice is fading out, as a muted clip's does)
        // (round 190yt: so is a voice whose sharp end holds its last frame, engine revision 16 — the note-off of a clip
        // muted while it plays ends it so, and an unmute must start the clip again, as before revision 16)
        for (const auto& v : voices)
            if (v.active && v.key == key && ! v.stolen && ! v.endHold)
                return true;
        return false;
    }

    void noteOff (int key) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        if (clipMode)
        {
            // the clip ended: its voice fades out quickly. A clip carries its own key (audioClipKey), so the next clip
            // of the same channel that already started (a crossfade) keeps playing.
            // FL's per-clip edge declicker (round 189i, FUN_00d253d0 / FUN_00d24400): the channel's declicking release,
            // or a sharp cut where the clip's end has no declick (Disabled, manual, a seamless join, a fade out)
            // Round 190jd (live check 190iw Q6): the end of a NOTE of the channel (a step, a Piano roll note, a key played
            // on it; keys below audioClipKeyBase) leaves the clip playing to its end, as FL does — FL's renders of one
            // step on a 1 / 2 / 5 s clip channel play 1.010 / 2.010 / 5.010 s, the same as a Sampler without its volume
            // envelope; LYNX stopped every voice at the step's end (0.13 s). Stop, cut groups and choke still end it.
            // Round 190lq (issue #204): a note's end goes to the Sampler's note-off below (FL plays the notes of an audio
            // clip channel as a Sampler's: without a volume envelope the sample plays on). The legacy law of a project
            // saved before 0.1.30 (SamplerSettings::clipNoteLegacy) ends the note's own voice at its end, as that project
            // sounded; 0.1.29 stopped EVERY voice of the channel there (allNotesOff), so of two overlapping notes the
            // second one ended where the first one did.
            if (key < audioClipKeyBase)
            {
                if (! clipNoteLegacy.load (std::memory_order_relaxed))
                    return noteOffAsSampler (key);
                for (auto& v : voices)
                    if (v.active && endsVoice (v.key, v.noteId, key))
                        v.stolen = true; // (the fade allNotesOff gave it)
                return;
            }
            else
                for (auto& v : voices)
                    if (v.active && v.key == key && ! v.stolen)
                    {
                        if (v.clipEndHard && endReads.load (std::memory_order_relaxed) && declickMode.load (std::memory_order_relaxed) < 2)
                        {
                            // Engine revision 16 (round 190yk, E-fades 12a230): FL ends the clip's region as it ends a
                            // sample: the last frame held, fading out with the 441-entry end table in declick mode 0 and
                            // with mode 1's follower release in mode 1 (FL /R renders flpgen190yk fades / clipend: mode 0
                            // within 2 LSB of hold x table); before, the voice went silent on the sample (a click of the
                            // last value's size). (Modes 2-5 cut sharply only for a Disabled end or a fade out: as before.)
                            if (! v.endHold)
                            {
                                v.endHold = v.endHoldNew = true;
                                if (declickMode.load (std::memory_order_relaxed) == 0)
                                    v.endFade = 0;
                                else
                                    startCut (v, false);
                            }
                        }
                        else if (v.clipEndHard)
                        {
                            v.stolen = true;
                            v.fade = 0.0f;
                        }
                        else
                            startCut (v, false);
                    }
            return;
        }
        noteOffAsSampler (key);
    }

    void noteOffAsSampler (int key) noexcept
    {
        // (round 190ej: of two overlapping notes of one key, FL's sampler ends only the note's own voice [EXEC: issue #158's
        // 25 renders and round 190ej's]; endsVoice() takes every voice of the key for an off without a note id)
        if (shaper != nullptr)
            for (auto& v : voices)
                if (v.active && endsVoice (v.key, v.noteId, key))
                    shaper->voiceReleased ((int) (&v - voices.data()));

        // the cutoff/pitch envelopes always release
        for (auto& v : voices)
            if (v.active && endsVoice (v.key, v.noteId, key) && v.stage < 3)
                for (std::size_t e = 0; e < 2; ++e)
                    modEnv[e].release (v.mod[e]);

        // FL's voice: the volume, cutoff, resonance and pitch articulators release (FLEngine FUN_00d241e0); without a
        // volume envelope the note-off changes nothing — the sample plays on and the other envelopes hold (EXEC: FL's
        // renders, REA_rodada76 §6)
        for (auto& v : voices)
            if (v.active && endsVoice (v.key, v.noteId, key) && v.flVoice && v.stage < 3)
            {
                if (modulation.fl.recs[1].enabled != 0)
                    for (int k = 1; k < 5; ++k)
                        v.flProc.arts[(std::size_t) k].release (modulation.fl.recs[(std::size_t) k]);
                else if ((v.loopEnd > v.loopStart || v.cutAtEnd) && v.offFade < 0)
                    // a looping sample without volume envelope fades out in 10 ms (EXEC, §8). So does a Fruity Slicer
                    // voice: the plugins' voice processor starts its end fade at a note-off when the volume envelope
                    // is off (Fruity Slicer FUN_007579d0 → FUN_00757a50, as 3x Osc's REA_rodada47 §3.1) — the channel
                    // sampler above plays on instead (issue #129, round 190f)
                    v.offFade = 0;
                v.stage = 3;
            }

        // FL's volume articulator enters its release stage from the current level
        for (auto& v : voices)
            if (v.active && endsVoice (v.key, v.noteId, key) && v.flEnvelope && v.stage < 3)
            {
                v.volumeArt.release (modulation.volume);
                v.stage = 3; // released (stops "while held" loops); the ADSR level stays at 1
            }

        // FL Studio Mobile's pad: the note's end starts the release only on a lane that holds its notes (core/FlmPad.h)
        if (padHold.load (std::memory_order_relaxed))
            for (auto& v : voices)
                if (v.active && endsVoice (v.key, v.noteId, key) && v.padEnv && v.stage < 3)
                {
                    v.stage = 3;
                    v.padTarget = 0.0f;
                    v.padRate = flmpad::rateAt (flmpad::decayRate (padRelease.load (std::memory_order_relaxed)), sampleRate);
                }

        // with release, the released note decays; without release the sample plays in full (one-shot)
        const auto seconds = release.load();

        if (seconds <= 0.0f)
            return;

        // linear release from the current level (like FL)
        for (auto& v : voices)
            if (v.active && endsVoice (v.key, v.noteId, key) && v.stage < 3 && ! v.flEnvelope && ! v.flVoice && ! v.padEnv)
            {
                v.stage = 3;
                v.envStep = -(float) (std::max (v.env, 0.001f) / (seconds * sampleRate));
            }
    }

    void allNotesOff() noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        for (auto& v : voices)
            if (v.active)
                v.stolen = true; // fade out instead of a hard cut
    }

    // a cut group's cut: FL's voice takes its channel's declicker release, or the 2 ms one with "Fast declick for cut
    // groups" (FLEngine FUN_00d24160, REA_rodada167h §3)
    void cut() noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        if (clipMode)
        {
            allNotesOff();
            return;
        }
        for (auto& v : voices)
            if (v.active)
                startCut (v, true);
    }

    void setFastDeclick (bool fast) noexcept override { const auto math = mathScope(); fastDeclick.store (fast, std::memory_order_relaxed); }
    void setPanTriangular (bool on) noexcept override { const auto math = mathScope(); panTriangular.store (on, std::memory_order_relaxed); }
    void setVoiceShaper (VoiceShaper* s) noexcept override { const auto math = mathScope(); shaper = s; }

    // FL's declickers (FUN_012c6ae0: release ms of modes 0…5, and the fast one) as a raised cosine over
    // max(1, round(ms·rate/1000)) frames: g = (1 + cos(k·π/(n+1))) / 2 (FUN_00977870, shape 3)
    void startCut (SamplerVoice& v, bool byCut) const noexcept
    {
        if (v.stolen)
            return;
        static constexpr double releaseMs[] = { 10.0, 10.0, 20.0, 20.0, 100.0, 200.0 };
        const auto ms = byCut && fastDeclick.load (std::memory_order_relaxed) ? 2.0 : releaseMs[std::clamp (declickMode.load (std::memory_order_relaxed), 0, 5)];
        const auto mode = std::clamp (declickMode.load (std::memory_order_relaxed), 0, 5);
        const auto fast = byCut && fastDeclick.load (std::memory_order_relaxed);
        v.stolen = true;
        v.cutFrames = std::max (1, (int) std::nearbyint (ms * 0.001 * sampleRate));
        v.cutK = 0;
        v.cutShape = mode == 1 && ! fast ? 1 : 3;
        v.cutCurve = mode == 5 && ! fast ? 5.0f : 0.0f;
        v.folL = v.folR = 0.0f;
        v.cutC = (float) std::min (1.0, 2.0 / sampleRate * std::exp (std::log (22050.0) / (double) v.cutFrames));
    }
    // shape 1 (FL's mode 1 release, FUN_00977870): a one-pole follower whose coefficient climbs from 2/rate to 1
    // (22050^(k/n)) is subtracted from the voice, so it sinks to silence without a step
    static void cutFollow (SamplerVoice& v, float& l, float& r) noexcept
    {
        if (! v.stolen || v.cutShape != 1 || v.cutFrames <= 0)
            return;
        v.folL += v.cutC * (l - v.folL);
        v.folR += v.cutC * (r - v.folR);
        l -= v.folL;
        r -= v.folR;
    }
    // FL's declickers' attacks (FUN_012c6ae0 / FUN_00977870): modes 1, 2 the transient one (4 ms, shape 2), 3 / 4 / 5 a
    // raised cosine of 20 / 100 / 200 ms (5 with curve 5); mode 0 has none.
    // An audio clip's edges (round 189i, FL's PLFadeHandleMenu Declicker, FUN_00d27cf0 / FUN_00d253d0): the start takes the
    // attack unless its declicker choice is Disabled or a seamless join (shape bit 5), or a fade in / manual start
    // (bits 7) covers it — then only a voice that starts more than 12 frames past that fade still takes it.
    // The end (bits 6 / 8, a fade out) is a sharp cut instead of the channel's declicking release.
    void startClipEdges (SamplerVoice& v, std::uint16_t shape, const std::array<float, 4>& fades) const noexcept
    {
        v.atkFrames = v.atkK = v.atkShape = 0;
        v.clipEndHard = false;
        if (! clipMode)
            return;
        const auto mode = std::clamp (declickMode.load (std::memory_order_relaxed), 0, 5);
        // FL /R renders (round 189l, the same clip Automatic / Enabled / Disabled on channels in modes 0-4): modes 0 and 1
        // end the clip with a sharp cut whatever the choice; modes 2, 3 and 4 take the channel's release (20 / 20 / 100 ms)
        v.clipEndHard = (shape & (64 | 256)) != 0 || fades[3] > 0.0f || mode < 2;
        if ((shape & 32) != 0)
            return;
        const auto covered = fades[2] > 0.0f || (shape & 128) != 0;
        if (covered && fades[0] <= fades[2] + 12.0f)
            return;
        static constexpr double attackMs[] = { 0.0, 4.0, 4.0, 20.0, 100.0, 200.0 };
        if (mode == 0)
            return;
        // Engine revision 16 (round 190yk, E-fades 12a230): a clip that starts on its sample's first frame takes no
        // attack in modes 1 / 2 (FL /R render flpgen190yk clipstart: the same clip from frame 0 starts at full level, from
        // 0.25 beat in with the 4 ms transient); modes 3-5 are not measured there and keep it
        if (mode <= 2 && endReads.load (std::memory_order_relaxed) && v.position <= v.first)
            return;
        v.atkFrames = std::max (1, (int) std::nearbyint (attackMs[mode] * 0.001 * sampleRate));
        v.atkShape = mode <= 2 ? 2 : 3;
        v.atkCurve = mode == 5 ? 5.0f : 0.0f;
    }
    // shape 2: out = x - x0 * T[k], T[k] = (1 + cos((k + 1) pi / (n + 1))) / 2 (x0 = the first frame); shape 3: out = x * g[k],
    // g[k] = (1 + cos((n - k) pi / (n + 1))) / 2, bent by the curve as the releases are
    static void clipAttack (SamplerVoice& v, float& l, float& r) noexcept
    {
        if (v.atkK >= v.atkFrames)
            return;
        const auto n = v.atkFrames;
        const auto k = v.atkK++;
        if (v.atkShape == 2)
        {
            if (k == 0)
                v.atkX0L = l, v.atkX0R = r;
            const auto t = (float) (0.5 * (1.0 + std::cos ((double) (k + 1) * 3.141592653589793 / (double) (n + 1))));
            l -= v.atkX0L * t;
            r -= v.atkX0R * t;
            return;
        }
        auto g = 0.5 * (1.0 + std::cos ((double) (n - k) * 3.141592653589793 / (double) (n + 1)));
        if (v.atkCurve > 0.0f)
            g = 1.0 - (std::exp ((1.0 - g) * std::log ((double) v.atkCurve + 1.0)) - 1.0) / (double) v.atkCurve;
        l *= (float) g;
        r *= (float) g;
    }
    void stepFade (SamplerVoice& v) const noexcept
    {
        if (v.cutFrames > 0)
        {
            ++v.cutK;
            const auto n = v.cutFrames;
            if (v.cutK > n)
                v.fade = 0.0f;
            else if (v.cutShape == 1)
            {
                // the next frame's coefficient and window: 1, then a raised cosine over the last round(rate·0.001)
                const auto k = v.cutK + 1;
                v.cutC = (float) std::min (1.0, 2.0 / sampleRate * std::exp ((double) k * std::log (22050.0) / (double) n));
                const auto m = std::min (n, (int) std::nearbyint (sampleRate * 0.001));
                const auto from = n - m;
                v.fade = k > n ? 0.0f : k > from ? (float) (0.5 * (1.0 + std::cos ((double) (k - from) * 3.141592653589793 / (double) (m + 1)))) : 1.0f;
            }
            else
            {
                auto g = 0.5 * (1.0 + std::cos ((double) v.cutK * 3.141592653589793 / (double) (n + 1)));
                if (v.cutCurve > 0.0f) // FL's curved release (FUN_006774b0 / FUN_00677540): 1 − ((c+1)^(1−g) − 1) / c
                    g = 1.0 - (std::exp ((1.0 - g) * std::log ((double) v.cutCurve + 1.0)) - 1.0) / (double) v.cutCurve;
                v.fade = (float) std::max (0.0, g);
            }
        }
        else
            v.fade -= fadeStep;
    }

    void render (float* left, float* right, int n, float gl, float gr) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        const struct Advance
        {
            double& at;
            int n;
            ~Advance() { at += n; }
        } advance { songSample, n };
        if (anyStepping) // (round 190jv: FL's stepped slide note)
        {
            applySteps (n);
            anyStepping = std::any_of (voices.begin(), voices.end(), [] (const SamplerVoice& v) { return v.stepsLeft > 0; });
        }
        // round 190w: the newest voice's place in its region, for the channel settings' locator, after every block
        const struct Publish
        {
            SamplerInstrument& s;
            ~Publish() { s.publishPosition(); }
        } publish { *this };

        // round 190hq (B11, complaint #22): a channel stretched to a number of beats in Resample mode lasts those beats at
        // the tempo that plays now, as FL's does under its tempo automation: its sounding voices speed up or slow down with a
        // moving tempo (tempo markers, a tempo clip) instead of keeping the project tempo they started with
        // (rollup 0.1.30: issue #187's tempo hook (round 190ik, setTempoRatio) moves the same voices by the same ratio, for
        // Resample and pitch-kept channels alike; with both, a stretched sample sped up twice under a moving tempo. This
        // step stays only for a renderer that does not call the hook: tempofollow off, tests' A/B)
        if (const auto now = liveBpm; now > 0.0 && ! tempoHooked && stretchBeats.load (std::memory_order_relaxed) > 0.0f)
            for (auto& v : voices)
                if (v.active)
                {
                    if (! (v.rateBpm > 0.0))
                        v.rateBpm = bpm.load (std::memory_order_relaxed);
                    if (v.rateBpm > 0.0 && now != v.rateBpm)
                    {
                        v.rate *= now / v.rateBpm;
                        v.rateBpm = now;
                    }
                }

        if (sample == nullptr && zones.empty())
            return;

        if (envelopeMailbox.read (modulation))
            updateModulation();

        // FL's native sampler voices: the channel's volume and pan act inside each voice (REA_rodada76 §3), so they are
        // recovered from the rack's gains (panGains: gain·√2·cos/sin of (1 + pan)·π/4)
        if (modulation.flNative)
        {
            const auto chanVol = (float) std::sqrt (((double) gl * gl + (double) gr * gr) * 0.5);
            auto chanPan = chanVol > 0.0f ? (float) (std::atan2 ((double) gr, (double) gl) * (4.0 / 3.141592653589793) - 1.0) : 0.0f;
            if (std::fabs (chanPan) < 1.0e-6f)
                chanPan = 0.0f;
            const flvp::X87Extended precision;
            auto primeBudget = offlineRendering() ? keyShiftVoices : 2;
            for (auto& v : voices)
                if (v.active && v.data != nullptr && v.flVoice)
                {
                    auto& ks = shifts[(std::size_t) (&v - voices.data())];
                    if (ks.on && ks.reprime && (! ks.primed || primeBudget > 0)) // (round 190ud: the channel's pitch moved)
                        restartShift (v, ks);
                    if (! ks.on || primeKeyShift (v, ks, primeBudget))
                        renderFl (v, left, right, n, chanVol, chanPan);
                }
        }

        // the project's triangular panning law (round 167k: FL's render of FPC pads and the decompiled audio clip mixer
        // FUN_00d0cc10 → FUN_006a3a00 follow it, 3x Osc keeps its own circular pan): the louder side keeps the centre
        // level, the other falls linearly. The rack's gains are circular (gain·√2·cos/sin of (1 + pan)·π/4).
        if (panTriangular.load (std::memory_order_relaxed) && (gl != gr))
        {
            const auto vol = (float) std::sqrt (((double) gl * gl + (double) gr * gr) * 0.5);
            const auto pan = vol > 0.0f ? std::clamp ((float) (std::atan2 ((double) gr, (double) gl) * (4.0 / 3.141592653589793) - 1.0), -1.0f, 1.0f)
                                        : 0.0f;
            gl = pan > 0.0f ? (1.0f - pan) * vol : vol;
            gr = pan < 0.0f ? (1.0f + pan) * vol : vol;
        }

        // the Gain knob scales the other voices with the channel's gains (FL voices apply it in renderFl)
        {
            const auto g = outGain.load (std::memory_order_relaxed);
            gl *= g;
            gr *= g;
        }

        // channel filter (TPT SVF, same as the synth); off when open, without resonance and without modulation
        const auto fc = cutoff.load(), res = resonance.load();
        const auto type = filterType.load();
        const auto filterModulated = modEnv[0].active || lfos[lfoCutoff].active;
        const auto filtered = fc < 19500.0f || res > 0.0f || type != 0 || filterModulated; // (the channel's own)
        const auto modulated = modEnv[0].active || modEnv[1].active || anyLfo;

        if (filtered && (fc != filterCutoff || res != filterResonance || type != sharedFilter.mode))
        {
            filterCutoff = fc;
            filterResonance = res;
            sharedFilter.set (fc, res, sampleRate, type);
        }

        const flvp::X87Extended precision; // FL's interpolators run the x87 unit at 64-bit precision

        auto primeBudget = offlineRendering() ? keyShiftVoices : 2;
        for (auto& v : voices)
        {
            if (! v.active || v.data == nullptr || v.flVoice)
                continue;
            v.endHoldNew = false; // (round 190yk: only a start on the hold's own sample ends it)
            auto& voiceShift = shifts[(std::size_t) (&v - voices.data())];
            if (voiceShift.on && voiceShift.reprime && (! voiceShift.primed || primeBudget > 0)) // (round 190ud: the channel's pitch moved)
                restartShift (v, voiceShift);
            if (voiceShift.on && ! primeKeyShift (v, voiceShift, primeBudget))
                continue; // (its shifter primes in the next block)

            const auto* l = v.data->leftData();
            const auto* r = v.data->rightData();
            const auto lastFrame = std::min ((double) (v.data->frames() - 1), v.last);
            // a held clip end (revision 16, set only by a note-off between blocks) reads as past the end: one test per
            // sample for both (round 190yk: three per sample cost perfbench "stream" +4 % instructions)
            const auto endAt = v.endHold ? -1.0 : lastFrame;
            // the note's own Mod X / Y: its own filter, from the channel's moved by the note (issue #63)
            const auto ownFilter = v.noteCut != 0.0f || v.noteRes != 0.0f;
            const auto voiceFc = ownFilter ? notemod::cutoff (fc, v.noteCut) : fc;
            const auto voiceRes = ownFilter ? notemod::resonance (res, v.noteRes) : res;
            const auto voiceFiltered = filtered || ownFilter;
            if (ownFilter && ! filterModulated && (v.noteFc != fc || v.noteQ != res || v.noteType != type))
            {
                v.noteFc = fc, v.noteQ = res, v.noteType = type;
                v.filter.set (voiceFc, voiceRes, sampleRate, type);
            }

            for (int i = 0; i < n; ++i)
            {
                // loop: jump back to its start (the "while held" mode stops looping on release)
                const auto looping = v.loopEnd > v.loopStart && (! v.loopWhileHeld || v.stage < 3);
                if (looping && v.position >= v.loopEnd)
                {
                    while (v.position >= v.loopEnd)
                        v.position = (v.position - v.loopEnd) + v.loopStart;
                    ++v.loops;
                }

                const auto pastEnd = (double) flrs::wholeFrames (v.position) > endAt || v.position < v.first;
                // FL holds an audio clip's last value as DC to the clip's end (its note-off): the clip does not end with
                // the sample (FL renders, REA_rodada167l §1 / round 168j); other voices end with their region.
                // Round qafix190kq (QA-6 of 0.1.30): a NOTE of an audio clip channel (a step, a Piano roll note; keys below
                // audioClipKeyBase) has no clip end since round 190jd lets it play the whole clip — it ends with the
                // sample, as FL's 1 / 2 / 5 s renders do. It held the sample's last value for ever: every hi-hat step of
                // "Never Out" left its DC voice, -73 dBFS summed, and the export's tail never fell silent.
                if ((pastEnd && (! clipMode || v.key < audioClipKeyBase)) || (v.stolen && v.fade <= 0.0f) || (v.env <= 0.0f && v.stage >= 1))
                {
                    v.active = false;
                    break;
                }

                if (v.padDelay > 0) // FLM's pad before its sample starts: silence, the envelope already running
                {
                    --v.padDelay;
                    padAdvance (v);
                    continue;
                }

                float shapeL = 1.0f, shapeR = 1.0f;
                if (shaper != nullptr && ! shaper->voiceGains ((int) (&v - voices.data()), shapeL, shapeR))
                {
                    v.active = false;
                    break;
                }

                if (v.flEnvelope)
                {
                    if (v.tickLeft <= 0.0)
                    {
                        // a sequencer tick: step the articulator; the level ramps to its value over round(tick) samples
                        v.volumeArt.step (modulation.volume);
                        const auto perTick = sampleRate / modulation.ticksPerSecond;
                        v.flStep = (v.volumeArt.val - v.flLevel) / (float) std::max (1.0, std::nearbyint (perTick));
                        v.tickLeft += perTick;
                    }
                    if (v.volumeArt.state == 9 && v.flLevel <= 0.0f && v.flStep <= 0.0f)
                    {
                        v.active = false;
                        break;
                    }
                }

                float sl, sr, holdGain = 1.0f;
                auto& ks = shifts[(std::size_t) (&v - voices.data())];
                if (pastEnd) [[unlikely]] // (clips only, above; or the clip's held sharp end, revision 16: endAt)
                {
                    sl = v.holdL, sr = v.holdR;
                    if (v.endHold && v.endFade >= 0) [[unlikely]] // FL's 10 ms end fade of the held frame (round 190yk; mode 1: its release)
                    {
                        if (v.endFade >= (int) flvp::endTable().size())
                        {
                            v.active = false;
                            break;
                        }
                        holdGain = flvp::endTable()[(std::size_t) v.endFade++];
                    }
                }
                else
                {
                    if (ks.on)
                        readShifted (v, ks, sl, sr);
                    else
                        readFrame (v, l, r, lastFrame, looping, sl, sr, v.rate * v.pitchMul * bendMul);
                    v.holdL = sl, v.holdR = sr;
                }

                if (modulated)
                {
                    for (std::size_t e = 0; e < 2; ++e)
                        if (modEnv[e].active)
                            modEnv[e].advance (v.mod[e]);

                    if (--v.controlCountdown <= 0) // 16-sample control tick, as in the synth
                    {
                        v.controlCountdown = 16;
                        auto semitones = modEnv[1].active ? modEnv[1].amount * v.mod[1].level : 0.0f;
                        auto octaves = modEnv[0].active ? modEnv[0].amount * v.mod[0].level : 0.0f;

                        if (lfos[lfoPitch].active)
                            semitones += lfos[lfoPitch].amount * lfos[lfoPitch].tick (v.lfo[lfoPitch], 16);
                        if (lfos[lfoCutoff].active)
                            octaves += lfos[lfoCutoff].amount * lfos[lfoCutoff].tick (v.lfo[lfoCutoff], 16);
                        if (lfos[lfoVolume].active)
                        {
                            const auto target = std::max (0.0f, 1.0f + lfos[lfoVolume].amount * lfos[lfoVolume].tick (v.lfo[lfoVolume], 16));
                            v.lfoGainStep = (target - v.lfoGain) / 16.0f;
                        }
                        if (lfos[lfoPan].active)
                            voicePan (v.basePan + lfos[lfoPan].amount * lfos[lfoPan].tick (v.lfo[lfoPan], 16), v.panL, v.panR);

                        v.pitchMul = semitones != 0.0f ? std::exp2 (semitones / 12.0) : 1.0;

                        if (filterModulated)
                            v.filter.set (voiceFc * std::exp2 (octaves), voiceRes, sampleRate, type);
                    }

                    v.lfoGain += v.lfoGainStep;
                }

                if (voiceFiltered)
                {
                    const auto& f = filterModulated || ownFilter ? v.filter : sharedFilter;
                    sl = f.process (sl, v.lowL, v.bandL);
                    sr = f.process (sr, v.lowR, v.bandR);
                }

                clipAttack (v, sl, sr);
                cutFollow (v, sl, sr);
                auto gain = v.velocity * v.fade * v.env * v.lfoGain * v.zoneGain * holdGain;

                if (v.flEnvelope)
                {
                    gain *= std::max (0.0f, v.flLevel);
                    const auto next = v.flLevel + v.flStep;
                    // the ramp stops at the tick's value
                    v.flLevel = (v.flStep > 0.0f && next > v.volumeArt.val) || (v.flStep < 0.0f && next < v.volumeArt.val) ? v.volumeArt.val : next;
                    v.tickLeft -= 1.0;
                }

                if (v.fadeIn > 0.0f || v.fadeOut > 0.0f || v.reshapeLeft > 0)
                {
                    gain *= reshapedFade (v);

                    v.clipElapsed += 1.0f;
                    v.clipRemaining -= 1.0f;
                }
                if (v.envIndex >= 0)
                    clipEnvelopeSample (v, sl, sr, gain);

                if (shaper != nullptr)
                {
                    left[i] += sl * gain * gl * v.panL * shapeL;
                    right[i] += sr * gain * gr * v.panR * shapeR;
                }
                else
                {
                    left[i] += sl * gain * gl * v.panL;
                    right[i] += sr * gain * gr * v.panR;
                }

                v.position += ks.on ? v.rate * tempoC : v.rate * v.pitchMul * bendMul;
                ++v.age;

                if (v.glideLeft > 0)
                {
                    v.rate *= v.glideRatio;
                    --v.glideLeft;
                }

                // envelope: 0 attack, 1 decay, 2 sustain, 3 release
                if (v.padEnv)
                    padAdvance (v);
                else if (v.stage == 0)
                {
                    v.env += v.envStep;

                    if (v.env >= 1.0f)
                    {
                        v.env = 1.0f;
                        v.stage = 1;
                    }
                }
                else if (v.stage == 1)
                {
                    const auto s = sustain.load (std::memory_order_relaxed);
                    const auto d = decay.load (std::memory_order_relaxed);

                    if (s >= 1.0f)
                        v.stage = 2;
                    else if (d <= 0.0f)
                    {
                        v.env = s;
                        v.stage = 2;
                    }
                    else
                    {
                        // the ramp goes from 1 to 0 over `decay` and stops at sustain (like FL)
                        v.env -= (float) (1.0 / (d * sampleRate));

                        if (v.env <= s)
                        {
                            v.env = s;
                            v.stage = 2;
                        }
                    }
                }
                else if (v.stage == 3)
                    v.env += v.envStep;

                if (v.stolen)
                    stepFade (v);
            }
        }
    }

    // FL Studio Mobile's pad envelope (core/FlmPad.h): one step of the level; reaching the top starts the decay
    void padStep (SamplerVoice& v) const noexcept
    {
        v.env += (v.padTarget - v.env) * v.padRate;
        if (v.env > 1.0f)
        {
            v.env = 1.0f;
            v.padTarget = padSustain.load (std::memory_order_relaxed);
            v.padRate = flmpad::rateAt (flmpad::decayRate (padDecay.load (std::memory_order_relaxed)), sampleRate);
        }
    }
    // after a sample: Length's release point, the voice's end (below −80 dB on its way to 0), the next step
    void padAdvance (SamplerVoice& v) const noexcept
    {
        if (++v.padCount == v.padLength)
        {
            v.padTarget = 0.0f;
            v.padRate = flmpad::rateAt (flmpad::decayRate (padRelease.load (std::memory_order_relaxed)), sampleRate);
        }
        if (v.env < 0.0001f && v.padTarget == 0.0f)
        {
            v.env = 0.0f; // (ends the voice at the next sample)
            return;
        }
        padStep (v);
    }

    // One sequencer tick of FL's sampler voice (FLEngine FUN_00d24ae0 / FUN_00d24500 / FUN_00d24650, REA_rodada76
    // §3–§4): the articulators step; the target gains are the pan law of (note pan + channel pan + pan articulator,
    // initial volume · channel volume · volume articulator); the filter coefficients follow Final.FCut/FRes plus the
    // cutoff/resonance articulators; gains and the fast LP's coefficient ramp towards their targets over round(spt)
    // samples, at most 0.001·44100/fs per sample.
    void flTick (SamplerVoice& v, float chanVol, float chanPan, int perTick) noexcept
    {
        const auto& S = modulation.fl;
        auto& pr = v.flProc;
        // global LFOs (flag 0x20): one phase for the whole channel, advanced on every song tick — at tick k it is
        // (k + 1)·increment (EXEC: FL's render of a global volume LFO, REA_rodada76 §10)
        if (S.hasGlobal)
            for (auto& r : modulation.fl.recs)
                if ((r.flags & 0x20) != 0)
                    r.globalPhase = (std::uint32_t) ((std::uint64_t) (v.tickIndex + 1) * (std::uint64_t) r.lfoInc);
        pr.control (S);
        // (round 191v, LYNX levels: the rack's centre gain, √2 above FL's pan law's cos(π/4))
        const auto finalVol = modulation.lynxLevels ? v.initVol * chanVol * 1.41421356f : v.initVol * chanVol, finalPan = v.notePan + chanPan;
        float tL, tR;
        if (panTriangular.load (std::memory_order_relaxed))
        {
            // FL's pan-law mode 1 (FLEngine FUN_006a39c0, x87): vol·sin(π/4) on the louder side, (1 ∓ pan)·that on the
            // other (EXEC: FL's render with the project's pan law 2, REA_rodada76 §9); the project's law (Song::panTriangular)
            const auto pan = std::min (std::max (finalPan + pr.pan, -1.0f), 1.0f);
            const auto vol = finalVol * pr.vol * 0.70710677f;
            using ld = long double;
            if (std::signbit (pan))
                tL = vol, tR = (float) (((ld) 1 + (ld) pan) * (ld) vol);
            else
                tR = vol, tL = (float) (((ld) 1 - (ld) pan) * (ld) vol);
        }
        else
            flvp::panLaw (finalPan + pr.pan, finalVol * pr.vol, tL, tR);
        v.pitchMul = pr.pitch != 0.0f ? std::exp2 ((double) pr.pitch / 1200.0) : 1.0;

        const auto first = pr.first;
        const auto cx = ((float) S.modX * 0.00390625f + pr.noteCut) + pr.cut; // + the note's Init.FCut (issue #63)
        const auto cy = ((float) S.modY * 0.00390625f + pr.noteRes) + pr.res;
        if (pr.kind == 0)
        {
            flvp::coefFast (cx, cy, pr.fc, pr.fq, S.rateRatio);
            if (flvp::bitsOf (pr.fc) != 0x3f800000 || flvp::bitsOf (pr.fq) != 0)
                pr.active = true;
            if (! pr.active || first > 0)
                v.fcRun = pr.fc, v.fcSlope = 0.0f;
            else
                v.fcSlope = flvp::rampStep (pr.fc, v.fcRun, perTick, S.rampLimit);
        }
        else if (pr.kind >= 1 && pr.kind <= 4)
            flvp::coefBiquad (pr.kind, cx, cy, pr.fc, pr.fq, pr.b, S.rateRatio);
        else if (pr.kind == 6)
            flvp::coefSvf (cx, cy, pr.fc, pr.fq, S.rateRatio);

        // the first block: with the volume articulator past its attack the gains start at their (unscaled) target,
        // else they ramp up from 0
        auto prevL = v.gL, prevR = v.gR;
        if (first > 1)
            prevL = tL, prevR = tR;
        pr.first = 0;
        if (pr.active && pr.kind >= 1 && pr.kind <= 4 && pr.stage2 != 0)
        {
            const auto g = (float) (1.0 - (double) pr.fq * (3.2 - (double) pr.fc) * 0.046875);
            tL = tL * g, tR = tR * g;
        }
        v.sL = flvp::rampStep (tL, prevL, perTick, S.rampLimit);
        v.sR = flvp::rampStep (tR, prevR, perTick, S.rampLimit);
        v.gL = prevL, v.gR = prevR;

        // the volume envelope has ended and the level is down: the voice is done
        if (pr.arts[1].state == 9 && tL == 0.0f && tR == 0.0f && std::fabs (prevL) < 1.0e-7f && std::fabs (prevR) < 1.0e-7f)
            v.active = false;
    }

    // FL's sampler voice over n samples: split at the song's ticks, the sample read through FL's interpolators, the
    // channel filter on the stereo block, the gains ramped per sample (the channel's volume and pan are inside)
    void renderFl (SamplerVoice& v, float* left, float* right, int n, float chanVol, float chanPan) noexcept
    {
        const auto spt = sampleRate / modulation.ticksPerSecond;
        const auto perTick = (int) std::max<std::int64_t> (1, flvp::roundEven (spt));
        const auto* l = v.data->leftData();
        const auto* r = v.data->rightData();
        const auto lastFrame = std::min ((double) (v.data->frames() - 1), v.last);
        auto& pr = v.flProc;

        for (int pos = 0; pos < n && v.active;)
        {
            if (v.tickLeft <= 0.0)
            {
                flTick (v, chanVol, chanPan, perTick);
                v.tickLeft += v.nextGap;
                ++v.tickIndex;
                v.nextGap = (double) (flvp::roundEven ((double) (v.tickIndex + 1) * spt) - flvp::roundEven ((double) v.tickIndex * spt));
                if (! v.active)
                    break;
            }
            auto seg = std::min ({ n - pos, (int) std::ceil (v.tickLeft), flBlock });

            // read the segment (loop wrap, region end, declick of stolen voices, clip fades)
            auto ended = false;
            int m = 0;
            for (; m < seg; ++m)
            {
                const auto looping = v.loopEnd > v.loopStart && (! v.loopWhileHeld || v.stage < 3);
                if (looping && v.position >= v.loopEnd)
                {
                    while (v.position >= v.loopEnd)
                        v.position = (v.position - v.loopEnd) + v.loopStart;
                    ++v.loops;
                }
                if (v.stolen && v.fade <= 0.0f)
                {
                    ended = true;
                    break;
                }
                // past the region's end FL holds the last frame and fades it out with the 441-entry end table (EXEC:
                // FL's render, REA_rodada76 §6)
                // With a declicking mode other than 0 that fade is the mode's release instead (FL render,
                // REA_rodada167k §10: 20 / 20 / 100 / 200 ms, mode 1 the follower, mode 5 curved).
                if (v.endFade < 0 && ((double) flrs::wholeFrames (v.position) > lastFrame || v.position < v.first))
                {
                    if (v.cutAtEnd)
                    {
                        ended = true;
                        break;
                    }
                    v.endFade = 0;
                    if (! v.stolen && declickMode.load (std::memory_order_relaxed) != 0)
                    {
                        startCut (v, false);
                        v.endByDeclicker = true;
                    }
                }
                float sl, sr, endGain = 1.0f;
                if (v.endFade >= 0)
                {
                    const auto& table = flvp::endTable();
                    if (! v.endByDeclicker)
                    {
                        if (v.endFade >= (int) table.size())
                        {
                            ended = true;
                            break;
                        }
                        endGain = table[(std::size_t) v.endFade++];
                    }
                    if (! v.endByDeclicker && ! v.reversed && v.position >= v.first && ! shifts[(std::size_t) (&v - voices.data())].on
                        && endReads.load (std::memory_order_relaxed))
                        readFrame<true> (v, l, r, lastFrame, false, sl, sr, v.rate * v.pitchMul * bendMul);
                    else
                        sl = v.holdL, sr = v.holdR;
                }
                else
                {
                    if (auto& ks = shifts[(std::size_t) (&v - voices.data())]; ks.on)
                        readShifted (v, ks, sl, sr);
                    else
                        readFrame (v, l, r, lastFrame, looping, sl, sr, v.rate * v.pitchMul * bendMul);
                    v.holdL = sl, v.holdR = sr;
                }
                clipAttack (v, sl, sr);
                cutFollow (v, sl, sr);
                auto gain = v.fade * v.zoneGain * outGain.load (std::memory_order_relaxed);
                if (v.fadeIn > 0.0f || v.fadeOut > 0.0f || v.reshapeLeft > 0)
                {
                    gain *= reshapedFade (v);
                    v.clipElapsed += 1.0f;
                    v.clipRemaining -= 1.0f;
                }
                if (v.envIndex >= 0)
                    clipEnvelopeSample (v, sl, sr, gain);
                flX[(std::size_t) (2 * m)] = sl;
                flX[(std::size_t) (2 * m + 1)] = sr;
                if (v.offFade >= 0)
                {
                    const auto& table = flvp::endTable();
                    if (v.offFade >= (int) table.size())
                    {
                        ended = true;
                        break;
                    }
                    endGain *= table[(std::size_t) v.offFade++];
                }
                flG[(std::size_t) m] = gain * endGain;
                v.position += shifts[(std::size_t) (&v - voices.data())].on ? v.rate * tempoC : v.rate * v.pitchMul * bendMul;
                ++v.age;
                if (v.glideLeft > 0)
                {
                    v.rate *= v.glideRatio;
                    --v.glideLeft;
                }
                if (v.stolen)
                    stepFade (v);
            }
            seg = m;

            // the channel filter (FLEngine FUN_00d247a0)
            const float* y = flX.data();
            if (pr.active && seg > 0)
            {
                if (pr.kind == 0)
                {
                    flvp::renderFast (pr.fst, pr.fq, flX.data(), flY.data(), seg, v.fcRun, v.fcSlope);
                    v.fcRun = v.fcRun + (float) seg * v.fcSlope;
                    y = flY.data();
                }
                else if (pr.kind >= 1 && pr.kind <= 4)
                {
                    flvp::renderBiquad (pr.st1, pr.b, flX.data(), flY.data(), seg);
                    if (pr.stage2 != 0)
                        flvp::renderBiquad (pr.st2, pr.b, flY.data(), flY.data(), seg);
                    y = flY.data();
                }
                else if (pr.kind == 6)
                {
                    flvp::renderSvf (pr.st1, pr.fc, pr.fq, flX.data(), flY.data(), seg);
                    if (pr.stage2 != 0)
                        flvp::renderSvf (pr.st2, pr.fc, pr.fq + (1.0f - pr.fq) * 0.25f, flY.data(), flY.data(), seg);
                    y = flY.data();
                }
            }

            for (int i = 0; i < seg; ++i)
            {
                const auto g = flG[(std::size_t) i];
                left[pos + i] += y[2 * i] * ((v.gL + (float) i * v.sL) * g);
                right[pos + i] += y[2 * i + 1] * ((v.gR + (float) i * v.sR) * g);
            }
            v.gL = v.gL + v.sL * (float) seg;
            v.gR = v.gR + v.sR * (float) seg;
            v.tickLeft -= seg;
            pos += seg;
            if (ended)
                v.active = false;
        }
    }

    // FL's sampler read (REA_rodada69 §1): the kernel's taps around the read position, frames outside the region
    // repeating its first/last frame, taps past the loop end wrapping to the loop start (and, once the voice has
    // looped, taps before the loop start wrapping to its end), a reversed voice reading the region backwards
    // (always inlined: revision 16's fourth call, the end tail's read, tipped GCC's choices in render(); with the held
    // end folded into pastEnd above, perfbench "stream" is +1.0 % instructions instead of +4.0 %, round 190yk)
    // (round 190yy: Tail = the end tail's read, the only call whose position may pass the last frame; the others test
    // that before they read, so their copy needs no clamp: perfbench "stream" -0.8 % instructions, the same samples)
    template <bool Tail = false>
    [[gnu::always_inline]] inline void readFrame (SamplerVoice& v, const float* l, const float* r, double lastFrame, bool looping, float& outL, float& outR, double speed) noexcept
    {
        v.kernel.setSpeed (speed);
        const auto half = v.kernel.halfWidth;
        const auto whole = flrs::wholeFrames (v.position);
        const auto frac = v.position - (double) whole;
        const auto first = (std::int64_t) v.first, last = (std::int64_t) lastFrame;
        const auto lo = whole - half + 1, hi = whole + half;
        const auto loopStart = (std::int64_t) v.loopStart, loopEnd = (std::int64_t) v.loopEnd;

        // at the original rate on a whole frame FL copies the sample instead of interpolating
        if (speed == 1.0 && frac == 0.0)
        {
            const auto at = Tail ? std::min (whole, last) : whole; // (past the end only from engine revision 16: the end fade reads on)
            const auto q = v.reversed ? first + last - at : at;
            outL = l[q];
            outR = r[q];
            return;
        }

        if (! v.reversed && lo >= first && hi <= last && ! (looping && hi >= loopEnd))
        {
            flrs::interpolate (v.kernel, l + lo, r + lo, frac, outL, outR);
            return;
        }

        for (std::int64_t t = 0; t < 2 * half; ++t)
        {
            auto q = lo + t;
            if (looping && loopEnd > loopStart)
            {
                while (q >= loopEnd)
                    q -= loopEnd - loopStart;
                if (v.loops > 0 && q < loopStart)
                    q += loopEnd - loopStart;
            }
            q = std::clamp (q, first, last);
            if (v.reversed)
                q = first + last - q;
            tapL[(std::size_t) t] = l[q];
            tapR[(std::size_t) t] = r[q];
        }
        flrs::interpolate (v.kernel, tapL.data(), tapR.data(), frac, outL, outR);
    }

    std::uint8_t transportNeeds() const noexcept override { return transportTempo | transportPosition; } // (round 190zj)
    bool idle() const noexcept override
    {
        return std::none_of (voices.begin(), voices.end(), [] (const auto& v) { return v.active; });
    }
    int voicesSounding() const noexcept override // (issue #496)
    {
        return (int) std::count_if (voices.begin(), voices.end(), [] (const auto& v) { return v.active; });
    }
    void moveClipKeys (const std::int32_t* to, int count) noexcept override // (issue #493)
    {
        auto gone = false;
        for (auto& v : voices)
            if (const auto o = v.key - audioClipKeyBase; v.active && o >= 0 && o < count && o < 1000000)
            {
                v.key = to[o] >= 0 ? audioClipKey ((std::size_t) to[o]) : clipfollow::goneKey (o);
                if (to[o] == clipfollow::elsewhere) // (as allNotesOff at a jump)
                    v.stolen = true;
                gone = gone || to[o] < 0;
            }
        if (gone) // (its clip's end: the clip's declick, as the end of a clip cut there)
            for (const auto& v : voices)
                if (v.active && ! v.stolen && v.key >= audioClipKeyBase + 1000000)
                    noteOff (v.key);
    }
    int clipKeySounding (int key) const noexcept override // (issue #493)
    {
        return std::any_of (voices.begin(), voices.end(), [key] (const auto& v) { return v.active && ! v.stolen && v.key == key; }) ? 1 : 0;
    }
    int soundingClipKeys (int* keys, int max) const noexcept override // (round 192e, #493)
    {
        int n = 0;
        for (const auto& v : voices)
            if (v.active && ! v.stolen && v.key >= audioClipKeyBase && v.key < audioClipKeyBase + 1000000)
            {
                if (n < max)
                    keys[n] = v.key;
                ++n;
            }
        return n;
    }
    void handOverClipKey (int fromKey, int toKey) noexcept override // (round 190yj: 190xx's seamless Slice)
    {
        for (auto& v : voices)
            if (v.active && ! v.stolen && v.key == fromKey)
                v.key = toKey;
    }
    // the clip fade's gain of voice `v` at its position (1 without fades), on its way from reshapeFrom while reshapeLeft lasts
    static float reshapedFade (SamplerVoice& v) noexcept
    {
        auto fade = v.fadeIn > 0.0f || v.fadeOut > 0.0f
                        ? clipFadeGainOf (v.clipElapsed, v.clipRemaining, v.fadeIn, v.fadeOut, v.fadeShape, v.fadeInTension, v.fadeOutTension)
                        : 1.0f;
        if (v.reshapeLeft > 0) [[unlikely]]
        {
            const auto t = 1.0f - (float) v.reshapeLeft / (float) std::max (1, v.reshapeFrames);
            fade = v.reshapeFrom + (fade - v.reshapeFrom) * t;
            --v.reshapeLeft;
        }
        return fade;
    }
    void reshapeClipKey (int key, float elapsed, float remaining, float in, float out, std::uint16_t shape, float inTension,
                         float outTension) noexcept override // (round 192e, #493: as a note-on sets them, startClipEdges' end)
    {
        const auto mode = std::clamp (declickMode.load (std::memory_order_relaxed), 0, 5);
        for (auto& v : voices)
            if (v.active && ! v.stolen && v.key == key)
            {
                // (the gain the piece's edges give here; the clip's own may differ, inside its fade: the voice goes there over
                // 5 ms instead of at once, a step in its level, 192d)
                const auto was = v.fadeIn > 0.0f || v.fadeOut > 0.0f
                                     ? clipFadeGainOf (v.clipElapsed, v.clipRemaining, v.fadeIn, v.fadeOut, v.fadeShape, v.fadeInTension, v.fadeOutTension)
                                     : 1.0f;
                v.clipElapsed = elapsed;
                v.clipRemaining = remaining;
                v.fadeIn = in;
                v.fadeOut = out;
                v.fadeShape = (std::uint8_t) (shape & (3 | 8 | 16));
                v.fadeInTension = inTension;
                v.fadeOutTension = outTension;
                if (clipMode)
                    v.clipEndHard = (shape & (64 | 256)) != 0 || out > 0.0f || mode < 2;
                const auto is = in > 0.0f || out > 0.0f
                                    ? clipFadeGainOf (v.clipElapsed, v.clipRemaining, v.fadeIn, v.fadeOut, v.fadeShape, v.fadeInTension, v.fadeOutTension)
                                    : 1.0f;
                if (std::abs (is - was) > 1.0e-3f)
                {
                    v.reshapeFrom = was;
                    v.reshapeFrames = v.reshapeLeft = std::max (1, (int) std::lround (0.005 * sampleRate));
                }
            }
    }

public:
    float playPosition() const noexcept override { return shownPosition.load (std::memory_order_relaxed); }

private:
    void publishPosition() noexcept
    {
        auto at = -1.0f;
        if (newestVoice >= 0 && newestVoice < (int) voices.size())
        {
            const auto& v = voices[(std::size_t) newestVoice];
            if (v.active && ! v.stolen && v.regionLast > v.regionFirst)
                at = (float) std::clamp ((v.position - v.regionFirst) / (v.regionLast - v.regionFirst), 0.0, 1.0);
        }
        shownPosition.store (at, std::memory_order_relaxed);
    }

    std::shared_ptr<const SampleData> sample;
    VoiceShaper* shaper = nullptr; // (FPC's layers, round 190z)
    bool clipMode = false;
    double sampleRate = 44100.0;
    float fadeStep = 0.01f;
    std::array<SamplerVoice, 16> voices {};
    int newestVoice = -1;                     // the voice the last note started (audio thread)
    std::atomic<float> shownPosition { -1.0f }; // playPosition()
    std::array<KeyShift, 16> shifts {};
    std::array<std::unique_ptr<VoicePitchShifter>, keyShiftVoices> shifterPool;
    std::array<int, keyShiftVoices> shifterUser {}; // the voice using each shifter (-1 = none)
    std::shared_ptr<ShifterStock> shifterStock; // round 190gn: the rack's (null: all 8 made up front)
    int shifterKind = 0;                         // ShifterStock::kindOf the method the shifters were made for
    int shiftersNow = keyShiftVoices;            // made by prepareKeyShift (useShifterStock)
    std::atomic<int> heldShifters { 0 };         // shifterPool's filled slots (any thread may read it)
    std::vector<float> primeL, primeR;
    bool wideClipShift = false; // round gaps190kf: the note starting now is a clip transposed beyond ±24 st
    std::atomic<bool> keyShift { false };
    std::atomic<int> keyShiftMethod { 0 };
    double lastFactor = 1.0; // the last shifted note's transposition (where its portamento starts)
    // issue #187 (round 190ik): the playing tempo over the song's (1 unless the sample is warped), whether it can move
    double tempoC = 1.0;
    bool tempoHooked = false; // (rollup 0.1.30: the renderer calls setTempoRatio, issue #187's tempo following)
    bool tempoMoves = false;
    std::atomic<bool> warpedTempo { false };
    double bendMul = 1.0;    // the pitch wheel (pitchBend), audio thread
    int quality = flrs::liveQuality;        // FL's interpolation index (prepare)
    bool preparedOffline = false;           // prepare() ran for an export: `quality` stays the export's
    std::array<float, 1024> tapL {}, tapR {}; // kernel taps gathered near the region edges and loops
    static constexpr int flBlock = 512;       // FL voices: longest segment rendered at once
    std::array<float, 2 * flBlock> flX {}, flY {};
    std::array<float, flBlock> flG {};
    std::atomic<float> pitch { 0.0f }, attack { 0.0f }, decay { 0.0f }, sustain { 1.0f }, release { 0.0f }, stretchBeats { 0.0f };
    float liveRest = std::numeric_limits<float>::quiet_NaN(); // fine tune + main pitch this block (round 167a), audio thread
    float liveKnob = std::numeric_limits<float>::quiet_NaN(); // the PITCH knob this block, cents (issue #547)
    std::atomic<double> bpm { 120.0 };
    std::atomic<float> regionStart { 0.0f }, regionEnd { 1.0f }, startOffset { 0.0f };
    std::atomic<float> cutoff { 20000.0f }, resonance { 0.0f };
    // automated knobs (issue #12): which hold an automation's value, and the song values configure last saw (UI thread)
    std::array<std::atomic<bool>, samplerparam::count> automatedKnob {};
    std::array<float, samplerparam::count> configuredKnobs { [] {
        std::array<float, samplerparam::count> a {};
        a.fill (std::numeric_limits<float>::quiet_NaN());
        return a;
    }() };

    void storeKnob (int k, float natural) noexcept
    {
        switch (k)
        {
            case samplerparam::attack: attack.store (std::clamp (natural, 0.0f, 2.0f)); break;
            case samplerparam::decay: decay.store (std::clamp (natural, 0.0f, 10.0f)); break;
            case samplerparam::sustain: sustain.store (std::clamp (natural, 0.0f, 1.0f)); break;
            case samplerparam::release: release.store (std::clamp (natural, 0.0f, 4.0f)); break;
            case samplerparam::cutoff: cutoff.store (std::clamp (natural, 20.0f, 20000.0f)); break;
            case samplerparam::resonance: resonance.store (std::clamp (natural, 0.0f, 1.0f)); break;
            case samplerparam::start: regionStart.store (std::clamp (natural, 0.0f, 1.0f)); break;
            case samplerparam::end: regionEnd.store (std::clamp (natural, 0.0f, 1.0f)); break;
            default: break;
        }
    }

    // Issue #502 (round 190yt): the Levels adjustment's Mod X / Y offsets on the knobs (revision 17 on; else 0 and off)
    std::atomic<bool> modOffsetsOnKnobs { false };
    std::atomic<float> modOffsetX { 0.0f }, modOffsetY { 0.0f };
    std::atomic<float> cutoffBase { 20000.0f }, resonanceBase { 0.0f }; // the knobs without the offsets (song or clip)

    // FL's voice: its Mod X / Y with the offsets, as addLevelOffsets adds them to the other FL engines' (audio thread)
    void applyFlModOffsets() noexcept
    {
        if (! modulation.flNative || ! modOffsetsOnKnobs.load (std::memory_order_relaxed))
            return;
        const auto add = [] (std::int32_t knob, float offset) {
            return offset == 0.0f ? knob : std::clamp (knob + (std::int32_t) std::lround (offset * 256.0f), 0, 256);
        };
        modulation.fl.modX = add (modulation.knobModX, modOffsetX.load (std::memory_order_relaxed));
        modulation.fl.modY = add (modulation.knobModY, modOffsetY.load (std::memory_order_relaxed));
    }

public:
    // an automation clip on one of the Sampler's knobs (samplerparam, issue #12). Audio thread.
    void setParameter (int index, float value) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        if (index < 0 || index >= samplerparam::count)
            return;
        automatedKnob[(std::size_t) index].store (true, std::memory_order_relaxed);
        const auto natural = samplerparam::toNatural (index, value);
        if (modOffsetsOnKnobs.load (std::memory_order_relaxed) && (index == samplerparam::cutoff || index == samplerparam::resonance))
        {
            // (revision 17: FL's knob + offset; the clip moves the knob, the offset stays added)
            if (index == samplerparam::cutoff)
            {
                cutoffBase.store (std::clamp (natural, 20.0f, 20000.0f), std::memory_order_relaxed);
                storeKnob (index, adjustedCutoff (std::clamp (natural, 20.0f, 20000.0f), modOffsetX.load (std::memory_order_relaxed)));
            }
            else
            {
                resonanceBase.store (std::clamp (natural, 0.0f, 1.0f), std::memory_order_relaxed);
                storeKnob (index, adjustedResonance (std::clamp (natural, 0.0f, 1.0f), modOffsetY.load (std::memory_order_relaxed)));
            }
            return;
        }
        storeKnob (index, natural);
    }

    // Issue #502 (round 190yt): a clip on the Levels adjustment's Mod X / Y offsets (revision 17 on). Audio thread.
    void setLevelModOffsets (float x, float y) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        if (! modOffsetsOnKnobs.load (std::memory_order_relaxed) || ! std::isfinite (x) || ! std::isfinite (y))
            return;
        x = std::clamp (x, -1.0f, 1.0f);
        y = std::clamp (y, -1.0f, 1.0f);
        if (x == modOffsetX.load (std::memory_order_relaxed) && y == modOffsetY.load (std::memory_order_relaxed))
            return;
        modOffsetX.store (x, std::memory_order_relaxed);
        modOffsetY.store (y, std::memory_order_relaxed);
        storeKnob (samplerparam::cutoff, adjustedCutoff (cutoffBase.load (std::memory_order_relaxed), x));
        storeKnob (samplerparam::resonance, adjustedResonance (resonanceBase.load (std::memory_order_relaxed), y));
        applyFlModOffsets();
    }

private:
    std::atomic<bool> porta { false };
    std::atomic<float> outGain { 1.0f }; // SamplerSettings::gainDb as a factor
    std::atomic<float> portaBeats { 0.125f };
    std::vector<LoadedZone> zones; // multi-sample (fixed after creation)
    double songTicks = 0.0;         // song position in the block (global LFO)
    double liveBpm = 0.0;           // round 190hq: the tempo now (setSongTempo; audio thread)

public:
    // round 190hq: the tempo of the block about to render (the renderer, while the tempo can move); 0 = the project's
    void setSongTempo (double songBpm) noexcept override { const auto math = mathScope(); liveBpm = songBpm; }
    void setSongPosition (double ticks) noexcept override
    {
        const auto math = mathScope(); // round 190zq-A2
        songTicks = ticks;
        // the song's sample position (FL's ticks fall at round(k · samples per tick) from the song start)
        const auto tps = (double) ppq * bpm.load() / (60.0 * sampleRate);
        songSample = tps > 0.0 ? std::nearbyint (ticks / tps) : 0.0;
    }

private:
    double songSample = 0.0;        // sample position of the next render call in the song
    int lastZone = -1;              // the zone the last note chose (overlapping layers cycle from it)
    double lastRate = 0.0; // read speed of the last note (where porta starts from)
    std::atomic<int> filterType { 0 };
    float filterCutoff = -1.0f, filterResonance = -1.0f; // values the coefficients were computed with
    SvfCoefficients sharedFilter;
    struct Modulation
    {
        std::array<ModEnvelope, 2> envelopes {};
        std::array<ChannelLfo, lfoTargets> lfo {};
        bool flVolume = false;     // FL's volume articulator replaces the ADSR
        flvp::Rec volume {};       // its settings (FLEngine FUN_009ce9e0 = the plugins' FUN_0071ff00, REA_rodada69 §3)
        double ticksPerSecond = 0; // FL steps it once per sequencer tick
        bool flNative = false;     // FL's whole sampler voice (SamplerSettings::flChannel)
        bool lynxLevels = false;   // round 191v: with LYNX's note and channel levels (SamplerSettings::flVoiceLynxLevels)
        flvp::Settings fl {};
        std::int32_t knobModX = 256, knobModY = 0; // (issue #502: fl's Mod X / Y knobs before the Levels offsets)
    };
    SettingsMailbox<Modulation> envelopeMailbox;
    Modulation modulation;
    std::array<LfoCoefficients, lfoTargets> lfos {};
    bool anyLfo = false;

    void updateModulation() noexcept
    {
        anyLfo = false;
        if (modulation.flNative)
            modulation.fl.setRate (sampleRate); // FLEngine FUN_006a0230: ratio 44100/fs, ramp limit ratio·0.001
        applyFlModOffsets(); // (issue #502, revision 17 on)

        for (std::size_t e = 0; e < 2; ++e)
            modEnv[e] = ModCoefficients::make (modulation.envelopes[e], sampleRate);

        for (std::size_t i = 0; i < lfoTargets; ++i)
        {
            lfos[i] = LfoCoefficients::make (modulation.lfo[i], sampleRate, bpm.load());
            anyLfo = anyLfo || lfos[i].active;
        }
    }
    std::array<ModCoefficients, 2> modEnv {};
    std::array<float, 4> nextClip {}; // fades for the next noteOn (only the audio thread touches it)
    float nextClipPitch = 0.0f;       // the next clip's own pitch (semitones, audio thread)
    float nextClipStretch = 1.0f;     // the next clip's own stretch (round 167l, audio thread)
    bool clipShift = false;           // pitch shifters for the clips' own pitch (set before prepareKeyShift)
    std::uint16_t nextClipShape = 0;
    std::array<float, 2> nextClipTension {};
    std::int32_t nextClipEnvelope = -1; // round 190gi: the next clip's envelope (audio thread)
    double nextClipEnvTick = 0.0;
    const std::vector<ClipEnvelope>* clipEnvelopes = nullptr; // the block's table (null: the song has none)
    double clipEnvTps = 0.0;

    struct SliceTable
    {
        std::array<float, 128> starts {};
        int count = 0;
        int firstKey = 60;   // Fruity Slicer: the key of slice 1
        std::array<std::int16_t, 125> keys {}; // Fruity Slicer: FL's key table, key → slice (−1 none), when `keyed`
        bool keyed = false;
        bool toEnd = false;  // Fruity Slicer's "play to end"
        bool cutAtEnd = false; // Fruity Slicer: the voice stops dead at the slice's end
    };
    SettingsMailbox<SliceTable> sliceMailbox;
    SliceTable slices; // audio thread's copy
    float nextPan = 0.0f, nextCents = 0.0f;
    float nextModX = 0.5f, nextModY = 0.5f; // the next note's Mod X / Y (issue #63)
    float nextGain = 1.0f; // the next note's volume factor (setNextNoteGain)
    bool nextPorta = false;
    std::atomic<bool> reverse { false }, cutSelf { false };
    std::atomic<bool> useLoops { true }, fastDeclick { false }, panTriangular { false };
    // FL Studio Mobile's pad (SamplerSettings::flmPad, core/FlmPad.h)
    std::atomic<bool> padOn { false }, padHold { false };
    std::atomic<float> padAttack { 0.0f }, padDecay { 1.0f }, padSustain { 1.0f }, padRelease { 1.0f }, padLength { 0.0f }, padStart { 0.5f };
    std::atomic<bool> flVelocityLaw { false }; // SamplerSettings::flVelocityLaw
    std::atomic<float> liveVelVol { -1.0f };   // SamplerSettings::liveVelVol (round 190xx)
    // Live Simpler's Vel > Vol law: (1 − a + a · velocity)^1.27
    float liveVelocityLevel (float velocity) const noexcept
    {
        const auto a = std::clamp (liveVelVol.load (std::memory_order_relaxed), 0.0f, 1.0f);
        return std::pow (1.0f - a + a * std::clamp (velocity, 0.0f, 1.0f), 1.27f);
    }
    std::atomic<bool> clipNoteLegacy { false }; // SamplerSettings::clipNoteLegacy (round 190lq)
    // Round 190yk (ChannelDef::engineRev 16 on, E-resampling): past the sample's end the voice keeps reading — the
    // interpolator's taps past the last frame are that frame, as before the end — while FL's end table fades it out,
    // as FL's render does (before: the last frame read was held, so a transposed voice faded from where the kernel
    // stood instead of settling on the sample's last value)
    std::atomic<bool> endReads { false };
    std::atomic<int> declickMode { 0 };
};
} // namespace

std::unique_ptr<Instrument> makeZonedSampler (std::vector<LoadedZone> zones)
{
    auto sampler = std::make_unique<SamplerInstrument> (nullptr, false);
    sampler->setZones (std::move (zones));
    return sampler;
}

namespace
{
// FL's Envelope Controller (REA_rodada15 §10, REA_rodada162e-envelope.md): no audio; each articulator follows the last note in
// its key range (envelope, LFO and maps restart); with no note the output holds its last value, or with the
// controller's continuous flag follows base and the Mod X / Y maps.
class ControllerInstrument final : public Instrument
{
public:
    void prepare (double sr) noexcept override { sampleRate = sr; }

    void configure (const ChannelDef& channel, double bpm) noexcept override
    {
        Data data {};
        if (auto keyboard = parseKeyboardController (channel.controllerState))
        {
            data.keyboard = true;
            data.keys = *keyboard;
            data.keyboardSmoothing = channel.engineRev >= 28; // (round 191g-C)
            keyboardFromZero.store (data.keyboardSmoothing, std::memory_order_relaxed);
        }
        else if (auto parsed = parseEnvelopeController (channel.controllerState))
        {
            data.articulators = *parsed;
            const auto beat = 60.0 / std::max (1.0, bpm);
            data.beat = beat;
            for (std::size_t k = 0; k < data.articulators.size(); ++k)
            {
                auto& a = data.articulators[k];
                a = controllerWithKnobs (a);
                if (a.tempo)
                {
                    for (int i = 0; i < a.count; ++i)
                        a.time[(std::size_t) i] = (float) (a.time[(std::size_t) i] * beat);
                    a.tempo = false;
                }
                // LFO: cycles per second; its amplitude curve in seconds
                data.lfoRate[k] = controllerLfoRate (a) / (a.lfoTempo ? beat : 1.0);
                if (a.lfoTempo)
                    for (int i = 0; i < a.lfoAmp.count; ++i)
                        a.lfoAmp.time[(std::size_t) i] = (float) (a.lfoAmp.time[(std::size_t) i] * beat);
            }
        }
        // (set here, not through the mailbox: the rack reads it before the first block renders)
        sendsOnNotes.store (channel.engineRev >= 6 && ! data.keyboard && ! data.articulators.continuous, std::memory_order_relaxed);
        mailbox.write (data);
    }

    void setNextNoteModulation (float modX, float modY) noexcept override
    {
        nextModX = modX;
        nextModY = modY;
    }

    // automation / links of the global Mod X / Mod Y (FL's parameters 88 / 89, round 164f): they hold until the knob
    // is moved in the editor
    void setParameter (int index, float value) noexcept override
    {
        if (index == envelopeControllerModXParam)
            autoModX = std::clamp (value, 0.0f, 1.0f);
        else if (index == envelopeControllerModYParam)
            autoModY = std::clamp (value, 0.0f, 1.0f);
    }

    std::uint8_t transportNeeds() const noexcept override { return transportPosition; } // (round 190zj: only setSongPosition)
    void setSongPosition (double ticks) noexcept override { songTicks = ticks; }

    void noteOn (int key, float velocity) noexcept override
    {
        mailbox.read (data);
        lastKey.store ((float) key, std::memory_order_relaxed);
        lastVelocity.store (velocity, std::memory_order_relaxed);
        if (data.keyboard) // Keyboard Controller: output 0 is the key's value
        {
            heldKey = key;
            if (key >= 0 && key < (int) data.keys.keys.size())
                setKeyboardValue (data.keys.keys[(std::size_t) key]);
            return;
        }
        ControllerNote note;
        note.key = (float) key;
        note.velocity = velocity;
        note.modX = nextModX;
        note.modY = nextModY;
        // one random value per note (FL draws it at the trigger)
        randomState = randomState * 1664525u + 1013904223u;
        note.random = (float) ((randomState >> 8) * (1.0 / 16777216.0));
        nextModX = nextModY = 0.5f;
        for (std::size_t k = 0; k < voices.size(); ++k)
        {
            const auto& a = data.articulators[k];
            if (key >= a.lowKey && key <= a.highKey)
            {
                auto& v = voices[k];
                v = { true, key, 0.0, -1.0, note, 0.0 };
                v.lfoPhase = a.lfoGlobal ? globalPhase (k) : controllerLfoStartPhase (a);
                v.used = true;
            }
        }
    }

    void noteOff (int key) noexcept override
    {
        if (data.keyboard)
        {
            if (key == heldKey && data.keys.autoRelease)
                setKeyboardValue (data.keys.noteOffValue);
            return;
        }
        for (auto& v : voices)
            if (v.active && v.key == key && v.sinceRelease < 0.0)
                v.sinceRelease = 0.0;
    }

    void allNotesOff() noexcept override
    {
        for (auto& v : voices)
            if (v.active && v.sinceRelease < 0.0)
                v.sinceRelease = 0.0;
    }

    void render (float*, float*, int n, float, float) noexcept override
    {
        const auto changed = mailbox.read (data);
        if (data.keyboard)
        {
            // Round 191g-C (ChannelDef::engineRev 28, FL 2026's renders): the output starts at 0 (FL's render: the target
            // silent before the first note) and glides to each new value with the attack / release smoothing
            if (data.keyboardSmoothing)
            {
                if (! keyStarted.load (std::memory_order_relaxed))
                    values[0] = 0.0f;
                else if (values[0] != keyTarget)
                {
                    const auto tau = keyboardSmoothingSeconds (keyTarget > values[0] ? data.keys.attack : data.keys.release);
                    const auto step = tau <= 0.0 ? 1.0 : 1.0 - std::exp (-(double) n / (tau * sampleRate));
                    values[0] += (float) ((keyTarget - values[0]) * step);
                    if (std::abs (keyTarget - values[0]) < 1.0e-6f)
                        values[0] = keyTarget;
                }
            }
            return;
        }
        // the editor moved Mod X / Y: that value wins over the last automation value
        if (data.articulators.modX != seenModX)
        {
            seenModX = data.articulators.modX;
            autoModX = std::numeric_limits<float>::quiet_NaN();
        }
        if (data.articulators.modY != seenModY)
        {
            seenModY = data.articulators.modY;
            autoModY = std::numeric_limits<float>::quiet_NaN();
        }
        const auto modX = std::isnan (autoModX) ? data.articulators.modX : autoModX;
        const auto modY = std::isnan (autoModY) ? data.articulators.modY : autoModY;
        if (changed)
            for (std::size_t k = 0; k < values.size(); ++k)
                if (! voices[k].active && (! voices[k].used || data.articulators.continuous))
                    values[k] = data.articulators.continuous ? controllerRestingValue (data.articulators[k], modX, modY) : data.articulators[k].base;
        const auto seconds = n / sampleRate;
        for (std::size_t k = 0; k < voices.size(); ++k)
        {
            auto& v = voices[k];
            const auto& a = data.articulators[k];
            if (! v.active)
            {
                if (data.articulators.continuous)
                    values[k] = controllerRestingValue (a, modX, modY);
                continue;
            }
            v.sinceOn += seconds;
            if (v.sinceRelease >= 0.0)
                v.sinceRelease += seconds;
            v.lfoPhase = a.lfoGlobal ? globalPhase (k) : v.lfoPhase + data.lfoRate[k] * seconds;
            if (v.lfoPhase > 1.0e6)
                v.lfoPhase -= std::floor (v.lfoPhase);
            values[k] = controllerValue (a, v.sinceOn, v.sinceRelease, v.lfoPhase, v.note, modX, modY);
            if (controllerVoiceFinished (a, v.sinceOn, v.sinceRelease))
                v.active = false; // the output holds its last value
        }
    }

    // outputs 0 … 7 drive the links; 8 and 9 are the last key (0 … 127) and velocity (0 … 1) received, -1 before the
    // first note, for the editor's Keyboard / Velocity mapping line (round 190ih, FL's manual)
    float controlOutput (int output) const noexcept override
    {
        if (output == lastKeyOutput)
            return lastKey.load (std::memory_order_relaxed);
        if (output == lastVelocityOutput)
            return lastVelocity.load (std::memory_order_relaxed);
        // (round 191g-C, revision 28: a Keyboard Controller sends 0 until its first note, also before its first block)
        if (output == 0 && keyboardFromZero.load (std::memory_order_relaxed) && ! keyStarted.load (std::memory_order_relaxed))
            return 0.0f;
        return output >= 0 && output < (int) values.size() ? values[(std::size_t) output] : 0.0f;
    }
    static constexpr int lastKeyOutput = 8, lastVelocityOutput = 9;
    // round 190qz (ChannelDef::engineRev 6 on): an Envelope Controller's output sends nothing before a note has reached it
    // (FL's tick sends a value only when it changes and keeps none without a voice: its links' targets keep their own
    // values; FL renders of Asher Postman's "Basic Sidechain" → Love Philter, the intro and the solo with the controller
    // off). Continuous output sends from the start. Below revision 6 the base was sent from the start, as before.
    bool controlSent (int output) const noexcept override
    {
        return ! sendsOnNotes.load (std::memory_order_relaxed) || output < 0 || output >= (int) voices.size()
               || voices[(std::size_t) output].used;
    }

private:
    std::atomic<float> lastKey { -1.0f }, lastVelocity { -1.0f };
    std::atomic<bool> sendsOnNotes { false };
    struct Data
    {
        EnvelopeControllerData articulators {};
        std::array<double, 8> lfoRate {};
        double beat = 0.5;
        bool keyboard = false;
        KeyboardControllerData keys {};
        bool keyboardSmoothing = false; // revision 28 (round 191g-C)
    };
    // a "global" LFO follows the song position instead of restarting on each note
    double globalPhase (std::size_t k) const noexcept
    {
        const auto& a = data.articulators[k];
        const auto seconds = songTicks / ppq * data.beat;
        return controllerLfoStartPhase (a) + data.lfoRate[k] * seconds;
    }

    int heldKey = -1;
    // Keyboard Controller (round 191g-C, revision 28): the value the output glides to, and whether a note set one yet
    float keyTarget = 0.0f;
    std::atomic<bool> keyStarted { false }, keyboardFromZero { false };
    void setKeyboardValue (float v) noexcept
    {
        if (! data.keyboardSmoothing)
        {
            values[0] = v;
            return;
        }
        keyTarget = v;
        if (! keyStarted.load (std::memory_order_relaxed))
            values[0] = 0.0f;
        keyStarted.store (true, std::memory_order_relaxed);
        if (keyboardSmoothingSeconds (v > values[0] ? data.keys.attack : data.keys.release) <= 0.0)
            values[0] = v;
    }
    struct Voice
    {
        bool active = false;
        int key = 0;
        double sinceOn = 0.0, sinceRelease = -1.0;
        ControllerNote note {};
        double lfoPhase = 0.0;
        bool used = false; // played once: a finished voice holds its last value
    };

    SettingsMailbox<Data> mailbox;
    Data data {};
    std::array<Voice, 8> voices {};
    std::array<float, 8> values { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    double sampleRate = 44100.0, songTicks = 0.0;
    float nextModX = 0.5f, nextModY = 0.5f;
    float autoModX = std::numeric_limits<float>::quiet_NaN(), autoModY = std::numeric_limits<float>::quiet_NaN();
    float seenModX = -1.0f, seenModY = -1.0f;
    std::uint32_t randomState = 0x2545F491u;
};
} // namespace

namespace
{
std::atomic<bool> offlineRenderingFlag { false };
}

void setSynthVoiceLanes (bool on) noexcept { synthLanesFlag.store (on, std::memory_order_relaxed); }
bool synthVoiceLanes() noexcept { return synthLanesFlag.load (std::memory_order_relaxed); }
void setOfflineRendering (bool on) noexcept { offlineRenderingFlag.store (on); }
bool offlineRendering() noexcept { return offlineRenderingFlag.load(); }
namespace
{
std::atomic<bool> renderInProgressFlag { false };
}

void setRenderInProgress (bool on) noexcept { renderInProgressFlag.store (on); }
bool renderInProgress() noexcept { return renderInProgressFlag.load(); }
namespace
{
std::atomic<bool> hqAllFlag { false };
}
void setHqForAllPlugins (bool on) noexcept { hqAllFlag.store (on); }
bool hqForAllPlugins() noexcept { return hqAllFlag.load (std::memory_order_relaxed); }

namespace
{
std::atomic<bool> sampleAccurateFlag { true };
}
void setSampleAccurateAutomation (bool on) noexcept { sampleAccurateFlag.store (on); }
bool sampleAccurateAutomation() noexcept { return sampleAccurateFlag.load (std::memory_order_relaxed); }

namespace
{
thread_local HostTimeline* threadTimeline = nullptr; // (round 190gq)
}

HostTimeline& hostTimeline() noexcept
{
    static HostTimeline timeline;
    return threadTimeline != nullptr ? *threadTimeline : timeline;
}

HostTimeline* swapThreadHostTimeline (HostTimeline* timeline) noexcept
{
    return std::exchange (threadTimeline, timeline);
}

namespace
{
thread_local int hostBlockOffsetValue = 0;
}
void setHostBlockOffset (int samples) noexcept { hostBlockOffsetValue = samples; }
int hostBlockOffset() noexcept { return hostBlockOffsetValue; }

namespace
{
thread_local int hostLatencyShiftValue = 0; // (issue #356, round 190te)
}
void setHostLatencyShift (int samples) noexcept { hostLatencyShiftValue = samples; }
int hostLatencyShift() noexcept { return hostLatencyShiftValue; }
double hostPlayHeadTick() noexcept
{
    const auto late = hostLatencyShiftValue;
    return late > 0 ? hostTimeline().tickLate (hostBlockOffsetValue, late) : hostTimeline().tickAt (hostBlockOffsetValue);
}

namespace
{
// FL's MIDI Out: makes no sound itself (its notes are routed to the plugins on its port by the renderer)
class MidiOutInstrument final : public Instrument
{
public:
    void prepare (double) noexcept override {}
    void noteOn (int, float) noexcept override {}
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    void render (float*, float*, int, float, float) noexcept override {}
    std::uint8_t transportNeeds() const noexcept override { return transportNone; } // (round 190zj: reads no transport call)
    bool idle() const noexcept override { return true; }
};

// A VFX note processor in the Channel Rack or a Patcher (round 164b): no sound; the renderer / the graph run its
// processor on the notes and send what it plays to the instruments on its outputs.
class VfxInstrument final : public Instrument
{
public:
    void prepare (double sampleRate) noexcept override
    {
        rate = sampleRate;
        if (processor != nullptr)
            processor->prepare (sampleRate);
    }
    void noteOn (int, float) noexcept override {}
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    void render (float*, float*, int, float, float) noexcept override {}
    std::uint8_t transportNeeds() const noexcept override { return transportNone; } // (round 190zj: reads no transport call)
    bool idle() const noexcept override { return true; }
    vfx::Processor* noteProcessor() noexcept override { return processor.get(); }
    // an automation / a Patcher control cable on one of its parameters, an incoming program change (round 165c)
    void setParameter (int index, float value) noexcept override
    {
        if (processor != nullptr)
            processor->setParameter (index, value);
    }
    void midiMessage (const std::uint8_t* bytes, int size) noexcept override
    {
        if (processor != nullptr && bytes != nullptr && size >= 2 && (bytes[0] & 0xF0) == 0xC0)
            processor->programChange (bytes[1] & 127);
    }
    // (UI thread: the first call builds the processor before the instrument reaches the audio thread; later ones only
    // hand the new settings over)
    void configure (const ChannelDef& channel, double) noexcept override
    {
        const auto state = vfx::readState (channel.pluginState);
        if (! state)
            return;
        if (processor == nullptr || processor->kind() != state->kind)
        {
            if (processor == nullptr)
            {
                processor = vfx::makeProcessor (state->kind, state->fl);
                processor->prepare (rate);
                processor->setTag (state->tag);
                lastState = state->fl;
            }
            return;
        }
        processor->setTag (state->tag);
        if (state->fl != lastState)
            processor->configure (state->fl);
        lastState = state->fl;
    }
    // a VFX Script's output controllers (round 165d; its controls come in through setParameter above)
    float controlOutput (int output) const noexcept override { return processor != nullptr ? processor->controlOutput (output) : 0.0f; }

private:
    std::unique_ptr<vfx::Processor> processor;
    std::vector<std::uint8_t> lastState;
    double rate = 44100.0;
};
} // namespace

float samplerGain (float db) noexcept
{
    if (! std::isfinite (db) || db == 0.0f)
        return 1.0f;
    return (float) std::pow (10.0, (double) std::clamp (db, -24.0f, 24.0f) / 20.0);
}

std::unique_ptr<Instrument> makeInstrument (InstrumentKind kind, std::shared_ptr<const SampleData> sample)
{
    if (kind == InstrumentKind::controller)
        return std::make_unique<ControllerInstrument>();
    if (kind == InstrumentKind::midiOut) // its knobs, patch and bank as MIDI messages (round 167i)
        return midiout::makeInstrument();
    if (kind == InstrumentKind::layer) // (a Layer's notes go to its children)
        return std::make_unique<MidiOutInstrument>();
    if (kind == InstrumentKind::dashboard) // its controls' values as control outputs (round 164)
        return surface::makeDashboard();
    if (kind == InstrumentKind::voltage) // its notes as control voltages (round 164)
        return voltage::makeInstrument();
    if (kind == InstrumentKind::vfx)
        return std::make_unique<VfxInstrument>();
    if (kind == InstrumentKind::videoplayer) // the video's sound, in sync with the song (round 165g)
        return video::makeInstrument();

    if (kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip)
        return std::make_unique<SamplerInstrument> (std::move (sample), kind == InstrumentKind::audioClip);

    if (kind == InstrumentKind::synth)
        return std::make_unique<SynthInstrument>();

    if (kind == InstrumentKind::sakura)
        return makeSakuraInstrument();

    if (kind == InstrumentKind::drumpad)
        return makeDrumpadInstrument();

    if (kind == InstrumentKind::boobass)
        return makeBooBassInstrument();

    if (kind == InstrumentKind::drumsynth)
        return makeDrumSynthInstrument();

    if (kind == InstrumentKind::harmless)
        return makeHarmlessInstrument();
    if (kind == InstrumentKind::sytrus)
        return makeSytrusInstrument();

    if (kind == InstrumentKind::harmor)
        return makeHarmorInstrument();

    if (kind == InstrumentKind::gms)
        return makeGmsInstrument();

    if (kind == InstrumentKind::morphine)
        return makeMorphineInstrument();
    if (kind == InstrumentKind::ogun)
        return makeOgunInstrument();
    if (kind == InstrumentKind::minisynth)
        return makeMiniSynthInstrument();
    if (kind == InstrumentKind::dx10)
        return makeDx10Instrument();
    if (kind == InstrumentKind::kepler || kind == InstrumentKind::keplerExo)
        return makeKeplerInstrument();
    if (kind == InstrumentKind::poizone)
        return makePoiZoneInstrument();
    if (kind == InstrumentKind::fruitkick)
        return makeFruitKickInstrument();
    if (kind == InstrumentKind::bassdrum)
        return makeBassDrumInstrument();
    if (kind == InstrumentKind::toxic)
        return makeToxicInstrument();
    if (kind == InstrumentKind::threeosc)
        return makeThreeOscInstrument (&offlineRendering);
    if (kind == InstrumentKind::autogun)
        return makeAutogunInstrument();
    if (kind == InstrumentKind::transistorbass)
        return makeTransistorBassInstrument();
    if (kind == InstrumentKind::simsynth)
        return makeSimSynthInstrument();
    if (kind == InstrumentKind::wasp)
        return makeWaspInstrument(); // makes no sound and keeps its state
    if (kind == InstrumentKind::fruitydance)
        return dance::makeInstrument(); // silent: its notes pick the dancer's moves (round 165e)
    if (kind == InstrumentKind::plucked)
        return makePluckedInstrument();
    if (kind == InstrumentKind::beepmap)
        return makeBeepMapInstrument();
    if (kind == InstrumentKind::sawer)
        return makeSawerInstrument();
    if (kind == InstrumentKind::granulizer)
        return makeGranulizerInstrument (std::move (sample));
    if (kind == InstrumentKind::wavetraveller)
        return makeWaveTravellerInstrument (std::move (sample));
    if (kind == InstrumentKind::fruityslicer) // the sampler's voices on the slices (the rack prepares the sample)
    {
        auto slicer = std::make_unique<SamplerInstrument> (std::move (sample), false);
        slicer->slicer = true;
        return slicer;
    }
    if (kind == InstrumentKind::slicex)
        return makeSlicexInstrument (std::move (sample), nullptr); // (deck B's sample comes from RackRenderer)
    if (kind == InstrumentKind::fpc) // (without its channel: no pads; the rack builds it from the channel's kit)
        return makeFpcInstrument ({}, {});
    if (kind == InstrumentKind::pocketSuperSaw)
        return makePocketSuperSawInstrument();
    if (kind == InstrumentKind::tetra) // round 190hs
        return makeTetraInstrument();
    if (kind == InstrumentKind::helix) // round 190ja
        return makeHelixInstrument();
    if (kind == InstrumentKind::braid) // round 190ko
        return makeBraidInstrument();
    if (kind == InstrumentKind::lynxModel) // round 190ni
        return makeLynxModelInstrument();
    if (kind == InstrumentKind::drumaxx)
        return makeDrumaxxInstrument();
    if (kind == InstrumentKind::slayer)
        return makeSlayerInstrument();
    if (kind == InstrumentKind::directwave)
        return dw::makeDirectWaveInstrument ({}); // samples come from RackRenderer
    if (kind == InstrumentKind::soundfont)
        return sf::makeInstrument (nullptr); // the font comes from RackRenderer

    return std::make_unique<DrumInstrument> (kind);
}
} // namespace lynx
