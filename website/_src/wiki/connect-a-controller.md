---
title: Connect a controller
summary: From plugging in to playing clips, with any keyboard or pad controller.
status: full
---
Any MIDI keyboard or pad controller works with LYNX SHARE. Some set themselves up. The others take a few clicks per knob or button.

## 1. Turn it on

1. Plug the controller in and open `Options › MIDI settings...` (`F10`).
2. Tick it under `Input devices`. If it is not listed, click `Refresh device list`.
3. Play a key. The channel selected in the [Channel rack](/wiki/channel-rack/) sounds.

A controller often shows two or more ports. The first one usually carries the keys and pads. A second one, often with `DAW`, `MCU` or `MIDIIN2` in its name, carries the transport buttons, faders and lights. Tick both.

## 2. See if it sets itself up

Look at `Controller type` beside each port.

- **A profile's name in brackets:** buttons, faders, knobs, pads and lights are set up. Go to step 5.
- **`Generic controller`:** your controller plays notes. Link its other controls as in steps 3 and 4.

These have a profile. Most work through a second port, and some need a setting on the device.

| Controller | What to do first |
|---|---|
| Arturia MiniLab 3 | Turn on its `MiniLab 3 MCU` port |
| Arturia KeyLab Essential mk3 | In Arturia's MIDI Control Center, set the DAW mode to Mackie Control and turn on the `MCU/HUI` port |
| Novation Launchkey MK3 | Tick its second port (`DAW`) |
| Akai APC Key 25 mk2 | Tick its second port |
| Korg nanoKONTROL2 | Start it in a Mackie Control mode, then choose its type by hand |
| Another controller with a Mackie Control mode | Switch it to that mode. If it is not found by name, choose `Mackie Control Universal` by hand |

The profiles were written from the makers' documents. They have not been tried on a real device yet, so please [tell us](https://github.com/Ka1-S/LYNX-SHARE/issues) how yours works.

The Akai MPK mini and the Akai Fire have no profile yet. Link them as in steps 3 and 4.

## 3. Link a knob or a fader

1. Right-click the knob or fader in LYNX SHARE.
2. Choose `Quick link: move a knob on the controller (LYNX)`.
3. Move the knob or fader on your controller. It is linked, and the link is saved with the project.

For an instrument's knobs, open the instrument and do the same on each knob.

## 4. Link play, stop, record and clips

1. Choose `Options › MIDI Map Mode`. In the [Clip-launch layout](/wiki/layouts/) press `Ctrl+M`.
2. Everything that can be mapped is tinted. Click play, stop or record. In the Clip-launch layout you can click a clip, a scene or `Session Record` too.
3. Press the button or pad on your controller.
4. Turn `MIDI Map Mode` off the same way. The mappings work now.

If your keyboard's transport buttons can send MMC (MIDI Machine Control), choose that on the keyboard, with device number 127 (all) or 0. Play, stop and record then work with nothing to link, and rewind and forward move by one bar. A press that arrives both as MMC and as a mapped note counts once. The switch for it is `Play, stop and record from MMC buttons (LYNX)` in the MIDI settings, on by default.

## 5. Play clips from the pads

Choose `View › Layout › Clip-launch (Ableton Live)` to see the clip grid. With an Akai APC Key 25 mk2 or a Novation Launchkey MK3 the pads show a part of it. With any other controller, map the pads you want as in step 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Change the pads from steps to clips | Shift + Play | Device Lock |
| Play a clip, or record into an empty slot of an armed track | Its pad | Its pad |
| Play a scene | Scene Launch, one button per row | The `>` button plays the upper row |
| Stop | A track button, or Stop All Clips | Stop / Solo / Mute stops all clips |
| Move to other tracks and scenes | Shift + track buttons 1 to 4 | The track and scene buttons |

A lit pad holds a clip. It turns green while the clip plays, blinks while the clip waits for its turn and is red while it records.

## If nothing happens

- On Windows many controllers can be used by only one program at a time. Close other music programs and the maker's own app, then click `Refresh device list`.
- Lights stay dark: read the line beside `Controller type`. It names the port the lights are sent to.
- A knob or fader of a profile does nothing at first: it takes over once it reaches the value on the screen, so that nothing jumps. One you linked by hand moves the value at once. Turn on `Pickup (takeover mode)` in the MIDI settings to make it wait too.

Something wrong on yours? Please [tell us](https://github.com/Ka1-S/LYNX-SHARE/issues).

## Related

- [MIDI controllers](/wiki/midi-controllers/)
- [Layouts](/wiki/layouts/)
- [Recording](/wiki/recording/)
- [Play a hardware synth](/wiki/hardware-synth/)
