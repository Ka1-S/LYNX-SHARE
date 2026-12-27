# MIDI controller profiles

A controller profile tells LYNX SHARE what a MIDI controller's buttons, knobs, faders and pads do, and what LYNX
sends back to it (lights, motor faders, display text). A profile is one small text file, so you can write one for your own
controller. One device has code of its own, because its pads change their job with every mode: the Akai Fire.

- **Choose a profile:** Settings › MIDI › Input devices › *Controller type* of the device.
  - *Detect automatically* picks the profile whose port-name patterns match the device.
  - *Generic controller* uses no profile: link each control by hand with a control's right-click menu ›
    *Link to MIDI controller*.
  - Any profile can be forced by picking it from the list.
  - For the detailed way use *Link to controller...* in the same menu: the "Remote control settings" window sets
    the port, channel and controller number (or detects them), a mapping formula (presets: inverted, log scale,
    switch, dead zone...), smoothing, Omni and whether other controls on the same controller are unlinked. Give a
    device a *Port* number in Settings › MIDI › Input devices when links should follow only that device.
- **Links made by hand come first.** A knob, button or pad you linked by hand is never taken by a profile.
- **Add your own profile:** click *Controller profiles folder* in Settings › MIDI, put a `<name>.lynxctl` file
  there, then click *Refresh device list*. Your profiles are listed with "(user)". A file of yours with the same
  name as a built-in profile replaces it.
- **A file with a mistake is left out.** Every mistake is reported with its line number, for example
  `line 12: unknown action 'mixer.volum'`.
- **What a profile does not name plays as before:** keys, pads, wheels and pedals go to the selected channels.
- **MIDI Machine Control (MMC)** works from every device, with a profile or without: play, stop, record, rewind, forward,
  pause and locate. Many keyboards can send it from their transport buttons (often a setting named "MMC"). LYNX follows
  messages for device 127 (all) and 0; the switch is Settings › MIDI › *Play, stop and record from MMC buttons*. LYNX sends
  no MMC and no answer to it. When a keyboard sends MMC and a mapped note or controller for one press, the press counts once.
- **Lights and text go only to the device they are meant for.** LYNX sends to a port only when its name fits a profile or
  you chose the profile, and asks it who it is. When the answer is another device's, LYNX sends it nothing more; a profile
  can also ask to wait for the right answer first (`answer = needed`). A device
  that is pulled out while playing never holds LYNX up, and the notes it held are released.

The built-in profiles are the files in `resources/controllers/`. They are compiled into the program by
`tools/make_controllers.py` (run it after changing a file; a test compares the two).

## Built-in profiles

Every map comes from the maker's own public document, named at the top of each file, except the Akai Fire's: Akai does not
document it, and its map follows SEGGER's published description. None was tried on a real device yet: each file lists what
the document does not say and has to be checked on hardware.

