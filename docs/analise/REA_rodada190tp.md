# Round 190tp — issues #365 and #366: moving Playlist tracks, pasting copied files, File › Import › Audio file

Issues by yannikthegenius (#365 also asked for by kubapl2004gmail). What FL Studio 2026 does, checked in FL's own manual
(Playlist page, keyboard shortcut page, File menu page; image-line.com, read 2026-12-01) and live (section "Live check" below).
Clean-room: FL's behaviour described in our own words; nothing of Image-Line's code or data is used.

## #365 — moving tracks

### FL Studio 2026

| What | FL 2026 | Source |
|---|---|---|
| Reorder tracks with the mouse | **Shift+wheel** over the track header area ("Re-order Clip Tracks"); the track menu's **Move up / Move down** | manual (Playlist, shortcuts); REA 190ft `AUTracksPanelMouseWheel` |
| Plain left press on a header's plain area | selects the track alone (mode 1) | REA 190ft (`AUTracksPanelMouseDown` 0xea9660) |
| Plain left **drag** on a header's plain area | nothing: no range, no move (only Ctrl / Ctrl+Shift drags make a range, the right-edge strip drags a range, the bottom edge resizes) | REA 190ft; live check below |
| Alt+press / Alt+drag | a plain click; the drag does nothing | REA 190jf; live check below |
| Drag the bottom edge up past the top | "Group with above track" | manual, REA 190ft |
| Keyboard move of a track | **none**. Ctrl+Up / Down change the selected track, Ctrl+Alt+Up / Down extend the track selection, Shift+Up / Down move the selected clips; Alt+Up / Down are FL's Channel-rack keys for moving channels | manual (shortcuts) |
| Alt+Up / Alt+Down in the Playlist | no binding of their own: FL ignores the Alt and does what the plain arrows do (the view scrolls one track); the selected track does not move | live check (g10, g11) |
| "+" › Add audio track | the **first free track** (no clip, unassigned: FUN_012e8380), not below the selected track | REA 190dx; live check below |

### LYNX before → now

| | before | now |
|---|---|---|
| Plain drag on a header | nothing (FL) | **moves the track** with its group, right / left into / out of a group (LYNX extra `playlist.dragMovesTracks`, **on**; off = FL's way). Pattern and Clip-launch layouts; the Simple layout's headers unchanged |
| Alt+drag | moves (190jf) | unchanged, with the extra on or off |
| A click / a drag inside its own row | selects | unchanged: the move starts only when the drop would change something (core/FolderDrag.h) |
| Ctrl+drag, Ctrl+Shift+drag, the bottom edge | FL's | unchanged |
| Keys | — | **Alt+Up / Alt+Down** (`playlist.moveTrackUp/Down`, LYNX's own, bound by default: in FL's Playlist they only repeat the plain arrows' scroll, and FL's Channel rack moves channels with them); the selected tracks move together, past a whole group, one undo step each; with no track selected they scroll as in FL; the track menu's Move up / Move down show the keys |
| Header hint | "...[Alt] drag: move into / out of a group" | with the extra on: "[LMB] drag: move up / down (right / left: into / out of a group)"; off: the old text |
| "+" | first free track (FL) | unchanged (FL-exact) |

Files: core/TrackMoveDrag.h (rule), ui/PlaylistComponent.cpp (press, hints, keys, menu), core/KeyMap.cpp (actions, F1 sheet row),
core/LynxExtras.h / core/ExtrasDefaults.h / ui/WorkflowExtras.cpp (the switch, ui-options.txt `trackDragMoves`).

## #366 — pasting files copied in the file manager; File › Import › Audio file; Insert

### FL Studio 2026

| What | FL 2026 | Source |
|---|---|---|
| Ctrl+V in the Playlist | "Paste selection": FL's own clips | manual (shortcuts); live check below |
| Ctrl+V with files copied in Explorer | ignored | live check below |
| File › Import | MIDI file... | REA 143; live check below |
| Insert in the Playlist | "Slice Clip at cursor position" | manual (shortcuts); live check below |
| Ctrl+Ins / Ctrl+Del | insert / delete the time selection's space (LYNX already has them) | manual |

### LYNX now (LYNX extra `editing.pasteOsFiles`, on)

- **Which clipboard** (core/OsPaste.h `choose`): the system clipboard's files when they were copied after LYNX's own last
  copy (`osclip::noteOwnCopy`, called by every in-window copy: the Playlist's, the Channel rack's, and windowclip::publish),
  or when LYNX's clipboard has nothing to paste; LYNX's clipboard otherwise. "Newer" is the clipboard's change counter on
  Windows (GetClipboardSequenceNumber) and macOS (NSPasteboard changeCount); on X11 the selection owner plus its file list.
  Since LYNX's own copy also writes the system clipboard (issue #232's cross-window text), a copy in LYNX replaces the files
  there anyway: the counter only matters in test runs and when another LYNX window holds the clipboard.
- **Reading the files** (platform/OsClipboardFiles): Windows CF_HDROP (the DROPFILES block decoded, wide and ANSI names);
  macOS the general pasteboard's file URLs (platform/OsClipboardFilesMac.mm); X11 the CLIPBOARD selection as
  `text/uri-list`, then `x-special/gnome-copied-files` (a Wayland session runs LYNX through XWayland); everywhere the
  clipboard's text as a fallback when every line is a `file://` URI or an absolute path of an existing file (words stay
  text). Only files that exist are taken. A test run (LYNX_TEST_MODE) reads nothing unless LYNX_SYSTEM_CLIPBOARD=1.
