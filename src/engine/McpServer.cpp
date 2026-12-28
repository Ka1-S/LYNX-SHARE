#if defined(_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <winsock2.h>
#endif

#include "engine/McpServer.h"
#include "engine/McpPresence.h"
#include "engine/RemoteAuthentication.h"
#include "engine/RemoteControl.h"
#include "engine/RemoteFileSecurity.h"
#include "engine/RemoteJsonLimits.h"
#include "engine/SafeJson.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <limits>
#include <map>
#include <set>
#include <thread>
#include <vector>

#if JUCE_WINDOWS
 #include <windows.h>
#else
 #include <csignal>
 #include <cerrno>
 #include <fcntl.h>
 #include <signal.h>
 #include <sys/select.h>
 #include <sys/wait.h>
 #include <unistd.h>
#endif

namespace lynx::mcp
{
namespace
{
constexpr int ppqTicks = 960; // LYNX's timebase (core/Song.h ppq)
constexpr const char* serverName = "lynx-share";
constexpr std::size_t maxLine = 4u * 1024u * 1024u;
constexpr const char* notReachable =
    "LYNX SHARE is not reachable. Start LYNX SHARE on this computer and turn on Settings > General > Remote control > "
    "\"Let AI assistants on this PC control LYNX (MCP)\".";

using Field = std::pair<const char*, juce::var>;
juce::var object (std::initializer_list<Field> fields)
{
    auto* result = new juce::DynamicObject();
    for (const auto& [key, value] : fields)
        result->setProperty (key, value);
    return result;
}
void put (juce::var& target, const juce::Identifier& key, const juce::var& value)
{
    if (auto* o = target.getDynamicObject()) o->setProperty (key, value);
}
juce::var list (juce::Array<juce::var> items) { return juce::var (std::move (items)); }

// a tool execution error: the text goes back to the model with isError (it can fix its arguments and retry)
struct ToolError : std::runtime_error
{
    using std::runtime_error::runtime_error;
};
// a JSON-RPC error
struct RpcError : std::runtime_error
{
    RpcError (int c, const juce::String& message, juce::var d = {}) : std::runtime_error (message.toStdString()), code (c), data (std::move (d)) {}
    int code;
    juce::var data;
};
[[noreturn]] void toolError (const juce::String& why) { throw ToolError (why.toStdString()); }

bool isNumber (const juce::var& v) { return v.isInt() || v.isInt64() || v.isDouble(); }

// --- arguments --------------------------------------------------------------------------------------------------------------
struct Args
{
    const juce::var& v;
    bool has (const char* key) const { return v.hasProperty (key) && ! v[key].isVoid(); }
    double num (const char* key, double lo, double hi) const
    {
        const auto& x = v[key];
        if (! isNumber (x)) toolError (juce::String (key) + " must be a number");
        const auto n = (double) x;
        if (! std::isfinite (n) || n < lo || n > hi)
            toolError (juce::String (key) + " must be between " + juce::String (lo) + " and " + juce::String (hi));
        return n;
    }
    double num (const char* key, double lo, double hi, double fallback) const { return has (key) ? num (key, lo, hi) : fallback; }
    int integer (const char* key, int lo, int hi) const
    {
        const auto n = num (key, lo, hi);
        if (std::floor (n) != n) toolError (juce::String (key) + " must be a whole number");
        return (int) n;
    }
    int integer (const char* key, int lo, int hi, int fallback) const { return has (key) ? integer (key, lo, hi) : fallback; }
    juce::String string (const char* key, int maxLength) const
    {
        if (! v[key].isString()) toolError (juce::String (key) + " must be text");
        const auto s = v[key].toString();
        if (s.isEmpty() || s.length() > maxLength) toolError (juce::String (key) + " must have 1 to " + juce::String (maxLength) + " characters");
        return s;
    }
    bool boolean (const char* key) const
    {
        if (! v[key].isBool()) toolError (juce::String (key) + " must be true or false");
        return (bool) v[key];
    }
};

juce::int64 ticks (double beats) { return (juce::int64) std::llround (beats * ppqTicks); }
double beats (const juce::var& ticksValue) { return std::round ((double) ticksValue / ppqTicks * 1000000.0) / 1000000.0; }

// --- talking to LYNX --------------------------------------------------------------------------------------------------------
struct Guards
{
    juce::var projectId, epoch, revision;
};

struct Lynx
{
    const Remote& remote;

