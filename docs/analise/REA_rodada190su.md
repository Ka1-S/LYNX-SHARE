# FL Studio 2026 behavioural analysis: round 190su (REA) — old Sytrus and Ogun preset states (issue #288)

> **Nature of this document.** Clean-room reverse engineering, behavioural only, written in our own words. No Image-Line
> code, pseudocode or data was copied: what is here are layouts, rules and default values, and the measurements that
> checked them. Evidence tags as in earlier rounds: **[DECOMP]** read from a decompilation of the installation's DLL
> (headless Ghidra, read-only), **[EXEC]** observed by running the unmodified DLL in our own harness, **[DATA]** counted on
> FL 2026's factory presets.

Sources: `Sytrus_x64.dll` and `Ogun_x64.dll` of FL Studio 2026 (`Plugins\Fruity\Generators\…`, 8 Oct 2026 builds).
Functions are named by their address in the image base 0x400000 layout. Earlier notes this one builds on:
REA_rodada11 §1 (Sytrus state, today's layout), REA_rodada31 (Sytrus engine), REA_rodada37 §1.3 (Ogun state),
REA_rodada169l §4 (Ogun versions 10–13).

## 1. Sytrus: state versions 5–16

### 1.1 Facts and scope **[DATA]**

FL 2026's `Plugin presets\Generators\Sytrus` folder holds 984 presets. Their state versions (the first u32 of the
state, `>> 16` when above 0xFFFF): 5: 200, 6: 15, 7: 36, 12: 6, 13: 91, 14: 42, 15: 22, 17: 54, 18: 34, 19: 53, 22: 55,
23: 28, 24: 151, 25: 197. So 412 states are older than 17, the oldest layout LYNX read before this round. Outside that
folder only `Data\System\ScoreTrack.fst` (version 7) is an old Sytrus state; FL's demo projects use 22–25 only.

### 1.2 The loader **[DECOMP `FUN_00862d70` (SaveRestoreState), `FUN_00865a90`, `FUN_00781be0`, `FUN_00784e80`, `FUN_00787830`]**

The loader refuses 0x7FFFFFFF and versions ≥ 0x190004, and reads the stream uncompressed below version 5 (none in FL's
data). Before reading it puts fixed values into the plugin, so every field an old version did not store has a known
value whatever the instance held before:

| What | Value set before the read |
|---|---|
| main block +0x317 / +0x318 / +0x31C | 0 / 0 / 1 (overwritten by every version ≥ 2, which stores the whole 962-byte block) |
| the 162 matrix-cell mute bytes | 0 |
| i32 at +0x4F0, bytes +0x4F4…+0x4F6 | 0 |
| flag block +0x4F7…+0x4FF (9 bytes) | 0, 0, 1, 0, 0, 1, 0, 1, 0 |
| EQ: mode, 3 bands (level, frequency, width, type) | 0; (0, 5777, 17500, 0), (0, 33145, 17500, 1), (0, 55825, 17500, 2) |

Then, in this order (v = version):

1. main block: 962 bytes (− 162 below version 2, − 9 more below version 1);
2. i32 +0x4F0 (v > 3); byte +0x4F4 (v > 5); byte +0x4F5 (v > 6); byte +0x4F6 (v > 12); then from v > 13 the first
   1 / 5 / 8 / 9 bytes of the flag block (v > 13 / > 14 / > 17 / > 18);
3. three delay units of 23 bytes;
4. reverb: below version 10 nothing is read and the reverb takes the values lowcut 75, highcut 40, predelay 0, room 40,
   diffusion 100, decay 15, damping 40, colour 2, wet 25, switched off (`FUN_00865a90`); from 10 on 37 bytes (38 from 11);
5. EQ (v > 2): mode, then per band 3 i32 (level, frequency, width) up to version 13, 4 from 14 (the type);
6. info text: below 23 an i32 byte count and that many bytes of RTF, which the plugin turns into plain text; from 23 a
   count (u8, 255 → i32) of UTF-16 characters;
7. ten units: 10 i32 parameters each, then
   - operators (units 0–5): today's 0x828-byte block from version 17; versions 8–16 store 0x428 bytes and versions 5–7
     0xE7 bytes, which the loader spreads into today's block, the rest of it zero (table 1.3);
   - filters (units 6–8): 0x30 bytes from version 9; below 9 only the first 0x29 bytes, and the filter type
     (i32 at +0x2C) is set to 0 (Chocolate state variable); then the waveshaper curve; then the uni/bipolar byte from
     version 12 (0 below);
   - each unit's articulators (6 / 8 / 2): the articulator's own version word is read and ignored; everything that
     differs between versions sits in the point curves (1.4);
8. byte +0x500 (v > 23) and byte +0x5F18 (v > 24). The loader sets neither: a new instance has 1 and 0 **[EXEC]**.

The plugin then recomputes its derived values (unit conversions, the matrix, the filter float copies) from the stored
integers; none of that depends on the version.

