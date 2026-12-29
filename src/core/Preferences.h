#pragma once

// The logic behind the Settings window's General, Audio and MIDI pages and the Plugin manager (FL Studio's
// Settings pages and plugin manager, interpreted). No JUCE, so it can be tested in isolation: the UI reads and
// writes the files and devices, these functions decide what the settings mean.

#include <array>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace lynx::prefs
{
// --- "key=value" settings files (ui-options.txt, midi-settings.txt) -------------------------------------------------
// Lines "key=value" (spaces around both trimmed); blank lines and lines without '=' are ignored, the last of a
// repeated key wins.
std::map<std::string, std::string> parseKeyValues (const std::string& text);
// A path in such a file (the New project window's folder): parseKeyValues trims the values, so a folder name that ends
// in a space (".../lunx ") would come back as ".../lunx" - another folder, and a second "lunx" in Finder. The encoder
// marks such a path with a trailing separator and the decoder takes it off again; every other path is left as it is.
std::string encodeSettingsPath (const std::string& path);
std::string decodeSettingsPath (const std::string& value);

// --- autosave (General page) ------------------------------------------------------------------------------------
// The choices for "Save a backup copy every": 0 = never, else minutes.
const std::vector<int>& autosaveIntervals();
int clampAutosaveMinutes (int minutes); // the nearest choice
constexpr int defaultAutosaveMinutes = 2;
constexpr int defaultAutosaveKeep = 10;
int clampAutosaveKeep (int keep); // 1..100
// Round 177d (an FL wishlist item: a backup written while playing made the sound stutter; the user's decision): with
// "waitForQuiet" on (the default) a due backup also waits while the song plays and until `quietMs` after the last
// MIDI input, not only while recording (FL postpones it for recording only).
constexpr double backupQuietMs = 5000.0;
// The user's decision: after `longestWaitMs` without a backup one is written anyway, playing or not (Settings › General,
// 10 minutes by default). Never during a recording.
constexpr int defaultBackupLongestWaitMinutes = 10;
constexpr int backupLongestWaitChoices[] = { 5, 10, 15, 20, 30, 60 };
constexpr int clampBackupLongestWait (int minutes) noexcept
{
    auto best = defaultBackupLongestWaitMinutes;
    auto bestGap = 1 << 30;
    for (const auto c : backupLongestWaitChoices)
        if (const auto gap = c > minutes ? c - minutes : minutes - c; gap < bestGap)
        {
            best = c;
            bestGap = gap;
        }
    return best;
}
inline bool backupMayRun (bool recording, bool playing, double msSinceMidi, bool waitForQuiet, double msSinceBackup,
                          double longestWaitMs) noexcept
{
    if (recording)
        return false;
    if (msSinceBackup >= longestWaitMs)
        return true;
    return ! waitForQuiet || (! playing && msSinceMidi >= backupQuietMs);
}
// Round 190yw (J-saveSafety:2153cf): FL's backup before an edit (FLEngine FUN_011ff450 (reason), REA_rodada118 A1 + this
// round's call-site scan of the FL 2026 build: 22 calls). Nothing while the autosave is "Never"; a risky edit (reason 1:
// loading / replacing a plugin, a new arrangement, resetting or trimming mixer tracks, 15 sites) only at FL's "& before
// risky operations" levels ("Frequently (every 5 minutes & before risky operations)", "Very frequently (every minute &
// before risky operations)"); a deletion (reason 2: a channel, an instrument track, an arrangement) at every level. Below
// the risky levels a busy transport postpones it until the next quiet moment (FL's pending flag); LYNX never writes one
// in the middle of a recording (the timed backup's rule).
enum class EditBackup { none, now, postpone };
constexpr EditBackup editBackup (int autosaveMinutes, bool beforeRiskyLevel, bool riskyEdit, bool busy, bool recording) noexcept
{
    if (autosaveMinutes <= 0 || (riskyEdit && ! beforeRiskyLevel))
        return EditBackup::none;
    return recording || (busy && ! beforeRiskyLevel) ? EditBackup::postpone : EditBackup::now;
}
// FL's two "& before risky operations" levels in the "Save a backup copy" box: every 5 minutes, every minute (their ids
// are this + the minutes; the plain intervals use minutes + 1)
constexpr int riskyAutosaveIdBase = 1000;

// A MIDI message that means someone is playing: channel messages only. Clock, active sensing and the rest of the
// system messages (0xF0 and up) run by themselves whenever a device is plugged in.
constexpr bool midiMeansPlaying (unsigned char status) noexcept { return status >= 0x80 && status < 0xF0; }

// Backup file name (without extension) of project `stem` saved at a date/time: "Night Drive (2026-10-16 19.50.03)".
// Sorting these names sorts them by time.
std::string backupName (const std::string& stem, int year, int month, int day, int hour, int minute, int second);
// True when `name` (without extension) is a backup of `stem` made by backupName, or the plain "stem" of older versions.
bool isBackupOf (const std::string& name, const std::string& stem);
// The backups of `stem` among `names` that go when only the `keep` newest are kept (oldest first).
std::vector<std::string> backupsToRemove (const std::vector<std::string>& names, const std::string& stem, int keep);

// --- undo levels (General page) ---------------------------------------------------------------------------------
constexpr int defaultUndoLevels = 100;
int clampUndoLevels (int levels); // 10..1000

// --- audio (Audio page) -----------------------------------------------------------------------------------------
// The latency one buffer adds, in milliseconds.
double bufferLatencyMs (int bufferSamples, double sampleRate);

// The buffer a fresh install starts with (REA round 87): about 10.7 ms (512 samples at 44.1/48 kHz, 1024 at 88.2/96 kHz)
// so heavy projects do not crackle out of the box. The smallest offered size at or above that; the current size if it
// is already larger; the largest offered one if none reaches it. 0 when nothing is offered.
int safeBufferSize (const std::vector<int>& available, int current, double sampleRate);

// What kind of driver a JUCE device type name is (REA round 97). Windows offers three WASAPI modes:
//  shared        - other programs keep their sound; Windows mixes every stream at its engine period (10 ms on most
//                  devices), so a smaller buffer cannot lower the latency, it only adds bursts;
//  lowLatency    - shared, but asks Windows for a shorter engine period (IAudioClient3); only drivers that support it
//                  go below 10 ms (many USB class-driver devices stay at 480 samples);
//  exclusive     - LYNX alone on the device (other programs go silent); the device's own minimum period (often 3 ms).
enum class DriverKind
{
    wasapiShared,
    wasapiLowLatency,
    wasapiExclusive,
    directSound,
    asio,
    lynxAsio, // LYNX ASIO loaded by LYNX itself, without registration (REA round 106)
    coreAudio, // macOS
    alsa,      // Linux
    jack,      // Linux (JACK, or PipeWire through pipewire-jack)
    pipewire,  // Linux: LYNX's native PipeWire client (round 161)
    other
};
DriverKind driverKind (const std::string& typeName);

// The buffer sizes worth offering for a device of that kind. In classic shared mode the sizes below the engine period
// `devicePeriod` (the device's default buffer) are dropped: Windows still mixes in whole periods, so they would not
// lower the latency and only risk clicks. Other kinds (low-latency mode lists real engine periods): `offered` unchanged.
std::vector<int> usableBufferSizes (DriverKind kind, const std::vector<int>& offered, int devicePeriod);

// After dropouts on a Windows shared-mode or DirectSound device (round 160): the ASIO driver worth suggesting, from the
// ASIO type's device names. The interface's own driver first (e.g. "SSL ASIO Driver 1"), then LYNX ASIO, then any;
// wrappers (ASIO4ALL, FL Studio ASIO, Generic Low Latency) only when nothing else is there. Empty when the current
// type already is ASIO / exclusive / not Windows, or no ASIO driver exists.
std::string suggestedAsioDriver (const std::string& currentTypeName, const std::vector<std::string>& asioDevices);

// --- Linux audio (round 161) ------------------------------------------------------------------------------------
// The driver type a first start opens on Linux, from the types with whether they found devices: PipeWire (LYNX's own
// client), then JACK (a running server), then ALSA, then whatever has devices. Empty when nothing has devices.
std::string preferredLinuxDriver (const std::vector<std::pair<std::string, bool>>& typesWithDevices);

// PipeWire's node.latency request for a buffer: "256/48000".
std::string pipewireLatency (int frames, int sampleRate);

// Round 197a (research row 11): the names LYNX's PipeWire streams show in pavucontrol / qpwgraph / Helvum. node.name stays "LYNX"
// always (saved pw-link / qpwgraph patchbays find LYNX:output_FL as before); with a project name, node.description becomes
// "LYNX SHARE – <project>" ("... (input)" for the input) and media.name "<project>" / "<project> (input)". Without one: exactly
// 0.1.35.1's "LYNX" / "LYNX (input)" and "LYNX output" / "LYNX input".
struct PipeWireNames
{
    std::string description, mediaName;
};
PipeWireNames pipewireNames (const std::string& project, bool playback);

// A readable channel name for a PipeWire audio position: "FL" -> "Left", "FR" -> "Right", "MONO" -> "Mono",
// "AUX3" -> "Aux 4", "RL" -> "Rear left"...; unknown positions stay as they are; empty -> "Channel <index + 1>".
std::string pipewireChannelName (const std::string& position, int index);

// The node name in a "default.audio.sink"-style metadata value ({"name":"alsa_output.pci-0000_00_1f.3.analog-stereo"}).
// Empty when there is none.
std::string pipewireDefaultName (const std::string& json);

// Device names as the device list shows them: each description once; a repeated one gets " (2)", " (3)"...
std::vector<std::string> uniqueDeviceNames (const std::vector<std::string>& descriptions);

// --- MIDI (MIDI page) -------------------------------------------------------------------------------------------
// How a played note's velocity reaches the instrument.
enum class VelocityCurve
{
    linear, // as played
    soft,   // light playing sounds louder
    hard,   // needs harder playing
    fixed   // every note at full velocity
};
float mapVelocity (float velocity, VelocityCurve curve) noexcept; // 0..1 -> 0..1 (0 stays 0: a note-off)

// Round 190ao (pain point 12; LYNX's own: FL's wrapper has no velocity setting, its MIDI group is the ports, release
// velocity, pitch bend range, MOD X aftertouch and All Notes Off [DATA Fruity Wrapper DFM, REA round 149 C7]): a hosted
// instrument's own answer to the notes played into it from MIDI devices (PluginRef::velocityMode / fixedVelocity).
// Mode 0 follows the MIDI settings' curve (the default: nothing changes); 1…4 is the plugin's own curve
// (VelocityCurve + 1), where Fixed plays every note at `fixedVelocity` (1…127), not at full velocity.
constexpr int pluginVelocityFollow = 0;
constexpr int pluginVelocityFixed = (int) VelocityCurve::fixed + 1;
constexpr int defaultFixedVelocity = 100; // (FL's default note velocity, 100 of 127)
constexpr int clampPluginVelocityMode (int mode) noexcept { return mode < 0 || mode > pluginVelocityFixed ? pluginVelocityFollow : mode; }
constexpr int clampFixedVelocity (int velocity) noexcept { return velocity < 1 ? 1 : velocity > 127 ? 127 : velocity; }
float mapPluginVelocity (float velocity, int mode, int fixedVelocity, VelocityCurve global) noexcept; // (0 stays 0)

struct MidiInputPrefs
{
    std::string name;     // the device name (as the system shows it)
    bool enabled = true;  // new devices are on
    int midiChannel = 0;  // 0 = any (omni), 1..16 = only that channel
    int target = -1;      // -1 = the selected channels of the Channel Rack, else that Channel Rack channel (0-based)
    // "Controller type" (round 190aw, core/ControllerProfile.h): "" = detect a profile by the port name,
    // "generic" = a generic controller (no profile), else a profile's id
    std::string controller;
    // MPE (issue #108, core/Mpe.h; a LYNX addition): the device is an MPE controller — lower zone, master channel 1,
    // `mpeMembers` member channels from 2 up, per-note pitch bend over `mpeBendRange` semitones. The MIDI channel
    // filter above does not apply then.
    bool mpe = false;
    int mpeMembers = 15;
    int mpeBendRange = 48;
    // FL's input "Port" (Options > MIDI, InPortSel "Unique / feedback port number", -1...255, none by default; round
    // 190bt): a controller link made with a port number follows only the devices with that port
    int port = -1;

    bool operator== (const MidiInputPrefs&) const = default;
};

// A MIDI controller link kept in the settings, for every project (FL's "global" links of the Mapping\Generic
// folder, made with a parameter's "Override global link...", form TMIDIInputForm_Generic "Global link settings";
// REA round 146). A project's own link of the same target or controller wins.
struct GlobalLink
{
    int cc = 0, channel = -1;                // channel -1 = any
    int kind = 0, index = 0, slot = 0, param = 0; // the AutomationTarget (kind = its enum value)
    // FL's "Global link settings" (form TMIDIInputForm_Generic; round 190bt), as MidiLink has them
    int port = -1;
    std::string formula;
    bool smooth = false;
    int smoothing = 469;
    int mode = 0; // FL's "Mode" (round 190cs; linkformula::LinkMode)
    // the Mapping Browser's Min / Max (round 190hp: a mapping of the MIDI Map Mode made global keeps its range)
    float min = 0.0f, max = 1.0f;
    int encoding = 0; // round 190zb: as MidiLink::encoding (written on its own "linkenc=" line, only when not 0)
    bool hasSettings() const noexcept { return port >= 0 || ! formula.empty() || smooth || smoothing != 469 || mode != 0; }
    bool operator== (const GlobalLink&) const = default;
};

// A MIDI mapping of the Clip-launch layout's MIDI Map Mode kept in the settings, for every project (round 190hp, slice
// B9 of the 0.1.28 pain report; LYNX's own: the reference DAW keeps its mappings with each set, which users complain
// about). Made with the Mapping Browser's "In every project (LYNX)". Only targets that exist in any project: the
// transport switches, Stop all clips and a scene's launch button (it acts while the project has that scene). A
// project's own mapping of the same MIDI control wins. Parameter mappings become FL's global links (GlobalLink).
struct GlobalMapping
{
    int channel = -1, number = -1, port = -1; // as RemoteMapping (number: a controller 0..127 or a key 256 + n)
    int action = 0;                           // RemoteAction (its enum value)
    int scene = -1;                           // sceneLaunch
    bool operator== (const GlobalMapping&) const = default;
};

// An output device (FL's Options › MIDI "Output" panel, REA round 165f): master sync and all-notes-off.
struct MidiOutputPrefs
{
    std::string name;          // the device name
    bool masterSync = false;   // "Send master sync"
    std::string syncType = "clock"; // midisync::syncTypeKey: MIDI clock + SPP, or an MTC rate
    int offsetMs = 0;          // "Master sync offset (milliseconds)", -1000…1000 (later = positive)
    bool allNotesOff = false;  // "Send all notes off" on init and after an export
    // FL's output "Port" (Options › MIDI › Output, OutPortSel "Output port number", none by default; round 190jl): the
    // MIDI Out channels (and plugin wrapper output ports) on this port send their notes, controllers, program / bank
    // changes, pitch bend and aftertouch to this device
    int port = -1;

    bool operator== (const MidiOutputPrefs&) const = default;
};

struct MidiPrefs
{
    std::vector<MidiInputPrefs> inputs; // the devices the user changed (others use the defaults)
    std::vector<MidiOutputPrefs> outputs; // the output devices the user changed
    std::string clockInput;             // "External clock sync": the input LYNX follows ("" = off)
    int clockOffsetMs = 0;              // "External sync offset (milliseconds)", -1000…1000
    std::vector<GlobalLink> globalLinks;
    std::vector<GlobalMapping> globalMappings; // (round 190hp)
    VelocityCurve velocity = VelocityCurve::linear;
    bool pickup = false;                // a controller takes over a parameter only once it reaches its value
    // Round 190zb (LYNX extras from Ableton Live, audit F-midiLearn:3.0:7fed7d; off by default, Settings › LYNX extras):
    // with Pickup on, Live's "Value Scaling" takeover instead of waiting (valueScalingUpdate); and MIDI learn watching the
    // learned controller for 14-bit pairs and endless encoders (core/MidiLearnDetect.h). Written only when on.
    bool valueScaling = false;
    bool learnDetect = false;
    // Round 190zb (audit F-midiLearn:4.5:a0b90c): FL's "Link note on velocity to" mapping curve (the "Edit mapping curve"
    // button, FL's "Note on velocity mapping" window; core/VelocityMap.h). Empty = FL's default straight line.
    std::vector<std::array<float, 3>> velocityMap; // points (x, y, tension), x rising from 0 to 1
    // FL's "Foot pedal controls note off" (KbHoldSupportBox, on; round 187a): LYNX holds the notes on CC 64 (sustain)
    // and CC 66 (sostenuto); off, the pedal goes to the plugins as a controller
    bool footPedalNoteOff = true;
    // Round 193a (issue #497): play, stop, record, rewind, forward and locate by MIDI Machine Control, from every input that is
    // on (core/ControllerSession.h). On by default; written only when off
    bool machineControl = true;
    // FL's Options › "Enable MIDI remote control" (round 190zp-a, audit C-toolbar row mainmenu_toolbar-0157; built by
    // round 190zx): FL's manual: "If unchecked, you will not be able to use MIDI remote control in FL Studio, but the
    // device you use for remote control will be released for use in other applications": off, every MIDI input of the
    // MIDI settings is closed (planMidiInputs), each input's own Enabled stays as it was, so on opens them again. On by
    // default (FL's); written only when off
    bool remoteControl = true;
    // FL's Options › MIDI "Song marker jump (MIDI channel)": a note on this channel (1..16; 0 = off) jumps the song to
    // a marker (note 0 = the first marker...) instead of playing
    int songMarkerJumpChannel = 0;
    // FL's "MIDI channel used for playlist live mode" (round 165m): notes on this channel (1…16, 0 = off) launch the
    // Playlist's performance clips while Performance mode is on (core/Performance.h, perf::MidiMapping)
    int performanceChannel = 0;
    // "Use a game controller" (round 184a, S16): the first XInput pad plays the transport and is linkable like a
    // MIDI controller (core/GamepadMap.h); off by default
    bool gamepad = false;
    // Ableton Link (round 190gl, engine/AbletonLink.h): LYNX in the Link session (its control-bar toggle) and the
    // reference DAW's Settings › Link "Start Stop Sync" (off by default, as there). Kept with the MIDI sync settings:
    // like the reference DAW's, they belong to the app, not to a project.
    bool link = false;
    bool linkStartStopSync = false;
    // Issue #474 (round 190xm, Linux): the raw MIDI ports added by hand ("hw:1,0", core/RawMidi.h), and whether the raw
    // ports are listed even when ALSA's sequencer exists (off: only when it is missing, as on Armbian's kernel)
    std::vector<std::string> rawInputs;
    bool rawAlways = false;

    // The settings of a device (the defaults when it was never changed).
    MidiInputPrefs input (const std::string& name) const;
    void setInput (const MidiInputPrefs& input);
    MidiOutputPrefs output (const std::string& name) const;
    void setOutput (const MidiOutputPrefs& output);
    // The port an output device sends on (round 190jl): its own, else FL's default — the port of the input that is the
    // same device (the same name, or its paired name: controller::pairedOutput; REA midiout190jl, FLEngine 0x117cdb0 /
    // 0xfd9430: an output takes the matching input's port, a saved port ≥ 0 wins). −1 = none.
    int outputPort (const std::string& name) const;
    int inheritedOutputPort (const std::string& name) const; // (the matching input's port alone)

    // Should a message on MIDI channel `channel` (1..16) from `device` be played?
    bool accepts (const std::string& device, int channel) const;

    std::string toText() const;
    static MidiPrefs fromText (const std::string& text);

    bool operator== (const MidiPrefs&) const = default;
};

// What to do with the MIDI input devices at a periodic check (issue #4: a controller that was not ready when LYNX
// started, or that came back after a reconnection, stayed silent until it was turned off and on in Settings).
struct MidiPort
{
    std::string id;   // the system's identifier
    std::string name; // the name MidiPrefs uses
};

struct MidiInputPlan
{
    std::vector<std::string> open;   // wanted and not open (it appeared, or opening failed before): open it
    std::vector<std::string> reopen; // open, but it disappeared since the last check and came back: close and open again
    std::vector<std::string> close;  // open but turned off in the settings
    // Round 190gh (B8, hot-plug): open but no longer listed (unplugged while open): its handle is closed at once, so
    // nothing waits on a device that is gone; it opens again (`open`) when it is plugged back in
    std::vector<std::string> gone;
    bool operator== (const MidiInputPlan&) const = default;
};

// Round 190gh (B8, hot-plug): what changed between two device lists (inputs and outputs together). `added` / `removed`
// are names (a device with an input and an output is named once); a device that came back under another identifier
// (plugged into another USB port) is in neither, but `changed` is set, so its ports are opened again.
struct MidiDeviceChange
{
    std::vector<std::string> added, removed;
    bool changed = false; // any identifier or name differs
    bool operator== (const MidiDeviceChange&) const = default;
};
MidiDeviceChange diffMidiDevices (const std::vector<MidiPort>& before, const std::vector<MidiPort>& after);

// `available` = the devices now; `previous` = the identifiers available at the last check; `openIds` = the ones open
// (including ones that are no longer available: they go to `gone`).
MidiInputPlan planMidiInputs (const MidiPrefs& prefs, const std::vector<MidiPort>& available,
                              const std::vector<std::string>& previous, const std::vector<std::string>& openIds);

// Takeover ("pickup") of a parameter by a hardware controller: the controller changes the parameter only once its
// value reaches the parameter's (moving past it in either direction, or landing within `tolerance`), so a knob that
// sits elsewhere doesn't make the parameter jump. `previous` is the controller's last value (< 0 = none yet).
bool pickupReached (float parameter, float previous, float incoming, float tolerance = 1.5f / 127.0f) noexcept;

// One controller-to-parameter link under takeover: once caught, the controller keeps the parameter until something
// else moves the parameter away from what the controller set (then it has to reach it again).
struct PickupState
{
    bool caught = false;
    float lastController = -1.0f; // the controller's last value
    float lastSet = -1.0f;        // what the controller last set the parameter to
};
// Returns whether `incoming` should be applied to a parameter now at `parameter`.
bool pickupUpdate (PickupState& state, float parameter, float incoming, float tolerance = 1.5f / 127.0f) noexcept;
// Round 190zb (LYNX extra, Ableton Live's "Value Scaling" takeover, its manual "Takeover Mode"): a controller out of step
// with the parameter moves it in the same direction, scaled so that both reach the end of the range together; once they
// meet, the controller drives the parameter directly (until something else moves it). Returns the value to set, or
// nothing (the controller's first message only tells where it is).
std::optional<float> valueScalingUpdate (PickupState& state, float parameter, float incoming, float tolerance = 1.5f / 127.0f) noexcept;

// --- plugin manager ---------------------------------------------------------------------------------------------
enum class PluginStatus
{
    ok,
    failed,     // the scan couldn't load it (it crashed, hung or isn't a plugin): skipped by later scans
    missingFile, // listed, but its file is gone
    notVerified  // round 190zb_c: found by a fast scan (FL's "Verify plugins" off), not examined yet: not in the plugin lists
};

struct PluginRow
{
    std::string name, vendor, format, category, file, id;
    bool instrument = false;
    PluginStatus status = PluginStatus::ok;
    bool favourite = false;
    std::string bits = {}; // FL's Bits column (Windows, round 176a): "64", "32" or "32+64"
    bool separate = false; // round 190gg (LYNX-own): on the "always run in a separate process" list
    bool crashedBefore = false; // round 192a: in a separate process because it crashed or stopped responding here before
    bool knownToCrash = false;  // round 192a: in a separate process because it is on LYNX's own list of crash-prone plugins
    bool hidden = false;   // round 190qi (LYNX-own): left out of the plugin lists (core/PluginPicks.h)
};

enum class PluginFilter { all, instruments, effects, favourites, failed, hidden };
enum class PluginSort { name, vendor, format, type, status };

// The rows to show (indices into `rows`): those passing `filter` whose name, vendor, format, category or file
// contain every word of `query` (case-insensitive), sorted by `sort` (then by name).
std::vector<int> visiblePlugins (const std::vector<PluginRow>& rows, const std::string& query, PluginFilter filter,
                                 PluginSort sort, bool descending = false);

// Favourite plugins: one identifier per line.
std::set<std::string> parseFavourites (const std::string& text);
std::string formatFavourites (const std::set<std::string>& ids);

// Plugin names the user gave (FL's renamed Plugin database entries, issue #11): "key<TAB>name" per line. The key is
// the plugin's identifier string, or "lynx:fx:<name>" / "lynx:gen:<name>" for LYNX's built-in ones. A name that
// starts with a character no other entry starts with ("1_Limiter") is picked by typing it in the slot menus.
std::map<std::string, std::string> parsePluginNames (const std::string& text);
std::string formatPluginNames (const std::map<std::string, std::string>& names);

// Type-ahead in a menu of `labels` (FL's menus): the one label starting with `typed` (case-insensitive, a renamed
// plugin's "1_" digit or letter); -1 when none or several do.
int uniqueTypeAhead (const std::vector<std::string>& labels, char typed);
// FL's letter keys in an open plugin menu (issue #64): the next item after `current` (-1 = none highlighted) whose
// label starts with `typed` (case-insensitive, leading spaces skipped), wrapping around past the end; only items
// that can be highlighted (`selectable`, e.g. not headings or separators) count. -1 when none starts with it.
// Pressing "e" again moves on to the next one (EQ, then Effector...); nothing is picked until Enter.
int nextTypeAhead (const std::vector<std::string>& labels, const std::vector<bool>& selectable, int current, char typed);
} // namespace lynx::prefs
