# Professional-quality audit, 0.1.34 → 0.1.35 (round 190wg)

2026-12-06. Part of the 0.1.35 audit (with 190wd performance / fluidity, 190we quality scorecard, 190wf REA and
third-party parity). The question: are LYNX SHARE's professional details, visual feedback, workflows and design as good as
the major DAWs', with stem separation as the worked example? Base: main `5f001d3fbc` (0.1.34). Everything below cites code,
a measurement made for this audit, or a published source; the full working files (one row per item, stable IDs) are kept
with the audit's evidence.

## 1. Stem separation ("Extract stems from sample")

**What LYNX ships.** Meta's HT-Demucs v4 run through ONNX Runtime on the CPU: Standard (`htdemucs`, 4 stems), 6 stems
(`htdemucs_6s`) and Fine-tuned (`htdemucs_ft`, one pass per stem), downloaded once after a question that states size,
source and the weight licence. The dialog is FL Studio's (stems, Limit CPU usage, Safe mode, When done, Group playlist
tracks, Assign to new mixer tracks); each stem lands on a new track under the clip, with its own insert, as one undo step.
Reached from the audio clip menu in every layout and from the Analyse panel.

**How it was measured.** 8 songs of the MUSDB18-HQ test split, 60 s each (non-commercial evaluation use; nothing
redistributed, audio deleted after scoring), chosen for genre spread before any result. LYNX ran its own `--stemsplit` path
(0.1.34 content). References ran on the same PC: PyTorch Demucs `htdemucs` / `htdemucs_ft`, and two models trained on the
MUSDB18-HQ train split only, SCNet XL IHF and BS-RoFormer (Music-Source-Separation-Training checkpoints). Metrics: uSDR
(whole-excerpt SDR), chunk SDR, SI-SDR, and BSSEval v4 (museval) for three systems.

| System | uSDR mean | vocals | drums | bass | other | BSSEval v4 mean |
|---|---:|---:|---:|---:|---:|---:|
| LYNX Standard | **7.43** | 9.41 | 7.27 | 8.04 | 4.99 | 7.87 |
| LYNX Fine-tuned | 8.10 | 9.75 | 8.03 | 9.26 | 5.35 | – |
| LYNX 6 stems (other = instruments + guitar + piano) | 7.58 | 9.42 | 7.03 | 8.87 | 4.99 | – |
| PyTorch Demucs `htdemucs` | 7.34 | 9.42 | 7.30 | 7.66 | 4.97 | 7.78 |
| PyTorch Demucs `htdemucs_ft` | 8.12 | 9.77 | 8.05 | 9.24 | 5.45 | – |
| BS-RoFormer (MUSDB-only) | 9.68 | 12.52 | 10.66 | 8.81 | 6.71 | – |
| SCNet XL IHF (MUSDB-only) | **10.21** | 12.63 | 10.73 | 9.82 | 7.64 | 10.43 |

dB, median over the 8 songs per stem. Speed on this PC (Ryzen 5 3600, RTX 3060, shared with other jobs), per minute of audio:

| System | Device | Wall time | Note |
|---|---|---:|---|
| LYNX Standard | CPU | 57 s | 144 CPU-seconds |
| LYNX 6 stems | CPU | 35 s | |
| LYNX Fine-tuned | CPU | 143 s | |
| PyTorch Demucs | GPU | 2.0 s | |
| BS-RoFormer | GPU | 9.1 s | |
| BS-RoFormer | CPU | 698 s | |
| SCNet XL IHF | GPU | 17.5 s | |
| SCNet XL IHF | CPU | 1,001 s | |

LYNX's peak memory is 4.6 GB for any length (Fine-tuned: 6.4 GB).

**Verdict.**
- The port is faithful: LYNX equals PyTorch Demucs within 0.1 dB.
- **Versus FL Studio: similar.** FL drives a Demucs-family engine with the same 7.8 s segment and the same form.
  FL separates only the clip's region, names the new tracks and refuses while recording. FL 2026.2 reworked its 4-stem
  model for speed and memory and added 6 stems in its top edition.
- **Versus Logic's Stem Splitter, Live's High Quality mode and the open state of the art: worse.**
  - Live and Logic publish no SDR. In listening reviews, Logic ranks first, and Live and FL rank "just outside the top five".
  - The best open model measured here is 2.8 dB better on the mean of the four stems, with a median gain of 1.8 dB per song.
    The largest gain is on vocals: **+3.2 dB**.
  - Published full-set figures put the same gap at 0.8–1.1 dB.
  - LYNX runs on the CPU only (Logic and Live use the GPU on Apple silicon) and holds the window while it works.
- The bottlenecks are the model and the job model, not the code.

**Upgrade path.**
1. Now (S–M): run separation in the background with progress drawn on the clip; separate only the clip's region; an
   optional "rest" stem so the stems sum back to the source exactly; refuse while recording; check free disk space;
   FL's defaults (mute the source track, track names).
2. Next (L): a "High quality" model with GPU execution.
   - The candidates are an ONNX export of SCNet XL IHF (214 MB fp32) or BS-RoFormer. Their code is MIT. Their weights
     were trained on MUSDB18-HQ, so they raise the same licence question as Demucs.
   - Either is accepted only if it matches PyTorch within 0.05 dB on this set.
   - It needs GPU execution (DirectML on Windows, CoreML on macOS). On this CPU these models take 12–17 minutes per
     minute of audio.
   - CPU-only users gain more from Fine-tuned (+0.67 dB for 3× the CPU time) or from a vocals-only pass with a better
     model, since vocals are where the gap is largest.

