---
title: Audio setup
summary: Choose the audio driver, device, buffer size and sample rate.
status: full
---
![The Audio page of the Settings window, with no output device chosen yet](/assets/img/wiki/settings-audio.webp)

The Audio page of the Settings window chooses where the sound goes and where recordings come from. Open it with `Options › Audio settings...`. The setup wizard (`Options › Setup wizard (language, audio, plugin folders)...`) also tests the audio output.

## Get sound out

1. Open `Options › Audio settings...`.
2. Pick a `Driver`. The note under the box says what that driver is good for.
3. Pick an `Output device`.
4. Click `Play a test sound`.
5. Read the `Status` section. It shows the driver that is running, the sample rate and the output latency, or `No audio device is open: choose an output device.`

## Drivers

The `Driver` box lists the driver types of your system.

| System | Driver | What it does |
|---|---|---|
| Windows | Windows Audio (shared) | Other programs keep their sound. Windows mixes all programs in fixed steps, so the buffer cannot go below that step |
| Windows | Windows Audio (shared, low-latency period) | Shared, but asks Windows for a shorter mixing period. Only some drivers support it |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE uses the device alone. Other programs go silent while it plays |
| Windows | DirectSound (legacy) | Old Windows audio path with high latency. For when the others fail |
| Windows | ASIO | Low-latency drivers. A manufacturer's ASIO driver works with its own device |
| Windows | LYNX ASIO (built in) | LYNX SHARE's own ASIO driver, for any device, playback and recording. `Driver settings...` chooses shared or exclusive mode and the devices |
| macOS | Core Audio | The system's own audio, shared with other programs |
| Linux | PipeWire (native) | LYNX SHARE talks to PipeWire directly. `System default` follows the output chosen in the system's sound settings |
| Linux | JACK / PipeWire | For a running JACK server, or PipeWire with `pipewire-jack` |
| Linux | ALSA | Talks to the sound card. `default` or `pipewire` share the device, a `hw:` device takes the card for LYNX SHARE alone |

On Linux the first start opens the first of PipeWire, JACK and ALSA that has devices. A saved choice is kept.

`JACK / PipeWire` needs a running JACK server (jackd or jackdbus), or PipeWire with `pipewire-jack`. Pick `ALSA` and a `hw:` device for the lowest latency straight to the sound card. The Linux guide, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), has the details: the real-time priority setup, the Flatpak note (it has no standalone JACK client) and how LYNX SHARE shows in PipeWire's tools.

## The settings on the page

| Setting | What it does |
|---|---|
| `Driver` | The driver type, from the table above |
| `Output device` | Where the Master plays |
| `Input device` | The source for audio recording and for Mixer insert inputs. `(none)` by default |
| `Sample rate` | The rates the device offers |
| `Buffer size` | The sizes the device offers, each with its latency in milliseconds. Smaller buffers answer faster when you play. Larger ones give the CPU more room, with fewer clicks |
| `Driver settings...` | Opens the driver's own window (ASIO drivers) |
| `Play a test sound` | Plays a test sound through the output device |
| `Record input audio` | Records the first two input channels into a new insert when no insert is armed |
| `File format` | Recordings are WAV 24-bit or WAV 32-bit float, at the device's sample rate |
| `Measure the round trip` | Plays 8 clicks from the `Ping output` to the `Ping input` through a cable or loopback, and measures the delay so takes land where you played them. When the clicks come back too quietly (a headphone output turned almost down, for example), a quiet noise follows for 3 seconds and the delay is found from it |
| `Measure again whenever the device opens` | For a loopback that stays connected: the round trip can change a little each time a driver starts, so the measurement runs again a second after the device opens. Off by default, because it plays the clicks on the ping output |
| `Fine adjust (samples)` | Moves every new take. Positive is earlier on the Playlist |
| `Metronome track` | The Mixer track the metronome plays through. `---` is the Master. The click is never in an export |
| `Play truncated notes on transport` | Plays notes that cross the start position |
| `Reset plugins on transport` | Clears the effects' tails when playback starts or jumps |

## Render ahead

`Render ahead (lower CPU at small buffers)` is on by default. It is in the `CPU` section of the Audio page, with `Smart disable` and the multithreaded options. It is a LYNX SHARE extra, not a setting of FL Studio.

A small buffer is good for playing, but it leaves the computer very little time for each piece of sound. A heavy project can then crackle, even though its average load is low. Render ahead gives the slow parts more room.

With it on, the parts of the project that nobody plays live are rendered a little earlier, on another thread, and put in a waiting line. The audio callback, the code the sound device calls, then only has to play the live part and mix in what is ready. The sound is the same bit for bit as without it. It only changes when the work is done.

Some things always stay real-time, so you hear them at once:

- inserts with an audio input, a hardware output or a hardware insert, and inserts that are recording
- the channels you are playing: the selected channels, the notes from a MIDI keyboard, anything you just played
- the Master and everything the live parts feed, such as sends
- the metronome and the plugin windows that show live meters

For the rest, a change made while it plays is heard a little late: a knob move, a fader move, a note you edit in a pattern, or a plugin's own window. At most about 25 ms. While you keep turning a knob, the delay shrinks to about one buffer, and it grows back a quarter of a second after you stop.

Stopping or jumping around the song throws away what was rendered ahead. Offline exports never use render ahead.

