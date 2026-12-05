# REA gap hunt and details pass 0.1.34: FL Studio 2026, Ableton Live 12, BandLab and FL Studio Mobile (round 190vp, 2026-12-05)

This is the every-version gap hunt and details pass for 0.1.34. FL Studio 2026 (26.1.7) and Live 12.4 have not changed
since round 190ta's judgement for 0.1.33 (`COVERAGE-0.1.33-TECH.md`). So this round did three things:
- re-judged the open rows on the 0.1.34 rollup;
- looked for gaps the ledger does not hold;
- checked FL and Live live, under the GUI lock, for the tool windows, menus and small behaviours that settle open rows.

Nothing was built in this round. The quick wins went to a build round as interim reports. The rest is queued for 0.1.35.

## Bases and method

| Item | What |
|---|---|
| LYNX | `origin/wip/rollup034` 4e89d7fe3d (0.1.34 rollup, batch 5) |
| Ledger | 190ta's `ledger-rows-190ta.json` (7,882 rows; FL, Live, Live natives, BandLab, FL Studio Mobile, GarageBand) |
| FL | FL Studio 2026 26.1.7, live session 12-05 16:12-16:26 (project: a copy of the "Thief" demo, closed without saving) |
| Live | Live 12.4.16 Trial, live session 12-05 16:27-16:36 (a set from round 190ug, copied; closed without saving) |
| BandLab / FLM | public docs and change logs (FLM 4.9 → 5.0.8, BandLab 2025-2026), earlier shots of rounds 190p / 190jr / 182d |

**Static side.** Three helpers did the static work:
- an FL re-judge of the open FL rows on the rollup;
- the Live 12 install's own files: the What's New lesson text, the `.als` schemas from 11.0 to 12.4, and the Core Library;
- BandLab / FLM docs.

LYNX's status was read in the code, with `path:line` citations. FL facts come from the form inventories (rea190bc /
rea190bk), FL's `WhatsNew.htm`, and UTF-16 strings of `FLEngine_x64.dll`. No decompiler or JVM was needed this round:
the PC's memory is faulty, so the round kept to strings and captures.