    juce::var op (const juce::String& name, const juce::var& args, bool isUndo = false) const
    {
        juce::var answer;
        try
        {
            answer = remote (name, args);
        }
        catch (const Unreachable& e)
        {
            toolError (juce::String (notReachable) + " (" + juce::String (e.what()) + ")");
        }
        if ((bool) answer["ok"])
            return answer["result"];
        const auto code = answer["code"].toString();
        const auto message = answer["error"].toString().substring (0, 600);
        if ((bool) answer["uncertain"] || code == "uncertain")
            toolError ("LYNX did not confirm this in time; the change may have been made. Read the project again before "
                       "deciding; do not simply repeat it. (" + message + ")");
        if (code == "changed")
            toolError (isUndo ? "Nothing was undone or redone: the newest step in LYNX's history is not that change (the project "
                                "changed since). (" + message + ")"
                              : "The project changed in LYNX since it was read; nothing was changed. Read it again and retry. (" + message + ")");
        if (code == "limit") toolError ("LYNX refused: a limit was reached. " + message);
        if (code == "busy") toolError ("LYNX is busy: " + message);
        toolError ("LYNX refused: " + message);
    }
    Guards guards() const
    {
        const auto s = op ("status", object ({}));
        return { s["projectId"], s["controlEpoch"], s["revision"] };
    }
    static juce::var guarded (juce::var args, const Guards& g)
    {
        put (args, "expectedProjectId", g.projectId);
        put (args, "expectedEpoch", g.epoch);
        put (args, "expectedRevision", g.revision);
        return args;
    }
    // one write: the fresh guards, the operation, and what to tell the model about undo
    juce::var write (const juce::String& name, juce::var args) const
    {
        auto result = op (name, guarded (std::move (args), guards()));
        put (result, "undo", "One undo step in LYNX: Ctrl+Z there, or undo_change with revision " + result["revision"].toString() + ".");
        return result;
    }
    // every note of a pattern (pages of 256), all from one revision
    std::pair<juce::Array<juce::var>, juce::var> allNotes (int pattern) const
    {
        juce::Array<juce::var> notes;
        juce::var revision;
        juce::int64 offset = 0;
        for (int page = 0; page < 64; ++page)
        {
            const auto r = op ("pattern.notes", object ({ { "index", pattern }, { "offset", offset }, { "limit", 256 } }));
            if (page == 0) revision = r["revision"];
            else if (r["revision"] != revision) toolError ("The project changed while its notes were read; try again");
            if (const auto* got = r["notes"].getArray()) notes.addArray (*got);
            if (! r.hasProperty ("nextOffset")) return { notes, revision };
            offset = (juce::int64) r["nextOffset"];
        }
        toolError ("The pattern has too many notes to edit here");
    }
};

juce::var noteForModel (const juce::var& n, int index)
{
    return object ({ { "index", index }, { "key", n["key"] }, { "start", beats (n["start"]) }, { "length", beats (n["length"]) },
                     { "velocity", n["velocity"] }, { "channel", n["channel"] }, { "pan", n["pan"] }, { "muted", n["muted"] } });
}

// --- the tools ----------------------------------------------------------------------------------------------------------------
struct Tool
{
    const char* name;
    const char* title;
    const char* description;
    const char* schema; // JSON Schema of the arguments (strict)
    bool readOnly, destructive, idempotent, writes;
    std::function<juce::var (const Lynx&, const Args&)> run;
};

const char* const noArgs = R"({"type":"object","properties":{},"additionalProperties":false})";
const char* const targetSchema =
    R"({"type":"object","description":"A hosted instrument {kind:'instrument', channel} or a mixer effect {kind:'effect', mixerTrack, slot}","properties":{"kind":{"type":"string","enum":["instrument","effect"]},"channel":{"type":"integer","minimum":0},"mixerTrack":{"type":"integer","minimum":0},"slot":{"type":"integer","minimum":0}},"required":["kind"],"additionalProperties":false})";

juce::var pluginTarget (const juce::var& t)
{
    if (! t.isObject()) toolError ("target must be an object");
    const Args a { t };
    for (const auto& p : t.getDynamicObject()->getProperties())
        if (! juce::StringArray { "kind", "channel", "mixerTrack", "slot" }.contains (p.name.toString()))
            toolError ("target has an unknown field " + p.name.toString());
    const auto kind = a.string ("kind", 16);
    if (kind == "instrument") return object ({ { "kind", "instrument" }, { "channelIndex", a.integer ("channel", 0, 100000) } });
    if (kind == "effect")
        return object ({ { "kind", "effect" }, { "mixerIndex", a.integer ("mixerTrack", 0, 1000) }, { "effectIndex", a.integer ("slot", 0, 1000) } });
    toolError ("target.kind must be instrument or effect");
}

juce::var projectSummary (const Lynx& lynx)
{
    const auto s = lynx.op ("session.inspect", object ({}));
    juce::Array<juce::var> channels, patterns;
    if (const auto* got = s["channels"].getArray())
        for (const auto& c : *got)
            channels.add (object ({ { "index", c["index"] }, { "name", c["name"] }, { "instrument", c["instrument"] }, { "volume", c["volume"] },
                                    { "pan", c["pan"] }, { "muted", c["muted"] }, { "mixerTrack", c["mixer"] } }));
    if (const auto* got = s["patterns"].getArray())
        for (const auto& p : *got)
            patterns.add (object ({ { "index", p["index"] }, { "name", p["name"] }, { "lengthBeats", beats (p["effectiveLengthTicks"]) },
                                    { "noteCount", p["noteCount"] } }));
    const auto mixerCount = s["mixer"].getArray() != nullptr ? s["mixer"].getArray()->size() : 0;
    const auto clipCount = s["playlist"].getArray() != nullptr ? s["playlist"].getArray()->size() : 0;
    return object ({ { "project", object ({ { "name", s["project"]["name"] }, { "unsavedChanges", s["project"]["modified"] } }) },
                     { "bpm", s["bpm"] }, { "beatsPerBar", s["beatsPerBar"] }, { "beatUnit", s["beatUnit"] },
                     { "playing", s["playing"] }, { "recording", s["recording"] }, { "songMode", s["songMode"] },
                     { "positionBeats", beats (s["positionTicks"]) }, { "currentPattern", s["currentPattern"] },
                     { "channels", list (channels) }, { "patterns", list (patterns) }, { "mixerTrackCount", mixerCount },
                     { "playlistClipCount", clipCount }, { "canUndo", s["canUndo"] }, { "revision", s["revision"] } });
}

juce::var patternNotesValue (const Lynx& lynx, int pattern, int offset, int limit)
{
    const auto r = lynx.op ("pattern.notes", object ({ { "index", pattern }, { "offset", offset }, { "limit", limit } }));
    juce::Array<juce::var> notes;
    if (const auto* got = r["notes"].getArray())
        for (int i = 0; i < got->size(); ++i)
            notes.add (noteForModel ((*got)[i], offset + i));
    auto out = object ({ { "pattern", pattern }, { "notes", list (notes) }, { "offset", offset }, { "totalNotes", r["totalNotes"] },
                         { "revision", r["revision"] } });
    if (r.hasProperty ("nextOffset")) put (out, "nextOffset", r["nextOffset"]);
    return out;
}

juce::var replaceNotes (const Lynx& lynx, int pattern, const juce::Array<juce::var>& notes, const juce::var& revision)
{
    // the guards of the read the new list was made from: a change in between is refused, never merged
    auto g = lynx.guards();
    if (g.revision != revision) toolError ("The project changed while the notes were prepared; nothing was changed. Try again.");
    auto result = lynx.op ("pattern.replace_notes", Lynx::guarded (object ({ { "index", pattern }, { "notes", list (notes) } }), g));
    put (result, "undo", "One undo step in LYNX: Ctrl+Z there, or undo_change with revision " + result["revision"].toString() + ".");
    return result;
}

const std::vector<Tool>& tools()
{
    static const std::vector<Tool> all {
        { "get_project_info", "Project overview",
          "The open LYNX SHARE project: name, tempo (BPM), meter, transport, channels (Channel Rack), patterns with their note counts, "
          "and counts of mixer tracks and Playlist clips. Read this first; indexes start at 0.",
          noArgs, true, false, true, false, [] (const Lynx& l, const Args&) { return projectSummary (l); } },
        { "list_mixer_tracks", "Mixer tracks", "Mixer tracks with name, volume (0..1), pan (-1..1), mute and solo. Track 0 is the Master.",
          R"({"type":"object","properties":{"offset":{"type":"integer","minimum":0},"limit":{"type":"integer","minimum":1,"maximum":128}},"additionalProperties":false})",
          true, false, true, false,
          [] (const Lynx& l, const Args& a) {
              const auto s = l.op ("session.inspect", object ({}));
              const auto offset = a.integer ("offset", 0, 100000, 0), limit = a.integer ("limit", 1, 128, 32);
              juce::Array<juce::var> tracks;
              const auto* all = s["mixer"].getArray();
              const int total = all != nullptr ? all->size() : 0;
              for (int i = offset; i < total && i < offset + limit; ++i)
                  tracks.add ((*all)[i]);
              auto out = object ({ { "tracks", list (tracks) }, { "total", total }, { "offset", offset } });
              if (offset + limit < total) put (out, "nextOffset", offset + limit);
              return out;
          } },
        { "get_pattern_notes", "Notes of a pattern",
          "The notes of one pattern, in time order: key (MIDI 0..127, 60 = middle C), start and length in beats (quarter notes), "
          "velocity 0..1, channel, pan -1..1, muted. The index of each note is what remove_notes takes.",
          R"({"type":"object","properties":{"pattern":{"type":"integer","minimum":0},"offset":{"type":"integer","minimum":0},"limit":{"type":"integer","minimum":1,"maximum":256}},"required":["pattern"],"additionalProperties":false})",
          true, false, true, false,
          [] (const Lynx& l, const Args& a) {
              return patternNotesValue (l, a.integer ("pattern", 0, 100000), a.integer ("offset", 0, 1000000, 0), a.integer ("limit", 1, 256, 256));
          } },
        { "get_playlist", "Playlist", "The Playlist (arrangement): tracks and clips with start and length in beats.",
          R"({"type":"object","properties":{"offset":{"type":"integer","minimum":0},"limit":{"type":"integer","minimum":1,"maximum":250}},"additionalProperties":false})",
          true, false, true, false,
          [] (const Lynx& l, const Args& a) {
              const auto offset = a.integer ("offset", 0, 100000, 0), limit = a.integer ("limit", 1, 250, 100);
              const auto r = l.op ("playlist.inspect", object ({ { "offset", offset }, { "limit", limit } }));
              juce::Array<juce::var> clips, tracks;
              if (const auto* got = r["clips"].getArray())
                  for (const auto& c : *got)
                      clips.add (object ({ { "index", c["index"] }, { "clipId", c["clipId"] }, { "kind", c["kind"] }, { "pattern", c["pattern"] },
                                           { "channel", c["channel"] }, { "track", c["track"] }, { "start", beats (c["start"]) },
                                           { "length", beats (c["length"]) }, { "muted", c["muted"] } }));
              if (const auto* got = r["tracks"].getArray())
                  for (const auto& t : *got)
                      if (t["name"].toString().isNotEmpty() || tracks.size() < 16)
                          tracks.add (object ({ { "index", t["index"] }, { "name", t["name"] }, { "muted", t["muted"] } }));
              return object ({ { "clips", list (clips) }, { "totalClips", r["totalClips"] }, { "hasMore", r["hasMore"] }, { "offset", offset },
                               { "tracks", list (tracks) }, { "currentArrangement", r["currentArrangement"] } });
          } },
        { "inspect_plugin", "Plugin parameters",
          "Without target: the hosted instruments and mixer effects. With target: that device's parameters (index, name, value 0..1, "
          "displayValue). set_plugin_parameters takes these indexes.",
          R"({"type":"object","properties":{"target":TARGET,"offset":{"type":"integer","minimum":0},"limit":{"type":"integer","minimum":1,"maximum":256}},"additionalProperties":false})",
          true, false, true, false,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({});
              if (a.has ("target")) put (args, "target", pluginTarget (a.v["target"]));
              if (a.has ("offset")) put (args, "offset", a.integer ("offset", 0, 1000000));
              if (a.has ("limit")) put (args, "limit", a.integer ("limit", 1, 256));
              return l.op ("plugin.inspect", args);
          } },
        { "find_instruments", "Find instruments",
          "Instruments LYNX can add (its own and the scanned plugins), by name. add_channel and replace_instrument take instrumentId.",
          R"({"type":"object","properties":{"query":{"type":"string","maxLength":256},"offset":{"type":"integer","minimum":0},"limit":{"type":"integer","minimum":1,"maximum":100}},"additionalProperties":false})",
          true, false, true, false,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "limit", a.integer ("limit", 1, 100, 40) }, { "offset", a.integer ("offset", 0, 100000, 0) } });
              if (a.has ("query")) put (args, "query", a.v["query"].toString().substring (0, 256));
              return l.op ("instrument.catalog", args);
          } },
        { "find_effects", "Find effects", "Effects LYNX can add to a mixer track (its own and the scanned plugins). add_effect takes effectId.",
          R"({"type":"object","properties":{"query":{"type":"string","maxLength":256},"offset":{"type":"integer","minimum":0},"limit":{"type":"integer","minimum":1,"maximum":100}},"additionalProperties":false})",
          true, false, true, false,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "limit", a.integer ("limit", 1, 100, 40) }, { "offset", a.integer ("offset", 0, 100000, 0) } });
              if (a.has ("query")) put (args, "query", a.v["query"].toString().substring (0, 256));
              return l.op ("effect.catalog", args);
          } },
        { "play", "Play", "Starts playback in the current mode (Pattern or Song).", noArgs, false, false, true, true,
          [] (const Lynx& l, const Args&) { return l.op ("transport.play", Lynx::guarded (object ({}), l.guards())); } },
        { "stop", "Stop", "Stops playback and recording.", noArgs, false, false, true, true,
          [] (const Lynx& l, const Args&) { return l.op ("transport.stop", object ({})); } },
        { "set_tempo", "Set tempo", "Sets the project tempo in BPM (10..522). One undo step.",
          R"({"type":"object","properties":{"bpm":{"type":"number","minimum":10,"maximum":522}},"required":["bpm"],"additionalProperties":false})",
          false, false, true, true,
          [] (const Lynx& l, const Args& a) { return l.write ("tempo.set", object ({ { "bpm", a.num ("bpm", 10, 522) } })); } },
        { "add_notes", "Add notes",
          "Adds notes to a pattern for one channel. start and length are in beats (quarter notes; 0.25 = one step), key is MIDI "
          "0..127 (60 = middle C), velocity 0..1 (default 0.78), pan -1..1. Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"pattern":{"type":"integer","minimum":0},"channel":{"type":"integer","minimum":0},"notes":{"type":"array","minItems":1,"maxItems":2048,"items":{"type":"object","properties":{"key":{"type":"integer","minimum":0,"maximum":127},"start":{"type":"number","minimum":0},"length":{"type":"number","exclusiveMinimum":0},"velocity":{"type":"number","minimum":0,"maximum":1},"pan":{"type":"number","minimum":-1,"maximum":1}},"required":["key","start","length"],"additionalProperties":false}}},"required":["pattern","channel","notes"],"additionalProperties":false})",
          false, false, false, true,
          [] (const Lynx& l, const Args& a) {
              const auto pattern = a.integer ("pattern", 0, 100000), channel = a.integer ("channel", 0, 100000);
              const auto* input = a.v["notes"].getArray();
              if (input == nullptr || input->isEmpty() || input->size() > 2048) toolError ("notes must hold 1 to 2048 notes");
              auto [notes, revision] = l.allNotes (pattern);
              for (const auto& n : *input)
              {
                  if (! n.isObject()) toolError ("each note must be an object");
                  for (const auto& p : n.getDynamicObject()->getProperties())
                      if (! juce::StringArray { "key", "start", "length", "velocity", "pan" }.contains (p.name.toString()))
                          toolError ("a note has an unknown field " + p.name.toString());
                  const Args na { n };
                  const auto start = ticks (na.num ("start", 0, 1.0e6)), length = ticks (na.num ("length", 0.0001, 1.0e5));
                  if (length < 1) toolError ("length is too short");
                  notes.add (object ({ { "start", start }, { "length", length }, { "channel", channel }, { "key", na.integer ("key", 0, 127) },
                                       { "velocity", na.num ("velocity", 0, 1, 0.78) }, { "pan", na.num ("pan", -1, 1, 0) }, { "muted", false },
                                       { "finePitch", 0.0 }, { "slide", false }, { "porta", false }, { "release", 0.5 }, { "modX", 0.5 },
                                       { "modY", 0.5 }, { "colour", 0 }, { "group", 0 }, { "chance", 1.0 }, { "velocityRange", 0.0 },
                                       { "chanceGroup", 0 }, { "chanceOne", false },
                                       { "expression", object ({ { "pitch", list ({}) }, { "timbre", list ({}) }, { "pressure", list ({}) } }) } }));
              }
              if (notes.size() > 10000) toolError ("A pattern holds at most 10000 notes");
              auto result = replaceNotes (l, pattern, notes, revision);
              put (result, "added", input->size());
              return result;
          } },
        { "remove_notes", "Remove notes",
          "Removes notes from a pattern: by their indexes from get_pattern_notes, or all notes matching a range (fromBeat inclusive, "
          "toBeat exclusive, optional key and channel). Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"pattern":{"type":"integer","minimum":0},"indices":{"type":"array","items":{"type":"integer","minimum":0},"maxItems":10000},"fromBeat":{"type":"number","minimum":0},"toBeat":{"type":"number","minimum":0},"key":{"type":"integer","minimum":0,"maximum":127},"channel":{"type":"integer","minimum":0}},"required":["pattern"],"additionalProperties":false})",
          false, true, false, true,
          [] (const Lynx& l, const Args& a) {
              const auto pattern = a.integer ("pattern", 0, 100000);
              const bool byIndex = a.has ("indices"), byRange = a.has ("fromBeat") || a.has ("toBeat") || a.has ("key") || a.has ("channel");
              if (byIndex == byRange) toolError ("Give either indices or a range (fromBeat, toBeat, key, channel)");
              auto [notes, revision] = l.allNotes (pattern);
              std::set<int> drop;
              if (byIndex)
              {
                  if (a.v["indices"].getArray() == nullptr) toolError ("indices must be an array of note indexes");
                  for (const auto& i : *a.v["indices"].getArray())
                  {
                      if (! isNumber (i) || (double) i != std::floor ((double) i) || (int) i < 0 || (int) i >= notes.size())
                          toolError ("index " + i.toString() + " is not a note of this pattern (it has " + juce::String (notes.size()) + ")");
                      drop.insert ((int) i);
                  }
              }
              else
              {
                  const auto from = a.has ("fromBeat") ? ticks (a.num ("fromBeat", 0, 1.0e6)) : (juce::int64) 0;
                  const auto to = a.has ("toBeat") ? ticks (a.num ("toBeat", 0, 1.0e6)) : std::numeric_limits<juce::int64>::max();
                  for (int i = 0; i < notes.size(); ++i)
                  {
                      const auto& n = notes.getReference (i);
                      const auto start = (juce::int64) n["start"];
                      if (start >= from && start < to && (! a.has ("key") || (int) n["key"] == a.integer ("key", 0, 127))
                          && (! a.has ("channel") || (int) n["channel"] == a.integer ("channel", 0, 100000)))
                          drop.insert (i);
                  }
              }
              if (drop.empty()) return object ({ { "removed", 0 }, { "changed", false } });
              juce::Array<juce::var> kept;
              for (int i = 0; i < notes.size(); ++i)
                  if (drop.count (i) == 0) kept.add (notes.getReference (i));
              auto result = replaceNotes (l, pattern, kept, revision);
              put (result, "removed", (int) drop.size());
              return result;
          } },
        { "create_pattern", "New pattern", "Adds a pattern (after the last one), with an optional name and length in bars (0 = follows its notes). One undo step.",
          R"({"type":"object","properties":{"name":{"type":"string","minLength":1,"maxLength":256},"lengthBars":{"type":"integer","minimum":0,"maximum":999}},"additionalProperties":false})",
          false, false, false, true,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({});
              if (a.has ("name")) put (args, "name", a.string ("name", 256));
              if (a.has ("lengthBars"))
              {
                  const auto s = l.op ("status", object ({}));
                  put (args, "lengthTicks", (juce::int64) a.integer ("lengthBars", 0, 999) * (juce::int64) s["barTicks"]);
              }
              return l.write ("pattern.create", args);
          } },
        { "set_pattern", "Rename or resize a pattern", "Changes a pattern's name and/or its length in bars (0 = follows its notes). One undo step.",
          R"({"type":"object","properties":{"pattern":{"type":"integer","minimum":0},"name":{"type":"string","minLength":1,"maxLength":256},"lengthBars":{"type":"integer","minimum":0,"maximum":999}},"required":["pattern"],"additionalProperties":false})",
          false, false, true, true,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "index", a.integer ("pattern", 0, 100000) } });
              if (a.has ("name")) put (args, "name", a.string ("name", 256));
              if (a.has ("lengthBars"))
              {
                  const auto s = l.op ("status", object ({}));
                  put (args, "lengthTicks", (juce::int64) a.integer ("lengthBars", 0, 999) * (juce::int64) s["barTicks"]);
              }
              if (! a.has ("name") && ! a.has ("lengthBars")) toolError ("Give name, lengthBars or both");
              return l.write ("pattern.set", args);
          } },
        { "set_channel", "Channel volume, pan, mute", "Sets a Channel Rack channel's volume (0..1), pan (-1..1) and/or mute. One undo step.",
          R"({"type":"object","properties":{"channel":{"type":"integer","minimum":0},"volume":{"type":"number","minimum":0,"maximum":1},"pan":{"type":"number","minimum":-1,"maximum":1},"muted":{"type":"boolean"}},"required":["channel"],"additionalProperties":false})",
          false, false, true, true,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "index", a.integer ("channel", 0, 100000) } });
              if (a.has ("volume")) put (args, "volume", a.num ("volume", 0, 1));
              if (a.has ("pan")) put (args, "pan", a.num ("pan", -1, 1));
              if (a.has ("muted")) put (args, "muted", a.boolean ("muted"));
              return l.write ("channel.set", args);
          } },
        { "set_mixer_track", "Mixer track level", "Sets a mixer track's volume (0..1), pan (-1..1), mute and/or solo. Track 0 is the Master. One undo step.",
          R"({"type":"object","properties":{"track":{"type":"integer","minimum":0},"volume":{"type":"number","minimum":0,"maximum":1},"pan":{"type":"number","minimum":-1,"maximum":1},"muted":{"type":"boolean"},"solo":{"type":"boolean"}},"required":["track"],"additionalProperties":false})",
          false, false, true, true,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "index", a.integer ("track", 0, 1000) } });
              if (a.has ("volume")) put (args, "volume", a.num ("volume", 0, 1));
              if (a.has ("pan")) put (args, "pan", a.num ("pan", -1, 1));
              if (a.has ("muted")) put (args, "muted", a.boolean ("muted"));
              if (a.has ("solo")) put (args, "solo", a.boolean ("solo"));
              return l.write ("mixer.set", args);
          } },
        { "add_channel", "Add an instrument channel",
          "Adds a channel with an instrument from find_instruments (instrumentId), at the end of the Channel Rack unless channel is given. "
          "Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"instrumentId":{"type":"string","minLength":1,"maxLength":4096},"name":{"type":"string","minLength":1,"maxLength":256},"channel":{"type":"integer","minimum":0},"mixerTrack":{"type":"integer","minimum":0}},"required":["instrumentId"],"additionalProperties":false})",
          false, false, false, true,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "instrumentId", a.string ("instrumentId", 4096) } });
              if (a.has ("name")) put (args, "name", a.string ("name", 256));
              if (a.has ("channel")) put (args, "channelIndex", a.integer ("channel", 0, 100000));
              if (a.has ("mixerTrack")) put (args, "mixerIndex", a.integer ("mixerTrack", 0, 1000));
              return l.write ("channel.create", args);
          } },
        { "replace_instrument", "Replace a channel's instrument",
          "Replaces the instrument of a channel with one from find_instruments. Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"channel":{"type":"integer","minimum":0},"instrumentId":{"type":"string","minLength":1,"maxLength":4096},"name":{"type":"string","minLength":1,"maxLength":256}},"required":["channel","instrumentId"],"additionalProperties":false})",
          false, true, false, true,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "instrumentId", a.string ("instrumentId", 4096) }, { "channelIndex", a.integer ("channel", 0, 100000) } });
              if (a.has ("name")) put (args, "name", a.string ("name", 256));
              return l.write ("instrument.replace", args);
          } },
        { "set_plugin_parameters", "Set plugin parameters",
          "Sets parameters (index from inspect_plugin, value 0..1) of a hosted instrument or a mixer effect. Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"target":TARGET,"parameters":{"type":"array","minItems":1,"maxItems":64,"items":{"type":"object","properties":{"index":{"type":"integer","minimum":0},"value":{"type":"number","minimum":0,"maximum":1}},"required":["index","value"],"additionalProperties":false}}},"required":["target","parameters"],"additionalProperties":false})",
          false, false, true, true,
          [] (const Lynx& l, const Args& a) {
              const auto target = pluginTarget (a.v["target"]);
              const auto* input = a.v["parameters"].getArray();
              if (input == nullptr || input->isEmpty() || input->size() > 64) toolError ("parameters must hold 1 to 64 changes");
              std::map<int, double> wanted;
              for (const auto& p : *input)
              {
                  if (! p.isObject()) toolError ("each parameter must be an object");
                  const Args pa { p };
                  const auto index = pa.integer ("index", 0, 1000000);
                  if (! wanted.emplace (index, pa.num ("value", 0, 1)).second) toolError ("a parameter index may occur only once");
              }
              // the current values (the operation refuses a change made since they were read)
              std::map<int, juce::var> current;
              for (auto it = wanted.begin(); it != wanted.end();)
              {
                  const auto first = it->first;
                  const auto r = l.op ("plugin.inspect", object ({ { "target", target }, { "offset", first }, { "limit", 256 } }));
                  if (const auto* got = r["parameters"].getArray())
                      for (const auto& p : *got)
                          current[(int) p["index"]] = p["value"];
                  if (current.count (first) == 0) toolError ("Parameter " + juce::String (first) + " does not exist on this device");
                  while (it != wanted.end() && it->first < first + 256) ++it;
              }
              juce::Array<juce::var> changes;
              for (const auto& [index, value] : wanted)
              {
                  if (current.count (index) == 0) toolError ("Parameter " + juce::String (index) + " does not exist on this device");
                  changes.add (object ({ { "index", index }, { "value", value }, { "expectedValue", current[index] } }));
              }
              return l.write ("plugin.parameters_set", object ({ { "target", target }, { "parameters", list (changes) } }));
          } },
        { "add_effect", "Add an effect", "Adds an effect from find_effects (effectId) to a mixer track, at the end of its chain unless slot is given. Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"mixerTrack":{"type":"integer","minimum":0},"effectId":{"type":"string","minLength":1,"maxLength":4096},"slot":{"type":"integer","minimum":0}},"required":["mixerTrack","effectId"],"additionalProperties":false})",
          false, false, false, true,
          [] (const Lynx& l, const Args& a) {
              auto args = object ({ { "mixerIndex", a.integer ("mixerTrack", 0, 1000) }, { "effectId", a.string ("effectId", 4096) } });
              if (a.has ("slot")) put (args, "effectIndex", a.integer ("slot", 0, 1000));
              return l.write ("effect.load", args);
          } },
        { "remove_effect", "Remove an effect", "Removes the effect in a slot of a mixer track. Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"mixerTrack":{"type":"integer","minimum":0},"slot":{"type":"integer","minimum":0}},"required":["mixerTrack","slot"],"additionalProperties":false})",
          false, true, false, true,
          [] (const Lynx& l, const Args& a) {
              return l.write ("effect.remove", object ({ { "mixerIndex", a.integer ("mixerTrack", 0, 1000) }, { "effectIndex", a.integer ("slot", 0, 1000) } }));
          } },
        { "place_pattern_clip", "Place a pattern in the Playlist",
          "Puts a pattern clip on a Playlist track at a beat; length in beats (default: the pattern's length). Playback must be stopped. One undo step.",
          R"({"type":"object","properties":{"pattern":{"type":"integer","minimum":0},"track":{"type":"integer","minimum":0},"startBeat":{"type":"number","minimum":0},"lengthBeats":{"type":"number","exclusiveMinimum":0}},"required":["pattern","track","startBeat"],"additionalProperties":false})",
          false, false, false, true,
          [] (const Lynx& l, const Args& a) {
              auto edit = object ({ { "action", "add" }, { "kind", "pattern" }, { "pattern", a.integer ("pattern", 0, 100000) },
                                    { "track", a.integer ("track", 0, 499) }, { "start", ticks (a.num ("startBeat", 0, 1.0e6)) } });
              if (a.has ("lengthBeats")) put (edit, "length", std::max<juce::int64> (1, ticks (a.num ("lengthBeats", 0.0001, 1.0e6))));
              return l.write ("playlist.edit", object ({ { "edits", list ({ edit }) } }));
          } },
        { "undo_change", "Undo a change",
          "Undoes the change that returned this revision, only if it is still the newest step in LYNX's history (it never undoes "
          "something else). Playback must be stopped.",
          R"({"type":"object","properties":{"revision":{"type":"integer","minimum":0}},"required":["revision"],"additionalProperties":false})",
          false, true, false, true,
          [] (const Lynx& l, const Args& a) {
              auto g = l.guards();
              g.revision = (juce::int64) a.num ("revision", 0, 9007199254740991.0);
              return l.op ("history.undo", Lynx::guarded (object ({}), g), true);
          } },
        { "redo_change", "Redo", "Redoes the step undone by undo_change (give the revision undo_change returned), only if nothing changed since.",
          R"({"type":"object","properties":{"revision":{"type":"integer","minimum":0}},"required":["revision"],"additionalProperties":false})",
          false, false, false, true,
          [] (const Lynx& l, const Args& a) {
              auto g = l.guards();
              g.revision = (juce::int64) a.num ("revision", 0, 9007199254740991.0);
              return l.op ("history.redo", Lynx::guarded (object ({}), g), true);
          } },
    };
    return all;
}

