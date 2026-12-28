#pragma once

#include "core/ExportOptions.h"
#include "core/QuickRender.h"
#include "engine/AudioEngine.h"

namespace lynx
{
// "Export audio" window: format, sample rate and what to export; then asks for the file and
// renders on a background thread with a progress bar. `suggestedName` = name without extension. `format`: −1 = the
// format(s) of the last export (FL's File › Export › "Last exported format(s)"), 0 WAV, 1 MP3, 2 OGG, 3 FLAC = that
// format alone (FL's "Wave file...", "MP3 file"...; REA round 139).
void showExportDialog (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& suggestedName, int format = -1);
// Round 190zz-b (G-audioExport e3c13c): `format` for the window opened on FL's MID box alone (FL's File › Export › "MIDI
// file..." opens its render form so; FL's format number 7). Also makeExportPanel's.
constexpr int exportFormatMidi = 7;
// Round 190zz-b: the window's MID box: a check of the button, the "Also save" tick, what is greyed, the file it writes
// (a .mid in `folder` read back: the notes File › Export › MIDI file writes). "OK" or "ERROR ..."; with `shotPrefix`,
// pictures of the window with MID chosen at 100 % and 150 % (<prefix>-export-mid.png / @150).
// round 193c (issue #579): the video's line in the Export window and every reason beside it
juce::String exportVideoWindowCheck (AudioEngine& engine, const juce::String& shotPrefix = {});
// The question before an export replaces files the save dialog did not ask about ("Also save", MIDI, video, a stem that is
// one of the project's samples): what it names, and that Enter is Cancel. `folder`: for the made files.
juce::String exportReplaceCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix = {});
// ...and one export with it, as the Export button makes it once `file` is chosen: the mix, then the video beside it in the
// background. Returns the panel, kept until both are done. Tests.
std::shared_ptr<juce::Component> exportWithVideoForCheck (AudioEngine& engine, const juce::File& file);
// Discussion #404 (round 193c): the ticks of the sections (kept with the project, undone in one step), "$section" in the names,
// the videos, the question before files are replaced, and that nothing in the window is cut. `folder`: for the made files.
juce::String exportSectionsCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix = {});
// ...and one export as its button makes it: one file per ticked marker section into `file`'s folder, each with its video
std::shared_ptr<juce::Component> exportSectionsForCheck (AudioEngine& engine, const juce::File& file);
juce::String videoMessageForCheck(); // (what the finished message said about the sections without a video)
juce::String exportMidiCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix = {});
// Round 190pl (--demo file.export): the song (or the pattern, as the window picks) rendered into `file` in `format` (0 WAV,
// 1 MP3...) with the Export window's remembered choices, on the calling (message) thread, without a window. `seconds` and
// `peak` (linear) of the render. Empty = written, else why not.
juce::String exportAudioNow (AudioEngine& engine, int format, const juce::File& file, double& seconds, float& peak);
// Round 190xt (audit UX-exportDialog-A27, the Simple layout's Finish dock): BandLab's "Mixdown As" way, one format
// picked and the song saved: the system's save dialog (named after the project, in the last folder used here), then the
// render with the Export window's remembered choices for that one format, in the progress window as every export; no
// settings window. The Finish dock's "More options..." still opens the full Export window.
void exportAudioQuick (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& suggestedName, int format);
// Round 190zn (issue #517 check, src/ExportFreeze190zn.inc): the Export window's own start of a plain export (the backup
// hook, the hold of the playing plugins, the job, the progress window and its thread), the result told to `done` (message
// thread) instead of the hint bar or a box. Tests.
// `hold` false: without the hold (the export makes its own plugin instances, as when the live engine can't lend them).
void startWindowExportForCheck (AudioEngine& engine, const exportopts::Options& options, const juce::File& file, std::function<void (bool)> done,
                                bool hold = true);
// File › Export › "Master..." (Ctrl+Alt+M; round 168e): the Export window with the render mastered on the computer
// (core/Mastering.h: a loudness target, −1 dBTP ceiling) where FL sends it to FL Cloud; "<project> (mastered)".
// File › Export › "Project bones..." (REA round 168e, FUN_011edb50): the project's parts as files in a sub-folder of a
// chosen folder named after the project (core/QuickRender.h projectBones: Mixer *.lynxtrack, Effects *.lynxpreset,
// Scores *.mid). `writeProjectBones` writes them into `dir` (returns how many; the failed ones in `failed`).
void exportProjectBones (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& projectName);
int writeProjectBones (const Song& song, const juce::File& dir, juce::StringArray& failed);
void showMasterDialog (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& projectName);
// FL's Mixer › Disk recording › "Render armed / selected tracks to wave file(s)..." (REA round 165f-mixer): the same
// window, set to one file per insert for `tracks` only (the Master in the list = also the full mix).
// `afterRender` (optional) runs on the message thread once the files are written, with the files (FL's "Auto-unarm",
// round 166e; "Auto-create audio clip", round 167a). Inserts with a "Record to" file render to it, and when every one
// has one there is no file dialog, as in FL (round 167a).
// Round 190ri (FL 2026 live): it opens on WAV and writes to the recordings folder under FL's recording name, no file dialog.
using TrackRenderDone = std::function<void (const std::vector<juce::File>&, const exportopts::Options&)>;
void showExportDialogForTracks (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& suggestedName,
                                const std::vector<int>& tracks, TrackRenderDone afterRender = {});

