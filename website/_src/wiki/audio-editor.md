---
title: Audio editor
summary: Edit one piece of audio in its own window, with a selection, an Edit menu, tools, markers and its own undo, then send the result back.
status: full
glyph: win.audioEditor
---
The Audio editor shows one piece of audio as a waveform or a spectrogram. Its features follow FL Studio's Edison. You select a part, edit it, and send the result to the [Playlist](/wiki/playlist/) or to a Sampler channel. Your edits stay in the editor until you send or save them.

## Open it

| Where | What opens |
|---|---|
| `View › Audio editor` | The selected Sampler channel's sample, or an empty editor when no sample channel is selected. It has no default key; set one in the [Shortcuts](/wiki/shortcuts/) manager (`Open the audio editor`) |
| `Edit › Audio editor...` | An empty editor, to record into or to open a file |
| Channel rack, right-click a Sampler channel's name › `Edit the sample in the audio editor...` | That channel's sample |
| Sampler page, right-click the waveform › `Edit in audio editor` | That channel's sample. See [Channel settings](/wiki/channel-settings/) |
| Playlist, an audio clip's menu › `Edit sample` | The clip's sample |
| Browser, a sample's menu › `Edit in the audio editor...` | That file |
| Mixer, an insert's menu › `Audio editor (record this insert)...` | An editor set to record that insert |
| The record button's menu › `Record into the audio editor...` | An empty editor |

In the Clip-launch layout, the `Edit` button in an audio clip's Clip View opens the sample in the editor window.

## Select

1. Drag over the waveform to select a part.
2. `Shift`+click moves the nearer edge of the selection to the click.
3. `Ctrl`+click places the cursor without making a selection.
4. Double-click selects the region under the mouse. Without a region there, it selects the stretch between the markers around it, or everything.
5. `Ctrl+A` selects everything. `Esc` removes the selection.

The tools work on the selection, or on the whole audio when nothing is selected. `Cut`, `Delete`, `Trim` and `Silence` need a selection.

The wheel zooms around the mouse and `Shift`+wheel scrolls. `View › Wheel scrolls (LYNX)` swaps this: the wheel scrolls and `Ctrl`+wheel zooms.

## The Edit menu

The editor's menu button has `File`, `Format`, `Edit`, `Select`, `Tools`, `Regions`, `View`, `Snap` and `Record`. Right-click the waveform for most of the Edit items.

| Item | What it does |
|---|---|
| `Cut`, `Copy` | Cut or copy the selection |
| `Paste insert` | Inserts the clipboard at the cursor |
| `Paste replace` | Replaces the selection with the clipboard |
| `Paste mix` | Mixes the clipboard into the audio |
| `Paste stretch` | Fits the clipboard to the selection's length |
| `Delete` | Removes the selection |
| `Clear (silence)` | Makes the selection silent |
| `Trim (keep the selection)` | Keeps only the selection (`Ctrl+Del`, as in Edison) |
| `Insert silence...` | Adds silence at the cursor (`Ins`, as in Edison) |
| `Click-free (smooth) editing` | Cuts, deletes, trims, pastes and silences without clicks at their edges |

The menu also has `Paste mix (envelope)`, `Paste mix (spectral)...`, `Paste replace (drum)`, `Send the selection to a new Sampler channel` and `Delete the part after the loop`.

## Tools and the toolbar

The `Tools` menu is grouped as `Envelope`, `Amp`, `Waveform`, `Time`, `Channels`, `Synthesis`, `Scripting`, `Noise gating`, `Spectral`, `Regions` and `Analysis`. It has, among others, `Amp...`, `Normalize`, `Fade in`, `Fade out`, `Fade curve`, `Reverse`, `Time stretch / pitch shift...`, `Resample...`, `Clean up (denoise)...`, `Equalize...`, `Convolution reverb...` and `Convert to MIDI`.

The toolbar has buttons for the common edits: `Cut`, `Copy`, `Paste`, `Delete`, `Trim`, `Silence`, `Fade in`, `Fade out`, the fade curve, `Normalize`, `Amp...`, `Reverse`, `Invert`, `Center`, `Stretch...`, `Resample...`, `Marker`, `Region` and `Set loop`.

A tool with settings opens its own window with `Reset`, `Preview`, `Accept` and `Cancel`. `Accept` makes one undo step.

## Undo

The editor has its own undo list, apart from the project's. `Ctrl+Z` undoes and `Ctrl+Y` redoes the editor's steps. The `Undo history` button lists them.

When you close an editor with edits you have not sent, it asks first: `Send to channel` (or `Save as...`), `Discard` or `Cancel`.

## Send the result

The `Send` button has:

| Item | What it does |
|---|---|
| `Send to the Playlist as an audio clip` | Puts the audio on the Playlist |
| `Send to the selected channel` | Gives the audio to the selected Sampler channel |
| `Send to a new Sampler channel` | Makes a new channel with the audio |
| `Send the selection to a new Sampler channel` | The same, with the selection only |
| `Replace the sample of "..."` | Gives the audio back to the channel it came from |

`File › Save as WAV` saves it as a 16-bit, 24-bit or 32-bit float file. The drag button drags the selection, or the whole audio, to the Playlist or the Channel rack.

## Drop a file

Drop an audio file from the [Browser](/wiki/browser/) or your system on the editor. While you hold it over the waveform, the waveform is outlined and says what the drop does.

- An empty editor opens the file.
- Over audio, the file replaces it. This is one undo step, so `Ctrl+Z` brings the old audio back.
- Hold `Ctrl` while you drop to insert the file at the cursor instead.

## Keys

These work while the editor has focus.

| Key | What it does |
|---|---|
| `Space` | Play or stop |
| `R` | Record |
| `Del` | Delete the selection |
| `Ctrl+Del` | Trim: keep only the selection |
| `Ins` | Insert silence at the cursor |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Cut, copy, paste |
| `Ctrl+Z` / `Ctrl+Y` | Undo, redo |
| `Ctrl+S` | Save as WAV |
| `Home` / `End` | Cursor to the start or the end |
| `M` | Add a marker at the cursor |
| `L` | Loop the playback |
| `S` | Waveform or spectrogram |
| `E` | What the mouse edits: the waveform or an envelope |
| `C` | Click-free editing on or off |
| `F` | Zoom out full |
| `+` / `-` | Zoom in or out |
| `1` to `5` | Snap mode |
| `F2` | Sample properties |

## Related

- [Recording](/wiki/recording/)
- [Channel settings](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Undo history](/wiki/undo-history/)