const Tool* findTool (const juce::String& name)
{
    for (const auto& t : tools())
        if (name == t.name) return &t;
    return nullptr;
}

juce::var parseSchema (const char* text)
{
    auto json = juce::String (text).replace ("TARGET", targetSchema);
    return lynx::safejson::parse (json);
}

// the arguments against the schema's top level: no unknown names, the required ones there
void checkArguments (const Tool& tool, const juce::var& arguments)
{
    const auto schema = parseSchema (tool.schema);
    const auto* properties = schema["properties"].getDynamicObject();
    for (const auto& p : arguments.getDynamicObject()->getProperties())
        if (properties == nullptr || ! properties->hasProperty (p.name))
            toolError ("Unknown argument " + p.name.toString() + " for " + tool.name);
    if (const auto* required = schema["required"].getArray())
        for (const auto& r : *required)
            if (! arguments.hasProperty (juce::Identifier (r.toString())) || arguments[juce::Identifier (r.toString())].isVoid())
                toolError ("Missing argument " + r.toString() + " for " + tool.name);
}

juce::String instructions()
{
    return "Controls the LYNX SHARE music production app running on this computer (its open project). Call get_project_info first; "
           "indexes start at 0. Times are in beats (quarter notes), keys are MIDI numbers (60 = middle C), levels are 0..1 and pans "
           "-1..1. Every change is one undo step in LYNX (Ctrl+Z there, or undo_change with the revision a change returned). "
           "Note, pattern, instrument, effect and Playlist edits need playback stopped. If the person edits in LYNX meanwhile, a "
           "change is refused instead of overwriting theirs: read again and retry.";
}

