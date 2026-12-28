# Privacy policy

This program will not transfer any information to other networked systems unless specifically requested by the
user or the person installing or operating it.

## What LYNX SHARE does and does not do

- **A few network connections, all disclosed and under your control.** LYNX SHARE contains no analytics, advertising,
  online account or licence check, and nothing in it "phones home". Only the first item below can happen without a
  click of yours, and you choose it on the first start; the anonymous session counter (since 0.1.35) and cloud copies
  (since 0.1.36) are off unless you switch them on:

  | What | Address | When | Turn it off |
  |---|---|---|---|
  | Update check | `https://api.github.com/repos/Ka1-S/LYNX-SHARE/releases` | a few seconds after start-up, at most every three hours; never before the first start's welcome card was answered, which shows the choice | the welcome card, or *Settings › General › Updates › Check for updates automatically* |
  | Update download / going back | `https://github.com/Ka1-S/LYNX-SHARE/releases/...` (Linux AppImage: AppImageUpdate, `https://lynx-share.com/update/...`) | only when you click *Update* or *Go back to ...* | — |
  | Crash report | `https://lynx-share.com/api/crash.php` | only when you click *Send* (or chose *Always send*), and a report that could not be sent is retried once at the next start | *Settings › General › Crash reports › Never send* |
  | Stem model | `https://huggingface.co/...` | only after you choose *Extract stems from sample* and agree to the download, once | — |
  | Live session | `https://relay.lynx-share.com` | only while you are in a live session you started or joined | leave the session |
  | Get from a link | the link you paste (an audio file or an Internet Archive item: `https://archive.org/...`) | only when you click *Get* in *Tools › Analyze sample* | — |
  <!-- downloader:start -->
  | The downloader (GitHub and website builds) | `https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest` and `https://github.com/yt-dlp/yt-dlp/releases/...`; the downloader itself contacts the page you paste | only after you installed it (*Install* in its first-use notice or *Settings › Downloader*): at most once a day at start-up, never while playing or recording, and when you choose *Update now* | *Settings › Downloader › Keep LYNX's copy up to date*, or *Remove* |
  | The downloader's JavaScript runtime, Deno (GitHub and website builds) | `https://api.github.com/repos/denoland/deno/releases/latest` and `https://github.com/denoland/deno/releases/...` | only after you installed it (*Install* in its offer, which appears when a site needs it, or *Settings › Downloader › Helper: JavaScript runtime*): at most once a day at start-up with the downloader's check, never while playing or recording, and when you choose *Update now* | *Settings › Downloader › Keep LYNX's copy up to date*, or *Remove* |
  <!-- downloader:end -->
  | Session counter (opt-in, off by default) | `https://api.lynx-share.com/v1/session` | only if you switched on *Settings › General › Crash reports › Count sessions*: once when a session ends (or, for a session that ended unexpectedly, at the next start) | the same switch (off), or offline mode |
  | Cloud copies (opt-in, off by default) | `https://api.lynx-share.com/v1/cloud` | only if you switched on *Settings › General › Backup › Cloud copies of projects*: after a save of a project (at most once every 5 minutes per project), and when you open *File › Versions › Cloud copies...* | the same switch (off), or offline mode |

  1. **The update check** (below): a version query to GitHub.
  2. **Crash reports**: sending a crash / freeze report to `https://lynx-share.com/api/crash.php`, only with your
     consent (below).
  3. **The stem model download**: only after you choose *Extract stems from sample* on an audio clip and agree to the
     download, once, from `https://huggingface.co` (a plain file request; Hugging Face sees your IP address). Your audio
     is never uploaded: separation runs on your computer.
  4. **Live sessions**: only while you are in one you started (*File › Online session › Start live session...*) or
     joined with an invite code. Everything goes through the LYNX SHARE relay `relay.lynx-share.com` (a server of the
     project), **end-to-end encrypted** with a key that comes from the invite code: the relay passes the frames on
     without being able to read them (the project, your edits, your samples, your name), and it never receives the
     code's secret part. It sees what any server sees: your IP address, when you were connected and how many bytes
     went through; it keeps no log of the frames and forgets a room when the session ends (when the relay itself
     restarts, it writes the open rooms — their ids, token hashes and limits, no frames, names or addresses — to its
     disk for the seconds of the restart and deletes that file when it is back, so the sessions go on). Since 0.1.35
     each connection also agrees new keys (X25519): a code that leaks after the session no longer opens a recording
     of its traffic. The other people in the
     session see your name, your edits, the samples your part uses and whether you are playing or recording; they
     do not see your IP address (nobody connects to your computer directly).
  <!-- downloader:start -->
  5. **The downloader** (GitHub and website builds only, never the Microsoft Store version): LYNX only contacts
     github.com for the downloader when you installed it. It is yt-dlp, free open-source software by a third party that
     LYNX never ships; *Get from a link* runs it on your computer, with the page link you pasted and nothing else. Some
     sites need a JavaScript runtime for it: LYNX offers Deno (free open-source software by a third party) the same way,
     from its official GitHub release, only when you agree.
  <!-- downloader:end -->
  Links in the program (*Help*, *Support LYNX SHARE*, a web link in Project info, the translation link) open in your web
  browser only when you click them.
  The source code is public, so this can be verified: the update check in `src/ui/Updater.cpp`, the report upload
  in `src/ui/CrashReporter.cpp`, the model download in `src/ui/StemExtract.cpp` and the live session in
  `src/engine/LiveSessions.cpp` / `src/engine/LiveLink.cpp` are the only uses of a network API (JUCE's `URL` /
  `WebInputStream`, WinHTTP's WebSocket on Windows; on Linux the `curl` program and, for live sessions, the system's
  libcurl), and JUCE's web browser component and its curl support are disabled at build time
  (`JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`).
