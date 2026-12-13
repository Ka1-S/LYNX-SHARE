# Round 190y6: per-row polymeter and polyrhythm in the Channel rack (issue #451)

Question from the issue: can each Channel rack row have its own step count and its own step length (1/8, 1/8T, 1/16 5:4...),
so rows of different lengths and rates play against each other (the issue's picture: 15 steps of 1/8T against 16 of 1/16)?

## 1. FL Studio 2026: what a channel row has

Source: `FLEngine_x64.dll` (FL Studio 2026, the study install), its Delphi form resources (RCDATA, `TPF0` streams) read
with a small own extractor (clean-room: names and captions only, no code). Raw dumps kept in the round folder
(`raw/stepseq_dfm.txt` = TStepSeqForm, the Channel rack; `raw/pluginform_dfm.txt` = TPluginForm, the channel settings).

- **Step count per row = the loop point.** TStepSeqForm's `LoopOptionsMenu`: header "Loop point", radio items
  `CtrlDontLoopMenu` "Don't loop", `CtrlAutoNextStepMenu` "Step" (hint "Loop at next step"), `CtrlAutoNextBeatMenu` "Beat"
  ("Loop at next beat"), `CtrlAutoNextBarMenu` "Bar" ("Loop at next bar"), then `CtrlFindNextBeatMenu` "Set to next beat",
  `CtrlFindNextBarMenu` "Set to next bar", a "Tools" header and `CtrlBurnToPatternMenu` "Burn to pattern"; the simple
  mode's `SimpleLoopMenu` has only "Burn to pattern". This is FL's per-row step count, stored per pattern in the .flp
  (events 0xA0 / 0xA1). **LYNX has it since round 165f-rack** (`core/ChannelLoops`), read and written in .flp.
- **No step length per row.** Neither form has a per-channel resolution, rate or tuplet control: TStepSeqForm has the
  pattern length menu (`PatternLengthPopup`), "Main swing" and the loop menus; TPluginForm's time panel has swing mix,
  shuffle, time offsets (`SwingMixWheel`, "SWING"), no step length. The strings with "triplet" belong to the Piano roll's
  tools; "Step count" is the Fill tool's; "Steps per beat" is the project's (one value for every row).

Result: **polymeter is FL-native** (the loop point, kept FL-exact), **polyrhythm (a row's own step length) is not in FL**:
it is built as a LYNX extra, on by default, FL's 16-step 1/16 grid staying the default of every row.

## 2. Other DAWs (public docs)

- **Studio One / Fender Studio Pro, Pattern editor** (manual): each drum lane has its own length (steps) and its own
  resolution, 1/2 to 1/64 with triplet (T) and dotted (D) variants; lanes of different lengths wrap independently.
  Press coverage (MusicRadar) notes the lanes restart together at the pattern's end.

## 3. What LYNX does (round 190y6)

| | FL 2026 | LYNX 0.1.35 |
|---|---|---|
| Step count per row | loop point (Step / Beat / Bar / number, per pattern) | the same, FL-exact; counted in the row's own steps |
| Step length per row | none (1/16 everywhere) | LYNX extra: 1/2 ... 1/64, triplets, dotted, 5:4 (whole ticks at 960 PPQ; 7-tuplets left out: no whole tick) |
| Row repeats inside the pattern | wrap until the pattern's end | the same (Studio One's reset at the pattern's end) |
| .flp | native | rows written on FL's 1/16 with the notes where they play; loops that fill whole FL steps stay loops, others become notes |
| .als | (none) | the rack's loops written out as notes in the MIDI clip (also FL-style loops, missing before) |

The step length is a `ChannelDef` field (`stepTicks`, 0 = FL's 240-tick step) because the issue asks for it per channel
(a hat row stays 1/8T in every pattern); a step is still a note (`Pattern::hasStep` / `toggleStep` with the row's unit),
so the Piano roll, the playlist and every export read the same notes. The expansion runs in the engine's snapshot
(`channelloops::expandSong` with `rowgrid::units`), so songs without such rows render bit-identically.