**Live side.** Every input batch:
- held the GUI lock (and FL's lock for FL), only for the session;
- passed the idle gate and `safeinput`;
- ran the input wall only for the seconds of the batch.

The wall log did not grow, and no audio was recorded. Both apps were closed with "No" to saving. Live's trial box was
answered OK.

Safety note for FL rounds: on this PC, **Alt+R** (FL's Randomize) is also the graphics driver's performance-overlay key,
as Alt+Z is. The overlay came on once and was turned off at once. Open the Randomizer from the Piano roll's Tools menu.

## 1. What moved since 0.1.33

**Since `v0.1.33-alpha`: no FL, BandLab or FLM row moved.** The 43 rollup commits do not touch an FL menu or form
row. They are:
- LMMS import and the Ableton batch;
- #399, the Tools guide, perf work and #375;
- #400, Analyse sample / Recent downloads, Diptych;
- the crash fixes #401-#408.

The Simple-layout and FLM files are unchanged, except the folder import's extension list.

**190ta judged on rollup033 step 10, not on the tag.** Commits later in 0.1.33 moved **11 FL rows to covered**:
- Discard lengths (Shift+D);
- the Playlist track menu's Show ghost notes;
- the seven Target links rows of the channel window;
- the Save as window's "Copy used samples" and the recorded / rendered files action.

Four ledger rows were mis-judged by 190ta:
- **Clone track's routing question:** covered, `PlaylistComponent.cpp:15448`.
- **"Create variants when stretching", menu item and option:** covered, `:10362`.
- **Channel menu "Ungroup selected":** should be excluded. 190ta's own live check found no group items in FL's channel
  menu.

**Open FL rows of value ≥ 2: 643 → 628.**

**Live:** three rows the ledger marks covered are covered only for Playlist clips, not for Session grid clips: Slice to
New MIDI Track, Convert to MIDI, Separate Stems (§4).

## 2. Quick wins for 0.1.34 (sent to the build round on 12-05)

All are small, safe, need no design decision, and change nothing in saved files or sound.

**FL Studio (Pattern layout):**

| ID | Change | FL proof |
|---|---|---|
| QW-F1 | Browser "Delete file..." gets "Remember my choice" | WhatsNew 26.1.1 #21861; FLEngine message id `BrowserDeleteFile` |
| QW-F2 | Patterns › Select in playlist (Shift also zooms) | form inventory `PSPatChanSelectPLClipsMenu` |
| QW-F3 | Patterns › Random color (with #407's work) | `PSRandomColPatMenu` |
| QW-F4 | Patterns › Open in project browser, Ctrl+Shift+P | `PSPatPBMenu`, ShortCut 24656 |
| QW-F5 | Channel rack › Create layer with selected channels | `ChanCreateLayerMenu` |
| QW-F6 | DirectWave: Up / Down pick the previous / next zone | WhatsNew 26.1 #21913 |
| QW-F7 | Audio clip › Chop › Chop into regions | `EEAUChopRegMenu` |
| QW-F8 | Audio clip › Chop › Trim outside selection | `EEAUChopSelMenu` |
| QW-F9 | A hint after Reverse selected audio clips | WhatsNew #20225 |
| QW-F10 | Export › Split mixer tracks: Master / Current boxes | WhatsNew 26.1.6 #22573; `SplitMasterBox` / `SplitCurrentBox` |
| QW-F12 | Mixer title bar "+": "Add a new track after the selected track", right after the inspector button | `AddTrackAfterSelectedBtn`; live (§3.5) |
| QW-F13 | Tools menu labels "Randomize..." and "Glue" (LYNX said "Randomise..." / "Glue notes") | live Tools menu |
| QW-F14 | Riff machine step order: 4 Mirror, 5 Levels (LYNX had them the other way round), and FL's hints | live (§3.1) |
| QW-F15 | Key labels: None / All notes / Root notes (FL's default) / Highlighted notes, and White notes only | live (§3.4) |

**Live 12 (Clip-launch layout):**

| ID | Change | Live proof |
|---|---|---|
| QW-L1 | Rename Device (title-bar menu, Ctrl+R) on LYNX's existing slot title; `.als` `UserName` ↔ title | live (§4.4) |
| QW-L2 | Optimize Arrangement Height (H): a toggle (the second H restores the heights), only while the computer MIDI keyboard is off | live (§4.2) |

**Simple layout (BandLab / FL Studio Mobile):**

| ID | Change | Proof |
|---|---|---|
| QW-S1 | "Unsolo all" in the Simple track menu | FLM 5.0.0 |
| QW-S2 | Rotate left / right on a Drum Machine row | FLM 4.9 Drums sequencer |
| QW-S3 | Tools guide rows for each Simple dock part | the owner's 12-02 tutorial goal |

**Withdrawn after the live look:**
- **Channel rack Play / pause pattern.** The form has the button, but FL 2026's docked rack title bar does not show it.
  It is held until the detached rack has been checked.
- **Rack variation commands** (Recall Last Used and others). In Live these are Map-mode targets, not menu items. Live's
  variation menu is Delete / Duplicate / Rename, which LYNX already has.
- **"Plugin database" in the Replace menu.** It is not in the Channel rack's Replace menu. The channel window's menu is
  still to be checked.

## 3. FL Studio 2026, live findings

### 3.1 Riff machine (Alt+E)

The window is "Piano roll - riff machine". It is **eight tabbed steps**, and each tab is the form of one Piano roll tool:

| Tab | Step caption | The step's form |
|---|---|---|
| Prog | 1. Creates the progression | chopper: Pattern (folder, arrow), Time mul, Levels, Absolute pattern, Group notes |
| Chord | 2. Turns into chord progression | chopper |
| Arp | 3. Adds arpeggiation | arpeggiator: Pattern, Range, Sync, Time mul, Gate, Levels, Group notes |
| Mirror | 4. Flips / mirrors | flip: Flip horizontally (Preserve start times), Flip vertically |
| Levels | 5. Humanizes note levels | randomizer levels: Reset before processing, Bipolar, Seed ◀▶ |
| Art | 6. Interprets performance | articulator: Multiply, Gap, Variation, Seed ◀▶, Chop chords, Use lengths |
| Groove | 7. Adds groove | quantizer: Template, Start time, Sensitivity, Duration, Levels |
| Fit | 8. Restricts & transposes | limiter: Key / scale, Snap, Keyboard range / transpose, Wrap to top / bottom |

Each step also has:
- an enable LED;
- Reset and Random;
- a fold-out "Advanced settings".

The footer holds Preview up to current step, Work on existing score, Length, Start over, Throw dice and Accept. FL's
hints:
- Throw dice: "Randomize all steps";
- Start over: "Reset all steps";
- Preview: "Only preview up to the selected step";
- Work on existing score: "Work as effect on the existing score".

**Opening the Riff machine starts pattern playback**, seen twice. Esc closes it, puts the notes back, and leaves the
song playing. The other tools do not start playback.

**LYNX today:**
- one list of eight step toggles and two pattern choices, with "Throw dice" picking hidden options;
- the steps run with Levels before Mirror (fixed by QW-F14);
- every step's own form already exists in LYNX as a tool panel, so FL's tabbed window is mostly composition (M,
  0.1.35).

### 3.2 The other tool windows

| Tool | FL 2026 controls | LYNX |
|---|---|---|
| Arpeggiator (Alt+A) | Pattern; Options: Pattern, Range, Sync, Time mul, Gate, Levels, Group notes | covered (FL arpeggiator part) |
| Quantizer (Alt+Q) | Template; Start time, Sensitivity, Duration + "Quantize end time"; Levels | covered; LYNX also shows a Grid swing control FL 2026 does not show |
| Strumizer (Alt+S) | Start: Time and Velocity Strength / Tension, Preserve end, Trigger ahead; End: Time Strength / Tension; Chop chords, Alternate direction | different shape (Spread / Curve / Velocity per note / Direction / Alternate / Keep the ends): M |
| Flamer (Alt+F) | Time, Absolute / Before, Velocity, Group notes | covered (LYNX adds presets) |
| Claw machine (Alt+W) | Period, Trash every, Time dist, Stretch to compensate, Remove short notes | covered |
| Articulator (Alt+L) | Multiply, Gap, Variation, Seed ◀▶, Chop chords, Use lengths | covered; Seed is a slider in LYNX |
| Chopper (Alt+U) | Pattern; Time mul, Levels, Absolute pattern, Group notes | being reworked for #411 |
| **Randomizer** | **Pattern** section, on by default (it fills the pattern with random notes): Octave, Range, Key / scale, Length, Variation, Population, Stack, Random portamento, Glue same notes, Seed ◀▶. **Levels** section: levels, Reset before processing, Bipolar, Seed ◀▶ | **levels only**: the Pattern section is missing (M) |

FL's tool windows have Reset and Accept only. Esc or the close box cancels. LYNX keeps its Reset | Cancel | Accept frame
(an earlier design decision), and Esc cancels there too.

The 190ta ledger filed the Randomizer's Pattern rows (prtools-0450 to 0471) under the Riff machine. They belong to the
Randomizer.

### 3.3 Piano roll menu and View

The main menu has these groups:
- File, Edit, Tools, Stamp, View, Snap, Select, Group, Zoom, Time markers;
- Target channel, Target control;
- Auto smoothing, Preview notes during playback;
- Center (Shift+0);
- Detached.

View has these sections:
- **Grid:** Grid color, Grid contrast, Invert grid, Time segments.
- **Content:** Keep labels on screen, Shadow, Rounded, Note colors.
- **Time:** Incremental scrolling, Precise time indicator, Mini piano roll preview.
- **Helpers:** Note grid highlights (Alt+B), Scale highlighting, Show chord name for selection, Note length in note
  properties, Ghost channels (Alt+V), Editable ghosts (Ctrl+Alt+V), Background waveform (Alt+N).
- **Piano roll:** Keyboard options, Swap panels, Flip separator (Shift+Enter), Remove background picture.

### 3.4 Keyboard options › Key labels

- Keyboard styles: Classic / **Modern** (on) / Flat / Dark / List.
- Key labels: Presets ▸ (Set defaults, Save preset as..., Browse presets...); then None / All notes / **Root notes**
  (FL's default) / Highlighted notes (greyed without scale highlighting); then White notes only (a check, greyed in Root
  notes mode).

LYNX has one on / off setting. QW-F15 builds the modes; the Presets come later.

### 3.5 Mixer and Channel rack title bars, channel menu

**Mixer title bar, with FL's hints, left to right:**
1. Mixer options
2. Multi-touch control
3. View waveforms (Alt+W)
4. View extra volume / stereo properties
5. View / swap track inspector (Ctrl+Enter)
6. **"+" Add a new track after the selected track**
7. the layout name ("Mixer layout")

LYNX has the Alt+W action but none of these buttons. The "+" is QW-F12; the others are 0.1.35.

**Channel rack title bar:** the options arrow, "Turn loop starter mode on or off" (with Shift), the filter, and the
title. There is **no Play / pause button** in FL 2026's docked rack.

**Channel button menu (FL 2026):**
- **Left column:**
  - Piano roll (F7), Graph editor
  - Rename, color and icon..., Change color..., Random color, Change icon...
  - Cut itself, Show waveform preview (greyed)
  - Insert ▸, Replace ▸, Patcherize, Clone, Delete...
  - Assign to new instrument track
- **Right column:**
  - Cut, Copy, Paste
  - Fill each 2 / 4 / 8 steps, Advanced fill..., Auto fill (greyed)
  - Rotate left / right (Shift+Ctrl+Left / Right)
  - MIDI channel through, Receive notes from ▸
  - Create DirectWave instrument..., Burn MIDI to ▸

**Channel › Replace ▸:** Open plugin picker, More plugins..., the categories (tree view), the plugins, then the view
modes Categories / Simple / Tree. There is no "Plugin database" item here.

## 4. Ableton Live 12.4, live findings

### 4.1 Session clip menus

**Audio clip:**
- Cut, Copy, Duplicate, Delete
- Rename (Ctrl+R), Edit Info Text, Extract Groove(s), Deactivate Clip (0)
- Show in Browser, Show in Explorer
- Freeze Track, Bounce Track in Place, Bounce to New Track (Ctrl+B), Paste Bounced Audio (Ctrl+Alt+V)
- Crop Clip (Ctrl+Shift+J)
- **Slice to New MIDI Track, Convert Harmony / Melody / Drums to New MIDI Track, Separate Stems to New Audio Tracks**
- Remove Stop Button (Ctrl+E), Create Follow Action Chain (Ctrl+Shift+Enter, offered with one clip too)
- Select on Launch (Pref)
- the colours

**MIDI clip:** the same without the Show-in group and the convert group, plus **Export MIDI Clip...** after Deactivate
Clip.

LYNX's grid-clip menu lacks the convert / slice / stems / bounce group; the Playlist has those actions. Queue 0.1.35
(M).

### 4.2 Keys

- **B held about one second:** Draw Mode is on while the key is held and off on release. A tap toggles it and it stays.
  This is "momentary latching" (Lessons, "Keyboard Workflow").
- **H in the Arrangement:** the tracks fill the view height. A second H restores the heights. The set is marked
  modified.

### 4.3 Clip View (MIDI)

**Clip panel:** Start / End, Duplicate, Loop, Position / Length, **Signature 4 / 4**, Groove, Scale.

**Pitch & Time:**
- the range, Fit to Scale, Invert;
- Add Interval;
- a **Stretch knob** (×1.0) with ×2 and /2;
- Set Length (Grid), Humanize (10 %), Reverse, Legato.

**Lanes:** "Show Lane: Velocity / Release Velocity / Chance". The Chance lane stacks under the Velocity lane. Its footer
is "Randomize [50 %]" and "Group: Play All / Play One / Ungroup". Randomize lowers chances only (never above 100 %) and
selects all notes. The exact law is not measured yet.

**MIDI Tools lists:**
- **Generators:** Rhythm, Seed, Shape, Stacks, Euclidean; under User, Max MIDI Generator.
- **Transformations:** Arpeggiate, Chop, Connect, **Glissando (MPE)**, **LFO (MPE)**, Ornament, Quantize, Recombine,
  Span, Strum, Time Warp, Velocity Shaper; under User, Max MIDI Transformation.

LYNX has every one except Glissando and LFO.

**Euclidean** has two tabs:
- **Pattern:** four rings with Rotation per voice, and a dice in the middle.
- **Voices:** a pitch per voice (D#1 / D1 / C#1 / C1) with arrows that shift all of them, and a velocity per voice.

Steps, Density and Division sit below. LYNX's Euclidean has one voice.

**Find and Select** (the magnifier in the Notes header): [filter ▾] [value ▾] Invert, Select.
- The filters are Pitch, Time, then Chance, Condition, Count, Duration, Scale, Velocity.
- Condition has three toggles: Active, Chance, Vel. Deviation.
- A changed filter shows a dot in its chooser.

### 4.4 Racks

- **Macro Variation menu:** Delete (Del), Duplicate (Ctrl+D), Rename (Ctrl+R).
- **Drum Rack title-bar menu:**
  - Cut, Copy
  - **Rename (Ctrl+R)**, Edit Info Text
  - Delete, Group (Ctrl+G), Ungroup, Fold, Show Preset Name
  - Save as Default Preset
  - **Swap All Pads Next / Previous (Ctrl+Right / Left)**, Save as Similarity Reference (Ctrl+Up), Return to Reference
    (Ctrl+Down)
  - Simpler ↔ Drum Sampler
- **Simpler's sample menu:**
  - Manage Sample, Show in Explorer
  - Normalize Volumes
  - Crop Sample, Reverse Sample
  - Next / Previous Similar and the reference items

## 5. Live 12: new gaps from the static side (not in PLAN-0.1.34-LIVE)

These come from Live's own lesson text and the `.als` schema diff 11.0 → 12.4. LYNX's status was read in the code.

| Gap | LYNX | Size |
|---|---|---|
| Grid-clip menu: slice / convert / stems / bounce (§4.1) | Playlist only | M |
| Separate Stems as a group track (source effects copied, source muted); time-selection and Browser forms | FL's form | M |
| Linked tracks and multi-track comping | none | L |
| The Control Bar's scale follows the playing clip; new clips take the current scale | one project key | M |
| "Use Current Scale" on MIDI effects and Meld / Resonators | dropped on import | M |
| Find and Select bar (§4.3) | FL-style select tools | M |
| Clip View and Device View at once | one page at a time | M |
| Bounce Group in Place / to New Track, Paste Bounced Audio | Bounce Track in Place | M |
| Swap All Pads, similarity reference (§4.4) | per pad | S-M |
| Momentary latching of toggle keys (§4.2) | none | S |
| Optimize Arrangement Height (H) | none | S (quick win) |
| Rename Device, `.als` UserName | slot title exists | S (quick win) |
| Stretch knob; Chance Randomize | ×2 / ÷2; velocity only | S each |
| Glissando and LFO (MPE) tools; Euclidean with four voices | none; one voice | M; S-M |
| Automation keyboard workflow; Alt+0…7 focus keys | none; Alt+digits = recent projects | M; S |
| Clip launch velocity, program change, clip signature | none | S-M |
| 12.4 device parameters on import: Delay LFO time modes, Auto Pan-Tremolo modes, Chorus-Ensemble taps | partial | S each |
| Browser sort, labels, Quick Tags, Auto Tags | `#tag` search only | M each |
| Tuning systems (.ascl); Tempo Leader per clip | none | L; S (report) |

Confirmed covered: Follow Actions (10 kinds, chance, linked / unlinked, multiplier, jump), launch modes and legato,
probability groups, the generators and transformations above, Freeze Track's key, `#tag` search.

## 6. BandLab and FL Studio Mobile

No open ledger row moved. New since late 2025:

**FLM 4.9 → 5.0.8.** Already covered in LYNX:
- smart solo, fine adjust, auto-scroll;
- reset working time, zoom to fit;
- reduced animations, time-selection editing.

Open:
- "Unsolo all" in the track menu (quick win);
- Drums-row Rotate (quick win);
- paste preview;
- a drum-kit picker with preview;
- arpeggiator + "Burn notes to track";
- unzip of sample packs;
- right-click on the snap magnet.

**BandLab:**
- **Mastering:** 11 intensity levels and a 3-band EQ after the preset. LYNX's Finish dock is continuous and has Tone
  Low / Mid / High, so this is covered.
- **Splitter:** 7 stems with MIDI export. LYNX has 6 stems; adding stems → MIDI is M. A strings stem has no open model.
- **AutoPitch:** 18 effects in categories. Answer: LYNX Tune presets by category, our own content.
- **Retune:** already in the NewTone plan.

BandLab's own help pages refuse automated reads. A BandLab live pass still needs the owner's login.

## 7. Details pass (small behaviours)

**FL:**
- The Riff machine starts preview playback when it opens.
- Tool windows cancel on Esc and keep only Reset / Accept.
- FL's hint texts for the Riff machine and Mixer title bar.
- Key labels default to Root notes, with White notes only greyed in that mode.

**Live:**
- B is momentary when held.
- H toggles the track heights and marks the set modified.
- A changed Find and Select filter shows a dot.
- The Chance lane stacks under Velocity.
- Rack and variation items show their keys (Del, Ctrl+D, Ctrl+R, Ctrl+G, Ctrl+arrows).
- Live's Info View explains each hovered area. LYNX's hint bar and Tools guide do the same job.

The earlier details queue (0.1.33 items 72-79: undo names, Esc cases, Zoom level hint, reselect after undo, left edge,
wheel steps, "No Results") is in LYNX.

## 8. Owner questions (recommendation first)

1. **Middle-click on an empty Playlist.** FL opens the plugin picker; LYNX pans on a middle drag. Recommended: a plain
   middle click opens the picker, and a middle drag keeps panning.
2. **Per-clip stretch / pitch / reverse.** This needs optional per-clip fields in .lynx (0 = follow the channel).
   Recommended: yes, 0.1.35.
3. **Channel › Advanced fill...** opens LYNX's Euclidean tool today. Recommended: build FL's Advanced fill window there,
   and keep Euclidean in Tools.
4. **Time display "Middle unit" Beat.** Recommended: the FL look follows FL (Bar:Beat:Tick); Simple and Clip-launch keep
   LYNX's Bar:Beat:Step.
5. **Alt+0 … Alt+7.** These are Live's focus keys and FL's recent projects. Recommended: Live's keys in Clip-launch
   only.
6. **Separate Stems in Clip-launch.** Recommended: Live's group-track result there; FL's form in the Pattern layout.
7. **Linked-track comping.** Recommended: 0.1.35, together with the take-lane `.als` export.
8. **A LYNX MIDI-clip library** of about 60 clips, generated (no Live content), for the Clip-launch Browser.
   Recommended: yes.
9. **Momentary key latch.** Recommended: on in Clip-launch, with a LYNX-extras switch.
10. **BandLab key set for Simple.** Recommended: a "Keys: FL | BandLab" switch, FL by default.
11. **Paste preview.** Recommended: Simple only; the Pattern layout keeps FL's instant paste.
12. **Space with a sounding preview.** Recommended: in Simple, with the song stopped, Space stops the preview first.
13. **Simple layout additions.** Recommended: a drum-kit picker, Simple arpeggiator + Burn, and zip packs in Recent
    downloads, all in 0.1.35. Keep the Mastering Tone on a look change until a BandLab check is possible.
14. **Live licence.** The trial box said 11 hours left on 12-05 16:30. Four Live checks are still open: the Separate
    Stems result, scale follow, the Delay LFO lists, and Freeze on a group. They need a licence or a new trial.

## 9. Files

| What | Where |
|---|---|
| Tracker list (every gap: evidence, LYNX status, size, kind, recommendation) | `/mnt/e/lynx-work/rea034_190vp/GAPS.md` |
| Live captures (FL F1-F19, Live L1-L13) | `/mnt/e/lynx-work/rea034_190vp/s/CAPTURES.md`, shots in `raw/` |
| Static judgements | `static/fl-rejudge.md`, `static/live-gaps.md`, `static/bandlab-flm-gaps.md` |
| 0.1.35 queue | `tracker/QUEUE-0.1.35.md`, items 1-50 of the 190vp section |
