---
title: Shortcuts
summary: The default keyboard shortcuts of LYNX SHARE 0.1.33, by window.
status: full
---
![The Manage shortcuts window: a searchable list of actions with the keys of each](/assets/img/wiki/shortcuts.webp)

These are the default keys in 0.1.33 alpha. `Help › Shortcuts` (`F1`) shows the shortcut sheet inside the app. `Options › Manage shortcuts...` opens the editor in the picture, where you change them.

> On macOS the app shows the keys with Mac names: Ctrl is shown as ⌘ and Alt as ⌥, in menus, hints, tooltips and search boxes alike. A text that names a shortcut shows the keys you set yourself.

## Change a shortcut

1. Choose `Options › Manage shortcuts...`.
2. Type an action or a key, such as `Ctrl+L`, in the search box. The list beside it limits the search to one place, and `Changed only` shows the ones you changed.
3. Click the action.
4. Click `Change` to replace its keys, or `Add shortcut` to give it a second one, then press the new keys. `Esc` cancels.
5. If the keys are already used in the same place, a message names the other action and lets you move them.

`Remove` clears the keys of the action. `Reset to default` restores one action and `Reset all...` restores every one. Your changes are saved in `keys.json` in the settings folder (`%APPDATA%\LYNX` on Windows, `~/Library/Application Support/LYNX` on macOS, `~/.config/LYNX` on Linux). `Open keys.json` opens that file.

## Keys your system keeps

LYNX SHARE leaves the keys of macOS, GNOME and KDE Plasma to the system. Where the system takes one of FL Studio's keys, the action gets another one, the key of FL Studio for Mac where it has its own. Windows keeps every FL Studio key. Keys you set yourself stay yours, and `Manage shortcuts` warns before you give an action a key the system keeps.

| System | What changes |
|---|---|
| macOS | Quick quantize `⌥⌘Q` (Piano roll and Playlist), Stop sound `⇧⌘H`, Play or pause `⇧⌘Space`, Undo history `⌥⇧⌘H`, Export › Master `⌥⇧⌘M`. Metronome and the Piano roll's Import MIDI have no key. `⌘Q`, `⌘H`, `⌘M`, `⌘W`, `⌘Space` and `⌃⌘F` do what macOS does |
| GNOME | Browser `Shift+Alt+F8`, Touch keyboard `Shift+Alt+F7`. Capture MIDI has no key |
| KDE Plasma | `Ctrl+Shift+F4` (next empty pattern, without naming), `Ctrl+Shift+F12` (close all windows except the focused one) and `Ctrl+Shift+Alt+L` (detail view) replace `Ctrl+F4`, `Ctrl+F12` and `Ctrl+Alt+L` |

## Transport and recording

| Key | What it does |
|---|---|
| `Space` | Play, or stop and go back to where playback started |
| `Ctrl+Space` | Play or pause |
| `Shift+Space` | Play, or stop at the start of the song or pattern |
| `L`, `Ctrl+L` | Switch between Pattern mode and Song mode (Ctrl+L as in FL Studio; the Channel rack, Piano roll and Mixer use Ctrl+L for their own command) |
| `R` | Recording on or off |
| `Shift+R` | Record audio now: arms the selected insert and records |
| `Ctrl+M` | Metronome on or off |
| `Ctrl+P` | Count-in before recording on or off |
| `Ctrl+I` | Recording waits for the first note, on or off |
| `Ctrl+B` | Blend recorded notes on or off |
| `Ctrl+E` | Step edit on or off |
| `Numpad *` / `Numpad /` | Step edit: skip a step (a rest, or a longer held note) / go back a step |
| `Ctrl+H` | Stop sound (all notes off) |
| `Ctrl+T` | Typing keyboard to piano on or off |
| `Alt+Numpad *` / `Alt+Numpad /` | Jump to the next or previous song marker |

Some of these keys do something else inside an editor that has focus. In the Piano roll, `Ctrl+M` imports a MIDI file and `Ctrl+B` duplicates. In the Playlist, `Ctrl+P` is Performance mode.

## Files and editing

