---
title: Touch and gamepad
summary: Use LYNX SHARE with a touch screen or a game controller, away from the mouse and the keyboard.
status: full
---
Two LYNX SHARE extras make the app playable without a mouse and a keyboard. Both are off until you turn them on, and both can be ignored with no cost.

## Touch screen

Touch mode is made for laptops and tablets with a touch screen. A mouse keeps working as before.

1. When LYNX SHARE sees a finger for the first time it offers `Turn on Touch mode`. You can also use `View › Touch mode` in the Simple layout, or the switch in `Options › LYNX extras...`.
2. Use your fingers.

| Gesture | What it does |
|---|---|
| Tap | A click |
| Drag | A mouse drag. The finger may move up to about 10 pixels and still count as a tap |
| Long press (about half a second) | A right click at that place: the menu of what is under your finger. Works in every layout |
| Long press on a knob | Opens a value pop-up with `-` and `+` buttons |
| Two fingers moving together | Scrolls the timeline and the editor |
| Pinch | Zooms the timeline and the editor |

In the [Simple layout](/wiki/simple-layout/) Touch mode also makes the controls finger-sized (the same as `Large controls (touch size)` in the `View` menu). The two-finger scroll and the pinch work in the Simple layout only. In the other layouts you get tap, drag and long press.

For playing notes with a finger, see the touch keyboard in [MIDI controllers](/wiki/midi-controllers/).

## Game controller

A game controller plays the transport and can be linked to any control. It works on Windows and Linux with Xbox-style controllers. On macOS, ticking it shows `Game controllers are not supported on this system yet. Use a MIDI controller instead.`

1. Plug in the controller.
2. Open `Options › MIDI settings...` (`F10`) and tick `Use a game controller`.
3. LYNX SHARE shows `Game controller connected`. It shows `Game controller disconnected` when you pull it out.

### The default map

| Control | What it does |
|---|---|
| `A` | Play / stop |
| `B` | Record |
| `X` | Undo |
| `Y` | Metronome |
| D-pad up / down | Previous track / next track |
| D-pad left / right | One bar back / one bar forward |
| `LB` / `RB` | Previous pattern / next pattern |
| `Start` | The export window |
| `Back` (hold) | Shows a picture of the whole map |
| `LT` / `RT` | The selected track's volume down / up while held, 12 dB per second at full press |
| Left stick, left and right | The selected track's pan |
| Right stick | Free: link it to any knob |

### Link a button or stick to a control

Every button and stick also sends a MIDI controller on channel 16. Buttons send 127 when pressed and 0 when let go. The sticks and triggers send 0 to 127, with the sticks centred at 64.

1. Right-click a knob and choose `Quick link: move a knob on the controller (LYNX)`.
2. Move the stick or press the button on the controller.

The link works like any other [MIDI controller link](/wiki/midi-controllers/). The controllers used are 102 to 115 for the 14 buttons, 20 and 21 for the triggers and 116 to 119 for the stick axes.

## Related

- [Simple layout](/wiki/simple-layout/)
- [MIDI controllers](/wiki/midi-controllers/)
- [Settings](/wiki/settings/)
