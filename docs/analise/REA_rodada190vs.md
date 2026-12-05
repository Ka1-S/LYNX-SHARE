# REA round 190vs: Live's last checks, and first gap hunts of LMMS, Bitwig Studio and GarageBand

Round 190vs (2026-12-05) follows round 190vp (FL Studio, Live, BandLab, FL Studio Mobile). It finishes 190vp's four
open Ableton Live checks while the Live trial still ran, then runs the first gap hunt of three more DAWs: LMMS,
Bitwig Studio and GarageBand. The question each time is what LYNX lacks, what it does differently, and the small
details.

**Method (clean-room):**
- **Live 12.4.16 Trial and Bitwig Studio 6.1.10 (demo mode, no account):** used as black boxes, through their UI only.
- **LMMS 1.3.0-alpha.2:** the official Linux AppImage was run on a private X server. LMMS is GPL-2: its public sources
  (tag v1.3.0-alpha.2) were read only to learn what a control does. No code was copied or translated.
- **GarageBand:** studied from Apple's public user guides (Mac 10.4, iPhone / iPad 2.3) and release notes; there is no
  Mac on this team.
- No audio was recorded in any DAW. Nothing here is copied artwork, text or data.

LYNX status refers to `wip/rollup034` (4e89d7fe3d); paths are relative to `src/`. Sizes: S / M / L.

## 1. Ableton Live: the last four checks

### 1.1 Separate Stems to New Audio Tracks (Session audio clip menu)
- **A dialog comes first:**
  - four stem rows, each with a check and its own colour: Vocals (pink), Drums (yellow), Bass (cyan), Others (green);
  - a **Merge to Single Track** box;
  - a **High Speed / High Quality** switch (High Speed by default);
  - the note "This action will stop audio";
  - Separate and Cancel.
- **The result is a group track** named "<clip> Stems". It is inserted right of the source track and holds four
  audio tracks named "<Stem> <clip>" ("Vocals drums" …), coloured like the dialog's rows.
- **Clips:** each stem track gets one clip in the source clip's scene, named like its track.
- **The source clip is deactivated**, not deleted.
- **Routing:**
  - each stem track: input Ext. In 1/2, Monitor Auto, output = the group;
  - the group: output Main.
- **Files:** `Samples/Processed/Stems/<clip> [<UTC date time>] (<Stem>).wav`.
  - 32-bit float, at the set's sample rate (a 48 kHz source gave 44.1 kHz stems).
  - Only the clip's used region is rendered (4 s of a 34 s file).
  - The files stay on disk even if the set is not saved.
- **Undo:** the whole action is one step, "Undo Separate Stems to New Audio Tracks".
- **LYNX:** stems exist for Playlist audio clips, in FL's form (`ui/PlaylistComponent.cpp:13938`, `ui/StemExtract.h`).
  The Clip-launch grid's clip menu has none. Planned: the same separation job behind the grid clip menu, with Live's
  result shape (M).

### 1.2 Does the scale follow the playing clip?
- No. The Control Bar's Scale Mode controls show the scale of the clip that is **selected** (shown in Clip View).
- It looks as if they follow playback only because "Select on Launch" (on by default) selects every launched clip:
  - with it on, launching C Major → A Minor → G Dorian clips moves the bar the same way;
  - with it off, the bar stays on the selected clip while others are launched;
  - clicking a non-playing clip switches the bar at once.
- An audio clip, which has no scale mode, dims the controls.
- **LYNX:** per-clip scales are imported (`core/AlsImport.cpp:2845`) and editable in the Detail View, but the bar
  shows one project key. Planned for Clip-launch: the bar shows and edits the selected slot's own scale (S-M).

### 1.3 Delay: the LFO time modes (Live 12.4)
- **Mode chooser, in order:** Rate, Time, Synced, Triplet, Dotted, 16th.
- **Rate control per mode:**
  - Rate: in Hz, default 0.50 Hz.
  - Time: in seconds, default 1.00 s.
  - Synced, Triplet and Dotted share one 22-step list, default 2:
    8, 6, 4, 3, 2, 1.5, 1, 3/4, 1/2, 3/8, 1/3, 5/16, 1/4, 3/16, 1/6, 1/8, 1/12, 1/16, 1/24, 1/32, 1/48, 1/64.
  - 16th: 1/16 to 64/16, default 16/16.
