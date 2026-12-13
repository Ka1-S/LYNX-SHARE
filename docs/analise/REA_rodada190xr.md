# REA round 190xr: FL Studio 2026 disk-recording options, step-edit keys, audio buffer options (facts)

Static only, clean-room: facts in my own words, no FL code copied. Read-only headless Ghidra 12.1.4 on the analysed
project `/mnt/e/lynx-work/r167g` (`fle.dll` = `FLEngine_x64.dll` of FL Studio 2026, byte-identical to the installed one),
scripts and raw output in `/mnt/e/lynx-work/recio035_190xr/rea/` (`m1.txt` … `m6.txt`). Handler addresses come from the
Delphi published-method tables (`/mnt/e/lynx-work/reafl190fl/tools/delphi_methods.py`), field offsets of the menu items from
the Delphi published-field tables (u32 offset, u16 type index, shortstring name), captions and defaults from the form
dump `/mnt/e/lynx-work/edscr167/dfmall/TFXForm.dfm.txt`. FL was not started; nothing was recorded.

## 1. Mixer › Disk recording › Options

| Item (form name) | Field | Handler | What the code does |
|---|---|---|---|
| Auto-unarm (AutoUnarmMenu) | 0x808 | RecAUMenuClick 0x12a7fb0 | copies the checked state to a global (initial value 0) |
| Auto-create audio clip (RecAUMenu) | 0x7d8 | RecAUMenuClick | global, initial 1 |
| Latency compensation (RecLatCompMenu) | 0x800 | RecAUMenuClick | global, initial 1 |
| Ignore silent takes (RecIgnoreSilentTakesMenu) | 0xb90 | RecAUMenuClick (reads no state of it) | **hidden**: the menu's popup handler FUN_0129d440 sets its Visible to false (FUN_00840720(item, 0); +0x86 = Visible, +0x85 = RadioItem, +0x81 = Enabled, +0x80 = Checked from the setters 0x840720 / 0x840520 / 0x8404a0) |
| Auto name playlist tracks (RecAutoNamePLTracksMenu) | 0xbb0 | 0x12a8080 toggles global 0x152c385 (initial **1**; settings key `AutoNamePLTracksFromRec`) | popup: Enabled = Auto-create audio clip, Checked = the global |
| Group loop recorded takes (RecAutoGroupTakesMenu) | 0xbb8 | 0x12a8060 toggles global 0x152c386 (initial **1**; `AutoGroupLoopRecordedTakes`) | popup: Enabled = Auto-create audio clip, Checked = the global |
| Apply track level and mute when recording (PostFXRecApplyLevelMenu) | 0xc20 | 0x1296b10 copies the checked state (under a lock) to global 0x15452d3 (initial 0; `PostFXRecApplyLevelAndMute`) | **hidden**: FUN_0129d440 sets Visible false on every popup, then sets Checked |

FL 2026 on screen (round 190ew, `/mnt/e/lynx-work/live190ew/shots/O19-5-6-mixer-disk-recording-menu.png`): Options =
Auto-unarm, Auto-create audio clip ✓, Latency compensation ✓, Auto name playlist tracks ✓, Group loop recorded takes ✓,
then Format. The two hidden items are not there, which matches the code.

**Effect of the two shown flags.** At the start of a take (FUN_0126e690) the take record's flags byte (+0x28) starts at
0x48; in Song mode with Auto-create audio clip on it gets 0x01, and then 0x10 if Auto name is on and 0x04 if Group is on
(0x20 always with Auto-create audio clip). When a later loop pass starts (FUN_012aac70, the record's start callback; its
record pointer is offset by 0x5C, so the flags read at +0x84), with a first-pass track known (+0x94) and this pass's track
(+0xb8):
- flag 0x04: this pass's Playlist track gets its "grouped" byte (+0x3e of the 0x114-byte track record) set to 1;
- flags 0x10 + 0x01 + 0x40: FUN_012e60f0 copies the first pass's track name (+0x24) and colour (+0x2c, 24-bit RGB; the
  setter FUN_012e5dc0 also marks the colour custom when it differs from the default) onto this pass's track, without
  looking at what it held; an empty name is copied as empty.
