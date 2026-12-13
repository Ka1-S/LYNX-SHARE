# Audit 190wf (0.1.35): REA coverage and third-party plug-in parity

Round 190wf, 2026-12-06. A study round: nothing was built and no DAW was started. Every number comes from evidence
that earlier rounds recorded (their notes are in this folder). It is Phase 0 of the 0.1.35 item-by-item audit:
the per-plug-in table (one row per plug-in, with a stable ID `3P-<vendor>-<PLUGIN>`) feeds the evaluation cards of
the instrument / effect / hosting domains.

Method rules, unchanged: clean-room (behaviour, structure and laws described in our own words; no third-party code,
tables, presets or content in LYNX SHARE); licence protection is never bypassed: PACE-encrypted plug-ins are studied
only through their public plug-in API and our own renders, and Melodyne stays black-box by the owner's rule.

## 1. Headline

| Measure | Value |
|---|---|
| REA tools available / ever used by a round | **229 / 104 (45 %)** — a lower bound, because private-server script calls leave no log |
| Where the calls go | 10 static-analysis tools carry 71 % of ~3,900 calls (pseudocode, open, strings, xrefs, decompile…) |
| Unused tools | 125: Android device 24, web / JavaScript 20, Ghidra annotation 17, exotic formats 14, Apple 13, debuggers 12, JEB / managed 9, network 6, other 10. **11 of them would help now** (§2.3) |
| Third-party plug-ins inventoried | **517 rows** (every installed third-party plug-in, plus Melodyne, Kontakt and 8 products that are not installed) |
| … with a measured parity score | **127**; mean of the 122 numeric pairs **6.85 / 10**; 47 at ≥ 8, 32 below 5 |
| … captured but never scored | **91** (Soundtoys 15, sonible 13, Slate 29, SSL 20, Harrison 8, FabFilter 5, Eiosis 1): the renders exist, nothing is mapped yet |
| Mean per vendor (latest wave score) | Kilohearts 8.17 · Waves 7.37 · FabFilter 7.29 · SSL + Harrison 6.50 · Slate + Eiosis + LiquidSonics 6.20 · Soundtoys 3.94 · Valhalla 3.77 |
| FL natives (round 190we) | 97 / 97 engines scored, mean 8.31; 81 FL render tests mean 8.22 |
| Time-critical | the Melodyne trial ends around 2026-12-17 |

Valhalla's low mean is mostly the scorer: a 100 %-wet reverb tops out near 4 on the wave score, while its tail scores
are 7.2–8.5. Reverb and modulation cards are gated on the tail score from now on.

## 2. REA toolset

### 2.1 Use
- **Static analysis**: Ghidra headless through REA, used on FL Studio's DLLs, FL Studio Mobile's DLL, Waves' DSP and
  control DLLs, FabFilter, Valhalla, Kilohearts HeartCore 2 and the Melodyne loader.
- **PE inventory**: `inspect_pe_resources` built FL's 4,860-row UI inventory.
- **Coverage ledger**: 3,580 FL rows and 1,068 Live rows, built with `build_reconstruction_obligation_ledger` /
  `evaluate_reconstruction_coverage`.
- **Unknowns and evidence bundles**: `record_unknown` (72 calls), bundle export and import.
- **Android / web**: BandLab and FL Studio Mobile APKs, the website.
- **Frida**: FL's process for performance, and LYNX on Linux. Never on a third-party plug-in.

### 2.2 Why 125 tools are unused
| Family | Reason |
|---|---|
| Android device (ADB) | Real devices are off limits. An emulator would need the owner's OK |
| Apple tools | There is no Mac. The file-level ones (`inspect_plist`, `inspect_keyed_archive`) do not need a Mac |
| Web / JavaScript | BandLab Studio needs the owner's login |
| Debuggers | Not needed so far |
| JEB | No JEB setup |
| Firmware / network | No target |