- **Waves:** Sine, Triangle (default), Ramp Up, Ramp Down, Square, S & H, Wander.
- **Other controls:** Morph, and Delay / Filter depths.
- **LYNX:** the .als Delay translator reads only `Modulation_Frequency` (`core/AlsDevicesLot2.cpp:391`). Planned: read
  the mode and the matching value (S).

### 1.4 Freeze on a group track
- **Not offered.** A group's title menu has no Freeze. With a group selected, Edit › Freeze Track is greyed and
  **Bounce Group in Place** is offered instead.
- **Small commands seen on the way:**
  - group menu: "Assign Track Color to Grouped Tracks and Clips";
  - track menu: "Assign Track Color to Clips" and "Save as Default Audio Track".
- **LYNX:** Freeze per track (`ui/ClipGridComponent.cpp:3114`). No change to Freeze; the colour commands are small
  Clip-launch items.

## 2. LMMS 1.3.0-alpha.2

LYNX imports LMMS projects since round 190tx (`core/LmmsImport.cpp`). Most of LMMS's editors have an FL counterpart
LYNX already has:
- Song Editor ↔ Playlist;
- Pattern (Beat/Bassline) editor ↔ Channel rack steps;
- Piano roll tools ↔ Glue, Knife, Strum, Fill, Cut overlaps, Min / Max length as last, Reverse, quantize positions /
  lengths;
- ghost notes, step recording, Export Tracks, Save as New Version, Tap Tempo, project notes;
- LMMS's per-effect "decay" auto-quit ↔ LYNX's smart disable from each effect's declared tail.

What LMMS has that LYNX lacks:

