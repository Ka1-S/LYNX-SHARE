#include "core/Preferences.h"

#include "core/ControllerProfile.h"

#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include "core/SafeNumbers.h"

namespace lynx::prefs
{
namespace
{
std::string trim (const std::string& s)
{
    auto a = s.find_first_not_of (" \t\r\n");
    if (a == std::string::npos)
        return {};
    auto b = s.find_last_not_of (" \t\r\n");
    return s.substr (a, b - a + 1);
}

std::string lower (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}

int toInt (const std::string& s, int fallback)
{
    try
    {
        std::size_t used = 0;
        const auto v = std::stoi (s, &used);
        return used > 0 ? v : fallback;
    }
    catch (...)
    {
        return fallback;
    }
}
} // namespace

std::map<std::string, std::string> parseKeyValues (const std::string& text)
{
    std::map<std::string, std::string> out;
    std::istringstream in (text);
    std::string line;

    while (std::getline (in, line))
    {
        const auto eq = line.find ('=');
        if (eq == std::string::npos)
            continue;
        const auto key = trim (line.substr (0, eq));
        if (! key.empty())
            out[key] = trim (line.substr (eq + 1));
    }

    return out;
}

std::string encodeSettingsPath (const std::string& path)
{
    // (a trailing separator keeps the spaces before it: parseKeyValues only trims the end of the value)
    return ! path.empty() && (path.back() == ' ' || path.back() == '\t') ? path + "/" : path;
}

std::string decodeSettingsPath (const std::string& value)
{
    if (value.size() > 1 && value.back() == '/' && (value[value.size() - 2] == ' ' || value[value.size() - 2] == '\t'))
        return value.substr (0, value.size() - 1);
    return value;
}

// --- autosave ---------------------------------------------------------------------------------------------------

const std::vector<int>& autosaveIntervals()
{
    static const std::vector<int> list { 0, 1, 2, 5, 10, 15, 30 };
    return list;
}

int clampAutosaveMinutes (int minutes)
{
    if (minutes <= 0)
        return 0;
    auto best = autosaveIntervals()[1];
    for (auto m : autosaveIntervals())
        if (m > 0 && std::abs (m - minutes) < std::abs (best - minutes))
            best = m;
    return best;
}

int clampAutosaveKeep (int keep) { return std::clamp (keep, 1, 100); }

std::string backupName (const std::string& stem, int year, int month, int day, int hour, int minute, int second)
{
    char stamp[48];
    std::snprintf (stamp, sizeof (stamp), " (%04d-%02d-%02d %02d.%02d.%02d)", year, month, day, hour, minute, second);
    return stem + stamp;
}

bool isBackupOf (const std::string& name, const std::string& stem)
{
    if (name == stem)
        return true;
    // stem + " (YYYY-MM-DD HH.MM.SS)"
    constexpr std::size_t stampLength = 22;
    if (name.size() != stem.size() + stampLength || name.compare (0, stem.size(), stem) != 0)
        return false;
    const auto stamp = name.substr (stem.size());
    const char* pattern = " (dddd-dd-dd dd.dd.dd)";
    for (std::size_t i = 0; i < stampLength; ++i)
        if (pattern[i] == 'd' ? ! std::isdigit ((unsigned char) stamp[i]) : stamp[i] != pattern[i])
            return false;
    return true;
}

std::vector<std::string> backupsToRemove (const std::vector<std::string>& names, const std::string& stem, int keep)
{
    std::vector<std::string> mine;
    for (const auto& n : names)
        if (isBackupOf (n, stem))
            mine.push_back (n);

    // the plain "stem" (an older version's single backup) counts as the oldest
    std::sort (mine.begin(), mine.end(), [&stem] (const std::string& a, const std::string& b) {
        if ((a == stem) != (b == stem))
            return a == stem;
        return a < b;
    });

    const auto k = (std::size_t) clampAutosaveKeep (keep);
    if (mine.size() <= k)
        return {};
    mine.resize (mine.size() - k);
    return mine;
}

int clampUndoLevels (int levels) { return std::clamp (levels, 10, 1000); }

double bufferLatencyMs (int bufferSamples, double sampleRate)
{
    return sampleRate > 0.0 ? 1000.0 * bufferSamples / sampleRate : 0.0;
}

std::string suggestedAsioDriver (const std::string& currentTypeName, const std::vector<std::string>& asioDevices)
{
    const auto kind = driverKind (currentTypeName);
    if ((kind != DriverKind::wasapiShared && kind != DriverKind::wasapiLowLatency && kind != DriverKind::directSound) || asioDevices.empty())
        return {};

    const auto lower = [] (std::string t) {
        for (auto& c : t)
            c = (char) std::tolower ((unsigned char) c);
        return t;
    };
    const auto isWrapper = [&] (const std::string& name) {
        const auto n = lower (name);
        return n.find ("asio4all") != std::string::npos || n.find ("fl studio asio") != std::string::npos
               || n.find ("generic low latency") != std::string::npos || n.find ("lynx") != std::string::npos;
    };
    for (const auto& d : asioDevices)
        if (! isWrapper (d))
            return d;
    for (const auto& d : asioDevices)
        if (lower (d).find ("lynx") != std::string::npos)
            return d;
    return asioDevices.front();
}

DriverKind driverKind (const std::string& typeName)
{
    if (typeName == "Windows Audio")
        return DriverKind::wasapiShared;
    if (typeName == "Windows Audio (Low Latency Mode)")
        return DriverKind::wasapiLowLatency;
    if (typeName == "Windows Audio (Exclusive Mode)")
        return DriverKind::wasapiExclusive;
    if (typeName == "DirectSound")
        return DriverKind::directSound;
    if (typeName == "ASIO")
        return DriverKind::asio;
    if (typeName == "LYNX ASIO")
        return DriverKind::lynxAsio;
    if (typeName == "CoreAudio")
        return DriverKind::coreAudio;
    if (typeName == "ALSA")
        return DriverKind::alsa;
    if (typeName == "JACK")
        return DriverKind::jack;
    if (typeName == "PipeWire")
        return DriverKind::pipewire;
    return DriverKind::other;
}

std::string preferredLinuxDriver (const std::vector<std::pair<std::string, bool>>& typesWithDevices)
{
    for (const auto* wanted : { "PipeWire", "JACK", "ALSA" })
        for (const auto& [name, hasDevices] : typesWithDevices)
            if (name == wanted && hasDevices)
                return name;
    for (const auto& [name, hasDevices] : typesWithDevices)
        if (hasDevices)
            return name;
    return {};
}

std::string pipewireLatency (int frames, int sampleRate)
{
    return std::to_string (std::max (1, frames)) + "/" + std::to_string (std::max (1, sampleRate));
}

PipeWireNames pipewireNames (const std::string& project, bool playback)
{
    // (a name of spaces or control characters only counts as none; control characters become spaces)
    std::string name;
    for (const char c : project)
        name += (unsigned char) c < 0x20 || c == 0x7f ? ' ' : c;
    const auto first = name.find_first_not_of (' ');
    name = first == std::string::npos ? std::string() : name.substr (first, name.find_last_not_of (' ') - first + 1);
    if (name.empty())
        return playback ? PipeWireNames { "LYNX", "LYNX output" } : PipeWireNames { "LYNX (input)", "LYNX input" };
    const std::string suffix = playback ? "" : " (input)";
    return { "LYNX SHARE \xe2\x80\x93 " + name + suffix, name + suffix };
}

std::string pipewireChannelName (const std::string& position, int index)
{
    if (position.empty())
        return "Channel " + std::to_string (index + 1);
    if (position.rfind ("AUX", 0) == 0 && position.size() > 3
        && std::all_of (position.begin() + 3, position.end(), [] (char c) { return std::isdigit ((unsigned char) c) != 0; }))
        return "Aux " + std::to_string ((long long) safenum::toInt (position.substr (3), 0) + 1); // (round 190xd: no throw on a long number)
    static const std::pair<const char*, const char*> names[] = {
        { "MONO", "Mono" }, { "FL", "Left" }, { "FR", "Right" }, { "FC", "Center" }, { "LFE", "LFE" },
        { "SL", "Side left" }, { "SR", "Side right" }, { "RL", "Rear left" }, { "RR", "Rear right" },
        { "RC", "Rear center" }, { "FLC", "Front left center" }, { "FRC", "Front right center" },
        { "TFL", "Top front left" }, { "TFR", "Top front right" }, { "TRL", "Top rear left" }, { "TRR", "Top rear right" }
    };
    for (const auto& [code, name] : names)
        if (position == code)
            return name;
    return position;
}

std::string pipewireDefaultName (const std::string& json)
{
    // {"name":"value"} as WirePlumber writes it; values are plain node names (no escapes in practice, but \" is kept)
    const auto key = json.find ("\"name\"");
    if (key == std::string::npos)
        return {};
    auto at = json.find (':', key + 6);
    if (at == std::string::npos)
        return {};
    at = json.find ('"', at);
    if (at == std::string::npos)
        return {};
    std::string out;
    for (auto i = at + 1; i < json.size(); ++i)
    {
        if (json[i] == '\\' && i + 1 < json.size())
            out += json[++i];
        else if (json[i] == '"')
            return out;
        else
            out += json[i];
    }
    return {};
}

std::vector<std::string> uniqueDeviceNames (const std::vector<std::string>& descriptions)
{
    std::vector<std::string> out;
    std::map<std::string, int> seen;
    for (const auto& d : descriptions)
    {
        const auto n = ++seen[d];
        out.push_back (n == 1 ? d : d + " (" + std::to_string (n) + ")");
    }
    return out;
}

std::vector<int> usableBufferSizes (DriverKind kind, const std::vector<int>& offered, int devicePeriod)
{
    if (kind != DriverKind::wasapiShared || devicePeriod <= 0)
        return offered;
    std::vector<int> kept;
    for (const auto size : offered)
        if (size >= devicePeriod)
            kept.push_back (size);
    return kept.empty() ? offered : kept;
}

int safeBufferSize (const std::vector<int>& available, int current, double sampleRate)
{
    const int target = sampleRate > 50000.0 ? (sampleRate > 100000.0 ? 2048 : 1024) : 512;
    if (current >= target)
        return current;
    int best = 0, largest = 0;
    for (const auto b : available)
    {
        largest = std::max (largest, b);
        if (b >= target && (best == 0 || b < best))
            best = b;
    }
    if (best == 0)
        best = std::max (largest, current);
    return best;
}

// --- MIDI -------------------------------------------------------------------------------------------------------

float mapVelocity (float velocity, VelocityCurve curve) noexcept
{
    const auto v = std::clamp (velocity, 0.0f, 1.0f);
    if (v <= 0.0f)
        return 0.0f;
    switch (curve)
    {
        case VelocityCurve::soft: return std::pow (v, 0.6f);
        case VelocityCurve::hard: return std::pow (v, 1.7f);
        case VelocityCurve::fixed: return 1.0f;
        case VelocityCurve::linear: break;
    }
    return v;
}

float mapPluginVelocity (float velocity, int mode, int fixedVelocity, VelocityCurve global) noexcept
{
    mode = clampPluginVelocityMode (mode);
    if (mode == pluginVelocityFollow)
        return mapVelocity (velocity, global);
    if (velocity <= 0.0f)
        return 0.0f;
    if (mode == pluginVelocityFixed)
        return (float) clampFixedVelocity (fixedVelocity) / 127.0f;
    return mapVelocity (velocity, (VelocityCurve) (mode - 1));
}

MidiInputPlan planMidiInputs (const MidiPrefs& prefs, const std::vector<MidiPort>& available,
                              const std::vector<std::string>& previous, const std::vector<std::string>& openIds)
{
    auto contains = [] (const std::vector<std::string>& list, const std::string& id) {
        return std::find (list.begin(), list.end(), id) != list.end();
    };

    MidiInputPlan plan;
    for (const auto& port : available)
    {
        // (round 190zx: FL's Options › "Enable MIDI remote control" off releases every input)
        const auto wanted = prefs.remoteControl && prefs.input (port.name).enabled;
        const auto isOpen = contains (openIds, port.id);

        if (wanted && ! isOpen)
            plan.open.push_back (port.id);
        else if (wanted && ! contains (previous, port.id))
            plan.reopen.push_back (port.id);
        else if (! wanted && isOpen)
            plan.close.push_back (port.id);
    }
    for (const auto& id : openIds)
        if (std::none_of (available.begin(), available.end(), [&id] (const MidiPort& port) { return port.id == id; }) && ! contains (plan.gone, id))
            plan.gone.push_back (id);
    return plan;
}

MidiDeviceChange diffMidiDevices (const std::vector<MidiPort>& before, const std::vector<MidiPort>& after)
{
    MidiDeviceChange change;
    auto hasName = [] (const std::vector<MidiPort>& list, const std::string& name) {
        return std::any_of (list.begin(), list.end(), [&name] (const MidiPort& p) { return p.name == name; });
    };
    auto hasPort = [] (const std::vector<MidiPort>& list, const MidiPort& port) {
        return std::any_of (list.begin(), list.end(), [&port] (const MidiPort& p) { return p.id == port.id && p.name == port.name; });
    };
    auto addOnce = [] (std::vector<std::string>& list, const std::string& name) {
        if (std::find (list.begin(), list.end(), name) == list.end())
            list.push_back (name);
    };
    for (const auto& p : after)
    {
        change.changed = change.changed || ! hasPort (before, p);
        if (! hasName (before, p.name))
            addOnce (change.added, p.name);
    }
    for (const auto& p : before)
    {
        change.changed = change.changed || ! hasPort (after, p);
        if (! hasName (after, p.name))
            addOnce (change.removed, p.name);
    }
    return change;
}

MidiInputPrefs MidiPrefs::input (const std::string& name) const
{
    for (const auto& i : inputs)
        if (i.name == name)
            return i;
    MidiInputPrefs d;
    d.name = name;
    return d;
}

void MidiPrefs::setInput (const MidiInputPrefs& in)
{
    MidiInputPrefs defaults;
    defaults.name = in.name;
    inputs.erase (std::remove_if (inputs.begin(), inputs.end(), [&] (const MidiInputPrefs& i) { return i.name == in.name; }), inputs.end());
    if (! (in == defaults)) // only the changed devices are kept
        inputs.push_back (in);
}

MidiOutputPrefs MidiPrefs::output (const std::string& name) const
{
    for (const auto& o : outputs)
        if (o.name == name)
            return o;
    MidiOutputPrefs d;
    d.name = name;
    return d;
}

void MidiPrefs::setOutput (const MidiOutputPrefs& out)
{
    MidiOutputPrefs defaults;
    defaults.name = out.name;
    outputs.erase (std::remove_if (outputs.begin(), outputs.end(), [&] (const MidiOutputPrefs& o) { return o.name == out.name; }), outputs.end());
    if (! (out == defaults))
        outputs.push_back (out);
}

int MidiPrefs::inheritedOutputPort (const std::string& name) const
{
    for (const auto& i : inputs)
        if (i.port >= 0 && controller::pairedOutput (i.name, { name }) == name)
            return std::min (i.port, 255);
    return -1;
}

int MidiPrefs::outputPort (const std::string& name) const
{
    const auto own = output (name).port;
    return own >= 0 ? std::min (own, 255) : inheritedOutputPort (name);
}

bool MidiPrefs::accepts (const std::string& device, int channel) const
{
    const auto i = input (device);
    return i.enabled && (i.midiChannel == 0 || i.midiChannel == channel);
}

namespace
{
const char* curveName (VelocityCurve c)
{
    switch (c)
    {
        case VelocityCurve::soft: return "soft";
        case VelocityCurve::hard: return "hard";
        case VelocityCurve::fixed: return "fixed";
        case VelocityCurve::linear: break;
    }
    return "linear";
}

// device names may hold '=' or '|'; they are written last on the line
std::vector<std::string> split (const std::string& s, char sep, std::size_t maxParts)
{
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (parts.size() + 1 < maxParts)
    {
        const auto p = s.find (sep, start);
        if (p == std::string::npos)
            break;
        parts.push_back (s.substr (start, p - start));
        start = p + 1;
    }
    parts.push_back (s.substr (start));
    return parts;
}
} // namespace

std::string MidiPrefs::toText() const
{
    std::string out = "velocity=" + std::string (curveName (velocity)) + "\npickup=" + (pickup ? "1" : "0") + "\nfootPedal=" + (footPedalNoteOff ? "1" : "0") + "\n";
    if (songMarkerJumpChannel > 0)
        out += "songMarkerJump=" + std::to_string (songMarkerJumpChannel) + "\n";
    if (performanceChannel != 0)
        out += "performanceChannel=" + std::to_string (performanceChannel) + "\n";
    if (gamepad)
        out += "gamepad=1\n";
    if (! remoteControl) // (round 190zp-a)
        out += "remoteControl=0\n";
    if (! machineControl) // (round 193a)
        out += "machineControl=0\n";
    // round 190zb (LYNX extras; written only when on)
    if (valueScaling)
        out += "valueScaling=1\n";
    if (learnDetect)
        out += "learnDetect=1\n";
    // velmap=<x>|<y>|<tension>;... (round 190zb: FL's note on velocity mapping curve; only when it is not the straight line)
    if (! velocityMap.empty())
    {
        out += "velmap=";
        for (std::size_t i = 0; i < velocityMap.size(); ++i)
        {
            char point[96];
            std::snprintf (point, sizeof (point), "%s%.6g|%.6g|%.6g", i > 0 ? ";" : "", (double) velocityMap[i][0], (double) velocityMap[i][1],
                           (double) velocityMap[i][2]);
            out += point;
        }
        out += "\n";
    }
    // (round 190gl: "abletonLink", not "link": the global controller links are already saved as link=...)
    if (link)
        out += "abletonLink=1\n";
    if (linkStartStopSync)
        out += "abletonLinkStartStopSync=1\n";
    // rawinput=<hw:X,Y> (issue #474, round 190xm: a raw MIDI port added by hand); rawalways=1 lists the raw ports always
    for (const auto& r : rawInputs)
        out += "rawinput=" + r + "\n";
    if (rawAlways)
        out += "rawalways=1\n";
    // input=<enabled>|<midi channel>|<target>|<device name>
    for (const auto& i : inputs)
    {
        out += "input=" + std::string (i.enabled ? "1" : "0") + "|" + std::to_string (i.midiChannel) + "|" + std::to_string (i.target) + "|" + i.name + "\n";
        // inputmpe=<member channels>|<bend range>|<device name> (issue #108; its own line: older versions skip it)
        if (i.mpe)
            out += "inputmpe=" + std::to_string (i.mpeMembers) + "|" + std::to_string (i.mpeBendRange) + "|" + i.name + "\n";
        // inputport=<port>|<device name> (round 190bt; its own line: older versions skip it)
        if (i.port >= 0)
            out += "inputport=" + std::to_string (i.port) + "|" + i.name + "\n";
    }
    // controller=<controller type>|<device name> (round 190aw; only the devices whose type is not "detect")
    for (const auto& i : inputs)
        if (! i.controller.empty())
            out += "controller=" + i.controller + "|" + i.name + "\n";
    // output=<master sync>|<sync type>|<offset ms>|<all notes off>|<device name>
    for (const auto& o : outputs)
        out += "output=" + std::string (o.masterSync ? "1" : "0") + "|" + o.syncType + "|" + std::to_string (o.offsetMs) + "|"
               + (o.allNotesOff ? "1" : "0") + "|" + o.name + "\n";
    // outputport=<port>|<device name> (round 190jl; its own line: older versions skip it)
    for (const auto& o : outputs)
        if (o.port >= 0)
            out += "outputport=" + std::to_string (o.port) + "|" + o.name + "\n";
    // clockin=<offset ms>|<device name>
    if (! clockInput.empty() || clockOffsetMs != 0)
        out += "clockin=" + std::to_string (clockOffsetMs) + "|" + clockInput + "\n";
    // link=<cc>|<channel>|<target kind>|<index>|<slot>|<param>
    // linkset=<port>|<smoothing on>|<smoothing slider>|<formula> (round 190bt): the settings of the "link" line just
    // above it, written only when the link has any (older versions skip the line and keep the plain link)
    for (const auto& l : globalLinks)
    {
        // notelink=<note>|... (round 190cs): a link to a key (FL's controller number 256 + note) has its own line, so
        // older versions skip it instead of reading it as a controller link
        const auto note = l.cc >= 256 && l.cc <= 383;
        out += std::string (note ? "notelink=" : "link=") + std::to_string (note ? l.cc - 256 : l.cc) + "|" + std::to_string (l.channel) + "|"
               + std::to_string (l.kind) + "|" + std::to_string (l.index) + "|" + std::to_string (l.slot) + "|" + std::to_string (l.param) + "\n";
        if (l.hasSettings())
        {
            auto formula = l.formula;
            std::replace (formula.begin(), formula.end(), '\n', ' ');
            std::replace (formula.begin(), formula.end(), '\r', ' ');
            out += "linkset=" + std::to_string (l.port) + "|" + (l.smooth ? "1" : "0") + "|" + std::to_string (l.smoothing) + "|" + formula + "\n";
        }
        // linkmode=<mode> (round 190cs: FL's Default / Hold / Latch / Inc / Stay; only when not Default, its own line so
        // older versions skip it)
        if (l.mode != 0)
            out += "linkmode=" + std::to_string (l.mode) + "\n";
        // linkenc=<coding> (round 190zb: a 14-bit pair or an endless encoder, core/MidiLearnDetect.h; only when not 0)
        if (l.encoding != 0)
            out += "linkenc=" + std::to_string (l.encoding) + "\n";
        // linkrange=<min>|<max> (round 190hp: the Mapping Browser's range; only when not 0..1, its own line)
        if (l.min != 0.0f || l.max != 1.0f)
        {
            char range[64];
            std::snprintf (range, sizeof (range), "linkrange=%.6g|%.6g\n", (double) l.min, (double) l.max);
            out += range;
        }
    }
    // globalmap=<action>|<channel>|<number>|<port>|<scene> (round 190hp: MIDI Map Mode mappings for every project)
    for (const auto& m : globalMappings)
        out += "globalmap=" + std::to_string (m.action) + "|" + std::to_string (m.channel) + "|" + std::to_string (m.number) + "|"
               + std::to_string (m.port) + "|" + std::to_string (m.scene) + "\n";
    return out;
}

MidiPrefs MidiPrefs::fromText (const std::string& text)
{
    MidiPrefs p;
    std::istringstream in (text);
    std::string line;
    bool lastLinkKept = false; // (a "linkset" line belongs to the link line before it)

    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        const auto eq = line.find ('=');
        if (eq == std::string::npos)
            continue;
        const auto key = trim (line.substr (0, eq));
        const auto value = line.substr (eq + 1);

        if (key == "velocity")
        {
            const auto v = trim (value);
            p.velocity = v == "soft" ? VelocityCurve::soft : v == "hard" ? VelocityCurve::hard : v == "fixed" ? VelocityCurve::fixed : VelocityCurve::linear;
        }
        else if (key == "pickup")
            p.pickup = trim (value) == "1";
        else if (key == "footPedal")
            p.footPedalNoteOff = trim (value) != "0";
        else if (key == "remoteControl")
            p.remoteControl = trim (value) != "0";
        else if (key == "machineControl")
            p.machineControl = trim (value) != "0";
        else if (key == "songMarkerJump")
            p.songMarkerJumpChannel = std::clamp (std::atoi (trim (value).c_str()), 0, 16);
        else if (key == "performanceChannel")
            p.performanceChannel = std::clamp (std::atoi (trim (value).c_str()), 0, 16);
        else if (key == "gamepad")
            p.gamepad = trim (value) == "1";
        else if (key == "valueScaling") // (round 190zb)
            p.valueScaling = trim (value) == "1";
        else if (key == "learnDetect")
            p.learnDetect = trim (value) == "1";
        else if (key == "velmap")
        {
            p.velocityMap.clear();
            for (const auto& point : split (value, ';', 64))
            {
                const auto v = split (point, '|', 3);
                if (v.size() != 3)
                    continue;
                std::array<float, 3> xyt {};
                auto ok = true;
                for (int k = 0; k < 3; ++k)
                {
                    const auto t = trim (v[(std::size_t) k]);
                    char* end = nullptr;
                    const auto d = std::strtod (t.c_str(), &end);
                    ok = ok && end != t.c_str() && std::isfinite (d);
                    xyt[(std::size_t) k] = std::clamp ((float) d, k == 2 ? -1.0f : 0.0f, 1.0f);
                }
                if (ok)
                    p.velocityMap.push_back (xyt);
            }
        }
        else if (key == "linkenc") // (the coding of the link read just before; round 190zb)
        {
            if (lastLinkKept)
                p.globalLinks.back().encoding = std::clamp (toInt (trim (value), 0), 0, 4);
        }
        else if (key == "abletonLink")
            p.link = trim (value) == "1";
        else if (key == "abletonLinkStartStopSync")
            p.linkStartStopSync = trim (value) == "1";
        else if (key == "rawinput")
        {
            if (const auto r = trim (value); ! r.empty() && std::find (p.rawInputs.begin(), p.rawInputs.end(), r) == p.rawInputs.end())
                p.rawInputs.push_back (r);
        }
        else if (key == "rawalways")
            p.rawAlways = trim (value) == "1";
        else if (key == "input")
        {
            const auto parts = split (value, '|', 4);
            if (parts.size() != 4 || parts[3].empty())
                continue;
            MidiInputPrefs i;
            i.enabled = trim (parts[0]) != "0";
            i.midiChannel = std::clamp (toInt (trim (parts[1]), 0), 0, 16);
            i.target = std::max (-1, toInt (trim (parts[2]), -1));
            i.name = parts[3];
            i.controller = p.input (i.name).controller;
            p.setInput (i);
        }
        else if (key == "controller")
        {
            const auto parts = split (value, '|', 2);
            if (parts.size() != 2 || parts[1].empty())
                continue;
            auto i = p.input (parts[1]);
            i.controller = trim (parts[0]);
            p.setInput (i);
        }
        else if (key == "inputmpe") // (after the device's "input" line when it has one)
        {
            const auto parts = split (value, '|', 3);
            if (parts.size() != 3 || parts[2].empty())
                continue;
            auto i = p.input (parts[2]);
            i.name = parts[2];
            i.mpe = true;
            i.mpeMembers = std::clamp (toInt (trim (parts[0]), 15), 1, 15);
            i.mpeBendRange = std::clamp (toInt (trim (parts[1]), 48), 1, 96);
            p.setInput (i);
        }
        else if (key == "inputport")
        {
            const auto parts = split (value, '|', 2);
            if (parts.size() != 2 || parts[1].empty())
                continue;
            auto i = p.input (parts[1]);
            i.name = parts[1];
            i.port = std::clamp (toInt (trim (parts[0]), -1), -1, 255);
            p.setInput (i);
        }
        else if (key == "linkset") // (the settings of the link read just before)
        {
            const auto parts = split (value, '|', 4);
            if (parts.size() != 4 || ! lastLinkKept)
                continue;
            auto& l = p.globalLinks.back();
            l.port = std::clamp (toInt (trim (parts[0]), -1), -1, 255);
            l.smooth = trim (parts[1]) == "1";
            l.smoothing = std::clamp (toInt (trim (parts[2]), 469), -1024, 1024);
            l.formula = trim (parts[3]);
        }
        else if (key == "linkmode") // (the mode of the link read just before; round 190cs)
        {
            if (lastLinkKept)
                p.globalLinks.back().mode = std::clamp (toInt (trim (value), 0), 0, 4);
        }
        else if (key == "linkrange") // (the range of the link read just before; round 190hp)
        {
            const auto parts = split (value, '|', 2);
            if (parts.size() != 2 || ! lastLinkKept)
                continue;
            const auto number = [] (const std::string& t, float fallback) {
                char* end = nullptr;
                const auto v = std::strtod (t.c_str(), &end);
                return end != t.c_str() && std::isfinite (v) ? std::clamp ((float) v, 0.0f, 1.0f) : fallback;
            };
            p.globalLinks.back().min = number (trim (parts[0]), 0.0f);
            p.globalLinks.back().max = number (trim (parts[1]), 1.0f);
        }
        else if (key == "output")
        {
            const auto parts = split (value, '|', 5);
            if (parts.size() != 5 || parts[4].empty())
                continue;
            MidiOutputPrefs o;
            o.masterSync = trim (parts[0]) == "1";
            o.syncType = trim (parts[1]);
            o.offsetMs = std::clamp (toInt (trim (parts[2]), 0), -1000, 1000);
            o.allNotesOff = trim (parts[3]) == "1";
            o.name = parts[4];
            o.port = p.output (o.name).port; // (an "outputport" line may come first in a hand-edited file)
            p.setOutput (o);
        }
        else if (key == "outputport") // (round 190jl)
        {
            const auto parts = split (value, '|', 2);
            if (parts.size() != 2 || parts[1].empty())
                continue;
            auto o = p.output (parts[1]);
            o.port = std::clamp (toInt (trim (parts[0]), -1), -1, 255);
            p.setOutput (o);
        }
        else if (key == "clockin")
        {
            const auto parts = split (value, '|', 2);
            if (parts.size() != 2)
                continue;
            p.clockOffsetMs = std::clamp (toInt (trim (parts[0]), 0), -1000, 1000);
            p.clockInput = parts[1];
        }
        else if (key == "link" || key == "notelink")
        {
            const auto parts = split (value, '|', 6);
            if (parts.size() != 6)
            {
                lastLinkKept = false;
                continue;
            }
            GlobalLink l;
            l.cc = std::clamp (toInt (trim (parts[0]), 0), 0, 127) + (key == "notelink" ? 256 : 0);
            l.channel = std::clamp (toInt (trim (parts[1]), -1), -1, 15);
            l.kind = std::max (0, toInt (trim (parts[2]), 0));
            l.index = toInt (trim (parts[3]), 0);
            l.slot = toInt (trim (parts[4]), 0);
            l.param = toInt (trim (parts[5]), 0);
            // AutomationTargetKind::channelVolume ... channelAdjust (round 190hp: sends, VCAs and the Levels adjustments
            // were dropped here before, so their global links went at the next start)
            lastLinkKept = l.kind > 0 && l.kind <= 11;
            if (lastLinkKept)
                p.globalLinks.push_back (l);
        }
        else if (key == "globalmap") // (round 190hp)
        {
            const auto parts = split (value, '|', 5);
            if (parts.size() != 5)
                continue;
            GlobalMapping m;
            m.action = toInt (trim (parts[0]), 0);
            m.channel = std::clamp (toInt (trim (parts[1]), -1), -1, 15);
            m.number = toInt (trim (parts[2]), -1);
            m.port = std::clamp (toInt (trim (parts[3]), -1), -1, 255);
            m.scene = std::max (-1, toInt (trim (parts[4]), -1));
            // the actions a mapping for every project may have (RemoteAction: sceneLaunch 2, stopAllClips 4, play 5 ...
            // metronome 9; round gap190og: also those remotemap::canBeGlobal took since — round 190kc's crossfader
            // positions and relative strip 10 ... 16, and overdub, loop, punch-in, punch-out 18 ... 21), a controller
            // 0..127 or a key 256..383
            const auto action = m.action == 2 || (m.action >= 4 && m.action <= 16) || (m.action >= 18 && m.action <= 21);
            const auto number = (m.number >= 0 && m.number < 128) || (m.number >= 256 && m.number < 384);
            if (action && number && (m.action != 2 || m.scene >= 0)
                && std::find (p.globalMappings.begin(), p.globalMappings.end(), m) == p.globalMappings.end())
                p.globalMappings.push_back (m);
        }
    }

