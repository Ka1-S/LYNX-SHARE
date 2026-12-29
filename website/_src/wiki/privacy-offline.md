---
title: Privacy and offline mode
summary: What LYNX SHARE connects to and when, and how to run it with no network at all.
status: full
---
LYNX SHARE has no telemetry, no analytics, no advertising, no account and no licence check. Almost everything stays on your computer. This page lists the few times it connects, and how to stop all of them. The full policy is [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## What LYNX SHARE contacts

| What | Where | When | How to turn it off |
|---|---|---|---|
| Update check | GitHub's public release list | A few seconds after start, at most every three hours, and only if you left it on in the welcome card | `Options › General settings...`, clear `Check for updates automatically` |
| Update download, `Go back to...` | The project's releases on GitHub | Only when you click | Do not click |
| Crash report | `lynx-share.com` | Only when you click `Send`, or chose `Always send` | `Options › General settings...`, `Crash reports`, `Never send` |
| Stem model | Hugging Face | Once, only after you choose `Extract stems from sample` and agree to the download. Your audio is not uploaded | Do not agree |
| Live session | `relay.lynx-share.com` | Only while you are in a live session. It is end-to-end encrypted, and the relay cannot read it | Leave the session |
| Cloud copies | `api.lynx-share.com` | Only if you switched on `Cloud copies of projects`: after you save a project, and when you open the Cloud copies window. Encrypted on your computer with your recovery code; the server cannot read them | `Options › General settings...`, `Backup`, clear `Cloud copies of projects` |

A package (`Send project...`, `Merge a part...`) is a file and uses no network. The `Remote control` option listens only on your own computer (`127.0.0.1`), and the plugin scan and sandbox are local.

Links in the `Help` menu, in the Support window, in `Project info` and the translation link open your web browser only when you click them. The browser, not LYNX SHARE, then makes the connection.

Third-party plugins are other programs. They may check licences or open preset stores by themselves, also while they are scanned. LYNX SHARE cannot stop that from inside.

## Run offline

For a computer with no network, or a packager's sandbox, set the offline mode. It stays on whatever the settings say.

- Set the environment variable `LYNX_OFFLINE=1` (`true`, `yes` and `on` also work), or
- start the program with `--offline`, for example `LYNX.exe --offline`.

Then LYNX SHARE opens no network connection of its own:

- the update check does not run, and `Update` and `Go back to...` say that the program is offline;
- `Start live session...` and `Join live session...` are greyed out with a note;
- a crash report is never sent. It waits in the settings folder and goes later, if the mode is off and you agree;
- the stem model is not downloaded. If it is already installed, it works as usual. To use it offline, copy the file into the models folder.

`Send project...` and `Merge a part...` still work. The mode changes no setting: without the variable, the same installation behaves as before. There is no switch for it in Settings. LYNX SHARE does not start or stop it for you.

Without the mode, LYNX SHARE also starts and works fully with no network. Nothing waits for it at start-up, and a failed update check is silent.

## Related

- [Updates, channels and going back](/wiki/updates/)
- [Online sessions](/wiki/online-sessions/)
- [Command line](/wiki/command-line/)
- [Support the project](/wiki/support/)
