---
title: MPE: per-note expression
summary: How an MPE controller's bend, slide and pressure become each note's fine pitch, Mod X and Mod Y.
status: full
---
MPE (MIDI Polyphonic Expression) lets every note have its own bend, slide and pressure, the way a Seaboard, a Linnstrument or Push 3 plays. It is a LYNX SHARE addition: FL Studio has no MPE switch. LYNX SHARE maps MPE onto the note properties the Piano roll already has.

## What each gesture becomes

| On the controller | MIDI message | Property of the note | Where you see it |
|---|---|---|---|
| Sliding the finger sideways or bending the key | Pitch bend on the note's own channel | `Fine pitch`, in cents | The Piano roll's lane box: `Fine pitch` |
| Sliding the finger up and down (slide, timbre) | CC 74 | `Mod X` | The lane box: `Mod X` |
| Pressing harder after the touch | Channel pressure | `Mod Y` | The lane box: `Mod Y` |

The scales:

- Pitch bend: the member channel's bend range is 48 semitones, the default of the MPE specification. The fine pitch holds -120 to +120 cents, so a wide bend is cut at 1.2 semitones.
- CC 74: the middle (64) is `Mod X` 0.5, the centre. Lower values go down towards 0, higher ones up towards 1.
- Pressure: no pressure is `Mod Y` 0.5, full pressure is 1. `Mod Y` below 0.5 sends no pressure.

## Turn it on

1. Open `Options › MIDI settings...` (`F10`).
2. Find the device. In the first list, which reads `Any MIDI channel`, choose `MPE controller` (at the end of the list).
3. In the box beside it choose the member channels, from `Channel 2` to `Channels 2-16`. The MPE lower zone uses MIDI channel 1 as the master channel and the channels from 2 up as one note each.
4. Play. Select a channel in the [Channel rack](/wiki/channel-rack/) with an instrument that follows the values.

The Sampler and LYNX SHARE's built-in synth follow fine pitch, `Mod X` and `Mod Y`. A third-party plugin gets MPE when `MPE` is on under `MIDI` in the plugin window's `Wrapper settings`. Each note then goes out on its own MIDI channel, from 2 to 16, with the fine pitch as that channel's pitch bend, `Mod X` as CC 74 and `Mod Y` as pressure. Plugins that read VST3 per-note tuning get the pitch that way.

## Recording and editing

Recorded notes keep one value of each of the three per note. They show as normal notes in the [Piano roll](/wiki/piano-roll/), and the lane box edits them.

In the Clip-launch layout's clip view, the `MPE` tab shows the curves of each note. Live sets with per-note expression open with their curves. The tab has lanes for `Slide`, `Pressure`, `Velocity` and `Release velocity`, chosen from the `Show Lane:` menu. In a lane, click the line to add a point, drag a point to move it and double-click it to delete it. `B` is Draw Mode: drag to draw the curve. The curves cover pitch bend, slide and pressure.

## Limits

- Only the lower zone is supported.
- MPE goes to fine pitch, `Mod X` and `Mod Y` only. It is not a general per-voice modulation routing.
- It has not been compared against a recorded reference from another program, nor tried with a real MPE controller in LYNX SHARE's own tests.

## Related

- [MIDI controllers](/wiki/midi-controllers/)
- [Piano roll](/wiki/piano-roll/)
- [Layouts](/wiki/layouts/)