## 2. Professional workflows (105 steps, coverage and smoothness from the code)

| Workflow | Score /10 | vs FL | Biggest gaps |
|---|---:|---|---|
| Beatmaking | 9.0 | equal | groove library thin, FL's medium auto-slicing |
| Recording and comping | 7.5 | better (swipe comping) | MIDI take lanes, linked multi-mic comping, cue mixes |
| Editing | 8.0 | equal | stretch fidelity, audio alignment, ripple editing |
| Mixing | 8.3 | equal | #446, automation mode per project only, sidechain tap point |
| Mastering | 6.6 | better | no momentary / LRA on the Master readout, no live loudness-matched reference A/B, no album / DDP |
| Sound design | 8.8 | equal | Live device coverage, third-party hosting proof |
| Arrangement | 8.9 | better | "optimize arrangement height" |
| MIDI controllers | 5.9 | equal | HUI, LED / display feedback, MPE beyond stage 1 |
| Collaboration | 6.4 | better (FL has none) | real-network proof of online sessions, AAF, Link proof |
| Delivery | 7.7 | better | metadata tags, Atmos, MIDI CC export |
| Project management | 9.2 | better | one FL demo that cannot be saved |

Mean 7.8, usage-weighted 8.0. A step whose measured quality is under 7/10 is capped at "present with friction".

## 3. Professional details and visual feedback (48 items)

32 present, 16 partial, 0 missing (83 %). Present and better than FL:
- gain reduction on the mixer strip;
- total plugin delay compensation on the Master ("PDC 8.5 ms");
- a latency icon per track;
- latched clip lights;
- named undo history;
- drop ghosts;
- recovery of takes after a crash.

The partials:
- RMS only in the Clip-launch mixer;
- no momentary loudness or LRA on the Master;
- correlation only per strip;
- CPU per slot, not per track;
- latency per plugin only in the wrapper;
- waveform height tied to track height;
- no snap line while dragging;
- shortcuts rarely in tooltips;
- autosave silent outside the Simple layout.

The one that breaks trust is **#446**: a Playlist mute / solo is shown at once but not heard until playback restarts (Linux).

## 4. Design and UX

Nielsen's 10 heuristics plus 8 DAW-specific ones (audio truth, latency transparency, non-destructive, long jobs never
block, gesture safety, accessibility, language fit, layout coherence). 31 findings: 2 catastrophic (both #446), 7 major,
12 minor, 5 cosmetic, 5 strengths.

- **Good: yes.** The help layer is stronger than the references':
  - the hint bar;
  - the F1 sheet;
  - a command palette with 1,749 items;
  - a Tools guide with 255 entries and "Show me";
  - a 6-stop tour per layout;
  - a first-run question about where you come from.
- **Easy: for the user each layout was made for.**
  - An FL user (Pattern) and a BandLab user (Simple) are at home.
  - A Live user in Clip-launch meets FL's pattern model: a Patterns menu, FL's Playlist beside the grid, and grid tracks
    without a mixer strip.
  - Logic, Cubase and Pro Tools users are sent to a layout called "Simple".
- **Intuitive: mostly.** There are two systematic weak spots:
  - long jobs that block the window;
  - consistency debt (accent colours, clip reds, shortcut captions, tooltip formats, animations, spelling).

Top UX problems:
1. #446.
2. Long jobs that block the window.
3. Clip-launch mixing FL's model into Live's.
4. Context-menu-only features (stems, Convert to MIDI, Slice to New MIDI Track, Split at silence) that the palette and the
   Tools guide don't list.
5. One FL project that can't be saved.
6. Consistency debt.
7. Screen-reader and colour-blind support.
8. The "Simple" name for pros coming from linear DAWs.
9. No task-oriented help ("How do I…").
10. 119 of 210 error texts give no next step.

## 5. Overall

- **Better than FL:**
  - recording and comping;
  - metering;
  - mastering aids;
  - delivery;
  - project safety;
  - onboarding.
- **Equal to FL:**
  - beatmaking;
  - mixing;
  - sound design;
  - stem separation.
- **Behind the recording-centred DAWs** (Logic, Cubase, Studio One, Pro Tools):
  - comping depth;
  - audio alignment;
  - stretch quality;
  - controller integration;
  - accessibility;
  - stem quality.

Top professional gaps, in order:
1. #446.
2. Stem quality and job model.
3. Stretch fidelity.
4. Proof of third-party plugin behaviour on Windows.
5. Comping depth.
6. Cue mixes.
7. Per-track automation mode.
8. Mastering meters and reference A/B.
9. Audio alignment.
10. Controller integration.

The 0.1.35 batch should be:
- the #446 fix and gate;
- the save fix;
- the stem job model (background, region, rest stem, checks, FL defaults);
- key-map actions and Tools guide rows for the context-menu features;
- momentary loudness and LRA on the Master;
- per-plugin latency and CPU badges;
- tooltip keys from the key map;
- export metadata tags.

Since then: several stem models to choose from, and automation modes per track. Cue mixes and MIDI take lanes are not planned for a named version yet.
