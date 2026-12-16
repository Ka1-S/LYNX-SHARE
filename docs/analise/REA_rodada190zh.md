# Round 190zh: FL evidence for the last four automation targets (ledger C-automation a324c5, 0.1.35)

Clean-room: behaviour and constants read from FL Studio 2026's own engine (FLEngine_x64.dll 22,227,016 bytes, Oct 8
build, the same file as round 187a's Ghidra project; decompiled read-only, no analysis written back). No code or data
copied; LYNX's code is its own.

## 1. The setter every automation clip goes through

FLEngine 0x01046a70 takes a control id and a clip value v (0…1). With flag 0x20 (an automation clip's value, not a raw
event) it turns v into the control's raw value as

    raw = knob.min + Round (Round (v · 2^30) · 2^-30 · (knob.max − knob.min))

with Round = round half to even (0x0040c660, the FPU's default mode), then calls the control's own setter, as a knob
movement does. LYNX: `fltarget::raw` (core/Song.h), the same two roundings in double (`std::nearbyint`, round to even).

| Control id | Target | Knob range (min…max) | What the setter does with raw | LYNX |
|---|---|---|---|---|
| 0x40000000 | main volume | (already a target) | | unchanged |
| 0x40000001 | main swing | 0…128 (the knob at PTR_015e14a0 + 0x808) | sets the knob (0x01311070), hint "value · 100 / max" % | `AutomationTargetKind::swing`, `fltarget::swingAmount` = raw / 128 → `Song::swing` |
| 0x40000002 | master pitch | −1200…1200 cents (knob + 0xb28; REA_rodada21 "p38 − 1200") | stores the global (PTR_015e2c50) and calls every generator's vtable + 0x128: the pitch changes live on playing voices | `AutomationTargetKind::masterPitch`, `fltarget::masterPitchCents`; RackRenderer reads it through `masterPitchNow` wherever `Song::masterPitch` was read |
| mixer (track, slot, 0x1F00) | effect slot on / off | 0…1 | `slot[0x29] = 0 < raw`, then the slot's vtable + 0x40 (re-plans the slot; a deferred path 0x00c60fc0 under some mixer flags) | `AutomationTargetKind::effectEnabled`, `fltarget::slotOn`: on only above v = 0.5 (0.5 rounds to 0) |
| mixer (track, 0, 0x1FD0 + quantity · 8 + band) | track EQ, band 0…2; quantity 0 gain, 1 frequency, 2 bandwidth (REA_rodada6) | gain −1800…1800 (0.01 dB); frequency and bandwidth 0…65536 | gain / 100 dB; frequency 10 + 159.9 · (101^(raw / 65536) − 1) Hz; bandwidth raw / 65536 | `AutomationTargetKind::mixerEq`, param = quantity · 3 + band; `fltarget::eqFromValue` |

## 2. Choices LYNX makes where FL's behaviour was not observed

- **Slot switched by a clip:** LYNX keeps the 141-sample crossfade its own slot switch has (round 190qh) rather than a
  step; FL's setter re-plans the slot at once and no crossfade was seen in FL's code path. The plugin-delay plan stays
  the one of the slot's saved state (FL re-plans the latency; LYNX does not re-plan inside a block). Owner decision in
  190zh's HANDOFF.
- **Swing from a clip:** read at each note's own place in the song (the clip's value where the note starts); pattern mode
  and channel bounces keep the song's swing.
- **A Formula / Peak controller on master pitch or swing:** render-ahead stays off for that project (the value is only
  known live).

## 3. Why no hidden revision

The four kinds are new in 0.1.35: no .lynx saved by an older LYNX holds one (before, an imported FL clip on these ids got
the target "none" and drove nothing). An older project therefore loads with no clip on them and renders as before; FL
imports change sound on purpose (the clips now play), and that is the point of the row.
