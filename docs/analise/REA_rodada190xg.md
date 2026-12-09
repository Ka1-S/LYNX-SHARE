# REA round 190xg: how FL Studio 2026 reads a tempo automation clip

0.1.35, card E-tempoMap. The question: round 190wv matched FL's per-tick tempo law on a plain 90 → 180 BPM ramp, but
read Ookay - Thief's 150 → 60 BPM outro ramp (a TEMPO automation clip, beats 544 → 576) "hundreds of samples" off FL's
render. Clean-room: behaviour and formulas in our own words, no code or data copied. Sources: the Ghidra 12.1.4
headless copy of round 187a's `FLEngine_x64.dll` project (the installed FL 2026, the same file byte for byte, image base
0x400000), and FL's own `/R` renders of synthetic projects (GUI + FL locks, owner idle, no Ableton Live running, FL's
audio settings untouched, no recording). Tags: **[DECOMP addr]**, **[EXEC]** measured on FL's renders, **[HYP]**.
Raw material: `/mnt/e/lynx-work/tempo035_190xg/` (ana/, flp/, flp2/, flref/).

## 1. Summary (the rule)

1. **Thief's tempo law was already right.** LYNX 884c9a5fc6 renders Thief's own clip (points, MIN / MAX range, place
   in the song) within 1 sample of FL on 97 of 97 clicks, and the short copy of its shape exactly. The 190wv number came
   from cross-correlating the whole mix in 0.25 s windows: the same metric reads hundreds to thousands of samples in
   197–217 s, where the tempo is a flat 150 BPM, and on FL's and LYNX's solo stems of the bass and the piano (their
   synth phases differ). The bass stem's note attacks agree to one 64-sample hop before and inside the ramp. [EXEC]
2. **A clip's own time runs a little fast.** Per FL tick a playing automation clip moves on by `(float) (1 / PPQ)`
   beats, read as a double: 1 + 2.98e-8 of a tick at PPQ 96 (also 24, 48, 192, 384, 768), 1 + 5.2e-8 at 120 / 480 /
   960, 1 + 7.5e-9 at 72 / 144. The clip's time counts from the clip's own start. Effects:
   - Thief's ramp, 52 224 ticks into its clip, lands up to 1 sample later than the song's own tick puts it (11 of 97
     clicks); the same ramp in a clip that starts at beat 500 does not. [EXEC]
   - an edge of a Stairs or Pulse segment that falls exactly on a tick (a tie of FL's Round, ties to even) is crossed on
     that tick, because the clip's time is just past it; a segment's first tick is just past its start (x = 0⁺). On a
     150 → 60 ramp that is one tick at another stair: 7 / 49 samples (Stairs), 276 samples (Pulse). [EXEC]
   [DECOMP 0xb9def0 the envelope stepper: phase += step × rate, rate = scale / (Δposition × speed), the Δposition and
   speed single precision; at phase ≥ 1 the next segment takes the excess; 0xd0c8e0 advances each playing clip by
   1.0 tick per tick (round 190tk)]
3. **The tempo is an integer of 0.001 BPM.** The automation value reaches the tempo through FL's global control setter
   with the "from automation" flag: tempo = 10 000 + Round (value × 2^30 as an integer × 2^-30 × (522 000 − 10 000)),
   in thousandths of a BPM, Round = to even, and that integer is the tempo FL holds. [DECOMP 0x1046a70, case
   0x40000005; the constant 2^-30 at 0x104cd18; FUN_00d62a00 the 10 000…522 000 range check] Effect alone: below
   0.01 sample on a 20 s ramp, but it decides 1-sample roundings (PPQ 72 and Stairs at PPQ 960 fit only with it). [EXEC]
4. The value chain before it is single precision: start + shape (x) × (end − start), then the clip's MIN / MAX range
   (the clip channel's pan / volume levels of 12 800). [DECOMP 0xb9def0: the value is a float; EXEC: the all-float chain
   fits 2 more clicks than double arithmetic]
5. Unchanged from rounds 190tk / 190wv: tick k starts at rint (Σ samples per tick), each tick at the tempo of its
   start; a note on a tick plays on that tick's first sample (no fractional start). [EXEC: sub-sample click times 0.00]

## 2. The renders [EXEC]

Projects: `ana/mkramp.py` patches the audit's `tempo-ramp.flp` (a Sampler click per half beat, a tempo clip linked to
0x40000005) with flplib: Thief's clip header, points (f64 Δposition, f64 value, f32 tension, u8 mode, a byte at +23 that
Thief has as 0xFF / 0x02), the MIN / MAX levels 1250 / 4250 (60…180 BPM), the 0xD8 start tempo. Short cases: 150 BPM
for 4 beats, then 32 beats to 60 BPM, a click every half beat (81). Clicks are found as the first sample over 0.02
(`ana/clicks.py`); their sub-sample position is 0 in every render (`ana/subclicks.py`).

