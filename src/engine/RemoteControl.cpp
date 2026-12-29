#if defined(_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <winsock2.h>
#endif

#include "engine/RemoteControl.h"
#include "engine/SafeText.h"
#include "engine/SafeJson.h" // round 190wx: depth-checked JSON (G-1)
#include "engine/AudioEngine.h"
#include "engine/RemotePluginControl.h"
#include "engine/RemotePlaylistControl.h"
#include "engine/RemoteInstrumentControl.h"
#include "engine/RemotePatternControl.h"
#include "engine/RemoteJsonLimits.h"
#include "engine/RemoteAuthentication.h"
#include "core/SessionIds.h"
#include "engine/RemoteError.h"
#include "engine/RemoteFileSecurity.h"
#include "engine/RemoteProjectControl.h"
#include "engine/RemoteNotes.h"
#include "engine/McpPresence.h"
#include "platform/Paths.h"
#include "ui/I18n.h" // (round 197d: the action row's words for replaced notes)
#include <deque>

#include <algorithm>
#include <iterator>
#include <tuple>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>
#include <juce_events/juce_events.h>

#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
 #include <cerrno>
 #include <fcntl.h>
 #include <sys/socket.h>
 #include <sys/stat.h>
 #include <unistd.h>
#endif

namespace lynx
{
namespace
{
constexpr std::size_t maxMessage = 1024 * 1024;
constexpr std::size_t maxHandshake = 1024;
constexpr const char* protocol = "lynx-control/1";
constexpr int mcpConnectionsPerSecond = 30; // (round 196m: the MCP listener's limit; the bridge itself keeps below it)
using Field = std::pair<const char*, juce::var>;

juce::var object (std::initializer_list<Field> fields)
{
    auto* result = new juce::DynamicObject();
    for (const auto& [name, value] : fields)
        result->setProperty (name, value);
    return result;
}

juce::String text (const std::string& value) { return lynx::utf8text::toJuce (value); }
juce::var success (juce::var result) { return object ({ { "ok", true }, { "result", std::move (result) } }); }
juce::var failure (const juce::String& error, const juce::String& code = "invalid", bool uncertain = false)
{
    return object ({ { "ok", false }, { "error", error }, { "code", code }, { "uncertain", uncertain } });
}

[[noreturn]] void invalid (const juce::String& why) { throw std::runtime_error (why.toStdString()); }

double number (const juce::var& args, const char* field, double low, double high)
{
    const auto& value = args[field];
    if (! (value.isInt() || value.isInt64() || value.isDouble()))
        invalid (juce::String (field) + " must be a number");
    const auto n = (double) value;
    if (! std::isfinite (n) || n < low || n > high)
        invalid (juce::String (field) + " is outside its allowed range");
    return n;
}

juce::int64 integer (const juce::var& args, const char* field, juce::int64 low, juce::int64 high)
{
    const auto n = number (args, field, (double) low, (double) high);
    if (std::floor (n) != n)
        invalid (juce::String (field) + " must be an integer");
    return (juce::int64) n;
}

bool boolean (const juce::var& args, const char* field)
{
    if (! args[field].isBool())
        invalid (juce::String (field) + " must be true or false");
    return (bool) args[field];
}

int indexFor (const juce::var& args, std::size_t size)
{
    if (size == 0)
        invalid ("The requested collection is empty");
    return (int) integer (args, "index", 0, (juce::int64) size - 1);
}

using remote_files::randomToken;
using remote_files::writeDiscovery;

// round 190np: the --demo view operations (message thread only)
juce::StringArray& extensionOperations()
{
    static juce::StringArray ops;
    return ops;
}
RemoteControl::Extension& extensionHandler()
{
    static RemoteControl::Extension handler;
    return handler;
}

} // namespace

// Round 196m: what the MCP strip says LYNX just did for the AI client (LYNX's wording, from the operation and its result)
juce::String mcpActionText (const Song& song, const juce::String& op, const juce::var& args, const juce::var& result)
{
    const auto patternName = [&song] (const juce::var& index) {
        const auto i = (int) index;
        return i >= 0 && i < (int) song.patterns.size() ? text (song.patterns[(std::size_t) i].name) : juce::String ("Pattern");
    };
    const auto channelName = [&song] (const juce::var& index) {
        const auto i = (int) index;
        return i >= 0 && i < (int) song.channels.size() ? text (song.channels[(std::size_t) i].name) : juce::String ("channel");
    };
    if (op == "tempo.set") return "Tempo set to " + juce::String ((double) result["bpm"], 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " BPM";
    if (op == "pattern.replace_notes")
    {
        // round 197d: what changed, not only the new total ("68 notes" read as 68 changed when 4 were added)
        const auto name = patternName (result["index"]);
        const auto added = juce::String ((int) result["added"]), removed = juce::String ((int) result["removed"]);
        const auto all = juce::String ((int) result["noteCount"]);
        if ((int) result["added"] > 0 && (int) result["removed"] > 0)
            return tr ("Notes of {0}: {1} added, {2} removed, {3} in all", { name, added, removed, all });
        if ((int) result["added"] > 0)
            return tr ("Notes of {0}: {1} added, {2} in all", { name, added, all });
        if ((int) result["removed"] > 0)
            return tr ("Notes of {0}: {1} removed, {2} in all", { name, removed, all });
        return tr ("Notes of {0} changed ({1} in all)", { name, all });
    }
    if (op == "pattern.create") return "Pattern added: " + result["name"].toString();
    if (op == "pattern.set") return "Pattern changed: " + result["name"].toString();
    if (op == "channel.set") return "Channel changed: " + channelName (result["index"]);
    if (op == "mixer.set") return "Mixer track " + juce::String ((int) result["index"]) + " changed";
    if (op == "channel.create") return "Channel added: " + result["name"].toString();
    if (op == "instrument.replace") return "Instrument replaced: " + result["name"].toString();
    if (op == "plugin.parameters_set") return juce::String ((int) result["changed"]) + " plugin parameters changed";
    if (op == "effect.load") return "Effect added on mixer track " + juce::String ((int) args["mixerIndex"]);
    if (op == "effect.remove") return "Effect removed from mixer track " + juce::String ((int) args["mixerIndex"]);
    if (op == "playlist.edit") return "Playlist changed";
    if (op == "transport.play") return "Playback started";
    if (op == "transport.stop") return "Playback stopped";
    if (op == "history.undo") return (bool) result["changed"] ? "Undone" : juce::String();
    if (op == "history.redo") return (bool) result["changed"] ? "Redone" : juce::String();
    if (op == "export.dialog") return "Export window opened";
    return {};
}

const juce::StringArray& RemoteControl::mcpOperations()
{
    static const juce::StringArray ops { "api.describe", "status", "client.hello", "session.inspect", "pattern.notes", "plugin.inspect",
                                         "effect.catalog", "instrument.catalog", "playlist.inspect", "tempo.set", "mixer.set", "channel.set",
                                         "channel.create", "instrument.replace", "pattern.create", "pattern.set", "pattern.replace_notes",
                                         "plugin.parameters_set", "effect.load", "effect.remove", "playlist.edit", "transport.play",
                                         "transport.stop", "history.undo", "history.redo" };
    return ops;
}

juce::File RemoteControl::mcpDiscoveryFile() { return platform::settingsFile ("control/mcp.json"); }

void RemoteControl::setExtension (juce::StringArray operations, Extension handler)
{
    extensionOperations() = std::move (operations);
    extensionHandler() = std::move (handler);
}

struct RemoteControl::Impl final : juce::Thread
{
    struct State
    {
        State (AudioEngine& e, std::function<juce::String()> name, std::function<juce::String()> path, Kind k, bool p = true)
            : engine (e), projectName (std::move (name)), projectPath (std::move (path)), controlEpoch (randomToken()), projectControl (e), kind (k),
              presence (p && k == Kind::mcp) {}
        AudioEngine& engine;
        std::function<juce::String()> projectName, projectPath;
        // Public boot identity, generated independently of the private authentication token.
        const juce::String controlEpoch;
        std::atomic<bool> active { true };
        RemoteProjectControl projectControl;
        const Kind kind; // (round 196m)
        const bool presence; // (round 196m: the MCP listener fills the strip's state; the in-process LocalMcp does not)

        // one operation on the message thread, answered as the listener answers (success / failure with the identity triple)
        juce::var run (const juce::String& op, const juce::var& args, const std::function<bool()>& cancelled)
        {
            if (presence) // (round 196m: an authenticated request of the bridge = a client is there)
                mcppresence::state().lastSeenMs = juce::Time::getMillisecondCounterHiRes();
            try
            {
                auto result = dispatch (op, args, cancelled);
                if (presence)
                    if (const auto action = mcpActionText (engine.getSong(), op, args, result); action.isNotEmpty())
                    {
                        mcppresence::state().lastAction = action;
                        mcppresence::state().lastActionMs = juce::Time::getMillisecondCounterHiRes();
                    }
                if (auto* properties = result.getDynamicObject())
                {
                    observe (op);
                    if (op != "project.read" || ! properties->hasProperty ("revision"))
                        properties->setProperty ("revision", (juce::int64) engine.getSongStamp());
                    if (op != "project.read" || ! properties->hasProperty ("projectId"))
                        properties->setProperty ("projectId", text (engine.getSong().projectId));
                    properties->setProperty ("controlEpoch", controlEpoch);
                }
                return success (std::move (result));
            }
            catch (const RemoteError& e) { return failure (e.what(), e.code, e.uncertain); }
            catch (const std::exception& e) { return failure (e.what()); }
            catch (...) { return failure ("Control operation failed"); }
        }
        struct Change { std::uint64_t revision; juce::String kind; };
        std::deque<Change> changes;
        std::uint64_t observedRevision = 0;
        std::string observedProject;

        void observe (const juce::String& kind = "project")
        {
            const auto revision = engine.getSongStamp();
            const auto project = engine.getSong().projectId;
            if (observedProject != project) { changes.clear(); observedRevision = revision; observedProject = project; }
            else if (revision != observedRevision)
            {
                changes.push_back ({ revision, kind });
                while (changes.size() > 128) changes.pop_front();
                observedRevision = revision;
            }
        }

        juce::var status()
        {
            observe();
            const auto& s = engine.getSong();
            const auto& t = engine.getTransport();
            return object ({ { "project", object ({ { "id", text (s.projectId) }, { "name", projectName() },
                    { "path", projectPath ? projectPath() : juce::String() }, { "modified", engine.isModified() } }) },
                { "appVersion", JUCE_APPLICATION_VERSION_STRING }, { "bpm", s.bpm }, { "beatsPerBar", s.beatsPerBar },
                { "beatUnit", s.beatUnit }, { "barTicks", (juce::int64) s.barTicks() }, { "playing", t.playing.load() }, { "recording", engine.isRecording() },
                { "songMode", s.mode == PlayMode::song }, { "positionTicks", t.positionTicks.load() }, { "ppq", ppq },
                { "currentPattern", s.currentPattern }, { "channelCount", (int) s.channels.size() },
                { "patternCount", (int) s.patterns.size() }, { "canUndo", engine.canUndo() }, { "canRedo", engine.canRedo() },
                { "historyError", engine.getRemoteHistoryError() },
                { "capabilities", object ({ { "pluginParameters", true }, { "effects", true }, { "playlist", true },
                    { "instruments", true }, { "patterns", true }, { "projectDocument", true }, { "projectTransactions", true },
                    { "deviceStateHash", true }, { "changePolling", true } }) } });
        }

        juce::var inspect()
        {
            const auto& s = engine.getSong();
            const auto& t = engine.getTransport();
            if (s.channels.size() + s.mixer.size() + s.patterns.size() + s.playlist.size() > 4096)
                throw RemoteError ("limit", "Session overview exceeds 4096 objects; use bounded project.read pages");
            juce::Array<juce::var> channels, mixer, patterns, playlist;
            for (std::size_t i = 0; i < s.channels.size(); ++i)
            {
                const auto& c = s.channels[i];
                const auto instrument = c.instrument == InstrumentKind::plugin ? text (c.plugin.name)
                    : c.instrument == InstrumentKind::sampler ? juce::String ("sampler")
                    : c.instrument == InstrumentKind::audioClip ? juce::String ("audioClip")
                    : juce::String ("native:") + juce::String ((int) c.instrument);
                channels.add (object ({ { "index", (int) i }, { "channelId", text (uids::toHex (c.uid)) }, { "name", text (c.name) }, { "instrument", instrument },
                                       { "volume", c.volume }, { "pan", c.pan }, { "muted", c.muted }, { "mixer", c.mixerTrack } }));
            }
            for (std::size_t i = 0; i < s.mixer.size(); ++i)
            {
                const auto& m = s.mixer[i];
                mixer.add (object ({ { "index", (int) i }, { "name", text (m.name) }, { "volume", m.volume },
                                    { "pan", m.pan }, { "muted", m.muted }, { "solo", m.solo } }));
            }
            for (std::size_t i = 0; i < s.patterns.size(); ++i)
                patterns.add (object ({ { "index", (int) i }, { "patternId", text (uids::toHex (s.patterns[i].uid)) }, { "name", text (s.patterns[i].name) },
                                       { "lengthTicks", (juce::int64) s.patterns[i].setLength() }, // (round 190uf)
                                       { "effectiveLengthTicks", (juce::int64) s.patterns[i].effectiveLength (s.meter()) },
                                       { "colour", (juce::int64) s.patterns[i].colour },
                                       { "noteCount", (int) s.patterns[i].notes.size() } }));
            for (std::size_t i = 0; i < s.playlist.size(); ++i)
            {
                const auto& c = s.playlist[i];
                playlist.add (object ({ { "index", (int) i }, { "clipId", text (uids::toHex (c.uid)) }, { "kind", (int) c.kind }, { "pattern", c.pattern },
                                       { "track", c.track }, { "channel", c.channel }, { "automation", c.automation },
                                       { "start", (juce::int64) c.start }, { "length", (juce::int64) c.length },
                                       { "offset", (juce::int64) c.offset }, { "muted", c.muted } }));
            }
            return object ({ { "project", object ({ { "name", projectName() }, { "id", text (s.projectId) },
                                                              { "path", projectPath ? projectPath() : juce::String() }, { "modified", engine.isModified() } }) },
                            { "controlEpoch", controlEpoch }, { "appVersion", JUCE_APPLICATION_VERSION_STRING },
                            { "bpm", s.bpm }, { "beatsPerBar", s.beatsPerBar }, { "beatUnit", s.beatUnit },
                            { "barTicks", (juce::int64) s.barTicks() }, { "playing", t.playing.load() }, { "recording", engine.isRecording() },
                            { "songMode", s.mode == PlayMode::song }, { "positionTicks", t.positionTicks.load() },
                            { "ppq", ppq }, { "channels", channels }, { "mixer", mixer }, { "patterns", patterns },
                            { "currentPattern", s.currentPattern }, { "playlist", playlist },
                            { "capabilities", status()["capabilities"] },
                            { "canUndo", engine.canUndo() }, { "canRedo", engine.canRedo() },
                            { "revision", (juce::int64) engine.getSongStamp() } });
        }

        juce::var dispatch (const juce::String& op, const juce::var& args, const std::function<bool()>& cancelled)
        {
            jassert (juce::MessageManager::getInstance()->isThisTheMessageThread());
            const auto& s = engine.getSong();
            observe();
            // round 196m: the MCP listener takes only its own list (no raw document, never the --demo view operations)
            if (kind == Kind::mcp && ! mcpOperations().contains (op))
                invalid ("Unsupported operation: " + op);
            if (op == "status") return status();
            if (op == "client.hello" && kind == Kind::mcp)
            {
                const auto* fields = args.getDynamicObject();
                for (const auto& p : fields->getProperties())
                    if (p.name.toString() != "name" && p.name.toString() != "version")
                        invalid ("client.hello takes only name and version");
                if (! args["name"].isString() || args["name"].toString().length() > 256
                    || (args.hasProperty ("version") && (! args["version"].isString() || args["version"].toString().length() > 64)))
                    invalid ("client.hello needs a name of at most 256 characters");
                const auto name = mcppresence::cleanName (args["name"].toString());
                if (presence) // (not the in-process LocalMcp)
                    mcppresence::state().client = name;
                return object ({ { "client", name } });
            }
            if (kind == Kind::remoteApi && extensionHandler() && extensionOperations().contains (op)) // (round 190np: --demo)
                return extensionHandler() (op, args);
            if (op == "device.state") return object ({ { "deviceStateHash", engine.remoteDeviceStateHash() } });
            if (op == "changes")
            {
                const auto from = (std::uint64_t) integer (args, "fromRevision", 0, 9007199254740991LL);
                const auto limit = args.hasProperty ("limit") ? (int) integer (args, "limit", 1, 128) : 128;
                juce::Array<juce::var> entries;
                for (const auto& change : changes)
                    if (change.revision > from && entries.size() < limit)
                        entries.add (object ({ { "revision", (juce::int64) change.revision }, { "kind", change.kind } }));
                return object ({ { "changes", entries }, { "fromRevision", (juce::int64) from },
                    { "gap", from != engine.getSongStamp() && (changes.empty() || from < changes.front().revision - 1) },
                    { "hasMore", ! changes.empty() && ! entries.isEmpty() && (juce::int64) entries.getLast()["revision"] < (juce::int64) changes.back().revision } });
            }
            if (op == "api.describe")
                return object ({ { "protocol", protocol }, { "apiVersion", 1 }, { "projectFormat", "lynx-json/1" },
                    { "maxRequestBytes", (int) maxMessage }, { "maxResponseBytes", (int) maxMessage },
                    { "authentication", "hmac-sha256-mutual" }, { "capabilities", status()["capabilities"] },
                    { "operations", juce::var ([this] {
                          if (kind == Kind::mcp)
                              return mcpOperations();
                          juce::StringArray ops { "api.describe", "status", "changes", "session.inspect", "device.state", "project.read", "project.edit", "pattern.create", "pattern.clone", "pattern.set", "pattern.notes", "plugin.inspect", "effect.catalog", "instrument.catalog", "playlist.inspect", "tempo.set", "mixer.set", "channel.set", "channel.create", "instrument.replace", "pattern.replace_notes", "plugin.parameters_set", "effect.load", "effect.remove", "playlist.edit", "transport.play", "transport.stop", "history.undo", "history.redo" };
                          if (extensionHandler())
                              ops.addArray (extensionOperations()); // (round 190np: --demo)
                          return ops;
                      }()) } });
            if (op == "project.read") return projectControl.dispatch (op, args, cancelled);
            if (op == "session.inspect")
                return inspect();
            if (op == "pattern.notes")
            {
                const auto index = indexFor (args, s.patterns.size());
                const auto& source = s.patterns[(std::size_t) index].notes;
                const auto total = (juce::int64) source.size();
                const auto offset = args.hasProperty ("offset") ? integer (args, "offset", 0, 1000000000) : 0;
                const auto limit = args.hasProperty ("limit") ? integer (args, "limit", 1, 256) : 256;
                juce::Array<juce::var> notes;
                for (auto i = offset; i < total && i - offset < limit; ++i)
                    notes.add (remote_notes::toValue (source[(std::size_t) i]));
                auto result = object ({ { "index", index }, { "notes", notes }, { "offset", offset }, { "totalNotes", total },
                                        { "revision", (juce::int64) engine.getSongStamp() } });
                if (offset < total && total - offset > limit) result.getDynamicObject()->setProperty ("nextOffset", offset + limit);
                return result;
            }
            if (op == "plugin.inspect" || op == "effect.catalog")
                return dispatchRemotePlugin (engine, op, args, cancelled);
            if (op == "instrument.catalog")
                return dispatchRemoteInstrument (engine, op, args, cancelled);
            if (op == "playlist.inspect")
                return dispatchRemotePlaylist (engine, op, args, cancelled);

            // An authenticated emergency stop must work even when the project or
            // revision has changed since Remote's last observation.
            if (op == "transport.stop")
            {
                engine.stop();
                return object ({ { "playing", false } });
            }

            if (op != "transport.play" && op != "transport.stop" && op != "tempo.set" && op != "mixer.set"
                && op != "channel.set" && op != "pattern.replace_notes" && op != "history.undo" && op != "history.redo"
                && ! isRemotePluginOperation (op) && ! isRemotePlaylistOperation (op) && ! isRemoteInstrumentOperation (op)
                && ! isRemoteProjectOperation (op) && ! isRemotePatternOperation (op))
                invalid ("Unsupported operation: " + op);

            // Every mutation is bound to the project and revision Remote actually observed. This also protects shared
            // history: an intervening producer edit must never become a delayed agent undo's target.
            if (! args["expectedProjectId"].isString() || s.projectId.empty()
                || args["expectedProjectId"].toString() != text (s.projectId))
                throw RemoteError ("changed", "Project changed or expectedProjectId is missing; inspect the session again");
            if (! args["expectedEpoch"].isString() || args["expectedEpoch"].toString() != controlEpoch)
                throw RemoteError ("changed", "LYNX control restarted or expectedEpoch is missing; inspect the session again");
            const auto& revision = args["expectedRevision"];
            if (! (revision.isInt() || revision.isInt64()) || (juce::int64) revision < 0
                || (std::uint64_t) (juce::int64) revision != engine.getSongStamp())
                throw RemoteError ("changed", "Project changed since it was read or expectedRevision is missing; inspect the session again");
            if (engine.isRecording())
                throw RemoteError ("busy", "Stop recording before changing the project through remote control");
            // round 190zo-D: a project is opening behind the progress panel: an edit would go to the project it replaces
            // (Play is remembered and starts the new project once it is in)
            if (engine.isOpeningProject() && op != "transport.play")
                throw RemoteError ("busy", "A project is opening; try again once it has loaded");
            if (juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
                throw RemoteError ("busy", "Finish the current mouse gesture before remote editing or history changes");
            if (args.hasProperty ("expectedDeviceStateHash") && (op == "history.undo" || op == "history.redo"))
                if (! args["expectedDeviceStateHash"].isString() || args["expectedDeviceStateHash"].toString() != engine.remoteDeviceStateHash())
                    throw RemoteError ("changed", "A device changed since the observed history fence; undo was refused");
            if (isRemoteProjectOperation (op)) return projectControl.dispatch (op, args, cancelled);
            if (isRemotePluginOperation (op))
                return dispatchRemotePlugin (engine, op, args, cancelled);
            if (isRemoteInstrumentOperation (op))
                return dispatchRemoteInstrument (engine, op, args, cancelled);
            if (isRemotePatternOperation (op))
                return dispatchRemotePattern (engine, op, args, cancelled);
            if (isRemotePlaylistOperation (op))
                return dispatchRemotePlaylist (engine, op, args, cancelled);

            if (op == "transport.play")
            {
                engine.startPlayback();
                return object ({ { "playing", engine.getTransport().playing.load() } });
            }
            if (op == "tempo.set")
            {
                const auto bpm = number (args, "bpm", minTempo, maxTempo);
                if (bpm != s.bpm)
                    engine.editSongRemoteTransaction ([bpm] (Song& song) { song.bpm = bpm; }, cancelled);
                return object ({ { "bpm", engine.getSong().bpm } });
            }
            if (op == "mixer.set" || op == "channel.set")
            {
                const auto isMixer = op == "mixer.set";
                const auto index = indexFor (args, isMixer ? s.mixer.size() : s.channels.size());
                const auto volume = args.hasProperty ("volume");
                const auto pan = args.hasProperty ("pan");
                const auto muted = args.hasProperty ("muted");
                const auto solo = args.hasProperty ("solo");
                if (! volume && ! pan && ! muted && ! solo)
                    invalid ("Supply at least one control to change");
                if (solo && ! isMixer)
                    invalid ("channel.set does not support solo");
                const auto v = volume ? (float) number (args, "volume", 0, 1) : 0.0f;
                const auto p = pan ? (float) number (args, "pan", -1, 1) : 0.0f;
                const auto m = muted ? boolean (args, "muted") : false;
                const auto so = solo ? boolean (args, "solo") : false;
                const auto change = [=] (Song& song) {
                    if (isMixer)
                    {
                        auto& track = song.mixer[(std::size_t) index];
                        if (volume) track.volume = v;
                        if (pan) track.pan = p;
                        if (muted) track.muted = m;
                        if (solo) track.solo = so;
                    }
                    else
                    {
                        auto& channel = song.channels[(std::size_t) index];
                        if (volume) channel.volume = v;
                        if (pan) channel.pan = p;
                        if (muted) channel.muted = m;
                    }
                };
                engine.editSongRemoteTransaction (change, cancelled);
                return object ({ { "index", index }, { "changed", true } });
            }
            if (op == "pattern.replace_notes")
            {
                if (engine.getTransport().playing.load())
                    invalid ("Stop playback before replacing pattern notes");
                const auto index = indexFor (args, s.patterns.size());
                const auto* input = args["notes"].getArray();
                if (input == nullptr || input->size() > 10000)
                    invalid ("notes must be an array of at most 10000 notes");
                std::vector<Note> notes;
                notes.reserve ((std::size_t) input->size());
                for (const auto& value : *input)
                    notes.push_back (remote_notes::fromValue (value, s.channels.size()));
                const auto count = (int) notes.size();
                // round 197d: how many notes the replacement adds and removes (same start, length, channel and key =
                // the same note; a note only played louder or panned counts as neither), for the action row's words
                int added = 0, removed = 0;
                {
                    using Id = std::tuple<std::int64_t, std::int64_t, int, int>;
                    const auto ids = [] (const std::vector<Note>& list) {
                        std::vector<Id> out;
                        out.reserve (list.size());
                        for (const auto& n : list)
                            out.emplace_back (n.start, n.length, n.channel, n.key);
                        std::sort (out.begin(), out.end());
                        return out;
                    };
                    const auto before = ids (s.patterns[(std::size_t) index].notes), after = ids (notes);
                    std::vector<Id> diff;
                    std::set_difference (after.begin(), after.end(), before.begin(), before.end(), std::back_inserter (diff));
                    added = (int) diff.size();
                    diff.clear();
                    std::set_difference (before.begin(), before.end(), after.begin(), after.end(), std::back_inserter (diff));
                    removed = (int) diff.size();
                }
                engine.editSongRemoteTransaction ([index, notes = std::move (notes)] (Song& song) {
                    auto& pattern = song.patterns[(std::size_t) index];
                    pattern.notes = notes;
                    pattern.sortNotes();
                }, cancelled);
                return object ({ { "index", index }, { "noteCount", count }, { "added", added }, { "removed", removed } });
            }
            if (op == "history.undo" || op == "history.redo")
            {
                if (engine.getTransport().playing.load())
                    invalid ("Stop playback before changing history");
                const auto undo = op == "history.undo";
                const auto available = undo ? engine.canUndo() : engine.canRedo();
                if (available)
                {
                    if (undo) engine.undoRemoteControl (cancelled); else engine.redoRemoteControl (cancelled);
                }
                return object ({ { "changed", available }, { "canUndo", engine.canUndo() }, { "canRedo", engine.canRedo() } });
            }
            invalid ("Unsupported operation: " + op);
        }
    };

    struct Work
    {
        juce::String op;
        juce::var args, response;
        juce::WaitableEvent finished;
        std::atomic<bool> cancelled { false };
    };

    Impl (AudioEngine& engine, std::function<juce::String()> name, std::function<juce::String()> path, juce::File file, Kind kind)
        : juce::Thread (kind == Kind::mcp ? "LYNX MCP" : "LYNX Remote Control"),
          state (std::make_shared<State> (engine, std::move (name), std::move (path), kind)),
          discovery (std::move (file)), token (randomToken())
    {
        if (! listener.createListener (0, "127.0.0.1"))
            invalid ("Cannot create the remote-control loopback listener");
#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
        const auto listenerFd = listener.getRawSocketHandle();
        const auto listenerFlags = ::fcntl (listenerFd, F_GETFL, 0);
        if (listenerFlags < 0 || ::fcntl (listenerFd, F_SETFL, listenerFlags | O_NONBLOCK) != 0)
            invalid ("Cannot make the remote listener nonblocking");
#elif JUCE_WINDOWS
        u_long mode = 1;
        if (::ioctlsocket ((SOCKET) listener.getRawSocketHandle(), FIONBIO, &mode) != 0)
            invalid ("Cannot make the remote listener nonblocking");
#endif
        juce::int64 pid = 0;
#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
        pid = (juce::int64) ::getpid();
#elif JUCE_WINDOWS
        pid = (juce::int64) GetCurrentProcessId();
#endif
        // round 190zx (190zs decision 9): the record is written (fsync + rename) at the start of the API's own thread,
        // not on the message thread; the folder / file checks stay here, so a refused folder still stops the API at once
        remote_files::checkDiscoveryTarget (discovery);
        discoveryJson = juce::JSON::toString (object ({
            { "protocol", protocol }, { "host", "127.0.0.1" }, { "port", listener.getBoundPort() },
            { "token", token }, { "pid", pid }, { "appVersion", JUCE_APPLICATION_VERSION_STRING } }), true);
        startThread();
    }

    ~Impl() override
    {
        if (state->kind == Kind::mcp && juce::MessageManager::getInstance()->isThisTheMessageThread())
            mcppresence::forget(); // (round 196m: the strip stops saying a client is connected)
        state->active = false;
        signalThreadShouldExit();
        stopThread (3500);
        listener.close();
        // A second custom LYNX may have replaced this file; never remove its record.
        try
        {
            remote_files::removeDiscoveryIfOwned (discovery, token);
        }
        catch (...) {}
    }

    juce::var request (std::string_view bytes)
    {
        // Validate the wire bytes before JUCE's permissive UTF-8 conversion can
        // reinterpret an overlong encoding as a structural JSON delimiter.
        if (! remote_json::withinNestingLimit (bytes))
            return failure ("Request is invalid UTF-8 or exceeds the JSON nesting limit");
        const auto json = juce::String::fromUTF8 (bytes.data(), (int) bytes.size());
        juce::var input;
        if (lynx::safejson::parse (json, input).failed() || input.getDynamicObject() == nullptr)
            return failure ("Invalid JSON request");
        if (input.getDynamicObject()->getProperties().size() != 2 || input.hasProperty ("token"))
            return failure ("Authenticated requests require only op and args");
        if (! input["op"].isString() || input["op"].toString().length() > 100
            || input["args"].getDynamicObject() == nullptr)
            return failure ("Request needs an operation string and an args object");
        auto work = std::make_shared<Work>();
        work->op = input["op"].toString();
        work->args = input["args"];
        const std::weak_ptr<State> weak = state;
        if (! juce::MessageManager::callAsync ([weak, work] {
            const auto shared = weak.lock();
            if (shared == nullptr || ! shared->active || work->cancelled)
                return;
            work->response = shared->run (work->op, work->args, [weak, work] {
                const auto owner = weak.lock();
                return owner == nullptr || ! owner->active || work->cancelled.load();
            });
            work->finished.signal();
        }))
            return failure ("The LYNX message loop is unavailable");
        const auto longOperation = work->op == "plugin.parameters_set" || work->op == "effect.load"
                                || work->op == "history.undo" || work->op == "history.redo"
                                || work->op == "channel.create" || work->op == "instrument.replace"
                                || work->op == "project.read" || work->op == "project.edit" || work->op == "device.state"
                                || work->op == "playlist.edit"
                                || isRemotePatternOperation (work->op);
        const auto deadline = juce::Time::getMillisecondCounterHiRes() + (longOperation ? 60000.0 : 5000.0);
        while (state->active && ! threadShouldExit() && juce::Time::getMillisecondCounterHiRes() < deadline)
            if (work->finished.wait (50))
                return work->response;
        work->cancelled = true;
        const auto readOnly = work->op == "status" || work->op == "changes" || work->op == "api.describe" || work->op == "device.state"
            || work->op == "session.inspect" || work->op == "project.read" || work->op == "pattern.notes"
            || work->op == "plugin.inspect" || work->op == "effect.catalog" || work->op == "instrument.catalog" || work->op == "playlist.inspect";
        return failure (readOnly ? "LYNX read timed out; retry after checking the application"
                                : "LYNX did not answer in time; the change may have run. Inspect the session before retrying",
                        readOnly ? "failed" : "uncertain", ! readOnly);
    }

    bool readLine (juce::StreamingSocket& socket, std::string& pending, std::string& line,
                   std::size_t limit, double deadline)
    {
        while (state->active && ! threadShouldExit() && juce::Time::getMillisecondCounterHiRes() < deadline)
        {
            if (const auto newline = pending.find ('\n'); newline != std::string::npos)
            {
                if (newline > limit) return false;
                line = pending.substr (0, newline);
                pending.erase (0, newline + 1);
                return true;
            }
            if (pending.size() > limit) return false;
            if (socket.waitUntilReady (true, 50) <= 0) continue;
            char chunk[4096];
            const auto amount = (int) std::min<std::size_t> (sizeof (chunk), limit + 1 - pending.size());
            const auto count = socket.read (chunk, amount, false);
            if (count <= 0) return false;
            pending.append (chunk, (std::size_t) count);
        }
        return false;
    }

    bool writeFrame (juce::StreamingSocket& socket, const juce::var& value, std::size_t limit, double deadline)
    {
        auto output = juce::JSON::toString (value, true).toStdString();
        if (output.size() > limit) return false;
        output += '\n';
        std::size_t sent = 0;
        while (sent < output.size() && state->active && ! threadShouldExit()
               && juce::Time::getMillisecondCounterHiRes() < deadline)
        {
            if (socket.waitUntilReady (false, 50) <= 0) continue;
            const auto amount = (int) std::min<std::size_t> (16384, output.size() - sent);
#if JUCE_LINUX
            const auto count = ::send (socket.getRawSocketHandle(), output.data() + sent, (std::size_t) amount, MSG_NOSIGNAL);
#else
            const auto count = socket.write (output.data() + sent, amount);
#endif
            if (count <= 0) return false;
            sent += (std::size_t) count;
        }
        return sent == output.size();
    }

    bool authenticate (juce::StreamingSocket& socket, std::string& pending)
    {
        const auto deadline = juce::Time::getMillisecondCounterHiRes() + 2000.0;
        std::string line;
        if (! readLine (socket, pending, line, maxHandshake, deadline)
            || ! remote_json::withinNestingLimit (line, 8)) return false;
        juce::var hello;
        if (lynx::safejson::parse (juce::String::fromUTF8 (line.data(), (int) line.size()), hello).failed()
            || hello.getDynamicObject() == nullptr || hello.getDynamicObject()->getProperties().size() != 3
            || hello["type"].toString() != "hello" || hello["protocol"].toString() != protocol
            || ! hello["nonce"].isString() || ! remote_auth::isLowerHex (hello["nonce"].toString().toStdString(), 32))
            return false;
        const auto clientNonce = hello["nonce"].toString().toStdString();
        const auto serverNonce = randomToken().substring (0, 32).toStdString();
        const auto key = token.toStdString();
        const auto challenge = object ({ { "type", "challenge" }, { "protocol", protocol },
                                        { "nonce", text (serverNonce) }, { "proof", text (remote_auth::proof (key, "server", clientNonce, serverNonce)) } });
        if (! writeFrame (socket, challenge, maxHandshake, deadline)
            || ! readLine (socket, pending, line, maxHandshake, deadline)
            || ! remote_json::withinNestingLimit (line, 8)) return false;
        juce::var auth;
        if (lynx::safejson::parse (juce::String::fromUTF8 (line.data(), (int) line.size()), auth).failed()
            || auth.getDynamicObject() == nullptr || auth.getDynamicObject()->getProperties().size() != 2
            || auth["type"].toString() != "auth" || ! auth["proof"].isString()) return false;
        const auto supplied = auth["proof"].toString().toStdString();
        if (! remote_auth::isLowerHex (supplied, 64)
            || ! remote_auth::constantTimeEqual (supplied, remote_auth::proof (key, "client", clientNonce, serverNonce))) return false;
        return writeFrame (socket, object ({ { "type", "ready" }, { "protocol", protocol } }), maxHandshake, deadline);
    }

    void connection (juce::StreamingSocket& socket)
    {
#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
        const auto fd = socket.getRawSocketHandle();
        const auto flags = ::fcntl (fd, F_GETFL, 0);
        if (flags < 0 || ::fcntl (fd, F_SETFL, flags | O_NONBLOCK) != 0) return;
#if JUCE_MAC || JUCE_BSD
        const int noSigPipe = 1;
        if (::setsockopt (fd, SOL_SOCKET, SO_NOSIGPIPE, &noSigPipe, sizeof (noSigPipe)) != 0) return;
#endif
#elif JUCE_WINDOWS
        u_long mode = 1;
        if (::ioctlsocket ((SOCKET) socket.getRawSocketHandle(), FIONBIO, &mode) != 0) return;
#endif
        std::string pending;
        if (! authenticate (socket, pending))
        {
            writeFrame (socket, failure ("Authentication failed; lynx-control/1 mutual authentication is required"),
                        maxHandshake, juce::Time::getMillisecondCounterHiRes() + 500.0);
            return;
        }
        std::string line;
        auto response = readLine (socket, pending, line, maxMessage, juce::Time::getMillisecondCounterHiRes() + 2000.0)
            ? request (line)
            : failure ("Authenticated request exceeded its byte or time limit");
        if (juce::JSON::toString (response, true).getNumBytesAsUTF8() > maxMessage)
            response = failure ("Response exceeds 1 MiB; request a smaller collection");
        writeFrame (socket, response, maxMessage, juce::Time::getMillisecondCounterHiRes() + 2000.0);
    }

    void run() override
    {
        try
        {
            writeDiscovery (discovery, discoveryJson);
        }
        catch (const std::exception& e)
        {
            juce::Logger::writeToLog ("LYNX Remote Control did not start: " + juce::String (e.what()));
            state->active = false;
            return;
        }
        catch (...)
        {
            state->active = false;
            return;
        }
        std::deque<double> recent; // (round 196m: the MCP listener's connections in the last second)
        while (state->active && ! threadShouldExit())
        {
            if (listener.waitUntilReady (true, 100) <= 0)
                continue;
            std::unique_ptr<juce::StreamingSocket> socket (listener.waitForNextConnection());
            if (socket == nullptr)
                continue;
            if (state->kind == Kind::mcp)
            {
                const auto now = juce::Time::getMillisecondCounterHiRes();
                while (! recent.empty() && now - recent.front() > 1000.0) recent.pop_front();
                if (recent.size() >= (std::size_t) mcpConnectionsPerSecond)
                {
                    try { writeFrame (*socket, failure ("Too many requests; try again in a moment", "limit"), maxHandshake, now + 200.0); }
                    catch (...) {}
                    continue;
                }
                recent.push_back (now);
            }
            try { connection (*socket); }
            catch (...) { /* A malformed connection must not stop the DAW. */ }
        }
    }

    std::shared_ptr<State> state;
    juce::StreamingSocket listener;
    juce::File discovery;
    juce::String token;
    juce::String discoveryJson; // (round 190zx: written by run())
};

// --- round 196m: the in-process MCP dispatch (round 197d's in-app assistant) -------------------------------------------------
struct RemoteControl::LocalMcp::Impl
{
    std::shared_ptr<RemoteControl::Impl::State> state;
    juce::StringArray actions;
};
RemoteControl::LocalMcp::LocalMcp (std::unique_ptr<Impl> value) : impl (std::move (value)) {}
RemoteControl::LocalMcp::~LocalMcp() = default;

juce::var RemoteControl::LocalMcp::call (const juce::String& op, const juce::var& args)
{
    jassert (juce::MessageManager::getInstance()->isThisTheMessageThread());
    if (op.isEmpty() || op.length() > 100 || args.getDynamicObject() == nullptr)
        return failure ("Request needs an operation string and an args object");
    auto answer = impl->state->run (op, args, [] { return false; });
    if ((bool) answer["ok"])
        if (const auto action = mcpActionText (impl->state->engine.getSong(), op, args, answer["result"]); action.isNotEmpty())
            impl->actions.add (action);
    return answer;
}

juce::StringArray RemoteControl::LocalMcp::takeActions()
{
    auto taken = std::move (impl->actions);
    impl->actions.clear();
    return taken;
}

std::unique_ptr<RemoteControl::LocalMcp> RemoteControl::localMcp (AudioEngine& engine, std::function<juce::String()> name,
                                                                  std::function<juce::String()> projectPath)
{
    auto inner = std::make_unique<LocalMcp::Impl>();
    inner->state = std::make_shared<Impl::State> (engine, std::move (name), std::move (projectPath), Kind::mcp, false);
    return std::unique_ptr<LocalMcp> (new LocalMcp (std::move (inner)));
}

RemoteControl::RemoteControl (std::unique_ptr<Impl> value) : impl (std::move (value)) {}
RemoteControl::~RemoteControl() = default;

bool RemoteControl::active() const noexcept { return impl != nullptr && impl->state->active.load(); }
juce::File RemoteControl::discoveryFile() const { return impl != nullptr ? impl->discovery : juce::File(); }

std::unique_ptr<RemoteControl> RemoteControl::create (AudioEngine& engine, bool enabled, std::function<juce::String()> name,
                                                    std::function<juce::String()> projectPath, Kind kind)
{
    if (! enabled) return {};
    if (kind == Kind::mcp)
        try
        {
            return std::unique_ptr<RemoteControl> (new RemoteControl (std::make_unique<Impl> (engine, std::move (name), std::move (projectPath),
                                                                                             mcpDiscoveryFile(), kind)));
        }
        catch (const std::exception& e)
        {
            juce::Logger::writeToLog ("LYNX MCP did not start: " + juce::String (e.what()));
            return {};
        }
    const auto override = juce::SystemStats::getEnvironmentVariable ("LYNX_CONTROL_DISCOVERY", {});
    try
    {
        if (override.isNotEmpty() && ! juce::File::isAbsolutePath (override))
            invalid ("LYNX_CONTROL_DISCOVERY must be an absolute path");
        const auto file = override.isEmpty() ? platform::settingsFile ("control/connection.json") : juce::File (override);
        return std::unique_ptr<RemoteControl> (new RemoteControl (std::make_unique<Impl> (engine, std::move (name), std::move (projectPath), file, kind)));
    }
    catch (const std::exception& e)
    {
        juce::Logger::writeToLog ("LYNX Remote Control did not start: " + juce::String (e.what()));
        return {};
    }
}
} // namespace lynx
