---
title: Browser
summary: Find and preview samples, presets and plugins, and drag them into the project.
status: full
glyph: win.browser
---
![The Browser on the left with its three tabs, the search box, the folder tree and the preview strip](/assets/img/wiki/browser-tree.webp)

The Browser lists your sample folders, the contents of the current project and the plugins LYNX SHARE knows. Press `Alt+F8` to show or hide it. `F8` alone opens the plugin picker, a separate full-screen view of every instrument and effect.

## Load a sample into the project

1. Press `Alt+F8` to show the Browser.
2. In the `ALL` tab, click a folder to open it.
3. Click an audio file to hear it. `Up` and `Down` step through the files and preview each one.
4. Drag the file onto the [Channel rack](/wiki/channel-rack/) to get a new channel with the sample, or right-click it and choose `Open in a new channel`.
5. Or drag the file onto the [Playlist](/wiki/playlist/) to get an audio clip.

## Tabs

| Tab | Shows |
|---|---|
| ALL | The current project, the Plugin database and every sample folder |
| PROJECT | Only what the current project uses: patterns, effects, generators, automation, audio files |
| STARRED | The files and folders you starred (right-click, then `Starred`) |

## Browse and preview

- Click a folder to open or close it. Right-click it for a menu (collapse all, show in the file manager).
- Click an audio file to hear it. The preview strip under the list shows its waveform. Click the strip to hear the file again, or drag from it as if it were the file.
- The panel above the preview strip shows the selected file's date, size and path.
- Every audio file LYNX SHARE can load is listed: WAV, AIFF, FLAC, OGG, Opus, WebM / Matroska audio, MP3, WavPack, M4A and AAC. The `Audio` filter and the File types menu use the same list.

## Use a sample

| Action | What it does |
|---|---|
| Double-click | Previews the file again, as in FL Studio. It adds a new channel with the sample with the LYNX extra `Double-click a sample in the Browser to add it to a new channel (LYNX)`, and always in the Clip-launch layout |
| Right-click › `Open in a new channel` | New channel with the sample |
| Drag to the Channel rack | New channel, or drop on a row to load it there |
| Drag to the Playlist | Audio clip |
| `Enter` | Loads the file into the selected channel |
| `Shift+Up` / `Shift+Down` | Steps to the previous or next file and loads it into the selected channel |

The last one lets you audition different samples in place while the pattern plays.

The right-click menu of a sample also has `Send to the Playlist as an audio clip`, `Open in new sampler channel`, `Open in new Fruity Granulizer channel`, `Open in new Fruity Slicer channel`, `Open in new Slicex channel` and `Analyse sample...` (below).

## Other file types

- **Project**: double-click opens it.
- **MIDI file**: double-click opens it as a project.
- **SoundFont or SFZ**: click previews it, double-click makes a LYNX Soundfont channel (or loads it into the selected one). For a `.sf2` or `.sf3`, right-click › `Open in DirectWave` opens the preset as a new DirectWave channel and `Send to the selected DirectWave` loads it into the selected DirectWave channel.
- **DirectWave, GigaStudio or Kontakt instrument** (`.dwp`, `.dwb`, `.gig`, unprotected `.nki`): double-click, or right-click › `Open in a new channel`, makes a DirectWave channel with it, and `Send to the selected channel` loads it into the selected DirectWave channel. A `.gig` with several instruments asks which one. Protected Kontakt libraries are refused.
- **Mixer preset**: double-click loads it onto the selected Mixer inserts, or drag it onto an insert.
- **Effect preset**: drag it onto a Mixer insert.

## Plugin database

The Plugin database entry lists LYNX SHARE's built-in instruments and effects and the installed plugins. `Shift+F8` jumps to it.

- Double-click an instrument to add it as a new channel, or drag it onto the Channel rack.
- Double-click an effect to add it to the selected [Mixer](/wiki/mixer/) insert, or drag it onto an insert or an effect slot.
- Right-click a plugin and choose `Rename...` to rename it. This has no key by default: `F2` is FL Studio's key for the previous search match.
- Right-click a plugin and choose `Move to folder` to sort plugins into folders. The Mixer's slot menu and the Channel rack's add menu then list each top folder.

## Analyse a sample

