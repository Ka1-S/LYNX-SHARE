---
title: Updates, channels and going back
summary: How LYNX SHARE finds a new version, how each kind of install updates, and how to go back to the version before.
status: full
---
LYNX SHARE is updated often. It can tell you when a new version is out, install it, and put the earlier one back if the new one does not suit you. There is no account and no LYNX server in this: the version list comes from the public releases page of the project on GitHub.

## How the check works

The first time you start LYNX SHARE, the welcome card shows `Check for updates automatically`, ticked. Nothing is asked before you answer the card. After that, a few seconds after each start, LYNX SHARE reads the list of releases and compares the newest number with its own. The list is kept for three hours, so the check asks at most once in that time.

When a newer version exists, a bar under the toolbar says `LYNX SHARE <version> is available`. It has `What's new`, an `Update` button (or `Download...`, see below), `Skip this version`, and a close button that hides the bar until the next start. `Help › What's new in this version...` opens the release notes on the website.

To turn the automatic check off, open `Options › General settings...` and clear `Check for updates automatically` in the `Updates` section. `Check now` there and `Help › Check for updates...` ask at any time. If a check fails, only a manual check tells you; the automatic one stays quiet.

## Channels

`Options › General settings...` has two channels under `Updates`. `Stable (final versions only)` offers only final versions. `Beta (test versions too)` also offers test versions, which come sooner and may have more bugs. Until you choose, a test version follows Beta and a final version follows Stable. LYNX SHARE only offers a version with a higher number than yours. A build and its own release are the same version, so 0.1.34 is not offered 0.1.34-beta.

## What `Update` does

| Your build | What happens |
|---|---|
| Windows installer | Downloads the new installer, asks to save your project, installs it and starts again |
| Windows portable zip | From 0.1.36 on: downloads the new version, asks to save your project, replaces the program's files and starts again. Your own files in the folder stay. If the folder can't be written, the zip goes into your Downloads folder |
| macOS | Downloads the new version, asks to save your project, replaces the app and starts again. If the app's folder can't be written, the `.dmg` goes into your Downloads folder |
| Linux AppImage | Updates the AppImage file in place, downloading only what changed when it can |
| Linux `.tar.gz` | `Download...` opens the release page in your browser |
| Microsoft Store | The Store updates it. This build has no check and no update bar |

Every download is checked against the `SHA256SUMS.txt` of its release before it is used. A damaged file is refused. After an AppImage update, the bar offers `Delete the old copy...` and asks first.

## Go back to the earlier version

`Help › Go back to <version>...` (also `Options › General settings...`, `Updates`) installs the version you had before the last update. If LYNX SHARE does not know it, the item reads `Go back to the previous version...` and picks the newest release older than yours.

1. Choose the item. LYNX SHARE says which version it will install.
2. Click `Go back`. Your project is saved first and opened again after the restart.
3. The older version starts. The automatic check does not offer the version you left again at once. `Help › Check for updates...` still does.

Projects saved with the newer version still open in the older one. LYNX SHARE tells you when a project comes from a newer version. If something in it is not known there, use `File › Save a copy for an older LYNX...` before you go back (see [Save, versions and backups](/learn/save-backups/)).

## Offline

With `LYNX_OFFLINE=1` or the `--offline` option, nothing is checked or downloaded. See [Privacy and offline mode](/wiki/privacy-offline/).

## Related

- [Install and update](/wiki/install/)
- [Privacy and offline mode](/wiki/privacy-offline/)
- [Updates](/updates/)
- [Troubleshooting](/wiki/troubleshooting/)
