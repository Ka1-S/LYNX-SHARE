# Quality audit 0.1.35: where LYNX SHARE stands (round 190we, 2026-12-06)

This is the first full quality scorecard of LYNX SHARE, measured on 0.1.34. It covers seven blocks, each compared with
its reference: FL Studio 2026, Ableton Live 12, FL Studio Mobile and BandLab behaviour from the REA ledgers, FL's own
renders, the source DAWs' renders, and the crash service. The round built nothing. It reused the existing ledgers, gates
and round results, and ran two fresh measurements:
- FL's 82 render tests, re-scored against FL's own renders (3 min);
- a headless import pass over 307 project files (25 min).

The scorecard is re-measured every release with `scripts/quality-scorecard.py`, so progress is visible.

The parity of LYNX's "inspired-by" effects against third-party originals is covered by a separate audit (round 190wf).
This audit keeps third-party **hosting** and the **native** plugins.

## Headline

| Block | Score | What it measures |
|---|---:|---|
| 1. Parity with FL 2026 (Pattern layout) | **76.5 %** (94.9 % of the functions used weekly) | 3,580 FL menu, window and shortcut rows; (covered + ½ partial) / rows |
| 1. Parity with Live 12 (Clip-launch layout) | **75.2 %** (88.9 % weekly) | 1,068 Live rows |
| 1. Parity with FL Studio Mobile / BandLab (Simple layout) | **84.0 % / 91.5 %** | 282 / 289 rows |
| 2. Native plugins | **76.6 / 100** | FL natives' sound against FL's renders, gate coverage, UI; Live devices' sound and coverage |
| 3. Third-party plugin hosting | **54 % proven** | VST3 / CLAP / AU / JSFX / LV2 × scan, crash isolation, PDC, automation, state, editors, CPU |
| 4. Project formats | **80 % proven fidelity** | per format: loads, sounds like the source DAW, round-trips |
| 5. The DAW's own sound | **80 / 100** | summing, pan laws, resampling, stretch / warp, export vs playback, dither, determinism, PDC |
| 6. Design | **80 / 100** | the 15 languages, screen parity, details, accessibility basics |
| 7. Stability | **43 / 100** | crash and hang rates per version and OS, response time, which tests catch crashes before a release |

In short:
- **Strong:** the everyday FL workflow, the FL natives' sound, the translations, and the export and mixing path.
- **Weakest:** how bugs are caught **before** a release. Only 2 of the 9 crashes and hangs fixed in 0.1.33 and 0.1.34
  were caught by a test. Windows has no automated test of third-party plugins, and no corpus check runs automatically.

## 1. Parity per area (FL 2026)

| Area | Exact | Different | Missing | Score | Weekly-use rows |
|---|---:|---:|---:|---:|---:|
| Playlist | 75.7 % | 7.4 % | 16.9 % | 79.4 % | 96.6 % |
| Channel rack and channel settings | 73.5 % | 13.6 % | 12.9 % | 80.3 % | 94.9 % |
| Piano roll and its tools | 66.8 % | 11.8 % | 20.8 % | 75.7 % | 95.0 % |
| Mixer | 83.3 % | 3.3 % | 12.7 % | 85.0 % | 96.8 % |
| Browser and plugin picker | 69.8 % | 15.1 % | 15.1 % | 77.3 % | 90.9 % |
| Automation (all windows) | 77.0 % | 10.0 % | 13.0 % | 82.0 % | 92.9 % |
| Recording (all windows) | 75.3 % | 13.7 % | 11.0 % | 82.2 % | 92.0 % |
| **Export** | 49.0 % | 12.5 % | 38.5 % | **55.3 %** | 84.4 % |
| Edison and the sample editor | 74.6 % | 9.8 % | 15.5 % | 79.5 % | 95.9 % |
| Menus, toolbar, shortcuts, Settings | 63.9 % | 14.1 % | 21.6 % | 70.9 % | 94.7 % |
| MIDI link and controllers | 61.5 % | 13.5 % | 24.0 % | 68.2 % | 95.0 % |

**Live's weakest areas:**
- Link: 50 %;
- Groove pool: 55 %;
- the generic Device view: 63 %;
- Live's native devices: 67 % (only 42 % exact).

**Missing items users meet most:**
- **FL Export:** the resampling-quality choice, the mastering options and the MID render.
- **FL Piano roll:** the Randomizer's Pattern section and the Riff machine's tabbed steps.
- **Live:** copying and pasting devices, and dragging grooves from the Browser.

## 2. Native plugins

- **FL Studio's natives:**
  - all 97 audio engines have a sound score;
  - FL's 81 render tests average **8.22 / 10** (7.99 on 11-04), and **42 of them null against FL's own render**
    (ESR ≤ −70 dB, the 16-bit floor);
  - six moved up since November and none moved down;
  - half of the low scores are measurement limits (random phases FL itself changes between runs, FL's render
    pre-roll), not real sound differences.
- **Real sound gaps:**
  - Newtime;
  - the pitch-shifter family;
  - Drumpad, Transporter, BooBass;
  - the Vocodex demo.
