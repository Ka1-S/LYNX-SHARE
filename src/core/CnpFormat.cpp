#include "core/CnpFormat.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace lynx::cnp
{
namespace
{
struct Bad
{
};

constexpr std::size_t maxSize = (std::size_t) 256 * 1024 * 1024;
constexpr int maxDepth = 48;
// (192d's reading) explicit bounds on what one file may ask for: past them the rest is not read (the import reports it)
constexpr std::size_t maxTracks = 4096, maxClipsPerTrack = 65536, maxNotesPerClip = 1000000;

// a window of the file: nothing reads outside it
struct Reader
{
    const std::uint8_t* b = nullptr;
    std::size_t p = 0, e = 0;

    std::size_t left() const noexcept { return e > p ? e - p : 0; }
    void need (std::size_t n) const
    {
        if (n > left())
            throw Bad {};
    }
    std::uint64_t le (int bytes)
    {
        need ((std::size_t) bytes);
        std::uint64_t v = 0;
        for (int i = bytes; --i >= 0;)
            v = (v << 8) | b[p + (std::size_t) i];
        p += (std::size_t) bytes;
        return v;
    }
    std::uint8_t u8() { return (std::uint8_t) le (1); }
    std::uint16_t u16() { return (std::uint16_t) le (2); }
    std::uint32_t u32() { return (std::uint32_t) le (4); }
    std::uint64_t u64() { return le (8); }
    std::int64_t i64() { return (std::int64_t) le (8); }
    double f64()
    {
        const auto bits = le (8);
        double v;
        std::memcpy (&v, &bits, sizeof v);
        return v;
    }
    void skip (std::size_t n)
    {
        need (n);
        p += n;
    }
    std::string text()
    {
        const auto n = (std::size_t) u32();
        if (n == 0)
            return {};
        need (n);
        if (b[p + n - 1] != 0)
            throw Bad {};
        std::string s (reinterpret_cast<const char*> (b + p), n - 1);
        p += n;
        return s;
    }
};

struct Block
{
    Reader r; // the content (after the length, letters and version)
    std::string tag;
    int version = 0;
    std::size_t at = 0; // where the block starts in the file
};

bool letter (std::uint8_t c, bool first) noexcept
{
    return (c >= 'a' && c <= 'z') || (! first && ((c >= '0' && c <= '9') || c == ' '));
}

// whether a block that fits starts at r.p
bool isBlock (const Reader& r) noexcept
{
    if (r.left() < 14)
        return false;
    std::uint64_t n = 0;
    for (int i = 8; --i >= 0;)
        n = (n << 8) | r.b[r.p + (std::size_t) i];
    if (n < 14 || n > r.left())
        return false;
    const auto* t = r.b + r.p + 8;
    return letter (t[0], true) && letter (t[1], false) && letter (t[2], false) && letter (t[3], false) && t[4] <= 0x20 && t[5] == 0;
}

// the block at r.p (and r moves past it); `want`: its name, else Bad
Block block (Reader& r, const char* want = nullptr)
{
    if (! isBlock (r))
        throw Bad {};
    Block w;
    w.at = r.p;
    const auto n = (std::size_t) r.u64();
    w.r = { r.b, w.at + 14, w.at + n };
    const auto* t = r.b + w.at + 8;
    w.tag = { (char) t[3], (char) t[2], (char) t[1], (char) t[0] };
    w.version = t[4];
    r.p = w.at + n;
    if (want != nullptr && w.tag != want)
        throw Bad {};
    return w;
}

// the blocks directly inside a block, found by their own lengths among its other fields
std::vector<Block> kids (const Block& w)
{
    std::vector<Block> out;
    Reader r = w.r;
    while (r.left() >= 14)
        if (isBlock (r))
            out.push_back (block (r));
        else
            ++r.p;
    return out;
}

// the first block named `tag` inside w, depth first (w itself not counted); `version` < 0: any
std::optional<Block> find (const Block& w, const char* tag, int version = -1, int depth = 0)
{
    if (depth > maxDepth)
        return std::nullopt;
    for (const auto& k : kids (w))
    {
        if (k.tag == tag && (version < 0 || k.version == version))
            return k;
        if (auto inner = find (k, tag, version, depth + 1))
            return inner;
    }
    return std::nullopt;
}

void findAll (const Block& w, const char* tag, std::vector<Block>& out, int depth = 0)
{
    if (depth > maxDepth)
        return;
    for (const auto& k : kids (w))
    {
        if (k.tag == tag)
            out.push_back (k);
        findAll (k, tag, out, depth + 1); // (a block may hold more of its kind: rout > rout)
    }
}

// a time block: ticks (960 a beat), seconds converted with the song's tempo when `ticks` wants ticks
struct Time
{
    int kind = 0;
    double value = 0.0;
};

Time time (Reader& r)
{
    auto w = block (r, "time");
    Time t;
    t.kind = w.r.u8();
    if (t.kind == 2)
        t.value = w.r.f64();
    else if (t.kind == 3)
        t.value = (double) w.r.i64() / 1.0e6;
    return t;
}

double asTicks (const Time& t, double bpm) noexcept
{
    return t.kind == 2 ? t.value * bpm / 60.0 * 960.0 : t.value;
}

double asSeconds (const Time& t, double bpm) noexcept
{
    return t.kind == 3 ? t.value / 960.0 * 60.0 / bpm : t.value;
}

bool sane (double v, double lo, double hi) noexcept
{
    return std::isfinite (v) && v >= lo && v <= hi;
}

std::uint32_t colourOf (const std::string& s) noexcept
{
    if (s.size() != 8)
        return 0;
    std::uint32_t v = 0;
    for (const auto c : s)
    {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0)
            return 0;
        v = (v << 4) | (std::uint32_t) d;
    }
    return v;
}

bool allZeros (const std::string& id) noexcept
{
    return std::all_of (id.begin(), id.end(), [] (char c) { return c == '0' || c == '-'; });
}

// the project's attributes (prat): the name; tempo, meter and length lie after texts this reader does not know all of,
// so they are found as the last f64 length, f64 tempo (10..999), u32 numerator (1..32), u32 denominator (a power of two)
void readAttributes (const Block& prat, Project& out)
{
    auto outer = prat.r;
    auto own = block (outer, "prat");
    {
        auto a = own.r;
        try
        {
            for (int i = 0; i < 5; ++i)
                a.text();
            a.skip (12);
            out.name = a.text();
        }
        catch (const Bad&)
        {
        }
    }
    const auto& r = own.r;
    for (auto at = r.e >= 24 ? r.e - 24 : r.p; at >= r.p + 8 && at + 24 <= r.e; --at)
    {
        Reader q { r.b, at, r.e };
        const auto length = q.f64(), bpm = q.f64();
        const auto num = q.u32(), den = q.u32();
        if (sane (length, 0.0, 1.0e7) && sane (bpm, 10.0, 999.0) && num >= 1 && num <= 32 && den >= 1 && den <= 32 && (den & (den - 1)) == 0)
        {
            out.bpm = bpm;
            out.numerator = (int) num;
            out.denominator = (int) den;
            out.tempoRead = true;
            break;
        }
    }
    try
    {
        auto rate = block (outer, "prat");
        if (const auto hz = rate.r.u32(); hz >= 8000 && hz <= 768000)
            out.sampleRate = (double) hz;
    }
    catch (const Bad&)
    {
    }
}

// the notes of a MIDI clip (mdcl): u32 count, then events of u32 message count, each message u32 size, f64 time (a
// millionth of a tick), its bytes. A note on is matched with the next note off of the same key and channel.
std::vector<Note> readNotes (const Block& mdcl)
{
    std::vector<Note> notes;
    auto r = mdcl.r;
    const auto count = r.u32();
    struct Message
    {
        double tick;
        std::uint8_t status, data1, data2;
    };
    std::vector<Message> messages;
    for (std::uint32_t i = 0; i < count && r.left() >= 4; ++i)
    {
        const auto m = r.u32();
        if (m > r.left() / 12)
            throw Bad {};
        for (std::uint32_t j = 0; j < m; ++j)
        {
            const auto size = (std::size_t) r.u32();
            const auto t = r.f64() / 1.0e6;
            r.need (size);
            Message msg { t, 0, 0, 0 };
            if (size >= 1)
                msg.status = r.b[r.p];
            if (size >= 2)
                msg.data1 = r.b[r.p + 1];
            if (size >= 3)
                msg.data2 = r.b[r.p + 2];
            r.p += size;
            if (std::isfinite (t) && t >= 0.0 && t < 1.0e12 && messages.size() < 2 * maxNotesPerClip)
                messages.push_back (msg);
        }
    }
    std::stable_sort (messages.begin(), messages.end(), [] (const Message& a, const Message& b) { return a.tick < b.tick; });
    std::map<int, std::vector<std::size_t>> open; // channel * 128 + key -> notes still sounding
    for (const auto& msg : messages)
    {
        const auto kind = msg.status & 0xf0;
        const int channel = msg.status & 0x0f, key = msg.data1 & 0x7f;
        if (kind == 0x90 && msg.data2 > 0)
        {
            Note n;
            n.tick = msg.tick;
            n.key = key;
            n.velocity = msg.data2 & 0x7f;
            n.channel = channel;
            if (notes.size() >= maxNotesPerClip)
                continue;
            open[channel * 128 + key].push_back (notes.size());
            notes.push_back (n);
        }
        else if (kind == 0x80 || kind == 0x90)
        {
            auto& list = open[channel * 128 + key];
            if (! list.empty())
            {
                auto& n = notes[list.front()];
                n.length = std::max (0.0, msg.tick - n.tick);
                list.erase (list.begin());
            }
        }
    }
    return notes;
}

// an audio (aclp) or MIDI (mclp) clip
Clip readClip (const Block& w, double bpm)
{
    Clip c;
    c.midi = w.tag == "mclp";
    auto r = w.r;
    auto base = block (r, "clip");
    if (! c.midi && r.left() >= 8)
        if (const auto t = r.f64(); sane (t, 10.0, 999.0))
            c.tempo = t;
    auto b = base.r;
    auto own = block (b, "clip");
    try
    {
        auto part = block (b, "clip");
        c.followsTempo = part.r.left() >= 1 && part.r.u8() != 0;
    }
    catch (const Bad&)
    {
    }
    auto o = own.r;
    c.id = o.text();
    o.u32();
    c.file = o.text();
    c.name = o.text();
    time (o);
    time (o);
    o.skip (6);
    auto regn = block (o, "regn");
    auto g = regn.r;
    const auto src = time (g), len = time (g), start = time (g), end = time (g);
    g.u8();
    const auto fadeIn = time (g);
    g.u8();
    const auto fadeOut = time (g);
    if (c.midi)
    {
        c.sourceStart = asTicks (src, bpm);
        c.sourceLength = asTicks (len, bpm);
    }
    else
    {
        c.sourceStart = asSeconds (src, bpm);
        c.sourceLength = asSeconds (len, bpm);
        c.fadeIn = asSeconds (fadeIn, bpm);
        c.fadeOut = asSeconds (fadeOut, bpm);
    }
    c.start = asTicks (start, bpm);
    c.end = asTicks (end, bpm);
    if (! sane (c.start, 0.0, 1.0e10) || ! sane (c.end, c.start, 1.0e10) || ! sane (c.sourceStart, -1.0e10, 1.0e10)
        || ! sane (c.sourceLength, 0.0, 1.0e10) || ! sane (c.fadeIn, 0.0, 1.0e7) || ! sane (c.fadeOut, 0.0, 1.0e7))
        throw Bad {};
    if (c.midi)
        if (auto notes = find (w, "mdcl"))
            c.notes = readNotes (*notes);
    return c;
}

Track readTrack (const Block& w, double bpm)
{
    Track t;
    t.kind = w.tag == "tkbs" ? TrackKind::bus : w.tag == "mdtk" ? TrackKind::midi : w.tag == "tkgp" ? TrackKind::folder : TrackKind::audio;
    if (auto trck = find (w, "trck", 0))
    {
        auto r = trck->r;
        try
        {
            t.id = r.text();
            t.parent = r.text();
            t.colour = colourOf (r.text());
            t.name = r.text();
        }
        catch (const Bad&)
        {
        }
    }
    if (allZeros (t.parent))
        t.parent.clear();
    // the output: mixs > proc > opin > ppin, parameters 0 (fader), 1 (pan), 2 (mute)
    if (auto mixs = find (w, "mixs"))
        if (auto proc = find (*mixs, "proc"))
        {
            for (const auto& k : kids (*proc))
                if (k.tag == "opin")
                {
                    if (auto pin = find (k, "ppin"))
                    {
                        std::vector<double> values;
                        for (const auto& p : kids (*pin))
                            if (p.tag == "prmb")
                            {
                                auto q = p.r;
                                values.push_back (q.f64());
                            }
                        if (values.size() >= 3 && sane (values[0], 0.0, 1.0) && sane (values[1], 0.0, 1.0))
                        {
                            t.mixerRead = true;
                            t.volume = values[0];
                            t.pan = values[1];
                            t.muted = values[2] >= 0.5;
                        }
                    }
                    std::vector<Block> routes;
                    findAll (k, "rout", routes);
                    int targets = 0;
                    for (const auto& route : routes)
                        if (route.version == 0)
                        {
                            auto q = route.r;
                            try
                            {
                                q.u32();
                                if (! allZeros (q.text()))
                                    ++targets;
                            }
                            catch (const Bad&)
                            {
                            }
                        }
                    t.sends = std::max (0, targets - 1);
                    break;
                }
            std::vector<Block> plugs;
            findAll (*proc, "plug", plugs);
            std::vector<Block> dsp;
            findAll (*proc, "dspb", dsp);
            t.plugins = (int) plugs.size() + (int) std::count_if (dsp.begin(), dsp.end(), [] (const Block& d) { return d.version > 0; });
        }
    std::vector<Block> curves;
    findAll (w, "auto", curves);
    for (const auto& a : curves)
    {
        auto q = a.r;
        try
        {
            q.skip (24);
            q.text();
            q.f64();
            if (q.u64() > 0)
                ++t.automations;
        }
        catch (const Bad&)
        {
        }
    }
    std::vector<Block> clips;
    findAll (w, "aclp", clips);
    findAll (w, "mclp", clips);
    std::stable_sort (clips.begin(), clips.end(), [] (const Block& a, const Block& b) { return a.at < b.at; });
    for (const auto& c : clips)
    {
        if (t.clips.size() >= maxClipsPerTrack)
        {
            ++t.clipsUnread;
            continue;
        }
        try
        {
            t.clips.push_back (readClip (c, bpm));
        }
        catch (const Bad&)
        {
            ++t.clipsUnread;
        }
    }
    return t;
}
} // namespace

