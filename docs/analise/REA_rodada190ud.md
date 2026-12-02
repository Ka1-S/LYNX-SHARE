# Round 190ud: issue #375 (HalanoSiblee) — the live pitch of sounding samples, and M4A / AAC samples

Evidence markers: [FL render] FL Studio 2026 rendering, from the command line (`FL64.exe /R /Ewav`), a project LYNX's
own .flp export wrote for this round; [LYNX] LYNX renders of the same .flp (`LYNX --export`); [CODE] LYNX's source;
[TEST] LYNX's checks. FL was only started for the /R renders (2026-12-02 13:54–13:57, GUI and FL locks held, no input
sent, each FL closed by its own PID; FL's audio settings untouched).

## 1. Pitch changes on what already sounds

**Reporter:** while a sample plays, changing its pitch (the varispeed "PITCH" of the channel, screenshot of the channel
header: ON PAN VOL **PITCH** RANGE TRACK) is only heard after a seek or a pause / resume.

**FL evidence [FL render]:** projects `smp_*` / `clip_*` (120 BPM, a 9 s 440 Hz sine `sine440.wav` or the same with a 20 ms
gap every 250 ms `am440.wav`; a Sampler channel with one held note, or an audio clip channel with one clip; an automation
clip on the channel's PITCH = FL's channel parameter 4: 0 st, then +2 st from bar 2 (2.0 s), −5 st from bar 3 (4.0 s)).
Pitch read in 10 ms windows by interpolated zero crossings (`s/pt.py`), speed by the gaps (`s/gaps.py`):

| project | before | after the 2 s step | after the 4 s step | the window across the step | speed (gaps) |
|---|---|---|---|---|---|
| Sampler note (Resample) | 0.0 | +200.0 | −500.0 | +131 / −123 (a jump inside the window) | ×1.1225 then ×0.7492 |
| audio clip | 0.0 | +200.0 | −500.0 | the same | the same |
| Sampler note, mode Auto, no TIME | 0.0 | +200.0 | −500.0 | the same | the same (FL resamples) |
| the same at G5 | +700 | +900 | +200 | +814 / +513 | ×1.498 → ×1.682 → ×1.122 |
| audio clip, mode Auto, no TIME | 0.0 | +200.0 | −500.0 | the same | the same |
| a ramp 0 → +4 st over bars 2–4 | | follows the ramp (+1, +2… cents every 5 ms) | | | |
| Sampler / clip with TIME set (stretched, mode Auto) | −2.7 | −2.7 | −2.7 | — | — |

So in FL 2026 a PITCH change moves a sounding Sampler note **and a sounding audio clip** at once (inside the 10 ms window
the step falls in), with no glide, and in Resample it is a varispeed: the speed changes with the pitch. (Round 167a had
noted "audio clips: FL follows the fine tune only"; this render shows the clip follows the PITCH knob too.) With TIME set
(a stretched sample, Auto mode) FL's render did not move the pitch at all, for the PITCH steps *and* for the key (G5 played
at the root's pitch): not understood, so not copied (see "Left open").

**LYNX before [LYNX, CODE]:** the same .flp files: the Sampler note followed exactly (+200.0 / −500.0 at the step: round
167a's `setChannelPitchNow`); **the audio clip did not move at all** (0.0 / 0.0): `SamplerInstrument::setChannelPitchNow`
returned at once in clip mode and clip voices had no anchor (`liveRef` NaN). The keep-length note (LYNX's own mode, round
163) moved, but **120–160 ms late**: the change only reaches the shifter's input, and the shifter (Signalsmith, 100 ms
analysis blocks) outputs it after its latency. A note that started before the rack first handed the instrument the
channel's pitch (a channel built a moment before the note) never followed (`liveRest` still NaN at note on).

The knob and automation paths themselves were fine [CODE]: the header knob edits the Song (`editSong`), the rack keeps the
instrument (the reuse rule doesn't look at `sampler.pitch`) and `RackRenderer::renderChannel` hands
`channelKnobCents` (the automation's value when the channel's pitch is automated, round 190py) + fine tune + main pitch +
wheel to `setChannelPitchNow` before every block, on the audio thread, through the published snapshot (no lock).

**LYNX now:**
- Audio clips follow the channel's pitch: clip voices anchor `liveRef` like Sampler notes; the change goes to the voice's
  speed (Resample), to its shifter's transposition (keep length), or, for a clip with a pitch of its own (its shifter keeps
  the rate), to its speed and its shifter's source speed. Except a clip stretched to the tempo in a stretch mode (TIME
  set, keep pitch): FL's render of that case did not move, so it keeps its pitch (as before). FL's Thief automates the
  pitch of such clips ("SNARE PITCH" on the 808 Snare channel): it renders as before.