Turn it off if you need an edit to be heard in the same instant at a large buffer, or if you want to test something against the plain real-time path. If your project already runs well at your buffer size, you will not see a difference.

There is no on-screen mark yet that shows when render ahead is working.

## When there is no sound

- Look at `Status` first. If no device is open, choose an output device.
- Try another driver. On Windows, `Windows Audio (shared)` lets other programs keep their sound, and `DirectSound (legacy)` is there for when the others fail.
- Check the Master fader in the [Mixer](/wiki/mixer/) and the `MASTER` knob in the toolbar.
- In Pattern mode only the current pattern plays. If it is empty you hear nothing. Press `L` for Song mode.
- On Linux, if the sound breaks up, `Status` shows whether the audio thread got real-time priority. [Troubleshooting](/wiki/troubleshooting/) has the fix.

## If the audio device stops

An audio interface can disappear in the middle of a session: a USB cable comes out, a driver restarts or the system removes the device. LYNX SHARE watches for this and does not leave you guessing.

What happens:

1. LYNX SHARE shows a notice, `The audio device {name} stopped`, with the name of the device.
2. If you were recording, the recording stops and the take is kept. The notice says so: `Recording stopped and the take is kept.` What reached the file before the device went away is in the take.
3. The system may switch to its default output meanwhile. LYNX SHARE does not treat that as your choice.
4. When the device is listed again, LYNX SHARE opens it again with the driver, sample rate and buffer size it had. It tries about every 2 seconds and gives up after about 20 seconds. A second notice says `{name} is back: LYNX SHARE uses it again`.

If you choose another device yourself in `Options › Audio settings...` while the first is gone, that choice stays. LYNX SHARE does not switch back by itself.

If it does not reopen on its own:

- Check that the device shows in `Output device`. Pick it again and click `Play a test sound`.
- Try the cable and another USB port, then `Refresh device list` on the MIDI page for MIDI gear.
- With a driver that needs a restart (after an update, for example), choose the device again after restarting the driver or the computer.

MIDI devices follow the same idea. A keyboard that you plug in later shows up in the `Input devices` list without restarting.

If LYNX SHARE ends while it is opening a device, for example because the driver hangs, the next start notes it after the message about an unexpected end: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Choose the device again in `Options › Audio settings...` when its driver works. [Troubleshooting](/wiki/troubleshooting/) has more.

## Good to know

- ASIO exists only on Windows.
- With `Windows Audio (shared)` the smallest buffer is the system's mixing step. The note under the `Driver` box gives the figure for your device. For lower latency use the exclusive mode or an ASIO driver.
- With PipeWire the buffer goes from 32 to 2048 samples and the sample rate from 44.1 to 192 kHz. If PipeWire keeps its own rate, it resamples LYNX SHARE's stream.
- With PipeWire, when a named device is unplugged LYNX SHARE falls back to `System default` and keeps the buffer size.
- If PipeWire opens the device but never asks LYNX SHARE for audio, a message says so after a second and a half. This happens when no session manager (WirePlumber) is running to connect the streams. Start it, for example with `systemctl --user start wireplumber`, or choose ALSA.
- `Status` also shows the audio CPU load and counts dropouts (buffer underruns). With an input open it shows the input latency and the round trip: the measured one when `Measure the round trip` has a result for this setup, else the driver's figures.
- Drivers often report less delay than there really is. ASIO4ALL with a USB interface leaves out about 4 ms, and `Windows Audio (shared)` can leave out much more. Without a measurement, takes then land that much late. Measure the round trip once per driver, device, sample rate and buffer size with a cable or loopback from an output to an input. Without a loopback nothing can measure it, and the driver's figures are used.
- ASIO4ALL keeps its device choice for every program. If LYNX SHARE is silent with ASIO4ALL, click `Driver settings...` and switch your interface on there.
- On a Mac, to record from one device and play through another (a USB microphone and the built-in speakers, for example), join them into one in Audio MIDI Setup: `+` › `Create Aggregate Device`, tick both devices and turn on `Drift Correction` for the one that is not the clock source. Then pick the aggregate device as `Output device` and `Input device`. Two separate devices keep their own clocks, and over a long take they drift apart, which can click.
- Bluetooth headphones and speakers add a delay of their own, often 100 to 300 ms, that the driver does not report, and many headsets switch to a low-quality mode while their microphone is open. Record and play live through wired headphones or your interface's output; Bluetooth is fine for listening back.
- You can list the drivers and devices without opening the window. See `--devices` in [Command line](/wiki/command-line/).

## Coming from FL Studio: its buffer options

FL Studio's audio settings have four buffer switches. LYNX SHARE has none of them, for these reasons:

| FL Studio | In LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Always on: LYNX SHARE mixes inside the driver's buffer switch |
| `Triple buffer` (ASIO) | Use `Render ahead (lower CPU at small buffers)` (on by default) or a larger buffer. Both keep clicks away near full CPU |
| `Use hardware buffer` (Primary Sound Driver) | Windows has not mixed DirectSound in hardware since Vista |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` and ASIO already run in 32-bit float. `DirectSound (legacy)` stays 16-bit |

## Related

- [Settings](/wiki/settings/)
- [Recording](/wiki/recording/)
- [MIDI controllers](/wiki/midi-controllers/)
- [Troubleshooting](/wiki/troubleshooting/)
- [Performance tips](/wiki/performance-tips/)
- [Send to outboard gear](/wiki/hardware-outputs/)
