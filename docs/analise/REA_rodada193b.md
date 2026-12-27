# Round 193b: the icon of a linked Playlist track and its mixer track (issue #557)

FL Studio 2026 (`FLEngine_x64.dll`), read from the decompiled code; not checked in the running program. The names and colours
of the same functions are in REA_rodada190ns.md.

## FL Studio

- `FUN_012f38f0` links an audio track to a mixer track. In this order:
  1. an unassigned track whose icon is 0 takes the mixer track's icon;
  2. a track with a name of its own gives the mixer track its name, icon and colour; a track without a name takes the mixer
     track's;
  3. a track that was linked elsewhere: its former mixer track is reset, name, icon (0) and colour.
- `FUN_012e6010` copies a track's icon with its name and colour to its mixer track; `FUN_012be6f0` is the other direction,
  run after every rename or recolour of the mixer track.
- So both show the same icon, whichever side it was picked on, and a mixer track without an icon keeps the picture of its
  link (the waveform) in its strip.

## LYNX

- `trackmodes::linkedNames` / `followLinkedNames` and `autolink::Snapshot` / `followNewContent` (core/PlaylistOps.h) carry
  the icons too. The icon follows on its own: `followIcon` copies the side the edit changed, and a new name alone never moves
  an icon. FL copies name, icon and colour together; the result is the same as long as both sides start out equal.
- A new link (`shareIcon`): an icon only one side has goes to the other. In FL a named track without an icon takes the
  insert's icon away; in LYNX it takes it over, so no icon the user picked gets lost.
- Both sides have an icon: as FL. The track's icon goes to the insert, also when the track was unassigned and takes the
  insert's name (name and icon then come from different sides, in FL too). A track that was assigned already and has no name
  takes the insert's icon with its name.
- A project made before 0.1.36, on opening (`fillLinkedIcons`): an icon only one side has goes to the other. Where the two
  have different icons, both stay until one of them is changed.
- Tests: `round193b_557_*` (tests/Round193bTests.inc), `--selftest "round193b"`.
