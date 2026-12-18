---
title: Sync with hardware
summary: Drive drum machines and other software from LYNX SHARE's transport with MIDI clock or MIDI Time Code, or follow an outside MIDI clock.
status: full
---
Sync keeps two machines on the same tempo and the same place in the song. LYNX SHARE can be the leader (it sends) or the follower (it receives a clock). Both live on the MIDI page: `Options › MIDI settings...` or `F10`.

## Be the leader: send sync

1. Under `Output devices`, find your device. Click `Refresh device list` if it is missing.
2. Tick `Send master sync`.
3. Choose what to send in the box next to it:

| Choice | What it sends |
|---|---|
| `MIDI clock` | 24 pulses per quarter note, with Start, Continue, Stop and Song Position Pointer. Best for drum machines, sequencers and modular gear |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code at film or PAL rate |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC at 30 frames per second |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC at the NTSC rate |

MTC sends the song's time as quarter frames, plus a full frame when the position jumps. Use it with tape-style recorders and video software. Use `MIDI clock` for anything that works to a tempo.

4. Press play. The other device starts with LYNX SHARE.

`Offset (ms)` shifts the sync from -1000 to 1000 ms. A positive value sends it later, a negative one earlier. Use it when the gear lags behind. Each output has its own offset.

`Send all notes off` sends an all-notes-off message to the device when LYNX SHARE starts and after an export. When you jump to a new place with `Reset plugins on transport` on, it also sends all notes off on every MIDI channel (CC 123), so no note hangs.

## Be the follower: external clock

Under `External sync`, choose an input in `External clock sync`. The input is turned on under `Input devices` for you.

LYNX SHARE then follows the clock's tempo, Start, Continue, Stop and Song Position Pointer. It averages the tempo over a few beats so it does not jump on every small timing wobble, and it ignores changes under 0.1 BPM. If it drifts away from the beat, it pulls back by a small speed change. A large gap makes it jump to the right place.

`External sync offset (milliseconds)` plays LYNX SHARE later with a positive value and earlier with a negative one. The line below shows the state: `No clock`, `Ready, no clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM`, or `Clock is too fast!`.

## Good to know

- LYNX SHARE also follows MIDI Time Code on the same input when no MIDI clock comes: it starts at the timecode's position, plays at the project's own tempo (MTC has no tempo), stays within two frames of it and stops when the timecode stops. The line below then shows "Following MIDI Time Code" and the position.
- A tempo that is set by the clock does not resize audio clips. Set the final tempo in the project if you need the audio to match.
- You can send sync and also play notes to a hardware synth. See [Play a hardware synth](/wiki/hardware-synth/).

## Related

- [MIDI controllers](/wiki/midi-controllers/)
- [Play a hardware synth](/wiki/hardware-synth/)
- [Audio setup](/wiki/audio-setup/)
