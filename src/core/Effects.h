#pragma once

// Built-in effects for the mixer slots. Written from scratch, no dependencies.
// Buffers are allocated in the constructor already sized for 192 kHz, so prepare() up to that rate and
// process() never allocate and can run on the audio thread (above it: LineEffect, below).

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "core/Song.h"

namespace lynx
{
struct LiveInput;
struct HardwareOutput;

// Round 190ys: does any of the first `count` parameters differ (`!=`, as std::array's operator!= and the loops it replaces
// compare: a NaN differs from everything)? Sixteen at a time without an early exit inside (the compiler compares them
// together), then a stop at the first group that differs: an effect that checks its parameters at every block (and at
// every piece of a block split by a tempo automation) spent ~800 instructions on 192 equal ones one by one, and one
// whose parameters move (automation) still stops in the first group.
template <std::size_t N, std::size_t M>
inline bool paramsDiffer (const std::array<float, N>& a, const std::array<float, M>& b, int count = (int) (N < M ? N : M)) noexcept
{
    constexpr int group = 16;
    int i = 0;
    for (; i + group <= count; i += group)
    {
        int differ = 0;
        for (int j = 0; j < group; ++j)
            differ |= a[(std::size_t) (i + j)] != b[(std::size_t) (i + j)] ? 1 : 0;
        if (differ != 0)
            return true;
    }
    for (; i < count; ++i)
        if (a[(std::size_t) i] != b[(std::size_t) i])
            return true;
    return false;
}

// Parameter description for the UI (all values are 0..1 in the model).
struct EffectParamInfo
{
    const char* name;
    float defaultValue;
};

struct EffectInfo
{
    const char* name;
    std::vector<EffectParamInfo> params;
};

const EffectInfo& effectInfo (EffectKind kind);

// Round 190ym: the Utility's hidden parameter 6 (no control, no text; saved while non-zero), set only by the Live
// Utility translator: the part of Live's gain (−∞ … +35 dB) beyond the knob's ±24 dB, so Live's +35 / −35 dB pairs
// around a device keep their level into it (190cz z1 / z3 Glue cases). 0 = none (every project before, bit for bit);
// otherwise (v − 0.5) · 96 dB.
inline float utilityWideDb (float v) noexcept { return v <= 0.0f ? 0.0f : (std::min (v, 1.0f) - 0.5f) * 96.0f; }
inline float utilityWideValue (double db) noexcept
{
    return db == 0.0 ? 0.0f : (float) std::max (1.0e-6, std::min (1.0, db / 96.0 + 0.5));
}

// Round 190yz (rows B-Utility / B-LiveUtility): Live Utility's own controls on LYNX's Utility page, as hidden parameters
// after 6 (each saved only while used; all 0 = the Utility as before, so every project before plays and saves bit for
// bit). After the stereo matrix, in Live's order: Phase L / R (0 / 1), Width (Live's mid / side width 0 … 400 %), Bass
// Mono (the side signal high-passed: mono below the frequency, Live's 50 … 500 Hz), then the Balance knob (parameter 1)
// with Live's constant-power law when "Live balance" is on (0 = LYNX's own, the opposite side lowered), then the gain.
// Width and the bass frequency keep 0 for Live's default (100 %, 120 Hz); a value is stored as 1 + the knob's 0 … 1.
namespace utilstage
{
constexpr int phaseL = 7, phaseR = 8, bassMono = 9, liveBalance = 10, width = 11, bassHz = 12, lastParam = 12;
constexpr float widthDefaultKnob = 0.25f;                 // 100 % of 0 … 400 %
inline float knobOf (float stored, float defaultKnob) noexcept { return stored >= 1.0f ? std::min (stored - 1.0f, 1.0f) : defaultKnob; }
inline float storedOf (float knob) noexcept { return 1.0f + (knob <= 0.0f ? 0.0f : knob >= 1.0f ? 1.0f : knob); }
inline double widthOfKnob (float knob) noexcept { return 4.0 * (double) (knob <= 0.0f ? 0.0f : knob >= 1.0f ? 1.0f : knob); }
inline double bassHzOfKnob (float knob) noexcept { return 50.0 * std::pow (10.0, (double) (knob <= 0.0f ? 0.0f : knob >= 1.0f ? 1.0f : knob)); }
inline float bassKnobOfHz (double hz) noexcept { return (float) std::log10 (std::clamp (hz, 50.0, 500.0) / 50.0); }
inline float bassDefaultKnob() noexcept { return bassKnobOfHz (120.0); } // Live's default
inline double widthOf (float stored) noexcept { return widthOfKnob (knobOf (stored, widthDefaultKnob)); }
inline double bassHzOf (float stored) noexcept { return bassHzOfKnob (knobOf (stored, bassDefaultKnob())); }
// Live's balance law (constant power, +3 dB at the near side: alsdev::utilityBalanceGains, measured 190cw r15)
inline std::pair<double, double> liveBalanceGains (double balance) noexcept
{
    const auto t = (std::clamp (balance, -1.0, 1.0) + 1.0) * 0.25 * 3.14159265358979323846;
    return { 1.4142135623730951 * std::cos (t), 1.4142135623730951 * std::sin (t) };
}
// any of the controls above in use (else the Utility runs its matrix as before)
template <class Params>
inline bool stageUsed (const Params& p) noexcept
{
    // (branch-free, three 64-bit words for the six floats 7 … 12: the Utility asks once per block, Patchers hold dozens
    // of them; -0 counts as 0, as != 0.0f)
    static_assert (lastParam - phaseL == 5);
    std::uint64_t w[3];
    std::memcpy (w, p.data() + phaseL, sizeof (w));
    return ((w[0] | w[1] | w[2]) & 0x7fffffff7fffffffull) != 0;
}
} // namespace utilstage

// Text for a parameter value, converted to its real unit (dB, ms, %...).
std::string formatEffectParam (EffectKind kind, int param, float value01, double bpm);
// The same with the slot's other parameters as context (the parametric EQ's FL modes show FL's own units)
std::string formatEffectParam (EffectKind kind, int param, float value01, double bpm, const EffectParams& context);

EffectSlot makeEffectSlot (EffectKind kind);
// The basic Filter's second stage at 24 dB/oct (round 190da, its appended Slope): the same type and cutoff, Q2 =
// 0.5 + x / (1 + x) for the first stage's Q = 0.5 + 2x / (1 − x) — the pair Ableton Live 12.4's Auto Filter runs
// (measured in round 190cz: both stages cookbook biquads, 0.003 dB); at Q 0.5 both are 0.5
double filterSecondStageQ (double q) noexcept;
// Round 190gp: smart disable takes each built-in effect's declared tail (Effect::tailSamples) instead of the fixed 1 s
// hold; false = the fixed hold for all (A/B runs and tests).
void setDeclaredTails (bool on) noexcept;
bool declaredTails() noexcept;
// Samples for a biquad's free response to fall by `db` (from its poles; the polynomial factor of near-double poles
// and a few samples of margin added). Infinite for an unstable section.
double biquadTailSamples (double a1, double a2, double db) noexcept;
// A slot loaded from a project that stored `savedCount` parameters: parameters added later that switch an engine
// to a newer construction get the value that keeps the old sound (round 147: Prism's measured Dynamic phase).
void upgradeLoadedEffectParams (EffectSlot& slot, std::size_t savedCount) noexcept;
// Round 190ee: the effects that listen to a MIDI input port (FL: the notes of the MIDI Out channels on that port):
// Gross Beat (its wrapper's port, kept in EffectSlot::plugin.midiInPort) and Pitcher (its own MIDI port parameter,
// FL's raw parameter 33). −1 = none; a Pitcher of an older project (Port routing off) listens to no port.
bool effectHasMidiPort (EffectKind kind) noexcept;
int effectMidiInPort (const EffectSlot& slot) noexcept;
void setEffectMidiInPort (EffectSlot& slot, int port) noexcept; // −1…255
// How many of a slot's parameters a project / preset saves (issue #67): the named ones plus any hidden ones after them
// that hold a value (the Parametric EQ's FL law, processing, band mask and FL's own values: ParametricEqFl.h [36…47]).
std::size_t savedEffectParamCount (const EffectSlot& slot) noexcept;
// Round 190le: the hidden parameters (after the named ones, saved only while they hold a value) that have a control on
// the effect's own panel, by the name the layout gives them (Ridge Strip's "32C voicing"); −1 / nullptr = none
int hiddenEffectParamIndex (EffectKind kind, const char* name) noexcept;
const char* hiddenEffectParamName (EffectKind kind, int index) noexcept;
// round 190mg: Compressor's hidden law (after its named parameters; saved only while non-zero): 1 = the vintage voicing's
// Renaissance law (core/VoiceMatch.h progcomp::Renaissance), set only by the Renaissance Compressor translator
constexpr int compressorRenLaw = 20;
// round 190xx: Filter's Live Auto Filter law (hidden after its named parameters, saved while non-zero; set only by the
// Auto Filter translator): [5] 1 = on (Q 0.5 … 48, the band pass peaking at its Q, the output gain), [6] Output / 2
constexpr int filterLiveLaw = 5, filterLiveGain = 6;
// round 190mm (sub-round dyn): the one-knob vocal compressor's law (core/RenDynamics.h rendyn::Vox; 1 = on, set only by
// the Renaissance Vox translator) and its own values, hidden and saved while non-zero: the gate (0 = off, else −80 … 0 dB),
// the gate's release (10 … 250 ms) and the output gain (0 … −36 dB); its threshold knob is Threshold [0]
constexpr int compressorVoxLaw = 21, compressorVoxGate = 22, compressorVoxGateRelease = 23, compressorVoxGain = 24;
// round 190mm (sub-round dyn): the VCA bus compressor law (core/BusComp2500.h; set only by the Waves API-2500 translator)
// and its values, hidden and saved while non-zero: on (1), threshold (10 − dB) / 30 (+10 … −20), ratio step / 6 (1.5, 2,
// 3, 4, 6, 10, ∞), attack step / 6 (0.03 … 30 ms), release step / 6 (0.05 … 2 s, 6 = variable), the variable release
// (s − 0.05) / 2.95, knee (2 − step) / 2 (Hard 0, Med, Soft), thrust step / 2, type (1 = feedback), manual make-up (1),
// make-up (dB + 24) / 48, dry share (1 − mix), trim (dB + 18) / 36
enum CompressorApi { compressorApiLaw = 25, compressorApiThreshold, compressorApiRatio, compressorApiAttack, compressorApiRelease,
                     compressorApiVar, compressorApiKnee, compressorApiThrust, compressorApiFeedback, compressorApiManual,
                     compressorApiMakeup, compressorApiDry, compressorApiTrim, compressorApiEnd };
// round 190mm: the Renaissance Channel's EQ around the Renaissance law (hidden like the above; 0 = off: every other
// Compressor). [48] on, [49] routing (0 = EQ before the dynamics, 1 = after), [50 + 4 k …] band k = 0 … 3: its Facet
// Waves design code (facet::WaveCode, k / 64), frequency / gain / Q as Facet's normalized values (facet::hzValue …).
// The bands are digitised by Facet EQ's Waves design law (core/FacetEq.h), so they null against the Renaissance EQ's.
// round 190mt: the Renaissance Channel's "RVox" compressor type on the Renaissance law (hidden like the above; 1 = on, set
// only by the RChannel translator; 0 = every other Compressor): the vocal compressor's curve, ratio ignored
constexpr int compressorRVoxType = 38;
// round 190mt: the Renaissance Channel's gate before the Renaissance law (hidden like the above; [39] 1 = on, set only by
// the RChannel translator): [40] threshold (dB + 90) / 108, [41] floor (dB + 90) / 90, [42] release ln (ms / 10) / ln 500,
// [43] 1 = gate (0 = a 1:2 expander). [EXEC] its detector holds the last loud level (falling with max (0.14 s, release)),
// its gain falls to the floor with the release as time constant and opens within a millisecond
enum CompressorRchGate { compressorRchGate = 39, compressorRchGateThreshold, compressorRchGateFloor, compressorRchGateRelease,
                         compressorRchGateMode };
constexpr int compressorChannelLaw = 48;
constexpr int compressorChannelRouting = 49;
constexpr int compressorChannelBand0 = 50; // + 4 k: code, hz, gain, Q
// A parameter value as written to a file: rounded to 4 decimals when that reads back as the same float, else the
// shortest decimal that does (FL's raw values, e.g. a frequency of raw/65536, survive a save and reload bit for bit)
double savedEffectParamValue (float v) noexcept;

// 7-band parametric EQ. Parameters: band b uses [4b .. 4b+3] = type, frequency, gain, Q;
// [28] = output; [29 + b] = cut slope (1 to 4 biquads: 12/24/36/48 dB per octave).
// For shelves the "Q" is the cookbook shelf slope S (1 = default).
// Slots imported from FL's Parametric EQ 2 / Parametric EQ run FL's exact engine instead and give some of these
// parameters FL's own meaning (core/ParametricEqFl.h: width instead of Q, FL's order instead of the cut slope).
class Effect; // (peq::setSoloBand, round 190ih)

namespace peq
{
constexpr int bands = 7;
constexpr int outputParam = 28;
constexpr int slopeParam = 29;

enum class BandType { off, peak, lowShelf, highShelf, lowCut, highCut, bandPass, notch };
constexpr int bandTypes = 8;

inline int param (int band, int field) noexcept { return band * 4 + field; } // field: 0 type, 1 freq, 2 gain, 3 Q
BandType type (float v) noexcept;
float typeValue (BandType t) noexcept;
double hz (float v) noexcept;      // 20 Hz .. 20 kHz (log)
float hzValue (double hz) noexcept;
double gainDb (float v) noexcept;  // ±18 dB
float gainValue (double db) noexcept;
double q (float v) noexcept;       // 0.1 .. 18 (log)
float qValue (double q) noexcept;
int slopeStages (float v) noexcept; // 1 to 4 biquads (12/24/36/48 dB/oct)
float slopeValue (int stages) noexcept;
const char* typeName (BandType t) noexcept;
bool flLaw (const EffectParams& params) noexcept;          // runs FL's Parametric EQ 2 / Parametric EQ engine
std::string orderText (const EffectParams& params, int band); // slope / order of a band, as the editor shows it
std::string widthText (const EffectParams& params, int band); // Q (LYNX) or bandwidth (FL)

// Response of the whole EQ (all bands and the output) in dB, for the editor graph.
double responseDb (const EffectParams& params, double sampleRate, double hz);

// Round 190ih (PLAN R9, DP-16; FL manual, Parametric EQ 2: "holding (Shift) and clicking the Band Tokens will
// momentarily solo the Band"): while a band is soloed the running EQ's output passes through a band-pass at that
// band's frequency and width, so only its region is heard. `band` -1 ends it. Any thread; `effect` must be a running
// Parametric EQ (anything else is ignored). The band's width as a band-pass Q: LYNX's Q, or FL's bandwidth turned round.
void setSoloBand (Effect* effect, int band) noexcept;
int soloBand (const Effect* effect) noexcept; // -1 = none
double soloQ (const EffectParams& params, int band) noexcept;
} // namespace peq

// Notes held on a Channel Rack channel: bit k of word k / 64 = MIDI key k
using NoteMask = std::array<std::uint64_t, 2>;

class Effect
{
public:
    virtual ~Effect() = default;

