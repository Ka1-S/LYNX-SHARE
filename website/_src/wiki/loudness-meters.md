---
title: Loudness meters
summary: Read peak, loudness in LUFS, loudness range and true peak, and know which numbers to aim for.
status: full
---
A fader meter shows how loud a sound is at one moment. To judge a whole song you also need how loud it feels over time. LYNX SHARE has both: the Mixer's peak meters and a loudness meter that follows the standard that broadcasters and streaming services use (ITU-R BS.1770-4, as in EBU R 128).

## The words

| Name | What it means |
|---|---|
| Peak | The highest level of a single sample. The Mixer meters show it, with a short hold and a red clip light |
| True peak (dBTP) | The highest level the sound reaches between samples, found with 4 times oversampling. It can be higher than the sample peak, and it is what a converter or an MP3 encoder can clip on |
| LUFS | Loudness units, relative to full scale. The sound is weighted the way the ear hears it, so bass counts for less. Higher (closer to 0) is louder |
| Momentary | Loudness over the last 0.4 seconds |
| Short-term (`S`) | Loudness over the last 3 seconds |
| Integrated (`I`) | Loudness of the whole song since the last reset. Silence and very quiet parts are left out |
| LRA | Loudness range: how much the loudness moves over the song, in LU. A flat pop master has a small range, a film mix a large one |
| Correlation | How much the left and right sides agree: +1 is mono, 0 is wide, below 0 means out of phase and a mono playback loses sound |

## Meter the Master

1. Open `Options › Mixer` and turn on `Loudness meter beside the Master (LYNX)`. It is also in the Mixer's menu.
2. Play the whole song, with the Master out of the red.
3. Read `S`, `I` and `TP` in the panel beside the Master strip. `S` is the short-term loudness, `I` the integrated loudness since the last reset and `TP` the true peak. Click `Reset` to start again.

The panel draws bars with a line across the bar for the integrated loudness. A value shows nothing until enough sound has been measured, at least 3 seconds for the short-term value. The meter is off by default and costs no CPU when it is off.

The Mixer's `View` menu also has `Peak values under meters (LYNX)`, which prints the highest peak under each strip, and `Correlation bars (LYNX)`. `Alt+click` on a meter clears every clip light and peak hold at once.

## The full meter in Apex Limiter

Click `LUFS` in Apex Limiter to see momentary, short-term and integrated loudness, the loudness range and the peak. A `Loudness target` box draws a line on the bars. Its choices are `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` and `-9 LUFS`. A switch chooses between sample peak and true peak, and `Reset` starts the measurement again. See [Plugins](/wiki/plugins/).

## What to aim for

| Where it plays | A common target |
|---|---|
| Streaming services | Around -14 LUFS integrated. Many of them turn louder songs down to about this level |
| Broadcast, TV and radio in Europe | -23 LUFS integrated (EBU R 128) |
| Loud club or download masters | -11 to -9 LUFS, which leaves little dynamic range |
| Any of them | True peak under -1 dBTP, so the converted file does not clip |

Targets are guides, not laws. Different services differ, and they change them. Check the one you deliver to. A lower number is not a worse song: if you aim too loud you lose the punch, and the service turns it down anyway.

To reach a target, mix with the meter running, then use a limiter or `File › Export › Master...` (`Ctrl+Alt+M`). The Master export offers `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` and `-23 LUFS`. It keeps the peaks under -1 dB true peak and tells you what it did, for example `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Related

- [Mixer](/wiki/mixer/)
- [Exporting](/wiki/exporting/)
- [Mixing basics](/learn/mixing-basics/)
