# Round 190up — PR #384 (DERALKERAL): Shift / Ctrl selection in the Piano roll, checked against FL Studio 2026

PR #384 ("Piano roll: Shift+click adds, and a View option for the Shift selection box", based on v0.1.32-alpha, tested
on macOS) made two changes: (1) a Shift+click on an already selected note adds instead of taking it out, "Ctrl+click
stays the toggle"; (2) a View option "Shift in Draw draws the selection box", off by default.

FL Studio 2026 (2026.2) was checked live on 2026-12-03 (12:36–12:43), an empty project, Piano roll of the default
channel, four notes drawn (A C#5, B G#4, C D#4, D G#4), the GUI and FL locks held, the idle gate and safeinput before
every input batch, closed with "Save changes?" → No; nothing saved, no recording, audio settings untouched. The undo
history names shown in FL's Browser (History) confirm each step ("Piano roll note selection", "Piano roll deselect note",
"Piano roll add note", "Piano roll clone note"). Frames: `/mnt/e/lynx-work/pr384_190up/raw/` (f*, g*, h*).

## What FL 2026 does

| Gesture | FL 2026 [RUN frame] | LYNX before (rollup) | PR #384 | LYNX now (default) |
|---|---|---|---|---|
| Select tool: click a note | that note alone [f04] | same | same | same |
| Select: Shift+click an unselected note | adds it [f05] | same | same | same |
| Select: Shift+click a selected note | **takes it out** [f06] | same (toggle) | adds (keeps it) | FL (toggle); the PR's way is the extra |
| Select: Shift+click on empty space | keeps the selection [f07] | same | same | same |
| Select: click on empty space | clears the selection [f12] | same | same | same |
| Select: Shift box | adds its notes, or takes them out when the **first note the box meets** was selected [f10, f11, g03; Ctrl+Shift in Draw g07, h1, h2] | adds only | adds only | FL |
| Select: Shift+press on a note, drag | draws the box from there, nothing moves [g04] | same | same | same |
| Ctrl+click a note (Select and Draw) | **that note alone** (the selection is replaced; on a selected note too) [f08, f09, f14, f15] | toggled it | toggled it | FL |
| Ctrl+Shift+click a note | toggles it [f16, f17] | toggled | toggled | same |
| Ctrl+drag from a note | a new selection box [f18] | toggled the note, no box | same as before | FL |
| Ctrl+click on empty space (Select) | clears the selection [g05] | same | same | same |
| Draw: Shift+click / drag on empty space | adds a note in stretch mode [f19; 190mv A3] | same | option off: same; on: box | same; the extra: box |
| Draw: Shift+press on a note | drags a copy ("Piano roll clone note") [f20, f21] | same | option off: same; on: adds to the selection | same; the extra: adds |
| View menu | no such option [f23: Grid / Content / Time / Helpers / Piano roll groups] | — | "Shift in Draw draws the selection box (off: FL's stretch and copy)" | "Shift selects with the Draw tool too, and only adds (LYNX)", also Settings › LYNX extras |

FL's manual agrees: Select tool "(Shift) add/remove notes from the selection"; "Add notes to selection - Hold (Ctrl+Shift)
... Remove notes from selection - (Ctrl+Shift) deselects individual notes"; Draw "(Shift) add in stretch mode. (Ctrl) to
make a selection" (pianoroll.htm, copy in /mnt/e/lynx-work/verify_190qc/manual/).

Decision: the PR's item 1 changes FL's Shift, so FL's toggle stays the default and "Shift+click only adds" became part of
the PR's opt-in switch, now a **LYNX extra** ("pianoRoll.shiftSelectsInDraw", ui-options.txt `prShiftSelectInDraw`, the
PR's key; off by default and in FL-exact; View menu + Settings › LYNX extras + Manage shortcuts). With it on: Shift+drag
with the Draw tool draws a box, Shift+click on a note with Draw selects it, Shift+click / a Shift box never take a note
out; Ctrl+Shift+click still toggles. Paint keeps FL's Shift. The PR also dropped the rollup's "Shift on empty space selects"
for the other tools (Mute, Delete, Slice, Zoom...); that line is kept (not part of the PR's intent; FL's Slice tool uses
Shift for "slice without dragging", a separate follow-up below).

## Not checked / follow-ups
- The **Playlist** shares FL's grid handler (`PianoPanelMouseDown`, REA_rodada168t §3) and LYNX's shared gesture table
  (core/EditorGestures.h `leftAction`: Ctrl+click on an item = toggle): it very likely has the same Ctrl+click / Shift box
  differences. Not checked live in this round; left as it is.
- FL's Slice tool: "(Shift) slice without dragging" (manual); LYNX's Shift on empty space with the Knife draws a box.
- Which note is "first" when a box takes several in at once: LYNX takes the earliest (the pattern's order); FL's frames
  had the first-met note also the earliest, so both readings agree with every capture.

## Tests
`src/Round190upCheck.inc` (`--round190uptest`, `--selftest` item `round190up`): every row above in both tools, the hints,
the extra on (Select, Draw, Paint), its View menu item, runAction, its listing and key. `src/DetailsShot190mv.inc` keeps
the PR's own Draw+Shift checks.
