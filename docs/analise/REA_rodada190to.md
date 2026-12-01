# REA round 190to: FL Studio 2026's per-insert effects switch, the Master's arm and the Current column's icons

Queue 0.1.33 item 96 (issue #361 follow-up, round 190tm's open points 1-3). Clean-room: behaviour only, no code copied.
Sources: REA round 146 (FL's insert writer, Ghidra), a survey of the .flp files on this PC, FL 2026's own `/R` renders
and a live check of FL 2026 (12-01, GUI lock, safeinput before every batch, FL closed without saving by its own PID,
audio settings untouched). Tags: **[DECOMP]** read in the decompiler, **[DATA]** files, **[EXEC]** FL's renders,
**[LIVE]** seen in FL. Raw material: `/mnt/e/lynx-work/mixfx_190to/` (raw/, logs/, renders/).

## 1. The effects switch is one flag per insert: 0xEC flags bit 0x04

- FL's insert writer `FUN_00f3d620` writes the 0xEC flags `(dock & 3) << 6 | 1 phase | 2 swap | 4 effects on | 8 enabled
  | 0x10 threaded off | 0x400 separator | 0x1000 solo | 0x4000 ...` [DECOMP, REA_rodada146].
- Survey of 400 .flp files [DATA]: 23 have inserts without bit 0x04 — two FL demos, three copies of one of them, 18
  autosaves of one user's project (two inserts each). The demos: "LeriQ - SHINE" insert 12 (0x48, four effects, the last
  one switched off on its own) and "Astes - Bien Duro" inserts 82, 83, 84 (0x408 / 0x8, a Frequency Splitter each) and
  76 (0x8, empty).
- [LIVE raw a02, b03] Those inserts' "Enable effect slots / view editors" plugs are grey (switched off with effects);
  empty inserts' plugs are dim. [LIVE raw a03] The Effects panel of SHINE's insert 12 still shows each slot's own LED
  (on, on, on, off).
- [LIVE raw a06] A click on the plug turns it orange and adds one History step, "enable/disable effect plugins" (the
  FLEngine string). [LIVE raw a07] A click on an empty insert's plug changes nothing and adds no step.
- [EXEC] `/R` renders of the Vocodex demo (Vocodex on insert 2) and of a copy with insert 2's bit 0x04 cleared: two renders
  of the original agree (envelope correlation 0.996, spectrum 0.32 dB; FL's Vocodex is not sample-exact run to run), the
  copy does not (envelope correlation 0.294, spectrum 2.98 dB, rms −1.64 dB): the vocoder is bypassed, the spoken word
  plays dry. SHINE with insert 12's bit set differs from the original (local ESR median −19.5 dB vs −25.6 dB between two
  FL renders of the same file). Clearing the Master's bit (SHINE) bypasses its Fruity Limiter (peaks reach full scale).
- [LIVE raw a12] Extra large: the slots' names of an insert whose switch is off are dimmed and lose their darker cell, as
  a slot switched off on its own does (raw a12j).

## 2. The Master's and the Current column's icons [LIVE]

- Wide (raw a02): the Master has the plug, the clock ("Track latency", 2 ms) and the arm dot ("Arm disk recording").
  A click arms it (raw a09): a red ring, the hint "Record to: SHINE_2026-12-01 10-43-22_Master.wav", the Master selected.
- The Current column has the plug (dim; its hint stays "Current", a click changes nothing, raw a04 / a05) and the arm
  dot, no clock (raw h03-h06). Its arm arms the Current track: "Record to: ..._Current.wav", "Mixer - Current" (raw a10).
- Extra large (raw a12, a12m): "Track latency" and "Arm disk recording" under the fader (left column, under the meter);
  then the pan / stereo knobs and the slots' names; the plug under the names; the route arrow at the foot. The Current
  column has the plug only.

## 3. LYNX (round 190to)

`MixerTrack::effectsOn` (`Song::slotActive (track, slot)` gates every processing path: the rack's slot plans, PDC,
low latency, notes to slot instruments, hardware inserts, the .flp bounce of LYNX-only effects). Driven by the strip's
plug, the Effects panel's FX button, the Simple layout's chain bypass and the Playlist inserts' FX switch; one undo step
(FL's name in the Pattern layout). Saved as `"effectsOn": false`; .flp import / export of bit 0x04. Formats without such
a switch (.als, DAWproject, FL Studio Mobile, a copy for LYNX 0.1.32) get every slot of the insert switched off (the same
sound; the slots' own switches are lost, one line each). The Master's arm records through FL's "Record" positions on the
Master (a tap in `RackRenderer::chunkMaster`); its take plays through the Master. The Current column draws the plug and
the Current track's arm; Extra large uses FL's places.