| Controller type | Detected on a port named | What it covers | Source |
|---|---|---|---|
| Mackie Control Universal | `Mackie Control*`, `MCU Pro*`, `*Mackie Control Universal*` (not `*XT*`, `*Extender*`) | 8 motor faders with touch + Master fader; V-Pots with rings in three layers (Pan / Plug-in / Track = Channel Rack volumes); REC, SOLO, MUTE, SELECT with lights; bank and channel left / right; cursor keys (pages, channels); transport, cycle, click, undo, jog; LCD (names and values) | Logic Control / Mackie Control protocol appendix of the Logic user manual (Emagic / Mackie) |
| Mackie Control Extender (XT) | the same with `XT` or `Extender` | The same strips; takes the next 8 strips after the main unit and moves with its bank | the same |
| Novation Launchkey MK3 (DAW mode) | `*Launchkey MK3*DAW*`, `MIDIIN2 (*Launchkey MK3*` | 8 pots (Pan / Volume / Device, following the keyboard's own pot mode), 9 faders and fader buttons (49 / 61 / 88), transport, track and scene buttons, 16 pads with lights: steps, or 8 x 2 clips with scene launch and stop (*Device Lock* changes over), the 2 x 16 display | Launchkey MK3 Programmer's Reference Guide (Novation) |
| Akai APC Key 25 mk2 | the device's second port (`MIDIIN2 (APC Key 25 mk2*`, `APC Key 25 mk2 Control*`) | 8 relative knobs (Volume / Pan / Device by the Scene Launch buttons), top two pad rows as 16 steps with lights, lower rows as notes, track buttons select, bank left / right, play, stop, record. *Shift + Play* changes the pads to 8 x 5 clips with lights: Scene Launch plays scenes, the track buttons and *Stop All Clips* stop, *Shift* + track buttons 1-4 move the bank, *Shift + Record* is Session Record | APC Key 25 mk2 Communication Protocol v1.1 (Akai Professional) |
| Arturia KeyLab Essential mk3 (Mackie Control port) | `*KL Essential*MCU*`, `*KeyLab Essential*MCU*` | The Mackie Control map on the keyboard's MCU/HUI port (set the keyboard's DAW mode to Mackie Control) | KeyLab Essential mk3 user manual (Arturia) |
| Arturia MiniLab 3 (Mackie Control port) | `*MiniLab*3*MCU*` | The Mackie Control map on the keyboard's own port for it. Lights and text only if the port answers as an Arturia device | MiniLab 3 user manual (Arturia) |
| Korg nanoKONTROL2 (Mackie Control mode) | never: choose it by hand | The Mackie Control map. Start the device in one of its Mackie Control DAW modes (hold a button while plugging in, see its manual) | nanoKONTROL2 Owner's Manual and Parameter Guide (Korg) |
| Akai Fire | `*Akai Fire*`, `*FL STUDIO FIRE*` (both assumed: choose it by hand if yours has another name) | see [Akai Fire](#akai-fire) | "Decoding the Akai Fire", parts 1 to 3 (SEGGER); what the buttons do follows Image-Line's list for FL Studio |

Not covered, because the maker publishes no MIDI map for them: Akai MPK mini mk3 and the first APC Key 25 (use
*Generic controller* and link by hand), and the nanoKONTROL2's own CC mode (its numbers are set in Korg's editor).
HUI is not built.

### Akai Fire

The pads and lights show what LYNX has; the small display is not used yet. LYNX sends the Fire nothing but lights and pad colours,
and does not ask it who it is, because unknown messages can make it hang (SEGGER).

| Mode | The pads | The round buttons | GRID | SELECT |
|---|---|---|---|---|
| STEP | A row is a channel, a pad a step of the current pattern, in the channel's colour; the playing step is white | Mute; *Shift*: solo; *Alt*: select the channel | 4 steps; *Shift*: 1 | The rows; pressed: the channel's mixer track |
| NOTE | A piano's keys, or a fourth per row (press SELECT, then turn it) | as in STEP | An octave; *Shift*: a semitone | The rows |
| DRUM | The FPC's banks A and B side by side; a slicer's slices; 16 notes for other channels. Press SELECT and turn it: a pad per channel | as in STEP | as in NOTE | The rows |
| PERFORM | Clips of the clip grid (columns are tracks), or of the Playlist in Performance mode (rows are tracks). *Alt*: the whole scene or column. *Shift + PERFORM*: the overview, a pad per 4 x 16 clips | Plays the scene; in the Playlist: stops the track | 16 places; *Shift*: 1 | One row |

- **Steps:** a set pattern length stays as it is, and the pads after its end are dark. With an automatic length they glow faintly and
  a step there makes the pattern longer. A press on a step takes it away when you let go; turn a knob meanwhile and it changes
  that step's velocity, panning, Mod X or Mod Y instead.
- **A row's loop** (STEP): hold its round button and turn SELECT for the number of steps after which it repeats, press SELECT to write
  the repeats out, or press a pad to repeat after that step (the last pad: no loop). The button's Mute is taken back.
- **A channel with a melody** (notes made in the Piano roll) is shown in white and grey. Its pads only select the channel: they
  never change a note.
- **No clips on the screen** (the Pattern and Simple layouts without Performance mode): the pads of PERFORM stay dark and the hint
  line says why. LYNX never changes the layout by itself.
- **The knobs** follow the button beside them: channel (volume, panning, Mod X, Mod Y), mixer track (volume, panning, low and
  high EQ), the instrument's controls 1-4 and 5-8. With *Alt* knob 1 sets the pads' brightness and knob 2 their saturation.
