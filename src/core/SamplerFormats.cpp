#include "core/SamplerFormats.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

#include "core/KontaktFile.h"
#include "core/Sfz.h"
#include "core/XmlLite.h"

namespace lynx::msimport
{
namespace
{
std::string lowerOf (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}

std::string trimmed (const std::string& s)
{
    const auto a = s.find_first_not_of (" \t\r\n");
    if (a == std::string::npos)
        return {};
    const auto b = s.find_last_not_of (" \t\r\n");
    return s.substr (a, b - a + 1);
}

std::optional<double> numberOf (const std::string& text)
{
    const auto t = trimmed (text);
    if (t.empty())
        return std::nullopt;
    char* end = nullptr;
    const double v = std::strtod (t.c_str(), &end);
    if (end == t.c_str() || ! std::isfinite (v))
        return std::nullopt;
    return v;
}

std::string baseName (const std::string& path)
{
    auto name = fileNameOf (path);
    if (const auto dot = name.find_last_of ('.'); dot != std::string::npos && dot > 0)
        name.resize (dot);
    return name;
}

void addSkipped (Report& report, int count, const std::string& what)
{
    if (count > 0)
        report.skipped.push_back (std::to_string (count) + " " + what);
}
} // namespace

// ================================================================================================ Decent Sampler
namespace decent
{
double volumeDb (const std::string& text)
{
    const auto t = lowerOf (trimmed (text));
    if (t.empty())
        return 0.0;
    const bool db = t.size() > 2 && t.compare (t.size() - 2, 2, "db") == 0;
    const auto v = numberOf (db ? t.substr (0, t.size() - 2) : t);
    if (! v)
        return 0.0;
    if (db)
        return std::clamp (*v, -150.0, 24.0);
    return *v > 0.0 ? std::clamp (20.0 * std::log10 (*v), -150.0, 24.0) : -150.0;
}

namespace
{
// <groups> → <group> → <sample>: the nearest element that has the attribute wins
struct Scope
{
    std::vector<xml::Element> chain; // outermost first
    std::string get (std::string_view name) const
    {
        for (auto it = chain.rbegin(); it != chain.rend(); ++it)
            if (it->hasAttr (name))
                return it->attr (name);
        return {};
    }
    bool has (std::string_view name) const
    {
        return std::any_of (chain.begin(), chain.end(), [name] (const xml::Element& e) { return e.hasAttr (name); });
    }
};

int noteOf (const std::string& text, int fallback)
{
    const auto t = trimmed (text);
    if (t.empty())
        return fallback;
    if (const auto v = numberOf (t); v && t.find_first_not_of ("0123456789.-+") == std::string::npos)
        return std::clamp ((int) std::lround (*v), 0, 127);
    const auto n = sfz::noteNumber (lowerOf (t));
    return n >= 0 ? std::clamp (n, 0, 127) : fallback;
}

int intOf (const std::string& text, int fallback, int lo, int hi)
{
    const auto v = numberOf (text);
    return v ? std::clamp ((int) std::lround (*v), lo, hi) : fallback;
}

bool boolOf (const std::string& text, bool fallback)
{
    const auto t = lowerOf (trimmed (text));
    if (t == "true" || t == "1" || t == "yes")
        return true;
    if (t == "false" || t == "0" || t == "no")
        return false;
    return fallback;
}
} // namespace

std::optional<Program> parse (const std::string& text, const std::string& presetPath, const Access& access, Report& report)
{
    report.format = "Decent Sampler";
    report.instruments = 1;
    xml::Document doc;
    if (! doc.parse (text))
    {
        report.error = "This is not a Decent Sampler preset LYNX SHARE can read.";
        return std::nullopt;
    }
    auto root = doc.root();
    if (! root || root.name() != "DecentSampler")
    {
        report.error = "This is not a Decent Sampler preset LYNX SHARE can read.";
        return std::nullopt;
    }
    Program program;
    program.name = baseName (presetPath);
    report.name = program.name;
    int missing = 0, ends = 0, crossfades = 0, disabled = 0, fileLoops = 0, legato = 0;
    std::map<std::string, std::string> found;
    std::map<int, int> groupModes; // DirectWave alternation group → its mode
    int groupNumber = 0;
    constexpr std::size_t maxZones = 8192;
    for (const auto& groups : root.children ("groups"))
    {
        for (const auto& group : groups.children ("group"))
        {
            ++groupNumber;
            if (! boolOf (group.attr ("enabled"), true))
            {
                disabled += (int) group.children ("sample").size();
                continue;
            }
            Scope scope { { groups, group } };
            // round robin: the group's own seqMode alternates its samples; one on <groups> alternates across groups
            const auto seqMode = lowerOf (trimmed (scope.get ("seqMode")));
            int mode = seqMode == "round_robin" ? 1 : seqMode == "true_random" ? 2 : seqMode == "random" ? 3 : 0;
            const int alt = mode == 0 ? 0 : (group.hasAttr ("seqMode") ? std::min (1 + groupNumber, 99) : 1);
            for (const auto& sample : group.children ("sample"))
            {
                if (program.zones.size() >= maxZones)
                    break;
                Scope s = scope;
                s.chain.push_back (sample);
                const auto stored = trimmed (sample.attr ("path"));
                if (stored.empty())
                    continue;
                auto it = found.find (stored);
                if (it == found.end())
                    it = found.emplace (stored, kontakt::findSample (stored, presetPath, access)).first;
                if (it->second.empty())
                {
                    ++missing;
                    continue;
                }
                Zone z;
                z.path = it->second;
                z.name = fileNameOf (z.path);
                z.root = noteOf (s.get ("rootNote"), 60);
                z.lowKey = noteOf (s.get ("loNote"), 0);
                z.highKey = std::max (z.lowKey, noteOf (s.get ("hiNote"), 127));
                z.lowVel = intOf (s.get ("loVel"), 0, 0, 127);
                z.highVel = std::max (z.lowVel, intOf (s.get ("hiVel"), 127, 0, 127));
                // volume: <groups> × <group> × <sample> (each may be dB or linear); DirectWave's zone gain stops at 0 dB
                double db = 0.0;
                for (const auto& e : s.chain)
                    if (e.hasAttr ("volume"))
                        db += volumeDb (e.attr ("volume"));
                z.gainDb = std::clamp (db, -150.0, 0.0);
                double pan = 0.0;
                for (const auto& e : s.chain)
                    if (auto v = numberOf (e.attr ("pan")))
                        pan += *v;
                z.pan = std::clamp (pan / 100.0, -1.0, 1.0);
                double tune = 0.0; // semitones, added up
                for (const auto& e : s.chain)
                    if (auto v = numberOf (e.attr ("tuning")))
                        tune += *v;
                const auto cents = (int) std::lround (std::clamp (tune, -96.0, 96.0) * 100.0);
                z.coarse = cents / 100;
                z.fine = cents % 100;
                if (auto v = numberOf (s.get ("start")))
                    z.offset = std::max<std::int64_t> (0, (std::int64_t) *v);
                ends += s.has ("end") ? 1 : 0;
                crossfades += numberOf (s.get ("loopCrossfade")).value_or (0.0) > 0.0 ? 1 : 0;
                const auto loopStart = numberOf (s.get ("loopStart"));
                const auto loopEnd = numberOf (s.get ("loopEnd"));
                const bool loopOn = boolOf (s.get ("loopEnabled"), loopStart.has_value() && loopEnd.has_value());
                if (loopOn && loopStart && loopEnd && *loopEnd > *loopStart && *loopStart >= 0.0)
                {
                    z.loopMode = 2;
                    z.loopStart = (std::int64_t) *loopStart;
                    z.loopEnd = (std::int64_t) *loopEnd + 1; // (Decent Sampler's end is the loop's last frame)
                }
                else if (loopOn)
                    ++fileLoops;
                if (auto v = numberOf (s.get ("attack"))) z.attack = std::clamp (*v, 0.0, 60.0);
                if (auto v = numberOf (s.get ("decay"))) z.decay = std::clamp (*v, 0.0, 60.0);
                if (auto v = numberOf (s.get ("sustain"))) z.sustain = std::clamp (*v, 0.0, 1.0);
                if (auto v = numberOf (s.get ("release"))) z.release = std::clamp (*v, 0.0, 60.0);
                const auto trigger = lowerOf (trimmed (s.get ("trigger")));
                if (trigger == "release")
                {
                    z.trigger = 1;
                    z.loopMode = 0;
                    z.loopStart = z.loopEnd = 0;
                }
                legato += trigger == "legato" || trigger == "first" ? 1 : 0;
                if (alt > 0 && s.has ("seqPosition"))
                {
                    z.altGroup = alt;
                    groupModes[alt] = mode;
                }
                program.zones.push_back (std::move (z));
            }
        }
    }
    for (const auto& [index, mode] : groupModes)
        program.groups.push_back (Group { index, mode });
    report.missingSamples = missing;
    addSkipped (report, missing, "sample(s) not found next to the preset or below its folder");
    addSkipped (report, disabled, "sample(s) of disabled groups");
    addSkipped (report, ends, "sample end(s): the samples play to their end");
    addSkipped (report, crossfades, "loop crossfade(s)");
    addSkipped (report, fileLoops, "loop(s) without loop points in the preset");
    addSkipped (report, legato, "legato / first-note trigger(s): they play on every note");
    if (root.child ("effects") || root.find ("effect"))
        report.skipped.push_back ("the preset's effects");
    if (root.child ("modulators"))
        report.skipped.push_back ("the preset's modulators (LFOs, envelopes)");
    if (root.child ("ui"))
        report.skipped.push_back ("the preset's own interface (knobs and buttons)");
    if (program.zones.empty() && report.error.empty())
        report.error = missing > 0 ? "None of the preset's samples was found." : "The preset has no sample LYNX SHARE can play.";
    if (program.zones.empty())
        return std::nullopt;
    return program;
}

std::optional<Program> readPreset (const std::string& path, const Access& access, Report& report)
{
    const auto bytes = access.read ? access.read (path, (std::size_t) 16 << 20) : std::vector<std::uint8_t> {};
    if (bytes.empty())
    {
        report.format = "Decent Sampler";
        report.error = "The file could not be read.";
        return std::nullopt;
    }
    return parse (std::string (bytes.begin(), bytes.end()), path, access, report);
}
} // namespace decent

// ================================================================================================ EXS24
namespace exs
{
namespace
{
constexpr std::size_t headerSize = 84; // every chunk: signature, size, id, flags, magic, name[64]

struct Reader
{
    const std::vector<std::uint8_t>& d;
    bool bigEndian = false;
    std::uint32_t u32 (std::size_t at) const
    {
        if (at + 4 > d.size())
            return 0;
        return bigEndian ? (std::uint32_t) d[at] << 24 | (std::uint32_t) d[at + 1] << 16 | (std::uint32_t) d[at + 2] << 8 | d[at + 3]
                         : (std::uint32_t) d[at + 3] << 24 | (std::uint32_t) d[at + 2] << 16 | (std::uint32_t) d[at + 1] << 8 | d[at];
    }
    int u8 (std::size_t at) const { return at < d.size() ? d[at] : 0; }
    int s8 (std::size_t at) const { return at < d.size() ? (int) (std::int8_t) d[at] : 0; }
    std::string text (std::size_t at, std::size_t max) const
    {
        std::string s;
        for (std::size_t i = at; i < d.size() && i < at + max && d[i] != 0; ++i)
            s += (char) d[i];
        return s;
    }
};

bool magicAt (const std::uint8_t* data, std::size_t size, bool& bigEndian)
{
    if (size < headerSize)
        return false;
    const auto m = std::string ((const char*) data + 16, 4);
    if (m == "TBOS" || m == "JBOS")
        bigEndian = false;
    else if (m == "SOBT" || m == "SOBJ")
        bigEndian = true;
    else
        return false;
    // the first chunk is the instrument header (type 0, "01 01" in its low bytes)
    return bigEndian ? data[0] == 0 && data[2] == 1 && data[3] == 1 : data[0] == 1 && data[1] == 1 && data[3] == 0;
}

struct ExsZone
{
    std::string name;
    int options = 0, root = 60, fine = 0, pan = 0, volume = 0, lowKey = 0, highKey = 127, lowVel = 0, highVel = 127;
    std::uint32_t start = 0, end = 0, loopStart = 0, loopEnd = 0, crossfade = 0;
    int loopOptions = 0, coarse = 0, group = -1, sample = -1;
};

struct ExsSample
{
    std::string name, folder, file;
    std::uint32_t frames = 0, rate = 0;
    int bits = 0;
};
} // namespace

bool isExs (const std::uint8_t* data, std::size_t size)
{
    bool big = false;
    return data != nullptr && magicAt (data, size, big);
}

std::optional<Program> parse (const std::vector<std::uint8_t>& file, const std::string& path, const Access& access, Report& report)
{
    report.format = "EXS24";
    report.instruments = 1;
    bool big = false;
    if (! magicAt (file.data(), file.size(), big))
    {
        report.error = "This is not an EXS24 instrument LYNX SHARE can read.";
        return std::nullopt;
    }
    Reader r { file, big };
    std::vector<ExsZone> zones;
    std::vector<ExsSample> samples;
    std::string name;
    int groups = 0, params = 0;
    constexpr std::size_t maxChunks = 200000;
    std::size_t chunks = 0;
    for (std::size_t at = 0; at + headerSize <= file.size() && chunks < maxChunks; ++chunks)
    {
        const auto signature = r.u32 (at);
        const auto size = (std::size_t) r.u32 (at + 4);
        if (size > file.size() - at - headerSize)
            break; // (a damaged length: what was read so far stays)
        const int type = (int) ((signature >> 24) & 0x0F);
        const auto data = at + headerSize;
        if (type == 0 && name.empty())
            name = r.text (at + 20, 64);
        else if (type == 1 && size >= 96)
        {
            ExsZone z;
            z.name = r.text (at + 20, 64);
            z.options = r.u8 (data);
            z.root = r.u8 (data + 1);
            z.fine = r.s8 (data + 2);
            z.pan = r.s8 (data + 3);
            z.volume = r.s8 (data + 4);
            z.lowKey = r.u8 (data + 6);
            z.highKey = r.u8 (data + 7);
            z.lowVel = r.u8 (data + 9);
            z.highVel = r.u8 (data + 10);
            z.start = r.u32 (data + 12);
            z.end = r.u32 (data + 16);
            z.loopStart = r.u32 (data + 20);
            z.loopEnd = r.u32 (data + 24);
            z.crossfade = r.u32 (data + 28);
            z.loopOptions = r.u8 (data + 33);
            z.coarse = r.s8 (data + 80);
            z.group = (int) r.u32 (data + 88);
            z.sample = (int) r.u32 (data + 92);
            if (zones.size() < 8192)
                zones.push_back (std::move (z));
        }
        else if (type == 2)
            ++groups;
        else if (type == 3 && size >= 336)
        {
            ExsSample s;
            s.name = r.text (at + 20, 64);
            s.frames = r.u32 (data + 4);
            s.rate = r.u32 (data + 8);
            s.bits = r.u8 (data + 12);
            s.folder = r.text (data + 80, 256);
            s.file = size >= 592 ? r.text (data + 336, 256) : std::string();
            if (samples.size() < 8192)
                samples.push_back (std::move (s));
        }
        else if (type == 4)
            ++params;
        at = data + size;
    }
    if (zones.empty())
    {
        report.error = "The instrument has no zone LYNX SHARE can play.";
        return std::nullopt;
    }
    Program program;
    program.name = ! name.empty() ? name : baseName (path);
    if (program.name.size() > 4 && lowerOf (program.name.substr (program.name.size() - 4)) == ".exs")
        program.name.resize (program.name.size() - 4);
    report.name = program.name;
    int missing = 0, reversed = 0, crossfades = 0, noSample = 0, ends = 0;
    std::map<int, std::string> found;
    for (const auto& e : zones)
    {
        if (e.sample < 0 || e.sample >= (int) samples.size())
        {
            ++noSample;
            continue;
        }
        auto it = found.find (e.sample);
        if (it == found.end())
        {
            const auto& s = samples[(std::size_t) e.sample];
            const auto fileName = ! s.file.empty() ? s.file : s.name;
            std::string where;
            if (! fileName.empty())
            {
                // the author's folder (a Mac path) + file, its tail below the instrument's folder, the name next to it,
                // then below the instrument's folder and the one above (kontakt::findSample)
                const auto stored = s.folder.empty() ? fileName : s.folder + (s.folder.back() == '/' || s.folder.back() == '\\' ? "" : "/") + fileName;
                where = kontakt::findSample (stored, path, access);
            }
            it = found.emplace (e.sample, where).first;
        }
        if (it->second.empty())
        {
            ++missing;
            continue;
        }
        const auto& s = samples[(std::size_t) e.sample];
        Zone z;
        z.path = it->second;
        z.name = ! e.name.empty() ? e.name : fileNameOf (z.path);
        z.root = std::clamp (e.root, 0, 127);
        z.lowKey = std::clamp (e.lowKey, 0, 127);
        z.highKey = std::clamp (e.highKey, z.lowKey, 127);
        if ((e.options & 0x08) != 0) // velocity range on
        {
            z.lowVel = std::clamp (e.lowVel, 0, 127);
            z.highVel = std::clamp (e.highVel, z.lowVel, 127);
        }
        const auto cents = std::clamp (e.coarse, -96, 96) * 100 + std::clamp (e.fine, -99, 99);
        z.coarse = cents / 100;
        z.fine = cents % 100;
        z.keyTrack = (e.options & 0x02) != 0 ? 0 : 100; // "pitch" off: every key plays the root
        z.gainDb = std::clamp ((double) e.volume, -96.0, 0.0);
        z.pan = std::clamp (e.pan / 50.0, -1.0, 1.0);
        z.offset = e.start;
        if (s.frames > 0 && s.rate > 0)
        {
            z.frames = s.frames;
            z.rate = (double) s.rate;
            z.bits = s.bits == 24 || s.bits == 32 ? 32 : 16;
        }
        ends += e.end > 0 && s.frames > 0 && e.end + 1 < s.frames ? 1 : 0;
        if ((e.options & 0x01) != 0)
            z.loopMode = 1; // one-shot
        else if ((e.loopOptions & 0x01) != 0 && e.loopEnd > e.loopStart)
        {
            z.loopMode = 2;
            z.loopStart = e.loopStart;
            z.loopEnd = e.loopEnd;
            crossfades += e.crossfade > 0 ? 1 : 0;
        }
        reversed += (e.options & 0x04) != 0 ? 1 : 0;
        program.zones.push_back (std::move (z));
    }
    report.missingSamples = missing;
    addSkipped (report, missing, "zone(s) whose sample was not found next to the instrument or below its folder");
    addSkipped (report, noSample, "zone(s) without a sample");
    addSkipped (report, reversed, "reversed zone(s): they play forwards");
    addSkipped (report, crossfades, "loop crossfade(s)");
    addSkipped (report, ends, "sample end(s): the samples play to their end");
    if (groups > 0 || params > 0)
        report.skipped.push_back ("the instrument's group and global settings (envelopes, filter, round robin)");
    if (program.zones.empty())
    {
        report.error = missing > 0 ? "None of the instrument's samples was found." : "The instrument has no zone LYNX SHARE can play.";
        return std::nullopt;
    }
    return program;
}

std::optional<Program> readInstrument (const std::string& path, const Access& access, Report& report)
{
    const auto bytes = access.read ? access.read (path, (std::size_t) 64 << 20) : std::vector<std::uint8_t> {};
    if (bytes.empty())
    {
        report.format = "EXS24";
        report.error = "The file could not be read.";
        return std::nullopt;
    }
    return parse (bytes, path, access, report);
}
} // namespace exs
} // namespace lynx::msimport
