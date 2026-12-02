---
title: Coming from FL Studio
summary: First steps, what maps to what, opening .flp and .flm projects, and exporting back.
status: full
---
LYNX SHARE keeps the workflow you know: a Channel rack, patterns, a Playlist and a Mixer, on the same keys. It opens `.flp` projects directly and can write one back.

LYNX SHARE is an independent program. It is not affiliated with, endorsed or sponsored by Image-Line, and it contains no Image-Line code. FL Studio is a registered trademark of Image-Line Software.

## Your first steps

1. **Pick the layout.** The first time LYNX SHARE starts, a welcome card asks where you are coming from. Click `FL Studio`: you get the Pattern layout, the default, with the Channel Rack, Piano roll, Playlist and Mixer. Skip on the card does the same.
2. **Open a project.** Open one of your `.flp` projects (below), or click steps in the Channel Rack to make a beat.
3. **Find your plugins.** LYNX SHARE scans the usual plugin folders in the background. For a folder of your own, open `Options › Plugin manager...`, click `Plugin folders...`, add it and click `Find new plugins`.

What is different from FL Studio:

- FL Studio's own plugins play on engines LYNX SHARE recreated, each with a quality level (below). FL Studio itself is not needed to open a `.flp`.
- LYNX SHARE's own additions that change what keys, clicks or files do are off until you switch them on in `Options › LYNX extras...`; the ones that only change the look are on, and the page's **FL-exact** button turns them all off.
- Two more layouts work on the same project: Clip-launch (a clip grid with scenes) and Simple (one window with tracks, loops and quick recording).
- An [online session](/learn/online-session/) puts up to 4 people in one project, live.

## Open a .flp project

1. Choose `File › Open...` (`Ctrl+O`) and pick the `.flp`.
2. LYNX SHARE resolves the project's plugins and samples, then opens it. The title shows "(imported from FL Studio)".
3. Choose `Help › Last FL Studio import report` to read what was approximated, left out or not found.
4. Choose `Help › Missing files...` to see the missing samples and plugins.
5. Choose `File › Save`. It asks where to write a `.lynx` file. The `.flp` itself is never written.

## What maps to what

| In FL Studio | In LYNX SHARE |
|---|---|
| Playlist, Channel rack, Piano roll, Mixer | Same names, on `F5`, `F6`, `F7` and `F9` |
| Plugin picker | `F8` |
| Browser | `Alt+F8` |
| Pattern / Song mode | `L` |
| Undo | `Ctrl+Z` undoes, or redoes after an undo. `Ctrl+Alt+Z` undoes backwards |
| Save new version | `Ctrl+N` (as in FL Studio) or `Ctrl+Alt+S` |
| Export | `Ctrl+R`, MP3 on `Ctrl+Shift+R`, MIDI on `Ctrl+Shift+M` |
| Mixer inserts, sends and sidechain | The same, with up to 25 effect slots per insert (10 by default) |
| Fruity Wrapper | Third-party plugins are hosted directly, see [Third-party plugins](/wiki/plugins/) |
| Native generators and effects | Play on engines LYNX SHARE recreated, see below |
| `.flp` project file | `.lynx` project file |

`Help › Shortcuts` lists every key.

## What is imported

- Channels, samples, patterns, slide and porta notes, every arrangement, markers, time-signature changes, automation and controller links.
- The Mixer: routing, levels, sidechains, track EQ and native effects with their saved settings.
- Third-party VST3, VST2 and CLAP plugins inside Fruity Wrapper: replaced by the same plugin installed on your computer, with its saved state.

## FL Studio native plugins

FL Studio's own generators and effects are not loaded. LYNX SHARE plays them on engines it recreated, and each one has a quality level:

| Level | Meaning |
|---|---|
| Exact | Bit-identical to the original on every state tested |
| Near-exact | Bit-identical on most states, the rest differ below about -100 dB |
| Close | The same algorithm, within -60 dB of the original on almost all tested states |
| Approximate | The saved settings are mapped onto a LYNX SHARE built-in synth or effect |
| Placeholder | The state is kept and the plugin is silent or passes audio through |

The level of every engine, and what each one still lacks, is in [PLUGINS.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGINS.md). See also [Built-in instruments and effects](/wiki/built-in/).

## What needs your own FL Studio installation

Opening a `.flp` works without FL Studio installed. An installation on the same computer adds two things:

- FL Studio's factory samples and its plugin database, so samples and plugins are found without a scan.
- The built-in waves, samples, impulses and tables some engines need (FL Keys, Soundgoodizer, Maximus and the others marked with a dagger in PLUGINS.md). They are read from your installation at run time and are not shipped with LYNX SHARE. Without FL Studio, these engines play LYNX SHARE's own data sets instead (FL Keys plays its own "Rhodes", "Grand Piano" and "Roto Organ"), so they sound close to the original but not the same. FL Studio's factory presets, FL Keys' "mda Piano", the rack compressor types of Harmless and Harmor and Soundgoodizer's presets A to D still need the installation.

On Linux, LYNX SHARE looks for a Windows FL Studio under Wine. On macOS the app bundle is looked for, but this is untested. If your installation is not found, for example on a Windows drive mounted on Linux, pick its folder under `FL Studio folder` in `Options › File settings (search folders)...`.

## Export back to .flp

1. Choose `File › Export › FL Studio project...`.
2. Pick `FL Studio project (.flp)` or `Zipped loop package (.zip, with every sample)`.
3. Choose what happens to things FL Studio does not have: render them to audio (sounds the same), or use the nearest FL plugin (stays editable, may sound different, and LYNX-only instruments are left out).

The file is an FL Studio 2026 project. Samplers, audio clips, FL's own generators and effects, third-party plugins (inside Fruity Wrapper), patterns, the Playlist, the Mixer and automation go over with their settings. A report lists what went over exactly and what was rendered, replaced or left out.

## FL Studio Mobile (.flm)

`File › Open...` also takes `.flm` projects. The import is partial.

- Imported: tempo, time signature, one mixer insert per FLM channel, one Playlist track per lane, patterns (each loop pass as a clip), audio clips with offset and pitch, drum kits, DW Sampler and `.dwp` programs and the Slicer (on FLM's own engines), the MiniSynth, Transistor Bass, 3x Osc, GMSynth and SuperSaw instruments, FLM's effects (as Pocket effects), the automation of level, pan, mute, solo, pitch bend, sends and instrument parameters, and the chord sets and key locker.
- Not imported: FLM's other instruments, which play the built-in synth.
- Samples are searched next to the `.flm` and in FL Studio's copy of the FLM resources. A `.dwp` that is not found plays a stand-in.

## Good to know

- FLEX packs are encrypted and are never opened. A FLEX channel gets a synth patch chosen by its preset name.
- On a `.flp` export, modulators that follow the song position become automation clips (a synced LFO becomes FL Studio's clip LFO). Followers, envelopes, keytrack and velocity are left out, and the export report says so.
- The import report lists what was approximated by the built-in synth, what had no equivalent, which plugins were found or are not installed, which effects were left out or partly reproduced, and how many samples are missing.
- A third-party effect that is not installed is replaced by a LYNX SHARE effect with the same role. The original stays in the project.

## Related

- [Built-in instruments and effects](/wiki/built-in/)
- [Third-party plugins](/wiki/plugins/)
- [File formats](/wiki/file-formats/)
- [Shortcuts](/wiki/shortcuts/)
- [What only LYNX SHARE does with FL settings](/why/#fl-settings)
- [Learn: tutorials](/learn/)