| id | gap | LYNX | size | plan |
|---|---|---|---|---|
| LM-1 | Arpeggiator: Skip rate and Miss rate (per-step chance to skip, or to jump to a random note), Cycle steps, Note repeats, and modes Free / Sort / Sync | direction, range, step, gate, repeat, chord, slide (`core/Song.h:618`) | S-M | 0.1.35 (defaults keep FL's behaviour) |
| LM-2 | Chord stacking: every played note becomes a chosen chord over 1-9 octaves | octave stacking only | S-M | 0.1.35 |
| LM-3 | Controllers (LFO, Peak, MIDI) linked to any knob by "Connect to controller…", with a mapping expression | LYNX has LFO / follower modulators; the importer drops LMMS controllers | S-M | 0.1.35 import |
| LM-4 | Per-note detuning curves (pitch-bend tool) | per-note pitch curves exist; import drops them | S | 0.1.35 import |
| LM-5 | Native effects (ReverbSC, Delay, Compressor, Equalizer, Bitcrush, Flanger, Waveshaper, Dual Filter, Multitap Echo, Dynamics Processor, Crossover EQ, Stereo Enhancer, LOMM…) | only Amplifier, Stereo Matrix and one limiter mapped | M | 0.1.35 import mapping + render compare |
| LM-6 | Instruments with a LYNX counterpart: LB302 → Transistor Bass, SlicerT → slicer; ZynAddSubFX (the second most used instrument in LMMS's demos) → the external ZynAddSubFX plugin when installed | empty Sampler + report | M | 0.1.35 |
| LM-7 | Chip / retro instruments: SID, FreeBoy, Nescaline, sfxr, OpulenZ, BitInvader | none | M-L | later |
| LM-8 | Microtuner: Scala scales (.scl) and keymaps (.kbm) per instrument, with an editor | none | L | later, together with Live's tuning systems |
| LM-9 | Pattern steps drawn brighter or dimmer by their volume | on / off steps | S | 0.1.35 (visual only) |
| LM-10 | One automation clip driving several targets | one target per clip (import splits) | M | later |
| LM-11 | Proportional snap: a moved clip keeps its offset from the grid | absolute snap | S | later |
| LM-12 | Piano-roll keyboard menu: mark a semitone, its octaves, the current scale or chord; select all notes on a key | scale highlight only | S | 0.1.35 |
| LM-13 | Knife along a drawn (diagonal) line; Shift drops the short ends | vertical knife | S | later |
| LM-14 | Notes shown behind the Automation editor's curve | not shown | S | later |
| LM-15 | Empty editors explain themselves ("double-click … to open it here", with a picture) | empty | S | 0.1.35 (visual only) |

## 3. Bitwig Studio 6.1.10

**Documentation half.** The user guide (5.3) and the 5.1 / 5.2 / 6.0 / 6.1 release notes were read.

**Already equal in LYNX:**
- the launcher beside the arranger;
- layer / selector / drum containers (Live racks, FL Layer);
- five plugin hosting modes with per-plugin overrides;
- clip aliases (FL's shared patterns);
- master recording (FL 2026's audio logger);
- the modulation assign gesture with depth rings;
- recurrence (LYNX goes to 16 passes, Bitwig to 8).

**Missing or partial in LYNX:**
- **Modulation:**
  - per-voice (polyphonic) modulation (L);
  - per-route transfer curves, and scaling one route by another modulator (M);
  - a view of what modulates each parameter (S-M);
  - more modulator kinds: drawable segments, Math / Mix, XY and vector pads (M);
  - note expressions as a modulation source (LYNX already stores two free per-note values that nothing routes yet) (S).
- **Operators:**
  - Repeats with a count / rate, a curve and "slice at repeats" (S);
  - conditions on the previous note (S);
  - Fill as an automatable transport button (S);
  - a per-clip random seed with Expand (S-M);
  - Spread on automation points (M);
  - per-note gain (S-M).
- **Launcher:**
  - a play count and Next Action countdown arc per track (S);
  - round-robin, and returns to the arrangement or to the last clip (S).
- **Patching and devices:**
  - Patcher: a node dropped on a cable is inserted into it, and deleting a node reconnects its neighbours (S-M);
  - mid-side, left / right and band-split rack presets (S);
  - note effects Latch, Note Delay, Humanize and Key Filter (S each).
- **Not planned:** a Grid-style module environment. LYNX grows its Patcher instead.

**Hands-on half** (Linux demo, run in demo mode, no account):

**Neutral grey ladder.** Bitwig's default theme has no hue in its greys. Each step down in brightness marks a deeper
area:

| area | colour |
|---|---|
| title bar and toolbar | #494949 |
| panels (Inspector, ruler, status bar) | #323232 |
| arranger and launcher content | #1a1a1a |
| recessed wells (Browser list, device panel) | #0f0f0f |
| selected track header | #5a5a5a |

- Track colours are a 15 px stripe at the header's left edge.
- The steps are about 1.3-2× in luminance. LYNX's background ladder steps by 1.07-1.11×, which is why its areas run
  together. This is the visual issue #422 raises.

**Contrast settings.** Settings › User Interface has:
- Midtones, Black level, Timeline Background, Beat Grid Color (black / white) and Beat Grid Lines;
- Meter mode Peak/RMS or K-20;
- Waveform display Linear or Perceptual (Perceptual is the default);
- Playhead follow Scroll by pages or Continuous (Continuous is the default);
- clip header sizes;
- display profiles.

**Modulators.** There are 43, in 8 categories: Audio-driven, Envelope, Interface, LFO, Modifier, Note-driven, Sequence
and Voice Stacking. To assign one:
1. Its routing arrow turns every modulatable knob grey-blue.
2. Dragging on a knob sets the depth.
3. The target knob gets a cyan ring, and the source arrow turns yellow.

**Other observations:**
- **Device inspector:** voices, Retrigger (Never / Note on / Always), Note priority (Last / High / Low), Steal same key
  and the steal fade time, plus the instrument's own modulation sources (AEG, FEG, velocity, release velocity,
  timbre, pressure, vibrato, pitch), each assignable. A track takes the name of the instrument dropped on it.
- **Behaviour defaults:**
  - fades of 10 ms are created on audio clip edits;
  - a new track's volume is −10 dB;
  - Note Chase and Exclusive Solo are off;
  - audio import syncs to the project and detects tempo changes.
- **Hint bar:** gesture hints per hovered object, as keyword-action pairs ("CLICK Select", "DRAG …", "CTRL+CLICK …").
- **Dashboard:** a Quick Start with four template projects (keys, synths, drums, performance set) and downloadable
  demo songs.

**For LYNX's theme pass (issue #422).** These suggestions apply to all layouts as visual extras, ON by default with a
"Flat areas" switch:
- **Area tones** for the toolbar, mixer, Browser and empty editor space, derived from the palette so user themes keep
  the relations.
- **The toolbar** gets a "baked-in" tone with a 1 px highlight.
- **The mixer** stands apart with its own background, gradient strips and a top edge.
- **The Browser** gets a cool reading tint (not brighter).
- **Empty space** past the song is darker than the canvas.
- **Theme editor:** per-area swatches and a Separation slider; also Bitwig-like Midtones / Black level / Timeline
  background sliders.
- **Optional:** plugin window frames coloured by kind, and tinted group children.
- **A test** keeps every text-on-area pair at 4.5:1 or more and neighbouring areas at least 1.08:1 apart.

## 4. GarageBand (Mac 10.4, iPhone / iPad 2.3), from the public guides

Corrections to common assumptions:
- GarageBand for **Mac** has no Live Loops, Remix FX, Sampler / Quick Sampler or Session Players. These are iOS-only
  or Logic Pro features.
- "Show Advanced Tools" and Track Stacks are Logic Pro features.

What GarageBand offers that LYNX's Simple layout lacks:
- **Drummer track:** genre styles, a complexity × loudness pad, kit-piece toggles with pattern-variation sliders,
  half / double time, fills and swing with locks, one region per song section, presets, and "follow a track" for
  kick and snare. LYNX's Loop Starter writes a beat once and has no performance model. L; an Apple patent search comes
  first.
- **Remix FX:** two XY pads (Filter, Repeater, Wobble, Orbit, Delay, Reverb), Reverse / Tape Stop / Scratch buttons,
  Gater and Downsampler sliders, and FX Lock. It is recorded as an editable FX region. LYNX has the engines (tape stop,
  Gross Beat, gate, filter, bit-crush) but no performance surface. M; to be recorded as automation.
- **Chord strips with Autoplay:** comping patterns, with a chord / bass split and multi-finger variations. M.
- **Sampler (iOS):** records from the mic into the instrument, detects the pitch, and has trim, shape, loop handles and
  a "my sounds" library. M.
- **Beat Sequencer:** per-row playback direction (forward / reverse / ping-pong / random), per-row loop range,
  randomize and dice. S-M.
- **Small helpers (S each):**
  - loop preview in the song's key;
  - key, Major / Minor and tap tempo in the new-project window;
  - one-slider pitch correction on a voice track, limited to the key;
  - a visual count-in;
  - Quick Help bubbles at the pointer;
  - switches (not only knobs) in Smart Controls;
  - Presence on the amp;
  - an automatic input level.
- **Already in LYNX:** Smart Controls, master echo / reverb sends, fade out, tuner, count-in, sections, take lanes with
  comping, key-following loops, the scale keyboard, and the Clip-launch grid (in another layout).

## 5. What goes where
- **0.1.35:** the Live items (grid Separate Stems, scale display, Delay LFO import, group colour commands); LMMS import
  and arpeggiator items; Bitwig quick wins (Repeats, conditions, Fill button, play count, follow actions, note
  expression source, #422 theme pass); GarageBand quick wins (loop preview in key, key + tap tempo for new projects,
  voice pitch correction, visual count-in, Quick Help bubbles, Smart Controls switches, amp Presence).
- **Later:** per-voice modulation, Scala tuning, a chip-tune instrument, a downloadable sound library, a score view,
  and a Live Loops-style view in Simple.
