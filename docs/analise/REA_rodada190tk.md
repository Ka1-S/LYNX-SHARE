# REA round 190tk: when FL Studio 2026 hands an automation clip's value to its target

Queue 0.1.33 item 92 (round 190ti found Slicex pitch ramps one FL tick late in LYNX). Clean-room: behaviour only, no
code copied, nothing decrypted. Sources: the Ghidra 12.1.4 headless copy `~/ghproj/r178a86b` of `FLEngine_x64.dll`
(SHA-256 6d9c5ab0…8e02, image base 0x400000, the installed FL 2026), our helper scripts DecAt / ScanOff / StrRefs, and
FL's own `/R` renders of probe projects that LYNX wrote. Tags: **[DECOMP addr]** read in the decompiler, **[EXEC]**
measured on FL's renders, **[HYP]** inference. Raw material: `/mnt/e/lynx-work/autotime_190tk/` (rea/, ana/, logs/).

## 1. Summary (the rule)

1. FL renders in **sub-blocks cut at every tick of the project's PPQ**. Tick k starts at sample `rint(Σ spt)` (k
   additions of samples-per-tick in double precision): 1535 / 1535 tick starts matched at 97 and 173 BPM, where
   `round(k·spt)` misses the ties. [DECOMP 0xd0ece0] [EXEC]
2. At the start of each tick, before any generator or mixer insert renders that tick, every playing automation clip
   **moves its cursor one tick, then reads its value** and sends it to its targets. So during tick k the target holds
   **the clip's value at the end of tick k** (clip-local position k − start + 1 ticks), constant for the whole tick.
   [DECOMP 0xd0c8e0] [EXEC: held value = clip(t + d) with d = 0.98 ticks at 96 PPQ (16-bit truncation bias −0.02),
   0.77 at 960 PPQ (bias −0.23); 120, 97, 173, 60 BPM; clip at bar 1 or bar 2]
3. The tick is the **project's PPQ** tick (96: 230 samples at 120 BPM; 960: 23 samples), whatever the audio buffer:
   FL's render called the plugin once per tick (229 / 230 samples at 96 PPQ, 22 / 23 at 960 PPQ). [EXEC: plugin log]
4. **Natives and plugins get the same value at the same sample.** Natives: the value goes straight to the plugin's
   parameter (REC event) before the tick's render call. VST3: the wrapper hands it in the next process call's
   `IParameterChanges` queue at **sample offset 0** — the call that starts on that tick (the controller's
   `setParamNormalized` follows later, for the editor). Fruity Balance's volume (a native effect) and LYNX Test Param
   (VST3) changed on the same tick sample. [EXEC] CLAP: not measured [HYP: same, one event at offset 0].
