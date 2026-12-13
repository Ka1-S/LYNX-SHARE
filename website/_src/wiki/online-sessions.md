---
title: Online sessions
summary: Work on one project with up to three other people, by package or live.
status: full
---
There are two ways to work on a project with other people, and both are under `File › Online session`. A package is a file you send to a friend, who sends a part back. It needs no network, account or server. A live session connects everyone over the internet through the LYNX SHARE relay, and every change reaches everyone. Up to 4 people take part in one project, you included.

## Send a project to a friend

![Send project](/assets/img/wiki/session-send.webp)

1. Open the project and choose `File › Online session › Send project...`.
2. Type your name and your friend's name.
3. Choose what your friend keeps when the session ends: `Only their own part (recommended)` or `A full copy of the project`.
4. Save the `.lynxpack` file.
5. Send the file any way you like: e-mail, a shared folder, a USB stick.

The package holds the project, every sample and recording it uses, and audio renders ("stand-ins") of the parts that use a third-party plugin. Your friend hears those parts without owning your plugins.

## Record a part and send it back

The friend does this:

1. Open the `.lynxpack` with `File › Open...`. A summary shows who sent it and which mixer inserts and Playlist tracks are yours. Click `Open`.
2. Add your own channels, patterns and audio on your inserts and Playlist tracks. The host's material is left as it is.
3. Choose `File › Online session › Send my part back...` and send the new package to the host.

Each guest gets a color, 20 mixer inserts and 16 Playlist tracks.

## Merge a part

The host does this:

1. Open the project that was sent.
2. Choose `File › Online session › Merge a part...` and pick the package your friend sent back.
3. The friend's channels, patterns, notes, clips and inserts are added in their color. Nothing of yours is changed.

Merging is one undo step. A newer part from the same friend replaces the earlier one.

## Start or join a live session

![Start live session](/assets/img/wiki/session-start.webp)

The host starts the session:

1. Open the project and choose `File › Online session › Start live session...`.
2. Type your name.
3. Under `Guests may edit`, choose `Only their own channels, patterns, inserts and rows (recommended)` or `Everything`. Under `When the session ends, guests keep`, choose their own part or a full copy.
4. Click `Start`, then copy the invite code and send it to up to 3 people.
5. When someone asks to join, click `Let them in`.

A guest joins:

1. Choose `File › Online session › Join live session...`.
2. Type your name, paste the invite code and click `Join`.
3. Wait for the host to let you in. The host's project opens.

## During a live session

![Session chat](/assets/img/wiki/session-chat.webp)

The `File › Online session` menu has these commands while a session runs:

| Command | What it does |
|---|---|
| `Session chat...` | Opens the chat. The menu item shows the number of unread messages |
| `Follow the host's transport` | For guests: play, stop and position follow the host |
| `People and permissions...` | For the host: what each person may change, and what each keeps at the end |
| `Share plugins with guests...` | For the host: which of your plugins the guests may use. The menu item shows how many are shared |
| `Show invite code...` | For the host: shows the code again, with a `Copy` button |
| `End live session` | For the host. Everyone leaves, and the code stops working |
| `Leave live session` | For a guest. Your part of the project stays with you |

The chat keeps the last 300 messages. Someone who joins late, or comes back after a dropped connection, gets them from the host. The chat is not saved with the project: when the session ends it is gone, so copy what you want to keep before that.

In `People and permissions...`, each person gets one of four roles: `Their own channels, patterns, inserts and rows`, `Their own parts + tempo and project settings`, `Everything` or `Listen only (no edits)`. Turning a permission off never deletes anything. The fifth choice, `Remove from the session`, takes the person out of the session. By default the session then gets a new invite code for new joins, and the people still in it keep going; `Keep the same code` keeps the old one.

### Chat limits

`Session chat...` is a plain text chat for the people in the session. Its limits:

- One message holds at most 600 bytes. Longer text is cut, never in the middle of a character. Letters such as ä or 例 take more than one byte, so a message in those scripts holds fewer characters.
- Control characters are removed, and spaces and empty lines at the start and the end are dropped.
- Each computer keeps the last 300 lines. A guest who joins late is given the most recent 60.
- Nothing is saved. The chat is not part of the project, and it is gone when the session ends or you leave. Copy anything you want to keep.
- A guest's message goes to the host first and comes back to everyone in the host's order. If you are not connected, the chat says that the message was not sent.

## Plugins the others do not have

