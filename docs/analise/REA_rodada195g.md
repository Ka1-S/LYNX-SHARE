# Round 195g — Gross Beat factory presets ("o gross beat já manda bala!")

Source: owner go for "Gross Beat factory presets" (QUEUE-0.1.36, 12-27 23:05), based on the 0.1.21 video note
(REA_rodada168d-video.md row 19: "(no preset)", 36 + 36 empty slots on a Mac). No FL session and no FL GUI this round;
nothing from FL's preset files is in the repo.

## 1. What LYNX already had (code reading, checked by the user row below)

- Since round 168m (v0.1.22) a new Gross Beat starts on **LYNX's factory bank**: 25 time + 30 volume slots of LYNX's own
  shapes (`grossbeat::factoryState`), with or without FL (round 173d: FL's empty Default.fst is replaced by the bank).
- The preset box lists **29 LYNX presets** (Default, Time ›, Volume ›, Both ›): the factory bank with a pair of slots
  selected (`EffectPresets.cpp addGrossBeat`). With FL installed, FL's own presets come first.
- So the video's "36 + 36 empty slots" is fixed since 0.1.22. What a new user still saw: one bank only; 11 time and 6
  volume slots empty; presets that only pick a slot of the same bank.

## 2. How FL organises its presets (behaviour, from the install's folder listing)

FL ships Gross Beat with nine wrapper presets in `Data/Patches/Plugin presets/Effects/Gross Beat`: Default, Flanging,
Juggling Science, Momentary, Patterns, Pitch shifter, Repeater, Stutter, Turntablist. Each is a whole state (both slot
grids): a preset changes the whole bank, by theme. (Default is the empty 72-slot state, round 168m §4c.) The plugin's
Data folder holds only envelope maps (`Data/Maps/*.fnv`).

## 3. LYNX now: seven Slot banks of its own

Preset box › **Slot banks**: Stutters, Tape and vinyl, Reverse and scratch, Grooves and gates, Pumps and half time,
Pitch and lo-fi, Build-ups (`grossbeat::factoryBanks`, `src/core/GrossBeatBanks195g.inc`). Each bank fills 35 time and
35 volume slots (slot 1 of each kind stays empty: the sound as it comes); its preset selects a pair that shows the bank
off at once (Stutters: Stutter 1/8; Tape and vinyl: Stop 2 beats; Reverse and scratch: Reverse 1/2; Grooves and gates:
Trance 1; Pumps and half time: Pump 1 beat; Pitch and lo-fi: Octave down; Build-ups: Roll bar). The same slots are in
the tab bar's **Factory slots ▾**, one submenu per bank. Bank names are translated (14 tables); slot names stay English
(they are saved in the state and exported to FL, as FL's own slot names).

Shapes are LYNX's own families, written as steps and lines in delays (level = 1 − delay / 8 beats):

| family | how | banks |
|---|---|---|
| stutter / repeat | every period the first `cell` beats again (steps) | Stutters, Build-ups |
| hit roll | the bar's first moment again every cell, cells shrinking | Build-ups |
| speed | a line of slope 1 − speed (½, ¼, ¾, ⅔; −1 backwards) | Tape and vinyl, Pumps and half time |
| tape stop / start / brake | speed gliding 1 → 0, 0 → 1, 1 → ½ (16 line pieces) | Tape and vinyl, Build-ups |
| wobble / vibrato | delay swinging as a raised cosine (depth from cents and rate) | Tape and vinyl, Pitch and lo-fi |
| grain pitch shift | every ⅛ beat the sound starts again, read at speed 2^(st/12) | Pitch and lo-fi |
| reverse / scratch | delay rising at 2 (cell before, backwards); back and fast forward | Reverse and scratch |
| juggle / swing | cells playing earlier cells; late off-beats | Grooves and gates |
| gates / patterns / Euclid | hold steps on 16 or 32 steps, Euclidean k / n | Stutters, Grooves and gates, Build-ups |
| pumps / ducks | down at each period, a bent line back up (depth, release, off-beat) | Pumps and half time |
| fades / swells / tremolo / dropouts | lines and fixed short dips | Tape and vinyl, Pitch and lo-fi |

Old projects: the factory bank and every existing preset are unchanged; a project keeps its own Gross Beat state.

## 4. Tests

- `tests/GrossBeat195gTests.inc`: every bank full and valid (35 + 35 named, slot 1 empty, ≤ 512 points, levels in
  0…1, write → read → write identical); the presets carry their banks; the Stutters preset stutters a ramp every ⅛ beat;
  Grooves and gates follows Trance 1; the factory bank is the one of 0.1.35.1.
- User row `tests/round/gbpresets195g.sh` (Linux, Xvfb + openbox, LYNX_NO_FL=1, xdotool): Find an effect on the
  Master, a click on the preset box, Slot banks › Stutters, Ctrl+S, LYNX's renderer on the saved file (a pitch-rising
  test loop: the pitch tells which part of the beat plays), then Slot banks › Grooves and gates (sixteenth-note levels).
  Red on R5 and on 0.1.35.1 at "Slot banks"; 0.1.35.1 is also driven to its own Time › Stutter 1/8. Null test: projects
  saved by 0.1.35.1 with Gross Beat set by hand (with and without a state) render bit for bit the same.

## 5. Results (GitHub run 52252003936, Linux, LYNX_NO_FL=1, real input)

| row | 0.1.35.1 | R5 (19e67b28e5) | this round |
|---|---|---|---|
| preset menu has Slot banks | no (red) | no (red) | yes |
| Slot banks › Stutters, render pitch 90th percentile (untouched loop 746 Hz) | — | — | 253 Hz (stutters every ⅛ beat) |
| Slot banks › Grooves and gates, sixteenth notes of both bars | — | — | 1101101101101011 × 2 = Trance 1 |
| its time slot 1 plays as it comes (90th percentile) | — | — | 744 Hz |
| what 0.1.35.1 offered: Time › Stutter 1/8 | 253 Hz (works) | — | unchanged |
| null test, 9 projects saved by 0.1.35.1 with Gross Beat set by hand (4 with a state, 4 without, 1 saved through the GUI) | — | — | 9 / 9 bit for bit the same |

Core suite (all, clang): green. The validity test first found 7 shapes ending a hair off the bar (gates and a
tremolo of 1/6, 1/12, 1/48 beat summed); they now count their periods.

