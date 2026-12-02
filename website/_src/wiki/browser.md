---
title: Browser
summary: Find and preview samples, presets and plugins, and drag them into the project.
status: full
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

The right-click menu of a sample also has `Send to the Playlist as an audio clip`, `Open in new sampler channel`, `Open in new Fruity Granulizer channel`, `Open in new Fruity Slicer channel` and `Open in new Slicex channel`.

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