juce::var capabilities() { return object ({ { "tools", object ({ { "listChanged", false } }) }, { "resources", object ({}) } }); }
juce::var serverInfo() { return object ({ { "name", serverName }, { "title", "LYNX SHARE" }, { "version", JUCE_APPLICATION_VERSION_STRING } }); }

juce::var errorValue (const juce::var& id, int code, const juce::String& message, const juce::var& data = {})
{
    auto error = object ({ { "code", code }, { "message", message } });
    if (! data.isVoid()) put (error, "data", data);
    return object ({ { "jsonrpc", "2.0" }, { "id", id }, { "error", error } });
}
} // namespace

// --- Server -----------------------------------------------------------------------------------------------------------------------
bool Server::Bucket::take (double now)
{
    if (at < 0) at = now;
    tokens = std::min (capacity, tokens + (now - at) / 1000.0 * perSecond);
    at = now;
    if (tokens < 1.0) return false;
    tokens -= 1.0;
    return true;
}

Server::Server (Remote r, std::function<double()> c) : remote (std::move (r)), clock (std::move (c))
{
    if (! clock) clock = [] { return juce::Time::getMillisecondCounterHiRes(); };
}

const juce::StringArray& Server::modernVersions()
{
    static const juce::StringArray v { "2026-07-28" };
    return v;
}
const juce::StringArray& Server::legacyVersions()
{
    static const juce::StringArray v { "2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05" };
    return v;
}

