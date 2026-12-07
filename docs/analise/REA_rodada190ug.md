# Round 190ug: Ableton Live 12 study for 0.1.34 — .als interop audit, Live checks, REA notes (2026-12-02)

The plan built from this study is `/mnt/e/lynx-work/ableton034_190ug/PLAN-0.1.34-LIVE.md` (ranked list, sizes, proofs,
expected coverage). This file holds the facts.

Evidence tags as in `ALS_FORMAT.md`:
- **[DATA]**: read from sets Live wrote: the 26 sets Live 12.4 ships, 12 sets earlier rounds had Live save, and 3 sets
  this round had Live 12.4.16 save.
- **[LIVE]**: seen in the running Live 12.4.16 Trial on this PC (one guarded session, 2026-12-02 23:01-23:13), or
  measured in its renders.
- **[INFERRED]**: reasoned from the data, not observed.

Clean-room: only the sets' XML and Live's own renders were read. No Live code, art or content went into LYNX. The probe
sets are built from Live's default template and Core Library presets by `tools/mk190ug.py` in the round folder; they
stay local test fixtures and are never committed.

## 1. The .als interop audit

**Corpus (41 sets):**
- the 26 sets in `C:\ProgramData\Ableton\Live 12 Trial\Resources`: the default set, the Core Library templates and
  lessons, and the five "Patience" demo editions;
- 12 sets earlier rounds had Live save (warp, drum rack, MIDI tools, VST3, take lanes, automation probes);
- this round's probes, made in Live 12.4.16 and saved by it:
  - `s1` Session: 3 MIDI tracks × 4 scenes, every follow action kind, launch modes, legato, a start marker in the loop,
    scene tempo / signature / follow actions, clip envelopes on volume / send / pan / Utility gain, a pitch-bend envelope,
    note chance / velocity range / a deactivated note, a deactivated clip;
  - `s2` Arrangement: a bent Beats clip (0.8× then 1.25×), a Complex Pro clip at +3 st 25 ct / −6 dB with fades, track
    automation (volume, send, device, pan), a tempo ramp 120 → 140, a 3/4 bar, locators, a looped MIDI clip with a start
    offset, an Arrangement clip with a clip modulation envelope;
  - `s4` Grooves: two library grooves, three hat clips (straight / groove 1 / groove 2), a warped drum loop with a groove,
    global amount 80 %.

**Method:**
- `tools/alsfacts.py` reads 45 facts from a set's XML: tracks, clips, notes, follow actions, envelopes, warp, racks,
  grooves and the rest.
- `tools/audit-run.sh` runs a LYNX build over every set twice: .als → .lynx (with the import report) and
  .als → LYNX → .als.
- `tools/audit-compare.py` puts the facts of the set and of LYNX's .als side by side.
- Live's own renders (Export Audio, 48 kHz / 32-bit) are compared with `LYNX --render` by `tools/cmprender.py`:
  envelope correlation, levels, and note starts to the sample.

### 1.1 What survives Live → LYNX → Live (base = rollup033 step 48, 0cd723ab8)

| Feature | In the sets | After LYNX → .als | Note |
|---|---:|---:|---|
| Clip envelopes | 3,041 | 37 | MIDI clips' envelopes were dropped **without a report line**. Only audio Clip Gain / Track Volume / Track Panning were kept |
| Arrangement notes | 154,071 | 64,353 | A one-shot clip's notes outside its window were dropped. In "Patience" they are 22,516 of 34,733. Silent: they are hidden in Live too |
| Notes a hair before a clip's start | 68 ("Patience") | 0 | Live stores −0.00000026 beat. LYNX dropped them, and they are audible: the clips' first notes |
| Take lanes | 140 | 0 | The import keeps them (als190ka). The export has no TakeLane skeleton |
| Track envelopes on devices / macros | 288 | 0 | The import maps those of translated devices. The export writes only mixer, tempo and crossfader envelopes |
| Clips with a start offset | 39 | 9 | 28 Session clips start before their loop ("approximated"). The export does not write offsets back |
| Bent warp (more than one rate) | 24 | 4 | Lost on Session audio clips |
| Warped audio clips | 426 | 2,917 | The export warps every audio clip at its own speed (by design since 190gx) |
| Scenes | 792 | 708 | A set with no Session clips comes back with one scene, where Live's default has 8 |
| Rack variations | 110 | 76 | |
| Kept as they were | | | Follow actions (clip and scene), launch settings, scene tempo / signature, grooves, chance, velocity range, MPE, locators, returns, mixer envelopes |

