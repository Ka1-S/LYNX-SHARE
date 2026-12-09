---
title: Send to outboard gear
summary: Send a Mixer insert to the outputs of your audio interface, or run a track through outboard gear and bring it back.
status: full
---
Two tools take sound out of LYNX SHARE to real hardware. `Audio output target` sends an insert to the outputs of your audio interface. `Hardware Insert` is an effect that sends the sound out, takes it back in and lines it up with the rest of the mix.

Both need an audio device with more than one output or input. Choose it first in [Audio setup](/wiki/audio-setup/).

## Send an insert to an output

1. Open the [Mixer](/wiki/mixer/) and select an insert.
2. In the effects panel, click the output box at the bottom. Its menu is headed `Audio output target`.
3. Open `Send to hardware output (optional)`. On the Master it is called `Hardware output`.
4. Pick a `Stereo pair`, or a single output under `Mono (one output)`.

The insert still plays through the Master. The hardware output is an extra copy of its signal after the fader. It is delayed so that it stays in time with the Master.

For a single output, each channel has a small menu:

| Choice | What goes out |
|---|---|
| `Sum of L + R (mono)` | Left and right mixed. A centred sound keeps its level |
| `Left side only` | The left side |
| `Right side only` | The right side |

`Back to Master only` removes the extra output. On the Master, `Back to the default output` returns to the first pair, and `(none)` turns the Master's own output off. A choice the device does not have is shown as `(missing)`. The note under the list reminds you when your device has only 2 outputs.

Use this for headphone mixes, monitor controllers and live rigs. `File › Export` can also write all of them to one file: in the export window set `Channels` to `Hardware outputs, one channel each (LYNX)`.

## Run a track through outboard gear

`Hardware Insert` is a LYNX SHARE extra. Add it to an effect slot like any effect.

| Control | What it does |
|---|---|
| `Send`, `Return` | Level out and level back, 24 dB either way |
| `Dry/wet` | `Dry/wet` at its default sends only the return. Turn it down to blend in the original |
| `Invert` | Flips the phase of the return |
| `Output`, `Output mono` | The device output your gear is plugged into, as a pair or mono |
| `Input`, `Input stereo` | The device input the return comes back on, as a pair or one channel |
| `Ping` | Measures the round trip |

Do this once per setup:

1. Cable the output to your gear and the gear back to an input.
2. Choose `Output` and `Input`. Until you do, the editor says `Choose the output and the input your gear is wired to`.
3. Click `Ping`. LYNX SHARE sends a few clicks out and listens for them on the return. The window shows the round trip in samples and in milliseconds, then `Measured: delay compensated`.

The round trip is reported as the plugin's delay, so the other tracks are delayed by the same amount and everything stays in time. If a ping fails, the window says why: no click came back (check the cable and the return level), clicks were missing, or the round trip was not stable.

If you change the audio device or the buffer size, the measured time no longer fits. LYNX SHARE asks `Ping now` or `Later` when it notices, and the insert says `Measured for another audio setup`.

## Exports

Gear cannot run faster than the song, so a normal export passes the dry signal through a Hardware Insert, still delayed to stay aligned. To keep the return in the file, tick `Render through the hardware in real time` in the export window. The export then takes as long as the song and the transport must be left alone. See [Exporting](/wiki/exporting/).

## Related

- [Mixer](/wiki/mixer/)
- [Audio setup](/wiki/audio-setup/)
- [Recording](/wiki/recording/)