    return p;
}

bool pickupReached (float parameter, float previous, float incoming, float tolerance) noexcept
{
    if (std::abs (incoming - parameter) <= tolerance)
        return true;
    if (previous < 0.0f)
        return false;
    // crossed it between the last value and this one
    return (previous - parameter) * (incoming - parameter) < 0.0f;
}

bool pickupUpdate (PickupState& state, float parameter, float incoming, float tolerance) noexcept
{
    if (state.caught && std::abs (parameter - state.lastSet) > tolerance)
        state.caught = false; // moved by the mouse, automation or an undo
    if (! state.caught)
        state.caught = pickupReached (parameter, state.lastController, incoming, tolerance);
    state.lastController = incoming;
    if (state.caught)
        state.lastSet = incoming;
    return state.caught;
}

std::optional<float> valueScalingUpdate (PickupState& state, float parameter, float incoming, float tolerance) noexcept
{
    if (state.caught && std::abs (parameter - state.lastSet) > tolerance)
        state.caught = false; // moved by the mouse, automation or an undo
    const auto previous = state.lastController;
    state.lastController = incoming;
    if (! state.caught && std::abs (incoming - parameter) <= tolerance)
        state.caught = true;
    if (state.caught)
    {
        state.lastSet = incoming;
        return incoming;
    }
    if (previous < 0.0f)
        return std::nullopt; // (where the controller is: known from now on)
    auto next = parameter;
    if (incoming > previous) // up: the rest of the way to the top shrinks or stretches to the controller's
        next = parameter + (incoming - previous) * (1.0f - parameter) / std::max (1.0e-6f, 1.0f - previous);
    else if (incoming < previous)
        next = parameter - (previous - incoming) * parameter / std::max (1.0e-6f, previous);
    next = std::clamp (next, 0.0f, 1.0f);
    if (std::abs (next - incoming) <= tolerance)
        state.caught = true; // (they meet at an end of the range)
    state.lastSet = state.caught ? incoming : next;
    return state.caught ? incoming : next;
}

