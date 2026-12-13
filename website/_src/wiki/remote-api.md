---
title: Remote API
summary: Let a script or another program on the same computer read and edit the open project.
status: full
---
The Remote API is a small local interface for scripts, editors and other programs. With it, a program on your computer can read the open project, play and stop, change the tempo, and edit patterns, channels, plugins and the Playlist. It is meant for people who write their own tools. You do not need it to make music.

It is off by default, and it is not the same as the [controller links](/wiki/midi-controllers/) that tie a knob to a MIDI controller.

## Turn it on

1. Open `Options › General settings...`.
2. In the `Remote control` section, tick `Let other apps on this PC control LYNX (Remote API)`.
3. The line under it says `Remote control active — local clients can read and edit this project.`

Clear the box to stop it. The listener then closes and the file that lets programs find it is removed. A program that starts LYNX SHARE for you can set `LYNX_CONTROL_ENABLED=1` instead.

## What is safe about it

- It listens only on `127.0.0.1`, your own computer. Nothing on the network can reach it. See [Privacy and offline mode](/wiki/privacy-offline/).
- A program must prove it knows a secret that LYNX SHARE writes to a private file in the settings folder (`control/connection.json`) every time the listener starts. Only your own user can read that file. Treat it like a password: never paste it into a chat or a prompt.
- A program that edits the project must say which project and which revision it read. If you changed something meanwhile, the edit is refused with the code `changed` and nothing is written.
- Changes are refused while you record or hold the mouse on a control. Most edits of patterns, channels, plugins and the Playlist also need playback to be stopped.
- Each accepted edit is one step in the [undo history](/wiki/undo-history/), so you can undo it.

## For developers

The full description is in [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): the handshake, every operation, the limits and the error codes. `examples/remote_control.py` in the source is a client that uses only the Python standard library. By default it only reads the status.

## Related

- [MIDI controllers](/wiki/midi-controllers/)
- [Settings](/wiki/settings/)
- [Command line](/wiki/command-line/)
