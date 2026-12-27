# Changelog

The short version of each release. The full notes, with measurements, known issues and downloads, are on the
[GitHub releases page](https://github.com/Ka1-S/LYNX-SHARE/releases).

## 0.1.36 beta

**Plugins and exports**
- A plugin process that hangs is ended safely, and only if it is LYNX SHARE's own.
- Plugins that share a process no longer time out because of a slow one.
- Adding a plugin that has to wait for another can be cancelled with the button or Esc.
- If a plugin cannot save its settings, LYNX SHARE keeps the last ones and tells you.
- When a plugin in a separate process did not get ready for an export, or was lost during it, the export could finish
  without that plugin's sound and without a message. It now stops and names the plugin.
- After an export at another sample rate, a plugin in a separate process could keep that rate and play out of tune. It
  now goes back to the device's rate.
- LYNX SHARE's own plugins tell the host when their latency changes.
- Opening a project over another one no longer carries over echoes, reverb, LFO positions or plugin knobs, also with
  "Revert to last backup".
- A real-time export starts from silence: nothing of what played before gets into the file.
- A real-time export says so when it cannot start, and works in an Ableton Link session.
- Stopping, or switching a loop region on, past the song's end no longer plays a short piece of its start.

**Piano roll and Playlist**
- Piano roll: in Pattern mode a time selection now plays in a loop, as in FL Studio. It shows on the ruler, in the
  control lanes, in the overview strip and in the toolbar's position slider, and it ends when the Piano roll closes.
- Playlist: a time selection takes the song position to its start, also after Ctrl+B, as in FL Studio.
- Fixed: moving the time selection while loop recording put the earlier passes of an audio take in the wrong place.
- Fixed: a slide note missed its pitch when the channel's pitch was automated, the pitch wheel was held, or the main
  pitch moved while notes of several colors sounded.
- Playlist: "Stretch from the song position" (right-click the STRETCH button): a pin marks the song position on the
  clip, and that spot stays where it is while you stretch. Off by default; turning it on also turns on STRETCH and the
  stretch grip. (#291)
- Playlist: the middle line over audio clips fades when you are close enough to see the samples, so quiet parts stay
  readable. Playlist > View > "Middle line over audio clips" has "As in FL Studio" and "Off" too. (#277)
- Playlist: a clip's gain can be shown and dragged in its title bar. Off by default: Settings > LYNX extras > "The
  clip's gain in its title bar (LYNX)". (#274)
- Hold Shift+F1 to read the full hint of the control under the mouse; the key can be changed in Manage shortcuts. (#296)
- "Master and return rows at the bottom of the Playlist" is also in the menu of a right-click on a track. (#294)
- Resting the mouse on a pinned action shows its full name, the function's own name and its shortcut. (#553)
- Ctrl+B puts the copy right after the last selected note or clip, in the Piano roll and the Playlist (Pattern and
  Simple layouts), as in FL Studio. A time range sets the distance instead and moves on with each Ctrl+B. (#558)
- Piano roll: Ctrl+A also selects the pattern's time, so Ctrl+A and Ctrl+B repeat on the bar line. (#558)
- In the Pattern layout, a click after dropping a sample on the Playlist places that sample again, as in FL Studio.
  (#554)
- F4's name box says in its title that it names a new pattern. (#557)

**Fixed from your reports**
- 15 shortcuts with Shift did nothing while the typing keyboard was on, among them Shift+D, Shift+C and Shift+I in the
  Piano roll. (#551)
- "Discard lengths" gives the notes the length of the Piano roll's magnet; with "No snap" they lose their length, as
  before. (#551)
- The menu of a pinned action opens at the pointer again. (#552)
- A slide note moves only the notes of its own color in LYNX SHARE's own instruments. A plugin has one pitch wheel per
  channel, so its other notes still bend along. (#547)
- LYNX SHARE no longer calls an ARA plugin while its window opens or resizes, which could freeze both when the plugin
  runs through a bridge such as yabridge. Reproduced with a test plugin; not tried with Melodyne. (#556)
- OK without typing in a Playlist track's rename window no longer stores the suggested name, also not on the linked
  mixer insert. (#557)
- In a menu, pressing a letter again goes on to the next entry with that letter, also when the first one opens a
  submenu. (#182)
- The gain handle stays in the middle of the clip's visible part, also while scrolling sideways. (#274)
- Hiding the Master and return rows switches the setting off as well, so menu and Settings agree. (#294)
- Playlist toolbar: in a narrow window, tools without room go to the "More tools" menu instead of being cut off.
- Piano roll: a time selection's shade goes on through the control lanes, behind their values, as in FL Studio.

**Align to a lead vocal**
- **Align to a lead vocal** (#550): right-click your doubles or harmonies, choose "Align to a lead vocal..." and press
  Apply. LYNX moves the words so they start and end with the lead's. Pitch and loudness stay as they are, you see and
  hear before and after, and one undo takes it all back.
- If a word lands in the wrong place, right-click it, add a sync point and drag it where it belongs; the rest follows.

**Helix and Braid**
- Helix has a new page that is easier to start with: Sound, Effects and Modulation. A sound shows what it uses, and
  "More..." or "Show all controls" opens the rest. Your sounds do not change.
- When Helix is docked, its presets are on the page, with arrows to step through them.
- Helix's macros have the name of what they move, and 18 factory presets now come with macros. At 0 these presets sound
  as before.
- Modulation in Helix: drag a source onto a knob, or click the ring around a knob to change its amounts. The Modulation
  page lists everything that moves; the grid is still one click away.
- In Helix a control that does nothing at the moment is dimmed, and its hint says why. A source that is off has a
  "Switch on" button, and each effect that is off says in one line what it does.
- Helix's filter and envelope pictures can be dragged.
- Braid has a new page: engines A and B side by side and everything visible without scrolling. In a small window (1000 x
  700) it shows at 75 % of its size, before at most 35 %. Your sounds do not change.
- On and off, waveforms and modes are switches and lists in Braid now, no longer knobs. What is switched off is dimmed.
- Fixed: Helix shows modulation amounts on pitch in semitones; an amount of 20 semitones was shown as "2".
- Fixed: Braid's synced LFO rate read "1500%"; it now reads as a length, for example "1/8". Only the text was wrong.
- Fixed: an instrument window that is docked and larger than the workspace was cut off at its right and bottom edge.

**Windows and controls**
- Playlist track headers and Mixer rows follow a volume or pan you drag somewhere else while the button is still down.
  They used to wait for the release.
- An automation clip's line follows the Channel rack's MIN and MAX knobs while you turn them.
- The Mixer's stereo separation knob moves with its automation, as volume and pan do.
- Pressing a track's volume bar in the Playlist shows the new level at once.
- FPC: an empty kit says that it has no samples and how to load one.
- The search in the Clip-launch browser also finds plugins.
- LYNX SHARE's own instruments: no more hard edges in a button's light, no text that changes its size while you turn a
  knob beside it (seen in GMS, Kepler Exo, PoiZone, Sawer and Toxic Biohazard).
- Toxic Biohazard's emblem no longer lies over the Glide time knob.
- Text on lit buttons of LYNX SHARE's own plugins is easier to read: at least 4.5:1 contrast on all of them.
- Linux, interface size other than 100 %: menus and windows are placed by the screen they are on. (#530)
- Linux, interface size other than 100 %: dragging a file out of LYNX SHARE finds the window under the mouse.

**Speed and files**
- Linux: the page of some instruments appears sooner, SimSynth most of all.
- Linux, first start on a busy disk: the window appears in about a second instead of more than ten.
- Linux, busy disk: a click no longer waits until the last step for a crash report is on the disk.
- On a slow disk the window no longer waits when you open the File menu, search with "?", switch to the Simple layout or
  change the text size.
- A sample opened from the Browser into a new channel is read in the background: the channel is there at once and sounds
  when the file is read.

**Fixes**
- "Transpose..." and naming a plugin in a mixer slot (middle click) work again on Linux: the box closed by itself before
  anything could be typed. (#505)
- Naming a plugin in a mixer slot (middle click) also works again on macOS. (#505)
- On Windows, Return after naming a plugin no longer adds a Mixer track.
- On Linux, menus and windows in Korean could be blank when the only font installed for it had no Korean characters.
  LYNX SHARE now uses its own font then.
- On Linux, names of files, tracks and presets in Korean, Japanese or Chinese now show in every interface language, also
  when no installed font has their everyday characters.
- Fixed (Linux): a rare crash that was possible when quitting, or when LYNX SHARE drew text in two places at once.
- Opening a damaged project or preset is safer: settings far out of range in the saved state of 24 plug-in readers, a
  .flp's echo delay and an LMMS project are now limited instead of overflowing. Intact projects read and sound exactly
  as before.
- A damaged audio file could freeze LYNX when opened as metronome sound, start-up sound, wavetable or in the audio
  editor.
- LYNX SHARE no longer gives up on a healthy plugin in a separate process just because LYNX SHARE itself was paused for
  more than 10 seconds. The Plugin manager now shows which plugins run separately because of an earlier crash, and can
  forget it.
- JSFX: a script that hides all its sliders now lists them instead of showing an empty window. (#568)

## 0.1.35.1 beta: a Windows fix

- Fixed (Windows): 0.1.35 drew the toolbar, the Browser, the Playlist and other panels 6 to 28 % too large, so a click
  hit a different button from the one you saw. Panels are drawn at their own size again. The windows of the LYNX plugins
  had the same fault after a size change: download the plugin pack again.
- On Windows, 0.1.35 can hide the *Update* button at the window's edge. If you don't see it, download the installer.
- Nothing else has changed. macOS and Linux were not affected.

## 0.1.35 beta

A long release: faster than 0.1.34 in every engine and edit test, FL Studio's tempo automation and native generators
rendered the way FL renders them, surround mixing, razor edits, Export to FL Studio with FL's own effects, FL Studio's
Envelope and Miscellaneous functions pages, easier ways to find what LYNX can do, a remote control for phones and OSC
apps, signed updates, and fixes and features for more than 80 of your issues and pull requests.

**Highlights**
- **Faster than 0.1.34 in every engine and edit test.** On LYNX's five test projects every audio and edit cell costs
  fewer instructions than in 0.1.34, in all four builds measured (GCC 15 and 13, with and without link-time
  optimization, and GitHub's CI): the 200-track project -17 to -20 % per sample, the 100-synth project -12 to -14 %,
  edits on the 200-track project -24 to -28 %. Silence now costs almost nothing, LYNX at rest is back to 0.1.34's CPU,
  plugin windows paint with 41 % fewer instructions, and windows no longer freeze while the disk
  works (see Performance).
- **Signed updates.** The updater installs a release only when its SHA256SUMS.txt carries a good minisign signature from
  the LYNX SHARE release key, made for that release's tag (see Platform and CI).
- **Linux: no more crash a few seconds after the start** when a file in Music, Documents, Desktop or Downloads has a
  name that is not valid UTF-8 (#532). Reported by SEGFAULT3102.
- **FL Studio projects sound closer to FL:** tempo automation lands where FL plays it (42 test tempo clips within one
  sample of FL), and Harmor, Sawer, SimSynth, Drumaxx, GMS, DX10, Transporter, EQUO and Squeeze render as FL calls them,
  once per FL tick (Harmor's render test -20 to -32 dB -> -76.4 dB).
- **Surround Master** (5.1, 7.1, 7.1.4) with a Surround Panner and multichannel export (#289), **Razor edits** (#426),
  **Infinite notes** and **Porta** in the Piano roll (#531, #523), **Delta listen** per effect (#524), **step length per
  row** in the Channel rack (#451) and **pre-FX volume automation** (#315).
- ***Export to FL Studio* writes FL's own plugins:** more than 35 FL effects and BooBass made or edited in LYNX go to FL
  as FL's plugins with their settings and automation, instead of as rendered audio.
- **FL Studio's channel pages:** the Sampler's and LYNX Synth's Envelope / instrument tab is FL's page (Panning, Volume,
  Mod X, Mod Y and Pitch, each with FL's envelope, LFO and filter), a hosted plugin's channel window has FL's three tabs
  (*Plugin editor*, *Plugin options*, *Miscellaneous functions*), and the Miscellaneous functions page uses FL's number
  boxes, sliders and arpeggiator buttons.
- **Easier to find what LYNX can do:** a *Search ( ? )* field and a layout switch in the toolbar, a command palette that
  finds plugins, Tools guide rows and help, *Help › Work like ▸* and *What LYNX can do...*, and "Did you know" cards on
  the start page.
- **More from your reports:** Sytrus without FL Studio no longer plays white noise (#539), FL's note fine pitch imports
  in FL's 10-cent steps up to ±1200 cents (#540), menus close when you switch to another app (#541), and FPC's envelope
  has FL's menu (#472).
- **Remote control** (off by default): an OSC endpoint for TouchOSC and similar apps, and a small phone remote page with
  a pairing code.
- Flatpak bundles and Flatpak updates (contributed by TheAifam5), Decent Sampler and EXS24 instruments, Opus / WebM
  audio, Live's binary grooves, and a polished logo (logo by **w3teal**).

**Please read before you update**
- **New LYNX extras are on by default.** Visual and comfort extras that change no FL Studio gesture and no file now
  start on (for example the channel volume cue, the Mixer solo tag, area tones, track spacers, shortcuts that work while
  a menu is open, the output guard and the plugin format in plugin window titles). Once, after the update, a notice
  lists them; each one has its switch in *Settings › LYNX extras*, and the FL-exact button turns them all off.
- **The menus and the toolbar have LYNX's own places now.** View starts with *Layout*; Help has *Work like ▸* and *What
  LYNX can do...*; File › Export, Options and Tools end with a LYNX SHARE section for LYNX's own tools; the Add and
  mixer slot menus start with a LYNX SHARE group of LYNX's own instruments and effects (they stay in their folders too).
  Every FL Studio item keeps its order. The toolbar has a *Search ( ? )* field for the command palette and a layout
  switch beside the menus; to make room, display-only panels such as Chord may move into ». *Settings › LYNX extras ›
  FL-exact menus* puts the menu bar back as in 0.1.34, and the FL-exact button turns all of this off.
- **LYNX asks once more where you are coming from**, if this profile never answered that card: *Keep my setup* is the
  first choice and changes nothing. Choosing Ableton Live or Bitwig, or Logic, Cubase, Reaper, Pro Tools or Studio One,
  also lets new plugin windows float on their own (*Settings › General*); FL Studio, BandLab or GarageBand and I'm new
  keep them docked. *Help › Work like ▸* makes the same choice later.
- **Export dither now starts *Off***, as in FL Studio's render window; export settings saved with the old default read
  as Off.
- **Plugins that crashed on this computer before** (and the few that crash most in LYNX's crash reports: Serum 2, Vital,
  DecentSampler, LABS, ValhallaVintageVerb) now run in a separate process by default (*Settings › LYNX extras*; off is
  FL Studio's way).
- **Going back:** *Help › Go back to 0.1.34...* returns to the previous release. To open a 0.1.35 project there, save it
  with *File › Save a copy for an older LYNX... › 0.1.34* first: opened directly in 0.1.34, a project with a Surround
  Panner loses that slot and the effects after it move up one slot, and Channel rack rows with their own step length
  read their loop points as 1/16 steps. The copy keeps every slot in its place (the Surround Panner becomes a
  switched-off Utility), writes such rows' loops out as notes, writes notes whose fine pitch goes past ±120 cents
  (FL's range is ±1200, #540) at ±120, and lists what 0.1.34 can't hold.
- **macOS:** updates now install in place (#441), but the update to 0.1.35 itself is still run by 0.1.34's updater, so
  it comes as the .dmg; the first in-place update is the one after 0.1.35.

**Performance**
- **Faster than 0.1.34 in every engine and edit cell.** On LYNX's five test projects every audio cell (instructions per
  sample at blocks of 64 / 128 / 256) and every edit cell is lower than in 0.1.34, in plain and link-time-optimized GCC
  15 and 13 builds (GCC 13 + LTO is the Linux release) and on GitHub's CI. Audio: big200 (200 tracks) -17.4 to -20.2 %,
  synth100 -11.6 to -14.1 %, automation -5.8 to -13.3 %, stream -5.7 to -9.4 %, inserts50 -1.0 to -3.0 %. Edits: big200
  -24 to -28 %, automation -22 to -27 %, stream -7.6 to -12 %, synth100 -6.1 to -7.4 %, inserts50 -2.2 to -5.5 %.
- Measured against 0.1.34 and FL Studio 2026 on one Windows PC (release build, CPU in exact processor cycles, % of one
  core): while FL's *Thief* plays, LYNX SHARE 0.1.35 uses 30.9 % and 541 MB (0.1.34: 32.5 %, 566 MB; FL Studio 95.6 %,
  903 MB) and opens it in 3.9 s (FL Studio 7.8 s); *Exoplanet* 35.2 % (0.1.34: 40.3 %; FL Studio 122.5 %); Live's
  *Patience* on Live's device 52.9 % (0.1.34: 66.4 %); 8 x Surge XT 29.8 % (0.1.34: 31.8 %; FL Studio 73.4 %). Every
  playing cell and every project's memory is lower than in 0.1.34, and at rest LYNX SHARE is level with 0.1.34: an empty
  project uses 1.9 % of one core (0.1.34: 1.8-1.9 %), 8 x Surge XT stopped 6.5 % (0.1.34: 6.8 %) and *Thief* stopped
  3.8 % (0.1.34: 3.5 %, its two runs 3.0 and 4.0 %). Live 12 was not measured again (its trial has ended).
- **LYNX at rest is back to 0.1.34's CPU.** The toolbar's CPU / RAM meter, which in 0.1.35 also counts LYNX's helper
  processes, listed every process on the system every 2 seconds to find them (on Windows 6.1-6.6 ms each time,
  0.31-0.33 % of one core). It now lists them only when LYNX starts a program, when you open the memory breakdown, and
  every 30 s as a safety net. In one Windows test session: an empty project (a later start) 2.0 -> 1.8 % of one core
  (0.1.34: 1.8 %), 8 x Surge XT stopped 7.25 -> 6.8 % (0.1.34: 6.7 %). The first start after the update reads 1.9 %
  (0.1.34: 1.8 %) while it shows the one-time What's new notices. On Linux the RAM readout now also counts the Browser's
  indexer, which it missed.
- **Silence costs almost nothing now.** LYNX's native effects and instruments that have heard nothing for a second skip
  their work and keep only what moves with time, bit for bit, so the sound is exactly the same: the native effects'
  silence cost fell from 23,273 to 547 instructions per sample in the first pass (Ember 6,526 -> 12, Apex 1,206 -> 11),
  and later passes added the reverbs (Nebula 1,496 -> 66, Atrium 2,949 -> 80), Crest Compressor 587 -> 11, Prism 2,636
  -> 11, Gross Beat 82 -> 13, Transmitter 5,493 -> 60, Vintage Phaser 4,237 -> 29, Pitch correction 3,470 -> 10, LYNX
  Tune, Lattice Mod 773 -> 114, Echoform 1,676 -> 171 and Voice Shift 5,011 -> 672; LYNX's EQ, Limiter, Filter and
  Distortion 133 / 101 / 61 / 102 -> 4 / 25 / 4 / 4, Newtone and Newtime 14.0 -> 3.9, Pocket SuperSaw 29.3 -> 1.7.
  Instruments: FPC kits 29-115 -> 18-27, GMS ~410 -> 15-69, FL Slayer 128 -> 18, Sytrus 40 -> 17. Effects whose state
  keeps moving in silence (an LFO, a glide) stay awake, so their tails and sweeps are never cut.
- A stopped project uses less CPU: channels whose instrument rests behind a silent delay-compensation line or an idle
  arpeggiator are left out (Exoplanet 4,075 -> 1,797 instructions per sample; on Windows 6.1 % -> 4.85 % of a core, FL
  Studio 113 %). While stopped, instruments that stay below -120 dB for a second also sleep (Harmor 67.5 -> 2.4,
  Morphine 1,392 -> 742, Sytrus 525 -> 359); this never touches playback or exports.
- **Native plugins use less CPU while playing, with the same output bits** (instructions per sample, 48 kHz): Morphine
  -35 %, FL Slayer -34 %, Fruity Granulizer -33 %, Toxic Biohazard -16.5 %, Helix and Kepler -11 %; FL Frequency Shifter
  -43 %, Timeprism -35 % (its worst blocks -48 %), Pitch Shifter -34 %, Ember -30 % (its Saturator stage -47 %), the
  algorithmic reverbs (Atrium, Horizon, Halo...) -11 to -27 %, Anvil Bus -24 %, Prism and Aether -20 %, Maximus -20 % on
  processors with AVX2, Nebula -18 %, Quell -17 %, LuxeVerb -15.5 %, Glow Leveler -14 %, the FL-style Sampler resampler
  -12 %, Corrode 622 -> 360, LYNX Clap 154 -> 126, Gross Beat 76.0 -> 52.2, the Parametric EQ under automation 42.5 ->
  23.3. Sytrus' worst block on a new key went from 29.8 to 18.2 times the median, and the effect chain's own work per
  block is 24 % lower (FL's "Ookay - Thief" demo, 64-sample blocks). Ogun, Autogun and Sytrus no longer allocate memory
  on the audio thread.
- Autogun is the exception: LYNX's own Autogun presets now use FL Studio's Magic Dust stage, as in FL, and cost a little
  more (5.65 % of a core instead of 4.97 % while playing, 0.95 % instead of 0.4 % in the release tail, at 48 kHz / 128
  samples). Most are also louder, typically by about 5 dB and by up to 17 dB (Saw Choir), when you pick one again.
  Projects you already have sound the same.
- **Automation in LYNX's own projects no longer cuts the whole mix into pieces:** a moving value renders inside the
  effect, channel or hosted plugin it drives and the rest renders whole, so automating one effect on synth100 costs
  +0.08 % instead of +2.8 %. FL Studio projects keep FL's timing; projects saved before keep their sound.
- With render-ahead on, the audio callback sleeps while it waits instead of keeping a second core busy: a bench run's
  CPU time dropped from 14.7 to 9.0 s on one project and from 45.4 to 22.6 s on another.
- **Plugin windows draw with much less work.** The full paint of the 199 native editors and channel pages costs 41 %
  fewer instructions (Toxic Biohazard -87 %, Fruity Limiter -67 %), with the same pixels; the repaint while playing is
  48 % lower (Fruity Limiter 385 -> 62 M instructions a second), a stopped editor never repaints, and the editors'
  cached pictures are freed 20 s after the last one closes. The Pro editors (Apex, Prism, Ember, Crest, Hush...) repaint
  only what moves, an idle Drumaxx window draws 99.8 % less, and an idle Gross Beat or Formula Controller window no
  longer animates. A CI gate now fails on a slower editor.
- **Plugin windows paint with less work again:** the full paint of the 208 native editors and channel pages costs 34 %
  fewer instructions in total than in the earlier 0.1.35 test builds (199 lower, none more than 1 % higher; 43 differ
  from before by at most 2 of 255 levels on a channel). LYNX Tune 156 -> 62 M instructions (13.0 -> 5.6 ms), GMS -67 %,
  Transistor Bass -66 %, Control Surface -65 %, Toxic Biohazard -59 % and it opens in 154 ms instead of 212 (Linux). A
  new window's one-time picture check now runs after its frame, so the second frame of a Parametric EQ, Fruity Limiter
  or Reverb window costs 52-56 % less.
- **Fewer interface stalls on Windows:** opening a link, a folder or a file in its system program no longer waits on the
  interface thread (43 places; it waited 0.1 ms for a program that took 1.5 s to start), and popup menus over a dialog
  and switching back to LYNX no longer restack windows that are already in place. In the automated Windows interface
  test, stalls fell from 27 to 3-5 in three 5-minute runs driven through the app, and from 1 to 0 in three driven by
  system input.
- On Windows, against FL Studio 2026 with the same project and the transport stopped, an open native editor adds 0 to 12
  M CPU cycles a second to LYNX's interface thread (FL's Reeverb 2, Sytrus and FL Keys add 224 to 467 M); six open
  editors take 41.7 MB (50.3 MB before, FL 35.0 MB).
- **Plugin windows open at once:** a plugin's window shows its header and "Loading <plugin>..." straight away and the
  plugin's own editor fills it a moment later (Surge XT CLAP: 13-27 ms instead of 200-260 ms to answer the click,
  Linux). A crash while the editor is made still gets the *Plugin crashed* prompt. On Windows, 30 of LYNX's effect
  windows open in about 0.6 s instead of about 2 s, and on Linux in 359 ms instead of 669-734 ms; the first View menu on
  Linux opens in 7-11 ms instead of about 0.7 s.
- Every main view (FL Studio's "Ookay - Thief" and Live's "Patience" demos, big200) paints with at least 3 % fewer
  instructions than in 0.1.34. The main window's readouts (time display, song position bar, Playlist overview, rack
  lights) change together on one steady beat, at most 36 times a second, while the playheads still move at the display's
  rate; with the Channel rack and Mixer playing together, CPU went from 59.9 to 41.4 % of a core on Windows. The
  Clip-launch Session meters and the Playlist's track meters repaint at most 60 times a second on any display (a stopped
  song's tails kept the arrangement repainting at 138 Hz), and animations drop to 30 Hz while another program has the
  focus (Windows, macOS; a switch in Settings).
- Ctrl+wheel zoom glides over the display's frames to the zoom the notch would have jumped to, in the Piano roll and the
  Playlist; on Linux, where the window is drawn by the CPU, the Playlist's glide runs at 69.8 frames a second instead of
  20.7, none over 16 ms (#501). *Settings › General › Reduce motion* and a trackpad's smooth scrolling keep the plain
  jump. On Windows, docked panels keep about 36 frames a second while the workspace is resized (was 24-28).
- Hosting costs less per block, with the same sound: Surge XT VST3 -3.7 % of its whole block (its 2,855 parameters'
  flags are scanned only where set), LYNX's effect wrapper -13 %, and a crash-prone plugin in its own process loads in
  24-40 ms instead of 95-149 ms on Windows (23-42 instead of 60-77 ms on Linux). Plugins that run in a separate process
  share one process per plugin, not one per instance: eight ValhallaVintageVerb took 324 MB, now 217 MB (FL Studio 199
  MB), and each one after the first opens in 13-18 ms instead of 41-57.
- **Channels are made faster:** adding a Sytrus channel 1,663 -> 253 ms on Linux and 19 -> 5 ms on Windows (FL's preset
  folders are no longer listed each time), a cold Kepler 464 -> 195 M instructions, BooBass and DrumSynth Live under 1 M
  after the first (FL data files read once while unchanged), a second FPC 3.1 s -> about 1 s.
- **No more window freezes behind the disk.** Saving while the song plays writes the recent list, tips and interface
  options in the background (one test froze 26.4 s; now 110 ms at most), and start-up writes its settings and plugin
  database copies in the background (one start waited 63 s before the window came up). Opening a .lynx project with many
  long recordings no longer blocks the window (24 one-minute takes: 68 s, now 0.2 s). Maximizing the Mixer, the start's
  session file, switching the layout style (2-3 s), the first command palette (~2 s) and a Browser sample preview under
  load (2-8 s) no longer pause the window either.
- Live's "Sample Reference.als" (2,679 Session audio clips) opens in 2.0 s instead of 133 s and uses 615 MB instead of
  2.88 GB once open (Linux, empty cache): samples played only by the clip grid are read after the open, in the
  background, and a clip launched before its sample has arrived plays silence.
- Less memory: an empty project no longer reserves 24 MB of audio-tap buffers it does not use (LYNX's fixed memory is
  now 168 MB, FL Studio 167 MB); opening a project no longer writes Harmor's 2 MB of factory states; outside Flatpak
  LYNX no longer loads GLib. A 30-minute session playing "Ookay - Thief" with edits, undos, seeks and saves showed no
  memory growth, and playing from a cold disk cache caused no page faults on the audio thread. In live sessions the
  host's memory stays flat (the catch-up log is capped at 8 MB; a one-hour two-person test went from 133.6 to 139.1 MB,
  flat after minute 10).
- Settings pages scroll smoothly however long they are (#528): labels, switches and the Theme page keep their shaped
  text and pictures, so a scroll frame costs far less (LYNX extras 125.6 -> 31.6 M instructions, Audio 42.2 -> 21.7,
  Theme 40.8 -> 25.7), with the same pixels. Reported by stabbing-emoji.
- Recorded MIDI notes land closer to when they were played on Windows: jitter (p99) 0.24-0.41 ms instead of 0.88-1.32 ms
  on loopMIDI, and the live clock keeps its pace through stalls and dropped audio blocks.
- Timeprism's Ultra resolution spreads each spectral frame's work over the next hop: its worst audio block went from 87
  to 142 times the median block to 1.1 to 1.4 times (48 kHz, 128 samples), with the same sound one hop later; it reports
  that hop to delay compensation (5,120 samples; new slots). Facet EQ costs less per sample (20.9 -> 16.0 instructions
  on a signal, 27.5 -> 22.6 in silence).
- Smaller wins: adding plugins with large states through the Remote API no longer slows down with every plugin (eight
  sonible smartEQ4 took 36 s, now 6.4 s), and a Remote API edit captures only the plugins it changes; an exclusive-mode
  (WASAPI) device opens with a handful of format questions instead of up to 9,000; an FL project's missing samples are
  looked up once per folder; the Complex / Complex Pro "Transients" switch costs +7 to +25 % over a plain stretch
  instead of +44 to +154 %; on Linux, moving a window while many LYNX windows are open no longer asks the X server about
  every window (38-44 ms -> 1.1 ms per answer), and LV2's 74 specification files are written once to a per-user cache
  instead of at every start; dragging clips while Melodyne is on a channel re-sends only what changed (a 60-move drag 87
  -> 16 ms a frame on Windows); the plugin and project pickers fade in by painting, and editor windows open in their
  docked place directly, without flashing as a window of their own (#509, contributed by FKHR26).

**Sound and FL Studio / Live parity**
- **Tempo automation plays where FL Studio plays it:** a moving tempo is held over each tick, as FL renders it, whatever
  the buffer size, and a tempo clip's value is read as FL reads it. A 90 -> 180 BPM ramp's beats were up to 98 samples
  off; its export now matches FL's own render to the sample. 42 test tempo clips (every curve mode, PPQ 72 / 96 / 960)
  are within one sample of FL (Stairs and Pulse edges were up to 276 samples off). New songs and FL imports get this;
  projects saved before keep their timing.
- **FL's native generators in FL Studio projects render as FL calls them, once per tick of the project's PPQ:** Harmor
  (FL's "Harmor" render test from -20 to -32 dB, depending on the block size, to -76.4 dB at every block size; the
  Default preset -31.4 -> -69.7 dB), Sawer (FL bank score 5.90 -> 7.60), SimSynth 7.20 -> 8.50, Drumaxx 7.20 -> 9.20,
  PoiZone 6.10 -> 6.50, GMS 6.6 -> 8.1 (GMS also seeds its voices as FL's render does), DrumSynth Live, and Fruity DX10,
  whose vibrato now follows FL (Violin -22.5 -> -83.1 dB, Space Pad -36.1 -> -81.4 dB). FL's Transporter, EQUO and
  Fruity Squeeze are called once per FL tick too (Squeeze's Default preset -43.0 -> -83.0 dB). For Sawer, SimSynth,
  Drumaxx, PoiZone, GMS, DrumSynth Live and DX10 this applies to exports, and playback keeps the audio device's blocks;
  Sytrus stays as it was, because FL's call timing made a demo's mono bass worse against FL.
- Channels set to Mono play FL Studio's mono voice model: a note taken over by the next one glides on, and a note after
  the previous one ended starts a new voice (levels against FL's renders were +3 to +8 dB off, with one note missing;
  now 0.0 dB).
- FL's effects start a render as FL starts them (FL runs the mixer on silence first): Multiband Delay's FL bank score
  6.92 -> 8.92, Love Philter 5.9 -> 8.1, Vintage Chorus 5.5 -> 7.4, Vocodex 4.9 -> 7.9, EQUO 6.00 -> 8.67, Transmitter
  1.00 -> 6.92 (with FL's knob ranges), Stereo Shaper 5.70 -> 9.00, Stereo Enhancer 6 -> 10, Fruity Convolver 7.10 ->
  8.70, LuxeVerb 5.42 -> 7.83, Distructor 6.50 -> 8.92, Effector 8 -> 10; FL Studio Mobile's Rack FX modules (Comb
  Filter, Flanger, Wow & Flutter, Chorus, Spreader) reach 10. Gross Beat, Vintage Phaser and Fruity Convolver report
  FL's latency, and Maximus has its "Master mid mode". With FL's *Reset plugins on transport* on, EQUO and Love Philter
  play the first 0.6 s exactly as the export renders them.
- Export with *HQ for all plugins* switches Sytrus, Ogun / Autogun and Granulizer to their render mode even when the
  song was already playing before the export: against FL's renders Sytrus went from -39 to -87 dB off, Ogun from +1.5 to
  -79 dB, Granulizer from -32 to -83 dB.
- Sytrus follows automation of its operator volumes and of its three filters on notes that already sound (-1.1 -> -49.0
  dB and -2.9 -> -57.2 dB against FL), plays a FLAT Chocolate filter whose cutoff moves as FL does (Lemuria was 14 dB
  off), and opens 16 more of FL's older presets. Vocodex's built-in carrier starts on time, and 12 of FL's 21 Vocodex
  presets in older state versions are kept. Toxic Biohazard loads old states as FL does (bank 75 -> 92), and Kepler (43
  -> 70), Kepler Exo (40 -> 74) and Transistor Bass (14 -> 22) warm up as FL does before the song. Patcher hands the
  channel's volume and pan to its generators (-24.0 -> -50.2 dB), and a Patcher channel is no longer cut by its cut
  group (-50.17 -> -89.57 dB against FL).
- **FL Studio's note fine pitch** is read in FL's 10-cent steps, up to ±1200 cents (#540): LYNX read 1-cent steps and
  stopped at ±120, so a note FL plays 120 cents up played 12 cents up. An FL Studio 2026 render confirms the scale
  (+120.4, -119.8, +300.3, +1200.3, -1200.0 cents). The .flp import and export, piano roll scripts, .fsc score files and
  the arpeggiator use it, and note properties, the fine pitch lane (10-cent steps) and the graph editor reach ±1200.
  Four FL songs in LYNX's test set render closer to FL: Bien Duro, Atthar, Bombs Away and Menagerie (spectral match on
  the frames that change 0.8636 -> 0.8665, 0.9217 -> 0.9482, 0.8548 -> 0.8844, 0.9624 -> 0.9678). A .lynx saved from an
  FL import in 0.1.34 keeps the old values: import the .flp again. Reported by MoriMorinya.
- Harmless and Harmor report their built-in compressor's delay, so they line up with the other channels as in FL Studio
  (in FL's demo "Square a Saw - Lightning" the lag against FL went from 240 to 8 samples); Harmless follows its release
  velocity when switched on; turning a Harmor knob while notes sound no longer resets the engine with a click.
- Ogun and Autogun presets load with FL's settings (the bank now matches FL's renders to a median of 0.00 dB; Ogun's
  preset parity score 5.1 -> 6.8 out of 10), and their windows gained FL's FILTER controls. Fruity DrumSynth Live opens
  FL's own Default and Extra kits (preset parity 1.5 -> 6.5); Sawer and SimSynth start from FL's random state (4.6 ->
  6.2 and 4.2 -> 7.2). FL's Keyboard Controller glides by its attack and release as FL renders it (error 10-25 dB ->
  0.2-0.7 dB), and a GMS synced LFO locks to the song as FL's does ("Prophet Alive" 3 -> 8).
- FL Studio's "Multi audio output" FPC kits open as one FPC channel whose pads play into the inserts after the channel's
  own, as in FL (808 multi out matches to -84 dB). Maximus plays FL's "Destruction" and "Nawak" presets and curves with
  FL's other segment shapes; Wave Traveller's factory presets find their samples where FL keeps them today; BeepMap
  plays FL's six "duda" presets; Transporter starts playback and exports with FL's fade at the start.
- An export of an FL Studio project ends where FL's render ends, one tick before the song's end, and releases the notes
  held there (sample-exact on four Fruity Limiter renders); Transporter is flushed at the music's end as in FL (against
  FL's renders: the Default preset -25.5 -> -32.2 dB, Beatdrifter -23.8 -> -27.1 dB). Only the last second of an export
  changes.
- The FL Studio Mobile 3x Osc in FL Studio projects pans by velocity with FL Studio Mobile's own law (48 test notes:
  mean left / right error 4.50 -> 0.000 dB) and keeps each oscillator's *Free Run* phase (5 of 6 FL renders match
  exactly).
- Audio clips and the Sampler match FL's renders at the edges: a sample's end reads on under FL's end fade (-25.7 ->
  -79.5 dB), a clip's sharp end holds its last frame under the fade (-20.7 -> -77.5 dB), a clip from the sample's start
  takes no start click (-25.6 -> -77.3 dB) and a start between two frames plays from FL's one (-20.6 -> -86.4 dB).
  Vintage Phaser's latency is compensated as in FL (-4.8 -> -73.4 dB).
- The FL Studio Mobile generator in FL Studio projects plays the instrument it holds instead of a stand-in, at FL's
  level: SuperSaw, GMSynth and 3x Osc projects saved in FL went from 18.4 / 12.3 / 11.5 to 5.4 / 5.4 / 4.5 dB spectrum
  error against FL's renders.
- SoundFonts sound closer to FL Studio's SoundFont Player: decay and release over 96 dB as in FL and FluidSynth, FL's
  "EMU volume envelope" and velocity laws, FL's 8-tap "Standard" resampling and FL's resonance level (FL bank scores
  1.92 -> 5.08 and 2.88 -> 4.75, none worse). The font's own modulators (SoundFont 2.01) now play, as in FluidSynth, so
  fonts such as GeneralUser GS keep their controller routings; fonts without modulators sound exactly as before.
- **Ableton Live sets play closer to Live:** envelopes as Live plays them (10 of 11 test sets render within 1 dB of Live
  12.4, against 6 before); Auto Filter follows Live's envelope follower, LFO and filter (27 test tracks: mean score
  5.741 -> 7.815, none worse); Glue Compressor's threshold, knee and ratio (within 0.3 dB, was up to 5.8 dB off) and its
  heavy drive; Reverb's wet level (within 0.5 dB, was 3-13 dB too loud) and build-up; Drift's oscillator shapes
  (octave-band error 302.69 -> 13.87 dB over 17 tests) and level; Delay's filter, Simpler's Vel > Vol, Saturator's
  curves, Drum Buss, Utility gains beyond +-24 dB; Wavetable on Helix 5.69 -> 6.30. Amp, Cabinet, Pedal, Dynamic Tube,
  Auto Pan-Tremolo's panner, Spectrum, Phaser-Flanger and the legacy Redux are translated too (named as approximated in
  the import report).
- LYNX's own engines sound the same at any buffer size and closer at any sample rate: Volume gate, Auto-pan,
  Distortion's tone filter, Glow Leveler, Corrode (Live's Erosion), LYNX Kick / Snare / Hat / Clap, LYNX Model, Drumpad,
  Kepler and LYNX Synth's noise (each voice has its own noise generator). LYNX Synth's oscillators alias less (C6 at 48
  kHz -70.9 -> -83.3 dBc), and Hush keeps its 48 kHz response at every rate. Harmor, Helix, Braid, Tetra, LYNX Model and
  the FL Sampler's resampler render the same on Linux, Windows and macOS: in the cross-OS check 53 of 56 renders are
  bit-identical and the rest within -106 dB.
- Braid's LFO transformers follow the order of their menu (an imported Meld preset with Slew Down played an inverted
  LFO); a Tetra envelope looping in Sync mode repeats while the song is stopped, as Live's Operator does; Echoform
  glides to a new delay time like tape, in its Hybrid engine and Tape voicings too, instead of jumping with a click;
  changing a Transistor Bass step's octave or its Sequence number while it plays no longer cuts the note; Lattice Mod's
  delay no longer clicks when the synced time jumps; LYNX's Pitch shift reports its delay to delay compensation (new
  slots).
- The SSL Native Bus Compressor 2 converts to Crest's Bus style with its console law (scores 5.94 -> 6.44 and 6.05 ->
  6.55).
- A mixer effect slot switched on or off by automation crossfades in about 3 ms, as the slot's own switch does, so it
  never clicks (*Effect slots switched by automation fade*, Settings › LYNX extras, on; off and FL-exact step at once,
  as in FL).
- Export dither: *Rectangular* and *Psychoacoustic (F-weighted)* join TPDF, and *TPDF + noise shaping* at 16 bit uses FL
  Studio's own noise-shaping law.
- Each sound change above applies to new projects and imports; projects saved before keep their sound.

**New features**
- **Automate the control you just moved from the plugin's own menu:** the Parameters section of a plugin's, channel's or
  mixer slot's menu has *Automation for last tweaked parameter*, which names the control when it is one of that plugin's
  and makes its automation clip.
- **The Envelope / instrument tab is FL Studio's page** on the Sampler and on LYNX Synth, as in FL Studio 2026: Panning,
  Volume, Mod X, Mod Y and Pitch targets in FL's colours, each with FL's envelope (delay, attack, hold, decay, sustain,
  release, two tensions and tempo sync; Panning has none, as in FL), an LFO (three shapes, tempo and Global) and the
  filter's Mod X / Mod Y with FL's eight filter types, then FL's Root note strip. The graphs drag as FL's do (a left
  drag sets a stage's time, a right drag its tension) with FL's "Attack time: 35%" hint. A LYNX Sampler shows its own
  envelopes and LFOs converted to FL's values, and its first edit on the page moves it to FL's voice code at the same
  loudness (less than 0.1 dB apart); on LYNX Synth, FL's layer stays off until the first edit. Projects saved before
  open and play exactly as before.
- **A hosted plugin's channel window has FL Studio's three tabs**, in FL's order: *Plugin editor*, *Plugin options* (the
  wrapper settings, called *Wrapper settings* before) and *Miscellaneous functions* (the channel's Misc page), and the
  window takes each tab's size, as in FL Studio. The Channel rack's *Miscellaneous functions...* opens that tab. A mixer
  slot's plugin keeps FL's two tabs, now named *Plugin editor* and *Plugin options*.
- **The Miscellaneous functions page uses FL Studio's controls:** number boxes for Polyphony's Max, the cut group's Cut
  and By, the arpeggiator's Range and Repeat and Echo delay's Echoes (an empty Max, Cut or By shows FL's "---"), sliders
  for Fine tune and Tracking's Mid, the arpeggiator's six direction buttons in its title, and Vol / Key in Tracking's
  title. As in FL, SLIDE is live only while Porta or Mono is on, Levels adjustment's MOD X / MOD Y work on every
  channel, and switched-off controls look greyed. The native channel windows' tabs carry FL's names (*Sample settings*
  or *Plugin editor*, *Envelope / instrument settings*, *Miscellaneous functions*). Values and files are unchanged.
- **Easier to find what LYNX can do** (Settings › LYNX extras, on; the FL-exact button turns them off): the toolbar's
  command palette button is a *Search ( ? )* field where there is room; the palette finds plugins ("Add Helix", "Insert
  Helix before Kick", "Replace Kick with Helix"), Tools guide rows, help and layouts; the Tools guide has a *LYNX's own*
  group whose *Show me* runs its *Try it*; *Help › What LYNX can do...*; the Add and mixer slot menus and the Plugin
  picker have a LYNX SHARE group; the start page shows three "Did you know" cards; and while you work, a "Did you know"
  tip may point at a LYNX feature that fits what you do (not in the first 10 minutes, at most one a session).
- **Coming from another app:** a layout switch beside the menus names the layout in use and offers the three layouts
  (*View › Layout* is now View's first row). *Help › Work like ▸* sets LYNX up like FL Studio, Ableton Live or Bitwig,
  BandLab or GarageBand, Logic / Cubase / Reaper / Pro Tools / Studio One, or for someone new, without adding starters
  to a project that already has content. Opening a Live set in the Pattern or Simple layout, or pressing Live's keys
  there, brings a "Coming from Ableton Live?" notice that offers the Clip-launch layout (at most twice, a week apart,
  never while playing).
- **Pop out a docked plugin window** with the button in its title strip (*Settings › LYNX extras › Pop-out button on
  docked plugin windows*, on); a popped-out window's header has *Dock back*. FL Studio's *Detached* menu item stays.
- **Surround Master** (#289): the Master's output menu › *Master channels (LYNX)* offers 5.1, 7.1 and 7.1.4 besides
  Stereo. Without enough outputs (or with *Fold down to stereo for monitoring*) you hear an ITU-R BS.775 fold-down,
  which a stereo export also holds; an insert can go to one Master channel or a pair; *Surround bed (LYNX)* routes a run
  of inserts to the bed in one step; a meter shows each channel. The Master's effects work on channels 1-2. A new
  **Surround Panner** effect places a source on a 5.1 / 7.1 ring with an LFE send. A song left in Stereo saves and
  exports exactly as before. Suggested by subhankardas15071992-cloud.
- **Razor edits** in the style of REAPER (#426): the Playlist's tool strip has a Razor switch, and a drag then draws a
  range over clips and automation lanes (Ctrl+Alt+drag without it). Ctrl+drag inside a range copies it, dragging an edge
  moves it, Alt+drag stretches what the range holds (audio time-stretched, patterns as a stretched copy, automation
  scaled), and Shift+drag adds more ranges; move, copy, Delete, Cut, Copy, Paste, Duplicate and Split act on all of
  them, each as one named undo step. Always available in the Simple layout; in the Pattern layout with the LYNX extra
  *Range edits on chosen tracks*. Suggested by yannikthegenius.
- **Infinite notes, as in FL Studio** (#531): the Note inspector's Length shows *Infinite* for a note of no length, as
  FL's Note properties do; typing 0 (FL's gesture) or "Infinite" makes one, and an *Infinite* button beside Slide and
  Porta does it for one or several notes. Such notes already played and went to and from .flp, so projects open
  unchanged. Suggested by typechai.
- **Piano roll Porta, as in FL Studio** (#523): a Porta switch beside Slide (key O); new notes are portamento notes
  while it is on, and a click on a note with Draw, Paint, Paint drums or Slip sets the Slide and Porta switches and the
  note colour from that note, as FL does. The empty part of the toolbar strip drags the window again. Suggested by
  typechai.
- **Delta listen per effect** (#524): *Delta: hear only what this effect changes* in a Mixer FX slot's menu plays the
  slot's output minus its input (latency included); the slot shows a "Δ" badge. It is for listening only: never saved,
  exported or rendered. Suggested by yannikthegenius.
- **Step length per row** in the Channel rack (Settings › LYNX extras, on): each row can play 1/2 to 1/64 steps,
  triplets, dotted or 5:4, drawn at their real length, so rows run polyrhythms and polymeters against each other (#451).
  Every row starts at FL Studio's 1/16. Suggested by b-alvarez-2024.
- **Create pre-FX volume automation** in a mixer track's menu (and under *Create automation clip* on its volume): one
  undo step puts a Fruity Balance in slot 1 (the other effects move down a slot, with their automation) and makes an
  automation clip of its Volume (#315). Suggested by yannikthegenius.
- **Tame sibilance...** and **Level the clip...** in an audio clip's menu write into the clip's own volume envelope
  (#367): the first finds and dips S, SH and T sounds, the second rides the clip towards a target loudness; both preview
  before *Apply* and run in the background with Cancel. On test speech 7 of 8 esses were found with no false hit, and
  levelling brought the distance from the target from 6.78 to 2.10 LU. Suggested by yannikthegenius.
- **Remote control, off by default** (*Settings › General › Remote control › OSC and phone remote...*): an OSC endpoint
  for TouchOSC and similar apps (transport, tempo, mixer, the selected channel and its plugin), this computer only
  unless you allow devices on your network one by one, and a small phone remote page with a 6-digit pairing code. Remote
  moves make no undo steps.
- **Shortcuts work while a menu is open** (#533): a Ctrl / Cmd / Alt shortcut or a function key from your key map closes
  the open menu (the menu bar or a right-click menu) and runs, so Ctrl+Z or F9 no longer do nothing; plain keys stay
  with the menu. FL Studio ignores shortcuts while a menu is open, so this is a LYNX extra, on by default (*Settings ›
  LYNX extras › Shortcuts work while a menu is open*, off in FL-exact). Reported by stabbing-emoji.
- **Undo for plugin windows:** a change made in a hosted plugin's own window is one undo step per gesture (knob turns
  without a gesture are joined within 400 ms); undo, redo and History jumps set the state back on the running plugin.
  FL's *Undo knob tweaks* off keeps nothing.
- **Plugin window titles** (#521, #522): a hosted plugin's window from a Mixer slot is titled "<plugin> - <insert> (slot
  N)", never empty, and follows renames. *Plugin format in plugin window titles* (Settings › LYNX extras, on; off in
  FL-exact) adds "[VST3]", "[CLAP]", "VST2 32-bit"... Reported and suggested by yannikthegenius.
- **New key, tempo, onset and chord detectors**, tested on public sets kept apart from tuning: key 0.28 -> 0.70
  (GiantSteps key, MIREX score; an unsure reading says "Unsure (N %)"), tempo 49 -> 81 % exact on GiantSteps tempo,
  slice points 0.44-0.49 -> 0.73 F1 on E-GMD drum grooves, and the Chord lane reads chords from audio (0.78 -> 0.99 on
  50 progressions). Slicex and Fruity Slicer keep FL's slicing. Analysis takes more CPU (about 1.15 s per minute of
  audio) and runs in the background. *Analyze sample* shows a beat grid, the key per section and the next likely keys;
  Convert to MIDI shows the notes it found before adding them and finds more of a solo melody's notes (note F1 0.577 ->
  0.665).
- **ARA (Melodyne):** an ARA clip's menu brings Melodyne's notes into a new pattern and its tempo and key into the
  project; LYNX's undo covers edits made in the plugin's window; *Stop editing in Melodyne* asks first when the clips
  hold edits; clips edited in Melodyne keep their clip gain and fades. **Newtone keeps the timbre on pitch edits** in
  new slots (an edited take 0.26 dB off the source's spectral envelope, was 0.64; Melodyne 0.19), with *Sibilant
  balance* per note and Melodyne's law for *Center keeps small detunes*.
- **Braid modulation matrix**, a *Modulation matrix* tab modelled on Live's Meld: a Braid made in LYNX can route its
  LFOs, Mod envelopes and MIDI / MPE sources.
- **Phase meter beside the Master** (Mixer menu, or Settings › LYNX extras; off): stereo correlation from -1 to +1 and a
  goniometer. The Master's loudness panel is on by default in the Simple layout and adds Momentary and Loudness range
  (LRA) rows when it is tall enough.
- **Output guard** (Settings › LYNX extras, on): if the sound turns invalid or runs away (a filter or a feedback loop
  that blows up and keeps getting louder), the output is muted at once, every effect and plugin is reset as *Stop sound*
  does, a notice says what happened, and the sound comes back once it is clean. A normal mix, however loud, passes
  untouched (#468). Reported by audio2000.
- **Visual spacers** (Settings › LYNX extras, on): the Playlist track menu (Pattern layout) and the Mixer track menu get
  *Visual spacer › Insert spacer above / below* (left / right in the Mixer) and *Remove spacers*, an empty band that
  sets groups of tracks apart, as in REAPER; saved with the project, changing nothing that plays (#503). Suggested by
  yannikthegenius.
- **Motion** (#501, #520): the value read-out that follows the pointer glides to its new place, *The wheel's zoom and
  scroll glide into place* (Settings › LYNX extras, on) switches the wheel's glide, and *Settings › General › Reduce
  motion* follows the system's setting by default (Windows Animation effects, macOS Reduce motion, the Linux desktop's
  reduced motion) or is set On / Off. Suggested by YoussefZidan-1 and stabbing-emoji.
- **Time signatures** (#504): Settings › Project has FL Studio's Denominator (2, 4, 8, 16) in time-signature mode, and a
  hint gives the felt beat's tempo (BPM counts quarter notes, as in FL: 6/8 at 96 BPM = dotted quarter 64). Suggested by
  Francisc0422.
- Export › *Silence at start* puts 0.5 to 8 seconds of silence before the song, in every format and in stems; loop and
  cue markers move with it (#508). Suggested by medievilmusic. *Export* also has FL Studio's MID box: the song's notes
  alone as a .mid (*File › Export › MIDI file* opens the window with it chosen), or a .mid beside the audio files.
- *Swing on 8th notes* (Settings › Project, off): the swing knob also moves off-beat eighths, for grooves without 16th
  notes; with it off, swing stays FL Studio's, and letting go of the swing knob says why nothing moves when no note can
  swing (#479). Reported by JoeBlue99.
- *Make unique also clones the pattern's channels* (Settings › LYNX extras, off; #456), *Working time counts only while
  you work* (off; #498), *Right-click deletes Playlist clips in every layout (FL)* (off; #477, suggested by zilton7),
  *Vertical zoom keeps the hovered track's top in place* (off; #490, suggested by audio2000), *FX button shows the
  effect count, not the preset name* (off; #467, suggested by audio2000), and on by default: an audio clip's title says
  "(channel at -inf dB)" and a hidden Mixer solo gets a "Solo in the Mixer" tag (#376, #377), and *Each area keeps a
  tone of its own* for the top bar, Browser and Mixer, set per area in *Settings › Theme*, with plugin title strips
  toned by kind (#422, suggested by OCTAV3R). #456 and #498 were suggested by yannikthegenius.
- Pinned actions: each pin shows its shortcut (#425), the pin menu has *Set color* (#430), a pin flashes in the accent
  colour when it runs (#438), pins can live on several pages (#458), a pin in the » overflow menu has its own
  right-click menu (#459), and *Customize › Pinned actions* scrolls (#460). New key-map actions: *Set clip gain...* /
  *Reset clip gain* (#424), *Start page* (#449) and *Manage shortcuts* (#453). Suggested by yannikthegenius.
- The Browser keeps open folders up to date by itself, and *Reread structure* (Ctrl+R as in FL, or Shift+F5) lists them
  again (#440). Suggested by yannikthegenius. It also has FL Studio's daily folders: *Recent files*, *Recorded*,
  *Rendered* and *Backup*.
- Piano roll: a right-click on the target channel box opens that channel's instrument, as in FL Studio (#481, reported
  by Hamt-alq); FL Studio 2026's *Grid contrast*, *Invert grid* (on, as in FL) and *Time segments* (4 bars by default,
  as in FL); the *Time signature change* window has FL's form.
- FPC's envelope is an editor with FL Studio's controls (#472): enable switch, ATT / DEC / SUS / REL, point and tension
  drags, right-click to add a point, the point menu with *Type in value...*, Freeze / Snap / Slide, time zoom and the
  level scroller (arrows, thumb drag, zoom at its ends, double-click to reset). Its ▾ menu has FL's entries: *Presets*
  (FL Studio's 8, read from its install), *Open / Save state file* (.fnv, byte for byte as FL saves them), *Copy / Paste
  state*, point selection, FL's tools (*Make all loop*, *Flip*, *Scale*, *Normalize*, *Decimate*, *Filter*,
  *Smooth*...), *Focus on click*, *Background gradient* and *Invert grid*. A middle click or a Ctrl+drag box selects
  points, and a selection drags as one undo step. As in FL's FPC there is no Step button. Reported by audio2000. Several
  samples dropped on an FPC pad become its layers, as in FL Studio 2026.
- More of FL Studio's commands and controls: the Arpeggiator's TIME knob with *Set › 1/4 step ... 4 steps*, the Gate
  knob's *Set* menu, FL 2026's Channel rack mute menu, the pattern "+" that finds the first empty pattern, *Edit
  patterns in › Piano roll or event editor*, *Stamp › Only one*, *Edit events in new window*, the Picker's *Sort*,
  *Select unused* and *Show empty patterns*, the Event editor's Edit menu (with *Relocate events* and *Auto smoothing*),
  *Options › Enable MIDI remote control*, FL's *Captionize*, *Auto resize* and *Focus selected channel on playback* in
  the Channel rack, the Touch keyboard's pads, presets and sizes, the Plugin manager's *Verify plugins*, autosave "&
  before risky operations", *Render minimized*, a middle click on the empty desktop for the Plugin picker, FL's Humanize
  tool form for scripts, and the chord progression tool with FL's voicing law, Play, Solo and its Advanced knobs.
- Plugin pages: Distructor as FL draws it (module bar, five peak meters, FL's names and colours); 18 more FL Studio
  Mobile modules, the Pocket plugins and Pocket SuperSaw drawn like FL Studio Mobile's; Vocodex's band ruler; Platter
  (Live's Vinyl Distortion) and Soundboard (Live's Corpus) laid out as Live's panels; Prism can wear Live's EQ Three
  face; Live's Utility has Phase L / R, Width, Bass Mono and Live's balance.
- *Find an effect* rows have *Favorite*, *Hide from the plugin lists*, *Rename...* and *Show hidden plugins* (#516); a
  right-click on a Playlist track header's volume or pan knob opens the control menu (#514). Suggested by
  yannikthegenius.
- Clip-launch layout, closer to Ableton Live: a new song is Live's default set (two MIDI and two audio tracks, A Reverb
  and B Delay returns); a knob's right-click is Live's parameter menu; Loop Start / Loop Length boxes; Live's keys
  (Alt+0-7, Ctrl+T, W, Shift+O / M / H) and undo names; Group Tracks; *Link Tracks*; *View › Overview*; per-column track
  widths; Split Stereo Pan Mode; Ctrl+click slot picks, inline colours and rename in place; Live's Browser (Results bar,
  labels, columns, Tags row); a groove file (.agr) dropped on a clip joins the Groove Pool; a sidechain *Tap point* (Pre
  FX, Post FX, Post Mixer, mono); the typing keyboard is Live's Computer MIDI Keyboard.
- Simple layout: BandLab's *Duplicate track*, a ghost of pasted clips that follows the mouse, Sampler starter kits from
  FL Studio's installed packs, drum-page menus and a kit picker, Copy / Paste effect chain, a short tool set with *More
  tools* (the *Short tool sets* extra switches back), and a round + at the top of the track headers (#455, reported by
  Disar). The Tracker tab is now a LYNX extra, off by default.
- Recording: FL Studio's *Auto name playlist tracks* and *Group loop recorded takes* (on, as in FL), step-edit keys and
  the sustain pedal as in FL, the input latency and round trip in *Settings › Audio*, a noise-burst round-trip
  measurement when the latency clicks do not come back (a UMC22 loopback: takes land 0 samples off, were +183),
  Metronome Subdivisions and Accents, and a dot on Record while Capture MIDI has notes waiting.
- MIDI and sync: MIDI learn can tell 14-bit pairs and endless encoders apart and Pickup can scale (both off), FL
  Studio's velocity Mapping window, Min - Max per link; external sync follows MIDI Time Code when no MIDI clock comes
  (24 / 25 / 29.97 drop / 30 fps; a LYNX addition, tested with LYNX's own MTC out, not yet with outside hardware); a
  plugin's SysEx reaches the MIDI out port whole; on Linux, game controllers work through `/dev/input/js*` (not yet
  tried with a real pad).
- Light and High contrast built-in themes; *Settings › Theme › Import* reads FL Studio `.flstheme` files.
- Settings › General: *Offline mode* (no network connection at all), *Export settings...* / *Import settings...*, a
  Cache section with *Clear cache...*, a RAM budget for decoded samples, an *Update channel* (Stable offers only final
  releases), and *Open double-clicked projects in the window already running* (on). A click on the toolbar's RAM readout
  shows what the memory is made of.
- Safety nets: the Audio editor asks before throwing unsent edits away; *File* shows when the last backup was made; on
  Windows LYNX warns when a project is already open in another LYNX SHARE window; *Missing files* lists every copy it
  finds, best match first; after a crash pinned on a plugin, the crash dialog offers to run that plugin in a separate
  process, and after a crash once the start had finished, a notice offers to reopen the project without third-party
  plugins.
- Templates: subfolders as categories, FL Studio's installed templates, `.flp` / `.als` templates and `.nfo`
  descriptions in the New project window and *File › New from template*.
- Keyboard and screen readers: LYNX's dialogs can be used from the keyboard (#471, reported by audio2000); Shift+F10 or
  the Menu key opens the focused editor's menu; the command palette lists the selection's context menu; knobs, rack
  rows, Mixer strips, tracks, notes and slots have screen-reader names; transport changes and notices are announced.
- Easier to use: History's right-click opens a menu instead of jumping; *Reset* in Customize shows a notice with *Undo*;
  the Device View of an empty track takes the first drop; the Mixer outlines the strip a dropped plugin would land on;
  tool windows and the Mixer's view reopen where they were last closed, per project and layout style; the clip grid has
  scroll bars; selected Piano roll notes are a pale rose; Settings reopens on its last page; the Playlist's zoom and the
  Device View's page reopen as the project was left.
- Updates: the update bar's ✕ hides it until the next start and *Skip this version* is its own button; the crash window
  offers a newer version when there is one; a failed automatic check is shown in *Settings › General › Updates*.
- Opt-in anonymous session counter (*Settings › General › Crash reports › Count sessions*, **off by default**): when on,
  one small message per session gives the version, the system family, the processor type, how it ended and a length
  bucket, with no ID, name, file or time stamp; the server keeps no address. PRIVACY.md describes it.
- Online sessions: new keys for every connection (forward secrecy; a guest on an older LYNX SHARE can still join and the
  host is told to have them update), sessions survive a relay restart ("Reconnecting...", back without losing work),
  chat with *Delivered* / *Read by*, "is typing", a presence list and *Keep this chat on this computer* (off by
  default).
- The Plugin performance monitor shows what a plugin in a separate process or the 32-bit bridge costs per block for the
  round trip, and a *Heaviest mixer tracks* line.
- *Tools › Analyze sample › Get from a link* also takes the link of a web page with audio (GitHub and website builds;
  not in the Microsoft Store version), through a free third-party downloader (yt-dlp) that LYNX asks to install with one
  click the first time, from its official GitHub release, checked against its SHA-256 sums and kept up to date once a
  day, never while playing or recording; you are responsible for each site's terms and for copyright. Some sites need a
  JavaScript runtime: LYNX offers Deno the same way. The audio lands in Documents/LYNX/Downloaded and opens analysed;
  *Use in project* puts it on the Playlist at the project's tempo.
- Help: the Tools guide has a row for every toolbar control, 26 more windows and the chord tools, *Show me* opens the
  window it points at, new How-to cards (Channel settings, the Audio editor, the Event editor), 15 built-in plugins have
  new pages, messages link to their wiki page, the Start page has FL Studio 2026's four task starters, and the Pattern
  and Clip-launch tours start with a "Your first beat" / "Your first clip" card. The new texts in other languages are
  machine-translated, marked for native review.
- The Support window has *Donate once* and *Donate monthly* (both open the Ko-fi page).
- **Look:** the logo is polished: the pepper stem is gone, the curves are cleaner, and the mark is larger in the app
  icon, so it reads better in the taskbar and title bars (logo by w3teal).
- **Hear a step as you click it** (#536): a step turned on in the Channel rack plays its channel once, at the channel's
  pitch and through its mixer track (dragging across steps plays each one turned on; not while the song plays, and no
  undo step). FL Studio's step clicks are silent, so this is a LYNX extra, on by default (*Settings › LYNX extras ›
  Channel Rack › Play a step's sound when it is turned on*, off in FL-exact). Suggested by Francisc0422.
- **Velocity (MIDI effect)** in a channel's menu, after Live's Velocity device: Drive, Compand, Random, Out Hi / Low,
  Range, Lowest, the Clip / Gate / Fixed modes and Operation shape the velocities of the song, the pattern, the Piano
  roll's preview and live MIDI as they play (Random repeats the same way from the song's start). Live sets' Velocity
  devices land on it instead of being written into the notes (unless a later MIDI effect changes the velocity).
- **Facet EQ band dynamics**, as in Pro-Q 4: per-band attack and release, an external side chain, a Band / Free
  side-chain filter and *Audition*; Pro-Q 4 settings bring them over.
- ***File › Project files...***: the samples the project uses, the missing ones and unused recordings in one window,
  with buttons for the cleanup actions LYNX already had.
- After FL Studio's fast scan (*Add › Refresh plugin list*), the Browser shows the plugins not verified yet and the new
  ones under each Installed folder, as FL does; a plugin is verified when you add it, the scan ends with FL's *Fast scan
  completed* box, and CLAP plugins are described from their own information.
- You can now also support LYNX SHARE through **Liberapay** and **GitHub Sponsors**: *Help › Support LYNX SHARE...* has
  a *Liberapay* and a *GitHub Sponsors* button next to Ko-fi's two, and the README, the site and GitHub's Sponsor button
  link them too. Donating stays optional and never unlocks anything.

**Fixes**
- **Linux: LYNX no longer crashes a few seconds after every start** when a file or folder in Music, Documents, Desktop
  or Downloads has a name that is not valid UTF-8, such as a Latin-1 `Voilà.wav` from an old Windows disk (#532;
  `munmap_chunk(): invalid pointer` or another `malloc()` error). When the Browser's search index listed those folders,
  JUCE's Linux folder listing copied such a name's raw bytes into a buffer sized for its decoded characters and wrote
  past its end. Not specific to CachyOS: 0.1.34 crashed the same way on Arch with such names. Such names are now skipped
  (LYNX could not open them anyway, and LYNX on macOS already skipped them). Where `/usr/lib64` is `/usr/lib` (Arch and
  its kin), the LV2 folder is also no longer read twice at start (.ttl files opened 5,750 -> 904). Reported by
  SEGFAULT3102.
- **MIDI recorded in the Clip-launch and Simple layouts goes to your track** (#538): Record now puts the notes into a
  new clip on the armed track (Simple: the selected track), playing through the instrument you heard while recording.
  Before, they went into the Channel rack's current pattern, with no clip on the track, or into a pattern clip on
  another track. The Pattern layout keeps FL Studio's take into the current pattern. Reported by zeyus.
- **A new 3x Osc has its controls without FL Studio** (#544): where LYNX found no FL Studio, a 3x Osc opened as an empty
  page with one line of text, and none of its settings could be changed. A new one now starts as FL Studio's own does
  (three sines, oscillators 2 and 3 one and two octaves lower), instead of as one sine. Projects and presets that
  already have such a channel open with working controls and sound as before. Reported by JalvinGaming.
- **Sytrus without FL Studio installed no longer plays white noise** (#539): LYNX's own Sytrus presets, used for a new
  Sytrus channel and its preset menu when no FL Studio is found, had every operator's NOISE knob at full and played an
  octave above their design. They now match FL's render of the same states in pitch and tone, with levels within 0.5 dB
  (Choral Sines 1.5 dB), and a new Sytrus channel costs less (167 -> 97 instructions per sample for one note, 446 -> 192
  for chords). Projects that already hold the old sound keep it; choosing the preset again gives the fixed one. Ogun and
  Autogun were checked against FL's own Ogun and already matched it. Reported by mitalibaidya52-prog.
- **Menus close when LYNX loses the focus** (#541): after Alt-Tab or Cmd-Tab, a right-click menu stayed above the other
  app. Now a menu closes with nothing chosen, wherever the pointer is, and so do LYNX's own popups (the command palette,
  the Plugin and Project pickers, call-out boxes, quick tips and the value read-out); detached and plugin windows stay.
  Checked on Windows, on Linux (X11) and by the self-test on macOS; KDE on Wayland was not tried. Reported by
  stabbing-emoji.
- **The Simple layout's drop lane no longer leaves trails** (#542): scrolling or zooming an empty Playlist sideways slid
  the "Drop a loop, audio or MIDI file here" box with the song and left dashed pieces of its border behind; it now stays
  in place with its text centred. A clip title held at the left edge no longer leaves a one-row piece of the old title
  behind. Reported by stabbing-emoji.
- **When the system blocks a recording, a save or an export, LYNX says why.** On Windows the window says "Windows
  blocked LYNX SHARE from writing to this folder", names Controlled folder access (Windows Security › Ransomware
  protection) and offers *Open Windows Security* and *Choose another folder*; on Linux and macOS it names the folder,
  and a full disk, a missing or read-only folder and a file in use each get their own words (*Settings › LYNX extras ›
  Explain blocked recordings, saves and exports*, on). Reported on Discord.
- **Docked plugin editors fit the screen:** a docked editor that can be resized (LYNX's own or a third-party plugin)
  shrinks to the docked area when it opens, when LYNX's window is resized and when the scale changes, down to the
  editor's own minimum size; a fixed-size editor keeps its size, with its title bar and close button inside the area.
  Before, it could run off a small screen (LYNX Tune at 1366 x 768 and 150 %).
- **Effects inside Patcher open their own editor:** double-clicking a built-in effect node in a Patcher opens the same
  editor the effect has in a mixer slot (EQ 2's graph, Limiter, Delay 3, Reeverb 2 and 135 more), as in FL Studio; edits
  there change only that node. Reported on Discord.
- **Alt+wheel track height works smoothly on trackpads:** small trackpad steps add up to whole zoom levels, the row
  under the pointer stays under it for the whole gesture, and the trackpad's momentum no longer keeps zooming after your
  fingers lift. A mouse wheel works as before. Reported on Discord.
- The What's new notice after an update lists the new version's features; it showed 0.1.33's text after every update.
- **Windows: LYNX no longer hangs while quitting with a file dialog open** that had one of its own boxes over it (a
  "file not found" box, for example): the dialog and its box are closed within 3 seconds and LYNX quits. Found by the
  Windows UI monkey test.
- **No more input feedback loop** (#468): when an armed Voice or Guitar track listens to an input that is really the
  output's own monitor (PipeWire's or PulseAudio's default capture without a microphone, a loopback), the sound no
  longer goes round and grows. The *Input loop guard* (Settings › LYNX extras › Mixer, on) stops hearing that input
  within about 0.6 s, a notice offers *Hear the input again*, and recording goes on; a real voice with music and echoes
  does not trip it. Reported by audio2000.
- Synth1 and other older 64-bit VST2 plugins that keep a memory address in 32 bits no longer crash LYNX on Windows
  (#450): LYNX.exe is now built as FL Studio's FL64.exe is (no high-entropy ASLR; ASLR and DEP stay on). A test that
  crashed within the first second now plays Synth1 for about 13,000 audio blocks with more than 6,000 program changes. A
  VST2 program change, a loaded .fxp / .fxb bank and a restored state now wait for the plugin's audio block to end.
  Reported by medievilmusic.
- With *Separate plugin process* on, plugins with many outputs (Kontakt 8 has 64) no longer crash in their process
  (#478): the shared block holds 128 channels (it held 32). Reported by YoussefZidan-1.
- A crash inside a plugin is now pinned on that plugin from the crash file, and at the next start LYNX remembers it as
  crash-prone and names it (#507: the crash was in DecentSampler). Reported by GrandeT44. A hosted plugin that crashes
  or throws while it is created or first prepared is switched off and recorded as crash-prone instead of ending LYNX,
  and on Windows a C++ exception from a MinGW-built plugin no longer ends LYNX.
- Going back to the Clip-launch layout no longer crashes LYNX SHARE (since 0.1.32, Clip-launch, then Pattern or Simple,
  then Clip-launch again closed the app on Linux and Windows); the same hint also crashed LYNX at quit after the
  Clip-launch layout had been used. A test switches between all three layouts 20 times each way.
- LYNX no longer crashes on Linux when a dialog is up while a window is kept above the main window (the windows kept
  bringing each other to the front until the app ran out of stack). Quitting while LYNX's own file chooser or the ADR
  window is open no longer crashes; a VST3 plugin's view is attached only once its window exists on screen (crash
  reports showed a Windows crash there; checked with a test plugin, not with Waves H-Delay itself).
- Muting, unmuting or soloing a Playlist track while the song plays is heard at once (#446), and edits made while the
  song plays are followed the same way (#493): cutting, shortening or deleting a playing audio clip or its track ends
  its sound where the clip now ends, and a stem split while playing no longer plays twice and louder. Reported by
  Crispy-alt and SCHWARZDICHTER.
- Misc › Level adjustments › Mod X / Mod Y automation now plays: the channel's filter follows the clip on the Sampler,
  3x Osc, DX10, BeepMap and Granulizer, with FL's 0-256 range (#502). Reported by jolytheidioteas.
- Piano-roll events and song-start values of plugins hosted in an FL project (VST, VST3, CLAP) and of FL's native
  effects and generators import on FL's ranges, and the .flp export writes them back so: in FL's 46 demos the effects'
  dropped cases went from 18 to 0, and Sytrus', GMS', MiniSynth's, Ogun's, Toxic Biohazard's and DirectWave's to 0 (FLEX
  and Patcher keep a few) (#510). Reported by jolytheidioteas.
- Freeze nulls again on real projects: FL Studio's "Ookay - Thief" demo, frozen, sounds as it plays live (the frozen mix
  was -2.5 dB off since 0.1.33). Split stem export with a peak / formula controller or Master automation renders the
  shared mix once ("Right Night feeling", 46 inserts: 50 minutes, now 3).
- Long analyses (tempo detection, auto-warp, every slicer, key detection of a dropped loop) run in the background with a
  progress window and Cancel. Extract stems works as in FL (only the part the clip plays, FL's stem names, a "Rest" stem
  so the stems add up to the source). Slicex auto-slices only samples of 1 to 30 seconds, as FL does.
- Delay compensation and each insert's state follow the inserts and channels themselves: putting in, removing or moving
  a channel or insert while the song plays no longer restarts the other audio clips or rebuilds every later delay line
  from silence. A quick key tap on a channel rendered ahead is no longer silent. The metronome's first click is no
  longer one audio block early (within 2 samples of the beat in all 54 test runs), the click lines up with the
  delay-compensated music and a count-in starts on its downbeat (#448, contributed by DERALKERAL).
- The toolbar's POLY shows the voices really being mixed, as FL's does (#496). Reported by nivram77661.
- The Slice tool cuts at the nearest tick with snap off and where its line is drawn (#484), and the bold clip-end lines
  show only for tools that resize there (#485). Shift+paint in the Playlist fills to the left too and stays on the track
  the stroke started on, as FL Studio 2026 does (#439). A stopped song's position can sit past the song's end; Play
  starts from the song's start, as in FL (#431). A double click on a track's resize band only does what the band does
  (#469). Reported by audio2000 and yannikthegenius.
- Simple layout: each wheel notch scrolls exactly one track (#488, #489); a double click on a track header follows one
  rule for every kind of track (#470); the row under the last track no longer acts like a track (#473) and an empty
  project shows just the drop strip (#341); the New track chooser's tiles use the matching icons, drawn with the same
  stroke as the other tiles (#443) and keep a gap between Guitar and Bass (#513); the title bar's tools are centred and
  the Playlist bar's buttons are as tall as the Arrangement box (#461); the save status drops its cloud icon (#442); the
  metronome lights in the accent while on (#452) and its volume shows no second bubble (#445); track groups are buses in
  Simple and Clip-launch and FL's folding groups in the Pattern layout (#421). Reported by audio2000, stabbing-emoji and
  yannikthegenius.
- Settings › *Mouse wheel on knobs and faders* applies to the Playlist's Master and return rows and to every other knob
  and fader that ignored it (#457), a knob the page scrolls under a still pointer no longer stops the page's wheel
  scroll, and the wheel over a Settings slider bar (Tempo, Beats per bar, Default fade...) moves either the value or the
  page, never both (#519). Reported by yannikthegenius and stabbing-emoji.
- The accent colour reaches every button after a change in Settings › Theme without a restart (#454); menu items that
  switch something on and off keep one name and show a tick (*Favorite*, *Deactivate*, the clip's *Muted*...; #429); the
  About window gives the formats their own paragraph (#462); the TRACK box shows only the mixer track's number, as in FL
  (#466). Reported by stabbing-emoji, yannikthegenius and audio2000.
- A sample dragged from LYNX's Browser onto a Drum Rack pad loads onto the pad under the mouse; FPC, Slicex, DirectWave
  and Fruity Slicer take the Browser's drag too (#526). Reported by logixoul.
- *Customize*'s tabs keep the theme's rounded corners (#525); a Settings row stays on one line, cutting only a caption
  that still doesn't fit (#527); the plugin scan's bar on the Welcome page shows only while a scan runs (#529); the
  Ko-fi note's buttons keep their gap (#518). Reported and suggested by stabbing-emoji.
- The Channel rack's Transpose box no longer closes at once on Linux (#505). Reported by Gugugagajjjj.
- Harmor's X / Y pad follows its X / Y knobs (#511). Reported by mitalibaidya52-prog.
- The chosen PipeWire buffer size is kept across restarts; every start opened 256 samples (#512). Reported by
  pixfox-official.
- Drawing automation with Alt+drag no longer gets stuck on Linux, and the hint names the window manager's own Alt+drag
  (#515). Reported by yannikthegenius.
- *Discard* in the "Save changes?" question runs its next step after the question is gone, so the file chooser can no
  longer open behind the main window (#506; also checked on Windows: after *Discard*, *File › Open* shows the system's
  Open dialog in front and opens the chosen file). Reported by steveprograming. With a popup above that question,
  another request no longer opens a second question.
- An export with a plugin window open sets the plugins up on the message thread, keeps a backup of the project before it
  starts, and writes its steps into a freeze report (#517; see Known issues). LYNX no longer aborts at quit while a
  crash report is still being sent: the report is kept for the next start. Reported by yannikthegenius.
- Recording latency: on PipeWire the output latency includes the playback quantum, and recorded MIDI is timed from the
  start of the audio callback. Linux, PipeWire without a session manager: a notice suggests starting WirePlumber or
  choosing ALSA. Windows, ASIO: a driver that changes its own sample rate restarts the device at the new rate (not yet
  tried on an ASIO interface). Every device type but JACK, PipeWire and CoreAudio opens under a time limit.
- Samples longer than 30 s play and show again in FL Studio Mobile's DW Sampler and Slicer, Edison's fallback load, Edit
  notes, the ADR window, Fruity Granulizer's waveform and the clip audio panel. A sample whose rate isn't a usable
  number no longer plays garbage in the FPC and Browser previews.
- FL Studio's demo "Astes - Bien Duro" can be saved after it is opened: half a character in an FL project's text becomes
  the replacement character (�), and every text LYNX writes into a .lynx project is checked the same way.
- Saving shows a notice when the copy of the replaced version cannot be written, and on Linux and macOS a save also
  syncs its folder to disk. A damaged settings file no longer stops LYNX from starting. Two LYNX windows started at the
  same moment always see each other.
- Docked plugin windows (Windows): a click on the header gives the keys back to the plugin (Ctrl+Z reaches Melodyne). A
  project whose only ARA clip is muted exports again.
- Playlist: a clip's menu button stays on short clips and on clips half out of view (#444). Sampler: the Misc tab
  follows FL's layout and all three tabs keep one window size, as in FL Studio (#492). Contributed by FKHR26.
- Smaller FL-exact fixes: the Channel rack opens at 16 steps, Ctrl+R is FL's *Export › Wave file* again, a channel's
  *Delete...* asks first in FL's Confirm box, Distructor's FL automation reaches the right column, Fruity Frequency
  Shifter, Vintage Phaser and Blood Overdrive read their values as FL does, and the Pattern layout's Browser ALL tab
  lists its roots in FL Studio 2026's order.
- **Less text cut short** at the default size: with plugin editors and the Sampler window now counted too, English cut
  texts 85 -> 0; Chinese, Japanese and Korean 10 -> 0, Russian 264 -> 63, Portuguese (Brazil) 258 -> 44, German 69 ->
  27. A check finds cut text in every language on every change.
- **Translations use one word per idea:** a glossary of LYNX SHARE's core terms in every language and a check on every
  change; one name for the Mixer and the effect "delay" kept apart from latency in each language, the German interface
  in the formal register (Sie), Italian plural counts, Wet / Dry in Portuguese (Brazil). The English interface uses US
  spelling throughout. Error messages (about a hundred) end with the step that gets you going again, in all 15
  languages.
- **Safer with damaged files and crashing plugins.** A damaged or hand-made file no longer crashes, hangs, fills the
  disk or takes all the memory: LYNX refuses it with one message (the reader's reason follows as "Technical detail (in
  English): ..."). This covers files nested tens of thousands of levels deep, FL Studio projects flooded with events,
  MIDI files of millions of notes, a long VBR MP3 that starts with silence (a 40-minute mix asked for 4.25 GB), sample
  headers that claim hours or terabytes, SoundFonts, SFZ and DirectWave zones that point past their data, zip bombs in
  project packages, an IT module whose samples share one place (a 60 s hang at 2.1 GB, now refused in 0.7 s), Live sets
  with groups nested over 32 levels, and a GarageBand project with damaged song data. Every reader of a file someone
  could send you was run against millions of generated damaged files under memory checkers; each fix has a test.
- Opening a big project from another program (.flp, .als, .mid, .dawproject...) or a .lynx project with many samples
  shows a progress panel with Cancel; *Cancel* stops the reading at its next step, and the project you had stays usable
  until the new one is in.
- Live sessions: a relay message with broken UTF-8 text, or one nested thousands of levels deep, no longer crashes
  everyone connected; until the host lets someone in, nothing but one small control message is accepted from them.
- Plugin scan: when a plugin shows a window while it is examined (a licence or first-run box), the scan waits for you,
  as FL Studio does, with a Skip button; a plugin whose file cannot be loaded is listed as failed with the system's
  reason.
- Exporting at another sample rate than your audio device's no longer changes the key of a plugin that runs in a
  separate process. A typing-keyboard note no longer stays stuck when many notes went to the audio engine at once.
- A project opened after another one could play some of LYNX's effects, and audio clips in Slice stretch, with the other
  project's version of their sound, when both had the same one in the same place. A normal export was right; a real-time
  export records the playback, so it was not. Every project now plays with the version it was saved with.
- A plugin in a process of its own that prints a lot of messages (about 64 KB on Linux) no longer stops responding: LYNX
  never read them, and the plugin waited for that forever.
- Linux: a window could open at the wrong size and stay there, mostly on a busy computer, such as a plugin window taller
  than the screen with its title bar out of reach.
- LYNX's plugins in other hosts: a project or preset loaded while the plugin is already running now plays with the sound
  engine it was saved with and tells the host its delay at once, so the track stays in time (before, only after the host
  restarted the plugin). Most audible with Timeprism, whose delay is new in this release.
- **Saving no longer loses the settings of a slow plugin in silence:** a plugin in its own process that needed more than
  10 s to hand over its settings was stopped, and the project kept its old ones without a word. Now it plays on, a note
  names the plugin LYNX waits for, and if the answer still does not come in time, a window names the plugins whose
  settings were not saved and the project stays marked as changed; a late answer is kept for the next save. Loading
  settings that take longer than 10 s no longer stops the plugin either. Checked with a test plugin that takes 12 s, on
  Linux.
- **Held notes are no longer cut where the tempo jumps** in projects saved before 0.1.35, or when the tempo is changed
  by hand while playing: LYNX took the jump for a seek and sent the instrument note-off, all notes off and all sound
  off. Real seeks, loops, markers and Stop still end them. A marker inside the audio block of a tempo jump is no longer
  skipped. Checked with LYNX's synth and a test plugin at buffers of 64 to 2,048 samples. Reported on Discord.
- **Linux and macOS: a plugin in its own process no longer drops out while it hands over large settings.** LYNX's
  once-a-second check that the plugin's process is alive could land in the middle of the message; a healthy plugin was then
  reported as crashed, and its changes since its settings were last read were lost. The larger the settings, the likelier
  (about 1 in 660 transfers of 1 MB, 1 in 44 of 10 MB in our test).
- **A plugin whose save fails keeps its settings in the project:** when a plugin answers a save with an error or with nothing,
  LYNX keeps the last settings it knows (from the project, or from the last save that worked) instead of saving empty ones.
- **A plugin in its own process that stalls once plays on:** one audio block that took longer than 0.5 s got the plugin
  stopped for good; now that takes about 10 s without an answer. LYNX's own audio waits no longer for it than before, a
  crash is still noticed at once, notes let go of meanwhile do not hang, and an export waits for the late block instead
  of leaving a gap. Checked with stalls of 0.3 to 8 s in a test plugin.
- **The tempo display follows the song's tempo automation** while it plays, as in FL Studio, and shows the last tempo
  played when you stop; it stayed on the project's tempo. Dragging or typing still changes the project's own tempo.
  Reported on Discord.
- **Plugins that take long to load get the time they need:** a plugin in its own process that was still busy after 30 s
  was given up on. LYNX now waits as long as it works, up to 5 minutes, and a note names the plugin being loaded; one
  that does nothing is still given up on after 30 s. Checked with a test plugin that loads for 36 s. Reported on
  Discord.
- **Channel rack knobs turn while you drag them in a rack scrolled sideways:** a channel's volume and pan knobs stood
  still there until the mouse was released, though the value changed. An automation clip's MIN and MAX knobs now turn
  while they are dragged too. Reported on Discord.

**Formats**
- ***Export to FL Studio* writes FL-native effects made or edited in LYNX as FL's own plugins** with their settings and
  automation, instead of rendering their insert to audio: 35 FL effects (Fruity Balance, Limiter, Compressor, the
  delays, Reeverb 2, Blood Overdrive...) and BooBass; Maximus, Vocodex, EQUO and a few more go as FL's plugin while left
  at their defaults. In FL Studio 2026, 32 of 36 effects changed the sound the same way as in LYNX. Fruity Squeeze,
  Vintage Phaser, Pitch Shifter and LuxeVerb joined them later (all 222 FL 2026 presets of the four come back with the
  same controls), and BooBass's knob automation goes too. The export also writes live controller links (Envelope, Peak,
  Formula and X-Y Controllers), FL's slot on / off, mixer EQ band, master pitch, main swing and stereo separation
  automation, and the Master's Apex Limiter as a Fruity Limiter.
- Ableton Live set export: Operator and Meld that became Tetra and Braid go back as Live's devices, and so does every
  translated effect, with their automation; edited Operator / Meld values and envelopes go back too; take lanes are
  written as Live 12 take lanes; a rack's macro automation goes on Live's Macro Controls. In a round trip of 14 test
  sets 309 of 404 devices go back (170 before). On import, Shifter, the legacy Frequency Shifter, Phaser, Flanger, Auto
  Pan, Filter Delay, Auto Shift, Analog, Collision and Electric come in as approximations; Core Library presets that
  load 1,531 -> 1,867.
- **New sampler formats:** Decent Sampler presets (`.dspreset`) and Logic EXS24 instruments (`.exs`) open as DirectWave
  programs; Fruity Slicer 2 in FL projects plays on Fruity Slicer.
- **Opus and WebM audio:** `.opus` files, Opus in `.ogg`, and `.webm`, `.weba` and `.mka` files with Opus or Vorbis
  audio show in the Browser and drop onto the Channel rack, the Playlist and the samplers, on Windows, macOS and Linux.
  64-bit float WAVs and WAVs with more than two channels are read. AIFF / AIFC markers and loops, FLAC cue sheets and
  RF64 / BW64 markers are read.
- Ableton grooves: binary `.agr` files (all 14 of Live 12's Core Library) are read, the Browser lists them and drags
  them onto the Groove Pool, and a pool row exports a groove as `.agr`.
- Export: *Master channels* writes one 5.1 / 7.1 / 7.1.4 WAV with the speaker mask players expect, AIFF too, FLAC up to
  8 channels (#289); render rates of 22.05, 32 and 176.4 kHz; MP3 VBR and the LAME tag (players skip the encoder delay);
  WAV title / artist / comment tags; FL Studio's *Resampling* list; *Gapless MP3* (LYNX extra, off). File names:
  `$bitdepth` is a number like `$bpm`, and `$bpmunit`, `$samplerateunit`, `$sampleratekhzunit` and `$bitdepthunit` add
  the unit; templates saved before give the same names, and WAV and MP3 rendered together each fill them in for their
  own format, so they no longer share a name (#483). Suggested by yannikthegenius.
- MIDI export writes channel volume and pan and their automation as controllers and unrolls Channel rack loops into
  notes (DAWproject too); MIDI import keeps the controllers and time-signature changes, and a MIDI file with only a
  tempo map opens. DAWproject export keeps each route's level. Rows with their own step length go to .flp as FL's 1/16
  rows with the notes where they play, and the .als export writes the rack's loops as notes (#451).
- FL Studio Mobile: pitch-bend automation goes back out through .flm ("Goldhands - Elvira": 158 of 158 automations, 123
  were dropped), and MiniSynth keeps FLM's OSC Mod wheel target.
- Modules: IT files saved by OpenMPT play to their end and at OpenMPT's mix level (-11.2 ... +4.1 dB -> -0.4 ... +0.8 dB
  of libopenmpt). LMMS: the most used LADSPA effects of LMMS's demos land on LYNX's own (dropped effects in LMMS 1.2.2's
  42 demo projects 441 -> 279), and Kicker's sweep is fitted on LYNX Kick.
- *Import tracks* also takes MIDI files and zipped packages; *File › Save a copy for an older LYNX...* offers 0.1.34,
  0.1.29 and 0.1.26 too, and frozen Tetra, Helix, Braid and LYNX Model channels keep their freeze in the copy. Fruity
  Big Clock's FL state is read from FL projects.
- On macOS LYNX no longer makes itself the default program for `.flp` and `.mid` files: one table of file types now
  drives Windows, macOS and Linux (FL, Live, DAWproject and MIDI files are only offered in *Open with*).

**Platform and CI**
- **Signed updates:** the updater installs a release only when its SHA256SUMS.txt carries a good minisign signature from
  the LYNX SHARE release key made for that release's tag, checked before every download (installer, zip, dmg, AppImage,
  *Go back*, the crash dialog's update). The public key is in the README. Flatpak and Store versions keep their own
  signing.
- **Flatpak**, contributed by TheAifam5: every GitHub release builds Flatpak bundles for x86_64 and aarch64 (#434), a
  Flatpak install installs updates through the desktop portal (#394), a workflow can publish a signed Flatpak remote
  (#435), and docs/LINUX.md explains updates and H.264 video export in the sandbox (#436).
- macOS: an update installs in place (copied beside the app, signature checked, swapped after the restart prompt)
  instead of handing over the .dmg (#441; not yet tried on a Mac; see "Please read before you update"). Closing some
  plugin editors (SynthMaster 2 FX) no longer crashes LYNX (#495; not yet tried on a Mac with an Audio Unit). Crash
  reports name LYNX's frames with file and line. Suggested by stabbing-emoji; reported by Tomasinnovator.
- Windows: when an update's installer fails, the version you had is put back. A plugin that ships its own C/C++ runtime
  DLLs is covered by the crash guard.
- Linux: plugin and other secondary windows no longer jump each time they open (#487), and tiling window managers can
  float them (#499; checked with openbox only, not yet on KWin, Mutter, i3, Hyprland or Sway). MIDI keyboards work
  without ALSA's sequencer through raw MIDI ports (#474; input only, not yet tried on the reporter's hardware). With no
  usable X display LYNX says so and exits; `LYNX --export` needs no display. A CJK font ships for Chinese, Japanese and
  Korean text when none is installed. A stall inside a yabridge-bridged plugin is reported as that plugin's; the MIDI
  out sender runs in real time where allowed; `LYNX --displayreport <file>` writes what LYNX sees of your monitors.
  Reported by audio2000, YoussefZidan-1 and pixfox-official.
- Crash reports carry the start mode and name the module of heap-corruption and hang files; every release ships a
  symbols archive (Windows PDB, Linux line tables, macOS dSYM).
- The Discord invite in the README and on the website is a permanent one (#500). Reported by giuliovale.
- JUCE fixes: programs LYNX starts are counted, so the toolbar meter lists processes only when needed (510); on Windows,
  bringing LYNX back to the front and popup menus over a dialog leave a window that is already in place alone (540,
  541); and a popup menu closes once LYNX leaves the front, on every system (610).
- CI: Audio Unit hosting on macOS, JACK on Linux, ASan + UBSan, UI monkeys on Linux (X11, Xwayland) and Windows, gold
  renders on Windows and macOS and with a hosted VST3, plugin-editor and window paint gates, a performance gate against
  0.1.34 with link-time optimization on both sides, libFuzzer harnesses for every file reader, the text-fit gate, and a
  release gate that every field-bug fix has a test or a written reason why not.

**Known issues**
- On GNOME Wayland with monitors at mixed fractional scales, popup menus may open on the monitor below (#530): not
  reproduced with the reporter's layout, so nothing was changed yet; `LYNX --displayreport <file>` helps find it.
- The export freeze with a plugin window open on Linux (#517) was not reproduced in more than 30 runs; the backup and
  the freeze report's export steps help to find it.
- When an export starts or the sample rate changes, a plugin in a process of its own is still set up again on its audio
  thread; no freeze from it has been seen, and 0.1.36 changes it.
- When your Documents folder or your sample folders are on a slow drive or a network, LYNX's window can stop responding
  for a moment: for some seconds while the Browser rebuilds its list, more briefly after a tempo change with a stretched
  clip or an edit during playback. 0.1.36 changes it.
- The File menu and the search palette (Ctrl+Shift+Y) can open with a short delay if FL Studio is installed on a slow or
  network drive, or if you have hundreds of your own templates. The fix is planned for 0.1.36.
- With a denominator of 8 or 16 (#504), bars, the metronome and the play head follow it, but the Piano roll's and
  Playlist's beat lines stay on quarter notes.
- Live's "Sample Reference.als" saved as a .lynx project and opened again still reads all its samples while it opens
  (behind the progress panel, with Cancel); only the import is fast so far.
- LYNX can rarely hang while quitting after the Clip-launch layout was used with every LYNX extra switched off (2 in
  about 30 runs under load in the tests).
- Soundboard (Live's Corpus) has no LFO section yet.
- ValhallaSpaceModulator (VST3) once came back from its saved state 1.4 dB different on the first pass only; whether
  this is the plugin's own modulation or LYNX is still open.

## 0.1.34 beta

Brought forward to fix the Linux crash of 0.1.33, with everything that was ready: LMMS projects, more of Ableton Live, a
Tools guide with a tour of the main windows, an Analyse sample panel with the Browser's Recent downloads, Diptych (a
stereo dimension chorus), FL Studio's Piano roll Chopper, a Live / Reaper shortcut set, Morphine's voice lists, Unicode
paths on Windows, a safe start, and more than twenty fixes and small features from your reports.

**LYNX SHARE leaves alpha: this is the first beta.** The release is "LYNX SHARE 0.1.34 beta" (tag `v0.1.34-beta`, files
`LYNX-0.1.34-beta-...`). Nothing changes in how you update: 0.1.33 and older offer it through their Update button as usual,
and *Help › Go back to 0.1.33...* still returns to the last alpha.

**Fixed first: the crashes of 0.1.33** (#401, #403, #408, #423, #433)
- On Linux, LYNX SHARE 0.1.33 could crash when the mouse moved onto a tool's quick tip, the small name bubble under a
  toolbar button or control. The X11 window system, which LYNX also uses under Wayland, passes mouse movement to the
  bubble's window. The bubble then took its size from itself, which asked for its size again, endlessly, until the app
  ran out of stack. It often happened right after using the second time readout (#401), showing the Playlist's Master row
  (#403) or clicking the toolbar's Open project button (#408), or after a few minutes of work with the pointer resting
  where a bubble appears (#423), because the bubble sits under the control the mouse has just left. By the evening of the
  release day, more than 80 crash reports from about 25 Linux machines had this cause; Windows and macOS were not affected
  (their bubbles let the mouse through). The bubble now keeps its last size while the mouse is on it. Reported by
  yannikthegenius, Flopatron2000 and danboy-lab.
- LYNX no longer crashes at every start when an item of the File menu is pinned to the toolbar (#433). Pinning *File ›
  Start page...* (or any File menu item) from the command palette made the next start crash before the window appeared
  (the terminal said "Killed"), until the settings folder was removed: the pinned buttons asked their menus for their
  state while the main window was being built, and the File menu's Online session items read the live-session part of
  LYNX before it existed. The pinned buttons now ask their menus only once the main window is built, and the File menu
  can be built safely at any time. A test starts LYNX on the reporter's own settings and on a single File menu pin.
  Reported by yannikthegenius.
- **A start that does not finish no longer stops the next ones** (#433). When the last session ended before LYNX had
  finished starting (killed, crashed or hung before its window was up), the next start is a **safe start**: LYNX's
  default project instead of the start-up project, no start page, the window's default place and panel layout (the old
  ones are kept as `main-window (before safe start).txt` and `workspace (before safe start).txt` in the settings folder),
  no LV2 folder load and no plugin scan at start; a notice says so, and the start after it is a normal one.
  `LYNX --safe-mode` starts that way on purpose. If the safe start does not finish either, the next start is a **clean
  start**: the settings files move into a `Settings before the clean start <date>` folder (nothing is deleted; the
  language and the finished setup stay) and LYNX starts as on a new computer, so a damaged setting can no longer keep it
  closed. A "Last used project" that is gone and a default template that is damaged are now said ("no longer there",
  "could not be opened") instead of passing silently or as "not found".
- Hiding the Master from the Playlist's Master and return rows in a song without return tracks emptied the section,
  and turning the rows on again showed nothing, because that choice is saved (#403). Unticking the last row now hides
  the rows, the same as *Hide the mixer rows*, and turning them on again brings the Master back.
- The "Save changes?" question (before opening a project from the toolbar, File › New, a template, a recent project, a
  dropped project, quitting) is safer (#408). What runs after the answer now checks that the window is still there, and
  a second request while the question is open no longer stacks a second question whose answer replaced the file
  chooser the first one had opened.

**Please read before you update**
- **Projects that use Diptych and 0.1.33.** 0.1.33 doesn't know the new Diptych effect: it would drop it and move every
  later effect of the insert up one slot. To give such a project to someone on 0.1.33, use *File › Save a copy for an
  older LYNX...* › 0.1.33 (new, see Added): the copy keeps every slot in place.
- **Online sessions: everyone should use 0.1.34.** A 0.1.33 copy in a 0.1.34 session doesn't get Diptych (its slot stays
  empty there); both sides now say so and name who should update (see Fixed).

**Added**
- **LMMS projects** (#362): *File › Open*, a drop on the window and the Browser open LMMS 1.2 and 1.3 projects (`.mmp`,
  `.mmpz`): Song Editor tracks with their patterns, the Beat/Bassline editor as patterns, sample tracks, automation of
  volume, pan, pitch, mixer levels and tempo, and the FX mixer with its sends. TripleOscillator plays on 3x Osc,
  AudioFileProcessor on the Sampler, Kicker on LYNX Kick, Sf2 Player on LYNX Soundfont, VeSTige as the VST plugin; the
  rest is named in the import report. Reported by pixfox-official.
- **Ableton Live sets:** MIDI clip envelopes (Session automation) become pattern event lanes and go back on export for the
  track's volume, pan and sends; one-shot clips keep their hidden notes in and out; *Create Follow Action Chain* (several
  clips selected, Ctrl+Shift+Enter) in the Clip-launch clip menu and the Pattern layout's grid menu. Dropped audio is
  auto-warped in the Clip-launch layout (Settings › LYNX extras; off in the Pattern layout).
- **Tools guide** (Help › Tools guide..., also in the command palette): every window, toolbar button, editing tool,
  built-in instrument and effect of the current layout, with what it is and when to use it, its key from your key map,
  a search box and group chips. *Show me* rings the control in the main window with a short card; *How to use...* and
  *Wiki page* open the existing help. **Tour of the main windows** (Help menu, or *Take the tour* in the guide): six stops
  per layout; offered once after the first-run welcome card (not after Skip, and not with "I'm new to making music", which
  starts the first-song tour).
- **Analyse sample** (Tools › Analyse sample..., the Browser's file menu, a Playlist audio clip's menu, a Channel rack
  sample's menu, or a file or link dropped on it): the tempo with ÷2 / ×2 and how sure the reading is, the key with its
  Camelot code and relative key, the key and scale to set in NewTone or Auto-Tune, the length in bars at the project's
  tempo and the loudness (LUFS, true peak), from LYNX's own loop analysis, tempo detector and loudness meter. *Use in
  project* sets the project's tempo and key, *Fit to the project tempo* warps the clip with Auto-warp; drag the waveform to
  the Playlist or the Channel rack, or send it to the Playlist, the Audio editor, Convert to MIDI or (a Playlist clip) the
  stem split.
- **Recent downloads** in the Browser (Settings › LYNX extras, on): the audio files that arrive in your Downloads folder,
  newest first, each with an *Analyse* button, and a notice when a new one arrives. The folder is watched only once you
  open the entry, on the system's change notifications. **Get audio from a link** (in the panel, the Tools menu and the
  entry's menu): a direct link to a .wav, .mp3, .flac, .ogg or .m4a file, or an Internet Archive item, is saved in
  Documents/LYNX/Downloaded and analysed. You are responsible for having the rights to what you fetch.
- **Diptych** (#398), a new built-in stereo **dimension chorus** (Mixer › LYNX SHARE effects; the plugin pack's
  *LYNX Diptych*, CLAP): two modelled bucket-brigade delay lines swept in opposite directions by one LFO, so a sound gets
  wide and deep with almost no pitch wobble (under 8 cents). Each line has its own compander, emphasis and BBD filters,
  so the *Input* drive takes it from clean to dirty while the output level stays the same. Modes 1 to 4 and 1+4, 2+4,
  3+4; mono or stereo input; *Cross-mix* at 100 % makes the mono sum exactly the dry sound. Its window shows the two
  sweeps, the In / Out levels and a compander meter (the compressor's gain and the level at the lines' limit). Presets
  for each mode, *80s vocal* and *Wide guitar*. Suggested by MichaelFomenko.
- **Piano roll Chopper** (#411, Alt+U or Tools › Chop...) now matches FL's window: *Pattern* starts on FL's *Default*
  (four 1/16 notes a beat, from your FL Studio's chop patterns), *Time mul*, the six *Levels*, *Absolute pattern* and the
  new *Group notes* (the pieces of each chopped note become one note group); the notes are chopped live while the window
  is open, Reset goes back to FL's defaults and Accept is one undo step. On macOS ⌥U (and the other Option keys that type
  an accent, ⌥E, ⌥I, ⌥N) did nothing at all; they now reach the Piano roll. Suggested by derpage.
- **Shortcut set** (#412, Settings › General): *FL Studio* (the default) or *Live / Reaper style*, where Ctrl+D duplicates
  the selection in the Piano roll and the Playlist (Ctrl+B still works) and Deselect moves to Ctrl+Shift+A. Keys you
  changed yourself stay on top of either set; the F1 sheet and the menus show the set's keys. Suggested by OCTAV3R.
- **Morphine's Polyphony and Glide mode lists** from FL Studio's top bar are now in its channel window (#399): a preset
  set to **Mono** (like FL's "LED Machina 1 FG") plays one note at a time, the last one of a chord, exactly as in FL
  Studio; choose 2 to 32 voices to play chords.
- **File › Save a copy for an older LYNX... can now save for LYNX SHARE 0.1.33**, so a 0.1.34 project opens cleanly in the
  released 0.1.33. The one thing 0.1.34 saves that 0.1.33 does not know is the new **Diptych** effect: 0.1.33 would drop it
  and move every later effect of the insert up one slot (automation and links point at slots by position), so the copy
  turns it into a switched-off Utility in its place and the window lists where. Everything else 0.1.34 adds (Morphine's
  Polyphony and Glide mode, the LMMS and Live imports, Follow Action Chains, the Analyse sample panel) is saved in keys 0.1.33
  already reads, so nothing else is lost. A copy for 0.1.32 or older is made from the 0.1.33 copy.
- **Time selection handles on the ruler** (#409, a LYNX extra in Settings › LYNX extras › Playlist): a plain drag inside the
  Playlist's time selection moves it, and its left and right edges are handles that make it longer or shorter (a plain
  click still sets the song position). Off by default in the Pattern layout, where FL's plain press on the ruler sets the
  song position (FL moves a selection with Shift+drag and its nearer edge with a right-drag, both unchanged); always on in
  the Clip-launch and Simple layouts. Suggested by yannikthegenius.
- **Master and return rows** (#410): their right-click menu puts them at the top or the bottom of the Playlist, keeps them
  pinned in view (as before) or lets them scroll with the tracks, and sets their row height; unpinned, dragging their
  divider sets the row height. Suggested by yannikthegenius.
- **Templates folder** (#406): Settings › Files › Templates folder picks where File › Save as template... saves and File ›
  New project... looks (Choose..., Open, Default). The default stays Documents/LYNX/Templates, beside your projects.
  Suggested by yannikthegenius.
- **Start page order** (#418): the "Start a new project" entries can be dragged into your own order, or moved with a
  right-click (Move to the top, Move up, Move down, Reset the order). The order is kept in your settings, so your own
  template can sit first. Suggested by yannikthegenius.
- **Keep existing pattern names when cloning** (#407, Settings › LYNX extras, on): Clone names the copy after its source
  ("Pattern 3 #2") and no other pattern is renamed. Off gives FL's numbering, where the default-named patterns after the
  copy move down one. Suggested by GCollist.
- **Patterns › Random color**, after *Color*, as in FL (the same pick as the Playlist clip menu's).
- **FL Studio's small gaps** (the Pattern layout, as FL 2026 has them):
  - the Browser's *Delete file...* question has *Remember my choice* (Settings › General › Manage messages asks again);
  - *Patterns › Select in playlist* selects every clip of the pattern (from the picker, of every picked pattern); hold
    Shift to also zoom on them;
  - *Patterns › Open in project browser* (Ctrl+Shift+P) shows the pattern in the Browser's project tree;
  - the Channel rack menu's *Create layer with selected channels* adds a Layer with the selected channels as its children;
  - DirectWave: Up / Down pick the previous / next zone (Shift extends the selection);
  - an audio clip's *Chop › Chop into regions* cuts it at its file's cue points and regions; *Chop › Trim outside
    selection* keeps only its part inside the time selection;
  - reversing the selected audio clips shows a hint, as the pitch keys do;
  - *Export › Split mixer tracks*: FL's *Master* and *Current* boxes (Current: the Current track's stem; off by default);
  - the Mixer's title bar has FL's **+** (*Add a new track after the selected track*; right-click: Add one / Add multiple /
    Add from state);
  - the Piano roll's Tools menu says *Randomize...* and *Glue*, as FL;
  - the Riff machine's steps run in FL's order (4 Mirror, then 5 Levels), with FL's step captions as hints;
  - *View › Key labels*: None, All notes, Root notes (the default), Highlighted notes and *White notes only*.
- **Ableton Live's small gaps** (the Clip-launch layout): *Rename* (Ctrl+R) on a device card names the device; the name
  goes to and comes from an `.als` set's device name. **H** (Optimize Arrangement Height) fits the Arrangement's tracks
  to the view and, pressed again, gives back their heights (saved with the song, one undo step; the computer MIDI keyboard
  keeps H while it is on).
- **FL Studio Mobile's small gaps** (the Simple layout): *Unsolo all* in the track menu; *Rotate left / right* on a Drum
  Machine row (right-click its name). The **Tools guide** has a row for each part of the Simple dock and top bar
  (Keyboard, Editor, Effects, Pads, Drum Machine, Controls, Tuner, Lyrics and notes, Automation, Sections, Start from).

**Faster**
- The Clip-launch layout's session mixer draws only the strips a repaint reaches, and its Live text uses one cached font:
  the clip grid's playhead column is cheaper than 0.1.32's again (0.1.33's text-never-squeezed change, #379, had made it
  about 1 % dearer). The Channel rack's automation rows and the toolbar's rounded wells draw on kept paths instead of
  building a new one per shape. The pixels are the same.
- Live sets with many hidden notes (one-shot clips keep them since this version, e.g. 49,027 notes in the "Patience"
  demo) no longer slow the clip grid or an edit: the clip grid's track titles look up their chain once per change, and
  the edit snapshot skips sorting notes that are already in order. Every note is kept; the sound is the same.
- Measured against 0.1.33, FL Studio 2026 and Live 12 on one PC, CPU now in exact processor cycles: while FL's *Thief* plays, LYNX SHARE 0.1.34 uses 31.8 % of one core and 560 MB (FL Studio 91.9 %, 910 MB); *Exoplanet* 39.4 % (FL Studio 100.9 %); Live's *Patience* 66.2 % and 424 MB (Live 124 %, 1,780 MB); the same CPU as 0.1.33 everywhere.

**Fixed**
- **Scrolling a page with the wheel no longer turns the knobs it passes over** (#437): in Settings › Theme › Adjustments,
  and in every other scrolling view (Settings pages, mixer, channel settings, plugin editors, Browser), a wheel or trackpad
  gesture that starts on blank space keeps scrolling the page, however many knobs and sliders pass under the pointer; a
  knob or slider takes the wheel only when the gesture started on it (a pause of 300 ms starts a new gesture). Controls
  that are not in a scrolling view still turn with the wheel, as in FL. Reported by stabbing-emoji.
- **Online sessions: a 0.1.33 copy in a 0.1.34 session is told, on both sides.** The new effect Diptych does not reach a
  0.1.33 guest (its slot stays empty there) and no version notice showed between 0.1.33 and 0.1.34. The 0.1.34 side now
  says who should update and names Diptych, as host and as guest; a 0.1.32 or older copy hears the older items too. The
  gate is a list tied to the "Save a copy for an older LYNX" steps, and a test fails when a release adds a step without its
  live-session entry. No protocol change.
- On Windows, exporting to a folder or file name with letters such as ä, ö, ü, ß, é, Chinese or Japanese characters
  or an emoji now works (#400). A WAV export failed with "Could not write …" after the render, because the loop and
  marker data added to the WAV was written by an API that reads paths in the old Windows code page. Every place LYNX
  SHARE opens a file by its path now passes the name to Windows in full Unicode. The same fix covers Edison's audio in
  saved projects, FL Studio's native wavetables and samples when FL Studio's files sit in such a folder, sample names
  in exported Live sets, the free name offered for a new project, and the performance logs. A test now fails the build if
  a file is opened the old way. Reported by SCHWARZDICHTER.
- Notes deleted while a pattern plays no longer keep sounding (#399). With render-ahead on (the default), a chord
  deleted just before the pattern looped could start once more in the part rendered ahead; when the channel then moved
  back to the live part (a click on the Piano roll's keys, for example), nothing ended those notes, so the last chord
  rang on with its keys lit on the Piano roll keyboard until Stop. Notes now end wherever the channel is rendered. A
  preset change while a chord plays was checked too (see For developers): it leaves no note behind. Reported by Jan12139.
- The Browser lists `.m4a` and `.aac` files (#375). The Sampler and the drop targets already loaded them, but the Browser
  kept its own, shorter list of audio types, so they never appeared (also missing from its Audio filter and File types
  menu). The Browser, the Audio filter, the sample choosers and the Simple view's folder list now all read one list of
  the audio files LYNX can load. Reported by HalanoSiblee.
- In the Clip-launch layout, Ctrl+D duplicates the Playlist's selected clips, as in Ableton Live (#412); it deselected
  them, FL Studio's meaning of the key. The Pattern layout keeps FL's keys: Ctrl+B duplicates the selection, Ctrl+D
  deselects it, and the hint bar now says so when Ctrl+D deselects clips. Ctrl+C / Ctrl+V and Ctrl+Z on the Playlist's
  clips were checked in both layouts. Reported by OCTAV3R.
- A dialog made shorter than its text (About LYNX SHARE on a small screen or in a tiling window manager, for example)
  drew its last lines under the buttons (#402). The buttons now stay on their own row at the bottom, and the text
  scrolls above them. This also applies to Support LYNX SHARE, the confirmation dialogs and every message box. At full
  height the dialogs look the same as before. Reported by yannikthegenius.
- Menu shortcuts sit in the dimmer key column at the right of their row again (#405). Most menus wrote the key after the
  name ("Open... Ctrl+O", "Move up Alt+Up") in the name's own font and colour, because the row's text was drawn whole; the
  name and the key are now drawn apart, the key right-aligned, smaller and greyer, as in the rest of the menus. Reported by
  yannikthegenius.
- Menus no longer flash a dark box before their items appear on Linux (#415, since 0.1.33). New windows had been given
  LYNX's background colour so they don't show what is under them before they paint (#337); a menu window showed that
  colour for a moment each time it opened. Menu windows are made the way they were before, other windows keep the colour.
  On Windows the Playlist's "+", the Channel rack's "+", the Add menu and the Mixer slots' plugin menus also took about a
  quarter of a second to open: their three view items (Categories, Simple, Tree) drew three new pictures every time;
  the two pictures are drawn once now. Reported by yannikthegenius.
- *Customize* (Options › Toolbar › Customize toolbar..., also in the toolbar's right-click menu) is a normal window instead
  of a dialog that locks the main window (#413): the Browser, the track headers and the rest stay usable while it is open.
  *Pinned actions › Add...* opens the command palette in the main window, and the action you pick (Enter or a double
  click) is pinned. Before, the palette could not be used while Customize was open. Reported by yannikthegenius.
- Switching from the Pattern layout to the Simple or Clip-launch layout no longer leaves the Pattern toolbar's second
  time readout (Settings › LYNX extras) over the new toolbar's buttons (#417). Reported by yannikthegenius.
- The output monitor in the toolbar stays still while nothing plays (#419): a sample that is not a number (from a plugin)
  drew a line from top to bottom whenever the toolbar repainted, and a level under -80 dB moved the flat line by a
  fraction of a pixel, so the stopped display flickered between a dash and a cross. Reported by yannikthegenius.
- Toolbar buttons with a word no longer cut it to "So..." when it fits: the text's box was rounded a fraction of a pixel
  short of the word (#416, the Song mode button at 1920 px). Reported by yannikthegenius.
- The Pan knob on the track headers has a ring in the lighter grey of the M and S buttons, so it shows at the centre
  position too (#414). Reported by yannikthegenius.
- The track headers' clip marks (a note for tracks whose clips own their notes, a bus mark) take the header's readable
  ink on a light track colour, as the name does, instead of white on yellow (#420). Reported by yannikthegenius.
- A linked track header with two rows (the M button on its first row, the volume, pan and In / Out on the second) can be
  resized along its whole bottom edge (#428): the band stopped under the M button, as FL's does at its LED, which sits at
  the bottom of FL's headers, and under the insert effects column a press on the band went to the list while the pointer
  showed the resize cursor. The list's own rows still take their clicks. Reported by yannikthegenius.
- On / off items in the track header menu, the command palette's row menu and the Plugin manager keep one name with a tick
  (*Pin to top*, *Pin to toolbar*, *Hide from the plugin lists*), as *Show ghost notes* does, instead of changing their
  words (#429). Suggested by yannikthegenius.
- The Up and Down keys in a menu or list taller than the screen scroll it, so the highlighted row stays in view (JUCE fix
  66; before, it went off screen). Type-to-jump in a cut list is 0.1.33's fix, now numbered 65.

**For developers**
- A test switches the preset of every built-in instrument that has a LYNX bank (Morphine in Mono and with voices too)
  while a chord plays, on the real-time path and with render-ahead, then stops: no key stays lit and nothing sounds after
  Stop beyond the new preset's own release and effects tail (#399 follow-up: no stuck voice was found).
- Every rollup batch runs the release's Windows `--selftest` on a GitHub-hosted runner (Round build's selftest job).
- The CI perf gate compares big200's output by its level (RMS and peak within 0.001 dB) instead of its exact hash, which
  differs between AMD and Intel runners; its saved-project hashes follow the version string ("savedBy": "0.1.34").
- The site's social-preview picture takes the app's version from CMake.
- A self-test check that renders two JSFX plugins (round190te item 356) waits for both plugins to be ready before it
  renders, so it no longer fails now and then on CI.
- Windows CPU in the release's performance table is now measured in exact processor cycles (QueryProcessCycleTime /
  QueryThreadCycleTime): the operating system's time accounting charges a thread at the clock tick and read a thread that
  wakes in step with the display anywhere from 1 % to 25 % for the same work.

## 0.1.33 alpha

The feature release: FL Studio's native plugins without FL Studio installed and factory presets for the native effects,
a Playlist you can shape (pinned tracks, Master and return rows, wide meters, routing cables, a Notes window, tracks moved
by dragging their header), stretch markers and file markers on audio clips, SoundFont, GigaStudio and Kontakt instruments
in DirectWave, M4A / AAC samples, FL Studio's Save as window and its effects switch on every Mixer strip, effects dragged
from one insert to another, armed inserts that record without an input, a menu editor, the system's own keys left to the
system (and named as the system names them), less CPU while stopped, a save that no longer freezes the window, tempo
changes that no longer freeze on warped clips and a Flatpak manifest. It closes more than 60 GitHub issues.

**Please read before you update**
- **The first open after updating rebuilds cached audio files once.** Every file LYNX keeps in its cache now
  carries a checksum (see Changed), so the first project you open after updating can take longer while its cached audio
  is made again.
- **Imported FL Studio projects: automation now runs at FL Studio's tick timing, so the sound moves toward FL Studio's.**
  A `.flp` opened in 0.1.33 keeps its PPQ and plays its automation clips as FL does (see Changed). A `.lynx` you saved
  from an `.flp` with an earlier version keeps LYNX's own timing; open the `.flp` again to get FL's. LYNX's own projects
  are unchanged.
- **The Mixer's per-insert effects switch.** Each insert now has FL Studio's effects switch (the plug under the strip),
  separate from each slot's own switch. FL Studio projects with an insert's effects switched off now open that way, so
  those effects are bypassed, as in FL Studio (0.1.32 played them). A copy saved for LYNX 0.1.32 writes every slot of such
  an insert off and says so.
- **"Darken switched-off tracks" is now off by default** (FL draws solo-muted tracks without a veil; #360). Its switch
  stays in Playlist › View and Settings › LYNX extras; a profile where it was switched by hand keeps that choice.
- **The first save of a new project opens FL Studio's Save as window** (PR #373, see From contributors): Ctrl+S, File ›
  Save as... or Save new version on a project that was never saved shows FL's window (name, location, project folder,
  copy used samples) instead of the file dialog; *Skip* opens the file dialog. "Don't show this in the future" turns it
  off and Settings › General › Backup turns it back on. A saved project's Save as... is still the file dialog, as in FL.
- **New default keys where the system has its own** (#378, see Changed). On macOS: Quick quantize is **⌥⌘Q** (as in FL
  Studio for Mac), Stop sound **⇧⌘H**, Play / pause **⇧⌘Space**, Undo history ⌥⇧⌘H and Export › Master ⌥⇧⌘M;
  Metronome and the Piano roll's Import MIDI have no key there. ⌘Q, ⌘H, ⌘M and ⌘Space are the system's again. On GNOME
  and KDE Plasma a few keys moved as well; Windows keeps every FL key. Alt+F4 (⌥F4 on macOS) is FL's "Close FL
  Studio" (File › Exit, with the save question). Shortcuts you set yourself are kept.
- **The Pattern layout follows FL Studio more closely** (the Clip-launch and Simple layouts keep theirs): plain arrow keys
  scroll instead of moving the selection, the mouse wheel uses FL's steps, a note's left edge moves the note, Shift+D in the
  Piano roll is *Discard lengths* and F2 in the Browser is *Find previous*. Each is under Changed, with the setting that
  brings the old way back where there is one.
- **Older LYNX:** *File › Save a copy for an older LYNX...* can now save for LYNX SHARE 0.1.32 and lists what that copy
  loses (see Added).
- **Online sessions: everyone in a session should use 0.1.33.** A 0.1.32 copy can join a 0.1.33 session and edit,
  but it plays an insert whose effects are switched off with those effects on, and it does not show pinned tracks or
  track and insert notes; the 0.1.33 side shows a notice asking to update. In a session hosted on 0.1.32, a 0.1.33
  guest's effects switch, pins and notes don't stay.

**From contributors**
- **FL Studio's Save as window for a new project.** The first save of a project that was never saved (Ctrl+S, File ›
  Save as..., Save new version) opens FL's own window instead of the file dialog: the name filled in (`Project_1`,
  `Project_2`...), the location with Auto and a folder button, "Create new project folder", "Copy used samples to the
  project folder" (into Samples/Imported) and what happens to this session's recordings (Move / Copy / Don't move or
  copy), Information... (title, author, web link, genre), Skip (the file dialog), Save, Cancel. A name that is taken asks
  first, as in FL. A saved project's Save as... stays the file dialog, as in FL; the LYNX extra "Save as and Save to new
  project folder use the Save as window" (off) uses the window there too. "Don't show this in the future" turns it off;
  Settings › General › Backup turns it back on. PR #373 by @DERALKERAL.
- Toolbar switches: hovering one now draws an accent outline instead of the "on" fill, so a hovered switch no longer looks
  switched on. PR #374 by @DERALKERAL.
- "Pattern clips always open the Piano roll" (Settings › LYNX extras, off by default): a double click on a pattern clip
  opens the Piano roll even when the pattern has no notes. PR #344 by @FKHR26.
- The settings (gear) button in the header of channel and plugin windows has a new, cleaner icon. PR #326 by @FKHR26.
- **Flatpak manifest** (`resources/linux/com.lynx_share.LYNX.flatpak.yml`): builds a Flatpak from a released Linux
  tarball, with no rebuild. PipeWire, JACK through PipeWire's JACK, and MIDI through the ALSA sequencer; how to build
  it, and its limits (a standalone `jackd` client, plugins installed under the host's `/usr`), are in `docs/LINUX.md`.
  In the Flatpak, plugins installed as LinuxAudio Flatpak extensions (`org.freedesktop.LinuxAudio.Plugins.*`) are in the
  default plugin folders (VST3, CLAP, LV2, VST2); native builds keep their folders. Not on Flathub yet. PRs #382, #386
  and #391 by @TheAifam5.
- **Piano roll: "Shift selects with the Draw tool too, and only adds"** (View menu and Settings › LYNX extras, off by
  default): Shift+drag with the Draw tool draws a selection box and Shift+click selects a note, as with the Select tool,
  and Shift+click or a Shift box only adds to the selection (Ctrl+Shift+click still takes a note out). Off, Shift works
  as in FL Studio. PR #384 by @DERALKERAL.

**Added**

*FL Studio's plugins and presets*
- **FL Studio's native plugins without FL Studio installed.** Transistor Bass, MiniSynth, Sawer, BassDrum, GMS, Morphine,
  Kepler / Kepler Exo, Toxic, DrumSynth Live, BooBass and FL Slayer play LYNX SHARE's own data sets (computed from textbook
  formulas and cited literature), and 14 engines get LYNX banks of their own. Hardcore's 20 and Distructor's 55 cabinets are
  LYNX's own impulses. FL Keys plays the mda ePiano data (MIT) as "Rhodes", an upright piano sample set (VCSL, CC0) as
  "Grand Piano" and LYNX's own organ as "Roto Organ". Maximus, EQUO, Vocodex, Love Philter, Convolver and Distructor start
  from their own neutral states, with new Maximus and Distructor presets. An `.flp` opened without FL Studio plays the real
  engines on LYNX's data, with a line in the import report; a project made with FL Studio installed says so when FL's file is
  not there. Still FL Studio's only: its factory presets, FL Keys' "mda Piano", the rack compressor types of Harmless and
  Harmor (off without FL Studio) and Soundgoodizer's presets A-D (an approximation plays). Details: docs/FL_INTEGRATION.md.
- **Native effects have factory presets behind the wrapper's ◀ ▶ arrows, also without FL Studio installed** (#363): the
  preset box of Fruity Filter, Reeverb 2, Delay 3, Flanger, Chorus, Limiter, EQUO, Love Philter and the other native effects
  (55 in all) steps through a bank of LYNX SHARE's own presets with ◀ ▶, and a click opens the list, as FL's wrapper does.
  The presets are made for LYNX from each effect's own controls (348 in all; FL's preset files are not used). With FL Studio
  installed, FL's presets come first and the LYNX ones follow in a "LYNX" group; the first Fruity Reeverb now lists its FL
  presets too. With none loaded the box reads "Presets", and each pick is one undo step named as FL's ("next/previous
  preset", "select preset") that is saved with the project.
- **Settings › Files › FL Studio folder** (#291): Browse, Detect and Clear for an FL Studio installation that LYNX SHARE
  does not find itself, for example a Windows drive mounted on Linux. The page says what it found, or whether the saved
  folder is not there now or holds no FL Studio installation. LYNX SHARE only reads there.
- **Slicex's pitch can be automated as in FL Studio**: right-click Slicex's master sliders (level, randomness, LFO, pitch,
  Mod X / Y) › Create automation clip, Init song with this position or Link to controller...; the channel window's PITCH
  knob has Create automation clip too, and the wrapper menu ▾ has Link all parameters... and Browse parameters. Slicex
  now follows an automation of its channel's pitch while it plays.
- **LYNX's Kick, Snare, Clap and Hat get editors**: their sound is now set by knobs in the channel window (pitch, decay,
  level, body, snap, tone, spread...), laid out like FL Studio's Fruit Kick, with presets on the window's arrows, a hit pad
  and automation, controller links and Smart Controls for every knob. Their defaults are the old sound, so existing projects
  play as before. The Drum Rack's pad menu gets a Drums submenu.

*Playlist and arranging*
- **The Playlist view group** (LYNX extras, each with its own switch in Settings › LYNX extras):
  - **Pin tracks to the top** (#293): "Pin to top" in the track menu keeps a track in a band under the ruler while the
    others scroll. The pins are saved with the project.
  - **Master and return rows** (#294, off by default): the Master and the return tracks at the bottom of the Playlist,
    with their level, mute / solo and a wide meter.
  - **Wide track meters** (#295, off by default), with the peak value and dB marks.
  - **Peak numbers on the toolbar's output meter** (#294, on by default); a click on them resets them.
  - **A second time readout** (#343, off by default) beside the main one, in the other unit or one you choose.
  - **Number keys jump to time markers** (#312, off by default; FL's keys otherwise). The Playlist also takes FL Studio's
    plain 1-5 zoom keys, and 7 / 8 / 9 with FL's modifiers, including the incremental pitch with Ctrl.
  - **A double click on the empty workspace shows the Playlist** (#305, on by default).
- **Drag a Playlist track header to move the track** (#365; a LYNX extra, on): a plain drag up or down moves the track (with
  its group; right / left puts it into or out of a group), as Alt+drag did. FL Studio does nothing on that drag, and Ctrl+drag
  and the bottom edge keep FL's range selection and resize; the switch in Settings › LYNX extras gives FL's way back. New keys
  **Alt+Up / Alt+Down** move the selected tracks (FL has no key for it: Shift+wheel and the track menu's Move up / down, which
  now show the keys; with no track selected they scroll, as FL's do). The header's hint bar names the drag.
- **Insert slices the clip under the mouse in the Playlist**, at the nearest grid line, as in FL Studio (#366).
- **Notes window** (#358; a LYNX extra, as REAPER's SWS Notes): View › Notes, docked beside the Playlist or floating. Its
  drop-down picks Project, Track, Mixer insert, Marker or Clip notes; the text follows the selection, every edit is one undo
  step, and "Notes..." at the end of the track, insert, marker and clip menus opens it on that item. Project notes are the
  project's Comments (Project info, and FL Studio's Comments in .flp); the other notes are saved in .lynx only. The "Lyrics
  and notes" panel is now called **Lyrics** (the same text as the project notes). No default key; it can be assigned in
  Manage shortcuts.
- **Routing cables beside the Playlist** (#292; a LYNX extra, off by default): a strip left of the track headers draws each
  track's routing as cables, as REAPER's "Graphical Sends": sends, sidechains and the Master route leave the track (red), what
  comes in arrives in blue, and inserts out of view get numbered tags. The hint bar names each cable and its level; a double
  click opens the Mixer on that insert.
- **Markers that run a command** (#304; LYNX extras, on): a marker named `!stop`, `!pause`, `!goto 9` (or a marker's name) or
  `!metronome on` / `off` does that when the song reaches it, as REAPER's smart markers; markers named `=START` and `=END` set
  the range every export renders. The marker menu's "LYNX command marker" submenu names a marker for you. FL Studio's own
  marker actions are unchanged.
- **Time markers, as in FL Studio**: Playlist › Time markers › **Add key marker** (the Piano roll's Root note | Scale choices
  put a key marker at the time selection or the song position; the ruler shows FL's ♪ before its name, and Playlist key
  markers now keep their keys when the project is saved); **Playlist ▾ › Time markers**, after Zoom as in FL Studio: the same
  submenu as the ruler's right-click.
- Playlist: Shift+5 zooms the tracks to the selection by FL Studio's rule (up to its 280-pixel rows); the track menu's "Show
  ghost notes"; the Automation editor's Target links panel (add, remove, settings, locate, animate).
- **FL Studio's notes of no length** (from .flp files, and Piano roll › Edit › Discard lengths, Shift+D): kept as such, drawn
  as FL's small pills, and played as FL plays them (a generator ends one at the channel's next note; FL's Sampler lets it
  sound on).
- **Always collect and save** (Settings › LYNX extras) now makes a project folder on a new project's first save, named
  after the project, with the samples in its Samples / Imported folder (#251).

*Audio editing*
- **Stretch markers on every audio clip** (#314): the clip menu's Stretch markers ▸ adds markers at the transients, warps,
  quantizes or removes them; drag a marker to stretch, Shift+drag to slide the audio, double-click to remove it, and the
  speed shows while you point at one. In the Clip-launch layout they are called warp markers.
- **The stretch grip** (#291): with STRETCH on, drag the band at the bottom of a clip, or turn the wheel over it, to make
  the clip longer or shorter by grid steps (on in the Clip-launch and Simple layouts, a LYNX extra in the Pattern layout).
- **A WAV file's markers on its clip** (#316): the cue points and regions a WAV file carries show as FL Studio's small flags on
  the clip in the Playlist; Select region picks a region by its name, the hint bar names a flag under the mouse, and "Copy
  file markers to the Playlist" turns them into song markers.
- **The Slice tool** (#339, #340): while held it draws FL's blue line at the pointer and cuts as FL Studio does (see
  Changed); as LYNX extras (on), it also shows its line before you click, and Escape cancels a slice in progress.
- **Settings › Project › Clip fades and crossfades** (#349; LYNX, laid out like REAPER's defaults for media item
  fades and crossfades): the default fade (length, S curve or straight) and crossfade (length, S curve or equal power),
  and switches that give imported and dropped audio clips, recorded takes and both pieces of a cut a fade in and out, with
  a crossfade at the cut left of it, right of it or centred. FL Studio has none of this, so every switch is off by default
  and clips are made exactly as before; the three switches are also in Settings › LYNX extras, and "FL's (no fades)" turns
  them all off. The fades are saved as ordinary clip fades, so they reach an `.flp` export.

*Mixer, routing and recording*
- **FL Studio's effects switch on each Mixer insert**: the plug under a strip switches all of the insert's effects off and on
  again (one undo step), and each slot keeps its own switch, as in FL Studio; .flp projects keep it both ways. A copy saved
  for LYNX 0.1.32 writes every slot of such an insert off and says so.
- **FL Studio's icon row on Mixer strips** (#361): under each strip, the plug switches the insert's effects on and off
  (right-click opens its effect editors), the clock opens the track latency menu, and the dot arms disk recording (it moved
  there from the strip's header, as in FL Studio 2026). In every Mixer layout.
- **Drag an effect onto another mixer track to copy it** (#370), as in FL Studio: drag "Save preset as..." from a slot's menu
  onto a Mixer strip (any layout, the Master too) for a copy in its first free slot, or onto a slot of the effect panel to put
  it there (a filled slot is replaced). Hosted plugins keep their current settings, also when they run in a separate
  process; one undo step. A LYNX extra (on) also lets you drag a slot's name out of the panel onto a strip for an exact copy.
  The same works for a whole mixer track: drag "Save mixer track state as..." from the track's File menu onto another track
  to give it the same effects, level, pan, EQ, name and colour (its routing stays), as FL Studio does.
- **Record an armed insert without an input device** (#371): an insert armed at a position inside it (Post EQ, the
  default, or External and mixer input, Post effects, Post level and panning, Post track) records the audio routed into
  it — samples, instruments, other inserts — with no audio input at all, so you can bounce an insert while you listen.
  With an input chosen too, the take is the insert's sum (input + routed audio), as in FL Studio; "External input only"
  is the input alone. A routed take lands on the song to the sample (no input latency compensation; that stays for the
  input's takes) and equals the insert's export.
- **Recording on the Master**: the Master's arm dot records the Master's output to a file, as an insert's does.
- **Tempo-synced effects after latent ones stay in time** (#356; a LYNX extra, on in the Clip-launch and Simple layouts, off in
  the Pattern layout): each effect slot is told the song position of the audio it is processing, behind the latency of the
  slots and inserts before it, so an LFO or gate after a look-ahead limiter or a linear-phase EQ lines up with the beat (VST2,
  VST3, CLAP, LV2, AU, JSFX and LYNX's own effects, in LYNX or in their own process). FL Studio tells every slot the insert's
  position, so FL projects keep FL's sound in the Pattern layout.
- The **FX** switch in a linked Playlist track's effects list, as in the Mixer (#320). Mixer: a middle click on a filled
  effect slot renames it in place, as FL Studio's "Plugin name" box; FL's own slot names are read from .flp files ("1 Fruity
  Parametric EQ 2"...).
- **Export to the hardware outputs** (#289; a LYNX extra): Export › Channels › "Hardware outputs, one channel each" writes one
  multichannel file with a channel per audio device output, filled as the device would be (5.1 in the standard order). The
  stereo export is unchanged.

*Files and formats*
- Render file names: `$sampleratekhz` writes the sample rate in kHz (44.1, 48, 88.2, 96), next to `$samplerate` in Hz (#392).
- **M4A / AAC samples** (#375): `.m4a` and `.aac` files show in the Browser and load as samples and audio clips from the
  Browser, the file choosers and every drop target. Windows and macOS decode them with the system's own decoder; Linux
  with ffmpeg when it is installed (LYNX SHARE bundles no AAC decoder) — without it the file still lists, and loading it
  says how to install ffmpeg.
- **Ctrl+V pastes files copied in the file manager** (#366; a LYNX extra, on): audio or MIDI files copied in Explorer,
  Finder or a Linux file manager are pasted as a drop of them would place them: in the Playlist at the playhead on the selected
  track, in the Channel rack as new channels, in the Browser into the selected folder. Only when they were copied after LYNX's
  own last copy (or LYNX's clipboard is empty); otherwise Ctrl+V pastes LYNX's clips, steps or notes as before. FL Studio
  ignores such files. Read from Windows' file list (CF_HDROP), macOS' pasteboard file URLs and X11's text/uri-list.
- **File › Import › Audio file...** (#366, after FL's MIDI file...): one or more audio files placed at the playhead on the
  selected track, as a drop. "Import audio file..." is in Manage shortcuts with no key.
- **SoundFonts in DirectWave** (#149): a SoundFont (.sf2 / .sf3) preset opens as a DirectWave program, keeping the font's
  zones, loops, envelopes, filter and levels. DirectWave's editor opens .sf2, .sf3, .gig and .nki files (with a chooser for
  several programs), the Browser has "Open in DirectWave" and "Send to the selected DirectWave", and a SoundFont dropped on a
  DirectWave channel loads into it. A double click on a .sf2 still opens LYNX Soundfont.
- **GigaStudio (.gig)**: release triggers (with their decay), key switches and compressed samples now import (#149).
- **Kontakt (.nki)**: unprotected Kontakt instruments (Kontakt 1 to 8) open as DirectWave channels (#149). Protected
  (encrypted) instruments are refused and never decrypted.
- **File › Save a copy for an older LYNX... can save for LYNX SHARE 0.1.32**: what 0.1.33 adds and 0.1.32 cannot keep is
  taken out or turned into what 0.1.32 plays, and the window lists every such change before you save (pinned tracks, FL's
  slot names and "Show ghost notes", DirectWave's release-sample zones, FL step notes on Samplers, which end after one step
  in 0.1.32, the Notes window's item notes, automation on Slicex's masters and PITCH knob, inserts with their effects
  switched off). The drum knobs are kept; 0.1.32 plays the drums' default sound.

*Customisation and shortcuts*
- **The Interface font list shows each font in itself** (#388): Settings › General › Interface font draws every family of
  its list in that family, so you can pick a font by its looks. A font loads only when its row comes into view and stays
  cached, so the list opens as fast as before, even with hundreds of fonts. Symbol and icon fonts (Wingdings, Webdings,
  Segoe MDL2 Assets...) and fonts that can't draw their own name show it in the normal UI font. Typing a font's first
  letters and the arrow keys work as before. Suggested by stabbing-emoji.
- **Turn the knobs of several selected channels at once in the Channel rack** (#390). FL Studio changes only the channel
  you touch, so LYNX adds two switches in Settings › LYNX extras: Shift+drag on the volume or pan knob of a selected
  channel moves every selected channel's knob by the same amount (on; FL's Shift does nothing there), and "Knobs and mute
  switches of a selected channel change every selected channel" (off) does it for a plain drag, a reset and a click on the
  mute switch, as Ableton Live's mixer does.
- **Customize › Menus** (#300; a fourth tab in the Customize window, after REAPER's "Customize menus/toolbars"): pick
  one of the menu bar's menus, the Playlist track, Playlist clip, Playlist audio clip, Channel rack channel, Mixer insert or
  Piano roll menu, or one of their submenus, then hide or show its items, move them (Move up / Move down, Alt+Up /
  Alt+Down), add or remove your own separators and give an item's text a colour; Reset this menu and Reset all menus go
  back. A hidden item still runs from the command palette, its pins and its shortcut. The edits are yours (`menus.txt` in
  the settings folder), never the project's, and they survive a change of language. With nothing edited, every menu is as
  before.
- **Toolbar presets of your own** (#297): Presets › Save preset as..., Delete preset and Manage presets..., with FL Studio's
  names beside the factory presets. A preset keeps the whole toolbar: which panels show, their order, One row, Grouped,
  Separators, the icon size and the widths set by hand.
- **Pin any command to the toolbar** (#352): right-click a row of the command palette (?) › Pin to toolbar. Pinned actions
  get a row under the toolbar, shown only while something is pinned, or the Pinned actions panel; a button lights while
  its option is on. Pins survive a change of language.
- **Customize › Track header** (#300, also from a linked track header's right-click): show or hide Mute, Solo, arm / input,
  Volume, Pan and I/O, and pick a fader or a knob for the volume. On a widened header the fader stops at 150 px and an I/O
  column shows the track's input, output and sends.
- In the toolbar's edit mode, the hint, transport, snap / pattern and output panels can be resized by their edge, as in FL
  Studio (a double click goes back to Auto). The Customize dialog has tabs.
- **Working time panel** (#306, hidden by default): how long the project has been worked on and the time since the last
  save, with Reset working time and Project info in its menu.
- A middle click on the typing keyboard button opens the selected channel's instrument, or the Channel rack (#307; a LYNX
  extra, on by default: FL Studio does nothing on that click).
- Manage shortcuts › **Find by keys** (#298): press a key combination and the list shows every action it runs, in every
  place, or says it does nothing yet. In the **?** command palette, a right-click on a shortcut action › **Change
  shortcut...** opens Manage shortcuts on it, waiting for the new keys (#351).
- **Settings › General › "Mouse wheel on knobs and faders"** (#302): Always (FL Studio's way, the default), Only with Ctrl
  or Never. With the last two, the wheel over the Channel Rack and the Mixer scrolls them instead of turning a knob.
- **Export presets can be updated and renamed** (#355): the Export window's preset row is Save as... · Update · Rename... ·
  Delete. Changing a choice keeps the preset chosen, marked *modified*, and Update stores the change in it.
- Two LYNX extras, off by default (FL Studio gives those gestures another meaning or none): **Alt+click on an effect slot
  deletes it**, with FL's confirmation (#320), and **the Select tool resizes clips and notes from their edges** (#273).

*FL Studio's and Live's details*
- **FL Studio's details** (the 0.1.33 details pass): the hint bar shows FL's readouts under the mouse: the Playlist's grid
  position and track, a clip's start, length and name, the ruler's bar and time, a note's position, length, key and velocity
  in the Piano roll, its grid and keyboard, and the velocity lane's level. FL's pointers on 11 elements (a hand on buttons,
  slots and Browser entries; up-down on the Channel rack's track numbers and the tempo). A middle click on a Playlist track
  header or a channel button opens "Rename, color and icon", and the wheel over the Playlist ruler zooms.
- **About 40 more of FL Studio's menu items and keys** (the 0.1.33 REA gap-hunt, checked against FL Studio 2026 live):
  - Piano roll: Time markers › Add one every (bar / 2 / 4 / 8 bars), Add two... (a marker at each end of the time selection,
    also in the Playlist) and Delete; Select › Time around selection / Previous time / Next time (Ctrl+Enter, Ctrl+Left,
    Ctrl+Right); the chord tool's "Multiple selection" menu;
  - Channel rack: Color selected (gradient / random / all), Mute and Unmute selected, Set swing mix for selected, Select
    mixer tracks for the selected channels;
  - Browser: Open in a new Sampler / Granulizer / Slicer / Slicex channel on samples; the options menu's Search, Navigation
    history, Actions and Structure sections; Ctrl+Up collapses the tree;
  - Mixer: Alt+click resets a track's input or output to (none); a middle click on "+" opens Add multiple...;
  - the time display's SMPTE 120 fps; the Audio editor's spectrum from 64 to 8192 bands; the Tempo tapper remembers Apply
    tempo; holding A flips STRETCH while dragging an audio clip's edge; Live's "Select on Launch" in the Clip-launch clip menu.
- Notes and clips brought back by Undo come back selected, as in FL Studio (Live's way in the Clip-launch layout: notes only).
- Settings › LYNX extras › "Esc clears the selection first" (on): turned off, Esc in the Pattern layout closes the Playlist or
  Piano roll and keeps the selection, as in FL Studio.
- Live's behaviours in the Clip-launch layout: Esc cancels a clip drag in the Session grid, an empty Browser search reads
  "No Results", and undo names are Live's ("Drop Clip(s)", "Move Notes", 'Change "Song Tempo"'...); the Simple layout keeps
  LYNX's own. In the Pattern layout Alt+wheel over the Playlist steps through FL Studio's zoom levels ("Zoom level N").

*Systems*
- **macOS: LYNX SHARE's menus in the Mac menu bar** (#322): Settings › General › "Menu bar (macOS)" chooses the Mac menu bar
  (the default; the window's menu row is hidden and the toolbar gets its room), the Mac bar and the window (as FL Studio for
  Mac), or the window only. Shortcuts show as the menu items' keys.
- Linux: a touchpad pinch zooms the Playlist, Piano roll, Event and Automation editors, Audio editor, Slicex, Newtone, the
  Patcher map and the zoomable waveforms, as Ctrl+wheel does (#290; XInput 2.4: X.Org 21.1 or newer, or Xwayland).
- Linux AppImage: after an update, the next start says "LYNX SHARE was updated to X" with What's new and **Delete the old
  copy...**, which asks first and names the file.
- CMake options LYNX_BUILD_TESTS and LYNX_BUILD_TOOLS (both ON) to skip the test and tool executables when building from
  source (#368).

**Changed**
- **Clip-launch layout: playback runs on past the end of the song**, as in Ableton Live's Arrangement with Loop off. The
  song used to go back to its start at the end of the last clip, as FL Studio's Song mode does, and that jump cut every
  launched clip. With the loop region on, it still loops. The Pattern and Simple layouts keep FL Studio's loop at the
  song's end. Exports are unchanged.
- **A click on the overview strip above the ruler no longer moves the view** (#383): only a drag does (from 4 px), as in
  FL Studio, so a click meant for the ruler that lands a little too high does nothing. Dragging the window, its edges
  (zoom) and dragging from anywhere on the strip work as before. Playlist and Piano roll; the Piano roll also gets the
  Playlist's 2 px gap between the strip and the ruler.
- The command palette's footer is easier to read (#395): each action and then its key as a key cap ("Pick: [Up / Down]
  Run: [Enter] Close: [Esc]", on macOS ↑ / ↓, ↩ and ⎋), with the item count on the far right ("1539 items", "1 item").
  Suggested by stabbing-emoji.
- Simple layout: the round **+** under the tracks stays under the last track once the project has tracks (only the "Drop a
  loop, audio or MIDI file here" strip goes, as before), and a new track is added there. A clip moved two rows down no
  longer leaves a blank "ghost" row between the tracks: that row is now an ordinary empty track. The main menu's **Add**
  adds tracks in the Simple layout: "Add track..." (the New-track chooser) and the sound list, where each sound makes a new
  Instrument track (it added a Channel rack channel, which the Simple layout doesn't show). "+ Add track" stays at the
  top, where BandLab has it. Asked for on Discord by sidthenugget.
- **Automation in imported FL Studio projects now reaches instruments and effects at FL's exact tick timing.** FL Studio
  hands an automation clip's value to its target once per tick of the project's PPQ, from the tick's first sample, and the
  value is the clip's value at the end of that tick. LYNX SHARE read clips at the start of each 128-sample piece, about one
  FL tick late (a Slicex pitch ramp was −13 dB from FL's render; now −36 dB, and pitch steps match FL's render to its
  noise floor). The project's PPQ is kept with the LYNX project; LYNX SHARE's own projects keep LYNX's timing. Blocks are
  cut only on the FL ticks where a value changes: FL's demo songs cost 0.2-1.4 % more CPU, projects without automation
  nothing.
- **The keys your system keeps reach it** (#378): LYNX's FL Studio keys no longer take a key macOS, Windows, GNOME or KDE
  Plasma uses. On macOS, ⌘Q quits (asking to save first), ⌘H hides, ⌥⌘H hides the others, ⌘M minimizes, ⌘W closes a
  plugin or tool window, ⌘` switches windows and ⌃⌘F / Fn+F goes full screen, whatever has the focus (a text field or the
  typing keyboard too). The keys that moved follow FL Studio for Mac where it has its own: Quick quantize is ⌥⌘Q (as in
  FL for Mac), the Playlist's quantize too; Stop sound is ⇧⌘H, Play / pause ⇧⌘Space (⌘Space is Spotlight), Undo history
  ⌥⇧⌘H, Export › Master ⌥⇧⌘M; Metronome and the Piano roll's Import MIDI have no key there (⇧⌘M is Export MIDI). On
  GNOME the Browser is Shift+Alt+F8 and the Touch keyboard Shift+Alt+F7 (Alt+F7 / F8 move and resize windows) and Capture
  MIDI has no key (Ctrl+Shift+Alt+R records the screen); on KDE Plasma Ctrl+Shift+F4, Ctrl+Shift+F12 and
  Ctrl+Shift+Alt+L replace Plasma's Ctrl+F4, Ctrl+F12 and Ctrl+Alt+L. Alt+F4 is FL's "Close FL Studio": File › Exit, with
  the save question (in a plugin or tool window it closes that window). Windows keeps every FL key. Manage shortcuts warns
  before you give an action a key the system keeps, and a key you choose yourself stays yours; your saved shortcuts are
  kept and only the old defaults move. Suggested by stabbing-emoji.
- Online sessions: when someone joins with LYNX SHARE 0.1.32, the host's notice now says to update it because the Mixer's
  effects switches, pinned tracks and notes won't match (0.1.31.x guests also get the tempo and project settings line, as
  before). A 0.1.33 guest who joins a 0.1.32 host is told to ask the host to update, because those items go back there.
  Both versions still join each other.
- "Darken switched-off tracks" is now off by default (FL draws solo-muted tracks without a veil; #360). Its switch stays in
  Playlist › View and Settings › LYNX extras; a profile where it was switched by hand keeps that choice.
- **Arrow keys in the Pattern layout now scroll, as in FL Studio**: the plain arrows scroll the Piano roll (3 semitones up /
  down, sideways) and move the Playlist one track up / down; Shift+arrows move the selection, as before. Until 0.1.33 the
  plain arrows moved the selected notes or clips; Settings › LYNX extras › "Arrow keys move the selection without Shift" (off)
  brings that back. The Clip-launch and Simple layouts keep Live's plain arrows on the selection.
- **In the Pattern layout, FL Studio's ways** (the Clip-launch and Simple layouts keep theirs):
  - **the mouse wheel's steps are FL Studio's**: a plugin knob moves 5 % a notch (Ctrl 2.5 %, Shift 10 %), a channel's volume
    and pan 3 %, a Mixer fader 1 % of its range, and the tempo 1 BPM (Shift 2); Alt+wheel jumps to the next stop. Before,
    knobs moved 2 % a notch;
  - **dragging a note's left edge moves the note**, as FL's default ("Allow resizing from left", off; Ctrl+Alt+Home or the
    Piano roll's menu turns it on). Before, the left edge resized it;
  - **undo names are FL Studio's** ("Undo playlist move clip", "piano roll add note", "knob tweak (KICK - Volume)"), and
    the History starts with FL's "Last reset".
- Tempo display and Channel rack target mixer track: drag and wheel steps now match FL Studio, and quick wheel turns are one
  undo step (#364).
- **Shift+D in the Piano roll is FL Studio's "Discard lengths"**; LYNX's "Shrink to grid" stays in the menu, with no key.
- **F2 in the Browser is FL Studio's "Find previous"** (as Shift+F3); renaming a plugin in the Plugin database keeps its menu
  item but has no key now.
- FL projects with step notes (notes of no length) on Samplers with the volume envelope on now sound closer to FL Studio:
  those notes ring on as FL lets them instead of stopping after one step.
- **Cutting an audio clip works as in FL Studio** (#349): the left piece keeps the fade-in and the right piece the
  fade-out, the cut has no fade, and the two pieces play on without a click or a dip, as the uncut clip did. Moving a
  piece away ends the join. Projects from FL Studio with sliced audio clips play their joins as FL Studio does.
- **The Slice tool cuts as FL Studio does** (#340): while held it draws FL's blue line at the pointer, and the release cuts
  every clip on the tracks from the one you pressed on to the pointer's, at the pointer. Shift keeps the slanted cut.
- **Cached audio files are checked before LYNX uses them.** Every file LYNX keeps in its cache and reads back as sound or
  data (time-stretched copies, decoded long samples, a video's sound track, the FL plugin database cache, the SoundFont
  preset index, the loop analysis) carries a checksum (xxHash, BSD-2). A damaged file is deleted, made again from its source
  and logged once in `cache-check.log` in the settings folder; a decoded long sample found damaged while a project is open is
  decoded again and swapped in where it plays. The first open after updating rebuilds cached audio files once. Samples
  embedded in an `.flp` are reused only when the stored copy matches the project's bytes.
- Muted Playlist clips are drawn without a frame, as in FL Studio.
- The Playlist's Paint tool spaces its copies by the clip's length rounded up to the snap, as in FL Studio (#348).
- Route selected channels starting from this track (Ctrl+Shift+L) names and colours each insert after its channel, as FL Studio
  does, and needs two or more selected channels (#357).
- Playlist › Time markers: Delete and Change to marker loop are always available, as in FL Studio.
- Live's clip drag in the Session grid starts after 4 pixels of movement, as in Live (it was 5).
- Windows: the Drum Rack, Instrument Rack, MIDI and Audio Effect Rack windows and the Patcher dock in the workspace like every
  plugin window, instead of opening as separate windows (FL Studio's "Detach" options still float them).
- Without FL Studio installed, a new EQUO and a new Love Philter start from FL Studio's Default settings (every control
  does something; Love Philter costs what FL's Default costs, about 0.2 % of a core per instance).
- Fruity Emphasizer: the clipping switch reads CLIPPING HARD / SOFT, as in FL Studio (the same parameter; saved projects are
  unchanged).
- A project opened from a launcher that passes desktop field codes (`%F`, `%U`, as Gear Lever does) no longer shows
  "Could not open: file not found"; every "Could not open" box now shows the full path of the file (#346).
- About's version line can be selected and copied (#318).
- Settings › Files › FL Studio folder no longer repeats the path the box already shows; a folder found automatically
  is shown in the box.
- New third-party components: the mda ePiano sample data (MIT), VCSL's "Upright Piano, Yamaha" samples (CC0) and xxHash
  0.8.3 (BSD-2). Their licence texts ship in every package's `licenses/` folder and they are in THIRD_PARTY.md and the SBOM.

**Fixed**
- Helix's channel window (and the Wavecoil plugin's editor) no longer writes past the end of its macro controls (#396).
  Since macros 5 to 8 were added, opening it filled eight macro slots into room for four: builds with libstdc++
  assertions (Fedora's RPM build, whose LV2 step opens the editor) aborted, and other builds overwrote memory. Its first
  macro row now holds macros 1 to 4 again, and 5 to 8 stay in their own row. Reported by ycollet.
- Exports with EQUO sound like playback again (#397). With "HQ for all plugins" on (the Export window's default), EQUO
  ran its bands an octave lower in the export, so the highs above 10 kHz came out 4 to 9 dB quieter than what you heard
  and the export sounded thinner. EQUO now renders as it plays, with or without that option; its own Oversample switch
  still works in both. Through the reported Master chain (Fruity Compressor, Maximus off, EQUO, Parametric EQ 2, Fruity
  Limiter, Emphasizer) the export now sounds the same as playback at 44.1 and 48 kHz.
- Typing to jump in a long dropdown now scrolls to the row it picks. When a list opened with its first rows over the
  box (the Interface font list on a smaller screen, for example), typing a name highlighted a row that stayed out of
  view; the list now scrolls it into view, clear of the scroll arrows.
- Changing the tempo with a long warped clip no longer freezes LYNX (#381). Each tempo step rendered the clip's whole
  stretch again on the UI, so dragging the tempo display with an auto-warped song (3:53, 119 markers) on the Playlist
  stopped LYNX responding. The new stretch now renders in the background, once the tempo stops moving; until it's
  ready, the clip keeps playing at the new tempo from its previous stretch, as in FL Studio, and it keeps playing when
  the new one takes over. The same applies to warp marker edits, the stretch modes (Beats, Tones, Texture...) and
  Clip-launch clips. Exports still render the stretch in full first.
- **The Playlist's M and the Mixer's on/off switch agree on linked tracks** (#389). With "Link Playlist tracks to mixer
  tracks" on, M on a track header now mutes and unmutes the mixer track and the Playlist track together (one undo step),
  and the Mixer's switch carries the Playlist track along, so the two always show the same state. Before, M could stay
  lit after the Mixer unmuted the track. Without the link, the two stay separate, as in FL Studio.
- macOS: texts that name a key show the Mac's key (#393). The Browser's search said "Search (Ctrl+F)", and Settings, hints,
  tooltips and menus wrote "Ctrl" and "Alt" where the keys are ⌘ and ⌥. A text that names a shortcut now takes it from
  your key map, written as macOS menus write keys ("Search (⌘F)", "⇧⌘Space"), so it shows #378's Mac keys and the keys
  you set yourself; gestures say ⌘+click and ⌥ where they said Ctrl and Alt, in all 15 languages. Knob and plugin drags
  that took only Control on a Mac (fine adjustment, reset) also take ⌘, as their texts say. Windows and Linux are
  unchanged. Reported by stabbing-emoji.
- macOS: no second LYNX icon in the Dock and the App Switcher (⌘Tab) (#385). LYNX starts helper copies of itself (the
  plugin pictures of the Plugin picker, the Browser's indexer, the plugin scan, plugins running in their own process), and
  each one showed up as a second LYNX app with no window. They now run as background helpers, out of the Dock and ⌘Tab;
  a plugin window from a separate plugin process can still be clicked and typed into. Reported by stabbing-emoji.
- The command palette (Ctrl+Shift+Y, ⌘⇧Y on macOS) closes with Esc wherever you clicked in it (#387). After a click on its
  edge, Esc did nothing (in the Simple layout the click handed the keys to the main window). A click on the palette's
  edge now leaves the keys in its text box, so typing goes on, and Esc closes it even when nothing in it has the keys.
  Reported by stabbing-emoji.
- Playlist selection as in FL Studio 2026: in the Pattern layout Ctrl+click selects the clip alone (it used to add or
  remove it; Ctrl+Shift+click does that, and the Clip-launch and Simple layouts keep the toggle, as Live and BandLab),
  Ctrl+drag from a clip draws a selection box, and a Shift box takes its clips out of the selection when the first clip
  it meets was selected. Shift on empty space paints with the Draw tool and slices along a
  slanted line with the Slice tool, instead of drawing a selection box; a Shift+click of the Slice tool cuts nothing.
- Piano roll selection as in FL Studio 2026: Ctrl+click selects the note alone (it used to add or remove it;
  Ctrl+Shift+click does that), Ctrl+drag from a note draws a selection box, and a Shift box takes its notes out of the
  selection when the first note it meets was selected (it only added). The hints say Shift adds or takes out.
- Hosted plugins are told where playback really is. With nothing in the Playlist, Song mode plays on, but plugins were
  told it looped one bar, so a synced arpeggiator or step sequencer restarted at every bar line. With the loop switch off
  and a loop range kept, they were told the transport loops that range, and the block at the song's end said a position
  past it. They now get what plays, also while a recording or a bounce plays on past the song's end and in the
  Clip-launch layout. Exports are unchanged.
- With nothing in the Playlist, Song mode no longer cuts every sound at each bar line. The empty song looped one bar, and
  each jump back ended every voice, including a key held on the keyboard and a launched Clip-launch clip. Now nothing
  wraps until something is arranged. The Pattern and Simple layouts still show FL Studio's one looping bar, and the
  Clip-launch layout's position runs on, as in Ableton Live's empty Arrangement.
- Simple layout: a double click on a clip opens that clip's notes in the dock's Editor, also while another track is
  selected. A clip whose notes belong to another instrument than its track's opened the Piano roll in a window of its own
  on the other track's instrument, which looked empty, and the Editor tab then showed the track's instrument over it (empty
  again). Now the Editor opens on the clip, with the instrument that plays its notes, and scrolls to them. The Clip-launch
  layout's Clip page does the same with the clip's track. The Pattern layout keeps FL Studio's rule. Reported on Discord by
  sidthenugget.
- The bug report form's "What happened?" list starts with "Something in the interface is wrong" and says to pick the
  closest entry, so a crash isn't chosen by accident.
- **Pitch changes reach what is already playing** (#375): turning a channel's PITCH (or automating it) now moves a
  sounding audio clip at once, as in FL Studio (it plays faster or slower, like a varispeed), and a note that started
  right after its channel was set up follows the knob too; before, the change waited for a seek or a stop.
- A stretched pattern clip repeats right after its notes again. A clip drawn on a track whose clips own their notes (and in
  Track-only mode) took the length of the last clip resized there as its pattern's length, and the Simple layout's new
  instrument clip was 4 bars, so 2 bars of notes in a stretched clip repeated only after 4 or 8 bars, with silence in
  between. That length now only holds while the clip is empty: once it has notes, the pattern is as long as they are,
  rounded up to whole bars (FL Studio's pattern length), and the clip repeats from there (bar 3 for 2 bars of notes). A
  length you pick in the Channel rack or the pattern menu stays. An `.flp` export also keeps a stretched or shortened
  pattern clip's length (FL Studio read such a clip as its pattern's length). Reported on Discord by sidthenugget.
- FL projects with an insert's effects switched off played those effects.
- Text that doesn't fit is cut with "…" instead of being squeezed (#379). Buttons, drop-downs, labels, menus, tabs and
  names narrowed their letters before cutting them, so the Playlist's snap box read "Line (follows zoom)" squashed; now
  the letters keep their shape and the text ends in "…" ("Line (follows zo…"); a cut button or label shows the whole
  text in its tooltip, as before. The time display's caption and the plugin windows' captions get smaller instead, as
  the digits already did.
- The Piano roll's Chord helper now reads the key from the selected chord and the chords before it, with the Piano
  roll's scale, a key marker or the project key as a strong hint. C, F, then Dm7 now reads as C major with Dm7 as ii7,
  not D Dorian with Dm7 as i (#369). The related keys and borrowed chords follow that key. The Key menu's "The selected
  chord's root" brings back the old reading.
- Newtone ("Pitch-correct sample"): the Center, Variation and Transition knobs now move when you turn them and keep
  their value. They did their job but stayed where they were, and the next turn started from the old value (#372). An
  edit made while the preview plays now carries on from where the preview is instead of starting it over, and the
  preview no longer repaints the whole note view 30 times a second (a 3-minute sample's view took ~96 ms to draw; now ~25 ms,
  and only the playhead is redrawn while it plays).
- Channel settings › Reload now reads a sample file that changed on disk again (it kept playing the old sound); its
  waveform is drawn again too. Every channel that plays the file gets the new sound.
- FL Studio's older Sytrus and Ogun presets load (#288): 378 of the 412 Sytrus presets saved by Sytrus' versions 5-16 and 64 of
  Ogun's 76 older ones now open and sound as in FL Studio (Sytrus reads 950 of its 984 factory presets, was 572; Ogun 217 of
  229, was 153). The rest still say "This preset could not be read" until their engines match FL Studio on them.
- Fruity Slicer: a slide note bends the slice by the interval it slides, as in FL Studio. It went by the distance from C5,
  so E5 to G5 slid 7 semitones instead of 3 (#353).
- 3x Osc, DX10, BeepMap and Granulizer could skip a step of their envelopes when a block started right after one of FL's
  ticks. With blocks cut on FL's ticks a released note could sound forever (the "Sin Synth" of Right Night feeling).
- macOS on Apple Silicon and Linux on arm64: FL Slayer plays as it does on Windows and Linux x86. It ran without the
  engine's truncating rounding there, so it played louder and some settings grew until they broke off. Fruity Granulizer
  now renders exactly as it does on Windows (it was slightly off there), and Gross Beat and Fruity Love Philter follow FL's
  rounding there too.
- A channel whose instrument puts out invalid values (NaN / infinity) is muted for that moment and its notes cut, so
  they never reach the mixer or the master, also on a mixer track without effects.
- Renaming a Mixer slot could crash if the Mixer was rebuilt right after.
- A rare crash when LYNX looked for JSFX effects while another JSFX script was being loaded (seen once while exporting).
- Linux: closing the editor of a plugin with a web-view interface (Xfer Shrub and other JUCE 8 web-view plugins) no longer
  hangs LYNX at full CPU (#359). Programs a plugin starts now get a clean start: no blocked or ignored signals left over
  from LYNX or the JACK driver, and none of LYNX's open files (the pipes of a plugin's own process included); a plugin's
  forked helper can no longer end LYNX with it.
- Linux: files dragged from a file manager (GTK, Qt, or through Xwayland) now drop into a third-party plugin's editor
  (VST3, LV2, CLAP) instead of being refused (#334).
- Linux: dragging files from a Qt file manager onto the Playlist now shows the clip outline while dragging. LYNX asked for
  the file list with the wrong timestamp, which Qt programs refuse (#332; it may also help #333).
- Linux: during a drag from a Wayland file manager (through Xwayland, as on COSMIC), the drop outline follows the pointer
  again instead of getting stuck (#347).
- Linux: a file dropped into LYNX from another application now tells that application the drop was accepted (copied), so file
  managers no longer report it as refused.
- Linux: a new channel or plugin window no longer shows ~30 ms of whatever was on screen under it before its first paint;
  it opens in LYNX's background colour (#337).
- Linux: a sideways two-finger swipe over Slicex's waveform scrolls it instead of zooming out (#290).
- With Options › UI scale above 100 %, the quick tips are centred on their control again instead of drawn to its left (#331).
- The mouse wheel over the Playlist's, Piano roll's and pattern blocks' scroll bars scrolls as far as over the view itself
  (#336).
- Simple layout: Shift+wheel on the last track no longer swaps it with the empty drop row under the tracks (#342).
- Manage shortcuts: the "Assign anyway" and "Cancel" buttons of a shortcut clash were only a few pixels tall (#350).

**Performance**
- **Less CPU while stopped.** LYNX SHARE's own effects, and the devices inside Patcher racks and Live's racks, now rest once
  the song is stopped and their sound and tail have died away (below -96 dBFS), and wake in the very block a note, a MIDI message
  or audio arrives. Hosted plugins keep running (their LFOs, sync and analysers need it), as does any effect whose window is
  open; playing and exporting are unchanged to the bit. Stopped, on our PC: *Exoplanet* 12.9 % -> **4.6-6.2 %** of one core
  (FL Studio 2026: 79-86 % in the same window), *Patience* on Live's device 28-30 % -> **12.8-17.8 %** (Live 12: 44 %).
- **Less memory with many instances of one VST3 plugin.** Each hosted VST3 parameter cost about 1 KB on LYNX SHARE's side;
  Surge XT has 2,600 of them, so every instance took ~3 MB more than in FL Studio. Now 8 x Surge XT uses **353 MB** (was 376;
  FL Studio 360) and 32 x Surge XT **961 MB** (was 1,045; FL Studio 963).
- **Ctrl+S no longer freezes the window while the project is written.** Save, Save as and Save new version write on
  a background thread; a quit, New or Open waits for a save still being written. Live's demo Patience: 0.6-1.4 s of a
  frozen window before, a few milliseconds now.
- **Undo uses far less memory on big projects**: the history steps share what an edit left alone (notes, the Playlist,
  Patcher graphs, and also the channels, the mixer, effect slots, automation and plugin states). Live's demo Patience used
  about 7 MB a step, now 0.8 MB; after 100 edits FL Studio's Thief demo holds 8 MB of history instead of 60 MB, Exoplanet
  17 MB instead of 150 MB, and an edit takes 1-2 ms less.
- The Piano roll with 10,000 notes scrolls and zooms 15-20 % smoother, and the clip-launch grid redraws at the display's rate
  while clips play (about 99 instead of 48 frames a second).
- The Playlist's and the Channel rack's playhead redraw costs less than in 0.1.32 again.

**Measured** (one PC: Windows 11, Ryzen 5 3600, a 144 Hz display; FL Studio 2026 (26.1.7) and LYNX on FL Studio ASIO,
44.1 kHz, 256 samples; Ableton Live 12.4 on its own MME / DirectX device; the release candidate with the release's code
generation; CPU in % of one core, memory = private working set; medians of 2-7 runs; full table in the GitHub notes)
- FL's demo **Thief**: LYNX 28.7 % playing (FL Studio 99.7 %), 4.2 % stopped (18.0 %), 561 MB (908 MB), opens in 4.5 s
  (8.2 s). FL's demo **Exoplanet**: 35.9 % playing, 5.0 % stopped, 377 MB (FL Studio 914 MB). Live's demo **Patience** on
  Live's device: 64.6 % playing (Live 117.2 %), 14.4 % stopped (47.1 %), 419 MB (1,782 MB).
- An empty start shows the window in 0.9 s (FL Studio 1.5 s) with 143 MB (313 MB). Eight Surge XT instances: 31.0 %
  playing (FL Studio 75.2 %), 8.0 % stopped (51.3 %), 358 MB (360 MB).
- Against the released 0.1.32, run alternately in the same windows: *Exoplanet* stopped 5.0 % (was 12.7 %), *Patience*
  stopped 14.4 % (was 29.5 %), 8 x Surge XT 358 MB (was 380); the rest is the same within the runs' spread.

## 0.1.32 alpha

The quality release: no new big features, but the fixes, checks and details promised for 0.1.32, the issues reported
on GitHub and Discord, and the work of three contributors.

**Please read before you update**
- **Online sessions: everyone in a session should update to 0.1.32.** A 0.1.31.x guest keeps its own tempo and project
  settings instead of the host's; the host is now told when a guest's LYNX SHARE is too old to follow.
- **Export again every `.flp` file made with 0.1.31, 0.1.31.1 or 0.1.31.2.** Those versions wrote the song-start values
  of plugin parameters on the wrong range, so FL Studio could play such a file as full-scale DC from the first sample (it
  did with LYNX's export of FL's demo *Thief*). Turn the volume down before you open one in FL Studio, then export the
  project again with 0.1.32.
- **CLAP plugins now get the song's transport**, so tempo-synced CLAP plugins (delays, LFOs, arpeggiators) follow the
  song's tempo and position (before, they never got it). A project that uses one can sound different from 0.1.31: it
  now plays in time.

**Safety fixes**
- **Saving on a full disk no longer destroys the project** (since 0.1.30). Projects, exports, settings and the files LYNX
  saves for you go through one checked writer: if anything fails, the old file stays as it was and LYNX says why.
- **`.flp` exports no longer play as DC in FL Studio** (since 0.1.31; see above).
- **Export to Ableton Live no longer crashes Live** when the project has a sampled drum kit (Live 12.4 crashed on a drum
  pad's Simpler).
- **PipeWire (Linux): channels in the right order.** A device whose ports were announced out of order could swap left and
  right, or mix up a multi-channel interface's inputs; LYNX now uses the device's port order (0.1.31.x and earlier).
- **Undo while dragging no longer crashes LYNX**, and after a crash LYNX saves your work and can open the backup
  without third-party plugins.

**Measured** (one PC: Windows 11, Ryzen 5 3600; FL Studio 2026 on FL Studio ASIO, 44.1 kHz, 256 samples; Ableton Live 12.4
on its own MME / DirectX device; CPU in % of one core, memory = private working set; medians of 2-6 runs; full table in the
GitHub notes)
- FL's demo **Thief**: LYNX 33.9 % playing (FL Studio 82.8 %), 3.8 % stopped (18.1 %), 562 MB (899 MB), opens in 4.7 s
  (6.8 s). FL's demo **Exoplanet**: 46.8 % (80.7 %), 382 MB (906 MB). Live's demo **Patience** on Live's device: 69.0 %
  (Live 125.6 %), 436 MB (1,762 MB), opens in 3.2 s (about 15 s).
- An empty start shows the window in 0.9 s (FL Studio 1.5 s) with 144 MB (308 MB); after a profile's first start, the first
  15 s use about 5 % of one core. Eight Surge XT instances: 34 % (FL Studio 77 %), but 382 MB against FL Studio's
  355 MB: with many hosted plugins LYNX is not lighter on memory yet.
- Against 0.1.31 the playing CPU of the same projects is unchanged within the runs' spread; Patience uses 115 MB less.

**From contributors**
- Eight commits by @DERALKERAL (PRs #261, #262, #263, #264, #266, #267 and #268): the Empty template is FL Studio's
  one-Sampler project; a new project's name is filled in for you and never clashes, and a folder name ending in a space is kept; MIDI files
  dropped on a Channel rack channel, with a drop indicator; the Playlist shades every 4 bars, as FL's grid; a switched-off
  track (its LED dark) goes dark, and with a track selected the other tracks step back (*Dim unselected tracks*, off by
  default for now); the Piano roll's scale box opens its menu again after the first click.
- Continuous scrolling, as in FL Studio (right-click the Playlist's Follow button): the view scrolls smoothly with the
  playhead held at a third of the view, instead of jumping a page at the edge. Off by default. PR #308 by @FKHR26.
- A Mixer insert can hold up to 25 effect slots, as in FL Studio 2026.2: the slot list keeps its ten rows and scrolls, a
  "+" tab under it adds a slot, and Options › General settings sets how many slots new mixer tracks get. PR #260 by
  @codewithamoako.
- The Mixer's *Reset selected track(s) to default* also removes the track's plugins and resets its name and color, after FL's
  warning; the routing stays. PR #284 by @codewithamoako.

**Added**
- 3x Osc, DX10, Granulizer and BeepMap have FL Studio's **Plugin options** tab (Panning, Volume, Mod X, Mod Y, Pitch: the
  envelopes, the LFO and the filter's Mod X / Mod Y), on the plugin's own settings (#311).
- *Link to controller...* lists the project's automation clips, as FL Studio's *Internal controller › Automation clips*: with
  *Remove conflicts* on, the clip drives that control alone; off, the control joins the clip's targets (#310).
- *Transpose...* (Patterns, picker and Channel rack menus, FL's small "Semitones" box) and *Make unique as sample* with progress
  and Cancel; DAWproject export runs in the background with a progress window.
- Easier options: every Settings page has **Reset this page** (with Undo); the **?** command palette finds every Settings
  option and every window's own menu items, and opens Settings with the option outlined; every switch and box in Settings
  says what it does when you point at it; *Settings › LYNX extras* is grouped by area, keeps **FL-exact** and
  **Recommended** at the top and shows a small picture of what each visual extra adds.
- **How to use this...** at the end of each window's menu (and *Help › How to use...*): a short guide with a link to its
  Learn tutorial. A one-time tip the first time the Mixer, the Piano roll, the Tracker, the Device view or an automation
  lane shows (*Settings › General › Show tips and hints* turns them off).
- Notices: a plugin that can't open, a saved copy, a full insert or a failed backup now show a small card at the lower
  right (with a button such as *Plugin manager...* or *Show in folder*) instead of a box to click away.
- Soft look (*Options › Theme › Appearance*): flat steps and buttons, muted colors and slimmer plates, close to 0.1.29's look.
- *Playlist › Edit › Cut clips at the song position* (#285) and *File › Open the project's folder* (#286).
- Hosted effect windows show FL Studio's **ON** and **MIX LEVEL** at the right end of their strip (#321); the power LED of
  LYNX's own effect windows mutes the effect, Ctrl+click solos it (#317).
- *Help* has links to the Tutorials, the Manual (wiki), the FAQ and What's new.
- Routing hints (a LYNX extra, on): an unassigned Playlist track's header says where its clips are heard.
- Clip-launch layout: Live's track keys in the clip grid (Ctrl+D / Del on a selected track title, Ctrl+Shift+T, Ctrl+Alt+T)
  and Live's track header menu; the Simple layout's *Finish* can save M4A where the system encodes AAC.
- New LYNX extras, off by default: *Zoom around the song position* for the Playlist and the Piano roll (#276), and a
  sound and a window when an export finishes (#280). Key actions *Create volume / pan automation for the selected channel*,
  with no key by default, as FL Studio has none (#275).
- Track-only mode and the Simple layout: the Piano roll shows the other tracks' notes as ghosts; a click on a Simple track's
  instrument icon opens the instrument (Discord).

**Changed**
- Every key on the F1 shortcut sheet is now in Manage shortcuts and can be changed there, including the Piano roll's transpose
  and octave keys and the Piano roll / Playlist editing keys (select all, copy, cut, paste, ...); menus show the keys you set (#327).
- Smaller plugin downloads: the Windows plugin zip is about 190 MB (6.5 MB less), the .7z 6 % and the Linux archive 10 %
  smaller. The plugins themselves are unchanged.
- A sample dropped on an audio clip in the Playlist replaces that clip's sound, as in FL Studio 2026: its audio clip channel
  loads the new file, so every clip of that channel plays it, on the same mixer track and effects (#325).
- Easier to read: text on the red accent sits on a slightly deeper red (4.5:1 contrast), links use the theme's link color, and
  English uses US spelling and one menu separator (›) throughout. At the toolbar's narrowest width the pattern box shows the
  pattern's name and Pattern options moves to the overflow menu.
- A double click on a sample in the Browser previews it, as in FL Studio 2026 (it added a channel); adding it is the new LYNX
  extra *Double-click a sample in the Browser to add it to a new channel*, off by default. The Clip-launch layout always adds (#323).
- Lighter when idle: the output display's oscilloscope and spectrum stop drawing once silence has settled their picture, and FL
  Studio's plugin database is kept between starts (only changed files are read again): a later empty start uses about a
  quarter of the CPU it did.
- The Simple layout: a sound dragged onto the timeline becomes a track there, as in BandLab.
- Pattern layout: a channel added to the Channel rack plays into the Master, as in FL Studio 2026 (*Ctrl+L* routes it to a
  free insert).
- **Faster with FL Studio's data and big projects:** F8, the Add menu, layout switches and opening a project no longer walk
  FL Studio's plugin database folders to know which FL engines LYNX has (F8 took 30.8 s with FL's data on a slow drive, now
  19 ms; a layout switch 15-39 s, now under 0.5 s); an edit while a 1,728-bar song plays no longer pauses for 1.6 s (65 ms):
  the tempo map reads only the tempo clips.
- As FL Studio 2026: the Channel rack's Ctrl+L (Route to free mixer track) treats a named insert as taken and keeps a
  channel that is alone on its insert there; with a group filter on, the rack's selection keeps only the channels it shows; the
  Mixer slot menu's Browse presets, Save preset as..., Browse parameters and Help work where FL Studio's do.
- The Clip-launch and Simple layouts open a clip's menu on right-click, as Live and BandLab (the Pattern layout keeps FL
  Studio's right-click delete). The Mixer's slot menu asks before Delete..., and Ctrl+Shift+S in the Mixer saves the selected
  insert's state, as FL Studio 2026.
- Pattern layout: **Ctrl+N** is FL Studio's *Save new version* (Ctrl+Alt+S still works) and *File › New* has no key, as in FL;
  the Clip-launch and Simple layouts keep Ctrl+N for a new project, and a key you set yourself stays as you set it.
- Dragging the tempo hides the pointer and is not stopped by the screen's edge, as in FL Studio (#283).
- The Playlist and the Piano roll zoom in as far as FL Studio 2026 (8 px a tick), and at the deepest zoom an audio clip shows
  its samples (#277); the Channel rack shows one bar of the pattern's time signature (3/4: 12 steps) and shades every beat,
  as FL Studio (#279).
- *Settings › LYNX extras* also lists the track colors taken from the accent (#238), the Recent list and the one row per plugin
  in the plugin lists, and the Browser's MIDI preview and Tab completion (all on, as they were).
- Clearer names: Interface size, Menu spacing, Darken image, Waveform colors, Always on top (plugin windows), *Let other apps
  on this PC control LYNX (Remote API)*, *Line up recordings with the audio latency* (FL's Latency compensation).
- Opening a plugin or instrument window on Linux takes about half the work, and long paints of the Playlist (audio clips whose
  sample was not loaded) are gone.
- LYNX extras that only change the look are now on by default (the Chord lane's chord in the Piano roll, effects on
  linked track headers, the project name in the Simple layout, Live's scale control in the Clip-launch layout, darkened
  switched-off Playlist tracks); extras you switched yourself keep your choice, and *Settings › LYNX extras* has **FL-exact** and **Recommended** buttons.
- The Mixer's peak values and correlation bars (*Mixer › View*) are off by default: with them on, every fader and meter is
  19 px shorter than FL Studio's. *Dim unselected tracks* (*Playlist › View*) is off by default too, until it draws for
  less. If you switched them on yourself, they stay on.
- Two more LYNX extras are on by default: an audio clip's gain handle stays in view while the clip's middle is scrolled
  away (FL Studio then shows none; a press beside it still moves the clip), and a new project made in the Clip-launch
  layout gets a mixer track for every track, as a new Live set. *Settings › LYNX extras* now says which extras are on by
  default and names the two that change the sound; the first start's card for FL Studio users points to the page.
- The zoom keys work as in FL Studio 2026 in the Pattern layout: PgUp / PgDn zoom around the mouse pointer and Shift+5
  pressed again leaves the view as it is. LYNX's own way (around the playhead or the selection, Shift+5 again goes back)
  is the LYNX extra *Zoom keys: LYNX's anchor, and Shift+5 again goes back*, always on in the Clip-launch and Simple layouts.
- Export to FL Studio keeps FL Studio's trial-save mark: a project that came from a trial save (also after a .lynx save,
  imported tracks or a paste) goes back as one, so FL Studio's trial treats it as its own save; other projects are unchanged.

**Fixed**
- Windows: with a docked Piano roll or Playlist focused, Shift / Ctrl + Up / Down transpose the notes again, and Ctrl+T adds a
  marker as in FL Studio instead of toggling the typing keyboard (#327).
- **Saving on a full disk no longer destroys the project.** Since 0.1.30 a save (and Save as, autosave, every export and
  settings file) could replace the project with a cut file when the disk filled up, and only said so afterwards. Every file
  LYNX writes for you now goes through one checked writer (projects, exports, settings, and the samples, takes and state
  files it saves: Slicer, Newtone, ADR, Auto Sampler, stems, recordings, Gross Beat's .fnv): if anything fails, the old file
  is left as it was and LYNX says why ("Not saved: the disk is full. Your project file was not changed.").
- **Undo while dragging no longer crashes LYNX** ("double free or corruption", 0.1.31.2 too): undo, redo and history jumps
  wait until a held drag is released (in FL Studio the drag wins as well).
- Missing files lists an .flp's SoundFont, a Video Player video, 3x Osc / Granulizer user samples and a saved project's videos,
  and Locate / Search reload them.
- Undo: dropping several files is one step, as is Alt+Del of rack channels with their automation; channel move / clone /
  delete get their own names. The rack's Fill / Rotate / Euclidean follow 3/4 and 7/8 patterns. On Linux, Shift+digit shortcuts
  (the zooms, Shift+/) work. FL Studio's keys: Ctrl+C with nothing selected keeps the clipboard in the Playlist, Ctrl+X with
  nothing selected cuts the channel's notes in the Piano roll.
- A Mixer route that would make a loop says why instead of doing nothing; Type in value... in an automation clip's LFO mode
  edits the LFO's amplitude; a sample-rate change during a recording ends it and keeps the take (the rest was written at the
  wrong speed); Esc ends Link to MIDI controller; an online session that is over says so. File dialogs on Windows and macOS are
  always the system's own.
- Linux: Ctrl+Z and the other Ctrl+letter keys in the audio editor (and in Newtone and the polyphonic editor) reach the editor
  (Ctrl+Z undid the project). A sidechain link now counts when LYNX refuses a Mixer route that would make a loop. Missing files
  lists a plugin that is not installed once. A Settings number box keeps its value on text with no number ("abc" in Tempo set
  10 BPM).
- **Export to Ableton Live no longer crashes Live** when the project has a sampled drum kit (Live 12.4 crashed on a drum pad's
  Simpler). Live no longer drops clips that LYNX wrote out of order; muted takes and muted automation lanes stay muted, and
  returns used only for sends stay returns.
- DAWproject export writes a sample other apps can't read as lossless FLAC only when its audio is exactly 16- or 24-bit;
  copying samples for an export is faster and checked as it goes.
- A looped time selection that runs past the song's end no longer plays the clips at the end again (#324).
- *File › Export › DAWproject* and *Save a copy as FL Studio Mobile project* did nothing in 0.1.31.x (the file window was
  closed before it opened); they open their file window again (Discord).
- On macOS the F1 shortcut sheet names ⌘ / ⌥ instead of Ctrl / Alt (#327).
- u-he plugins (Zebra, Podolski, Tyrell…) no longer crash LYNX on Linux when they are removed some seconds after their editor
  was closed (#329, and possibly #255; reproduced with the free u-he VST3s on 0.1.30 and 0.1.31.2, gone in
  0.1.32).
- The plugin window's pin (*Always on top*) no longer leaves a plugin's editor blank on Linux (#319); the empty Playlist's
  "Your song is built here" card no longer ghosts while you zoom or resize (#313); with every window closed, the workspace's
  card lists the window keys (F5, F6, F7, F9, Alt+F8) readably on any background (#305).
- Hints and tooltips no longer write "Alt++click" or "Ctrl++click"; the Clip-launch layout's Both / Grid / Song buttons and
  its arrangement box are no longer cut off in Portuguese, Spanish, Italian and Indonesian, or at 125 %.
- **After a crash, LYNX saves your work and opens it safely.** Every abort that is not a broken heap now writes an emergency
  save (on Windows an assert or std::terminate ended LYNX with nothing written); the recovery box can open the backup without
  third-party plugins (the default when a plugin's window was open); a half-written save is never the backup offered; with
  several LYNX windows, each one's crash is found at the next start.
- An audio driver that never answers (some ASIO drivers) no longer freezes LYNX: the open gives up after 10 s, LYNX uses the
  default device and says which driver did not answer (Try again / Choose another...); a device whose open hung or crashed the
  last start is skipped at the next one. An audio device lost while recording stops the recording, keeps the take and reopens
  when the device is back.
- A Harmless or Harmor channel's freeze plays as the channel did (it rendered without the channel's volume and pan, which
  these two use inside their voices); a cancelled freeze no longer stops LYNX ten seconds later; closing some plugins' windows
  (Cakewalk's SI instruments) no longer crashes LYNX.
- Export for other apps no longer deletes the exported folder after a zip that could not be written completely; Auto Sampler
  takes and extracted stems no longer append to an older file of the same name.
- Export to FL Studio: a one-step note on a LYNX Sampler whose ADSR is on keeps its length (FL played it to the end of the
  sample) (#309).
- Export to FL Studio: plugin values at the song's start are written on the plugin's own range (FL rendered LYNX's export of
  Thief as full-scale DC). DAWproject: every sample gets its real format (FL's Ogg-in-WAV and .wv are written as
  WAV), clip gain and pitch are kept. MIDI files carry the tempo map, time signatures and the name; File › Open takes the
  meter. FL Studio Mobile export lists tempo and signature changes and markers, and leaves out clips of muted tracks.
- Hosted plugins: a plugin window resizing itself in a loop no longer freezes LYNX; CLAP plugins get a buffer per audio port
  (FabFilter's CLAP effects crashed), a Sidechain input and the transport, so tempo-synced CLAP plugins follow the song's
  tempo (Discord); a plugin installed in several formats loads VST3,
  then CLAP, then VST2.
- The undo history is capped at 1 GB as well as its step count (a big project's 100 steps reached ~1 GB); the splash goes at
  the logo drop on Linux and macOS.
- Track-only mode and the Simple layout: a clip moved or copied onto another instrument's track plays that instrument (Discord).
- Undo and redo keep the project's working time; Export to FL Studio's report names each mixer slot it left out; audio clips of
  GarageBand and BandLab imports keep their exact start after a save.
- Crashes and races found by crash reports, sanitizers and a UI stress test on Windows: Helix sample voices, quitting with a
  box open, the Project picker, the worker pool and render-ahead, Parametric EQ / Maximus / limiter latency reads, a lost X
  display, DrumGizmo's LV2 editor and u-he VST3 plugins on Linux.
- Online Sessions: the host's tempo and project settings reach every guest again, and VCAs, main volume, modulators, the clip
  grid, grooves, mix snapshots and the Master look stay as each copy set them (a hint says they aren't shared yet); the host is
  told when a guest's LYNX is too old to follow. PipeWire channels are used in the device's port order (left and right could be
  swapped). Remote Control's project.edit works on new projects again.
- Community reports: Alt+R renders as FL does (a WAV in Audio\Recorded, on the first free track); FL's marker menu on a
  marker's right-click; Alt+C and the other Alt shortcuts as in FL; clone names (#2, #3...); a whole selection of Playlist tracks
  takes the header menu; slide notes of no length from an .flp (#272); markers that skip in a row; Settings search keeps the
  keyboard (#247); value bubbles close (#299); cut hints and shortened names show whole (#296, #301, #303); no folders made from
  Windows paths on Linux.

## 0.1.31.2 alpha — fixes

A second hotfix for 0.1.31.

- Fixed: the start page's "Start a new project" list could read a template name past the end of its list while it was
  scrolled, at display scales that are not a whole number. It is the likely cause of a crash reported on Windows, which
  could not be reproduced here (Discord).
- Fixed: with a plugin window's keyboard button on "LYNX first" ("Allow the plugin to handle keystrokes before the host
  does" unticked), the typing keyboard never took its keys before a docked VST3 plugin. It does now, docked and detached
  (Discord: the typing keyboard silent over a docked plugin).
- Fixed: with "Stretched pattern clips loop their pattern" on, a clip drawn on an instrument track looped its first bar
  for ever: notes drawn, pasted, moved or stretched past a pattern's set length are now heard, as the length grows to
  whole bars that hold them, like a step past it already did; a clip saved that way is mended by the next edit in it
  (Discord).
- Fixed: Playlist › "Move automation clips into their tracks' lanes" put wrong values on the controls of big FL
  projects; each lane now plays exactly what its clips played (FL's clip range and mapped controls, the value held
  between clips, muted and overlapping clips) and stays within the engine's automation slots (Discord).
- Fixed: "Manage shortcuts" and the other search windows opened without the caret in their search box on desktops that
  activate a new window late (Linux, Wayland) (#244). They should now open with it; tested by simulation only.
- New: Options › *Typing keyboard settings* (and the same in the View menu): the typing keyboard button's right-click
  menu (Root note, Octave, Layout), also for windows of 1280-1440 px whose toolbar has no room for that button (#270).
- Fixed: Export to FL Studio wrote back the project data folder of an .flp made on another computer; FL 2026 stopped
  such a project at "Invalid project data folder". A data folder that isn't on this computer is left out.
- Fixed: an FL preset of a stock synth (Sytrus, Harmor, GMS, Toxic Biohazard, Morphine...) clicked in the Browser opened
  LYNX's own synth with an approximation of the sound; it opens that synth itself with the preset loaded and named after
  it, and Send to selected channel puts it into the selected channel's synth. The channel window's preset menus of Toxic
  Biohazard, GMS and Morphine list FL's presets (#288).
- Fixed 12 crashes and memory errors found by sanitizer and UI stress testing, plus reported crashes (Browser, Device
  View, Settings search, Tracker, Piano roll drag, Linux VST3, Simple drum machine…).
- Changed: the LYNX extra "MIDI files dropped on the Playlist become pattern clips" is on by default (FL ignores a .mid
  dropped on its Playlist, so no FL gesture changes; Settings › LYNX extras turns it off) (#287).

## 0.1.31.1 alpha — fixes

A hotfix for 0.1.31.

- Fixed: automation of FL Studio projects on the controls. An FL automation clip linked to several controls, or to one
  through a mapping formula (imported this way since 0.1.31), now moves every control it drives, by its formula, in the
  Mixer (faders, send knobs), the plugin windows and the Device view; before, only the first control showed it, and
  with the clip's raw value (#253, Discord).
- Fixed: a control you move by hand while the song plays shows the value you gave it for as long as it stays off its
  automation (until the next Play in the Pattern layout, until *Re-Enable Automation* in the Clip-launch layout), as you
  hear it; before, it was drawn back on its automation while the sound kept your value.
- Fixed: Device view cards follow automation while the song plays, as the plugin's own window and the Mixer do (Discord).
- Fixed: in the Clip-launch layout, choosing a track in the Arrangement (its header, a clip or a spot of its lane)
  shows that track's devices in the Device view, as in Live (Discord).
- Fixed: docked plugin and channel windows opened a little further away each time, until after a few clicks they opened
  outside the main window and seemed not to open at all (Discord).
- Fixed: Export audio with a folder in the file name (`/BOUNCE/$project...`) writes there without asking for the file
  again; a new *Folder...* button picks the export folder, and a second export no longer goes into `BOUNCE/BOUNCE` (#215).
- Fixed: in Track-only mode and in the Simple layout, a double-click on a clip of an instrument track opens that
  instrument's notes even when the clip is empty (it opened the Channel rack); the Simple layout's editor follows the
  clip you open, and a hint on an empty instrument track says how to draw a MIDI clip (Discord).
- Fixed: Automatic colors and icons let you add only one rule (#239).
- Fixed: right-clicking the hint bar crashed LYNX (#269).
- Fixed: markers couldn't be deleted (#281).
- Fixed: two LYNX entries in the Linux app menu (#278).
- Fixed: a Patcher used as an instrument came back in FL as an empty synth.
- Changed: plugins FL saved as a trial keep FL's trial mark on export (#282).
- Fixed: 0.1.31 used ~7 MB more memory and more CPU right after start-up.

## 0.1.31 alpha

**Performance**
- Measured again on one Windows PC in a quiet-machine run: while FL's *Thief* demo plays, LYNX SHARE uses 34.4 % of one
  CPU core (0.1.30 in the same session: 32.0 %) and *Exoplanet* 44.2 % (0.1.30: 46.7 %); *Thief* takes 564 MB of memory
  (FL Studio 2026: 905 MB) and opens in 4.3 s (FL Studio: 7.1 s). FL Studio's own CPU load varied between sessions on
  this PC, so it isn't compared.
- Known, being investigated for 0.1.32: on Windows *Thief* takes 24 MB more memory than in 0.1.30 (540 → 564 MB), and an
  empty project idles at 7.2 % of a core instead of 5.3 %.
- *Safe overloads* lets go as soon as the transport stops, the CPU meter shows the live part and the part rendered ahead,
  the plugin performance monitor lists each plugin's longest block and spikes, Windows PCs with four logical CPUs or fewer
  no longer start graphics-driver threads for drawing, Atrium's dense tank only takes memory where it runs (Live's
  *Patience* set), and on Linux a hosted plugin's memory is faulted in while it loads, off the audio thread.

**New**
- Linux arm64 builds (AppImage and tar.gz), for a Raspberry Pi 4 / 5 with a 64-bit OS and other arm64 machines.
- First start: a welcome card asks where you are coming from and sets up the matching layout; later starts open on a
  start page with recent projects and templates (#252).
- *Search actions...* (`?` or Ctrl+Shift+Y) finds and runs any command, menu item, LYNX extra, Settings page or recent
  project (#228); Settings has its own find bar (Ctrl+F, #247).
- *File › Open in new window*: a second project beside the first, with copy and paste between the windows (#232).
- The built-in **Tracker** (Shift+F7, *Edit in tracker* in a channel's menu) and tracker module import.
- **LYNX Model**, a physical-model instrument: marimba, vibraphone, xylophone, glockenspiel, tubular bells and kalimba.
- Playlist: a **Sections lane** for whole song parts, a **Chord lane** with **Smart Tempo**, **Track versions**, *Clips own
  their notes* on instrument tracks, hide and deactivate tracks, the song position to an audio clip's next transient,
  FL's automation clip rows in the Channel rack (steps and notes trigger them, MIN / MAX knobs), FL's fade previews (#230), FL's delete fade (#250).
- Automation: write modes Touch, Latch and Write, *Capture automation*, and modulators (LFO, envelope follower, ADSR,
  steps, random, macro, keytrack, velocity) for any knob, also on third-party plugins.
- Piano roll: key regions, a *Scale degree chord* stamp and pinned relationships in the Chord helper (discussion #105),
  stacked controller lanes, slide notes that move velocity, pan and Mod X / Y as in FL (#236).
- Clip-launch layout: Live's rack devices inline in the Device View with a Macro Map mode, Live's Solo / Cue, and range
  edits on chosen tracks.
- Simple layout: *Duck under*, Reverb and Echo sends, sections, and time signature changes.
- ARA plugins on a mixer insert, and the tempo map and time signatures sent to ARA plugins (#243).
- **JSFX**: REAPER's effect and instrument scripts in slots and as instruments, with 31 free scripts (#241).
- *Zipped loop package*, *Project data files* and *Collect all and save* (#251); *Import › Tracks from another
  project...*.
- Online Sessions: the host can remove a guest. `LYNX_OFFLINE=1` / `--offline` turns off every connection of LYNX's own
  (#233).
- The plugin pack has 39 plugins, LYNX Model, LYNX Fourfold, LYNX Wavecoil and LYNX Duoloom among them, and comes as
  LV2 on Linux too; the Windows pack also comes as a `.7z` of about 20 MB (the `.zip` is about 195 MB, same files).
- A details pass (the last open rows of FL Studio, Live and BandLab behaviours) and a second design review.

**Formats**
- Opens `.flp` (also FL's zipped loop packages), `.als`, `.flm` (partial), `.dawproject`, GarageBand `.band` (partial),
  BandLab `.blx` (partial), **tracker modules `.mod`, `.xm`, `.s3m`, `.it`** (partial) and MIDI; exports `.flp` (also as a
  zipped loop package), `.als`, `.dawproject`, **`.flm`** (*Save a copy as FL Studio Mobile project*) and MIDI.
- FL imports: automation clips linked to several controls drive all of them, send-level automation (#253), FL 11 and
  older step grids and parameter numbers, Patcher's Control Surface and X-Y-Z links.

**Plugin parity**
- Eight more Kilohearts laws on Effector (Comb Filter, Chorus, Trance Gate, Phaser, Distortion, Bitcrush, Frequency
  Shifter, Ensemble): Kilohearts Essentials 5.88 → 6.85 over 1,648 test files, and the Nonlinear Filter 4.62 → 9.43.
- FL's slide law on every generator, Sytrus slide velocity and main-page automation, Ogun / Autogun link velocity,
  SimSynth velocity, Harmor automation: FL's *Overcome* demo is within 3 dB of FL in 96.4 % of its windows (before:
  90.5 %).
- Helix: unison on the granular and spectral oscillators, reverse grains, a partials view. Projects saved earlier keep
  their sound.

**Fixed**
- #193, #206, #215, #218 and #222 (follow-ups), #225–#244, #246, #247, #249–#254; discussions #105 (Chord helper part 2) and #202
  (Transistor Bass *Copy as MIDI*).

**From contributors**
- Docked channel and plugin windows have a gear in their title bar that hides the header strip (tabs, presets, the
  channel's controls) and shows it again; the header shows by default and each window keeps its choice with the project.
  PRs #248 and #256 by @FKHR26.
- Channel and plugin windows take the size of the tab they show, as in FL Studio; the Sampler's window keeps one size
  on all its tabs, as FL's does. PR #259 by @FKHR26.
- An FL Studio Patcher cable into the a / b / c knobs of a Fruity Formula Controller now comes along on import. PR #257
  by @codewithamoako.
- Thanks to yannikthegenius, mysteditors26, eugenialoli, kubapl2004gmail, esiowry, subhankardas15071992-cloud,
  HamonTeacher, veinhusk and Jan12139 for reporting.

## 0.1.30 alpha

**Performance**
- While FL's *Thief* demo plays, LYNX SHARE uses 27.5 % of one CPU core (0.1.29: 77.8 %; FL Studio 2026: 59.5 %), and
  *Exoplanet* 45.9 % (0.1.29: 99.7 %; FL Studio: 59.5 %), on one Windows PC in a quiet-machine run. Output unchanged.
- The playhead is drawn on its own layer on Windows and Linux; covered windows stop drawing; every view draws a frame
  with fewer instructions than in 0.1.29; the plugin picker's first open no longer freezes (#209); Helix, SoundFonts,
  DirectWave and exports use less memory.

**New**
- ARA 2 hosting: Melodyne and other ARA 2 plugins edit audio clips in place (clip menu › LYNX extras).
- Polyphonic note editor and polyphonic audio to MIDI (Basic Pitch) for chords and mixed audio.
- Newtone's natural pitch engine with per-note pitch modulation and drift.
- Undo as in FL Studio 2026: Ctrl+Z steps back through the history (#214); Esc closes the focused window (#217).
- FL's Current mixer track, FL's Project picker, Piano roll click-and-hold, the window layout saved with a project.
- New instruments and devices: Helix (wavetable) with Helix+ (granular and spectral oscillators too), Tetra (4-operator FM), and Live's Meld, Erosion, Vinyl
  Distortion, Corpus, Spectral Resonator / Time and Looper as LYNX SHARE devices.
- Chord helper (Piano roll, Simple editor, Clip View), FL's chord strip, MPE (#108), hardware MIDI Out, DirectWave
  editor (#157), Slicex snapping (#172), FL's Browser tabs and favourites, docked Browser (#192), audio clip fade
  handles (#194), FL's graph-editor lanes (#208).
- Clip-launch workflow: return tracks, Sends rows, crossfader, scene follow actions, Live's look for the Session mixer
  and views.
- Simple workflow: BandLab-style Drum Machine, tuner, song fade-out, Controls tab, Loop Browser, loops that fit the
  song's key and tempo.
- Plugin hosting: grouped plugin processes, more CLAP extensions, sample-accurate automation for CLAP and VST3.
- Design and details passes: higher contrast, FL-style menus, Bold text, Text size, and many small behaviours of FL
  Studio, Live, BandLab and FL Studio Mobile.

**Formats**
- Opens `.flp`, `.als`, `.flm` (partial), **`.dawproject`**, GarageBand **`.band`** (partial), BandLab **`.blx`**
  (partial) and MIDI; exports `.flp`, `.als`, **`.dawproject`** and MIDI.
- Instruments and samples: `.dwp` / `.dwb`, `.gig`, Kontakt `.ncw` (#149).
- Audio export: WAV, MP3, FLAC, OGG, **AIFF** and **M4A** (AAC, with the system's encoder on Windows and macOS).

**Plugin parity**
- More than 40 stand-ins refitted against the plugins they replace, among them FabFilter Pro-C 3 (6.30 → 8.60),
  Waves L2 (3.44 → 9.52), Timeless 3 (2.37 → 6.93), Harrison 32C (5.88 → 8.54) and Eiosis AirEQ (5.78 → 8.85), and new
  stand-ins for Waves C4, PuigTec, Q10 (10.00), API-560 and others, and Kilohearts' own laws for five kHs effects.
  Projects saved earlier keep their sound.

**Fixed**
- #108, #127, #138, #149, #154, #157, #164, #165, #170, #172, #177–#189, #191–#195, #197–#201, #203–#209, #211–#215,
  #217–#222,
  discussions #105 and #202. PR #176 by @FKHR26.

## 0.1.29 alpha
- Help › *Go back to the previous version* installs the version you had before; the first audio block after Play
  always starts at the right place.

## 0.1.28 alpha
- The performance release: about 1 s to a ready window, FL's *Thief* opens in 5.2 s with 345 MB, stems in one pass,
  render-ahead, Ableton Link, Freeze and Bounce in the Clip-launch workflow, clip envelopes, FL Studio Mobile factory
  sounds from your own copy of the app, a 16-pad Sampler in the Simple workflow, and the experimental Remote Control
  API by @guike8.
