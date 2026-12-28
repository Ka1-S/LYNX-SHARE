#pragma once

#include "engine/DllAsioDevice.h"
#include <array>
#include <optional>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <functional>

#include <juce_audio_utils/juce_audio_utils.h>

#include "core/UndoNames.h"
#include "core/StretchDefer.h" // round 190un
#include "core/LinkFormula.h"
#include "core/MidiLearnDetect.h" // round 190zb
#include "core/Multilink.h"
#include "core/RemoteMap.h"
#include "core/AutomationDisplay.h"
#include "core/HeldNotes.h"
#include "core/Mpe.h"
#include "core/RecordLoop.h"
#include "core/StepEdit.h"
#include "core/Preferences.h"
#include "core/RawMidi.h"
#include "core/LiveEventQueue.h"
#include "core/LiveInput.h"
#include "core/MidiInputTime.h" // round 190zn
#include "core/VisualFx.h"
#include "core/HardwareOutput.h"
#include "core/LiveRecordView.h"
#include "core/Recorder.h"
#include "core/CaptureAutomation.h"
#include "core/PedalHold.h"
#include "core/TakeRecording.h"
#include "core/WorkerPool.h"
#include "core/SerialJobs.h"
#include "core/PreviewTempo.h"
#include "engine/MidiSyncIo.h"
#include "engine/AbletonLink.h"
#include "engine/ControllerIo.h"
#include "core/RackRenderer.h"
#include "engine/AraHost.h"
#include "core/RenderAhead.h"
#include "core/RtStats.h"
#include "core/OverloadGuard.h"
#include "core/Dropouts.h"
#include "core/DeviceLoss.h"
#include "core/ScoreLog.h"
#include "core/FlpImport.h"
#include "core/History.h"
#include "core/NativeEngines.h"
#include "core/PluginWarmup.h"
#include "core/SnapshotExchange.h"
#include "core/Song.h"
#include "core/TweakStore.h"
#include "engine/PluginHost.h"
#include "engine/RenderStream.h"
#include "engine/SampleLibrary.h"
#include "engine/StreamPrefetcher.h"
#include "engine/Transport.h"
#include "core/OutputGuard.h" // issue #468 (round 190wm)
#include "core/LoopGuard.h"   // issue #468 (round 191m)

namespace lynx
{
struct AlsImportOptions;
// Round 190xe (G-presets): import options for a Live device / rack preset file: its own library (the ancestor holding
// "Ableton Folder Info"), then Live's installed / configured libraries (Library.cfg) for its samples' RelativePath.
AlsImportOptions livePresetImportOptions (const juce::File& preset);

class AudioLogger;
class RawMidiInputs;

// Owns the audio device, the processing graph and the document (Song).
// Sits between the driver and the AudioProcessorPlayer to advance the transport
// after each block, so every node sees the same start position.
//
// The Song is touched only by the UI thread; each edit publishes an immutable
// snapshot (RackState) to the audio thread.
// Folders of the most recent FL Studio installation (empty if none).
FlPathRoots findFlStudioRoots (int waitMs = -1); // (ms to wait for a slow drive; −1 = findFlStudio's own)
// The user's FL installation as the native FL engines read it (round 142): its folders and this PC's file system
const natives::FlAccess& flStudioAccess(); // (found once, and again after refreshFlStudioAccess)
// Settings › Files › FL Studio folder changed: the next flStudioAccess() is the new installation. References taken before
// stay valid (and keep the old one).
void refreshFlStudioAccess();

// Start-up trace hook (round 165i): Main's LYNX_TRACE_STARTUP log receives the engine's own steps (null: off)
inline void (*startupMark) (const char* step) = nullptr;

class AudioEngine final : private juce::AudioIODeviceCallback,
                          private juce::MidiInputCallback,
                          public juce::ChangeBroadcaster,
                          private juce::Timer
{
public:
    // workerThreads: extra audio threads (< 0 = by the CPU's cores). An engine that only serves an editor needs none.
    // userPluginList = false: the plugin host neither reads nor writes LYNX's plugin list and settings, nor reads FL's
    // plugin database in the background (round 180b: an editor inside another host must not, and its close must not
    // wait for that reader)
    // deferDeviceOpen (round 190go, the app's start): the engine is ready to play but opens no device, MIDI port or
    // prefetcher until openAudioDevice() / openMidiDevices() (the main window is built first). Until then it behaves
    // like an engine without a device; play pressed meanwhile starts with the device.
    explicit AudioEngine (bool openAudioDevice = true, int workerThreads = -1, bool userPluginList = true, bool deferDeviceOpen = false);
    // The audio device of the last session (else the default) and the parts that live with it: the device types,
    // the audio callback, the saved-setup watcher and the stream prefetcher; then the project's inputs, hardware
    // outputs and inserts open on it (what opening a project does). Message thread (JUCE's ASIO type wants one thread
    // for a driver's whole life). Does nothing when it is open already or the engine has no device.
    void openAudioDevice();
    // The MIDI inputs and the MIDI sync outputs (FL's MIDI settings). Message thread; once.
    void openMidiDevices();
    bool isAudioDeviceOpenPending() const noexcept { return devicePending; }
    // Windows (round 190go): the ASIO device of the last session is made and opened on a worker thread now (the
    // driver itself on JUCE's ASIO thread, cmake/LynxPatchJuce.cmake fix 29); openAudioDevice() then takes it. Making
    // and opening it took ~0.8 s of the start's critical path. Elsewhere, or for another device type: nothing.
    static void prewarmAudioDevice();
    // Round 190rp (crash reports since 0.1.31.2, group G1: one Windows machine hung at every start inside its ASIO
    // driver's open, 6 starts in a row): openAudioDevice notes "opening the audio device <type>: <name>" in the session
    // file before the saved device opens and "audio device opened" after. When the last session ended inside that open
    // (Main.cpp reads its steps), this start skips the saved device (no prewarm either), opens the default one, saves
    // that as the setup and the start-up notice says why. Set before prewarmAudioDevice / openAudioDevice.
    static inline bool skipSavedDevice = false;
    // the session step written before the saved device opens (Main.cpp looks for it)
    static constexpr const char* openingDeviceStep = "opening the audio device ";
    // Round 180b (LYNX's plugins in another host): this engine plays nothing, it serves an editor whose audio runs in the
    // plugin's own renderer. The editor's displays read that renderer's times and tap, and its running effect.
    void setExternalRuntime (ProcessTimes* times, std::function<std::shared_ptr<Effect>()> effect)
    {
        externalTimes = times;
        externalEffect = std::move (effect);
    }
    ~AudioEngine() override;

    juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }
    Transport& getTransport() noexcept { return transport; }
    const Transport& getTransport() const noexcept { return transport; }
    // The Song-mode playhead for the UI: the position folded into the song (its end goes back to the start), except
    // while the song plays on past its end (a Song-mode recording without a loop region, FL [EXEC] round 168k: the
    // counter reads 8:08 after recording a 1-bar song from bar 1; a bounce) or with a loop region
    // (round 190us: and in the Clip-launch layout past the song's end while the loop region doesn't loop, as Live)
    double songPlayheadTicks() const noexcept;
    // Round 190us (queue item 134): the main window switched its layout style (layoutstyle::current): the Clip-launch
    // layout plays on past the song's end, Pattern and Simple loop there (FL). UI thread.
    void layoutStyleChanged() noexcept { updateLinearSong(); }
    // Round 174e: how far the playhead has moved since the last audio block, for screens drawing faster than the blocks
    // come (144 Hz against 256-sample blocks, or larger buffers): the time since that block at its tempo, never more
    // than one block (so the next block's position is never passed: the playhead only moves forward). 0 when stopped.
    double playheadAdvanceTicks() const noexcept;
    SampleLibrary& getSampleLibrary() noexcept { return samples; }
    // An audio clip's own audio through its channel's instrument (core renderClipAudio), at the engine's sample rate, with
    // the samples, stretches and plugins the rack uses (round 189l, Make unique as sample). UI thread.
    ClipAudio renderClipAudio (std::size_t clipIndex);
    // Round 190ey (live check 190ew PL-3): the Playlist clip menu's Preview as FL plays it — the clip through its own
    // channel, so its mixer insert's effects and meter, from the clip's start to its end (core audioClipNote on the live
    // note queue). Transport start / stop end it, as does the next preview. False: no audio clip there. UI thread.
    bool previewClipThroughChannel (std::size_t clipIndex);
    void stopClipPreview() noexcept;
    bool isClipPreviewing() const noexcept { return clipPreviewKey >= 0; }
    MeterBank& getMeters() noexcept { return meters; }
    // Tools > Audio logger (REA round 153): records everything the Master plays to a WAV in the background.
    AudioLogger& getAudioLogger();
    PluginHost& getPluginHost() noexcept { return plugins; }
    // ARA 2 (round 190kx, engine/AraHost.h): the host of the audio clip channels edited in an ARA plugin; nullptr until the
    // song first has one (no ARA plugin, no document, no CPU before that). Message thread.
    AraHost* getAraHost() noexcept { return araHost.get(); }
    // Edits channel `channel` (an audio clip channel) in the ARA plugin `pluginId` (empty: back to its sampler), one undo
    // step. False: not an audio clip channel. The plugin's editor opens with AraHost::pluginOf afterwards.
    bool setChannelAra (int channel, const std::string& pluginId, const std::string& pluginName);
    // The ARA host brought in line with the song again (a channel whose plugin or sample was not ready is tried again)
    void refreshAra() { publishSong(); }
    // Online Sessions (round 168a): the channels / inserts whose third-party plugin is missing here and that play their
    // stand-in render instead (core/StandIns.h), as of the last publish — the Channel Rack and the Mixer badge them.
    bool playsStandIn (int channel) const noexcept
    {
        return std::find (standInChannels.begin(), standInChannels.end(), channel) != standInChannels.end();
    }
    bool insertPlaysStandIn (int track) const noexcept
    {
        return std::find (standInInserts.begin(), standInInserts.end(), track) != standInInserts.end();
    }

    // Freeze (round 190ay, core/StandIns.h lynx::freeze): a frozen channel plays its rendered audio and its instrument is
    // not loaded. frozenAudioMissing: its audio is not on disk (as of the last publish), so it plays its instrument
    // instead — never silence. freezeOutOfDate: the notes, tempo or arrangement it was rendered from changed since
    // (worked out on demand, once per edit of the song). Where the audio goes: next to the project's recordings. UI thread.
    bool frozenAudioMissing (int channel) const noexcept
    {
        return std::find (frozenMissing.begin(), frozenMissing.end(), channel) != frozenMissing.end();
    }
    bool freezeOutOfDate (int channel);
    // Frees now what the engine retired (the racks replaced by an edit, with the instruments and hosted plugin
    // instances only they still held) instead of on the next message: for the command-line modes, which run without
    // a message loop, before they measure memory or count plugin instances. Message thread.
    void freeRetiredRacks()
    {
        rackExchange.collectGarbage();
        rackDisposer.flush();
    }
    juce::File getFreezeFolder() const { return recordingFolder.getSiblingFile ("Frozen"); }

    // Third-party plugins from the last imported .flp that were not found among the scanned ones.
    const juce::StringArray& getMissingPlugins() const noexcept { return missingPlugins; }
    // "plugin → file (how it was found)" for the plugins of the last imported .flp
    const juce::StringArray& getMatchedPlugins() const noexcept { return matchedPlugins; }
    // plugins found whose saved settings could not be carried over (VST2 <-> VST3): "name (format)"
    const juce::StringArray& getPluginsWithoutState() const noexcept { return pluginsWithoutState; }
    // What the last imported .flp converted, approximated or left out.
    const FlpImportReport& getImportReport() const noexcept { return importReport; }
    // The last imported .flp's plugins that were not found, with what uses them and what LYNX put in their place.
    const std::vector<MissingPlugin>& getMissingPluginDetails() const noexcept { return missingPluginDetails; }

    // Live instances (to open the plugin window). nullptr if not a plugin.
    std::shared_ptr<Instrument> getChannelInstrument (int channel) const;
    std::shared_ptr<Effect> getEffect (int track, int slot) const;

    // Copies the plugins' current state into the Song (before saving).
    // Remote snapshots capture into a copy and do not change working time, history or revision.
    Song snapshotForRemoteControl();
    juce::String remoteDeviceStateHash();
    // Stage and validate a complete edit before one native history step. Playback must be stopped.
    bool editSongRemoteTransaction (const std::function<void (Song&)>& stage, const std::function<bool()>& cancelled = {}, bool preserveRuntimeIdentity = false);
    void undoRemoteControl (const std::function<bool()>& cancelled = {});
    void redoRemoteControl (const std::function<bool()>& cancelled = {});
    juce::String getRemoteHistoryError() const { return remoteHistoryError; }
    void capturePluginStates(); // (before every save: also adds the working time so far, see stampWorkTime)
    // Round 190ua (issue #370): mixer slot `slot` of insert `track` with its running plugin's state as it is now (a hosted
    // plugin's chunk, in-process or in a separate process; the plugins inside a Patcher too), as a save would write it;
    // the song is not changed. nullopt: no such slot.
    std::optional<EffectSlot> liveEffectSlot (int track, int slot);
    // Edison slots (round 190cd, core/EdisonFx.h): audio that changed since it was last written goes to a new WAV in
    // the recording folder and the slot points at it (not an undo step). Called after a take, when an Edison window
    // closes and before every save. UI thread.
    void flushEdisonAudio();
    // Recordings into Edison slots go on while their windows are closed (as FL's plugin does): this moves what the
    // audio thread recorded into the takes (the engine's timer calls it) and flushes a take that ended by itself.
    void pumpEdisonRecordings();
    // Round 190gk: slots a Gross Beat picked from MIDI notes become its Time slot / Volume slot parameters, as FL's
    // click does (not an undo step); the engine's timer calls it.
    void pumpGrossBeatPicks();
    // Round 190ao (Bitwig's "Reload plug-in"): a hosted plugin of a channel (track < 0) or a mixer slot that is down:
    // it crashed inside a call and was switched off, or its separate process died or stopped responding.
    struct HostedSlot
    {
        int channel = -1, track = -1, slot = -1;
        bool operator== (const HostedSlot& o) const noexcept { return channel == o.channel && track == o.track && slot == o.slot; }
    };
    bool hostedPluginDown (HostedSlot where) const;
    // Round 192a2 (engine/PluginLoads.h): a plugin that loads in its own process while LYNX goes on. This is a state of its own:
    // such a slot is neither down nor without its plugin, hostedPluginDown says no and there is no instance to ask yet.
    // The load of a slot (nullptr: it does not load), all slots that do, and the ones that are there now taken in (the engine's
    // timer; true: there were some). Message thread
    std::shared_ptr<const PluginLoad> loadingPlugin (HostedSlot where) const;
    std::vector<HostedSlot> loadingPlugins() const;
    // round 192a: the hosted plugins of channels and slots that are on, but have no plugin (not on this PC, or it did not start): an
    // export is made without them, and says so. Those inside a Patcher too; not the ones that still load
    juce::StringArray pluginsNotThere() const;
    bool takeLoadedPlugins();
    // Round 192a2: a plugin that gets its own process loads there while LYNX goes on. On for an engine with an audio device, as
    // deferStretches: an export and the tests' engines wait for their plugins (this one's test sets it)
    bool loadPluginsAside = false;
    void setHostedParameter (HostedSlot where, int param, float value); // (one that still loads gets it when it is there)
    // The plugins that are down (channels first); `named`: only the ones with that PluginRef name.
    std::vector<HostedSlot> downHostedPlugins (const std::string& named = {}) const;
    // Round 192a: the ones to start again by themselves: nothing is wrong with them, only the connection to their process broke,
    // and it is the first time. `waits`: an export runs; ask again after it. Message thread; noteBroughtBack once they were.
    std::vector<HostedSlot> cutOffHostedPlugins (bool& waits) const;
    void noteBroughtBack (const std::vector<HostedSlot>& which);
    // Starts those plugins again, each from its last captured state (a running plugin's is captured now; one that is
    // down keeps what the last save, backup or capture took), without reopening the project. Only ever on request:
    // a plugin that goes down again stays down until this is called again. The song and the undo history are not
    // changed (close the plugins' windows first: a window keeps the old instance alive). Returns how many run again.
    // Plugins inside a Patcher are not covered.
    int reloadHostedPlugins (const std::vector<HostedSlot>& which);
    // Round 190ao (pain point 13): a short C5 on the channel that hosts `plugin`, a moment from now (a preset was just
    // loaded into it; the preset menu's "Play a note when a preset loads"). Only while the song is stopped; a note
    // still sounding from the last call ends first. False when nothing will play (an effect, a plugin outside the
    // Channel rack, the song playing or recording). auditionState: 0 idle, 1 waiting to start, 2 sounding (tests).
    bool auditionPreset (const juce::AudioPluginInstance& plugin);
    // Round 190dg (the Simple sound picker's installed plugins): the same short note on channel `channel`, whatever it
    // plays (a plugin just loaded there is heard as it is; it can't be rendered aside the way auditionSound does). The
    // same conditions: only while the song is stopped and not recording.
    bool auditionChannelSound (int channel);
    int auditionState() const noexcept { return auditionChannel < 0 ? 0 : auditionSounding ? 2 : 1; }
    // Round 190bu (the Simple workflow's sound picker): `channel`'s instrument heard alone through the preview output,
    // without touching the song — the notes `keys` in turn (core/RackRenderer.h renderAudition). False when the
    // instrument can't be built or makes no sound on this computer. `seconds` (optional) = how long the audition is.
    bool auditionSound (const ChannelDef& channel, const std::vector<int>& keys, double* seconds = nullptr);
    // FL's Project info working time (REA round 167g): wall-clock time since the project was opened, added to the
    // saved total at each save. workSecondsNow() = the saved total + this session so far.
    void stampWorkTime();
    double workSecondsNow() const;
    void resetWorkTime();  // Project info › "Reset working time": created = now, working time 0, the clock restarts
    // Issue #498 (round 190xm, LYNX extra core/WorkClock.h): the clock paused (the time so far added) or running again
    void setWorkClockRunning (bool running);
    bool isWorkClockRunning() const noexcept { return ! workPaused; }
    void markCreatedNow(); // a new project: Project info › created = now (when it has no date yet)
    // issue #231 (round 190ns): a project without a date takes `file`'s creation date (platform::fileBirthSeconds), when the
    // file system keeps one; nothing changes otherwise
    void markCreatedFrom (const juce::File& file);
    // Offline render mode for the hosted plugins (setNonRealtime), around renderOffline.
    void setPluginsRenderMode (bool offline);
    // round 192a: the render's thread, before it starts: every plugin is ready (false: cancelled, or lastRenderStats.notReady)
    bool waitForPluginSetUps (const std::function<bool (double)>& progress);
    // round 192a: the hosted plugins that run (or their names, of `before`, that no longer do: the first one)
    std::vector<juce::AudioPluginInstance*> runningHostedPlugins() const;
    static juce::String lostPlugin (const std::vector<juce::AudioPluginInstance*>& before);
    std::vector<juce::AudioPluginInstance*> bouncePlugins;
    // Round 190jb (owner decision: FL-exact; REA_rodada190jb): an export renders with the hosted plugin instances that
    // play, as FL does, not with new copies (engine/Exporter.h, LiveExportHold). holdForExport (message thread) stops
    // playback, makes the device callback output silence without touching the rack and halts render-ahead; it returns
    // true once nothing of this engine runs the plugins any more (false, nothing held: a recording or a real-time
    // bounce is running, or the device callback did not come back within `timeoutMs` — the export then makes its own
    // instances, as before). releaseAfterExport (message thread) lets the engine play again and publishes the song
    // (the units take this song's routes and side inputs back).
    bool holdForExport (int timeoutMs = 3000);
    // (message thread) the device block in progress has ended; false: not until `until` (Time::getMillisecondCounterHiRes).
    // Round 192a: what was stopped before the call is stopped for every block after it (the callback marks itself busy
    // before it reads whether the song plays, both seq_cst).
    bool waitForBlockEnd (double until) const noexcept;
    // Round 192a (a real-time export starts as an offline one does): stopped, everything that still sounds in LYNX ends —
    // its own instruments are cut (one that still sounds is made anew), then Stop sound and RackRenderer::cleanStartChannel — and the rack has
    // done it when this returns true; false: not until `until`. (Outboard gear and a plugin without a reset ring on.)
    bool startFromSilence (double until);
    int cleanStarts = 0;
    void releaseAfterExport();
    bool heldForExport() const noexcept { return exportHold.load (std::memory_order_acquire); }
    // The export engine's side: its rack builds take the hosted plugins (and the Patchers that host plugins) these return
    // instead of making new ones (nullptr: made new). Set before setSong; empty functions = none.
    using LiveInstrumentSource = std::function<std::shared_ptr<Instrument> (const ChannelDef&, double sampleRate)>;
    using LiveEffectSource = std::function<std::shared_ptr<Effect> (const EffectSlot&, double sampleRate)>;
    void setLiveUnits (LiveInstrumentSource instrument, LiveEffectSource effect);
    // (round 192a) a plugin the song needs could not be started (its name): renderOffline renders nothing, lastRenderStats.notReady names it
    void refuseRenderWithout (const juce::String& plugin) { neededPlugin = plugin; }
    // Every hosted plugin of the song that has not crashed (channels, inserts, inside Patchers); `notifyRender` is the
    // plugin's "Notify about rendering mode" option. Message thread or the render thread, while nothing else edits.
    void forEachHostedPlugin (const std::function<void (juce::AudioPluginInstance&, bool notifyRender)>& visit) const;
    // (round 192a) the same without those that are switched off: a muted channel's, a slot's that is off
    void forEachHeardPlugin (const std::function<void (juce::AudioPluginInstance&)>& visit) const;
    // The render's plugin warm-up (renderOffline, round 155): silent discarded blocks until the hosted plugins settle,
    // then a new PDC plan if a latency changed and LYNX's own units reset. Returns blocks == 0 when the song has no
    // hosted plugin. `latency` receives the delay compensation's total afterwards.
    warmup::Result warmUpPlugins (const warmup::Settings& settings, double sampleRate, int blockSize,
                                  const std::function<bool (double)>& progress, int& latency);

    void play() noexcept;
    // FL's Stop pressed while already stopped (REA midiout190jl, FLEngine 0x11ca520 → 0x11c9de0): CC 123 on the 16
    // channels of every MIDI output with "Send all notes off"
    void stopWhileStopped() noexcept { midiSync.requestTransportNotesOff(); }
    // --cliplooptest (round 167q): the device callback, driven by hand with a stand-in device
    juce::AudioIODeviceCallback& deviceCallback() noexcept { return *this; }