- **What stays on your computer.** Everything else, including the plugin scan: it reads the plugin files in your
  plugin folders, each in a LYNX SHARE helper process on this computer, and looks only at files that are new or changed
  since the last scan (*Settings › General › "Look for new plugins in the background at every start"* switches the scan
  at start-up off). Plugin names, vendors and pictures come from the plugin files and from LYNX SHARE itself, never
  from the internet. The sample browser's index, the *Remote control* option (off by default; it listens on this
  computer only, `127.0.0.1`) and the plugin sandbox (a local inter-process channel) use no network either.
- **Without a network.** LYNX SHARE starts and works fully offline, also in a sandbox without network access (for
  example `firejail --net=none`): nothing waits for the network at start-up, and a failed update check is silent (it
  is tried again at the next start; switch it off to stop that). Only the four things above need a connection.
  **Third-party plugins** are other programs and may connect by themselves (licence checks, preset stores), also while
  they are scanned: see below.
- **Offline mode, for sandboxes and packagers.** Set the environment variable `LYNX_OFFLINE=1` (also `true`, `yes`,
  `on`; `0`, `false`, `no`, `off` and an empty value leave it off), or start LYNX SHARE with `--offline`, and the
  program guarantees that it opens **no network connection of its own**, whatever the settings say:
  - the update check does not run (not at start-up, not from *Help › Check for updates*), and an update download or
    *Go back to ...* says that the program is offline instead;
  - *File › Online session › Start live session...* and *Join live session...* are greyed out with a note ("Live
    sessions are off: offline mode"), a resumed or scripted start ends with the same explanation, and the relay is never
    contacted. *Send project...* and *Merge a part...* still work: they only write and read `.lynxpack` files you send
    yourself;
  - a crash report is never uploaded: it stays in `crash-reports/pending` next to the settings and is sent at a later
    start, once the mode is off and you agree;
  - a download is refused with a message: the stem model (*Extract stems from sample*) is not fetched when it is not
    installed yet (an installed model works as usual; copy the file into the models folder to use it offline).
  It does not touch the settings: the same installation behaves as before when the variable is gone. What it does not
  cover: *Help* and *Support LYNX SHARE* links open your web browser, as a click of yours always did, and third-party
  plugins are other programs (see below); run LYNX SHARE in a network namespace or with `firejail --net=none` as well if
  you must also contain those. Proof: `tests/offline-network-test.sh` runs `LYNX --offlinetest` (the update check, a
  crash-report upload, starting and joining a live session, the relay's HTTP) under `unshare -rn` with `strace` and counts
  the `connect()` calls to internet addresses: none with `LYNX_OFFLINE=1`, none with `--offline`, and some in the control
  run without the mode (so the count can see them). The mode's one switch is `src/core/Offline.h`.
- **No personal data is collected.** The update check sends nothing about you or your computer; a crash report
  leaves your computer only when you choose to send it.
- **Local files only.** LYNX SHARE writes only to files you choose (projects, exports) and to its own settings folder
  `%APPDATA%\LYNX` (language, plugin list, autosaves and similar preferences). Delete that folder to remove them.
  Extracted stems go to the project's `Audio/Recorded/Stems` folder. The stem model (166 MB) is kept in
  `%LOCALAPPDATA%\LYNX\models` (macOS: `~/Library/Application Support/LYNX/models`, Linux: `~/.local/share/LYNX/models`);
  delete it to free the space, it is downloaded again (after asking) the next time you extract stems.
  It also registers the `.lynx` file type for the current user (`HKEY_CURRENT_USER\Software\Classes`) so project
  files open in LYNX SHARE.
  The Microsoft Store version keeps that folder in its own app-data folder instead
  (`%LOCALAPPDATA%\Packages\<LYNX package>\LocalCache\Roaming\LYNX`, removed when the app is uninstalled) and
  registers no file types itself (Windows does, from the package).
- **Crash logs** are written to local files (`autosave\crash *.txt`, `hang *.txt`, `crash-history.log`).

## Update check (on by default, chosen on the first start, switchable)

On the very first start the welcome card ("Where are you coming from?") shows *Check for updates automatically*
(ticked) on its bottom row; nothing is asked before you answered the card: any choice, *Skip*, ✕ or Esc applies the
box as it is shown, and *More setup* carries it into the setup wizard (*Finish*). From then on, a few seconds after it starts,
LYNX SHARE asks GitHub's public API for the list of LYNX SHARE releases
(`https://api.github.com/repos/Ka1-S/LYNX-SHARE/releases`) and compares the newest version number with its own. If a
newer version exists, a bar under the toolbar says so (*What's new*, *Update*, and ✕ to skip that version). The list
is kept for three hours (`update-cache.json` in the settings folder), so LYNX SHARE asks at most once every few hours;
*Help › Check for updates…* asks at any time.

- **What is sent:** an ordinary HTTPS request for that public list, with the user agent `LYNX-SHARE/<version>`. No
  identifier, no settings, no project, plugin or system information. GitHub sees your IP address, as for any visit to
  a web page; GitHub's privacy statement applies to it. LYNX SHARE's own server is not involved.
- **Turning it off:** *Settings › General › Updates › Check for updates automatically*. Off, LYNX SHARE never connects
  for updates unless you choose *Help › Check for updates…*. The choice is kept in `updates.txt` in the settings folder
  (with the version you skipped, if any).
- **Updating** happens only when you click *Update*: the new release file comes from GitHub and is checked against the
  release's `SHA256SUMS.txt` before it is used; since 0.1.35 that `SHA256SUMS.txt` must also carry a valid signature
  (`SHA256SUMS.txt.minisig`, made with the LYNX SHARE release key whose public half is built into the app), or nothing
  is installed. The signature check runs on your computer; the signature file comes from the same GitHub release. The Windows installer version then installs it over itself (after
  asking to save your project) and starts again; the portable and macOS versions replace the
  program's own files beside themselves and start again, or save the file to your Downloads folder when they can't write
  there; the Linux AppImage updates itself through AppImageUpdate when it is installed; the Linux .tar.gz opens the
  release page.
- **Going back** (*Help › Go back to …*, *Settings › General › Updates*) happens only when you choose it: the same
  release list and the earlier release's file come from GitHub, checked against its `SHA256SUMS.txt` like an update.
  `updates.txt` remembers the version an update replaced (to offer it) and, after going back, the version you left
  (so the automatic check does not offer it again at once). Nothing else is sent or kept.
- **The Microsoft Store version never checks:** the Store updates it, so it has no update check and no *Update*
  button.

## Crash reports (opt-in)

After LYNX SHARE closed unexpectedly (a crash or a freeze), the next start asks **"Send the report to help fix it?"**:
*Send*, *Show what will be sent* (the exact text), *Don't send*, and *Report on GitHub instead* (opens GitHub's issue
form prefilled; you attach the files yourself). **Help › Report a problem…** sends one by hand, with an optional
description and an optional e-mail address (only if you want an answer). **Settings › General › Crash reports**:
*Ask* (default), *Always send*, *Never send*.

A report contains: a random report id, the LYNX SHARE version / build / commit, the operating system and its version, the
CPU, the graphics cards and their driver versions, the screen size and scaling, the audio driver / device / sample
rate / buffer size, the crash or freeze file (where in the program it stopped), the session's last 60 steps, the
names, vendors, formats and versions of the third-party plugins loaded in that session, and the "GPU rendering" and
plugin sandbox settings.

It does **not** contain: audio, projects or samples, your computer's name, your user name (every path shows `<user>`
instead), file and folder names of projects and samples (only their extension, e.g. `<file>.flp`, unless you tick
"include file names"), or your IP address. The server keeps no IP address: to limit abuse it counts reports per day
under a salted hash of the address that is deleted the next day. Reports are stored on lynx-share.com's server
outside the website (not reachable from the web), read only by the LYNX SHARE maintainer, and used only to fix bugs.

A report that could not be sent (offline) is tried once more at the next start, then deleted. The ids of sent reports
are listed in `crash-reports\sent.log` in LYNX SHARE's settings folder. To have a report deleted, open an issue with its id
at <https://github.com/Ka1-S/LYNX-SHARE/issues>.

## Session counter (opt-in, off by default)

To measure how often LYNX SHARE crashes (the share of sessions that end cleanly, per version and system), you can switch
on **Settings › General › Crash reports › Count sessions (anonymous, helps measure stability)**. It is **off** unless
you switch it on. When it is on, each session that started with the switch on sends **one** small message to
`https://api.lynx-share.com/v1/session` when it ends (a normal quit), or at the next start when it ended unexpectedly.
The message has exactly these six fields and nothing else:

| Field | Values |
|---|---|
| `schema` | `1` (the format of the message) |
| `version` | LYNX SHARE's version number, e.g. `0.1.35` (a development build sends `other`) |
| `os` | `windows`, `macos` or `linux` (the family only, no version) |
| `arch` | `x86_64` or `arm64` |
| `ended` | `clean` (you quit), `crash`, `hang` (it froze) or `unclean` (it stopped without a word: killed, power loss) |
| `minutes` | how long the session lasted, as a range: `0-5`, `5-30`, `30-120` or `120+` |

There is **no ID of any kind** (no machine, installation, session or user id), no time stamp (the server counts per
day), no file names, projects, plugins or settings. The server does not store your IP address or any other request
data: it only adds 1 to the count of that day and those six values. To limit abuse it counts messages per address for
an hour under a salted hash kept in memory only, never written and never next to a count; its access log has no
addresses. Nothing is sent in offline mode, and nothing about a session from before you switched it on: turning it
off deletes the markers of the sessions it was counting at once. The code: `src/core/SessionCounter.h`,
`src/ui/SessionCounter.cpp` and `server/app/lynx_session.py`.

## Cloud copies (opt-in, off by default)

**Settings › General › Backup › Cloud copies of projects (encrypted, kept 14 days)** keeps a temporary copy of each
saved project file on LYNX SHARE's own server, to restore it on this or another computer (*File › Versions... › Cloud
copies...*). It is **off** unless you switch it on.

