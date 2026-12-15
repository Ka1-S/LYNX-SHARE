---
title: Stretch and warp modes
summary: Which stretch or warp mode to choose for drums, voices, chords and full mixes, and where each one is set.
status: full
---
To play a sample at another tempo without changing its pitch, LYNX SHARE stretches it. There are several ways to do that and each suits a different sound. The result is rendered in the background and kept in a cache, so the first play after a change can need a moment.

## Where to choose the mode

| Where | Which modes it lists |
|---|---|
| The Channel settings window, `Time stretching` section, the `Mode` box | `Resample`, `General`, `Drums / transients`, `Vocal / mono`, `Beats`, `Tones`, `Texture`, `Complex` |
| The clip view of an audio clip in the [Clip-launch layout](/wiki/layouts/), the warp mode box | `Beats`, `Tones`, `Texture`, `Re-Pitch`, `Complex`, `Complex Pro`, then below a line `General`, `Drums / transients`, `Vocal / mono` |
| `Tools › Macros › Switch all audio clip channels to` and `Switch selected audio clip channels to` | `Resample`, `General`, `Drums / transients`, `Vocal / mono`, `Beats`, `Tones`, `Texture`, `Complex` for all or for the selected audio clips |

In the Clip-launch layout the `Warp` button turns the tempo following on or off. When it is off the sample plays at its own speed. A mode change there affects only that clip: if other clips play the same audio, it gets its own copy.

## The modes

| Mode | Best for | Notes |
|---|---|---|
| `Resample` (`Re-Pitch` in the clip view) | Sounds where a pitch change is fine, such as a tape-style slow-down, risers or sound effects | Speed and pitch change together. No stretch artefacts and the lightest on the CPU |
| `General` | Full mixes, chords, pads, anything with many sounds at once | The all-round FL mode. Imported FL songs with a keep-pitch sample usually play in it |
| `Drums / transients` | Drum loops and percussive sounds, plucks | Keeps attacks sharp. Use it instead of `General` when you speed a drum loop up a lot |
| `Vocal / mono` | One voice or one instrument, such as a sung line or a bass | Smooth for single sounds. Not for full mixes |
| `Beats` | Rhythmic loops with clear hits | Cuts the audio into pieces and moves the pieces. Settings: `Preserve` (where to cut: at the transients or on a grid from 1 bar to 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` for what fills the gap when slowing down, and `Transient Envelope` (a fade over each piece) |
| `Tones` | Single melodic lines, bass, solo instruments | Tuned to pitched sound. Setting: `Grain Size` |
| `Texture` | Pads, ambience, noisy or complex sounds, creative effects | A granular stretch. Settings: `Grain Size` and `Flux` (how much the grains' timing varies at random) |
| `Complex` | Full songs and mixed material | The general mode for whole mixes. It can soften drum hits at large stretches |
| `Complex Pro` | Whole songs when you also transpose them | Adds `Formants` (how much of the voice character is kept when transposed) and `Envelope`. In the clip view only |

## Tips

- Start with the mode that matches the sound. If the result smears, try the next one in the table.
- A small tempo change (about 10 percent either way) works in nearly every mode. Large stretches show the differences.
- For a drum loop sped up to twice the speed, `Drums / transients` or `Beats` holds up better than `General`.
- `Re-Pitch` has no transposition of its own, because its pitch follows its speed.
- `Texture` and `Complex Pro` have a `Classic` and a `Measured` setting for older and newer behaviour. A project saved before 0.1.30 keeps `Classic`. New work uses `Measured`.

## When the tempo is half or double

A tempo detector can hear a loop at half or double its real speed: a 140 BPM beat read as 70 BPM, or an 85 BPM groove read as 170 BPM. The clip then follows the project at the wrong speed, and its beats land on every other grid line or between them.

- In `Analyze sample` (`Tools › Analyze sample...`), `÷2` and `×2` next to the tempo halve or double the reading before you use it.
- `Detect tempo` asks for the tempo range the sample is most likely to be in. Pick the range that holds the real tempo, or type the tempo in.
- `Auto-warp` first takes a tempo written in the file name, such as `loop 140 bpm`. Without one, a loop up to a minute long is read as 1, 2, 4, 8 or more beats, the count that comes nearest the project's tempo. So set the project's tempo close to the loop's, or put the tempo in the file name, before you run it. If the markers still fall on every other beat, undo with `Ctrl+Z`, fix the tempo and run it again.

## FL Studio modes and projects

FL Studio lists more stretch modes than LYNX SHARE does. In a project from FL Studio, an audio clip keeps its mode name and goes back to the `.flp` unchanged, but it plays with the closest of LYNX SHARE's modes: the general ones as `General`, the drum or transient ones as `Drums / transients`, the mono or speech ones as `Vocal / mono`. The slice modes play like `Drums / transients`. The sound will not be identical to FL Studio's own, because the engine is different.

Live sets keep each clip's warp mode and warp markers through `.als` import and export, see [Coming from Ableton Live](/wiki/coming-from-ableton/) and [Importing projects](/wiki/importing-projects/).

## Related

- [Playlist](/wiki/playlist/)
- [Channel rack](/wiki/channel-rack/)
- [Coming from Ableton Live](/wiki/coming-from-ableton/)