    // Performance mode (round 165m, core/Performance.h): launch / release / stop zone clips (message thread). The
    // clips start on the next block, quantized by their track's Performance settings; nothing launches while stopped.
    void performanceCommand (const perf::Command& command) noexcept { performanceLive->commands.push (command); }
    // FL sends the typing keyboard's notes as MIDI channel 1: they launch performance clips when that is the "MIDI
    // channel used for playlist live mode" and Performance mode is on (the same test as the MIDI input's)
    bool typingNotesLaunchClips() const noexcept
    {
        return performanceMidiChannel.load (std::memory_order_relaxed) == 1 && performanceMidiOn.load (std::memory_order_relaxed);
    }
    const perf::Live& performanceState() const noexcept { return *performanceLive; }
    // The clip grid (round 181a, core/ClipLauncher.h; message thread). A launch while stopped starts the transport, as the
    // first thing a launcher does; a stop while stopped does nothing. Without a grid in the project: nothing at all.
    void launcherCommand (const launcher::Command& command);
    // What plays per track, or nullptr while no project has had a grid (never with Pattern workflow).
    const launcher::Runtime* launcherState() const noexcept { return clipLauncher.get(); }

    // --- recording into the clip grid's slots (round 190bv; core/SessionOps.h, docs/analise/REA_rodada190bv.md) ---
    // A column of the grid is a Playlist track. Armed, it records what is played on its instrument's channel (a track
    // without one: on any channel), or, a track that plays through a mixer insert with an input, that input's audio
    // (the insert is armed with it). Arming is not saved. `exclusive`: the other tracks are disarmed.
    enum class GridInput : std::uint8_t { midi, audio };
    GridInput gridTrackInput (int track) const;
    void setGridTrackArmed (int track, bool armed, bool exclusive = true);
    bool isGridTrackArmed (int track) const noexcept;
    // The record button of an empty slot on an armed track: the recording starts on the next point of the global launch
    // quantisation (the transport starts if it was stopped, after the count-in of the record options), stops what the
    // track plays there, and runs until endSlotRecording, or for the fixed length. False: the slot has a clip, or the
    // track is not armed.
    bool recordSlot (int track, int scene);
    // Ends the track's recording on the next quantisation point. `thenPlay`: the new clip plays on in a loop from
    // there (the recording clip's launch button); otherwise the track stops (a stop button).
    void endSlotRecording (int track, bool thenPlay);
    // The name the next MIDI clip recorded on a track gets (round 190cy, Live's "<track> <n>"; the grid shows it on the
    // recording slot before the clip exists).
    std::string slotRecordingName (int track) const;
    // The Session Record button. Nothing recording: every armed track records into `scene` where its slot is empty,
    // and armed tracks whose MIDI clip is playing take what is played into that clip as it loops (overdub).
    // Recording or overdubbing: the recordings go on into loop playback and overdub ends.
    void toggleSessionRecord (int scene);
    bool isSessionRecording() const noexcept { return ! slotTakes.empty() || sessionOverdub; }
    bool isSessionOverdubbing() const noexcept { return sessionOverdub; }
    // A fixed recording length in bars (0 = until it is ended). Not saved.
    void setSlotRecordBars (int bars) { slotRecordBars = juce::jlimit (0, 32, bars); }
    int getSlotRecordBars() const noexcept { return slotRecordBars; }
    launcher::Runtime* launcherStateForSnapshot() noexcept { return clipLauncher.get(); } // --gridshot: a sample of what plays
    perf::Live& performanceStateForSnapshot() noexcept { return *performanceLive; } // --perfshot: a sample of what plays
    void stop() noexcept; // also cancels a count-in or a wait for the first note

    // Recording options (docs/WORKFLOW_FL.md P2: recording set). UI thread.
    struct RecordOptions
    {
        int countInBars = 0;            // 0 = off
        // FL's "Precount duration" (core/CountIn.h, issue #152): the length the count-in keeps while it is off, so
        // Ctrl+P turns a 2-bar count-in off and back on at 2 bars. A count-in that is on sets it.
        int countInLength = 1;
        bool waitForInput = false;      // playback starts at the first played note
        // FL's Wait for input right-click (manual "Toolbar panels", round 190ld): "Only when recording" (on = LYNX's
        // behaviour so far: Play alone never waits) and "Respect recording filter" (only input the recording filter takes
        // starts it: notes start it only while the filter records notes)
        bool waitOnlyWhenRecording = true;
        bool waitRespectFilter = false;
        RecordMode mode = RecordMode::replace; // "Blend recorded notes" off, FL's factory default (round 177c)
        std::int64_t quantise = 0;      // record quantise in ticks (<= 1: as played); follows the global grid
        bool placeSongClip = true;      // song mode: a take puts a clip of the pattern where recording started
        // recording filter (FL's record button right-click, REA_rodada88): what a take records
        bool recordNotes = true;        // notes played (MIDI and PC keyboard)
        bool recordAudio = true;        // audio of the armed inserts' inputs
        bool askWhatToRecord = true;    // the record button asks first ("What would you like to record?")
        // FL's record menu "Options" (REA round 134): arming recording also starts playback
        bool startsPlayback = false;
        // LYNX's own "Disarm the inserts when recording stops" (record menu and Mixer › Disk recording; issue #16): the
        // armed inserts are disarmed when a take stops. FL has no such option (round 166e measured: neither its
        // "Disarm on stop" nor the mixer's "Auto-unarm" disarms the inserts after a live take).
        bool disarmOnStop = false;
        // LYNX's "Low latency while recording" (round 190aq, core/LowLatency.h; FL has no such switch): while an insert
        // with an audio input is armed or monitored "On", the latency-adding effects on its path to the Master are
        // bypassed and the PDC plan is made without them; they return when it is disarmed. What is recorded and the
        // saved project never change. Off by default.
        bool lowLatencyRecording = false;
        // FL's record menu "Disarm on stop" (RecDisableOnStopMenu, round 166e measured): the record switch turns off when
        // playback stops after recording
        bool recordOffOnStop = false;
        // FL's Mixer › Disk recording › "Auto-unarm" (round 166e measured): "Render armed tracks to wave file(s)"
        // disarms the tracks it rendered
        bool unarmAfterRender = false;
        // FL's Mixer › Disk recording › "Auto-create audio clip" (on by default, round 167a [SHOT s28–s37]): the files
        // "Render armed tracks to wave file(s)" writes go on the Playlist (mixerops::placeRenderedFiles)
        bool autoCreateClip = true;
        // FL's Mixer › Disk recording › "Latency compensation" (round 190dx; checked by default in FL's form): off, takes
        // are placed with no latency compensation at all (takes::compensation)
        bool latencyCompensation = true;
        // FL's Mixer › Disk recording › "Auto name playlist tracks" and "Group loop recorded takes" (round 190xr; both on
        // in FL 2026's globals and its menu, enabled only while "Auto-create audio clip" is on, REA FUN_0129d440): a loop
        // record's later passes take the first pass's track name and colour / join its track group
        // (takes::TakeOptions). Saved in the UI settings as FL names them in its own (AutoNamePLTracksFromRec,
        // AutoGroupLoopRecordedTakes).
        bool autoNameTracks = true;
        bool groupLoopTakes = true;
        // FL's record menu "Quantize" section (REA round 139); `quantise` is the grid. quantiseStarts = "Note start
        // time", noteEnd = "Note end time" (quantize) / "Leave note duration" (keepLength) / neither (keepEnd),
        // toStepSequencer = "Record to step sequencer"
        bool quantiseStarts = true;
        NoteEnd noteEnd = NoteEnd::keepLength;
        bool toStepSequencer = false;
        // FL's "Enable recording markers": the Playlist's "Start recording" / "Stop recording" markers limit what a
        // take keeps in song mode (notes started outside are dropped, audio clips are cut to the ranges)
        bool recordingMarkers = false;
        // FL's recording filter "Automation" (REA round 143): moved parameters become automation (song mode: automation
        // clips; pattern mode: the pattern's events); Quantize › "Automations" puts their points on the snap
        bool recordAutomation = true;
        // FL's recording filter "Clips" (REA round 146 B5, round 165m): Performance mode's launched clips are written
        // into the arrangement where they played
        bool recordClips = true;
        bool quantiseAutomation = false;
        // round 163 (Pro Tools / Nuendo): punch in/out on the Playlist's loop region (instead of loop recording; the
        // song plays straight through it), pre-roll before the punch-in (or before the position recording starts at)
        // and post-roll after the punch-out (then playback stops). Bars; 0 = off.
        bool punchLoopRegion = false;
        // round 190lx (DL-61, Live's separate Punch-In / Punch-Out switches, manual 19.3.1): which ends of the loop region
        // the punch uses while punchLoopRegion is on. In only: the take starts at the region's start and runs on until
        // stopped; out only: it starts where recording starts and ends at the region's end (then the post-roll).
        // Both (the default, the other looks' one switch): round 163's punch in/out.
        bool punchIn = true, punchOut = true;
        int preRollBars = 0;
        int postRollBars = 0;
        // round 174d (ADR): pre / post-roll in seconds instead of bars while ≥ 0 (the ADR window sets them for its
        // record cycle; not saved)
        double preRollSeconds = -1.0;
        double postRollSeconds = -1.0;
        // FL's "Loop record" (toolbar LoopRecordBtn / Options, round 170e3 [DECOMP 0xf1e2a0 toggles a global that
        // FUN_011d4800 reads: off while recording, the play end becomes "never", so playback runs on]): on, Song mode
        // recording loops the loop region (one take per pass); off, it plays straight through the region and the notes
        // and audio stay where they were played. Pattern mode always loops the pattern in LYNX.
        bool loopRecord = true;
        // LYNX's own option (off = FL's result, REA round 177c): after loop recording only the last pass plays, on top
        // of the other passes (muted, newest first, folded). Round 163's behaviour.
        bool lastLoopPassPlays = false;
        // round 170d (the Busy Works video: the chord on the downbeat after the count-in was lost; Cubase's "MIDI Record
        // Catch Range", Logic keeps count-in notes): notes played during the count-in are recorded, and a note-on at most
        // this many ticks before the take's start goes onto the start (0 = off: they keep their real time)
        std::int64_t catchWindow = ppq / 4;
        // round 170d (Pro Tools / Cubase / REAPER): played notes are recorded where they were heard, moved back by the
        // output buffer + the driver's output latency
        bool compensateOutput = true;
    };
    // The range this recording keeps (pre-roll or punch), while one is active. UI thread.
    std::optional<PunchRange> getActivePunch() const noexcept { return activePunch; }
    const RecordOptions& getRecordOptions() const noexcept { return recordOptions; }
    void setRecordOptions (const RecordOptions& options);

    // Play pressed: with recording on, honours wait-for-input and the count-in; otherwise play().
    void startPlayback();
    // The song's initial values (FL's initialized controls) back on their targets, in song mode; play() and a
    // seek while playing do it (REA round 146). UI thread.
    void resetToInitialValues() noexcept;
    bool isWaitingForInput() const noexcept { return waitingForInput.load(); }
    bool isCountingIn() const noexcept { return transport.countIn.load() > 0.0; }
    // Ableton Link (round 190gl): Play was pressed and waits for the session's phase (a Stop cancels it)
    bool isLinkWaiting() const noexcept { return transport.linkWaiting.load(); }
    // The audio clock the last callback left (core/Recorder.h LiveClock) and where an event played at `eventMs`
    // (juce::Time::getMillisecondCounterHiRes) is recorded: sample-accurate against the block, minus the output
    // latency when compensateOutput is on (round 170d). Any thread.
    LiveClock liveClock() const noexcept;
    double recordTickFor (double eventMs) const noexcept;
    // The count-in catch of the take being counted in / recorded (round 170d; UI thread).
    const CountInCatch& getCountInCatch() const noexcept { return takeCatch; }
    // Record › Capture MIDI (round 170d, LYNX's own): the last phrase played without recording into the current pattern
    // (core/Recorder.h captureMidi), one undo step. UI thread.
    CaptureResult captureMidi();
    // Round 190zb (core/CaptureCue.h): Capture MIDI has notes to take (the Record button's dot). UI thread.
    bool captureReady() const;
    // Round 190ef / 190em (the Clip-launch layout with the clip grid shown, as Live 12.4.16 captures into its Session
    // view, live check 190ei): the same phrase on `track` (the caller passes the armed track), one undo step.
    //   - `track` plays a MIDI clip while the transport runs: the notes go INTO that clip; its loop content is unrolled up
    //     to the bars just played and its start / loop move there (session::captureIntoClip). `into` = true.
    //   - else a new, unnamed clip in the slot session::captureSlot picks from `scene` (the selected scene), launched at
    //     once (a stopped transport starts). Played while stopped, the song tempo is set from the phrase first
    //     (session::phraseTempo).
    // `placed`: the row written (−1: nothing captured). The notes play on the track's instrument channel.
    CaptureResult captureMidiToSlot (int track, int scene, int& placed, bool& into);
    // Record › Capture automation (round 190op, research190oe P7; LYNX extra after Live 13's announced Capture Automation):
    // the knob / fader / button moves made while playing without recording (core/CaptureAutomation.h, the last two
    // minutes) become automation — the last continuous gesture of each moved control, in the layout's form: the Pattern
    // layout an automation clip (a lane while lanes are on), Clip-launch the Arrangement lane or, for a control moved
    // while a grid clip played on its track, that clip's envelope, Simple a lane; Pattern mode the current pattern's events.
    // One undo step; a second capture takes only newer moves. UI thread.
    struct AutomationCaptureResult
    {
        int controls = 0, points = 0;
    };
    AutomationCaptureResult captureAutomation();
    const captureauto::Buffer& getAutomationCapture() const noexcept { return automationCapture; } // (tests)
    void addAutomationCaptureSample (const captureauto::Entry& e) { automationCapture.add (e); } // (tests, --selftest)
    captureauto::Buffer& automationCaptureForTests() noexcept { return automationCapture; } // (round 190pa: its play passes)

    // Per-insert record arm: each armed insert records its own audio input (Mixer › insert › input source) into
    // its own take (arming one turns audio recording on; disarming the last one turns it off). Not saved.
    void setInsertArmed (int track, bool armed);
    bool isInsertArmed (int track) const noexcept;
    const std::vector<int>& getArmedInserts() const noexcept { return armedInserts; }
    void rewind() noexcept;
    void seek (double ticks) noexcept;

    // Preview of an audio file (browser). An invalid/empty file stops the preview.
    void previewFile (const juce::File& file);
    // Round 190iz: the Browser's preview (FL's): from `startFraction` of the file (Shift+Click, a click on the preview
    // strip's waveform) for 5 seconds (core/BrowserSend.h browserpreview), or to its end when `full` (Alt+Click, the
    // strip's Play button, or the "Full sample preview" option). previewFile (file) plays the whole file from its start.
    void previewFile (const juce::File& file, double startFraction, bool full);
    void setFullSamplePreview (bool on) noexcept { fullSamplePreview = on; }
    bool isFullSamplePreview() const noexcept { return fullSamplePreview; }
    // The Browser's "Preview in time" (LYNX extra, round 190aq, core/PreviewTempo.h; off by default): a previewed loop
    // plays stretched to the project's tempo and, while the transport plays, starts on the next beat. A file with no
    // usable tempo plays as it always did. The stretch is made on a worker thread: previewFile returns at once and the
    // sound starts when it is ready. UI thread.
    void setPreviewInTime (bool on) noexcept { previewInTime = on; }
    bool isPreviewInTime() const noexcept { return previewInTime; }
    struct PreviewTiming
    {
        juce::String path;          // the previewed file ("" = none since the last stop)
        bool pending = false;       // its tempo is being read or its stretch made: nothing sounds yet
        bool inTime = false;        // it has a tempo: it plays stretched and / or on the beat
        double fileBpm = 0.0, projectBpm = 0.0, ratio = 1.0; // ratio: played length / file length (1 = not stretched)
        previewtempo::Source source = previewtempo::Source::none;
        double prepareMs = 0.0;     // from previewFile to the sample handed to the player (tempo + stretch; 0 = cached)
        std::size_t frames = 0;     // the played sample's length
        bool loading = false;       // round 191c: the file is being decoded off the message thread: nothing sounds yet
    };
    const PreviewTiming& getPreviewTiming() const noexcept { return previewTiming; }
    // An in-time preview's progress 0..1 (0 while it is prepared or waits for its beat), −1 when none plays.
    double getPreviewInTimeProgress() const noexcept;
    // Waits for the preview being prepared and starts it (tests and tools: no message loop needed). UI thread.
    void finishPreviewJobs();
    // Round 191c (monkey stalls of 2-8 s: a Browser click decoded the file on the message thread): `path` decoded on the
    // preview's worker, after any decode a preview asked for before (one decode serves both: the library's cache shares
    // it), then `done` on the message thread with the sample (nullptr: unreadable). The decode is skipped, and `done` not
    // called, when `wanted` no longer holds `serial` by the time the worker gets to it (a newer file was asked for).
    // A file something already holds is handed back at once (no worker). UI thread.
    void loadSampleLater (const juce::String& path, std::shared_ptr<const std::atomic<std::uint64_t>> wanted, std::uint64_t serial,
                          std::function<void (std::shared_ptr<const SampleData>)> done);
    // Round 192b: editSong for an edit that brings in `path` as a new channel's sample. A file nothing holds decoded yet is
    // read on the preview's worker: the edit is there at once (the path in the song, so a save made meanwhile has it), the
    // channel is silent until the file is read and gets its sample then, outside the undo history (as a lazily read one,
    // round 190xe). True when the file is still to be read. Message thread.
    bool editSongReadingSampleLater (const juce::String& path, const std::function<void (Song&)>& edit);
    // a test hook: loadSampleLater's worker waits this long before it reads, as a slow disk would
    static std::atomic<int> laterReadDelayMsForTest;
    // How long the last prepared preview took (tempo detection + stretch), in ms (diagnostics).
    double getLastPreviewPrepareMs() const noexcept { return lastPreviewPrepareMs; }
    // How many previews started on a beat (diagnostics, tests).
    int getPreviewBeatStarts() const noexcept;
    // The Browser's preview volume (0..1.25, 1 = default; core/ValueMath.h previewGain). Applies to the preview
    // playing now too. UI thread.
    void setPreviewVolume (double volume) noexcept;
    double getPreviewVolume() const noexcept { return previewVolume; }
    // Plays a sound made in memory through the same preview output (the start-up sound). UI thread.
    void previewSample (std::shared_ptr<const SampleData> sample, bool loop = false, float gain = 0.8f, bool audioEditor = false,
                        std::int64_t startFrame = 0);
    // Round natives190kj: FL Edison's Scrub button — the audio editor's sample from `startFrame`, its speed then set with
    // setPreviewScrubSpeed (× normal, negative = backward, 0 = held). A previewSample (nullptr) ends it. UI thread.
    void previewScrub (std::shared_ptr<const SampleData> sample, std::int64_t startFrame);
    void setPreviewScrubSpeed (double speed) noexcept;
    // The Audio Editor's playback volume (its toolbar knob, round 162): 0..1.25 like the Browser's, 1 = unity.
    void setEditorVolume (double volume) noexcept;
    double getEditorVolume() const noexcept { return editorVolume; }
    // The frame of the previewed sample being played, -1 when the preview is silent.
    double getPreviewPosition() const noexcept;

    // Note played live (PC keyboard, preview). UI thread.
    // `record` = goes into the recording if recording is on (Piano Roll preview doesn't).
    void sendLiveNote (int channel, int key, float velocity, bool on, bool record = false);
    // GitHub #198 (round 190ks): a note played by clicking an instrument's own pads or keys (FPC's pads, DirectWave's and
    // Slicex's keyboards): heard on the channel and recorded while recording, as a played note — FL's host entry for a
    // plugin note "as if the user played it" (Dispatcher opcode 0x38 → the MIDI / typing keyboard's record-and-play
    // function, REA rea/REA-plugin-midiout-record.md). FL's own FPC / Slicex clicks only play (a LYNX extra here, the
    // issue's request). Never moved by the input scale snap (a pad's key is the pad). UI thread.
    void sendGuiNote (int channel, int key, float velocity, bool on);
    // The keys held right now on MIDI inputs and the typing piano (as played, before the scale snap), ascending; for
    // the Piano Roll's chord readout (any thread).
    std::vector<int> heldInputKeys() const;
    // Round 190ee: the key played last on a MIDI input or the typing piano (C5 = 60 before any): Edison's "Last hit"
    int lastPlayedKey() const noexcept { return lastHitKey.load (std::memory_order_relaxed); }
    // Round 190ih (FL's hint bar "Note on: C4 / velocity: 100", PLAN R3 DC-9): the last note of the typing keyboard or a
    // MIDI input (core/LiveNote.h); 0 = none yet. A note-off carries its note-on's velocity (as FL's hint shows it).
    // (unpacked with core/LiveNote.h)
    std::uint32_t lastLiveNote() const noexcept { return liveNote.load (std::memory_order_relaxed); }
    void markLiveNote (int key, int velocity127, bool on) noexcept;
    // The same for one MIDI channel (0-15; the typing keyboard plays on 0), as two 64-bit masks: the chord panel (round
    // 181b) counts each channel's keys on its own, as FL does.
    std::array<std::uint64_t, 2> heldInputKeyBits (int midiChannel) const noexcept;
    // The Audio logger's memory (Tools › Audio logger, round 181b). The audio thread writes it from the Master.
    RollingAudioLog& getRollingLog() noexcept;
    // The keys sounding on a channel right now (song / pattern notes, keyboard, MIDI): the Piano roll's keyboard lights
    // them (issue #14). Any thread.
    NoteMask soundingKeys (int channel) const noexcept;
    // round 190ih: a counter that moves with every block that struck a note on the channel (the rack's activity light)
    std::uint32_t noteStrikes (int channel) const noexcept;
    int voicesSounding() const noexcept; // round 190oa (DF-29): the toolbar's polyphony (FL's voices being mixed)

    // FL's score logger (REA round 165f): every note played on a MIDI input or the typing keyboard, recording or
    // not, for Tools › Dump score log to selected pattern. Any thread (a short spin lock; never the audio thread).
    std::vector<scorelog::Entry> scoreLogSnapshot() const;
    bool scoreLogEmpty() const;
    void clearScoreLog();
    // FL's Step edit (round 170e3, core/StepEdit.h): while on, every note played on a MIDI input or the typing keyboard
    // is also queued for the UI, which writes it into the pattern when the transport is stopped. Any thread.
    void setStepEdit (bool on) noexcept;
    bool isStepEdit() const noexcept { return stepEditOn.load (std::memory_order_relaxed); }
    std::vector<stepedit::Played> takeStepEditNotes();

    // Scale snap for played notes (MIDI input and the PC keyboard): scale index into notetools::scales()
    // (0 = off) and its root (0..11). Any thread.
    void setInputScale (int scale, int root) noexcept;
    int snapInputKey (int key) const noexcept;