![The Analyse sample panel: a loop's tempo, key, length in bars and loudness, with buttons to use them in the project](/assets/img/wiki/analyse-sample.webp)

`Tools › Analyse sample...` opens a panel that reads an audio file and tells you how to use it in the project. It also opens from a sample's right-click menu in the Browser, the menu of an audio clip in the Playlist, a Channel rack channel's menu, and the `Analyze` button of a recent download. Drop a file or a link on the panel, or click `Open file...`.

| Row | What it shows |
|---|---|
| `Tempo` | The tempo in BPM and how sure the reading is, from the file's tempo data, its name or its audio. ÷2 and ×2 fix a reading at half or double speed |
| `Key` | The key with its Camelot code and its relative key, and the key and scale to set in NewTone or Auto-Tune |
| `Length` | The length in bars at the project's tempo and at the file's own tempo |
| `Loudness` | The integrated loudness (LUFS) and the true peak |

- `Use in project` sets the project's tempo and key to the sample's (the ticked ones; one undo step each).
- `Fit to the project tempo` warps the clip to the project's tempo at its own pitch (Auto-warp). A file is first added to the Playlist.
- Drag the waveform to the Playlist or the Channel rack, or use `Send to Playlist`, `Edit in the audio editor...`, `Notes...` (Convert to MIDI) and, for a Playlist clip, `Stems...`.

The analysis runs in the background and is remembered for each file, so opening it again shows the values at once.

## Recent downloads

The `Recent downloads` entry, after the Plugin database, lists the audio files that arrived in your Downloads folder in the last 30 days, newest first, and the files saved by `Get audio from a link...`. Unfinished downloads are left out. Point at a file and click `Analyze` to open it in the analysis panel.

The folder is watched only after you open the entry for the first time, with the system's change notifications. When a new audio file arrives, a notice offers to analyse it. Right-click the entry for `Open the Downloads folder`, `Open LYNX's Downloaded folder`, `Get audio from a link...` and `Hide Recent downloads (Settings › LYNX extras)`. The switch is `Recent downloads in the Browser (LYNX)` in the LYNX extras, on by default.

## Get audio from a link

`Tools › Get audio from a link...`, the `Get from a link` field of the analysis panel, or a link dropped on the panel, saves a file from the web in `Documents/LYNX/Downloaded`, lists it under Recent downloads and analyses it.

- It takes direct links to audio files (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` and the other audio types) and Internet Archive items, where it picks the item's first original audio file.
- Anything else is refused: download it with your browser instead, and LYNX SHARE lists it under Recent downloads.
- A file that turns out not to be audio is deleted. Nothing is fetched in offline mode, and nothing is overwritten.

Only fetch and use audio you have the rights to: you are responsible for it and for following the site's terms.

## The PROJECT tab

Patterns listed here can be clicked to make them the current pattern, double-clicked to open them in the [Piano roll](/wiki/piano-roll/), or dragged into the Playlist. The current project section also lists the undo history: click a step to go back to it.

## Search

Press `Ctrl+F` to put the cursor in the search box. It searches the selected folder (or every folder) and below. In the PROJECT tab it searches the project's items.

All words must match. The box also takes `OR`, a minus sign to exclude a word, and `*` wildcards:

```
kick -loop
snare OR clap
hat*.wav
```

The folders are indexed in the background. `Refresh search index` in the Browser's menu rebuilds the index.

## Your own folders

Use `Add folder` in the Browser's folder list to add a folder of samples, projects or SoundFonts. `Options › File settings (search folders)` has the search folders.

## Keys

The arrow keys, `Enter`, `F2` and `F3` need the Browser to have focus.

| Command | Key | What it does |
|---|---|---|
| Show Browser | `Alt+F8` | Shows or hides the Browser |
| Plugin picker | `F8` | Opens the full-screen plugin picker |
| Plugin database | `Shift+F8` | Jumps to the Plugin database entry |
| Search | `Ctrl+F` | Puts the cursor in the search box |
| Step and preview | `Up` / `Down` | Selects the previous or next file and plays it |
| Close folder | `Left` | Closes a folder or goes to its parent |
| Open folder | `Right` | Opens a folder |
| Load | `Enter` | Loads the file into the selected channel |
| Step and load | `Shift+Up` / `Shift+Down` | Steps to the previous or next file and loads it into the selected channel |
| Previous search match | `F2` / `Shift+F3` | Selects the previous item that matches the search |
| Next search match | `F3` | Selects the next item that matches the search |
| Collapse structure | `Ctrl+Up` | Closes every folder |

## Good to know

- Removing a folder from the list does not delete it from the disk.
- `F8` and `Alt+F8` are different things. `F8` is the plugin picker, `Alt+F8` is the Browser.
- Search results come from an index built in the background. `Refresh search index` in the Browser's menu rebuilds it.
- `Enter` loads the file into the selected channel. A double click on a sample only previews it, unless the LYNX extra `Double-click a sample in the Browser to add it to a new channel (LYNX)` is on (the Clip-launch layout always adds it).

## Related

- [Channel rack](/wiki/channel-rack/)
- [Third-party plugins](/wiki/plugins/)
- [File formats](/wiki/file-formats/)
- [Undo history](/wiki/undo-history/)
- [Instruments and effects](/instruments-and-effects/)
