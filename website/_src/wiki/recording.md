---
title: Recording
summary: Record audio from an input, notes from a keyboard, and the controls you move.
status: full
glyph: tb.record
---
![The Recording window asks what to record: audio, notes and automation, everything, or audio into the audio editor](/assets/img/wiki/record-dialog.webp)

The record button in the transport, or the `R` key, turns recording on. The first time, a window asks what you want to record. Audio goes to the [Playlist](/wiki/playlist/) as audio clips. Notes go into the current pattern. The controls you move become automation.

## Record a microphone or an instrument

1. Open `Options › Audio settings...` and pick an input device.
2. Open the [Mixer](/wiki/mixer/) (`F9`) and select an empty insert.
3. Click the input box above the insert's effect slots and choose an input. Stereo pairs come first, single channels are marked `(mono)`.
4. Click the record arm button next to the input box, or the dot in the row of icons under the insert's strip.
5. Press `R` and choose `Audio, into the Playlist as an audio clip`.
6. Press play if playback did not start by itself, and perform.
7. Press stop. The take is an audio clip on the Playlist.

`Shift+R` does steps 4 to 6 in one key: it arms the selected insert, records audio only and starts playback. Press it again to stop.

An armed insert does not need an input. Without one it records the audio routed into it (samples, instruments, other inserts) at the position chosen in the input box's menu, `Post EQ` by default, so you can bounce an insert to a clip while you listen. With an input too, the take holds the input and the routed audio together, as in FL Studio.

When you choose an input for an insert that records more than that input (other channels sending to it are recorded too), LYNX SHARE asks, as FL Studio does, whether to switch to `External input only`. Answer `Yes` to record the input alone on that insert.

## One-click audio recording

`Tools › One-click audio recording` starts a take in one step, as in FL Studio. It works on the selected mixer insert. With the Master or nothing selected, it takes the first insert with an input, or else a free insert.

| Command | What it does |
|---|---|
| `Into Edison audio editor/recorder` | Puts Edison on the insert, set to record when playback starts, and starts playback. See [Mixer](/wiki/mixer/) |
| `Into playlist as an audio clip` | Switches to Song mode, arms the insert, asks for its input if it has none, and starts recording and playback. Inserts that are already armed record as they are |

## What the Recording window offers

| Choice | What it does |
|---|---|
| `Audio, into the Playlist as an audio clip` | Arms the selected mixer insert and asks for its input if it has none |
| `Notes and automation` | Records notes from a MIDI keyboard or the typing keyboard, and the controls you move |
| `Everything` | Notes, automation, and audio from the armed inserts |
| `Audio, into the audio editor` | Records the input into a new audio editor while the song plays |

Tick `Don't ask again` to keep your choice. After that, right-click the record button for the recording filter: `Automation`, `Notes`, `Audio`, `Clips`, and `Ask what to record when recording starts` to bring the window back.

## The input box of an insert

![The Mixer with insert 3 armed and its input box set to inputs 1 and 2](/assets/img/wiki/mixer-input.webp)

| Setting | What it does |
|---|---|
| `Audio input source` | The device input this insert plays and records, or `(none)` |
| `Record` | Where the take is tapped: `External input only`, `External and mixer input`, `Post effects`, `Post EQ`, `Post level and panning` or `Post track` |
| `Also record the dry input as a second take (LYNX)` | Keeps the unprocessed input next to a processed take |
| `Monitor external input` | `Off`, `When armed`, `Auto (when armed, not while playing back)` or `On` |
| `Record safe (can't be armed)` | Protects the insert from being armed by accident |

## Recording notes

Notes come from a MIDI keyboard, the typing keyboard (`Ctrl+T`) or the touch keyboard, and go to the selected channels in the current pattern. See [MIDI controllers](/wiki/midi-controllers/).