    // All notes off on every channel (double-click on Stop). UI thread.
    void panic();
    // FL's Tools › Macros › Stop sound (Ctrl+H, round 170h2; FL64 MacroStopSoundActionExecute → FUN_011c8d10 →
    // FUN_011c8a40 (1, 1, 1) → FUN_012b5210): all notes off on every channel and MIDI out, and every effect and
    // plugin reset — the tails of delays and reverbs stop too. UI thread.
    void stopSound();
    // Issue #468 (round 190wm): how many times the output guard muted the device output (core/OutputGuard.h). The main
    // window compares it with what it has seen, resets the effects (stopSound) and shows a notice. Any thread.
    std::uint32_t outputGuardTrips() const noexcept { return outputGuard.trips(); }
    bool outputGuardMuted() const noexcept { return outputGuard.isMuted(); } // (audio thread's state: a hint for the UI and checks)
    // Issue #468 (round 191m): the input loop guard (core/LoopGuard.h). The main window's timer calls loopGuardTick about ten
    // times a second (message thread): true when the guard tripped now, i.e. a monitored input brings back what LYNX plays
    // (a monitor of the output as the default input, a loopback, a microphone at the speakers). From then on no insert
    // hears a device input until resumeInputMonitoring() (the notice's button) or the device starts again.
    bool loopGuardTick (bool now = false); // (`now`: checks step the audio faster than real time)
    bool loopGuardHeld() const noexcept { return loopGuard.isHeld(); }
    std::uint32_t loopGuardTrips() const noexcept { return loopGuard.tripCount(); }
    loopguard::Verdict loopGuardVerdict() const { return loopGuard.lastVerdict(); } // (checks: the last analysis)
    void resumeInputMonitoring();

    // Note recording (MIDI and PC keyboard) into the current pattern while playing. UI thread.
    void setRecording (bool shouldRecord);
    // FL's Tools › Macros › Cancel recording (MacroCancelRecordingAction, REA round 169k §2.3 [DECOMP 0xf1d7e0]): what this
    // recording pass wrote is thrown away (its notes, automation and audio takes; the take files are deleted), recording
    // turns off, the armed inserts stay armed and playback goes on. false: not recording. UI thread.
    bool cancelRecording();
    bool isRecording() const noexcept { return transport.recording.load(); }
    // Round 192e: a take runs now: Record is on and the song plays, counts in or waits for the first note; after Stop until the
    // take lies in the song (updateRecording, the next tick). Record lit and nothing playing is no take. UI thread.
    bool isTakeRunning() const noexcept
    {
        return recordPassActive || (isRecording() && (transport.playing.load() || isCountingIn() || isWaitingForInput()));
    }
    // Issue #538 (round 191n): the Playlist track a note take recorded now goes into, as a new clip (the Clip-launch and
    // Simple layouts: the armed track playing the channel the keys play, else that channel's instrument track); -1: FL's
    // take into the current pattern. The take that is running keeps the track it began with.
    int noteRecordTrack() const { return noteTakeTrack >= 0 ? noteTakeTrack : noteTakeTarget(); }
    // The last such take that ended (its track and its clip's pattern; -1 / -1: none since the last call), once: the main
    // window says where the notes went.
    struct TrackTake
    {
        int track = -1, pattern = -1;
    };
    TrackTake takeEndedTrackTake() noexcept { return std::exchange (lastTrackTake, TrackTake {}); }
    // Pattern mode, a take with Loop record off (round 170e5): the transport tick the pattern plays once from, < 0: none
    // Pattern mode: the Piano roll's time selection, which plays and loops (round 192e, core/PatternRange.h). A state of the
    // editor, not of the song: nothing is changed or saved, exports never see it.
    void setPatternRange (patternrange::Range range)
    {
        liveInput.patternRange.store (patternrange::pack (range), std::memory_order_release);
        if (recorder.isActive() && song.mode == PlayMode::pattern) // (changed under a take)
            recorder.changeRange (liveInput.playedRange(), patternPassTicks(), transport.positionTicks.load (std::memory_order_relaxed));
    }
    patternrange::Range patternRange() const noexcept { return patternrange::unpack (liveInput.patternRange.load (std::memory_order_relaxed)); }
    // the ticks one pass of the current pattern takes (longer than the pattern under a range that ends past it)
    std::int64_t patternPassTicks() const noexcept { return patternrange::period (song, liveInput.playedRange()); }
    double patternLinearOrigin() const noexcept { return liveInput.patternOrigin.load (std::memory_order_relaxed); }

    // Round 177d: the recording in progress as the editors draw it live (core/LiveRecordView.h). UI thread.
    struct LiveRecording
    {
        // the note take: the notes still held (positions in `pattern`, as they would be committed now) and, in Song
        // mode, the Playlist range the take covers so far: [from, to) on `track` (from = its clip's start or the origin)
        bool notes = false;
        int pattern = -1;
        std::vector<Note> held;
        int track = -1;
        std::int64_t from = -1, to = -1;
        std::int64_t origin = -1; // the song position of the pattern's start for `held`
        // the audio takes: each on the Playlist track it will land on, its current pass and its waveform
        struct Audio
        {
            int track = -1;
            liverec::AudioSpan span;
            std::shared_ptr<const liverec::LivePeaks> peaks;
            juce::String name;
        };
        std::vector<Audio> audio;
        std::optional<PunchRange> punch; // only this range is kept (pre-roll / punch in-out)
        bool any() const noexcept { return notes || ! audio.empty(); }
    };
    // cheap: a take records (notes held or recorded, or audio)
    bool isLiveRecording() const noexcept { return recorder.isActive() || takeCount > 0; }
    bool isRecordingAudioTakes() const noexcept { return takeCount > 0; } // audio takes are open (issue #152)
    LiveRecording liveRecording() const;

    // Audio recording from the interface input: with this on, recording (Rec + Play) writes the
    // input to a WAV and, on stop, the take becomes a Playlist clip (latency-compensated).
    // Enabling it opens the device input (only then does Windows show the mic as in use).
    void setAudioRecordingArmed (bool armed);
    bool isAudioRecordingArmed() const noexcept { return audioArmed; }
    juce::String getLastRecordingError() const { return recordingError; }
    // Where takes are written and how they are named (FL's project data folder, REA round 134): `folder` is
    // "<project folder>/Audio/Recorded" for a saved project (the global recordings folder otherwise), files are
    // "<projectStem>_<yyyy-mm-dd hh-mm-ss>_<insert name>.wav". UI thread.
    void setRecordingTarget (const juce::File& folder, const juce::String& projectStem);
    juce::File getRecordingFolder() const { return recordingFolder; }
    juce::String getRecordingStem() const { return recordingStem; }
    // A MIDI message as if a controller had sent it (the --bendrectest of round 167a). Message thread.
    void injectMidiInput (const juce::MidiMessage& message) { handleMidiInput (nullptr, {}, message); }
    // Round 190pl (--demo midi.input): the same as from an input device with this name ("LYNX demo keyboard"), so the
    // device's MIDI settings (on / off, MIDI channel, what it plays) apply as to hardware. Message thread.
    void injectMidiInput (const juce::MidiMessage& message, const juce::String& deviceName) { handleMidiInput (nullptr, deviceName.toStdString(), message); }
    // Round 190zm (--midiintiming --port): a message from a MidiInput the caller opened, through the device callback
    // itself (AudioDeviceManager's MIDI callbacks call the same function). MIDI thread.
    void midiFromDevice (juce::MidiInput* source, const juce::MidiMessage& message) { handleIncomingMidiMessage (source, message); }
    static juce::File defaultRecordingFolder();
    // The take files written since LYNX started (or since forgetRecordings), oldest first. UI thread.
    const std::vector<juce::File>& getSessionRecordings() const noexcept { return sessionRecordings; }
    void forgetRecordings (const std::vector<juce::File>& files);
    void addSessionRecordingForTests (const juce::File& file) { sessionRecordings.push_back (file); }

    // --- hardware recording (round 163, docs/analise/REA_rodada163c.md) ---
    // Options › Audio › Recording, saved in <settings>/recording.txt.
    struct RecordingSettings
    {
        takes::SampleFormat format = takes::SampleFormat::pcm24; // 24-bit or 32-bit float WAV; the device's rate
        bool trackTakeNames = true;  // "<Insert>_Take<N>.wav" (off: FL's "<project>_<date time>_<insert>.wav")
        int manualOffset = 0;        // samples added to the compensation (negative: earlier)
        bool useMeasured = true;     // a ping measured for this device setup replaces the driver's figures
        std::map<std::string, int> measured; // setupKey -> round trip (samples)
        int pingOutput = 0, pingInput = 0;   // device channels the ping uses (output pair's first, input)
        // round 190zn (190zm finding 5: the round trip moves from one device open to the next, ASIO4ALL by 141 samples
        // in 1 of 6): the ping runs again by itself each time the device opens (a LYNX extra, off by default: it plays
        // its clicks, and the noise when they do not come back, on the ping output)
        bool measureOnOpen = false;
    };
    const RecordingSettings& getRecordingSettings() const noexcept { return recordingSettings; }
    void setRecordingSettings (const RecordingSettings& settings); // saves
    // The current device setup's key (takes::setupKey) and its latency figures (pdc = the Master's PDC now).
    std::string currentSetupKey() const;
    takes::Latency currentLatency() const;
    // The latency ping: clicks on output channel pair `pingOutput` (and the next), listened for on input channel
    // `pingInput` through a loopback. Needs the transport stopped and the input open. Returns an error (empty: started).
    juce::String startLatencyPing (float clickLevel = 0.5f); // (round 190zm: --rectest --level; the app keeps 0.5)
    bool isPinging() const noexcept { return ping.isRunning(); }
    // round 190zn: the clicks did not come back and the ping's noise plays (measured by correlation)
    bool isPingPlayingNoise() const noexcept { return ping.playingNoise(); }
    // round 190zn: the ping "Measure again whenever the device opens" started (finished by the engine's timer)
    bool isPingingAfterOpen() const noexcept { return autoPing; }
    // the last of those: when it ended (getMillisecondCounter, 0 = none yet) and its result
    juce::uint32 lastPingAfterOpenMs() const noexcept { return autoPingEndedMs; }
    const takes::LatencyPing::Result& lastPingAfterOpen() const noexcept { return autoPingResult; }
    void cancelLatencyPing() noexcept { ping.cancel(); }
    // After isPinging() turned false: the result (stored for this setup when ok).
    takes::LatencyPing::Result finishLatencyPing();
private:
    void pingAfterDeviceOpen(); // (round 190zn)
public:
    // Record safe (round 163): a safe insert can't be armed (undoable, saved with the project).
    void setInsertRecordSafe (int track, bool safe);
    bool isInsertRecordSafe (int track) const noexcept
    {
        return track > 0 && track < (int) song.mixer.size() && song.mixer[(std::size_t) track].recordSafe;
    }
    // Frames lost while recording (the disk could not keep up; they became silence, the timing kept) since the
    // last take started.
    juce::int64 getLostRecordingFrames() const noexcept { return lostFrames; }
    // Interrupted takes (crash while recording): repaired WAVs and where they belonged. Scans the journals in the
    // given folders (the default recordings folder always). UI thread, at start-up.
    std::vector<takes::Journal> recoverInterruptedTakes (const std::vector<juce::File>& folders);
    // Puts recovered takes on the Playlist at their recorded positions (undoable). Returns how many were placed.
    int placeRecoveredTakes (const std::vector<takes::Journal>& recovered);
    // Takes that ended with nothing on the Playlist (round 192e): outside the punch, the pre-roll's start, the recording markers
    // or a loop region ahead, or without their slot. The files stay; the UI offers placeRecoveredTakes for them.
    std::vector<takes::Journal> takeKeptTakes() { return std::exchange (keptTakes, {}); }
    int getProjectCount() const noexcept { return projectCount; } // how many songs were opened in this engine so far (setSong)
    // Leaves them as files only (their journals are removed).
    void forgetInterruptedTakes (const std::vector<takes::Journal>& recovered);

    // --- external audio input through the mixer (REA_rodada88) ---
    // Names of the open device's input channels (all of them, open or not); empty without an input device.
    std::vector<std::string> getInputChannelNames() const;
    // Problems the UI explains to the user (translated there).
    enum class InputIssue
    {
        none,
        noDevice,          // no audio device open at all
        noInputDevice,     // the driver has no input device
        noInputOpen,       // recording with no input open
        armedWithoutInput, // armed inserts, none with an input source
        insertWithoutInput,// one armed insert (track) has no input source
        silentTake,        // round 190ir: every take of the pass is digital silence (a muted / wrong input, OS privacy)
        lowDisk,           // little room left on the recordings drive (detail = minutes)
        driveFull,         // round 192e: too little room to begin a take (under 30 s): no audio is recorded
        recordSafe,        // the insert (track) is record safe: not armed
        framesLost,        // the disk could not keep up: frames became silence (detail = how many)
        failed             // the driver refused (detail = its message) or a file could not be written (then `file`)
    };
    struct RecordingNotice
    {
        InputIssue issue = InputIssue::none;
        int track = 0;
        juce::String detail;
        // round 191s: a take's file that could not be created or written, and the system's code of the failed call (0: none
        // kept): the UI explains a refused folder (ui/WriteBlockedDialog.h)
        juce::File file;
        writeblock::OsError osError;
    };
    // Opens the input of the current driver: `deviceName` (separate-input drivers; empty = the one chosen in
    // Settings, else the default), all of its channels. UI thread.
    RecordingNotice openAudioInput (const juce::String& deviceName = {});
    bool hasAudioInput() const;
    // Closes the device input again when nothing needs it (no insert takes an input, no armed recording, no hardware
    // insert returning from it): a capture the Audio editor opened for one recording no longer keeps the input — and
    // Windows' microphone-in-use icon — on until LYNX quits, as in FL (round 165q). The input device's name is kept
    // for the next openAudioInput(). UI thread.
    void releaseAudioInputIfUnused();
    bool audioInputNeeded() const;
    // round 190ub (issue #371): whether the armed inserts' takes use the device input (an input chosen, or "External input
    // only"; Settings' "Record input audio" when none is armed). Tapped takes of routed audio don't.
    bool armedTakesNeedInput() const;
    // Sets an insert's input source (undoable; -1 = none) and opens the device input when needed.
    void setInsertInput (int track, int channel, bool stereo);
    void setInsertMonitor (int track, InputMonitor mode);
    // FL's "Record" position of an insert and LYNX's "also record the dry input" (round 168x, issue #41); undoable
    void setInsertRecordSource (int track, RecordSource source);
    void setInsertRecordDryToo (int track, bool on);

    // --- hardware output targets (REA round 156) ---
    // Names of the open device's output channels (all of them, open or not); empty without a device.
    std::vector<std::string> getOutputChannelNames() const;
    // Whether device output channel `c` is open (gets sound) right now.
    bool isOutputChannelOpen (int channel) const;
    // Sets a track's hardware output target (undoable; outputNone / outputDefault / a device channel) and opens
    // the device's output channels it needs (no trip to Audio settings). The Master's default is its first pair.
    void setTrackOutput (int track, int channel, OutputMode mode);
    // Opens the device output channels the song's targets need (that the device has). UI thread.
    void openTargetedOutputs();
    // --- issue #289 (round 190ya, core/Surround.h): the N-channel Master ---
    // The Master's channels (2, 6, 8 or 12; undoable): opens the device outputs they need.
    void setMasterChannels (int channels);
    // "Fold down to stereo for monitoring" (undoable, saved with the project).
    void setMasterFoldDown (bool on);
    // Insert `track`'s route to the Master: −1 = the Master's pair as always, else Master channel `channel` (0-based) with
    // `mode` (mono sum / left / right, or stereo = channels k, k + 1). Undoable.
    void setTrackMasterChannel (int track, int channel, OutputMode mode);
    // The 5.1 / 7.1 helper: the inserts `inserts` (in order) go to Master channels 1, 2, … alone (mono sum), named and
    // coloured after the layout's speakers, the Master takes the layout if it has fewer channels. One undo step.
    // Returns how many inserts were set.
    int setupSurroundBed (const std::vector<int>& inserts, int channels);
    // Whether the Master's channels 3… play folded into its pair right now (the switch, or a device without the outputs).
    bool masterFoldsNow() const noexcept { return hwOutput.masterFold.load (std::memory_order_relaxed); }
    // Round 190nc (DL-110, Live's Solo/Cue, core/SessionMixer.h): the Main strip's Cue Out (outputDefault = as Main Out;
    // opens its channels), Solo/Cue Mode switch and Cue Volume (0..1, Live's volume taper; `undoable` false while dragged).
    // Undoable edits of the clip grid's SessionCue (made with the grid). UI thread.
    void setCueOutput (int channel, OutputMode mode);
    void setCueMode (bool cue);
    void setCueVolume (float position, bool undoable);
    // How many output channels the open device has (0 without one)
    int outputChannelCount() const { return outputCountForCheck >= 0 ? outputCountForCheck : (int) getOutputChannelNames().size(); }
    // (tests and shots) a device with `count` outputs as far as outputChannelCount is concerned (−1: the real one)
    void setOutputChannelCountForCheck (int count) noexcept { outputCountForCheck = count; }
    // The hardware inserts' channels (round 164d): opens their outputs and, when one returns from an input, the device
    // input. UI thread.
    void openHardwareInsertIo();
    // Every hardware insert of the song (round 165c): a mixer slot's, or a node inside a Patcher (mixer-slot or generator
    // Patcher; `nodes` = the node index at each Patcher level). UI thread.
    struct HardwareInsertRef
    {
        bool channel = false; // a Channel Rack generator Patcher (index = channel), else a mixer slot (index = track)
        int index = 0, slot = 0;
        std::vector<int> nodes;
        bool operator== (const HardwareInsertRef&) const = default;
    };
    std::vector<HardwareInsertRef> getHardwareInserts() const;
    static EffectSlot* locateHardwareInsert (Song& song, const HardwareInsertRef& ref);
    std::shared_ptr<Effect> runningHardwareInsert (const HardwareInsertRef& ref) const;
    // The routed, active inserts whose round trip was measured for another device setup (device, rate or buffer size)
    std::vector<HardwareInsertRef> staleHardwareInserts() const;
    // Presses their Ping buttons (the clicks go out on their sends; the results are applied as they come back)
    void pingHardwareInserts (const std::vector<HardwareInsertRef>& refs);
    // After the device setup changed with stale inserts in the song: those inserts, once (the UI offers "Ping now")
    std::vector<HardwareInsertRef> takeHardwareInsertNotice() { return std::exchange (hwNotice, {}); }
    // Input level of an insert's source since the last call (0..1, per side). UI thread.
    // (the Mixer's strips take it 30 times a second; other views peek at the last value taken)
    float takeInputPeak (int track, int side) noexcept
    {
        const auto v = liveInput.meters.takePeak (track, side);
        if (track >= 0 && track < maxMixerTracks && (side == 0 || side == 1))
            lastInputPeaks[(std::size_t) (track * 2 + side)] = v;
        return v;
    }
    // Round 190ke: the Simple tuner's input: device input channels [first, first + count) mixed to mono into tunerTap()
    // while first >= 0. The tuner sets it only while it shows; −1 (the default) = off, the callback skips it. UI thread.
    void setTunerInput (int first, int count) noexcept
    {
        tunerCount.store (juce::jlimit (0, 2, count), std::memory_order_relaxed);
        tunerFirst.store (count > 0 ? first : -1, std::memory_order_release);
    }
    const visualfx::Tap& tunerTap() const noexcept { return *tunerTapData; }
    float peekInputPeak (int track, int side) const noexcept
    {
        return track >= 0 && track < maxMixerTracks && (side == 0 || side == 1) ? lastInputPeaks[(std::size_t) (track * 2 + side)] : 0.0f;
    }
    // A message for the user about recording (e.g. an armed insert without an input), once. UI thread.
    RecordingNotice takeRecordingNotice() { return std::exchange (recordingNotice, {}); }

    // MIDI learn: the next CC received becomes a controller linked to `target`.
    void learnMidiController (const AutomationTarget& target);
    bool isLearningMidi() const noexcept { return learning.kind != AutomationTargetKind::none; }
    // Global links (FL's "Override global link...", REA round 146): links in the MIDI settings that every project
    // follows unless it links the same target or controller itself. The next CC received becomes `target`'s.
    void learnGlobalLink (const AutomationTarget& target);
    // FL's "Multilink to controllers" (Options › Switches, Ctrl+J; round 177b-4, core/Multilink.h): the controls moved
    // while it is on link, in that order, to the controllers moved next; it switches itself off when all are linked
    void setMultilink (bool on);
    bool isMultilinkOn() const noexcept { return multilink.has_value(); }
    int multilinkQueued() const noexcept { return multilink ? (int) multilink->targets.size() : 0; }
    // the controls queued so far, in the order they were moved (round 190bt: "Link to controllers...")
    std::vector<AutomationTarget> multilinkTargets() const { return multilink ? multilink->targets : std::vector<AutomationTarget>(); }
    // the switch's menu: "Link to controller" (false) / "Override global links" (true): no more controls are queued,
    // the controllers moved next link to the queued ones (as project links / as global links)
    void multilinkToControllers (bool global);
    void removeGlobalLink (const AutomationTarget& target);
    // FL's "Remote control settings" / "Global link settings" windows (round 190bt). setTargetLinks: the control's
    // project links become `links` (one undo step; core setTargetLinks). setGlobalLink: the control's global link
    // becomes `link` (none: it is removed).
    void setTargetLinks (const AutomationTarget& target, std::vector<MidiLink> links, bool removeConflicts);
    void setGlobalLink (const AutomationTarget& target, const std::optional<MidiLink>& link);
    // The controller message that arrived last (the windows' "Auto detect"); `serial` grows with every message.
    struct ControllerSeen
    {
        int port = -1, channel = 0, cc = -1, value = 0;
        std::uint64_t serial = 0;
    };
    ControllerSeen lastControllerSeen() const noexcept { return controllerSeen; }
    // A controller message as if a device had sent it (tests, --snapshot). Message thread.
    void injectControllerForTest (int cc, int channel, int value, int port = -1);
    void timerCallbackForTests() { timerCallback(); } // (round 190oa: the engine's periodic step, for --details190oashot)
    // Round 190em: a played note in the score log (Capture MIDI's source) at a given time (--selftest).
    void logPlayedNoteForTest (double ms, int channel, int key, float velocity, bool on, double tick = -1.0);
    // Round 190ef, the reference's MIDI Map Mode / Key Map Mode (core/RemoteMap.h). In MIDI Map Mode the controllers and
    // keys received pick the control the map overlay selected instead of moving anything (no mapping acts, no key plays);
    // takeMapCapture gives the last one (once). Message thread.
    void setMapMode (remotemap::Mode mode);
    remotemap::Mode getMapMode() const noexcept { return mapMode; }
    std::optional<remotemap::MidiControl> takeMapCapture() { return std::exchange (mapCaptured, std::nullopt); }
    // A MIDI mapping of a clip slot, a scene, a track's stop button, Stop all clips or a transport switch fired (its
    // press or release); the main window acts on it. Message thread (from applyControllers).
    std::function<void (const remotemap::Fire&)> onRemoteFire;
    // Round 190yw (J-saveSafety:2153cf): FL's backup before a risky edit or a deletion (prefs::editBackup); the main
    // window writes it. Message thread, called before the edit.
    std::function<void (bool riskyEdit)> onBeforeRiskyEdit;
    void backupBeforeEdit (bool riskyEdit) const
    {
        if (onBeforeRiskyEdit != nullptr)
            onBeforeRiskyEdit (riskyEdit);
    }
    // Round 190hp (slice B9): the Mapping Browser's "In every project (LYNX)" — a MIDI mapping moves from the project
    // (one undo step) into the settings, or back (core/RemoteMap.h). The app's engine saves the settings. False = nothing
    // moved. The global rows' Delete and Min / Max edit the settings (not undoable, as FL's global links).
    bool moveMappingScope (const remotemap::Row& row, bool toEveryProject);
    bool editGlobalMappingRow (const remotemap::Row& row, const std::function<bool (prefs::MidiPrefs&)>& edit);
    // "Omni" links follow the mixer's selected track: the mixer reports it here (-1 = unknown).
    std::function<int()> selectedMixerTrackForLinks;
    std::optional<MidiLink> globalLinkOf (const AutomationTarget& target) const;
    std::vector<MidiLink> getGlobalLinks() const;

