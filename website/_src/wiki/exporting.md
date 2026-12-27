---
title: Exporting
summary: Render the song to audio, stems or MIDI, or save it for another DAW.
status: full
glyph: tb.export
---
![The export window with WAV selected: range, tail and files on the left, format on the right, mix options below](/assets/img/wiki/export.webp)

Everything that leaves LYNX SHARE goes through `File › Export`. The audio formats (WAV, MP3, OGG, FLAC, AIFF and M4A) share one export window. MIDI, FL Studio projects, Ableton Live sets, DAWproject files and zipped projects have their own entries in the same menu. The export window's `MID` format writes the notes as a MIDI file, alone or beside the audio (`Also save`), and `File › Export › MIDI file...` opens the window with `MID` chosen.

## Export the song as a WAV

1. Choose `File › Export › Wave file...`.
2. Leave `Range` on `Song (Playlist)` and `Files` on `One file (the mix)`.
3. Pick a `Bit depth`: 16 bits, 24 bits or 32 bits (float).
4. Set `Tail` to `Leave remainder` so reverbs and releases ring out after the last bar.
5. Click `Export...`, choose a name and a folder, and wait for the render.
6. When it is done, LYNX SHARE reports where the file went and its peak level.

`Ctrl+R` opens the window with the format you exported last. `Ctrl+Shift+R` opens it on MP3.

## What to render

| Setting | What it does |
|---|---|
| `Range` | `Song (Playlist)`, `Current pattern` or `Playlist selection` |
| `Play` | How many times the range plays in the file, from `Once` to 16 times |
| `Tail` | `Cut remainder` stops exactly at the end. `Leave remainder` lets the sound ring out. `Wrap remainder` mixes the tail into the start, for loops |
| `Longest tail` | 3, 6, 12 or 30 seconds. The tail stops earlier when the sound has faded out |
| `Files` | One file, or stems (see below) |

## Output format

The buttons choose the format. M4A is offered only where the system has an AAC encoder: on Windows and macOS, not on Linux. `Also save` writes other formats from the same render, with the same name.

| Format | Options |
|---|---|
| WAV | `Bit depth`: 16 bits, 24 bits or 32 bits (float). `Dither`: `Off`, `TPDF` or `TPDF + noise shaping` |
| MP3 | `Bitrate`, constant |
| OGG | Bitrate |
| FLAC | `Bit depth`, `Compression` from `0 (fastest)` to `8 (smallest)`, `Dither`. Lossless at every level |
| AIFF | `Bit depth`: 16 bits or 24 bits. `Dither` |
| M4A | `Bitrate`: 96, 128, 160 or 192 kbps. AAC, written by the system's encoder |

`Sample rate` and `Channels` apply to every format. `Channels` is `Stereo`, `Mono (both sides mixed)`, `Mono (left only)` or `Mono (right only)`.

## Mix options

| Setting | What it does |
|---|---|
| `Normalize (peak to 0 dB)` | Raises or lowers the whole file so its loudest peak reaches full scale |
| `Master effects` | Off: the Master insert's effects are bypassed |
| `Insert effects` | Off: the effects of the other inserts are bypassed |
| `HQ for all plugins` | Plugins use their render quality. Off: the export uses the playback quality |
| `Plugin warm-up` | Third-party plugins process a moment of silence before the export starts |
| `Disable maximum polyphony` | Lifts the channels' voice limit, so no note is cut |
| `Trim the delay compensation's silence` | Removes the silence that plugin latency compensation adds at the start |
| `Tempo information`, `Loop markers`, `Playlist markers` | WAV only: store the tempo, the loop and the Playlist's markers in the file |
| `Show the file(s) when complete` | Opens the file manager on the result |

## Export quality: what can sound different from playback

An export renders faster than real time, and with `HQ for all plugins` on (the default) some built-in plugins switch to a finer render mode, as they do in FL Studio. The file can then differ a little from what you heard while playing. These are the ones that change:

| Plugin | In the export |
|---|---|
| Sampler, audio clips, Slicex | 32-point sinc interpolation instead of the `Resampling quality` setting (24-point by default) |
| Sytrus (also inside Vocodex) | The patch's render oversampling and finer tables: most patches run 8 times oversampled |
| 3x Osc | FL Studio's HQ render: anti-aliased oscillators render several phase-offset copies |
| Fruity Granulizer | 32-point sinc instead of 24-point |
| Wave Traveller | A 256-tap sinc instead of a 6-point curve |
| Ogun | Quality 4, whatever the patch is set to |
| Love Philter | Twice oversampled, with finer steps |
| Fast Dist, Fruit Kick's distortion, Fruity WaveShaper | The interpolating shaper curve; WaveShaper's HQ switch is forced on |

With `HQ for all plugins` off, the export uses the playback quality of all of these, so the file matches what you heard. A real-time export (through hardware) always plays at playback quality.

