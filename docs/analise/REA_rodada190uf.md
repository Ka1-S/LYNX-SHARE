# Round 190uf — "stretched clips don't loop properly in latest" (Discord, sidthenugget, 0.1.32)

Report (#general, 12-01 22:49 / 12-02 22:37): "stretches clips don't loop properly in latest" — "fill one or 2 bars,
stretch the clip 3-4 times and you will see there is a big gap between where it should loop ( bar 3 )"; 22:48 "ghost
notes seem to work fine". Earlier reports by the same user (11-23 … 11-24) were about Track-only mode, the Simple layout
and track clips ("Clips own their notes"), and 0.1.31.2's hotfix 190ra ("stretched track clips looped their first bar").

## 1. FL Studio 2026 (12-02; /R renders and one live look, no input, no audio recording)

Projects written by LYNX's own `.flp` export (lab `~/lynx-scratch190uf/lab/lab1.cpp`, `lab3.cpp`): a Sampler with a 60 ms
1 kHz click (`C:\Users\kauan\lynx-test\p190uf\click.wav`), 120 BPM, one quarter-note click per beat, the pattern's clip
made 3-4x longer. Rendered with `FL64.exe /R /Ewav` (`s/flr.sh`: GUI + FL locks, idle gate, FL closed by its PID);
onsets by `lab/onsets.py`. Files and renders in `C:\Users\kauan\lynx-test\p190uf\` (`fl\*.wav`).

| file | pattern | clip | FL 2026 render |
|---|---|---|---|
| c1e / c15e / c2e / c3e | notes on 4 / 6 / 8 / 12 beats (1, 1.5, 2, 3 bars) | 4 / 6 / 8 / 12 bars (item section 0..len, as FL saves a resized clip) | 8.0 / 12.0 / 16.0 / 24.0 s long; clicks on the pattern's beats **once**, silence after |
| ctaile | 8 beats, the last note 1.5 beats (its end past bar 2) | 8 bars | once, silence after |
| cset4e | 8 beats, 0xA4 pattern length 4 bars | 12 bars | once, silence after |
| cstepse | 4 step notes | 4 bars | once |
| c1 … c3b (LYNX's export: **no section**, start / end −1) | as above | as above | the render ends at the **pattern's** length (c1: 2.0 s = 1 bar; c15: 4.0 s = 2 bars; ctail: 6.0 s = 3 bars; cset4: 4.0 s = 2 bars): FL reads an item without a section as its pattern's own length, whatever the item's length says |
| short / shorte | 8 beats (2 bars) | 1 bar at bar 1 and at bar 5 | short (no section): **8 clicks** at each clip (2 bars); shorte (section 0..1 bar): 4 clicks at each |

Live look (`shots/fl-stretched-clips.png`, `@2x`; FL opened with `gui.flp`, six stretched clips): FL draws each
stretched clip with the pattern's notes **once** and the rest of the clip empty; no repeated notes, no notch / loop marks.

So: FL 2026 does not repeat a stretched pattern clip (as round 168k measured). LYNX's "Stretched pattern clips loop their
pattern" (Settings › LYNX extras, on by default since issue #25) is LYNX's own; its period is the pattern's length by
FL's rule: the notes' end rounded up to whole bars (1.5 bars → 2, a tail past bar 2 → 3, 11 beats → 3 bars; the /R
render lengths above), or a length set for the pattern.

Seen on the way, not changed here (FL question for the owner): FL's /R of cset4 (0xA4 = 4 bars, notes in 2 bars, item
without a section) lasted 2 bars, so FL 2026 does not take 0xA4 as the natural length of such an item; LYNX's import
reads 0xA4 as the pattern's set length (round 168j). LYNX's exports now always write a section for a set length, so
the exported files no longer depend on it.

## 2. LYNX before (0.1.32 release `LYNX-0.1.32-alpha-linux-x86_64.tar.gz`, sha256 OK, and rollup s45 6c347764f)

`--export` of three projects (`proj/repro-*.lynx`; their state is what the UI makes, see §3), onsets by beat
(`shots/renders-before.png`), identical in the release and on the rollup:

| project | repeats |
|---|---|
| repro-plain: an automatic 2-bar pattern, clip 8 bars | every 2 bars (correct) |
| repro-trackclip: a track clip the pencil drew 8 bars long, 2 bars written, clip 16 bars | bars 1-2, then **silence until bar 9** |
| repro-simple: the Simple layout's empty 4-bar Instrument clip, 2 bars written, clip 12 bars | bars 1-2, **silence 3-4**, 5-6, silence, 9-10 |

Patterns of 1, 1.5, 2 and 3 bars, a tail across the bar line, step-only notes and a set length all repeated where FL's
rule says (they were never wrong); the drawing matched the sound in every case (the reporter: "ghost notes seem to work
fine").

## 3. Cause

`Pattern::effectiveLength` (the loop period) is `lengthTicks` when it is set. Two LYNX-own places set it from a drawn
length, not from the user:

- the Playlist pencil on a track whose clips own their notes, in Track-only mode and in the Simple layout
  (`trackclips::pencilMakesNewClip`, round 190qu) draws a new empty clip `lastTrackClipLength` long — the length of the
  last clip resized on that track — and `trackclips::newClip` made that the pattern's set length. Stretch one clip to 8
  bars and every clip drawn after it is an 8-bar pattern;
- the Simple layout's new Instrument / Pads track (`emptyBars = 4`, `simpletracks::ensurePattern`, `addPads`): a set
  4-bar pattern.

Round 190ra (0.1.31.2) grew such a set length with notes past it, but nothing let it shrink to notes inside it.

## 4. Fix

`Pattern::draftLength` (core/Song.h): the length was drawn to write into. It holds while the pattern has no notes; with
notes `setLength()` is 0 and `effectiveLength` is FL's automatic length (notes rounded up to bars). Set by
`trackclips::newClip`, `simpletracks` (empty Instrument, `ensurePattern`) and `SimpleWorkflow::addPads`. Cleared when the
user picks a length (Channel rack length box / menu, the pattern menu, Remote `lengthTicks`). Every reader of a set
length goes through `setLength()` (rack length box display, `growSetLengthToNotes`, channel-loop burn, clip loop ops,
pattern split, `sameContent`, Remote, ALS export, .flp 0xA4, History's label). `followPatternLengths` never shrinks a
draft's clips (2 bars written into an 8-bar clip leave it 8 bars, repeating; a 1-bar clip still grows with its notes).
Project file: `"draftLength": true` beside the drawn `"length"`, so a project reopens exactly as it was saved; the copy
for 0.1.32 drops the key and, for a written draft, the length too (0.1.32 then plays the automatic length, the same
sound). Old projects keep their set lengths (unchanged sound; the reply tells the user how to switch one to Automatic).

`.flp` export: a pattern clip off its pattern's automatic length (stretched, shortened, a set length, or an offset) now
carries its section (start / end), as FL saves a resized clip; a clip at its pattern's own length keeps FL's "no
section". Before, LYNX's export of a stretched clip played in FL only as long as its pattern. The import is unchanged
(25 of 8,735 section-less items in FL's 128 demo / render-test projects differ from LYNX's pattern length; which one FL
uses there was not measured, so the import keeps the item's length).

## 5. Tests

- `--round190uftest` (src/Round190ufCheck.inc, also in `--selftest` as `round190uf`): 56 checks — per case the pattern's
  length, the render's sounding beats against FL's rule written out apart from LYNX's code, and with the option off FL's
  once (as FL 2026's /R); the Playlist's drawn notes per beat (snapshot); the reporter's gestures through the real
  Playlist (pencil clip A, its edge to 8 bars, pencil clip B = 8 bars, 8 notes with the Piano roll's pencil, B's edge to
  16 bars: B is 2 bars long, its clip stays 8 then 16 bars, the render repeats from bar 3); the project file (B reopens 2
  bars; a draft, empty or written, reopens exactly), the copy for 0.1.32 (a written draft without "length", an empty one
  with its drawn length), the .flp sections and the trip back.
- Unit tests `cliploop190uf_*` (6 tests, 31 checks); round 190ra's tests follow the draft rule (an old file's set length is
  still mended by the next edit).
- The reporter's clip exported by this build (`rt.flp`: section 0..16 bars, the pattern automatic) and rendered by FL 2026
  /R: 32 s long (the clip's 16 bars), the 8 notes once — FL's own behaviour; LYNX imports it as a 16-bar clip of a
  2-bar pattern (repeats from bar 3 with the extra on).
- Renders of FL-style patterns (1 / 1.5 / 2 / 3 bars, tail, set length, steps) and of 0.1.32's saved projects: identical
  between the 0.1.32 release and this build (old projects keep their set lengths).