### 2.3 Unused or rarely used tools worth adopting
| Tool | Use |
|---|---|
| `trace_native_values` | Displayed → internal value laws of an **unprotected** reference, without a 30-point sweep |
| `capture_process_scenario` + `compare_process_captures` + `verify_reconstruction` | LYNX's `renderwav` against FL's command-line render. These would be the ledger's first "verified" rows (today it has 0) |
| `find_changed_behavior` + `compare_functions` | Per FL update, diff only the functions behind a changed feature |
| `inspect_plist`, `inspect_keyed_archive` | GarageBand `.band` files, no Mac needed |
| `inspect_recorded_crash` | Symbolise LYNX's own crash dumps |
| GDB / Rizin | Reproduce crashes in LYNX's Linux build |
| `compare_web_screenshots` | Website release shots |
| `get_call_graph`, `resolve_native_call_targets`, `inspect_native_data_type` | FL engine's indirect calls and `.flp` record structs |
| `set_addresses_names` / `annotate_native_function` | Keep names in the persistent FL project between versions |

### 2.4 REA playbook
1. **Gate first.** Start only with ≥ 6 GB RAM free. Run one Ghidra session machine-wide, with ≤ 4 GB heap. Use a
   private REA server per round and end it with an evidence-bundle export.
2. **Protection check before anything.** A `.text` section at entropy 8.00 with `.guard` / `.proxy` sections means PACE
   Fusion: those plug-ins are **black-box only** (no hooking, Frida or debugger). Measured this round:
   - PACE-encrypted: Soundtoys and Auto-Tune;
   - readable code: sonible, Surge and the Melodyne loader;
   - readable code, from round 190kt: Waves DSP DLLs, FabFilter, Valhalla, Kilohearts, Slate and Eiosis.
3. **Static for structure, renders for numbers.** Static analysis answers "which graph, which law". Every constant
   LYNX ships is fitted on our own renders. Vendor tables are "located, not read out".
4. **One question = strings → function → one decompile.** Decompiled text is scratch, deleted at the end of the round.
5. **Value laws:** on unprotected targets, try `trace_native_values` first, then confirm with a few renders.
6. **Black-box parity:**
   - parameter tables and states through the public plug-in API, in our own hidden host;
   - impulse, sweep, stairs, time-constant probes and programme material;
   - one-control sweeps, mode / style blocks, pairs and grids, at 44.1, 48 and 96 kHz;
   - demo mutes masked out of the score, never removed;
   - factory presets recognised by fingerprint, never shipped.
7. **Quality gate:**
   - before / after on the same bank, with CPU in instructions per sample;
   - 0 files down;
   - new laws behind a hidden revision, so old projects render bit-identically.
8. **Unknowns** are recorded when they appear, and owner questions are asked at once.
9. **Public note** per round. Every note states its method; no vendor material is included.
10. **"Verified" rows:** record both command-line runs with process captures.

## 3. Third-party parity by vendor (measured rows)

| Vendor | REA status | Highest pairs | Lowest pairs | Not yet mapped |
|---|---|---|---|---|
| **Waves** (37 measured / 245 plug-ins) | static (DSP DLLs) + demo-mode renders | Q10 → Facet 10.0, S1 → Stereo Shaper 10.0, RDeEsser 9.92, REQ 9.76–9.92, RComp 9.80, API-560 9.72, MaxxBass 9.56, L2 / C4 / RVox 9.52 | Abbey Road Plates 2.40, Atlas 2.96, H-Reverb 3.16, RVerb 3.48, TrueVerb 4.20, Doubler2 4.76, RBass 4.92 | ~208 plug-ins, capturable in demo mode |
| **FabFilter** (9 / 14) | static + renders (evaluation over) | Pro-MB → Prism 9.32, Pro-Q 4 → Facet 8.76, Pro-C 3 → Crest 8.60, Pro-G → Sentry 8.35 | Pro-R 2 → LuxeVerb 3.69 (tail 8.9), Saturn 2 → Ember 5.14 | Micro, Simplon, Volcano 3 (captured); Twin 3, One |
| **Valhalla** (10 / 10) | static + renders (still running) | UberMod → Lattice 4.88, FreqEcho → Spiral 4.81 | FutureVerb → Horizon 2.66, VintageVerb → Epoch ≈ 3.0, SpaceModulator → Orbit 3.38 | — (tail scores 7.2–8.5) |
| **Soundtoys** (8 / 23) | black-box (PACE); trial over | PanMan → Auto-pan 5.14, Decapitator → Ember 4.56 | Little AlterBoy → Voice Shift 3.35, PrimalTap 3.39 | 15 captured plug-ins with no counterpart (Tremolator, FilterFreak, PhaseMistress, SieQ, Radiator, MicroShift, SuperPlate, Crystallizer, SpaceBlender, DevilLoc, …) |
| **SSL + Harrison** (10 / 67) | black-box (PACE); trials over | Harrison 32C → Ridge 8.54, Vocalstrip 2 8, Channel Strip 2 7.1 | 4K B 5.2, Harrison MPC 5.5 | 28 captured, unscored |
| **Slate + Eiosis + LiquidSonics** (14 / 61) | Slate / Eiosis readable (no static done), LiquidSonics PACE; trials over | AirEQ 8.85, Fresh Air → Aether 8.3, Infinity EQ 8.00 | Lustrous Plates 2.20 (tail 6.07), FG-2A → Glow 4.08 | 30 captured, unscored |
| **Kilohearts** (35 / 39) | static + renders (free) | 6 at 10.00 (Clipper, Comb Filter, Delay, Dual Delay, Formant Filter, Channel Mixer) | Phase Distortion 4.11, Reverb 4.26 (left on clean-room grounds), Ensemble 5.79 | Disperser, Faturator, Multipass, Snap Heap |
| **sonible** (0 / 21) | readable; captures from 2026-11-16 | — | — | 13 captured, unscored; states not translated |
| **Melodyne** | black-box (owner rule) | Newtone's Correct Pitch vs Melodyne 13.2 cents mean (FL's analysis 26.3) | — | Quantize Time, formants, Leveling; polyphonic editing not before the patents expire |
| **Auto-Tune** | black-box (PACE); trial over | LYNX Tune sound grade 6 | — | capture round when a licence is active |
| Surge XT, Kontakt | hosted as is / unprotected `.nki` import only | — | — | — |
| Serum, Vital, NI, Arturia, u-he, iZotope… | not installed | — | — | hosting only |

