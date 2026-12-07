# Performance, fluidity and consistency audit for 0.1.35 (round 190wd)

Phase 0 reconnaissance of the 0.1.35 audit (domain M "performance" and the consistency items of domains C/K). Measured on
the 0.1.34 beta code (main 5f001d3fbc) plus this round's measurement fixes, on one PC: AMD Ryzen 5 3600, Windows 11 with a
144 Hz 1920x1080 display and FL Studio ASIO at 44.1 kHz; Linux numbers under WSL on a virtual X server (software renderer, no
GPU). Windows CPU is counted in exact processor cycles, never in tick-sampled time.

## Where LYNX SHARE stands
- **CPU and memory**: 2-3x lighter than FL Studio 2026 while playing and 4-10x while stopped on the same projects (Thief
  31.8 vs 91.9 % of a core playing; Exoplanet 39.4 vs 100.9 %; 8 × Surge XT 31.5 vs 53.2 %), with less memory (Thief 560 vs
  910 MB) and faster opens (Thief 4.4 vs 6.7 s). Live's Patience set plays at 66 % of a core (Live 12: 124 %, tick-sampled).
- **Playhead**: drawn on the GPU overlay at the display rate (144 updates a second, as FL).
- **Editing while playing**: the message-thread side of an edit is 0.7-3.8 ms; the audio side (latency re-plans, PR #427) is
  the open item.

## What the audit found (ranked; numbers are per window and per gesture)
1. **Live views below the display rate on Windows.** Some docked panels' moving parts run at 15-38 frames a second (one
   frame every 5th refresh on a 144 Hz screen), LYNX's own controller windows (Formula Controller, Envelope Controller,
   Gross Beat) at 25-30, the toolbar at 39-64 of its 72. The Mixer, the automation editor and the clip grid reach 133-145, so
   the drawing path can do it: the slow ones still run on fixed 20/30 Hz timers. Plan: move them onto the display-rate
   ticker that already drives the playhead and meters.
2. **Clip-launch grid scrolling at 20-23 frames a second** on Windows and Linux. Plan: shift-scroll the drawn picture
   instead of repainting the columns per wheel step.
3. **Small audio buffers**: in the paced engine benchmark the FL demos and Live's Patience keep their deadlines at 64-128
   samples (Thief at 64: the slowest 1 % of callbacks take a third of the budget), but a 200-channel synthetic project is at
   the edge at 64, and every block size pays a fixed per-block cost (+5 to +15 % instructions per sample at 64 vs 256); the
   first blocks after Play are slow (4.5-6.4 ms). Plan: trim the per-block fixed costs and warm the graph before the first
   block.
4. **Live sets**: Patcher racks (Live's instrument and effect racks) are about 75 % of Patience's CPU. Plan: profile the
   six heaviest racks.
5. **Slow opens on Windows**: about 65 ms per native effect window (30 windows: 1.9-2.1 s, Linux 0.3-0.5 s), 45-70 ms per
   menu, 117-207 ms for Settings, 150-160 ms for the plugin picker; on Linux the View menu takes 0.55-0.84 s. Plan: reuse
   windows instead of creating one (and its swap chain) per open; profile the View menu.
6. **Resizing docked panels on Windows**: the panels repaint at 25-37 frames a second while the main window does 90-126.
   Plan: place the native panel windows once per refresh during a live resize.
7. **Edits during playback (#427)**: latency compensation is re-planned by unit position, so moving a track re-plans units
   whose latency did not change. Plan: key latencies by instance and skip the re-plan when the graph did not change.
8. **Accent colour (#454)**: buttons copy the accent when they are built, so a live theme change leaves them red until a
   restart. Plan: store colour roles and resolve them when painting.
9. **Idle repaints**: the Formula Controller and Gross Beat windows repaint 13-30 times a second with the transport stopped;
   the stopped clip grid 30-34. Plan: let those views go idle like the others.
10. **Build speed**: about 85-90 % of the app's main source file is test, screenshot and benchmark code, and the test
    program is one 220,000-line file (24 minutes to compile). Plan: split both.

Consistency sweep (code): 17 items, among them the menu toggle rule from #429 still broken in 12 places (Fold/Unfold,
Mute/Unmute, favourites…), 146 shortcut captions written inline (they go stale after a remap), three tooltip key formats,
four animations that ignored Settings › General › Animations (fixed in this round), seven different "clipping red"
values, about 120 font sizes that do not follow Settings › General › Text size, and US/UK spelling mixed in UI text.

## Fixed or added in this round (branch perfaudit035_190wd)
- A per-window frame probe for `--uiperf` and `LYNX_TRACE_UI` (frames, gaps p50/p95/p99/max, missed refreshes per
  window). Before it, the Windows measurements saw only the main window, while the Playlist, Piano roll, Channel rack and
  Mixer are separate native windows there.
- `--uiperf` now sends its scroll, drag and click events to the panel's own window, so its Windows gesture numbers measure
  the panel. New steps: Browser scroll, panel resize, the Tools guide, a hosted plugin's editor.
- With Settings › General › Animations off, the plugin and project pickers, the plugin window's open animation and the clip
  grid's record-wait blink no longer animate.

## Not measured yet
FL Studio's own gesture fluidity (it would need injected input into FL), macOS, Linux on a real GPU, licensed third-party
plugin editors, the 52 MB project from #423, small buffers on Windows (the shared ASIO driver keeps 256 samples), and the
audio-side cost of an edit with a heavy hosted plugin chain.