    virtual void prepare (double sampleRate) noexcept = 0;
    // Round 192f (discussion #577): prepare() from the audio thread (a snapshot made before the device opened at another
    // rate). An effect whose prepare() may allocate at some rates overrides this: it keeps the memory it has.
    virtual void prepareInPlace (double sampleRate) noexcept { prepare (sampleRate); }
    // Whether the memory it has is enough for this rate (any thread). RackState::build and the Patcher make an effect that
    // says no again instead of keeping the running one.
    virtual bool holdsRate (double /*sampleRate*/) const noexcept { return true; }
    virtual void reset() noexcept = 0;
    // FL's Settings › Audio › "Reset plugins on transport" (REA_rodada167j §3, round 167k): playback started or jumped.
    // A built-in effect clears its state; a hosted plugin is reset only with its wrapper's "Reset plugin when FL Studio
    // resets" (on by default), at the next block.
    virtual void transportReset() noexcept { reset(); }

    // Processes in place. Parameters arrive every block (they may change at any time).
    virtual void process (float* left, float* right, int n, const EffectParams& params, double bpm) noexcept = 0;
    // Automated plugin parameter (built-in effects receive their parameters in process()). 0..1.
    virtual void setParameter (int /*index*/, float /*value*/) noexcept {}
    // Round 190ok (owner decision D3): the slot's engine revision (EffectSlot::engineRev), given once by makeEffect (slot)
    // right after the effect is made. From revision 2 LYNX's own devices run their per-sample maths (tanh, exp, log, pow,
    // sin) through core/FastMath.h; below it (a project saved before) they call the C library as they did, bit for bit.
    virtual void setEngineRev (int /*rev*/) noexcept {}
    // Round 190jg: a change inside the next process() call (see Instrument::setParameterAt); hosted CLAP / VST3 only.
    virtual bool takesTimedParameters() const noexcept { return false; }
    virtual void setParameterAt (int /*index*/, float /*value*/, int /*offset*/) noexcept {}
    // A hosted plugin's parameter value now (0..1; −1 = unknown), for a Patcher parameter output (round 171b). Audio thread.
    virtual float parameterValue (int /*index*/) const noexcept { return -1.0f; }
    // Control output ("controller" effects such as the Peak Controller), 0..1. Read every block.
    virtual float controlOutput (int /*output*/) const noexcept { return 0.0f; }
    // Round 190qz: whether that output has sent a value yet (Instrument::controlSent: a Peak Controller that has not
    // processed a block — its slot bypassed from the start — sends nothing, so the target keeps its own value)
    virtual bool controlSent (int /*output*/) const noexcept { return true; }
    // Whether an editor shows this slot's live meters now (round 190gp; the renderer tells a slot with live meters before
    // each block, ProcessTimes::metersWanted). A meter that costs CPU and is only shown (Apex Limiter's loudness and
    // true-peak meter) may stop while none does. Never called: shown.
    virtual void setMetersShown (bool /*shown*/) noexcept {}
    // Song position at the start of the block, in ticks (for tempo-synced effects).
    virtual void setSongPosition (double /*ticks*/) noexcept {}
    // Whether the song is playing during the next process() (effects that follow the host transport, like Newtone).
    virtual void setPlaying (bool /*playing*/) noexcept {}
    // Round 191k-A (EffectSlot::engineRev 32): the end of the song in the whole-song render of an FL project (FL's render
    // stops the transport there, between two of the effect's calls; Song::flRenderEnd). Only Transporter reacts.
    virtual void flRenderEnd() noexcept {}
    // Sidechain input for the next process(): another track's output, or nullptr if that track is
    // silent. Only called when the slot has a sidechain.
    virtual void setSidechain (const float* /*left*/, const float* /*right*/) noexcept {}
    // Whether the slot has a sidechain source, after every rack build (UI thread, never the audio thread): a hosted
    // plugin turns its side input bus on only then (issue #109).
    virtual void setSideInputActive (bool /*on*/) {}
    // Second side input (Vocodex carrier), same rules; only called when the slot has `sidechain2`.
    virtual void setSidechain2 (const float* /*left*/, const float* /*right*/) noexcept {}
    // A hosted effect's Processing › Connections (round 189j, core/Song.h SlotConnections), after every rack build
    // (UI thread, never the audio thread): which output pairs go into the insert, elsewhere (setExtraOutput's
    // buffers) or nowhere.
    virtual void setConnections (const SlotConnections& /*connections*/) {}
    // Input 1 taken from another insert for the next process() (its Connections): that insert's audio, nullptr =
    // silence; the slot's own input still reaches the effect as `left` / `right` (input 2 may take it). Not called =
    // input 1 is the slot's own input.
    virtual void setMainInput (const float* /*left*/, const float* /*right*/) noexcept {}
    // The notes held on every Channel Rack channel (`count` masks, by channel index) during the next process(); the
    // pointer stays valid until the next call. Effects that follow notes (LYNX Tune's MIDI targets) keep it.
    virtual void setHeldNotes (const NoteMask* /*channels*/, int /*count*/) noexcept {}
    // Round 190kz: true for an effect that can read those held notes (setHeldNotes) while it processes; it reads every
    // channel's, so the renderer keeps such a slot's block piece by piece (RackRenderer::processBatched) — when its
    // parameters are automated, or when followsHeldNotesWith says these settings read them
    virtual bool followsHeldNotes() const noexcept { return false; }
    // ... with these parameter values (the slot's own): does it read them? (default: whenever it can)
    virtual bool followsHeldNotesWith (const EffectParams& /*params*/) const noexcept { return followsHeldNotes(); }
    // Round 190ee: a note reaching the effect through its MIDI input port (FL: a MIDI Out channel on the port the
    // effect listens to), before the process() that follows. `velocity` 1…127, 0 = note off; `midiChannel` 0…15.
    // Audio thread. Effects that take notes: Gross Beat (slot selection), Pitcher (MIDI mode / Harmonize).
    virtual void midiNote (int /*key*/, int /*velocity*/, int /*midiChannel*/) noexcept {}
    // Only the slot's state changed (an editor edited a control stored there, core/StateParams.h). Called off the audio
    // thread on the running effect: true = it takes the new state itself, applied at the start of a later process(),
    // so its delay lines and filters keep running; false (the default) = the slot's effect is built again.
    virtual bool acceptState (const std::vector<std::uint8_t>& /*state*/) noexcept { return false; }
    // Effects that send audio to another insert (FL's Fruity Send): the buffers the next process() adds its send
    // into (cleared by the renderer), or nullptr = nothing is sent this block.
    virtual void setSendOutput (float* /*left*/, float* /*right*/) noexcept {}
    // The same for an effect with several sent outputs (round 167b, the Transmitter's transient / sustain sends):
    // output 0 is setSendOutput's.
    virtual void setExtraOutput (int output, float* left, float* right) noexcept
    {
        if (output == 0)
            setSendOutput (left, right);
    }
    // Latency the effect introduces (plugins), in samples. Used by PDC.
    virtual int latencySamples() const noexcept { return 0; }
    // Round 190gp (smart disable from a declared tail): after this many samples of silent input the effect's output,
    // and every state that shapes what it does next, have settled (from its settings in the last block: its filters'
    // decay, its look-ahead, its gain's recovery), so the renderer may stop running it — sooner than the fixed hold
    // (1 s for built-ins), never later. −1 = not declared: the fixed hold. Audio thread; cheap (worked out when the
    // settings change).
    virtual int tailSamples() const noexcept { return -1; }
    // Round 190yd (row 421): an effect that plays its own source whatever its input (Newtone / Newtime in slave mode) says,
    // after setSongPosition / setPlaying, that its next block of n samples would leave the buffers exactly as they are
    // (stopped, no sample, its sample over): it then makes the state changes process() would, and the renderer skips the
    // slot's block (the output is bit-identical: the input passes unchanged). Audio thread; cheap.
    virtual bool idleBlock (int /*n*/, const EffectParams& /*params*/, double /*bpm*/) noexcept { return false; }
    // Round 190ts: the live engine's renderer, before each block: the transport is stopped and silent units may sleep
    // (a Patcher's graph, patcher::Graph::setStoppedSleep). Never on for playing, exports or any offline render.
    virtual void setStoppedSleep (bool /*on*/) noexcept {}
    // The hardware insert (round 164d): the device's input of the current callback piece and the device-output buses,
    // with where the next process() starts within that piece. `out` is null when no device plays live (an export).
    virtual void setHardwareIo (const LiveInput* /*in*/, HardwareOutput* /*out*/, int /*offset*/) noexcept {}
    // Round 192f (core/InnerRate.h, only above 192 kHz): how often this effect halves the rate, the effect that runs inside
    // (itself without a converter), and whether it applies the slot's Mix itself, for the blocks from here on
    virtual int innerHalvings() const noexcept { return 0; }
    virtual const Effect* insideRate() const noexcept { return this; }
    virtual bool takeSlotMix (float /*wet*/) noexcept { return false; }
};

// Round 192f (discussion #577): an effect whose lines are made for 192 kHz with it, and for a higher rate by the first
// prepare() that asks for one. Up to 192 kHz nothing is allocated after the constructor and every size is the one it was.
class LineEffect : public Effect
{
public:
    static constexpr double madeRate = 192000.0;

