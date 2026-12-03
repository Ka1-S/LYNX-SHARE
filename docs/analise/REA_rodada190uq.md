# Round 190uq: Simple layout double-click, the "+" row, Add menu, and the empty song in Song mode

Discord, #general, 2026-12-03 (sidthenugget, LYNX SHARE 0.1.32), and round 190un's finding.

## 1. Double-click on a clip opens an empty Piano roll or the wrong clip (Simple layout)

**Reported:** "double clicking a clip doesn't always open the correct clip in the piano roll ... I think this is caused
when a different track is selected vs the clip your clicking but by the end you can still see an empty piano roll", then
"the piano track keeps referring to the bass instrument" and "turns out the Track mode had wrong channels assigned to
them". His video (`dsid/v.mp4`, 26 s; frames in `shots/before/`): the Piano 2 track is selected and its clip shows in the
dock's Editor tab. A double-click on the Piano track's clip "bass 2 · clip 1" opens the Piano roll **in its own window**
on the instrument "bass #2", empty, and the dock says "The Piano roll is open in its own window". Later, with the Piano
track selected, the Editor tab shows "Notes of bass 2 · clip 1" on the instrument "Piano", empty, while the clip in the
Playlist shows notes.

**Cause (code, reproduced by `--round190uqtest` before the fix):**
- `PlaylistComponent::openClipSource`: the Simple layout opens the dock only when `trackonly::pianoRollChannelOf` gives the
  track's channel, which needs **all** the clip's notes to be the track's instrument's (round 190qp). A clip whose notes are
  another channel's (his tracks pointed at other instruments) fell through to the Pattern layout's rule:
  `onOpenPianoRoll`, the Piano roll **panel** (a window), on the channel selected for the other track.
- `SimpleDock` › Editor (`EditorPage::update`) set the selected channel to the **track's** channel on every refresh, so the
  docked roll showed the track's instrument over a clip that plays another one: empty.
- `MainComponent::dockPianoRoll` scrolled to the notes only when the roll was first docked; another clip docked later kept
  the last clip's scroll (a clip whose notes sit elsewhere looked empty).
- The Clip-launch layout's Clip page (`DetailView::ClipPage::update`) docked the clip's pattern without selecting any
  channel: the roll showed the channel of the track picked before.

**Fix:** `trackonly::notesChannelOf` (core/TrackOnly.h): the track's instrument when the clip has notes of it or none, else
the channel holding most of its notes. Simple: `PlaylistComponent::simpleClipChannel` opens the dock on any clip of an
Instrument / Sampler track, on that channel; the Editor tab keeps it. The docked roll scrolls to the notes when another
pattern or channel is docked. Clip-launch: the Clip page selects that channel for the slot's (or the Arrangement clip's)
track. **Pattern layout: unchanged** (FL's rule: the Piano roll on the selected channel, or the first channel with notes).

Not found: how his tracks' modes came to point at other channels. `Song::removeChannel` renumbers the tracks' channels;
moved clips follow their track since round 190re. The reply asks him for the steps.

## 2. The Simple layout's "+" row, the top "+ Add track", and Add ›

**Reported:** the "+ / Drop a loop, audio or MIDI file here" row "stays after adding a track"; "since that + button is an
actual track i think it creates this ghost track" (video `13-41-08.mp4`: a clip dragged from track 1 to 2 to 3 leaves a
blank row 2); he likes the + in the track list; "+ Add track could be removed?"; "the Add button in the main menu doesn't
add a new track, but it is added to the channel rack".

**BandLab Studio (web, round bandlab182d, live 2026-11-08; `shots/ref/bandlab-*.jpg`):** "+ Add Track" sits at the top of
the track column and opens the New Track list; the timeline keeps a **permanent** dashed "Drop a loop or an
audio/MIDI/video file" zone under the last track; the track column has no "+" of its own (that is FL Studio Mobile's add
button). BandLab has no main "Add" menu.

**Cause of the ghost:** the "+" row was `simpletracks::nextEmptyTrack`, the first empty track. A clip on row 3 with row 2
empty put the "+" row on row 2, between the tracks; since round 190qu the strip and the "+" are hidden once there is a
track, so that row painted as a blank header.

**Decisions (reversible, recommended option taken):**
- The round **+** stays under the **last** track (`simpletracks::appendTrack`) in every project, and `simpletracks::addTrack`
  adds there (BandLab adds under the last track). A hole between tracks is an ordinary empty track row.
- The dashed **drop strip**: only in an empty project, as round 190qu decided on his earlier request; BandLab's permanent
  strip stays one switch away (Settings › LYNX extras › "Show the drop strip under the tracks when the project has
  tracks"). Files can be dropped under the tracks either way.
- The top **"+ Add track"** stays: it is BandLab's own control in BandLab's place, and the round + scrolls out of view on a
  long project (add, never remove).
- **Add ›** in the Simple layout: a "Track" section with "Add track..." (the New-track chooser) and the sound list, each
  sound making a new Instrument track (a sample: Sampler) as the chooser's Instrument tile does; the "Other" section
  (Automation for last tweaked parameter, Pattern, Plugin manager...) stays. The Pattern and Clip-launch layouts keep FL's
  Channel section.

## 3. An empty song in Song mode

**Found by round 190un:** with nothing in the Playlist, Song mode looped every bar, and that jump ended every voice (a
launched Clip-launch clip stopped at the loop point).

**FL Studio 2026 (live, 12-03, GUI + FL locks, idle gate, safeinput per batch; no audio recorded; FL closed by PID):** new
empty project, SONG mode, Play: the song position goes 1:01:00 → 1:07 → 1:12 → 1:16 → **1:04** → 1:08 → 1:12 → 1:01 ...: it
**loops one bar** (`shots/ref/fl-empty-song-mode-position-loops-1-bar.png`).

**Ableton Live 12.4 Trial (live, 12-03, same gates; the trial box answered OK; Live closed by PID):** empty set,
Arrangement, Loop off, Play: 1.1.1 → 1.2.3 → 2.1.2 → 2.3.4 → 3.2.3 → 4.1.1 → 4.3.3: the position **runs on**
(`shots/ref/live-empty-arrangement-position-runs-on.png`). Session clips play on their own clock (Live manual, Session
View); nothing wraps them.

**Cause:** `Song::songLength()` of an empty song is the current pattern's length (≥ 1 bar); `transport.songEnd` made the
audio thread wrap there, and `RackRenderer` treats a backwards jump as a seek: `allNotesOff` on every instrument.

**Fix:** core/SongWrap.h: while nothing is arranged (no Playlist clip, Pattern Block or video clip) `transport.songEnd` is 0,
so the transport runs on and nothing is cut. `AudioEngine::songPlayheadTicks` keeps each layout's look: the Pattern and
Simple layouts show FL's one looping bar (the position modulo the song length, as Pattern mode already does), the
Clip-launch layout shows the position running on, as Live. An arranged song still loops at its end, as FL does.

Not changed: the position hosted plugins see in an empty Song mode still loops the bar in every layout (FL's); in the
Clip-launch layout an **arranged** song still loops at its end (FL's Song mode), where Live plays on past the end.