bool looksLikeCnp (const std::uint8_t* data, std::size_t size) noexcept
{
    return data != nullptr && size >= 14 && std::memcmp (data + 8, "ucod", 4) == 0;
}

std::optional<Project> read (const std::uint8_t* data, std::size_t size, std::string* error)
{
    const auto fail = [error] (const char* why) -> std::optional<Project> {
        if (error != nullptr)
            *error = why;
        return std::nullopt;
    };
    if (! looksLikeCnp (data, size))
        return fail ("not a Cakewalk Next project");
    if (size > maxSize)
        return fail ("the project file is larger than 256 MB");
    Project out;
    try
    {
        Reader r { data, 0, size };
        auto doc = block (r, "docu");
        auto d = doc.r;
        {
            auto docc = block (d, "docc");
            auto inner = block (docc.r, "docc");
            try
            {
                inner.r.skip (4);
                out.program = inner.r.text();
                out.version = inner.r.text();
            }
            catch (const Bad&)
            {
            }
        }
        auto proj = block (d, "proj");
        auto p = proj.r;
        auto base = block (p, "proj");
        bool attributes = false;
        for (const auto& k : kids (base))
        {
            if (k.tag == "prat" && ! attributes)
            {
                attributes = true;
                try
                {
                    readAttributes (k, out);
                }
                catch (const Bad&)
                {
                }
            }
            else if ((k.tag == "tkbs" || k.tag == "autk" || k.tag == "mdtk" || k.tag == "tkgp") && out.tracks.size() < maxTracks)
                out.tracks.push_back (readTrack (k, out.bpm));
        }
    }
    catch (const Bad&)
    {
        return fail ("the Cakewalk Next project is damaged or in a layout LYNX cannot read");
    }
    if (out.tracks.empty())
        return fail ("no track could be read from this Cakewalk Next project");
    return out;
}
} // namespace lynx::cnp
