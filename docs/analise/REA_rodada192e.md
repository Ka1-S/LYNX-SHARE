# REA round 192e: Discard lengths, the typing keyboard and Shift, a dropped sample as the next clip, Ctrl+B, the time selection that plays

Questions (reported issues for 0.1.36):

1. #551: what length do notes get from the Piano roll's *Discard lengths* (Shift+D), and does the shortcut work while the
   typing keyboard is on?
2. #554: after a sample is dropped on the Playlist, what does the next click place?

Method: FL Studio 2026 on the study install. [LIVE] = FL on screen with a copy of a small two-note project, its hint bar
and History read from screenshots taken while each key was held; closed without saving, no audio recorded, the typing
keyboard switched back. [VIDEO] = a reporter's screen recording. [DECOMP] = the function read in a decompiler.
Clean-room: behaviour described in our own words, no code or art copied.

## Findings

| # | Fact | Evidence |
|---|---|---|
| 1 | *Discard lengths* gives the selected notes the length of the current snap; a shorter note grows to it. | [VIDEO] notes of 1/4 beat become 1/3 beat; [DECOMP] the command takes its length from the snap's step function |
| 2 | With the snap at (none) the notes get no length (drawn as pills). | [LIVE] snap (none), three notes |
| 3 | With the typing keyboard on and the Piano roll focused, D alone plays a note (hint bar "Note on: D#4", the key lights). | [LIVE] |
| 4 | In the same state Shift+D runs *Discard lengths* (its History entry appears) and plays nothing. | [LIVE] |
| 5 | In the same state Shift+I inverts the selection and plays nothing. | [LIVE] |
| 6 | Ctrl+T with the Piano roll focused adds an "Auto" time marker (History "Piano roll auto marker"); it does not switch the typing keyboard. | [LIVE] |
| 7 | A sample dropped on the Playlist becomes the clip the next click places; of several files dropped together, the last one. | [DECOMP] the drop handler |

Findings 4 and 5 are the only two Shift shortcuts tried in FL. That every Shift + letter behaves so is an inference: the
typing keyboard's own notes are plain keys.

## LYNX

- Before 0.1.36, 15 shortcuts with Shift did nothing while the typing keyboard was on, which it is by default. They run now;
  the typing keyboard keeps every plain key (`core/KeyMap.cpp`).
- *Discard lengths* follows the snap (`core/NoLength.h` `discard`); it always made notes of no length before.
- A dropped sample is the next click's clip in the Pattern layout (`ui/PlaylistComponent.cpp`). The Simple and Clip-launch
  layouts keep their own behaviour.
- Ctrl+T already did what FL does in the Piano roll and the Playlist.

## Duplicate (Ctrl+B), issue #558

Question: where does the copy go, without and with a time selection, in the Piano roll and in the Playlist?

Method: as above. [LIVE] = two sessions on 2026-12-26 with a small project written for them (Piano roll at 1 pixel per tick,
so positions are read to the tick; Playlist at 8 ticks per pixel); closed without saving. [DECOMP] = the Duplicate, Select
all and paste functions; one function serves both editors.

