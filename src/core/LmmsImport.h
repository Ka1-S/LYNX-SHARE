#pragma once

// LMMS project import (round 190tx, issue #362, queue 0.1.34 item 9; format notes: docs/analise/REA_rodada190tx.md).
// Clean-room: the reader is written from LMMS project files (the demos LMMS 1.2.2 and 1.3.0-alpha.2 ship, projects made
// for this round and rendered with `lmms render`) and from the meaning of the attributes; no LMMS code is used. LMMS is
// GPL-2; nothing of it is in LYNX.
//
// A .mmp is the project's XML; a .mmpz is the same XML zlib-compressed behind a 4-byte big-endian length. Both LMMS
// generations are read: 1.2 ("multimedia-project" / "lmms-project" version "1.0": pattern, bbtrack, bbtco, fxmixer,
// fxchannel, fxch, automationpattern, sampletco) and 1.3 (integer versions: midiclip, patterntrack, patternclip, mixer,
// mixerchannel, mixch, automationclip, sampleclip, step notes of type 1). The project becomes a LYNX song the way an
// .flp or an .als does (same pipeline: samples, plugins, the import report and the Missing files window):
//  - tempo, time signature, master volume and master pitch (the head's values, or their automation);
//  - every Song Editor track is a Playlist row in its order. An instrument track is a channel; its clips are patterns
//    (identical clips share one) placed on its row. A sample track's clips are audio clips on its row;
//  - the Beat/Bassline editor (Pattern editor in 1.3): its tracks are channels; each Beat/Bassline track is a pattern
//    with the notes of every channel's clip of that number, and its clips on the Song Editor repeat it at its length;
//  - automation clips on the instrument / sample track volume, pan and pitch, the mixer channel volume, the tempo and
//    the master volume become LYNX automation clips on the same row; other targets are listed in the report;
//  - instruments: TripleOscillator → 3x Osc (waves, volume / pan / coarse / fine / stereo detune / stereo phase, AM; the
//    volume envelope and filter of the track as 3x Osc's channel envelope and filter), AudioFileProcessor → Sampler
//    (start / end, loop, ping-pong as a loop, reverse, amplification, the track's envelope and filter), Kicker → LYNX
//    Kick, SF2 Player → LYNX Soundfont, VeSTige → the VST plugin (found by name / file, like an .flp's), anything else →
//    an empty Sampler channel named after it and a line in the report;
//  - the FX mixer → inserts with their volume, mute, sends and route to the Master; an instrument track's own effects
//    get an insert of their own in front of its mixer channel. Effects with a clear LYNX equivalent (Amplifier, Stereo
//    Matrix) are converted, VST effects become the plugin; LADSPA / LV2 / the rest are listed in the report.
// JUCE-free (tests: tests/Lmms190txTests.inc).

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/FlPluginDb.h"
#include "core/FlpImport.h"
#include "core/Song.h"