- **Where** (the drop's own code, `PlaylistComponent::placeFiles`, which `filesDropped` now calls too): the Playlist at the
  playhead (song mode; the start in pattern mode) on the selected track, the next file on the next track, MIDI files as
  pattern clips, video files as video clips, the Simple layout's rules (new tracks); one undo step; the hint bar names the
  files. The Channel rack: new channels (a drop below the channels); the Browser: copied into the selected folder (a drop
  there; folders join the Browser's list).
- **Insert** (FL-exact, new): `playlist.sliceAtMouse`, Insert by default: the clip under the mouse is cut at the grid line
  nearest the mouse, one undo step (FL's undo name "Playlist slice clip"), as a click of the Slice tool there; over no clip the
  key goes on. LYNX had no plain Insert in the Playlist before (yannik noticed "no default mapping").
- **File › Import › Audio file...**: after FL's MIDI file..., then LYNX's Tracks from another project... and Video file...;
  a chooser (several files) and the same placement. Key-map action `file.importAudio`, **no default key** (Insert is FL's
  slice in the Playlist).

## Live check (FL Studio 2026, 2026-12-01 19:13–19:18)

FL 26 on Windows 11, the demo "Ookay - Thief.flp" (Program Files, read only), real mouse / key input under the GUI and FL
locks, the idle gate and safeinput before every batch (s/op.sh; wall log: no DROPPED line of anyone else). FL closed by its
own window, "Save changes to Ookay - Thief.flp?" → **No**. FL's audio settings untouched; no licence box. The Windows clipboard
held the owner's text (with HTML): saved, replaced by a file list for the two Ctrl+V checks, put back right after each (s/clip.ps1).
Frames: /mnt/e/lynx-work/ux365_190tp/raw/g01…g29.

| Step | Result |
|---|---|
| Hover a track header (g01, g05) | the hint bar shows the track's name only ("DOWNSWEEP"): no gesture text |
| Plain left drag of an empty header down 4 rows (g02–g04) | the track is selected alone (FL's mark beside the header), nothing else: no range, no move |
| Plain left drag of a named header (DOWNSWEEP) down 6 rows (g05–g07) | the same: selected, nothing moves |
| Alt+drag of the same header (g08, g09) | nothing moves (Alt+press = a plain click) |
| DOWNSWEEP selected, Alt+Down (g10) / Alt+Up (g11) | the view scrolls one track down / back up, as the plain arrows do; the track stays where it is |
| Right-click the header (g12) | the track menu ends with "Insert one", "Clone...", "Delete", then "Move up", "Move down" — no key shown beside them |
| Mouse over the "Riser Noise" clip, Insert (g13, g14) | the clip is cut in two at the grid line nearest the mouse; undo history "Playlist slice clip"; Ctrl+Z undid it (g15) |
| A WAV copied as a file list (Explorer's Copy), Ctrl+V over the Playlist grid (g16, g17) | nothing is pasted, no undo entry |
| The same in the Channel rack (F6, g27, g28) | nothing: no new channel, no undo entry |
| "Saw Bass" selected, "+" › Add audio track (g23, g24) | the new audio track ("Insert 28", linked to a new mixer track) is made on **Track 41, the first free track** below the used ones, not under Saw Bass; it becomes the selected track |
| File › Import (g25, g26) | one item: **MIDI file...** |

(An extra click during the "+" check landed on the Playlist's "Stretch audio when resizing audio clips" button after a focus
change had closed the menu; it was clicked again at once, g22, so the switch was back off before anything else; FL was closed
without saving.)
