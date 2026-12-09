---
title: Several projects at once
summary: Open another project in a window of its own, switch between windows, and choose the one that plays.
status: full
---
FL Studio opens one project at a time. LYNX SHARE can keep several open side by side, for example to copy a part from an old song into a new one. Each project has its own window.

## Open a second project

1. Choose `File › Open in new window`.
2. Pick `Open...` for a file, `Start-up project` for a fresh one, or one of your recent projects.
3. A second LYNX SHARE window opens with that project. The first stays as it is.

Each window is a separate program. If one of them crashes, the others keep running. Closing one does not close the rest.

## Switch between windows

When more than one window is open, a `Window` menu appears before `Help`. It lists the open windows by project name, with `(this window)` on the current one. Click a name to bring that window to the front. A project that is playing through a device says so beside its name.

`Open in new window...` is in this menu too.

## Only one window plays

An audio device can be used by one program at a time, so only one window plays. In the others, a bar says `<device> plays in another LYNX SHARE window (<project>): only one program can use this audio device at a time.`

To hear another project:

1. Click `Make this window the one that plays` on the bar, or choose it in the `Window` menu.
2. The window that was playing lets the device go, and this one takes it.

If the other window is recording or rendering, it refuses and a hint says so. Try again when it is done. When the window that played is closed, the next one that wants the device takes it.

## Copy between windows

Copy and paste go through the system clipboard, so you can copy notes, clips or channels in one window and paste them in the other.

## Good to know

- Do not open the same project file in two windows. Both can save, and the last save wins.
- Double-clicking a `.lynx` file in your file manager while LYNX SHARE runs opens another window on Windows and Linux. On macOS, the file opens in the window that is already running.

## Related

- [Audio setup](/wiki/audio-setup/)
- [Install](/wiki/install/)
- [Online sessions](/wiki/online-sessions/)