- **Live devices from .als:**
  - laws score 8.5 and presets 6.8;
  - 65 % of the device rows are covered;
  - Auto Filter and EQ Eight drift under automation sweeps.
- **Not yet scored:**
  - Diptych and Strike Shaper;
  - the built-in basics;
  - CPU against FL's own DLLs.

## 3. Third-party hosting

- **Proven most:** CLAP and JSFX (71–75 %) and VST3 (61 %).
- **Proven least:** LV2 (32 %) and AU (7 %).
- **By aspect:** crash isolation and scanning are proven best; automation and CPU least.
- **Every automated hosting test runs on Linux** (one also on macOS). **Windows has none.**
- **Open:** #450, Synth1 crashes when switching presets.
- **Against FL:** with 8 × Surge XT, LYNX uses 31.5 % CPU playing against FL's 53.2 %.

## 4. Formats

| Format | Loads | Sound vs the source DAW | Round trip |
|---|---|---|---|
| .flp | 164 / 165 | 34 / 39 demos within 1 dB of FL's render | 30 / 30 render tests structurally identical |
| .als | 41 / 41 | one whole set measured (−0.8 dB) | notes ~100 %; devices 31 %, envelopes 6–9 % |
| MIDI, audio export | all | export = playback | notes 100 %; CC not exported |
| .dawproject, .flm, .mmp, .band | all modern files | partly or not measured | partly |

The pass found one new bug. One of FL's own demo projects imports but cannot be saved: its comment holds a broken emoji
(a lone UTF-16 surrogate). This is the first item for 0.1.35.

## 5. The DAW's own sound

| Area | Score |
|---|---:|
| Summing | 9 |
| Pan laws | 9 |
| Determinism | 9 |
| Latency compensation | 9 |
| Resampling | 8 |
| Export vs playback | 8 |
| Dither | 7 |
| **Stretch / warp** | **5** |

Stretch / warp is the one weak area. Against FL's keep-pitch modes and Live's Complex Pro, stretched audio differs
audibly.

Not measured yet:
- dither against FL and Live;
- render hashes compared across Windows, Linux and macOS.

## 6. Design

- **App translations:** all 14 tables are complete, with 0 lint problems.
- **Website translations:** 0 errors, 52 small drift warnings.
- **Screen parity:** 76 % (FL 83 %, Live 64 %). Last measured on 0.1.31.
- **Accessibility:**
  - good: contrast floors, UI scale and text size;
  - weak: screen readers get almost nothing, and there is no colour-blind option.

## 7. Stability

- **0.1.32, the last version fully out:** 10.7 machines with a crash per 1,000 downloads. The rate is a lower bound,
  because reports are opt-in.
- **0.1.33:** 47.7 per 1,000. The Linux quick-tip bubble crash alone accounts for 63 machines; it was fixed 41 h after
  the release.
- **Response:** crash issues close in a median 1.3 days.
- **Which tests caught the 9 crashes and hangs fixed in 0.1.33 and 0.1.34:**
  - before release: 2 (the macOS self-test and a determinism run);
  - in the field: users caught 6, the crash service 1, a distro packager 1.

## Top 10 gaps and the plan

| # | Gap | Plan | Size |
|---:|---|---|---|
| 1 | No test moves a real pointer over popups on Linux / X11 (the 0.1.33 crash class) | hover sweep under Xvfb in CI; UI monkey with dwell per release candidate | M |
| 2 | An FL demo with a broken emoji can't be saved | replace lone surrogates on import; test with the byte pattern | S |
| 3 | #450: Synth1 preset crash; no VST2 program-change test | reproduce; add program changes to the test plugin and CI | S–M |
| 4 | No automated third-party hosting test on Windows | Windows CI job with the test plugin set | M |
| 5 | Every test starts from a fresh profile (#433) | self-tests on "dirty" profiles and fuzzed settings | M |
| 6 | Stretch / warp doesn't sound like FL / Live | black-box the modes on a stimulus bank, fit and score per mode | L |
| 7 | No automatic corpus check | headless 25-min corpus pass in the release checklist; small corpus in CI | S |
| 8 | No hardened build; sanitizers and fuzzers are manual | assertions build in CI; nightly fuzz and TSan runs | M |
| 9 | Crash triage blind spots (no Windows / macOS symbols, no session count) | store symbols per release; triage the top 10; opt-in session counter | S–M |
| 10 | Export vs playback gated on two synthetic chains only (#397 class) | export-vs-live residual per native in the self-test | M |

Next 10:
- .als export of devices and envelopes;
- Live devices' laws;
- the FL Export window;
- natives without FL installed;
- the worst FL demos;
- AU tests;
- Live screens;
- a per-release third-party plugin sweep;
- accessibility;
- terminology and CJK text fit.

## Re-measuring

```
python3 scripts/quality-scorecard.py parity
python3 scripts/quality-scorecard.py all --version <ver> --out <dir> [--renderwav <renderwav>] [--corpus-app <LYNX>] [--crash "<versions>"]
```

Block 1 comes from the REA ledger. The rest reads the newest gate outputs and a small table per block. Each table row
names the command that re-measures it. The heavy steps are optional flags: the render tests take about 3 min, the corpus
pass about 25 min, and the crash-service fetch is the third.
