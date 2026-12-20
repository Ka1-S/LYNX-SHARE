# LYNX SHARE on Linux

LYNX SHARE plays through **PipeWire** directly when it runs (Ubuntu 22.10+, Fedora 34+, Debian 12, current Arch / Manjaro
and most other current distributions), else through **JACK** (a running JACK server) or **ALSA**. LYNX SHARE loads
`libpipewire-0.3.so.0`, `libjack.so.0` and `libdbus-1.so.3` from the system only when they are available.

The AppImage and `.tar.gz` use GIO (`libgio-2.0.so.0`) from the host's GLib runtime package. They do not require
Flatpak or the Freedesktop SDK. The Flatpak package gets GIO from its Freedesktop runtime.

## Choosing the driver

*Options › Audio settings › Driver*:

| Driver | When | Notes |
|---|---|---|
| **PipeWire (native)** | a PipeWire daemon answers | LYNX SHARE's own PipeWire client. Low latency, shared with every other program. Chosen automatically on the first start. |
| **JACK / PipeWire** | a JACK server runs, or PipeWire with `pipewire-jack` | JUCE's JACK client. Use it with a real JACK server (jackd / jackdbus). |
| **ALSA** | always | Talks to the sound card. `default` / `pipewire` share it; a `hw:` device takes the card for LYNX SHARE alone. |

A first start (no saved audio setup) opens the first of PipeWire → JACK → ALSA that has devices. A saved choice is kept.

## PipeWire (native)

