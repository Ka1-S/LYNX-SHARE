---
title: Play a hardware synth
summary: Send a channel's notes and knob moves to a real synth or drum machine through a MIDI output port.
status: full
---
A `MIDI Out` channel does not make sound itself. It sends MIDI to a keyboard, synth module or drum machine that you plug into the computer. LYNX SHARE sends the notes at the moment you would hear them, so the hardware stays in time with the rest of the song.

## Set it up

1. Connect the synth. Open `Options › MIDI settings...` (`F10`). Under `Output devices` your device should be listed. If it is not, click `Refresh device list`. The page says `No MIDI output devices found.` when nothing is plugged in.
2. Give the device a `Port` number, for example 1. The number is only a name that links channels to devices.
3. In the [Channel rack](/wiki/channel-rack/), click the `+ add channel` box and add `MIDI Out`. It is in the instrument menu under `MIDI`.
4. Open the channel. Set its `Port` to the same number, and choose the MIDI channel your synth listens to (1 to 16).
5. Write notes for the channel in the [Piano roll](/wiki/piano-roll/), or play it. The synth plays them.

A port can have several devices, and a device can be played by several channels. Plugins whose MIDI input port is the same number play the channel as well.

## What the channel sends

The window shows 72 controls on 8 pages, 9 knobs per page.

| Item | What it does |
|---|---|
| Notes | Note on and note off. `Map note color to MIDI channel` sends each note on the channel of its color |
| Patch and `Bank MSB / LSB` | Program change, with an optional bank select first |
| Controls | Each knob sends a controller (CC), RPN, NRPN, channel aftertouch or a note. Right-click a knob and choose `Configure...` to set its `Type`, `Controller`, `Range` and `Channel override` |
| `Send pan, volume and pitch` | The channel's own pan, volume and pitch go out as CC 10, CC 7 and pitch bend |
| `Reset` | Sends all controllers off (CC 121) and the rest of the reset |
| `Send all control values now` | In the `Options` menu. Sends every active control's value again |

Knobs move with automation clips and pattern events, like any other knob. `Presets` loads and saves a set of controls as an FL Studio `.fst` preset. Your own presets are under `My presets`.

## Timing

LYNX SHARE works out when you would hear each note: the start of the block, plus the buffer, plus the output latency of the audio device, plus the delay of the plugins before it. It sends the message at that moment. If your synth's sound is also played through the audio device, the two stay together.

Notes that are held when you stop playing are ended, so nothing hangs.

## What does not work yet

- SysEx messages are not sent to hardware ports.
- On Linux a message can leave a few milliseconds late. It is more reliable with the real-time priority set, as in [Audio setup](/wiki/audio-setup/).
- There is no combined instrument that sends MIDI to a synth and brings its audio back with delay compensation. Plug the synth's audio into an input and use it on a Mixer insert, or use a [Hardware Insert](/wiki/hardware-outputs/).
- The path was tested without a real port, with a stand-in. Report it if it fails with your device.

To sync the synth's clock too, see [Sync with hardware](/wiki/sync-with-hardware/).

## Related

- [Sync with hardware](/wiki/sync-with-hardware/)
- [MIDI controllers](/wiki/midi-controllers/)
- [Channel rack](/wiki/channel-rack/)
- [Send to outboard gear](/wiki/hardware-outputs/)
