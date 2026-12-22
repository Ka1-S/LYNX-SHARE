# REA round 191w: the Envelope / instrument tab on hosted plugin channels (VST3 / VST2 / CLAP in FL's wrapper)

Question (0.1.35, after round 191v gave Samplers and LYNX Synth FL's Envelope / instrument page): does FL Studio 2026 give
a channel that hosts a third-party instrument (Fruity Wrapper: VST3, VST2, CLAP) the Envelope / instrument tab, and if
so, what do its targets (Panning, Volume, Mod X, Mod Y, Pitch), its LFOs and its filter do to the plugin?

Method: FL Studio 2026 (26.1.7.5654) on the study install, inspection only. [GUI] = the channel window of a Surge XT
(VST3 3.7.8, "Init Saw") channel opened from a saved project, its tabs and their hints. [RENDER] = FL's own command-line
render (`FL64.exe /R /Ewav`) of 16 copies of that project with only the channel's five articulator records (event 0xDA:
pan, volume, cutoff, resonance, pitch) or its 0xDB levels (Mod X, Mod Y) changed. FL's audio settings were not touched,
no audio was recorded and nothing was saved from FL. Clean-room: behaviour described and measured, no code or art copied.

## Findings

| # | Fact | Evidence |
|---|---|---|
| 1 | A VST3 instrument's channel window has three tabs: **Plugin editor**, **Plugin options** (the wrapper settings: Settings / Processing / Troubleshooting) and **Miscellaneous functions**. There is **no Envelope / instrument tab**. | [GUI] the hints of the three tabs; the Plugin options page (Info, Options, Presets, MIDI, GUI, Automation) and the Misc page (Levels adjustment, Polyphony, Time, Tracking, Group, Arpeggiator, Echo delay, Root note) |
| 2 | FL still writes the five 0xDA records for such a channel (the plugins' defaults: volume record flag 4, envelope off, release tension -101), but they do nothing: a volume envelope (attack 2 s; or decay 1 s to 25 % and release 2 s), a pitch envelope (+1200, attack 1 s), pitch, volume and pan LFOs, a cutoff envelope and the channel filter itself (Mod X 64, Mod Y 200) all render like the unchanged project: no fade-in, no level change, the fundamental stays at 65.4 Hz, no low-pass. | [RENDER] 16 variants, level traces per 250 ms below 110 Hz and around 932 Hz, pitch traces; every difference within the saw's own phase noise (at most 1.3 dB in 50 ms windows) |
| 3 | So FL's voice articulators and channel filter act only on generators that render through FL's voice processor (Sampler, Fruity Slicer, 3x Osc, DX10 and the other natives whose page is "Plugin options" / "Envelope / instrument"); a hosted plugin gets notes, velocity, release velocity and the wrapper's MIDI options (pitch bend range, Mod X as polyphonic aftertouch), never FL's envelopes. | 1 + 2 |
| 4 | VST2 and CLAP instruments run in the same Fruity Wrapper (the same plugin record, the same window); the VST3 result is taken for all three formats. | [GUI] wrapper name in the project; not rendered separately |

## LYNX

- LYNX already matches: a hosted instrument's window has no Envelope / instrument page (`ui/ChannelSettings.cpp`
  `hasEnvelopeTab` / `makeEnvelopePage` return none for `InstrumentKind::plugin`), and the engine applies no articulator
  or channel filter to a hosted plugin's output (only the channel's gains, `flWrapperGains`). Nothing to build; the .flp
  import may keep reading the 0xDA records of a wrapper channel, which only matter while the plugin is missing and LYNX
  Synth stands in for it.
- Related difference, not part of this question: FL's hosted-plugin window has a third tab, Miscellaneous functions
  (the wrench), and shows the wrapper settings under a plug-and-gear icon named "Plugin options". LYNX's hosted-plugin
  window has Plugin and "Wrapper settings" (under the wrench); the channel's Misc page is reached from the Channel rack's
  menu only.