    void prepare (double sampleRate) noexcept final
    {
        if (! holdsRate (sampleRate))
        {
            holdLines (sampleRate);
            heldRate.store (sampleRate, std::memory_order_relaxed);
        }
        prepareInPlace (sampleRate);
    }
    bool holdsRate (double sampleRate) const noexcept final { return sampleRate <= heldRate.load (std::memory_order_relaxed); }

protected:
    virtual void holdLines (double sampleRate) = 0; // sizes the lines (the constructor calls it with madeRate)

private:
    std::atomic<double> heldRate { madeRate };
};

// Auto-pan's rhythmic-panner sources (round 135, the PanMan role; appended after FL's Love Philter LFO parameters 0–6,
// which stay the default source): the source, a free rate in Hz, the direction, smoothing, rhythm steps on a note
// grid, input / output gains and an analog input stage.
namespace autopan
{
enum Param : int { source = 7, rate, direction, smoothing, stepsParam, stepNote, inputGain, outputGain, analogStage, count };
enum class Source { fl, lfo, steps };
enum class Direction { both, right, left }; // back and forth, left → right, right → left
Source sourceOf (float v) noexcept;
Direction directionOf (float v) noexcept;
double rateHz (float v) noexcept;   // 0.01 … 10 Hz (0.01 · 1000^v, the reference's law)
float rateValue (double hz) noexcept;
int stepCount (float v) noexcept;   // 2 … 8
double stepBeats (float v) noexcept; // 1/1 … 1/32 note, in beats (4 … 0.125)
double inputDb (float v) noexcept;  // ±24 dB (input and output)
std::string paramText (int param, float v);
} // namespace autopan

std::unique_ptr<Effect> makeEffect (EffectKind kind);
// The effect of a slot: like makeEffect (kind), but also builds the effects that need more than the kind
// (`parallel` containers, the Vocodex from its raw state).
std::unique_ptr<Effect> makeEffect (const EffectSlot& slot);

// FL's mode-0 pan law as a 2×2 matrix (outL = ll·inL + rl·inR, outR = lr·inL + rr·inR), unit volume (REA_rodada27 §3.1)
void flPanMatrix (double pan, float& ll, float& rl, float& lr, float& rr) noexcept;
// Fruity Squeeze: maximum of each raw control (the effect's parameters are raw / max)
extern const std::array<float, 12> squeezeMax;
// `parallel` container holding the effects of the slot's branches.
std::unique_ptr<Effect> makeParallelEffect (const EffectSlot& slot);
} // namespace lynx
