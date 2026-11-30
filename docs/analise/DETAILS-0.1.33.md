# Details pass for 0.1.33 (round 190tb)

Plan: tracker/MASTER-0.1.33.md §3b. The owner's rule since 11-15 is that every version gets an audit of the small
behaviours of FL Studio, Ableton Live and BandLab, and that LYNX builds the ones it lacks. Details are quality.

This pass looks again at the six most-used surfaces: the Playlist, the Piano roll, the Channel rack, the Mixer, plugin
windows, and the Browser with the toolbar. It covers the kinds of detail that details passes 1–11 (190if … 190oa, 546
rows, `details11_190oa/STATUS.md`) checked only in passing: hint texts, pointer shapes, double, middle and wheel+modifier
gestures, drag thresholds, Esc and Enter, empty states, arrow keys, and undo names. Round 190ta's menu and coverage
gap-hunt runs in parallel, so menus are left out here.

## Method

- **FL 2026 and Live 12.4, observed live.** A capture agent did five GUI-lock holds of 10–19 minutes each, using
  `s/op.sh` with the input wall and the idle gate. The wall log stayed at 322 → 322 lines, and every app was closed
  without saving.
  - The verbatim results are in `/mnt/e/lynx-work/details033_190tb/s/CAPTURES.md`, with 250 rows: A Playlist,
    B Piano roll, C Channel rack, Browser and toolbar, D Mixer and plugin window, and L Live Session view.
  - Raw shots are in `raw/` and crops in `shots/ref/`. They stay local, because FL's hint bar shows the owner's account
    name.
  - The pointers were read with GetCursorInfo. Each cursor image was saved as `raw/cur-*.png`.
  - The arrow keys were captured twice. The first run (A9/B3b) sent the arrows without KEYEVENTF_EXTENDEDKEY, so
    Windows treated them as numpad keys and dropped the Shift. The A9x/B3x rows were re-run with `xkey` and are the
    valid ones.
- **FL's undo names**, from FLEngine_x64.dll's gettext pool: `rea/lower.txt`, 772 lowercase msgids such as "playlist
  move clip", "name/color/icon playlist track(s)" and "knob tweak (%s)". The live captures confirm them.
- **LYNX on the rollup head** (`origin/wip/rollup033` a8f8741b2). A new route, `--details190tbsweep <prefix> <flp>`
  (`src/DetailsSweep190tb.inc`), runs on Thief:
  - It sweeps every 4th pixel of the Channel rack, Piano roll, Playlist, Mixer, toolbar and Browser in the Pattern
    layout.
  - At each point it records the hint bar text (`ui::hintFor`) and the pointer the component shows after a mouse move.
  - Output: `lin-out/sweep/b-sweep.tsv`, 846 distinct regions, plus the frame pictures.
  - The gestures were read in the source and checked by the new self-test `details190tb`.
- **BandLab** (the Simple layout) was not captured live this round. The web studio needs the owner's login. The Simple
  rows of passes 1–11 (DS-1…DS-49) and `bandlab190p/shots` remain the reference. Nothing new was found against them.

Verdicts:
- **fixed**: built on `details033_190tb`.
- **match**: LYNX already does what FL or Live does.
- **LYNX better**: LYNX shows more, and FL's gesture is untouched.
- **queue**: in tracker/QUEUE-0.1.33.md.
- **decision**: listed for the owner.

## 1. Playlist (FL 2026, Thief)