Some things change in every export, whatever `HQ for all plugins` says:

- Sawer, SimSynth, Drumaxx and PoiZone render in FL Studio's own steps of one tick of the project's PPQ, as FL Studio's render does. While you play, they follow the audio buffer.
- LYNX SoundFont and the video's audio wait for their files to finish loading, so nothing is left out at the start.
- Samplers that keep their pitch while stretched get a pitch shifter for every voice at once, so no note starts late.

## Dither

`Dither` adds a tiny noise before the samples are rounded to 16 or 24 bits. It turns the rounding error, which would follow the music and can sound like a gritty buzz on quiet fades, into a steady hiss far below the music.

| Choice | What it does |
|---|---|
| `Off` | The samples are only rounded. Choose it when the file goes on to another program that works at a higher depth |
| `TPDF` | Triangular noise of ±1 step of the last bit, the standard dither. The hiss is flat across the spectrum |
| `TPDF + noise shaping` | The same noise, with the rounding error pushed toward the highest frequencies, where the ear is least sensitive. It is the default |

Dither applies only to 16- and 24-bit WAV, FLAC and AIFF. 32-bit float files keep every value exactly, and MP3, OGG and M4A encoders do their own rounding. The dither noise always starts the same way, so two exports of the same song are identical.

## Resampling quality

A sample played at another pitch, or at a sample rate other than its own, has to be read between its stored values. `Settings › Audio › Resampling quality` picks how, as FL Studio's setting does: `2-point linear` and `6-point Hermite` are the cheapest, the `sinc` choices are cleaner, and the more points, the less aliasing at high pitches but the more CPU. The default, 24-point sinc, is FL Studio's. From 64 points up the CPU cost grows a lot while playing.

The setting is for playback. With `HQ for all plugins` on, an export uses 32-point sinc, as FL Studio's render does. With it off, the export uses the setting.

## Stems and tracks

![The export window set to FLAC with one file per mixer insert, nine files in total](/assets/img/wiki/export-flac-stems.webp)

`Files` has three stem modes:

- `One per mixer insert (stems)`: a file for each insert that gets sound.
- `One per channel (stems)`: a file for each channel that plays.
- `One per channel, instruments only (no sends or buses)`.

Tick `Also the full mix` to get the mix next to the stems. The line at the bottom shows how many files will be written.

When the song has sections in the Sections lane, `One file per section` cuts it at the sections and names each file after its section. With stems, each section gets its own set. The button beside it (`All` at first) opens the list of sections: untick the ones you don't want as files. The ticks are saved with the project. To choose the names yourself, put `$section` in the file name: `$section` alone gives `Rain.wav` and `Door.wav`, and a second section called Rain becomes `Rain 2.wav`. With `Video (MP4)` ticked, each section also gets its own video. A section without a video clip gets none, and the message at the end names it. With `Tail` at `Leave remainder`, a section's sound rings out past its end, and its video runs on just as long, into the picture of the next section. Choose `Cut remainder` for a video that ends exactly with its section.

`File › Export › All playlist tracks` and `All playlist track groups` write one file per Playlist track or per group. In the Mixer's menu, `Disk recording › Render armed tracks to wave file(s)...` (`Alt+R`) opens the export window for the armed inserts only.

## Convert many files at once

`Tools › Convert audio files...` turns audio files or whole folders into WAV, AIFF, FLAC, MP3, OGG or M4A, without a project. M4A is there on Windows and macOS only.

1. Drop files or folders on the window, or use `Add files...`.
2. Choose the format under `Convert to`, and whether the new files go `Next to each source file` or `Into one folder`.
3. Click `Convert`.

The source files are never changed, and no existing file is replaced: under `Name taken` you choose between `Add a number` and `Skip the file`. `Keep tags, markers and loops` takes them along where the new format can hold them. `Level`, `Silence at the ends` and `Fade in and out` change nothing until you set them.

A file that can't be converted says why in the list. In the Browser, right-click a file or folder and choose `Convert...`.

## Other entries of the Export menu

| Command | Key | What it does |
|---|---|---|
| `MIDI file...` | `Ctrl+Shift+M` | Writes the notes as a standard MIDI file (`.mid`) |
| `Master...` | `Ctrl+Alt+M` | Renders the project and masters it to a loudness target in LUFS, on your computer |
| `Zipped loop package...` | none | The project and every sample it uses in one `.zip`, as FL Studio's zipped loop package |
| `Project data files...` | none | Copies every file the project uses to a folder you choose; the project keeps using its own files |
| `FL Studio project...` | none | An `.flp`, or a zipped loop package with every sample |
| `Ableton Live set (.als)...` | none | A set for Live 12 or Live 11 |
| `DAWproject (.dawproject)...` | none | A project for Bitwig Studio, Studio One, Cubase and other apps that read DAWproject |
| `For other apps...` | none | One folder with stems, MIDI files, a Live set, an FL Studio project, the mixdown and a README, zipped if you want |
| `Project bones...` | none | Channel and effect presets and scores, in a folder |