Track placement (FUN_012aa4d0: the first track free in the pass's range below the previous pass) does not read either
flag. This is the behaviour round 177c saw (R10-R13: later passes grouped, named after the first track when it had a
name).

**LYNX now:** both items in Mixer › Disk recording › Options, ticked by default, greyed while Auto-create audio clip is
off; the take placement groups / names later loop passes only when the flag is on and Auto-create audio clip is on
(`takes::TakeOptions::groupPasses / namePasses`, `AudioEngine::RecordOptions::groupLoopTakes / autoNameTracks`, saved as
FL's keys). Ignore silent takes and Apply track level and mute are not shown, as in FL 2026.

## 2. Step edit keys

FL's manual, page "Step edit" (recording_step.htm, [DOC]): "Step back: Use the Number pad (/) key. Replace an existing
note or fill a missed step." / "Skip forward: Use the number pad (*) to jump to the next step. Leaves an empty space
between notes." / "Hold a note on your keyboard and press the 'Skip forward' shortcut (*) to increase the length of the
note as desired, then release the note." / "If you have a 'sustain pedal', press it to 'skip steps'." No form shortcut
holds plain Numpad * or / (the form dump has none), so FL handles them as keys in its step-edit path; the binary was not
searched further. LYNX: `record.stepSkip` (Numpad *) and `record.stepBack` (Numpad /) act while Step edit is on and the
transport is stopped, the sustain pedal skips, held notes grow by a step per skip (`stepedit::Writer::skip / back`).

## 3. Rows found already done

- **Per-track "Bypass track latency compensation"** (audit F-monitoring #3): FL's DelayBypassLatencyCompMenu (Never / Always
  / When recording or not playing) is in LYNX's insert latency menu (MixerComponent.cpp, "Bypass track latency
  compensation"), read from and written to `.flp` (event 0x31), saved in `.lynx` and used by the PDC plan (Pdc.cpp) and the
  renderer.
- **Mono left / right outputs** (audit F-hardwareIO #1): the Mixer's output menu offers every mono output with "Sum of L + R
  (mono)", "Left side only" and "Right side only" (MixerComponent.cpp, the hardware output submenu). The audit read
  `outputTargets()` only. The Clip-launch I/O chooser lists mono outputs as Live does (summed). Both are LYNX extras: FL's
  output target has stereo pairs only.

## 4. FL's audio buffer options (Settings › Audio)

FL's manual (envsettings_audio.htm, [DOC]): Primary Sound Driver (DirectSound) has "Use hardware buffer" and "Use 32-bit
buffer"; ASIO has "Mix in buffer switch" ("allows some audio devices to reach lower latencies"; the underrun counter is
bypassed) and "Triple buffer" ("can reduce audible underruns when close to 100% CPU", doubling the latency).

| FL option | LYNX SHARE |
|---|---|
| Mix in buffer switch | Always so: JUCE's ASIO and LYNX's own ASIO loader run the whole mix inside the driver's buffer switch. There is no second mixing thread to choose. |
| Triple buffer | No switch. The same aim (no clicks near full CPU) is LYNX's Render ahead (Settings › Audio, on by default) or a larger buffer. A real triple buffer is an extra mixing thread and one more buffer of latency: an engine change, offered to the owner. |
| Use hardware buffer (DirectSound) | No effect on Windows since Vista (no hardware DirectSound mixing); LYNX's DirectSound (legacy) path is JUCE's. |
| Use 32-bit buffer (DirectSound) | JUCE's DirectSound path writes 16-bit; a float buffer would need a JUCE patch for a legacy driver. Windows Audio (shared / exclusive) and ASIO already carry 32-bit float. |

Best way? FL keeps these as legacy switches; Live and REAPER have none of them (REAPER: buffer and "allow anticipative FX
processing", which is LYNX's Render ahead). Verdict: document the mapping (wiki Audio setup), no switches.
