# Round 190vk — the stereo "dimension" chorus (issue #398): what was studied, what LYNX's Diptych is

Issue #398 (MichaelFomenko) asks for a dimension-style chorus for 80s vocals and guitars: two bucket-brigade (BBD) delay
lines, the companding stage, level- and frequency-dependent BBD sound, an input gain balanced for a constant output,
an input level meter and a companding meter. LYNX's answer is a new native effect, **Diptych** (core/Diptych.h; the
plugin pack's "LYNX Diptych"). The name names no hardware or software product (web search, 2026-12-05).

Clean-room: only public descriptions were used (reviews, a manufacturer's own manual page, published DSP papers, a
compander datasheet's block description). No commercial plugin was opened, decompiled, measured or listened against;
no hardware was measured; no preset of anyone else's was used. Every number in core/Diptych.h that is not stated below
as coming from a source is LYNX's own design choice and is marked so there.

## 1. Sources

| # | Source | What it gives |
|---|---|---|
| S1 | Paul White, "Roland Dimension D", *Home & Studio Recording*, June 1984 (muzines.co.uk/articles/roland-dimension-d/4054) | Two channels of charge-coupled BBD delay; the pitch change is shallower than a normal chorus and the sweep runs in opposite directions on the two channels; four latching mode buttons, 1 least and 4 most pronounced; no other user controls; a mono / stereo switch (mono feeds the same input to both channels); "effect off" without a level change; noise noticeably absent. |
| S2 | Roland's own manual page for the SDD-320 model in a current product (static.roland.com, SH-4d reference, "SDD-320 (DIMENSION D)") | The mode set offered: 1, 2, 3, 4 and the combinations 1+4, 2+4, 3+4. |
| S3 | Sweetwater InSync, "Dimension Chorus" glossary entry; MusicRadar, "The FX files: BOSS DC-2 Dimension C" | Two delay lines modulated 180° out of phase for a "motionless" chorus; a pair of companders keeps the BBDs quiet. |
| S4 | Universal Audio WebZine (2004-09), on its own Dimension D model | Two BBD lines with companders and pre-/de-emphasis for noise reduction; the BBD response and the delay trajectory matter to the sound. |
| S5 | C. Raffel, J. O. Smith, "Practical Modeling of Bucket-Brigade Device Circuits", DAFx-10 | A BBD as a clocked analog delay: delay = stages / (2 · clock); anti-alias and reconstruction filters around it; the compander; charge-transfer loss and the input stage's clipping as the main nonlinear / lossy parts. |
| S6 | M. Holters, J. D. Parker, "A Combined Model for a Bucket Brigade Device and its Input and Output Filters", DAFx-18 | The BBD's input and output filters treated together with the variable-rate sampling, so the filters suppress the device's aliasing and imaging. |
| S7 | A. Huovilainen, "Enhanced Digital Models for Analog Modulation Effects", DAFx-05 | Digital models of analog chorus / flanger delay modulation (interpolated delay lines driven by LFO-controlled delay). |
| S8 | The NE570-family compander's public datasheet block description (Philips / ON Semi) | A full-wave rectifier with an averaging capacitor drives a variable-gain cell: 2:1 compression with the rectifier in the feedback path, 1:2 expansion with it on the input; one time constant both ways. |
| S9 | J. Parker, V. Zavalishin, E. Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution", DAFx-16 | First-order antiderivative anti-aliasing (ADAA) for static nonlinearities. |

## 2. What the sources agree on, and what LYNX built from it

- **Two lines, one LFO, opposite sweeps** (S1, S3): one triangle LFO; line A's delay is base + offset + d(t), line B's
  base − offset − d(t) (§3). The test `diptych190vk_lfo_phase_opposition` checks dA + dB = 2 · base at every sample and the full ±sweep.
- **Very little pitch change** (S1): the sweeps are short and slow. LYNX's mode table (own values, §3) keeps the peak
  pitch deviation (2 · sweep · rate for a triangle) between 0.5 and 7.3 cents.
- **Modes 1–4 and 1+4, 2+4, 3+4** (S1, S2): seven settings, each button deeper than the last. The combinations are LYNX's
  rule: the faster rate, the two sweeps added, a deeper base (§3).
- **Companders around the BBDs, with pre- / de-emphasis** (S3, S4, S5, S8): each line has its own compander. Compressor
  gain √(ref / e(x)), expander gain e(z) / ref, e = full-wave rectified average with one 12 ms time constant: the round
  trip is exactly unity in steady state (`diptych190vk_compander_round_trip`, all levels from −50 to 0 dBFS within
  0.05 dB). The compressor's gain stops at +24 dB, so below its floor the expander works downwards and the line's hiss
  falls with the signal. The emphasis is a +12 dB first-order shelf (1.6 → 6.4 kHz, own values); the de-emphasis is its
  exact digital inverse.
- **BBD filtering, level- and frequency-dependent** (S5, S6): 4th-order Butterworth anti-alias and reconstruction
  low-passes at 10 kHz (own value); the charge limit as a smooth asymmetric saturation (h · u/√(1+u²), a small bias for
  2nd harmonic, own curve) placed after the emphasis, so highs saturate first — the level- and frequency-dependent part;
  the clock-dependent transfer loss as a one-pole at f_clock / 6 with f_clock = 1024 / (2 · delay) (S5's relation; 1024
  stages per line as a published description of the unit states, seen next to S4 and not checked on a schematic; the
  divider is LYNX's), so the tone moves a
  little with the sweep, oppositely on the two lines; a hiss source inside the line, before the expander. What the line
  does to the signal makes the expander mistrack slightly: the breathing and the dirt of a hot input.
- **Cross-mixed outputs** (S1's "out-of-phase signal fed to the opposite side", S3): L = dry + wet · (A − c · B) / (1 + c),
  R = dry + wet · (B − c · A) / (1 + c). At c = 100 % (a fresh instance) the mono sum is exactly the dry signal
  (`diptych190vk_mono_sum_balance_and_determinism`: residual under −120 dB), the reason a dimension effect folds to mono
  without combing. Cross-mix 0 gives each side only its own line (a plain stereo chorus).
- **Mono / stereo input** (S1): Mono feeds the channels' sum to both lines and both dry sides; Stereo runs the channels
  "largely independent" (line A on the left input, line B on the right).
- **The issue's own asks**: Input gain (−12 … +24 dB) before the lines, divided out after them, so the level holds while
  the dirt grows (test: within 1 dB from −12 to +24 dB); an input / output level meter, and a compander meter showing the
  compressor's gain (± 24 dB) and the level at the BBD's charge limit (red past its knee).
- **Aliasing**: the saturation runs at twice the rate below 80 kHz (a 23-tap Kaiser half-band each way, compensated in
  the delay) with first-order ADAA (S9; the curve's antiderivative is √(1 + u²), so the ADAA quotient has a closed form
  with no ill-conditioned branch).

## 3. LYNX's own values (not taken from any unit)

| Mode | LFO | Base | Sweep of each line (peak to peak) | Line A / line B range | Peak pitch deviation |
|---|---|---|---|---|---|
| 1 | 0.25 Hz | 3.0 ms | 0.6 ms | 3.5–4.1 / 1.9–2.5 ms | 0.5 cent |
| 2 | 0.25 Hz | 3.5 ms | 1.2 ms | 4.0–5.2 / 1.8–3.0 ms | 1.0 cent |
| 3 | 0.35 Hz | 4.0 ms | 1.8 ms | 4.5–6.3 / 1.7–3.5 ms | 2.2 cents |
| 4 | 0.5 Hz | 4.5 ms | 2.4 ms | 5.0–7.4 / 1.6–4.0 ms | 4.1 cents |
| 1+4 | 0.5 Hz | 5.1 ms | 3.0 ms | 5.6–8.6 / 1.6–4.6 ms | 5.2 cents |
| 2+4 | 0.5 Hz | 5.7 ms | 3.6 ms | 6.2–9.8 / 1.6–5.2 ms | 6.2 cents |
| 3+4 | 0.5 Hz | 6.3 ms | 4.2 ms | 6.8–11.0 / 1.6–5.8 ms | 7.3 cents |

The lines sit apart about the base by ± ½ (1 ms + sweep), so they still move in exact opposition (A + B = 2 · base) but
never meet: at offset 0 both lines would pass through the same delay twice per LFO cycle and the stereo image would
collapse to mono there (measured on a chord before this choice: side 0 … +6 dB re mid, pulsing; after it and the
matrix's 1 / (1 + c): −6.5 … −0.1 dB re mid, mode 2). Combinations: the faster rate, the two sweeps added, button 4's base
plus the other button's sweep. The output matrix divides the effect's part by (1 + c), so it is never louder than one
line at any cross-mix.

Compander reference 0.1 (rectified average; a −16 dBFS sine passes at 0 dB), +24 dB maximum gain, 12 ms detector;
emphasis 1.6 / 6.4 kHz; BBD filters 10 kHz; charge-limit headroom 2.0, bias 0.05; hiss 0 … −46 dBFS rms (default 20 %).

## 4. Not done / open

- No unit or plugin was measured, so Diptych is "a dimension chorus built from the published structure", not a copy of
  any unit's exact values. Owner decision if exactness is wanted: it would need a hardware unit to measure.
- The BBD's own aliasing and clock feed-through (S6's variable-rate model) are not modelled: the line runs at the host
  rate (twice it for the saturation), so it adds no aliasing of its own.