// --- plugin manager ---------------------------------------------------------------------------------------------

std::vector<int> visiblePlugins (const std::vector<PluginRow>& rows, const std::string& query, PluginFilter filter, PluginSort sort, bool descending)
{
    std::vector<std::string> words;
    {
        std::istringstream in (lower (query));
        std::string w;
        while (in >> w)
            words.push_back (w);
    }

    std::vector<int> out;
    for (int i = 0; i < (int) rows.size(); ++i)
    {
        const auto& r = rows[(std::size_t) i];
        switch (filter)
        {
            case PluginFilter::instruments: if (! r.instrument || r.status == PluginStatus::failed || r.status == PluginStatus::notVerified) continue; break;
            case PluginFilter::effects: if (r.instrument || r.status == PluginStatus::failed || r.status == PluginStatus::notVerified) continue; break;
            case PluginFilter::favourites: if (! r.favourite) continue; break;
            case PluginFilter::failed: if (r.status == PluginStatus::ok || r.status == PluginStatus::notVerified) continue; break;
            case PluginFilter::hidden: if (! r.hidden) continue; break;
            case PluginFilter::all: break;
        }

        const auto hay = lower (r.name + "\n" + r.vendor + "\n" + r.format + "\n" + r.category + "\n" + r.file);
        if (std::all_of (words.begin(), words.end(), [&hay] (const std::string& w) { return hay.find (w) != std::string::npos; }))
            out.push_back (i);
    }

    auto key = [&rows, sort] (int i) -> std::string {
        const auto& r = rows[(std::size_t) i];
        switch (sort)
        {
            case PluginSort::vendor: return lower (r.vendor);
            case PluginSort::format: return lower (r.format);
            case PluginSort::type: return r.instrument ? "0" : "1";
            case PluginSort::status: return std::to_string ((int) r.status);
            case PluginSort::name: break;
        }
        return lower (r.name);
    };

    std::stable_sort (out.begin(), out.end(), [&] (int a, int b) {
        const auto ka = key (a), kb = key (b);
        if (ka != kb)
            return descending ? ka > kb : ka < kb;
        return lower (rows[(std::size_t) a].name) < lower (rows[(std::size_t) b].name);
    });
    return out;
}