| case | what | LYNX 884c9a5fc6 − FL: max (mean), samples | LYNX tempoRev 2 − FL |
|---|---|---|---|
| T0-thief-clone | Thief's clip at beat 544 (97 clicks) | 1 (−0.11); 11 clicks −1 | 0 |
| s00-thiefshape | the same shape at beat 4 | 0 | 0 |
| s01 / s02 / s03 / s04 / s05 | plain, full range, upward, tension on the start point, no 0xD8 | 0 | 0 |
| m00…m12 × tension ±0.5 | every curve mode on the ramp | ≤ 1 except Stairs 7 / 49, Pulse 276 / 276 | ≤ 1: Stairs 0 / 1, Pulse 1 / 1 |
| m00 t ±0.9, t −0.114; m03 / m06 t 0 | extra tensions | ≤ 1 | ≤ 1 (Wave t 0: 18 clicks at −1) |
| P960-T0 / P72-T0 | Thief's clip at PPQ 960 / 72 | 1 (22 clicks) / 1 (4) | 0 / 0 |
| C500-T0 | the clip starts at beat 500 | 0 | 0 |
| P960-m03-tp05 | Stairs at PPQ 960 | 6 (55 clicks) | 0 |

Model fit (`ana/fit*.py`, the FL tick law with each candidate): exact clip time 11 / 22 / 41 clicks off on T0 / P960 /
P960 Stairs; `(float) (1 / PPQ)` clip time 0 / 0 / 13; plus the integer tempo 0 / 0 / 0; all 23 modelled cases with
the single-precision value chain: 2 clicks off by 1 of about 1 900 (single curve, tension +0.9: FL's exp).

## 3. In LYNX

`core/TempoMap.h` under `Song::tempoRev` 2 (the newest; new songs and FL imports): `clipTimeRate` moves a tempo clip's
time on by `(float) (1 / PPQ) × PPQ` per song tick (the FL timing's PPQ, `Song::flAutomationPpq`; LYNX's own songs 96),
`flTempoFromValue` turns a clip or Tempo event value into FL's integer 0.001 BPM. Revisions 0 (files saved before
0.1.35 with a moving tempo) and 1 (0.1.35 builds before this round) play as they did. LYNX keeps its own value
arithmetic (the points hold the ranged value), which leaves the 1-sample roundings of §4.
Tests: `tests/Tempo190xgTests.inc` (FL's own click samples of Thief's clip and of the clip at beat 500; a Stairs tie).

## 4. Before / after [EXEC]

LYNX 884c9a5fc6 (tempoRev 1) against this round's build (42f4fc81ff, tempoRev 2 for the imports), both `--export` at
44.1 kHz, against FL's `/R` renders of the 42 projects: clicks more than 0 samples off FL **463 → 37 of 3 466**; max
|LYNX − FL| ≤ 1 sample in 37 → 42 of 42 cases. The 37 left are 1-sample roundings: Wave at tension 0 (18 clicks), 1–2
clicks in single / double curve, Stairs +0.5, Pulse ±0.5, Smooth: LYNX evaluates the curve on the ranged value in
double precision, FL in single precision on the clip's 0..1 value (the single-precision model leaves 2 of ~1 900).

Thief itself: the new render is bit-identical to 884c9a5fc6's up to 218.28 s (the ramp starts at 217.6 s: until then the
clip holds a flat 150 BPM, an exact integer either way), then moves by ≤ 2 samples (LYNX-vs-LYNX cross-correlation, 64
of 85 windows; the rest is tempo-synced modulation of the pads, r < 0.75). FL-vs-LYNX mix cross-correlation stays noise
for every build (pre-ramp 190–217 s at constant tempo: mean |lag| 1 051 samples for all three).

## 5. Open

- Every automation clip runs on the same stepper [HYP]: a Stairs / Pulse edge on a tie of a volume or plugin clip
  probably also comes a tick early in FL. LYNX's other targets keep LYNX's reading (not rendered against FL here).
- FL's single-curve exp (`0x40ae70`) is not LYNX's `std::exp`: 1-sample roundings at tension ±0.9 (2 clicks).
