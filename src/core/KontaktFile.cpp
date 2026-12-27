#include "core/KontaktFile.h"
#include "core/StateWords.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <set>

#include "core/Inflate.h"
#include "core/XmlLite.h"

namespace lynx::msimport::kontakt
{
namespace
{
std::uint32_t u32 (const std::uint8_t* p) { std::uint32_t v; std::memcpy (&v, p, 4); return v; }
std::uint64_t u64 (const std::uint8_t* p) { std::uint64_t v; std::memcpy (&v, p, 8); return v; }
std::uint32_t swap (std::uint32_t v) { return v >> 24 | (v >> 8 & 0xFF00) | (v << 8 & 0xFF0000) | v << 24; }

constexpr std::size_t kMaxPreset = (std::size_t) 64 << 20; // a decoded preset / XML (large libraries: a few MB)

// ------------------------------------------------------------------------------------------------ bounded reading
struct Cursor
{
    const std::uint8_t* p = nullptr;
    std::size_t n = 0, at = 0;
    bool ok = true;

    bool has (std::size_t k) const { return ok && at <= n && k <= n - at; }
    const std::uint8_t* take (std::size_t k)
    {
        if (! has (k)) { ok = false; return nullptr; }
        const auto* q = p + at;
        at += k;
        return q;
    }
    std::uint8_t u8() { const auto* q = take (1); return q ? *q : 0; }
    std::uint16_t u16() { const auto* q = take (2); return q ? (std::uint16_t) (q[0] | q[1] << 8) : 0; }
    std::uint32_t u32v() { const auto* q = take (4); return q ? kontakt::u32 (q) : 0; }
    std::int32_t s32() { return (std::int32_t) u32v(); }
    float f32() { const auto v = u32v(); float f; std::memcpy (&f, &v, 4); return f; }
    double f64() { const auto* q = take (8); double d = 0.0; if (q) std::memcpy (&d, q, 8); return d; }
    void skip (std::size_t k) { take (k); }
    std::size_t left() const { return ok && at <= n ? n - at : 0; }
    // a UTF-16 LE string after its u32 count of code units, as UTF-8
    std::string utf16()
    {
        const auto count = u32v();
        if (! ok || count > 100000 || ! has ((std::size_t) count * 2))
        {
            ok = false;
            return {};
        }
        const auto* q = take ((std::size_t) count * 2);
        std::string out;
        for (std::uint32_t i = 0; i < count; ++i)
        {
            std::uint32_t c = (std::uint32_t) (q[2 * i] | q[2 * i + 1] << 8);
            if (c >= 0xD800 && c < 0xDC00 && i + 1 < count)
            {
                const std::uint32_t lo = (std::uint32_t) (q[2 * i + 2] | q[2 * i + 3] << 8);
                if (lo >= 0xDC00 && lo < 0xE000)
                    c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00), ++i;
            }
            if (c == 0xFFFC)
                c = 0xFC; // (Kontakt 4 writes U+FFFC for ü in author names)
            if (c < 0x80) out += (char) c;
            else if (c < 0x800) { out += (char) (0xC0 | c >> 6); out += (char) (0x80 | (c & 0x3F)); }
            else if (c < 0x10000) { out += (char) (0xE0 | c >> 12); out += (char) (0x80 | (c >> 6 & 0x3F)); out += (char) (0x80 | (c & 0x3F)); }
            else { out += (char) (0xF0 | c >> 18); out += (char) (0x80 | (c >> 12 & 0x3F)); out += (char) (0x80 | (c >> 6 & 0x3F)); out += (char) (0x80 | (c & 0x3F)); }
        }
        return out == "(null)" ? std::string() : out;
    }
};

// ------------------------------------------------------------------------------------------------ the neutral instrument
struct KEnvelope
{
    bool has = false;
    double attack = 0.0, hold = 0.0, decay = 0.0, sustain = 1.0, release = 0.0; // seconds, level
};

struct KGroup
{
    std::string name;
    double volume = 1.0, pan = 0.0, tune = 1.0;  // linear, −1 … 1, frequency ratio
    bool keyTracking = true, releaseTrigger = false, muted = false, sequencerOnly = false, reverse = false;
    int voiceGroup = -1;
    int roundRobin = 0;                           // 0 none, 1 cycle, 2 random
    int switchLow = -1, switchHigh = -1;
    bool unknownSwitch = false;                   // a key switch whose keys are not known (XML instruments)
    bool filter = false;
    KEnvelope env;
};

struct KZone
{
    int group = 0;
    int lowKey = 0, highKey = 127, lowVel = 1, highVel = 127, root = 60;
    double volume = 1.0, pan = 0.0, tune = 1.0;
    std::int64_t start = 0;
    bool customEnd = false;
    std::string path;                             // as stored ('/' separators); "" = none
    bool libraryPath = false;
    int loopMode = 0;                             // 0 none, 1 until end, 2 until release, 3 one-shot
    bool alternating = false;
    std::int64_t loopStart = 0, loopLength = 0;
};

struct KProgram
{
    std::string name;
    double volume = 1.0, pan = 0.0, tune = 1.0;
    int transpose = 0, defaultSwitch = -1;
    bool scripts = false, envelopesUnread = false;
    std::vector<KGroup> groups;
    std::vector<KZone> zones;
};

std::string folderOf (const std::string& path)
{
    const auto sep = path.find_last_of ("\\/");
    return sep == std::string::npos ? std::string() : path.substr (0, sep);
}

std::string join (const std::string& folder, const std::string& rest, char sep)
{
    if (folder.empty())
        return rest;
    std::string r = rest;
    for (auto& c : r)
        if (c == '/' || c == '\\')
            c = sep;
    return folder + sep + r;
}

// "a/b/../c" → "a/c" (the separator kept)
std::string normalised (const std::string& path, char sep)
{
    std::vector<std::string> parts;
    std::string cur;
    const bool absolute = ! path.empty() && (path[0] == '/' || path[0] == '\\');
    for (std::size_t i = 0; i <= path.size(); ++i)
    {
        if (i == path.size() || path[i] == '/' || path[i] == '\\')
        {
            if (cur == "..")
            {
                if (! parts.empty() && parts.back() != "..")
                    parts.pop_back();
                else if (! absolute)
                    parts.push_back (cur);
            }
            else if (! cur.empty() && cur != ".")
                parts.push_back (cur);
            cur.clear();
        }
        else
            cur += path[i];
    }
    std::string out = absolute ? std::string (1, sep) : std::string();
    for (std::size_t i = 0; i < parts.size(); ++i)
        out += (i == 0 ? "" : std::string (1, sep)) + parts[i];
    return out;
}

bool isAbsolute (const std::string& p)
{
    return (! p.empty() && (p[0] == '/' || p[0] == '\\')) || (p.size() > 2 && p[1] == ':' && (p[2] == '/' || p[2] == '\\'));
}

std::string resolveSample (const std::string& stored, const std::string& instrumentFile, const Access& a)
{
    if (stored.empty())
        return {};
    const auto sep = a.separator;
    const auto folder = folderOf (instrumentFile);
    const auto name = fileNameOf (stored);
    auto exists = [&a] (const std::string& p) { return ! p.empty() && a.exists && a.exists (p); };
    if (isAbsolute (stored))
    {
        auto local = stored;
        for (auto& c : local)
            if (c == '/' || c == '\\')
                c = sep;
        if (exists (local))
            return local;
        // an author's path on another machine: its tail below the instrument's folder ("Samples/x.wav", "x.wav")
        std::vector<std::string> parts;
        std::string cur;
        for (const auto c : stored)
        {
            if (c == '/' || c == '\\') { if (! cur.empty()) parts.push_back (cur); cur.clear(); }
            else cur += c;
        }
        if (! cur.empty())
            parts.push_back (cur);
        std::string tail;
        for (std::size_t k = 0; k < parts.size() && k < 4; ++k)
        {
            tail = parts[parts.size() - 1 - k] + (tail.empty() ? "" : "/" + tail);
            if (auto p = join (folder, tail, sep); exists (p))
                return p;
        }
    }
    else
    {
        if (auto p = normalised (join (folder, stored, sep), sep); exists (p))
            return p;
        if (a.separator == '/')
            if (auto q = existingPathIgnoringCase (normalised (join (folder, stored, sep), sep)); exists (q))
                return q;
    }
    if (auto p = join (folder, name, sep); exists (p))
        return p;
    if (a.findBelow)
    {
        if (auto p = a.findBelow (folder, name); exists (p))
            return p;
        if (const auto up = folderOf (folder); ! up.empty())
            if (auto p = a.findBelow (up, name); exists (p))
                return p;
    }
    return {};
}

double semitonesOf (double ratio) { return ratio > 0.0 ? 12.0 * std::log2 (ratio) : 0.0; }

// The neutral instrument as a DirectWave program (the combining rules: volumes multiply, pans add, tunes multiply)
std::optional<Program> toProgram (const KProgram& k, const std::string& path, const Access& access, Report& report)
{
    Program program;
    program.name = k.name.empty() ? fileNameOf (path) : k.name;
    if (const auto dot = program.name.find_last_of ('.'); k.name.empty() && dot != std::string::npos)
        program.name = program.name.substr (0, dot);
    report.name = program.name;
    int missing = 0, library = 0, muted = 0, sequencer = 0, ends = 0, holds = 0, filters = 0, reversed = 0, unknownSwitch = 0;
    bool cycle = false, random = false;
    std::map<std::string, std::string> found; // stored path → resolved
    for (const auto& z : k.zones)
    {
        if (z.group < 0 || z.group >= (int) k.groups.size())
            continue;
        const auto& g = k.groups[(std::size_t) z.group];
        if (g.muted) { ++muted; continue; }
        if (g.sequencerOnly) { ++sequencer; continue; }
        if (z.libraryPath) { ++library; continue; }
        if (z.path.empty())
            continue;
        Zone o;
        auto it = found.find (z.path);
        if (it == found.end())
            it = found.emplace (z.path, resolveSample (z.path, path, access)).first;
        o.path = it->second;
        if (o.path.empty())
        {
            ++missing;
            continue;
        }
        o.name = fileNameOf (o.path);
        o.lowKey = std::clamp (z.lowKey, 0, 127);
        o.highKey = std::clamp (z.highKey, o.lowKey, 127);
        o.lowVel = std::clamp (z.lowVel, 0, 127);
        o.highVel = std::clamp (z.highVel, o.lowVel, 127);
        o.root = std::clamp (z.root, 0, 127);
        const auto level = z.volume * g.volume * k.volume;
        o.gainDb = level > 0.0 ? std::max (-150.0, 20.0 * std::log10 (level)) : -150.0;
        o.pan = std::clamp (z.pan + g.pan + k.pan, -1.0, 1.0);
        const auto cents = (int) std::lround ((semitonesOf (z.tune * g.tune * k.tune) + k.transpose) * 100.0);
        o.coarse = cents / 100;
        o.fine = cents % 100;
        o.keyTrack = g.keyTracking ? 100 : 0;
        o.offset = std::max<std::int64_t> (0, z.start);
        ends += z.customEnd ? 1 : 0;
        reversed += g.reverse ? 1 : 0;
        filters += g.filter ? 1 : 0;
        if (g.voiceGroup >= 1)
            o.exclusiveGroup = std::min (g.voiceGroup, 255);
        if (z.loopMode == 3)
            o.loopMode = 1;
        else if ((z.loopMode == 1 || z.loopMode == 2) && z.loopLength > 1)
        {
            o.loopMode = z.loopMode == 2 ? 3 : (z.alternating ? 4 : 2);
            o.loopStart = std::max<std::int64_t> (0, z.loopStart);
            o.loopEnd = o.loopStart + z.loopLength;
        }
        if (g.env.has)
        {
            o.attack = g.env.attack;
            o.decay = g.env.decay;
            o.sustain = std::clamp (g.env.sustain, 0.0, 1.0);
            o.release = g.env.release;
            holds += g.env.hold > 0.002 ? 1 : 0;
        }
        if (g.roundRobin != 0)
        {
            o.altGroup = g.roundRobin == 2 ? 2 : 1;
            (g.roundRobin == 2 ? random : cycle) = true;
        }
        if (g.releaseTrigger)
        {
            o.trigger = 1;
            o.loopMode = 0;
            o.loopStart = o.loopEnd = 0;
            o.exclusiveGroup = 0;
        }
        if (g.switchLow >= 0)
        {
            o.switchLow = g.switchLow;
            o.switchHigh = std::max (g.switchLow, g.switchHigh);
            o.switchDefault = k.defaultSwitch;
        }
        unknownSwitch += g.unknownSwitch ? 1 : 0;
        program.zones.push_back (std::move (o));
    }
    if (cycle)
        program.groups.push_back (Group { 1, 1 });
    if (random)
        program.groups.push_back (Group { 2, 2 });
    report.missingSamples = missing;
    auto& s = report.skipped;
    if (k.scripts)
        s.push_back ("the instrument's scripts: only its samples and their mapping were imported");
    if (missing > 0)
        s.push_back (std::to_string (missing) + " zone(s) whose sample was not found next to the instrument or below its folder");
    if (library > 0)
        s.push_back (std::to_string (library) + " zone(s) whose samples live inside a Kontakt library container (NKX)");
    if (muted > 0)
        s.push_back (std::to_string (muted) + " zone(s) of muted groups");
    if (sequencer > 0)
        s.push_back (std::to_string (sequencer) + " zone(s) of groups the slice sequencer plays");
    if (unknownSwitch > 0)
        s.push_back (std::to_string (unknownSwitch) + " zone(s) of key-switched groups whose switch keys are not stored readably (they play on every note)");
    if (ends > 0)
        s.push_back (std::to_string (ends) + " zone(s) with a sample end before the file's end (DirectWave plays to the end)");
    if (holds > 0)
        s.push_back ("the envelope hold of " + std::to_string (holds) + " zone(s)");
    if (reversed > 0)
        s.push_back (std::to_string (reversed) + " zone(s) of reversed groups");
    if (filters > 0)
        s.push_back ("the group filters and insert effects of " + std::to_string (filters) + " zone(s)");
    if (k.envelopesUnread)
        s.push_back ("the groups' envelopes (binary Kontakt instruments: DirectWave's default envelope plays)");
    s.push_back ("not converted: LFOs and the other modulators, crossfades, Kontakt's own effects");
    if (program.zones.empty())
    {
        report.error = k.zones.empty() ? "The Kontakt instrument holds no zone (an instrument that is only a script)."
                                        : missing > 0 ? "None of the instrument's samples was found next to it or below its folder."
                                                      : "No zone of this Kontakt instrument could be imported.";
        return std::nullopt;
    }
    report.zones = (int) program.zones.size();
    return program;
}

// ------------------------------------------------------------------------------------------------ XML (Kontakt 1, 2)
// the <V name value> pairs of an element (in its <Parameters> child, or directly inside it)
std::map<std::string, std::string> values (const xml::Element& e)
{
    std::map<std::string, std::string> out;
    if (! e)
        return out;
    const auto holder = e.child ("Parameters") ? e.child ("Parameters") : e;
    for (const auto& v : holder.children ("V"))
        out[v.attr ("name")] = v.attr ("value");
    return out;
}

double num (const std::map<std::string, std::string>& m, const char* key, double fallback)
{
    const auto it = m.find (key);
    if (it == m.end() || it->second.empty())
        return fallback;
    char* end = nullptr;
    const auto v = std::strtod (it->second.c_str(), &end);
    return end != it->second.c_str() && std::isfinite (v) ? v : fallback;
}

bool yes (const std::map<std::string, std::string>& m, const char* key)
{
    const auto it = m.find (key);
    return it != m.end() && (it->second == "yes" || it->second == "true" || it->second == "1");
}

std::string str (const std::map<std::string, std::string>& m, const char* key)
{
    const auto it = m.find (key);
    return it == m.end() ? std::string() : it->second;
}

// the group's volume envelope: the internal modulator on "volume", not bypassed, with an intensity
KEnvelope envelopeOf (const xml::Element& group, bool k2)
{
    KEnvelope env;
    for (const auto& list : group.children ("IntModulators"))
        for (const auto& mod : list.children (k2 ? "K2_IntMod" : "NiSS_IntMod"))
        {
            const auto mv = values (mod);
            if (yes (mv, "bypass"))
                continue;
            std::string target = str (mv, "target");
            double intensity = num (mv, "intensity", 0.0);
            if (k2)
                if (const auto targets = mod.child ("Targets"))
                    if (const auto t = targets.child ("Target"))
                    {
                        const auto tv = values (t);
                        target = str (tv, "target");
                        intensity = num (tv, "intensity", 0.0);
                    }
            if (target != "volume" || intensity == 0.0)
                continue;
            const auto e = mod.child ("Envelope");
            if (! e)
                continue;
            const auto type = e.attr ("type");
            const auto ev = values (e);
            env.has = true;
            if (type == "dbd")
            {
                const auto d1 = num (ev, "decay1", 0.0), br = num (ev, "break", 0.0), d2 = num (ev, "decay2", 0.0);
                env.attack = 0.0;
                env.decay = (br == 0.0 ? d1 : d1 + d2) / 1000.0;
                env.sustain = 0.0;
                env.release = env.decay;
            }
            else
            {
                env.attack = num (ev, "attack", 0.0) / 1000.0;
                env.hold = num (ev, "hold", 0.0) / 1000.0;
                env.decay = num (ev, "decay", 0.0) / 1000.0;
                if (type == "ahd")
                {
                    env.sustain = 0.0;
                    env.release = env.decay;
                }
                else
                {
                    env.sustain = num (ev, "sustain", 1.0);
                    env.release = num (ev, "release", 0.0) / 1000.0;
                }
            }
            return env;
        }
    return env;
}

std::optional<KProgram> readXml (const std::string& text, bool k2, Report& report)
{
    xml::Document doc;
    std::string why;
    if (! doc.parse (text, &why))
    {
        report.error = "The Kontakt instrument's XML could not be read (" + why + ").";
        return std::nullopt;
    }
    const auto prog = doc.root().name() == (k2 ? "K2_Program" : "NiSS_Program") ? doc.root() : doc.root().find (k2 ? "K2_Program" : "NiSS_Program");
    if (! prog)
    {
        report.error = "The file holds no Kontakt instrument (a multi, .nkm, is not imported).";
        return std::nullopt;
    }
    KProgram k;
    k.name = prog.attr ("name");
    const auto pv = values (prog);
    k.volume = num (pv, k2 ? "volume" : "masterVolume", num (pv, "volume", 1.0));
    const double panRaw = num (pv, k2 ? "pan" : "masterPan", num (pv, "pan", k2 ? 0.0 : 0.5));
    k.pan = k2 ? panRaw : (panRaw - 0.5) / 0.5;
    // (Kontakt 3 / 4.1, program version 0.8 and later: the program's and the groups' tune are octaves, 0 = none)
    const bool octaves = k2 && std::strtod (prog.attr ("version").c_str(), nullptr) >= 0.8 - 1e-9;
    const double progTune = num (pv, k2 ? "tune" : "masterTune", num (pv, "tune", octaves ? 0.0 : 1.0));
    k.tune = octaves ? std::pow (2.0, progTune) : progTune;
    k.transpose = (int) std::lround (num (pv, "transpose", 0.0));
    const auto ks = (int) std::lround (num (pv, "defaultKeyKeySwitch", -1.0));
    k.defaultSwitch = ks >= 0 && ks <= 127 ? ks : -1;
    if (const auto scripts = prog.child ("Scripts"); scripts && ! scripts.children().empty())
        k.scripts = true;

    std::map<int, int> groupAt; // the group's index attribute → its place
    if (const auto groups = prog.child ("Groups"))
        for (const auto& g : groups.children (k2 ? "K2_Group" : "NiSS_Group"))
        {
            KGroup kg;
            kg.name = g.attr ("name");
            const auto gv = values (g);
            kg.volume = num (gv, "volume", 1.0);
            const double gp = num (gv, "pan", k2 ? 0.0 : 0.5);
            kg.pan = k2 ? gp : (gp - 0.5) / 0.5;
            const double gt = num (gv, "tune", octaves ? 0.0 : 1.0);
            kg.tune = octaves ? std::pow (2.0, gt) : gt;
            kg.keyTracking = str (gv, "keyTracking").empty() || yes (gv, "keyTracking");
            kg.reverse = yes (gv, "reverse");
            kg.releaseTrigger = yes (gv, "releaseTrigger");
            kg.voiceGroup = (int) std::lround (num (gv, "voiceGroup", -1.0));
            kg.muted = yes (gv, k2 ? "muted" : "m_bMuted") || yes (gv, "muted");
            // the start criteria (GroupStart > StartCriteria): round robin, random, the sequencer, key switches
            for (const auto& holder : g.children ("GroupStart"))
                for (const auto& sc : holder.children ("StartCriteria"))
                {
                    const auto sv = values (sc);
                    const auto mode = str (sv, "mode");
                    if (yes (sv, "sequencerOnly"))
                        kg.sequencerOnly = true;
                    if (mode.rfind ("cycle", 0) == 0)
                        kg.roundRobin = mode.find ("random") != std::string::npos ? 2 : 1;
                    else if (mode.find ("key") != std::string::npos)
                        kg.unknownSwitch = true;
                }
            // a filter on the group (Kontakt 1: <Filter>; Kontakt 2: an insert effect holding a <Filter>)
            if (const auto f = g.child ("Filter"); f && ! yes (values (f), "bypass"))
                kg.filter = true;
            if (const auto fx = g.child ("GroupInsertFX"); fx && fx.find ("Filter"))
                kg.filter = true;
            kg.env = envelopeOf (g, k2);
            groupAt[std::atoi (g.attr ("index").c_str())] = (int) k.groups.size();
            k.groups.push_back (std::move (kg));
        }
    if (k.groups.empty())
        k.groups.push_back (KGroup {});
    if (const auto zones = prog.child ("Zones"))
        for (const auto& z : zones.children (k2 ? "K2_Zone" : "NiSS_Zone"))
        {
            KZone kz;
            const auto gi = std::atoi (z.attr ("groupIdx").c_str());
            kz.group = groupAt.count (gi) ? groupAt[gi] : (k.groups.size() == 1 ? 0 : -1);
            const auto zv = values (z);
            kz.lowKey = wholeOf (num (zv, "lowKey", 0.0));
            kz.highKey = wholeOf (num (zv, "highKey", 127.0));
            kz.lowVel = wholeOf (num (zv, "lowVelocity", 1.0));
            kz.highVel = wholeOf (num (zv, "highVelocity", 127.0));
            kz.root = wholeOf (num (zv, "rootKey", 60.0));
            kz.volume = num (zv, "zoneVolume", 1.0);
            const double zp = num (zv, "zonePan", k2 ? 0.0 : 0.5);
            kz.pan = k2 ? zp : (zp - 0.5) / 0.5;
            kz.tune = num (zv, "zoneTune", 1.0);
            kz.start = wholeOf<std::int64_t> (num (zv, "sampleStart", 0.0));
            kz.customEnd = num (zv, "sampleEnd", 0.0) != 0.0;
            if (const auto smp = z.child ("Sample"))
            {
                const auto sv = values (smp);
                std::string stored;
                for (const auto* key : { "file_ex2", "file", "file_ex" })
                    if (stored.empty())
                        stored = str (sv, key);
                kz.path = decodeK2Path (stored, &kz.libraryPath);
            }
            if (const auto loops = z.child ("Loops"))
                for (const auto& l : loops.children ("Loop"))
                {
                    const auto lv = values (l);
                    const auto mode = str (lv, "mode");
                    if (mode == "oneshot")
                    {
                        kz.loopMode = 3;
                        break;
                    }
                    if (mode != "until_end" && mode != "until_release")
                        continue;
                    kz.loopMode = mode == "until_release" ? 2 : 1;
                    kz.loopStart = wholeOf<std::int64_t> (num (lv, "loopStart", 0.0));
                    kz.loopLength = wholeOf<std::int64_t> (num (lv, "loopLength", 0.0));
                    kz.alternating = yes (lv, "alternatingLoop");
                    break;
                }
            k.zones.push_back (std::move (kz));
        }
    return k;
}

// ------------------------------------------------------------------------------------------------ the binary preset
// An object: u16 id, u32 body size, the body
struct Obj
{
    std::uint16_t id = 0;
    const std::uint8_t* body = nullptr;
    std::size_t size = 0;
};

std::vector<Obj> objects (const std::uint8_t* p, std::size_t n, bool& ok)
{
    std::vector<Obj> out;
    Cursor c { p, n };
    while (c.left() >= 6 && out.size() < 100000)
    {
        Obj o;
        o.id = c.u16();
        o.size = c.u32v();
        o.body = c.take (o.size);
        if (! c.ok)
        {
            ok = false;
            break;
        }
        out.push_back (o);
    }
    return out;
}

// A structured body: flag 1, u16 version, the private data, the public data, the children (an object list)
struct Structured
{
    int version = 0;
    const std::uint8_t* pub = nullptr;
    std::size_t pubSize = 0;
    const std::uint8_t* kids = nullptr;
    std::size_t kidsSize = 0;
    bool ok = false;
};

Structured structured (Cursor& c)
{
    Structured s;
    const auto flag = c.u8();
    if (! c.ok)
        return s;
    if (flag == 0)
    {
        s.pubSize = c.left();
        s.pub = c.take (s.pubSize);
        s.ok = c.ok;
        return s;
    }
    s.version = c.u16();
    c.skip (c.u32v());
    s.pubSize = c.u32v();
    s.pub = c.take (s.pubSize);
    s.kidsSize = c.u32v();
    s.kids = c.take (s.kidsSize);
    s.ok = c.ok;
    return s;
}

Structured structuredOf (const Obj& o)
{
    Cursor c { o.body, o.size };
    return structured (c);
}

// a file list path: segments (drive, folders, parent, file name; type 8: inside an NKX library)
std::string listPath (Cursor& c, bool& library)
{
    const auto segments = c.u32v();
    if (segments > 1000)
    {
        c.ok = false;
        return {};
    }
    std::string out;
    for (std::uint32_t i = 0; i < segments && c.ok; ++i)
    {
        switch (c.u8())
        {
            case 0:
            {
                const auto* d = c.take (2);
                if (d != nullptr && d[0] != ' ' && d[0] != 0)
                    out += std::string (1, (char) d[0]) + ":/";
                else
                    out += "/";
                break;
            }
            case 1:
            {
                auto d = c.utf16();
                if (d.empty())
                    out += "/";
                else
                {
                    while (! d.empty() && (d.back() == ':' || d.back() == '/' || d.back() == '\\'))
                        d.pop_back();
                    out += d + ":/";
                }
                break;
            }
            case 2: out += c.utf16() + "/"; break;
            case 3: out += "../"; break;
            case 4: out += c.utf16(); break;
            case 6: break;
            case 8: c.utf16(); library = true; break;
            case 9: c.utf16(); break;
            default: c.ok = false; break;
        }
    }
    return out;
}

std::vector<std::pair<std::string, bool>> fileList (const Obj& o)
{
    std::vector<std::pair<std::string, bool>> out;
    Cursor c { o.body, o.size };
    auto pathList = [&c] (std::vector<std::pair<std::string, bool>>* into) {
        const auto count = c.s32();
        for (std::int32_t i = 0; i < count && i < 100000 && c.ok; ++i)
        {
            bool lib = false;
            auto p = listPath (c, lib);
            if (into != nullptr && c.ok)
                into->emplace_back (p, lib);
        }
    };
    if (o.id == 0x4B)
    {
        const auto version = c.u16();
        if (version == 3)
        {
            const auto count = c.s32();
            c.skip (8);
            for (std::int32_t i = 0; i + 1 < count && i < 100000 && c.ok; ++i)
            {
                bool lib = false;
                auto p = listPath (c, lib);
                if (! c.ok)
                    break;
                out.emplace_back (p, lib);
                if (c.left() >= 28)
                    c.skip (28);
            }
            return out;
        }
        if (version != 2)
            return out;
    }
    pathList (nullptr); // "special" paths
    pathList (&out);    // the samples
    return out;
}

void readGroup (Cursor& c, KGroup& g)
{
    const auto s = structured (c);
    if (! s.ok)
    {
        c.ok = false;
        return;
    }
    Cursor p { s.pub, s.pubSize };
    g.name = p.utf16();
    g.volume = p.f32();
    g.pan = p.f32();
    g.tune = p.f32();
    g.keyTracking = p.u8() != 0;
    g.reverse = p.u8() != 0;
    g.releaseTrigger = p.u8() != 0;
    p.u8();
    p.s32();
    p.u16();
    g.voiceGroup = p.s32();
    p.s32();
    g.muted = p.u8() != 0;
    if (! p.ok)
        g = KGroup {};
    bool ok = true;
    for (const auto& kid : objects (s.kids, s.kidsSize, ok))
        if (kid.id == 0x38)
        {
            // start criteria: u8 count, 34-byte entries (+1 u16 0x70, +3 u32 mode, +11 / +13 u16 key range)
            Cursor sc { kid.body, kid.size };
            const auto count = sc.u8();
            for (int i = 0; i < count && sc.has (34); ++i)
            {
                const auto* e = sc.take (34);
                if ((e[1] | e[2] << 8) != 0x70)
                    break;
                const auto mode = u32 (e + 3);
                const int lo = e[11] | e[12] << 8, hi = e[13] | e[14] << 8;
                if (mode == 3 || mode == 4)
                    g.roundRobin = mode == 4 ? 2 : 1;
                else if (mode == 1 && lo <= 127 && hi <= 127)
                    g.switchLow = std::min (lo, hi), g.switchHigh = std::max (lo, hi);
                else if (mode == 5)
                    g.sequencerOnly = true;
            }
        }
        else if (kid.id == 0x25)
            g.filter = true;
}

void readZone (Cursor& c, KZone& z, const std::vector<std::pair<std::string, bool>>& files)
{
    const auto s = structured (c);
    if (! s.ok)
    {
        c.ok = false;
        return;
    }
    Cursor p { s.pub, s.pubSize };
    z.start = p.u32v();
    z.customEnd = p.u32v() != 0;
    p.u32v();
    z.lowVel = p.u16();
    z.highVel = p.u16();
    z.lowKey = p.u16();
    z.highKey = p.u16();
    p.skip (8);
    z.root = p.u16();
    z.volume = p.f32();
    z.pan = p.f32();
    z.tune = p.f32();
    if (s.version >= 0x9A)
        p.skip (6);
    if (! p.ok || p.left() < 4)
        return; // (no sample: a script-only zone)
    const auto file = p.s32();
    if (file >= 0 && (std::size_t) file < files.size())
    {
        z.path = files[(std::size_t) file].first;
        z.libraryPath = files[(std::size_t) file].second;
    }
    bool ok = true;
    for (const auto& kid : objects (s.kids, s.kidsSize, ok))
        if (kid.id == 0x39)
        {
            Cursor l { kid.body, kid.size };
            const auto mask = l.u16();
            for (int i = 0; i < 8 && l.ok; ++i)
            {
                if ((mask & (1 << i)) == 0)
                    continue;
                if (l.u16() != 0x60)
                    break;
                const auto mode = l.s32();
                const auto start = l.u32v(), length = l.u32v();
                l.u32v();
                const bool alt = l.u8() != 0;
                l.f32();
                l.u32v();
                if (l.left() > 0)
                    l.u8();
                if (! l.ok)
                    break;
                if (mode == 3)
                {
                    z.loopMode = 3;
                    break;
                }
                if (mode == 1 || mode == 2)
                {
                    z.loopMode = mode;
                    z.loopStart = start;
                    z.loopLength = length;
                    z.alternating = alt;
                    break;
                }
            }
        }
}

std::optional<KProgram> readProgramObject (const Obj& prog, const std::vector<std::pair<std::string, bool>>& files)
{
    const auto s = structuredOf (prog);
    if (! s.ok)
        return std::nullopt;
    KProgram k;
    k.envelopesUnread = true;
    Cursor p { s.pub, s.pubSize };
    k.name = p.utf16();
    p.f64();
    const auto transpose = p.u8();
    k.transpose = transpose > 128 ? (int) transpose - 256 : (int) transpose;
    k.volume = p.f32();
    k.pan = p.f32();
    k.tune = p.f32();
    p.skip (4);
    const auto ks = p.u16();
    k.defaultSwitch = ks <= 127 ? ks : -1;
    if (! p.ok)
        return std::nullopt;
    bool ok = true;
    for (const auto& kid : objects (s.kids, s.kidsSize, ok))
    {
        if (kid.id == 0x06)
            k.scripts = true;
        else if (kid.id == 0x33)
        {
            Cursor c { kid.body, kid.size };
            const auto count = c.u32v();
            for (std::uint32_t i = 0; i < count && i < 4096 && c.ok; ++i)
            {
                KGroup g;
                readGroup (c, g);
                if (c.ok)
                    k.groups.push_back (std::move (g));
            }
        }
        else if (kid.id == 0x34)
        {
            Cursor c { kid.body, kid.size };
            const auto count = c.u32v();
            for (std::uint32_t i = 0; i < count && i < 200000 && c.ok; ++i)
            {
                KZone z;
                z.group = (int) c.u32v();
                readZone (c, z, files);
                if (c.ok)
                    k.zones.push_back (std::move (z));
            }
        }
    }
    return k;
}

// The program of a preset object stream (searched through containers) and the stream's file list
std::optional<KProgram> readPreset (const std::uint8_t* p, std::size_t n, Report& report)
{
    bool ok = true;
    const auto top = objects (p, n, ok);
    std::vector<std::pair<std::string, bool>> files;
    for (const auto& o : top)
        if (o.id == 0x3D || o.id == 0x4B)
            files = fileList (o);
    std::function<std::optional<Obj> (const std::vector<Obj>&, int)> findProgram = [&] (const std::vector<Obj>& list, int depth) -> std::optional<Obj> {
        for (const auto& o : list)
        {
            if (o.id == 0x28)
                return o;
            if (depth < 4 && (o.id == 0x29 || o.id == 0x03 || o.id == 0x37))
            {
                const auto s = structuredOf (o);
                bool ok2 = true;
                if (s.ok)
                    if (auto r = findProgram (objects (s.kids, s.kidsSize, ok2), depth + 1))
                        return r;
            }
        }
        return std::nullopt;
    };
    const auto prog = findProgram (top, 0);
    if (! prog)
    {
        report.error = "The Kontakt preset holds no instrument LYNX SHARE can read (a multi, .nkm, is not imported).";
        return std::nullopt;
    }
    auto k = readProgramObject (*prog, files);
    if (! k)
        report.error = "The Kontakt instrument's data could not be read.";
    return k;
}

// ------------------------------------------------------------------------------------------------ the NI container
// An item = u64 size (with itself), u32 1, "hsin", u32, u32, a 16-byte id, a chain of data chunks (each: u64 size,
// domain, u32 type, u32 version, then the next chunk unless this one is the terminator, type 1, then its own data),
// u32 version, u32 child count, the children (u32 index, domain, u32 type, an item).
struct Walk
{
    std::set<std::uint32_t> types;
    bool encrypted = false, undecodable = false, productIds = false, notKontakt = false;
    std::vector<std::uint8_t> preset;             // the first preset-data chunk's object stream
    bool havePreset = false;
    int budget = 100000;
};

bool walkItem (const std::uint8_t* p, std::size_t n, Walk& w, int depth);

bool walkChunk (const std::uint8_t* p, std::size_t n, std::size_t& used, Walk& w, int depth)
{
    if (n < 20 || --w.budget < 0 || depth > 64)
        return false;
    const auto size = u64 (p);
    if (size < 20 || size > n)
        return false;
    const auto type = u32 (p + 12);
    w.types.insert (type);
    used = (std::size_t) size;
    std::size_t inner = 0;
    if (type != 1 && ! walkChunk (p + 20, (std::size_t) size - 20, inner, w, depth + 1))
        return false;
    const auto* payload = p + 20 + inner;
    const auto payloadSize = (std::size_t) size - 20 - inner;
    Cursor c { payload, payloadSize };
    switch (type)
    {
        case 101: // the authoring application: 2 = Kontakt
        {
            c.u32v();
            c.u8();
            const auto app = c.u32v();
            if (c.ok && app != 2)
                w.notKontakt = true;
            break;
        }
        case 106: // authorization: kind 1 lists the products of a licensed library
        {
            c.u32v();
            if (c.u32v() == 1)
            {
                c.u32v();
                if (c.u32v() > 0 && c.ok)
                    w.productIds = true;
            }
            break;
        }
        case 116: w.encrypted = true; break;
        case 109: // preset data: u32 version, dictionary type, item count, item size S, u32, S bytes
            if (! w.havePreset)
            {
                c.u32v(); c.u32v(); c.u32v();
                const auto s = c.u32v();
                c.u32v();
                if (const auto* d = c.take (s); d != nullptr && s <= kMaxPreset)
                {
                    w.preset.assign (d, d + s);
                    w.havePreset = true;
                }
            }
            break;
        case 115: // a sub-tree: u32 version, u8 compressed (then u32 sizes and FastLZ data), an item
        {
            c.u32v();
            const auto compressed = c.u8();
            if (! c.ok)
                break;
            if (compressed != 0)
            {
                const auto full = c.u32v(), packed = c.u32v();
                const auto* d = c.take (packed);
                const auto decoded = d != nullptr && full <= kMaxPreset ? fastlzDecode (d, packed, full) : std::nullopt;
                if (! decoded)
                    w.undecodable = true;
                else
                    walkItem (decoded->data(), decoded->size(), w, depth + 1);
            }
            else
                walkItem (payload + c.at, c.left(), w, depth + 1);
            break;
        }
        default: break;
    }
    return true;
}

bool walkItem (const std::uint8_t* p, std::size_t n, Walk& w, int depth)
{
    if (n < 40 || depth > 32 || --w.budget < 0)
        return false;
    const auto size = u64 (p);
    if (size < 40 || size > n || u32 (p + 8) != 1 || std::memcmp (p + 12, "hsin", 4) != 0)
        return false;
    std::size_t at = 40, used = 0;
    if (! walkChunk (p + at, (std::size_t) size - at, used, w, depth))
        return false;
    at += used;
    if (at + 8 > size)
        return false;
    const auto children = u32 (p + at + 4);
    at += 8;
    for (std::uint32_t i = 0; i < children && i < 4096; ++i)
    {
        if (at + 12 > size)
            return false;
        at += 12;
        if (! walkItem (p + at, (std::size_t) size - at, w, depth + 1))
            return false;
        at += (std::size_t) u64 (p + at);
    }
    return true;
}

const char* kProtected = "This Kontakt instrument belongs to a protected (encrypted) library. LYNX SHARE does not open protected "
                         "libraries; load Kontakt as a plugin to play it.";
} // namespace

