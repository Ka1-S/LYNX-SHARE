---
title: Settings
summary: Every page of the Settings window and what each setting does.
status: full
glyph: win.settings
---
![The General page of the Settings window, with the page tabs along the top](/assets/img/wiki/settings-general.webp)

The Settings window has nine pages: MIDI, Audio, General, Files, Theme, Project and Info, in FL Studio's order, then LYNX SHARE's own Ableton Link and LYNX extras. A build with the downloader adds a Downloader page. Project and Info belong to the open project and are saved with it; the other pages belong to the program. Each page has its own entry at the top of the `Options` menu.

## Change a setting

1. Open the `Options` menu and choose a page, for example `General settings...`.
2. Click another tab along the top to move to another page.
3. Change the setting. It applies at once, except the language and the interface font, which apply when LYNX SHARE restarts.
4. To start a page over, click `Reset this page` at the bottom of the window and confirm. `Undo` takes it back for a few seconds. What makes the setup yours stays: the language and the layout style, the audio and MIDI devices, the controller links and your saved theme presets. The Project, Info and Files pages have no reset.

`F10` opens the MIDI page and `F11` the Info page.

## Audio

`Options › Audio settings...`. Driver, devices, sample rate, buffer size and recording. [Audio setup](/wiki/audio-setup/) describes this page. Under `Recording`, `File format` now also offers `WAV 16-bit (the device's sample rate)`.

## MIDI

![The MIDI page: input devices, output devices with master sync, and external sync](/assets/img/wiki/settings-midi.webp)

`Options › MIDI settings...`

| Setting | What it does |
|---|---|
| Input devices | Each device can be turned off, listen to one MIDI channel only, and play a fixed channel of the Channel rack instead of the selected ones |
| `Controller type` | For each input device: `Detect automatically`, `Generic controller` or a controller profile, such as Mackie Control. The line beside it names the port that gets the lights and display |
| `MPE controller` | At the end of a device's MIDI channel list. Each note comes with its own bend, timbre and pressure. A second box sets the member channels |
| `Refresh device list` | Looks for devices again, and reads your controller profiles again |
| `Controller profiles folder` | Opens the folder for your own controller profiles (`*.lynxctl`) |
| `Send master sync` | Sends MIDI clock with Song Position Pointer, or MIDI Time Code, to an output device. `Offset (ms)` sends it later or earlier |
| `Send all notes off` | Sends all notes off to the device on init and after an export |
| `External clock sync` | LYNX SHARE follows the MIDI clock of the chosen input: tempo, start, continue, stop and position |
| `Velocity` | For notes from MIDI devices: as played, soft, hard or fixed |
| `Performance mode channel` | Notes on this channel launch Playlist clips in Performance mode |
| `Song marker jump` | Notes on this channel move the song to a marker instead of playing |
| `Pickup (takeover mode)` | A controller moves a parameter only after reaching its current value |
| `Foot pedal controls note off` | On by default: the sustain and sostenuto pedals hold notes. Off, the pedal goes to the plugins |
| `Use a game controller` | A game controller runs the transport and can be linked like a MIDI controller. Off by default |
| Links | The controller links of this project, then the global ones, with `Remove link` and `Remove all` |

## General

`Options › General settings...`

