# Round 190zc-W: FL evidence for the B13 tool-window rows (0.1.35)

Clean-room: behaviour, strings and constants read from FL Studio 2026's own files (FLEngine_x64.dll 22,227,016 bytes,
Oct 8 build, same file as round 187a's Ghidra project; the Loop Starter's Python bytecode under System/Tools/Chord
progression; genres.lstj) and the online manual. No code or data copied; LYNX's code is its own.

## 1. Event editor: Relocate events, Auto smoothing (ledger C-eventEditor 2a7f23, pianoroll-0312 / -0313)

| Item | FL evidence | What FL does | LYNX (this round) |
|---|---|---|---|
| Where | manual "Event Editor": main menu ... Time markers, Target control, **Relocate events**, **Auto smoothing**, Center; FLEngine form items `EERelocateMenu` / `EESnapModeMenu` (AutoCheck) | two switches at the end of the main menu | the editor has File and now Edit buttons; the two switches close the Edit menu (separator before them) |
| Relocate events default | form item `EERelocateMenu`: Caption, `Checked` = true; handler at 0x0121d050 flips the byte at 0x0152c369, which is 1 in the file's `.data` | on by default | on by default (`flsettings eventRelocate`, ui-options.txt `flEventRelocate`) |
| Relocate events hint | "Adjust room for inserted or deleted events" | | menu text only (FL's hint goes to the hint bar) |
| Relocate events effect | manual: "When deselected, paste commands will overwrite any existing events and Cut/Delete commands leave gaps. When selected, pasted commands will be insert and the Cut/Delete commands will shift forward all events". Code: delete 0x00eac420 erases [start, end) then, with the byte set, moves the later events back by the length; paste 0x00eacb30 with the byte set moves the events from the start on by the selection's length, then erases [start, min(end, start + clip length)) and writes the clip | | `eventedit::remove`, `eventedit::paste` (tests/EventEdit190zcWTests.inc) |
| Auto smoothing default | form item `EESnapModeMenu` has no `Checked`; handler 0x0120b210 flips the byte at 0x016ba820 in `.bss` (0 at start) | off by default | off by default (`flEventAutoSmooth`) |
| Auto smoothing hint | "Draw smooth event curves"; manual: "When checked, the drawn events are automatically interpolated upon release of the mouse button" | | |
| Auto smoothing effect | mouse-up 0x00e4c3b0: for the drawing tools, with the byte set, the stroke's range (widened by the snap) goes to 0x0105fed0 with smoothing on. That collects the (tick, value) events of the target in the range, 100 at a time; each run 0x0105fd20 evaluates a curve at t = i / n, n = half the range's length, and joins the samples with straight lines (0x0105f8b0, one event per tick, clamped to the next sample's value). The curve (0x01053310) is a uniform cubic B-spline (weights 2/3 − d² + d³/2 for d < 1, (2 − d)³ / 6 for d < 2); its control points are solved so it passes through the points (0x010530d0: rows 1/6 4/6 1/6, the end rows and three coincident points as identity rows; 0x01052bf0 eliminates) | | `eventedit::autoSmooth`: the same curve and sampling on LYNX's step grid; the outer control points mirror the ends (FL leaves those two slots unset: LYNX's choice) |
| Edit menu | manual: Cut (Ctrl+X, needs a selection), Copy, Paste (Ctrl+V; without a selection at the pattern's start), Delete (Del; without a selection deletes all), Select all (Ctrl+A), Insert space (Ctrl+Ins), Delete space (Ctrl+Del), Insert current controller value, Turn into automation clip | | Cut, Copy, Paste, Delete, Select all, Insert space, Delete space (keys from the Piano roll's key-map actions). Not built: Select previous / next, Insert current controller value (the "To automation..." button is Turn into automation clip) |

## 2. Loop Starter: the 8 FL change-log rows the ledger had as unknown (ledger C-loopBrowser 4f8f08)

Read from `control_rack.pyc`, `util_rack.pyc`, `constants_rack.pyc` (pycdc / pycdas), `Notes/genres.lstj` (v2.0.2) and
FLEngine's strings.

| Change-log row | FL evidence | LYNX |
|---|---|---|
| flchg-0150 "popup menu arrow button next to Loop Starter dice buttons" | FLEngine channel dice menu 0x01034d90 (-Sound, Replace sample, Generate steps, Locked, -One-shot category) | built: a ▾ button right of each row's dice opens that menu |
| flchg-0248 "improved channel volume when adjusting sample gain", flchg-0319 "volume adjustments more strict" | `update_channel_volume`: target = mean of `global_loudness_targets.oneshots[tag]` (kick −14, snare −18 ... dB) + the genre's `volume_target_adjustments` + the tag's `loudness_adjustment`, minus the sample's own loudness from FL Cloud's metadata (`sampleLufs` / `rmsDbTotal`); mode `relative` (CHANNEL_VOL_UPDATE_PROPS 0.9 / 0.92, limits −80..0 dB) | not built: LYNX's kit samples are local files without FL Cloud's loudness metadata (OPEN, needs a loudness pass over the local packs) |
| flchg-0341 "vary step generation biasing between drums of the same type" | the Markov sequencer (`States/markov`, MORPH_EXTRA_SEED_BIAS_WEIGHT 0.2, INIT_PATTERN_SEED_BIAS 10) | not applicable: LYNX's steps play the preset's own bar variants (round 168b), no Markov morph |
| flchg-0355 "more helper hints when Loop Starter is first enabled" | FLEngine: the "Loop starter tutorial" (8 steps: "Click the Loop Starter icon to open Loop Starter", "Choose a Genre you like from the list", ... "Click Send to the Playlist icon") and the dice's popup with -Genre and Options › "Show when enabling Loop Starter" (Checked) | LYNX: a hint on every control of the window and the empty window's text; the guided tutorial is part of the in-app tutorial work (owner 12-02), OPEN here |
| flchg-0366 "stop playback when the Loop Starter genre is changed" | change log | built: changing the genre stops the transport first |
| flchg-0367 "the default Loop Starter genre is now different" | genres.lstj `default_genre` = "edm" | covered: LYNX reads `default_genre` from FL's file (LoopStarter.cpp `config.defaultGenre`), "edm" without FL |
| flchg-0368 "use 'Loop step channels' mode for Loop Starter step channels" | `set_channel_looping`: the genre's `metric_structure.drums_midi.default_looping` (["bar", 1] in 11 genres, ["bar", 2] in 6) → the channel's loop point (FL_LOOPING_VALS bar = −3, or N bars in steps) | not built: LYNX writes the full 4 bars of steps (the preset's bar variants), so a channel loop point changes nothing audible; OPEN as a file-level detail |

## 3. Plugin database: "Add to plugin database (flag as favorite)" (ledger C-pluginPicker 3b2425)

FLEngine strings (wrapper menu `AddToPDBMenu`): with no Plugin database folder selected in the Browser FL says "Plugin
database|Please first |select| or |open| the plugin database subcategory folder(s) that describe this plugin best, then
select add to plugin database again."; with one or more selected it confirms "<plugin> will be added to the plugin
database, as a favorite. Remember that you can create your own category folders in the plugin database. this
subcategory: / these subcategories: ..." and writes `<name>.fst` (the state), `<name>.png` (the editor's thumbnail) and
`<name>.nfo` (`Bitmap=`) into each folder. The Browser's quick way (`SBAddToPDB`) warns that the plugin's own window also
verifies it, categorises it, saves a thumbnail and the favourite preset.
