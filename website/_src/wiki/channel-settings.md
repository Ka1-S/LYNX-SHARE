---
title: Channel settings
summary: The window of one channel, with its header strip (ON, PAN, VOL, PITCH, RANGE, TRACK), the instrument's pages and the Misc page.
status: full
---
Every channel in the [Channel rack](/wiki/channel-rack/) has a settings window. A strip at the top holds the channel's own controls. The tabs on the left of the strip pick a page: the instrument's page, `Envelope / instrument settings` for the Sampler and the synth, and `Miscellaneous functions`, the wrench page. Each channel has one window. Its title is the channel's name with its Mixer insert in brackets.

## Open it

- Click the channel's name button in the Channel rack. Click it again to close the window.
- Right-click the channel's name. A Sampler channel has `Sampler settings (pitch, envelope, reverse)...`, the synth has `Synth settings (oscillators, envelope, filter)...`, and other channels with a window have `Channel settings...`.
- `Miscellaneous functions (polyphony, cut groups, arpeggiator)...` in the same menu opens the window on its `Miscellaneous functions` page. It works for every channel.
- Drop a sample on the rack: the new channel's window opens. Hold `Alt` while you drop to leave it closed.

A channel with a hosted plugin opens the plugin's own window instead. For such a channel, `Miscellaneous functions...` opens a window with the `Miscellaneous functions` page alone.

`View › Align all channel editors` (`Shift+F12`) moves every open channel window to the place of the focused one. In the Clip-launch and Simple layouts the item is under `View › Windows and tools`.

## The header strip

| Part | What it does |
|---|---|
| `ON` | Channel on or off (mute) |
| `PAN` | The channel's pan |
| `VOL` | The channel's volume |
| `PITCH` | Tunes the channel within the range RANGE sets. The value shows in cents |
| `RANGE` | How many semitones the PITCH knob reaches either way, 0 to 48. The default is 2 |
| `TRACK` | The Mixer insert the channel plays through. Drag it or use the wheel to pick another. Double-click shows that insert in the [Mixer](/wiki/mixer/). Its right-click menu has `Assign to free mixer track` |

Right-click a knob for its value menu. PAN, VOL and PITCH can be automated. Hold the mouse over a tab to see its name.

## The window's title bar

When the window is docked in the main window, its title bar has more buttons:

| Part | What it does |
|---|---|
| ▸ (`Plugin menu`) | The channel's menu: `Piano roll`, `Replace`, `Delete...`, the presets, `Rename, color and icon...`, `Change color...`, `Random color`, `Scaling` and `Detached`. Items the window cannot do are greyed. Its `Channel` column has `Save channel state as...`, `Browse channel states` and `Route to free mixer track` (`Ctrl+L`) |
| Gear (`Show / hide the header`) | Hides or shows the header strip. Each channel's window keeps the choice |
| `-` (`Captionize`) | Shrinks the window to its title bar. Click it again for the whole window. The window opens the same way next time |
| Preset name and arrows | Shown for instruments with presets. Click the name for the list, or step with the arrows |

Right-click the title bar to rename the channel. `Scaling` sets the window's size: `Host` or a percentage. The size is saved with the project.

`Detached` shows whether the window floats on its own instead of being docked. It is set by `Detach all new plugins` in [Settings](/wiki/settings/).

## The pages

| Tab | Shown for | What it holds |
|---|---|---|
| `Sample settings` | Sampler channels and audio clip channels | The sample and how it plays (see below) |
| `Plugin editor` | Other built-in instruments | The instrument's own settings |
| `Envelope / instrument settings` | The Sampler and the synth | The filter and pitch envelopes and the LFOs |
| `Plugin options` | Fruity Slicer and some other FL engines, in place of `Envelope / instrument settings` | The voice's envelopes and LFOs (Panning, Volume, Mod X, Mod Y, Pitch) and its filter |
| `Modulation matrix` | Braid | Which envelope, LFO or MIDI source moves which of Braid's knobs, and how much |
| `Miscellaneous functions` | Every channel | Levels, polyphony, time, tracking, cut groups, arpeggiator, echo delay |

The Sampler's window keeps one size on all its tabs. Other windows take the size of the tab they show.

## The Sample page

| Part | What it does |
|---|---|
| `File` row | The Load button (`Load sample file... / Sample history`), `Locate sample in browser` and `Remove sample` |
| `Content` | FL's loading options, kept for FL projects, and the `Declicking mode` |
| `Playback` | `Start offset`, the loop `Start` and `End`, `Use loop points` and `Ping pong loop` |
| `Time stretching` | `Pitch`, `Mul`, `Time` and the `Mode` box. See [Stretch and warp modes](/wiki/stretch-and-warp-modes/) |
| `Precomputed effects` | `Remove DC offset`, `Normalize`, `Reverse`, `Reverse polarity`, `Fade stereo`, `Swap stereo`, and the `Smp start`, `Length`, `In`, `Out`, `Crossfade` and `Trim` knobs |
| Waveform | Click it to preview the sample. The wheel zooms. Drag the start marker and the loop lines. Right-click for its menu, with `Reload`, `Save as...`, `Locate file` and `Edit in audio editor` |

Dropping a sample from the [Browser](/wiki/browser/) on the waveform replaces the channel's sample.

### LYNX extras

Under the waveform, the `LYNX extras` group holds the Sampler controls that FL Studio's page has no place for: `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Resonance`, the filter type (`Low-pass`, `Band-pass`, `High-pass`, `Notch`), `Cut itself` (a new note cuts the previous one, good for hi-hats and 808s), `Porta`, and `Modulation (envelopes and LFOs)...`.

An audio clip's channel has no `Playback` group and no LYNX extras, because a Playlist clip plays its whole sample.

## The Misc page

| Section | What it holds |
|---|---|
| `Levels adjustment` | Offsets on top of the header's values: `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polyphony` | `Max` (the most notes at once), `Slide` (the glide time), `Porta` and `Mono` |
| `Time` | `Gate` (long notes are cut to this length), `Shift` (delays the notes, up to one step), `Swing`, and `Full porta` |
| `Tracking` | `Vol` or `Key`, then `Pan`, `Mod X`, `Mod Y` and `Mid`: how the note's velocity or key moves these |
| `Group` | Two number boxes, `Cut` (the group this channel cuts) and `By` (the group that cuts this channel), and `Cut self`. A note of this channel stops the channels whose `By` box holds its `Cut` group. `Cut self` is the same switch as the Sample page's `Cut itself` |
| `Arpeggiator` | Six direction buttons in the section's title (`Off`, `Up`, `Down`, `Up and down`, `Up and down (sticky)`, `Random`), the `Time` (step time) and `Gate` knobs, the `Range` and `Repeat` number boxes, `Slide`, and the `Chord` list |
| `Echo delay / fat mode` | `Feed`, `Pan`, `Mod X`, `Mod Y`, `Pitch`, `Time`, `Echoes`, `Ping pong` and `Fat mode` |
| `Root note` | `Reset` (to C5), `Enable main pitch`, `Add to key`, the `Fine tune` slider (from the centre) and a keyboard to pick the root note |

## Related

- [Channel rack](/wiki/channel-rack/)
- [Stretch and warp modes](/wiki/stretch-and-warp-modes/)
- [Audio editor](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