// "Render to audio" (freeze): the insert becomes an audio clip on a new insert with the same
// routing, and the original is muted. Runs on a background thread with progress. Round 190jx: rendered with the plugin
// instances that play (engine/Exporter.h LiveExportHold, as FL renders), playback stopped; the new insert is made once
// they are given back.
void bounceInsertToAudio (AudioEngine& engine, int track);
// The same on the calling (message) thread, the file in `folder` (tests). liveInstances: with the hold as the menu's
// (false: new instances, as the command line and the remote renderer do). Empty = done.
juce::String bounceInsertToAudioNow (AudioEngine& engine, int track, bool liveInstances, const juce::File& folder);
// Freeze (round 190ay; core/StandIns.h lynx::freeze — LYNX's own, FL has none): the channel's own sound (after its
// instrument, before its volume, pan and insert) is rendered next to the project and plays in the channel's place while
// the instrument / plugin is not loaded at all: its CPU and RAM are free, the channel's insert effects stay live. The
// channel keeps its plugin and settings as they are, so Unfreeze brings back the same sound. A frozen channel is
// rendered again from its instrument ("Re-freeze"). Close the channel's editor first (a plugin window holds its plugin).
// Round 190jx: rendered with the plugin instances that play (LiveExportHold, as FL's renders), playback stopped; the
// plugins are given back before the frozen one is unloaded.
// Runs on a background thread with progress; `done` (optional, message thread) gets whether it froze.
void freezeChannel (AudioEngine& engine, int channel, std::function<void (bool)> done = {});
// Why `channel` cannot be frozen, as a translated sentence; empty = it can (round 190bj: "Freeze selected channels"
// names the channels it leaves out and freezes the others).
juce::String freezeRefusal (AudioEngine& engine, int channel);
// The instrument plays again and the frozen audio is deleted.
void unfreezeChannel (AudioEngine& engine, int channel);
// Live's Freeze Track (round 190ff, the Clip-launch workflow; core/StandIns.h lynx::freeze track freeze): the channel
// with its volume and pan through its insert's effects (the track's devices) is rendered and plays in their place; the
// instrument and the insert's effects are not loaded; the insert's EQ, fader, pan and sends stay live. Unfreeze with
// unfreezeChannel. Refused, with the reason, when something else plays into the insert or an effect reaches out of it.
void freezeTrack (AudioEngine& engine, int channel, std::function<void (bool)> done = {});
// Live's Bounce Track in Place (12.2 on; it also stands for Flatten and Freeze and Flatten there): the track's sound
// becomes audio clips at its clips' places for good (freeze::flatten), its notes and devices gone; a frozen track whose
// audio is current is flattened from that audio without a new render. One undo step.
void bounceTrackInPlace (AudioEngine& engine, int channel);
// The same without a window on the calling (message) thread, for the command-line modes and the tests. Empty = done.
// liveInstances (round 190jx): rendered with the plugin instances that play, as freezeTrack / freezeChannel do (the
// command-line modes keep new instances).
juce::String freezeTrackNow (AudioEngine& engine, int channel, bool flattenAfter = false, const std::function<bool (double)>& progress = {},
                             bool liveInstances = false);