5. **No host smoothing** of automation clips: the flags FL sends with a clip's value (0x821 or 0xA61) carry no
   "smoothed" bit; FL's per-tick smoothing list serves other (smoothed) controller events. A plugin may still glide on
   its own (Fruity Balance does: −0.0021 per sample after the tick's first sample). [DECOMP 0xd0b7b0, 0xd0d4c0] [EXEC]
6. A clip sends only when its integer value (float × 2^30, clamped to [0, 2^30]) changed. [DECOMP 0xd0c8e0]

## 2. The engine [DECOMP]

- **Tick loop `0xd0ece0`** (render(N samples), every driver and the offline render): while the sample counter is behind
  the target, if it reached the next tick (`G[0x15e1a00]`): the double accumulator `G[0x15e3450]` += samples per tick
  `G[0x15e2600]`, next tick = Round(accumulator) (`0x40c660`; a variant multiplies by a float and shifts `<< 3`),
  tick counter `G[0x15e3aa0]` + 1, and the tick processor `0xd0e840` (song position `G[0x15e3550]` + 1, countdown,
  markers). Then one sub-block from the counter to `min(next tick, target)` (`0xd0eb10` → `0xd0d4c0`).
- **Sub-block `0xd0d4c0`**, in order, the tick-start parts only when the flag `G[0x15e1820]` (counter reached the tick)
  is set:
  1. transport / markers / loop; on a tick start `0xd0c220`: the Playlist items whose position ≤ the song position start
     (`0xd0c0f0` → `0xffa0a0`, a channel trigger; an automation clip starts as a voice of its channel), the playing
     patterns' notes;
  2. on a tick start, the **smoothing list** `G[0x15e2988]` (entries {target, current, goal, flags, filter state}): each
     moves toward its goal through `0x66e5e0` (one-pole or two- / three-stage filters), is sent (`0x1046a70`, the REC
     event dispatcher) and leaves the list within 0x100000 of the goal;
  3. on a tick start, `0xd0caa0` walks the voice list `G[0x15e3560]` with `0xd0c8e0` (below);
  4. the generators render the sub-block (channel plugin vtable +0x30, summed into their inserts under the insert's
     critical section), then the mixer `0xcf42f0`.
- **Automation clip voice** (channel object +0x260, its envelope object +0x360):
  - start `0xd275f0`: cursor state at voice +0x2a8 reset (`0xba1620`: base value + envelope × amount + LFO), position
    +0x374 = 0, length +0x37c from the envelope (vtable +0x28), last sent value +0x370 = 0x7fffffff; a clip that starts
    into its envelope (Playlist item start offset) moves the cursor by that many ticks first (`0xd2a930`).
  - each tick `0xd0c8e0`: advance = **1.0** tick (float at `0xd0ca94`); if the position reached the length, the advance
    is the remaining fraction and the voice ends (`0xd241e0`); the envelope's cursor moves (vtable +0x38), position +=
    one tick; then the value (float at voice +0x368 = state +0xc0) × **1073741824.0** (`0xd0ca98`), rounded, clamped to
    [0, 2^30]; if it differs from +0x370 it goes to `0xd0b7b0`.
  - `0xd0b7b0(controller id, value)`: for each target link of that controller (`G[0x15e0a00]`), the value through the
    link's mapping (`0xf824b0`) and `0x1046a70(target, mapped, flags)` with flags `0x821` / `0xA61` (`0x150fe7c`, by
    the link's bit 0). [HYP, names from the public FL SDK: 0x1 update value, 0x20 "from MIDI" (the 2^30 scale round
    190ti saw in Slicex's ProcessParam), 0x800 internal controller; no 0x100 "smoothed"]

## 3. FL's renders [EXEC]

Probe projects written by LYNX's .flp export (`~/lynx-scratch190tk/lab/tk1.cpp`; FL 2026, `FL64.exe /R /Ewav`, GUI + FL
locks, idle gate; FL audio settings untouched; nothing saved): `LYNX Test Param.vst3` (round 190jg's test plugin: it
outputs its parameter as DC; this round added a per-call log, `LYNX_TEST_PARAM_LOGBLOCKS`) on the Master's slot 1, an
automation clip on its parameter; group B: the same plugin at 0.5, then FL's own Fruity Balance (its render test's slot)
with the clip on its volume. FL needed the plugin in a scanned folder: `C:\Program Files\Common Files\VST3`, Plugin
Manager › Find installed plugins (no verify), and the project's VST3 class id left null as FL's fast scan stores it.

| project | ticks: changes on FL's tick starts | held value = clip(t + d) |
|---|---|---|
| ramp 0 → 1 over 4 bars, 120 BPM, 96 PPQ | 1535 / 1535 | d = 0.982 (p5 0.940, p95 1.013) |
| same, 97 BPM | 1535 / 1535 (rint of the tick sum) | 0.983 |
| same, 173 BPM | 1535 / 1535 | 0.981 |
| same, 120 BPM, 960 PPQ | 15359 / 15359 | 0.766 (16-bit step = 0.47 ticks) |
| same, 60 BPM, 960 PPQ | 15359 / 15359 | 0.770 |
| clip from bar 2 (120, 96) | 1536 / 1536, first at sample 88200 = tick 384 | 0.982 |
| steps (jumps at FL ticks 229 and 450), VST3 and Fruity Balance | on ticks 229 and 449 (both) | jumps exactly on a tick: the cursor's double sum lands just before or after the point |

