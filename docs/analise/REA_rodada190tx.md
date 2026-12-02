# REA round 190tx: the LMMS project format (.mmp / .mmpz) and its import (issue #362)

Queue 0.1.34 item 9 (issue #362, pixfox-official: "please add support for the .mmpz format from LMMS"). Clean-room: LMMS
is GPL-2, nothing of it is in LYNX. The reader (`src/core/LmmsImport.cpp`) is written from:

- **LMMS's own project files**, read as data: the 42 demo / shorties / tutorial projects LMMS 1.2.2 ships (40 saved by
  1.2.0, one by 1.2.0-rc2, one by 0.4.5) and the same projects saved again by LMMS 1.3.0-alpha.2 (`lmms upgrade`, file
  version 31). They are not in the repository (their licences vary per file); round folder only. **[DATA]**
- **Projects made for this round** (`/mnt/e/lynx-work/lmms_190tx/test/proj/*.mmp`, our own data), rendered by
  `lmms render` of LMMS 1.2.2 and 1.3.0-alpha.2 (official Linux AppImages from github.com/LMMS/lmms releases) as the
  references of the render comparisons (§9). **[RENDER]**
- **The meaning of a few attributes**, checked in LMMS's public sources (1.2.2 release tarball; 1.3.0-alpha.2's
  `DataFile.cpp` upgrade routines and `UpgradeExtendedNoteRange.cpp`): the envelope knob law, the oscillator wave and
  modulation enums, the Kicker's sweep and level curves, the Beat/Bassline clip numbering, the stereo matrix's
  coefficients, the 1.3 tag renames and note-range change. Read for meaning only; no code was copied or translated, and
  the importer's own laws (3x Osc's level and pitch, the Kicker fit) come from renders. **[SRC-MEANING]**

