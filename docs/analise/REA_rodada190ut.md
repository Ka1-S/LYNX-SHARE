# Round 190ut — FL Studio 2026 live check: linked track mute (#389), Channel rack multi-selection knobs (#390), Playlist Ctrl / Shift and the Slice tool's Shift (queue item 132)

FL Studio 2026 (FL64.exe pid 6584, 2026-12-03 20:36–20:48), the welcome wizard's "Default (Basic with limiter)" template
(130 BPM, 808 Kick / Clap / HiHat / Snare / Astronomic). GUI and FL locks held, the idle gate and safeinput before every
input batch, the input wall only for each batch (its log stayed at 322 lines). No recording, audio settings untouched,
no licence box. Closed with Alt+F4 → "Save changes to untitled.flp?" → **No**. Frames: `/mnt/e/lynx-work/small3_190ut/raw/`.

## 1. #389 — Playlist track mute vs. the linked mixer track's mute

Track 1 → right-click › Track mode › Audio track › "1. Insert 1" (a07: the header reads "Insert 1", History "Assign to
audio track(s)"). Mixer (F9) floated under the Playlist (a10).

| Step | Playlist "Insert 1" LED | Mixer Insert 1 switch | History | Frame |
|---|---|---|---|---|
| start | on | on | | a10 |
| click the Playlist LED | **off** (name greyed, plate hatched) | **on** | "Mute/unmute playlist track(s)" | b05 |
| click the Mixer's switch | off | **off** | "Mixer track mute / solo" | b06 |
| click the Playlist LED | **on** | off (stays) | "Mute/unmute playlist track(s)" | b07, b08 |

**FL keeps two mutes and never links them, either way.** The 200 % audio track header (b10) shows the LED, an input and a
monitor icon and a record dot, no M / S / volume. Undo steps are separate ("Mute/unmute playlist track(s)", "Mixer track
mute / solo").

LYNX: FL's own headers (the switch off) already behave so (LED = Playlist track mute; the Mixer's switch = the insert).
The linked headers exist only with LYNX's extra "Link Playlist tracks to mixer tracks" (issue #170, the same reporter:
"every other DAW pairs playlist tracks and mixer tracks"), whose header carries the mixer track's M / S / volume / pan.
There M was lit by either mute and its click did different things (the first click unmuted the Playlist track only; on a
#265 track it set both), while the Mixer's switch changed the insert only: in the reporter's video M stayed lit after
the Mixer unmuted the insert. Now, with the switch on, a track has one mute (other DAWs): M sets both (one undo step) and
the Mixer's switch carries the linked Playlist track along (`autolink::followMutes`, run after every edit). A Playlist
solo still changes only the Playlist tracks (FL's LEDs). Without the switch nothing changed (FL-exact). Save / load keep
both flags; an .flp export writes both, as FL holds them.

## 2. #390 — Channel rack knobs and mute switch with several channels selected

Channels 1 and 3 selected (click, Shift+click on the selector: c03).

| Gesture on channel 1 | Result | Frame |
|---|---|---|
| drag volume up 40 px | channel 1 → 94 %, channel 3 unchanged | c04 |
| Alt+press on volume | channel 1 reset to 78 % (Alt+click = reset), channel 3 unchanged | c05 |
| Shift+drag up 30 px | channel 1 → 90 % (same speed as without Shift), channel 3 unchanged | c06 |
| Ctrl+drag down 30 px | channel 1 → 87 % (fine), channel 3 unchanged | c07 |
| click the mute switch | channel 1 muted, channel 3 not; History "Knob tweak (mute / solo)" | c08 |
| drag pan up | channel 1 → 20 % right, channel 3 unchanged | c09 |
| Ctrl+Shift+drag volume | channel 1 → 89 %, channel 3 unchanged | c10 |

**FL has no gesture that changes the selected channels together** (its channel menu has "Mute selected" / "Unmute
selected"; its Mixer moves the faders of a multi-selection together, manual). Shift does nothing on these knobs.
LYNX extras (`core/RackGroup.h`): "rack.shiftDragSelection" (on: Shift+drag, a modifier FL leaves unused) and
"rack.selectionControls" (off: the plain drag, reset and mute click, which change FL's gestures; Ableton Live's mixer
does this for selected tracks).

## 3. Item 132 — the Playlist's Ctrl / Shift selection and the Slice tool's Shift

Clips of Pattern 1 (d02): A, B, C on Track 2 (bars 1, 3, 5), D, E on Track 3 (bars 2, 4), F, G on Track 4 (bars 1, 3).

| Tool / gesture | FL 2026 | LYNX before | Frame |
|---|---|---|---|
| Select: click A | A | same | e01 |
| Select: Shift+click B | A, B | same | e02 |
| Select: **Ctrl+click C** | **C alone** | toggled C in | e03 |
| Select: Ctrl+Shift+click B (A, B selected) | A (toggle) | same | e04 |
| Select: Ctrl+Shift+click D | A, D | same | e05 |
| Select: Shift+click a selected B | takes it out | same | e06 |
| Select: **Shift box** from the gap B–C leftwards over B, A (B selected) | **none** (B out, A not added) | added A | e07 |
| Select: Shift box rightwards over B, C (B selected) | none | added C | e08 |
| Select: Shift box over B, C (A selected) | A, B, C | same | e09 |
| Select: **Ctrl+drag from A** (C selected) | **new box: A, B, D, E** | toggled A, no box | e10 |
| Select: Shift+drag from A (C selected) | box adds: A, B, C, D, E; nothing moves | same | e11 |
| **Draw: Ctrl+click C** | C alone | toggled | f01 |
| **Draw: Shift+drag on empty space** | **paints clips** (manual: "(Shift) add in Paint mode") | selection box | f02 |
| Slice: click on B | cuts B there | same | g01 |
| **Slice: Shift+click on C** | **nothing** (twice: g02, g10) | cut | g02, g10 |
| Slice: Shift+press on a clip + drag | slanted line, cuts along it | same | g04a, g08, g12 |
| Slice: Shift at the press, let go of Shift before the release | vertical line, cut at the pointer | same | g06 |
| Slice: Shift added during the drag | slanted line, cut | same | g07 |
| **Slice: Shift+drag from empty space** | **slanted line, cuts D; no box** | selection box | g14 |
| Slice: Ctrl+drag from a clip | selection box | toggled | g15 |

The manual's "(Shift) slice without dragging" did not show as a distinct behaviour: a Shift+click cuts nothing and a
Shift+drag cuts along the slanted line (as round 190st found). LYNX now matches every row above (shared gesture table:
Ctrl+press on an item = box / select alone, Ctrl+Shift+click = toggle; Playlist: Shift on empty space = paint with Draw,
slice with the Slice tool). The Shift box's "first clip met" is the one nearest the press among the clips it takes in.

Checks: `--round190uttest` / `--selftest round190ut` (src/Round190utCheck.inc); unit tests tests/Round190utTests.inc and
tests/EditorGestureTests.inc.