    // FL's "Last tweaked" (REA round 143: FLEngine keeps the last two moved parameters, Tools › Last tweaked /
    // Next to last tweaked, Add › Automation for last tweaked parameter). Every control that can be automated reports
    // its moves here (UI thread); `held` = the touch lasts until tweakReleased (a plugin's own editor's gesture),
    // otherwise while the control keeps moving. While recording with the "Automation" filter, touched parameters are
    // written as automation.
    void noteTweaked (const AutomationTarget& target, bool held = false);
    // A control on screen was tweaked by the mouse / wheel (knob, fader, slider, switch: ui::onTweak and the editors'
    // drag starts). With FL's General › Undo history › "Undo knob tweaks" off (core/FlSettings.h undoKnobTweaks, round
    // 190mv, DF-134) the tweak's press (or wheel step) makes no undo step: a step its edit already saved is taken back,
    // later edits of the press save none. The project still counts as changed. Online Sessions keep every step.
    void controlTweakedForUndo();
    // Round 190tv (issue #364; FL 2026 live check 12-02): FL merges the wheel notches of one control that come less than
    // 400 ms apart into one undo step (each notch restarts the wait: a spin is one step; a pause makes the next notch a
    // new step). A wheel handler names its control (any stable key, e.g. a hash of the control's name) right before its
    // edit; the Pattern layout's controls do (ui::onWheelStep, the tempo display). A notch that changes nothing saves
    // no step anyway (the caller makes no edit).
    void wheelStepForUndo (std::uint64_t control) noexcept;
    static constexpr double wheelMergeMs = 400.0;
    // FL's Current (C) mixer track (round 190mv, DF-82; core/MixerOps.h currentTrack): the mixer's selected track, whose
    // output the Current track's effects process in line during live playback (−1 = none). The Mixer sets it.
    // A Current track whose effects add latency moves that latency into the newly selected track's delay compensation
    // (round 190my: the rack is published again).
    void setCurrentTrackSource (int track);
    int getCurrentTrackSource() const noexcept { return currentSource; }
    void tweakReleased (const AutomationTarget& target);
    // Round 190oa (DL-58, Live 12 manual 25.4 "Re-Enable Automation"): Live's override state in the Clip-launch layout.
    // A control moved by hand leaves its automation (the engine's released targets, FL's rule) — in Live until the
    // Control Bar's Re-Enable Automation is pressed, not at the next Play. `liveOverride` = the Clip-launch layout's way.
    void setLiveAutomationOverride (bool liveOverride) noexcept;
    bool automationOverridden() const; // a control with automation is overridden (Live lights Re-Enable Automation)
    void reEnableAutomation();         // every overridden control follows its automation again
    // 0 = the last tweaked parameter, 1 = the one before it.
    std::optional<AutomationTarget> getLastTweaked (int which = 0) const;
    // The target's current value 0..1 (a hosted plugin's parameter and MIDI controls included); < 0 when it is gone.
    float currentTargetValue (const AutomationTarget& target) const;
    // Parameter `param` of a hosted plugin (a channel's instrument or a slot's effect) as an automation target.
    std::optional<AutomationTarget> targetOfPlugin (const juce::AudioPluginInstance& plugin, int param) const;
    // Round 191c (H-pluginState, 190zz decision D1): what the user changes in a hosted plugin's own editor is one undo step
    // per gesture. pluginEditBegin / pluginEditEnd bracket a gesture of `plugin` (a channel's or a mixer slot's; not one
    // inside a Patcher); gestures of several parameters that overlap join one step. `real`: the plugin's own begin / end of
    // a gesture (its state is captured at the begin and the step taken at the end); else a move its window saw without
    // one (the step starts from the state the song holds and joins the moves that follow within pluginEditQuietMs). The
    // song keeps the state from before in the step and the new one now; the running instance is not made again. Undo /
    // redo (and a jump in the history) set the state back on the running instance. Nothing in a live session (its history
    // is per user). UI thread.
    void pluginEditBegin (const juce::AudioPluginInstance& plugin, bool real);
    void pluginEditEnd (const juce::AudioPluginInstance& plugin, bool real);
    // the steps of the gestures that have ended, without the quiet gap (before undo / redo; tests). UI thread.
    void flushPluginEdits();
    static constexpr int pluginEditQuietMs = 400;
    // Number of points recorded as automation since recording started (tests, hint bar).
    int getRecordedAutomationPoints() const noexcept { return recordedAutomationPoints; }
    // Names a new recorded automation (the UI sets it to its readable target names).
    std::function<std::string (const AutomationTarget&)> nameAutomation;

    // MIDI inputs: every device is enabled and plays the selected channels unless the MIDI settings say otherwise
    // (Settings › MIDI: device off, one MIDI channel only, a fixed Channel Rack channel; velocity curve; pickup).
    juce::StringArray getActiveMidiInputs() const;
    // Issue #474 (round 190xm, Linux): the raw MIDI ports listed beside the system's devices (engine/RawMidiInput.h: the
    // /dev/snd/midiC*D* ports when ALSA's sequencer is missing, or always with MidiPrefs::rawAlways, and the ones added
    // by hand), why one did not open (none = fine), and every input device name the MIDI settings list (the system's,
    // then the raw ports)
    std::vector<rawmidi::Port> getRawMidiPorts() const;
    rawmidi::Error getRawMidiError (const std::string& name) const;
    juce::StringArray getMidiInputNames() const;
    // (the round 190xm check: stand-in system raw ports with their card names, and whether the sequencer exists; empty
    // functions = the system's again)
    static void standInRawMidi (std::function<std::vector<std::pair<rawmidi::Address, std::string>>()> ports, std::function<bool()> sequencer);
    // Counts the messages received from the enabled MIDI inputs (the toolbar's MIDI activity light).
    std::uint32_t getMidiActivity() const noexcept { return midiActivity.load (std::memory_order_relaxed); }
    // round 190ld (Simple › Finish, details DS-44): a gain on what the device plays only (never in a render or an
    // export), so the "Hear without" A/B is heard at the mastered song's loudness; 1 = off. Faded over one block.
    // FL's tempo tapper "now" / "Mute" (round 190my, DF-17; REA 190my R3: FUN_00f12170 → the master volume stage in
    // FUN_00d0d4c0): the output drops to 1 % at once and comes back over `ticks` of playback (the song's time, counted
    // only while it plays) along FL's curve 0.01 + 0.99 · cos¹⁸(π/2 · left / ticks) — near silent most of the way, back
    // in the last part. Stopping ends it. 0 lifts it.
    void muteOutputForTicks (double ticks) noexcept
    {
        muteTicksTotal.store (std::max (0.0, ticks), std::memory_order_relaxed);
        muteTicksLeft.store (std::max (0.0, ticks), std::memory_order_relaxed);
    }
    bool outputMutedForTicks() const noexcept { return muteTicksLeft.load (std::memory_order_relaxed) > 0.0; }
    static float tapperMuteGain (double left, double total) noexcept; // (round 190my: FL's curve, 1 when done)
    // Round 190oa (DF-10; REA 190oa R4, FL's FUN_011c9ab0): what can start a "Wait for input" — a moved parameter
    // (automation), a played note, a tap of the tempo tapper, a launched clip. With "Respect recording filter" on while
    // recording, only the kinds the recording filter records (Audio in the filter: any kind; the tapper: always).
    enum class WaitInput : std::uint8_t { automation = 1, notes = 2, clips = 8, tapper = 16 };
    void inputArrived (WaitInput kind) noexcept { startOnInput (kind); }
    void setListenGain (float gain) noexcept { listenGain.store (gain, std::memory_order_relaxed); }
    // round 190oa (DF-21): the toolbar's main volume (FL's monitor volume): the song's mainVolume (a fader position) on
    // the device output only. Not an undo step, not automatable, never in an export; the project remembers it.
    void setMainVolume (float position);
    float mainVolumeGainNow() const noexcept { return mainVolumeGain.load (std::memory_order_relaxed); }
    float getListenGain() const noexcept { return listenGain.load (std::memory_order_relaxed); }
    // round 190ld (FL's Sync indicator colours): messages a project link / mapping and a global link / mapping took
    // (message thread, counted in applyControllers)
    std::uint32_t getMidiProjectLinked() const noexcept { return midiProjectLinked; }
    std::uint32_t getMidiGlobalLinked() const noexcept { return midiGlobalLinked; }
    std::uint32_t getMidiPlayed() const noexcept { return midiPlayed.load (std::memory_order_relaxed); }
    // Closes and opens again every enabled MIDI input (the MIDI light's click; Settings › MIDI › Refresh).
    void reconnectMidiInputs();
    // Round 190gh (B8): MIDI device hot-plug. The device lists are compared on the system's notification and every 2 s
    // (FL: "MIDI devices have changed... refreshing..."): enabled inputs that appear are opened by name, an input that
    // was unplugged while open is closed at once, the sync outputs and the controllers' feedback ports are opened
    // again by name, the version below counts up (Settings › MIDI rebuilds its lists) and onMidiDevicesChanged gets
    // the names plugged in and out (the hint bar). UI thread.
    int getMidiDeviceListVersion() const noexcept { return midiDeviceListVersion; }
    std::function<void (const juce::StringArray& added, const juce::StringArray& removed)> onMidiDevicesChanged;
    // Round 190rp (0.1.32 Q4, owner decision O-4 (a)): the audio device in use went away (unplugged, its driver or
    // PipeWire node removed). A recording stops (the take is kept, as the record button would) and so does playback
    // with it; onAudioDeviceLost gets the device's name and whether a recording was stopped (the notice). When the
    // device is listed again and nothing else was chosen meanwhile it is opened again with its settings, and
    // onAudioDeviceBack gets its name. Checked twice a second from the engine's timer. UI thread.
    // (round 192e, issue #493: `playingOn` names the device JUCE opened in its place, "" for none: the notice says LYNX
    // plays there while the chosen one is away)
    std::function<void (const juce::String& device, bool recordingStopped, const juce::String& playingOn)> onAudioDeviceLost;
    std::function<void (const juce::String& device)> onAudioDeviceBack;
    // Round 192e (issue #493): the audio device stopped and started again and again (8 starts within 10 s, or 3 stops by
    // itself within a minute): LYNX closed it and opens nothing more by itself (Settings › Audio). The device's name.
    std::function<void (const juce::String& device)> onAudioDeviceRestless;
    // Round 190xr (audit F-pipewire, row 633): the PipeWire device opened but asked for no audio in 1.5 s (no session
    // manager linked its streams: nothing plays and nothing records). Once per opening, with the device's name. UI thread.
    std::function<void (const juce::String& device)> onAudioDeviceNoCallbacks;
    // Round 190rp (crash group G1, engine/DeviceGuard.h): the saved device's driver did not answer within the time limit
    // at start ("<type>: <name>"); the default device is open instead. retryHungAudioDevice: one more bounded attempt
    // with the saved setup ("" = it opened; else why not, and the default device is open again). Message thread.
    std::function<void (const juce::String& device)> onAudioDeviceHung;
    // Round 190yd (ledger B12): an ARA plugin's analysis progress (AraHost::onAnalysisProgress; an empty list when done)
    std::function<void (const std::vector<AraHost::Progress>&)> onAraProgress;
    // Round 190yd (B12, shared undo): an ARA plugin's document into the song (AraHost::onDocumentChanged): `undoable` =
    // one undo step (the user edited in the plugin's window; the project is modified), else only what the song keeps
    void takeAraArchive (const AraDocumentArchive& archive, bool undoable);
    juce::String retryHungAudioDevice();
    // --selftest "device_lost" (engine/DeviceChangeTest.cpp): the stand-in device in use unplugged while recording,
    // while playing, and while stopped, then plugged in again; and a device chosen while the lost one is away.
    // "OK (...)" or "ERROR ..."
    static juce::String deviceLostSelfTest();
    // --selftest "stab190rp" / --recoverytest (round 190rp, FIX-LIST item 8 = TN2-1, engine/SampleZeroTest.cpp): a burst at
    // tick 0 through every effect kind with latency, a linear-phase EQ, a send and side-by-side inserts starts at sample
    // 0 of the export, and the delay compensation's total after play from stop and after a relocate. "OK (...)" / "ERROR ..."
    static juce::String sampleZeroSelfTest (const std::function<void (const juce::String&)>& log = {});
    // --selftest "midi_hotplug" / --midihotplugtest: stand-in device lists in place of the system's (empty = the
    // system's), then "OK (...)" or "ERROR ..." (engine/MidiHotplugTest.cpp)
    static std::function<juce::Array<juce::MidiDeviceInfo> (bool inputs)>& midiDeviceListOverride();
    static juce::String midiHotplugSelfTest();
    // Round 190jl (engine/MidiOutPortTest.cpp): MIDI Out channels to the hardware outputs on their port, end to end
    static juce::String midiOutPortSelfTest();
    // Round 190ks (GitHub #198): a take records what a hosted plugin plays from its window (src/engine/PadRecordTest.cpp,
    // `LYNX --padrectest "<LYNX Test Pads.vst3>" report.txt`)
    static juce::String padRecordSelfTest (const juce::String& pluginPath);
    // Round 190ks: what 8 identical SoundFont / Sampler channels cost in memory (src/engine/ShareMemoryTest.cpp,
    // `LYNX --sharetest <folder> sf2-same|sf2-copies|wav-same|wav-copies report.txt`)
    static juce::String shareMemorySelfTest (const juce::File& folder, const juce::String& which);
    const prefs::MidiPrefs& getMidiPrefs() const noexcept { return midiPrefs; }
    // Applies them (and saves them in %APPDATA%\LYNX\midi-settings.txt when `save`).
    void setMidiPrefs (const prefs::MidiPrefs& prefs, bool save = true);
    // master sync out / external clock in / all notes off (round 165f)
    MidiSyncIo& getMidiSync() noexcept { return midiSync; }
    // Ableton Link (round 190gl, engine/AbletonLink.h): the session, and its switches (saved with the MIDI settings)
    AbletonLink& getLink() noexcept { return abletonLink; }
    const AbletonLink& getLink() const noexcept { return abletonLink; }
    void setLinkEnabled (bool on);
    void setLinkStartStopSync (bool on);
    // The tempo the toolbar shows: the Link session's while Link is on, else the project's.
    double shownTempo() const noexcept;
    // Round 191p: what the tempo display shows: the tempo playing now while a tempo clip or tempo event moves it. FL's
    // automation sets the project's tempo itself, as its knob does (REA_rodada178a.md, FUN_01046a70), so its display follows
    // and keeps the last tempo when playback stops; LYNX keeps the project's own tempo, which is what an edit starts from
    // (shownTempo): the kept one goes with an edit of it, the next Play or another project. UI thread.
    double displayedTempo() noexcept;
    // FL's Channel rack "Restretch all" (round 190mp, DE-38; FLEngine FUN_00fe7510): every channel that plays a copy stretched
    // ahead of time (pitch kept, a length in beats) is stretched again from its file now. Returns how many channels.
    int restretchAll();
    // Round 190tg: a sample whose decoded copy on disk failed the check after the open is swapped in anew (it is decoded
    // again already) in every channel that plays it: returns how many; `araKept` is set when one of them is an ARA channel,
    // whose plugin keeps the audio it read itself. Message thread. Round 190tm: also Channel settings › Reload (FL's: the
    // file read from disk again, the channels' settings kept).
    int reloadSampleEverywhere (const juce::String& path, bool& araKept);
    // Round 190xe: the samples read after the open (lazySamplesOf): how many are still being read (0: none left). Any thread.
    int lazySamplesLeft() const;
    // the sample paths an opened project reads after its open: the audio-clip channels' files that only the clip grid
    // plays (no Playlist clip, no other channel), when there are at least `lazySampleMinimum` of them (Live's Sample
    // Reference.als: 2,677). Their channels start silent and get their sample as it is read (from the disk cache, mapped)
    static constexpr std::size_t lazySampleMinimum = 256;
    static std::vector<std::string> lazySamplesOf (const Song& song);
    // FL's tempo menu "Half speed" (round 190mp, DF-16; capture 190mp A4): playback at half the tempo, the tempo shown and
    // saved unchanged; a temporary state (not saved, exports play at the normal speed)
    void setHalfSpeed (bool on) noexcept { transport.playSpeed.store (on ? 0.5 : 1.0, std::memory_order_relaxed); }
    bool isHalfSpeed() const noexcept { return transport.playSpeed.load (std::memory_order_relaxed) != 1.0; }
    // MIDI controller profiles (round 190aw, core/ControllerSession.h): the devices that run one, and LYNX as they see
    // it (the main window's bridge; null when it closes).
    ControllerIo& getControllers() noexcept { return controllerIo; }
    const ControllerIo& getControllers() const noexcept { return controllerIo; }
    void setControllerSurface (controller::Surface* surface);
    // The user's controller profiles (*.lynxctl).
    static juce::File controllerProfilesFolder();
    // Reads the profiles again (Settings › MIDI "Refresh device list") and moves the devices to them.
    void reloadControllerProfiles();
    // Values for parameters as a MIDI link sets them: one edit outside the undo history; plugin parameters go to the
    // plugin.
    void applyTargetValues (const std::vector<std::pair<AutomationTarget, float>>& changes);

    // How many undo steps are kept (Settings › General).
    void setUndoLevels (int levels);
    int getUndoLevels() const noexcept { return (int) maxUndoSteps; }
    // round 190rn: the history's memory cap (1 GB; core/SongBytes.h's estimate of each step), another one for checks
    void setUndoBytesForTest (std::size_t bytes) { maxUndoBytes = bytes; trimUndoHistory(); }
    std::size_t getUndoBytes() const noexcept;
    std::size_t getUndoStepCount() const noexcept { return undoStack.size() + redoStack.size(); } // (round 190zo-C: the RAM view)

    // Document (UI thread)
    const Song& getSong() const noexcept { return song; }
    // The values automation gives the controls at the playhead while the song plays (issue #12: knobs and faders move
    // with their automation, as in FL). Refreshed at most once per UI frame, on the UI thread only; the audio thread
    // does no extra work for it. An editor shows `shown (target, its Song value)` and repaints when the generation
    // changes.
    const AutomationDisplay& getAutomationDisplay();
    // the time the last refresh took (ms), for --perf style measurements
    double getAutomationDisplayMs() const noexcept { return automationDisplayCostMs; }
    void setSong (Song newSong); // new/opened project: clears the history
    // Round 190la (QA-10): setSong decodes the song's samples in parallel first (round perfgate190id). An export's own
    // engine skips that: the engine it copies the song from holds them decoded already, and what the parallel pass found
    // missing there (the full originals of stretched clips, which the racks never keep) was decoded again only to be
    // dropped after the rack build: +60-120 MB of peak memory on Windows (Future House, Stroll Up).
    void setParallelSampleDecode (bool on) noexcept { parallelSampleDecode = on; }
    // Round 190zo-D (owner decision 2 of 190zo-C: an asynchronous .lynx open). The app reads a project's samples on a
    // background thread before the project reaches the engine (ui/ProjectLoading: openLynxWithProgress), so the window
    // keeps answering while a cold or busy disk reads them; setSong then finds them decoded. What the reading shares:
    struct SamplePreload
    {
        std::atomic<int> done { 0 }, total { 0 }; // files read so far / to read
        std::atomic<bool> cancel { false };       // asked to stop: no further file is started
        std::mutex lock;
        std::vector<std::shared_ptr<const SampleData>> held; // the decoded samples, kept until the song is published
        std::string last;                                     // the file read last (under `lock`)
    };
    // The files of `song` setSong would decode (the paths its rack asks for), already loaded ones left out. Any thread.
    static std::vector<std::string> samplesToPreload (SampleLibrary& library, const Song& song);
    // Reads them as setSong's parallel decode does (the same threads), counting into `p`. Blocks; any thread except the
    // audio thread. Cancel: between files. Call noteClipOnlySamplesOf (song) first (message thread), as setSong does
    // before it reads: the RAM budget then makes the same choice for each file.
    static void preloadSongSamples (SampleLibrary& library, const Song& song, SamplePreload& p);
    static void noteClipOnlySamplesOf (const Song& song);
    // a test hook (the --selftest check): each preloaded file waits this long first, as a slow disk would
    static std::atomic<int> preloadDelayMsForTest;
    // the same for prepareFlpImport's sample reads (round 191d, B19: the cancel check of --selftest round191dB)
    static std::atomic<int> prepareDelayMsForTest;
    // The RAM budget's clip-only samples back to this engine's song (an open that was cancelled noted another one's)
    void restoreClipOnlySamples();
    // While a project opens behind the panel: Play (startPlayback, from any source) is remembered instead of playing the
    // project being replaced, and the open starts it once the new one is in (takePlayAfterOpen). Message thread.
    void setOpeningProject (bool opening) noexcept;
    bool isOpeningProject() const noexcept { return openingProject.load(); }
    bool takePlayAfterOpen() noexcept { return playAfterOpen.exchange (false); }
    // "Open without third-party plugins" (round 190ap, core/PluginHold.h): the project opens with every hosted plugin
    // switched off (none is created; each slot keeps its saved settings untouched, also through a save). The next
    // project this engine opens the plain way (setSong, an import) ends the mode.
    void setSongWithPluginsOff (Song newSong);
    bool pluginsOff() const;                              // the mode is on and this engine's project is the one it is for
    std::vector<pluginhold::Use> hostedPluginUses() const; // the song's hosted plugins, each marked off or on
    // Switches the plugin `id` back on ("" = all of them, which ends the mode): its slots are created from the settings
    // in the project. Returns how many slots were built again.
    int switchPluginOn (const std::string& id);
    bool channelPluginOff (int channel) const noexcept { return std::find (channelsOff.begin(), channelsOff.end(), channel) != channelsOff.end(); }
    bool insertPluginOff (int track) const noexcept { return std::find (insertsOff.begin(), insertsOff.end(), track) != insertsOff.end(); }
    // Round 190op (P4, LYNX extra): Deactivate. A deactivated channel / insert (by hand, or one that plays only into a
    // deactivated insert: core/TrackStates.h deactivate::effective) is not loaded and carries silence, as of the last
    // publish. setDeactivated switches the given channels and inserts off or on again, one undo step; switching off first
    // keeps what their running plugins hold (capturePluginStates), so Reactivate loads the same state.
    bool channelDeactivated (int channel) const noexcept
    {
        return channel >= 0 && channel < (int) deactivatedChannels.size() && deactivatedChannels[(std::size_t) channel] != 0;
    }
    bool insertDeactivated (int track) const noexcept
    {
        return track >= 0 && track < (int) deactivatedInserts.size() && deactivatedInserts[(std::size_t) track] != 0;
    }
    void setDeactivated (const std::vector<int>& channels, const std::vector<int>& inserts, bool off);