A model of the rule (`ana/dcmodel.py`: the clip's value one tick on, from `rint(Σ spt)`) reproduces FL's DC renders to
−89 dB (−91 dB after FL's 16-bit truncation): the rule is exact. The plugin log: one process call per tick in the
render (preroll: 256-sample blocks cut at ticks), every parameter point at offset 0 of the call that starts the tick.

## 4. LYNX before this round [CODE]

- `RackRenderer::process`: with automation, pieces of 128 samples on an export grid of 512 from the playback start (and
  cut at pattern events); `chunkPrelude` → `updateAutomation (startTick + 1e-6)`: each clip's value **at the piece's
  first sample**, for the whole piece (natives, mixer, effects, plugins without sample-accurate automation).
- Hosted CLAP / VST3 (round 190jg, on by default): `queueTimedPluginParams` adds the value **at each 16th sample** of
  the grid (and a jump at its own sample).
- So LYNX lags FL by about one FL tick: FL holds the value of the tick's end from the tick's start; LYNX holds the value
  of the piece's start (or of the sample, for plugins). Against FL's DC renders (modelled, `ana/dcmodel.txt`): LYNX's
  pieces −60.7 dB, LYNX's 16-sample plugin path −63.6 dB, FL's rule −89.3 dB (120 BPM, 96 PPQ); a clip starting at bar
  2: −36.7 / −48.4 / −90.0 dB.

## 5. LYNX now (owner decision: imported FL projects)

- **Which songs:** `Song::flAutomationPpq` = an imported .flp's PPQ (FL's legacy 16 → 96), saved in the LYNX project as
  `"flAutomationPpq"`; 0 / absent (every LYNX project, every older file) = LYNX's own timing, unchanged.
- **Value:** `updateAutomation` picks the clip that plays at the start of the piece's FL tick and reads it **one FL tick
  on** (at most at the clip's end): `automationValueAt` / `linkGroupValueAt` take an evaluation tick. Hosted CLAP / VST3
  plugins get a clip's value with the piece (their 16-sample path stays for Live-style lanes).
- **FL's tick starts, exact:** `RackRenderer::FlTickClock` sums FL's samples per tick (sample rate × 60 / (tempo × PPQ))
  in double from the grid's origin and rounds each sum to the nearest sample, half to even, as FL does: 97 BPM's tick 97
  at 27562.5 → 27563, 120 BPM's tick 8 at 1837.5 → 1838. With a tempo map, a jump into the middle of a tick or a play
  speed, the tick of a sample is its nearest sample's (`flTickOf`).
- **Cuts only where a value changes:** `RackState::flChangeTicks` (built with the automation tables) lists the FL ticks
  where some clip's value may change: its start and end, the ticks its sloped (or Smooth) segments cross, a Hold
  segment's jump, anything under its LFO, padded by a tick. A piece ends at the next such tick's first sample
  (`samplesToFlCut`), and a block that starts on one starts a piece (`flCutStartsAt`); elsewhere LYNX's 128-sample
  pieces of the export grid stay as they were. A song with flat or no automation is cut as before.
- Measurement switches: `LYNX_AUTOTIME=off|<ppq>`, `LYNX_AUTOTIME_CUTS=all|0`, `LYNX_AUTOTIME_CLOCK=nearest`.
- **NewTick fix** (3x Osc, DX10, BeepMap, Granulizer): these engines run FL's ticks themselves from the song position of
  each render call; a call whose first sample is the one right after a tick ran no NewTick for it. Now it does (once per
  tick). Without it, calls cut on FL's ticks lost about every other tick (Right Night feeling's "Sin Synth": a released
  voice never ended); with LYNX's 128 pieces it happened when a piece ended on the sample before a tick.

Results (details: `/mnt/e/lynx-work/autotime_190tk/HANDOFF.md`):
- Slicex proofs vs FL (round 190ti's projects): master pitch ramp −12.9 → −35.8 dB, steps −11.3 → −74.7 dB (the plain
  render's floor), channel PITCH ramp −12.9 → −37.5 dB, master level ramp −58.3 → −73.4 dB; no automation: identical.
- The FL render cases (`--selftest` "round190tk", `tests/AutoTime190tkTests.inc`): every change sample and held value of
  FL's DC renders at 120 / 97 / 173 / 60 BPM, 96 / 960 PPQ, a clip at bar 2.
- Gold and CPU: see the HANDOFF.

## 6. Open

- CLAP plugins in FL (not measured; [HYP] the same: one event at offset 0 of the tick's call).
- Tempo automation and pattern events (FL: per tick as well, `0xd0c220`; LYNX already cuts at pattern events).
- What is left on Slicex ramps (−35 dB after the timing) is the value arithmetic, not timing: FL's cursor sums ticks
  in double and the envelope in float32, then rint to whole cents (round 190ti); a cent apart drifts the resampler's
  phase until the next slice. Exact steps already match (−74.7 dB).
