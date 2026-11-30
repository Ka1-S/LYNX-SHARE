# Round 190sx — SoundFont presets in DirectWave, .gig release triggers / key switches / compression, unprotected Kontakt instruments (issue #149)

> Clean-room. **[DEC]** FL 2026's own DirectWave (`Plugins/Fruity/Generators/DirectWave/DirectWave_x64.dll`, the analysed
> Ghidra project of round 72, read-only headless runs), **[EXEC]** FL 2026 itself (live session 2026-11-29 23:08–23:11
> under the GUI + FL locks, our own copy of round 190hz's `dw_base.flp`, FL's saves of the imports), **[SPEC]** format
> descriptions written for this round by a separate spec writer from public sources (ConvertWithMoss, LGPL-3.0, for
> Kontakt; libgig and LinuxSampler, GPL, for GigaStudio) — the implementation was written from those descriptions only,
> no code of either project was read by the implementer or taken. Facts in our own words. Work folder:
> /mnt/e/lynx-work/formats149_190sx (rea/ decompiles, fl/ the FL session, spec/ the descriptions).

## 1. SoundFont presets as DirectWave programs

### 1.1 What FL's DirectWave does [DEC 0x18001e960, 0x180021d60]

DirectWave's "Open program / bank..." picks the loader by extension (0x18001e960): `.dwp`, `.dwb`, `.sf2` (0x180021d60),
`.akp`, `.mod`, `.sfz` (0x1800205c0) and one converter (0x180017420) for `.gig .exs .rex .rcy .rx2 .kit .kt2 .kt3 .nki
.nkm .pgm .sxt .krz .k25 .k26`, which reads an intermediate instrument stream ("INST" chunks), not the native files.

The `.sf2` loader parses the hydra, asks for presets (a list dialog; a font with one preset is taken at once) and fills
consecutive programs from the current MIDI slot's program on. For each preset zone it takes the **preset velocity
range only** (every other preset-level generator, the preset key range included, is ignored) and for each **instrument
zone that has a sample** (the instrument's global zone is **ignored**) it makes one zone:

| SoundFont | FL's DirectWave zone |
|---|---|
| sample (16-bit; with `sm24` 24-bit), start / end with the address offsets (+ coarse ×32768) | the audio as floats (bits 32), frames = end − start, channels 1, the sample rate, ticks from the length |
| sample name | zone name |
| original pitch (< 128) | root; 255 (unpitched) → key tracking 0 |
| pitch correction | fine (cents) — replaced, not added, by a `fineTune` generator |
| loop start / end (+ offsets, when they keep start ≤ end) − start | loop A / B, clamped to the sample |
| (no `sampleModes`) | **Forward when loop A > 8**, else Disabled |
| `sampleModes` 0 / 1 / 3 | **One-Shot (A 0, B = frames)** / Forward / Sustained; Disabled when A and B are both 0 |
| `keyRange`, `velRange` (instrument; else the preset's velocity range) | key and velocity range |
| `overridingRootKey` | root |
| `pan` (0.1 %) | zone pan = pan / 1000 + ½ |
| `exclusiveClass` | exclusive group ("Mute") |
| `coarseTune`, `fineTune` | semitones, cents |
| `scaleTuning` | key tracking |
| `attackVolEnv`, `decayVolEnv`, `releaseVolEnv` (timecents tc) | amp A / D / R = clamp(tc + 10000, 0, 20000) / 20000 |
| `sustainVolEnv` (cB) | amp S = (1440 − cB) / 1440 |
| `initialAttenuation` (cB) | **the amount of matrix slot 1 (Note Velocity → Voice Gain)** = (1440 − cB) / 2880 + ½ |
| — (no override and the root is 60) | root = the zone's low key (FL's own rule) |

Not read at all: the global zone, preset-level generators other than the velocity range, the filter (fc / Q), both
modulation envelopes and LFOs, the volume envelope's delay and hold, reverb / chorus sends, modulators. After the
import FL warns that the sounds are lost on saving unless "Monolithic mode" is on or the program is saved; "Save as..."
writes the samples as WAV files in a folder named after the `.dwp`.

### 1.2 Checked live [EXEC]

`fl/LabOne.sf2` (written by `p/labsf2.py`, the "Lab Keys" preset of the test font): a global zone (attack −1200 tc,
release 0 tc, fc 6000, Q 120) and three zones. FL imported it into program 1 (shot `fl/shots/d06-c.png`) and saved
`fl/labone-fl.dwp` + `fl/labone-fl/a.wav, b.wav`:

| zone | FL's values |
|---|---|
| 1 | root 48, keys 0–59, vel 0–100, excl 5, pan 0.25, coarse −1, fine 7, Forward 100–900, amp A 0 · D 0.38 · S 0.9583 · R 0.25 (global attack / release ignored), filters off, slot 1 amount 0.9792 (60 cB) |
| 2 | root 72 (the sample's), fine −3 (its correction), keys 60–127, Sustained 200–1800, amp at FL's defaults, the vibrato not routed |
| 3 | root 48, vel 101–127, Forward |

Every value is the one §1.1 predicts. A real font, FL Studio Mobile's `STR Ensemble.sf2` (FL's own download), imports
as 14 zones (`fl/str-fl-zones.txt`); LYNX's import of it (`fl/str-lynx-zones.txt`) has the same 14 zones with the same
keys, roots, lengths and loops, and differs only where FL drops the font's global zone (its release time, filter and
attenuation, which LYNX keeps).