    // Edits the song and publishes it to audio. `undoable` edits go into the history;
    // all edits made while the same mouse click is held down
    // (dragging a note, turning a knob) become a single step.
    void editSong (const std::function<void (Song&)>& edit, bool undoable = true);
    // Round 192a: an undoable edit that adds a plugin, for a caller that can do with nothing having happened. While the new
    // plugin waits for its turn in its group's process the user may cancel (PluginCreationWatch::line): the song, the rack and
    // the undo history are then as before the edit, and this says false.
    [[nodiscard]] bool editSongOrCancel (const std::function<void (Song&)>& edit);
    // Round 190td (QUEUE 0.1.33 item 72): the same, naming the undo step's action (core/UndoNames.h: FL's names in the
    // Pattern layout, Live's in Clip-launch). Without a name the step is named from what changed (core/History.h).
    // Round 192a (issue #556): an undoable edit that may bring a plugin in, for a caller that needs nothing of it at once: one that
    // gets a process of its own loads there while LYNX's window goes on (takeLoadedPlugins), as in the edit above, which can be
    // cancelled too. editSong waits for it; the interface brings none in with that (tests/HostEnd192aTests.inc)
    void editSongBesideLoads (const std::function<void (Song&)>& edit);
    void editSongBesideLoads (undonames::Action action, const std::function<void (Song&)>& edit)
    {
        nameNextStep (action);
        editSongBesideLoads (edit);
    }
    void editSong (undonames::Action action, const std::function<void (Song&)>& edit, bool undoable = true)
    {
        nameNextStep (action);
        editSong (edit, undoable);
    }
    // Names the undo step of the next undoable edit (or the open gesture's step, while it has no name yet). A gesture
    // keeps the first name it gets. Cleared by the next edit, undoable or not.
    void nameNextStep (undonames::Action action) noexcept { pendingAction = action; }
    // `const AudioEngine::NamedEdit n (engine, undonames::Action::noteTranspose);` around code that edits through helpers
    struct NamedEdit
    {
        NamedEdit (AudioEngine& e, undonames::Action a) noexcept : engine (e), previous (e.scopedAction) { engine.scopedAction = a; }
        ~NamedEdit() { engine.scopedAction = previous; }
        NamedEdit (const NamedEdit&) = delete;
        NamedEdit& operator= (const NamedEdit&) = delete;
        AudioEngine& engine;
        undonames::Action previous;
    };
    // One undo step per mouse gesture (queue item 73, round 190jv): an editor opens a gesture at its mouseDown and closes
    // it when its mouseUp returns (UndoGesture below); every undoable edit in between (each move of a drag, the
    // autoscroll's, the drop at mouseUp) shares the gesture's first undo step. Without an open gesture the engine falls
    // back to the press of the main mouse, which only real mouse presses set: events from another input source (touch,
    // pen, a driven test route) gave one step per move there. A gesture whose mouseUp never came (its component went
    // away) ends by itself at the next edit made with no mouse button down.
    void beginUndoGesture() noexcept;
    void endUndoGesture() noexcept;
    bool isUndoGestureOpen() const noexcept { return gestureOpen; }
    // mouseDown: `const AudioEngine::UndoGesture g (engine, AudioEngine::UndoGesture::begin);`, first line of mouseUp:
    // `const AudioEngine::UndoGesture g (engine, AudioEngine::UndoGesture::end);` (closes when mouseUp returns)
    struct UndoGesture
    {
        enum Kind { begin, end };
        UndoGesture (AudioEngine& e, Kind k) noexcept : engine (e), kind (k)
        {
            if (kind == begin)
                engine.beginUndoGesture();
            else
                engine.gestureEnding = true; // (mouseUp's own edits: the button is already up, still the gesture's)
        }
        ~UndoGesture()
        {
            if (kind == end)
                engine.endUndoGesture();
        }
        UndoGesture (const UndoGesture&) = delete;
        UndoGesture& operator= (const UndoGesture&) = delete;
        AudioEngine& engine;
        Kind kind;
    };
    // FL's General › "Detach all new plugins" (issue #116; a UI setting, off by default as in FL): the plugins an edit
    // adds start Detached (detachNewPlugins in core/Song.h)
    void setDetachNewPlugins (bool on) noexcept { detachNewPluginsOn = on; }
    bool detachesNewPlugins() const noexcept { return detachNewPluginsOn; }

    // For an edit that moves or removes channels, mixer tracks or effect slots (issue #32, PR #37): the live plugin
    // settings are copied into the Song first, so the undo step has them; the moved plugins keep their instances (the
    // rack matches them by instance tag, round 168s). A plugin it brings in (a copied slot, an imported track) loads as in
    // editSongBesideLoads.
    void editSongStructural (const std::function<void (Song&)>& edit);
    // An edit that gives the patterns other indices (sort, move): one undo step like editSong, but without
    // followPatternLengths, which compares by index and would resize clips that were sized by hand (round 177d).
    void editSongPatternOrder (const std::function<void (Song&)>& edit);
    // An edit that changes only levels (mixer volume / pan / separation, channel volume / pan), e.g. a fader drag: one
    // undo step per press like editSong, but the playing snapshot takes the values at once without a rebuild (round
    // 171c); the full publish follows when the mouse is released. Anything else falls back to editSong.
    void editLevels (const std::function<void (Song&)>& edit, bool undoable = true);
    // the publish editLevels deferred, now (tests; the timer does it after a drag)
    void flushLevels();
    std::uint64_t getLevelEditCount() const noexcept { return levelEdits; }
    // editLevels notifies this one only (the engine's own change message follows with the full publish after the drag):
    // the ~45 views listening to the engine would otherwise all repaint at every mouse move. The views that show
    // levels (Mixer strips, Channel Rack) listen to it too.
    juce::ChangeBroadcaster& getLevelsBroadcaster() noexcept { return levelsChanged; }
    // + 1 at every full publish (not at a level-only edit): listeners can tell a drag's level change from the rest
    std::uint64_t getPublishCount() const noexcept { return publishCount; }
    // + 1 at every setSong (a project opened, imported or made new; round 190oo, CS O-3: views that set something up once
    // per opened project, e.g. the Clip-launch arrangement's folded automation lanes)
    std::uint64_t getOpenCount() const noexcept { return openCount; }

    // Changes since the last save/open (for the "*" in the title and the "save changes?" prompt).
    bool isModified() const noexcept { return modified; }
    void markSaved() noexcept { modified = false; sendChangeMessage(); }
    void markModified() noexcept { modified = true; sendChangeMessage(); } // e.g. a backup was opened in place of the project

    bool canUndo() const noexcept { return sessionHistory ? ! sessionUndo.empty() : ! undoStack.empty(); }
    bool canRedo() const noexcept { return sessionHistory ? ! sessionRedo.empty() : ! redoStack.empty(); }
    void undo();
    void redo();
    // round 190rw (Q1): an editor's mouse gesture is held down (a clip, a note, a step being dragged). Undo, redo and the
    // history jumps wait for its release: they replaced the song under the drag, whose indices then wrote past the end
    // of the playlist ("double free or corruption", a crash in 0.1.31.2 too)
    bool isEditGestureHeld() const noexcept
    {
        return gestureOpen && gestureRealMouse && juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
    }

    // Online Sessions P2 (round 169b): a live session's copy of the song changed by someone else's edit — like setSong,
    // but the history stays, the project stays modified and nothing becomes an undo step.
    void applyRemote (Song remote);
    // Undo per user (ONLINE_SESSIONS.md §1.4): while on, undo / redo bring back only this person's own entities (each one
    // still as his step left it), never other people's edits made since. `onSkipped` names what had to stay.
    void setSessionHistory (bool on);
    bool hasSessionHistory() const noexcept { return sessionHistory; }
    std::function<void (const juce::StringArray& skipped)> onSessionUndoSkipped;
    std::uint64_t getSongStamp() const noexcept { return songStamp; }
    // Round 190rs (G-31): the song stamp an undo, a redo or a history jump published last (0: none yet). An editor that
    // sees it newer than its last look re-finds its selection by content (core/SelectionKeep.h).
    std::uint64_t getHistoryStepStamp() const noexcept { return historyStepStamp; }

    // Undo history as a list of states, oldest first: the undo steps, the current state, then the redo
    // steps. Each entry is named after what changed from the previous one (core/History.h).
    int getHistorySize() const noexcept
    {
        return sessionHistory ? (int) (sessionUndo.size() + 1 + sessionRedo.size()) : (int) (undoStack.size() + 1 + redoStack.size());
    }
    int getHistoryPosition() const noexcept { return sessionHistory ? (int) sessionUndo.size() : (int) undoStack.size(); }
    ChangeLabel getHistoryLabel (int index) const; // index 0 = the oldest state kept
    void jumpToHistory (int index);
    // Round 190wt: FL's History › "Reset history" (it asks first, ui/HistoryPanel.cpp): the undo and redo steps go, the
    // song stays as it is (the first row is FL's "Last reset" again)
    void resetHistory();

    // Channel selected in the Channel Rack (target of the Piano Roll and keyboard). UI thread.
    int getSelectedChannel() const noexcept { return selectedChannel; }
    void setSelectedChannel (int channel); // selects only this channel

    // Multi-selection in the Channel Rack (sorted). The selected channels all receive live MIDI input;
    // `primary` (one of them) is the Piano Roll / keyboard target above.
    const std::vector<int>& getSelectedChannels() const noexcept { return selectedChannels; }
    void setChannelSelection (std::vector<int> channels, int primary);

    // Imports a .flp, locating the FL installation to find the samples.
    // Returns false and fills `error` on failure. `relocations` (saved sample path → file to use) are the samples
    // the user located; with `asEdit` the result replaces the song as one undoable step instead of a new project.
    bool importFlpFile (const juce::File& file, juce::String& error, const std::map<std::string, std::string>& relocations = {},
                        bool asEdit = false);

    // Round 190pe (P11, File › Import › Tracks from another project): another project read into a Song of its own, by the
    // importer of its format (.lynx, .flp, .als, .flm, .band, .blx, DAWproject, modules), its plugins found or
    // substituted as an import does. The open song is not touched. `decoded` keeps the decoded samples until the edit
    // that brings the tracks in has built the rack. Message thread.
    struct OtherProject
    {
        Song song;
        FlpImportReport report;
        juce::StringArray missingPlugins;
        std::vector<std::shared_ptr<const SampleData>> decoded;
    };
    bool readOtherProject (const juce::File& file, OtherProject& out, juce::String& error);

    // The same import in steps, so a window can show progress while it runs (round 112): `prepareFlpImport` reads,
    // parses and imports the project and decodes its samples in parallel — no plugin is touched, so it may run on any
    // thread; `preloadPlugins` creates the project's hosted plugins one at a time (message thread; call it until it
    // returns false); `finishFlpImport` adopts the result as the song (message thread). Phase times go to core/LoadTrace.
    struct PreparedFlp
    {
        bool ok = false;
        juce::String error;
        Song song;
        FlpImportReport report;
        std::vector<std::shared_ptr<const SampleData>> decoded; // kept alive until the rack is built
        // round 190xe: samples read after the open (a project with hundreds of samples only its Session clips play)
        std::vector<std::string> lazySamples;
        std::vector<PluginRef> pluginQueue;                     // hosted plugins to create, in rack order
        std::size_t pluginsDone = 0;
        bool adopted = false;
        juce::StringArray missing, matched, withoutState, substituted;
        struct Use
        {
            std::string name, user;
            bool instrument = false;
        };
        std::vector<Use> uses;
    };
    // Settings › General: a Live set's Session clips go to the clip grid (false, the default) or the Playlist (round 181c)
    static inline std::atomic<bool> alsSessionOnPlaylist { false };
    // `cancel` (round 191d, B19; may be null): set from another thread when the open is cancelled; the reading stops at
    // its next step (between the read, the parse, the import's sample probes and the sample files, never inside one
    // file's decode) and returns with ok == false and error "cancelled"
    static void prepareFlpImport (const juce::File& file, const std::map<std::string, std::string>& relocations, SampleLibrary& library,
                                  PreparedFlp& out, const std::atomic<bool>* cancel = nullptr);
    // one hosted plugin of the queue (message thread); false when the queue is done
    bool preloadNextPlugin (PreparedFlp& prepared);
    // Before importing the open project again: leaves out of `prepared`'s plugin queue those the song already runs
    // with the same settings (the rack keeps them).
    void keepRunningPlugins (PreparedFlp& prepared);
    bool finishFlpImport (PreparedFlp&& prepared, bool asEdit);

    // --- real-time bounce (round 165c: Export › "Render through the hardware in real time") ---
    // The song plays through the audio device from `startTick` (song mode; past its end and through the loop region,
    // without starting over) while the Master's output is recorded: hardware inserts send to and return from their gear
    // as they do while playing. Message thread; returns an error (empty: started).
    // Round 192a2: with `wait` it starts only once no plugin loads any more (the file would miss it: none is taken in while the song
    // is recorded). Until then nothing is started, wait->loading is true, wait->plugin names one, and the caller asks again with the same `wait`.
    struct BounceWait
    {
        std::vector<std::shared_ptr<const PluginLoad>> loads; // (all it has waited for: one that failed is an error)
        juce::String plugin;
        bool loading = false; // (false, and no error: it plays)
        // the audio device it waits on, as the first call found it, and the rate the file is made for (the caller's): once another
        // device plays, or none, there is nothing left to wait for (issue #493)
        juce::String device;
        double rate = 0.0;
    };
    juce::String startRealtimeBounce (double startTick, BounceWait* wait = nullptr);
    // What the Master played since the last call, from the first sample the song played (one consumer thread).
    int pullRealtimeBounce (std::vector<float>& left, std::vector<float>& right) { return meters.bounceTap.pull (left, right); }
    bool isBouncing() const noexcept { return bouncing; }
    // While bouncing: the transport still plays (false: the user stopped it), the delay compensation's total at the
    // start, the device's dropouts and the frames the tap lost since the start.
    // (round 192a: a start waiting for the Ableton Link session's phase has not stopped. While that wait begins or ends,
    // both values can be off for a part of one block: a caller takes several answers in a row for a stop)
    bool bounceStillPlaying() const noexcept { return transport.playing.load() || transport.linkWaiting.load(); }
    // Round 192e (issue #493, asked by 192a / 192b): the audio device stopped since the bounce began (unplugged, its
    // endpoint gone, the audio service restarted): the file would miss what it did not play
    bool bounceDeviceStopped() const noexcept { return deviceStops.load (std::memory_order_relaxed) != bounceStartStops; }
    int bounceLatency() const noexcept { return bounceStartLatency; }
    int bounceDropouts() const;
    // Stops playback and puts the transport back as it was (message thread).
    void finishRealtimeBounce();
    // Round 192a: a plugin that ran when the bounce began and is down now (empty: none): the file misses it. Message thread
    juce::String bounceLostPlugin() const;
    // Renders without an audio device. Writes to `output` if not nullptr.
    // After `seconds`, continues for up to `tailSeconds` while there is still sound.
    // `progress(0..1)` returns false to cancel. Returns the peak (used by the self-test),
    // or -1 if cancelled.
    struct RenderOptions
    {
        double seconds = 10.0;
        double sampleRate = 44100.0;
        juce::AudioFormatWriter* output = nullptr;
        std::function<bool (double)> progress; // 0..1; false cancels
        double tailSeconds = 0.0;
        int trimSamples = 0;  // PDC: discards this much from the start and renders the same amount extra at the end
        int ditherBits = 0;   // > 0: TPDF dither (with noise shaping unless ditherShaping is false) for this bit depth
        bool ditherShaping = true;
        int ditherKind = -1;  // round 190zu-C: ≥ 0 = a DitherKind (core/Dither.h: rectangular, psycho…); −1 = by ditherShaping
        // FL's "HQ for all plugins": render qualities and HQ switches on (off: the playback quality)
        bool hqAllPlugins = true;
        // round 190zb_c: FL's Quality › Resampling, the sampler channels' interpolation (core/FlResampler.h index 1..9)
        int interpolation = 5;
        // receives every rendered block after the PDC trim (left, right, frames), like `output` does
        std::function<void (const float*, const float*, int)> capture;
        // trim the delay compensation's latency as the plugins report it after the warm-up (adds to trimSamples)
        bool trimPdc = false;
        // Export "Plugin warm-up" (round 155, core/PluginWarmup.h): with hosted plugins in the song, silent blocks are
        // processed and thrown away before the render until the plugins have settled
        bool pluginWarmUp = true;
        warmup::Settings warmUp;
        // false: samples above 0 dBFS are clamped to ±1 before the dither / the file (integer formats, Ogg)
        bool keepOvers = false;
        // FL never puts the metronome in an export (round 165z-a2, measured): off, the click is left out even with
        // the metronome on. (The selftest turns it on to measure the click.)
        bool includeMetronome = false;
        // Round 190gj (several files from one render: StemPass, engine/Exporter.h). With `shared`, nothing goes to
        // `output` / `capture` and the render's own end does not apply: after the warm-up shared->start (latency) is
        // called (the latency the plugins report then), each block's size comes from shared->nextBlock (done) (0 = the
        // end) and its output, as the graph made it (before the overs are clamped), goes to shared->block.
        struct Shared
        {
            virtual ~Shared() = default;
            virtual void start (int latency) = 0;
            virtual int nextBlock (std::int64_t done) = 0;
            virtual void block (const juce::AudioBuffer<float>& raw, std::int64_t done, int n) = 0;
        };
        Shared* shared = nullptr;
        // Round 190gh (B7): > 0 renders exactly this many samples after the PDC trim (music, then the tail, without
        // stopping at the tail's silence): the stems of one export all get the mix's length, as FL's split render
        std::int64_t exactSamples = 0;
        // Issue #289 (round 190sw, Export › Channels › "Hardware outputs"): set, the inserts' hardware output targets play
        // during the render, and each block (render sample `done`, `n` samples; the PDC trim is `trim` samples from the
        // start) comes here as the graph made it, before the overs are clamped: the Master's output and the device-channel
        // buses (HardwareOutput::written). Not with `shared`.
        std::function<void (const juce::AudioBuffer<float>& master, const HardwareOutput& buses, std::int64_t done, int n, std::int64_t trim)> hardware;
    };
    static constexpr int renderBlockSize = 512; // renderOffline's blocks
    // What renderOffline does after the graph with these options when the plugins report `latency` (round 190gj: the
    // single-pass stems make each file with the same setup).
    static RenderStream::Setup streamSetup (const RenderOptions& options, int latency);

    float renderOffline (const RenderOptions& options);
    // How many offline renders run now, in any engine (round 168s, issue #32). While one runs, the engine that plays
    // through the audio device stops and outputs silence without processing (FL stops playback while it renders): the
    // project's live plugins never run next to their export copies (plugins that share state between instances cut
    // notes in the file) and no CPU goes to them (the glitches heard until the progress bar ended).
    static std::atomic<int>& offlineRendersRunning() noexcept;
    // Round 190zn (issue #517 check, --exportfreeze190zn --oldsetup): the plugins set up for a render on the render's own
    // thread, as before 0.1.35 (the "before" leg of the freeze check). Tests only.
    static std::atomic<bool>& setUpOnRenderThreadForTest() noexcept
    {
        static std::atomic<bool> on { false };
        return on;
    }

    // timings of the last renderOffline (diagnostics): the audio graph and the file writing
    struct RenderStats
    {
        double graphMs = 0.0, writeMs = 0.0;
        warmup::Result warmUp; // the plugin warm-up before the render (blocks == 0: none ran)
        int trimmedSamples = 0; // the PDC trim used
        double araWaitMs = 0.0; // round 190kx: how long the render waited for ARA plugins to finish their analysis
        juce::String notReady;  // round 192a: the plugin in a separate process that did not get ready, or was lost on the way: no file
    };
    RenderStats getLastRenderStats() const { return lastRenderStats; }
    // Round 192a: the plugin an offline render waits for now (it is being set up in its own process), for the progress window
    // (any thread; empty: none, or for less than half a second so far)
    static juce::String renderWaitsFor(); // (once it has waited for half a second)
    static void setRenderWaitsFor (const juce::String& plugin); // (any thread)
    float renderOffline (double seconds, double sampleRate, juce::AudioFormatWriter* output = nullptr)
    {
        RenderOptions o;
        o.seconds = seconds;
        o.sampleRate = sampleRate;
        o.output = output;
        return renderOffline (o);
    }

    int getNumGraphConnections() const { return (int) graph.getConnections().size(); }

    // Time spent in each instrument and effect (the Plugin performance monitor); nullptr without the rack node.
    ProcessTimes* getProcessTimes() noexcept;

    // Latest output samples (mono), for the oscilloscope. UI thread.
    void copyScope (float* destination, int count) const noexcept;
    // round 190mv (DF-24, FL's output panel › Oscilloscope › Stereo): the same samples' side, (L - R) / 2, so a stereo
    // scope shows L = mid + side and R = mid - side
    void copyScopeSide (float* destination, int count) const noexcept;
    static constexpr int scopeSize = 2048;
    // round 190kn (FL's output panel, DF-23): the peak of the device output's left (0) / right (1) side since the last
    // read, for the toolbar's stereo bars. One reader (the toolbar's output display). UI thread.
    float takeOutputPeak (int channel) noexcept { return outputPeak[(std::size_t) (channel & 1)].exchange (0.0f, std::memory_order_relaxed); }