**Import report over the corpus (base):**
- 601 "Clip envelopes of devices and of other mixer controls (left out…)": Session audio clips.
- MIDI effects not reproduced: Arpeggiator 11, Velocity 12, Chord 6, Scale 5, Pitch 2, Note Length 1, MIDI Effect Rack 6, Max for Live 26.
- Dropped audio effects: Auto Pan 14, Vocoder 13, Cabinet 10, Amp 9, Beat Repeat 4, and others.
- Unsupported instruments: Analog 7, Tension / String Studio 8, Electric 2.

### 1.2 Clip envelopes in the corpus, by kind [DATA]

| Clip | Where | Target | Count | LYNX after this round |
|---|---|---|---:|---|
| MIDI | Session | AutomationTarget (absolute: macros, sends, devices, mixer) | 2,288 | **pattern event lanes** (§2) |
| Audio | Session | AutomationTarget | 601 | left out, listed (as before) |
| MIDI | Session / Arrangement | ControllerTargets (pitch bend, CCs) | 126 | left out, now listed |
| Audio / MIDI | both | ModulationTarget (relative) | 38 | Clip Gain / Track Volume / Track Panning kept (190gi); the rest listed |

## 2. MIDI clip envelopes = Session automation → LYNX's pattern events (built)

- **Live's model [DATA][LIVE].** A Session clip's envelope on a control is absolute automation of that control while the
  clip plays. "Patience" has 400+ of them, on rack macros, sends and device parameters. Arrangement clips carry only
  relative modulation (ModulationTarget) and MIDI controllers. The round's `s1` (saved by Live) holds volume, send, pan and
  Utility envelopes on Session clips, all pointing at the AutomationTarget ids.
- **LYNX's model.** Pattern events: a lane drives its target while the pattern plays and holds each value until the next
  event (FL's pattern events). Since round 190mx the clip grid plays a grid clip's pattern events at its own position, and
  Session Record writes moved controls into them. So the import maps one to the other. The rest of this bullet describes
  `AlsImport.cpp` `addClipEnvelopeLanes`:
  - the envelope's targets count as automated, so racks give them a macro and sends at −inf get their route, as for an
    arrangement envelope;
  - every pass of the clip content the pattern holds starts the envelope again (the envelope loops with the clip);
  - the curve is joined as the arrangement's is (`curvePoints`, now shared: the fader travel, bends) and written on a
    1/32-beat grid wherever the value moves by 1/512 of the travel or more, plus each point;
  - targets LYNX has no counterpart for are listed by kind: relative modulation, MIDI controllers, untranslated devices.
- **Export** (`AlsExport.cpp` `gridEventEnvelopes`). A grid MIDI clip's events on its own track's volume, pan or send to a
  return become that Session clip's clip envelopes. Each step is written as Live writes a jump: the value before, then the
  new value, at the same time. Events on devices or on other tracks are listed.
- **Tests.** `tests/Als190ugTests.inc`: the values on Live's fader travel (0 dB, −12 dB, the send), the loop passes, the
  report, and the round trip.

## 3. Grooves: Live's timing measured [LIVE]

**Set `s4` (hats, Operator sine; Live render `s4-hats-live.wav` vs `LYNX --render`):**

| Clip | Live vs LYNX, every note start |
|---|---|
| straight | 0.01-0.03 ms |
| "Swing 16ths 59" at a global 80 % | −0.28 ms on the swung 16ths (Live delays them 18.0 ms, LYNX 17.7 ms) |
| "Swing SP 1200 16ths 54" at 80 % | within 0.32 ms |

**Result:**
- LYNX's groove law (REA_rodada190bv U2) places notes as Live does: the timing, the base and the global amount.
- The import report's "needs a live check" became "timing as Live's, measured; the accents are LYNX's law". The accents
  (VelocityAmount) were 0 in these grooves, so they are still unmeasured.

**A groove on a warped audio clip** (the drum loop): Live's render and LYNX's straight render agree within 1.6 dB over every
10 ms (correlation 0.999). The loop's hits do not sit on the groove's 16ths, so this probe cannot show Live's audio groove.
A loop on the grid is needed (plan item).

**Live's grooves on disk [DATA]:**
- 116 of the 219 library grooves (`Core Library/Grooves`) are XML.
- 103 use Live's binary serialisation (`ab1e5678`, the same container as `.asd` and `Preferences.cfg`): Swing/Logic 64,
  Notator 10, MPC 9, Percussion 10, Style 9, and others.
- LYNX's `parseAgr` reads only the XML ones.

**The binary format so far** (from the data; `rea/g1.agr` = "Swing Logic 16ths 51"):
- a schema of classes (u8 name length + ASCII name, u32 field count; each field a u32 length + UTF-16 name and a type tag,
  object fields naming their class);
- then the data in the schema's order.
- A `MidiNoteEvent` record is 25 bytes: f64 Time, f64 Duration, f32 Velocity, f32 OffVelocity, u8 IsEnabled.
- A `KeyTrack` is its notes, then MidiKey as an i32.
- The groove's tail holds Grid (enum), then the four amounts (f32), e.g. 3 / 0 / 100 / 0 / 20.
- Plan item: a schema-driven reader, for the owner's choice (a) of QUEUE-0.1.33 item 70 (list an installed Live's grooves
  in LYNX).