| # | detail | FL 2026 (capture) | LYNX before | verdict |
|---|---|---|---|---|
| P1 | hover readout, empty grid | `34:03:18` ‖ `Synth Bass`: position under the mouse in bar:step:tick at 96 PPQ, then the track (A1a, A1o) | the track's name only | **fixed**: value `34:03:18  Synth Bass` |
| P2 | hover readout, a clip | `1:01:00 for 4:00:00` ‖ clip name, for pattern, audio and automation clips (A1b, A1e, A1f) | the clip's name (automation clips: plus the value at the mouse) | **fixed**: `1:01:00 for 4:00:00  <name …>` |
| P3 | hover readout, time ruler | `14:16:23` ‖ `0'22''` (A1j) | gesture help only | **fixed**: `14:16:23  0'22''` (tempo map honoured) |
| P4 | pointers: clip body, both edges, clip icon, header name, mute LED, header bottom edge, ruler, toolbar buttons | four-way, ↔ ↔, hand, arrow, hand, ↕, hand, hand (A1b–A1l) | the same (gesture::Cursor) | match |
| P5 | pointer over the picker's items and filter buttons | hand (A1m) | arrow | **fixed** |
| P6 | picker item hint | none (A1m) | gesture help | LYNX better |
| P7 | drag threshold | none: a 1 px drag moves a clip (A2) | clip moves follow the first pixel; rubber band and zoom range start at 3 px | match |
| P8 | Esc during a drag | does not cancel (A3.1) | does not cancel (only the Slice tool's extra does) | match |
| P9 | Esc with clips selected | closes the Playlist and keeps the selection (A3.2) | the first Esc clears the selection, the second closes (#217, announced in the 0.1.30 reply) | **decision D1** |
| P10 | Esc with nothing selected | closes the Playlist (A3.3) | closes (#217) | match |
| P11 | selections as undo steps | "Playlist clip selection / deselect clip / selection" are history steps (A3, A8) | selection is not history; it is kept over undo by content | **decision D3** |
| P12 | double-click a track header / ruler / empty grid (Draw) / picker item | opens the clip source in the Piano roll / moves the song position, no playback / 1st click adds a clip, 2nd opens it / opens the pattern (A4) | the same (190ng, 190jq, mouseDoubleClick) | match |
| P13 | wheel over the grid: plain / Shift / Ctrl / Alt | scroll vertically / nudge the selected clips ("playlist shift clip") / zoom time at the mouse / track height, hint "Zoom level 6" (A5) | the same (FUN_00e82270 content nudge, 190qe zoom); Alt+wheel shows no "Zoom level" hint | match; the hint is in **queue** Q4 |
| P14 | wheel over the time ruler | zooms the time (A5) | scrolled the tracks | **fixed** |
| P15 | middle-click a track header | opens "Rename, color and icon" (A6) | nothing (a plain press) | **fixed** |
| P16 | middle-click a clip / the ruler; middle-drag on the grid | nothing / nothing / pans (A6) | the same | match |
| P17 | rename dialog | old name fully selected, Esc cancels, Enter accepts (A7) | the same (NameAndColourWindow) | match |
| P18 | right-click on the ruler | no menu (A8) | a menu (LYNX, FL's right-drag kept) | LYNX better |
| P19 | undo names | "playlist move clip", "playlist delete clip", "mute/unmute clip", "name/color/icon playlist track(s)", "playlist add marker", "playlist shift clip", "playlist add clip" (A2, A8; gettext pool) | LYNX's diff names: "Edit clips", "Delete clips", "Mute pattern blocks", "Playlist tracks", "Markers" | **queue** Q1 |
| P20 | undo of a delete | the clip comes back selected (A8.2) | the selection is kept by content; a restored clip is not reselected | **queue** Q5 |
| P21 | Up / Down without Shift | scroll the view one track; the selection stays (A9x) | nothing in the Playlist | **fixed** (extra, §8) |
| P22 | Shift+Up / Shift+Right | clip one track up / one snap step (one tick at snap none), "playlist shift clip" (A9x) | the same (playlist.shiftUp / shiftRight) | match |

## 2. Piano roll

| # | detail | FL 2026 | LYNX before | verdict |
|---|---|---|---|---|
| R1 | hover readout, a note | `1:01:00 for 1:00:00` ‖ `B3 / 47` (B1) | `B3  77%` | **fixed**: `1:01:00 for 1:00:00  B3 / 47  77%` |
| R2 | hover readout, the grid / keyboard / ruler | `2:10:19` ‖ `G4 / 55` / `G4 / 55` / `2:10:19` ‖ `0'03''` (B1) | `G4` / `G4  vel 100` / nothing | **fixed** (position, key number, ruler time) |
| R3 | hover readout, the velocity lane | `2:01:01` ‖ `Velocity - 46%`: the level under the mouse, not the note's (B1) | the note's key and velocity | **fixed**: `2:01:01  Velocity - 46%  (B3  77%)` |
| R4 | pointers: note body, right end, keyboard, velocity lane, empty grid, splitter, toolbar | four-way, ↔, hand, pencil, pencil, vertical split, hand (B1) | the same | match |
| R5 | pointer over the ruler | hand (B1) | arrow | **fixed** |
| R6 | a note's left edge | four-way (no left-edge resize, 2 px into a 384 px note) (B1) | ↔ "Note start: drag resizes" (resizeFromLeft on by default, Ctrl+Alt+Home) | **queue** Q6, needs a capture of FL's left-edge rule |
| R7 | drag threshold, Esc during a drag | none, does not cancel (B2, B4.1) | the same | match |
| R8 | Esc with notes selected / nothing | closes the Piano roll (B4.2, B4.3) | first Esc deselects (#217) / closes | **decision D1** |
| R9 | Up / Down / Left / Right without Shift | scroll the view 3 semitones / ≈3 px; the note stays (B3x) | moved the selection (a LYNX extra since 167j, on in every layout) | **fixed** (§8) |
| R10 | Shift+Up / Shift+Right / Ctrl+Up | transpose a semitone / shift one tick at snap none / an octave (B3x, B3b) | the same (EEShiftU, EEShiftR, EEShiftU12) | match |
| R11 | double-click a note / Esc / Enter in Note properties | opens Note properties; Esc closes; Enter = Accept, an undo step even unchanged (B5) | opens the note inspector; Esc / Enter | match (the unchanged step: n/a) |
| R12 | double-click a velocity stem | sets that note's velocity to the level clicked, 2 steps "Velocity edit" (B5) | a click already sets it; a double-click opens nothing | match |
| R13 | wheel: grid / Alt over grid or note / keyboard Ctrl / velocity lane | scroll 3 semitones / velocity ("piano roll decrease velocity") / time zoom / nothing (B6) | the same (166e, 190qe) | match |
| R14 | undo names | "piano roll add / move / resize / delete note", "velocity edit", "piano roll quick quantize", "piano roll transpose note", "piano roll shift note", "piano roll note properties edit", "Piano roll note selection" (B7) | "Add notes: X", "Edit notes: X", "Delete notes: X" | **queue** Q1 |

## 3. Channel rack

| # | detail | FL 2026 | LYNX before | verdict |
|---|---|---|---|---|
| C1 | hints: name / mute / pan / volume / step / swing | name ‖ type, `Mute / solo`, `Channel panning: Centered`, `Channel volume: 78% -5.2dB 0.55`, the step's position, `Main swing: 0%` (C1) | name + gesture help + value | LYNX better (values present) |
| C2 | pointers: channel button, mute LED, "+" add | hand (C1) | arrow | **fixed** |
| C3 | pointer: mixer track number | ↕ (drag routes) (C1) | arrow | **fixed** |
| C4 | pointers: knobs, steps, selector LED | arrow (C1) | arrow | match |
| C5 | middle-click the channel button | opens "Rename, color and icon" (C2) | opened the channel's window (as a click) | **fixed** |
| C6 | double-click / Alt+click the name | opens the channel's window (C2) | click opens it; Alt keeps the others | match |
| C7 | rename dialog Esc / Enter, old name selected | yes (C2) | yes | match |
| C8 | undo names | "step seq edit", "knob tweak (Mute / solo)", "knob tweak (Channel panning)", "name/color/icon channel(s)", "load channel sample" (C2, C3) | "Channel: X", "Mute: X", "Channel level: X" | **queue** Q1 |

## 4. Mixer

| # | detail | FL 2026 | LYNX before | verdict |
|---|---|---|---|---|
| M1 | pointers: fader, mute / solo, polarity / swap switches | hand (D1) | arrow | **fixed** |
| M2 | pointers: slot (name, switch, ▸), input / output boxes | hand (D1) | arrow | **fixed** |
| M3 | pointers: name, pan, stereo, meter, slot mix knob, EQ | arrow (D1) | arrow | match |
| M4 | splitter strips ↔ slot panel | horizontal split pointer, hint `Hide panel / meters - controls aspect` (D1) | the panel's own resize | match (pointer) |
| M5 | meter hover | `KICK` ‖ `-14.81dB 0.18`, the level under the mouse (D1) | the same (190kn) | match |
| M6 | double-click the strip name | selects the strip only (D2) | nothing beyond the click's select | match |
| M7 | wheel on fader / pan, and their undo | +1 % a notch; every notch is a "knob tweak (KICK - Volume)" step (D2). Undo knob tweaks was on in the study install: 190mv's capture had it off | per DF-134 | n/a (the setting's state) |
| M8 | undo names | "name/color/icon mixer track(s)", "knob tweak (…)" (D2); pool: "insert / remove / move / replace effect plugin", "mixer track(s) routing", "move mixer track(s)" | "Effects: X", "Routing: X", "Move inserts", "Mixer level: X" | **queue** Q1 |

## 5. Plugin windows

| # | detail | FL 2026 | LYNX before | verdict |
|---|---|---|---|---|
| W1 | title-bar hints | `Plugin options`, `Detailed settings`, `Previous preset` / `Next preset`, `Captionize`, `Close` ‖ `Escape` (D3) | LYNX's own wording, one per control | match (every control has one) |
| W2 | Esc / Enter / Tab with the window focused | closes / nothing / Tab cycles FL's main windows (D3) | closes / nothing / Tab | match. Tab cycling is 190ta's key row. |
| W3 | knob wheel steps: plain / Ctrl / Shift / Alt | +5 % / +3 % / +10 % / +2 % on Soft Clipper's POST (D3), one undo step a notch | LYNX's ValueControl steps | **queue** Q7 (one more reading per modifier, then match) |
| W4 | knob double-click | nothing (D3) | LYNX types a value (DP-86: double-click = default) | LYNX better (FL does nothing) |
| W5 | window border | no resize pointer on a fixed-size native (D3) | fixed-size natives the same | match |

## 6. Browser and toolbar

| # | detail | FL 2026 | LYNX before | verdict |
|---|---|---|---|---|
| B1 | pointers: entries, top buttons, search box | hand (+ drag rectangle), hand, I-beam (C3) | arrow, arrow, I-beam | **fixed** (hand) |
| B2 | entry hints | folder description / the full path / `Generator plugins in use` ‖ `45 plugins` (C3) | description + path + gestures | match |
| B3 | search with no result | an empty list, no text (C3). Live: "No Results" (L2) | `Nothing found for "zzqqxx".` | LYNX better |
| B4 | Esc in the search box | FL keeps the text (C3); Live clears it (L2) | per browser.search handling | match (Pattern); Clip-launch see Q8 |
| B5 | Enter on a sample | loads it into the selected channel, "load channel sample" (C3) | browser.load = Enter | match |
| T1 | tempo pointer | ↕ (C4) | arrow | **fixed** (FL look only) |
| T2 | pattern selector pointer | ↕ (FL's drag box) (C4) | LYNX's list box | n/a (LYNX selector is a list) |
| T3 | tempo wheel | +1 BPM plain, Shift +2, decimals +0.001; each notch "knob tweak (Tempo)" (C4) | +1 BPM | **queue** Q7 |
| T4 | tempo double-click | nothing (C4) | type-in box | LYNX better |
| T5 | Esc with a main menu open | closes the menu only (A, C4) | the same | match |

## 7. Live 12.4 (the Clip-launch layout)

| # | detail | Live 12.4 (capture L) | LYNX Clip-launch before | verdict |
|---|---|---|---|---|
| L1 | Info View texts (slot, launch, clip, stop, scene, activator, solo, arm, volume, pan, browser, drop area) | verbatim in CAPTURES.md L1 | ClipGrid hintAt (DL-21) in LYNX's words | match (every control has one) |
| L2 | pointers | the system arrow everywhere, ↕ on the Session/Detail splitter | arrow, ↕ | match |
| L3 | clip drag threshold | 4 px (1–3 px only select) | 5 px | **fixed** (4 px) |
| L4 | Esc during a clip drag | cancels at once, no undo step | the drag goes on (JUCE drag and drop) | **queue** Q2 |
| L5 | clip rename Ctrl+R | in place, whole name selected; Esc cancels; Enter accepts, "Change Value" | rename window | match (DL rows) |
| L6 | browser search: no result / Esc | "No Results" / Esc clears | "Nothing found…" / per box | **queue** Q8 (Esc clears in Clip-launch) |
| L7 | undo names | "Drop Clip(s)", "Delete Clip(s)", "Change Value", 'Change "Track Volume"', 'Change "Track Name"' | diff names | **queue** Q1 |
| L8 | Session grid wheel | nothing to scroll in the demo (fits) | — | n/a |

## 8. What was built (branch `details033_190tb`)

1. **Hint-bar readouts as FL writes them** (`ui/HoverReadout.h`). The Playlist and the Piano roll now give FL's
   position, "start for length", "name / key number", the ruler's m'ss'' and the velocity level under the mouse. They
   go in the hint's value, before the names LYNX already showed. Only the value grows; the hint texts are unchanged.
2. **FL's pointers.** The new ones are:
   - the Piano roll ruler: hand;
   - the Channel rack's channel button, mute LED, "+" and automation-row button: hand; its mixer track number: ↕;
   - the Mixer's fader, mute / solo, polarity / swap / arm switches, effect slots and input / output boxes: hand;
   - the toolbar tempo: ↕ (FL look only);
   - Browser entries and its tab bar: hand;
   - the Playlist picker's items and filters: hand.
3. **FL's gestures:**
   - the wheel over the Playlist ruler zooms the time;
   - a middle-click on a Playlist track header or a channel button opens "Rename, color and icon";
   - the Clip-launch layout's clip drag now starts at Live's 4 px.
4. **FL's arrow keys** (`core/ArrowKeys.h`, key-map actions `pianoRoll.arrowUp/Down/Left/Right` and
   `playlist.arrowUp/Down`):
   - In the Pattern layout the plain arrows scroll the view: the Piano roll 3 semitones up and down and 3 px sideways,
     the Playlist one track. The selection stays where it is, and Shift moves it, as before.
   - The Clip-launch and Simple layouts keep the plain arrows on the selection, as Live does.
   - The new LYNX extra **"Arrow keys move the selection without Shift (LYNX)"** (`editing.plainArrowsMove`, off)
     brings back the old move in the Pattern layout.
   - Why: until now the plain arrows were a LYNX extra since 167j that changed what FL's keys do, and it was on in the
     Pattern layout. That breaks the 11-23 extras rule.
   - Users can still remap the actions in Manage shortcuts.

Tests:
- `tests/Details190tbTests.inc`: readout formats, the key map, the extra.
- `--selftest` "details190tb" / `--details190tbtest`, 18 checks:
  - the readouts on a note, the grid, the ruler, a clip and the grid of the Playlist;
  - the pointers;
  - Up scrolls 3 rows, Right scrolls, Shift+Up transposes;
  - with the extra on, and in Clip-launch, Up transposes;
  - Down in the Playlist scrolls.
- Updated: KeySheet190sjTests (the plain Right is `pianoRoll.arrowRight`), Extras190am (85 extras), Extras190qk (the new
  extra stays off).
- i18n: 9 strings in all 14 tables.

## 9. Owner decisions (not built; recommended option first)

- **D1. Esc with a selection in the Playlist or the Piano roll.**
  - FL 2026 closes the window at once and keeps the selection (A3.2, B4.2).
  - LYNX's first Esc clears the selection and the second closes the window. This was #217's "LYNX touch", announced in
    the issue reply.
  - (a) **Recommended:** keep it. It is announced, and Live users expect Esc to deselect. Make it a switch of
    `general.escCloses`'s group, "Esc clears the selection first", on.
  - (b) FL-exact by default (close at once), with the switch off.
- **D2. Undo names.** See Q1, which is ready to build once the owner agrees to FL's lowercase action names in the
  Pattern layout and Live's names in Clip-launch.
  - (a) **Recommended:** the Pattern layout shows FL's names, the Clip-launch layout Live's, and Simple keeps LYNX's
    descriptive ones.
  - (b) Keep LYNX's descriptive names everywhere.
- **D3. Selections as undo steps.** FL 2026 records every selection change in the Playlist and the Piano roll as a
  history step (A3, B7).
  - (a) **Recommended:** don't copy this. It fills the history, users complain about it in FL's forum, and Ctrl+Z
    still steps over them.
  - (b) FL-exact, as an option.

## 10. Queue (tracker/QUEUE-0.1.33.md, items 72-79)

- Q1: FL / Live undo names.
- Q2: Live's Esc cancels a clip drag.
- Q4: Alt+wheel "Zoom level N" hint in the Playlist.
- Q5: a clip restored by undo comes back selected.
- Q6: FL's note left-edge rule.
- Q7: wheel step sizes per modifier on knobs and the tempo.
- Q8: Esc in the Browser search in the Clip-launch layout clears the box (Live).
- Q3 is the BandLab live pass, which is not possible without the owner's login.