A channel or insert whose plugin is not installed on your computer plays a stand-in, and shows an amber `R` badge in the Channel rack and the Mixer.

- In a package, the stand-ins are audio renders made when the package is saved. They follow clips you move, but not edits to the notes of a plugin you do not have. Ask its owner for a new package.
- In a live session, parts that use a plugin someone does not have are rendered by the person who has it and streamed to the others as audio.

## Share your plugins with the guests

In a live session the host can let the guests use plugins that only the host has.

The host does this:

1. Choose `File › Online session › Share plugins with guests...`.
2. Tick the plugins to share. `Search your plugins` narrows the list. Nothing is shared until you tick it.

A guest does this:

1. Open the plugin menu of one of your channels or effect slots. The shared plugins come first, under `On <host>'s computer`.
2. Choose one. Its window lists the plugin's parameters as sliders, with `Search parameters`.
3. Add notes and move the sliders. The window shows `Updating...` while the host's computer renders, then `Up to date`.

- The plugin stays on the host's computer and runs under the host's license. LYNX SHARE never sends the plugin, its files, its presets or its license.
- The guest hears a render that follows the notes and values after a moment. It is not played live, and the guest does not get the plugin's own window.
- While the host is away, the last render plays. Sharing stops when the session ends, and the last render stays.
- A guest with the `Listen only (no edits)` role cannot use shared plugins.
- Some plugin licenses do not allow other people to operate the plugin, even remotely. Check each license before you share.

Cost and limits:

- The host's computer does all the work. It plays each guest's notes through the shared plugin and renders the sound, then sends the audio to the guest. A slow host or a heavy plugin slows the render for everyone who uses it, and it uses CPU on the host while the guests edit.
- A guest's slider moves are collected and written a few times a second, not on every mouse move. The host accepts at most 40 parameter changes per second from each guest, with a short burst of up to 120. Beyond that, changes are refused until the allowance refills, so a very fast sweep may arrive in steps.
- The host can share at most 32 plugins at once. A plugin lists at most 1024 parameters.
- Only notes, automation and parameter values from 0 to 1 travel to the host. A plugin's own saved state, presets and files do not.
- The guest hears a render, so a change is heard after a moment. The editor shows `Played by <host>`, and its status line shows `Updating...` while the host renders.

## What goes over the network

Packages are files. Nothing is uploaded anywhere.

A live session connects only while you are in one. Everything goes through the relay `relay.lynx-share.com`, end-to-end encrypted with a key that comes from the invite code. The relay passes the data on without being able to read it. It sees your IP address, when you were connected and how many bytes went through. The other people in the session see your name, your edits, the samples your part uses and whether you are playing or recording. They do not see your IP address. Details are in the [privacy policy](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Good to know

- `Only their own part` is a courtesy between musicians, not copy protection. The package is a normal zip.
- Everyone in a session should use LYNX SHARE 0.1.33. A guest on 0.1.32 can join and edit, but it plays an insert whose effects are switched off with its effects on, and it does not show pinned tracks or track and insert notes; the 0.1.33 side shows a notice asking to update. In a session hosted on 0.1.32, a 0.1.33 guest's effects switch, pinned tracks and notes do not stay. A guest on 0.1.31.x also keeps its own tempo and project settings, and the host is told so. The package summary warns when the versions differ.
- Not shared in a live session yet: VCAs, the main volume, modulators, the clip grid, grooves, mix snapshots and the Master's look. A change to one of them stays on your computer, and a hint says so the first time.
- A guest whose connection drops reconnects by itself and keeps their edits.
- If the host's LYNX SHARE closes during a session, the next start offers to resume it, and the guests reconnect by themselves.
- If a guest's LYNX SHARE closes during a session, the next start asks whether to go back in. `Go back in` returns you as the same person, with your part and everything you had changed. This works for 12 hours.
- The Linux version can host a live session since 0.1.26.
- In a live session, undo and redo bring back only your own edits.
- Anyone with the invite code can ask to join, but only after the host lets them in.
- In offline mode (`Options › General settings...`, `Offline mode`) LYNX SHARE does not connect, so you cannot start or join a live session. Sending a project as a package still works.

## Related

- [What only LYNX SHARE does: online sessions](/why/#online)
- [File formats](/wiki/file-formats/)
- [Plugins](/wiki/plugins/)
- [Undo and history](/wiki/undo-history/)
- [Troubleshooting](/wiki/troubleshooting/)
- [Several projects at once](/wiki/multi-window/)
