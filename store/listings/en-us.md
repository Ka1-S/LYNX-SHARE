# Store listing — English (en-us)

<!-- Format (all files in store/listings/): every "## <Section>" below is read by scripts/store-listing-csv.py, which
     fills Partner Center's exported listing CSV. Sections: Title, Short description, Description, What's new,
     Features (numbered list, ≤ 20, each ≤ 200 characters), Search terms (bullet list, ≤ 7, no other products' names —
     Store policy 10.1), Screenshot captions (bullet list "file — caption", ≤ 200 characters each). Limits: Description
     ≤ 10,000 characters, What's new ≤ 1,500. Shared fields (URLs, copyright, requirements) are in common.md. -->

## Title

LYNX SHARE

## Short description

Free, open-source DAW with three layouts in one program: FL Studio-style patterns (Channel Rack, Piano Roll, Playlist, Mixer), Ableton Live-style clip launching, and a simple one-window mode in the style of BandLab and FL Studio Mobile. Opens .flp (also zipped), .als, .flm, .dawproject, GarageBand .band and BandLab .blx projects, tracker modules and MIDI files, and exports .flp, .als, .dawproject, .flm and MIDI files.

## Description

LYNX SHARE is a free, open-source digital audio workstation for making beats and songs. It has three layouts in one
program, and you can switch between them at any time without changing the project:

• FL Studio-style patterns (the default): a step-sequencer Channel Rack, patterns, a Piano Roll, a Playlist with
arrangements and a Mixer with inserts, sends and sidechain.
• Clip launching in the style of Ableton Live: a grid of clips and scenes, a Session mixer, and clip and device views.
• A Simple layout that mixes BandLab's approachable one-window style with FL Studio Mobile's way of working: tracks
and a timeline, loops, pads and quick recording, with a guided first song.

The first start asks where you are coming from and opens the matching layout.

It is built to stay light and fast.