// ================================================================================================= FastLZ
std::optional<std::vector<std::uint8_t>> fastlzDecode (const std::uint8_t* in, std::size_t n, std::size_t maxSize)
{
    std::vector<std::uint8_t> out;
    if (in == nullptr || n == 0)
        return out;
    const int level = (in[0] >> 5) + 1;
    if (level != 1 && level != 2)
        return std::nullopt;
    out.reserve (std::min (maxSize, n * 4));
    std::size_t ip = 0;
    std::uint32_t ctrl = in[ip++] & 31u;
    for (;;)
    {
        if (ctrl < 32)
        {
            const std::size_t run = ctrl + 1;
            if (ip + run > n || out.size() + run > maxSize)
                return std::nullopt;
            out.insert (out.end(), in + ip, in + ip + run);
            ip += run;
        }
        else
        {
            std::size_t len = (ctrl >> 5);
            std::size_t back = (std::size_t) (ctrl & 31) << 8;
            if (len == 7)
            {
                if (level == 1)
                {
                    if (ip >= n) return std::nullopt;
                    len += in[ip++];
                }
                else
                    for (;;)
                    {
                        if (ip >= n) return std::nullopt;
                        const auto b = in[ip++];
                        len += b;
                        if (b != 255) break;
                    }
            }
            len += 2;
            if (ip >= n)
                return std::nullopt;
            const auto lo = in[ip++];
            back += lo;
            if (level == 2 && lo == 255 && (ctrl & 31) == 31)
            {
                if (ip + 2 > n) return std::nullopt;
                back = 8191 + ((std::size_t) in[ip] << 8 | in[ip + 1]);
                ip += 2;
            }
            back += 1;
            if (back > out.size() || out.size() + len > maxSize)
                return std::nullopt;
            auto from = out.size() - back;
            for (std::size_t k = 0; k < len; ++k)
                out.push_back (out[from + k]);
        }
        if (ip >= n)
            break;
        ctrl = in[ip++];
    }
    return out;
}