juce::String flattenChannelNow (AudioEngine& engine, int channel);
// Live's Bounce to New Track (round 190ff, freeze::planBounceToNewTrack) and Consolidate (freeze::planConsolidate) for the
// selected Playlist clips of one track. In the background with progress; `now`: on the calling (message) thread with
// no window or alert (command-line modes, tests). Returns why not (translated), empty = done / started.
juce::String bounceToNewTrack (AudioEngine& engine, const std::vector<int>& clips, bool now = false);
juce::String consolidateClips (AudioEngine& engine, const std::vector<int>& clips, bool now = false);
// The same without a window, on the calling (message) thread: the command-line modes and the tests. Empty = frozen.
juce::String freezeChannelNow (AudioEngine& engine, int channel, const std::function<bool (double)>& progress = {}, bool liveInstances = false);
// FL's renders that come back into the project as audio clips (REA round 168e, core/QuickRender.h). Each opens the
// render window in its audio-clip mode (WAV, no file dialog), renders in the background and then edits the song.
// Playlist track menu "Consolidate this track" (From track start / From song start; Shift held = choose the folder): a
// new track above the track holds the render, the track joins its group and its clips are muted.
void consolidatePlaylistTrack (AudioEngine& engine, int track, bool fromSongStart);
// Tools › "Consolidate playlist selection" (Ctrl+Alt+C From selection start, Ctrl+Shift+Alt+C From song start): the same
// for the selected clips (`selectedClips`: indices into the Playlist), the new track above the highest one.
void consolidatePlaylistSelection (AudioEngine& engine, const std::vector<int>& selectedClips, bool fromSongStart);
// Round 190pa (P14): the same for a range on chosen tracks (core/RangeEdit.h): its clips over its time, cut at its edges.
void consolidatePlaylistRange (AudioEngine& engine, const std::vector<int>& clips, int topTrack, std::int64_t from, std::int64_t to);
// Patterns › "Render as audio clip..." (how 0), "Quick render as audio clip" (1: the last choices, no window), "Render and
// replace..." (2: the pattern's Playlist clips become clips of the render): a new audio clip channel named after it.
void renderPatternAsAudioClip (AudioEngine& engine, int pattern, int how);
// The same for several patterns (FL, from the Playlist picker's selection, round 169k): rendered one after the other in
// that order, the window only for the first, empty ones skipped with FL's warning, all results in one undo step.
void renderPatternsAsAudioClips (AudioEngine& engine, const std::vector<int>& patterns, int how);
// File › Export › "All playlist tracks" / "All playlist track groups" (and the Playlist's Tools): a folder, the render
// window once, then one WAV per track ("<project> - <track>"), from the song start, the track's start or the time
// selection (quickrender::Start).
void exportAllPlaylistTracks (AudioEngine& engine, const juce::String& projectName, quickrender::Start start, bool groups);

// Panel only (for --snapshot mode; `format`: 0 WAV, 1 MP3, 2 OGG, 3 FLAC with loop/stem options set, 4 AIFF, 5 M4A where
// the system has an AAC encoder). Nothing is saved.
std::unique_ptr<juce::Component> makeExportPanel (AudioEngine& engine, int format = 0);
// The panel of showExportDialogForTracks (for --snapshot).
// The panel with round 190ap's additions in use (--versionsshot): two presets, one chosen, "One file per marker section" on.
std::unique_ptr<juce::Component> makeExportPanelWithAdditions (AudioEngine& engine);
// --issues190ngshot (issue #215): the Export window of project `projectName` with the file name template `templ` typed at
// time `now`, `stems` (0 one file, 1 one per insert); `preview` gets the name line it shows, `resolved` the name.
std::unique_ptr<juce::Component> makeExportPanelWithName (AudioEngine& engine, const juce::String& projectName, const juce::String& templ, juce::Time now,
                                                          juce::String& preview, juce::String& resolved, int stems = 0);
std::unique_ptr<juce::Component> makeExportPanelForTracks (AudioEngine& engine, const std::vector<int>& tracks);
// Round 190qp (#215 follow-up): the Export button with a folder in the file name writes into the export folder without the
// file dialog. Runs the real panel on `folder` (a scratch folder the check may write into; nothing is rendered: the
// export is caught where it would start) and returns "OK" or what failed; `shotPrefix` not empty: the window at 100 %
// and 150 % (<prefix>-export-folder-name.png / @150).
juce::String exportFolderTemplateCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix = {});
// Round 190ri: the same for the mixer track render window (WAV whatever the last export was, the recordings folder, FL's
// recording name, no file dialog, the plain Export window's folder left alone). "OK" or what failed.
juce::String exportTracksWindowCheck (AudioEngine& engine, const juce::File& recordings, const juce::String& shotPrefix = {});
// Issue #355 (round 190td): the export window's preset row, Update / Rename... and the "modified" mark. "OK" or "ERROR ...";
// with `shotPrefix`, pictures at 100 % and 150 %.
juce::String exportPresets355Check (AudioEngine& engine, const juce::String& shotPrefix = {});
// The render window of "Render as audio clip" (a pattern render: WAV, no file dialog; round 190gk's shot of FL's
// Start button). Nothing renders.
std::unique_ptr<juce::Component> makeClipRenderPanel (AudioEngine& engine);
} // namespace lynx
