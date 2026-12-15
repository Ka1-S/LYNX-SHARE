---
title: Coming from Ableton Live
summary: The optional Clip-launch layout, first steps for Live and Bitwig users, opening and exporting .als sets, and warp modes.
status: full
---
![The Clip-launch layout: a clip grid with scenes beside the Playlist](/assets/img/cliplaunch.webp)

LYNX SHARE starts in the Pattern layout: a Channel rack, patterns and a Playlist. The Clip-launch layout is optional and adds a clip grid with scenes beside the Playlist. LYNX SHARE reads and writes `.als` sets. It is not affiliated with Ableton.

This page is for Bitwig Studio users too: the clip grid works the same way, and Bitwig's DAWproject files (`.dawproject`) open with `File › Open...` and are written by `File › Export › DAWproject (.dawproject)...`.

## Your first steps

1. **Pick the layout.** The first time LYNX SHARE starts, a welcome card asks where you are coming from. Click `Ableton Live or Bitwig`: the Clip-launch layout opens. Later, `View › Layout style › Clip-launch layout` switches to it at any time.
2. **Fill a slot.** Drag a sample or a pattern from the Browser into a slot, or right-click an empty slot and choose `Put a pattern here`.
3. **Launch.** Click the triangle at the left of a clip, or the triangle of a scene in the `Scenes` column to launch the whole row. Or open one of your `.als` sets (below).

What is different from Live:

- The Playlist is the arrangement, and its tracks are the columns of the grid. A track that launched a clip stays on the grid until you press `Back to Playlist`.
- The keys follow FL Studio outside the grid. `Ctrl+Z` undoes one step, and pressed again redoes it.
- Only some of Live's own devices are converted (see Good to know). Third-party plugins come over with their state.
- The Pattern layout, FL Studio's way of working with a Channel rack and patterns, works on the same project.

## Open a Live set

1. Choose `File › Open...` (`Ctrl+O`) and pick the `.als`. Sets saved by Live 11 and Live 12 are read.
2. Choose `View › Layout style › Clip-launch layout` to work with the clip grid, where the set's Session clips and scenes go.
3. Use the `Grid / Both / Song` switch in the Playlist's title bar to show the grid, the Playlist, or both.
4. Choose `File › Save`. It asks where to write a `.lynx` file. The `.als` is not changed.

`View › Layout style › Pattern layout (default)` goes back. The same choice is in `Options › General settings...`. Patterns and the Channel rack stay available in both layouts.

## What maps to what

| In Live | In LYNX SHARE |
|---|---|
| Session view | The clip grid of the Clip-launch layout |
| Arrangement view | The Playlist |
| Tracks | Playlist tracks, which are the columns of the clip grid |
| Scenes | Scenes, the rows of the clip grid. A scene can set the tempo when launched |
| Launch quantization | `Global`, `None`, 8 bars down to 1 bar, or a note value from 1/2 to 1/32, per clip if you want |
| Launch modes | `Trigger`, `Gate`, `Toggle` and `Repeat` |
| Follow actions | Action A and Action B with a chance for each |
| Clip stop buttons | An empty slot can have a stop button |
| Back to Arrangement | `Back to Playlist` |
| Warp modes | `Beats`, `Tones`, `Texture`, `Re-Pitch`, `Complex` and `Complex Pro` in the Clip-launch layout's clip view; see [Stretch and warp modes](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler and drum racks | LYNX SHARE samplers |
| `.als` set | `.lynx` project file |

## The clip grid

A slot holds a pattern clip or an audio clip.

- A track plays one clip at a time. A launched clip replaces the one playing.
- A launch waits for the next step of the launch quantization.
- `Legato` starts the new clip at the position the replaced clip had reached. `Loop` is per clip.
- Scenes can be inserted, deleted and renamed.
- A track that launched a clip stays silent in the Playlist until you press `Back to Playlist`. An option gives tracks back when the transport stops.

Follow actions run after a number of bars or passes of the clip. The actions are `No action`, `Stop`, `Play again`, `Previous`, `Next`, `First`, `Last`, `Any` and `Other`. A switch turns follow actions on or off for the whole grid.

Select several clips and choose `Create Follow Action Chain` in their menu (`Ctrl+Shift+Enter`), as in Live: each clip plays once and goes on to the next one, and the last one jumps back to the first. Audio dropped into the grid or the Playlist of the Clip-launch layout is warped to the project's tempo (`Audio dropped in the Clip-launch layout follows the tempo` in the LYNX extras).

## What is imported from a .als

