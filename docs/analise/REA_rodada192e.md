# REA round 192e: Discard lengths, the typing keyboard and Shift, a dropped sample as the next clip, Ctrl+B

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