| # | Fact | Evidence |
|---|---|---|
| 8 | Without a time selection the copy starts where the last selected note ends, to the tick: notes at 120-168 and 240-271 give copies at 271 and 391. The same with the snap at (none), Step, Bar and Line. | [LIVE] [DECOMP] |
| 9 | Nothing selected: the Piano roll does the same with all notes; the Playlist does nothing. | [LIVE] |
| 10 | A Channel rack step (no length) counts as one step: steps 1, 3, 5, 7 give copies from step 8. | [LIVE] |
| 11 | With a time selection every selected note moves by its length, inside it or not. The time selection moves on by its own length; only the copies are selected afterwards. | [VIDEO] [LIVE] [DECOMP] |
| 12 | With a time selection and nothing selected, the notes it touches are taken, also one that began before it. None there: nothing happens. | [LIVE] [DECOMP] |
| 13 | If every copy would overlap a note of the same key that is already there, all of them go one step further, once. (Seen with two steps and with a long note copied into itself. The paste function `FUN_00eacb30` asks `FUN_01061d80` whether every copy meets a note, by `FUN_01060620`'s overlap test, and adds the ticks of one step, whatever the snap. Snap (none) not tried live.) | [LIVE] three cases, [DECOMP] |
| 14 | The Playlist follows 8, 11 and 12 (a clip of 216 ticks: copies at 216 and 432). It has no rule 13: a copy landed exactly on an equal clip. | [LIVE] [DECOMP] |
| 15 | Ctrl+A also makes a time selection from the start: in the Piano roll over the whole pattern (it ends on a bar line), in the Playlist up to the end of the last clip, not rounded, with the snap at (none), Beat, Bar and Line. So Ctrl+A, Ctrl+B in the Piano roll repeats on the bar line. | [LIVE] [DECOMP] |
| 16 | Ctrl+Z after Ctrl+B is one step: the copies go, the sources are selected again, the time selection stays where it was moved to. Both editors. | [LIVE] |
| 17 | A click in the empty grid, a click on a note and Del leave the time selection; Ctrl+D clears it. | [LIVE] |
| 18 | After Ctrl+A in the Piano roll: Insert space and Delete space work on that time, a time signature change goes to bar 1, a key marker goes to the playhead (a time selection from the very start is no place for it, as for paste, round 190mq). | [LIVE] |

LYNX (Pattern and Simple layouts, from 0.1.36):

- `noteedit::duplicateAfter / duplicateBy / notesInTime` (`core/NoteEdit.cpp`), `PianoRollComponent::duplicateSelection` and
  `selectAllWithTime`, `PlaylistComponent::duplicateSelection` and `selectAllWithTime`. Before, both editors rounded the span up
  to bars (round 170h, from a wrong reading), and the Piano roll ignored its time selection.
- A time selection drawn on the Piano roll's ruler selects the notes it touches (before: those that start in it).
- MIDI Tools' Generate, LYNX's own, uses a time selection drawn by hand and not the one Ctrl+A makes.
- Different on purpose: undo in the Playlist brings the time selection back, because it is part of the project.
- The Clip-launch layout keeps what it had in all of this.

## The Piano roll's time selection plays (Pattern mode)

Question: does the Piano roll's time selection decide what plays, as the Playlist's does in Song mode?

Method: as above; a third session on 2026-12-26 (playback only, nothing recorded, closed without saving). [DECOMP] = the function
that sets the play start and end (`FUN_011d4800`: it takes the last of the Playlist and Piano roll editors, then `FUN_00e4e970`),
and `FUN_00e58d10`, the ruler's release.

| # | Fact | Evidence |
|---|---|---|
| 19 | In Pattern mode the pattern loops inside the time selection, every channel, not only the one shown. | [LIVE] [DECOMP] |
| 20 | Stop goes back to its start. Drawing one while stopped moves the position to its start on release, unless the position is inside it. | [LIVE] [DECOMP] |
| 21 | While playing it counts already during the drag: with the position inside nothing jumps; past its end playback goes back to the start at once; before it the position jumps on release. | [LIVE] |
| 22 | Ctrl+B while playing moves the selection on and playback jumps to its new start. Ctrl+D clears it: the pattern plays on without a jump. | [LIVE] |
| 23 | Past the pattern's end it is silent; the pattern does not start over inside the selection. | [LIVE] |
| 24 | A click on the ruler before it, while stopped: playback starts there and runs into it. | [LIVE] |
| 25 | Another pattern keeps it, also while playing. Closing the Piano roll clears it; it is not back when the Piano roll opens again. | [LIVE] |
| 26 | Song mode takes no notice of it. Changed to Pattern mode while playing, playback goes on at its start. | [LIVE] |

| 27 | The Playlist's is the same in Song mode: drawn on bars 3-4 while stopped, the song position goes to bar 3; after Ctrl+B to bar 5. The release looks whether the position is outside (`FUN_00e58d10`); Ctrl+B always goes to the new start (`FUN_00e43ea0`, as Ctrl+Left / Right does), in both editors. | [LIVE] [DECOMP] |

| 28 | While FL records (the Record button on and playing, notes or audio), Ctrl+left on the ruler, or a left drag with the Select tool, starts no new selection: the Playlist's in Song mode, the Piano roll's in Pattern mode. The right button's drag is not held back (`FUN_00e56bf0`; the state is the global at `0x15e1cd8`, set in `FUN_011ca8b0` and `FUN_0126bdf0`). With Loop record on, the selection's end counts, so a recording loops in it; with it off there is no end (`FUN_011d4800`). Neither the ruler's release (`FUN_00e58d10`) nor Ctrl+B (`FUN_00e43ea0`) looks whether FL records: both take a position outside the new selection to its start. | [DECOMP], recording never tried live |
| 29 | A left press on the Playlist's ruler switches to Song mode first, playing or not; the right button, Ctrl+A and Ctrl+B do not (`FUN_00e56bf0`; the left button and the keys seen stopped). | [DECOMP] [LIVE] |
| 30 | Undo of Ctrl+B moves neither the selection nor the position. | [LIVE] stopped |

Not tried in FL: a note held over its end, and any recording.

Correction (26 December 2026): fact 28 used to say that while Song mode records neither the ruler nor Ctrl+B moves the position,
and that the end of a selection behind the position does not count, so that the take goes on. That was a misreading. The global at
`0x15e4f58`, taken for "Song mode records", is the setting "Quantize song jumps" (`FUN_0119fad0` saves it as `QuantizeSongJumps`),
and the position `FUN_011e7a10` puts aside (`0x15e44e0`) is a song jump waiting for its beat or bar, carried out in
`FUN_00d0d4c0`. It also said "while audio is recorded" where FL means any recording. No other fact here rests on these two globals:
20 to 22 and 27 were seen live, their jumps at once.

LYNX (Pattern and Simple layouts, from 0.1.36):

- `core/PatternRange.h`: the position still runs on pass after pass (notes with a chance count their passes); each pass plays from
  the selection's start to its end, cut at the exact sample as the Playlist's loop (`AudioEngine`'s callback, `planSubBlock` for
  render-ahead). The selection is one atomic value, no part of the project: no undo step, nothing saved, no export or freeze sees it.
- It is on the ruler, in the overview strip above it and in the toolbar's position slider, so it shows when the notes are
  scrolled away. Closing the Piano roll (in the Simple layout its editor row) or changing the layout clears it.
- A note held over its end is let go there, as at the end of the Playlist's loop. Recording: the notes stay inside it, where they
  were heard, with "Loop record" off too.
- The Playlist: `PlaylistComponent::positionToTimeSelection`, on release and after Ctrl+B. Before, the song position stayed where it
  was, except after a double-click drag and Ctrl+Left / Right.
- Recording in Song mode: as in 0.1.35.1. The selection can be drawn and moved; behind the position it loops at once, ahead of it when
  playback gets there. New: each pass of an audio take lies where the selection was when it was heard (`takes::movedLoopPasses`);
  before, all lay at its last place.
- Two differences from FL while recording, left open because FL's side is from its code and was never seen live (fact 28): FL takes
  the position to a selection ahead of it at once, LYNX plays on until it gets there; FL starts no selection with Ctrl+left or the
  Select tool, LYNX does.
- The Playlist's right-button drag leaves Pattern mode on (before: it switched to Song mode).
- The Clip-launch layout keeps what it had: its time selection does not play, and another pattern clears it.

## A range drawn on the ruler: which grid line its edges take (issue #565)

Question: where do the start and the end of a time range go, in the Piano roll and in the Playlist, with each snap and with Alt?

Method: `FUN_00e56bf0` (press), `FUN_00e57670` (drag), `FUN_00e58d10` (release), `FUN_00e5a620` / `FUN_00e5a350` (a position to the
grid), `FUN_00e59e90` (the grid's step), `FUN_00e4f410` (which snap counts). [VIDEO] = the reporter's screen recording of FL 2026
(Piano roll, snap "Main" with "Line" in the toolbar; it also shows the menu's order Main, Line, Cell). No session of our own.

| # | Fact | Evidence |
|---|---|---|
| 31 | One ruler for both editors: the same functions, so the same rule. | [DECOMP] |
| 32 | The press puts one edge on the grid, the drag the other. Both go to the nearest line, whichever way the drag runs; the lower one is the start. | [DECOMP] [VIDEO] |
| 33 | A position before the start of the song counts as the start, for both edges: past the left end the range stays, from 1:01. | [DECOMP] [VIDEO] |
| 34 | Both edges on the same line: no range. | [DECOMP] |
| 35 | Line, all step and beat sizes and Bar: the nearest line. Cell alone takes the line before (it takes just under half a cell off before it rounds). | [DECOMP] |
| 36 | (none), Events and Markers: the step is one tick, so the ruler is free. | [DECOMP] |
| 37 | Alt: free, to the nearest tick. Each edge goes by whether Alt is down at that moment, so Alt held only after the press leaves the first edge on its line. With (none) Alt changes nothing (its step is one tick too). | [DECOMP] |
| 38 | The right button, or the Select tool, on a ruler with a range: the edge nearer to the press moves, to the line nearest to the pointer. | [DECOMP] |
| 39 | A plain click or drag puts the song position by the same rule in both editors: nearest line, not before the start, Alt free (`FUN_00e57670`, its mode 10, through `FUN_00e5a590`). In Song mode the Piano roll's tick counts inside the pattern's clip. | [DECOMP]; the Playlist also [SHOT] round 169d |
| 40 | The click's paste anchor (round 190mq, issue #211) is the same line as the position (`FUN_00e57670`, mode 10: the per-editor value at `PTR_DAT_015e1958`, through `FUN_00e5a590`). | [DECOMP] |
| 41 | Shift+drag of a range: the distance the pointer has gone snaps to the nearest multiple of the step, not the pointer's place, so a range off the grid keeps its offset. It stops at the start of the song, and dragged back in the same drag it goes on in whole steps from there. Alt: free (`FUN_00e57670`, its mode 2). | [DECOMP] |

LYNX (Pattern and Simple layouts, from 0.1.36):

- `noteedit::rangeEdge` (`core/NoteEdit.cpp`), `PianoRollComponent::rulerTick` with `rulerAnchor`, `PlaylistComponent::rulerTick`.
  Before, the Piano roll took the line before the start and the line after the end, and lost the range past the left end; the
  Playlist took the line before the press and the nearest one for the other edge.
- LYNX's "Events" goes on snapping the ruler: a note's or clip's edge within 10 px first, else the nearest line (fact 36 is FL's).
- LYNX has no "Cell".
- Shift+drag in the Playlist, in every layout (also the plain drag of issue #409): `ruler::dragBy`. Before, it moved as soon as the
  pointer crossed a line. For Bar the step is the song's own bar; FL takes the bar of the signature in force at that distance from
  the start of the song. LYNX's own Ctrl+Shift+drag (the range with its clips) is as it was.
- The Piano roll's ruler has both gestures since this round, as FL's (one handler, fact 31): Shift+drag of a range
  (`ruler::dragBy`) and the right button, which puts the edge nearer to the pointer there at once and drags it
  (`ruler::adjustAnchor`), with the Playlist's code. The nearer edge is the one nearer to the line the press goes to, as in
  FL; in the Clip-launch layout the one nearer to the pointer itself (both editors), where the Playlist went by the cell
  under the press and could move the farther edge. The notes in the range are selected as when it is drawn; it plays while
  it is dragged, and let go a position outside it goes to its start. Shift+drag with no range draws one. Ctrl+Shift+drag
  goes on adding the notes of a new range to the selected ones (LYNX).
- The paste anchor in both editors: it was the line before the click, so a paste could land a line before the position the same
  click had set. The order (a range's start, then the anchor, then the view) is unchanged (`core/PastePlace.h`).
- The position click, in every layout: the Playlist took the nearest line already (round 169d); the Piano roll took the line before
  and now does the same. With "Events" both take an edge within 10 px, else the nearest line.
- The Clip-launch layout keeps the cells the drag touches (Piano roll) and the line before the press (Playlist); the range stays
  past the left end there too.
- Playbook tools not used: the runtime ones (Frida, native UI capture), because the code and the video left no doubt.