juce::var Server::toolList()
{
    juce::Array<juce::var> out;
    for (const auto& t : tools())
    {
        auto annotations = object ({ { "title", t.title }, { "readOnlyHint", t.readOnly }, { "openWorldHint", false } });
        if (! t.readOnly)
        {
            put (annotations, "destructiveHint", t.destructive);
            put (annotations, "idempotentHint", t.idempotent);
        }
        out.add (object ({ { "name", t.name }, { "title", t.title }, { "description", t.description }, { "inputSchema", parseSchema (t.schema) },
                           { "annotations", annotations } }));
    }
    return list (out);
}

juce::String Server::clientName() const
{
    const std::scoped_lock lock (nameLock);
    return name;
}
juce::String Server::clientVersion() const
{
    const std::scoped_lock lock (nameLock);
    return version;
}
void Server::noteClient (const juce::var& info)
{
    if (! info.isObject()) return;
    const auto n = mcppresence::cleanName (info["title"].isString() && info["title"].toString().isNotEmpty() ? info["title"].toString() : info["name"].toString());
    if (n.isEmpty()) return;
    const std::scoped_lock lock (nameLock);
    name = n;
    version = mcppresence::cleanName (info["version"].toString()).substring (0, 64);
}

juce::String Server::handle (const std::string& line)
{
    juce::var id;
    juce::var answer;
    try
    {
        if (line.size() > maxLine || ! remote_json::withinNestingLimit (line, 64))
            throw RpcError (-32700, "Parse error: the message is too large, too deep or not UTF-8");
        juce::var message;
        if (lynx::safejson::parse (juce::String::fromUTF8 (line.data(), (int) line.size()), message).failed())
            throw RpcError (-32700, "Parse error");
        if (message.isArray()) throw RpcError (-32600, "Invalid request: batches are not supported");
        if (! message.isObject() || message["jsonrpc"].toString() != "2.0" || ! message["method"].isString())
        {
            if (message.isObject() && (message.hasProperty ("result") || message.hasProperty ("error")))
                return {}; // (a response: this server sends no requests)
            throw RpcError (-32600, "Invalid request");
        }
        const auto method = message["method"].toString();
        const auto& params = message["params"];
        const bool notification = ! message.hasProperty ("id");
        if (notification)
            return {}; // notifications/initialized, notifications/cancelled (requests run one at a time, each to its end)
        id = message["id"];
        if (! (id.isString() || id.isInt() || id.isInt64() || (id.isDouble() && std::floor ((double) id) == (double) id)))
        {
            id = juce::var();
            throw RpcError (-32600, "Invalid request: the id must be a string or an integer");
        }
        if (! params.isVoid() && ! params.isObject()) throw RpcError (-32602, "Invalid params: params must be an object");

        const auto& meta = params["_meta"];
        const juce::Identifier versionKey ("io.modelcontextprotocol/protocolVersion");
        juce::var result;
        juce::String usedVersion;
        bool modern = false;
        if (meta.isObject() && meta.hasProperty (versionKey) && method != "initialize")
        {
            usedVersion = meta[versionKey].toString();
            if (! modernVersions().contains (usedVersion))
                throw RpcError (-32022, "Unsupported protocol version",
                                object ({ { "supported", juce::var (modernVersions()) }, { "requested", meta[versionKey] } }));
            if (! meta["io.modelcontextprotocol/clientCapabilities"].isObject())
                throw RpcError (-32602, "Invalid params: _meta needs io.modelcontextprotocol/clientCapabilities");
            noteClient (meta["io.modelcontextprotocol/clientInfo"]);
            modern = true;
        }
        else if (method == "initialize")
        {
            const auto requested = params["protocolVersion"].toString();
            legacyVersion = legacyVersions().contains (requested) ? requested : legacyVersions()[0];
            noteClient (params["clientInfo"]);
            result = object ({ { "protocolVersion", legacyVersion }, { "capabilities", capabilities() }, { "serverInfo", serverInfo() },
                               { "instructions", instructions() } });
            return juce::JSON::toString (object ({ { "jsonrpc", "2.0" }, { "id", id }, { "result", result } }), true);
        }
        else if (legacyVersion.isNotEmpty())
            usedVersion = legacyVersion;
        else if (method == "ping")
            return juce::JSON::toString (object ({ { "jsonrpc", "2.0" }, { "id", id }, { "result", object ({}) } }), true);
        else
            throw RpcError (-32602, "Invalid params: every request needs _meta.io.modelcontextprotocol/protocolVersion (this server "
                                    "speaks 2026-07-28, and 2025-11-25 ... 2024-11-05 after initialize)",
                            object ({ { "supported", juce::var (modernVersions()) } }));
        result = dispatch (method, params, usedVersion, modern);
        if (modern)
        {
            put (result, "resultType", "complete");
            auto resultMeta = result["_meta"].isObject() ? result["_meta"] : object ({});
            put (resultMeta, "io.modelcontextprotocol/serverInfo", serverInfo());
            put (result, "_meta", resultMeta);
        }
        answer = object ({ { "jsonrpc", "2.0" }, { "id", id }, { "result", result } });
    }
    catch (const RpcError& e)
    {
        answer = errorValue (id, e.code, e.what(), e.data);
    }
    catch (const std::exception& e)
    {
        answer = errorValue (id, -32603, juce::String ("Internal error: ") + e.what());
    }
    return juce::JSON::toString (answer, true);
}