| Setting | What it does |
|---|---|
| `Layout style` | Pattern layout (default), Clip-launch layout or Simple layout |
| `Default template`, `Startup project` | The template that opens with `File › New`, and what opens at start-up: `Empty project`, `Default template` or `Last used project`. `File › Save as template...` adds your own |
| `Session clips of Live sets` | Where the session clips of an imported Live set go: the clip grid, or the Playlist after the arrangement |
| `Language`, `Interface font` | Applied at the next start. The font list shows each font in its own typeface |
| `Interface size`, `Menu spacing` | Scale of the whole interface, and compact or comfortable menus |
| `Waveforms` | Clean (the clip color) or spectral colors, optionally with stereo channels apart |
| `Note names`, `Black notes` | English, Germanic or solfège names, with sharps or flats |
| `Plugin style` | The look of the built-in plugin windows: automatic, or one style for every plugin |
| `Animations`, `Animation rate` | Interface animations, and how often the playhead and meters move |
| `Slower animation while LYNX SHARE is in the background` | Windows and macOS: while another program has the focus, the playhead and meters move at most 30 times a second (on by default; saves CPU) |
| `Draw with the GPU (Direct2D)` | Turn off if the graphics driver crashes or the screen flickers |
| Startup | Splash screen, startup sound, and looking for new plugins in the background at every start |
| Editing | Typing keyboard to piano, keeping channel editors open, remembering the seek time, looping stretched pattern clips |
| `Detach all new plugins` | On: the window of a plugin you add opens detached, on top of the panels. Off (default): it opens docked in the main window |
| `Monophonic painting in piano roll` | On: the Paint tool replaces the notes under each new note, and Shift paints over them. Off: the other way round |
| `Auto select linked modules` | Focusing a plugin window selects its mixer track. On by default |
| `Disable typing keyboard priority by default` | For plugins you add from then on. Off by default |
| `Maximum undo levels` | 25 to 1000 |
| `Manage messages` | Under `Hints and warnings`. Ticked messages are shown. Untick one to skip its question |
| Backup | How often a backup copy is saved, how many are kept per project, and `Open backup folder`. `Ask for a name and location when saving a new project (FL's Save as window)` turns the Save as window back on after `Don't show this in the future` |
| `Run plugins in a separate process` | A crashing plugin does not take LYNX SHARE down. Off by default |
| `Substitute missing plugins with LYNX SHARE equivalents` | On by default. When a project uses a third-party plugin that is not installed, LYNX SHARE's stand-in loads with matching settings where it has one. The project keeps the original plugin and uses it again once it is installed |
| `Limit the number of open plugin editors` | At most 25 plugin editor windows stay open. On by default |
| `Crash reports` | Ask after a crash or freeze (default), always send or never send |
| `Check for updates automatically` | The start-up update check, with `Check now`. When the last automatic check failed, a line under it says when and why |
| `Offline mode (no network connection at all)` | No update check, crash report upload, model download or live session, from the moment you switch it on and at every start. The window title says `(offline)`, and web links are copied instead of opening your browser. `LYNX_OFFLINE=1` or `--offline` turn it on for one run |

## Theme

`Options › Theme (colors, background)...`

| Setting | What it does |
|---|---|
| Theme box | Picks a preset. `Import...` and `Export...` read and write `.lynxtheme` files, `Save preset...` keeps the current theme, `Default theme` puts the default theme back |
| `Accent color`, `Background`, `Workspace` | The three colors of a theme. The workspace color can follow the background automatically |
| Workspace image | A PNG, JPEG or GIF behind the windows, with `Image fit`, `Image opacity` and `Darken image` |
| Startup sound | Your own sound of 30 seconds or less, or LYNX SHARE's own (`Default sound`) |

## Files

`Options › File settings (search folders)...`

| Setting | What it does |
|---|---|
| Search folders for missing samples | The Missing files window looks in these folders and their sub-folders by itself |
| Browser folders | Shown in the Browser's folder list, and also searched for missing samples |
| Plugin folders | Scanned for plugins by `Options › Scan for plugins` |

## LYNX extras

`Options › LYNX extras...`. LYNX SHARE's own additions in one place. Some that only change the look are on by default, and so are a few small additions: MIDI files dropped on the Playlist become pattern clips, the clip gain handle stays in view, new Clip-launch projects get a mixer track for every track, the Recent list and one row per plugin in the plugin lists, the MIDI preview, the Tab completion and Recent downloads in the Browser, and in the Clip-launch layout audio dropped in follows the tempo. Two that are on change the sound: stretched pattern clips loop their pattern, and in the Simple layout a dropped loop takes the tempo and key found in its audio. The rest are off. **FL-exact** turns every extra off except two that FL Studio does too, Esc closing the focused window and the start page. **Recommended** puts each one back at its default. Each switch is the same setting as in the menu or page its line names, and the line of each one on by default says so.