- **What is sent:** only the `.lynx` project file itself, packed and encrypted, after a save of yours (not autosaves, not
  samples or other files), at most once every 5 minutes per project. A copy not sent yet when you quit is sent at the
  next start. Nothing is sent while the switch is off or in offline mode.
- **Encrypted on your computer:** switching it on makes a **recovery code** (`LYNXC-` and 26 letters and digits) that you
  write down or store. Everything LYNX SHARE sends is locked with a key made from that code on your computer
  (XChaCha20-Poly1305 with a key derived by Argon2id and BLAKE2b, Monocypher). The code and the key are never sent. The
  project's name, its folder and its contents are inside the locked part.
- **What the server keeps:** an account id and a token check value made from your code (neither can be turned back into
  the code or the key), and per copy a random-looking project id, a copy id, its sizes, when it was sent and when it
  will be deleted, and the locked data. No name, no e-mail, no account sign-up. Your IP address is not stored: to limit
  abuse the server counts requests per address under a salted hash kept in memory only; its access log has no
  addresses. The cloud copies are not in the server's own daily backups.
- **How long:** each copy is deleted 14 days after it was sent; a project keeps its newest 10 copies; all copies of one
  code together may use 200 MB. *Delete* and *Delete all my cloud copies...* in the Cloud copies window delete them from
  the server at once. An account with no copies is forgotten after 14 days.
- **If you lose the recovery code, the copies cannot be read by anyone, including LYNX SHARE's maintainer.** It is kept
  on this computer in `cloud-copies-secret.txt` in LYNX SHARE's settings folder, with the paths of the projects whose
  copy still waits to be sent (readable only by your user on Linux and macOS; never part of *Settings › Export
  settings...*). Whoever can read that file, or has the code, can read and
  delete your cloud copies.

The code: `src/core/CloudCrypto.cpp`, `src/ui/CloudCopies.cpp` and `server/app/lynx_cloud.py`.

## Third-party plugins

VST3 and CLAP plugins that **you** load are separate programs from other vendors. They run inside LYNX SHARE (or its
sandbox process) with your permissions and may do things LYNX SHARE does not, including network access. Their behaviour is
governed by their own privacy policies.

## Website

The website [lynx-share.com](https://lynx-share.com) is a static page (plus the crash-report endpoint above). It asks the GitHub API for the latest release
so that its download buttons point to it, and remembers your language choice in your browser's local storage. It sets
no cookies and runs no analytics.

## Contact

Questions: open an issue at <https://github.com/Ka1-S/LYNX-SHARE/issues>.