    // Real-time health of the audio callback (REA round 87): callbacks over their deadline, late device calls, load.
    const RtStats& getRtStats() const noexcept { return rtStats; }
    RtStats& getRtStats() noexcept { return rtStats; }
    const OverloadGuard& getOverloadGuard() const noexcept { return overloadGuard; } // (round 190ok)
    // round 190kb: the renderer's worker pool (its waiting statistics for --uiperf; null without workers)
    const WorkerPool* getWorkerPool() const noexcept { return workers.get(); }

    // What takes the most audio CPU: channels and insert effects, as a share of real time over the last ~2 s of
    // playback, heaviest first. UI thread.
    struct UnitLoad
    {
        juce::String name;
        double load = 0.0;      // CPU time / audio time (summed over the worker threads)
        double longestMs = 0.0; // the longest single call in the window
    };
    const std::vector<UnitLoad>& getHeaviestUnits() const noexcept { return heaviestUnits; }
    // Round 190ts: sleep while stopped (RackRenderer::setStoppedSleep; on by default in an engine with a device, unless
    // LYNX_STOPPED_SLEEP=0), and the CPU time a channel / an insert slot took so far (the renderer's unit profile, ns)
    void setStoppedSleep (bool on) noexcept;
    std::uint64_t channelUnitNanoseconds (int channel) const noexcept;
    std::uint64_t effectUnitNanoseconds (int track, int slot) const noexcept;

    // Round 190gg (B5): the dropouts (buffer underruns) since the start, when the last one was and why (core/Dropouts.h):
    // the processing (with the slowest channel / effect of that block) or the driver / system (late while the load was
    // low). Kept by the engine's timer. Message thread.
    struct DropoutInfo
    {
        std::uint64_t count = 0, processing = 0, system = 0;
        long long secondsAgo = -1;       // since the last one (−1: none yet)
        dropouts::Cause cause = dropouts::Cause::none;
        juce::String slowest;            // "Insert 2 / 1 Serum", a channel's name; empty = not known
        double slowestMs = 0.0, load = 0.0; // that call's length; the highest load around it (1 = the whole deadline)
        double bufferMs = 0.0;           // the device's buffer
    };
    DropoutInfo dropoutInfo() const;

    // How regularly the message thread runs the engine's 30 Hz timer (a saturated UI delays it). UI thread.
    struct UiPulse
    {
        int calls = 0;
        double maxGapMs = 0.0;
    };
    UiPulse takeUiPulse() noexcept { return std::exchange (uiPulse, {}); }

    // Writes `state` (a createStateXml() taken earlier; nullptr = none was saved) back as the saved device and stops
    // saving later changes: a test run (--rtstress --type ...) leaves the user's device as it found it.
    void restoreAudioDeviceState (const juce::XmlElement* state);
    // Device, buffer, deadline and the callback statistics in a few lines (CPU meter hint, glitch log, --rtstress).
    juce::String describeRealtime (bool withUnits = true) const;
    // render-ahead's counters (round 190gq, core/RenderAhead.h; nullptr before the graph exists)
    const renderahead::Stats* renderAheadStats() const noexcept;
    // tests: render-ahead whenever it can, whatever the project's load (the app starts it when the load needs it)
    void setRenderAheadAlways (bool always) noexcept;
    // UI: a hosted plugin's editor opened / closed (`key` = its host): its channel (`find`, the PluginRef in the song) or
    // insert (`track` >= 0) is rendered in real time while it is open (render-ahead, round 190gq)
    void setEditorOpen (const void* key, std::function<PluginRef* (Song&)> find, int track, bool open);

    // Settings › Audio "Driver settings…": shows the device's own panel (ASIO) and, when the driver says its settings
    // changed, reopens it with them. The device object is replaced (its driver re-read), so the old pointer is never
    // used after the close (0.1.17 / 0.1.18 called the deleted device: issues #12 and #13), and the buffer size the
    // panel chose is kept (the reopen asks for the driver's preferred size instead of the size LYNX had before, which
    // silently undid an ASIO4ALL / FL ASIO buffer change). Returns true when the device was reopened. Message thread.
    static bool showDriverPanel (juce::AudioDeviceManager& devices);
    // --selftest "driver_panel": showDriverPanel with a fake device whose panel changes its buffer (and one whose panel
    // changes nothing). "OK" or what went wrong.
    static juce::String driverPanelSelfTest();
    // --selftest "device_change" / --devicechangetest (issue #134, engine/DeviceChangeTest.cpp): a playing project while
    // the output device, its sample rate and its buffer size change, on stand-in devices with real callback threads.
    // "OK (...)" or "ERROR ...". `everyUnit`: every instrument and effect LYNX can make here (else a handful);
    // `pluginFiles`: hosted plugins to add; `log` receives a line per change.
    static juce::String deviceChangeSelfTest (int switches, bool everyUnit, const juce::StringArray& pluginFiles = {},
                                              const std::function<void (const juce::String&)>& log = {});
    // --selftest "export_parity" / --exportparitytest (round 190gh, B7; engine/ExportParityTest.cpp): the export against
    // playback through a stand-in audio device (null below −90 dBFS), stems of every mode starting together with one
    // length and adding up to the mix, group effects and multi-output inserts in "one per mixer insert", the delay
    // compensation's trim on and off. "OK (...)" or "ERROR ...". `log` receives a line per check.
    static juce::String exportParitySelfTest (const std::function<void (const juce::String&)>& log = {});
    // (its part 4, round 192a) the end and the start of a real-time export, a loop region switched on during a take and the end
    // of a Pattern mode take, each made to land inside one block of the device callback: what went wrong
    static juce::StringArray insideBlockChecks (Song song, const juce::File& folder, const std::function<void (const juce::String&)>& say);
    // Round 190ub (issue #371): armed inserts record the audio routed into them with no input device, each take equal to its
    // insert's export and placed to the sample (src/engine/InsertRecord190ubTest.cpp; --round190ubtest, --selftest "round190ub")
    static juce::String insertRecord190ubSelfTest (const std::function<void (const juce::String&)>& log = {});
    // Issue #468 (round 191m): the armed Voice / audio track's loop through the live engine on a stand-in device whose input
    // is its own output a round trip later, with the input loop guard off (reproduced) and on (src/engine/LoopGuard191mTest.cpp;
    // --round191mtest, --selftest "round191m")
    static juce::String loopGuard191mSelfTest (const std::function<void (const juce::String&)>& log = {});
    // Issue #538 (round 191n): MIDI recorded with the transport's Record in the Clip-launch and Simple layouts goes into a clip
    // of the armed (Simple: selected) track and plays through the instrument heard while recording; the Pattern layout keeps
    // FL's take into the current pattern (src/engine/MidiRec191nTest.cpp; --round191ntest, --selftest "round191n")
    // (`pluginPath`: an instrument plugin file dropped instead of LYNX's synth, e.g. the report's Surge XT CLAP)
    static juce::String midiRec191nSelfTest (const std::function<void (const juce::String&)>& log = {}, const juce::String& pluginPath = {});
    static inline std::vector<std::pair<juce::String, Song>>* midiRec191nSongs = nullptr; // (--round191nshot: each run's song after the take)
    // Round 190ud (issue #375): the channel's PITCH reaches what already sounds — Sampler notes, audio clips, keep-length
    // notes on their shifter — offline (an automation step) and live (the knobs, on a stand-in device)
    // (src/engine/SamplerPitch190udTest.cpp; --round190udtest, --selftest "round190ud")
    static juce::String samplerPitch190udSelfTest (const std::function<void (const juce::String&)>& log = {});
    // Round 190un (issue #381): a tempo change never blocks the message thread on a long warped clip's stretch — 20 tempo
    // changes in a second, stopped and playing, at 44.1 / 48 kHz, other stretch modes, a Clip-launch clip; the final render
    // matches a fresh one (src/engine/TempoStretch190unTest.cpp; --round190untest, --selftest "round190un"). `seconds`:
    // the long file's length (233 = the reporter's 3:53 song).
    static juce::String tempoStretch190unSelfTest (const std::function<void (const juce::String&)>& log = {}, double seconds = 233.0);
    // Whether every deferred stretch render is done and built into the rack (round 190un; tests)
    bool stretchesSettled() const;
    // How many deferred stretch renders were asked for, started, cancelled, kept (round 190un; tests)
    stretchdefer::Queue::Counts stretchRenderCounts() const;
    // Round 190jb: exports with the live engine's plugin instances (engine/Exporter.h LiveExportHold), on a stand-in device:
    // LYNX's own units render the same with and without the hold; a hosted plugin whose sound depends on its instance
    // (`plugins`: VST3 / CLAP files, e.g. the LYNX Test Synth with LYNX_TEST_SYNTH_SEED=1, Surge XT) exports what
    // playback played; playback after the export plays as before it; the plugins get their state and rate back.
    static juce::String exportLiveSelfTest (const std::function<void (const juce::String&)>& log = {}, const juce::StringArray& plugins = {});
    // round 190yb (Discord: "the VST's key changes on export"): the plugin file's instrument plays a note, is prepared at
    // another rate (as the export's hold does, 48 → 44.1 kHz and 44.1 → 48 kHz) and plays it again, in this process and
    // in a separate one: the pitch in Hz must stay. "OK …" or "ERROR …"
    static juce::String rateChangeSelfTest (const juce::String& pluginFile, const std::function<void (const juce::String&)>& log = {});
    // Self-tests (round 190hn, engine/ShortExportTest.cpp): an engine made without a device plays through a stand-in one
    // (engine/StandInAudioDevice.h: callbacks of `blockSize` from its own thread, faster than real time). Message thread;
    // empty = opened. `tap` (round 190uc): receives each callback's output on the device thread (what a device would play).
    // `pauseMs`: the pause between callbacks (2: a few times faster than real time).
    juce::String openStandInDevice (double sampleRate, int blockSize, std::function<void (const juce::AudioBuffer<float>&)> tap = {}, int pauseMs = 2);
    void closeStandInDevice();
    // %APPDATA%\LYNX\audio-glitches.log: a line each time callbacks run over their deadline (at most every 2 s).
    static juce::File glitchLogFile();

    // Total latency compensated by PDC (at the Master output), in samples.
    int getLatencySamples() const noexcept { return lastPublishedShape.pdc.total; }
    // Round 190gj (single-pass stems): the latencies the published PDC plan was made from (the channels' instruments,
    // then each insert's slots), for computing the plan of a changed copy of the song.
    void getPublishedLatencies (std::vector<int>& channels, std::vector<std::vector<int>>& slots) const;
    // The render taps of the rack (RackRenderer::RenderTaps; nullptr = none). Set around renderOffline only.
    void setRenderTaps (RackRenderer::RenderTaps* taps) noexcept;
    // The last published PDC plan (per-track latencies: outLat, inAlign). Message thread.
    const PdcPlan& getPdcPlan() const noexcept { return lastPublishedShape.pdc; }
    // The metronome's mixer track changed outside a publish: keep its PDC shift in step with the current plan.
    void setMetronomeTrack (int track) noexcept;
    // "Low latency while recording" (round 190aq): whether slot `slot` of insert `track` is bypassed for it now, the
    // latency it would add (samples, 0 = not bypassed), and how many slots are bypassed in all. Message thread.
    bool isSlotLowLatencyBypassed (int track, int slot) const noexcept { return lowlatency::bypassed (lastPublishedShape.lowLatencySlots, track, slot); }
    int lowLatencyBypassedLatency (int track, int slot) const noexcept;
    int lowLatencyBypassedCount() const noexcept;
    // Round 190zs (issue #524, LYNX extra, core/DeltaListen.h): Delta listen. Insert `track`'s slot `slot` (its running unit)
    // plays only what it changes. A monitoring switch of this engine, as a solo: never in the song, a project file, an
    // export or a render; another project clears it. Message thread; a change republishes the rack.
    bool slotDelta (int track, int slot) const;
    void setSlotDelta (int track, int slot, bool on);
    int slotDeltaCount() const;

private:
    bool detachNewPluginsOn = false;
    // round 190xe: the lazily read samples (see lazySamplesOf), the reader thread, and the batch the message thread adopts
    mutable std::mutex lazyLock;
    std::set<std::string> lazyPending; // read or not, not adopted by the rack yet (the rack only looks them up)
    std::thread lazyReader;
    std::atomic<bool> lazyStop { false };
    std::atomic<int> lazyGeneration { 0 }; // (a batch from an earlier project's reader is not adopted)
    bool keepLazyOnce = false;
    void startLazySamples (std::vector<std::string> paths, const Song& song);
    void stopLazySamples();
    void adoptLazySamples (const std::vector<std::string>& paths);
    bool isLazySample (const std::string& path) const;
    // round 192b: a file still being read, read now for a render that can't wait (held while it runs: the rack's factories
    // only look a pending file up); null for any other
    std::shared_ptr<const SampleData> readPendingSample (const std::string& path);
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void timerCallback() override;
    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& message) override;
    // the input's handling; `deviceName` is the source's name (an injected message: given, or none)
    // `rawPort`: from one of LYNX's raw MIDI ports (issue #474: the external clock follows it too)
    void handleMidiInput (juce::MidiInput* source, const std::string& deviceName, const juce::MidiMessage& message, bool rawPort = false);
    void enableAllMidiInputs();
    void saveAudioDeviceState();
    void updateRecording();
    void updateAudioRecording();
    void updateAutomationRecording (bool active);
    void startAudioTake();
    void finishAudioTake();
    void tryFileErrorAgain(); // round 192e: a new take after one the drive refused
    double estimatedPositionNow() const noexcept;
    AutomationDisplay automationDisplay;
    std::uint64_t historyStepStamp = 0;     // round 190rs: see getHistoryStepStamp
    std::uint64_t songStamp = 1;            // + 1 at every publishSong (the display's tables follow the Song)
    double automationDisplayAtMs = -1.0e9;  // when it was last refreshed
    double automationDisplayCostMs = 0.0;

    void buildInitialGraph();
    void choosePreferredDriver(); // a first start on Linux: PipeWire, then JACK, then ALSA (round 161)
    void chooseSafeBufferSize();
    void updateRealtimeStats(); // timer: unit loads over a window, glitch log
    RtStats rtStats;
    OverloadGuard overloadGuard; // round 190ok: FL's Settings › Audio › "Safe overloads" (core/OverloadGuard.h)
    // Round 190hn (engine/ExportParityTest.cpp): called on the audio thread right after the device callback took the
    // position requests (Rewind, a seek), so the self-test can make the UI's start land exactly there; nullptr otherwise
    std::atomic<void (*) (void*)> afterPositionRequests { nullptr };
    void* afterPositionRequestsContext = nullptr;
    // (round 192a, the same test only; message thread) in startRealtimeBounce, when the rack is silent and the song is about
    // to start: the start waits for the block before it to end, so a test can hold a block open only from here on
    std::function<void()> beforeBounceStarts;
    // Round 192a (the same self-test): called on the audio thread inside a part of a device block, so that a stop or a start
    // of the UI can be made to land exactly there; nullptr otherwise. 1: the callback has just read whether the song plays;
    // 2: the rack is about to render the part. (the context is set before the function)
    std::atomic<void (*) (void*, int)> insideBlock { nullptr };
    void* insideBlockContext = nullptr;
    std::vector<UnitLoad> heaviestUnits;
    dropouts::Log dropoutLog;
    juce::String unitDisplayName (std::uint32_t unit) const; // core/Dropouts.h unit → "Kick", "Insert 2 / 1 Serum"
    std::vector<std::uint64_t> lastChannelNs, lastEffectNs;
    std::uint64_t lastProcessedSamples = 0;
    double lastUnitsWindowMs = 0.0, lastUiPulseMs = 0.0;
    UiPulse uiPulse;
    int latencyRepublishes = 0;   // PDC re-plans because a unit's latency changed (diagnostics)
    juce::String lastLatencyChange;
    // hardware inserts (round 165c): ping results applied to the slots (whether an editor is open or not), and the device
    // setup they were measured for
    void applyHardwareInsertPings();
    std::map<const void*, int> hwPingSerials; // running insert -> the last ping result seen
    std::string lastSetupKey;
    std::vector<HardwareInsertRef> hwNotice;
    int hwTicks = 0;
    bool bouncing = false;
    int bounceStartLatency = 0, bounceStartXruns = 0;
    std::atomic<int> deviceStops { 0 }; // (round 192e: audioDeviceStopped's count)
    int bounceStartStops = 0;
    double bounceReturnTick = 0.0;
    bool bounceRestoreMode = false;
    bool checkHardwareInserts = false;
    std::uint64_t loggedOver = 0, loggedLate = 0;
    double lastLogMs = 0.0;
    class PreviewPlayer* preview = nullptr; // graph node (owned by the graph)
    int clipPreviewChannel = -1, clipPreviewKey = -1; // the clip previewed through its channel (round 190ey), -1 = none
    std::uint64_t clipPreviewSerial = 0;
    double previewVolume = 1.0;
    // "Preview in time" (round 190aq)
    bool previewInTime = false;
    bool fullSamplePreview = false;                 // round 190iz: FL's Browser menu "Full sample preview" (off)
    double previewStartFraction = 0.0;              // round 190iz: the preview asked for now (previewFile)
    bool previewFull = true;
    void setPreviewRange (const SampleData* sample); // (before each playBrowser of a real sample)
    PreviewTiming previewTiming;
    std::uint64_t previewSerial = 0;                              // raised by every previewFile: a stale job's result is dropped
    std::atomic<std::uint64_t> previewSerialNow { 0 };            // round 191c: previewSerial for the worker (a stale decode is skipped)
    std::shared_ptr<const SampleData> previewHeld;                // round 191c: the last previewed file, decoded (a click on it again
                                                                  // plays at once, not after another decode); dropped by a stop
    // round 191c: previewFile once the file is decoded (at once when it was, else on the message thread after the worker)
    void previewLoaded (const juce::String& path, std::shared_ptr<const SampleData> sample);
    double previewHandedAtMs = 0.0;                               // when the sample went to the player
    std::shared_ptr<std::atomic<bool>> previewAlive = std::make_shared<std::atomic<bool>> (true);
    std::map<juce::String, previewtempo::Found> previewTempos;    // by path (the file's tempo, found once)
    struct PreviewStretch
    {
        juce::String path;
        double ratio = 1.0;
        std::shared_ptr<const SampleData> sample;
    };
    std::vector<PreviewStretch> previewStretches;                 // the last few stretched previews
    void startPreviewInTime (const juce::String& path, std::shared_ptr<const SampleData> sample, const PreviewTiming& timing);
    struct PreviewResult
    {
        std::uint64_t serial = 0;
        juce::String path;
        std::shared_ptr<const SampleData> sample, out; // the file, and what plays (the same when not stretched)
        PreviewTiming timing;
        previewtempo::Found found;
        bool detected = false; // the tempo was read from the audio now: kept for the next click
        bool decodedOnly = false; // round 191c: only the file was decoded (previewLoaded goes on with it)
    };
    std::mutex previewResultLock;
    std::vector<PreviewResult> previewResults; // worker → message thread
    double lastPreviewPrepareMs = 0.0;
    void takePreviewResults();
    double editorVolume = 1.0;
    void publishSong();
    void applyLinkPrefs(); // (round 190gl) Link on / off and its options as midiPrefs say
    RackState::Factories rackFactories();
    void adoptPrepared (PreparedFlp& prepared); // the plugins of a prepared import found / substituted (message thread)

    std::unique_ptr<WorkerPool> workers; // extra renderer threads (before the graph, which uses them)
    LynxDeviceManager deviceManager; // (JUCE's, taking the prewarmed ASIO device: round 190go)
    juce::AudioProcessorGraph graph;
    juce::AudioProcessorPlayer player;
    Transport transport;
    // Round 190xd (audit W6 L-sanitizers): the five largest members live on the heap, so an AudioEngine is 0.3 MB, not
    // 1.5 MB (the self-test and the command-line tests keep engines on the main thread's stack: frames of 3 to 8 MB).
    // Each reference keeps every use as it was.
    std::unique_ptr<MidiSyncIo> midiSyncStore = std::make_unique<MidiSyncIo>();
    MidiSyncIo& midiSync = *midiSyncStore; // (before the MIDI callbacks and the audio callback use it)
    AbletonLink abletonLink; // (round 190gl; before the audio callback uses it)
    ControllerIo controllerIo; // (before the MIDI callbacks use it)
    SampleLibrary samples;
    LiveEventQueue liveEvents;   // UI -> audio
    LiveBacklog liveBacklog;     // (message thread, round 190yb) played note-offs waiting for room in liveEvents
    LiveEventQueue midiEvents;   // MIDI thread -> audio
    InputHeldNotes midiHeld;     // MIDI thread: what each held MIDI key started
    // issue #108 (MIDI thread): the MPE controller's zone — its member channels' bend / CC 74 / pressure per note
    // (one decoder: two MPE controllers played at once would share it)
    mpe::Input mpeInput;
    mpe::Zone mpeZone;           // the zone of the device's settings mpeInput was last set to
    PedalHold pedalHold;         // MIDI thread: FL's foot pedal hold per channel (round 187a)
    std::atomic<bool> footPedalNoteOff { true }; // FL's Settings › MIDI "Foot pedal controls note off" (on)
    std::atomic<std::uint64_t> heldKeyBits[16][2] {}; // keys held per MIDI channel on inputs / the typing piano (chord readout)
    std::atomic<std::uint8_t> heldKeyCount[16][128] {};
    void markHeldKey (int midiChannel, int key, bool on) noexcept;
    std::atomic<int> lastHitKey { 60 };
    std::atomic<std::uint32_t> liveNote { 0 };                  // (lastLiveNote)
    std::array<std::atomic<std::uint8_t>, 128> liveNoteVelocities {}; // each key's last note-on velocity
    KeyLedger playedKeys;        // UI thread: the keys the typing piano started (after the scale snap)
    std::unique_ptr<SpscQueue<RecordedEvent, 4096>> midiRecordStore = std::make_unique<SpscQueue<RecordedEvent, 4096>>();
    SpscQueue<RecordedEvent, 4096>& midiRecordQueue = *midiRecordStore; // MIDI thread -> UI (recording)
    // a controller's pitch wheel while recording (MIDI thread -> UI): key = its MIDI channel 0…15, velocity = 0..1;
    // written as the channel's pitch bend automation like a moved knob (issue #12: the bend was heard, not recorded)
    std::unique_ptr<SpscQueue<RecordedEvent, 2048>> bendRecordStore = std::make_unique<SpscQueue<RecordedEvent, 2048>>();
    SpscQueue<RecordedEvent, 2048>& bendRecordQueue = *bendRecordStore;
    std::map<int, float> liveBends; // UI thread: the last recorded bend of each channel (its "current value")
    void takeRecordedBends();

    struct ControllerEvent
    {
        int cc = 0, channel = 0, value = 0;
        int port = -1; // the input device's port number (Settings > MIDI; round 190bt), -1 = none
        // round 190cs: `cc` 256 + n is key n (a note link; value = the velocity, 0 for its release). seenOnly: a key
        // nothing links, offered to Auto detect only
        bool seenOnly = false;
    };
    SpscQueue<ControllerEvent, 1024> controllerQueue; // MIDI thread -> UI (controllers)
    // the CCs a MIDI link (project or global) uses: they move their parameter and are not also played into the
    // selected channel's instrument (round 162); written by applyControllers, read by the MIDI thread
    std::array<std::atomic<std::uint64_t>, 2> linkedCcs {};
    // the keys a link uses (round 190cs: FL's note links, controller number 256 + key): their presses and releases go
    // to the link instead of the instrument. Written by applyControllers, read by the MIDI thread.
    std::array<std::atomic<std::uint64_t>, 2> linkedNotes {};
    AutomationTarget learning;
    ControllerSeen controllerSeen;
    // round 190ef: the map mode, the control it caught, and each controller's last value (a button's press / release)
    remotemap::Mode mapMode = remotemap::Mode::off;
    std::optional<remotemap::MidiControl> mapCaptured;
    std::map<std::tuple<int, int, int>, int> remoteValues; // (number, channel, port) -> value
