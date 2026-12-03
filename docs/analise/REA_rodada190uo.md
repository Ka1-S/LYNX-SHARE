# Round 190uo — the overview strip above the ruler (issue #383) and the Flatpak manifest (PR #382)

## 1. Issue #383 (yannikthegenius): "Prevent missclick between zooming and ruler position"

Report: the strip above the Playlist ruler sits right next to it; a click meant for the ruler (to set the song
position) that lands slightly too high hits the strip and moves the whole view. Suggestion: the strip moves the view
only on a drag, a plain click does nothing.

### FL Studio 2026, live look 12-03 (Ookay - Thief, 1920x1080 at 100 %, no audio, closed without saving)

Playlist maximised, zoomed in with Ctrl+wheel so the window covers bars 8..55 of a ~160-bar strip. Each gesture was
followed by a screenshot; the view's movement was measured by aligning the ruler row (`s/` scripts, raw shots
`raw/fl*.png`, pairs `shots/fl-*-strip-clicks.png`).

| gesture on the strip | FL 2026 Playlist | FL 2026 Piano roll |
|---|---|---|
| plain click outside the window | no change (0 px) | 2 px |
| plain click inside the window | no change | — |
| drag of the window (200 px) | scrolls 200 strip px | — |
| drag of the window's right edge (100 px) | zooms (window wider) | — |
| press outside, drag 100-200 px | 2 px (no jump, no follow) | — |
| double-click outside / inside | 1 px / no change (no "show all") | — |
| button held outside, not moved | the view creeps towards the press, linearly: 5 / 13 / 21 px after 1 / 2.5 / 4 s | 88 px after 1.5 s |
| click on the 2 px band under the strip | nothing (song position stays 1:01:00) | — |
| click on the ruler's top row (y = band + 1) | sets the song position (75:03:00) | — |

Geometry (both editors, 100 %): strip y 107-125 (19 px, light 1 px top and bottom edges), band y 126-127 (2 px, its own
colour), ruler from y 128. The strip has `<` / `>` buttons at its ends (not part of this change). No hint shows for the
strip in the hint bar.

So in FL a click on the strip does not do anything users could rely on; the only press-without-drag behaviour is the
slow creep while the button is held outside the window.

### LYNX before

`OverviewBar` (round 90, `ui/EditorTools.*`, gestures in `core/EditorGestures.h`), shared by the Playlist and the Piano
roll: a press outside the window centred the window on the press at once (then followed a drag); double-click =
show everything. Round 190rs had already made the Playlist strip 14 px + a 2 px band that takes clicks (FL's band); the
Piano roll's strip was 16 px right on its ruler.

### Change (applied directly: FL-exact, no option)

- A press outside the window moves nothing until it becomes a drag: `gesture::overviewPressBecomesDrag` (4 px from the
  press, JUCE's own drag distance). Then, as before, the window centres on the press and follows the mouse (LYNX's
  "drag from anywhere", kept: the issue asks for exactly that). A plain click, or one with a small wobble, leaves the
  view. Drags of the window and its edges are unchanged.
- The Piano roll gets the Playlist's 2 px band between the strip and the ruler (FL 2026 has it in both); the ruler and
  every row stay where they were, the strip is 14 px.
- Hint text: "drag elsewhere to jump there" (14 tables).

### Considered and not done

- **Forwarding a click near the strip's bottom edge to the ruler.** FL does not (its band and strip ignore a click), so
  it would change what a click there does in the FL layout; under the extras rule it would ship off by default there,
  which helps nobody by default. With the change above a near miss is harmless (nothing moves; click again).
  Owner option if wanted: a LYNX extra "a click on the band sets the song position".
- **FL's creep while held.** Not built: the rate differs between the Playlist (~5 px/s) and the Piano roll
  (~60 px/s) and its law is not known; holding still on the strip does nothing in LYNX.
- **Double-click = show everything** (LYNX's own since round 90; FL does nothing). Kept (add, never remove). A single near
  miss can't trigger it; a double-click meant for the ruler that lands on the strip still zooms out (owner question:
  keep, or make the strip's double-click FL's nothing).
- **Audio editor**: its overview is at the bottom, away from the ruler; unchanged.

Checks: `tests/Overview190uoTests.inc`, `--round190uotest` (also in `--selftest` as `round190uo`).

## 2. PR #382 (TheAifam5): Flatpak manifest of the release tarball

Both of his commits are cherry-picked with his authorship: the manifest, and his update of 12-03 that adds
`--socket=pulseaudio` (Flatpak exposes `/dev/snd`, so the ALSA sequencer, through it: 240 MIDI clocks received over
ALSA loopback in his test; no physical keyboard tested), `--device=shm` (a standalone JACK2 client needs the host's
`/dev/shm`; tested with a separate native client, which the Flatpak doesn't bundle), and a Flatpak section in
`docs/LINUX.md` (X11/XWayland, PipeWire's JACK, MIDI, plugins in the home folder).

The Ka1-S follow-up adds only what was still missing: a comment on `--socket=x11` in the manifest, the build steps in
`docs/LINUX.md`, and the read-only `host-os` override for plugins under the host's `/usr`. The facts behind that come
from docs.flatpak.org, "Sandbox Permissions". The reserved paths are `/app, /bin, /dev, /etc, /lib, /lib32, /lib64,
/proc, /run/flatpak, /run/host, /sbin, /usr`, and requesting them with `--filesystem` has no effect, so a
`/usr/lib/vst3:ro` grant can't work. `host-os` exposes the host's `/usr` etc. at `/run/host`. `--device=all` covers
every device except `shm`. `--socket=pulseaudio` includes MIDI and the ALSA devices in `/dev/snd`, so a separate
`--device=all` is not needed. The Freedesktop SDK's PipeWire element installs `libjack*` in `%{libdir}`, so JUCE's
`dlopen ("libjack.so.0")` gets PipeWire's JACK.

His third #382 commit mounts the `org.freedesktop.LinuxAudio.Plugins` extensions (`add-extensions`, directory
`extensions/Plugins`, version 26.08, `merge-dirs: clap;lv2;vst;vst3`), and PR #386 adds their folders to the default
plugin folders inside a Flatpak. The follow-up moves the detection (`/.flatpak-info` or `FLATPAK_ID`) and the lookup into
`core/FlatpakPlugins.h` so `tests/Flatpak386Tests.inc` can fake both; native builds are unchanged (checked in the test and in
`--round190uotest`).

flatpak / flatpak-builder are not installed in this WSL (no sudo), so the manifest was checked as YAML only: it parses,
and the keys, the 7 finish-args, the add-extensions entry and the 12 build commands are as intended. His acceptance runs (a Flatpak Builder build
against Freedesktop 26.08, `flatpak build-finish` with the final finish-args) are the build check.
