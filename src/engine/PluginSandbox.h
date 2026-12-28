#pragma once

#include <functional>
#include <optional>

#include <memory>
#include <string>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

namespace lynx
{
// Optional out-of-process plugins ("sandbox"): each plugin runs in a child LYNX.exe
// (`--plugin-host`). Audio, MIDI and parameters go through shared memory every block; state and
// editor window, through messages. If the child hangs or exits, the plugin goes silent and LYNX keeps running.
// Windows, Linux (round 161) and macOS.

constexpr const char* pluginSandboxId = "lynx-plugin-host";

// On/off (file sandbox.txt in %APPDATA%\LYNX; default: off).
bool pluginSandboxEnabled();
void setPluginSandboxEnabled (bool enabled);

// Round 190jg: how plugins run when the option is on, as Bitwig's plugin hosting modes ("Individually", "By plug-in",
// "By manufacturer", "Together"). A crash takes down only the process it happened in: the instance alone (perPlugin),
// every instance of that plugin (perPluginType), its vendor's plugins (perVendor) or every sandboxed plugin
// (allTogether), never LYNX. More plugins per process = fewer processes (memory, start-up), less isolation.
enum class SandboxMode { inProcess = 0, perPlugin = 1, perVendor = 2, allTogether = 3, perPluginType = 4 };
SandboxMode pluginSandboxMode();
void setPluginSandboxMode (SandboxMode mode);
// The group a plugin joins under `mode` (the key of its process; empty = a process of its own)
juce::String sandboxGroupFor (const juce::PluginDescription& description, SandboxMode mode);

// Plugins that always run in a separate process, by name (round 157a): e.g. one whose editor crashed LYNX (a GPU
// driver failing inside the plugin's OpenGL window takes the host down with it; in its own process only the plugin
// goes). File separate-process.txt in the settings folder, one name per line.
bool pluginAlwaysSeparate (const juce::String& name);
void setPluginAlwaysSeparate (const juce::String& name, bool on);
// The whole list (round 190gg: the Plugin manager's "Separate process" column reads it once per refresh)
juce::StringArray pluginsAlwaysSeparate();
// Round 190wx (C11): crash-prone plugins (the crash service's top list, and any that crashed on this computer before) run
// in a separate process when the LYNX extra is on (default on; Settings › LYNX extras). rememberPluginCrash adds one.
bool crashProneSeparate();
void setCrashProneSeparate (bool on);
bool pluginIsCrashProne (const juce::String& name);
bool pluginSeparateByDefault (const juce::String& name);
void rememberPluginCrash (const juce::String& name);
// Round 192a: those this computer remembers (empty while the extra is off), and one of them forgotten: it runs inside LYNX
// again from its next load
juce::StringArray pluginsRememberedAsCrashed();
bool pluginListedAsCrashProne (const juce::String& name); // (the crash service's top ones, on every computer; false while the extra is off)
void forgetPluginCrash (const juce::String& name);

// Round 190zo (audit 190zl finding 2): the plugin's module is wrapped by PACE's licence wrapper (it exports
// "pace_wrapping_fi": sonible, Eiosis, Soundtoys, SSL, Auto-Tune...). Such a plugin checks its licence while it is made
// and activated, on the thread that makes it. Read from the module's export directory once per file and date (a few
// hundred bytes), kept for the session; false for anything not a Windows module.
bool isLicenceWrapped (const juce::PluginDescription& description);
bool moduleIsLicenceWrapped (const juce::File& module); // (the module file itself; tests)

// Round 190zo (audit 190zl finding 2): the app is told when a hosted plugin is made on the message thread outside a
// project open (which has its own panel), so it can say so before the plugin's code holds that thread ("Loading
// smartEQ4...") and keep the window painted while a separate process makes it. `begin` (name; `slow`: a licence-wrapped
// plugin, or one that took a second or more before), `waiting` (name, seconds so far: about every 100 ms while a
// separate process makes it), `end` (name, seconds). Set by the main window; nothing set = nothing shown.
struct PluginCreationWatch
{
    std::function<void (const juce::String& name, bool slow)> begin;
    std::function<void (const juce::String& name, double seconds)> waiting;
    std::function<void (const juce::String& name, double seconds)> end;
    // round 191p: about every 100 ms while the message thread waits for a separate-process plugin's state (a save...)
    std::function<void (const juce::String& name, double seconds)> state;
    // round 192a: a plugin that joins a group whose process is busy waits for its turn there, for minutes if need be. Called
    // about every 100 ms from then on until it is open (after `waiting`); false = the user does not want it any more.
    struct Line
    {
        juce::String name, busy; // (busy: the plugin of the group it waits for; empty: not known, or `begun`)
        double seconds = 0.0;    // (since it was asked for)
        bool begun = false;      // its turn has come
        bool canCancel = false;  // else the answer counts for nothing: a project that opens, an edit that is not taken back
    };
    std::function<bool (const Line&)> line;
};
void setPluginCreationWatch (std::shared_ptr<const PluginCreationWatch> watch);
std::shared_ptr<const PluginCreationWatch> pluginCreationWatch();

// 32-bit plugins (round 176a, Windows x64 only): LYNX is 64-bit and can't load a 32-bit module, so a 32-bit VST2 / VST3
// always runs in the 32-bit bridge LYNX-bridge32.exe (next to LYNX.exe) — the same separate-process protocol as "Make
// bridged", as FL runs them in its System\Tools\Bridge\32bit\ilbridge.exe. The scan describes them there too.
bool bridge32Supported();               // this build can run them (Windows x64); elsewhere the option is hidden
juce::File bridge32Executable();        // LYNX-bridge32.exe beside LYNX.exe (it may be missing)
bool isModule32Bit (const juce::String& fileOrIdentifier); // a 32-bit x86 VST2 DLL / VST3 bundle or file
bool isPlugin32Bit (const juce::PluginDescription& description);
// Issue #209: the answer without touching the plugin's file — what this run or an earlier one found (kept in
// plugin-bits.txt in the settings folder), nullopt when nobody looked yet. Opening hundreds of plugin modules to read
// their headers froze the Plugin picker's first opening (each first read of a DLL waits for the virus scanner:
// 99 s for 486 modules on the test PC, 0.4 s the second time). Lists use this and refreshPluginBitness().
std::optional<bool> knownPlugin32Bit (const juce::PluginDescription& description);
// Looks at the plugins whose answer is missing or whose file changed, on a background thread (one at a time), keeps
// the answers in plugin-bits.txt and then calls `changed` on the message thread when any answer is new.
void refreshPluginBitness (const juce::Array<juce::PluginDescription>& types, std::function<void()> changed);
// Tests: wait for a running refresh (at most `ms`); true when none is running
bool waitForPluginBitness (int ms);
// A sandbox proxy running in the 32-bit bridge.
bool isBridged32 (const juce::AudioPluginInstance& plugin);
// Any sandbox proxy (Options' separate process, "Make bridged" or the 32-bit bridge): its editor is a window of another
// process, so it can't be docked inside the main window (issue #116).
bool isSandboxedPlugin (const juce::AudioPluginInstance& plugin);
// Round 190zx (audit H-bridge32 18abbc): what a sandboxed plugin's blocks cost since it was made: `blocks` answered,
// `totalMs` of the audio thread's round trips and `pluginMs` of that inside the plugin's processBlock (the child's own
// clock); totalMs - pluginMs is the cost of the separate process / 32-bit bridge. Zero for any other plugin.
struct SandboxBlockCost
{
    std::uint64_t blocks = 0;
    double totalMs = 0.0, pluginMs = 0.0;
    std::uint64_t dropped = 0; // round 192a: live blocks that were silence, their answer not there in time (no set-up counted)
};
SandboxBlockCost sandboxBlockCost (const juce::AudioPluginInstance& plugin);
// Round 192a, a test: a live block waits this long for the plugin's process, in ms, whatever is due (0: core/LiveDeadline.h decides)
std::atomic<int>& sandboxLiveWaitMs() noexcept;
// Round 190ye (--selftest, shots): the stand-in a separate-process plugin's window shows (FL's TBridgedEditorForm), with
// the given show / hide calls in place of the child's window; nullptr where plugins can't run in another process.
std::unique_ptr<juce::AudioProcessorEditor> makeBridgedStandInForCheck (juce::AudioProcessor& processor, std::function<void (juce::int64)> show,
                                                                       std::function<void()> hide);

// Why createSandboxedPlugin gave nullptr (round 190zo): `notStarted` = the child never got to the plugin (no process, no
// shared memory), `failed` = the child answered that the plugin did not open (a clean error), `died` = the child
// crashed or stopped answering while it made the plugin. A caller that would load the plugin in LYNX's own process
// instead may do so after notStarted / failed, never after died: that would repeat the crash (or hang) in LYNX.
// `cancelled` (round 192a) = the user did not want to wait for the plugin's turn in its group's process: not a failure.
enum class SandboxFailure { none, notStarted, failed, died, cancelled };

// Opens the plugin in a child process, already prepared (rate, block, base64 state). nullptr + `error` on
// failure (child didn't start, plugin didn't load, timeout). `group` (round 190jg, sandboxGroupFor): the plugin joins
// the running process of that group, else starts it; empty = a process of its own.
std::unique_ptr<juce::AudioPluginInstance> createSandboxedPlugin (const juce::PluginDescription& description, double sampleRate,
                                                                  int blockSize, const std::string& stateBase64, juce::String& error,
                                                                  const juce::String& group = {}, SandboxFailure* failure = nullptr,
                                                                  bool canCancel = false, // (PluginCreationWatch::Line)
                                                                  const std::atomic<bool>* giveUp = nullptr); // (turns true: cancelled)
// Round 192a2 (engine/PluginLoads.h): the same on a thread of its own, a few at a time. `load` gets the plugin, or why there is none;
// `ready` is called with it there first. A load nobody wants any more ends within a moment, with the process made for it
// (finishSandboxTeardowns waits for these threads too). `mayLoadHere`: LYNX may open the plugin itself when its process can't.
struct PluginLoad;
void loadSandboxedPluginAside (std::shared_ptr<PluginLoad> load, const juce::PluginDescription& description, double sampleRate, int blockSize,
                               std::string stateBase64, const juce::String& group, bool mayLoadHere,
                               std::function<void (juce::AudioPluginInstance&)> ready);
// A plugin that is loaded and in no slot yet gets other settings (an undo step changed them meanwhile): the caller sets `load->done`
// back first, and it is true again once the plugin has them
void loadSandboxedStateAside (std::shared_ptr<PluginLoad> load, std::string stateBase64);
// A few load at a time, the others wait for their turn (Q84): the name of the one that has loaded for the longest; "" once `load` has its turn
juce::String sandboxedLoadAheadOf (const PluginLoad& load);
// FL's wrapper Settings › GUI for a proxy (round 190oh, P3): the child makes the editor's window DPI-unaware (Windows) and
// takes the editor's reported size in logical pixels, as ui/PluginWindow.cpp does in LYNX's own process
void setSandboxedEditorScaling (juce::AudioPluginInstance& plugin, bool dpiAware, bool scaleEditorDimensions);
// Round 190zs (issue #521): the title of the proxy's editor window in the child (LYNX's "<plugin> - <insert> (slot N)"); the
// child's window takes it at once when it is open, else when it opens (empty: the plugin's name, as before)
void setSandboxedEditorTitle (juce::AudioPluginInstance& plugin, const juce::String& title);
// Round 192a: LYNX ends: the windows of the plugins in separate processes leave the screen. Message thread
void hideSandboxedEditors();
// Running group processes (tests), and a proxy's group ("" for a process of its own; for the 32-bit bridge "32|"...)
int sandboxProcessCount();
juce::String sandboxGroupOf (const juce::AudioPluginInstance& plugin);

// Separate-process plugins whose process died this session (round 176a; newest last; UI thread): the plugin's name, and
// whether it crashed (else it stopped responding) and ran in the 32-bit bridge. `count` only grows, so the UI notices a
// new one by comparing it (MainComponent shows round 174a's "Plugin crashed" prompt).
struct SandboxDeath
{
    juce::String plugin;
    bool crashed = false, bits32 = false;
    juce::String group; // round 190jg: the group of its process ("" = a process of its own)
    bool alone = true;  // the only plugin in its process when it died (else the others in it died with it)
    bool cutOff = false; // round 192a: nothing is wrong with the plugin: its process ran on, but its connection broke
};
int pluginSandboxDeathCount() noexcept;
std::vector<SandboxDeath> pluginSandboxDeaths();

// True if the plugin is a sandbox proxy and its process died (hung, exited or stopped responding).
bool isSandboxedPluginDead (const juce::AudioPluginInstance& plugin);
bool sandboxedChangesWaiting (const juce::AudioPluginInstance& plugin); // round 192a: parameters no block has taken to its process yet
// Round 192a (Q88): its settings can only be read once its process has opened another plugin: that one's name (empty: not known, one
// that was undone). nullopt: they can be read now, or that process has given no sign for long and is not waited for
std::optional<juce::String> sandboxedSettingsWaitFor (const juce::AudioPluginInstance& plugin);
// Round 192a2: a slot has the plugin that loaded beside LYNX's window (its process may have something to save at its end from now on)
void noteSandboxedPluginTaken (const juce::AudioPluginInstance& plugin);
// Round 192a: ... because its connection broke while its process ran on (SandboxDeath::cutOff)
bool isSandboxedPluginCutOff (const juce::AudioPluginInstance& plugin);
// ... and it is the one LYNX started again by itself after that happened: once is enough, the next time the user decides
bool wasSandboxedPluginBroughtBack (const juce::AudioPluginInstance& plugin);
void noteSandboxedPluginBroughtBack (juce::AudioPluginInstance& plugin);
void cutOffSandboxedPluginForTest (const juce::AudioPluginInstance& plugin);

// Round 191p (a user's report: samplers with large libraries): a separate-process plugin reads and loads its state on the
// child's message thread, which it may hold for longer than LYNX waits (10 s; a plugin known to be slow gets twice the time
// it took, up to a minute). It is then neither given up on nor silently replaced by the state it had before: it keeps
// playing, its answer is kept when it comes, and the last state known is what the reader gets, marked so:
//   pluginStateNotRead     what getStateInformation gave last for this plugin was not its current state
//   lastKnownPluginState   that state, base64 (nullopt: not a sandbox proxy)
//   pluginStatesNotRead    the names to tell the user about; `forSave`: a save does (a plugin whose process ended is then
//                          named once: no later save can do better)
//   pluginStateNotices     grows when the app should say so (once per plugin for backups; MainComponent's notice)
// `background` (ScopedStatePatience, this thread): a read the user did not ask for (a timed backup, a plugin gesture's
// undo step) does not wait for a plugin known to be slow.
enum class StatePatience { full, background };
class ScopedStatePatience
{
public:
    explicit ScopedStatePatience (StatePatience p) noexcept;
    ~ScopedStatePatience();
    ScopedStatePatience (const ScopedStatePatience&) = delete;
    ScopedStatePatience& operator= (const ScopedStatePatience&) = delete;

private:
    StatePatience before;
};
// Round 192a: many plugins are read or loaded in one go on this thread (a save, a backup, an undo): the ones of a shared
// process that stand behind a slow plugin wait for it once, all together, and not one after the other. Nested: one pass.
class ScopedStatePass
{
public:
    ScopedStatePass() noexcept;
    ~ScopedStatePass();
    ScopedStatePass (const ScopedStatePass&) = delete;
    ScopedStatePass& operator= (const ScopedStatePass&) = delete;

private:
    const bool own;
};
bool pluginStateNotRead (const juce::AudioPluginInstance& plugin);
std::optional<std::string> lastKnownPluginState (const juce::AudioPluginInstance& plugin);
// Round 192a: a saved state (base64) that holds nothing of the plugin's own: empty, JUCE's VST3 wrapper around no component
// state, a VST2 chunk plugin's without a chunk. What a save that failed gives; it never replaces a state that is known.
bool pluginStateIsNothing (const std::string& base64);
// The proxy's last save gave nothing: its getStateInformation gave the last state known (PluginHost.h pluginSavedNothing asks
// this for every kind of plugin).
bool sandboxedPluginSavedNothing (const juce::AudioPluginInstance& plugin);
// A plugin whose save gave nothing for the first time: a line in the log, and its name for the app's notice (once per
// instance). `pluginStateKeptNotices` grows with each; `takePluginStatesKept` gives the names since the last call.
void notePluginStateKept (const juce::String& plugin);
juce::StringArray takePluginStatesKept();
int pluginStateKeptNotices() noexcept;
juce::StringArray pluginStatesNotRead (bool forSave);
int pluginStateNotices() noexcept;
// Round 192a: a background read does not wait for a plugin that is being set up; it gives the last settings known. True, once,
// when that is over: the backup that has them is due again.
bool takeBackupAfterSetUp();

// A proxy ends its child process on a thread of its own (issue #159: JUCE's pipe waits up to 10 s for a dead child,
// which froze the window whenever the rack freed such a plugin). At exit: waits up to `timeoutMs` for the ones still
// ending; false if some are left (the process may end anyway: their children end when the pipe closes).
bool finishSandboxTeardowns (int timeoutMs);
// Round 192a2, at exit, once the engine is gone (its loads are cancelled then): waits for the threads that still start a plugin's
// process; they must not run while LYNX's own objects go. A cancelled one ends within a moment; false: one does not
bool finishPluginLoads (int timeoutMs);
int sandboxTeardownsRunning(); // (tests)

// Child mode: if the command line belongs to a sandbox process, connects to the parent and returns true (the app
// must not open a window or audio). The process exits on its own when the parent goes away.
bool runPluginSandboxWorker (const juce::String& commandLine);
void shutdownPluginSandboxWorker();

// Tests (--sandboxtest): no alert box when a plugin dies; and a request that makes the child
// hang on its next audio call (to check the timeout).
void setPluginSandboxAlerts (bool show);
void hangSandboxedPluginForTest (juce::AudioPluginInstance& plugin);
// Test (--bridge32test): the child's process id (0 when unknown).
int sandboxedPluginProcessId (const juce::AudioPluginInstance& plugin);
// Tests (round 192a): whether a child process of this one still runs, ending one the test started, and this process's own
// number (here, so that src/Main.cpp needs no <windows.h>).
bool processRunsForTest (int pid);
void endProcessForTest (int pid);
int ownProcessIdForTest();
// Tests (round 192a2): the processes this one started that still run, from the system's own list (sandboxProcessCount only
// knows those a group shares).
int runningChildrenForTest();

// Round 192a: a plugin in a separate process that is prepared again (prepareToPlay at another rate, or after setNonRealtime)
// is set up there on that process's message thread, and LYNX does not wait for it: live it is silent until it is done. An
// export asks here, on its own thread, before it starts. failed: it ended (then or before), or took longer than LYNX waits for a plugin that
// is opened (30 s without any work, 5 minutes with), and was given up on. A plugin in LYNX's own process is always ready.
// userSees: a window says what is waited for and has a Cancel: one that works is then waited for as long as the user wants.
enum class PluginSetUp { ready, waiting, failed };
PluginSetUp pluginSetUp (juce::AudioPluginInstance& plugin, bool userSees = false);
// Test: makes the child process crash (abort) as a misbehaving plugin would; LYNX must keep running.
void crashSandboxedPluginForTest (juce::AudioPluginInstance& plugin);
} // namespace lynx