| Key | What it does |
|---|---|
| `Ctrl+N` | Save new version in the Pattern layout (as in FL Studio); New project in the Clip-launch and Simple layouts |
| `Ctrl+O` | Open project |
| `Ctrl+S` | Save |
| `Ctrl+Shift+S` | Save as |
| `Ctrl+Alt+S` | Save new version (every layout) |
| `Ctrl+R` | Export audio |
| `Ctrl+Shift+R` | Export an MP3 file |
| `Ctrl+Shift+M` | Export a MIDI file |
| `Ctrl+Z` | Undo. Pressed again, it redoes that step |
| `Ctrl+Alt+Z` | Undo backwards, step after step |
| `Ctrl+Y` or `Ctrl+Shift+Z` | Redo |
| `Ctrl+Alt+H` | Undo history |
| `Ctrl+F` | Search the Browser |
| `Alt+F4` | Exit, asking to save the changes first (FL Studio's Close FL Studio). In a plugin or tool window it closes that window |

## Windows

| Key | What it does |
|---|---|
| `F5` | Playlist |
| `F6` | Channel rack |
| `F7` | Piano roll |
| `F9` | Mixer |
| `Alt+F8` | Browser |
| `F8` | Plugin picker |
| `Shift+F8` | Plugin database (in the Browser) |
| `Enter` | Maximize or restore the Playlist |
| `F10` | MIDI settings |
| `F11` | Project info |
| `F12` | Close all windows (plugins, channel settings, tools) |
| `Alt+F12` | Close all plugin windows |
| `Ctrl+F12` | Close all windows except the focused one |
| `Alt+F7` | Touch keyboard |
| `Ctrl+F5` | Tempo tapper |
| `F1` | Shortcut sheet |
| `Shift+F1` | Hold it to read the full hint of the control under the mouse. Letting go changes nothing |

## Clip View and Device View

These keys work in the Clip-launch layout only.

| Key | What it does |
|---|---|
| `Ctrl+Alt+L` | Show or hide the detail view |
| `Ctrl+Alt+3` | Clip View |
| `Ctrl+Alt+4` | Device View |
| `Shift+Tab` | Switch between Clip View and Device View |
| `Left` / `Right` | Device View: select the previous, next device |
| `Del` or `Backspace` | Device View: delete the selected effect |

## Patterns

| Key | What it does |
|---|---|
| `Numpad +` / `Numpad -` | Next, previous pattern |
| `Numpad 1` to `Numpad 9` | Select pattern 1 to 9 |
| `F4` | Next empty pattern, and name it |
| `Ctrl+F4` | Next empty pattern, without naming |
| `Shift+F4` | First empty pattern, and name it |
| `F2` | Rename and color the pattern |
| `Ctrl+Shift+C` | Clone the pattern |
| `Ctrl+Shift+Ins` | Insert an empty pattern before the current one |
| `Ctrl+Shift+Del` | Delete the pattern |
| `Ctrl+Shift+Up` / `Ctrl+Shift+Down` | Move the pattern up, down |

## Channel rack

| Key | What it does |
|---|---|
| `Up` / `Down` | Select the channel above, below |
| `Shift+Up` / `Shift+Down` | Extend the selection |
| `Alt+Up` / `Alt+Down` | Move the selected channels |
| `Ctrl+A` | Select all channels |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Cut, copy, paste the selected channels' steps |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Rotate the steps left, right |
| `Alt+C` | Clone the selected channels |
| `Alt+Del` | Delete the selected channels |
| `Alt+G` | Group the selected channels |
| `Ctrl+L` | Route to free mixer track (the selected channels get free Mixer inserts) |
| `Ctrl+K` | Step graph lanes on or off |
| `1` to `0` | Mute or unmute channels 1 to 10 |
| `Ctrl+1` to `Ctrl+0` | Solo channels 1 to 10 |

## Piano roll

| Key | What it does |
|---|---|
| `P` `B` `N` `D` `T` `C` `E` `Z` `Y` | Pencil, Brush, Drum brush, Eraser, Mute, Knife, Lasso, Zoom, Listen |
| `S` | Slide notes on or off (new notes) |
| `G` / `K` | Previous, next channel |
| `H` / `J` | Previous, next channel with notes |
| `Ctrl+A` | Select all |
| `Ctrl+D` or `Esc` | Deselect |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copy, cut, paste |
| `Ctrl+B` | Duplicate |
| `Del` | Delete the selection |
| `Shift+Up` / `Shift+Down` | Move the selection a semitone |
| `Ctrl+Up` / `Ctrl+Down` | Move the selection an octave |
| `Shift+Left` / `Shift+Right` | Move the selection one grid step |
| `Up` / `Down` / `Left` / `Right` | Scroll the view. With the LYNX extra `Arrow keys move the selection without Shift (LYNX)`, and in the Clip-launch and Simple layouts, they move the selection |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Rotate the notes within the bar |
| `Backspace` | Snap off or on |
| `Ctrl+Q` | Quick quantize (starts and lengths). `⌥⌘Q` on macOS |
| `Shift+Q` | Quantize starts |
| `Ctrl+U` | Chop to the grid |
| `Ctrl+G` | Join touching notes |
| `Ctrl+L` | Legato |
| `Shift+D` | Discard lengths: the notes lose their length (FL's step notes, drawn as pills) |
| `Ctrl+P` | Porta on or off for the selection |
| `Alt+M` / `Shift+Alt+M` | Mute, unmute the selection |
| `Alt+V` | Ghost notes on or off |
| `Shift+I` | Invert the selection |
| `Shift+G` / `Alt+G` | Group, ungroup the selected notes |
| `Alt+C` | Color the selected notes with the note color |
| `Shift+C` | Select the notes of the same color |
| `Shift+N` | Chord stamp: none (single notes) |
| `Ctrl+Ins` / `Ctrl+Del` | Insert, delete space (the time selection) |
| `Ctrl+M` | Import a MIDI file |
| `Ctrl+Shift+M` | Export as a MIDI file |
| `PageUp` / `PageDown` | Zoom in, out |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom to 1, 4, 16 bars |
| `Shift+4` | Zoom to show everything |
| `Shift+5` | Zoom to the selection |
| `Shift+0` | Center the view on the playhead |

### Note tools

Each key opens the dialog of one note tool in the Piano roll.

| Key | What it does |
|---|---|
| `Alt+A` | Arpeggiate |
| `Alt+S` | Strum |
| `Alt+Y` | Flip |
| `Alt+R` | Randomize |
| `Alt+X` | Scale levels |
| `Alt+K` | Limit to a range |
| `Alt+Q` | Quantize |
| `Alt+U` | Chop |
| `Alt+F` | Flam |
| `Alt+W` | Claw machine |
| `Alt+O` | LFO |
| `Alt+L` | Articulate |
| `Alt+E` | Riff machine |
| `Alt+P` | Generate chord progression |
| `Ctrl+Alt+Y` | Run the last script again |

## Playlist

| Key | What it does |
|---|---|
| `P` `B` `D` `T` `C` `E` `Z` `Y` `S` | Pencil, Brush, Eraser, Mute, Knife, Lasso, Zoom, Listen, Slip |
| `Ctrl+A` | Select all |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copy, cut, paste |
| `Ctrl+B` | Duplicate |
| `Del` | Delete the selected clips |
| `Shift+Del` | Delete the selected clips and close the gaps |
| `Shift+Left` / `Shift+Right` | Move the selected clips one snap step left, right |
| `Shift+Up` / `Shift+Down` | Move the selected clips one track up, down |
| `Up` / `Down` | Scroll the view one track up, down |
| `Alt+Up` / `Alt+Down` | Move the selected tracks up, down (scroll the view when no track is selected) |
| `Alt+Left` / `Alt+Right` | Nudge the selected clips left, right by a fine step, without snap. `Shift+Alt` does the same |
| `Ctrl+D` | Deselect clips and time |
| `Shift+I` | Invert the selection |
| `Shift+C` | Select the clips of the selected source |
| `Shift+S` | Ripple editing on or off |
| `Backspace` | Snap off or on |
| `Alt+M` / `Shift+Alt+M` | Mute, unmute the selected clips |
| `Shift+M` | Stretch audio when resizing audio clips, on or off |
| `Ctrl+Shift+V` | Make the selected clips unique |
| `Ctrl+G` | Merge pattern clips |
| `Ctrl+Shift+G` | Merge similar pattern clips |
| `Ctrl+Alt+G` | Merge automation clips |
| `Ctrl+Shift+B` | Clone the selected Playlist tracks |
| `Ctrl+Q` | Quantize the clips' starts. `⌥⌘Q` on macOS |
| `7` / `8` | Pitch the selected audio clips one semitone down, up |
| `9` | Reverse the selected audio clips |
| `Ctrl+Ins` / `Ctrl+Del` | Insert, remove the time selection's length on all tracks |
| `Ctrl+Alt+Ins` | Slice the clips and insert space |
| `Ins` | Slice the clip under the mouse at the nearest grid line |
| `Ctrl+Alt+Home` | Resizing clips from the left, on or off |
| `Ctrl+Left` / `Ctrl+Right` | Select the previous, next time |
| `Ctrl+Enter` | Select time around the selection |
| `Alt+T` | Add a time marker |
| `Ctrl+T` | Add a marker automatically |
| `Shift+Alt+T` | Add a time signature change |
| `Shift+T` | Place loop marker |
| `Ctrl+Alt+C` | Consolidate the Playlist selection |
| `Ctrl+P` | Performance mode on or off |
| `PageUp` / `PageDown` | Zoom in, out |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom to 1, 4, 16 bars |
| `Shift+4` | Zoom to show everything |
| `Shift+5` | Zoom to the selection |
| `Shift+0` | Center the view on the playhead |

## Mixer

| Key | What it does |
|---|---|
| `Alt+Left` / `Alt+Right` | Move the selected inserts left, right |
| `F2` | Rename and color the selected insert |
| `S` | Solo the selected inserts |
| `Alt+S` | Solo the selected inserts with the inserts that feed them |
| `Ctrl+L` | Route selected channels to this track (the selected insert) |
| `Ctrl+Shift+L` | Route selected channels starting from this track (the selected insert) |
| `Alt+L` | Select the channels linked to the selected insert |
| `Del` | Delete the selected inserts. LYNX SHARE asks first |
| `Ctrl+E` | Open the audio editor |
| `Shift+E` | Open the audio editor and record |
| `Ctrl+Shift+S` | Save the selected insert's state as... (a mixer track state; outside the Mixer it is Save as) |
| `Alt+R` | Render the armed inserts to wave files |
| `Shift+Alt+R` | Render the selected inserts to wave files |

## Browser

| Key | What it does |
|---|---|
| `Up` / `Down` | Previous, next file (with preview) |
| `Shift+Up` / `Shift+Down` | Previous, next file into the selected channel |
| `Enter` | Load the file into the selected channel |
| `Left` | Close the folder, or go to the parent folder |
| `Right` | Open the folder |
| `F2` / `Shift+F3` | Previous search match |
| `F3` | Next search match |
| `Ctrl+Up` | Close every folder |

## Good to know

- While the typing keyboard piano is on, its keys play notes and most single-letter shortcuts are paused (`L` still works). Turn it off with `Ctrl+T`.
- A shortcut works either everywhere or in one window. One that belongs to a window wins over the same keys that work everywhere, while that window has focus.
- Some actions have no default key, for example the Quick-add palette. Give them one in the editor.
- In the Playlist, the keys that move clips move every clip when none is selected. The fine step of `Alt+Left` and `Alt+Right` is one pixel at the current zoom.
- LYNX SHARE's shortcuts also work while a plugin window has focus, for example `Space`. Plain letters and digits go to the plugin first, and `Esc` closes its window.

## Related

- [A tour of the window](/wiki/tour/)
- [Settings](/wiki/settings/)
- [MIDI controllers](/wiki/midi-controllers/)
- [Coming from FL Studio](/wiki/coming-from-fl-studio/)