### 1.3 Operator block of the old versions **[DECOMP]**

Offsets in today's block (0x828 bytes: ratio, offset, i32, 256 harmonic levels, 256 phases, 5 shape ints, 8 flag
bytes), and where each part comes from:

| Today's block | Versions 8–16 (0x428 bytes) | Versions 5–7 (0xE7 bytes) |
|---|---|---|
| +0x000 ratio, +0x004 offset | +0x000 (8 bytes) | +0x000 (8 bytes) |
| +0x008 i32 | +0x008 | +0x0DC |
| +0x00C harmonic levels | 128 floats at +0x00C | 24 floats at +0x008 |
| +0x40C harmonic phases | 128 floats at +0x20C | 24 floats at +0x068 |
| +0x80C shape (5 i32) | +0x40C | +0x0C8 |
| +0x820 flags | 8 bytes at +0x420 | 7 bytes at +0x0E0; byte 7 = 0 |

The harmonics an old version could not hold read 0.

### 1.4 Point curves of record versions 0 and 1 **[DECOMP `FUN_00781be0`]**

Every envelope, LFO shape, map and waveshaper curve is a record `i32 kind, i32 version, i32 n, n points, 5 × i32`.
Records of version 0 and 1 appear only in states older than 17 (versions 5–7: 0; 8–16: 1; 17–19: 2; 22–25: 3)
**[DATA]**. Per point:

- version ≥ 2: f64 time, f64 level, f32 tension, 4 flag bytes (mode, arpeggio, …);
- version 1: f32 time (f64 for kind 6), f32 level, f32 tension, 4 flag bytes;
- version 0: f32 time (f64 for kind 6), f32 level, f32 tension; the flag bytes are 0.

LYNX read the version-0/1 points as time and level and skipped the rest, losing the tensions and the curve modes. In
every version a level that is NaN takes the previous point's level (0 for the first).

After the read the plugin brings every curve that has a fixed length (the maps and the waveshaper: length 1) to that
length: every time × (length / total), rounded to float32, the total summed in double (`FUN_00784e80`,
`FUN_00787830`); a time below 0 then reads 0. Today's states were saved after that step, so it changes nothing for them;
in old states the stored times can add up to 1 ± a few float steps.

### 1.5 Check **[EXEC]**

Our harness (`syt.c`, extended this round with `save=<file>`, the plugin's own SaveRestoreState with Save = 1, and
`rseed=N`, which fixes the DLL's RandSeed at the first note) loads each of the 412 old states into the unmodified DLL
and saves it again. Results:

- the DLL renders its own re-save bit-identically to the old state for all 412 (C5, 22 050 samples at 44.1 kHz, block
  512, RandSeed fixed): today's layout holds everything an old state means;
- LYNX's upgrade (§1.2–1.4) equals the re-save in every field the engine reads, for all 412; 342 are equal byte for byte
  except the fourth point-flag byte (a value the plugin recomputes on every load and LYNX does not use); the others
  differ only in the float copies of the filter parameters and an articulator's LFO depth, which the plugin recomputes
  and LYNX does not read;
- the plain text of the RTF info texts equals the plugin's for all 412 (paragraph → CR, tab → four spaces, `\'hh` in
  Windows-1252, font / colour tables and `\*` destinations skipped, the last paragraph mark dropped);
- one preset (`Synth string\Classic sweeper`, version 5) makes the DLL fault while playing in the harness.

## 2. Ogun: state versions 0–9

### 2.1 Facts **[DATA]**

FL 2026's `Plugin presets\Generators\Ogun` folder holds 229 presets: versions 0: 18, 1: 8, 4: 7, 7: 11, 8: 14, 9: 18,
11: 13, 12: 4, 13: 2, 14: 128, 18: 6. LYNX read versions 10 and up; 76 states are older.

### 2.2 The loader **[DECOMP `FUN_00864d00` (SaveRestoreState), `FUN_00866e00`, `FUN_0078b150`, `FUN_007851b0`, `FUN_00784a40`, `FUN_00784bb0`, `FUN_00782090`, `FUN_00789660`]**

- **Parameter block.** As REA_rodada169l §4 describes for versions 10–13, with all the terms: 12 bytes into P + 0
  (8 below version 8, and P[2] is then set to 0), then 0xF4 − 1 (v < 1) − 3 (v < 2) − 1 (v < 7) − 16 (v < 9) − 1 (v < 11)
  − 1 (v < 12) − 6 (v < 13) bytes into P + 12. Every byte the read does not reach is one of the values the loader sets
  first (0 except +0x211 = 1 and the i32 430 at +0x228), so the block is fully defined for every version.
