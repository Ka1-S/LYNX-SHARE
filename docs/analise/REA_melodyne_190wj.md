# REA round 190wj — Melodyne 5 reference set, NewTone scores and the ARA hosting matrix (2026-12-07)

Last Melodyne round before the trial ends (~12-17). Melodyne is studied **black-box only** (owner decision): renders,
behaviour and UI captures through its public interface, nothing disassembled. FL 2026 hosts no ARA (round 190kx), so the
ARA parity target is the ARA 2 behaviour of the hosts that do (Studio One, Cubase, Logic), checked with Melodyne inside
LYNX. Builds: LYNX origin/main `5f001d3fbc` (0.1.34 content; `newtonelab` built from it, the 0.1.34 RC `LYNX.exe` for
ARA), Melodyne 5 studio 5.4.2 (standalone and VST3 / ARA 2).

Reference set: `E:\lynx-work\refcap-melodyne035\` (README with the method, `INDEX.tsv`; inputs, ideal renders and truths,
Melodyne exports as FLAC / MIDI, LYNX scores, UI shots). Audit cards: `audit035/cards/D/D-pitchcorrection.md`
(maps to B-Newtone) and `audit035/cards/D/D-ara.md`.

## 1. What was captured
| set | material | Melodyne captures |
|---|---|---|
| synthetic phrases (truth known to the cent) | f-phrase (sung vowels, 7 notes), b-bass (8), l-lead (7), 48 kHz | unedited, MIDI, Correct Pitch Center 25/50/75/100, Drift 25/50/75/100, both 100; Pitch Modulation 0/50/150/200, Pitch Drift 0/50/150, Formant ±1/±3/±6 st, Pitch +3 st (typed "+3" on all notes); f-phrase also Sibilant Balance ±50/±100, Amplitude ±6 dB, Attack 50/100, Quantize Time Auto 51/100 % |
| bass-fingered (TinySoundFont, 16 notes, 100 BPM E minor) | 44.1 kHz | unedited, MIDI, Correct Pitch Center 25/50/75/100, Drift 100, both 100 |
| piano chords (TinySoundFont, 80 notes, C Am F G ×2, 90 BPM) | polyphonic, detection only | unedited, MIDI, detection shot |
| vocadito (real singing, CC BY 4.0) | takes 1–10 | MIDI (note detection) |
| UI | standalone menus, macros, inspector tabs, export dialog lists, detection views | 190ui's 44 frames + this round's (see `ui/`) |

Every edit is one control moved from the defaults, applied to all notes, exported at the source's rate (format and rate
read back from the dialog before each export), then undone and checked against the baseline view (difference ≤ 0.05).

## 2. Findings about Melodyne (behaviour)
- **Correct Pitch law is offset-weighted, not linear.** Bass-fingered, median share of each note's offset kept: Melodyne
  Center 25 / 50 / 75 / 100 % → 1.00 / 0.79 / 0.40 / −0.02; LYNX Centre → 0.77 / 0.51 / 0.26 / 0.02. Melodyne leaves
  small offsets untouched below 50 %.
- **MIDI export splits the tempo map.** `<name>.mid` holds the notes with only the first tempo; the full map is a second
  file (`.tempo.mid` here). Read alone, the piano's notes drift off the truth (onset F1 0.039); with the tempo file merged
  F1 is 0.776. A LYNX importer of Melodyne MIDI should accept both files.
- **MIDI export can drop notes** the editor shows: bass-fingered's first three notes (0.3 / 0.6 / 0.9 s) are missing, and
  the time signature is written as 5/8 although the editor shows 3/4.
- **Typed relative values**: the Note inspector's Pitch field accepts "+3" and moves every selected note by three
  semitones in one step.
- **Note assignment**: on f-phrase Melodyne assigns two notes a semitone low (190li), so Correct Pitch pulls them the
  wrong way (pitch error vs the ideal 35 c at 100 %). Detection quality decides edit quality.
- **Sibilant Balance is a linear crossfade.** f-phrase, energy above 4 kHz inside the truth's consonant spans and the
  level of the note bodies, against the unedited export: −50 % → sibilants −6.1 dB, vowels 0.0 dB; −100 % → sibilants
  −27 dB (gone), vowels 0.0; +50 % → sibilants +0.1 dB, vowels −6.0 dB; +100 % → vowels silent. So gain = 1 − |v| / 100
  on one side, the other side untouched: "more sibilant" means "less vowel", never a boost.
- **Amplitude** ±6 dB moves the whole note, consonants included, by exactly ±6.0 dB.
- **Attack Speed** shortens the consonant before the vowel: 50 % → consonant energy −9 dB, 100 % → −27.6 dB, note rise
  47 → 30 ms (10–90 %), vowel level unchanged.
- Polyphonic piano: key C major, 90.01 BPM (truth 90), chord track C Am F G ×2 right; note F1 0.776 exact, 0.842
  ignoring octave.

## 3. NewTone scores (pitch error in cents, onset F1, formant preservation, artefacts)
### 3.1 Edit quality, synthetic phrases (69 cases per column; lower is better)
Engines: `e0` = FL's Newtone engine as REA-ported (the FL reference), `e1` = LYNX's natural engine; `f1` = Separate close
notes on.

| metric | e0 f0 (FL) | e0 f1 | e1 f0 | e1 f1 | Melodyne |
|---|---:|---:|---:|---:|---:|
| pitch error, note bodies (c, vs the ideal) | 4.01 | 4.30 | 3.14 | **1.23** | 4.44 |
| gross pitch errors (%) | 1.31 | 1.48 | 1.66 | **0.21** | 2.08 |
| formant envelope (dB vs the ideal) | 1.11 | 1.11 | 1.15 | 1.13 | 1.24 |
| HNR change (\|dB\|, artefacts) | 1.90 | 2.00 | **0.56** | **0.56** | **0.56** |
| level change (\|dB\|) | 0.36 | 0.36 | **0.09** | **0.09** | 0.28 |
| formant shifts ±1/±3/±6 st (dB vs ideal, 18 cases) | 2.14 | 2.15 | 2.20 | 2.20 | 2.45 |

The ideals follow LYNX's linear laws, so on Center and Modulation the pitch column also measures Melodyne's different
law (§2), not a defect. The law-free columns (HNR, formant, level) put the natural engine level with Melodyne on
synthetic voices and well ahead of FL's engine. On real singing 190ui measured the opposite for timbre: a NewTone pitch
edit changes the spectral envelope by 0.45–0.74 dB where Melodyne changes it by 0.12–0.29 dB (0.1.33 tree).

### 3.2 Detection (onset F1 ±50 ms; onset + pitch F1 ±50 c)
| set | NewTone (close notes off / on) | Melodyne MIDI |
|---|---:|---:|
| vocadito 1–10 (same takes), onset | 0.791 / 0.788 | 0.722 (precision 0.83, recall 0.60) |
| vocadito 1–10, onset + pitch | 0.710 / 0.710 | 0.516 |
| vocadito 1–40, onset | 0.788 / 0.768 | — |
| vocadito 1–40, onset + pitch | 0.697 / 0.674 | — |
| f-phrase | 0.923 / 1.000 | 0.571 |
| b-bass | 1.000 / 1.000 | 0.714 |
| l-lead | 0.923 / 0.933 | 1.000 |
| bass-fingered | 1.000 / 1.000 | 0.897 |

## 4. ARA 2 hosting: behaviour matrix (LYNX 0.1.34 RC with Melodyne 5.4.2)
Method: the project from round 190ui (vocadito 10 on one audio-clip channel, edited in Melodyne's ARA window with
Correct Pitch 100 / 100) is copied with one timeline change each (`aravariants.py`) and rendered with
`LYNX --aratest Melodyne.vst3 <wav> <out> <variant.lynx>` (`project.wav`); each run also repeats the built-in checks (plain
vs ARA, save / reopen, insert, tempo automation). Edit marker: the mean distance of the pitch track from the nearest
semitone (26.0 c unedited, 19.9 c corrected).

Marker: mean |cents off the nearest semitone| — source 26.0 c, Melodyne-edited base 19.9 c. "pitch vs base" = median / p90 |c| of the pitch track against the base render.

| timeline change after the Melodyne edit | expected (ARA host) | measured | edit | verdict |
|---|---|---|---|---|
| move+4beats | content +2.000 s, edit kept | start 4.31 s, lag +2.000 s, corr 1.0, level -0.0 dB, pitch vs base [0.0, 0.0] | kept | OK |
| trimstart2beats | starts at 3.0 s, rest unchanged, edit kept | start 3.0 s, lag -0.000 s, corr 0.4438, level -0.01 dB, pitch vs base [0.2, 2.4] | kept | OK (same pitch track and level; waveform phase differs: the plugin re-renders from the new region start) |
| trimend4beats | ends 2 s earlier, rest unchanged, edit kept | start 2.31 s, lag +0.000 s, corr 0.9992, level -0.01 dB, pitch vs base [0.0, 0.0] | kept | OK |
| slip2beats | source content 1.000 s earlier, edit stays on the source | start 2.0 s, lag -1.000 s, corr 0.4521, level -0.01 dB, pitch vs base [0.2, 2.2] | kept | OK (edit stays on the source audio; phase as above) |
| split | identical to the base, edit on both halves | start 2.31 s, lag +0.000 s, corr 0.9744, level -0.0 dB, pitch vs base [0.0, 0.2], halves 19.9 / 20.1 c | kept | OK |
| duplicate | second copy plays the same edit | start 2.31 s, lag +10.098 s, corr None, level None dB, pitch vs base None, copy 2 at 12.41 s: 19.6 c, corr 1.0 | kept | OK (copies share one edit) |
| gain-6dB | same edit, −6.02 dB | start 2.31 s, lag +0.000 s, corr 1.0, level 0.0 dB, pitch vs base [0.0, 0.0] | kept | **FAIL: clip gain ignored** on the ARA clip (0.0 dB) |
| fades1beat | 0.5 s fade in / out on the edited audio | start 2.31 s, lag +0.000 s, corr 1.0, level 0.0 dB, pitch vs base [0.0, 0.0], first 0.5 s +0.00 dB vs base | kept | **FAIL: clip fades ignored** on the ARA clip |
| muted | silence | **export never finished** (> 6 min, killed; every other variant rendered in ~2 s) | — | **FAIL: hang** |
| tempo90 | clip starts at bar 2 of 90 BPM (2.667 s), edit kept | start 2.97 s, lag +0.667 s, corr 1.0, level 0.0 dB, pitch vs base [0.0, 0.0] | kept | OK |
| save → reopen (`ara-session.lynx`) | the edit comes back | restored.wav vs ara.wav corr 1.0000, lag 0, 0.00 dB (every run) | — | OK |
| ARA on the mixer insert vs on the channel | same sound; bypass = plain clip | corr 1.0000 / 1.0000, 0.00 dB | — | OK |
| tempo automation 90 → 150 BPM | regions follow the tempo map | corr 0.9993 at lag 1 sample | — | OK |
| edit made through ARA vs the same macro in Melodyne standalone (190ui) | identical | pitch 0.0 c median, 1.6 c mean, 0.00 dB | — | OK |
| Ctrl+Z in LYNX after a Melodyne edit | host and plugin undo together (Studio One) | LYNX undoes its song only; "Stop editing" drops the edits without a prompt (code, `ui/AraMenu.cpp` / `engine/AraHost.cpp`; not exercised in the GUI this round) | — | gap |

What the code does and does not offer (origin/main, 22-item ARA 2 host checklist): **supported (10)** — document /
audio source / modification / region model, one region per clip on a per-channel modification (clips of one channel share
edits; Make unique gives a fresh one), clip transfer without a real-time pass, edits follow move / trim / slip / copy /
split, tempo map + bar signatures as musical context, archive in `araDocuments`, offline export with the live instance
(waits ≤ 180 s for analysis), several plugins, channel vs insert, bypass. **Partial (6)** — playback controller (no cycle),
editor selection only when the editor opens, time-stretch only if the plugin supports it, analysis polled without a
progress UI or `requestAnalysis`, latency, sample-rate change. **Missing (6)** — key signatures and chords to the plugin,
content readers back (notes, key, tempo, chords), undo integration, partial persistence / `deactivateForUndoHistory`,
property updates (name, colour, order), licence and processing-algorithm queries.

FL 2026 (26.1.7) hosts no ARA: no ARA strings in its binaries, Melodyne runs there only as a plain VST3 in transfer mode
(190kx). The parity target is therefore the ARA hosts (Studio One first), not FL.

## 5. Gaps (ranked)
| id | gap | size | impact |
|---|---|---|---|
| GAP-ARA-07 | export hangs when the project's only ARA clip is muted (measured) | S | 4 |
| GAP-ARA-04 | undo: Ctrl+Z reverts LYNX only; "Stop editing" drops the edits without a prompt | M–L | 4 |
| GAP-PC-01 | no sibilant detection or Sibilant Balance (Melodyne: a linear crossfade, §2) | M | 4 |
| GAP-PC-02 | real-voice timbre colouring 0.45–0.74 dB vs Melodyne 0.12–0.29 dB | L | 4 |
| GAP-ARA-06 / 05 | clip gain and fades ignored on ARA clips (measured); clip pitch / reverse and channel stretch / pitch / reverse not applied (code) | S–M | 3 |
| GAP-ARA-01 | no analysis progress or ARA state on the clip | S | 3 |
| GAP-ARA-02 / 03 | key and chords not sent; notes / key / tempo / chords not read back | S–M / M | 3 |
| GAP-PC-03 | no Snap to chord scale although LYNX has a Chord lane | M | 3 |
| GAP-PC-07 | polyphonic detection / editing (Melodyne piano F1 0.776, chords and key right); patents first | L | 3 |
| GAP-PC-08 | vocadito onset F1 0.788 (above Melodyne's 0.722 on the same takes; both miss ~20 % of onsets) | M | 2 |
| GAP-PC-04 / 05 / 06 | weighted Correct Pitch law option; Note Leveling; typed relative values on a selection | S each | 2 |

## 6. Owner decisions
None blocking. Recommended defaults, reversible, to confirm:
1. Fix GAP-ARA-07 (hang) and GAP-ARA-06 / 05 (gain and fades after the plugin) in the next bug batch; they are small and
   measured.
2. Sibilant Balance in NewTone as Melodyne's law (attenuate one side, never boost), since it is the measured behaviour
   users of both tools will expect; a LYNX-own law would be a choice, not parity.
3. Correct Pitch keeps LYNX's linear law as the default (FL Newtone's), with Melodyne's offset-weighted law as an option.

## 7. Re-measure
See the card recipes and `refcap-melodyne035/README.md`. All Melodyne-side numbers are frozen in the reference set (the
trial ends ~12-17); LYNX's side re-runs from the release tree with `newtonelab` and `LYNX --aratest`.
