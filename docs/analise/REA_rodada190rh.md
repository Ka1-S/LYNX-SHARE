# Round 190rh — FL's native engines without FL Studio installed (QUEUE-0.1.33 item 78)

Owner, 2026-11-25: "It makes no sense to have everything if people can only use it when they've installed FL." LYNX's
engines were rebuilt long ago; what was missing without FL is the data some of them read at run time, and a start state.

Clean-room rules of this round: nothing of FL's (tables, cycles, recordings, impulses, presets) is copied, converted,
resampled, fitted, embedded or shipped. LYNX's sets are computed from textbook formulas and public literature, cited per set.
Constants come from there, not from FL's stored data. The one thing adjusted is a level per set, from **rendered audio** (a
held note through the engine, whose output with FL's data is the plugin's: earlier rounds' EXEC checks); a spectrum tilt would
be allowed from the same audio and is left at the textbook value so far. Bank presets are designed for LYNX on the
documented state layouts; no FL preset file was read for them.

(The first version of three sets in this round, before review, had constants chosen while looking at the stored data. They
were thrown away and the sets rebuilt as described here; nothing of them is in the code.)

## 1. Which set a channel plays (`core/NativeData.h`)

`ChannelDef::samplePath` is FL's file, or `lynxdata:<engine>/<revision>` = LYNX's own set. Loading or saving never changes
it. FL's file not where the project says: the same file of this computer's installation (`locate`: from
`Plugins\Fruity\` on, names ignoring case, never outside the installation's folder); else LYNX's own set plays, the
project keeps FL's path and the channel window says so. The channel ▸ menu switches between the two sets (undoable).

Cases: shared sessions and packages (`SessionPack::confine`) keep reserved paths and re-root FL data files to the
receiver's installation; remote document edits may name a reserved path (it is no file); a copy for a release before
this one gets a report line (the channel is silent there); `.flp` export is unchanged (these paths are never written).

## 2. Transistor Bass — own "303 Pulse" cycles, revision 1

What FL has: 57 + 55 single cycles in the engine DLL (REA_rodada57 §2.3). What LYNX computes (`bassPulseCycles`): one cycle
per semitone from C0, 192 kHz × 57 and 44.1 kHz × 55, so the engine's "shortest cycle longer than the period" selection
works alike.

- Shape: Open303's TB-303 square (R. Schmidt, `rosic_MipMappedWaveTable.cpp`, `fillWithSquare303`, MIT licence,
  https://github.com/RobinSchmidt/Open303): −tanh (G·saw + O) with `tanhShaperFactor` = 36.9 dB, `tanhShaperOffset` = 4.37.
  The duty cycle follows from them (about 53 %) and does not move with the pitch. The saw is the engine's own falling
  one, so the two line up when mixed (Open303's phase shift does that for its saw). That one transistor stage saturates on
  the saw, with one slow and one sharp edge, is also how the KVR thread on the square describes it
  (https://www.kvraudio.com/forum/viewtopic.php?p=3732152).
- Sag: a first-order coupling high-pass at 10 Hz in its steady state, the order of the corners used in the Open303 thread
  (https://www.kvraudio.com/forum/viewtopic.php?p=3876764, 10 Hz and 80 Hz). It makes the low notes sag more. Sources say
  the real square's shape depends on the charge of a capacitor and so on the pitch, but give no measured law: a duty law
  was not invented.
- Level 0.88, from rendered audio (filter open, the pulse alone, engines V1 / V2, keys 36…84): LYNX's cycles are then within
  −0.7…+0.5 dB on the keys from 60 up and up to 2.3 dB louder below (the pitch dependence that is not modelled).

Engine on FL's cycles vs LYNX's, the bank (44.1 kHz, three notes): the 21 presets without "303 Pulse" bit-identical; the three
with it: level +0.60 / 0.00 / −0.23 dB, residual −9.8 / −11.3 / −4.2 dB. Similar, not the same; the texts say so. None of FL's
128 factory programs uses the mode (REA_rodada57 §2.1).

Bank: 24 presets (`core/TransistorBassBank.cpp`), two with a sequence that follows the played key. The state writer
(`transistorBassWriteState`) now fills the fields around the patch with neutral values of the documented layout (C5, empty
steps, 120 BPM off, no shuffle, zero editor bytes); they followed a saved state before.

## 3. MiniSynth — own oscillator, revision 1

`fallingSaw`: the Fourier series of a falling saw, 1/(πh) and a quarter turn, for the 1024 harmonics the engine takes. Level
0.865 from rendered audio (a held note, three keys: within 0.1 dB). The plugin's own saw is duller than a textbook one (rendered
octave bands: about 5 dB at 4–8 kHz), so LYNX's is brighter; the tilt is not adjusted. The bank's 24 presets, engine on FL's table
vs LYNX's: level −0.6…+3.3 dB, residual −3.9…−12.7 dB (median −10.4). Bank: `core/MiniSynthBank.cpp`, on the .flms layout
(REA_rodada41 §1.1).

## 4. Sawer — own cycle, revision 1

`sawCycle`: a falling saw of 2048 harmonics over 8192 points, faded by a raised cosine. Level 0.507 from rendered audio (the
constructor's defaults, filter open, keys 36…84: about 0.5 dB).

State (DECOMP, the engine's loader `FUN_180034770` and writer `FUN_180034660`, Ghidra): tag + 96 floats + a block of N bytes (N
from the plugin's parameter manager) + a 128-byte name. The loader copies the block only when at least N bytes remain
and the name only when at least 128 do; more than 0x280 bytes is read as a bank with a header. A state that ends after the 96
floats is therefore valid by the loader's code and keeps the constructor's map and "<noname>" (to be confirmed in FL 2026).
Bank: 24 presets (`core/SawerBank.cpp`).
Engine on FL's cycle vs LYNX's, rendered: octave bands 125 Hz…8 kHz within −1.6…+1.8 dB of the plugin's after the level (measured
before the level was rounded, plain saw, five keys); the bank's presets within −0.0…+1.3 dB in level. The waveforms are not
aligned sample by sample (different phases), so a residual says nothing here.

## 5. BassDrum — own table and noises, revision 1

The oscillator table is a sine (1024 points), as a kick oscillator's, at level 0.856 from rendered audio (the bank's kicks). The noises (`drumNoise`) are generated: white noise with a
decay ("LYNX Hiss"), white noise held at 3.7 kHz and 16 steps ("LYNX Crush"), six square waves at the TR-808 cymbal
oscillators' frequencies through a 3 kHz high-pass ("LYNX Metal"; the frequencies are the service notes', as published in K.
Werner, J. Abel, J. Smith, "The TR-808 Cymbal: a Physically-Informed, Circuit-Bendable, Digital Model", ICMC 2014) and noise in
a 1 kHz band under three bursts 10 ms apart ("LYNX Clap", the analogue clap circuits' principle). No constant was taken from FL's
table or samples. (The round's analysis had looked at both; the choice of a sine and of the noises is the textbook one.) A state made with FL's noises plays the one its name suggests (metal, clap, crunch / bit),
else the hiss. Bank: 20 presets (`core/BassDrumBank.cpp`). Differences from FL: the body is close (a sine), noise layers differ.

## 6. GMS — 29 waves, revision 1

`core/NativeWavesGms.cpp`. The file names a preset may ask for are part of the state layout (REA_rodada12); the shapes under
those names are LYNX's: plain waves from their Fourier series, and formants, organ registrations, FM pairs and combs from
formulas. Levels are set by rendered audio. FL's `.wav` folder is used whenever it is there.

## 7. Sytrus, Ogun, Morphine

Sytrus and Ogun need no FL data: only a bank was missing. Morphine's engine needs FL's noise table for its noise section only;
LYNX's is a 16-bit white noise from a linear congruential generator, used when the channel's path says so or FL's file is not
on this computer. All three banks are written from the documented parameter layouts by name, never from an FL preset file.

## 8. Kepler, Kepler Exo — revision 1

Three tables only: the LFO cycle (a triangle), the noise (the 16-bit generator of section 7, level from rendered audio) and the
band-limited impulse rows, which the engine already computed (a 16th-order Butterworth response). Everything else is the engine's own code. FL's power tables are loaded only from known builds; once FL's engine has been
loaded in a process, LYNX's own output can differ in the last bits (the tests allow 1e-4).

## 9. Toxic Biohazard, Fruity DrumSynth Live — revision 1

Toxic's waves 2…32 are families of additive spectra (plain waves, duller saws, organ stops, vowels, bells, combs, rough), all
scaled to one loudness, the mean level from rendered audio. DrumSynth's eighteen waves are the published TR-808 oscillator
frequencies (Werner, Abel, Smith, ICMC 2014), their cowbell pair, and filtered noises; the engine's own table still says where
each one starts and loops.

## 10. BooBass, FL Slayer — revision 1

BooBass: six zones tuned in fourths from E1 (a bass guitar's strings and two more), each a plucked string's partials (position comb, faster decay of high partials), the attack ending on a
whole cycle that the loop carries on. Level from rendered audio.
FL Slayer: picks are short filtered noise bursts; the chord modes use a root, fifth, octave, third, fifth, octave shape along the
neck; the glide lengths are note values. Owner decision D4.

## 11. Effects

Maximus, EQUO, Vocodex, Love Philter, Convolver and Distructor start from states written by `core/NativeSlots.cpp` from the
documented layouts when FL's default preset is not there. Convolver's embedded room is generated noise under an exponential decay.

## 12. FL's data in builds LYNX has not seen

Where a table lies together in one block, `core/DataLocator.h` looks for that block by a hash of its first 32 bytes and accepts it only
with the right length and SHA-256: Kepler, Toxic, Slayer. BooBass is found by its six zone roots and read by the same relative
places with every size checked. DrumSynth is checked by its resource. No FL byte is stored in LYNX; only the hashes are.

## 13. FL Studio's folder (#291)

Settings > Files > FL Studio folder. `LYNX_FL_INSTALL` wins over it. The folder is looked at on a worker thread; a caller on the
message thread waits at most 0.8 s (a project import 15 s), then goes on with what was found last, and the rest follows when the disk answers.
Round 190sn (owner review of 11-25): the status says apart a saved folder that is not there now ("…used again when the drive
is mounted") and one that is there but holds no FL ("Choose the folder FL Studio is installed in"); Browse says the same for
the folder picked.

## 14. Harmor, Autogun, the .flp export, FL 2026's own check

- Harmor: a state written from REA_rodada11 §4.1 / REA_rodada34 §1 / REA_rodada75 §1.1 (part A on, part B present and off, the modules in their
  natural order, 43 articulators, 26 shaping curves, an empty image object with its three plane counts, the global block). FL 2026 refused it at
  first ("Something went wrong ... loading the plugin (Harmor) state"): the three plane counts were missing.
- Autogun: Ogun's state (REA_rodada57) and Ogun's bank, 12 dB louder as far as the level knob goes.
- Kepler Exo: FL keeps the "Kepler-2" engine state in a wrapper (1, 1, size, 0, the state, 68 bytes; REA_rodada167d §1). A state without it
  crashed the plugin in FL 2026. The bank writes the wrapper with 68 zero bytes (their meaning was not decoded; FL loads and plays it), and the
  .flp export leaves out a Kepler Exo state without the wrapper (FL starts its default; the report says so).
- BassDrum and Morphine name their noise by file; LYNX's own noises are taken out of the state on .flp export (FL would ask for a missing file).
- Check: FL64 /R renders every bank preset in FL 2026 (one project per engine) and LYNX renders the same .flp on FL's data; per preset level
  differences over 3 dB were explained by free-running phases (LYNX's own spread over 24 starting points) or the preset was dropped
  (FL-LOAD-TABLE.md in the round folder).

## 15. Cabinets — Hardcore's 20, Distructor's 55 (round 190sn), revision 1

`core/NativeCabinets.h`. FL ships the cabinet impulses as files (Hardcore `Imp\Model A…T.wav`, Distructor
`module\impulses\*.wv`); without them Hardcore's Cabinet menu bypassed the cabinet and Distructor's amp / cabinet module
played dry. LYNX's own impulse is a textbook loudspeaker response, run as RBJ cookbook biquads (R. Bristow-Johnson,
"Cookbook formulae for audio EQ biquad filter coefficients") on a unit impulse, 2048 samples at 44.1 kHz:

- the box's low resonance (a second-order high-pass at 70–120 Hz, Q 0.8–1.4), a mid scoop (350–800 Hz), the cone's
  presence peak (1.8–3.2 kHz), a notch above it (the microphone's comb), a treble shelf at 1.5 kHz and a 12 kHz low-pass;
  five families of corners (closed 1×12, open 2×12, 4×12, small combo, bass-heavy 4×12) are cycled over the models;
- Distructor's microphone distances ("Closest" … "Farther") add three floor / wall reflections that grow with the
  distance; a stereo impulse is two microphones whose notch and reflections lie a little apart.

Three numbers per impulse come from rendered audio: pink noise through FL's impulse, as the effect convolves it (the expected
output of a 1/f spectrum, 20 Hz–20 kHz), gives the level, the balance of the lows (the 125 and 250 Hz octaves against 1 and
2 kHz) and the broad tilt (least-squares slope of the octave levels 500 Hz…8 kHz, dB per octave); a bass shelf at 250 Hz and a
treble shelf at 1.5 kHz are chosen so LYNX's impulse has the same balance and tilt, then its level is matched. Nothing else of
FL's impulses is used; the shape is not fitted to them point by point. FL's files are always preferred when they are on the
computer; a slot whose state carries FL's impulses keeps them.

Quality gate (round 190sn, `scripts/fxparity.py` scores 0–10 against FL's impulse, a distorted guitar part through the cabinet
stage alone): before (no cabinet: what played without FL) vs after (LYNX's impulse). Hardcore: 19 × 2 → 2, 1 × 1 → 2; Distructor's
55: 45 better (1 → 2…4, 2 → 3), 10 equal, none worse. A first version with the level and the tilt only made Hardcore's models A–E worse
(2 → 1: their lows were 8–10 dB off) and was replaced by this one.

## 16. Harmless' and Harmor's rack compressor (round 190sn): not landed

FL keeps one Maximus preset per compressor type (`Harmless\Data\Compression\<n>.fst`, `Harmor\System\Compression\<n>.fst`,
types 1…4); without them the compressor does nothing. Four Maximus states of LYNX's own were written (a soft-knee law,
Giannoulis, Massberg, Reiss, JAES 2012, eq. 4, on Maximus' curve axes; a glue, multiband 2.5:1, multiband 4:1, a maximiser) with
the level per type and instrument from rendered audio. Against FL's presets (both on LYNX's exact Maximus engine, the round's
mix at −22 and −12 LUFS) they scored lower than no compressor at all on most types (e.g. Harmless 1: off 7, LYNX's 4; Harmor 3:
off 6, LYNX's 4; FL's types 1 and 3 barely act at these levels). By the plugin quality gate they were not landed: without FL the
compressor stays off, as before. Making them closer would mean fitting their laws to FL's presets' behaviour, which this
round's clean-room rule leaves out. Owner decision (report).

## 17. FL Keys — "Rhodes", "Grand Piano", "Roto Organ" (round 190sn), revision 1

`core/NativeKeys.h`. FL Keys plays wavetables (.wti + samples) from FL's folder. Without FL (coordinator's decisions of 11-29,
from the owner's D3):
- "Rhodes": the **mda ePiano** by Paul Kellett — its samples (`third_party/mda-epiano/mdaEPianoData.h`, the 2015 source
  release, unmodified) and its keygroups, velocity layers (above 48 / 80), 32 kHz rate, starting level 3 and release law from
  that release's `mdaEPiano.cpp`, under the **MIT** option of its MIT-or-GPL licence. FL's own "Rhodes" wavetable is this data
  (its .wti names "Rhodes (mda ePiano)" and Paul Kellett); the round's test compares the two sample tables (identical, FL's file
  one sample shorter). Nothing is read from FL's files to build it.
- "Grand Piano": an **upright** — VCSL's "Upright Piano, Yamaha", a remaster of VSCO 2 CE's "Upright Nr1", CC0 1.0
  (`third_party/vcsl-upright`, cut by `tools/make_vcsl_piano.py`): 13 notes (C and G, C0…C6 = MIDI 24…96), two layers (VCSL's
  vl2 / vl3, above velocity 80), mono, 6 / 4 / 2.5 s, Ogg Vorbis. Not FL's grand: PLUGINS.md and THIRD_PARTY.md say so.
- "Roto Organ": LYNX's own tonewheel organ — additive partials at the drawbar footage ratios (16' … 1'), a key click (a 3 ms
  noise burst and a 4 ms rise), one loop per zone holding a whole number of cycles of every partial; 15 zones from C1. The
  rotary effect is FL Keys' own Pan/Trem LFO. Level from rendered audio.
"mda Piano" has none. An FM electric piano of LYNX's own, written first, was replaced by the mda data. Bank: 14 presets
(`core/FlKeysBank.cpp`).

## 18. New effects' own starting states (round 190sn)

Round 190rh's neutral states left Maximus', EQUO's and Love Philter's controls with nothing to act on in the no-FL audit.
Measured against FL's own Default presets (on LYNX's exact engines, the round's mix): FL's Default Maximus is itself close to
neutral (190rh's neutral state: 10/10 at −22 LUFS, 5/10 at −12 LUFS). A "useful" start that glued and limited (tried first) scored
3 and 1 and was dropped. Maximus now starts with no compression and every band and the master held under 0 dBFS, the usual
maximiser start: 10/10 at both levels (identical renders; a ceiling on the master only scored 10 and 7, and the bands' controls
still had nothing to act on in the no-FL audit). EQUO and Love Philter keep 190rh's neutral states (flat banks, unit 1 a low-pass), as FL's Default presets are
described (REA_rodada61 §0: flat, no send; FxAudit: unit 1 on, no articulator drawn).
Vocodex's own state takes its contour from the consonants (no sound change while "To mod" and "To noise" are off), so those two
switches act. Saved projects keep the state they were saved with.

Round 190ti (QUEUE 0.1.33 item 43): EQUO's and Love Philter's own starts now have the settings of FL's Default presets,
written by LYNX's code (no bytes of the presets). EQUO: every bank's send level 1 (before 0; a band sends the product of its
bank's and the master bank's cells, so no send cell acted). Love Philter: eight single SVF units with their inputs up (unit
1 on), the shaper's mix at half, pattern envelopes and LFOs as single points (off), the maps on and flat, follower
4096 / 8192, Mod X / Y 512, 2x oversampling. Renders: bit-identical to FL's Default presets on the round's mix at -22 and -12
LUFS (before: EQUO main output identical, its send 0/10; Love Philter 5/10). The strict no-FL audit finds no dead control
in either any more (36 / 45 before). Love Philter's start costs what FL's Default costs (about 5x round 190rh's cheaper
start: 0.23 % of a core). Round 190ti's GATE-190ti.md has the numbers.

## 19. Soundgoodizer without FL (round 190sn)

Without FL's `a…d.dat`, Soundgoodizer plays the approximation of REA_rodada8 (compressor + limiter). Its scores against FL's
presets A–D (amount 600, the round's mix): 2, 2, 4, 4. Four Maximus states of LYNX's own on the exact engine would have to beat
that with only a level taken from rendered audio; they were not written. The approximation stays (and stays out of the Add list
without FL, as before).

## 20. Effect presets (round 190sn)

LYNX's own presets for the FL effects whose settings live in the plugin's state, written from the documented layouts
(`core/EffectBanks190sn.inc`): Maximus 9 (a clean start, glue, loud master, brickwall, low end, vocal, drum punch, parallel,
wide air) and Distructor 6 (two amp / cabinet chains, a clean chorus, a far-room amp, a small box, a fuzz chorus). They show in
the effect window's preset list beside FL's when FL is installed. Nothing is taken from FL's preset files.