| Setting | What it does |
|---|---|
| `Loudness meter beside the Master (LYNX)` | Short-term and integrated loudness (LUFS) and the true peak of the Master, with a Reset button |
| `Show only used inserts` | Hides the Mixer inserts nothing uses |
| `Keep links to deleted inserts, grayed (LYNX)` | Deleting an insert keeps the links that went into it, so they can be connected again |
| `Mixer groups follow the Playlist (LYNX)` | The Mixer's groups mirror the Playlist's track groups |
| `Automation lanes` | Automation can sit in lanes under a Playlist track |
| `Ruler: song bars (LYNX)` | The Piano roll's ruler shows the bar numbers of the place in the song where the pattern plays |
| `Show a control's value next to the mouse when hovering over it (LYNX)` | The value shows beside the cursor, not only in the hint bar |
| `After loop recording, only the last pass plays` | The earlier passes stay under it, muted |
| `W shows or hides the selected device's window` | A key for the Device view |
| `Selecting a device selects its insert in the Mixer` | The Mixer follows the device picked in the Device view |
| `Use a game controller` | The same switch as on the MIDI page |
| `Drag a track header to move the track (LYNX)` | On. A plain drag on a Playlist track header moves the track. Off, only `Alt`+drag does, as in FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | On. Audio or MIDI files copied in your file manager are pasted as a drop would place them: in the Playlist, the Channel rack or the Browser |
| `Drag an effect slot onto another insert to copy it (LYNX)` | On. A slot's name dragged out of the effects panel onto a strip copies the effect with its settings |
| `Save as and Save to new project folder use the Save as window (LYNX)` | Off. A saved project's Save as uses the Save as window instead of the file dialog |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | On. With several channels selected in the Channel rack, the knob moves on each of them |
| `Knobs and mute switches of a selected channel change every selected channel (LYNX)` | Off. The same without `Shift`, also for a reset and the mute switch, as in Ableton Live's mixer |
| `Recent downloads in the Browser (LYNX)` | On. The Browser lists the audio files that arrive in your Downloads folder, each with an `Analyze` button, and a notice offers to analyse a new one. See [Browser](/wiki/browser/#recent-downloads) |
| `Audio dropped in the Clip-launch layout follows the tempo` | On. Audio dropped in the Clip-launch layout is warped to the project's tempo (Auto-warp), in the same undo step as the drop |
| `Audio dropped on the Playlist follows the tempo (Pattern layout, LYNX)` | Off. The same in the Pattern layout, where FL Studio leaves a dropped clip as it is |

## Project

![The Project page: time settings, groove and tuning, timebase and Playlist options](/assets/img/wiki/settings-project.webp)

`Options › Project settings (tempo, time signature)...`

| Setting | What it does |
|---|---|
| `Time settings` | Time division (beats per bar, steps per beat) or a traditional time signature (numerator and denominator) |
| `Tempo`, `Beats per bar` | The project's tempo and the beats in a bar |
| `Swing`, `Master pitch` | The global swing amount and the master pitch in cents |
| `Automatic crossfades` | Overlapping audio clips on a track crossfade over the overlap |
| `Default fade`, `Default crossfade` | Under `Clip fades and crossfades`: the length and shape of the fades LYNX SHARE adds (5 ms, S curve or straight) and of its crossfades (10 ms, S curve or equal power). These are your settings, not the project's |
| `Imported and dropped audio clips get a fade in and out (LYNX)`, `Recorded audio clips get a fade in and out (LYNX)`, `A cut gives both pieces a fade at the cut (LYNX)` | Off by default, as FL Studio has none of them. They are also in LYNX extras |
| `Crossfade at a cut` | No crossfade, or one left of the cut, right of it or centred on it |
| `FL's (no fades)` | Turns every switch off and puts the lengths and shapes back |
| `Comp crossfade` | The crossfade length used when comping takes, in milliseconds |
| `Play truncated notes in clips` | A note that starts before a pattern clip plays from the clip's start |
| `Fast declick for cut groups` | Faster ramping when cut groups cut notes |
| `Panning law` | Circular (center at 0 dB, +3 dB on the side panned to) or Triangular (the louder side keeps its level). For Mixer inserts and Sampler channels |

## Customize

The `Customize` window is not a Settings page. Right-click the toolbar and choose `Customize toolbar...`, or right-click a Playlist track header and choose `Track header elements...`.

| Tab | What it does |
|---|---|
| `Toolbar` | Which toolbar panels show, their order and widths, and your own toolbar presets |
| `Pinned actions` | The commands you pinned to the toolbar from the command palette |
| `Track header` | The controls the linked Playlist track headers show, and volume as a fader or a knob |
| `Menus` | Pick a main menu or a right-click menu, then hide, move or color its items and add separators. `Reset this menu` and `Reset all menus` go back. A hidden item still works from the command palette and its shortcut |

## Info

`Options › Project info...`. Title, author, genre, web link and comments of the project, and `Show this page when the project is opened`. The foot shows when the project was created and the working time.

## Where LYNX keeps caches

LYNX SHARE keeps some work on disk so that the next play or open is quicker. These files can be deleted at any time. They are made again when needed, and no project depends on them, except one case noted below.

| What | Where | Size |
|---|---|---|
| Stretched copies of samples (made when you change tempo or pitch) | A folder named `LYNX-cache` in the system's temporary folder | Trimmed to 3/4 of 1 GB when it is over 1 GB, oldest first |
| Decoded copies of samples that are not WAV, for fast playback | The same `LYNX-cache` folder | Trimmed to 3/4 of 2 GB when it is over 2 GB, oldest first |
| Waveform pictures (`wavecache`) | Cache folder of LYNX SHARE (below) | At most 600 files; the oldest go first |
| Plugin pictures for the plugin list (`plugin-thumbs`) | Cache folder of LYNX SHARE | Small |
| Sound taken out of a video, M4A / AAC decoded to WAV, and ADR beeps (`video-audio`, `adr`) | Cache folder of LYNX SHARE | No limit |

The cache folder of LYNX SHARE is `~/.cache/LYNX` on Linux (or under `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` on macOS, and the `LYNX` settings folder on Windows (`%APPDATA%\LYNX`).

The trimming runs once per session, in the background. Leftover temporary files in the stretch cache that are older than an hour are removed too.

Take care with one case: when you send a video's sound to the Playlist, the project points to the extracted WAV in `video-audio`. Do not empty that folder while a project uses it. `File › Collect all and save` copies such files into the project.

## Clean up a project

These commands remove files of a project, and they ask first:

| Command | What it does |
|---|---|
| `File › Delete unused recordings and save...` | Deletes the takes of this project in its `Audio/Recorded` folder that no channel or clip uses, then saves. They go to the trash when the system has one. Save the project first. When you close a project that has takes it will not use, LYNX SHARE asks the same |
| `Tools › Macros › Purge unused audio clips` | Removes the audio clips that are not placed on any Playlist track |
| `File › Collect all and save` | Copies the files from outside the project's folder into it, and saves |

Backups and autosaves are in the `autosave` folder of the settings folder. LYNX SHARE rotates them by itself.

If a save is interrupted, a hidden file named like `.<project>_temp<letters>.lynx` can stay next to the project. It is a partial copy. If the project itself opens fine, you can delete it.

## Good to know

- The timebase is fixed at 960 ticks per quarter note. Projects from FL Studio are converted to it.
- Time signature changes along the song are not on the Project page. Add a time signature marker on the Playlist ruler.
- `Run plugins in a separate process` applies to plugins opened from then on. Reopen the project to move the others.
- The update settings are absent in the Microsoft Store version, because the Store updates it.
- Shortcuts are in `Options › Manage shortcuts...`, not on a Settings page.
- Some switches are in menus, not in this window. `Low latency while recording` is in the recording options menu beside the record button and in the Mixer's `Disk recording` menu. `Keyboard style` is in the Piano roll's View menu.
- The plugin database is a folder, `Plugin database` in the `LYNX` folder of your documents. You can arrange it in the file manager.

## Related

- [Audio setup](/wiki/audio-setup/)
- [MIDI controllers](/wiki/midi-controllers/)
- [Shortcuts](/wiki/shortcuts/)
- [Plugins](/wiki/plugins/)
- [Layouts](/wiki/layouts/)