std::string decodeK2Path (const std::string& e, bool* library)
{
    if (library != nullptr)
        *library = false;
    if (e.empty())
        return {};
    std::string out;
    if (e[0] != '@')
        out = e;
    else
    {
        std::size_t i = 1;
        auto counted = [&e, &i] (std::string& into) {
            if (i + 3 > e.size())
                return false;
            const auto len = (std::size_t) std::atoi (e.substr (i, 3).c_str());
            i += 3;
            if (i + len > e.size())
                return false;
            into = e.substr (i, len);
            i += len;
            return true;
        };
        for (;;)
        {
            if (i >= e.size())
                return {};
            const char t = e[i++];
            std::string name;
            if (t == 'v')
            {
                if (! counted (name)) return {};
                out += (name.find (':') == std::string::npos ? "/" : "") + name + "/";
            }
            else if (t == 'd')
            {
                if (! counted (name)) return {};
                out += name + "/";
            }
            else if (t == 'b')
                out += "../";
            else if (t == 'm')
            {
                if (library != nullptr)
                    *library = true;
                return {};
            }
            else if (t == 'F' || t == 'f')
            {
                const std::size_t fixed = t == 'F' ? 11 : 6;
                if (i + fixed > e.size())
                    return {};
                out += e.substr (i + fixed);
                break;
            }
            else
                return {};
        }
    }
    // %XXXX: a character the writer escaped (as UTF-8)
    std::string decoded;
    for (std::size_t k = 0; k < out.size(); ++k)
    {
        if (out[k] == '%' && k + 4 < out.size() + 0 && k + 5 <= out.size())
        {
            const auto hex = out.substr (k + 1, 4);
            char* end = nullptr;
            const auto c = (std::uint32_t) std::strtoul (hex.c_str(), &end, 16);
            if (end == hex.c_str() + 4)
            {
                if (c < 0x80) decoded += (char) c;
                else if (c < 0x800) { decoded += (char) (0xC0 | c >> 6); decoded += (char) (0x80 | (c & 0x3F)); }
                else { decoded += (char) (0xE0 | c >> 12); decoded += (char) (0x80 | (c >> 6 & 0x3F)); decoded += (char) (0x80 | (c & 0x3F)); }
                k += 4;
                continue;
            }
        }
        decoded += out[k] == '\\' ? '/' : out[k];
    }
    return decoded;
}

