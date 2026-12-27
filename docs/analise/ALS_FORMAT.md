# Live set (.als) format — Live 11 / 12 (round 175a)

Clean-room notes for LYNX's .als import/export. Evidence tags:
- **[DATA]**: read from the sets that ship with Live 12 Trial (19 sets decompressed into `/mnt/e/lynx-work/ableton/xml/`: `DefaultLiveSet`, the Core Library templates, lessons and the Live 12 Suite demo song, 60 KB–27 MB of XML). Schema skeletons came from the scripts in the round's scratchpad (`skel.py`, `tree.py`, `where.py`, `devs.py`).
- **[BIN]**: string and RTTI tables of `Ableton Live 12 Trial.exe` (Live 12.4). `live-exe-strings.txt` holds the ASCII strings and `live-exe-strings-u16.txt` the UTF-16 ones. The serializer writes each class member `mFoo` as the element `<Foo>`, so the member-name lists give the element names of records the shipped sets never contain, such as third-party plugins.
- **[LIVE]**: checked in the running Live 12.4.16 Trial (sets saved by Live, or LYNX-written sets opened in it).
- **[TODO-LIVE]**: still has to be checked in the running app after "resume". Save a set with a VST2, a VST3 and a warped vocal, and re-open LYNX's exported sets.

## 1. Container
- An `.als` file is **gzip** (RFC 1952) around UTF-8 XML. No other wrapper. **[DATA]**
- Root element: `<Ableton MajorVersion="5" MinorVersion="12.0_12117" SchemaChangeCount="10" Creator="Ableton Live 12.1d1" Revision="…">`. Live 11 writes `MinorVersion="11.0_…"`. Live refuses a set without `MinorVersion` ("MinorVersion attribute missing from 'Ableton' root node", and "Unsupported MinorVersion ($1)" for unknown ones). **[DATA][BIN]**
- Scalars use one form throughout: `<Name Value="…"/>`. Booleans are `true`/`false`, numbers use `.` as decimal point at full precision, and enums are integers. **[DATA]**
- `Id` attributes number list items (unique per list). `NextPointeeId` (at the LiveSet top) must be greater than every `AutomationTarget`/`ModulationTarget`/`Pointee` Id in the file. Automation refers to those Ids. **[DATA]**
- `LomId`, `LomIdView`, `*ListWrapper LomId`, `ViewData` (JSON), `ViewState*`, `IsContentSelectedInDocument` and the scroll/zoom values are UI state, and `0`/`{}` are safe defaults. **[DATA]**

## 2. Time
- Every arrangement/clip time is in **beats (quarter notes), as a double**. LYNX ticks = beats × 960. **[DATA]**
- Automation events may carry `Time="-63072000"`. That is the "before the song" point which holds the initial value. **[DATA]**
- Tempo: `LiveSet/MainTrack/DeviceChain/Mixer/Tempo/Manual` (BPM). Its `MidiControllerRange` is 60–200, while the stored range is 10–999. Tempo automation is an `AutomationEnvelope` on MainTrack whose `PointeeId` = `Tempo/AutomationTarget@Id`. **[DATA]**
- Time signature: `MainTrack/DeviceChain/Mixer/TimeSignature/Manual` = `(numerator − 1) + 99 × log2(denominator)`. For example 4/4 = 201, 3/4 = 200 and 6/8 = 302. Range 0–494: numerator 1–99, denominator 1–16. Clips carry their own `TimeSignature/TimeSignatures/RemoteableTimeSignature{Numerator,Denominator,Time}`. **[DATA]**
- **Live 11** names the main track `MasterTrack`, and **Live 12** names it `MainTrack` (`AutoColorPickerForReturnAndMasterTracks` → `…AndMainTracks`). Live 12 still knows the old names (`MasterTrack/MasterChain/…` legacy paths in the binary). **[DATA][BIN]**

## 3. LiveSet top level (selected)
| Element | Meaning |
|---|---|
| `Tracks` | `MidiTrack`, `AudioTrack`, `GroupTrack`, `ReturnTrack` in display order (returns last) |
| `MainTrack` (11: `MasterTrack`) | master channel. Its Mixer holds Tempo and TimeSignature |
| `PreHearTrack` | browser preview track (ignore) |
| `Locators/Locators/Locator{Time, Name, Annotation, IsSongStart}` | arrangement markers |
| `Scenes/Scene{Name, Color, Tempo, IsTempoEnabled, TimeSignatureId, IsTimeSignatureEnabled, FollowAction}` | Session scene rows. ClipSlot *i* of every track belongs to Scene *i* |
| `Transport{LoopOn, LoopStart, LoopLength, CurrentTime}` | arrangement loop (beats) |
| `GroovePool/Grooves/Groove` | grooves (each holds a MIDI clip pattern, Base, Quantization, Timing, Random, Velocity) |
| `ScaleInformation{Root, Name}`, `InKey` | Live 12 project scale. `Name` = index into the scale chooser (C Bhairav = Root 0, Name 22 in a Live 12.4 save); LYNX's project key round-trips through it since round 190o (`core/LiveScales.h`, REA_rodada190o.md §4) |
| `SendsPre/SendPreBool` | per return: send is pre-fader |
| `Grid`, `ViewStates`, `SequencerNavigator` | UI state |

