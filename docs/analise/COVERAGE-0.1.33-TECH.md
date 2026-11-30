# REA gap-hunt 0.1.33: FL Studio 2026 and Ableton Live 12 menus, keys and change log vs LYNX (round 190ta, 2026-11-30)

This is the every-version gap-hunt for 0.1.33. It re-judges the menu, toolbar, shortcut and window rows of the
obligation ledger (FL Studio 2026 26.1.7 and Ableton Live 12.4, unchanged since the ledger's capture) on 0.1.32 as
released and on the 0.1.33 rollup. It adds a new yardstick, FL's own change log for FL 2025 and FL 2026. It also fixes the
small FL-exact gaps it found on branch `rea033_190ta`. The previous function judgement was 190og (0.1.31,
`COVERAGE-0.1.31.md`). 0.1.32 judged only screens (190rq), so the "before" column here is 0.1.32 itself.

## Bases

| Column | What it is |
|---|---|
| **r031p** | 190og's judgement (rollup031 85ac7cacd + tabs2_190nz + helix4_khs3_190oc): the 0.1.31 numbers |
| **v032** | tag `v0.1.32-alpha` 46681b15d, 0.1.32 as released: **the score to compare with** |
| **r033** | `origin/wip/rollup033` a8f8741b2 (step 10): the 0.1.33 integration |
| **ta** | r033 + this round's branch `rea033_190ta` (§4) |

## Method

The method is the same as 190og's. The re-judging covered every FL and Live row that was not covered on r031p, plus the
covered rows whose citation no longer opens:

- **Rows judged:** 1,600 of them, in 7 clusters. These are the main menu, toolbar, shortcuts and Settings; the Channel
  rack, channel settings and Browser; the Piano roll and its tools; the Playlist, Mixer, plugin wrapper menu and MIDI
  link; Edison; Live Session and Detail; and Live Arrangement, devices and natives.
- **Diff-first:** a family whose files did not change keeps its status.
- **Citations:** every covered or partial status has a `path:line ('quote')` citation, re-opened in its own base by
  `tools/check_out7.py`. All 7 clusters plus the change log give **0 errors**.
- **Covered rows:** all 3,174 FL and Live rows covered on r031p still open in v032 and r033, except 4 whose quotes moved;
  those 4 were re-judged with the rest.
- **The new yardstick:** "Changes" items of FL 25.1.x / 25.2.x / 26.1.x in FL's `Help/WhatsNew.htm`, 555 rows. FL Cloud,
  FLEX, Loop Starter downloads, MIDI scripting, Gopher, ZGE and licence items are excluded (146). Each remaining row
  was judged like the others.
- **Classes:** every row still open was classed as an FL-parity bug, an FL-parity gap, a Live-layout gap or a LYNX-own
  idea.
- **Fix candidates:** a row was a "fix now" candidate only when FL's behaviour is proven by an existing source (form
  inventory, REA doc, change log, capture) and the fix is under an hour.
- **Tools and files:** the tools, inputs and per-cluster notes are in `/mnt/e/lynx-work/rea033_190ta/` (`tools/`, `in/`,
  `out/rejudge-*.md`). The merged ledger is `ledger-rows-190ta.json`.

Percent means (covered + ½ partial) / rows not excluded. Strict counts covered rows only. "Unknown" counts as not covered.

## 1. Scores

### 1.1 Functions (each cell: percent / strict / value-weighted)

| Program | Rows (not excluded) | r031p (0.1.31) | **v032 (0.1.32)** | r033 | **ta (this branch)** | Δ vs 0.1.32 |
|---|---:|---|---|---|---|---:|
| FL Studio 2026 | 3,581 | 73.5 / 67.8 / 81.3 | **74.9 / 68.8 / 82.4** | 75.0 / 68.8 / 82.5 | **75.9 / 70.5 / 83.3** | **+1.0** |
| Ableton Live 12 | 1,068 | 73.9 / 65.2 / 82.2 | **74.9 / 65.8 / 82.9** | 75.0 / 65.8 / 83.0 | **75.0 / 65.9 / 83.0** | +0.1 |
| Live natives | 121 | 67.4 / 42.1 / 74.4 | 67.4 / 42.1 / 74.4 | same | same | 0 |
| **FL + Live + natives** | 4,770 | 73.4 / 66.5 / 81.3 | **74.7 / 67.4 / 82.3** | 74.8 / 67.4 / 82.4 | **75.5 / 68.8 / 82.9** | **+0.8** |
| *FL 2025/2026 change log (new)* | 409 | - | *24.0 / 22.7 / 33.0* | *24.1 / 22.7 / 33.1* | *26.4 / 25.2 / 37.0* | *+2.4* |