• Lightweight: a lock-free audio engine that spreads channels and mixer tracks across your CPU cores, skips idle
channels and streams long audio from disk.
• Complete: more than 100 built-in instruments and effects — synths (wavetable, FM and LYNX Model's physical models
of mallet instruments), drum machines, samplers, EQs, compressors, limiters, reverbs, delays, pitch correction,
visualizers and more — plus modulators (LFOs, envelope followers, step sequencers and more) for any knob.
• Your plugins: hosts VST3, CLAP and VST2 instruments and effects, each optionally in its own sandbox process so a
crashing plugin cannot take your session down.
• Your projects: opens FL Studio projects (.flp, also zipped) with their patterns, notes, mixer, automation and samples; opens and
saves Ableton Live 11/12 sets (.als), Session clips included; opens and saves DAWproject files (.dawproject) for
Bitwig, Studio One, Cubase and other apps; exports .flp back to FL Studio, saves .flm copies for FL Studio Mobile and exports MIDI files; imports FL Studio Mobile projects (.flm,
partial), GarageBand projects (.band, partial), BandLab projects (.blx, partial) and MIDI files. DirectWave, SoundFont, GigaStudio (.gig) and unprotected Kontakt (.nki) instruments open as DirectWave channels, and a video file can go on the Playlist and be exported with the mix. LYNX SHARE does not open Bitwig's own .bwproject files: export a DAWproject from Bitwig.
• Tracker modules: .mod, .xm, .s3m and .it files open with their samples, patterns and tempo, and a built-in tracker
edits the notes.
• Arrange faster: a Sections lane for whole song parts, track clips with their own notes, hide or deactivate tracks to
save CPU, a command search for every action, and two projects open side by side with copy and paste between them.
• Make music together: send a project as one file, or edit it live with up to three friends, end-to-end encrypted.
• Audio editing: ARA 2 plugins such as Melodyne work on audio clips in place, a polyphonic note editor moves and
retunes single notes inside chords, and audio converts to MIDI.
• Low latency: ASIO (including LYNX SHARE's own ASIO driver for any device), WASAPI shared and exclusive modes.
• Record audio and MIDI (MPE too), edit audio, automate anything, render to WAV, FLAC, MP3, OGG, AIFF, M4A or stems.
• Works offline: no account, and nothing goes online until you say so.
• Interface in 15 languages: English, Portuguese (Brazil), Spanish, French, German, Italian, Dutch, Polish, Russian, Turkish, Indonesian, Japanese, Korean and Chinese (Simplified and Traditional).

No account, no subscription, no ads and no telemetry. LYNX SHARE is free software (GNU AGPL-3.0); the source code is on
GitHub.

LYNX SHARE is an independent project, not affiliated with or endorsed by Image-Line or Ableton. FL Studio and FL
Studio Mobile are trademarks of Image-Line Software; Ableton and Live are trademarks of Ableton AG. Other product
names are trademarks of their respective owners.

LYNX SHARE is in beta: expect a few rough edges, and please report problems on GitHub.

## What's new

LYNX SHARE 0.1.33 is a feature release. The FL Studio native plugins that needed FL Studio's own data now play without FL Studio installed, and the native effects get factory presets. New: pinned Playlist tracks, Master and return rows, stretch markers on audio clips, M4A and AAC samples, SoundFont, .gig and unprotected Kontakt .nki instruments in DirectWave, FL Studio's Save as window and its effects switch on every Mixer strip, effects dragged from one insert to another, armed inserts that record without an input, and a menu editor. Saving and tempo changes on warped audio no longer freeze the window, and stopped projects use less CPU. Imported FL Studio projects play their automation at FL Studio's timing. The first project opened after updating rebuilds its cached audio once. Online sessions now tell you when the other side uses 0.1.32, and opening Helix's window no longer overwrites memory. Exports with EQUO now sound exactly like playback.

LYNX SHARE 0.1.32 is a quality release. Saving on a full disk no longer destroys the project; exported .flp files no longer play as DC in FL Studio (export again .flp files made with 0.1.31, 0.1.31.1 or 0.1.31.2); .als exports no longer crash Live; tempo-synced CLAP plugins now follow the song. Everyone in an Online session should update. Also: FL Studio's Plugin options tab for 3x Osc, DX10, Granulizer and BeepMap, continuous scrolling, up to 25 mixer slots, fixes for reported issues and work by three contributors.

## Features

1. Three layouts in one program: FL Studio-style patterns by default, Ableton Live-style clip launching, or a Simple layout in the style of BandLab and FL Studio Mobile
2. Opens FL Studio (.flp and zipped), Ableton Live (.als), FL Studio Mobile (.flm), DAWproject, GarageBand, BandLab and MIDI; saves .flp, .als, .dawproject and .flm copies and MIDI files
3. 100+ built-in instruments and effects
4. Hosts VST3, CLAP and VST2 plugins, optionally sandboxed in their own process
5. Low-latency audio: ASIO, WASAPI shared and exclusive
6. Multi-core engine that uses less CPU and memory than FL Studio on its own demo songs (measured on one PC)
7. Audio and MIDI recording, audio editor, automation clips
8. Export to WAV, FLAC, MP3, OGG, AIFF, M4A and stems
9. Interface in 15 languages, including Japanese, Korean and Chinese
10. Free and open source (AGPL-3.0): no account, no ads, no telemetry
11. ARA 2 plugin hosting, a polyphonic note editor and audio-to-MIDI conversion
12. Opens tracker modules (.mod, .xm, .s3m, .it) and edits notes in a built-in tracker
13. LYNX Model: physical models of marimba, vibraphone, xylophone, glockenspiel, tubular bells and kalimba
14. Modulators for any knob: LFO, envelope follower, ADSR, steps, random, macro, keytrack and velocity
15. Sections lane, hide and deactivate tracks, and a search that finds every command
16. Online sessions: edit a project live with up to three friends, end-to-end encrypted
17. Works offline: no account, and no connection until you allow it

## Search terms

- DAW
- music production
- beat maker
- music studio
- audio editor
- MIDI sequencer
- VST host

## Screenshot captions

- 01-workspace.png — The LYNX SHARE workspace: browser, Playlist, Piano Roll, Channel Rack and Mixer
- 02-playlist.png — Arrange patterns, audio and automation in the Playlist
- 03-piano-roll.png — Write melodies and chords in the Piano Roll
- 04-mixer.png — Mix with inserts, sends, sidechain and built-in effects
- 05-instruments-effects.png — Step sequencer, built-in synths and the parametric EQ
- 06-audio-editing.png — Edit single notes inside chords in the polyphonic note editor, or open audio clips in Melodyne and other ARA 2 plugins
- 07-chord-helper.png — The Chord helper suggests related keys and borrowed chords for the selected chord
- 08-drum-machine.png — Program a beat in the BandLab-style Drum Machine of the Simple layout
- 09-helix-plus.png — Helix, the wavetable synth, with Helix+: a third oscillator, granular and spectral layers, 8 macros, drawn LFOs and effects
- 10-song-lanes-tracker.png — The Sections lane and the Chord lane for the song's parts and chords, the built-in tracker, and modulators that move any knob
