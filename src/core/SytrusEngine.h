#pragma once

// FL Studio's Sytrus rebuilt from the behaviour decoded in docs/analise/REA_rodada31.md (clean-room: ported from the
// document and from our own numerical reference model, which was checked against the installation's DLL on the 268
// Sytrus channels of the demo projects). One instance = one Sytrus channel, driven by the plugin's raw saved state
// (ChannelDef::pluginState): 6 operators (16 384-point wavetables, noise, pluck, band limit, CENTER/DECLICK, GLOBAL
// phase), the FM/RM matrix with its per-sample order, articulators (envelopes, LFOs, maps), unison (4 modes, sub layer,
// OSC grouping), portamento, 3 filter units (13 types, waveshaper), voice end and declick ramps, and the post-voice chain
// (oversampling decimators, effects unit/chorus, 3 delays, the shared reverb, 3-band EQ, DC stage).
//
// Rendering settings, as FL: while LYNX exports (offline render) a channel uses the state's *render* oversampling
// order and envelope-accuracy tick (main ints 0x310/0x308) and the 16 384-point band-limited tables — what FL uses when
// it exports a project (§1.2, §7.2; most demo patches then run 8× oversampled); during live playback it uses the live
// pair (0x30C/0x304) and 4 096-point tables, as FL plays them.

#include <complex>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "core/Instruments.h"

namespace lynx
{
namespace sytrus
{
struct Patch; // parsed state + wavetables (immutable, shared)

namespace testing
{
// the engine's radix-2 FFT (tests: its SSE2 butterflies give the scalar loop's bits)
void fft (std::vector<std::complex<double>>& a, bool inverse);
// irfft of n points of a spectrum 0 above bin `top` (bandLimited's path); top >= n: the full irfft
void irfft (const std::vector<std::complex<double>>& X, std::size_t n, std::size_t top, std::vector<double>& y);
}

// Parses a Sytrus plugin state (record 0xD5 of an FL project, or an .fst's state) of any version FL's presets use (5…25;
// round 190su, issue #288: the layouts of versions 5–16 in docs/analise/REA_rodada190su.md). nullptr if the state
// cannot be read.
std::shared_ptr<const Patch> parsePatch (const std::vector<std::uint8_t>& state);

// true if parsePatch would succeed (cheap: no wavetables are built)
bool stateUsable (const std::vector<std::uint8_t>& state);

// A state saved by Sytrus versions 5–16 rewritten in today's layout (version 25, as FL 2026 saves it again after loading
// it: the same values, the old fields moved, what the version did not store set as the plugin's loader sets it). Nothing
// for a state that is already in today's layout (17 and up) or can't be read. LYNX keeps only today's layout: the
// importer stores the result, and an edit (setSetting) of an old state writes it.
std::optional<std::vector<std::uint8_t>> upgradeState (const std::vector<std::uint8_t>& state);

// The "Main settings" page of Sytrus (REA_rodada74 §3): master level / LFO / pitch, the global volume and filter
// envelope scales, unison, Mod X/Y, PORTA and the quality settings (oversampling order and envelope accuracy, live and
// export). `index` is the main-block int (offset / 4; −1 = the PORTA flag byte), low…high the plugin control's range.
// After those 25, the modulation matrix of the page (round 172a): "FM op j to op i" / "… to filter k", "Op i pan" / "FX" /
// "out" (FM layer, 81 cells) and "RM op j to …" (54 cells), each ±256.
struct Setting
{
    const char* name;
    int index, low, high;
};
const std::vector<Setting>& settings();
// the raw value of settings()[setting] in a state, or nothing if the state cannot be read
std::optional<int> settingValue (const std::vector<std::uint8_t>& state, int setting);
// round 192c: all of them, in the order of settings(), with the state unpacked once; empty if the state cannot be read
std::vector<int> settingValues (const std::vector<std::uint8_t>& state);
// writes it (clamped to the control's range) and re-stores the state; false if the state cannot be read
bool setSetting (std::vector<std::uint8_t>& state, int setting, int value);

// FL's own parameter numbers (round 190zf): FL's Sytrus parameter k (ProcessParam 0…596, core/FlGeneratorRanges.h) read
// from / written into a state at the int it lives in, found by a walk of the state (the offsets move with the preset's
// info text). setFlParam stores an old layout in today's, as setSetting; false / nothing for an unreadable state or a k
// with no field (597…599)
std::optional<int> flParamValue (const std::vector<std::uint8_t>& state, int k);
bool setFlParam (std::vector<std::uint8_t>& state, int k, int value);

// FL's automation of Sytrus' own parameters (round 190pi): the ones LYNX takes — 0 master level, 1 master LFO, 2 master
// pitch, 18 Mod X, 19 Mod Y (FL's parameter numbers, the main page's controls)
inline bool automatable (int param) noexcept { return (param >= 0 && param <= 2) || param == 18 || param == 19; }
// round 190zf: the other parameters LYNX's engine plays live from FL's numbers (ChannelDef::engineRev 20 on): each
// operator's volume (21 + 51·i) and each filter's cutoff, resonance, low, band and high (326 / 400 / 474 + 2…6)
constexpr bool isLiveFlParam (int k) noexcept
{
    if (k >= 20 && k <= 325)
        return (k - 20) % 51 == 1;
    for (const int base : { 326, 400, 474 })
        if (k >= base + 2 && k <= base + 6)
            return true;
    return false;
}

// Note of the engine (per FL note).
struct NoteParams
{
    float key = 60.0f;      // MIDI key (60 = C5)
    float cents = 0.0f;     // channel + note pitch offset (cents)
    float velocity = 0.78125f; // FL velocity / 128 (voice event 3)
    float releaseVelocity = 1.0f; // voice event 5 (release-knob multiplier when the patch asks for it)
    float pan = 0.0f;       // note pan −1…1 (adds to Final.Pan)
    int colour = 0;         // note colour (14 inverts PORTA)
    std::int64_t id = 0;    // caller's handle (release by id)
    // FL's Final.FCut / FRes of the voice, −1…1 (the note's Mod X / Y; round 190pr): they move the articulators' Mod X / Y
    // map positions, main Mod X / Y + 256 · FCut / FRes [round 31's model]; 0 = the note's default (LYNX before)
    double fcut = 0.0, fres = 0.0;
};

// The engine for one instance. Everything is allocated by prepare()/setPatch(); render never allocates except
// (rarely) the band-limited table cache when more distinct tables are sounding than were reserved.
class Engine
{
public:
    Engine();
    ~Engine();
    Engine (const Engine&) = delete;
    Engine& operator= (const Engine&) = delete;