std::set<std::string> parseFavourites (const std::string& text)
{
    std::set<std::string> out;
    std::istringstream in (text);
    std::string line;
    while (std::getline (in, line))
        if (const auto t = trim (line); ! t.empty())
            out.insert (t);
    return out;
}

std::string formatFavourites (const std::set<std::string>& ids)
{
    std::string out;
    for (const auto& id : ids)
        out += id + "\n";
    return out;
}

std::map<std::string, std::string> parsePluginNames (const std::string& text)
{
    std::map<std::string, std::string> out;
    std::istringstream in (text);
    std::string line;
    while (std::getline (in, line))
    {
        const auto tab = line.find ('\t');
        if (tab == std::string::npos)
            continue;
        const auto key = trim (line.substr (0, tab)), name = trim (line.substr (tab + 1));
        if (! key.empty() && ! name.empty())
            out[key] = name;
    }
    return out;
}

std::string formatPluginNames (const std::map<std::string, std::string>& names)
{
    std::string out;
    for (const auto& [key, name] : names)
        if (! key.empty() && ! name.empty() && key.find_first_of ("\t\n") == std::string::npos && name.find_first_of ("\t\n") == std::string::npos)
            out += key + "\t" + name + "\n";
    return out;
}

int uniqueTypeAhead (const std::vector<std::string>& labels, char typed)
{
    const auto lowerChar = [] (char c) { return (char) std::tolower ((unsigned char) c); };
    if (typed == 0 || std::isspace ((unsigned char) typed))
        return -1;
    int found = -1;
    for (int i = 0; i < (int) labels.size(); ++i)
        if (! labels[(std::size_t) i].empty() && lowerChar (labels[(std::size_t) i][0]) == lowerChar (typed))
        {
            if (found >= 0)
                return -1; // several: ambiguous
            found = i;
        }
    return found;
}

int nextTypeAhead (const std::vector<std::string>& labels, const std::vector<bool>& selectable, int current, char typed)
{
    const auto lowerChar = [] (char c) { return (char) std::tolower ((unsigned char) c); };
    if (typed == 0 || std::isspace ((unsigned char) typed) || labels.empty())
        return -1;
    const auto n = (int) labels.size();
    const auto start = current >= 0 && current < n ? current + 1 : 0;
    for (int k = 0; k < n; ++k)
    {
        const auto i = (start + k) % n;
        if (i < (int) selectable.size() && ! selectable[(std::size_t) i])
            continue;
        const auto& label = labels[(std::size_t) i];
        const auto first = label.find_first_not_of (' ');
        if (first != std::string::npos && lowerChar (label[first]) == lowerChar (typed))
            return i;
    }
    return -1;
}
} // namespace lynx::prefs
