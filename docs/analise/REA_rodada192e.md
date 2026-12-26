# REA round 192e: Discard lengths, the typing keyboard and Shift, a dropped sample as the next clip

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