## Exporting to FL Studio, Ableton Live and DAWproject

The `.flp` is an FL Studio 2026 project. Samplers, audio clips, FL Studio's own generators and effects, third-party plugins, patterns, the Playlist, the Mixer and automation go over with their settings. For the things FL Studio does not have, you choose between `Render them to audio (sounds the same)` and `Use the nearest FL plugin (stays editable, may sound different)`. With the second choice, LYNX-only instruments are left out. Modulators that follow the song position become automation clips: a synced LFO becomes FL Studio's clip LFO, and steps, random sources and macros become points. Followers, envelopes, keytrack and velocity are left out. A report lists what was rendered, replaced or left out. Details are in [Coming from FL Studio](/wiki/coming-from-fl-studio/).

The `.als` holds a MIDI track per channel, audio tracks, groups, returns, sends, racks and Drum Racks, VST2 and VST3 plugins with their state, markers, and volume, pan and tempo automation. LYNX SHARE's own instruments and effects are not converted, though their tracks and notes are kept. Helix is the exception: it becomes Live's Wavetable. Automation of effect parameters and insert-to-insert routes are dropped. Details are in [Coming from Ableton Live](/wiki/coming-from-ableton/).

The `.dawproject` holds tracks, folders, clips, notes, audio with its warp markers, automation, tempo, markers, the mixer with sends, and VST3, VST2 and CLAP plugins with their state. LYNX SHARE's own instruments and effects are written so that LYNX SHARE can open them again. The clip grid, other arrangements and some per-note details are left out, and a report lists them.

`File › Save a copy as FL Studio Mobile project (.flm)...` writes an `.flm` for FL Studio Mobile and copies the samples into a `<name> Samples` folder beside it. Before it saves, a window lists what the copy loses, as `File › Save a copy for an older LYNX...` does. The `.flm` keeps the notes and patterns (FL Studio Mobile has one pattern per track), the tempo, beats per bar, key and chord set, the mixer's levels, panning, mute, solo and sends to buses, FL Studio Mobile's own instruments (MiniSynth, SuperSaw, GMSynth and Transistor Bass, and FL Studio's MiniSynth and Transistor Bass), drum samplers as a drum kit, Layers as a rack with several instruments, every Pocket (FLM) effect with its mix, and audio clips with their level, pan, pitch and reverse. It also writes the DW Sampler (with its zones) and 3x Osc, and automation clips of mixer level and pan, of the Pocket (FLM) effects and of the DW Sampler's and GMSynth's own values. Other instruments (for now including FL Studio Mobile's Slicer and SoundFont Player) keep their notes on FL Studio Mobile's MiniSynth, and effects without an FLM module and automation of other targets, such as the synths' own knobs and third-party plugins, are left out; all of it is listed.

## Good to know

- `Dither` is grayed out for MP3, OGG, M4A and 32-bit WAV, and the tempo and marker options are grayed out for every format but WAV.
- With `Playlist selection` and no selection in the Playlist, the whole song is rendered. The window warns you.
- If the Master insert is muted, the window warns that the file will be silent.
- `Video (MP4)` under `Also save` appears only when the project has a video on a track that is on, and it needs FFmpeg. It writes your video tracks as the video window shows them, with the mix as their sound: the upper track first, black where there is no clip. The sound of the video files themselves is left out, as when LYNX SHARE plays. To use it, right-click the clip and choose `Extract the sound to an audio clip`. With `Song (Playlist)` the video goes on to the end of its last clip, in silence once the music is over. It is not written for a single pattern, stems or a real-time export; the window says so beside the tick.
- `Render through the hardware in real time` appears only when the project has an active hardware insert. That export takes as long as the song.
- Overs: 16-bit and 24-bit files and MP3, OGG and M4A cut any sample above full scale (0 dBFS) to full scale, which can sound harsh. A 32-bit float WAV keeps the overs, so it can be turned down later without damage. See [Headroom and overs](/wiki/mixer/#headroom-and-overs).
- Null tests: two exports of the same project are identical, sample for sample. Fruity Reeverb 2 adds a constant of 10⁻²⁰ (about −400 dB) inside its tank to keep its tail from slowing the CPU (denormal numbers), so in a silent part a null against another render can show a residue that small. It is far below anything a file can hold.
- Render to audio, where an insert is bounced to an audio clip, plays about 5 dB louder than the insert it replaces in this version.
- To move a project to another computer, `File › Collect all and save` copies the samples and recordings from outside the project's folder into it (`File › Always collect and save` does it on every save), and `File › Export › Zipped loop package...` puts the project and every file it uses in one `.zip`.

## Related

- [File formats](/wiki/file-formats/)
- [Command line](/wiki/command-line/)
- [Coming from FL Studio](/wiki/coming-from-fl-studio/)
- [Coming from Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