- A shifted voice whose pitch jumps (50 cents or more in one block: an automation step, a click on the knob) starts its
  shifter again where the voice is, primed with the new value (`restartShift`, one priming of about 1 ms from the render's
  budget of 2 per block in real time, all offline): the change is heard in the next block (within ±5 cents, exact after
  ~10 blocks) instead of 120–160 ms later. A glide (a knob drag, an automation ramp) still goes through the shifter as
  before: restarting it every block would chop the sound and cost a priming per block. A voice stretched to the tempo is
  never restarted (FL does not move it at all).
- A note started before the first pitch call takes the next call's value as its anchor.
- No glide (FL has none). Nothing changes while nothing moves (bit-identical; gold).

Other engines [CODE]: Slicex (round 190ti), Granulizer, DirectWave, SoundFont, FPC, the FLM samplers, Fruity Slicer (the
Sampler's voices) and the synths already take `setChannelPitchNow` every block; automation of the channel's pitch goes
through the same `channelKnobCents`. Not changed.

**The Sampler page's time-stretching PITCH knob** (`samplerpage::turnStretchPitch`): it moves `sampler.pitch` too, so it is
heard at once like the header knob — except its first turn away from 0 in Resample mode, which switches the channel to
keep length (FL's StretchTimeWheelRelease: Auto mode); that rebuilds the channel's instrument, so a sounding note stops
there (as a mode change always did). See the HANDOFF for the live check's reading.

## 2. M4A / AAC as samples

**Reporter:** M4A files should list in the Browser, load from the file chooser and drop targets, and decode.

**LYNX before [CODE]:** `.m4a` was an export format only (engine/AacEncoder: the system's encoder, Windows / macOS). The
sample list (`core/SampleFiles.h`) had no `m4a`; JUCE's Windows Media reader is off in the zig build (and only reads
mp3 / wma / asf); macOS's CoreAudioFormat was registered but `.m4a` never reached it (not a listed sample type).

**LYNX now:** `.m4a` and `.aac` are sample files (Browser, every drop target, the sample file choosers). Decoding:
- macOS: JUCE's CoreAudioFormat (the system's Core Audio), by extension, as before for its own types;
- Windows: Media Foundation's Source Reader (the decoder video tracks already use), float at the file's own rate and
  channel count;
- Linux: the ffmpeg the user installed (found as the video export finds it, `findFfmpeg`, now in `platform/Paths`),
  `pcm_f32le` at the file's own rate and channels. LYNX bundles no AAC decoder (patents / licensing).
The decoded copy is a 32-bit float WAV in the cache (`decoded-audio`), with round 190tg's hash file beside it, checked once a
session and made again (and logged) when it fails. Without a decoder (Linux without ffmpeg) the file still lists; loading
it plays nothing and a notice says "<file> needs ffmpeg to play here" with a "How to install" button (the distributions'
commands).

### Scores against FL (the Sampler quality gate)

`scripts/fxparity.py pair` of LYNX's render of each project above against FL's (0–10, the parity tracker's scale; ESR in
dB): see the HANDOFF's table. The audio clip under the step now matches FL to −62 dB (phase-aligned, pitch and speed
exact) until 6.588 s, where FL's own render has a discontinuity (one period 99 samples short at −5 st; FL's, not LYNX's:
LYNX's waveform is continuous there), which is what keeps its overall score at 4.

## Left open
- FL with TIME set (a stretched Sampler note or clip, Auto mode) rendered neither the PITCH steps nor the key (G5 played
  at the root's pitch) — `smp_keep_tk`, `smp_keep67_tk`, `clip_keep_tk`. LYNX's stretched Sampler notes follow the key and
  the live pitch (rounds 162 / 167a), its stretched clips keep their pitch. Not changed: it needs a look at FL's stretch
  path (owner / a later round).
- FL in a stretch mode *without* TIME resamples keys and the PITCH (speed changes); LYNX's "keep length" (round 163) keeps
  the length. LYNX's own mode, not changed.