namespace lynx
{
struct LmmsImportOptions
{
    // projectFolder, fileExists, relocations, report, sampleSeconds, saveEmbedded (an embedded sample's WAV), as an .flp's
    FlpImportOptions common;
    // LMMS's own data folders (the folder that holds "samples", e.g. /usr/share/lmms), searched in order for the factory
    // samples ("drums/kick01.ogg", "factorysample:..."); then the user's LMMS folders (~/lmms, Documents/lmms), for
    // "userprojects:" / "usersample:" paths and samples saved relative to the working folder
    std::vector<std::string> dataRoots;
    std::vector<std::string> userRoots;
};

struct LmmsImportSummary
{
    std::string creatorVersion; // e.g. "1.2.2", "1.3.0-alpha.2"
    int fileVersion = 0;        // 1.3's integer file version (0: a 1.x "1.0" file)
    int tracks = 0, instrumentTracks = 0, sampleTracks = 0, automationTracks = 0, patternTracks = 0;
    int channels = 0, patterns = 0, clips = 0, notes = 0, automations = 0, inserts = 0;
};

// Whether `name` ends with .mmp or .mmpz (any case); the extensions as "mmp;mmpz" and "*.mmp;*.mmpz".
bool isLmmsFileName (const std::string& name);
const char* lmmsExtensions() noexcept;
const char* lmmsWildcards() noexcept;

// The project's XML text from a .mmp's or a .mmpz's bytes; nullopt + `error` when it is neither.
std::optional<std::string> lmmsProjectXml (const std::uint8_t* data, std::size_t size, std::string* error = nullptr);
// The LMMS version that saved the project ("1.2.2"); "" when the bytes are not an LMMS project (the Browser's details).
std::string lmmsCreatorVersion (const std::uint8_t* data, std::size_t size);

// The project as a LYNX song, or nullopt with `error` (not an LMMS project, damaged, an LMMS preset rather than a song).
std::optional<Song> importLmms (const std::vector<std::uint8_t>& fileBytes, const LmmsImportOptions& options = {}, std::string* error = nullptr,
                                LmmsImportSummary* summary = nullptr);

// The project's VST plugins (no import): for the targeted scan before an open, as flpForeignPlugins for an .flp.
std::vector<FlpPluginUse> lmmsForeignPlugins (const std::vector<std::uint8_t>& fileBytes);

namespace lmms
{
constexpr int ticksPerQuarter = 48;            // LMMS's tick: 1/48 of a quarter note in every meter
constexpr int tickScale = ppq / ticksPerQuarter; // LYNX ticks per LMMS tick (20)
// The MIDI key LYNX plays for LMMS key `key` on a track whose base note is `baseNote`: LMMS sounds key k at
// 440 Hz · 2^((k − base) / 12) (1.2's default base 57, 1.3's 69: the difference is what plays), so A4 = MIDI 69.
int midiKey (int key, int baseNote) noexcept;
// LMMS's note / track volume (percent, 100 = unity, linear gain) as a LYNX velocity under FL's Init.Vol law
// ((11^(1.28 v) − 1) / 10, unity at 100 / 128): the law the 3x Osc and the imported Samplers use.
float flLawVelocity (double percent) noexcept;
// A linear gain as the Levels adjustment's volume multiplier (0…2, levelAdjustGain's inverse; 1 = unity)
float levelMultiplier (double gain) noexcept;
// LMMS's envelope knob (0…2, its "time" knobs) in seconds: 5 · v²
double envelopeSeconds (double knob) noexcept;
// The top of LMMS's cutoff envelope: the cutoff plus amount · |amount| · 6000 Hz (kept in 20 Hz…20 kHz)
double cutoffPeakHz (double cutoff, double amount) noexcept;
// Round 191h-B (audit G-lmms b3400d): caps Eq (Tim Goetze's 10-band octave equaliser, LMMS's most used LADSPA EQ) —
// ten parallel band-passes at 31.25 Hz · 2^i (Q 1.414), each times its gain and a flatness trim, summed — as its
// response (dB) at `hz`; `bandDb` = its ten band gains (−48…+24 dB)
double capsEqResponseDb (const std::array<double, 10>& bandDb, double sampleRate, double hz) noexcept;
// LYNX's Parametric EQ (7 bands, LYNX law) fitted to that response: least squares on a log grid over 31 Hz…16 kHz, both
// curves floored at −30 dB (deeper cuts count as −30), greedy band placement then a coordinate refinement. `rmsDb` /
// `maxDb`: the error left on the grid (optional).
EffectParams capsEqOnParametricEq (const std::array<double, 10>& bandDb, double* rmsDb = nullptr, double* maxDb = nullptr);
// Round 191h-B (audit G-lmms 4e2063): LMMS's Kicker sweeps f = end + (start − end)(1 − (t / L)^slope) and plays at
// 1 − (t / L)^env until its length L; LYNX's Kick (its DSP unchanged) at min + (max − min) e^(−ln 1000 · t / Tp) and
// e^(−ln 1000 · t / Ta). `kickerOnKick` fits max / min / Tp (the sweep, in cents weighted by Kicker's level) and Ta (the
// level in dB, floored at −60) over the first 400 ms, within the Kick's ranges, from round 190tx's mapping (matched where
// Kicker has fallen 20 dB) — so the fit is never worse than it. `onePitch` (start and end from the note): the level only.
struct KickerFit
{
    double maxHz = 0.0, minHz = 0.0, pitchDecayMs = 0.0, ampDecayMs = 0.0;
    double sweepCents = 0.0, levelDb = 0.0;             // the fit's RMS error
    double sweepCentsBefore = 0.0, levelDbBefore = 0.0; // round 190tx's mapping's
};
KickerFit kickerOnKick (double startHz, double endHz, double lengthMs, double env, double slope, bool onePitch);
} // namespace lmms
} // namespace lynx
