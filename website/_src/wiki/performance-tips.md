---
title: Performance tips
summary: Crackles or a high CPU meter? What to look at first: the Plugin performance monitor, Smart disable, heavy effects, the buffer size and Render ahead.
status: full
---
The `CPU` meter in the toolbar shows how much of one processor core the audio uses. 100 % means one core is busy for the whole time the audio lasts. When it gets near the top, the sound crackles. The steps below go from the quickest to the biggest.

## 1. Find what is heavy

1. Open `Tools › Plugin performance monitor...` (a double-click on the `CPU` meter opens it too).
2. Play the song. Each plugin or built-in effect is a row, with `Now`, `Average`, `Peak`, `Longest` and `Spikes`.
3. Click a column to sort. `Plugins only` hides LYNX SHARE's own instruments and effects. `Freeze` stops the numbers moving so you can read them, and `Reset on play` starts the averages again each time you press play.
4. Look at `Longest` and `Spikes`. A plugin whose single call takes close to half of the buffer's time is the one that makes the sound stutter, even if its average is low.

When the sound drops out, the hint also names the slowest channel or effect in that block. See [Troubleshooting](/wiki/troubleshooting/).

## 2. Smart disable

An effect or instrument with Smart disable is not called while it has nothing to play, so it costs almost nothing when silent. It is on by default.

- In `Options › Audio settings...`, the `CPU` section has `Smart disable`. If you turn it off, every effect is processed all the time, whatever its own switch says.
- `Smart disable for new instrument plugins` gives each new instrument channel the switch. A plugin is then not called while it gets no notes and its sound has been silent for 4 seconds.
- The effect slot's menu and the plugin window's menu have `Smart disable` for one plugin.
- `Tools › Macros › Switch smart disable for all plugins` switches it on for all of them at once. LYNX SHARE shows a tip with this item when it is off on many effects.

A plugin with a long tail, such as a reverb, keeps playing until its tail is quiet. A plugin that makes sound by itself (an instrument with no notes, a noise generator) should not have it on.

## 3. Heavy effects

Most of LYNX SHARE's own effects cost little. A few are much heavier than the rest, mainly the ones that model a lot or work on the whole spectrum: for example `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` and the long reverbs. Several instruments, such as `Kepler`, `Morphine` and `Ogun`, are heavy too.

- Use one of them on a bus instead of on every channel.
- Turn the quality or the oversampling of a heavy effect down while you write, and up for the export.
- `Resampling quality` in `Options › Audio settings...` costs more at 64 points and above. An export always uses 32-point sinc.
- Freeze a heavy channel: right-click it in the Channel rack and choose `Freeze`. See [Channel rack](/wiki/channel-rack/).

## 4. Buffer size

In `Options › Audio settings...`, a larger `Buffer size` gives the CPU more room and fewer crackles, and a smaller one answers faster when you play a keyboard. Raise it while you mix and lower it while you record. See [Audio setup](/wiki/audio-setup/).

## 5. Render ahead

`Render ahead (lower CPU at small buffers)` is in the `CPU` section of `Options › Audio settings...`. It is on by default. Tracks that nobody plays live are rendered a little ahead on another thread, so a heavy project holds a small buffer. The inputs, the channels you play and everything they feed stay real-time. An edit on one of the other tracks can be heard up to about 25 ms late. If that bothers you, turn it off.

`Multithreaded generator processing` and `Multithreaded mixer processing` are in the same section. They may raise CPU performance on a computer with several cores.

## How big is the difference?

On the author's computer, FL Studio's own demo projects Thief and Exoplanet play with LYNX SHARE at about 0.4 times the CPU they use in FL Studio. A Live set with heavy reverbs plays at about 0.6 times its CPU in Live. These are one-computer measurements, not a promise, and your plugins decide the rest.

## Related

- [Set up your audio](/learn/audio-setup/)
- [Troubleshooting](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
