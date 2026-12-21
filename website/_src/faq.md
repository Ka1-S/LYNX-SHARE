---
title: FAQ
summary: Short answers to what newcomers ask about LYNX SHARE.
status: full
---
## Is LYNX SHARE free?

Yes. It is free software under the GNU Affero General Public License v3.0 (AGPL-3.0). You may use, study, modify and redistribute it. Anyone who distributes a modified version must publish its source code under the same license.

## Which systems does it run on?

Windows 10 and 11 (64-bit), macOS 11 or newer (Apple Silicon and Intel) and Linux x86_64 or arm64 with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 or newer; arm64 also on a Raspberry Pi 4 or 5 with a 64-bit OS). The files are on the [download page](/download/).

## Is this FL Studio, or made by Image-Line?

No. LYNX SHARE is an independent program. Its default layout works the way FL Studio does, next to a Clip-launch layout in the style of Ableton Live and a Simple layout in the style of BandLab and FL Studio Mobile. FL Studio's behavior and file format were studied clean-room, no Image-Line code was copied, and LYNX SHARE is not affiliated with Image-Line.

## Does it open my FL Studio projects, and what is lost?

`File › Open...` reads `.flp` files, and FL Studio's zipped loop packages (`.zip`): channels, samples, patterns, arrangements, automation, the Mixer and third-party plugins you have installed. FL Studio's native plugins play on recreated engines, most of them exact or near-exact and a few approximate. FLEX packs are never opened. An import report lists what was approximated or left out. See [Coming from FL Studio](/wiki/coming-from-fl-studio/).

## Does it open Ableton Live sets?

Yes, sets saved by Live 11 and 12 (`.als`): tracks, clips, mixer settings, automation and VST2 or VST3 plugins. Racks and Drum Racks come in with their chains and macros, many of Live's own effects and instruments (EQ Eight, Compressor, Reverb, Auto Filter, Simpler, Drift and more) become LYNX SHARE's own, and the others are dropped and listed in the import report. Live's groove files (`.agr`) open in the Groove Pool. See [Coming from Ableton Live](/wiki/coming-from-ableton/).

## Does it open FL Studio Mobile projects?

Partly. A `.flm` opens with its arrangement, samples, drum kits, DW Sampler and DirectWave programs, the Slicer, the MiniSynth, Transistor Bass, 3x Osc, GMSynth and SuperSaw instruments, FL Studio Mobile's effects, its automation and its chord sets. Other instruments play the built-in synth.

## Can I send a project back to FL Studio or Live?

Yes. `File › Export › FL Studio project...` writes a `.flp`, `File › Export › Ableton Live set (.als)...` writes a set for Live 12 or Live 11, and `File › Export › DAWproject (.dawproject)...` writes a file that Bitwig, Studio One, Cubase and other apps open. `File › Export › Zipped loop package...` writes the `.flp` zipped with its samples. `File › Save a copy as FL Studio Mobile project (.flm)...` writes a copy for FL Studio Mobile, with its samples in a folder beside it, and `File › Export › MIDI file...` writes the notes as a `.mid`. What the other program does not have is rendered to audio or left out, and a report says which. The limits are on the [File formats](/wiki/file-formats/) page.

Coming from Bitwig Studio? LYNX SHARE does not open Bitwig's own `.bwproject` files. Export a DAWproject from Bitwig and open that, and go back with `File › Export › DAWproject (.dawproject)...`.

## Do my VST plugins work?

VST3 and CLAP plugins load on every system. VST2 loads on Windows and Linux, Audio Units on macOS and LV2 on Linux. On Windows, 32-bit VST2 and VST3 plugins run through a bridge. See [Plugins](/wiki/plugins/).

JSFX scripts, REAPER's effect and instrument format, run on every system too; 31 free scripts come with LYNX SHARE.

## Is it stable?

It is a beta. It opens, plays and exports whole projects, but it is not yet a replacement for the DAW you rely on every day. Save often and report what breaks.

## Why does Windows or macOS warn when I open it?

The Windows executable is not code-signed yet, so SmartScreen may warn: click `More info`, then `Run anyway`. The macOS app is not notarized by Apple: right-click it and choose `Open` the first time. The steps are on the [Troubleshooting](/wiki/troubleshooting/) page.

## Does it send any data?

