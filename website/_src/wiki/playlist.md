---
title: Playlist
summary: Arrange pattern, audio and automation clips on tracks to build the song.
status: full
glyph: win.playlist
---
![The Playlist with clips on tracks](/assets/img/playlist.webp)

The Playlist is where patterns become a song. It holds three kinds of clips on its tracks: pattern clips, audio clips and automation clips. Press `F5` to show or hide it, and `Enter` to maximize or restore it.

The transport has two modes. Pattern mode plays the current pattern in a loop. Song mode plays the Playlist. Press `L` to switch.

## Place a pattern in the song

1. Press `F5` to show the Playlist.
2. In the Picker panel, click a pattern. The Picker lists the patterns, audio and automation of the project, and the one you click becomes the clip source.
3. Press `P` for the Pencil.
4. Click on a track to place the clip. Keep the button down and drag to position it.
5. Press `B` for the Brush and drag along a track to paint clips end to end.
6. Press `L` for Song mode, then `Space` to play.

Audio files can be dragged from the [Browser](/wiki/browser/) onto the Playlist. `Ctrl+V` also pastes audio or MIDI files you copied in Explorer, Finder or a Linux file manager, at the playhead on the selected track (`Ctrl+V pastes files copied in the file manager (LYNX)`, on by default). `File › Import › Audio file...` places files there too.

## Tools