## 4. Tracks
All track kinds share **[DATA]**:
- `@Id` (unique).
- `Name{EffectiveName, UserName}`: use `UserName` when it is not empty. Live puts `#` in a name for auto numbering.
- `Color` (index into Live's 70-colour palette).
- `TrackGroupId` (= the `@Id` of the enclosing `GroupTrack`, −1 = none) and `TrackUnfolded`.
- `AutomationEnvelopes/Envelopes/AutomationEnvelope`.
- `TakeLanes/TakeLanes/TakeLane{Name, ClipAutomation/Events/(MidiClip|AudioClip)}`: Live 11+ comping lanes.
- `LinkedTrackGroupId`.
- `Freeze`.
- `DeviceChain`, which contains:
  - `AudioInputRouting`/`MidiInputRouting`/`AudioOutputRouting`/`MidiOutputRouting{Target, UpperDisplayString, LowerDisplayString}`. Output targets:
    - `AudioOut/Main`;
    - `AudioOut/GroupTrack` (to its group);
    - `AudioOut/External/S0` (hardware pair 1/2);
    - `AudioOut/None`;
    - `AudioOut/Track.<Id>/TrackIn` / `…/DeviceIn…` (to another track or a sidechain).
  - `Mixer` (§6).
  - `MainSequencer` (clips, §5).
  - `FreezeSequencer` (frozen audio).
  - `DeviceChain/Devices` (§7).

Kind specifics:
- `MidiTrack`: `PitchbendRange`, `IsTuned`, MPE settings. Notes go to its instrument.
- `AudioTrack`: arrangement clips in `MainSequencer/Sample/ArrangerAutomation/Events/AudioClip`.
- `MidiTrack`: arrangement clips in `MainSequencer/ClipTimeable/ArrangerAutomation/Events/MidiClip`.
- Session clips (both): `MainSequencer/ClipSlotList/ClipSlot[i]/ClipSlot/Value/(MidiClip|AudioClip)`. An empty slot has an empty `Value`. `HasStop` marks the slot's stop button.
- `GroupTrack`: no clips. Children route to it with `AudioOut/GroupTrack`.
- `ReturnTrack`: its index among the return tracks = index of the matching `TrackSendHolder` in every track's `Mixer/Sends`.

## 5. Clips
Common (MidiClip and AudioClip) **[DATA]**:
- `@Time`: the clip's position in the arrangement (beats). Session clips have `Time="0"`.
- `CurrentStart`, `CurrentEnd`: arrangement span (beats).
- `Loop{LoopStart, LoopEnd, StartRelative, LoopOn, OutMarker, HiddenLoopStart, HiddenLoopEnd}` in clip-content beats:
  - `LoopOn` true: playback starts at `LoopStart + StartRelative` and loops `[LoopStart, LoopEnd)` until `CurrentEnd`.
  - `LoopOn` false: it plays from `LoopStart` up to `OutMarker` (end marker).
- `Name`, `Color`, `Disabled` (clip deactivated = muted).
- Session settings: `LaunchMode` (0 trigger, 1 gate, 2 toggle, 3 repeat), `LaunchQuantisation` (0 = global), `Legato`, `Ram`.
- `GrooveSettings/GrooveId` (−1 none), `VelocityAmount`.
- `FollowAction{FollowTime, IsLinked, LoopIterations, FollowActionA, FollowActionB, FollowChanceA, FollowChanceB, JumpIndexA, JumpIndexB, FollowActionEnabled}`.
- `Envelopes/Envelopes/ClipEnvelope{EnvelopeTarget/PointeeId, Automation/Events}`: clip automation and modulation, in clip time.
- `IsWarped`, `TakeId`.

MidiClip **[DATA]**:
- `Notes/KeyTracks/KeyTrack{MidiKey, Notes/MidiNoteEvent{Time, Duration, Velocity, OffVelocity, NoteId, [VelocityDeviation, Probability, IsEnabled]}}`. Times are relative to the clip content (beats). Velocity is 0–127, as a float.
- `Notes/PerNoteEventStore/EventLists/PerNoteEventList{@NoteId, @CC}`: MPE per-note pitch bend/slide/pressure.
- `BankSelectCoarse/Fine`, `ProgramChange` (−1 none).
- `ScaleInformation`, `IsInKey`.

AudioClip **[DATA]**:
- `SampleRef/FileRef`:
  - `RelativePathType` (0 none, 1 relative to the set folder, 3 user library, 5 Live pack / Core Library), `RelativePath`, `Path` (absolute, as saved), `Type` (2 = file), `LivePackName`, `LivePackId`, `OriginalFileSize`, `OriginalCrc`.
  - Next to FileRef: `DefaultDuration` (frames), `DefaultSampleRate`.
  - Live 11 sets may hold `RelativePathElement` lists instead of `RelativePath`, and the reader accepts both.
- `WarpMode`:
  - 0 Beats, 1 Tones, 2 Texture, 3 Re-Pitch, 4 Complex, 6 Complex Pro. 5 is not used. In the shipped sets: 573× Beats, 35× Complex, 28× Re-Pitch, 6× Complex Pro.
  - Per-mode parameters: `GranularityTones`, `GranularityTexture`, `FluctuationTexture`, `TransientResolution`, `TransientLoopMode`, `TransientEnvelope`, `ComplexProFormants`, `ComplexProEnvelope`.
- `WarpMarkers/WarpMarker{@SecTime, @BeatTime}`: the mapping between sample seconds and clip beats, piecewise linear between markers. Live writes one extra marker past the last real one to give the final segment's rate. `IsWarped=false`: the clip plays at its own speed, and Loop/Start values are in **seconds**.
- `PitchCoarse` (semitones), `PitchFine` (cents), `SampleVolume` (linear gain).
- `Fades{FadeInLength, FadeOutLength, FadeIn/OutCurveSkew/Slope}`, in beats in the arrangement.
- `Onsets/UserOnsets` (transient markers), `Sync`, `HiQ`, `IsSongTempoLeader`.

## 6. Mixer (`DeviceChain/Mixer`) [DATA]
| Element | Meaning | LYNX |
|---|---|---|
| `Volume/Manual` | linear gain, 0.000316 (−70 dB = −inf) … 1.99526 (+6 dB); 1 = 0 dB | `MixerTrack::volume = gain × unityFader` |
| `Pan/Manual` | −1…1 (`PanMode` 1 = split stereo: `SplitStereoPanL/R`) | `pan` |
| `Speaker/Manual` | track on (false = muted) | `muted = !on` |
| `SoloSink` | solo | `solo` |
| `Sends/TrackSendHolder[i]{Send/Manual, EnabledByUser}` | send level to return *i*, linear gain (0.000316 = off) | `MixerSend` |
| `CrossFadeState` | DJ crossfader A/B | dropped |
| `Tempo`, `TimeSignature`, `GlobalGrooveAmount`, `CrossFade` | main track only | song |

Every automatable parameter has the form `{Manual, [MidiControllerRange{Min,Max}], AutomationTarget@Id, ModulationTarget@Id}`. Automation: `AutomationEnvelope{EnvelopeTarget/PointeeId = AutomationTarget@Id, Automation/Events/(FloatEvent|BoolEvent|EnumEvent){@Time, @Value}}`. Float events are linear between points (Live 11+ curves: `CurveControl1X/Y`, `CurveControl2X/Y` on an event). **[DATA]**

## 7. Devices
`DeviceChain/DeviceChain/Devices/*`, in signal order. Every device has `On{Manual}`, `UserName`, `LastPresetRef`, `SourceContext` and its parameters (same automatable form). **[DATA]**

Native devices found in the shipped sets, with counts **[DATA]**:
- Instruments:
  - OriginalSimpler 330, Operator 25, InstrumentVector 23, Drift 23, MultiSampler 3;
  - StringStudio 8, UltraAnalog 7, InstrumentMeld 2, LoungeLizard 2, Tension, Collision.
  - Electric (LoungeLizard, `KeyboardTranspose`) and Collision (`Resonator1/Transpose`) come in as LYNX Model with their
    transposition: on a track's channel as its key shift (Add to key), in a rack as a "Transpose" VFX Keyboard Splitter in
    front of the instrument, because a rack doesn't play a channel's key shift (round 192f). A macro or an envelope on it is
    reported and not applied. Neither goes back to Live.
- Racks:
  - InstrumentGroupDevice 129, AudioEffectGroupDevice 115, DrumGroupDevice 12, MidiEffectGroupDevice 2.
  - Each has `Branches/(InstrumentBranch|AudioEffectBranch|DrumBranch|MidiEffectBranch){DeviceChain/…/Devices, MixerDevice, KeyRange, VelocityRange, BranchSelectorRange, ReceivingNote (drum pad)}` and `MacroControls.0–15`.
- Audio effects:
  - Eq8 181, Compressor2 149, Reverb 98, Delay 63, MultibandDynamics 63, AutoFilter(2) 50, StereoGain 38, Hybrid 34, DrumBuss 33, Saturator 29, GlueCompressor 24, Overdrive 22, GrainDelay 15, Limiter 14, FilterEQ3 12, Gate 12, Echo 12, Spectral 12, Roar 11, ChannelEq 10, Chorus2 10, AutoPan 9, Amp 9, Cabinet 7, Chorus 6, Redux2 6, Vinyl 5, Vocoder 3, Transmute 10, Erosion, Pedal, Tube, FilterDelay, BeatRepeat, Phaser, Flanger, FrequencyShifter, AutoShift, Tuner, SpectrumAnalyzer.
- MIDI effects: MidiVelocity 17, MidiArpeggiator 13, MidiChord 6, MidiScale 5, MidiPitcher, MidiNoteLength.
- Max devices: MxDeviceAudioEffect, MxDeviceMidiEffect, MxDeviceInstrument (patch embedded or referenced). Black box: kept by reference only.

Simpler (`OriginalSimpler`) **[DATA]**:
- `Player/MultiSampleMap/SampleParts/MultiSamplePart{KeyRange, VelocityRange, RootKey, Detune, Volume, Panorama, SampleStart, SampleEnd, SustainLoop, ReleaseLoop, SampleRef, SampleWarpProperties{WarpMarkers, WarpMode, IsWarped…}}`;
- `Player/PlaybackMode` (0 classic, 1 one-shot, 2 slicing), `Player/SlicingStyle`, `Player/SlicingSensitivity`;
- `Envelope`, `Filter`, `Lfo` blocks.

Sampler (`MultiSampler`) uses the same `MultiSampleMap` with many parts. Drum Rack: `DrumBranch/BranchInfo/ReceivingNote` = `128 − MIDI note` of the pad (92 ↔ C1 = 36) **[DATA]**, confirmed against the pad names and clip notes of the shipped kits.

Third-party plugins **[BIN]**. The shipped sets contain none. Member names come from the binary's UTF-16 member table, next to RTTI `AVstPluginInfo`, `AVst3PluginInfo`, `AVst3Preset`, `AVstPreset`, `AAuPluginInfo`:
```
PluginDevice (VST2/VST3)  |  AuPluginDevice (macOS AU)
  On, ParameterList/PluginFloatParameter{ParameterName, ParameterId, VisualIndex, ParameterValue{Manual…}}
  PluginDesc
    VstPluginInfo { Path, PlugName, UniqueId, Inputs, Outputs, NumberOfParameters, NumberOfPrograms,
                    Flags, Category, VstVersion, IsShellClient, Preset/VstPreset{…, Buffer (hex text), ProgramNumber, ParameterSettings} }
    Vst3PluginInfo { Name, Uid{Fields.0..3 (signed int32 each)}, DeviceType (1 instrument, 2 effect),
                    Preset/Vst3Preset{ ProcessorState (hex text), ControllerState (hex text), MpeEnabled, ParameterSettings } }
    AuPluginInfo { ComponentType, ComponentSubType, ComponentManufacturer, ComponentFlags, Manufacturer, Name,
                    Preset/AuPreset{ Buffer… } }
  MpeEnabled, ParameterSettings/PluginParameterSettings{ParameterId, VisualIndex, MacroControlIndex}
```
- The VST2 `Buffer` is the plugin's `effGetChunk` data (or the parameter bank).
- **[LIVE] VST2 layout written by Live 12.4.16** (kHs Gain VST2):
  - `VstPluginInfo{WinPosX, WinPosY, NumAudioInputs, NumAudioOutputs, IsPlaceholderDevice, Path (absolute, '/'), PlugName, UniqueId (the VST2 id as a decimal int: 1802725230 = 'ksgn'), Inputs, Outputs, NumberOfParameters, NumberOfPrograms, Flags (1280: Live's own bits, not effFlags), Preset/VstPreset{OverwriteProtectionNumber, MpeEnabled, MpeSettings, ParameterSettings, IsOn, PowerMacroControlIndex, PowerMacroMappingRange{Min,Max}, IsFolded, StoredAllParameters, DeviceLomId, DeviceViewLomId, IsOnLomId, ParametersListWrapperLomId, Type, ProgramCount, ParameterCount, ProgramNumber, Buffer, Name, PluginVersion, UniqueId, ByteOrder (2), PresetRef}, Version, VstVersion (2400), IsShellClient, Category}`.
  - `Type` is the fxp four-character code: 1178747752 = 'FBCh' (bank chunk). `Buffer` is then the raw chunk as hex text; kHs Gain's starts `504B0304`, a zip.
  - LYNX reads 'FBCh'/'FPCh' as a chunk. Any other type is read as parameter floats; their byte order (ByteOrder) is still **[TODO-LIVE]**.
- VST3 `ProcessorState`/`ControllerState` are the component and controller `IBStream` bytes, which are exactly what LYNX's `flVst3State` pair carries.
- The four `Fields.N` are the FUID's four 32-bit words in its string order. For kHs Gain, Fields.0 = −1481959855 = 0xA7AB1651 is the first eight hex digits of the class id; `BranchDeviceId` reads `device:vst3:audiofx:a7ab1651-…`. JUCE's normalised `uniqueId` is `Σ Fields·31ⁿ`, and it equals the plugin list's `878ab867` **[LIVE]**. LYNX: `alsVst3ClassId`/`alsVst3Fields` convert to and from the COM memory layout of `ForeignPlugin::classId`.
- **[LIVE] layout written by Live 12.4.16** (kHs Gain VST3 on an audio track, saved by Live):
```
PluginDevice{ IsExpanded, BreakoutIsExpanded, On{Manual, AutomationTarget, MidiCCOnOffThresholds}, ModulationSourceCount,
  Pointee, LastSelectedTimeableIndex, LastSelectedClipEnvelopeIndex, LastPresetRef, LockedScripts, IsFolded,
  ShouldShowPresetName, UserName, Annotation,
  SourceContext/Value/BranchSourceContext{OriginalFileRef, BrowserContentPath, LocalFiltersJson, PresetRef, BranchDeviceId "device:vst3:audiofx:<uid>"},
  MpePitchBendUsesTuning, ViewData,
  PluginDesc/Vst3PluginInfo{ WinPosX, WinPosY, NumAudioInputs, NumAudioOutputs, IsPlaceholderDevice,
    Preset/Vst3Preset{ OverwriteProtectionNumber, MpeEnabled, MpeSettings, ParameterSettings, IsOn, PowerMacroControlIndex,
      PowerMacroMappingRange, IsFolded, StoredAllParameters, Uid{Fields.0..3}, DeviceType, ProcessorState, ControllerState, Name, PresetRef },
    Name, Uid{Fields.0..3}, DeviceType (2 = audio effect) },
  MpeEnabled, MpeSettings, ParameterList, AxisX, AxisY, SideChain{…} }
```
- `ProcessorState`/`ControllerState` are element **text**: uppercase hex, 40 bytes (80 digits) per line, indented. They hold the raw `IComponent::getState` / `IEditController::getState` bytes. kHs Gain's starts `01000000 0E020000 504B0304…`, which is the plugin's own header followed by a zip.
- Blobs are written as hex text inside the element, line-wrapped with whitespace. The reader ignores whitespace.

## 8. What LYNX maps (summary)
| Live | LYNX |
|---|---|
| MidiTrack + instrument | channel (instrument) + mixer insert + Playlist track |
| MidiClip (arrangement) | its own pattern (the clip's notes) + pattern clip; looped clip = clip longer than the pattern (stretched clips loop) |
| AudioTrack + AudioClip | audioClip channel per sample + audio clip; `PitchCoarse/Fine` → clip pitch; `SampleVolume` → clip gain; warp → clip `stretch` (one rate between first and last marker), or, when the clip is stretched offline (keeps its pitch, file length known), the channel stretches the file to its content beats; markers that bend the tempo stay as the channel's warp markers and each segment is stretched at its own rate in one pass (round 175a, M1; export writes them back) |
| GroupTrack | mixer insert. Children route to it (`toMaster` off + send) and their Playlist tracks are grouped under a header track |
| ReturnTrack + sends | mixer insert + `MixerSend` from every track with level > −70 dB |
| Mixer Volume/Pan/Speaker/Solo | insert volume/pan/mute/solo |
| Tempo / TimeSignature + automation | `Song::bpm`, `beatsPerBar` + tempo automation clip; signature changes → markers |
| Locators | Playlist markers |
| Session clips / Scenes | the clip grid (round 181c, section 13; the default by the user's choice of 2026-11-08); Settings › General › Workflow can put them on the Playlist after the arrangement instead, one section per scene (a marker per scene) |
| Volume/Pan/Send/plugin-param automation | automation clips on the matching target (round 190ed, §18: rack macros, devices inside racks through a free macro, VST2 plugin parameters, a Simpler's filter; VST3 parameters listed) |
| PluginDevice | `PluginRef.foreign` (vst2 id / vst3 class id + state), resolved like an .flp's plugins |
| Native devices | the LYNX engine in the same role with its settings translated (slice N3, section 14: Simpler, Sampler zones, Drum Rack pads, racks, EQ Eight, Compressor, Glue Compressor, Utility, Reverb; lot 2 §15; lot 3 §18: EQ Three, Drum Buss, Auto Filter's modulation, Drift; round 190hs: Operator → Tetra; round 190ja: Wavetable → Helix); every other device is dropped and listed in the import report |

## 9. What Live's loader requires (found by experiment, 2026-11-06) [LIVE]
Live crashes on a set that is merely well-formed. It either exits or shows "A serious program error". A set written by another program must follow these rules:
1. **Complete objects.** Every object has all of its children, in Live's own order. Missing members are not defaulted.
2. **Unique ids.** Every `Id` on `Pointee`, `*Target` (AutomationTarget, ModulationTarget, …) and `ControllerTargets.N` element is unique.
3. **`NextPointeeId`.** It must be greater than the largest id in the file, or Live reports "NextPointeeId is too low: X must be bigger than Y".
4. **Envelopes.** An `AutomationEnvelope` whose `EnvelopeTarget/PointeeId` names a missing id is fatal ("Invalid Pointee ID … in APtr …").
5. **Sends.** `Mixer/Sends` and the set's `SendsPre` have exactly one entry per ReturnTrack.
6. **Clip slots.** Each MIDI and audio track's `ClipSlotList`, and its `FreezeSequencer` `ClipSlotList`, has exactly one `ClipSlot` per Scene. Group and return tracks have none: their `FreezeSequencer` `ClipSlotList` is empty, and a return track's own `Mixer/Sends` holders are `EnabledByUser` false, as Live saves them (round 182b: Live 12.4 crashed with an access violation on exports whose return track broke this).
7. **Saving.** Live saves only inside a project folder: `<name> Project/<name>.als`, next to `Ableton Project Info/`. The exporter writes that layout.

LYNX's exporter (slice N2) therefore emits each element kind from its own generator. The generator writes every member name in Live's order with default values (format facts recorded here), then numbers the ids and sets `NextPointeeId`. It does not ship or copy Live's own files. A prototype (`tools/complete.py`) produced `probe/p1/probeD6.als`, which opens in Live with a MIDI clip, a warped audio clip and a locator.

## 10. Warp behaviour measured in Live 12.4 (2026-11-06) [LIVE]
The reference renders are in `warp-refs/`: one vocal, 6 warp modes, played at 0.8× speed, 1.25× speed and +5 st. LYNX's import was compared with them using `LYNX.exe --render` on single-track sets (`/mnt/e/lynx-work/ableton175a/render-compare.txt`).
- **Re-Pitch ignores the clip's transpose** (`PitchCoarse`/`PitchFine`). The tempo alone sets the pitch: +5 st renders at the source's 184 Hz. The import sets the clip pitch to 0 for WarpMode 3.
- **Level.** Every mode keeps the source level (±0.4 dB), except Complex Pro transposed +5 st, which is 3 dB quieter with a tilted spectrum (formant handling, Formants = 100). That case goes to N4.
- **Unity gain in LYNX.** A Playlist audio clip plays at unity when its channel volume is 10000/12800 (FL's default), so imported audio-clip channels are set to that value.
- **How the import matches today** (envelope correlation over the clip):
  - Re-Pitch: 1.000.
  - Complex / Complex Pro: 0.95–0.97.
  - Texture: 0.92–0.94.
  - Tones: 0.88–0.92.
  - Beats: 0.76–0.94.
  - The N4 own-DSP modes target these numbers.

## 11. Export (slice N2, 2026-11-06)
File › Export › "Ableton Live set (.als)..." and `LYNX.exe --export-als <in> <folder> [--live11] [--reference] [--scan]` write `<folder>/<name> Project/<name>.als`. The samples are copied to `Samples/Imported/` and referenced through `RelativePath`; with "Refer to them where they are" (`--reference`) they keep their absolute `Path`. The other way, `LYNX.exe --export-flp <set.als> <out.flp|zip>` opens a Live set and writes it as an FL Studio project (round 182b). `--export <set.als> <out.wav>` and `--stems <set.als> <base.wav>` render a set the same way.

**Skeletons.** Each element starts from its kind's skeleton in `src/core/AlsSkeleton.h`, which `tools/als_skeleton.py` generates from sets saved by Live (kept local, never committed):
- **Live 12:** the 12.4 shipped sets, plus two probe sets saved on this machine.
- **Live 11:** a public 11.0.12 set (MIT) holds most kinds. GroupTrack, AudioClip and the VST3 PluginDevice come from a public 11.0.12 set (MPL-2.0). Locator comes from a public 11.3.3 set.
- **Why real Live 11 samples:** the earlier Live 12→11 downgrade (`to11`) differed from the real Live 11 objects. GroupTrack missed 36 members and AudioClip had 7 wrong ones (for example `IsSongTempoMaster`, not `IsSongTempoLeader`). Only Locator matched.

**Rules found while exporting** [LIVE, Live 12.4]. These add to §9:
8. **Numbers stay numbers.** A member that holds a number never gets an empty value. `ScaleInformation/Name` is the scale index in Live 12 ("Unexpected value for int node" when empty) and a name such as "Major" in Live 11.
9. **Group slots.** A GroupTrack has one `GroupTrackSlot` per scene in its own `Slots` list, and an *empty* `FreezeSequencer/ClipSlotList`. Live 11.0–12.2 save it that way. With freeze slots present, Live 12.4 refuses the set: "List of group track freeze sequencer slots not empty".
9b. **List ids.** Items of one list have unique `Id`s ("Non-unique list ids"). The skeletons keep Live's own ids inside an object and reset only the object's own id.
10. **Note attributes.** Live 11 writes every `MidiNoteEvent` attribute: Time Duration Velocity VelocityDeviation OffVelocity Probability IsEnabled NoteId. Live 12 leaves out the default ones but keeps the same order [DATA].
11. **Before-the-song event.** An envelope opens with the "before the song" event at −63072000. A point at time 0 *is* that event; it is not written twice [DATA].
12. **Routings point at this set.** Every routing `Target` is `AudioIn/…`, `AudioOut/…`, `MidiIn/…` or `MidiOut/…`. A track path (`p46251/p41230/p36996`) left over from the set a skeleton came from makes Live 12.4 crash on load with "A serious program error" (`std::out_of_range`, "invalid map<K, T> key" in Log.txt). The Live 11 GroupTrack skeleton carried one in its `AudioInputRouting`; the exporter now writes `AudioIn/External/S0` ("Ext. In", "1/2"), as Live saves groups. Found by bisecting the Live 11 export: ungrouped it loads, one plain group crashes, a real Live 11.3 group transplanted in loads, and the fixed group loads [LIVE, Live 12.4.16].
13. **Sample formats.** Live reads WAV, AIFF, FLAC, Ogg and MP3. It does not read WavPack (`.wv`) or Ogg-in-WAV (format tags 0x674F–0x6751, logged as "Unknown unsupported format 26447"). The exporter decodes such samples and writes them as 32-bit float `.wav` in `Samples/Imported/`, also with "Refer to them where they are" [LIVE].

**Mapping from LYNX:**
- **Tracks:**
  - A channel with notes, or with a plugin, becomes a MIDI track.
  - A Playlist track with audio clips becomes an audio track. Its gain is the channel gain relative to the unity value 0.78125.
  - An insert with one track folds into that track.
  - An insert shared by several tracks becomes a GroupTrack.
  - An insert with no track that other inserts route into (no Master output, single route) becomes a GroupTrack. Groups nest when they are routed into another bus.
  - Any other insert with no track that is fed by sends becomes a ReturnTrack.
- **Plugins:** loaded plugins export through `PluginHost::flWrapperRecord`, giving VST3 class id plus component/controller state, or the VST2 id plus chunk.
- **Not converted yet:** LYNX's own instruments and effects (N3). They are listed in the export report.

**Offline checks** (scratchpad `schema_check.py` / `loader_check.py`):
- The export is compared, element by element, with real sets of its version: parent/tag pairs, child layouts, attribute sets and value kinds.
- The §9 rules are checked on every exported file.
- References:
  - Live 11: two 11.0.12 sets (ML-Ableton, MIT), two abletoolz fixtures (11.0.0 and 11.0.12, MPL-2.0), and an 11.3.3 sample set.
  - Live 12: the 12.4 shipped sets and a 12.2.1 public set.

## 12. Warp modes (slice N4, 2026-11-06)
Reference: Live 12.4.16 renders of a test voice (`warp-refs/`, 48 kHz, clip warped 0.8×, 1.25×, and +5 st), compared by RMS-envelope correlation and mean spectral deviation (24 log bands).
- **Live's Beats, measured** (output→source time map by cross-correlation, forward and reversed): the audio is cut at transients only (no cut at every 1/16 on sustained material); each piece starts where the warp map puts its cut and plays at 1× speed. Faster: cut where the next piece begins. Slower: after its end the piece plays backwards, then forwards ("back and forth", `TransientLoopMode` 2), until the next piece. A tone is cut at its very start; a swell at its steepest rise.
- **LYNX `StretchMethod::beats`** (`TimeStretch.cpp` `beatsStretch`, `stretchdetail::beatsCuts`): LYNX's attack detector, each cut moved to the start of the 10 ms window before the steepest 10 ms RMS rise (−30…+50 ms); 16 ms linear crossfades (1–4 ms: clicks Live has not; 16 ms: 0.2–0.3 dB spectral deviation). Envelope correlation 0.90/0.98 (old transients preset) → 0.967/0.999.
- **Tones / Texture / Complex** use the spectral stretcher with 40 / 60 / 90 ms blocks, overlap 6, no attack splicing: 0.977 / 0.985 / 0.994 correlation, about 1 dB spectral deviation (2 dB before).
- Mapping: import WarpMode 0→beats, 1→tones, 2→texture, 4 and 6→complex, 3→Re-Pitch (no pitch keep); export beats/transients→0, tones/mono→1, texture→2, else 4.
- **Beats transposed** (round 175a, the Beats-transpose slice): Live resamples each piece by the clip's transpose (2^(st/12) faster, so higher and shorter), starts it at its own place on the grid and fills the gap back and forth. LYNX renders the same offline: `timeStretch (…, beats, semitones)` reads each piece with 4-point Hermite interpolation. An imported Beats clip with a transpose stores it in its channel's `sampler.stretchPitch` (saved in .lynx as `stretchPitch`). The stretched-sample cache keys on it, in memory and on disk, and the clip plays untransposed. On export the value is written back as `PitchCoarse`/`PitchFine`. Beats-up5 against Live: envelope correlation 0.754 → 0.944, spectral deviation 1.54 → 0.95 dB (the stretcher alone, outside the app). The other modes still transpose in real time.
- Open: the `TransientResolution`, `TransientEnvelope` and Texture `FluctuationTexture` parameters are not modelled.

## Live's .asd analysis files (round 175a, M2)

Live writes `<sample>.asd` next to each sample it has analysed (3,567 in the trial's Core Library). It uses the same binary
serialisation as `Preferences.cfg`: a schema of named records, then the data. Two records matter for auto-warp:

- `OnSets` (`Positions`, `TransitionEnergies`, `IsSet`): Live's transients. The data is a u32 count N, N u32 positions
  (sample frames, increasing), then N f32 energies.
- `WarpMarker` (`SecTime`, `BeatTime`, both f64): the warp markers Live stores for the sample. Data records are 0x0A
  "WarpMarker", a u32, then the two doubles. The loops store their start (0, 0) and one marker that gives the rate.

Read by `/mnt/e/lynx-work/ableton175a/m2/asd.py`. Measured against LYNX on the Core Library loops (`m2/onsets.txt`,
`m2/warp.txt`):

- Transients (±10 ms): LYNX's attack detector matches Live with F 0.81 on drums, but only 0.31 on tonal and 0.36 on
  textures. Live marks many soft onsets that LYNX doesn't. Lowering the threshold to 3 or 4.5 dB changed nothing.
- Tempo: Live uses the tempo in the file name for 148 of 156 named loops. For the others it mostly takes the length as
  a power of two of beats (33 of 47).
- Beat 0: the file's start, for 195 of 203 loops.
- LYNX's auto-warp agrees with Live's stored tempo for 162 of 203 loops without names, 148 of 156 with them, and on the
  start for 194 of 203.

## 13. Session view ↔ clip grid (round 181c, 2026-11-07)
Launch numbers read in Live 12's own Clip View on a set we wrote [LIVE: docs/analise/REA_rodada181a.md, 181b]:
- `LaunchQuantisation` 0…14 = Global, None, 8 Bars, 4 Bars, 2 Bars, 1 Bar, 1/2, 1/2T, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32 = `LaunchQuant`.
- `LaunchMode` 0…3 = Trigger, Gate, Toggle, Repeat = `LaunchMode`.
- `FollowActionA` 0…9 = No Action, Stop, Again, Previous, Next, First, Last, Any, Other, Jump = `FollowKind`. [INFERRED] `FollowActionB` uses the same numbers. `JumpIndexA/B`: Live shows the stored number itself, 1-based (5 shows "5", 0 an empty field) [LIVE, 181c]; LYNX's jump row = the number − 1. [INFERRED] it counts scenes from the top, not clips of the group.
- `GlobalQuantisation` (LiveSet) has no Global entry: it is the clip number − 1 (9 = 1/8; the default 4 = 1 Bar).

Import (the default, the user's choice of 2026-11-08; `AlsImportOptions::sessionOnPlaylist`, Settings › General › Workflow › Session clips of Live sets: Playlist, keeps 175a's placement):
- Each MIDI or audio track's `ClipSlotList` slot *s* → grid column = the track's Playlist track, row *s*. One clip per slot.
- A looping clip → one pass of its loop region `[LoopStart, LoopEnd)` with the slot's Loop on; a start marker inside the loop (`StartRelative` ≠ 0) is reported as approximated. A one-shot → `[LoopStart + StartRelative, OutMarker)` with Loop off. MIDI clips get their own pattern, audio clips the same channel and warp handling as arrangement clips.
- `LaunchMode`, `LaunchQuantisation`, `Legato`, `Name`, `Color`, and `FollowAction{FollowActionEnabled, FollowActionA/B, FollowChanceA/B, JumpIndexA/B, IsLinked, LoopIterations, FollowTime}` → the slot's settings.
- An empty slot with `HasStop` false → no stop button.
- Scenes: `Name`, `Color`, `Tempo` when `IsTempoEnabled`, `TimeSignatureId` when `IsTimeSignatureEnabled` (n / d; round 190fg: a launch gives the song that meter). Scene follow actions are reported (not built).
- A set whose slots are all empty adds no grid.

Export:
- The set gets one scene per grid row; every MIDI and audio track one `ClipSlot` per scene in the main and the freeze sequencer, a group one `GroupTrackSlot` per scene [§9 rule 6].
- A grid pattern clip → a MIDI clip in each channel track it has notes for (the arrangement's mapping); two grid clips of one channel in one scene keep the first (noted). A grid audio clip → the audio track of its Playlist track.
- Session clips have `Time` 0, the clip span as the loop region (`LoopOn` = the slot's Loop) and the slot's launch settings and follow actions. An empty slot without its LYNX stop button gets `HasStop` false (MIDI tracks use their channel's Playlist track).
- Scenes: name, colour, tempo and n/4 time signature with their enable flags; `GlobalQuantisation` = grid quantisation − 1.
- A song whose grid has clips but no Playlist clips exports no arrangement clip (the current-pattern fallback is for songs with neither).

## 14. Live's own devices → LYNX's own (slice N3, round 190bq, 2026-11-11)
Code: `src/core/AlsDevices.{h,cpp}` (the laws, one function per device) and `AlsImport.cpp` (`nativeEffectFrom`, the Simpler branch of `instrumentFrom`). Tests: `tests/AlsDevices190bqTests.inc`. Sources: the device elements of the 19 sets Live 12.4 ships (181 EQ Eight, 149 Compressor, 24 Glue Compressor, 38 Utility, 98 Reverb, 330 Simpler) [DATA], each parameter's own range in `MidiControllerRange` [DATA], Ableton's manual from memory [DOC]. Live was not run and its binary was not read in this round, so every statement about how Live *sounds* is [ASSUMED] until an A/B in Live; the list is in round 190bq's handoff and as [ASSUMED] tags in `AlsDevices.h` / `.cpp`.

A device parameter is `<Name><Manual Value="…"/>…</Name>`; switches are `true` / `false`; enumerations are indices.

| Live device (tag) | LYNX | Translated | Listed in the report |
|---|---|---|---|
| EQ Eight (`Eq8`) | Facet EQ | per band (curve A): on, type, frequency, gain, Q; Scale; output gain; L/R and M/S modes (curve B → right / side bands) | Adaptive Q on a shelf, a 48 dB/oct cut or a shelf outside the measured Q span, a ninth band in L/R or M/S, Q beyond Facet's range |
| Compressor (`Compressor2`) | Crest Compressor, Clean style | threshold, ratio (inf : 1 = Crest's limit), attack, release, auto release, knee, look-ahead, output gain, makeup switch, dry/wet, side-chain input track + gain + EQ + listen | RMS detection, values outside Crest's ranges, linear release, side-chain tap point, side-chain dry/wet; Expand mode is not translated (device dropped and listed) |
| Glue Compressor (`GlueCompressor`) | Crest Compressor, Bus style | threshold, ratio 2 / 4 / 10, attack and release steps, Auto release, range, makeup, dry/wet, oversampling, side chain | Soft clip |
| Utility (`StereoGain`) | Utility | gain, mute, phase L / R, channel mode, Mono, width, mid/side balance, balance | exact: gain within ±24 dB, mute, phase, channel mode, Mono, width and balance (in the matrix while its coefficients stay within ±2); approximated: wider matrices, gain beyond ±24 dB, mid/side balance; not applied: Bass Mono, DC filter |
| Reverb (`Reverb`) | Atrium | dry/wet, predelay, decay, size, input filter → low / high cut, Reflect / Diffuse → early/late, Chorus → late modulation, Spin → early modulation, shelves → bass / high decay multipliers, density → diffusion | Freeze, Stereo, Shape, Scale |
| Simpler (`OriginalSimpler`) | Sampler channel | (besides zones and volume envelope) transpose, volume, pan, filter type / frequency / resonance, filter and pitch envelopes, LFO → volume / pan / cutoff, voices, glide, One-Shot fades and Gate, Classic loop and region, Slice mode (stored points, by region), Warp (one tempo) | filter slope / circuit / drive / key tracking, velocity sensitivity, LFO → pitch, synced LFO rate, Spread, random pan, loop crossfade |

Laws that carry a unit conversion:
- **EQ Eight Q → Facet Q** (Facet's prototypes, `MEASURE_fabfilter.md` §1; Live's side measured in Live 12.4, round 190cw renders, fits in round 190cx): bell and notch `√2·Q` (Live = the textbook bell, 0.03…0.08 dB); 12 dB cuts `√2·Q` (textbook, 0.08 dB); shelves: Live's Q acts as the cookbook Q `0.71·(Q/0.71)^0.394` (Q 0.71 → 0.71, Q 2 → 1.068; best fits 0.709 / 1.068, measured on a +12 dB low shelf only), Facet `(Qs/0.7071)^(1/0.4697)`; 48 dB cuts: an 8th-order Butterworth at Q 0.71 with all four section Qs scaled by `1 + 0.2611·ln(Q/0.714)` (Q 0.5 / 0.71 / 1 → × 0.907 / 0.999 / 1.088, fit 0.14 dB; four equal sections are 2.2 dB off at best) — Facet holds it with its cut law "all sections" (`facet::cutLawParam`, set by the importer only; the default law and every older project are unchanged). Adaptive Q (bells): `Q × AdaptiveQFactor^(|gain|/2)` (1.12 in every saved device, ≈ Q·10^(|gain|/40); Q 2 at ±12 dB → 3.95, measured 3.97 / 3.95). Mode order 0…7 = low cut 48, low cut 12, low shelf, bell, notch, high shelf, high cut 12, high cut 48. Scale −200…200 % → Facet's 0…200 % with the gains turned over when negative.
- **Compressor**: Threshold is a linear gain (0.000316…1.995) → dB; Ratio's largest float = inf : 1; times in ms; look-ahead index 0 / 1 / 2 = 0 / 1 / 10 ms; side chain `AudioIn/Track.<id>/<tap>` → `EffectSlot::sidechain` = that track's insert.
- **Glue**: attack index → 0.01 / 0.1 / 0.3 / 1 / 3 / 10 / 30 ms; release index → 0.1 / 0.2 / 0.4 / 0.6 / 0.8 / 1.2 s, 6 = Auto; ratio index → 2 / 4 / 10; Range 70 dB = no limit.
- **Utility**: `out = gain · B · W · A · in`, A = phase switches then channel mode (0 Left, 1 Stereo, 2 Right, 3 Swap), W = Mono or `M ± width·S` with M = (L+R)/2, S = (L−R)/2, B = the balance, constant power with a boost: L × √2·cos((b+1)π/4), R × √2·sin((b+1)π/4) (+0.5 → 0.541 / 1.307). All three measured in Live 12.4 (round 190cw r13–r17, exact to 1e-4); the balance's place after the width stage is assumed (measured alone).
- **Utility's Gain under a macro or an envelope** (round 192f): the stored Gain may be an old value [DATA: Live's Patience
  demo, −240 dB under a macro at 127 = 0 dB], so the range it is moved over decides the part beyond the knob's ±24 dB
  (hidden parameter 6): none while the range's top is within ±24 dB, else the knob's top is the range's top. The knob covers
  48 dB. A macro range that is wider and reaches above +24 dB (Live's default, silence … +35 dB) is right where the macro
  stands (automated: at its highest); from the middle, turned up by hand, it reaches +24 dB instead of +35. [ASSUMED: a
  macro moves the Gain along the knob's travel, as a clip's modulation does.] An envelope with a single point keeps the
  stored value. Projects imported with 0.1.35 / 0.1.35.1 keep what they were saved with: import the set again.
- **Simpler**: voices index 0…14 → 1…8, 10, 12, 14, 16, 20, 24, 32; envelope times ms → s; filter-envelope amount semitones → octaves; a Slice-mode Simpler plays its first slice on C1 in Live and on key 60 in LYNX, so its notes move up 24 keys on import.

Drum Rack pads keep the pad Simpler's sample, tuning, volume and pan only (one report line). A device element without its parameters (another Live version, a stub) is not translated and is dropped and listed as before. Since lot 2 (§15) automation and rack macro mappings follow a converted device's parameters where the parameter has a LYNX control.

**Export:** no Live-native device is written yet. `alsdev::liveUtilityOf` gives a LYNX Utility's exact Live settings (gain / mute / phase / channel mode / Mono, balance centred) and is tested, but a new device kind needs a skeleton and a load test in Live (§9), which this round could not run.

## 15. Live's own devices → LYNX's own, lot 2 (round 190cf, 2026-11-11)
Code: `src/core/AlsDevicesLot2.cpp` (laws and translators, declared in `AlsDevices.h`), `AlsDevices.cpp` (`effectFromLiveDevice` dispatch and the parameter links of lot 1's devices), `AlsImport.cpp` (`nativeEffectFrom`, `effectsFrom`, `rackDeviceFrom`, `midiEffectFrom`). Tests: `tests/AlsDevices190cfTests.inc`. Sources as in §14: the device elements and `MidiControllerRange` of the 19 shipped sets [DATA], Ableton's manual from memory [DOC]; Live was not run and its binary was not analysed (names from an older static string dump only), so enumeration orders and curve shapes marked [ASSUMED] in the code wait for an A/B in Live (list in the round's handoff).

| Live device (tag) | LYNX | Translated | Listed in the report |
|---|---|---|---|
| Delay (`Delay`) | Echoform, Clean mode | per side: synced sixteenths (1…6, 8, 16) as a note value, or the free time in ms; Link; ping-pong; feedback; freeze; band-pass → low cut + high cut; time modulation rate / depth; dry/wet | 5 sixteenths or an offset (held in ms at the set's tempo), filter modulation, transition mode, linear dry/wet law |
| Echo (`Echo`) | Echoform, Clean mode | per side: division / sixteenths with straight, triplet, dotted modes, or ms; link; feedback (inverted listed); channel mode stereo / ping-pong; input and output gain; high-pass / low-pass → low cut / high cut; modulation rate / depth; dry/wet | Mid/Side mode, filter resonance, Reverb, Noise, Wobble, Gate, Ducking, stereo width, envelope modulation |
| Multiband Dynamics (`MultibandDynamics`) | Prism Multiband, 2 or 3 bands | crossovers, per band: on, one action (above or below the threshold, as compression / limit / expansion / upward lift), thresholds with the band's input gain folded in, output gain, attack, release; Amount; Time; output | a band's second action, RMS detection, times beyond Prism's ranges, soft knee as a fixed 6 dB knee |
| Auto Filter (`AutoFilter`, `AutoFilter2`) | Filter | low-pass / high-pass / band-pass, cutoff (pitch → Hz in the older device), resonance → Q (§16), 12 / 24 dB slope, dry/wet | LFO, envelope follower, circuit / drive, band pass peak level, Q over 12; notch and morph types are not translated (device dropped and listed) |
| Saturator (`Saturator`) | Ember Saturator | drive (negative drive → input gain), curve → the fitted Ember curve with drive / output offsets (§16), output, dry/wet, auto gain off | Color filters, output clip, DC filter, the curve itself (named) |
| Overdrive (`Overdrive`) | Distortion | drive, tone, dry/wet | band-pass before the drive, Dynamics |
| Limiter (`Limiter`) | Apex Limiter, Clean style | gain, ceiling, release, look-ahead, stereo link, true-peak mode | negative gain, release above 1 s, auto release, 6 ms look-ahead, Soft Clip mode, Mid/Side routing, Maximize |
| Gate (`Gate`) | Sentry Gate, Classic style | threshold (linear → dB), attack, hold, release, floor → range, Flip → ducking, look-ahead, side-chain input + high pass / low pass | Return (hysteresis), other side-chain EQ shapes, side-chain dry/wet |
| Compressor in Expand mode (`Compressor2`, Model 2) | Sentry Gate, Upward style | threshold, expansion ratio 1 : n → lift of (n − 1) dB per dB over the threshold, attack, release, output gain | dry/wet, makeup, the release of the lifted gain |
| Channel EQ (`ChannelEq`) | EQ | low / mid / high gains (linear → dB), mid frequency, output | 80 Hz high pass, mid frequency outside 200 Hz … 5 kHz |
| Chorus-Ensemble (`Chorus2`), Chorus (`Chorus`) | Chorus | rate, amount → depth, feedback, dry/wet | Ensemble and Vibrato modes (named), width, warmth, high pass, output gain; the older device's two delay times |
| Auto Pan (`AutoPan`) | Auto-pan | only as a panner (phase 180°): synced rate → period in beats, free rate in Hz, amount → depth | LFO shape, offset, Spin, Invert; as a tremolo (phase 0° / 360°) it is not translated (device dropped and listed) |
| Redux (`Redux2`) | Lo-fi | sample rate → hold length, bit depth, dry/wet | Jitter, quantiser shape, pre / post filter |
| Arpeggiator (`MidiArpeggiator`) | the channel's arpeggiator | style → up / down / up-down / up & down (the ends twice) / random, synced rate (1/128 … 1/1) or free rate in beats, gate, steps of 12 semitones → octave range | other styles (nearest named), Repeats, Retrigger, velocity decay, Hold, Offset, Groove |
| Pitch, Velocity, Chord, Note Length (`MidiPitcher`, `MidiVelocity`, `MidiChord`, `MidiNoteLength`) | written into the notes of the track's clips | transpose with its key range; velocity range / out range in Clip, Gate and Fixed modes; chord shifts with their velocities; free note length | notes played live are not changed (one line each); Velocity's Drive / Compand / Random, Chord's Chance / Strum, Note Length on note-off or synced |

Where MIDI effects are read: before the instrument on a MIDI track, and at the head of the chain of a one-chain Instrument Rack. A Chord or Note Length behind an Arpeggiator cannot be written into the notes and stays unsupported; Scale, Random and MIDI effects inside multi-chain racks stay unsupported.

Laws that carry a unit conversion:
- **Echoform**: sixteenth counts index 0…7 → 1, 2, 3, 4, 5, 6, 8, 16 sixteenths; a time that is a note value × straight / dotted / triplet goes to the note sync, any other to ms at the set's tempo. Feedback gain g → Echoform value g / 2. Delay's band-pass (centre f, width w octaves) → low cut f·2^(−w/2), high cut f·2^(w/2). A linear dry/wet d → the equal-power mix value with the same wet : dry ratio, `(2/π)·atan(d / (1 − d))`.
- **Multiband Dynamics**: the saved "ratio" r is a slope. Above the threshold the output rises (1 + r) dB per dB: r = −0.75 → 4 : 1, r = −1 → limit, r > 0 → upward expansion. Below it the output falls (1 − r) dB per dB: r > 0 lifts quiet signal (upward compression), r = 1 holds it at the threshold, r < 0 expands downwards. Amount scales r; Time scales attack and release. A band's input gain g moves its thresholds by −g at Prism's input and adds to its level.
- **Auto Filter** (resonance law superseded by §16): the older device's cutoff is a pitch, Hz = 440·2^((n − 69)/12). Resonance r (older device 0…1.25, new 0…1) → the cookbook Q = 0.7071·12.5^r, clamped to the Filter's 0.5 … 12. Measured in Live 12.4 (round 190cw r18 / r19, fitted in 190cx): a low pass at 1 kHz with r = 0.5 is the cookbook biquad at Q 2.49 (new) / 2.50 (older) within 0.02 dB, the two tags the same curve within 0.035 dB once the new device's Output (a linear gain: 0.5 = −6.02 dB, listed when not 1) is taken out; 0.7071 at r = 0 is assumed, so the law rests on one point.
- **Saturator** (curve mapping superseded by §16) curve type 0…7 (Live 12.4's menu, round 190cw): Analog Clip, Soft Sine, Bass Shaper, Medium Curve, Hard Curve, Sinoid Fold, Digital Clip, Waveshaper → Ember's tube, tape, tube, tape, transistor, fuzz, transistor, fuzz.
- **Gate / Compressor**: thresholds are linear gains → dB; Gate's floor ("Gain") −75 dB is "−inf dB" in Live 12.4 → Sentry's deepest floor (100 dB, a full gate), above it the floor in dB; Gate look-ahead index 0 / 1 / 2 = 0 / 1.5 / 10 ms; Limiter look-ahead index = 1.5 / 3 / 6 ms.
- **Redux → Lo-fi**: the Lo-fi holds n = 44100 / rate whole samples and quantises to 2^bits levels.
- **Arpeggiator**: synced-rate index 0…13 = 1/128, 1/96, 1/64, 1/48, 1/32, 1/24, 1/16, 1/12, 1/8, 1/6, 1/4, 1/3, 1/2, 1/1 [DATA: default 8; DOC]; gate % → 0…1.

**Automation and macros.** Each translator also returns, per Live parameter it maps continuously, a link `{Live parameter path, LYNX parameter, law}`. An arrangement envelope whose `PointeeId` is such a parameter's `AutomationTarget` becomes an automation of that effect parameter with every point passed through the law; a rack macro mapped onto it (`KeyMidi`, channel 16) becomes a `RackMapping` whose ends are the law of the mapping's `Min` / `Max`. Mappings and envelopes onto a setting with no LYNX control are listed. Envelopes onto devices inside a rack and clip envelopes are still listed as unsupported.

## 16. Time signature changes, the loop switch and the tempo lane range (round 190cg, 2026-11-11)
- Signature changes: an `AutomationEnvelope` of the main track whose `PointeeId` is the `Id` of `DeviceChain/Mixer/TimeSignature/AutomationTarget`, holding `EnumEvent`s. The value is the signature code of §4 (99 × denominator exponent + numerator − 1, 201 = 4/4); the first event sits at −63072000 like every envelope [DATA]. Later events are taken to be in beats [inferred, needs a live check]. Import: each event after the start → a time-signature marker. Export: the start signature (with its denominator) in `TimeSignature/Manual`; the envelope is written only when the song has later signature markers.
- `Transport/LoopOn` is the loop switch; `LoopStart` / `LoopLength` hold the brace whether the loop is on or off [DATA: a new set has LoopOn false, LoopStart 8, LoopLength 16]. Import keeps the range and sets `Song::loopOff` from the switch; export writes the range whenever the song has a time selection.
- `Mixer/TempoAutomationViewBottom` / `Top` (60 / 200 in a new set) are the BPM range the tempo lane shows [DATA]. Kept both ways in `Song::tempoViewLow/High`; LYNX's lane does not draw with it yet.

## 17. Device laws refit to Live 12.4.16's renders (round 190da, 2026-11-12)

Round 190cz rendered 190 tracks in Live 12.4.16 (an impulse, a sweep, sines, noise and a 1 kHz staircase through one
device each, 48 kHz float); round 190da fitted the laws and ran every case through the importer and LYNX's engines
(before / after tables: `/mnt/e/lynx-work/als190cf/HANDOFF.md` § Round 190da). The laws now in `AlsDevices*.cpp`:

- **Auto Filter**: both tags are cookbook biquads at the cutoff, Q = 0.5 + 2x / (1 − x) (Q does not depend on the cutoff;
  low, high and band pass share it). Older device x = min(r, 0.9) (Q 0.5 … 18.5); new device x from its measured table
  (0.5 → 2.49, 0.9 → 17.86, 1 → 35.78; r above 1 acts as 1). The 24 dB/oct slope adds a second stage of the same type
  with Q2 = 0.5 + x / (1 + x): LYNX's Filter got an appended Slope parameter (0 = 12 dB/oct, every older project) that
  runs that pair. Live's band pass peaks at its Q (the cookbook "constant skirt" form); the Filter's at 0 dB (listed). Q
  over the Filter's 12 is listed.
- **EQ Eight**: 48 dB cut section scale 1 + 0.2632·ln(Q / 0.7071) (exact at Q 0.1 … 10, low and high cut); shelves: Live's
  Q is a fixed cookbook Q, the same for both shelves and every gain (13-point table Q 0.1 … 18, a quintic in ln Q);
  Adaptive Q: Q × AdaptiveQFactor^(|gain × Scale| − 6) on bells and, when AdaptiveQAffectsShelves, on the shelf's cookbook Q.
- **Utility**: mid/side balance m: mid × min(1, 2 − m), side × min(1, m); the balance comes after width / mono / mid-side.
- **Glue Compressor**: Range ≤ 40 stops the gain reduction at 1.1727·Range − 2.197 dB; from 50 up no limit (Crest's 60 dB).
  The detector weighting seen in the rendered preset is its own side-chain EQ (high pass 200 Hz), which the importer
  already carries.
- **Saturator**: Drive is a gain before a memoryless curve (Waveshaper excepted). Per type, the Ember curve and drive /
  output offsets fitted on the curves at drive 0 and +12 dB (`AlsDevicesLot2.cpp`, `saturatorFit`).
- **Reverb**: Live's 1 kHz T30 ≈ 0.91 × Decay → Atrium's decay 0.94 × Decay; the loop's high shelf (gain g) → Atrium's
  High mult 1 / (1 + 0.08·(−20 log10 g)·Decay). Atrium's fully wet tail is louder than Live's (listed with the measured sizes).

## 18. Live's own devices → LYNX's own, lot 3, and the envelopes of racks and plugins (round 190ed, 2026-11-12)
Code: `src/core/AlsDevicesLot3.cpp` (laws and translators, declared in `AlsDevices.h`), `AlsDevices.cpp` (dispatch),
`AlsImport.cpp` (rack / plugin envelopes, the Peak Controller links, the synths). No Live render of these devices
exists yet: every law that is not plain unit maths is [ASSUMED] and listed in the round's handoff
(`/mnt/e/lynx-work/als190ed/HANDOFF.md`, "needs live render").

| Live device (tag) | LYNX | Translated | Listed in the report |
|---|---|---|---|
| EQ Three (`FilterEQ3`) | Prism Multiband, 3 bands, minimum-phase (the crossover sum), no dynamics | FreqLo / FreqHi → crossovers, Slope → 24 / 48 dB/oct, GainLo / Mid / Hi (linear) → band levels (dB), kill switches and −inf gains → the bands that still sound are soloed | the pair (fitted), gains under −30 dB, all bands off (Prism's lowest output) |
| Drum Buss (`DrumBuss`) | **Anvil Bus**, LYNX's own drum-bus engine (round 190fk, §24; until then a rack "Drum Buss": Ember Saturator → Facet EQ → Crest Compressor → Shell Channel, which projects that already hold it keep) | every control one to one: Drive / Drive type / Crunch / Damping / Transients / Boom amount, frequency, decay / Comp / Input Trim / Output / Dry/Wet → the engine's own; Live's envelopes and macros on them reach the engine through `links` | Boom audition (listed); drive amounts between 0 / 25 / 50 / 100 %, the type EQ below 100 %, Boom and Crunch away from 0.5 are interpolated / scaled (reported) |
| Auto Filter's LFO / envelope follower / side chain | a Peak Controller (FL's internal-controller link) in front of the Filter — or at the end of the side-chain source track's insert — whose output 0 (peak + LFO) drives the Filter's cutoff through a 33-point curve | LFO rate (Hz at the set's tempo, or synced), shape, phase offset, amount; the follower's amount and release (a straight fall); the cutoff's base | amounts (law assumed), the follower's attack, stereo LFO offset, falling saw, inside a rack (no link possible) |
| Operator (`Operator`) | Tetra, LYNX's own 4-operator FM synth (round 190hs, `core/FmSynth.h`, `core/AlsDevicesFm.cpp`) | every Operator value Tetra has, as Live stores it: the 4 operators (on, level, wave 0 … 22, coarse / fine, fixed frequency and its range, feedback, phase, retrigger, level < velocity / key, LFO / pitch envelope switches, the envelope with its levels, slopes, loop mode, loop time, repeat, time < velocity, the user wave's 64 partials), algorithm 0 … 10, volume, pan, transpose, tone, spread, voices, retrigger, glide, time, the LFO (wave, range, rate, sync rate, retrigger, amount, amount A, filter switch, its envelope), the pitch envelope, the filter (type, slope, circuit, frequency, resonance, morph, drive, velocity / key, envelope amount, its envelope), the shaper; the wheel range → the channel's pitch range | listed in the report: pan by key / random pan, envelope time by key, LFO rate by key, LFO amount by velocity, LFO and pitch envelope destination B, the MIDI modulation routings, Osc < Vel, legacy filter mode; laws and their evidence: `docs/analise/REA_rodada190hs.md` |
| Wavetable (`InstrumentVector`) | Helix, LYNX's own wavetable synth (round 190ja, `core/WavetableSynth.h`, `core/AlsDevicesWt.cpp`) | every Wavetable value as Live stores it (`Voice_…` parameters: both oscillators with position, effect mode and its two values, transpose, detune, pan, gain; the sub; both filters with type, circuit, slope, frequency, resonance, drive, morph; routing; the amp envelope and envelopes 2 / 3 with times, slopes, values, loop mode; both LFOs; time, global mod amount, unison mode / voices / amount, transpose, glide, volume, mono / poly, voices, HiQ) and the 52 × 13 modulation matrix (`ModulationConnections`, rows by position, their `TargetName` follows the effect modes); `SpriteName1/2` → the closest LYNX table (Live's tables are Live's content: never read; the pairs come from black-box renders, `core/WavetableMatch.inc`); Pitch ← Pitch Bend → the channel's pitch range. Export: the same values back into a Wavetable device (skeleton from Live 12.4's default Wavetable preset, `tools/als_skeleton_add.py`), the LYNX table names in the device's info text | listed in the report: each oscillator's table pair (Live's name → LYNX's, "its frames differ"), user wave tables (`UserSprite`), HiQ, a non-integer bend range; laws and their evidence: `docs/analise/REA_rodada190ja.md` |
| Drift (`Drift`) | the built-in synth | oscillator 1 / 2 types → nearest waves, transposes, detune, levels, noise; filter I / II (12 dB / 24 dB ladder), frequency, resonance, key tracking; envelope 1 (amp ADSR); voice mode mono; glide; volume | the pair (fitted), shape, high pass, envelope 2 / LFO / cycling envelope / matrix, drift, stereo / unison voices |

**Envelopes (arrangement automation).** Before lot 3 only envelopes on mixer, tempo, sends and the parameters of converted
devices on a track's own chain came in. Now also:
- a rack's own macro (Audio Effect Rack on an insert → `effectParam` slot parameter k; Instrument Rack on a channel →
  `channelParam` k; 0 … 127 → 0 … 1);
- a converted device inside a rack, a plugin inside a rack, a nested rack's macro: a free macro of the outer rack (no
  mapping, no name, not under an envelope itself) is mapped over the target's whole range, set to the target's value
  (nothing moves), excluded from Rand and variations and named after the parameter; the envelope drives that macro through
  the device's law;
- a VST2 plugin's parameter (`ParameterId` = its index [model]) on an insert or as the track's instrument;
- a Simpler's filter frequency / resonance → the Sampler's Cutoff / Resonance knobs.
(round 190ek) A VST3 plugin's parameter on an insert or as the track's instrument is carried by the plugin's own
ParamID: slot k = its place among the device's parameters with an id (`ParameterId` ≥ 0), the ParamIDs written into
the plugin's state as FL's record 4 so the plugin host puts slot k on the plugin's own parameter when it opens it; Live's
plain values are mapped linearly over the saved `MidiControllerRange` (exact for 0 … 1; another range is listed as
approximate). Inside a rack it stays listed. Envelopes of devices LYNX does not translate stay listed as "Automation of a
device parameter (track)".

## 19. Lot 3 refit to Live 12.4's renders (round 190ek, 2026-11-12)
Evidence: round 190ei's renders and saves (`/mnt/e/lynx-work/live190ei/`: RESULTS.md, CASES.md, renders, the VST3 save),
re-analysed with LYNX's own renders of the same devices (`/mnt/e/lynx-work/als190ek/`: measure3.cpp runs the importer's
translations on the same stimuli, compare3.py scores both against Live; dbfit / dbeval try every Ember curve on the
Drum Buss staircases). Live's devices were not decompiled; renders, the menus' shots, Live's own saves and the rate
labels read as plain strings from Live's engine binary were used.
- **Auto Filter (new device).** `Lfo_Amount` 94 semitones per 1.0 (0.5 → ±47 st), `Envelope_Amount` 96 semitones per
  1.0 at a full-scale peak; `Lfo_TimeMode` 0 Hz, 1 time (`Lfo_Time` s), 2 synced, 3 triplet (× 2/3), 4 dotted (× 1.5),
  5 sixteenths (`Lfo_Sixteenth`); `Lfo_SyncedRate` 0 … 21 = the older `BeatRate` table turned round (8 bars … 1/64:
  index 9 = 3/8 = 1.5 beats measured; the engine holds the same 22 labels for both).
- **Auto Filter (older device).** `ModHub` 0.94 semitone per unit at a full-scale peak (linear in the peak); LFO shapes:
  0 sine (0 rising at song time 0), 1 square (+ first), 2 triangle (from the bottom: the controller's is shifted half a
  cycle), 3 saw up, 4 saw down (alone: the rising saw with the curve turned over), 5 and 6 random steps four per cycle.
  The Peak Controller follows a sine's peak exactly; on noise it reads about 1.9 × Live's follower (block peak vs a
  smoothed one) and it has no attack (Live's side-chained kick peaks 80 ms after the hit).
- **Drift.** `Global_VoiceMode` 3 = Unison (menu: Poly, Mono, Stereo, Unison); 2 and 3 listed.
- **Drum Buss.** As in the §18 table; the laws and their fits are in `AlsDevices.h` (`namespace drumbuss`).
- **Unchanged and pinned by tests:** EQ Three (flat within 0.31 dB, Slope 0 / 1 = 24 / 48 dB/oct, kills, gains,
  FlatResponse has no effect), Drift's oscillator maps (Operator: round 190hs, Tetra), filter slopes and
  envelope 1.

## 20. Drum Racks in and out (round 190ec, 2026-11-12) [DATA]

Read from the Drum Racks of the 19 shipped Live 12 / 11 sets and the Core Library's Slicing and pad defaults (format
only; nothing of their content is used). `DrumGroupDevice` has every member of the other racks (`Branches`, macros,
variations, the chain selector) plus:

- `ReturnBranches/ReturnBranch` (the return chains: `DeviceChain/AudioToAudioDeviceChain/Devices`, a `MixerDevice` whose
  `SendInfos` hold one `AudioBranchSendInfo` per return, all at the floor with `EnabledByUser` false);
- views: `ArePadsVisible`, `IsMidiSectionVisible` (the chain list's I/O), `AreSendsVisible`, `IsReturnBranchesListVisible`,
  `PadScrollPosition` (the pad view's top row counted from the top of 32 rows of 4: 19 shows C1…D#2 at the bottom),
  `ShowsZonesInsteadOfNoteNames`, `RangeTypeIndex`.

A `DrumBranch` adds `BranchInfo {ReceivingNote = 128 − key (0 = all notes), SendingNote = the key its devices get (60 in
every kit but Drums Lesson's tuned pads), ChokeGroup 0 none / 1…16}`, and in its `MixerDevice`:

- `SendInfos/AudioBranchSendInfo {Send (linear gain, Min 0.0003162277571 = −70 dB = off, Max 1 = 0 dB), EnabledByUser,
  Index (the return chain)}`;
- `RoutingHelper/Routable/Target`: `AudioOut/None` = the rack's output; `AudioOut/Track.<track Id>/DeviceIn.<device Id>.R<k>,ChainIn`
  = into return chain k of that Drum Rack (Drums Lesson sends all 16 pads into "a Mix Bus" this way, their send to that
  return switched off: `EnabledByUser` false). The display strings beside it are not reliable ("No Output" for both).

LYNX (core/Rack.h `drum`): a pad chain's zone takes its Receive key (or all keys) and hands its devices the Play note; a
note into a pad of a choke group cuts the instrument of every other pad of the group; a chain's mixer feeds the rack's
output or a return chain, and one cable per return carries its send (post the chain's volume and pan: a live check). The
import builds that rack (option `drumPadsAsChannels` keeps the import before 190ec: one sampler channel per pad); the
pads' Simplers become full Samplers (§14) and a Slice-mode Simpler on a pad no longer moves the track's notes. The
export writes the Drum Rack from its own skeletons (tools/als_skeleton.py `--drum12`): pads, sends, Audio To, return
chains, views, and a pad's LYNX Sampler as a Simpler (One-Shot when it plays the whole sample, else Classic with its
envelope; volume, pan, transpose, reverse; one sample part per zone or the sample with its region in frames, from
`AlsExportOptions::sampleFormat`). Live's Slicing defaults (Defaults/Slicing) hold one `DrumBranchPreset` each: "Default"
is a Classic Simpler with a 50 ms release, one voice, `ChokeGroup` 1; the drum ones are One-Shot, polyphonic, no choke;
LYNX's Slice to Drum Rack templates follow those facts with its own names.

## 21. The warp modes' own settings (round 190fm, 2026-11-13)

Evidence (round 190fm, `/mnt/e/lynx-work/realive190fm/LIVE-FACTS.md` §1): Live 12.4's own schema
(`Resources/Schema/12.0_12402.txt`), the 642 audio clips of the 19 shipped sets, the strings of Live's binaries and REA's
read of Live's Push "Simpler decoration" script (`ableton/v2/control_surface/simpler_decoration.pyc`, Python 3.11 byte
code, constants only, evidence `ev_59c086ca…`).

- `AudioClip` (and `SampleWarpProperties` of Simpler / Sampler parts) carry after `WarpMode`: `GranularityTones`,
  `GranularityTexture`, `FluctuationTexture`, `TransientResolution`, `TransientLoopMode`, `TransientEnvelope`,
  `ComplexProFormants`, `ComplexProEnvelope` [SCHEMA]. Defaults in every shipped clip: 30, 65, 25, 6, 2, 100, 100, 128 [DATA].
- `TransientResolution` = Beats › Preserve: 0 … 6 = 1 Bar, 1/2, 1/4, 1/8, 1/16, 1/32, Transients [REA: the decoration's
  7-item resolution list in that order]. `TransientLoopMode` 0 / 1 / 2 = Loop Off, Loop Forward, Loop Back-and-Forth
  [STR + 175a's measured default]. `TransientEnvelope` 0 … 100 [REA].
- Ranges [REA, the decoration's parameter table]: Tones Grain Size 12 … 100, Texture Grain Size 2 … 263, Flux 0 … 100,
  Formants 0 … 100, Complex Pro Envelope 8 … 256.

LYNX (`SamplerSettings::warpModes`, `core/WarpModes.h`, `core/TimeStretch` `StretchOptions`):
- Import reads all eight into the audio channel (clips with other settings get channels of their own); export writes them
  back, and WarpMode 6 (Complex Pro) is kept as a flag so it is written back as 6. .lynx keeps them as `warpModes` (nine
  numbers, only when not the defaults).
- Rendered offline: Beats Preserve on a note grid (cuts where the output reaches each multiple of the division; 1 bar is
  taken as 4 beats), Transient Loop Mode and Transient Envelope, Tones / Texture Grain Size (the spectral block scaled by
  size / Live's default, 10 … 250 ms).
- Round 190gx re-measured Beats on Live 12.4's W1 renders (`/mnt/e/lynx-work/livefacts190gx/warp/REPORT.md`, black box):
  transient cuts sit on the attack itself (LYNX's were 10 ms early) and a transient piece starts within 2 ms (grid pieces
  keep the 16 ms crossfade); Loop Off = a linear 10 ms fade ending at the next transient, then silence; Back-and-Forth
  mirrors 20 ms before a transient piece's end (Live: 21.5–30 ms; grid pieces at their end) and Forward loops the piece's
  second half from there (5 ms crossfade); Transient Envelope = unity up to the piece's own end, then an exponential decay
  of the fill, τ = 15.5 ms at 0 and 98 ms at 50 (geometric between, assumed; 100 = none). These change Beats renders
  that have a fill or transient cuts (measured fixes; the other modes render as before).
- Not matched yet (reported there): Live's transient detection on sustained voice (it cuts at pitch changes), Texture
  Flux, Complex Pro Formants, the grain-size law at the extremes.
- Kept but not rendered (import report lines): Texture's Flux, Complex Pro's Formants and Envelope (Complex Pro plays as
  Complex).
- The Clip View shows the mode's settings under the mode chooser; an edit from a grid clip whose channel other clips play
  gives that clip its own copy of the channel first (owner decision O16), so only that clip changes, as in Live.

## 22. Grooves in and out (round 190fm, 2026-11-13) [SCHEMA, DATA]

Live 12.4's schema (`Resources/Schema/12.0_12402.txt`, lines 2742-2760) and the shipped sets (7 of 19 hold a groove; a
Live 11.0.12 public set saves the same members) give:

- `LiveSet/GroovePool {LomId, Grooves, DefaultGrooveId, GroovesListWrapper}`. Live 11's pool has no `DefaultGrooveId`.
- `Grooves/Groove Id="n" {LomId, Name, Clip/Value/MidiClip (the template), Grid, QuantizationAmount, TimingAmount,
  RandomAmount, VelocityAmount, Annotation, Selection, SourceContext}`. `Grid` 0…5 = 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
  (LYNX's `GrooveBase` numbers). The amounts are percent (Velocity −100…100). `SourceContext` is empty for a groove
  that came from no file, else it names the library file it was loaded from.
- A clip (MIDI or audio, Arrangement or Session) refers to a groove by `GrooveSettings/GrooveId` = the `Id` attribute
  of a pool `Groove` (sets with `<Groove Id="0">` use 0; −1 = none, 492 clips in the shipped sets).
- `DefaultGrooveId` is a pool groove's id or −1 (Live's default set: 4, its one groove "Swing 16ths 66").
- The global amount is the main track's `Mixer/GlobalGrooveAmount` (`Manual` in percent; `MidiControllerRange` 0…131.25).

Import (`AlsImport.cpp readGroovePool`, `grooveOfClip`): every pool groove → LYNX's pool (`groove::fromGrooveElement`,
the same reader as a user's `.agr`: the template's notes inside its loop, the loudest per Base slot, become the points);
`GlobalGrooveAmount` → the pool's amount (above 130 % kept at 130 %, reported); an Arrangement MIDI clip's `GrooveId` →
the Playlist clip's groove (`Clip::groove`), a Session MIDI clip's → its slot's groove. Reported: a groove on an audio
clip (LYNX's grooves play on MIDI clips), a `GrooveId` that is not in the pool, a `DefaultGrooveId` (LYNX has no
default groove for new clips), an `Annotation`, and the groove law itself as approximate (LYNX's arithmetic of
REA_rodada190bv.md §3; Live's is not measured: needs a live check).

Export (`AlsExport.cpp groovePool`, `grooveNode`): the skeleton's pool gets one `Groove` per pool groove, written member by
member in the schema's order by the exporter's own code (no skeleton of a groove; its template is the exporter's own
`MidiClip` with one note per point, key 60, a 64th long, `Velocity` = the accent, `LoopOn` true); `Id` = the groove's
index in LYNX's pool; `SourceContext` empty, `Annotation` empty, `Selection` false; `DefaultGrooveId` −1 (Live 12
only); `GlobalGrooveAmount` = the pool's amount × 100 (100 % for a project without grooves; the Live 12 skeleton held
0). A Playlist pattern clip's and a grid slot's groove → `GrooveSettings/GrooveId`. Needs a live check: that Live 12.4
opens such a pool (the members and order are the schema's and the shipped sets'), and whether Live measures a groove
from the clip's start (LYNX: the pattern's own ticks) for a clip whose start is not on the groove's length.

## 23. Live's own devices → LYNX's own, lot 4 (round 190fm, 2026-11-13)
`src/core/AlsDevicesLot4.cpp` (laws and evidence tags in `core/AlsDevices.h`). No render of these devices exists yet: what
is not plain unit maths is [ASSUMED] and listed with the Live settings to render in the round's report
(`/mnt/e/lynx-work/realive190fm/sub-dev.md`). Menu orders were settled from Live's own Core Library presets on this
machine, read-only: a preset's name against the value it stores (nothing of them is in LYNX).

- **Hybrid Reverb** (`Hybrid`) → an Audio Effect Rack "Hybrid Reverb". `Algorithm_Type` 0 Dark Hall, 1 Quartz, 2 Shimmer,
  3 Tides, 4 Prism [DATA: the type-specific parameters the 256 Core Library devices move per type]. `Routing` 0 Serial,
  1 Parallel, 2 Algorithm, 3 Convolution [ASSUMED order; DATA: the four presets on 3 leave the blend at 0, the ones on 2
  hold algorithm-sized decays]. Dark Hall / Quartz / Tides / Prism → Atrium (Decay = its RT, Size, Damping → high
  multiplier, Diffusion, Modulation → late modulation depth, Dark Hall's bass multiplier / crossover, Prism's two
  multipliers at its crossover); Shimmer → Halo (PitchShift ±12 = Halo's Shift, Shimmer = the shifted feedback, Decay
  through Halo's Size law). The convolution half: the set's `ImpulseResponseHandler/SampleSlot/Value/SampleRef` (and the
  `SampleSlotTrueStereo` right file) is looked up on this machine (the set's folder, the library roots, and the
  `Builtin` folder beside a `Core Library` root: Live's own install, `RelativePathType` 7); found → decoded (WAV / AIFF /
  AIFC), shaped (`Convolution_IrAttackTime`, `IrDecayTime`, `IrSize`) and embedded in a Fruity Convolver slot (the project
  keeps it; LYNX ships none); not found → the algorithm alone, the file named in the report (Routing 3 alone: the device
  stays listed). Serial: Convolver → an inner rack {Convolution | Send → Algorithm}; Parallel: an inner rack {Convolver |
  Algorithm}; the inner rack's "Blend" crossfades (`ConvoAlgoBlend` 0 = convolution only [DATA: the vocal-IR presets sit
  at 0]). EQ section → Facet EQ (band type 0 a cut with `Slope` 6 dB per step, 1 a shelf; peaks as bells; `Eq_PreAlgo` in
  front of the algorithm, else after the wet sum), `StereoWidth` → Utility, Dry/Wet → a dry chain. Macros: Dry/Wet, Decay,
  Size, Diffusion, Modulation, Damping, Blend, Width (Live's envelopes and macro mappings reach them). Listed: Vintage,
  Bass Mono, Freeze, Shape, Quartz low damping / distance, Tides, pre-delay feedback, the algorithm's own delay.
- **Roar** (`Roar`) → an Audio Effect Rack "Roar". `Input_RoutingMode` (a plain value) 0 Single, 1 Serial, 2 Parallel,
  3 Multi Band, 4 Mid Side, 5 Feedback [DATA: "Basic Parallel" 2 … "Basic Feedback" 5]; stage 3 is used only by Multi
  Band [DATA]. Per stage: its filter (`Filter_PreOn` before the shaper) — low / band / high pass → Filter, notch / peak →
  Facet EQ, Morph at its nearest corner, Comb / Resampling listed — and its shaper: `Shaper_Type` 0 … 11 [ASSUMED order,
  DATA for 2 Bit Crusher, 3 Diode Clipper, 10 Noise Injection] → Ember (Saturator's Soft Sine / Digital Clip fits, the
  Soft clip, Octave rectifier and Wavefold characters, tube / tape styles) or Lo-fi (bit crusher); Half Wave Rectifier,
  Noise Injection, Shards listed. Amount → Ember's drive (0 … 36 dB), Trim → its output. Parallel / Multi Band / Mid
  Side → an inner rack: two chains crossfaded by Blend, three chains behind LYNX's crossover bands (LR 24 dB/oct at
  `Input_LowMidCrossover` / `MidHighCrossover`), mid / side Utility matrices. Tone → a Facet tilt, compression → Crest
  Compressor, output gain → Utility, Dry/Wet → a dry chain; macros Drive 1 … 3, Output, Dry/Wet. Listed: modulation (2
  LFOs, envelope, noise, the matrix), feedback, Color, bias, the compressor's side-chain high pass.
- **Grain Delay** (`GrainDelay`) → Echoform in Pitch mode (one time for both sides): `MsDelay` 1 … 128 ms or
  `SyncMode` + `BeatDelayEnum` (the Delay's 1, 2, 3, 4, 5, 6, 8, 16 sixteenths [ASSUMED]) + `BarDelayOffset`; Feedback
  0 … 0.95 → the loop gain; Pitch −36 … 12 → ±24 st; `NewDryWet` (linear [ASSUMED]) → Echoform's equal-power mix. Listed:
  Spray, Random Pitch, the grain frequency (Echoform's window is fixed), each repeat shifted once (not again per pass).
- **Auto Filter** types: `AutoFilter2/Filter_Type` 0 low, 1 high, 2 band pass, 3 notch, 4 Morph, 5 DJ, 6 Comb,
  7 Resampling, 8 Notch + LP, 9 Vowel [DATA: Core Library names "Cut-O-Move LPF / HPF", "Band-pass Spinner", "Notch Slide
  Crunch", "DJ Filter Soft Clip", "Comb Envelope", "Resampling Filter S&H", "Vocal Quivver"; 4 and 8 by the STR names
  left]; the older `AutoFilter/FilterType` 0 … 4 low, high, band, notch, Morph. Morph [DATA: the older device stores the
  classic type its Morph stands for in `LegacyFilterType`: 0 → low (0), 0.25 → band (2), 0.5 → high (1), 0.75 → notch
  (3)] → the nearest corner. Notch → a Facet EQ notch band (its Q the low pass's law; LFO / envelope modulation moved onto
  Facet's frequency scale); DJ (`Filter_DjControl` −1 … 1) → a low pass below 0, a high pass above, cutoff on a log sweep
  [ASSUMED]. Drive (older `Drive` 0 … 24 dB, newer `Filter_Drive` 0 … 1 × 24 dB [ASSUMED]) → a rack: Ember (transistor
  curve) in front of the filter, every linked parameter and the Peak Controller's target moved onto a macro; `Circuit`
  listed. Comb, Resampling, Notch + LP, Vowel stay listed.
- **Device presets** (gzip XML; `.adg` = `GroupDevicePreset{…, Device, PresetRef, BranchPresets, ReturnBranchPresets}`
  [SCHEMA, DATA]; `.adv` = the device element right under `<Ableton>` in Live 12.4's Core Library [DATA], the schema's
  `AbletonDevicePreset{OverwriteProtectionNumber, Device, PresetRef}` wrapper also read): `importLiveDevicePreset`
  (core/AlsImport.h) opens one the user owns as an insert effect (an audio effect through the translators, an Audio
  Effect Rack as a LYNX rack, a plugin as a foreign plugin); instrument / MIDI presets are refused with the reason.

## 24. Drum Buss on its own engine: Anvil Bus (round 190fk, 2026-11-13)
Owner decision O20: Live's Drum Buss colours even at its all-zero setting, which the rack of §18 / §19 could not hold, so
it now imports onto **Anvil Bus** (`core/AnvilBus.h`, LYNX's own name, look and code), a built-in effect like the others
(mixer menu, presets, editor art, 14 languages). Laws from round 190ei's renders of Live 12.4.16 (§19), re-fitted on
the engine (`/mnt/e/lynx-work/drumbus190fk/`: `p/dbrun.cpp` renders the engine on the same stimuli, `ana/fit.py` fits a
constant against Live's renders with the round-190ek metrics, never letting a case get worse than the rack):
- **Signal flow:** Trim → colour pre-emphasis (a +2.5 dB bell at 100 Hz) → Drive gain → the type's curve, 4×
  oversampled → Damp → colour EQ (three bells), the type's EQ, Crunch's band, Boom's bell and resonant high pass →
  Comp → Transients → Output → Dry/Wet against the raw input. Latency 55 samples (Live 188, the rack 254).
- **Curve:** y = s (u) + (sin (k·u) / k − s (u))·m with s (u) = u / √(1 + u²) and u = the driven input: a soft
  saturation blended with a sine folder, m and k per type at 0 / 25 / 50 / 100 % (fitted on the 1 kHz staircases:
  level rms 0.04 … 0.46 dB). Soft at 100 % folds a 0 dBFS sine's fundamental away (Live −130 dBFS, the engine
  −40 dBFS); Medium and Hard clip with their own EQ under the drive (Soft: −4.2 dB at 37 Hz, Medium −16.4 dB at 181 Hz,
  Hard a +14 dB low shelf at 120 Hz, at 100 % and in proportion below; normalised at 1 kHz).
- **Damp:** a one-pole low pass (no zero at Nyquist: the top flattens like Live's) at the set frequency.
- **Comp:** feed-forward, stereo-linked peak detector, 4 : 1 above −18.3 dB, knee 1.2 dB, attack 0.45 ms, release
  145 ms, +11.1 dB make-up.
- **Transients:** the band above 330 Hz (a one-pole split) through Strike Shaper's level-independent detector; attack
  min (15, 22.6·t) dB and sustain 19.0·t dB for t > 0, attack 14.6·|t| and sustain −22.5·|t| dB for t < 0.
- **Boom / Crunch / colour:** §19's fits, unchanged (Boom's high pass stays at 10 Hz with Boom at 0).
Before → after per case (the rack against the engine, same stimuli, same metrics) and what still needs a live render:
`/mnt/e/lynx-work/drumbus190fk/HANDOFF.md`.

## 25. Audio clip envelopes (round 190gi)

- An audio clip's clip envelopes: `AudioClip/Envelopes/Envelopes/ClipEnvelope{EnvelopeTarget/PointeeId, Automation/Events/FloatEvent{Time, Value}, LoopSlot, ScrollerTimePreserver}` **[SCHEMA, DATA]**, times in clip beats (the clip's `LoopStart` coordinates), the first event "before the song" (−63072000).
- Clip Gain → the track's `DeviceChain/MainSequencer/VolumeModulationTarget`; Track Panning modulation → `DeviceChain/Mixer/Pan/ModulationTarget` **[SCHEMA, DATA: the 12 Suite demo set's vocal clips]**. Values −1…1 (−1 where those clips are silent) **[DATA]**.
- LYNX: the clip's own `ClipEnvelope` volume / pan lanes (core/ClipEnvelope.h), 0…1 ↔ −1…1 linear (the ends are certain; the law between them needs a live check). Export: the PointeeId is a placeholder until the ids are renumbered, then the track's own target ids; a curved LYNX segment is written as 8 straight ones. Import: other clip envelopes (devices, track volume modulation, transposition, sample offset) are listed; Live 11+ curve controls become straight segments (listed).
- **Round 190gx (Live 12.4 renders of round 190gu, 1 kHz sine, the same in Re-Pitch and Complex):** Live plays clip
  envelopes **only on warped clips** (an unwarped clip renders at unity and its Clip View has no Envelopes tab) — the
  import leaves an unwarped clip's envelopes out (listed); the export always writes warped clips. **Clip Gain law**
  (value L → dB): 20·(L − 1) from 1 down to −0.2; below it the larger of −50·L² + L − 21.8 and the line through
  (−0.98, −69.4 dB) and (−0.96, −68.37 dB) (it takes over near −0.95); −1 silent; never above 0 dB. All 28 measured
  values within 0.01 dB (`clipenv::liveGainDb`). LYNX's volume lane keeps its own gain law (FL's Levels adjustment), so
  the values are converted through the gain both ways (`clipenv::toLive / fromLive`), and because the two programs'
  ramps are straight in different units a volume ramp is cut into pieces both ways until the gain agrees within 0.05 dB
  (above −60 dB). **Track Panning law:** constant power with +3 dB at the sides, L = √2·cos((p+1)·π/4),
  R = √2·sin((p+1)·π/4) — the same as LYNX's voice pan, so the pan lane maps one to one.

## 26. Rack presets (.adg) in and out, and Group / Ungroup of an instrument (round 190hr) [DATA, SCHEMA]
- **A rack preset keeps its chains apart from the rack device.** Every one of the 1,071 `.adg` files of Live 12.4's Core
  Library (Instrument 814, Audio Effect 148, Drum 90, MIDI Effect 19; `MinorVersion 12.0_12402`) holds
  `GroupDevicePreset{OverwriteProtectionNumber (3077), Device (the rack element: its Branches and ReturnBranches lists
  EMPTY), PresetRef, BranchPresets, ReturnBranchPresets}` [SCHEMA lines 2760-2766]. Each chain is a `<Kind>BranchPreset`
  {`Name` (a plain string), `IsSoloed`, `DevicePresets` (one `AbletonDevicePreset{OverwriteProtectionNumber, Device,
  PresetRef}` per device; a nested rack is a `GroupDevicePreset` in turn), `MixerPreset` (an AbletonDevicePreset whose
  Device is `AudioBranchMixerDevice` — `MidiBranchMixerDevice` in a MIDI Effect Rack — with the same members as a set's
  branch `MixerDevice`), `BranchSelectorRange`, `SessionViewBranchWidth`, `DocumentColorIndex` (the set's `Color`),
  `AutoColored`, `AutoColorScheme`, `SourceContext`, and `ZoneSettings`} [SCHEMA 241-252, 1860-1872, 2915-2927,
  4611-4623]. Instrument and MIDI Effect chains: `ZoneSettings{KeyRange, VelocityRange}`; a Drum Rack pad:
  `ZoneSettings{ReceivingNote, SendingNote, ChokeGroup}` (a set's `BranchInfo`). A Drum Rack's return chains are
  `AudioEffectBranchPreset`s in `ReturnBranchPresets`; a pad playing into one routes to
  `AudioOut/RELATIVE/DeviceIn.PARENT.R<k>,ChainIn` (a set: `AudioOut/Track.<id>/DeviceIn.<n>.R<k>,ChainIn`).
- Ids: every `Pointee`, `AutomationTarget`, `ModulationTarget` Id in a preset is 0 (Live numbers them when it loads the
  preset). `PresetRef` is a slot (`Slot<PresetRef>`): Live writes a `FilePresetRef` / `AbletonDefaultPresetRef` to the
  file it came from; LYNX writes it empty, as `SourceContext` is written empty in Live's own branch presets.
- **Import (fix):** the round-190fm reader took the chains from `Device/…/Branches`, which is always empty in a preset,
  so every Live `.adg` opened as a rack without chains. LYNX now rewrites the preset into a set's form (Branches filled
  from BranchPresets, ZoneSettings → BranchInfo on a pad, MixerPreset → MixerDevice, nested GroupDevicePresets in turn)
  and reads it with the set reader. Test: every Core Library Audio Effect Rack and a sample of 120 Instrument / Drum Racks
  open with as many chains as they have BranchPresets.
- **Instrument presets** (`importLiveInstrumentPreset`): an instrument `.adv` (Simpler, Sampler, Operator, Drift, a VST
  instrument) or an Instrument / Drum Rack `.adg` becomes a channel's instrument through the set's translators. Dropped on
  the Device View's instrument it replaces it (as a plugin dropped there); elsewhere it makes a channel; into an
  Instrument Rack's chain it is the chain's instrument. MIDI Effect Rack presets and Live's MIDI effects are refused:
  LYNX plays them only by writing them into a set's notes, with no live device (left out, listed in the handoff).
- **Export** (`exportLiveRackPreset`, the rack's Save Preset button, the Device View's Save preset): the rack as a set
  export writes it (§14, §18, §20), then rewritten into the preset form above, ids 0, root `MinorVersion 12.0_12402`,
  gzip. LYNX's own built-in devices have no Live device yet and are listed after saving (as in a set export).
- **[LIVE] Live 12.4.16 check (2026-11-15, round 190hr, files opened through Live's own `.adg` open command):** Live's
  Smokey Water.adg (control) loads; LYNX-written Audio Effect Racks (two chains, zones, a chain-volume macro shown as
  "Chain Volume", nested racks), an Instrument Rack (two key-split chains, a "Chain Selector" macro), a MIDI Effect Rack
  and a Drum Rack (a "Kick" pad on C1, a return chain) load. **Every LYNX-written `.adg` holding a VST3 plugin device
  (kHs Gain, no saved state) made Live close** ("A serious program error", EXCEPTION_ACCESS_VIOLATION in Log.txt), at the
  top level as in a nested rack. Plugins are therefore left out of rack presets and listed; whether a plugin with a
  state Live saved itself loads is an open live check.
- **Group / Ungroup of an instrument** (racks-061 / -062; Live's Group on an instrument makes an Instrument Rack
  [STR u16 2524-2531 "Group", "Ungroup"; manual]): Ctrl+G on the Device View's instrument (or its menu) moves the
  channel's instrument into an Instrument Rack's single chain (Patcherize, then the rack): the channel keeps its volume,
  pan, insert, arpeggiator and Misc settings; its automated plugin parameters become macros 1-16 at their current values,
  so the sound and the automation stay (null test). Ctrl+Shift+G ungroups a one-chain Instrument Rack whose chain starts
  with its instrument: the instrument returns to the channel and the audio effects after it go to the front of the
  channel's mixer insert (refused when the channel plays into Master or the insert has no room).

## 27. Envelopes as Live plays them, video clips and take lanes (round als190ka, issue #193, 2026-11-17) [LIVE]
Probe sets built from Live's default template (`/mnt/e/lynx-work/als190ka/s/tools/a1.py`, `a2.py`), opened and saved by
Live 12.4.16 Trial, every track exported on its own (1 kHz sine, 48 kHz, 32-bit float). Renders and Live's own save:
`/mnt/e/lynx-work/als190ka/renders/`, `sets/a1-live Project/a1-live.als`.
- **Interpolation.** Live moves a parameter in a straight line along its *normalised* travel, not in the stored value.
  For the mixer that is the fader: track volume dB = 40·p − 34 for p ≥ 0.4 (0 dB at 0.85, +6 at 1), a measured curve
  below (−18 dB at 0.4 … −65.5 dB at 0.0125, silence at 0); a send is the same fader 6 dB lower (0 dB at the top); a
  return's volume is a track volume. Table and inverse: `core/LiveFader.h`. Utility's Gain and EQ Eight's band gain move
  straight in dB, EQ Eight's frequency in log frequency (a 100 Hz → 10 kHz ramp passes 1 kHz at the middle).
- **Curves.** `CurveControl1X/1Y/2X/2Y` on an event bend the segment that **starts** there: a cubic Bézier from (0, 0) to
  (1, 1) in the segment's normalised time and travel (for the fader: its position). Live writes only the controls that
  are not 0.5 (a missing one is 0.5): (0.5, 0, 1, 0.5) was saved as `CurveControl1Y="0" CurveControl2X="1"`. The model
  matches the renders within 0.09 dB.
- **Jumps** are two events at one time, the value before first (Ids are not in time order).
- **One-event envelopes win over Manual.** Live's default set holds Tempo/Manual 100 under a tempo envelope whose only event is
  120. Live plays 120.
- **Track Volume clip envelope** (Mixer/Volume/ModulationTarget, warped clip): with the fader at 0 dB, m plays
  −17·(1 − m) dB (m = 1 … 0: 0, −1.7, −4.2, −8.5, −12.7, −15.3, −17.0 dB), i.e. the fader at (1 + m)/2 of its position.
- **Video clips** are ordinary arrangement `AudioClip`s whose `SampleRef` is the video file. Unwarped: `Loop/LoopStart`
  and `LoopEnd` are seconds of the file; Live wrote the warp marker `SecTime="5" BeatTime="0"` for a clip starting 5 s into
  the file. The render plays file seconds 5…9 from 2.0 s (beat 4 at 120 BPM).
- **Take lanes**: `TakeLanes/TakeLanes/TakeLane{Name, ClipAutomation/Events/(AudioClip|MidiClip)}`; the track's own
  arrangement clips are the main lane (what plays).

LYNX (`AlsImport.cpp`): gains are cut into straight pieces within 0.1 dB of Live's fader curve. A bent segment
of any other parameter follows the Bézier in the target's 0…1, within 0.3 %. Bool and enum envelopes are steps: a device's
On becomes its slot's mix, 0 when off (Live's bypass passes the dry signal). The track's Speaker is listed, since LYNX's
mute is not automated. A send at −inf with an envelope gets its route. Main track devices go to the Master. A one-event
envelope sets the tempo or the mixer control. Video clips go to a video track with Live's trim (start, file offset,
length in song seconds), and the sound stays an audio clip that the sample library decodes from the video. Take lanes
become muted lanes folded under the track, which becomes the comp track (core/Comping.h). The export writes send
envelopes and cuts LYNX's curves into pieces that Live's fader reproduces within 0.1 dB.

## 28. Live's still-dropped devices, lot 5 (round 190kk, 2026-11-17) [LIVE renders, DATA]
Probe sets rendered in Live 12.4.16 Trial (k1: 151 tracks, k3: 34 tracks; the round's folder `/mnt/e/lynx-work/livedev190kk`,
`RESULTS.md` holds every law). Clean-room: renders and saved sets only. Code: `core/AlsDevicesLot5.cpp`, engines
`core/Corrode.h`, `core/Platter.h`, `core/Soundboard.h` (wrappers `core/LiveFxSuite.inc`).

| Live device (tag) | LYNX | Quality gate on Live's renders (rms dB of the metric differences: before = device dropped → after) |
|---|---|---|
| Erosion2 (Live 12), Erosion (legacy: Mode 0 noise, 1 wide noise, 2 sine) | Corrode (new engine) | 32 cases 23.98 → 0.42, none worse |
| Vinyl (Vinyl Distortion) | Platter (new engine) | 60 cases 21.49 → 2.42, none worse (Drive 0 = bit-exact pass) |
| Corpus | Soundboard (new engine) | 62 cases 17.89 → 8.95, none worse; a pipe / tube with Opening < 95 % stays dropped (it scored worse) |
| Looper | an empty Edison (Monitor 0 / 3) or a muted Utility (Monitor 1 / 2) | 5 cases bit-exact (no set saves a loop) |
| MidiEffectGroupDevice | one plain chain: its devices as on the track (Arpeggiator → the channel's); else chains, zones, selector, macros written into the notes | not rendered (Live crashed on every generated MIDI rack); core/Rack.h's measured zone laws |

Members read: Erosion2 Amount / Frequency / FilterWidth / NoiseBlend / StereoWidth; Erosion Mode / Freq / Amplitude / BandQ;
Vinyl Band1On / Gain1 / BandFreq1 / BandQ1 (Tracing), Band2On / Gain2 / BandFreq2 / BandQ2 (Pinch), Drive, SoftHard,
NormalMono (Tracing's sign on the right channel), CracleDensity / CracleVolume; Corpus ResonanceType (0 beam … 6 tube),
ResonatorQuality, Frequency (0…1), Decay, FreqDamping (Material), AmpFreq (Brightness), Inharmonics, Radius, TubeOpening,
Ratio, ExcitationX, ListeningXL / XR, Detune (Spread), Drive (Gain), Bleed, DryWet, StereoWidth, FilterOn / FilterMidFreq /
FilterBandWidth (LFO, MIDI frequency / gate listed); Looper Monitor / State (the rest listed). Every mapped member is a
ParamLink (automation, rack macros).
MIDI Effect Racks: Branches/MidiEffectBranch {DeviceChain/MidiToMidiDeviceChain/Devices, BranchSelectorRange,
ZoneSettings/KeyRange + VelocityRange (Min, Max, CrossfadeMin, CrossfadeMax), MixerDevice/Speaker}, ChainSelector,
MacroControls.k; a parameter mapped to a macro carries KeyMidi (Channel 16, NoteOrController = k) and its range in
MidiControllerRange (linear).

## 29. Live's still-dropped devices, lot 6: Meld, Spectral Time, Spectral Resonator (round 190ko, 2026-11-17) [LIVE renders, DATA]
Probe sets rendered in Live 12.4 Trial (the round's folder `/mnt/e/lynx-work/meld190ko`: m1 laws, m2 the 84 Core Library
Meld presets, s1 the spectral laws; 190kk's k1 holds the 14 shipped spectral presets on a drum loop). Clean-room: renders,
saved sets and Live's own menus as shown in its GUI. Code: `core/AlsDevicesLot6.cpp`; engines `core/Braid.h` (+ .cpp,
`BraidParams.cpp`), `core/Timeprism.h`, `core/Harmonia.h` on `core/SpectralCore.h` (wrappers `core/LiveFxSuite.inc`).
Laws and scores: `docs/analise/REA_rodada190ko.md`.

| Live device (tag) | LYNX | how |
|---|---|---|
| InstrumentMeld (Meld) | Braid (new instrument) | every member copied in Meld's units (Braid keeps them); ModulationConnections → the 50 × 19 matrix |
| Spectral (Spectral Time) | Timeprism (new effect) | every member a ParamLink |
| Transmute (Spectral Resonator) | Harmonia (new effect) | every member a ParamLink; Freq read as Hz or as a note by FrequencyDialMode |

Meld [DATA: Defaults/Instruments/Meld.adv and 142 Meld devices in the Core Library]: per engine
`MeldVoice_Engine{A,B}_` + On; Oscillator_{OscillatorType 0…24, Macro1, Macro2, UseScale, Reset, ResetToVoiceOffset};
Oscillator_Pitch_{Keytracking, Transpose ±12, TransposeScaleDegrees ±48, TransposeOctaves ±3, Detune ±0.5}; Filter_{On,
FilterType 0…16, Frequency 20…20480 Hz, Macro1, Macro2, UseScale}; Lfo1_{GeneratorType 0…5, Sync, Retrigger, Rate
0.01…200 Hz, SyncedRate 0…21, PhaseOffset 0…360, GeneratorMacro1/2, Transformer1Type / Transformer2Type 0…18 +
Macro}; Lfo2_{Waveform 0…5, Sync, Rate, SyncedRate, Retrigger, PhaseOffset}; AmpEnvelope_{Times_Attack 0…40 s / Decay /
Release, Slopes_*, Sustain, LoopMode 0…3}; FilterEnvelope_ (the modulation envelope: also Values_Initial / Peak /
Sustain / Final); ToneFilter ±1, Pan, Volume −50…24 dB, GlideMode, GlideTime 0…20 s. Global: MeldVoice_{EngineBDelay,
Drive, LimiterOn, LinkAmpEnvelopes, UseScale, VoiceSpreadAmount, LegacyEnvLoopBehaviour}, Volume (linear, 0…2), MonoPoly,
MonoLegato, PolyVoices, UnisonVoices (stacked voices). ModulationConnections holds 50 ModulationConnectionsForMeld rows
(TargetName "A Detune" … "B Volume", the same order in every set) with ModulationAmounts.0…18 (−1…1).
Spectral Time: Freezer_{On, FreezeOn, AvoidFreezingOnsets, SyncIntervalUnits, SyncIntervalBeats 0…21,
SyncIntervalSeconds 0.02…10, MainMode (0 manual, 1 retrigger), RetriggerMode (0 onsets, 1 sync), FadeType,
FadeIn 0.002…10 s, CrossfadePercent, FadeOut 0.02…10 s, Sensitivity}, Delay_{On, TimeSeconds 0.01…3, TimeUnit 0…4,
TimeSixteenths 1…16, TimeDivisions 0…21, Feedback, Tilt ±2, Spray 0…0.4 s, Mask ±1, StereoSpread, FrequencyShift
±400 Hz, DryWet}, InputSendGain, Resolution, DryWet, ZeroLatencyDry, ProcessingOrder.
Spectral Resonator: MidiPitch_{MidiGate, MonoPolyMode, Polyphony, Transpose, TransposeScaleDegrees, PitchBendRange, Glide},
PartialFrequencies_{FrequencyDialMode, FrequencyHz 8.2…2000, FrequencyNote 0…96, Shift ±48 st, PartialStretch ±1,
QuantizeToScaleOrTuning}, DecayDamping_{DecayTime 0.001…20 s, HighFreqDamp, LowFreqDamp}, Modulation_{ModMode 0…3,
ModRate, PitchModAmount 0…4 st}, Global_{PitchMode, NumHarmonics 1…256, Unison 0…3, UnisonAmount, InputSend ±24 dB,
DryWet, UseScale}, MidiSideChain (the MIDI pitch source; listed, not applied).

## 30. MIDI clip envelopes, hidden notes, Create Follow Action Chain (round 190ug, 2026-12-02) [DATA, LIVE]
Measured on 41 sets (Live's 26, 12 earlier probes, 3 of this round saved by Live 12.4.16); facts and numbers in
`REA_rodada190ug.md`.
- **Clip envelopes by kind [DATA].** `ClipEnvelope/EnvelopeTarget/PointeeId` names an `AutomationTarget` (absolute: Session
  clips' automation of macros, sends, devices, the mixer; 2,288 on MIDI clips and 601 on audio clips in the corpus), a
  `ModulationTarget` (relative modulation: arrangement clips and audio clips' Clip Gain / Track Volume / Track Panning),
  or a track's `MidiControllers/ControllerTargets.N` (MIDI controllers: pitch bend, CCs).
  `LoopSlot/Value` is empty when the envelope loops with the clip (every one in the corpus).
- **Import.** A MIDI clip's absolute envelopes → its pattern's event lanes (`addClipEnvelopeLanes`), each pass of the clip
  content starting the envelope again; the targets count as automated (racks give them a macro). Modulation and MIDI
  controller envelopes are listed by kind ("Clip modulation envelopes of MIDI clips", "MIDI controller clip envelopes").
- **Export.** A grid MIDI clip's events on its own track's volume, pan or a send to a return → the Session clip's
  `ClipEnvelope`s on the track Mixer's `AutomationTarget`s; a held value's change is a jump (two events at one time).
- **One-shot clips keep their hidden notes.** Live keeps a clip's notes outside its window [DATA: "Patience" 22,516 hidden
  vs 12,217 heard]. The import keeps them in the pattern (the Playlist clip's offset is the window); the pattern starts
  whole 4-beat bars before the window. The export writes an Arrangement clip inside its pattern with `LoopStart` = the
  window's start and every note at its pattern time. Notes up to half a LYNX tick before a pass start play at the start
  [DATA: Live saves first notes at −0.00000026 beat].
- **Create Follow Action Chain [LIVE: s1-chain2 / s1-chain3].** Each selected clip: FollowActionEnabled, IsLinked,
  LoopIterations 1, FollowActionA 4 (Next) at FollowChanceA 100, FollowActionB 0 at 0, JumpIndexB 1, FollowTime 4; the
  last: FollowActionA 9 (Jump), JumpIndexA = the first clip's scene number (1-based).

## 31. Envelopes as Live 12.4.16 plays them, translated devices back to Live, take lanes out (round 190xe, 2026-12-09) [LIVE renders, DATA]
Window-by-window compares of LYNX's renders against Live 12.4.16's cached renders of round 190ug's probe sets
(`/mnt/e/lynx-work/ableton034_190ug/live/renders`; 50 ms windows; numbers in `/mnt/e/lynx-work/als035_190xe/`).
- **A clip modulation envelope's first event is its "before the song" event, whatever its time [LIVE renders s6 w0 / w1 /
  w5, s2-synth clip 2: all modulation envelopes].** Sets Live writes put it at −63072000; generated sets put it at 0, and
  Live keeps that 0 when it saves (s1-live). Arrangement envelopes Live saves hold a point at 0 besides the "before the
  song" one (s2-live, s5-devauto-live), so theirs stay points; absolute clip envelopes starting at 0 were not rendered and
  keep the first event as a point too. Live plays a 1 → 0 ramp stored as
  (0, 1), (8, 0) at the second value from the start (s6 w0: −17 dB throughout, m = 0), a Pan modulation (0, −1), (8, 1)
  hard right throughout (s6 w5). The import moves the first event before the song; a ramp keeps the value it has at
  time 0 on the straight line from the first event to the second (`firstEventBeforeSong`).
- **Two envelopes on one parameter: the first plays [LIVE render s2 / s2-voice].** Generated s2 sets hold the default
  set's one-event tempo envelope (120) and, after it, a 120 → 140 ramp on the same `PointeeId`; Live plays 120 BPM
  (onsets every 0.500 s). LYNX played the ramp (the Complex Pro clip measured as 1.16 × faster: the tempo, not the
  warp engine). The import keeps the first envelope per target (track and clip envelopes alike) and says nothing of the
  rest (Live shows only that one).
- **Track Volume clip modulation runs −1 … 1 [LIVE render s6b].** At fader 0 dB: m = 1, ½, 0, −½, −1 → 0, −8.5, −17.0,
  −32.9 dB, silence; at fader −12 dB: 0, −5.5, −14.4, −30.8, silence = the fader's position p0 × (1 + m) / 2 on its own
  law (core/LiveFader.h). LYNX clamped m at 0.
- **MIDI clips' relative modulation of the track's Volume / Pan, or of a Utility's Gain [LIVE renders s6 w2 / w3, s6b
  w3 / w4, s2-synth clip 2].** Now pattern events (the values Live plays: Volume at p0 (1 + m) / 2, Pan at base + m,
  Utility Gain at q0 (1 + m) / 2 on its knob law below), on a 1/32-beat grid; a clip that also has an absolute envelope
  on the control keeps the old listing. **Utility's Gain knob law [FITTED on s6 / s6b, Gain at 0 dB]:** dB = 70 q − 35
  for q ≥ 0.25 (0 dB at ½, +35 at 1), −17.5 + 40 log10 (q / 0.25) below (gain ∝ q², nearly the same slope at 0.25: 69.5 dB per unit): m = ½, 0,
  −½, −1 → −8.75, −17.5, −29.6 dB, silence.
- **Presets' samples [DATA: Core Library .adv, Live 12.4.16's Library.cfg].** A Simpler / Sampler preset's
  `SampleRef/FileRef` has `RelativePathType` 5 and `RelativePath` from its library's root ("Samples/One Shots/…"), `Path`
  from Ableton's build machine. A library or pack root holds an "Ableton Folder Info" folder. Live's own
  `Preferences/Library.cfg` (per Live version, `%APPDATA%\Ableton\Live x.y.z\Preferences`) names the User Library:
  `ContentLibrary/UserLibrary/LibraryProject{ProjectPath, ProjectName}` (here `C:/Users/…/Documentos/Ableton` + "User
  Library") and `PreferredFactoryPacksInstallationPath`. LYNX reads a preset's samples against its own library first,
  then Live's installed and configured libraries (`livePresetImportOptions`).
- **Guitar devices, lot 7 [DATA: the Core Library's 12 Amp, 11 Cabinet, 15 Pedal, 6 Dynamic Tube presets; ASSUMED laws:
  this Live cannot render].** Amp{AmpType 0 … 6 (Clean, Boost, Blues, Rock, Lead, Heavy, Bass), Gain 0 … 10, Bass /
  Middle / Treble / Presence 0 … 10, Volume 0 … 10 (3.6 … 8.3 in the presets, 7 most often), DualMono, DryWet};
  Cabinet{CabinetType 0 … 4 (1x12, 2x12, 4x12, 4x10, 4x10 Bass), MicrophonePosition 0 … 2 (Near On-Axis, Near Off-Axis,
  Far), MicrophoneTypeSwitch (condenser), DualMono, DryWet}; Pedal{Type 0 … 2 (Overdrive, Distortion, Fuzz), Gain 0 … 1,
  Output −7.6 … +1 dB, Bass / Mid / Treble −1 … 1, MidFreq 0 … 2, Sub, DryWet}; Tube{Type 0 … 2 (A, B, C), PreDrive
  −4.3 … +12.1 dB, PostDrive, Bias, AutoBias (Envelope), AutoBiasAttack / Release, Tone, DryWet}. Translations:
  core/AlsDevicesLot7.cpp (Fret Channel's amp, a Facet EQ speaker band, Ember Saturator), all reported as approximated
  until Live can render them.
  Auto Pan-Tremolo (Live 12's `AutoPan2`) [DATA: 23 Core Library presets]: `Mode` 0 pans, 1 is the tremolo;
  `Modulation_Phase` (180 = a panner), `Modulation_TimeMode` 0 = `Modulation_Frequency` in Hz ("Pan Subtle Panning" 0.26 Hz,
  the legacy "Subtle Stereo" 0.261 Hz), 2 = `Modulation_Sixteenth` [ASSUMED from the name], `Modulation_Amount` 0 … 1,
  `Modulation_Waveform`, `Modulation_Spin`, `AttackTime`, `VintageMode`. The panner goes to Auto-pan as the legacy Auto
  Pan does; the tremolo and the synced rates stay untranslated. Spectrum (`SpectrumAnalyzer`) → Wave Candy's spectrum view.
- **Export: translated devices go back as themselves.** The import keeps each translated device's element
  (`EffectSlot::liveOrigin`, saved in .lynx) and a fingerprint of the slot after the import; the export writes that
  element back (its `On`, the slot's name as `UserName`, every `*Target` renumbered with the rest of the set). An edited
  slot goes back with the changed settings mapped through the translator's links, each law inverted numerically over the
  parameter's `MidiControllerRange`; LYNX settings with no Live counterpart are listed. Automation of such a slot's
  parameter becomes an `AutomationEnvelope` on the device's own `AutomationTarget`, values through the same inversion.
  **The header must know the device's class [LIVE 12.4.16]:** the round trip of s5-devauto, written with the 12.0 skeleton's
  `MinorVersion="12.0_12117"`, was refused ("Unknown class 'AutoFilter2' encountered"); the same file saying
  `12.0_12402` / `SchemaChangeCount="1"` (as 190ug's probe sets, which Live opened) opened with Auto Filter "Beat Mosaic
  V2" as Live's own device and its Freq automated. A set that carries Live devices back therefore says 12.0_12402.
- **Export: take lanes [LIVE: 190ug's s9-takelanes-live.als, saved by Live 12.4.16].** Track `TakeLanes{TakeLanes/TakeLane
  {LomId 0, Height 51, IsContentSelectedInDocument, ClipAutomation/Events (arrangement clips), Name ("Take N"),
  Annotation, Audition, ArrangementClipsListWrapper LomId 0}, AreTakeLanesFolded}`; each lane clip's `TakeId` is its
  lane's number (1 …), the main lane's clips are the track's own. LYNX writes a take lane row's clips there (a comp
  group's lanes, an imported track's lanes) instead of deactivated clips on the main lane (left out where they overlapped).
- **Export: translated instruments go back as themselves.** Operator → Tetra and Meld → Braid keep the instrument's
  element as well (`ChannelDef::liveOrigin`, saved in .lynx) with a fingerprint of the engine, its state and the wheel
  range after the import. The export writes Live's Operator / Meld back on the MIDI track in place of "Instrument not
  exported". When the Tetra / Braid state was edited in LYNX, the export notes that the edit is not carried (Tetra's and
  Braid's states are Live's own values, so a reverse map is possible; it is not written yet).
- **Export: the Main track's name [LIVE 12.4.16].** An empty `MainTrack/Name/EffectiveName` showed as "-3 Main" in Live;
  Live's own sets say "Main" ("Master" in Live 11's `MasterTrack`), which the export now writes.
- **Phaser-Flanger (`PhaserNew`) [DATA: its 12 Core Library presets].** `Mode` 0 Phaser, 1 Flanger, 2 Doubler; `Notches`
  (4 … 35 in the presets; 8 … 13 on the phasers), `CenterFrequency` Hz, `Spread`, `Feedback` 0 … 1, `Warmth`, `SafeBassFrequency`,
  `FlangerDelayTime` / `DoublerDelayTime` in seconds (0.0016 … 0.019 / 0.027 … 0.08), `ModulationBlend`,
  `Modulation_{Amount, Waveform, Frequency (Hz), Sync, SyncedRate, PhaseOffset, Spin, EnvelopeEnabled, EnvelopeAmount}`,
  `InvertWet`, `OutputGain` (a linear gain: 0.63 … 1.52 in the presets, 0.89 = −1 dB), `DryWet`. Translated by mode onto the FL-named LYNX
  effects: Fruity Phaser (stages from Notches, sweep rate through Fruity Phaser's own Hz law, the depth range placed
  around Center Frequency's position on 20 Hz … 20 kHz), Fruity Flanger (delay, depth and rate through its own curves),
  Orbit's Doubler mode. All reported as approximated (no Live renders to fit them to).
- **Not translated, and why.** Beat Repeat has no LYNX effect in its role (a buffer repeater triggered on a grid; Gross
  Beat's engine is position-based and would need a translated time map: an L-size job). Filter Delay is three band-passed
  delay lines (L, L+R, R) with their own feedback, pan and volume [DATA: "Ambidel"]: a rack of three filtered delays,
  M–L size, left for a later lot.

### Sample Reference.als: opening a set of 2,677 samples (round 190xe) [measured on this machine]
Live's own Core Library set `Sample Reference.als` holds 2,679 Session audio clips, almost every one its own file shorter
than 30 s, on 11 audio tracks, in 39 folders. Before: 133 s to open, 2.9 GB RSS (48.5 s of it 2,679 one-by-one file
checks on a Windows drive seen from WSL; 62.8 s of decoding and 38 s of stretching; 21 s building the rack). The open now:
- answers the file checks of a folder asked about twice from one listing of it (a name the listing holds only in another
  case is still asked of the file system);
- leaves the files only the clip grid plays (no Playlist clip, no other channel) out of the open when there are at least
  256 of them; a background thread reads them afterwards from the memory-mapped disk cache (`SampleLibrary::loadMapped`),
  stretches the warped ones there, and hands them to their channels in batches (one rack build each). Until its batch
  arrives such a clip is silent;
- prepares no pitch shifters for a sampler that has no sample yet (its voice plan counted all 8 for it: 1.7 GB here).
After [measured 2026-12-09, cold cache, /mnt/c]: open 2.0 s, 615 MB RSS once open; the background read of the 2,677
files takes about 6 minutes cold (seconds warm) and ends at 1.33 GB (the 209 warped clips' stretched copies ≈ 0.6 GB).