// ================================================================================================= detection
Kind detect (const std::uint8_t* d, std::size_t n)
{
    if (n >= 16 && std::memcmp (d + 12, "hsin", 4) == 0)
        return Kind::container;
    if (n < 16)
        return Kind::unknown;
    if (std::memcmp (d, "/\\ NI FC MTD  /\\", 16) == 0)
        return Kind::monolith;
    const auto m = u32 (d);
    // Kontakt 1: bytes 5E E5 6E B3 (5A E5 D6 A4: a multi), or reversed in big-endian files
    if (m == 0xB36EE55Eu || m == 0x5EE56EB3u || m == 0xA4D6E55Au || m == 0x5AE5D6A4u)
        return Kind::kontakt1;
    // Kontakt 1.5 … 4.2: bytes 12 90 A8 7F (01 EF 85 AB: a multi), reversed in big-endian files
    if (m == 0x7FA89012u || m == 0x1290A87Fu || m == 0xAB85EF01u || m == 0x01EF85ABu)
    {
        const bool be = m == 0x1290A87Fu || m == 0x01EF85ABu;
        const auto at4 = be ? swap (u32 (d + 4)) : u32 (d + 4);
        if (at4 == 0x24)
            return Kind::kontakt1; // (Kontakt 1.5: the Kontakt 1 header and XML)
        const auto v = (std::uint16_t) (be ? (d[8] << 8 | d[9]) : (d[8] | d[9] << 8));
        return v == 0x110 ? Kind::kontakt42 : Kind::kontakt2;
    }
    return Kind::unknown;
}