## 4. Create Follow Action Chain [LIVE] (built)

**The menu.** Live 12.4.16's clip menu with four clips selected (`raw/l08c.png`):
- Cut, Copy, Duplicate, Delete;
- Rename, Extract Groove(s), Deactivate Clips;
- Freeze Track, Bounce Track in Place, Bounce to New Track, Paste Bounced Audio;
- Crop Clips;
- Remove Stop Button (Ctrl+E), Create Follow Action Chain (Ctrl+Shift+Enter);
- Select on Launch (Pref);
- the colours.

**What it does.** `s1-live` was saved before, `s1-chain2` after the chain on A1-A4, `s1-chain3` after it on A2-A4. Every
selected clip gets:
- FollowActionEnabled true, IsLinked true, LoopIterations 1;
- Action A Next at 100;
- Action B No Action at 0;
- JumpIndexB 1;
- FollowTime 4 (A2's unlinked 6 became 4; the clips are 4 beats).

The last clip gets Action A Jump instead, with JumpIndexA = the scene number (1-based) of the chain's first clip: 1 for
A1-A4, 2 for A2-A4. Launch modes and quantisation do not change.

**Not checked:**
- whether FollowTime is the clip's length or Live's default 1 bar (both 4 here; with Linked on it is not used);
- a selection over several tracks. LYNX chains each track's clips on its own [INFERRED].

**In LYNX:**
- `launcher::createFollowChain`;
- the Clip-launch clip menu with a selection of several clips, in Live's place after Crop Clip;
- Ctrl+Shift+Enter in the Clip-launch layout; without such a selection, Ctrl+Enter still launches the scene.

## 5. One-shot clips keep their hidden notes; notes a hair early (built)

**Hidden notes:**
- Live keeps a clip's notes outside its borders [DATA: 22,516 in "Patience"].
- A one-shot LYNX import now keeps them. The pattern holds every note, and the Playlist clip shows the window
  (`Clip::offset`), as an FL clip shows a part of its pattern.
- The pattern starts whole 4-beat bars before the window, so the window keeps its bar phase (and a groove's phase).
- The export writes an Arrangement clip inside its pattern the same way: LoopStart = the window's start, with the hidden
  notes along.

**Notes a hair before the start.** Notes up to half a LYNX tick before a pass start now play at the start, as Live plays
them [INFERRED: the demo's first notes of 68 clips sit 0.00000026 beat early].

## 6. Warp and automation vs Live's render (set `s2`) [LIVE]

| Window | Envelope correlation | LYNX − Live |
|---|---:|---:|
| 0-4 s (bent Beats voice + synth) | 0.957 | +0.3 dB |
| 8-16 s | low | LYNX 9-12 dB louder |

LYNX's per-track renders explain the 8-16 s window: the Synth track's Arrangement clip "mod env" fades out in Live through
a **clip modulation envelope** (relative, on the track volume). LYNX has no clip modulation layer and lists it.

Clip modulation is rare in real sets: 2 of 3,079 clip envelopes in the corpus. Its value is mostly round-trip fidelity
(plan item). The bent-warp clip alone could not be isolated from the mix. A per-track Live render needs a second GUI
session; that check is queued.

## 7. Follow-action timing

Not re-measured this round. Session playback cannot be rendered offline in Live, and recording would need an armed input
(not done on this PC: the ASIO In 1-2 loopback). Rounds 181a / 190lr's numbers stand.

## 8. Live trial

The trial box said "Saving and exporting were successfully activated. Time remaining: 4 days" on 2026-12-02. Saving and
exporting (the probes' saves and renders) stop around 12-06. The live checks queued in the plan must run before then, or
wait for the owner's decision on Live.

## 9. Follow-up, 12-03: references captured for the 0.1.34 items [LIVE]

The coordinator asked for every Live reference the 0.1.34 items need, captured before the trial ends. Two guarded Live
sessions ran: GUI lock 01:30:07-01:46:08 and 01:51:17-01:53:02. The idle gate ran before every input batch, and the wall
log stayed at 322 lines. Live's crash-recovery question was answered No, and the trial box OK.

**How each probe set is built.** One probe per track, each in its own 8-beat window at 120 BPM (window k = seconds 4k to
4k+4), so one Export Audio of the Main holds every probe. The sets are built by `tools/mk190ug2.py`, `mk190ug3.py`,
`mk190ug4.py`, `mk190ug5.py` and `mk190ug6.py`.

**Where the files are.** Live saved each set (`live/saved/s*-live Project`) and rendered it (`live/renders/*-live.wav`,
48 kHz / 32-bit float). Per-window references are in `out/refs/*.json`: a 10 ms RMS envelope in dB, plus each note's
start, peak and pitch. The rows below compare LYNX 089c520e4's `--render` (`live/lynxr/*-head.wav`) with Live's render:

| Set / window | What | Live vs LYNX now (mean, worst 10 ms) | For plan item |
|---|---|---|---|
| s5 w0 | Utility Gain automation 0 → −24 → 0 dB | −0.2 dB, 0.9 dB | 3 (device automation export) |
| s5 w1 | Auto Filter LP24 frequency 20 kHz → 200 Hz → 20 kHz on 1 kHz | LYNX **+5.0 dB**, worst 7.1 dB: the sweep law differs | 3; the Auto Filter law |
| s5 w2 | Compressor threshold 0 → −30 dB (ratio 4) | −0.5 dB, 2.4 dB | 3 |
| s5 w3 | EQ Eight band gain −15 → +15 dB at 1 kHz | LYNX **−3.0 dB**, worst 6.6 dB: the gain sweep law differs | 3; the EQ Eight law |
| s5 w4 | Mixer volume 0 dB → −inf | 0.0 dB, 1.5 dB | (control) |
| s6b w0 / w1 | Audio clip Track Volume modulation, steps 1 / 0.5 / 0 / −0.5 / −1 at fader 0 and −12 dB | +0.1 / +0.2 dB, 0.1 dB (already right, 190gi / als190ka) | — |
| s6b w2 | Audio clip Track Panning modulation, steps | 0.0 dB | — |
| s6b w3 | **MIDI clip** Track Volume modulation, steps | LYNX +6.3 dB: not reproduced (listed) | 19 (clip modulation) |
| s6b w4 | MIDI clip **device** modulation (Utility Gain), steps | LYNX +6.3 dB: not reproduced | 19 |
| s6b w5 | **Pitch bend** clip envelope, steps 0 / +4096 / +8191 / −4096 / −8192 | pitch not applied | 11 (MIDI controller envelopes) |
| s7 w0 / w1 | Groove accents: SP 1200 groove at Velocity 100 % / 50 %, timing 0 | 0.07 dB, 0.2 dB: **the accents match** | 4 |
| s7 w2 | Groove Quantize 100 % on off-grid notes | 0.07 dB, timing exact | 4 |
| s7 w4 | Quantize 50 % + Timing 100 % on off-grid notes | timing within 1.6 ms (Live +30.7 / −6.1 ms, LYNX +32.3 / −7.3 ms) | 4 (law refinement) |
| s7 w5 / w6 | **Groove on a warped audio loop** (16th clicks, Beats) vs straight | Live moves every off-16th by **+22.5 ms** (the MIDI law); LYNX plays it straight | groove-025 |
| s8 w0-w4 | Chord (Add Fifth), Scale (Dorian #4), Pitch (+12), Velocity (Compression I), Arpeggiator (Bach 16th) | within 0.08 dB, correlation ≥ 0.97 (LYNX writes them into the notes) | 5 (live note processors) |
| s14 w0 | Simpler classic | +0.1 dB | 16 |
| s14 w1 | Simpler Vol < Vel 100 %, velocity 32 | LYNX **+3.3 dB**: the law differs | 16 |
| s14 w2 | Simpler Vol < Key 50 %, key 72 | −0.4 dB | 16 |
| s14 w3 / w4 | One-Shot Trigger / Gate (0.5-beat note) | 0.1 dB | 16 |
| s14 w5 | Loop on, length 0.1, fade 0.5 | correlation 0.41: loop and fade differ | 16 |
| s2 voice (per track) | Bent Beats clip 0-4 s | correlation 0.996, 0.03 dB | tech-0001 |
| s2 voice 12-16 s | Complex Pro +3 st 25 ct, −6 dB, fades | LYNX +4.1 dB (Complex Pro formants, as 175a found) | N4 warp |

**Laws read from the renders:**
- **Clip modulation [LIVE, s6b].** Live writes a modulation envelope with a "before" event at −63072000 and values from
  −1 to 1 (the demo set's form). Track Volume, measured as dB below the fader:

  | m | 1 | 0.5 | 0 | −0.5 | −1 |
  |---|---:|---:|---:|---:|---:|
  | fader 0 dB | 0 | −8.5 | −17.0 | −32.9 | −inf |
  | fader −12 dB | 0 | −5.5 | −14.4 | −30.8 | −inf |

  Utility Gain modulation at 0 dB: m = 0.5 → −8.75 dB, 0 → −17.5, −0.5 → −29.6, −1 → −inf.

  An envelope without the "before" event and with 0…1 values (the first `s6` / `s2` probe) plays as a constant m = 0
  (−17 dB). LYNX's import already reads Live's form.
- **Pitch bend [LIVE].** The semitones are value / 8192 × the instrument's PitchBendRange (Operator 5). +4096 gave
  +2.498 st, +8191 gave +4.997 st, −8192 gave −5.002 st.
- **Groove on audio [LIVE].** A warped audio clip's transients move by the same timing as a MIDI note's (+22.5 ms on the
  off-16ths at Swing 16ths 59, 100 %, 120 BPM).
- **Create Follow Action Chain across tracks and lengths [LIVE, s12-chain-live].** Each track's selected clips chain on
  their own. FollowTime is 4 beats whatever the clip's length (8 here): it is a fixed value, as LYNX writes it.
- **Group track slots [LIVE, s13-group-live, raw/live-group-slot*.png].** Ctrl+G grouped two tracks. The group's slot
  in scene 1 shows a launch triangle (its members have clips there) and stop squares elsewhere. Launching it plays the
  members' clips of that row (both turned green); the other tracks stay stopped.
- **Take lanes [LIVE, s9-takelanes-live].** Live 12.4.16 opened and re-saved a set whose audio and MIDI tracks carry two
  take lanes each. Each lane is LomId, Height, IsContentSelectedInDocument, ClipAutomation/Events with the clips, Name,
  Annotation, Audition, ArrangementClipsListWrapper; each clip has its TakeId. This is the structure the take-lane
  export (plan item 2) writes. The re-saved file is the reference.

**Screens [LIVE].** All in `raw/`:
- device panels: `live-device-{drift,operator,wavetable,simpler,midifx}.png`;
- Clip View: `live-clipview-session-audio.png`, `live-clipview-arrangement-audio.png` (Warp / Follow, Start / End, loop
  brace, BPM, Transpose 3 st / Detune 25 ct), `live-clipview-arrangement-envelopes.png` (the Envelopes tab: device /
  control choosers, Linked);
- `live-arrangement-view.png`;
- Scene View: `live-sceneview.png`, `live-sceneview-followon.png`, `live-sceneview-unlinked.png` (Follow Action, Next /
  No Action, chance slider, Longest / Clip End, unlinked time "1. 0. 0");
- `live-group-slot*.png`;
- menus: `live-menu-edit.png`, `live-menu-track-title.png`.

**Still needs Live** (not captured):
- MIDI Tools Invert / Reverse / Set Length / Humanize (item 15): they are driven in the Clip View's Transform panel.
- Slice to New MIDI Track with a slicing preset (item 14): a dialog flow.
- Whether Live opens LYNX's future exports of take lanes and device automation (items 2 and 3). The references above make
  those exports buildable and testable by round trip. The final "Live opens it" check needs Live, or a licence after the
  trial.
- Session-clip playback renders (Session automation on audio clips, item 1): Live renders only the Arrangement. The laws
  are the Arrangement's (s5) and the semantics are in §2.
- Session start markers before the loop (item 10): Session playback again.

## 10. Follow-up 2, 12-03: MIDI Tools and Slice to New MIDI Track [LIVE]

One guarded session, GUI lock 04:03:59-04:09:19. The lock was granted before Live started and the idle gate ran before
every batch. The trial box (now "3 days") was answered OK, and the wall log stayed at 322 lines.

**The probe set.** `s15-tools`: one MIDI track, the same 8-note phrase in 8 Session clips; Live saved it as
`s15-tools-live`. The note data is in `out/refs/s15-miditools.{txt,json}`.

**The Clip View's Pitch & Time panel.** Screen: `raw/live-clipview-midi-pitchtime.png`. It holds:
- the pitch range (A2-C4), Fit to Scale, Invert, the interval box with Add Interval;
- Stretch ×1.0 with ×2 and /2;
- the Set Length chooser (`raw/live-setlength-chooser.png`): Fit to Time Range, Grid, 1, 1/2, 1/3, 1/4, 1/6, 1/8, 1/12,
  1/16, 1/24, 1/32, 1/48, 1/64, 1/96, 1/128;
- Humanize with its amount (10 %), Reverse and Legato.

With no note selected, the tools act on every note.

**The phrase,** as (beat, key, length): (0, 60, .5), (.5, 64, .25), (1, 67, .75), (2, 72, .5), (2.5, 62, .25),
(3, 65, .5), (3.25, 69, .125), (3.5, 57, .5).

**What each tool did:**
- **Invert:** key → lowest + highest − key (57 + 72 − key), over the notes' own range. Times, lengths and velocities stay.
- **Reverse:** start → selStart + selEnd − (start + length). It mirrors inside the clip's **time selection** (TimeSelection
  AnchorTime / OtherTime, 0 … 3.8958 in this set, inherited from the template), not the notes' span. Lengths and
  velocities stay.
- **Set Length (Grid, the editor's 1/16 grid):** every length becomes 0.25 beat; starts stay.
- **Humanize 10 %:** only the starts move. Over 24 notes, the offsets lie in −0.0056 … +0.0059 beat, i.e. within
  ±0.00625 beat (= 10 % × a 1/16 / 4). Lengths and velocities stay.
- **Legato:** each note lasts until the next note's start. The last one lasts until the time selection's end
  (3.8958 → length 0.3958).

**Slice to New MIDI Track.** Screens:
- the audio clip menu: `raw/live-audio-clip-menu.png`;
- the dialog: `raw/live-slice-dialog.png`;
- its choosers: `raw/live-slice-per-options.png` and `raw/live-slice-preset-options.png`;
- the result: `raw/live-slice-result-drumrack.png`.

**The menu's group.** Slice to New MIDI Track, Convert Harmony / Melody / Drums to New MIDI Track, Separate Stems to New
Audio Tracks. Its next group is Remove Stop Button and Create Follow Action Chain. Create Follow Action Chain is shown
**also with one clip selected**; LYNX shows it with two or more. Not yet checked what it does on one clip.

**The dialog.** "Create one slice per":
- Warp Marker, Transient, Bar, 1/2 Note, 1/4 Note, 1/8 Note, 1/16 Note, 1/32 Note;
- with the count under it: "The current clip region is 8 beats long - this will result in N slices".

"Slicing Preset": Default, Drums Gritty, Drums Lofi, Drums MPE, Low End Boom, Sampler Zones MPE, Vocal Slices.
"Preserve warped timing": On.

**The result** (8-beat warped drum loop, 1/2 Note, Default, preserved timing; saved as `s15-sliced-live`; data in
`out/refs/s15-slice.txt`):
- A new MIDI track named after the clip holds one Drum Rack.
- **Macros** in this order: Sample Start 0, Sample Length 127, Loop Off-Full 0, Pitch 63.5, Attack 3.6, Sustain 127,
  Decay Release 45.2, Velocity 0.
- **5 macro variations:** Hold, Play, Looped Slices, Percussive, Swell.
- **4 pads** "Slice 1"-"Slice 4" on MIDI notes 36-39 (ReceivingNote 92-89). Each holds a Simpler:
  - Classic mode;
  - SampleStart / SampleEnd = successive equal parts of the file in frames (0 / 48000 / 96000 / 144000 / 192000);
  - warped, loop off, Vol < Vel 35 %.
- **A Session clip** in the source slot with notes 36, 37, 38, 39 at beats 0, 2, 4, 6, 2 beats long, velocity 100.

This is what LYNX's "Slice to New MIDI Track" (drumsimpler-080) needs to match, preset content aside. Live's presets are
content, and LYNX makes its own.
