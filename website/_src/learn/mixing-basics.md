---
title: Mixing basics: volume, pan, mute, solo
summary: The Mixer's strips: set each track's level with its fader, place it left or right with pan, mute and solo, and keep the Master out of the red.
---
## The Mixer

![The Mixer with one strip per track](/assets/img/learn/mixing-basics-1.webp)

1. Open the Mixer with `F9`. Each track has a strip: name, pan, fader, mute, solo and meter.
2. The Master strip, on the left, is what you hear and what an export writes.

## Level and pan

![A fader pulled down](/assets/img/learn/mixing-basics-2.webp)

1. Drag a fader to set the track's level. Set the levels first, before any effect.
2. The knob above the fader pans the track left or right.

When you pan a sound, its level changes a little too. In LYNX SHARE, as in FL Studio, a track panned to the centre plays at its normal level (0 dB). The further you turn the knob, the louder the side you turn towards gets, up to 3 dB louder at the very edge, while the other side fades to nothing. So a sound panned hard left or right is a touch louder than the same sound in the centre. Keep that in mind when you set levels, and check the balance again after you pan something far out.

This is FL Studio's `Circular` pan law. Projects can use the `Triangular` law instead, where the louder side never gets a boost. The choice is in `Options › Project settings (tempo, time signature)...`, under `Panning law`. A project from FL Studio brings its own setting along.

## Mute, solo and the meter

![Solo on one track](/assets/img/learn/mixing-basics-3.webp)

1. The green switch mutes a track; click it again to bring it back.
2. `S` solos the track: you hear only it. Click it again to hear everything.
3. Watch the Master meter: keep the loudest peaks out of the red.

## Headroom

1. Inside LYNX SHARE a track or the Master can go above 0 dB without damage: the mix is computed with far more room than a file has.
2. What leaves LYNX SHARE has a ceiling. The sound card, and 16-bit or 24-bit, MP3, OGG and M4A exports, cut every sample above full scale to full scale. There is no soft clipper on the Master, so loud overs sound harsh. A 32-bit float WAV keeps them.
3. Leave a few dB of headroom: pull the faders down rather than pushing the Master, or put a limiter last on the Master.

See also [Mixer](/wiki/mixer/).
