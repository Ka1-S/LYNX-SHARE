# REA round 190ub — issue #371: recording an armed insert's routed audio without an input device

Issue #371 (esiowry): "In FL Studio it's possible to record the audio routed to an insert (pre/post-effect) regardless of
whether or not it has an active audio input device ... LYNX is currently only able to record audio from an armed insert
when it has an active input device attached to it." He also asks what FL does when an insert has routed audio and a
device input at the same time.

Sources: FL Studio 2026 live check 2026-12-02 08:37-08:46 (GUI lock, idle gate and safeinput before every batch; FL's
audio settings untouched, FL Studio ASIO 44.1 kHz; FL closed by its own PID without saving), shots in
`/mnt/e/lynx-work/insrec371_190ub/shots/fl-*.png` (raw frames `raw/f01-f27`), and a static reading of
`FLEngine_x64.dll` (FL Studio 2026, sha256 6d9c5ab0...). Test project: a 2-bar pattern of 1 kHz clicks on channel
"Click" -> insert 1 "Click" (fader -4 dB, routed to insert 2 only) -> insert 2 "Bus" -> Master, made in LYNX and written
as .flp (`C:\Users\kauan\lynx-test\p190ub\rec371.flp`).

## 1. Arming an insert with input "(none)"

- [SHOT fl-01, fl-02] A click on the Bus's arm dot arms it at once, no prompt: red ring, hint
  "Record to: rec371_2026-12-02 08-38-29_Bus.wav". Same as LYNX (round 165 `armClick`).
- [SHOT fl-04] [DECOMP FUN_0120d380 @0x1211c51..0x1211e95] **When audio recording starts** (record button with the
  "Audio, into the playlist as an audio clip" choice), FL collects the armed inserts (FUN_0120d280: mixer track +0x8 == 1
  and the arm flag +0x1470), and for every armed insert whose input (+0x378) is < 0 it **sets the input to 0 — the first
  entry of the device's input list ("In 1 - In 2" on FL Studio ASIO)**, opens the Mixer on it and says
  "Audio input needed | Please select an audio input first.". After OK the recording runs with that input
  (History "Recorded items (loop 1..3)"). With no insert armed it takes the selected insert; if that can't get an input:
  "Recording aborted | You didn't select an audio input so recording couldn't start." (0x1211d45).
- So FL 2026 does not record an armed insert with no input as such: it gives it the first device input and records the
  insert's sum at its "Record" position (Post EQ by default). What the reporter sees in FL — the routed audio in the take —
  is that sum with a silent input. On this PC FL Studio ASIO's first input carries the output back (a loopback), so the
  forced input fed the Bus its own output: the three takes are full-scale noise around 18.5 kHz (`s/ana.py`,
  raw/take1-bus.wav: peak 1.0, rms 0.50).

## 2. FL's "Record" positions

- [SHOT fl-03] The Mixer's input icon (left of the input box) opens "Record: External input only / External and mixer
  input / Post effects / **Post EQ** (default) / Post level and panning / Post track" and "Monitor external input: Off /
  When armed / On" — the six positions REA_rodada168x and round 190to (Master) already built (`RecordSource`,
  .flp 0xA5). They are per insert; the Disk recording menu has no global position.
- [DECOMP REA_rodada168x] The taps sit inside the insert: input -> "External and mixer input" (device input + routed) ->
  slots -> Post effects -> EQ -> Post EQ -> fader / pan -> Post level -> mute -> Post track. "External input only"
  without an input warns "|%s| won't record anything unless you select an input!" (0x1068695 pool).

## 3. Routed audio and a device input on the same insert

- [DECOMP + SHOT fl-04] Every position except "External input only" taps the insert itself, so the take is the device
  input (as monitored) **plus** the routed audio, mixed; "External input only" is the device input alone. FL's forced
  input in §1 is exactly this case. While recording, the input can't be changed ([SHOT fl-05] "The input of a mixer
  track can't be changed while recording. Please stop playback and try again.").

## 4. Where takes land

- File: `<project>_<yyyy-mm-dd hh-mm-ss>_<insert name>.wav`, loop passes `_2`, `_3`, in
  `Documents\Image-Line\FL Studio\Audio\Recorded` (here under OneDrive\Documentos). 16-bit stereo 44.1 kHz on this setup.
- [SHOT fl-06, fl-07] Song mode: one audio clip per pass on the Playlist at the record start (bar 1), each pass on its own
  track (Track 2, 3, 4, 5), as round 177c measured. Pattern mode was not checked (the session was stopped, §6).

## 5. Latency

- [DECOMP FUN_0126c040 @0x126c0ed] At record start FL computes **one** offset for the whole recording:
  `switch (0x15e3db8) ? FUN_01253a60() : 0` into the global 0x16bd408 (round 190dx: "Latency compensation"). Nothing there
  looks at an insert's "Record" position, so FL places a tapped take (routed audio, already in time inside FL) by the
  same device latency as an input take. Not measured live (the takes were noise, §1).
- LYNX (this round, brief): a take of the device input keeps the recording compensation (round trip + manual + PDC); a
  tapped take is placed by its insert's input alignment only (`takes::tapLatency` = `PdcPlan::inAlign`), so the routed
  audio lands on the song to the sample. With Latency compensation off neither is moved (round 190dx).

## 6. Incident

FL's forced input (§1) was monitored and fed back through the loopback input: Master and Bus at about -3 dBFS of ~18.5 kHz
from 08:39 to 08:46 (the time it took to set the input back and close FL by PID 19136, without saving). The input wall
log stayed at 322 lines (no dropped input). No further FL recording was made; FL's audio settings were not touched.

## LYNX after round 190ub

- `AudioEngine::startAudioTake`: without an open device input, the armed inserts at a position inside the insert record
  their routed sum (tapped takes); "External input only" inserts are reported as before ("Insert N is armed but has no
  audio input"); nothing at all to record -> the old "No audio input is open" notice.
- `setAudioRecordingArmed`: a failed input open is reported only when an armed insert uses the device
  (`armedTakesNeedInput`: an input chosen, or External input only); arming a routed-only insert is silent (FL arms
  silently too).
- Each take has its own placement latency (`Take::latency`): input takes `takeLatency`, tapped takes `tapLatency`; the
  Playlist clips, the live preview, the slot (clip grid) takes and the crash journals use it. One undo step still holds
  every take of a recording.
- The Mixer's input box warns ("Choose an input to record", record colour) only when the armed insert records nothing
  (`takes::armedRecordsNothing`: no input and External input only, or nothing feeds it — channels, routes, sends, Fruity
  Send / slot outputs).
- The "silent take" notice is about the device input only (a silent routed take means nothing played into the insert).
- Not copied from FL: forcing the first device input onto inserts armed without one (§1). Owner decision in the round's
  report (recommended: keep LYNX's way, the issue's request).
