# REA round 191k-A: FL Studio Mobile's 3x Osc inside FL, and where FL's /R render stops

Target: FL Studio 2026's command-line render (`FL64.exe /R`) of projects written for this round, compared sample by
sample with LYNX's `renderwav`; FL Studio Mobile's 3x Osc module data as round 190n described it. No code or tables
were copied; the laws are written here in our own words. Everything below is behind ChannelDef::engineRev 32 (older
projects render as before).

## FLM 3x Osc: velocity to pan [EXEC] [model]

Seven renders (one 3x Osc module in an FL Studio Mobile plugin, six notes of velocity 10 / 40 / 64 / 90 / 110 / 127, the
module's pan tracking amount at 0.2 / 0.6 / 0.7 / 0.8 / 0.9 / 1.0 and its centre at two values). Each note's R / L level
fits, to 0.003 of pan:

- pan offset = 4 · (amount − 0.5) · (w − 0.1 · (e^(2.2480268 · centre) − 1)), w = (min(velocity byte, 126) − 1) / 127;
- the pan is a constant-power law, cos / sin of (1 + pan) · π / 4.

LYNX's desktop tracking law (round 190fe) gave up to 26 dB of R / L error on these notes; the law above gives 0.004 dB.
The module's level is also linear in w (velocity 1 is silent); LYNX keeps its own velocity curve for the level (≤ 0.85 dB
apart at velocity 10).

## FLM 3x Osc: Free Run [EXEC]

Six renders (Free Run off / on for oscillator 1, all three, oscillator 2 alone; notes with gaps, two keys, overlapping
notes). With Free Run on, an oscillator does not restart its phase at a note: its phase is 2π · f · (t + 460) / fs at the
song's sample t, measured against the notes' start, the same for every note (one render of the six, oscillator 2 alone,
showed 690: one FLM tick of 230 samples more; not explained).
A second note on a key still sounding ends that key's voice: only one voice's level is heard, the old one fading out in
about 440 samples. LYNX stores the three flags in a new 3x Osc state version (15, four bytes more; written only when a
flag is on) and starts a Free Run oscillator at the phase it would have reached since the song began.

## FL's /R render stops one FL tick before the end [EXEC]

Four renders of a Fruity Limiter project (look-ahead 0, 1115, 2882, 3856 samples: the four files are identical, FL
compensates the delay) whose one note lasts to the song's end match LYNX's render of the same note one FL tick shorter
(PPQ 96: 229.7 samples at 120 BPM) to int16 rounding (largest difference 2.3e-5). FL's render releases the notes still
held one tick before the song's end. LYNX does the same for FL imports at revision 32 (the whole-song export only, one
loop, no markers). Transporter's own stop (220 samples of zeros, then a tail at about 0.35 ×) is not modelled.