- `Blend recorded notes` (`Ctrl+B`) decides between overdub and replace. On, new notes join the pattern's notes. Off, the old notes of a recorded channel are cleared.
- `Quantize recorded notes to the global snap` is in the recording options.
- `Step edit` (`Ctrl+E`) works while stopped: each note you play goes into the pattern one snap step after the other. As in FL Studio, `Numpad *` skips a step (a rest) and `Numpad /` goes back one. Hold a note and press `Numpad *` to make it a step longer each time. The sustain pedal skips a step too. See [Step edit](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `Capture MIDI` (`Ctrl+Shift+Alt+R`) puts the notes you just played into the pattern, even though recording was off. See [Capture what you just played](#capture-what-you-just-played).
- The sustain pedal (CC 64) and the sostenuto pedal (CC 66) hold the notes you play, and a recorded note lasts until the pedal comes up. A Layer channel passes the pedal on to its channels. With `Foot pedal controls note off` off in `Options › MIDI settings...`, the pedal goes to the plugins as a controller instead.
- In Song mode, notes recorded into a pattern clip that is longer than its pattern stay where you played them, and the pattern grows. The take is not folded back over the pattern's first bars. With `Stretched pattern clips loop their pattern (LYNX)` on, only notes played over bars that already had notes go into the loop.

Controls you move while recording are written as automation clips in Song mode and as pattern events in Pattern mode. See [Automation](/wiki/automation/).

## Recording options

The options are in `Options › Recording` and in the record button's right-click menu.

| Command | Key | What it does |
|---|---|---|
| `Count-in` | `Ctrl+P` | Off, 1 bar, 2 bars or 4 bars of metronome before recording starts. `Ctrl+P` switches between off and the length you chose last. The choice is kept when you close the program; a new install starts with 1 bar, as FL Studio does |
| `Metronome` | `Ctrl+M` | Click while playing |
| `Wait for the first note to start` | `Ctrl+I` | Recording waits until you play |
| `Loop record` | none | Recording loops instead of running on |
| `Audio: punch in/out on the loop region` | none | Plays through the loop region and keeps only the audio inside it |
| `Audio: pre-roll` and `post-roll` | none | Off, 1, 2 or 4 bars played before the punch-in and after the punch-out |
| `Recording starts playback` | none | Turning recording on also presses play |
| `Disarm the inserts when recording stops` | none | Armed inserts are released after each take |

`Low latency while recording` is in the record button's right-click menu and in the Mixer's insert menu under `Disk recording`. It is off by default. While an insert with an input is armed, or its monitoring is `On`, the effects that add latency on its way to the Master are bypassed. This changes only what you hear: an insert keeps all its effects when the take is tapped after them, for example with `Post effects`. The effects come back when the insert is disarmed.

`Line up recordings with the audio latency` (FL Studio: Latency compensation) is in the same `Disk recording` menu and is on by default, as in FL Studio. It moves each take back by the audio device's round trip, the `Fine adjust (samples)` value of the audio settings and the plugins' delay compensation. Turn it off to keep the takes where they were recorded.

`Tools › Cancel recording` throws away what the current recording pass wrote (its notes, automation and audio takes) and turns recording off. Playback goes on and the armed inserts stay armed.

## Recording into clip slots

In the [Clip-launch layout](/wiki/layouts/), takes can go into the clip grid instead of the Playlist, as in Ableton Live.

- Arm a track with its arm button in the Session mixer. Its empty slots then show a round record button in place of the stop square. Click one to record into that slot.
- `Session Record`, under the grid, records the armed tracks into the selected scene. While their clips play, new notes are added to them (overdub).
- `Fixed recording length`, in the menu of an empty slot, ends a recording into a slot after 1 or more bars, and the clip plays on. `Off` records until you stop.

## Loop recording and takes

With `Loop record` on, recording loops over the loop region in Song mode, or over the pattern in Pattern mode. With it off, recording plays straight on.

Each pass of an audio loop recording lands on the next free Playlist track, and the tracks form a group. Two switches in the Mixer's `Disk recording` menu decide this, both on by default as in FL Studio: `Group loop recorded takes` puts the later passes in the first pass's group, and `Auto name playlist tracks` gives them the first pass's track name and color. They apply while `Auto-create audio clip` is on. `Blend recorded notes` decides what plays after you stop: off mutes every pass, on plays them all. Right-click a track of the group and choose `Comp these takes` to build one take out of the passes. `After loop recording, only the last pass plays` in the recording options goes back to a single track.

## Click and count-in

### The metronome

The metronome button in the toolbar (or `Ctrl+M`) clicks on every beat while the song plays. The first beat of each bar sounds two semitones higher.

Right-click the button to pick the sound: `Hi-hat`, `Tick`, `Beep`, `Cowbell` or `Pulse`. If FL Studio is installed, its own click samples are used; otherwise LYNX SHARE plays sounds of the same length and level. The volume is `Options › Metronome volume`. The click is never part of an export or a bounce.

To send the click to headphones only, or through another insert, open `Options › Audio settings...` and set `Metronome track` in the Mixer section. `---` is the Master.

In the Clip-launch layout the same menu also has `Enable Only While Recording`.

There is no accent per beat and no subdivisions yet.

### The count-in

A count-in gives you bars of click before recording starts, so you can feel the tempo.

1. Click the count-in button, or right-click it, and choose `1 bar`, `2 bars` or `4 bars` (or `Off`). `Ctrl+P` switches between off and the last length you chose.
2. Press Record, then Play.
3. The click plays during the count-in even if the metronome is off, then recording starts exactly on the next bar. A 1-bar count-in at 120 BPM in 4/4 is four clicks and 2 seconds.

The length of the count-in is exact to the sample, and the take is placed exactly, so the recorded audio sits on the grid.

### The count-in catch: playing a little early

You often start a hair too soon. With the catch on, a note played just before beat one is moved onto beat one, instead of landing before the start of the song. Notes played during the count-in are not thrown away.

Right-click the record button and open `Notes played just before the start go onto it`:

| Choice | A note up to this long before the start moves onto it |
|---|---|
| `Off (keep their real time)` | nothing moves |
| `1/32 note` | a 1/32 note |
| `1/16 note` | a 1/16 note (default) |
| `1/8 note` | an 1/8 note |
| `1/4 note` | a quarter note |

Earlier notes keep their real place. In Song mode a note played before the song start is dropped. In Pattern mode, an earlier note takes its place in the pattern loop, as if the pattern had played before. A note you hold over the start ends at the loop's end. The catch applies to notes only, not to audio.

## Hear yourself while recording

Monitoring means hearing the input (your microphone or guitar) through the speakers or headphones while you play. Use headphones, or the microphone will hear the speakers.

### Choose when you hear it

Each mixer insert has a monitor setting. Right-click the input box of the insert in the [Mixer](/wiki/mixer/) and look under `Monitor external input`:

| Mode | You hear the input |
|---|---|
| `Off` | never |
| `When armed` | while the insert is armed. This is the default for new inserts |
| `Auto (when armed, not while playing back)` | when the insert is armed and you are recording or stopped, but not while the song plays without recording |
| `On` | always |

The command `Input monitoring on/off (selected mixer track)` switches the selected insert between `On` and its earlier mode. It has no key by default; assign one in [Shortcuts](/wiki/shortcuts/) or run it from the command palette. A hint tells you the new mode. Projects saved before `When armed` became the default keep their `Auto` setting.

If the Master has an input and so does an insert with the same channels, you would hear the input twice. LYNX SHARE warns you when you set that up.

### Keep the delay small

What you hear is the input after it has run through the insert's effects. Effects that need time to work (some compressors, linear-phase EQs, plugins that look ahead) add a delay. Singing through that delay is hard.

Turn on `Low latency while recording (bypasses effects that add latency on armed or monitored inserts)`. It is in the record button's right-click menu and in the Mixer's insert menu under `Disk recording`. It is off by default. While it is on:

- An armed insert, or one with monitoring `On`, skips the effects that add latency, so you hear your input with almost no delay.
- A skipped effect shows an amber light. Hover it and the hint says how many milliseconds it adds.
- The effects come back when you disarm the insert.

This changes what you hear, not what is recorded. If the take is tapped after the effects (for example `Post effects`), the take still has them.

Also lower the buffer size in `Options › Audio settings...` as far as your computer allows; see [Audio setup](/wiki/audio-setup/). LYNX SHARE's low-latency switch is one global switch, not a flag per track as in FL Studio.

## Punch and loop recording

### Punch in and out: fix one phrase

Punching lets you replace one part of a take without touching the rest. Play through the song, and only the audio inside a region is kept.

1. Set the loop region on the [Playlist](/wiki/playlist/) over the part to redo.
2. In the record button's right-click menu, switch on `Audio: punch in/out on the loop region (plays through it, keeps only the region)`. The toolbar's punch button does the same.
3. Optional: set `Audio: pre-roll (plays before the punch-in or the start position)` and `Audio: post-roll (plays after the punch-out, then stops)` to Off, 1, 2 or 4 bars. The pre-roll lets you hear the music before you come in.
4. Arm an insert, then press Record and Play.

The song plays up to the region. The audio clip you get is exactly the region, not a sample more, and recording stops by itself after the post-roll.

The punch points are the loop region's ends; there are no separate punch markers yet.

Punch and loop recording work together: punch the loop region and turn `Loop record` on to get several tries at one phrase; see [Loop recording and takes](#loop-recording-and-takes). The `Count-in` switch also applies; see [Click and count-in](#click-and-count-in).

## Capture what you just played

You noodle on the keyboard, play something great, and realise recording was off. `Capture MIDI` gets it back. LYNX SHARE keeps the notes you play, so they are not lost.

Run it from the `Capture MIDI: the notes just played without recording into the pattern` entry of the record button's right-click menu, or press `Ctrl+Shift+Alt+R`. It works with a MIDI keyboard, the typing keyboard and the touch keyboard.

### Where the notes go

| Layout | The notes go to |
|---|---|
| Pattern and Song mode | the current pattern, where you played them |
| [Clip-launch layout](/wiki/layouts/) with the clip grid showing | the armed track (or the grid's selected track if none is armed). If that track plays a clip, the notes are added to it. Otherwise a new clip starts in the selected scene's slot and launches at once |

A hint says how many notes were captured, or `nothing to capture (play some notes first, without recording)`. One `Ctrl+Z` undoes the whole capture.

### Tempo in the clip grid

If the transport is stopped when you capture in the clip grid, LYNX SHARE reads the tempo from the phrase you played, as Ableton Live does. It needs at least three notes; with fewer, the project tempo stays. In Pattern and Song mode the tempo is never changed.

### Good to know

- `Capture automation` (in the same menu) does the same for knob and fader moves you just made: they become automation.

## Comp the best take

Comping means building one good performance out of several takes. Sing a verse four times, then keep the best line of each pass. LYNX SHARE does this with take lanes, and the result is an ordinary audio track.

### Get the takes on lanes

Record with `Loop record` on (see [Loop recording and takes](#loop-recording-and-takes)). Each pass lands on its own Playlist track, and the tracks form a group. Right-click one of them and choose `Comp these takes`.

A new comp track appears above the group. It plays the last pass to begin with. The group's tracks become take lanes, named like `Vocal (take 1)`, `Vocal (take 2)`, and they are muted: only the comp track plays. The command is grey when the group has no audio or already has a comp.

### Pick pieces: two ways

Use whichever feels better. Both do the same thing.

- **Swipe.** Drag across the body of a clip on a take lane, over the part you like. The range is shown while you drag, and it goes to the comp track when you let go. Hold `Alt` to drag without snapping. The edges of the clip and `Ctrl` keep their usual jobs (resize, copy).
- **Select, then send.** Make a time selection on the Playlist, right-click the take lane and choose `Send the time selection to the comp`. The selected time goes to the comp, whatever lane's clip you click.

Swiping a part of a lane where that take has no audio clears the comp there. Every swipe is one undo step, so `Ctrl+Z` takes back a bad pick.

### Click-free joins

Where the comp switches from one take to another, the two pieces overlap by 5 ms with an equal-power crossfade (the two gains follow a sine and a cosine), so there is no click. If a take has no audio past the switch, the fade is shortened to fit.

### Listen to one take

Each take lane has a small audition button at the left of its track row. Click it and that lane plays instead of the comp. Click it again to go back. Only one lane auditions at a time, and nothing is saved by it.

### Finish

When you are happy, right-click a track of the group and choose `Flatten comp (keeps what plays, removes the take lanes)`. The comp track keeps its clips and the lanes go. Until then you can change your mind.

The comp pieces are plain audio clips, so they save in `.lynx` and `.flp` like any other clip. Writing take lanes back to `.als` is not done yet, so an exported set holds the comp as clips only.

## Where recordings are saved

- A saved project keeps its takes in `Audio/Recorded`, next to the project file.
- An unsaved project records into `LYNX/Recordings` in your Music folder.
- Takes are WAV files at the audio device's sample rate, 16-bit, 24-bit or 32-bit float. The format (`File format`) and the take names are set under `Recording` in `Options › Audio settings...`.
- `Open recordings folder` is in the record button's right-click menu. `File › Delete unused recordings and save...` removes takes the project no longer uses.

## Good to know

- An armed insert without an input records nothing. LYNX SHARE tells you and points to the input box.
- Recording refuses to start when the drive has less than 30 seconds of room, and warns below 10 minutes.
- `Options › Record input audio` records the first two input channels into a new insert when nothing is armed.
- On macOS the system asks for microphone access the first time you record.
- If LYNX SHARE closes while recording, the next start offers to put the recovered takes on the Playlist.

## Related

- [Audio setup](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automation](/wiki/automation/)
- [MIDI controllers](/wiki/midi-controllers/)
- [Troubleshooting](/wiki/troubleshooting/)
- [Play a hardware synth](/wiki/hardware-synth/)
- [Performance tips](/wiki/performance-tips/)