juce::var Server::dispatch (const juce::String& method, const juce::var& params, const juce::String& version, bool modern)
{
    const auto cacheable = [modern] (juce::var r, int ttl) {
        if (modern)
        {
            put (r, "ttlMs", ttl);
            put (r, "cacheScope", "private");
        }
        return r;
    };
    if (method == "server/discover")
    {
        juce::StringArray supported (modernVersions());
        return cacheable (object ({ { "supportedVersions", juce::var (supported) }, { "capabilities", capabilities() },
                                    { "instructions", instructions() } }), 3600000);
    }
    if (method == "ping" && ! modern) return object ({});
    if (method == "tools/list") return cacheable (object ({ { "tools", toolList() } }), 3600000);
    if (method == "tools/call") return callTool (params, version);
    if (method == "resources/list")
        return cacheable (object ({ { "resources", list ({ object ({ { "uri", "lynx://project/summary" }, { "name", "project-summary" },
                                                                     { "title", "LYNX SHARE project summary" },
                                                                     { "description", "The open project: tempo, meter, channels, patterns, counts" },
                                                                     { "mimeType", "application/json" } }) }) } }), 0);
    if (method == "resources/templates/list")
        return cacheable (object ({ { "resourceTemplates", list ({ object ({ { "uriTemplate", "lynx://pattern/{index}/notes" }, { "name", "pattern-notes" },
                                                                             { "title", "Notes of a pattern" },
                                                                             { "description", "The notes of pattern {index} (from 0), times in beats" },
                                                                             { "mimeType", "application/json" } }) }) } }), 0);
    if (method == "resources/read") return cacheable (readResource (params, modern), 0);
    throw RpcError (-32601, "Method not found: " + method);
}

juce::var Server::callTool (const juce::var& params, const juce::String& version)
{
    if (! params["name"].isString()) throw RpcError (-32602, "Invalid params: tools/call needs a name");
    const auto* tool = findTool (params["name"].toString());
    if (tool == nullptr) throw RpcError (-32602, "Unknown tool: " + params["name"].toString().substring (0, 128));
    const auto arguments = params["arguments"].isVoid() ? object ({}) : params["arguments"];
    if (! arguments.isObject()) throw RpcError (-32602, "Invalid params: arguments must be an object");
    const auto structured = version != "2024-11-05" && version != "2025-03-26";
    const auto textOf = [] (const juce::String& t) { return list ({ object ({ { "type", "text" }, { "text", t } }) }); };
    try
    {
        const auto now = clock();
        if (! calls.take (now) || (tool->writes && ! writes.take (now)))
            toolError ("Too many requests to LYNX; wait a moment and try again");
        checkArguments (*tool, arguments);
        const Lynx lynx { remote };
        auto value = tool->run (lynx, Args { arguments });
        auto out = object ({ { "content", textOf (juce::JSON::toString (value, true)) }, { "isError", false } });
        if (structured) put (out, "structuredContent", value);
        return out;
    }
    catch (const ToolError& e)
    {
        return object ({ { "content", textOf (e.what()) }, { "isError", true } });
    }
}

juce::var Server::readResource (const juce::var& params, bool modern)
{
    const auto uri = params["uri"].toString();
    const auto notFound = [&] { return RpcError (modern ? -32602 : -32002, "Resource not found", object ({ { "uri", uri.substring (0, 256) } })); };
    const auto now = clock();
    if (! calls.take (now)) throw RpcError (-32603, "Too many requests to LYNX; wait a moment and try again");
    const Lynx lynx { remote };
    juce::var value;
    try
    {
        if (uri == "lynx://project/summary")
            value = projectSummary (lynx);
        else if (uri.startsWith ("lynx://pattern/") && uri.endsWith ("/notes"))
        {
            const auto middle = uri.fromFirstOccurrenceOf ("lynx://pattern/", false, false).upToLastOccurrenceOf ("/notes", false, false);
            if (middle.isEmpty() || middle.length() > 6 || ! middle.containsOnly ("0123456789")) throw notFound();
            value = patternNotesValue (lynx, middle.getIntValue(), 0, 256);
        }
        else
            throw notFound();
    }
    catch (const ToolError& e)
    {
        if (juce::String (e.what()).contains ("collection is empty") || juce::String (e.what()).contains ("index is outside"))
            throw notFound();
        throw RpcError (-32603, e.what());
    }
    return object ({ { "contents", list ({ object ({ { "uri", uri }, { "mimeType", "application/json" }, { "text", juce::JSON::toString (value, true) } }) }) } });
}

// --- the connection to LYNX ------------------------------------------------------------------------------------------------------
namespace
{
struct Connection
{
    juce::StreamingSocket socket;
    std::string pending;

    bool readLine (std::string& line, std::size_t limit, double deadline)
    {
        for (;;)
        {
            if (const auto newline = pending.find ('\n'); newline != std::string::npos)
            {
                if (newline > limit) return false;
                line = pending.substr (0, newline);
                pending.erase (0, newline + 1);
                return true;
            }
            if (pending.size() > limit) return false;
            const auto left = deadline - juce::Time::getMillisecondCounterHiRes();
            if (left <= 0) return false;
            const auto ready = socket.waitUntilReady (true, (int) std::min (100.0, left));
            if (ready < 0) return false;
            if (ready == 0) continue;
            char chunk[8192];
            const auto count = socket.read (chunk, (int) sizeof (chunk), false);
            if (count <= 0) return false;
            pending.append (chunk, (std::size_t) count);
        }
    }
    bool writeLine (const juce::var& value)
    {
        const auto bytes = juce::JSON::toString (value, true).toStdString() + "\n";
        return socket.write (bytes.data(), (int) bytes.size()) == (int) bytes.size();
    }
};

juce::var parseFrame (const std::string& line, std::size_t depth)
{
    if (! remote_json::withinNestingLimit (line, depth)) return {};
    juce::var value;
    if (lynx::safejson::parse (juce::String::fromUTF8 (line.data(), (int) line.size()), value).failed()) return {};
    return value;
}

bool processAlive (juce::int64 pid)
{
    if (pid <= 0) return false;
#if JUCE_WINDOWS
    const auto handle = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD) pid);
    if (handle == nullptr) return GetLastError() == ERROR_ACCESS_DENIED;
    DWORD code = 0;
    const auto alive = GetExitCodeProcess (handle, &code) && code == STILL_ACTIVE;
    CloseHandle (handle);
    return alive;