public:
    std::atomic<bool> mapCaptureNotes { false }; // (MIDI thread: in MIDI Map Mode every key goes to applyControllers)
private:
    // round 190bt: a link's compiled mapping formula, and the smoothing filters of the links being moved
    std::map<std::string, linkformula::Formula> linkFormulas;
    struct LinkSmoothing
    {
        MidiLink link;
        float target = 0.0f;
        linkformula::Smoother filter;
    };
    std::vector<LinkSmoothing> linkSmoothing;
    double linkSmoothingClock = 0.0;
    void stepLinkSmoothing (std::vector<std::pair<AutomationTarget, float>>& changes);
    std::optional<MultilinkSession> multilink;
    bool learningGlobal = false;
    bool controllerLearnTick = false; // a MIDI learn was waiting at this tick's applyControllers (round 190aw)
    bool saveGlobalLinks = false; // only the engine with an audio device (the app) writes the settings file
    bool devicePending = false, midiPending = false, midiOpen = false; // (round 190go: see deferDeviceOpen)
    juce::MidiDeviceInfo savedMidiOutput; // the saved setup's default MIDI output, opened by openMidiDevices
    bool followProjectOnDevice(); // true when the song changed (FL's insert inputs placed on the device)
    void applyControllers();
    std::atomic<int> pendingMarkerNote { -1 }; // MIDI thread -> timer: a "Song marker jump" note
    std::vector<RecordedEvent> uiRecorded;           // PC keyboard -> recording
    NoteRecorder recorder;
    // last tweaked parameters and automation recording (REA round 143)
    tweaks::Store lastTweaked; // (round 193d: by what they belong to, so they follow a moved channel or slot)
    struct Touch
    {
        AutomationTarget target;
        double lastMs = 0.0;
        bool held = false;
        std::vector<RecordedValue> pending; // sampled, not yet written
        float liveValue = -1.0f; // an internal controller's value to write instead of the control's (round 190cs)
        bool started = false;    // round 190pa (P21, Write): the take's start point was written
    };
    double automationTakeStart = -1.0; // round 190pa (P21): where the automation take started (transport position)
    std::vector<Touch> touches;
    int automationCommitCountdown = 0;
    bool automationTakeHasUndoStep = false;
    std::int64_t automationLoopLength = 0;
    int automationPattern = 0;
    int recordedAutomationPoints = 0;
    bool automationOverrideActive = false; // touched targets override their automation in the renderer
    // FL (issue #125): the targets the user moved since playback last started; their automation does not drive them
    // until it starts again (RackRenderer::setReleasedSlots). Not while recording automation (the touch rule above).
    std::vector<AutomationTarget> releasedTargets;
    bool releasedWasPlaying = false;
    bool liveAutomationOverride = false; // (round 190oa, DL-58)
    void publishReleasedTargets();
    // Song mode, no loop region: once a parameter moved while recording, the song plays on past its end (no wrap to
    // the start) until recording stops, and the take's clip grows with the playhead (issue #12: it cut itself)
    bool automationLinear = false;
    // the same for the whole of a take (FL: Song mode plays on while recording; round 168k)
    bool noteTakeLinear = false;
    // Issue #538 (round 191n): in the Clip-launch and Simple layouts a note take goes into a NEW clip of this Playlist track
    // (Live's Arrangement Record: the armed track; else the instrument track of the channel played), in Song mode, and
    // plays through that track's instrument; -1: FL's take into the current pattern (the Pattern layout, or no such track).
    // noteTakePattern is that clip's pattern, made with the take's first notes (-1 until then).
    int noteTakeTrack = -1, noteTakePattern = -1;
    int noteTakeTarget() const;
    TrackTake lastTrackTake;
    static inline bool trackTakes = true; // (off only in midiRec191nSelfTest's "before" pass: 0.1.34's take, reproduced)
    std::int64_t lastAutomationTick = -1; // the song position of the take's last update (song mode)
    std::vector<AutomationWrite> takeWrites; // per target: where this take writes (its own clip grows)
    bool takeHasUndoStep = false;
    // Cancel recording (round 187a): the undo depth when this recording pass started, and the steps trimmed off the
    // stack's bottom since then (the depth then still counts them)
    bool recordPassActive = false, recordPassMarked = false, discardAudioTakes = false;
    // rollup 0.1.28 (REA 190hb): the PC stays awake while a recording pass runs (engine/PowerHints.h; message thread)
    std::optional<std::uint32_t> awakeForRecording;
    std::size_t recordPassUndoBase = 0, recordPassTrimmed = 0;
    bool perfTakeHasUndoStep = false; // the first clip a performance recording writes is the take's undo step
    void updatePerformanceRecording();
    void updateLauncherRecording();
    // recording into slots (round 190bv): UI thread
    struct SlotTake
    {
        int track = 0, scene = 0;
        bool audio = false;
        int channel = -1;   // MIDI: the channel whose notes it takes (−1: any)
        int insert = -1;    // audio: the armed insert
        bool known = false; // its end is known: [from, until) on the launcher's clock
        double from = 0.0, until = 0.0;
        bool thenPlay = false, placed = false;
        std::size_t placedEvents = 0;
        std::vector<RecordedEvent> events;
        // round 190mx (GitHub #198): the parameters of the track's devices moved while it records (launcher-clock ticks),
        // written into the new clip's envelopes once it exists
        std::vector<std::pair<AutomationWrite, std::vector<RecordedValue>>> automation;
    };
    std::vector<SlotTake> slotTakes;
    // round 190mx: overdub's moved parameters, per track: into the clip the track plays (its envelopes)
    struct OverdubAutomation
    {
        int track = -1;
        int pattern = -1; // (the clip's pattern the write follows; a new clip starts a new write)
        AutomationWrite write;
        std::vector<RecordedValue> points; // launcher-clock ticks
    };
    std::vector<OverdubAutomation> overdubAutomation;
    bool sessionAutomationPass = false, sessionAutomationHasUndoStep = false;
    // the Session Record take of the track whose devices hold `target` gets the points (none: they are dropped, as Live
    // records automation only into the clips being recorded or overdubbed)
    void routeSessionAutomation (const AutomationTarget& target, std::vector<RecordedValue> points);
    void commitSessionAutomation();
    std::vector<int> gridArmed;
    bool sessionOverdub = false, overdubHasUndoStep = false;
    std::vector<std::pair<int, RecordedEvent>> overdubEvents; // (track, event) not yet written
    int slotRecordBars = 0;
    std::unique_ptr<SpscQueue<RecordedEvent, 1024>> slotRecordStore = std::make_unique<SpscQueue<RecordedEvent, 1024>>();
    SpscQueue<RecordedEvent, 1024>& slotRecordQueue = *slotRecordStore; // MIDI thread -> UI: notes while a slot records (tick: song position)
    std::vector<RecordedEvent> uiSlotRecorded;
    std::atomic<bool> slotTaking { false };       // a slot records or overdubs MIDI: the played notes are queued
    bool slotAudioWanted = false;                 // a slot records audio: the armed inserts' takes run
    std::atomic<bool> slotAudioCapture { false }; // (the audio thread's view of it)
    std::atomic<double> takeStartClock { -1.0 };  // the launcher's clock at the take's first sample
    void updateSlotRecording();
    void readSlotTakeMessages();
    struct SlotAudioFile
    {
        juce::File file;
        int insert = -1;
        int latency = 0; // (round 190ub: each take's own, Take::latency)
    };
    bool placeSlotAudio (const std::vector<SlotAudioFile>& files, double ticksPerSample);
    double slotClockNow() const noexcept;
    bool launcherTakeHasUndoStep = false;
    RecordOptions recordOptions;
    std::vector<int> takeClearedChannels; // replace mode: channels already cleared in this take
    std::atomic<bool> waitingForInput { false };
    // MIDI or UI thread: the first input while waiting starts playback (round 190oa: of the kinds FL's wait takes)
    void startOnInput (WaitInput kind = WaitInput::notes) noexcept;
    void preparePlay() noexcept;  // play()'s start without the start itself (a Play that waits for input, round 190ld)
    // round 190oa (DF-10; REA 190oa R4): FL's recording filter bits for the wait (1 automation, 2 notes, 4 audio, 8 clips)
    // and whether "Respect recording filter" is on (it acts only while recording)
    std::atomic<int> waitFilter { 15 };
    std::atomic<bool> waitRespects { false };
    std::vector<int> armedInserts;
    // round 190aq: the inserts "Low latency while recording" bypasses latency-adding slots on, as last published
    std::vector<char> publishedLowLatency;
    // round 190zs (#524): the units Delta listen plays as their delta (weak: a removed effect drops out by itself)
    std::vector<std::weak_ptr<Effect>> deltaListened;
    std::vector<const Effect*> deltaUnitsNow(); // (the ones still running; the others are forgotten)
    std::vector<char> lowLatencyTracksNow() const; // what it should be for the song, the armed inserts and the option
    void refreshLowLatency();                      // republishes when that changed (an insert armed or disarmed, the option)
    juce::String releasedInputDevice; // the input device releaseAudioInputIfUnused closed (reopened by name)
    double lastPlayingTick = 0.0;
    RecordOffOnStop recordSwitch; // FL's "Disarm on stop"
    std::atomic<int> inputScale { 0 }, inputScaleRoot { 0 };
    std::atomic<int> liveChannel { 0 };              // selected channel, read by the MIDI thread
    static constexpr int maxLiveChannels = 16;       // other selected channels that also get MIDI input
    std::array<std::atomic<int>, maxLiveChannels> extraLiveChannels {};
    std::atomic<int> extraLiveCount { 0 };
    void publishSelection();
    void publishRenderAheadTargets();
    struct OpenEditor
    {
        const void* key = nullptr;
        std::function<PluginRef* (Song&)> find; // a channel's plugin (its index is looked up at each publish)
        int track = -1;                         // or a mixer slot's insert
    };
    std::vector<OpenEditor> openEditors; // (UI thread) hosted plugin editors on screen, for the render-ahead's live part
    renderahead::Targets renderAheadTargets; // (round 190gq) the channels played live, for the render-ahead's partition
    std::atomic<double> blockTimeMs { 0.0 };         // when positionTicks was last updated
    std::atomic<double> blockDurationMs { 0.0 };     // the last block's length (round 174e: playheadAdvanceTicks)
    // round 174e: the device's callback thread (Windows): its priority when first seen and after LYNX raised it to the
    // workers' MMCSS "Pro Audio" class (a driver's own thread at normal priority competed with the UI; LYNX_DEVICE_BOOST=0:
    // left as the driver made it). Shown in the real-time report.
    std::atomic<unsigned long> deviceThreadId { 0 };
    std::atomic<int> deviceThreadPriorityBefore { -100 }, deviceThreadPriorityAfter { -100 };
    bool boostDeviceThread = true;
    // macOS: the device's audio workgroup the render workers join (AudioEngine.cpp, round toolchain190gt)
    struct DeviceWorkgroup;
    std::shared_ptr<DeviceWorkgroup> deviceWorkgroup;
    void joinDeviceWorkgroup (juce::AudioIODevice* device); // message thread (device start / stop)
    bool processFullSpeed = false; // Windows: this engine holds the process out of EcoQoS (platform/PowerThrottling.h)
    // the live clock (round 170d): the musical position of the next block (count-in included), its tempo, and whether
    // it runs; the output latency the played notes are moved back by
    std::atomic<double> clockTick { 0.0 }, clockTicksPerMs { 0.0 }, outputCompensationMs { 0.0 };
    std::atomic<double> clockTimeMs { 0.0 }; // round 190xd: when the callback that set clockTick started (the live clock's time)
    midiin::SteadyClock steadyClock;         // round 190zn: the audio thread's own (its device's pace, core/MidiInputTime.h)
    // round 190zq-B: each MIDI input's own distance from its whole-millisecond stamps (Windows; core/MidiInputTime.h),
    // MIDI threads under the lock
    midiin::CoarseStampPorts coarseStampPorts;
    juce::SpinLock coarseStampLock;
    double midiEventTimeMs (const std::string& deviceName, const juce::MidiMessage& m) noexcept;
    // round 190hq (B13): the PDC plan's latency at the Master output (samples) of the last published rack
    std::atomic<int> masterPdcSamples { 0 };
    // what is heard comes out this long after the rack rendered it: the output buffer + the driver's output latency
    // (outputCompensationMs) + the Master's plugin delay compensation (round 190hq). Any thread.
    double heardLatencyMs() const noexcept;
    std::atomic<bool> clockRunning { false }, compensatePlayed { true };
    CountInCatch takeCatch; // UI thread
    double lastCaptureMs = -1.0; // UI thread: the newest note Capture MIDI took
    std::atomic<double> lastUncapturedMs { -1.0 }; // round 190zb: the newest note-on played without recording (MIDI thread writes)
    captureauto::Buffer automationCapture; // (round 190op) UI thread: the moves made while playing, not recording
    double lastAutomationCaptureMs = -1.0; // UI thread: the newest move Capture automation took
    // round 190op: the grid clip a control's track plays now (its pattern, its own position and end), for the capture
    bool sessionClipOf (const AutomationTarget& target, int& pattern, double& local, std::int64_t& end) const;
    std::array<std::atomic<float>, scopeSize> scope {}; // ring buffer of the output (written by audio)
    std::array<std::atomic<float>, scopeSize> scopeSide {}; // (round 190mv) its side, (L - R) / 2
    std::atomic<int> scopeWrite { 0 };
    std::array<std::atomic<float>, 2> outputPeak {}; // (round 190kn) raised by audio, taken by the toolbar
    juce::MidiDeviceListConnection midiDevicesChanged;
    // issue #474 (round 190xm): LYNX's raw MIDI inputs (Linux) and the lock that keeps one MIDI thread at a time in
    // handleMidiInput (its queues have one producer; JUCE's inputs and each raw port's reader take it)
    std::unique_ptr<RawMidiInputs> rawMidi;
    juce::SpinLock midiInputLock;
    std::vector<std::string> lastMidiInputIds;       // the MIDI inputs available at the last check (UI thread)
    std::vector<prefs::MidiPort> lastMidiPorts;       // inputs and outputs at the last check (ids "in:" / "out:"; UI thread)
    bool midiPortsKnown = false;                     // lastMidiPorts was filled once (no hint for the start-up list)
    int midiDeviceListVersion = 0;
    int midiCheckTicks = 0;
    // round 190rp: the audio device in use going away and coming back (watchAudioDevice, from the timer)
    void watchAudioDevice();
    deviceloss::Watch deviceWatch;
    deviceloss::SilenceWatch silenceWatch; // round 190xr: PipeWire opened but never called back
    juce::AudioDeviceManager::AudioDeviceSetup runningDeviceSetup, lostDeviceSetup;
    juce::String hungDeviceSetup; // (round 190rp: the saved setup whose open hung, for retryHungAudioDevice)
    int deviceWatchTicks = 0, deviceReopenTries = 0;
    juce::uint32 deviceReopenMs = 0;
    // round 192e (issue #493): the device's starts (audioDeviceAboutToStart, any thread) and the count at each of the last
    // 20 watches (10 s); the stops by itself in the last minute; restless: LYNX closed the device and reopens nothing
    std::atomic<int> deviceStarts { 0 };
    std::array<int, 20> deviceStartsSeen {};
    int deviceStartsAt = 0;
    std::array<juce::uint32, 3> deviceClosedAt {};
    bool deviceRestless = false;
    std::atomic<std::uint32_t> midiActivity { 0 }, midiPlayed { 0 };
    std::uint32_t midiProjectLinked = 0, midiGlobalLinked = 0; // (message thread, round 190ld)
    std::atomic<float> listenGain { 1.0f };
    std::atomic<float> mainVolumeGain { 1.0f }; // (round 190oa: faderGain (song.mainVolume), set by the message thread)
    std::atomic<double> muteTicksLeft { 0.0 }, muteTicksTotal { 0.0 }; // (round 190my: muteOutputForTicks; the audio thread counts down)
    float listenGainNow = 1.0f; // (audio thread: the gain the last block ended at)
    bool loopGuardFed = false;  // (audio thread, issue #468 round 191m: the last block fed the loop guard)
    double loopGuardAtMs = 0.0; // (message thread: the last analysis)
    outputguard::Guard outputGuard; // issue #468 (round 190wm): the device output's guard (audio thread; trips() any thread)
    loopguard::Guard loopGuard;     // issue #468 (round 191m): the input loop guard (push: audio thread; update: message thread)
    prefs::MidiPrefs midiPrefs;                      // UI thread
    juce::SpinLock midiPrefsLock;                    // guards midiPrefsShared (UI writes, MIDI thread reads)
    prefs::MidiPrefs midiPrefsShared;
    // round 190zb (FL's "Note on velocity mapping", core/VelocityMap.h): the curve as a table, guarded by midiPrefsLock
    std::array<float, 128> velocityTable {};
    bool velocityTableOn = false;
    // Round 190jl: the MIDI inputs by source number (NoteEvent::source − 1; names only added, so a number stays its
    // device's), under midiPrefsLock; and the hardware MIDI output ports (MidiSyncIo) the rack sends to
    std::vector<std::string> midiSourceNames;
    std::array<std::uint64_t, 4> hardwareMidiPorts {};
    int currentSource = -1; // (round 190mv: setCurrentTrackSource)
    void configureMidiOutputs(); // message thread: MidiSyncIo's devices, the rack's ports
    std::array<RackRenderer::HardwareMidiEvent, RackRenderer::hardwareMidiCapacity> hardwareMidiTaken {}; // audio thread
    // GitHub #198 (round 190ks): the notes hosted plugins play from their own window (pads, keys clicked in it), recorded
    // like played notes. The channels whose plugin window is open (UI thread, at each publish of the editors / song) go
    // to the live rack; its notes come back after each part of the device callback (audio thread) and, while a take or
    // a clip slot records, go to the UI thread through pluginRecordQueue (tick: where the song was heard, as a played
    // note's; `slot` = a clip slot records too).
    struct PluginRecorded
    {
        RecordedEvent event;
        bool take = false, slot = false;
    };
    std::unique_ptr<SpscQueue<PluginRecorded, 1024>> pluginRecordStore = std::make_unique<SpscQueue<PluginRecorded, 1024>>();
    SpscQueue<PluginRecorded, 1024>& pluginRecordQueue = *pluginRecordStore; // audio thread -> UI
    std::array<RackRenderer::OwnNoteEvent, RackRenderer::ownNoteCapacity> ownNotesTaken {}; // audio thread
    std::array<std::uint64_t, RackRenderer::ownNoteWords> ownNoteChannels {};             // UI thread (last published)
    void publishOwnNoteChannels();
    void takePluginNotes (int done) noexcept; // audio thread, after a part of the device callback
public:
    // the plugin notes waiting for the UI thread (updateRecording takes them; tests). UI thread.
    void takeRecordedPluginNotes();
    // GitHub #198: the channels whose plugin notes are recorded now (tests). UI thread.
    const std::array<std::uint64_t, RackRenderer::ownNoteWords>& recordedPluginChannels() const noexcept { return ownNoteChannels; }