- **With *Shift*:** ACCENT (the pads' own velocity instead of a fixed one), SNAP, TAP, METRONOME, WAIT (for the first note),
  COUNTDOWN (count-in), LOOP REC, and BROWSER is undo. *Shift + SELECT* chooses the mixer track, *Alt + SELECT* the channel,
  *Alt + GRID* goes through LYNX's windows.
- **Back to plain MIDI:** choose *Generic controller* for it.

## What a profile can drive

| Area | Actions |
|---|---|
| Transport | play, stop, record, loop (pattern / song mode), metronome, tap tempo, one bar back / forward, jog, undo, previous / next pattern |
| Mixer | a bank of strips (8 per device): volume, pan, mute, solo, record arm, select; bank left / right; one strip left / right; Master volume |
| Channel Rack | a bank of channels: volume, pan, mute, select; previous / next channel; the selected channel's volume and pan |
| Plugin | the parameters of the selected channel's instrument, in pages of one knob per strip; page left / right |
| Pads | notes into the selected channels; the selected channel's steps in the current pattern; clips |
| Clips | a bank of the clip grid (tracks by scenes): play or record a clip, play a scene, stop a track or all, Session Record, move the bank |
| Feedback | lights for every switch above, motor faders, encoder rings, text displays (SysEx) |

Knobs and sliders without motors use **soft takeover**: a control moves its parameter only after it reaches the
parameter's value, so nothing jumps. After a bank, page or layer change the controls have to reach their new
targets again. Relative encoders and motor faders do not need it.

## File format

Plain text, UTF-8. Lines that start with `#` or `;` are comments. Outside `[device]`, anything after ` #` on a
line is a comment too. Numbers are decimal (`0x1F` is accepted). The bytes of `send` and `write` lines are
hexadecimal. MIDI channels are 1 to 16. Strips are counted from 1.

```ini
[device]
name = My Controller 49            # as the Controller type list shows it (required)
maker = My Company
source = My Controller 49 User Guide v1.2, "MIDI implementation", https://example.com/manual.pdf
match = My Controller 49*, *MYCTRL DAW*   # port-name patterns; * = anything; upper / lower case is ignored
exclude = *XT*                     # a port that matches one of these is not this device
strips = 8                         # strips per device (default 8)
group = mygroup                    # devices of one group share one bank; each takes the next strips
layers = pan, plugin               # optional: the layers of the device; the first one is active at start
pads = Steps, Clips                # optional: what the pads can do; the first one is active at start
identity = 47 4E                   # optional: how the device answers when it is asked who it is
extends = mackie-control           # optional: start from another profile's maps

[init]                             # messages sent when the device opens
send = 9F 0C 7F

[exit]                             # messages sent when it closes (lights and display are cleared before)
send = 9F 0C 00

[input]                            # <message> = <action> [strip] [options]
cc 0-7 ch 1 = mixer.volume         # a range: the first number is strip 1, the next strip 2 ...
cc 16-23 ch 1 = mixer.pan mode=sign step=0.02 layer=pan
cc 16-23 ch 1 = plugin.param mode=sign layer=plugin
bend ch 1-8 = mixer.volume         # a range of channels: pitch-bend faders
note 94 ch 1 = transport.play
cc 70 = channel.volume selected    # no "ch": any MIDI channel
note 36-51 ch 10 = pad.step        # 16 pads as steps 1-16
cc 9 ch 16 value 2 = layer plugin  # only when the data value is 2
note 0-7 ch 1 = clip.launch 1 scene=1 pads=Clips # tracks 1-8 of the bank's first scene

[feedback]                         # <state> [strip] = <message> [options]
mixer.mute = note 16-23 ch 1       # lights: on = 127, off = 0 unless set
pad.step = note 36-51 ch 10 on=5 off=0
mixer.volume = bend ch 1-8         # motor faders
mixer.pan = cc 48-55 ch 1 ring=pan layer=pan
clip.state 1 = note 0-7 ch 1 scene=1 pads=Clips filled=13 waiting=21@15 playing=21 recording=5

[display]
write = F0 00 00 66 14 12 {pos} {text} F7
width = 7                          # characters per cell
cells = 8                          # cells per row
row 1 = mixer.name layer=pan
row 2 = mixer.pan layer=pan
```

### `[device]`

| Key | Meaning |
|---|---|
| `name` | The name in the Controller type list. Required. |
| `maker` | The maker's name. |
| `source` | Where the map comes from: the maker's document and its address. One line per source. |
| `match` | Port-name patterns, separated by commas. The profile with the longest matching pattern wins; your own profile wins a tie. A profile without `match` is never detected, only chosen by hand. |
| `exclude` | Port-name patterns that are not this device. |
| `strips` | Strips per device, 1 to 64. Default 8. |
| `group` | Devices of the same group share the mixer bank, the page and the layer. Each device takes the next `strips` strips, in the order of the Input devices list. Used for a control surface and its extenders. |
| `layers` | Layer names, separated by commas. Must come before the lines that use them. |
| `pads` | What the pads can do, separated by commas (names of your choice). Must come before the lines that use them. |
| `identity` | The bytes that follow `F0 7E <id> 06 02` when the device answers a Universal Device Inquiry (the maker's MIDI document has them; the first bytes are enough). LYNX asks when the device opens. After another answer it sends no more lights and no text. |
| `pads-by = akai-fire` | The device's messages go to LYNX's own code for the Akai Fire; `[input]` lists them with the action `device`. For a Fire whose port has another name: `extends = akai-fire` and your own `match` line. |
| `answer = needed` | With `identity`: nothing but the question is sent before the right answer came. |
| `extends` | The id (file name without `.lynxctl`) of a profile to start from. Lines after it add to that profile. `name`, `maker`, `match`, `exclude`, `identity` and `answer` are not inherited. |

### Messages

| Form | Meaning |
|---|---|
| `note N` | Note on. A note off, or a note on with velocity 0, counts as value 0 (a release). |
| `cc N` | Control change. |
| `bend` | Pitch bend, 14 bits. |
| `N-M` | A range of numbers. Element 1 is the first strip. |
| `ch C` | MIDI channel 1 to 16. In `[input]` it may be left out (any channel); in `[feedback]` it is required. |
| `ch C-D` | A range of channels instead of a range of numbers. |
| `value V` | `[input]` only: the line applies to this data value only. |

### `[input]` actions

A strip is a number from 1, or `selected` (the selected mixer track or channel). With a range the strip is the
first element's.

| Action | Does |
|---|---|
| `transport.play` | Starts playback. While playing: pauses. |
| `transport.stop` | Stops and returns to where playback started. While stopped: goes to the start. |
| `transport.record`, `transport.loop`, `transport.metronome`, `transport.tap` | Record, pattern / song mode, metronome, tap tempo. |
| `transport.rewind`, `transport.forward` | One bar back / forward. |
| `transport.jog` | A relative control moves the song position by beats. |
| `edit.undo`, `pattern.previous`, `pattern.next` | Undo; previous / next pattern. |
| `mixer.volume`, `mixer.pan` | A strip's fader and pan. |
| `mixer.mute`, `mixer.solo`, `mixer.arm`, `mixer.select` | A strip's switches (a press toggles) and selection. |
| `mixer.touch`, `master.touch` | A touch-sensitive fader is held: LYNX does not move its motor until release. |
| `master.volume` | The Master fader. |
| `mixer.bank.left`, `mixer.bank.right` | Move the bank by the group's strip count. |
| `mixer.strip.left`, `mixer.strip.right` | Move the bank by one. |
| `channel.volume`, `channel.pan`, `channel.mute`, `channel.select` | A Channel Rack channel. |
| `channel.bank.left`, `channel.bank.right` | Move the channel bank. |
| `channel.previous`, `channel.next` | Select the previous / next channel. |
| `plugin.param` | A parameter of the selected channel's instrument (strip = the knob on the page). |
| `plugin.page.left`, `plugin.page.right` | The previous / next page of parameters. |
| `pad.note` | Plays a note on the selected channels: `key=` is the first element's note. |
| `pad.step` | Toggles a step of the selected channel in the current pattern. |
| `clip.launch N scene=S` | The clip of track N in row S of the bank, as a click on its button: plays it, records into an empty slot of an armed track, stops the track on any other empty slot. |
| `scene.launch N`, `clip.stop N`, `clip.stop.all` | Plays the bank's row N; stops track N; stops all clips. |
| `session.record` | The Session Record button. |
| `clip.left`, `clip.right`, `clip.up`, `clip.down` | Move the clip bank by one track or scene; `clip.bank.left` ... `clip.bank.down` by the whole bank. |
| `pads <name>`, `pads.next` | Changes what the pads do. |
| `shift` | While it is held, the lines with `shift=on` act. Put them above the lines without. |
| `layer <name>` | Switches to a layer. |
| `ignore` | Takes the message and does nothing. For buttons LYNX has no use for: without a line they would play as notes or controllers. Lines are read top to bottom and the first match wins, so a catch-all such as `cc 0-127 ch 16 = ignore` goes last. |

Options:

| Option | Meaning |
|---|---|
| `mode=abs` | The value is the position (default). |
| `mode=sign` | Relative: bit 6 set = down, bits 0-5 = ticks (Mackie Control V-Pots, jog wheel). |
| `mode=twos` | Relative: 1-63 = up, 127-65 = down. |
| `mode=offset` | Relative: 65 and above = up, 63 and below = down. |
| `step=0.01` | Relative controls: the change per tick, as a part of the full range. |
| `pickup=on` / `off` | Soft takeover for an absolute control. On by default; off by default for `bend` (motor faders). |
| `layer=<name>` | The line applies only while this layer is active. |
| `pads=<name>` | The line applies only while the pads do this. |
| `shift=on` | The line applies only while Shift is held. |
| `scene=1` | `clip.launch`: the row in the bank, from 1. |
| `key=36` | `pad.note`: the first element's note number. |

### `[feedback]` states

`transport.play`, `transport.stop` (lit while stopped), `transport.record`, `transport.loop` (lit in pattern
mode), `transport.metronome`, `mixer.volume`, `mixer.pan`, `mixer.mute`, `mixer.solo`, `mixer.arm`,
`mixer.select`, `master.volume`, `channel.volume`, `channel.pan`, `channel.mute`, `channel.select`,
`plugin.param`, `pad.step`, `layer <name>`, `pads <name>`, `clip.state` (a slot of the bank, `scene=` as above), `clip.stop`
(lit while the track plays a clip), `scene.launch` (lit while a clip of that row plays), `session.record`.

Options:

| Option | Meaning |
|---|---|
| `on=127`, `off=0` | The values sent for a lit and a dark light (a colour index on devices with colour pads). |
| `ring=dot`, `pan`, `wrap`, `spread` | A Mackie-style encoder ring: one LED, from the centre, filled from the left, spread. |
| `layer=<name>` | Sent only while this layer is active. |
| `pads=<name>` | Sent only while the pads do this. A light no other line uses then goes out. |
| `empty=`, `filled=`, `waiting=`, `playing=`, `recording=` | `clip.state`: the value for each state, or `value@channel` on devices whose lights blink on another MIDI channel. Without them `on` for a slot with a clip, else `off`. |

A position is sent as 0 to 127, or for `bend` as 14 bits with 10 bits of resolution. LYNX sends only what
changed. A strip with nothing behind it (past the last insert) is dark and shows no text.

### `[display]`

| Key | Meaning |
|---|---|
| `write` | The message that writes text: hex bytes and the place holders `{pos}` (row × cells × width + cell × width), `{row}` and `{cell}` (both from 0) and `{text}`. |
| `width` | Characters per cell. |
| `cells` | Cells per row. |
| `row N = <text>` | What row N (from 1) shows; `layer=<name>` at the end limits it to a layer. |

Texts with one value per cell: `mixer.name`, `mixer.volume`, `mixer.pan`, `channel.name`, `channel.volume`,
`channel.pan`, `plugin.param.name`, `plugin.param.value`. Texts for the whole row: `mixer.selected.name`,
`channel.selected.name`, `plugin.name`, `layer.name`, or a fixed text in quotes.

Text is sent as plain ASCII: accented Latin letters lose their accent, other characters become `?`.

## How it fits together (for developers)

- `src/core/ControllerProfile.h`: the file's model, the parser, the library and detection by port name.
- `src/core/ControllerSession.h`: `Surface` (LYNX as a controller sees it), `Session` (one device running one
  profile), `Hub` (all devices; groups), `Claims` (the quick test on the MIDI thread), Machine Control and its `PressGuard`.
- `src/engine/ControllerIo.h`: the device side. It takes a profile's messages out of the normal MIDI path, queues
  them to the message thread and owns the output ports. `src/core/ControllerOutbox.h` sends on a thread per port.
- `src/ui/ControllerBridge.h`: the app's `Surface`. Values go through the same path as MIDI links; buttons run the
  main window's actions.
- Tests: `tests/Controller190awTests.inc` feeds device bytes into the layer and checks the calls on a fake
  `Surface` and the bytes sent back.
  `tests/ControllerProfiles190awTests.inc` does the same with each built-in profile and checks detection by
  port name. `tests/ControllerClips193aTests.inc`: clips, the device's answer, Machine Control, a device that hangs.
  `src/Round193aCtrlCheck.inc` (self-test) runs the same in the real window, with outputs that block and disappear.

The next phases of the plan (the local control API of issue #75, FL-style device scripts) use the same `Surface`.
