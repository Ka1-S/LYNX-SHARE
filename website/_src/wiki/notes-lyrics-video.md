---
title: Notes, lyrics and video
summary: Notes for the project, a track, an insert, a marker or a clip; the Lyrics panel; and a video on the Playlist to work to.
status: full
---
LYNX SHARE keeps text and pictures with the song: your notes, the words of the song, and a video to work to. All of them are saved in the project.

## Notes

Open the Notes window from the `View` menu. The box at its top picks what the notes belong to: `This project`, the selected Playlist track, the selected Mixer insert, the last marker at or before the playhead, or the selected Playlist clip. The text follows the selection, so each track, insert, marker and clip keeps its own notes.

- `Dock` puts the window beside the Playlist, and `Float` opens it in its own window again.
- The project's notes are the same text as the Lyrics panel and the project's comments. In a `.flp` they are FL Studio's comments.

## Lyrics

`View › Lyrics` opens a panel for the song's words, with sections and a word count. In the Simple layout, the `Lyrics` button in the timeline's title bar opens it. Keep it open while you record to have the words in front of you.

## Video

1. Choose `File › Import › Video file...`. The video goes on a video track in the Playlist.
2. Right-click the video track's header and choose `Open the video window`, or choose `Video window` in the `View` menu. The picture plays in time with the song and follows the play position when you drag it.
3. Right-click the video clip for `Extract the sound to an audio clip`, or drag its edges to trim it. `Alt` while dragging leaves the frame grid.

Below the picture are a frame back, play / stop and a frame on, the timecode and the frame's number. The left and right arrow keys step a frame while the video window has the focus, and the space bar plays as in the main window. The number counts frames from the start of the song at the project's frame rate, also where drop-frame timecode leaves out numbers.

Right-click the video window for `Keep aspect ratio`, `Always on top`, `Full screen` and `Burn-in timecode`. The window comes back at its size and place when you open the project again.

Import uses the system's decoders on Windows and macOS, and needs FFmpeg on Linux. To write the video back with your mix, tick `Video (MP4)` under `Also save` in the export window. That needs FFmpeg on every system. See [Exporting](/wiki/exporting/) and [Troubleshooting](/wiki/troubleshooting/).

## Related

- [Layouts](/wiki/layouts/)
- [File formats](/wiki/file-formats/)
- [Coming from BandLab](/wiki/coming-from-bandlab/)
