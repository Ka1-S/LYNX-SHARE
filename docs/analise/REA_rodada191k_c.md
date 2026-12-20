# REA round 191k-C: Pro-Q 4's per-band dynamics panel, Live's Velocity device, the 0.1.26 project format

Method markers: [STATIC] read from the shipped binary (strings, class layout), [EXEC] seen in the running program or
its saved files, [DATA] read from saved states / sets, [model] LYNX's own choice where the reference is not measured.
No vendor code, tables, presets or content were copied; the laws below are written in our own words.

## 1. Pro-Q 4: what a band's dynamics panel holds (191k-6, B-FacetEQ)

Targets: `FabFilter Pro-Q 4.dll` (the 190kw REA copy) and the saved states of refcap0124 / refcap030.

**The band's state** [DATA, refcap0124 parameter table]: 23 values per band. Besides shape, frequency, gain, Q, slope
and placement, the dynamics use: Dynamic Range (9), Dynamics on (10), Auto (11), Threshold (12), Attack (13, %),
Release (14, %), External Side Chain (15), Side Chain Filtering (16: Band / Free), Side Chain Low / High Frequency
(17 / 18, log2 Hz in the state, 10 Hz … 20 kHz; the host parameter law is 10 · 2000^v Hz), Side Chain Audition (19),
then Spectral (20) and Density (21).

**What the help text says** [STATIC, the DLL's help strings]:
- Auto mode ignores "any specific threshold, attack, release and side-chain filtering settings"; the ">>" button opens
  the panel with those controls, "<<" goes back to Auto.
- External Side Chain: the band's level detection listens to the (band-limited) external side-chain input instead of
  the plug-in's input.
- Side chain Low / High: the high- and low-pass frequencies of the detection signal; they apply only with "Free"
  filtering (with "Band" the band's own region filters it).
- Audition: while the button is held, you hear the signal the band's dynamics trigger on.
- The panel's artwork (side-chain filter handles, attack / release / side-chain / audition icons) confirms one panel per
  band, to the right of the band's gain / Q controls.

**Facet EQ before this round**: one attack and one release for every band, the detection always on the band's own
region of the input (or of the side chain when the EQ's detector is set to side chain), no audition.

**Built** (hidden parameters 150 … 190, `core/FacetEq.h`; 0 = the old behaviour, so older projects render bit for bit —
nativebench hashes at revisions 28 / 20 / 9 / 0 unchanged):
- each band's own attack / release (Pro-Q 4's % law as round 190js fitted it: 9.22 ms · 10^((a − 50) / 50) and
  268 ms · 10^((r − 50) / 50));
- External: the band triggers on the slot's side chain whatever the EQ's detector says;
- Free filtering: the detection signal is high-passed at Low and low-passed at High [model: 12 dB/oct Butterworth
  sections; Pro-Q 4's slope is not measured];
- Audition: the slot plays the band's detection signal (its band or Free filter; the side chain when it listens to it);
- the Pro-Q 4 translator fills them at slot revision 32; an Auto band keeps the default times and its band region (as
  the help says) but keeps its External switch;
- revision-1 automatic threshold: its follower reads the band's Low / High (state values 17 / 18) when set, as before
  10 Hz … 20 kHz.

- External Side Chain [STATIC, help]: the switch chooses between the "band limited and possibly M/S encoded" plug-in
  input and the "(unprocessed)" external side-chain input. Whether the external input is then band-limited with Band
  filtering is not stated; LYNX filters whichever signal the band detects on with its region (or its Free filter)
  [model].
- Attack / Release [STATIC, help]: the times are program dependent; the knobs deviate from the default (50 %) faster or
  slower — LYNX uses round 190js's fitted law around those defaults.

REA session (Ghidra on the 190kw DLL copy): string searches only; evidence bundle
`/mnt/e/lynx-work/follow035_191k/c/rea191kc-evidence` with three recorded unknowns.

Unknowns (recorded; the trial is over, no new captures): whether the external side chain is band-limited; the Free filter's slope; whether an External band with nothing
on the side-chain bus hears silence or its input [model: its input, so a translated band without a routed side chain
still works]; whether a spectral band's attack / release are per band [model: the first spectral band's].

## 2. Live 12's Velocity MIDI effect (191k-7, B-LiveMidiVelocity)

**Controls** [DATA, sets 190ug s8 and live190cw]: Drive and Compand −1 … 1, Random 0 … 64, Out Hi / Out Low 1 … 127,
Range 0 … 127, Lowest 0 … 127, Mode 0 / 1 / 2, Operation 0 / 1 / 2.

**Orders** [EXEC, live190cw item 13, Live's own device showing the three values]: Operation 0 Velocity, 1 Rel. Vel.,
2 Both; Mode Clip / Gate / Fixed.

**Random** [EXEC, the same capture: Random 30]: the transfer display shades a band of the same width above and below
the curve (about ±30 / 127 of the graph): the random offset is two-sided. Its distribution is [model: uniform].

**The straight line** [EXEC, round 190ug s8]: with Drive / Compand near 0 the output is
Out Low + (v − Lowest) / Range · (Out High − Out Low), clipped into the window (Gate drops notes outside it, Fixed plays
Out Hi); LYNX's import wrote this into the notes and Live's render matched within 0.08 dB.

**Drive / Compand** [STATIC, partial]: the device's classes were located in Live 12's executable through its run-time
type information (the device class and its MIDI processor class, with their virtual tables), but the curve function
itself was not identified within the round's time box, and Live cannot be run (trial over). LYNX's law [model]:
Drive bends the line as x^(2^(−2·Drive)); Compand bends it around the window's middle into an S (above 0) or its inverse
(below 0) with the same exponent law. Drive = Compand = 0 is the straight line bit for bit.

**Where LYNX plays it**: a channel's Velocity slot (`core/VelocityFx.h`), on every note the channel plays — song,
pattern, Piano roll preview, typing keyboard and MIDI input — with Random drawn from the channel's own stream, which
restarts when playback starts (a render plays the same notes each time).

## 3. The 0.1.26 project format (191h D6, G-lynxDowngrade)

From `git diff v0.1.26-alpha v0.1.27-alpha -- src/engine/ProjectFile.cpp` (LYNX's own history; inventory in
io2035_191h B): the FL Studio Mobile effects and Edison, Pocket SuperSaw, Drum Racks, one-knob goals, Gross Beat's MIDI
port, the Levels adjustment and its automation target, nine Sampler settings, clips that follow the key, the groove pool
and the clip grid's grooves / beat units / blank names / mixer view, automation points' FL curve modes, MIDI link
settings / note links / remote mappings, pattern clip takeover, and five song settings. The 0.1.26 step of "Save a copy
for an older LYNX" removes each, with one line per kind.