![The Playlist's toolbar with the arrangement box, the tools and the snap box](/assets/img/wiki/playlist-tools.webp)

The letters work while the typing keyboard piano (`Ctrl+T`) is off.

| Tool | Key | What it does |
|---|---|---|
| Pencil | `P` | Click places the Picker's clip |
| Brush | `B` | Drag paints clips end to end |
| Eraser | `D` | Click or drag deletes |
| Mute | `T` | Click or drag mutes or unmutes clips |
| Knife | `C` | Drag a line to cut across clips, click cuts at that point |
| Lasso | `E` | Drag draws a selection box. `Shift` adds, or takes out when the first clip it meets is selected |
| Zoom | `Z` | Click zooms in, drag a range to zoom to it, right-click zooms out |
| Listen | `Y` | Click or drag plays from that point |
| Slip | `S` | Drag slides the clip's content inside the clip |

## Working with clips

- Drag a clip to move it. `Shift`+drag makes a copy.
- Drag a clip's end to resize it. Dragging the start trims it while the content stays in place.
- Right-click deletes a clip. `Ctrl`+drag selects. In the Pattern layout `Ctrl`+click selects a clip alone and `Ctrl+Shift`+click adds it to the selection or takes it out, as in FL Studio 2026. The Clip-launch and Simple layouts keep `Ctrl`+click for that.
- Double-click a clip to open it.
- The button at a clip's top left opens the clip menu (make unique, rename and color, chop, and for audio: pitch, fit to tempo, reverse).
- An audio clip's menu follows FL Studio's layout in two columns. The left column has the `Audio clip` section (`Preview`, `Muted`, `Rename and color...`, `Change color...`, `Random color`, `Change icon...`, `Select source channel`, `Channel settings`, `Make unique`, `Select all similar clips`, `Delete`, `Properties...`) and the `Region` section (`Select region`, `Chop`). The right column has `Sample` (`Make unique as sample`, `Edit sample`, `Extract stems from sample`, `Detect tempo`, `Fit to tempo`), `Automation` (`Automate › Panning` or `Volume`, `Crossfade with`) and `Fades` (`Reset fades`). LYNX SHARE's own items, such as `Split here`, `Reverse`, `Normalize` and `Convert to MIDI`, come last, below a line.
- `Automate › Panning` or `Volume` makes an automation clip as long as the audio clip, on its track, for the channel's Levels adjustment pan or volume.
- Hold `Alt` while dragging to ignore the snap.
- Audio clips have fade handles and a clip gain you drag up or down. Right-click a fade handle for its menu, with `Create crossfade`. Right-click the gain handle for `Reset gain` and `Normalize`.
- `Shift+M` switches Stretch: resizing an audio clip then stretches the audio instead of cutting it.
- To hold a point of the audio in place while you stretch, right-click the STRETCH button and turn on `Stretch from the song position (LYNX)`. Put the song position inside the clip: a pin shows it on the strip under the clip's title. Drag a beat on that strip to the grid line you want, on either side of the pin, or turn the wheel over it.
- Zoomed in until an audio clip shows its samples, the line through its middle steps back so the wave reads on its own. `Playlist › View › Middle line over audio clips` has FL Studio's line and no line too.
- `Shift+Left` and `Shift+Right` move the selected clips one snap step, `Shift+Up` and `Shift+Down` one track. `Alt+Left` and `Alt+Right` move them one screen pixel at the current zoom, without snap. With no clip selected, all clips move.
- `Make unique as sample` in an audio clip's menu gives the clip a new file that holds what it played, with its pitch, stretch and reverse already in the audio.
- An audio clip with warp markers shows them as small flags on its top edge. Drag a flag sideways to move the marker.

### When Auto-warp picks the wrong tempo

Auto-warp reads the tempo from the file name first (`loop_140bpm.wav`), else from the audio. From the audio alone it can land on a related tempo instead of the right one: half or double (70 instead of 140 BPM), or two thirds or three halves (a shuffle read as straight). The clip then plays twice as fast, half as fast or out of step. To fix it, open the clip in the Audio editor (`Edit sample` in the clip's menu), turn on `Warp markers › Show warp markers` in its menu, and right-click the warp lane above the wave at the first downbeat. The same commands are in `Warp markers`:

- `Warp from here (start at … BPM)` warps again, starting from the project's tempo. Set the project's tempo to the loop's real tempo first when you know it.
- `Warp … BPM from here` sets the markers straight at the project's tempo, with no analysis. Use it for a loop played to a click.
- `Warp as …-bar loop` fits the whole file to that many bars. Use it for a loop that is exactly 1, 2, 4 or 8 bars long.
- `Set 1.1.1 here` moves the bar's start to the marker when the tempo is right but the clip starts half a beat off.

`Remove all warp markers` and `Ctrl+Z` take the clip back to how it was.

## Edit and Select menus

The Playlist's menu has an `Edit` and a `Select` submenu. `Edit` holds the clip commands: cut, copy and paste, `Shift left`, `Shift right`, `Shift up`, `Shift down`, `Make unique`, `Make unique as sample`, `Insert space`, `Delete space`, the merge commands and the fade options. `Select` has `Select by selected source` (`Shift+C`), `Invert selection` (`Shift+I`), `Deselect` (`Ctrl+D`), the muted and the overlapping clips, and `Magic lasso`. With `Magic lasso` on, move the mouse in a loop around clips, without pressing a button, to select them.

## Tracks

In a track's header, click selects, `Ctrl`+click adds or removes, `Shift`+click selects a range and right-click opens the track menu. `Shift`+wheel moves the track up or down. The track's light mutes it (click) or solos it (`Ctrl`+click or right-click). Drag the divider between two tracks to resize one, or `Shift`+drag to resize all.

A plain drag on a track header moves the track up or down, with its group; dragged right or left it goes into or out of a group. This is `Drag a track header to move the track (LYNX)` in Settings › LYNX extras, on by default. FL Studio does nothing on that drag, and with the extra off only `Alt`+drag moves a track. `Alt+Up` and `Alt+Down` move the selected tracks.

With `Link Playlist tracks to mixer tracks` on, a track's mute and its mixer track's switch go together: muting one mutes the other, so both always show the same state.

`View` in the Playlist's menu chooses what the track headers show: `Show controls on audio tracks`, `Show levels on audio tracks` and `Show levels on instrument tracks`.

`Track mode` in the track menu makes a track `Unassigned`, an `Audio track` or an `Instrument track`, as in FL Studio. `Audio track` lists `New mixer track(s)` first and then every mixer insert by number and name. The pick applies to all selected tracks. `Instrument track` has `Use existing channel`, `More plugins...` and the Channel rack's list of instruments.

The `+` at the top left of the track headers opens the same choices for a new track: `Add audio track`, `More plugins...` and the instruments. A right click on `+` adds an audio track at once.

## Pattern Blocks

With `Pattern blocks (current project)` on in the Playlist's menu, a section under the tracks has one row per pattern. There, the Pencil places one block and drags it along its row, the Brush paints blocks and the Eraser deletes them. Right-click erases with any tool.

## Ruler, loop and markers

- Click the ruler to set the song position.
- Right-drag, `Ctrl`+drag or double-click-drag on the ruler makes a time selection, which is also the loop. `Shift`+drag moves it.
- `Ctrl+Ins` inserts the time selection's length across all tracks, `Ctrl+Del` removes it.
- `Alt+T` adds a marker. Click a marker to jump to it.
- `Ctrl`+wheel zooms, `Alt`+wheel changes the track height.
- The strip above the ruler shows the whole song. Drag it to scroll, or drag its window's edges to zoom. A plain click there does nothing, so a click meant for the ruler can't move the view.

### File markers in audio clips

A WAV file can carry markers that another program put in it, such as cue points, named regions, a loop and tempo information. LYNX SHARE reads them when the file is a `.wav`:

- **Cue points** show as small flags on the top of the audio clip with a thin line down the clip: orange for a marker, blue for the start of a region and a darker blue for its end. Their names come from the file. Point at a flag and the hint bar names it.
- **Regions** are cue points with a length. Right-click the clip and open `Region › Select region`: the list has `Full` and every cue point by its name, and choosing one selects that part of the clip.
- `Copy file markers to the Playlist` in the clip's menu adds the file's markers to the Playlist's own markers (`Alt+T` adds one by hand).
- The file's **loop** (the first one in its `smpl` chunk) becomes the sample's loop. Its **tempo** information (the `acid` beats) and FL's slice count are read as well.

When you export a WAV, the export window's `Tempo information`, `Loop markers` and `Playlist markers` boxes write them back into the file: the Playlist markers as cue points with their names, the loop, and the tempo. See [Exporting](/wiki/exporting/).

What is not read: markers in other file types (AIFF, FLAC, MP3 and so on), in WAV files whose name does not end in `.wav`, or in 64-bit WAV (RF64) files; and the broadcast time reference and `iXML` data. Such files play, but without their markers.

## Automation

Right-click a knob or fader and choose `Create automation clip`. The clip appears on the Playlist. With the Pencil, drag its points, and click on the curve to add one. Automation lanes under tracks are optional and off by default. See [Automation](/wiki/automation/).

Right-click a point for its menu. Its `Mode` list has FL Studio's 13 curve modes for the segment that ends at that point: `Smooth`, `Hold`, three single curves, three double curves, `Half sine`, `Stairs`, `Smooth stairs`, `Pulse` and `Wave`. A new point takes the mode used last. Modes are read from and written to .flp files.

## Arrangements

The arrangement box in the toolbar switches between arrangements. A project can have several.

## Keys

| Command | Key | What it does |
|---|---|---|
| Select all | `Ctrl+A` | Selects every clip |
| Copy, cut, paste | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copies, cuts or pastes clips |
| Duplicate | `Ctrl+B` | Duplicates the selection |
| Delete | `Del` | Deletes the selected clips |
| Ripple delete | `Shift+Del` | Deletes the selected clips and closes the gaps |
| Ripple editing | `Shift+S` | Turns ripple editing on or off |
| Mute, unmute | `Alt+M` / `Shift+Alt+M` | Mutes or unmutes the selected clips |
| Shift clips | `Shift+Left` / `Shift+Right` | Moves the selected clips one snap step |
| Shift to another track | `Shift+Up` / `Shift+Down` | Moves the selected clips one track |
| Nudge clips | `Alt+Left` / `Alt+Right` | Moves the selected clips one screen pixel, without snap |
| Move tracks | `Alt+Up` / `Alt+Down` | Moves the selected tracks up or down |
| Slice | `Ins` | Slices the clip under the mouse at the nearest grid line |
| Make unique | `Ctrl+Shift+V` | Makes the selected clips unique |
| Merge | `Ctrl+G` | Merges pattern clips |
| Stretch | `Shift+M` | Switches Stretch for resizing audio clips |
| Insert time | `Ctrl+Ins` | Inserts the time selection's length across all tracks |
| Delete time | `Ctrl+Del` | Removes the time selection across all tracks |
| Add marker | `Alt+T` | Adds a marker |
| Zoom | `PageUp` / `PageDown` | Zooms in or out |
| Zoom to fit | `Shift+4` | Zooms to show everything |
| Maximize | `Enter` | Maximizes or restores the Playlist |

## Good to know

- The Playlist is heard only in Song mode. In Pattern mode, `Space` plays the current pattern, whatever is on the tracks.
- `View › Layout › Clip-launch (Ableton Live)` adds a grid of clips and scenes next to the Playlist. It is optional. See [Layouts](/wiki/layouts/).
- With several overlapping automation clips on one control, the choice of which one plays can differ from FL Studio's (0.1.25 release notes).
- As in FL Studio, a pattern plays from one clip at a time. When a later clip of the same pattern starts, on any track, the earlier clip starts no more notes from there. Clips of different patterns play together. This holds in new projects and FL Studio projects. A .lynx project saved before 0.1.27 keeps playing every clip in full.
- A tempo moved by a linked MIDI controller does not resize audio clips.
- On Linux, video needs FFmpeg.

## Related

- [Channel rack](/wiki/channel-rack/)
- [Automation](/wiki/automation/)
- [Recording](/wiki/recording/)
- [Exporting](/wiki/exporting/)
- [Layouts](/wiki/layouts/)
- [Stretch and warp modes](/wiki/stretch-and-warp-modes/)
