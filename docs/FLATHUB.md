# The Flathub package

**LYNX SHARE is not on Flathub yet, and no Flatpak remote of LYNX SHARE is published.** This page describes the
package prepared for a later submission to Flathub (round 197a, item #25). Until Flathub accepts it, no text may say
that LYNX SHARE is on Flathub.

The Flatpak bundles attached to the GitHub releases come from a different manifest,
`resources/linux/com.lynx_share.LYNX.flatpak.yml`, which repacks the released tarball (see
[LINUX.md](LINUX.md#flatpak)). That manifest stays as it is: its `command: /app/bin/LYNX` is a full path, so it does not need the launcher described below.

## What the package is

| File | What it is |
|---|---|
| `resources/linux/flathub/com.lynx_share.LYNX.yml` | The Flathub manifest: LYNX compiled from source on `org.freedesktop.Platform` / `Sdk` 26.08 |
| `resources/linux/flathub/com.lynx_share.LYNX.metainfo.xml` | AppStream metadata for Flathub: screenshots, release notes, content rating, branding colours |
| `.github/workflows/flathub-check.yml` | Lints, builds, installs and self-tests the package on a GitHub runner |

The manifest builds one module, `lynx`, from three pinned sources:

- LYNX SHARE from its git repository at a release tag and commit (`v0.1.35.1-beta`, `dc81d413c2`).
- JUCE 8.0.4 from its release archive, with the same SHA-256 as `.github/workflows/release-linux.yml`
  (`0effe982...bf005`). CMake gets it with `-DFETCHCONTENT_SOURCE_DIR_JUCE` and `-DFETCHCONTENT_FULLY_DISCONNECTED=ON`,
  so nothing is downloaded during the build. `cmake/LynxPatchJuce.cmake` patches that copy as in every other build.
- The metainfo file next to the manifest.

The build is a Release build of the app alone: `-DCMAKE_BUILD_TYPE=Release -DLYNX_DOWNLOADER=OFF
-DLYNX_BUILD_TESTS=OFF -DLYNX_BUILD_TOOLS=OFF`. It installs:

- the program as `/app/lib/lynx/LYNX`, and `/app/bin/LYNX`, a two-line launcher that runs it by its full path.
  Flathub wants the manifest's `command` to be a name, so Flatpak starts the app with `argv[0]` = `LYNX`. JUCE takes
  the program's own path from `argv[0]`, relative to the working folder (`juce_getExecutableFile`), and LYNX starts
  itself again with that path (its child processes, a restart). Without the launcher those starts fail: in round
  197a's self-test inside Flatpak, every child exited with 255, JUCE's code for a failed `execvp`.
- the desktop file as `com.lynx_share.LYNX.desktop`, with `Icon=com.lynx_share.LYNX`
- the hicolor icons from 16 to 512 px as `com.lynx_share.LYNX.png`
- the MIME types as `com.lynx_share.LYNX.xml`
- the metainfo
- the licences in `/app/share/licenses/com.lynx_share.LYNX`: `LICENSE`, `THIRD_PARTY.md`, `PRIVACY.md` without the
  downloader's rows, every third-party licence text from `scripts/collect-licenses.sh`, and JUCE's licence file

## What is left out

- **The downloader** (*Get from a link*'s user downloader and its JavaScript runtime). The build uses
  `-DLYNX_DOWNLOADER=OFF`, the same switch as the Microsoft Store package. The workflow checks that the binary has none
  of the downloader's words (the list in `scripts/make-msix-layout.py`) and that the installed `PRIVACY.md` has no
  downloader rows.
- **ONNX Runtime.** It is a prebuilt Microsoft library (`scripts/fetch-onnxruntime.sh`), not something this manifest
  builds, so it is not in the package. LYNX loads it only when *Extract stems from sample* or *Convert to MIDI* runs
  (`src/ui/OnnxRuntime.h`). If the library is missing, LYNX still starts and works normally. Those two tools show
  their error, for example "Stem extraction needs ONNX Runtime (libonnxruntime.so.1.23.2), which comes with LYNX
  SHARE's installer and zip, but it is missing next to the program." That error's advice about the installer and
  the zip does not fit a Flatpak, and changing it is a source change for a later round. To include these tools on
  Flathub, ONNX Runtime would need its own module built from source.
- **The demo project** (`Demo.lynx`). The release packages make it by running `LYNX --showcase`, which needs a
  display. The app does not need it.
- **LYNX's own updater.** It is off inside Flatpak (`src/ui/Updater.cpp`, `flatpak::running()`). Flatpak updates the
  app, and the Flatpak portal's update monitor shows *Install update* (`src/platform/FlatpakPortal.cpp`).

## Permissions (finish-args) and why

Portals come first. These portals need no permission:

- **Realtime portal** (`org.freedesktop.portal.Realtime`). It gives the audio threads real-time priority inside the
  sandbox (`src/platform/LinuxRealtime.cpp`). Outside a sandbox, LYNX asks RealtimeKit on the system bus instead. The
  package does not request any system bus access.
- **Flatpak portal** (`org.freedesktop.portal.Flatpak`). It is used for update notices and installs.

The package requests these permissions:

| finish-arg | Why |
|---|---|
| `--socket=x11` | JUCE draws LYNX's windows through X11 because it has no Wayland backend. On a Wayland desktop, LYNX runs under XWayland. |
| `--share=ipc` | Required for X11 shared memory (MIT-SHM), which is used to draw the windows. |
| `--device=dri` | Required for OpenGL in the Visualizer's GPU path (`src/ui/VisualGl.cpp`). Without it, Mesa draws in software. |
| `--socket=pulseaudio` | Plays sound through PulseAudio or pipewire-pulse. Flatpak also maps ALSA's `/dev/snd` with this permission. That gives LYNX its ALSA driver, the ALSA sequencer that lists MIDI devices, and raw MIDI ports (`/dev/snd/midiC*D*`, issue #474). |
| `--filesystem=xdg-run/pipewire-0` | LYNX's own PipeWire driver and the runtime's PipeWire JACK client connect to the PipeWire socket. PipeWire has no `--socket` option, so its socket is shared by path. |
| `--share=network` | Needed for live sessions (the `relay.lynx-share.com` relay), Ableton Link (UDP on the local network) and the remote control (an OSC endpoint and a phone page; off by default). Each of the two opens its listening socket only after the user turns it on, and the phone page listens on the local network only when its LAN option is on, otherwise on 127.0.0.1 only (`src/ui/RemoteControlSettings.cpp`, `src/engine/RemoteWeb.cpp`). It is also used, only when the user asks, for crash reports, the opt-in session counter, *Get* from a web link in *Tools › Analyze sample*, and the stem model download. LYNX does not check for updates inside Flatpak. [PRIVACY.md](../PRIVACY.md) lists every connection. |
| `--filesystem=home` | LYNX does not use the FileChooser portal (see below). Its file browser can only see what the sandbox can see. Projects, samples, imported FL Studio / Ableton Live projects and the sample paths inside them, recordings, exports and the user's plugin folders (`~/.vst3`, `~/.clap`, `~/.lv2`, `~/.vst`) are in the home folder. |

Not requested, and why:

- **`--device=all`**. MIDI devices and ALSA audio come through `/dev/snd`, which Flatpak maps with the PulseAudio
  permission. LYNX does not open raw USB or HID devices.
- **`--device=shm`** (in the tarball manifest). It is only for a standalone JACK2 server's `/dev/shm`. The runtime has
  PipeWire's JACK client, not a standalone one. LYNX's own processes (the plugin sandbox and helpers) share the
  sandbox's own `/dev/shm`.
- **`--socket=wayland` / `fallback-x11`**. JUCE has no Wayland backend.
- **`--filesystem=host`**. Samples on other drives (`/media`, `/run/media`, `/mnt`) need a user override, for example
  `flatpak override --user --filesystem=/run/media com.lynx_share.LYNX`.

### File dialogs

On Linux, JUCE's native file dialog runs `zenity` or `kdialog` as a child process. It is not the XDG FileChooser
portal. LYNX uses the native dialog only when one of those programs is on `PATH` and answers; otherwise it uses JUCE's
built-in file browser (`src/ui/FileChoosers.h`). The Freedesktop 26.08 runtime has `zenity` (and no `kdialog`;
checked by the workflow inside the sandbox), so LYNX can show zenity's dialog. That dialog runs inside the sandbox
too and hands LYNX a plain path, which LYNX then opens itself. Both dialogs therefore show only what the sandbox
can see, so the package needs `--filesystem=home`. Using the portal would need a code change in LYNX or JUCE.

## The plugin extension point

The manifest keeps the tarball manifest's `add-extensions` entry unchanged:

```yaml
org.freedesktop.LinuxAudio.Plugins:
  directory: extensions/Plugins
  version: '26.08'
  subdirectories: true
  no-autodownload: true
  add-ld-path: lib
  merge-dirs: clap;lv2;vst;vst3
```

Plugins packaged as `org.freedesktop.LinuxAudio.Plugins.<Name>//26.08` are mounted at `/app/extensions/Plugins`.
Inside Flatpak, LYNX adds its `vst3`, `clap`, `lv2` and `vst` folders to the default plugin folders
(`src/core/FlatpakPlugins.h`, PR #386). Plugins in the home folder's plugin folders work as well.

## Build it locally

You need `flatpak`, `flatpak-builder` and Flathub's runtime:

```sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user flathub org.freedesktop.Platform//26.08 org.freedesktop.Sdk//26.08 org.flatpak.Builder
cd resources/linux/flathub
flatpak-builder --user --install --force-clean build com.lynx_share.LYNX.yml
flatpak run com.lynx_share.LYNX
```

This builds the release tag named in the manifest. To build your own checkout instead, copy the two files somewhere
else. In the LYNX source, set `url:` to `file:///path/to/your/checkout` and `commit:` to its `git rev-parse HEAD`, and
remove `tag:`. The workflow does the same for input `checkout`. Flathub's linter refuses `type: dir` sources.

Lint it as Flathub does:

```sh
flatpak run --command=flatpak-builder-lint org.flatpak.Builder manifest com.lynx_share.LYNX.yml
flatpak-builder --force-clean --repo=repo --mirror-screenshots-url=https://dl.flathub.org/media/ build com.lynx_share.LYNX.yml
mkdir -p build/files/share/app-info/media
ostree commit --repo=repo --canonical-permissions --branch=screenshots/x86_64 build/files/share/app-info/media
flatpak run --command=flatpak-builder-lint org.flatpak.Builder repo repo
```

## The check on GitHub

`.github/workflows/flathub-check.yml` runs by hand (`workflow_dispatch`, input `source`: `checkout` or `pinned`) and on
pushes to `wip/**` that change `resources/linux/flathub/**`. On `ubuntu-24.04` it:

1. runs `flatpak-builder-lint` from Flathub's `org.flatpak.Builder` on the old tarball manifest, which must fail so
   the check is known to work, and then on the Flathub manifest, which must pass
2. builds the manifest with Flathub's own flatpak-builder (`org.flatpak.Builder`, with `--compose-url-policy=full`),
   mirrors the screenshots as Flathub's builders do, and lints the built repo
3. installs the build from the local repo, records the sandbox's permissions and contents, checks that ONNX Runtime
   and the downloader are absent, and runs `LYNX --selftest` inside Flatpak under Xvfb, which must end with
   `result=OK`. If it does not, the crash-handling items are run again alone with their console output

Every output (lint reports, build log, permissions, sandbox listing, self-test report) is in the run's
`flathub-check` artifact. The workflow publishes nothing.

## Submitting to Flathub (for the owner, after 0.1.36 is released and stable)

The owner opens the submission. These steps follow Flathub's
[submission guide](https://docs.flathub.org/docs/for-app-authors/submission):

1. In both files, move the release to the submitted one:
   - Set the manifest's LYNX source `tag:` and `commit:` to the release tag and its commit:
     `git rev-parse v0.1.36-beta^{commit}`.
   - Add that release's `<release>` on top of the metainfo, using only CHANGELOG.md's words.
   - Point the screenshot URLs at that tag.
2. Run *Flathub check* with `source: pinned`. Lint and self-test must pass on the exact manifest.
3. Verify the app ID's domain. `com.lynx_share.LYNX` stands for `lynx-share.com`. Flathub asks for a token at
   `https://lynx-share.com/.well-known/org.flathub.VerifiedApps.txt` after the app is accepted.
4. Fork `flathub/flathub` and branch from its `new-pr` branch. Add `com.lynx_share.LYNX.yml` and
   `com.lynx_share.LYNX.metainfo.xml` at the top level. Open the pull request against `new-pr`. Flathub's bot builds
   it, and reviewers ask about each permission; the table above answers them.
5. After it is merged, Flathub creates `flathub/com.lynx_share.LYNX`. Later releases are pull requests there, with a
   new tag, commit and `<release>`.
6. Only after Flathub publishes the app may README, the website and the app say that LYNX SHARE is on Flathub.

Flathub also builds aarch64. The GitHub check covers x86_64 only.