### 1.3 What LYNX does (`core/SoundFontProgram.h`)

LYNX reads the file with its own SoundFont loader (the one LYNX Soundfont plays with: the SoundFont 2.04 merge of
preset and instrument generators, global zones included) and maps each merged region:

| SoundFont (merged) | LYNX DirectWave zone |
|---|---|
| keys, velocities, root (override or original pitch), coarse / fine (correction added), scale tuning, exclusive class | the same fields |
| attenuation | zone gain −0.04 dB per cB (EMU's 0.4 factor, as LYNX Soundfont plays it) |
| pan | zone pan |
| loops (continuous / until release / none) | Forward / Sustained / Disabled |
| volume envelope attack / decay / release (seconds), sustain (gain) | amp A / D / R on DirectWave's time law (t = 10·v⁴ + 0.001 s), S = √gain (the level is heard squared) |
| initial filter < 13 500 cents (or moved by the modulation envelope) | filter 1 low-pass, cutoff on DirectWave's law (Hz = 2^((127·v)/12 − 5)·440), resonance from Q (two cascaded biquads at Q = 0.7071 / (1.01 − v): Q = 10^(dB / 40)) |
| modulation envelope → filter / pitch | envelope 1 (same laws) + matrix routes Env 1 → Filter 1 cutoff (12 700 cents = the whole range) / → pitch (2400 cents) |
| vibrato LFO → pitch | zone LFO 1 (sine, rate 20·v² Hz, the delay as its fade-in) + a route LFO 1 → pitch |
| the sample | one 16-bit mono WAV per sample range (shared by the zones that play it) |

Reported as not carried over: envelope delay / hold, key-number-to-hold / decay, the modulation LFO, reverb / chorus
sends, modulators, 24-bit data (the 16-bit part plays). **Difference from FL (owner decision, recommended and taken):**
LYNX keeps the global zone, the filter, the envelope times in seconds and the attenuation as gain, so the program sounds
like the SoundFont; FL's mapping (§1.1) loses them. FL's exact mapping is documented here and can be added as a switch
if wanted. Where: DirectWave's "Open program / bank..." / its file list / a drop on the editor (`.sf2`, `.sf3`, `.gig`,
`.nki`; a file with several presets or instruments asks which one), the Browser's "Open in DirectWave" / "Send to the
selected DirectWave" on a SoundFont, and a SoundFont dropped on a DirectWave channel. A double click on a SoundFont still
opens LYNX Soundfont (FL's Fruity Soundfont Player). One preset per program (FL fills several programs at once).

## 2. LYNX's zone record in DirectWave states

FL's zone reader (0x18003f840) reads the header record (0x1F4) first and afterwards **skips any record id it does not
know** (the switch's default case seeks past it) [DEC]. LYNX adds record **0x4C59** ('L' 'Y'), 12 bytes: u8 version
(1), u8 trigger (0 note on, 1 note off), u8 switch low, u8 switch high, u8 switch default (255 = none), 3 reserved
bytes, f32 release decay. FL plays such a zone as a plain one; LYNX's engine (`core/DirectWave.cpp`):

- a program with no such zone runs exactly the FL path (no new branch is taken: the gold renders stay identical);
- release zones never start on a note on; a note off starts them at its key and the note on's velocity and levels,
  × (1 − decay · seconds held), none at ≤ 0; they play their sample out;
- key switches: a note on a key inside any zone's switch range makes it the current switch (before the voices start);
  a switched zone plays only while the current switch is in its range; before any switch key, the program's default
  (the first zone's `switch default`, else the lowest switch key).

The editor keeps the record (it is part of `dw::Zone`, written back when it changes).

## 3. GigaStudio follow-ups [SPEC: spec/GIG-SPEC.md]

- **Compressed samples** (a `wave` list with an `ewav` chunk): frames of 2048 (16-bit) / 256 (24-bit) sample frames,
  one mode byte per channel each. 16-bit: mode 0 raw, mode 1 second differences in signed bytes after a 4-byte header
  (Y, D: D −= b, Y −= D). 24-bit: mode 2 raw, modes 3 / 4 / 5 store 16 / 12 / 8-bit residuals of a four-state predictor
  (header P0…P3: Y = P0, S = P0 − P1, A = P2, B = P3; per value B −= x, A −= B, S = −S − A, Y += S), stereo planar per
  frame, the output shifted left by the `ewav` truncated-bit count (version > 2, offset 64 mono / 84 stereo). The last
  frame's length follows from the bytes left. `gig::decompress` decodes them; checked on the description's worked
  examples and on round trips through test encoders (16-bit stereo raw + coded frames, 24-bit stereo modes 3 / 5,
  short last frames).
- **Release trigger** dimension (0x84): zone 1 = release samples → LYNX's record, trigger 1, no loop; the release
  trigger decay (`3ewa` byte 128, 0…8) → k = 0.01053 · (256 >> decay) per second (LinuxSampler's law). LYNX starts them
  at the note on's velocity (LinuxSampler 2.5 prefers the note-off velocity, which LYNX's DirectWave does not get), at the note off the
  channel hands DirectWave (LinuxSampler plays no release sample for a note the sustain pedal holds).
- **Keyswitch** dimension (0x85): the instrument's switch keys (`3ewg` byte 10 bits 1–7 = lowest, byte 11 = highest);
  key k selects zone ⌊(k − low) · zones / (high − low + 1)⌋, so each zone gets its block of keys; zone 0 is the default.
  Zones no key reaches are reported. Without a valid range the old behaviour stays (zone 0, reported).

## 4. Kontakt [SPEC: spec/NKI-SPEC.md]

- Variants: NI container (`hsin` at byte 12), Kontakt 1 (`5E E5 6E B3`, or reversed: big-endian), 1.5 … 4.2 (`12 90
  A8 7F`; 0x24 at offset 4 = 1.5 with the Kontakt 1 XML; u16 at 8 = 0x0110: 4.2 FastLZ, else 2 … 4.1 zlib XML), the
  Kontakt 5 monolith (`/\ NI FC MTD  /\`), the Kontakt 2 monolith (header flag at 42).
- **Protection: refused, never decrypted.** A container with an encryption item (116), with a sub-tree (115) that does
  not decode, or with a licence's product IDs (106) and no readable preset data; Kontakt 2 … 4.1 XML that does not
  inflate; a 4.2 block that does not decode. The message says it is a protected library and that Kontakt loads as a
  plugin.
- XML (1 … 4.1): program / group / zone values (`<V name value>`), zones linked to groups by `groupIdx`; volumes multiply
  (dB = 20·log10), pans add (Kontakt 1's 0…1 normalised), tunes multiply (ratios; program / group tune in octaves from
  program version 0.8), transpose; group key tracking, voice group (exclusive group), release trigger, `cycle_*` start
  criteria (round robin / random → a DirectWave alternation group), muted and sequencer-only groups left out; the
  zone's sample (`file_ex2`: `@` tokens v / d / b / F / f, `%XXXX` escapes; `m` = inside an NKX library: left out),
  start, first loop (until end → Forward or Bounce, until release → Sustained, one-shot → One-Shot), the group's
  volume AHDSR / AHD / DBD (ms). Key-switch start criteria have no readable keys in the XML: reported.
- Binary (4.2 and the container's preset data): the object stream (u16 id, u32 size; structured bodies: flag, version,
  private, public, children), the program (0x28: name, transpose, volume, pan, tune, default key switch; a script object
  0x06), the group list (0x33: name, volume, pan, tune, key tracking, reverse, release trigger, voice group, muted;
  start criteria 0x38: mode 1 = key switch with its key range, 3 / 4 = round robin / random), the zone list (0x34:
  start, end, velocities, keys, root, volume, pan, tune, the file index; loops 0x39), the file list (0x3D / 0x4B v2 / v3:
  path segments). FastLZ levels 1 and 2 decode the compressed sub-trees and the 4.2 block. The binary groups' envelopes
  are not read (reported).
- Samples are looked up as stored (absolute paths of the author's machine by their tail below the instrument's folder),
  then by name next to the instrument, then below its folder and its parent's (bounded search). `.ncw` samples open
  through LYNX's NCW decoder.
- Instruments with scripts import their samples and mapping; the report says the scripts are not carried over. Not
  imported: monoliths, multis (`.nkm`), filters / insert effects, LFOs and other modulators, crossfades.

## 5. Tests

`tests/Formats190sxTests.inc` (all fixtures generated: a SoundFont writer, gig compression encoders, Kontakt 1 / 2 XML
files, an NI container with a Kontakt 5 preset stream, FastLZ streams): the SoundFont mapping end to end (laws, global
zone, preset key range, shared samples, the editor's one-program state), DirectWave's record (state round trip, an
edit keeps it, the engine's release samples, release decay, key switches, a program without the record unchanged), the
gig compression worked examples and round trips, a gig with key switches × release trigger on compressed 16 / 24-bit
waves, Kontakt 2 / 1 XML instruments, K2 path decoding, FastLZ level 1 / 2 and refusals, a Kontakt 5 container
(compressed and not), protected containers refused three ways, and 1,250 mutated files. Env-gated:
`formats190sx_real_soundfont` (LYNX_190SX_SF2 = a font: every preset imports). round 190ii's gig test now expects the
release-trigger half and the compressed wave to import.

## 6. Best way?

- **FL:** §1.1 — a lossy import (no filter, no global zone, envelope laws that do not keep the times).
- **Live:** Sampler imports SoundFonts / SFZ through Live's own converters (not studied this round); Live has no
  release-trigger layers in Sampler (Max devices do it).
- **Users:** issue #149 asks for .dwp / .gig / Kontakt; the thread's last requests are the gig parts and unprotected
  .nki, plus ConvertWithMoss as a reference.
- **Verdict:** LYNX's faithful SoundFont mapping as the default (owner decision, listed in the round's report); FL's
  exact mapping documented for a switch if wanted.