bool protectedContainer (const std::uint8_t* d, std::size_t n)
{
    Walk w;
    walkItem (d, n, w, 0);
    return w.encrypted || w.undecodable || (w.productIds && ! w.havePreset);
}

// round 190zb_c: the same search for the other readers of instruments that name their samples (Decent Sampler, EXS24)
std::string findSample (const std::string& stored, const std::string& instrumentFile, const Access& access)
{
    return resolveSample (stored, instrumentFile, access);
}

std::optional<Program> readInstrument (const std::string& path, const Access& access, Report& report)
{
    report.instruments = 1;
    const auto head = access.read ? access.read (path, (std::size_t) 128 << 20) : std::vector<std::uint8_t> {};
    if (head.empty())
    {
        report.error = "The file could not be read (or is larger than 128 MB).";
        return std::nullopt;
    }
    const auto kind = detect (head.data(), head.size());
    std::optional<KProgram> k;
    switch (kind)
    {
        case Kind::container:
        {
            Walk w;
            walkItem (head.data(), head.size(), w, 0);
            if (w.encrypted || w.undecodable || (w.productIds && ! w.havePreset))
            {
                report.error = kProtected;
                return std::nullopt;
            }
            if (w.notKontakt)
            {
                report.error = "This NI file was not made by Kontakt (another Native Instruments program's preset).";
                return std::nullopt;
            }
            if (! w.havePreset)
            {
                report.error = "The Kontakt instrument holds no preset data LYNX SHARE can read.";
                return std::nullopt;
            }
            k = readPreset (w.preset.data(), w.preset.size(), report);
            break;
        }
        case Kind::kontakt42:
        {
            // the 182-byte header, u32 CRC, u32 decoded length, 32 bytes, then the FastLZ block (its length at byte 4)
            const bool bigEndian = u32 (head.data()) == 0x1290A87Fu;
            const auto packed = bigEndian ? swap (u32 (head.data() + 4)) : u32 (head.data() + 4);
            const auto full = head.size() >= 190 ? u32 (head.data() + 186) : 0u;
            if (head.size() < 222 || packed > head.size() - 222)
            {
                report.error = "The Kontakt 4.2 instrument is damaged.";
                return std::nullopt;
            }
            const auto decoded = fastlzDecode (head.data() + 222, packed, std::min<std::size_t> (std::max<std::size_t> (full, 1), kMaxPreset));
            if (! decoded)
            {
                report.error = kProtected;
                return std::nullopt;
            }
            k = readPreset (decoded->data(), decoded->size(), report);
            break;
        }
        case Kind::kontakt1: case Kind::kontakt2:
        {
            const bool k2 = kind == Kind::kontakt2;
            if (k2 && head.size() >= 46)
            {
                const bool bigEndian = u32 (head.data()) == 0x1290A87Fu || u32 (head.data()) == 0x01EF85ABu;
                const auto mono = bigEndian ? swap (u32 (head.data() + 42)) : u32 (head.data() + 42);
                if (mono == 1)
                {
                    report.error = "Kontakt monoliths (instrument and samples in one file) are not imported. Load Kontakt as a plugin to play it.";
                    return std::nullopt;
                }
            }
            const std::size_t start = k2 ? 170 : 36;
            const auto xmlBytes = head.size() > start ? inflateZlib (head.data() + start, head.size() - start, false, kMaxPreset) : std::nullopt;
            if (! xmlBytes || xmlBytes->empty())
            {
                // (Kontakt 2 … 4.1 files carry no readable protection flag: XML that does not inflate is taken as protected)
                report.error = k2 ? kProtected : "The Kontakt 1 instrument is damaged.";
                return std::nullopt;
            }
            k = readXml (std::string (xmlBytes->begin(), xmlBytes->end()), k2, report);
            break;
        }
        case Kind::monolith:
            report.error = "Kontakt monoliths (instrument and samples in one file) are not imported. Load Kontakt as a plugin to play it.";
            return std::nullopt;
        default:
            report.error = "This is not a Kontakt instrument LYNX SHARE recognizes.";
            return std::nullopt;
    }
    if (! k)
        return std::nullopt;
    return toProgram (*k, path, access, report);
}
} // namespace lynx::msimport::kontakt