The change-log percentage is low because 229 of its 409 rows are "unknown". Most of those are value-1 look tweaks, DSP
details and beta bug-fix lines that source alone cannot settle.

### 1.2 Rows of value ≥ 3 (used weekly or more)

| Program | Rows | r031p | v032 | r033 | ta |
|---|---:|---|---|---|---|
| FL | 1,409 | 93.8 | 94.0 | 94.0 | **94.5** |
| Live | 725 | 88.1 | 88.8 | 88.8 | 88.8 |
| Live natives | 78 | 81.4 | 81.4 | 81.4 | 81.4 |
| FL change log | 8 | - | 62.5 | 62.5 | **81.2** |

### 1.3 Moves

**0.1.31 → 0.1.32 (v032):**
- **FL:** 30 rows missing → covered, 33 missing → partial, 5 partial → covered, 4 unknown resolved.
- **Live:** 1 + 1 rows → covered, 5 partial → covered, 12 → partial.

Part of these moves are corrections: about 55 rows had the function already on r031p, and 190og's search words missed
it. Most are the Gross Beat / Articulator envelope menu (22 rows), Scale highlighting root notes and key labels (19
rows), the Browser's key-only actions and Freeze rows. The real 0.1.32 moves include:
- Transpose... (190ri);
- Help › Manual / What's new (190rs);
- Continuous scrolling (PR #308);
- Keep labels on screen (190qe);
- Safe overloads (190ok);
- clips use note colours (190od);
- Always collect and save (190qo);
- Move content left / right (190ri);
- Browse parameters;
- Transpose selected (190ri);
- the wrapper MIX LEVEL (#321);
- one row per plugin (190qi);
- Live's Duplicate Loop / Crop Clip / velocity Randomize (gap190og);
- stacked lanes (190on);
- Create scenes from sections (190ol);
- Re-Enable Automation (190oa).

**0.1.32 → r033:**
- 8 FL toolbar-button rows went missing → partial: the action can be pinned as a toolbar button (190ss, #352).
- Live arrangement header rows went → partial, for the linked Pattern-layout headers (190ss, #300).
- No regressions on either base.

**r033 → ta (this branch):** 65 FL rows, 10 change-log rows and 1 Live row (§4).

### 1.4 What is still open on r033, by class

| Program | FL-parity bug | FL-parity gap | Live-layout gap | LYNX-own idea |
|---|---:|---:|---:|---:|
| FL (value ≥ 3) | 95 (26) | 934 (111) | - | 90 |
| Live (value ≥ 3) | - | - | 326 (131) | 39 (4) |
| Live natives (value ≥ 3) | - | - | 66 (29) | 4 |
| FL change log | 42 | 271 (4) | - | 3 |

## 2. The key map vs FL's shortcuts

The FL shortcut codes come from the form inventory (ShortCut values). LYNX's defaults are in `src/core/KeyMap.cpp` on r033.

- **No FL key lands on a different LYNX action, with two exceptions.**
  - **Shift+D in the Piano roll.** It is FL's "Discard lengths" (0x2044): the notes become zero-length step notes. LYNX
    uses Shift+D for its own "Shrink to grid". Decided (coordinator, 11-30): match FL once LYNX's stored "no length" note
    exists; "Shrink to grid" then stays an unbound action in Manage shortcuts (QUEUE 59).
  - **F2 in the Browser: fixed.** FL's options menu (live, 11-30) gives F2 to "Find previous" and F3 to "Find next".
    LYNX had Shift+F3 = previous and F2 = rename a plugin. Now `browser.findPrevious` = F2 (Shift+F3 kept) and
    `browser.rename` is unbound (FL gives it no key).
- **FL keys LYNX leaves free.** Ctrl+Shift+P Open in project browser, Alt+Shift+G Enable groups, Alt+F1 Gopher and
  Shift+6 step-sequencer zoom.
- **FL keys this round binds.** Ctrl+Up "Collapse structure" in the Browser (FL's SBCollapseBtn hint and its options
  menu 0x4026). Ctrl+Enter / Ctrl+Left / Ctrl+Right in the Piano roll (FL's editor-wide EESelAroundSel / EESelPrev /
  EESelNext, 0x400D / 0x4025 / 0x4027, as the Playlist already had).

## 3. The extras list

Every extra that is on by default (`src/core/ExtrasDefaults.h`, onSince0132 / onSince0133 / onBefore0132) was read
against FL. None changes an FL key, click or gesture in the Pattern layout:

- `general.emptyDoubleClick`: FL does nothing on a double-click on the empty workspace.
- `playlist.midiDrop`: FL ignores a .mid dropped on its Playlist (#287).
- `playlist.sliceEscape`: FL does nothing with Esc while slicing.
- `playlist.stretchGripOther`: the Clip-launch and Simple layouts only.

No change is needed.

## 4. Fixed on `rea033_190ta` (FL-exact; proof per item)

| Area | What changed | FL proof | Rows |
|---|---|---|---|
| Piano roll › Time markers | **Add two...** (after Add auto; greyed without a time selection; FL's "Marker base name" prompt, then "<name> - start" / "<name> - end" at the selection's ends, FL 2026 live; the Playlist's Time markers too), **Add one every › Bar / 2 / 4 / 8 bars** and **Delete** (markers in the time selection, all without one), as the Playlist's | FL DFM EEMenu `EEMarkerAddEvery1..8Menu`, `EEMarkerDelAllMenu` (rea190bc/areas/pianoroll.tsv 0244-0259); REA_rodada168g M13 | pianoroll-0247, 0249..0252, 0257 |
| Piano roll › Select | **Select time around selection / Select previous time / Select next time**, Ctrl+Enter / Ctrl+Left / Ctrl+Right, after Invert selection | ShortcutsModule EESelAroundSel / EESelPrev / EESelNext (mainmenu_toolbar.tsv 0705-0707), EEMenu 0227-0229 | pianoroll-0227..0229 |
| Chord progression tool | **FL's multiple-selection menu**. With several chords selected, Lock / Unlock, Main notes / Bass note On / Off, Regenerate, Invert, Transpose, Fixed bass, Extra notes, Voicing, Color, Snap existing notes, Copy, Paste and Delete act on every selected chord. Before, only the right-clicked chord changed. | DFM MultiSelMenu (prtools.tsv 0205-0261) | prtools-0206..0261 (34 rows) |
| Channel rack menu | **Color selected › Gradient... / Random / All...**, **Mute selected**, **Unmute selected** (between Group selected and Transpose selected); **Set swing mix for selected › 0-100 % / Custom...**, **Select mixer tracks for the selected channels** | DFM SSMenu (rack.tsv 0065-0084); FL 26.1 change log "select all mixer tracks for the channels selected" | rack-0066..0070, 0073..0077, 0084; flchg-0383 |
| Browser sample menu | **Open in new sampler / Fruity Granulizer / Fruity Slicer / Slicex channel** (Slicer 2 not built) | REA_rodada143 B3 (FL 2026 capture br_file.png) | browser-X008 (partial) |
| Browser options menu | FL's first sections: **Search** (Find previous / next, greyed without a search as in FL), **Navigation history** (Previous / Next), **Actions** (Send previous / next to selected channel), **Structure** (Collapse structure, **Ctrl+Up**) | DFM BrowserMenu (edisontools.tsv 0441-0470); SBCollapseBtn hint "Ctrl+Up Collapse structure" | edisontools-0442/0443/0454/0455/0457/0458, browser-0002 |
| Time display | FL's 13th rate **SMPTE 120 fps** (appended: old indexes stay) and FL's words "SMPTE 29.97 fps (drop)" / "SMPTE 29.97 (non-drop)" | DFM TimeMenu (playlist.tsv 0171-0183) | playlist-0183 |
| Audio editor | Spectrum precision with FL's eight sizes, **64 to 8192 bands** (was 256-4096) | DFM (sampleeditor.tsv 0252-0259) | sampleeditor-0252/0253/0259 |
| Mixer | **Alt+click** on a track's input / output selector resets it to (none). The Master keeps its device output. | FL 26.1 #22015 | flchg-0072 |
| Mixer | **Middle-click on "+"** opens Add multiple... | FL 25.1 #19572 | flchg-0453 |
| Mixer track menu | accelerators **P** on Separator, **D** on Delete | FL 25.2.5 #21576, 25.1 #19579; mixer.tsv 0116 "Se&parator", 0126 "&Delete" | flchg-0164, 0455 |
| Playlist | holding **A** at the press flips the STRETCH switch for an audio clip's edge drag | FL 26.1 #21307 | flchg-0146 |
| Piano roll | the **Slice tool cuts straight down** unless Shift is held (the Playlist since 190st) | FL 25.1 #19235 | flchg-0535 |
| Tempo tapper | **Apply tempo** is remembered (ui-options `tapperApplyTempo`) | FL 25.2.5 #21468 | flchg-0166, 0170 |
| Emphasizer | **CLIPPING HARD / SOFT**: a caption and a two-way choice on the same parameter (it keeps the name "Soft clipping": saved files unchanged) | FL 25.2.1 #21156; FL 2026 live `raw/fl-emphasizer.png` | flchg-0201 |
| Clip-launch clip menu | Live's last item **Select on Launch (Pref)**. On by default, as LYNX always selected. Off: a press on a launch button leaves the selection and the Clip View alone. | Live 12.4 clip menu capture (details2_190ld A4) | session-026 |

**Formats and sound:** nothing changes in saved files, .flp / .als / .dawproject round-trips or sound. The new
ui-options keys are `tapperApplyTempo` and `clipSelectOnLaunch`.

**Strings:** 22 new UI strings, in all 14 tables.

**Tests:**
- unit tests in `tests/Rea033_190taTests.inc`: pattern markers every N bars / delete in a selection, the time-selection
  span and move, the rack selection helpers, the SMPTE rates;
- the app check `--rea190tatest` (also in `--selftest` as `rea190ta`): the menus' order and actions through the real
  components.

## 5. Still open: the biggest, by value (r033)

The bigger gaps went to `tracker/QUEUE-0.1.33.md` items 59-71, with evidence paths. The top of each cluster:

- **FL main menu.** Patterns › Select in playlist, Random color, pattern groups, per-pattern Set time signature
  (QUEUE 61). Rename project dialog. Enable MIDI remote control switch. Edit › Cut / Copy / Paste outside the Clip-launch
  layout, with the toolbar buttons. Arrange windows › realign; Layout desktop.
- **FL Piano roll.** Place loop in the Piano roll (live check). The Playlist's Clip focus selector. The chord tool's
  Performance tab. The Riff machine's tabbed sheets and pattern randomiser. Euclid Type of fill / Step separation. The
  Note repeat length wheel. Key label modes (QUEUE 62).
- **FL Channel rack and Browser.** Truncate swing for selected, Burn selected loops, Change declicking for selected, Show
  waveform preview, Auto / Advanced fill (QUEUE 64). The rest of FL's Browser options (QUEUE 65). FLEX stays a stand-in
  (O13). Gross Beat's MIDI-picked slot; Harmor and Newtone engines "close".
- **FL Mixer and wrapper.** Shift+Enter panel / inspector / add after selected. "Group loop recorded takes". Per-clip
  pitch (FL-parity bug, QUEUE 66). Controller scripts with feedback (decision, QUEUE 70d).
- **Edison.** The File › Export flow and its Start button (FL-parity bug), the region menu order, Quick rename / Loop
  type / Purpose (QUEUE 67).
- **FL change log.** Remember my choice on Browser Delete file; DirectWave Up / Down; per-clip stretch and pitch;
  "Create variants when stretching"; Fruity Slicer 2 (QUEUE 68).
- **Live.** Clear All Envelopes, Re-Enable Automation as a key and a per-control item, slot / scene MIDI mapping,
  Session In/Out, clip envelopes for device parameters, Transpose / Detune in the Clip View, device parameters inline,
  session ring (QUEUE 69). The top Live-natives rows (Racks, .als read / write, warping) stay partial (value 5).

## 6. Live checks (FL 2026 and Live 12, 11-30; `/mnt/e/lynx-work/rea033_190ta/LIVECHECKS.md`)

Two short GUI sessions on 11-30:
- GUI lock held 06:19-06:28 and 06:32-06:35;
- every input went through the idle gate and safeinput, with the input wall held only for each batch; no input was dropped;
- FL was closed with No to save; Live's trial info box was answered OK.

**22 of the 40 rows are answered.** A third session, after the coordinator's review of pair 04, checked Time markers ›
"Add two..." in FL. It is greyed without a time selection. With one, it asks for a "Marker base name" and adds
"<name> - start" / "<name> - end" at the two ends; with no name, "start" / "end". LYNX now has it in FL's place, in the
Piano roll and the Playlist. FL's Piano roll "Delete" is enabled with no marker as well. LYNX's own items (the key region,
Delete all markers) moved after FL's.

What the checks changed in LYNX:
- **FL's channel menu shows no group items** (Group / Rename group / Ungroup selected), whether one or two channels are
  selected or the channel is in a filter group. This round's "Ungroup selected..." was removed from LYNX's channel menu.
- **Emphasizer** reads "CLIPPING HARD / SOFT", so LYNX shows the same.
- **Piano roll "Select time around selection"** is enabled with nothing selected (then the view's span).
- **The Browser's F2** is FL's "Find previous".

What they confirmed, with no LYNX change:
- the Piano roll Time markers menu (FL 2026 has no Place loop there, so that row is n/a);
- the Select menu keys;
- the time display menu, 120 fps included;
- the Browser sample menu (FL also has Fruity Slicer 2);
- middle-click on the Mixer "+" (Add multiple);
- Flip separator = Shift+Enter.

**Answered with no LYNX change yet:**
- **FL:**
  - channel Preview / Select in playlist are not in FL 2026's channel menu (n/a);
  - Show waveform preview and Auto fill are greyed;
  - the Advanced fill window (Fill type / Sequence length / Interval);
  - Note colors (palette and presets);
  - Incremental scrolling (on by default);
  - Enable groups (Options › Switches, Shift+Alt+G, on);
  - Remix a song (Tools);
  - middle-click on an empty Playlist lane does nothing;
  - the time-signature marker's menu has Set time signature...;
  - Shift+6 zooms horizontally only;
  - Link all parameters... is in the Mixer's options;
  - the channel window's menu has no Captionize.
- **Live:**
  - Session In/Out sections;
  - the Arrangement header menu has Assign Track Color to Clips.

**Still open (18):**
- **FL rows needing longer set-ups (6):** wrapper solo gesture, input latency button, the wheel menu's Solo, parameter
  Control type, Edison Quick rename, Loop mode button.
- **Live rows needing hardware, a second Link app or prepared sets (12).**

These stay in QUEUE 71.

## 7. Owner decisions

Accepted by the coordinator on 11-30 (QUEUE 70):

- **(a) Live's 219 grooves can't be copied.** Grow LYNX's own groove bank, and list an installed Live's .agr grooves in
  the Browser at run time.
- **(b) Clip-launch arrangement header.** Extend #300's I/O column to it as Live's In/Out + Sends.
- **(c) Playlist clip colours.** Give Playlist clips an optional own colour (a saved field, 0 = the source's colour) for
  Live's clip colours.
- **(d) Controller feedback.** Controller scripts with feedback as a declarative device-profile format in 0.1.34, not a
  scripting runtime.
- **FL's Gopher AI assistant.** Nothing new: QUEUE item 1's decisions O-1 / O-2 already cover it (offline lessons
  first).

## 8. Limits

- **FL's manual.** The FL 2026 install has no manual pages, only `WhatsNew.htm`. FL behaviour comes from the form
  inventories, the REA docs, the captures and the change log.
- **Change-log unknowns.** 229 change-log rows stay unknown, almost all value 1.
- **Live checks.** 18 of the 40 rows are still open (§6): they need longer set-ups, hardware or a second Link app.
- **Shots.** FL | LYNX pairs, at 100 % and @150, for every changed menu with an FL capture are in
  `/mnt/e/lynx-work/rea033_190ta/shots/pairs/`:
  - Channel rack menu, Browser options menu, Browser sample menu, Piano roll Time markers, Piano roll Select;
  - the channel menu, time display menu, mixer track menu, Emphasizer and Live's clip menu.

  The chord tool's multiple-selection menu has no FL capture (the chord tool needs a progression), so FL's form
  inventory is its reference.