There is no telemetry, analytics, account or license check. By itself LYNX SHARE makes one connection: a few seconds after start-up it asks GitHub for the newest version number, which you can switch off on the first start or in `Settings › General › Updates`. Everything else goes online only when you ask for it: a crash report you agree to send, the stem model download, or a live online session. LYNX only contacts github.com for the downloader of Get from a link once you installed it (GitHub and website builds only). The [privacy policy](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md) lists every address it contacts. The one exception you can choose is Count sessions (Settings › General › Crash reports, off by default): an anonymous count of how sessions end, with no ID.

## How do updates arrive?

When a newer version exists, a bar under the toolbar offers `Update`. The Windows installer version installs it over itself. The portable and macOS versions save the new file to your Downloads folder. The Linux AppImage updates through AppImageUpdate or Gear Lever. The Microsoft Store version is updated by the Store and has no `Update` button. Release notes are on the [updates page](/updates/).

## Which languages does the interface have?

Fifteen: English, Simplified Chinese, Traditional Chinese, Dutch, French, German, Indonesian, Italian, Japanese, Korean, Polish, Brazilian Portuguese, Russian, Spanish and Turkish.

## How do I report a bug or contribute?

Open an issue at [github.com/Ka1-S/LYNX-SHARE/issues](https://github.com/Ka1-S/LYNX-SHARE/issues), or use `Help › Report a problem...` inside the program. The source code is in the same repository, and pull requests from contributors have been merged in past releases.

## What are the three layouts?

LYNX SHARE has three ways of working in one program, and `View › Layout style` switches between them at any time without changing the project. The Pattern layout, the default, is the FL Studio workflow: Channel rack, Piano roll, Playlist and Mixer. The Clip-launch layout, in the style of Ableton Live, adds a grid of clips and scenes, a Session mixer and the clip and device views. The Simple layout mixes BandLab's approachable one-window style with FL Studio Mobile's way of working: tracks and a timeline, loops, pads and quick recording, which makes it a good place for a first song. At the first start LYNX SHARE asks where you are coming from and opens the matching layout. See [Layouts](/wiki/layouts/) and [Simple layout](/wiki/simple-layout/).

## Will an update change how my projects sound?

No, not on purpose. When one of LYNX SHARE's effects is refitted to sound closer to the plugin it is modeled on, the new behavior is a switch (`Law: Classic | Measured`): new instances use it, and projects and presets saved earlier keep the old one. Only real fixes, such as a limiter that went over its ceiling, change a saved project, and the release notes list them.

## Can I use FL Studio's own plugins in LYNX SHARE?

Yes, through the FL Studio plugin that comes with FL Studio. FL Studio installs itself as a plugin too: `FL Studio VSTi` and `FL Studio VSTi (Multi)` (VST2) on Windows, and an Audio Unit on macOS. Put it on a channel in LYNX SHARE and FL Studio runs inside it, with its Channel rack, Patcher, Sytrus, Harmor and the other plugins your FL Studio license covers. It needs FL Studio installed and your own license. LYNX SHARE does not load FL Studio's plugin files directly, because they are made to run only inside FL Studio. If an older version of LYNX SHARE listed the FL Studio plugin as `Failed to load`, right-click it in `Options › Plugin manager...` and choose `Try again (scan this file now)`.

## Does it open GarageBand, BandLab, LMMS, DAWproject or tracker files?

Yes. `File › Open...` reads DAWproject files (`.dawproject`) with their tracks, folders, clips, automation, mixer and plugins, and can write them back. GarageBand projects (`.band`, from GarageBand 10 or GarageBand for iOS) and BandLab projects downloaded by Cakewalk or Sonar (`.blx`) open as Simple-layout tracks with their regions, tempo, key and mix; their instrument sounds are not stored in a readable form, so instrument tracks play LYNX SHARE's built-in synth and drums. Sampler instruments also open: DirectWave programs (`.dwp`, `.dwb`), `.gig` instruments, unprotected Kontakt `.nki` instruments, Decent Sampler presets (`.dspreset`), Logic EXS24 instruments (`.exs`) and Kontakt's `.ncw` samples, and a SoundFont preset can open as a DirectWave program.

LMMS 1.2 and 1.3 projects (`.mmp`, `.mmpz`) open with their Song Editor tracks, patterns, the Beat/Bassline editor, sample tracks, automation and the FX mixer with its sends. TripleOscillator plays on 3x Osc, AudioFileProcessor on the Sampler, Kicker on LYNX Kick and Sf2 Player on LYNX Soundfont; other LMMS instruments and most LMMS effects are listed in the import report.

Tracker modules (`.mod`, `.xm`, `.s3m`, `.it`) open too: their instruments become Sampler channels with their samples, the song becomes patterns in the Playlist with its tempo changes, and `View › Tracker` edits the notes. Volume and pan changes, slides, vibrato and arpeggios come in as the channel's events or the notes' pitch curves, and what is left out is listed in the import report.

## Does it work without an internet connection?

Yes. LYNX SHARE starts and works fully offline, also in a sandbox without network access such as `firejail --net=none`, with nothing waiting for the network. The plugin scan never uses the internet: it reads the plugin files on your computer and looks only at files that are new or changed since the last scan. Third-party plugins are other programs and may try to connect by themselves, for example to check their license. For sandboxes and packagers, the environment variable `LYNX_OFFLINE=1` or the `--offline` option turns off every connection of LYNX SHARE's own.

## Can I use LYNX SHARE's own effects in another DAW?

Yes. The LYNX plugin pack has 39 of LYNX SHARE's own effects and instruments, from Facet EQ to LYNX Model, as plugins for other DAWs on Windows, macOS and Linux: every one in a single CLAP file, and a short list also as VST3 and, on Linux, LV2. It is a separate, optional download (`LYNX-Plugins`) on the [releases page](https://github.com/Ka1-S/LYNX-SHARE/releases). FL Studio's native plugins that LYNX SHARE recreates are not in it. See [Plugins](/wiki/plugins/#lynx-s-own-plugins-in-other-daws).

## Can several people work on one project?

Yes. `File › Online session` sends a project to a friend as one file with its samples, or starts a live session for up to four people who edit the same project at once, end-to-end encrypted. The host decides what each guest may change, and can share plugins with guests who do not have them. See [Online sessions](/wiki/online-sessions/) and the [tutorial](/learn/online-session/).

## Does it work with a screen reader?

Not yet. LYNX SHARE is not usable with a screen reader such as NVDA, Narrator or JAWS, today. VoiceOver on macOS has not been tested. On Linux no screen reader can reach LYNX SHARE at all yet: the toolkit it is built on does not talk to AT-SPI. We would rather say so than let you find out.

What a screen reader can reach on Windows: some of the standard controls of the main window, such as buttons, check boxes, sliders and boxes. Fewer than half of them have a readable name; the others are announced by an internal identifier. The tool buttons report whether they are selected.

What it cannot reach: the working content. The Channel rack rows, the Playlist clips, the Mixer strips, the Piano roll notes and most knobs are drawn by the program itself and are not described to the screen reader. LYNX SHARE also does not announce the transport, recording or errors. So a core task such as opening a project, picking a channel and hearing its name cannot be done with a screen reader. On Linux the toolkit LYNX SHARE uses has no screen-reader support yet, so Orca sees nothing.

What may help meanwhile: `Help › Search actions...` finds a command by typing its name, and [Shortcuts](/wiki/shortcuts/) lists the keys. `Options › General settings...` has `Interface size` for low vision. This is not a replacement for screen-reader support.

Naming the controls and describing the Channel rack and the Mixer is still to be done, so please do not count on it yet. If you work with a screen reader and want to help us test, open an [issue on GitHub](https://github.com/Ka1-S/LYNX-SHARE/issues/new/choose).

## Why does Windows Firewall ask to let LYNX SHARE use the network?

Most often a third-party plugin asks, not LYNX SHARE. Some plugins start a small network service of their own for their license or account; this was seen with PACE / iLok-protected plugins and with sonible's. The plugin runs inside LYNX SHARE, or inside the LYNX SHARE process that scans it, so Windows names LYNX SHARE.

Choosing `Cancel` does not affect LYNX SHARE, but the plugin's own online features may then not work. LYNX SHARE's own remote-control port listens on this computer only (127.0.0.1). Ableton Link is the one feature of LYNX SHARE's own that uses your local network: when you switch it on, allow private networks so it finds other Link apps.