private:
    bool hardwareMidiWasPlaying = false; // audio thread
    // FL's "Receive notes from" (round 165f-rack): the channels locked to a MIDI input device (and MIDI channel, 0 = any),
    // rebuilt from the song on every publish; guarded by midiPrefsLock too
    struct NoteLock
    {
        std::string device;
        int midiChannel = 0;
        int channel = 0;
    };
    std::vector<NoteLock> noteLocks;
    // Round 190ao: each channel's own velocity setting for played notes (a hosted instrument's PluginRef::velocityMode,
    // low byte, and fixedVelocity, high byte; 0 = follow the MIDI settings), rebuilt on every publish; guarded by
    // midiPrefsLock too
    std::vector<std::uint16_t> channelVelocity;
    // round 190ao: the preset audition's note (message thread: auditionPreset and the timer)
    int auditionChannel = -1;
    bool auditionSounding = false;
    double auditionAtMs = 0.0;
    void updateAudition();
    void logPlayedNote (int channel, int key, float velocity, bool on, double tick = -1.0, bool recorded = false);
    mutable juce::SpinLock scoreLogLock;             // MIDI thread and UI thread write, the UI reads
    scorelog::Log scoreLog;
    std::atomic<bool> stepEditOn { false };
    std::vector<stepedit::Played> stepEditQueue;     // under scoreLogLock
    std::atomic<bool> stepPedalDown { false };       // round 190xr: the sustain pedal's last state while step editing
    std::map<std::tuple<int, int, int, int, int, int>, prefs::PickupState> pickups; // (cc, channel, target) -> takeover
    // round 190zb (LYNX extra "midi.learnDetect", core/MidiLearnDetect.h): the controller MIDI learn just linked, watched
    // for a while for a 14-bit pair or an endless encoder; and the coarse / fine parts last seen of 14-bit links
    struct LearnWatch
    {
        AutomationTarget target;
        bool global = false;
        int port = -1, channel = -1, cc = -1;
        double untilMs = 0.0;
        midilearn::Detector detector;
    };
    std::optional<LearnWatch> learnWatch;
    void watchLearnedController (const AutomationTarget& target, bool global, int port, int channel, int cc, int value);
    void applyLearnWatch();
    std::map<std::tuple<int, int, int>, std::pair<int, int>> fourteenBitParts; // (port, channel, coarse cc) -> (coarse, fine)
    // settings / log files written off the message thread (issue #13's freezes); declared before the saver so it
    // outlives it, and its destructor writes what is still queued
    SerialJobs fileJobs;
    SerialJobs previewJobs; // round 190aq: "Preview in time" reads tempos and stretches here
    struct DeviceStateSaver;
    std::unique_ptr<DeviceStateSaver> deviceStateSaver;

    // audio recording
    bool audioArmed = false;
    juce::String recordingError;
    bool recordingFileError = false; // round 192e: recordingError is about the takes' drive or files (it may be over by the next take)
    juce::File recordingFolder = defaultRecordingFolder();
    juce::String recordingStem;
    std::vector<juce::File> sessionRecordings;
    std::vector<takes::Journal> keptTakes; // (takeKeptTakes)
    int projectCount = 0;
    juce::TimeSliceThread recordThread { "LYNX recording" };
    RecordingNotice recordingNotice;
    void notify (InputIssue issue, int track = 0, const juce::String& detail = {});
    void notifyFileFailed (int track, const juce::String& detail, const juce::File& file, writeblock::OsError error); // (round 191s)
    // One take being recorded (round 163): the audio thread pushes into `stream`, the recording thread drains it
    // into `writer` (crash-safe WAV). Shared by the UI (start/finish), the audio thread (raw pointer under
    // takeLock) and the recording thread (drainer list under drainLock).
    struct Take
    {
        int track = -1;     // the insert that records it (0 = the Master, round 190to; −1 = none: Settings' "Record input audio" without armed inserts)
        int first = 0;      // device input channel
        int channels = 0;   // 1 or 2
        // round 168x (issue #41): a take tapped inside its insert (FL's "Record" positions after the input) reads
        // liveInput.taps[tap] after the block was rendered (−1 = the device input itself). Its first `skip` frames are
        // dropped (the latency of the insert's effects up to the tap) and as many frames of silence close it, so it
        // lines up with the input to the sample.
        int tap = -1;
        int skip = 0;
        int skipped = 0;    // audio thread
        int playThrough = -1; // the insert the take's clip plays through (Master = 0; -1 = a new free insert)
        // round 190ub (issue #371): the samples the take's placement moves it back by. A take of the device input gets the
        // recording latency compensation (round trip + manual + PDC, `takeLatency`); a tapped take holds audio the song
        // made inside LYNX, late only by its insert's input alignment (PdcPlan::inAlign): no round trip, no manual offset
        int latency = 0;
        juce::File file;
        std::unique_ptr<takes::TakeStream> stream;
        takes::WavTakeWriter writer;
        std::atomic<bool> failed { false };
        std::vector<float> scratch;
        std::shared_ptr<liverec::LivePeaks> peaks = std::make_shared<liverec::LivePeaks>(); // the live waveform (round 177d)
        juce::CriticalSection drainMutex; // the recording thread vs the UI's final drain
        // recording thread: writes what arrived; false when the file could not be written
        bool drain();
    };
    static constexpr int maxTakes = 16;
    std::array<Take*, maxTakes> takes {};          // guarded by takeLock (the audio thread's view)
    int takeCount = 0;
    std::vector<std::shared_ptr<Take>> openTakes;  // UI thread (owner)
    juce::CriticalSection drainLock;               // the recording thread's list
    std::vector<std::shared_ptr<Take>> draining;
    struct Drainer;
    std::unique_ptr<Drainer> drainer;
    juce::SpinLock takeLock;                       // the audio thread only tries (never waits)
    LiveInput liveInput;
    std::unique_ptr<perf::Live> performanceLive = std::make_unique<perf::Live>(); // Performance mode (round 165m)
    std::unique_ptr<launcher::Runtime> clipLauncher; // made when a project first has a clip grid (round 181a)
    std::atomic<int> performanceMidiChannel { 0 }; // MidiPrefs::performanceChannel (UI writes, MIDI thread reads)
    std::atomic<bool> performanceMidiOn { false }; // Performance mode is on with a zone (UI writes, MIDI thread reads)
    perf::MidiMapping performanceMidi;             // MIDI thread only
    HardwareOutput hwOutput;                              // inserts' hardware outputs (renderer -> callback)
    int outputCountForCheck = -1;                         // round 190nc: setOutputChannelCountForCheck
    std::array<int, HardwareOutput::maxChannels> outputSlot {}; // device output channel -> callback output index (-1: closed)
    std::atomic<int> masterOutChannel { outputDefault };  // the Master's target (UI -> audio)
    std::atomic<int> masterOutMode { 0 };
    // (round 190ya) the Master's layout / fold switch as published, for the device thread's fold check
    std::atomic<int> masterLayoutNow { 2 };
    std::atomic<bool> masterFoldWanted { false };
    std::atomic<bool> hardwareRenderRunning { false };
    void refreshMasterFold (juce::AudioIODevice* device) noexcept;
    std::vector<float> masterScratch = std::vector<float> (2 * HardwareOutput::capacity, 0.0f);
    void routeOutputs (float* const* outputs, int numOutputs, int n) noexcept; // audio thread
    std::array<float, maxMixerTracks * 2> lastInputPeaks {};
    std::array<int, LiveInput::maxChannels> inputSlot {}; // device input channel -> callback input index (-1: closed)
    // audio thread: its copy of the markers' actions (Transport::readMarkers) and how many marker jumps it made
    std::int64_t rtPatternPass = 0; // audio thread: the ticks of a pattern's pass as last played, 0 = not Pattern mode / a new position
    bool rtRangePlayed = false;     // ...and whether the Piano roll's time selection looped then (round 192e)
    MarkerPlan rtMarkers;
    std::uint32_t rtMarkerVersion = 0;
public:
    // marker jumps / pauses the audio thread made since start (tests, the hint bar); +1 each
    std::atomic<int> markerEvents { 0 };
    // Clicking the ruler / a marker while playing, FL's "Song marker jump": jump to `tick`, while playing at the next
    // "Quantize song jumps" step (FL's Playlist menu: 0 Off, 1 Beats, 2 Bars, 3 2 bars, 4 4 bars, 5 8 bars)
    void jumpTo (double tick) noexcept;
    void jumpToMarker (int index) noexcept;   // the index-th marker of the arrangement (by position)
    void jumpToNextMarker (bool forward) noexcept;
    std::atomic<int> quantizeSongJumps { 0 };
private:
    std::atomic<double> takeStartTick { -1.0 };    // position of the first recorded sample
    std::atomic<juce::int64> takeFrames { 0 };
    std::atomic<double> takeTicks { 0.0 };         // ticks the transport moved while recording (not wrapped)
    std::array<std::atomic<juce::int64>, 256> takeWraps {}; // take frames at which the loop jumped back (loop recording)
    std::array<std::atomic<double>, 256> takeWrapTo {}; // ... and the tick each of them went to (round 192e: the region can move)
    std::atomic<int> takeWrapCount { 0 };
    void noteTakeWrap (double to) noexcept; // audio thread
    // round 192e: a jump the user (or a marker) made in a punch or pre-roll take: kept as a wrap, so that what came in after it is
    // placed where it was played. Other takes stay one clip, as they were.
    void noteTakeJump (double to) noexcept; // audio thread, before the position changes
    std::atomic<bool> takeNotesJumps { false }, takeJumped { false };
    mutable std::vector<int> liveTakeTracks;         // the Playlist tracks the open takes will land on (round 177d)
    double takeSampleRate = 44100.0;
    double takeTicksPerSample = 0.0;
    int takeLatency = 0;                           // takes::Latency::total() at the take's start, in samples
    std::optional<PunchRange> activePunch;         // pre-roll / punch range of the recording in progress (UI thread)
    std::int64_t punchStopAt = -1;                 // post-roll end: playback stops there (-1: none)
    bool linearRecording() const noexcept
    {
        return recordloop::linear (song.mode, song.loopPlays(), recordOptions.loopRecord, recordOptions.punchLoopRegion);
    }
    // the audio thread's view of the above while takes record (false when none is open)
    // round 190us (queue item 134): the Clip-launch layout plays on past the song's end unless the loop region loops
    // (core/SongWrap.h playsOnPastEnd), as a linear recording does: no wrap, the song's values hold past its end
    bool playsOnPastEnd = false;
    // Round 192e: the loop region changed during this audio take, whose passes are then where the loop was at the time
    bool takeRegionMoved = false;
    std::pair<std::int64_t, std::int64_t> publishedRegion { 0, 0 };
    void noteTakeRegion();
    void updateLinearSong() noexcept
    {
        const auto on = (takeCount > 0 || automationLinear || noteTakeLinear) && linearRecording();
        playsOnPastEnd = songRunsOnPastEnd();
        liveInput.linearSong.store (on || bouncing || playsOnPastEnd);
        liveInput.noLoopRegion.store ((on && song.loopPlays()) || bouncing);
    }
    bool songRunsOnPastEnd() const noexcept;
    takes::LatencyPing ping;                       // audio thread while running (UI starts it, reads the result)
    // round 190zn (RecordingSettings::measureOnOpen): the device opened at (getMillisecondCounter; 0 = nothing pending),
    // the ping the engine's timer started, and how its last one went
    std::atomic<juce::uint32> deviceOpenedMs { 0 };
    bool autoPing = false;
    juce::uint32 autoPingEndedMs = 0;
    takes::LatencyPing::Result autoPingResult;
    juce::int64 lostFrames = 0;
    std::array<int, 2> pingOutputs { -1, -1 };     // callback output slots the click goes to
    int pingInput = -1;                            // callback input slot listened to
    RecordingSettings recordingSettings;
    juce::File journalFor (const juce::File& wav) const { return wav.withFileExtension ("wav.lynxrec"); }
    void writeJournals();
    bool journalsWritten = false;
    MeterBank meters;
    // round 190ke: the Simple tuner's input tap (setTunerInput)
    std::atomic<int> tunerFirst { -1 }, tunerCount { 0 };
    std::unique_ptr<visualfx::Tap> tunerTapData = std::make_unique<visualfx::Tap>();
    std::unique_ptr<AudioLogger> audioLogger; // after `meters` (it reads meters.logTap): destroyed first
    PluginHost plugins;
    std::unique_ptr<AraHost> araHost; // (after `plugins`: its plugin instances go first; round 190kx)
    juce::StringArray missingPlugins, matchedPlugins, pluginsWithoutState;
    FlpImportReport importReport;
    std::vector<MissingPlugin> missingPluginDetails;
    RenderStats lastRenderStats;
    juce::String neededPlugin; // (round 192a: refuseRenderWithout)
    class ChannelRackProcessor* rackProcessor = nullptr; // graph node (owner: the graph)

    Song song;
    int selectedChannel = 0;
    std::vector<int> selectedChannels { 0 };
    bool modified = false;
    double workSince = 0.0; // wall clock (ms since 1970) when the working time was last added
    bool workPaused = false; // (issue #498: workSince stays 0 while paused)
    std::unique_ptr<StreamPrefetcher> prefetcher; // only with an audio device (playing live)

    std::size_t maxUndoSteps = prefs::defaultUndoLevels;
    // round 190rn: the history is also capped by its memory (core/SongBytes.h's estimate of each step's copy): a big
    // project's 100 steps reached 1 GB (Patience, 7.4 MB a step). The oldest steps go first; one step always stays.
    std::size_t maxUndoBytes = std::size_t (1) << 30; // (1 GB; setUndoBytesForTest)
    // `action`: the name its code gave the step from this state to the next (redo: from the one before to this one;
    // round 190td, item 72; none = named from the diff)
    // `fenceSkip` (round 190zs, follow-up 5d): the hosted instances a remote edit left as they were (not captured, not in
    // its fence: remoteFenceOf); nullptr = every device is in the fence
    struct HistoryEntry { Song song; bool remote = false; juce::String deviceHash; std::size_t bytes = 0; undonames::Action action = undonames::Action::none;
                          std::shared_ptr<const std::unordered_set<std::uint64_t>> fenceSkip;
                          std::uint64_t pluginInstance = 0; }; // (round 191c: the step of a plugin editor's gesture: this hosted plugin's state)
    std::deque<HistoryEntry> undoStack, redoStack;
    void trimUndoHistory(); // to maxUndoSteps and maxUndoBytes (the oldest undo steps go)
    // undo per user (round 169b): each local step as (before, after); `sessionAfterOpen` = the last step's "after" is
    // still the song (it is taken when the next step starts, a remote change comes in, or undo is used)
    bool sessionHistory = false, sessionAfterOpen = false;
    struct SessionHistoryEntry { Song first, second; bool remote = false; juce::String deviceHash; undonames::Action action = undonames::Action::none;
                                 std::shared_ptr<const std::unordered_set<std::uint64_t>> fenceSkip; };
    undonames::Action pendingAction = undonames::Action::none, scopedAction = undonames::Action::none; // (round 190td)
    undonames::Action takeStepName() noexcept
    {
        const auto a = pendingAction != undonames::Action::none ? pendingAction : scopedAction;
        pendingAction = undonames::Action::none;
        return a;
    }
    std::deque<SessionHistoryEntry> sessionUndo, sessionRedo;
    bool nextRemoteHistoryStep = false, remoteHistoryFailed = false, remoteHistoryUncertain = false;
    bool remoteHistoryApiStep = false; // device fences/cancellation apply only to API undo/redo, never native history
    juce::String remoteHistoryError;
    std::string remoteHistoryCode = "changed";
    std::unordered_set<std::uint64_t> remoteFreshInstances;
    std::function<bool()> remoteHistoryCancelled;
    void closeSessionStep();
    void sessionStep (bool redo);
    void historyStep (bool redo);
    juce::Time lastUndoPress; // mouse click that already produced an undo step
    // FL's "Undo knob tweaks" off (round 190mv, DF-134): the press (or, without a button down, the moment) of the last
    // control tweak, and the last undo step pushed (stack size, its press / moment) so a tweak that came after its
    // edit's step can take that step back
    juce::Time tweakPress, lastPushPress;
    double tweakMs = -1.0e9, lastPushMs = -1.0e9;
    std::size_t lastPushSize = 0;
    bool reloadsPlugins = false; // (round 192a2: reloadHostedPlugins publishes)
    // round 192a2: what loads now; a load whose slot is gone from what was published is given up there and then (its unit may
    // live on: the audio thread's rack holds it until the next one plays). Message thread
    std::vector<std::shared_ptr<PluginLoad>> loads;
    void giveUpLoadsWithoutSlot();
    bool besideLoads = false; // (round 192a: editSongBesideLoads)
    std::function<void()> takeBackEdit; // (round 192a: editSongOrCancel, an undo: set while its publish may be cancelled)
    std::uint64_t undoPushes = 0; // (round 191c: steps saveUndoStep pushed)
    // round 191c: the plugin editor gestures in progress (or ended, within the quiet gap), by the plugin they belong to
    struct PluginEdit
    {
        std::uint64_t instance = 0; // the slot's instance tag
        std::string before;         // its state before the first gesture
        int open = 0;               // real gestures begun and not ended
        std::uint64_t serial = 0;   // raised by every begin / end (a quiet-gap timer of an older one does nothing)
    };
    std::map<const juce::AudioPluginInstance*, PluginEdit> pluginEdits;
    double playedTempo = 0.0, playedTempoBase = 0.0; // round 191p: displayedTempo's (0 = none; the project's tempo it goes with)
    void finishPluginEdit (const juce::AudioPluginInstance* plugin);
    // where the top-level plugin `plugin` runs or, when it is null, the one tagged `instance`: a channel's (channel >= 0) or
    // a mixer slot's (track, slot), with its running adapter (PluginInstrument / PluginEffect, held while this is)
    struct PluginPlace
    {
        int channel = -1, track = -1, slot = -1;
        std::uint64_t instance = 0;
        std::shared_ptr<void> unit;
        PluginInstrument* instrument = nullptr;
        PluginEffect* effect = nullptr;
        std::optional<std::string> capture() const;
        bool restore (const std::string& state) const;
    };
    std::optional<PluginPlace> placeOfPlugin (const juce::AudioPluginInstance* plugin, std::uint64_t instance);
    const CowString& savedStateOf (const PluginPlace& place) const;
    void setSavedState (const PluginPlace& place, const std::string& state); // (the song only: no publish, no step)
    void restorePluginEditStates (const std::set<std::uint64_t>& instances);
    // round 190tv: the control the next edit's wheel notch belongs to (set just before it), and the last wheel step's
    std::uint64_t pendingWheelControl = 0, lastWheelControl = 0;
    double pendingWheelMs = -1.0e9, lastWheelMs = -1.0e9;
    bool tweakSkipsStep (bool buttonDown, double nowMs) const noexcept;
    // the open mouse gesture (beginUndoGesture): it already saved its undo step; it began with a real button down
    bool gestureOpen = false, gestureSaved = false, gestureRealMouse = false, gestureEnding = false;
    SnapshotExchange<RackState> rackExchange;
    std::shared_ptr<LiveLevels> publishedLevels; // the last snapshot's live levels (editLevels writes them)
    bool levelsPending = false;                  // editLevels changed the Song since the last publish
    juce::ChangeBroadcaster levelsChanged;
    std::uint64_t levelEdits = 0;                // (diagnostics / tests)
    std::uint64_t publishCount = 0;
    std::uint64_t openCount = 0; // (round 190oo: getOpenCount)
    // Issue #134: a publish asked for while one is still building its rack (a plugin being created ran the message
    // loop: the engine's timer, an edit) waits until that one is done; see publishSong
    bool publishing = false, publishAgain = false;
    int nestedPublishes = 0; // (diagnostics / tests)
    // tests: called for every hosted instrument / effect the rack asks for, in place of a plugin that runs the
    // message loop while it is created (DeviceChangeTest)
    std::function<void()> duringPluginCreation;
    void saveUndoStep();
    ProcessTimes* externalTimes = nullptr;
    std::function<std::shared_ptr<Effect>()> externalEffect;
    // round 190jb: an export runs with this engine's plugins (holdForExport); the device callback is inside its block
    std::atomic<bool> exportHold { false }, callbackBusy { false };
    LiveInstrumentSource liveInstrumentSource; // (the export engine's side: setLiveUnits)
    bool parallelSampleDecode = true; // (round 190la: setParallelSampleDecode)
    std::atomic<bool> openingProject { false }, playAfterOpen { false }; // (round 190zo-D: setOpeningProject)
    LiveEffectSource liveEffectSource;
    std::vector<const void*> lentUnits; // the units the sources gave this engine (the export engine; warmUpPlugins)
    void capturePluginStatesInto (Song& target, bool requireAll, int onlyTrack = -1, int onlySlot = -1);
    void syncRemotePluginStates (const Song& before, std::unordered_set<const void*>* restored = nullptr);
    // Round 190zo-A (audit 190zl finding 2): within one Remote API edit, the hosted instances (wrapper addresses) whose
    // live state the edit's "before" snapshot captured and that nothing touched since: the edit's second capture keeps
    // those states instead of asking the plugin again (a sonible smartEQ4 takes about half a second per capture, and
    // every instance was captured twice per edit). Set only inside editSongRemoteTransaction.
    std::unordered_set<const void*>* remoteCaptureRecord = nullptr;
    const std::unordered_set<const void*>* remoteCaptureSkip = nullptr;
    juce::String finishRemoteHistory (const std::optional<Song>& before);
    bool checkRemoteHistory (const juce::String& expected, const Song& current, const std::unordered_set<std::uint64_t>* skip = nullptr);
    // round 190zs (5d): remoteDeviceStateHashOf with the saved states of the instances in `skip` left out
    static juce::String remoteFenceOf (const Song&, const std::unordered_set<std::uint64_t>& skip);
    void failRemoteHistory (bool uncertain);
    static juce::String remoteDeviceStateHashOf (const Song&);
    RackState lastPublishedShape; // channels + instruments of the last snapshot, to reuse voices
    bool anotherProject = false;  // (round 192a: setSong; the next build reuses nothing of that snapshot)
    // round 190yt (D6): the snapshot's Gross Beat slots (pumpGrossBeatPicks), listed for this serial / mixer size
    std::vector<std::pair<int, int>> grossBeatSlots;
    std::uint64_t grossBeatSlotsSerial = ~std::uint64_t { 0 };
    std::size_t grossBeatSlotsMixer = 0;
    int latencyPollTicks = 0; // (round 190yt, D6: stopped, the latency walk runs every 6th tick)
    bool liveDevice = false; // (round 190qh) an engine made to play on an audio device (the app's); exports have none
    // Round 190un (issue #381, core/StretchDefer.h): the stretches of keep-pitch channels are rendered off the message
    // thread (a new tempo, other warp markers) while the channel's running instrument plays on; the engine's timer builds
    // the rack again when one is ready. On for an engine with an audio device (deferStretches = liveDevice); the tests set it.
    struct StretchWorker;
    std::unique_ptr<StretchWorker> stretchWorker;
    bool deferStretches = false;
    StretchWorker& stretchWorkerNow();
    std::vector<int> standInChannels, standInInserts; // (playsStandIn)
    std::vector<int> frozenMissing;                    // (frozenAudioMissing)
    struct FreezeCheck
    {
        std::uint64_t stamp = 0;
        bool outOfDate = false;
    };
    std::vector<FreezeCheck> freezeChecks;             // [channel] (freezeOutOfDate)
    std::vector<int> channelsOff, insertsOff;         // (channelPluginOff / insertPluginOff, round 190ap), as of the last publish
    std::vector<char> deactivatedChannels, deactivatedInserts; // (channelDeactivated / insertDeactivated, round 190op)
    bool rebuildPlugins = false;                      // switchPluginOn's publish: the slots of rebuildPluginId ("" = all) are created anew
    std::string rebuildPluginId;
    // Issue #36 (u-he Presswerk crashed in its VST3 teardown, freed from the engine's timer callback): the racks the
    // audio thread let go of are freed from a message of their own, not inside the timer callback that collected them.
    // A plugin whose editor is open dies when its window goes (the window closes the editor first). Declared after the
    // rack members: freed first, while the plugin hosts still exist. In the app only (tests have no message loop).
    struct RackDisposer final : private juce::AsyncUpdater
    {
        ~RackDisposer() override
        {
            cancelPendingUpdate();
            flush();
        }
        void add (const RackState* rack)
        {
            {
                const juce::ScopedLock sl (lock);
                items.push_back (rack);
            }
            triggerAsyncUpdate();
        }
        void flush()
        {
            std::vector<const RackState*> now;
            {
                const juce::ScopedLock sl (lock);
                now.swap (items);
            }
            for (const auto* rack : now)
                delete rack;
        }

    private:
        void handleAsyncUpdate() override { flush(); }
        juce::CriticalSection lock;
        std::vector<const RackState*> items;
    } rackDisposer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace lynx