## 4. DAW study gaps

| DAW | Now | Not covered, and why | Plan |
|---|---|---|---|
| FL Studio 2026 | ledger 76.5 % (weekly-use rows 94.9 %) | Piano roll / Playlist missing rows (time); runtime UI paths (REA's native UI tools are macOS-only); encrypted packs (never decrypted) | Gap hunt every version; process-capture "verified" rows; per-update function diffs |
| Ableton Live 12 | ledger 75.2 % | 445 untranslated device instances, clip modulation, Max for Live. **The trial is over** | Work from the captured renders; new references only with a new trial |
| BandLab | 91.5 % | Live web Studio (needs the owner's login); APK class level (missing bridge tool) | Owner session; decide on the bridge |
| FL Studio Mobile | 84.0 % | The supplied APK was a modified copy (not analysed); no device | Official APK, signature checked first |
| Bitwig | first gap hunt (45 rows) | The demo can't save or export | Hands-on behaviour only |
| LMMS | first gap hunt (17 gaps) | `.mmp` effects import | GPL: behaviour and reading for meaning; renders from its own export |
| GarageBand | docs only (43 rows) | No Mac | `.band` files with the plist / keyed-archive tools; a Mac for live study |

## 5. Plan (0.1.35 onwards)

| # | Work | Size |
|---|---|---|
| 1 | Melodyne captures + ARA test matrix before ~2026-12-17 | M |
| 2 | Docs text: three older notes and the plug-in guide still describe the method as measurement only, and say "nothing decompiled". That is no longer true for Valhalla, FabFilter, Waves and Kilohearts. State the real method: static structure + our own renders, clean-room | S |
| 3 | Soundtoys mapping from existing captures (15 plug-ins) + Little AlterBoy formant / +12 st | M |
| 4 | Valhalla round: modulation-phase capture harness; tail score as the gate | M |
| 5 | sonible: score the existing captures, write translators | S–M |
| 6 | Third-party parity as data (`parity-3p.json`) feeding PARITY.md's current table and the release scorecard | S |
| 7 | Waves lows (reverbs, Doubler2, RBass, Tune RT, API-2500) | M |
| 8 | Slate / SSL / Harrison unscored rows from existing banks | M |
| 9 | REA "verified" rows from process captures | M once, then S |
| 10 | Kilohearts remainder; FabFilter Simplon / Micro; decide on the unmerged Pro-R 2 revision | S |
| 11 | FL natives: refresh the 21 engines with DLL-harness evidence only | M |
| 12 | GarageBand `.band` file study; LMMS effects import | S / M |
| 13 | Auto-Tune captures when a licence is active | M |