#else
    return ::kill ((pid_t) pid, 0) == 0 || errno == EPERM;
#endif
}
} // namespace

juce::var remoteCall (const juce::String& op, const juce::var& args)
{
    const auto file = RemoteControl::mcpDiscoveryFile();
    if (! file.existsAsFile()) throw Unreachable ("MCP is off in LYNX SHARE, or LYNX SHARE is not running");
    try
    {
        remote_files::checkPrivateFile (file);
    }
    catch (const std::exception& e)
    {
        throw Unreachable (std::string ("its MCP record was refused: ") + e.what());
    }
    juce::MemoryBlock bytes;
    if (auto input = file.createInputStream())
        input->readIntoMemoryBlock (bytes, 16385);
    if (bytes.getSize() == 0 || bytes.getSize() > 16384) throw Unreachable ("its MCP record is unreadable");
    const auto record = parseFrame (std::string (static_cast<const char*> (bytes.getData()), bytes.getSize()), 8);
    const auto token = record["token"].toString().toStdString();
    const auto port = record["port"];
    if (record["protocol"].toString() != "lynx-control/1" || record["host"].toString() != "127.0.0.1" || ! (port.isInt() || port.isInt64())
        || (int) port < 1 || (int) port > 65535 || ! remote_auth::isLowerHex (token, 64))
        throw Unreachable ("its MCP record is not valid");
    if (! processAlive ((juce::int64) record["pid"])) throw Unreachable ("the LYNX SHARE that wrote its MCP record is no longer running");

    Connection c;
    if (! c.socket.connect ("127.0.0.1", (int) port, 2000)) throw Unreachable ("LYNX SHARE did not accept the connection");
    const auto handshakeDeadline = juce::Time::getMillisecondCounterHiRes() + 3000.0;
    const auto clientNonce = remote_files::randomToken().substring (0, 32).toStdString();
    if (! c.writeLine (object ({ { "type", "hello" }, { "protocol", "lynx-control/1" }, { "nonce", juce::String (clientNonce) } })))
        throw Unreachable ("the connection to LYNX SHARE closed");
    std::string line;
    if (! c.readLine (line, 1024, handshakeDeadline)) throw Unreachable ("LYNX SHARE did not answer the handshake");
    const auto challenge = parseFrame (line, 8);
    const auto serverNonce = challenge["nonce"].toString().toStdString();
    if (challenge["type"].toString() == "challenge" && challenge["protocol"].toString() == "lynx-control/1" && remote_auth::isLowerHex (serverNonce, 32))
    {
        if (! remote_auth::constantTimeEqual (challenge["proof"].toString().toStdString(), remote_auth::proof (token, "server", clientNonce, serverNonce)))
            throw Unreachable ("the listener could not prove it is this LYNX SHARE");
    }
    else
    {
        if (challenge["code"].toString() == "limit") throw Unreachable ("LYNX SHARE refused: too many requests at once");
        throw Unreachable ("LYNX SHARE answered the handshake wrongly");
    }
    if (! c.writeLine (object ({ { "type", "auth" }, { "proof", juce::String (remote_auth::proof (token, "client", clientNonce, serverNonce)) } })))
        throw Unreachable ("the connection to LYNX SHARE closed");
    if (! c.readLine (line, 1024, handshakeDeadline) || parseFrame (line, 8)["type"].toString() != "ready")
        throw Unreachable ("LYNX SHARE did not accept the authentication");
    if (! c.writeLine (object ({ { "op", op }, { "args", args } })))
        throw Unreachable ("the connection to LYNX SHARE closed before the request was sent");
    // (LYNX answers within 60 s for its long operations, 5 s for the others; the heartbeat and reads wait less)
    const auto answerMs = op == "client.hello" || op == "status" ? 8000.0 : 65000.0;
    if (! c.readLine (line, 1024 * 1024 + 16, juce::Time::getMillisecondCounterHiRes() + answerMs))
        return object ({ { "ok", false }, { "code", "uncertain" }, { "uncertain", true },
                         { "error", "The answer from LYNX SHARE was lost" } });
    auto answer = parseFrame (line, 64);
    if (! answer.isObject())
        return object ({ { "ok", false }, { "code", "uncertain" }, { "uncertain", true }, { "error", "LYNX SHARE's answer was unreadable" } });
    return answer;
}

// --- stdio -----------------------------------------------------------------------------------------------------------------------
int runStdio()
{
#if JUCE_WINDOWS
    const auto in = GetStdHandle (STD_INPUT_HANDLE);
    const auto out = GetStdHandle (STD_OUTPUT_HANDLE);
    if (in == nullptr || in == INVALID_HANDLE_VALUE || out == nullptr || out == INVALID_HANDLE_VALUE)
        return 2; // (started without pipes: an MCP client starts it with them)
    SetStdHandle (STD_OUTPUT_HANDLE, GetStdHandle (STD_ERROR_HANDLE)); // stray output of anything else goes to stderr
    const auto readSome = [in] (char* buffer, int size) -> int {
        DWORD got = 0;
        return ReadFile (in, buffer, (DWORD) size, &got, nullptr) ? (int) got : 0;
    };
    const auto writeAll = [out] (const std::string& bytes) {
        std::size_t done = 0;
        while (done < bytes.size())
        {
            DWORD wrote = 0;
            if (! WriteFile (out, bytes.data() + done, (DWORD) (bytes.size() - done), &wrote, nullptr) || wrote == 0) return false;
            done += wrote;
        }
        return true;
    };
#else
    std::signal (SIGPIPE, SIG_IGN);
    const int out = ::dup (1);
    if (out < 0) return 2;
    ::dup2 (2, 1); // stray output of anything else goes to stderr; MCP messages go to the saved stdout
    const auto readSome = [] (char* buffer, int size) -> int {
        for (;;)
        {
            const auto got = ::read (0, buffer, (std::size_t) size);
            if (got < 0 && errno == EINTR) continue;
            return got < 0 ? 0 : (int) got;
        }
    };
    const auto writeAll = [out] (const std::string& bytes) {
        std::size_t done = 0;
        while (done < bytes.size())
        {
            const auto wrote = ::write (out, bytes.data() + done, bytes.size() - done);
            if (wrote < 0 && errno == EINTR) continue;
            if (wrote <= 0) return false;
            done += (std::size_t) wrote;
        }
        return true;
    };
#endif
    Server server (remoteCall);

    // the heartbeat: while the client is there, LYNX's strip says so (client.hello every 5 s, at once for a new name)
    std::mutex beatLock;
    std::condition_variable beatWake;
    bool ending = false;
    juce::String announced;
    std::thread heartbeat ([&] {
        std::unique_lock lock (beatLock);
        while (! ending)
        {
            lock.unlock();
            const auto name = server.clientName();
            if (name.isNotEmpty())
            {
                try
                {
                    auto args = object ({ { "name", name } });
                    if (server.clientVersion().isNotEmpty()) put (args, "version", server.clientVersion());
                    remoteCall ("client.hello", args);
                }
                catch (...) {}
            }
            lock.lock();
            announced = name;
            beatWake.wait_for (lock, std::chrono::seconds (5), [&] { return ending || server.clientName() != announced; });
        }
    });

    std::string pending;
    std::vector<char> chunk (65536);
    bool overlong = false, open = true;
    while (open)
    {
        const auto got = readSome (chunk.data(), (int) chunk.size());
        if (got <= 0) break;
        pending.append (chunk.data(), (std::size_t) got);
        std::size_t newline;
        while (open && (newline = pending.find ('\n')) != std::string::npos)
        {
            auto line = pending.substr (0, newline);
            pending.erase (0, newline + 1);
            if (overlong) { overlong = false; continue; } // (the end of a message already answered as too large)
            if (! line.empty() && line.back() == '\r') line.pop_back();
            if (line.find_first_not_of (" \t") == std::string::npos) continue;
            const auto answer = server.handle (line);
            if (answer.isNotEmpty() && ! writeAll (answer.toStdString() + "\n")) open = false;
            beatWake.notify_all();
        }
        if (pending.size() > maxLine)
        {
            pending.clear();
            overlong = true;
            if (! writeAll (juce::JSON::toString (errorValue ({}, -32700, "Parse error: the message is too large"), true).toStdString() + "\n")) open = false;
        }
    }
    {
        const std::scoped_lock lock (beatLock);
        ending = true;
    }
    beatWake.notify_all();
    heartbeat.join();
#if ! JUCE_WINDOWS
    ::close (out);
#endif
    return 0;
}