- **Output device**: *System default* follows the output chosen in the desktop's sound settings, also when a device is
  plugged in or removed (WirePlumber moves LYNX SHARE's stream; LYNX SHARE does not stop). Choosing a named device pins LYNX SHARE to it;
  when that device is unplugged LYNX SHARE falls back to *System default* and keeps the buffer size.
- **Input device**: *(none)*, *System default* or a named source. Recording and mixer-insert inputs use it.
- **Buffer size**: 32–2048 samples. LYNX SHARE asks PipeWire for that quantum (`node.latency`); when another program asks for
  a smaller one PipeWire runs smaller (LYNX SHARE follows), when it runs a larger one LYNX SHARE processes it in blocks of the chosen size.
- **Sample rate**: 44.1–192 kHz. LYNX SHARE asks PipeWire to switch (`node.rate`); if the graph keeps its rate, PipeWire
  resamples LYNX SHARE's stream.
- **Routing**: LYNX SHARE appears as `LYNX` in `pw-link`, `qpwgraph`, Helvum or Carla (ports `LYNX:output_FL`,
  `LYNX:output_FR`, `LYNX:input_FL`…), so it can be wired to other programs.
- **Daemon restart** (`systemctl --user restart pipewire`, updates): LYNX SHARE reconnects within about two seconds.
- `LYNX_NO_PIPEWIRE=1` hides the native driver (for comparisons).
- MIDI devices reach LYNX SHARE through the ALSA sequencer, which PipeWire bridges (*Options › MIDI settings*).

## Real-time priority

The audio thread should run with real-time priority, or the sound can break up when the desktop is busy. LYNX SHARE asks for
it on its own, without root, in this order:

1. `SCHED_FIFO` directly when your limits allow it (`ulimit -r` above 0: the `audio` group / `limits.conf`, as JACK
   set-ups have);
2. **RealtimeKit** (`rtkit`, installed on most desktops; PipeWire uses it too);
3. the desktop portal's Realtime interface (Flatpak and other sandboxes).

*Options › Audio settings › Status* shows the result ("Audio thread: real-time priority (RealtimeKit, priority 20)").
When nothing allowed it, the line says so, and the first time the sound breaks up LYNX SHARE explains the fix once:

- install rtkit (`sudo apt install rtkit`, `sudo dnf install rtkit`, `sudo pacman -S rtkit`), **or**
- add yourself to the `audio` group with a real-time limit, e.g. `/etc/security/limits.d/audio.conf`:
  ```
  @audio   -  rtprio     95
  @audio   -  memlock    unlimited
  ```
  then `sudo usermod -aG audio $USER`,

and log out and in again. `LYNX_NO_RT=1` skips the request (for comparisons).

## Checking from a terminal

```
LYNX --devices out.txt                                     # driver types, devices, PipeWire version and defaults
LYNX --devicetest PipeWire "System default" out.txt "*"    # opens output + input for 1 s
LYNX --devicetest PipeWire "Loopback" out.txt "Loopback" --buffer 64 --roundtrip   # round trip through a loopback
LYNX --rtstress project.lynx out.txt 30 --type PipeWire --buffer 128 [--log dir] [--settingsshot audio.png]
```

`--rtstress` reports the device, the audio thread's priority, deadline misses, late calls and dropouts. A PipeWire
loopback for `--roundtrip`:
`pw-loopback --capture-props='media.class=Audio/Sink node.name=loop_sink node.description=Loopback' --playback-props='media.class=Audio/Source node.name=loop_source node.description=Loopback'`.

Measured in round 161 (`docs/analise/REA_rodada161a.md`): through a PipeWire loopback the round trip is exactly one
quantum (64 samples = 1.33 ms at 48 kHz, 128 = 2.67 ms, 256 = 5.33 ms); the demo project at 32/64/128/256 samples ran
without a missed deadline or dropout (4–10 % of one CPU core).

## Plugins

VST3, CLAP, LV2 and VST2 (`.so`) plugins are scanned from the standard folders (`~/.vst3`, `/usr/lib/vst3`, `~/.lv2`,
`/usr/lib/lv2`, `~/.clap`, ...) and any folder added in *Options › Plugins*. **Plugin processes** (*Options › Plugins*;
each plugin in its own process, one process per vendor, or all plugins in one process, round 190jg) works on Linux too:
a crashing or frozen plugin is muted and LYNX SHARE keeps running (round 161b, `docs/analise/REA_rodada161b.md`). Windows plugins work through [yabridge](https://github.com/robbert-vdh/yabridge) +
Wine (checked with yabridge 5.1.1 and Wine 10.0, also in the separate process); see `docs/PLATFORMS.md`.

```
LYNX --sandboxtest plugin.vst3 out.txt [--editor]   # a plugin in the separate process, incl. a hang and a crash
```

## AppImage

The AppImage runs from anywhere, offline, and can update itself with
[AppImageUpdate](https://github.com/AppImageCommunity/AppImageUpdate) (`appimageupdatetool LYNX-*.AppImage`). On the
first start the setup wizard offers to add LYNX SHARE to the applications menu and to open `.lynx` files with it (it writes
`~/.local/share/applications/com.lynx_share.LYNX.desktop`, the icon and the MIME type); *Options › General* turns it
on or off later, and LYNX SHARE updates the entry when the AppImage file moves. From a terminal:
`./LYNX-*.AppImage --menu-entry on` (or `off`).

## Flatpak

`resources/linux/com.lynx_share.LYNX.flatpak.yml` (by TheAifam5, PR #382) packs a released
`LYNX-<version>-linux-x86_64.tar.gz` into a Flatpak; nothing is compiled. It is not on Flathub. Since 0.1.35 the
release workflow builds it for x86_64 and aarch64 and attaches `LYNX-<version>-linux-<arch>.flatpak` to each GitHub
release (PR #434); install one with `flatpak install --user LYNX-<version>-linux-x86_64.flatpak`. To build and
install it yourself for your user:

```
mkdir lynx-flatpak && cd lynx-flatpak
cp /path/to/LYNX-SHARE/resources/linux/com.lynx_share.LYNX.flatpak.yml .
mkdir stage && tar -xzf LYNX-<version>-linux-x86_64.tar.gz -C stage --strip-components=1
sed -e "s/@VERSION@/<version>/" -e "s/@DATE@/$(date +%F)/" \
  /path/to/LYNX-SHARE/resources/linux/com.lynx_share.LYNX.appdata.xml > com.lynx_share.LYNX.appdata.xml
flatpak install --user flathub org.freedesktop.Platform//26.08 org.freedesktop.Sdk//26.08
flatpak-builder --user --install --force-clean build com.lynx_share.LYNX.flatpak.yml
flatpak run com.lynx_share.LYNX
```

If you install from a Flatpak remote, LYNX SHARE shows **Install update** when Flatpak reports an available update.
Select it to install the update and see progress while you keep working. When the bar asks you to restart, close and
reopen LYNX SHARE when you're ready. If the in-app install fails, use your software center or run
`flatpak update com.lynx_share.LYNX`.

The local build above does not have an update remote. To update that installation, repeat the build and install steps
with the new release's tarball.

**A future Flathub submission (round 190xc):** a Flatpak meant for Flathub must not carry *Get from a link*'s
downloader, like the Microsoft Store package. (LYNX's own signed Flatpak remote, PR #435, ships the GitHub tarball
with the downloader, as a site build.) The manifest above repacks the released tarball, which is a GitHub build with the
downloader, so a Flathub build has to compile LYNX itself with `-DLYNX_DOWNLOADER=OFF` (CMake; the same switch as
`LYNX_DOWNLOADER=0 scripts/build-windows-zig.sh` for the Store). That build has no downloader, no JavaScript runtime
and none of their words or network use; the Opus / WebM reader stays. The AppImage and the tarball keep the downloader.

The Flatpak uses X11, including XWayland on Wayland desktops. In *Options › Audio settings*, use the native PipeWire
driver or the JACK driver through PipeWire's JACK compatibility layer. The Flatpak runtime supplies PipeWire's JACK
client, not a standalone JACK client. To connect to `jackd`, use the AppImage or tarball build with your host's
standalone JACK client library.
The package grants access to the host's `/dev/shm` for JACK2's socket and audio buffers, but that permission
alone does not supply a standalone JACK client.

MIDI devices appear in *Options › MIDI settings* when the host exposes the ALSA sequencer. The Flatpak requests
PulseAudio access because Flatpak uses that permission to expose the sequencer; the permission also grants access
to audio playback and recording.

Use the plugin directories in your home folder, such as `~/.vst3`, `~/.clap` and `~/.lv2`, for plugins compatible
with the Flatpak runtime. The sandbox's `/usr` belongs to the runtime, so plugins installed by your distribution
in the host's `/usr/lib` are not picked up from those paths.
Plugins packaged as Flatpak extensions (`org.freedesktop.LinuxAudio.Plugins.*`, the `26.08` branch, e.g.
`flatpak install --user flathub org.freedesktop.LinuxAudio.Plugins.<Name>//26.08`) are mounted at
`/app/extensions/Plugins`, and LYNX scans its `vst3`, `clap`, `lv2` and `vst` folders by default (PR #386; a plugin
folder list you saved yourself in *Options › Plugins* is kept as it is).
Flatpak reserves `/usr` (with `/usr/local`), so a `--filesystem=/usr/lib/vst3:ro` grant has no effect. To try them
anyway, give the app read-only access to the host system with
`flatpak override --user --filesystem=host-os:ro com.lynx_share.LYNX`, then add `/run/host/usr/lib/vst3` (or
`.../clap`, `.../lv2`, `/run/host/usr/local/lib/...`) in *Options › Plugins*. Plugins built by a distribution use its
libraries, and the runtime may lack some of them, so not every one of those plugins loads.

### H.264 video export

The Freedesktop runtime supplies `ffmpeg` inside the Flatpak. The `codecs-extra` runtime extension supplies
the `libx264` encoder that **Export video** in ZGameEditor Visualizer uses for MP4. Installing FFmpeg on the
host does not supply that encoder to the sandbox.

If you installed LYNX from a `.flatpak` bundle and the export log says `Unknown encoder 'libx264'`, install the
extension from Flathub in the same scope as your Freedesktop 26.08 runtime, then retry the export:

```sh
# Per-user runtime
flatpak install --user flathub org.freedesktop.Platform.codecs-extra//26.08-extra

# System-wide runtime
flatpak install --system flathub org.freedesktop.Platform.codecs-extra//26.08-extra
```

## Building from source

The build commands are in the [README](../README.md#building). To shorten a build you only need the app from (a distribution
package, a quick try-out), configure with:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DLYNX_BUILD_TESTS=OFF -DLYNX_BUILD_TOOLS=OFF -DLYNX_LTO=OFF
cmake --build build --target LYNX
```

- `LYNX_BUILD_TESTS=OFF` skips the test executables (`lynx_tests`, `lynx_remote_*_tests`, `lynx_crossclipboard_tests`) and
  their ctest entries.
- `LYNX_BUILD_TOOLS=OFF` skips the developer tools (`flpdump`, `renderwav`, `modrender`, `perfbench`, `nativebench`,
  `recbench`, `physmodrender`).
- `LYNX_LTO=OFF` links the app without link-time optimisation, the other long link; the program is a little slower.

The first two are ON by default. None of them changes what the app does.

## Drawing speed

LYNX SHARE draws with JUCE's software renderer on Linux (X11 or XWayland). Since round 161b knobs and rounded panels come from
cached pre-rendered images, which made the Mixer and Playlist several times cheaper to draw (`docs/analise/REA_rodada161b.md`). `LYNX --uiperf project.flp out.txt`
times the drawing of the main windows on your machine.

Moving playheads (the Playlist, Piano roll and Event editor, Gross Beat's locator) are drawn by the X server while the
song plays, since round 190jx: the playhead's picture is sent once, and each frame the server puts back the pixels it
covered, saves the ones under its new place and composites it there (XRender). LYNX itself paints nothing for it.
Measured on Xvfb with Thief playing (median of 5 runs each, `LYNX --uiperf` with `LYNX_UIPERF_ONLY="overlay A/B"`):

| view | window frames/s | painted Mpx/s | LYNX CPU | message thread | X server CPU |
|---|---|---|---|---|---|
| Playlist, repainted (before) | 98.0 | 17.56 | 60.4 % | 16.1 % | 3.5 % |
| Playlist, drawn by the X server | 28.3 | 1.22 | 56.4 % | 11.0 % | 4.6 % |
| Piano roll, repainted (before) | 97.4 | 14.42 | 66.6 % | 23.7 % | 3.3 % |
| Piano roll, drawn by the X server | 28.1 | 1.48 | 56.6 % | 12.5 % | 1.5 % |

`LYNX_OVERLAY=0` turns it off (the views repaint their playheads as before); without the X Render extension it is off by
itself. `LYNX_OVERLAY_STATS=<file>` writes what it did every 2 seconds (frames, fallbacks and why, JUCE's blits).