- MIDI, audio, group and return tracks, tempo, time signature, locators, the loop, mixer settings (volume, pan, mute, solo, sends) and their automation.
- VST2 and VST3 plugins with their state, if the same plugin is installed. See [Third-party plugins](/wiki/plugins/).
- Session clips and scenes, into the clip grid, with their launch mode, quantization, legato, loop, follow actions and stop buttons. To place them on the Playlist instead, one section per scene, change `Session clips of Live sets` in `Options › General settings...`.
- MIDI clip envelopes (Live's clip automation), as event lanes of the clip's pattern. Envelopes of devices that are not converted are listed in the report.
- The notes outside a clip's borders. A clip that plays once keeps them, so they come back when you move its borders and when the set is exported again.
- Warp markers.

## Export a .als

1. Choose `File › Export › Ableton Live set (.als)...`.
2. Under `Save for`, pick `Live 12` or `Live 11 (also opens in Live 12)`.
3. Under `Samples`, copy them into the set's project folder or refer to them where they are.
4. Choose a folder. The set is saved as `<name> Project/<name>.als`.

| Written | Not written |
|---|---|
| A MIDI track per channel, with its notes as MIDI clips | LYNX SHARE's own instruments and effects, except Helix, which becomes Wavetable. Their tracks and notes are kept |
| Audio tracks with stretch, transpose, gain, fades and warp mode | Automation of effect parameters |
| Groups, returns and sends | Insert-to-insert routes |
| VST2 and VST3 plugins with their state | |
| Markers, and volume, pan and tempo automation | |
| MIDI clip envelopes of the track's volume, pan and sends | |
| The clip grid as Session clips and scenes, racks and Drum Racks | |

A report after the export lists what was left out.

## Live's devices and what they become

When you open a `.als` set, each Live device is looked up in this table. The device's settings and automation come across where the table says so; the import report lists anything that was left out.

| Live device | Becomes in LYNX SHARE |
|---|---|
| Simpler, Sampler | A Sampler channel, with its zones, envelopes, filter and loop |
| Drum Rack, Instrument Rack, Audio Effect Rack | The Drum Rack, Instrument Rack and Audio Effect Rack, with chains and macros |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | The built-in Synth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 bands) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform in Pitch mode |
| Reverb | Atrium |
| Hybrid Reverb | An Audio Effect Rack built from Atrium (Halo for Shimmer), Fruity Convolver, Facet EQ and Utility |
| Compressor | Crest Compressor (Sentry Gate in Expand mode) |
| Glue Compressor | Crest Compressor, Bus style |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel, approximated |
| Cabinet | Facet EQ, approximated |
| Pedal, Dynamic Tube | Ember Saturator, approximated |
| Drum Buss | Anvil Bus |
| Roar | An Audio Effect Rack built from Ember Saturator or Lo-fi, Filter, Facet EQ, Crest Compressor and Utility |
| Auto Filter, Auto Filter Legacy | Filter, with a Peak Controller for its LFO or envelope follower |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan, approximated |
| Auto Pan Legacy | Auto-pan, when it is used as a panner |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger or Orbit (Doubler), by its mode |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | An empty Edison, or a muted Utility |
| Arpeggiator | The channel's arpeggiator |
| Chord, Pitch, Velocity, Note Length | Written into the clips' notes |
| MIDI Effect Rack | Its devices as on the track, or written into the notes |
| VST, VST3 and AU plugins | The same plugin, with its saved state |

These Live devices have no match yet. They are dropped, and the import report lists them: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, the legacy Phaser, Flanger and Frequency Shifter, the Scale, Random and CC Control MIDI effects, and Max for Live devices. An instrument that is dropped leaves its track with the built-in Synth, so the notes still play.

## Good to know

- Many of Live's own devices come in as LYNX SHARE's own, with their settings and automation: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable and Meld, and, approximated, Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo and Phaser-Flanger. The others are dropped and listed in the import report.
- Instrument and Audio Effect Racks come in with their chains, zones and macros, and a Drum Rack becomes LYNX SHARE's Drum Rack. Live's Arpeggiator becomes the channel's arpeggiator. Pitch, Velocity, Chord, Note Length and MIDI Effect Racks are written into the notes.
- The import report lists what was left out.
- In the Device View a rack shows its chains' devices inline, and Macro Map mode (the rack's `Map` buttons) gives a device parameter to a macro, as in Live.
- The Session mixer has Live's Solo / Cue switch, with a `Cue Out` for your headphones and a `Cue Volume`.
- Live trims audio clips that overlap in an exported set.
- Warp markers from a Live set are kept on import and written back on export.

## Related

- [Playlist](/wiki/playlist/)
- [Layouts](/wiki/layouts/)
- [Importing projects](/wiki/importing-projects/)
- [File formats](/wiki/file-formats/)
- [Two workflows in one program](/why/#workflows)
- [Learn: tutorials](/learn/)