## 1. Container
- `.mmp`: the project's XML text (UTF-8, `<?xml version="1.0"?>` then `<!DOCTYPE lmms-project>`).
- `.mmpz`: a 4-byte **big-endian** length of the uncompressed XML, then a zlib stream (78 9C ...). Every demo `.mmpz`
  inflates to exactly that length. (This is Qt's `qCompress` layout.)
- Root element `lmms-project` (1.0 and later) or `multimedia-project` (0.4.x). Attributes: `type` (`song` for a
  project; `instrumenttracksettings` for an instrument preset `.xpf`, refused), `creator`, `creatorversion`
  ("1.2.0", "1.3.0-alpha.2"), `version`: the string "1.0" for every 1.x file, an **integer** from 1.3 on (the count of
  upgrade steps applied: 22 for 1.3.0-alpha.1.199, 31 for 1.3.0-alpha.2). LYNX treats an integer version as 1.3.

## 2. Head and models
- `<head bpm mastervol masterpitch timesig_numerator timesig_denominator/>`: tempo in BPM, master volume in percent
  (linear gain ×100), master pitch in semitones.
- **Any model** (a knob's value) is saved as an attribute, or, when an automation clip or a controller drives it, as a
  child element of the same name with `value` and `id` (`<vol value="100" id="5001" scale_type="linear"/>`;
  `<bpm value="120" id="7001"/>` inside `<head>`). Automation clips name their targets by that id (§6). The importer
  reads every value through one helper that takes either form and remembers the id.

## 3. The song
- `<song>` holds `<trackcontainer type="song">` (the Song Editor's tracks, in order), the mixer (`<fxmixer>` in 1.2,
  `<mixer>` in 1.3), window states (`pianoroll`, `automationeditor`, `ControllerRackView`), `<projectnotes>` (Qt rich
  text in CDATA), `<timeline lp0pos lp1pos lpstate/>` (loop points, on/off) and `<controllers>` (LFO / MIDI / peak
  controllers). In 1.2 the song's global automation track (type 6, hidden) sits next to the track container.
- Track `type`: 0 instrument, 1 Beat/Bassline (1.3: "Pattern"), 2 sample, 5 automation, 6 hidden (global)
  automation. Common attributes `name`, `muted`, `solo`.
- **Ticks:** 48 per quarter note in every meter (a 4/4 bar is 192). LYNX's 960 PPQ = × 20 exactly.

## 4. Instrument tracks
- `<instrumenttrack vol pan pitch basenote fxch usemasterpitch pitchrange ...>`: `vol` 0–200 % (linear), `pan` −100…100
  (LMMS's linear balance: the far side falls to 0, the near side stays at 1), `pitch` in cents, `fxch` the mixer channel
  (1.3: `mixch`). Children: `<instrument name="...">` with the instrument's own element, `<eldata>` (the sound
  shaping, §4.2), `chordcreator`, `arpeggiator`, `midiport`, `<fxchain>` (the track's own effects, §7).
- **Clips:** `<pattern pos len muted name steps type>` (1.3: `<midiclip>`) with `<note pos len key vol pan/>`; `pos`
  relative to the clip; `vol` 0–200 % (linear), `pan` −100…100. Notes at or past the clip's length do not play (1.3
  render; 1.2.2 still plays a note exactly at the end, a boundary case). A note can carry `<detuning>` with an
  automation clip (a pitch bend over the note).
- **Step notes:** 1.2 writes a step of the Beat/Bassline editor as `len="-192"`; 1.3 rewrites them as `len="12"
  type="1"` (a "Step" note). LMMS 1.2.2 plays such a note for the volume envelope's predelay + attack + hold + decay time
  (1.5625 s at the default knobs), whatever the instrument [SRC-MEANING: the instrument's own "beat length" method of
  AudioFileProcessor is not an override in 1.2.2, so the envelope time is used]; 1.3 plays an AudioFileProcessor step to
  the sample's end. The importer gives a step note that length in ticks at the song's tempo.
- **Keys:** LMMS sounds key k at 440 Hz · 2^((k − base)/12) (+ the track's pitch). 1.2's default base note is 57; 1.3
  (file version ≥ 20) moved notes and base notes 12 up (`upgrade_extendedNoteRange`; except notes of MIDI-based
  instruments, ZynAddSubFX / VeSTige / LV2 / Carla, whose notes keep their keys while the base note moves: 1.3 changed
  how those instruments take the key: 1.2 sent such a key k as MIDI k, an octave under the other instruments, and the
  upgrade keeps that sound; the importer plays a 1.2 file's VeSTige notes as MIDI k − base + 57 [SRC-MEANING, inference:
  no VST was rendered]). The difference key − base is what plays for every other instrument in both: the importer uses MIDI =
  key − base + 69 (A4 = 69), and 3x Osc one octave lower (its C5 = MIDI 60 sounds 523 Hz; RENDER test t1).

### 4.1 Instruments seen in the demos
AudioFileProcessor 322, ZynAddSubFX 147, TripleOscillator 70, Kicker 58, LB302 18, SID 12, BitInvader 12, sfxr 3,
FreeBoy (papu) 2, Organic 1, Vibed 1. (1.3 adds Monstro, Watsyn, Xpressive, SlicerT and others to the possible names.)

- **TripleOscillator** (`<tripleoscillator>`), per oscillator i = 0…2: `vol{i}` 0–200 % (absolute, default 33.3),
  `pan{i}`, `coarse{i}` semitones, `finel{i}` / `finer{i}` cents of the left / right channel, `phoffset{i}` and
  `stphdetun{i}` degrees (the left channel starts at phoffset + stphdetun, the right at phoffset), `wavetype{i}` (0 sine,
  1 triangle, 2 saw, 3 square, 4 Moog saw, 5 exponential, 6 white noise, 7 user wave in `userwavefile{i}`), and
  `modalgo1` / `modalgo2`: how oscillator 1 combines with 2, and 2 with 3 (0 PM, 1 AM, 2 mix (default), 3 sync, 4 FM).
  1.3 adds `useWaveTable{i}`.
- **AudioFileProcessor** (`<audiofileprocessor src sframe eframe lframe looped amp reversed stutter interp>`):
  `sframe` / `eframe` / `lframe` are fractions 0…1 of the sample (start, end, loop start), `looped` 0 off / 1 loop /
  2 ping-pong, `amp` %. `src` is relative to LMMS's factory samples folder (`drums/kick01.ogg`), absolute, or (1.3)
  prefixed `factorysample:` / `userprojects:`. 112 of the 321 demo samples are DrumSynth patches (`.ds`), which LMMS
  renders itself.
- **Kicker** (`<kicker startfreq endfreq decay dist distend gain env noise click slope startnote endnote>`): a sine
  sweeping from startfreq to endfreq as end + (start − end)(1 − (t/L)^slope) over L = decay ms, at level
  1 − (t/L)^env, through a soft clipper; startnote / endnote take the note's frequency instead.
- **Sf2 Player** (`<sf2player src bank patch gain reverbOn chorusOn ...>`), **VeSTige** (`<vestige plugin="...dll">`).

### 4.2 Sound shaping (`eldata`)
`<eldata fwet ftype fcut fres>` and three envelope/LFO blocks `elvol`, `elcut`, `elres` (`pdel att hold dec sustain
rel amt` + LFO `lpdel latt lspd lamt lshp x100`). Times: a knob value v (0…2) lasts 5 · v² seconds; the decay is
5 · (dec · (1 − sustain))²; segments are linear; the envelope acts when `amt` ≠ 0 (older files: `sus`, reversed).
The volume envelope's level is **squared** before it scales the sound [SRC-MEANING, confirmed by RENDER: test t2's
sustain 0.6 sits 8.8 dB = 0.6² under the peak]: the import writes FL's sustain as s², the segments stay FL's curves.
`ftype`: 0 low-pass, 1 high-pass, 2 / 3 band-pass, 4 notch, 5 all-pass, 6 Moog, 7 2× low-pass, 8–13 RC 12 / 24 dB
LP / BP / HP, 14 vocal formant, 15 2× Moog, 16–19 SV LP / BP / HP / notch, 20 fast formant, 21 tripole; `fcut` Hz,
`fres` Q. In the demos, 38 of 70 TripleOscillators use the volume envelope with the filter.

## 5. Beat/Bassline editor (1.3: Pattern editor)
- Every type-1 track is one Beat/Bassline; their **shared** container is saved inside the **first** one:
  `<bbtrack><trackcontainer type="bbtrackcontainer">` (1.3: `<patterntrack>`, `patternstore`), holding ordinary
  instrument tracks. The k-th clip of each inner track **in the file's order** is that track's part of Beat/Bassline k
  (the clips' positions are k · bar, kept in step by LMMS when Beat/Basslines are reordered) [SRC-MEANING].
- A Beat/Bassline lasts its longest part rounded up to whole bars. Its Song Editor clips `<bbtco pos len muted/>`
  (1.3: `<patternclip>`) play it from its start and repeat it over their length.

## 6. Automation
- `<automationpattern pos len name prog tens mute>` (1.3: `<automationclip>`) with points `<time pos value/>` (1.3:
  `outValue` too: the value jumps there) and targets `<object id="..."/>` (several are allowed). `prog`: 0 discrete,
  1 linear, 2 cubic Hermite. Points are relative to the clip; values in the target's own units. A linear ramp is
  linear in those units (a volume in percent: linear in gain); LYNX's volume values are not, so the import adds a point
  every 1/16 beat inside a linear volume ramp (at most 64 a segment).
- 1.3 moved the hidden global track's clips (tempo, master volume / pitch) onto ordinary automation tracks
  (`upgrade_noHiddenAutomationTracks`).

## 7. Mixer and effects
- `<fxmixer>` / `<fxchannel num name volume muted soloed>` (1.3: `<mixer>` / `<mixerchannel>`), channel 0 = Master;
  `volume` linear; `<send channel amount/>` (amount linear) — a channel with no send to 0 does not reach the Master.
  LMMS before 1.1 saved its 64 fixed channels (Greshz-CoolSnip, 0.4.5).
- `<fxchain enabled numofeffects>` holds `<effect name on wet gate autoquit>` with the effect's controls element; LADSPA
  effects name their library and plugin in `<key><attribute name="file"/><attribute name="plugin"/></key>`, controls as
  `ladspacontrols` / `portNN`. In the demos 107 different LADSPA plugins (CAPS, Calf, TAP, CMT, SWH) and the LMMS
  effects Stereo Matrix 47, Equalizer 46, Amplifier 24, Waveshaper 16, Spectrum Analyzer 10, Dual Filter 9 and a few
  others. Stereo Matrix: out L = l-l · L + r-l · R, out R = l-r · L + r-r · R; Amplifier: volume %, pan, left %, right %.

## 8. Mapping to LYNX (what `importLmms` does)
| LMMS | LYNX |
|---|---|
| head bpm, time signature, mastervol, masterpitch | song tempo, meter, the Master fader (× the Master channel's volume), master pitch (cents) |
| Song Editor track | a Playlist row each, in order (muted / solo: row mute, report) |
| instrument track | a channel (unity knob; the level on the Levels adjustment volume, up to 1200 %), its mixer channel; clips → patterns (identical clips share one), clips at pos × 20 |
| track's own effect chain | an insert of its own routed into the track's mixer channel |
| Beat/Bassline container tracks | channels; Beat/Bassline k → one pattern with every track's k-th clip; its clips repeated at its length |
| sample track clips | audio clip channels (one per file and row; the track's level and pan), audio clips (1.3's `off`, `reversed`) |
| automation clip on track vol / pan / pitch, mixer volume, master volume, tempo | automation clips (channel Levels volume / pan / pitch knob, insert fader, Master fader) on the same row; tempo → tempo markers; jumps (outValue) as two points; discrete → Hold, linear → Single curve, cubic → Smooth |
| TripleOscillator | 3x Osc: shapes (Moog saw → saw, exponential → rounded saw: approximated), coarse, fine (left), stereo detune (right − left), stereo phase (−stphdetun/360 · 128), pan; levels as 3x Osc's mix shares, their sum on the channel level; modalgo2 = AM → osc 3 AM; under PM, sync or FM the modulating oscillators are left out (their level is not heard in LMMS) and the carrier plays unmodulated (report); the volume envelope and filter in 3x Osc's channel snapshot (FL's envelope record: delay, attack, hold, decay, sustain, release; filter type → the nearest biquad, cutoff / Q on Mod X / Mod Y); the cutoff envelope on Mod X up to LMMS's top (cutoff + amount · |amount| · 6000 Hz; approximated) |
| AudioFileProcessor | Sampler with FL's velocity law: region, loop points from lframe (ping-pong → forward), reverse, amplification (Gain ±24 dB, the rest on the level), the sample at its pitch on the base note (pitch −9: MIDI 69 → root C5), the volume envelope as FL's envelope record, the filter; envelope off → a 128-frame release, gated |
| Kicker | LYNX Kick: Max / Min freq (from-note → the channel's most used key), Freq / Amp decay fitted at LMMS's −20 dB points, Level 70 % (§9) |
| Sf2 Player | LYNX Soundfont with the font, bank and program |
| VeSTige, VST effects | the VST plugin by name and file (PluginRef::foreign, resolved like an .flp's); its state is not carried |
| other instruments | an empty Sampler channel "Name (Instrument)" + a report line |
| Amplifier, Stereo Matrix | LYNX's Utility (gain 0 dB, the matrix) |
| LADSPA Fast Lookahead Limiter (SWH 1913, bundled with LMMS) | LYNX's Limiter (input gain ≥ 0 dB, limit −12…0 dB, release); a negative input gain on a Utility in front |
| arpeggiator, chord stacking | the channel's arpeggiator (direction, range, step time at the song's tempo, gate); the "octave" chord as the notes copied on the octaves above; other chords: report |
| LADSPA / LV2 / other LMMS effects, Spectrum Analyzer, Peak Controller | report (dropped / left out) |
| controllers, note detuning, envelope LFOs, resonance envelope, solo, DrumSynth `.ds` samples, embedded samples | report |
| project notes, loop points | project info comments, the Playlist's loop |

Note velocities: LMMS's note volume is a linear gain; LYNX's 3x Osc and the imported Samplers take FL's Init.Vol law,
so the velocity is v = ln(10 g + 1) / (1.28 ln 11) (100 % = 100/128); the Kick and Soundfont channels take g directly.

## 9. Render comparisons (LYNX `--export` vs `lmms render`, 44.1 kHz)
Filled from `/mnt/e/lynx-work/lmms_190tx/test/compare.txt`; see the HANDOFF for the table.

## 10. Not done / follow-ups
- DrumSynth `.ds` samples (35 % of the demo samples) are silent: LMMS renders them with its own DrumSynth engine.
- ZynAddSubFX (the second most used instrument), LB302, BitInvader, SID and the other LMMS synths: empty Samplers.
- LADSPA effects (CAPS / Calf / TAP / CMT): LYNX hosts no LADSPA; most have a LYNX counterpart that a per-plugin
  mapping could take (Calf Reverb → Reeverb 2, CAPS Eq → Parametric EQ...).
- Envelope LFOs, the resonance envelope, chord stacking with chords other than "octave" (LMMS's chord table), note
  pitch bends, LMMS controllers.
- 3x Osc's biquad Q tops out near 4.4: LMMS's resonant filters (Q up to 10, Moog, 24 dB types) play softer and brighter.