// --- the stdio self-check (--mcpstdiotest) -------------------------------------------------------------------------------------
namespace
{
// a child process with pipes for stdin and stdout (stderr goes nowhere)
struct Child
{
#if JUCE_WINDOWS
    HANDLE process = nullptr, toChild = nullptr, fromChild = nullptr;
#else
    pid_t pid = -1;
    int toChild = -1, fromChild = -1;
#endif
    std::string pending;

    bool start (const juce::File& exe)
    {
#if JUCE_WINDOWS
        SECURITY_ATTRIBUTES sa { sizeof (sa), nullptr, TRUE };
        HANDLE inRead = nullptr, outWrite = nullptr;
        if (! CreatePipe (&inRead, &toChild, &sa, 0) || ! CreatePipe (&fromChild, &outWrite, &sa, 0)) return false;
        SetHandleInformation (toChild, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation (fromChild, HANDLE_FLAG_INHERIT, 0);
        const auto nul = CreateFileW (L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        STARTUPINFOW si {};
        si.cb = sizeof (si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = inRead;
        si.hStdOutput = outWrite;
        si.hStdError = nul;
        PROCESS_INFORMATION pi {};
        const juce::String command ("\"" + exe.getFullPathName() + "\" --mcp");
        std::wstring line (command.toWideCharPointer());
        const auto ok = CreateProcessW (nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CloseHandle (inRead);
        CloseHandle (outWrite);
        if (nul != INVALID_HANDLE_VALUE) CloseHandle (nul);
        if (! ok) return false;
        CloseHandle (pi.hThread);
        process = pi.hProcess;
        return true;
#else
        int in[2], out[2];
        if (::pipe (in) != 0 || ::pipe (out) != 0) return false;
        const auto path = exe.getFullPathName().toStdString();
        pid = ::fork();
        if (pid == 0)
        {
            ::dup2 (in[0], 0);
            ::dup2 (out[1], 1);
            const int devnull = ::open ("/dev/null", O_WRONLY);
            if (devnull >= 0) ::dup2 (devnull, 2);
            ::close (in[1]);
            ::close (out[0]);
            ::execl (path.c_str(), path.c_str(), "--mcp", (char*) nullptr);
            ::_exit (127);
        }
        ::close (in[0]);
        ::close (out[1]);
        toChild = in[1];
        fromChild = out[0];
        return pid > 0;
#endif
    }
    bool send (const juce::String& line)
    {
        const auto bytes = line.toStdString() + "\n";
#if JUCE_WINDOWS
        DWORD wrote = 0;
        return WriteFile (toChild, bytes.data(), (DWORD) bytes.size(), &wrote, nullptr) && wrote == bytes.size();
#else
        return ::write (toChild, bytes.data(), bytes.size()) == (ssize_t) bytes.size();
#endif
    }
    // the next line from the child, or empty after the timeout / its end
    std::string receive (double timeoutMs)
    {
        const auto deadline = juce::Time::getMillisecondCounterHiRes() + timeoutMs;
        for (;;)
        {
            if (const auto newline = pending.find ('\n'); newline != std::string::npos)
            {
                auto line = pending.substr (0, newline);
                pending.erase (0, newline + 1);
                return line;
            }
            if (juce::Time::getMillisecondCounterHiRes() > deadline) return {};
            char chunk[65536];
#if JUCE_WINDOWS
            DWORD available = 0;
            if (! PeekNamedPipe (fromChild, nullptr, 0, nullptr, &available, nullptr)) return {};
            if (available == 0) { juce::Thread::sleep (10); continue; }
            DWORD got = 0;
            if (! ReadFile (fromChild, chunk, (DWORD) std::min<DWORD> (available, sizeof (chunk)), &got, nullptr) || got == 0) return {};
            pending.append (chunk, got);
#else
            fd_set set;
            FD_ZERO (&set);
            FD_SET (fromChild, &set);
            timeval tv { 0, 20000 };
            if (::select (fromChild + 1, &set, nullptr, nullptr, &tv) <= 0) continue;
            const auto got = ::read (fromChild, chunk, sizeof (chunk));
            if (got <= 0) return {};
            pending.append (chunk, (std::size_t) got);
#endif
        }
    }
    // closes its input; true when it ended by itself within the time
    bool closeAndWait (int timeoutMs)
    {
#if JUCE_WINDOWS
        CloseHandle (toChild);
        toChild = nullptr;
        const auto ended = WaitForSingleObject (process, (DWORD) timeoutMs) == WAIT_OBJECT_0;
        if (! ended) TerminateProcess (process, 9);
        CloseHandle (process);
        CloseHandle (fromChild);
        return ended;
#else
        ::close (toChild);
        const auto deadline = juce::Time::getMillisecondCounterHiRes() + timeoutMs;
        int status = 0;
        while (juce::Time::getMillisecondCounterHiRes() < deadline)
        {
            if (::waitpid (pid, &status, WNOHANG) == pid) { ::close (fromChild); return true; }
            juce::Thread::sleep (20);
        }
        ::kill (pid, SIGKILL);
        ::waitpid (pid, &status, 0);
        ::close (fromChild);
        return false;
#endif
    }
};
} // namespace

int stdioSelfCheck (const juce::File& report)
{
    juce::StringArray lines;
    bool allOk = true;
    const auto check = [&] (bool ok, const juce::String& what) {
        lines.add ((ok ? "ok " : "FAIL ") + what);
        allOk = allOk && ok;
    };
    Child child;
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    if (! child.start (exe))
    {
        check (false, "could not start " + exe.getFullPathName() + " --mcp");
        report.replaceWithText (lines.joinIntoString ("\n") + "\n");
        return 1;
    }
    const auto meta = R"("_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{},"io.modelcontextprotocol/clientInfo":{"name":"stdio-self-check","version":"1"}})";
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    child.send (juce::String (R"({"jsonrpc":"2.0","id":1,"method":"server/discover","params":{)") + meta + "}}");
    const auto discover = lynx::safejson::parse (juce::String (child.receive (30000)));
    check (discover["id"] == juce::var (1) && juce::JSON::toString (discover["result"]["supportedVersions"]).contains ("2026-07-28"),
           "server/discover answered in " + juce::String (juce::roundToInt (juce::Time::getMillisecondCounterHiRes() - t0)) + " ms: "
               + juce::JSON::toString (discover, true).substring (0, 160));
    child.send (juce::String (R"({"jsonrpc":"2.0","id":2,"method":"tools/list","params":{)") + meta + "}}");
    const auto tools = lynx::safejson::parse (juce::String (child.receive (10000)));
    const auto count = tools["result"]["tools"].getArray() != nullptr ? tools["result"]["tools"].getArray()->size() : 0;
    check (tools["id"] == juce::var (2) && count == Server::toolList().getArray()->size(), "tools/list: " + juce::String (count) + " tools");
    child.send (R"({"jsonrpc":"2.0","id":3,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"stdio-self-check","version":"1"}}})");
    const auto init = lynx::safejson::parse (juce::String (child.receive (10000)));
    check (init["result"]["protocolVersion"].toString() == "2025-06-18", "initialize (2025-06-18): " + juce::JSON::toString (init["result"]["protocolVersion"]));
    child.send (R"({"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"get_project_info","arguments":{}}})");
    const auto call = lynx::safejson::parse (juce::String (child.receive (15000)));
    check ((bool) call["result"]["isError"] && call["result"]["content"][0]["text"].toString().contains ("not reachable"),
           "a tool call with MCP off: " + call["result"]["content"][0]["text"].toString().substring (0, 120));
    check (child.closeAndWait (10000), "it ended after its input closed");
    lines.add (allOk ? "mcpstdio=OK" : "mcpstdio=FAIL");
    report.replaceWithText (lines.joinIntoString ("\n") + "\n");
    return allOk ? 0 : 1;
}
} // namespace lynx::mcp
