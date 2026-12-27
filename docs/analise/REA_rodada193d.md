# REA round 193d: last tweaked parameter, beats of a time signature, a pattern's own signatures

Questions (0.1.36):

1. PR #549: where does FL Studio offer "Automation for last tweaked parameter", and what happens to the remembered
   parameter when items move or another project is opened?
2. #504: which beats do the grid, the snap, the position display and the metronome count in 6/8, 7/8 or 3/2, after a
   change in the middle, and in Pattern mode?

Method: FL Studio 2026 on the study install, not run in this round. [DECOMP] = the function read in a decompiler, read
only. Clean-room: behaviour described in our own words, no code or art copied. Nothing here was tried live.

## Last tweaked parameter

| # | Fact | Evidence |
|---|---|---|
| 1 | The entry is in the main menu's *Add* menu and under *Tools > Last tweaked*. A plugin window's own menu has none. | [DECOMP] the menus' items and their handlers |
| 2 | One pair (item, parameter) is kept for the whole program. Every control that reports a change writes it, a native's own knob as much as a mixer fader. | [DECOMP] |
| 3 | A new project empties the pair. | [DECOMP] |
| 4 | When channels or slots change places, the pair is rewritten to where its item went. | [DECOMP] |

LYNX: the entry in the plugin, channel and slot menus is dMolite's (PR #549) and stays as LYNX's own, under Parameters.
The store (`core/TweakStore.h`) remembers the item by its identity, not by its place in the list, so a move, a delete, an
undo or a slot swap no longer points it at a neighbour; an opened project starts without one, as in FL.

## The grid of a time signature

| # | Fact | Evidence |
|---|---|---|
| 5 | A beat is one note of the denominator (an eighth in 6/8), a bar is numerator beats. There is no stronger line on dotted quarters. | [DECOMP] the Playlist's and the Piano roll's line drawing |
| 6 | Lines, snap steps and time segments are counted from the last signature change, not from the start of the song. | [DECOMP] |
| 7 | The snaps 1/6, 1/4, 1/3, 1/2 beat and Beat are parts of that beat (Beat in 6/8 is an eighth); the step snaps stay sixteenths. | [DECOMP] `FUN_00e59e90`, see also REA_rodada190ax |
| 8 | "Line" and "Cell" take their step from the signature at the position. | [DECOMP] |
| 9 | The third, faintest line level is two steps apart; it does not exist where a beat is not wider than that. | [DECOMP] |

## A pattern's own signatures

| # | Fact | Evidence |
|---|---|---|
| 10 | Signature markers in the Piano roll make the pattern's own ranges. The Playlist's do not count there, and the pattern's do not count in the Playlist. | [DECOMP] |
| 11 | In Pattern mode the metronome, the position display, the count-in's length and the signature told to plugins come from the pattern's range at the position; in Song mode from the Playlist's. | [DECOMP] |
| 12 | The position display counts bars from the range's start, on top of the bars before it; a bar cut short by a change counts as one. | [DECOMP] |
| 13 | A pattern without a set length ends on a whole bar of its last signature, counted from that signature's marker, and never before the pattern's last marker ("Loop length" markers left out). | [DECOMP] `FUN_012d17a0` |

LYNX from 0.1.36 (`core/MeterGrid.h`, one rule for both editors, the Event editor, the note properties, the position, the
metronome and the count-in):

- 5 to 13 as above, with these differences: 13's "last marker" rule applies only to patterns with a signature marker, and
  plugins are still told the project's signature (not changed in this round).
- The Clip-launch and Simple layouts keep their own zoom limits for the lines; only the beat changed.
- A project saved before 0.1.36 whose pattern has signature markers keeps the length it had (the song would sound
  different otherwise) until another signature is added to that pattern.
- Songs without a signature change look and sound as before: checked by comparing pictures and the metronome's sound of
  the build before and after (`src/Round193dCheck.inc`).

Not used: live capture, Frida, the debugger and the UI tools (nothing was open that only a running FL could answer).