- **Articulators.** Of the 13, the loader does not read articulators 4 and 5 (unison pitch, unison phase) below
  version 4, nor 11 and 12 (rotation, EQ shift) below version 10: it resets them. A reset articulator **[EXEC: the
  DLL's re-save of every such preset]**: base 0, envelope amount 1, LFO amount 1; envelope off with the points
  (0, 0) → (+0.75, 1) → (+1.5, 0.5) → (+0.25, 0), tension 0.2 on the last three, decay point 1, sustain point 2; knobs
  128, 128, 0, 128; LFO off, points (0, 0.5) → (+1, 0.5) → (+0.25, 1) → (+1, 0.5), sustain point 2, speed 40898, the
  other LFO knobs and the phase 0; the four maps flat, enabled, at 1 for the product articulators and 0.5 for the sum
  ones (11, 12).
- **Forced harmonics map.** Not stored below version 5: the loader makes it a flat line at 0 (points (0, 0) and (1, 0),
  enabled; `FUN_0078b150`).
- **Per-partial maps below version 6.** Before version 6 the four per-partial maps (Forced, Impulse, Decay, Release)
  ran over a linear partial axis (x = partial / 32767); today's axis is logarithmic (flag +0x213). The loader converts
  each map that was read (so not the Forced map below version 5) and switches the flag on:
  1. the map as loaded (length 1, a first point at 0) is squeezed by `(2^(P52 − 1) − 1) / 32767` (P52 = Richness: the
     partials it allows), every point time multiplied by it;
  2. a point at x = 1 with the last point's level is added, so the map holds its last level to the end;
  3. points on a flat stretch are dropped (an inner point whose level equals the previous one, with the next one at the
     same level, or both of them "hold" points); a dropped point's time goes to the next one;
  4. the result is read (as a map of length 1) at x = 2^i / 32767 for i = 0…15, and today's map is the 16 points
     x = i / 15 with those levels (float32; tension 0; each point's distance from the previous rounded to float32), then
     cleaned as in step 3.
- Everything else (delay bytes, EQ types, the comment as a byte count + bytes below version 18, the point records) is
  read as for version 10+ (REA_rodada37 §1.3; Ogun's curve reader handles record versions 0–3 the same way Sytrus'
  does, NaN levels included).

### 2.3 Check **[EXEC]**

With our harness `og.c` (round 37's, plus `pset=<offset>,<int>` to set the Seed-2 counter after the load): the DLL's
re-save renders bit-identically to the old state for all 76; LYNX's conversion (§2.2), written in version 14's layout,
renders bit-identically to the DLL's re-save in LYNX's engine for all 76, and the prototype of the map conversion gave
exactly the DLL's points for all 99 converted maps.

## 3. What LYNX does with it

- `sytrus::parseState` reads versions 5–25 into today's model as §1.2–1.4 describe; `sytrus::upgradeState` writes an old
  state in today's layout (version 25), which the importer stores (an `.flp` channel, a preset from the Browser or a
  channel window) and which an edit of an old state's setting writes. LYNX never writes an old layout.
- Ogun's `parseState` reads versions 0–9 as §2.2 describes; `ogunCurrentLayout` writes them in version 14's layout (as
  for versions 10–13). Autogun keeps reading versions 10 and up only (no older Autogun state is known).
- The presets whose sound LYNX's engines do not match yet (§4) stay unreadable.

## 4. Per-preset quality gate

Every newly readable preset was rendered by FL's DLL (from the old state) and by LYNX's engine (from the old state, as
the app reads it): C5, 22 050 samples at 44.1 kHz, note-off at 15 435, live settings, the DLL's random seed fixed and
handed to LYNX. Tolerance: the plugin quality gate's −60 dB waveform residual. For patches whose FL output itself
changes with the random seed, LYNX passes when it is no further from FL than FL is from itself with another seed (the
waveform residual for Sytrus, the 1/3-octave band levels in 46 ms frames for Ogun); for Ogun a waveform that differs only by a time shift of the read start (REA_rodada37's known
j₀ case: band levels within 0.1 dB median, 95 % of frame-bands within 1 dB) passes too.

| | old presets | pass | held back |
|---|---|---|---|
| Sytrus 5–16 | 412 | 378 (377 by waveform, median residual −111.7 dB; 1 random patch: −59.6 dB, inside FL's own seed-to-seed −57.7 dB) | 34 (33 engine differences, 1 DLL fault) |
| Ogun 0–9 | 76 | 64 (61 by waveform, median −77.8 dB; 2 random patches by band levels; 1 read-start shift) | 12 |

The held-back presets are listed with their scores in the round's HANDOFF. For each of them LYNX's engine plays the
DLL's own re-save exactly as it plays the old state, so the cause is in the engine, not in the reading: they need an
engine round. The same classes of difference exist on presets of today's layout that LYNX already plays (Sytrus: 3 of
the 54 version-17 presets; Ogun: 8 cymbal / gong / bell presets of version 14 and 3 of versions 11–12).

States of today's layout are unchanged: all 840 Sytrus states of versions 17–25 (572 factory presets, 268 demo-project
channels) render bit-identically before and after this round.
