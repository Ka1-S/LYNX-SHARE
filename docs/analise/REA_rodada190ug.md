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