    // renderMode: FL's export settings (true) or the live ones. maxBlock: largest render() length handled in one
    // pass (longer calls are split).
    void prepare (double sampleRate, bool renderMode = true, int maxBlock = 512);
    // new patch: every voice stops, the post chain is rebuilt (UI thread or audio thread between renders)
    void setPatch (std::shared_ptr<const Patch> patch);
    const Patch* patch() const noexcept { return current.get(); }
    void setTempo (double bpm) noexcept;
    void setMaxPolyphony (int groups) noexcept { maxPoly = groups; }
    // FLAT on a Chocolate filter whose cutoff moves rescales its damping as FL's DLL does (round 190wp; default on).
    // Off: the ramped kernel ignores FLAT, as before (channels saved before ChannelDef::engineRev 15: round 190wp's 7, moved at rollup 190yj)
    void setFlatRamp (bool on) noexcept;

    void noteOn (const NoteParams& note) noexcept;
    void release (std::int64_t id) noexcept;   // FL's Voice_Release for every voice of that note
    // releases the held notes of a key; `id` ≠ 0: only that note's voices (round 190ej, FL's Voice_Release of one note)
    void releaseKey (int key, std::int64_t id = 0) noexcept;
    // a slide note (issue #14): the unreleased voices glide to `toCents` (Final.Pitch, cents from C5) over `samples`
    void slideTo (double toCents, float samples) noexcept;
    // FL's slide notes move a sounding note's levels (issue #236, round 190pi): the unreleased voices of `key` take the
    // new Init.Vol (velocity 0…1 through FL's law (11^(1.28·v) − 1)/10; < 0: kept) and note pan (−1…1; NaN: kept)
    void setNoteLevels (int key, float velocity, float pan) noexcept;
    // FL's automation of a main-page value (round 190pi): main int 0 (master level), 1 (master LFO), 2 (master pitch),
    // 190 / 191 (Mod X / Y) — the next notes take it, the sounding ones take the master level, LFO level and Mod X / Y
    void setMainValue (int mainIndex, int value) noexcept;
    // round 190zf: a live value of FL's parameter k (isLiveFlParam, FL's raw value): operator volumes and the filters'
    // cutoff / resonance / gains; the sounding voices follow, the next notes start from it
    void setFlParam (int k, int value) noexcept;
    // FL's PITCH knob and main pitch, live (round 167a): the channel pitch the next note starts with (knob + fine tune +
    // main pitch, cents), and the channel's pitch now (every voice moves to it at once)
    void setNextLiveRef (float ref) noexcept;
    void followPitch (float now) noexcept;
    void killAll() noexcept;                   // every voice ramps out (FL's kill)
    void reset() noexcept;                     // silence now: voices and effect tails cleared (FPD_Flush)

    // Adds n host-rate samples. finalVol / finalPan = FL's Final.Vol / Final.Pan of the channel (per call).
    void render (float* left, float* right, int n, float finalVol, float finalPan) noexcept;

    bool idle() const noexcept; // no voice, and the effects have been silent for 2 s
    // round 190yp: while idle(), what render (n, …) does (only the running time advances), without buffers: the blocks
    // the rack skipped, replayed before the next one
    void advanceIdle (int n) noexcept;
    int activeVoices() const noexcept;
    // the patch follows the plugin's running time (GLOBAL LFOs, GLOBAL operator phase): render() must keep being
    // called while no voice sounds, as FL calls Gen_Render every block
    bool followsRunningTime() const noexcept;

    // test hooks: replace an operator's 16 384-point table (e.g. the DLL's own), Delphi RandSeed for random maps
    void overrideTable (int op, const std::vector<float>& table);
    void setRandSeed (std::uint32_t seed) noexcept;

    struct Impl;

private:
    std::shared_ptr<const Patch> current;
    std::unique_ptr<Impl> impl;
    int maxPoly = 1 << 20;
};
} // namespace sytrus

std::unique_ptr<Instrument> makeSytrusInstrument();
} // namespace lynx
