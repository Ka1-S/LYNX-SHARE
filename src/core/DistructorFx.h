#pragma once

// FL Studio's Distructor as an exact LYNX mixer effect, rebuilt in docs/analise/REA_rodada71.md (clean-room: layouts,
// formulas and behaviour described in our own words; no Image-Line code or data in this repository).
//
// Distructor is a chain of up to four "modules" (each one an instance of the plugin's Module_x64.dll: distortion,
// filter, chorus or amp/cabinet), processed in the order they are stored, followed by an optional soft clipper.
// Every module has 49 integer controls; the module type decides which of them are used.
//
// The effect slot (EffectKind::distructor) keeps FL's own saved state (plugin record 0xD5) in EffectSlot::state, so
// the engine always starts from exactly what FL saved; the slot parameters expose the common controls of each
// module (input volume, mix, output volume) plus the final clipper so they can be edited and automated.

#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace lynx
{
class Effect;
}

namespace lynx::distructor
{
constexpr int maxModules = 4;
constexpr int moduleParams = 49;

enum class ModuleType : int
{
    distortion = 0,
    filter = 1,
    chorus = 2,
    ampCab = 3
};

// one module's saved state (Module_x64.dll's own state, version 1…4)
struct ModuleState
{
    int version = 4;
    int type = 0;          // ModuleType (0…3)
    int algorithm = 0;     // distortion algorithm 0…17
    int oversample = 0;    // 0…4: ×2^oversample around distortion / filter modules
    bool removeDc = true;  // distortion: DC blocker after the module
    bool bypass = false;
    int filterType = 0;    // filter type 0…21
    bool smoothFilter = true;
    int impulse = 1;       // amp/cabinet impulse 0…58
    std::array<int, moduleParams> p {};
    int chorusMode = 0;    // chorus: 0 wide, 1 mono, 2 stereo
    // amp/cabinet: the impulse's .wv file (from the user's installation; not part of FL's state). Empty: read it
    // from the folder given to setImpulseFolder
    std::vector<std::uint8_t> impulseFile;
};

struct State
{
    int version = 5;
    std::vector<ModuleState> modules;
    bool clip = true; // the final soft clipper
    // round 190zz-A (REA of the plug-in's editor, NOTES of 190zz-A): FL's parameter block of each column (FL's parameter id
    // of column k's control c = order[k] · 49 + c); a module keeps its block when it moves
    std::array<int, maxModules> order { 0, 1, 2, 3 };
    bool meters = true; // round 190zz-A: SHOW PEAKMETERS (the last byte of a version-5 state; on in older states)
};

// --- the LYNX effect slot -------------------------------------------------------------------------------------------
// Slot parameters: per module m (0…3) [3m] input volume, [3m+1] mix, [3m+2] output volume (FL's 0…10000 / 10000),
// [12] the final soft clipper (on at ≥ 0.5)
constexpr int effectParams = 13;
// EffectSlot::state holds FL's state plus the cabinet impulse files it uses (read from the user's installation at
// import, so a saved LYNX project keeps working without it)
std::vector<std::uint8_t> packBlob (const std::vector<std::uint8_t>& flState, const std::map<int, std::vector<std::uint8_t>>& impulses);
// the state of a blob (or of a bare FL state), with the impulse files attached to the amp/cabinet modules
std::optional<State> parseBlob (const std::vector<std::uint8_t>& blob);
// the impulse indices the state's amp/cabinet modules use, and an impulse's path relative to %FLStudioFactoryData%
std::vector<int> impulsesUsed (const State& s);
std::string impulsePath (int impulse);
void toParams (const State& s, float* params) noexcept;
std::string paramText (int param, float value01);

// the defaults of a new module (Module_x64's own initial controls)
ModuleState defaultModule (ModuleType type) noexcept;

// FL's saved state of the whole plugin; nullopt = not a Distructor state
std::optional<State> parse (const std::vector<std::uint8_t>& state);
// one module's own state block (231 bytes for version 4); nullopt = not a module state
std::optional<ModuleState> parseModule (const std::uint8_t* data, std::size_t size, std::size_t* used = nullptr);
// writes FL's layout back (version 5 / module version 4)
std::vector<std::uint8_t> serialize (const State& s);

// a short description of a module for the UI ("Distortion: Fast dist")
std::string moduleName (const ModuleState& m);

// where the installation's cabinet impulses (".wv") live; empty = search the usual installation folders
void setImpulseFolder (const std::string& folder);

// --- Round 190zj (B-Distructor:4.0): the modules' own controls, edited in the slot state (core/StateParams.h) --------
// Module_x64's editor shows, per module kind and distortion algorithm / filter type, up to six of the 49 controls with
// their own captions, ranges and places (its descriptor table, read as layout data: names, ranges, positions only).
// State controls: module position m (0…3) owns `stateControlsPerModule` entries from m · stateControlsPerModule:
//   0 Type (0 distortion, 1 filter, 2 chorus, 3 amp/cabinet; 4 = no module: setting a kind there adds one at the end),
//   1 On (not bypassed), 2 Algorithm (0…17), 3 Filter type (0…21), 4 Oversampling (0…4), 5 Center (remove DC),
//   6 Smooth (the filter's smoothing), 7 Cabinet (impulse 0…58), 8 Chorus mode (0 wide, 1 mono, 2 stereo),
//   then the module controls 0…35 and 39…48 (36…38 = In / Mix / Out stay the slot parameters).
// Not automatable (like every state control). A changed kind is a new module with Module_x64's initial controls.
constexpr int moduleSettings = 9;
constexpr int stateControlsPerModule = moduleSettings + 46;
struct StateControl
{
    std::string name; // "M1 Fast dist pre amp"
    int minimum = 0, maximum = 1, defaultValue = 0;
};
const std::vector<StateControl>& stateControls();
std::optional<int> stateControl (const std::vector<std::uint8_t>& blob, int index);
// the blob with one state control set (clamped); unchanged when it cannot be edited (not a Distructor state, no such
// module); the cabinet impulse files the blob carries stay with the modules that use them
std::vector<std::uint8_t> withStateControl (const std::vector<std::uint8_t>& blob, int index, int raw);
std::string stateControlText (int index, int raw);
// the state control of module position m's setting s (0…8) or module control c (0…48 but 36…38), −1 = none
int stateControlIndex (int module, int setting);
int stateControlOfControl (int module, int control);
// Module_x64's names: the distortion algorithms (0…17), the filter types (0…21), the cabinet list (0…58; names that
// start with "-" are the list's headings)
const char* algorithmName (int algorithm) noexcept;
const char* filterTypeName (int type) noexcept;
const char* impulseName (int impulse) noexcept;

// --- Round 190zz-A (190zv decision O4): FL's module bar and peak meters ------------------------------------------------
// Distructor_x64.dll's editor (REA, NOTES of round 190zz-A): under each module column a bar ◀ ⚙ ▶.
//  - ◀ / ▶ swap the column's module with the previous / next column's (column 1's ◀ with column 4, column 4's ▶ with
//    column 1), only when both hold a module. The modules are the processing order, so the order of processing changes;
//    each module keeps its FL parameter block (State::order).
//  - ⚙ on a module: "Remove" (FL asks first); on an empty column: "Add" Distortion / Filter / Chorus / Speaker (the new
//    module goes to the first empty column). The modules after a removed one move one column left.
// The slot parameters In / Mix / Out (3m…3m+2) belong to the column: the editor moves them with the modules
// (swapColumnParams / removeColumnParams).
// One more state control after the modules' (index maxModules · stateControlsPerModule): SHOW PEAKMETERS (0 / 1).
constexpr int metersControl = maxModules * stateControlsPerModule;
int neighbourColumn (int column, bool right) noexcept;            // the column ◀ / ▶ swaps with (wrapping)
bool canSwap (const State& s, int a, int b) noexcept;              // both columns hold a module, a ≠ b
std::vector<std::uint8_t> withModulesSwapped (const std::vector<std::uint8_t>& blob, int a, int b); // unchanged when it cannot
std::vector<std::uint8_t> withModuleRemoved (const std::vector<std::uint8_t>& blob, int column);
std::vector<std::uint8_t> withModuleAdded (const std::vector<std::uint8_t>& blob, ModuleType kind); // at the first empty column
// FL's reassignment of the parameter blocks after the columns change (the plug-in's own rule): each column that still holds
// a module of `before` keeps that module's block; the blocks left free go to the empty columns, from the right.
// beforeIds / afterIds: an identity per column (−1 = empty); beforeBlocks: the blocks before
std::array<int, maxModules> reassignBlocks (const std::array<int, maxModules>& beforeIds, const std::array<int, maxModules>& beforeBlocks,
                                            const std::array<int, maxModules>& afterIds) noexcept;
// the column whose FL parameter block is `block` (FL automation of parameter block · 49 + c goes to it); −1 = none
int columnOfBlock (const State& s, int block) noexcept;
// FL's parameter of a slot parameter In / Mix / Out (3c + j: block of column c · 49 + 36 + j) and back (−1 = none): FL's
// automation follows the module's block, the slot parameters belong to the column
int flParamOfSlotParam (const State& s, int slotParam) noexcept;
int slotParamOfFlParam (const State& s, int flParam) noexcept;
// the FL state for an .flp of an edited slot: the blob's FL state with each column's In / Mix / Out (slot parameters, 0…1)
// written into its module's controls 36…38 (FL's 0…10000) and the clipper (slot parameter 12); empty = not a Distructor blob
std::vector<std::uint8_t> flStateOf (const std::vector<std::uint8_t>& blob, const float* params);
void swapColumnParams (float* params, int a, int b) noexcept;
void removeColumnParams (float* params, int column, int columns) noexcept; // the columns after it move left; the last: defaults

// The five peak meters (FL: input, then each column's module output; L and R): the effect measures them only while an
// editor asks (PeakView::want), into peak[2k + c] as the highest |sample| since the editor last took them (exchange 0)
struct PeakView
{
    static constexpr int meters = maxModules + 1;
    std::array<std::atomic<float>, 2 * meters> peak {};
    std::atomic<int> want { 0 }; // blocks left to measure (the editor tops it up each frame; the audio thread counts down)
};
PeakView* peaksOf (Effect* fx) noexcept; // nullptr: not a Distructor
// FL's meter law (the scale 0…39 dB): the height fraction of level a (linear; 1 = 0 dB at the top) and back
float meterFraction (float level) noexcept;
float meterLevel (float fraction) noexcept;

// One module (FL's Module_x64 instance): prepare(), then process() in place. Stereo interleaving is not used:
// left/right buffers.
class Module
{
public:
    Module();
    ~Module();
    Module (const Module&) = delete;
    Module& operator= (const Module&) = delete;
    // stateRate: the host rate the module saw when its state was loaded, if different (the processors keep the
    // coefficients computed then; only the DC blocker and the chorus follow a later rate change). 0 = sampleRate.
    void prepare (double sampleRate, int maxBlock, double stateRate = 0.0);
    void set (const ModuleState& s); // a newly loaded state (as FL's state load: smoothers start from rest)
    // round 190ym: FL builds the plug-in with its four default modules (distortion, filter, chorus, amp/cabinet) and then
    // loads the state; a chorus that is not the default chorus (any slot but the third) gets a new processor whose time
    // knob, set after the processor's own rate set-up, crossfades from its initial time (keep-pitch fade, 0.1 s).
    // Call before set(); off (the default) = the processor set up at once, as before
    void setFreshChorus (bool fresh) noexcept;
    // round 190zf: the chorus is the default plug-in's own (third slot): FL built it with Module_x64's initial knobs and
    // set it up (44.1 kHz, then the host rate) before the state's knobs arrive, so a new time crossfades from the
    // default time (keep-pitch fade, 0.1 s). Call before set(); off (the default) = as before
    void setDefaultChorus (bool on) noexcept;
    void process (float* left, float* right, int n) noexcept;
    void processInterleaved (float* lr, int n) noexcept; // L, R pairs
    void setGains (int in, int mix, int out) noexcept;     // the module's controls 36…38 (FL's raw values)
    const ModuleState& state() const noexcept;
    // Round 190zk (H1): the module's part of Engine::rest (DistructorFx.cpp)
    bool restTest() const noexcept;
    bool restChorus (int n) noexcept;
    bool hasChorus() const noexcept;
    void restDo (int n) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

class Engine
{
public:
    Engine();
    ~Engine();
    void prepare (double sampleRate, int maxBlock, double stateRate = 0.0);
    void set (const State& s);
    // round 190ym: FL's start-up of the modules a state brings in (see Module::setFreshChorus); off by default
    void setFlStartUp (bool on) noexcept;
    // round 190zf: the third slot's chorus starts from the default plug-in's set-up (Module::setDefaultChorus); off by default
    void setDefaultChorus (bool on) noexcept;
    void process (float* left, float* right, int n) noexcept; // FL processes blocks of ≤ 512 frames
    // round 190zz-A: the same, raising peaks[2k + c] to the block's highest |sample| at meter k (0 the input, k the
    // output of column k − 1; c = L, R), as FL's plug-in measures them; the sound is the same
    void process (float* left, float* right, int n, float* peaks) noexcept;
    // Round 190zk (H1): the effect's sleep in silence: n samples of zeros when every module can rest (each has had only
    // zeros in and out since it was made, its glides settled, nothing moving with time but what it carries on);
    // false: nothing changed, run process()
    bool rest (int n) noexcept;
    void reset();
    // the slot parameters (see effectParams) on the running engine: module gains and the clipper
    void setControls (const float* params) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

std::unique_ptr<Effect> make (const std::vector<std::uint8_t>& state);
} // namespace lynx::distructor
