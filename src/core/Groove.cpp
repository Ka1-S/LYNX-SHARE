#include "core/Groove.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>

#include "core/ClipLauncher.h"
#include "core/NoteChance.h"
#include "core/XmlLite.h"

namespace lynx::groove
{
const char* baseName (GrooveBase base) noexcept
{
    switch (base)
    {
        case GrooveBase::quarter: return "1/4";
        case GrooveBase::eighth: return "1/8";
        case GrooveBase::eighthTriplet: return "1/8T";
        case GrooveBase::sixteenth: return "1/16";
        case GrooveBase::sixteenthTriplet: return "1/16T";
        case GrooveBase::thirtySecond: return "1/32";
    }
    return "1/16";
}

// --- the pool --------------------------------------------------------------------------------------------------------
const Groove* find (const GroovePool& pool, std::uint32_t id) noexcept
{
    if (id == 0)
        return nullptr;
    for (const auto& g : pool.grooves)
        if (g.id == id)
            return &g;
    return nullptr;
}

Groove* find (GroovePool& pool, std::uint32_t id) noexcept
{
    return const_cast<Groove*> (find (std::as_const (pool), id));
}

namespace
{
void tidy (Groove& g)
{
    g.base = (GrooveBase) std::clamp ((int) g.base, 0, (int) GrooveBase::thirtySecond);
    g.quantize = std::clamp (g.quantize, 0.0f, 1.0f);
    g.timing = std::clamp (g.timing, 0.0f, 1.0f);
    g.random = std::clamp (g.random, 0.0f, 1.0f);
    g.velocity = std::clamp (g.velocity, -1.0f, 1.0f);
    g.length = std::max<std::int64_t> (baseTicks (g.base), g.length);
    for (auto& p : g.points)
    {
        p.tick = std::clamp<std::int64_t> (p.tick, 0, g.length - 1);
        p.velocity = std::clamp (p.velocity, 0.0f, 1.0f);
    }
    std::stable_sort (g.points.begin(), g.points.end(), [] (const GroovePoint& a, const GroovePoint& b) { return a.tick < b.tick; });
}

// The template's point of the Base slot at grid position `grid` (already inside the template's length): the nearest
// point less than half a slot before it and at most half a slot after it, also across the template's wrap.
struct Slot
{
    bool found = false;
    double offset = 0.0;
    float accent = 1.0f;
};

Slot slotAt (const Groove& g, std::int64_t grid) noexcept
{
    Slot out;
    if (g.points.empty())
        return out;
    const auto half = (double) baseTicks (g.base) / 2.0;
    const auto length = (double) g.length;
    auto best = half + 1.0;
    const auto consider = [&] (const GroovePoint& p, double shift) {
        const auto d = (double) p.tick + shift - (double) grid;
        if (d > -half && d <= half && std::abs (d) < best)
        {
            best = std::abs (d);
            out = { true, d, p.velocity };
        }
    };
    const auto it = std::lower_bound (g.points.begin(), g.points.end(), grid, [] (const GroovePoint& p, std::int64_t t) { return p.tick < t; });
    // the points around the grid position (those of one slot are next to each other), and the template's ends
    for (auto i = it; i != g.points.end() && (double) i->tick - (double) grid <= half; ++i)
        consider (*i, 0.0);
    for (auto i = it; i != g.points.begin();)
    {
        --i;
        if ((double) grid - (double) i->tick >= half)
            break;
        consider (*i, 0.0);
    }
    if ((double) grid < half)
        for (auto i = g.points.end(); i != g.points.begin();)
        {
            --i;
            if (length - (double) i->tick >= half)
                break;
            consider (*i, -length);
        }
    if (length - (double) grid <= half)
        for (auto i = g.points.begin(); i != g.points.end() && (double) i->tick <= half; ++i)
            consider (*i, length);
    return out;
}

struct Range
{
    float low = 1.0f, high = 1.0f;
};
Range accentRange (const Groove& g) noexcept
{
    Range r { 1.0f, 0.0f };
    for (const auto& p : g.points)
    {
        r.low = std::min (r.low, p.velocity);
        r.high = std::max (r.high, p.velocity);
    }
    if (g.points.empty() || r.high <= 0.0f)
        return {};
    return r;
}

constexpr double randomSpan (std::int64_t base) noexcept { return (double) base / 4.0; } // ± at Random 100 %
} // namespace

std::uint32_t add (GroovePool& pool, Groove groove)
{
    std::uint32_t id = 1;
    for (const auto& g : pool.grooves)
        id = std::max (id, g.id + 1);
    groove.id = id;
    tidy (groove);
    pool.grooves.push_back (std::move (groove));
    return id;
}

bool remove (Song& song, std::uint32_t id)
{
    auto& list = song.grooves.grooves;
    const auto it = std::find_if (list.begin(), list.end(), [id] (const Groove& g) { return g.id == id; });
    if (id == 0 || it == list.end())
        return false;
    list.erase (it);
    if (song.clipGrid)
        for (auto& s : song.clipGrid->slots)
            if (s.groove == id)
                s.groove = 0;
    song.forEachClipList ([id] (std::vector<Clip>& clips) { // (round 190fm: the Playlist's clips)
        for (auto& c : clips)
            if (c.groove == id)
                c.groove = 0;
    });
    return true;
}

int users (const Song& song, std::uint32_t id) noexcept
{
    auto n = 0;
    if (id != 0 && song.clipGrid)
        for (const auto& c : song.clipGrid->clips)
            if (c.length > 0 && c.gridSlot >= 0 && c.gridSlot < (int) song.clipGrid->slots.size()
                && song.clipGrid->slots[(std::size_t) c.gridSlot].groove == id)
                ++n;
    if (id != 0)
        song.forEachClipList ([&n, id] (const std::vector<Clip>& clips) { // (round 190fm: the Playlist's clips)
            for (const auto& c : clips)
                if (c.gridSlot < 0 && c.groove == id && c.kind == ClipKind::pattern && c.length > 0)
                    ++n;
        });
    return n;
}

const Groove* ofClip (const Song& song, const Clip& clip) noexcept
{
    if (song.grooves.grooves.empty())
        return nullptr;
    if (clip.gridSlot < 0) // a Playlist clip (round 190fm): its own groove, 0 for every clip that never had one
        return clip.kind == ClipKind::pattern ? find (song.grooves, clip.groove) : nullptr;
    if (! song.clipGrid || clip.gridSlot >= (int) song.clipGrid->slots.size())
        return nullptr;
    return find (song.grooves, song.clipGrid->slots[(std::size_t) clip.gridSlot].groove);
}

bool setClipGroove (Song& song, int track, int scene, std::uint32_t id)
{
    if (! song.clipGrid || (id != 0 && find (song.grooves, id) == nullptr))
        return false;
    auto* slot = launcher::settingsAt (*song.clipGrid, track, scene);
    if (slot == nullptr)
        return false;
    slot->groove = id;
    return true;
}

bool setPlaylistClipGroove (Song& song, const std::vector<int>& clips, std::uint32_t id)
{
    if (id != 0 && find (song.grooves, id) == nullptr)
        return false;
    auto any = false;
    for (const auto i : clips)
        if (i >= 0 && i < (int) song.playlist.size() && song.playlist[(std::size_t) i].kind == ClipKind::pattern)
        {
            song.playlist[(std::size_t) i].groove = id;
            any = true;
        }
    return any;
}

// --- the maths -------------------------------------------------------------------------------------------------------
Played apply (const Groove& g, float amount, std::int64_t start, float velocity, std::uint32_t bits) noexcept
{
    const auto base = (double) baseTicks (g.base);
    const auto scale = (double) std::clamp (amount, 0.0f, maxAmount);
    auto at = (double) start;

    // 1. straight quantisation to the Base
    const auto nearest = std::floor (at / base + 0.5) * base;
    at += (nearest - at) * (double) g.quantize;

    // 2. the template: the note takes the offset its Base slot has in the template
    const auto grid = (std::int64_t) std::llround (std::floor (at / base + 0.5) * base);
    const auto length = std::max<std::int64_t> (1, g.length);
    const auto slot = slotAt (g, ((grid % length) + length) % length);
    if (slot.found)
        at += slot.offset * (double) g.timing * scale;

    // 3. random timing
    if (g.random > 0.0f && scale > 0.0)
        at += ((double) bits / 4294967296.0 * 2.0 - 1.0) * randomSpan (baseTicks (g.base)) * (double) g.random * scale;

    Played out;
    out.start = std::max<std::int64_t> (0, (std::int64_t) std::llround (at));
    out.velocity = velocity;

    // 4. accents: the template's velocity against its loudest note; a negative amount mirrors the accents
    if (slot.found && g.velocity != 0.0f && scale > 0.0)
    {
        const auto range = accentRange (g);
        const auto level = (double) slot.accent / (double) range.high;
        const auto mirrored = ((double) range.low + (double) range.high - (double) slot.accent) / (double) range.high;
        const auto a = std::min (1.0, std::abs ((double) g.velocity) * scale);
        const auto factor = 1.0 + a * ((g.velocity > 0.0f ? level : mirrored) - 1.0);
        out.velocity = (float) std::clamp ((double) velocity * factor, 1.0 / 127.0, 1.0);
    }
    return out;
}

std::int64_t maxShift (const Groove& g, float amount) noexcept
{
    const auto base = (double) baseTicks (g.base);
    const auto scale = (double) std::clamp (amount, 0.0f, maxAmount);
    return (std::int64_t) std::ceil (base / 2.0 * (double) g.quantize + base / 2.0 * (double) g.timing * scale
                                     + randomSpan (baseTicks (g.base)) * (double) g.random * scale)
           + 1;
}

std::uint32_t randomBits (std::uint32_t seed, std::size_t noteIndex, std::int64_t pass) noexcept
{
    return (std::uint32_t) (chance::mix (chance::context (seed, 0x67726F6F7665ull + (std::uint64_t) noteIndex, pass)) >> 32);
}

namespace
{
// Commit's common part: `clip` (of the grid or the Playlist) plays `groove`; its pattern's notes are written through it. A pattern
// another clip plays too is copied first and only `clip` moves to the copy.
void writeThrough (Song& song, Clip& clip, const Groove& groove)
{
    auto pattern = clip.pattern;
    auto uses = 0;
    song.forEachClipList ([&] (std::vector<Clip>& clips) {
        for (const auto& c : clips)
            if (c.kind == ClipKind::pattern && c.pattern == pattern && c.length > 0)
                ++uses;
    });
    if (uses > 1)
    {
        auto copy = song.patterns[(std::size_t) pattern];
        copy.uid = 0;
        song.patterns.push_back (std::move (copy));
        pattern = (int) song.patterns.size() - 1;
        clip.pattern = pattern;
    }
    auto& notes = song.patterns[(std::size_t) pattern].notes;
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        const auto played = apply (groove, song.grooves.amount, notes[i].start, notes[i].velocity, randomBits (song.chanceSeed, i, 0));
        notes[i].start = played.start;
        notes[i].velocity = played.velocity;
    }
    song.patterns[(std::size_t) pattern].sortNotes();
}
} // namespace

bool commit (Song& song, int track, int scene)
{
    if (! song.clipGrid)
        return false;
    auto& grid = *song.clipGrid;
    const auto* clip = launcher::clipAt (grid, track, scene);
    if (clip == nullptr || clip->kind != ClipKind::pattern || clip->pattern < 0 || clip->pattern >= (int) song.patterns.size())
        return false;
    const auto* g = ofClip (song, *clip);
    if (g == nullptr)
        return false;
    const auto groove = *g;
    for (auto& c : grid.clips)
        if (&c == clip)
        {
            writeThrough (song, c, groove);
            break;
        }
    if (auto* slot = launcher::settingsAt (grid, track, scene))
        slot->groove = 0;
    return true;
}

bool commitPlaylistClip (Song& song, std::size_t index)
{
    if (index >= song.playlist.size())
        return false;
    auto& clip = song.playlist[index];
    if (clip.kind != ClipKind::pattern || clip.pattern < 0 || clip.pattern >= (int) song.patterns.size())
        return false;
    const auto* g = ofClip (song, clip);
    if (g == nullptr)
        return false;
    const auto groove = *g;
    writeThrough (song, clip, groove);
    clip.groove = 0;
    return true;
}

Groove extract (const Pattern& pattern, std::int64_t length, GrooveBase base, std::string name)
{
    Groove g;
    g.name = std::move (name);
    g.base = base;
    const auto step = baseTicks (base);
    g.length = std::max (step, (length + step - 1) / step * step);
    const auto slots = (std::size_t) (g.length / step);
    std::vector<const Note*> loudest (slots, nullptr);
    for (const auto& n : pattern.notes)
    {
        if (n.muted || n.start < 0)
            continue;
        const auto slot = (std::size_t) (((n.start + step / 2) / step) % (std::int64_t) slots);
        if (n.start >= g.length + step / 2)
            continue;
        if (loudest[slot] == nullptr || n.velocity > loudest[slot]->velocity)
            loudest[slot] = &n;
    }
    for (std::size_t s = 0; s < slots; ++s)
        if (const auto* n = loudest[s])
        {
            // (a note just before the template's end belongs to the first slot: half a slot early at most)
            auto tick = n->start;
            if (s == 0 && tick > g.length / 2)
                tick -= g.length;
            g.points.push_back ({ ((tick % g.length) + g.length) % g.length, n->velocity });
        }
    tidy (g);
    return g;
}

Groove extractFromClip (const Song& song, const Clip& clip, GrooveBase base, std::string name)
{
    if (clip.kind != ClipKind::pattern || clip.pattern < 0 || clip.pattern >= (int) song.patterns.size() || clip.length <= 0)
    {
        Groove none;
        none.name = std::move (name);
        none.base = base;
        return none;
    }
    Pattern window; // the notes the clip plays, from its offset on
    for (auto n : song.patterns[(std::size_t) clip.pattern].notes)
        if (n.start >= clip.offset && n.start < clip.offset + clip.length)
        {
            n.start -= clip.offset;
            window.notes.push_back (n);
        }
    return extract (window, clip.length, base, std::move (name));
}

// --- LYNX's own grooves ----------------------------------------------------------------------------------------------
namespace
{
Groove named (std::string name, GrooveBase base, std::int64_t length)
{
    Groove g;
    g.name = std::move (name);
    g.base = base;
    g.length = length;
    return g;
}

// Swing: of every pair of Base notes the second one sits `percent` % of the way through the pair (50 = straight).
Groove swing (const char* what, GrooveBase base, int percent)
{
    const auto step = baseTicks (base);
    auto g = named (std::string ("Swing ") + what + " " + std::to_string (percent), base, 4 * ppq);
    for (std::int64_t t = 0, i = 0; t < g.length; t += step, ++i)
        g.points.push_back ({ i % 2 == 0 ? t : t - step + (std::int64_t) std::llround (2.0 * (double) step * percent / 100.0), 1.0f });
    return g;
}

// A feel: every Base slot of a bar gets the offset and accent `shape` gives for its index.
template <typename Shape>
Groove shaped (const char* name, GrooveBase base, std::int64_t length, Shape shape)
{
    const auto step = baseTicks (base);
    auto g = named (name, base, length);
    for (std::int64_t t = 0, i = 0; t < length; t += step, ++i)
    {
        const std::pair<int, float> p = shape ((int) i);
        g.points.push_back ({ ((t + p.first) % length + length) % length, p.second });
    }
    return g;
}

// A fixed "loose hand": the same small offsets and accents every time (a hash of the slot, no random source).
std::pair<int, float> loose (int i, int ticks, float depth)
{
    const auto h = chance::mix (0x4C594E58ull + (std::uint64_t) i * 7919u);
    const auto offset = (int) std::lround ((chance::unit (h) * 2.0 - 1.0) * ticks);
    const auto accent = 1.0f - depth * (float) chance::unit (chance::mix (h));
    return { i % 4 == 0 ? offset / 3 : offset, accent };
}

std::vector<BankEntry> makeBank()
{
    std::vector<BankEntry> bank;
    const auto bar = (std::int64_t) 4 * ppq;
    for (const auto percent : { 54, 58, 62, 66, 70, 75 })
        bank.push_back ({ "Swing", swing ("8ths", GrooveBase::eighth, percent) });
    for (const auto percent : { 54, 58, 62, 66, 70, 75 })
        bank.push_back ({ "Swing", swing ("16ths", GrooveBase::sixteenth, percent) });
    for (const auto percent : { 54, 58, 62, 66, 70, 75 })
        bank.push_back ({ "Swing", swing ("32nds", GrooveBase::thirtySecond, percent) });

    // round 190fm, "Classic swing": the swing steps drum machines publish for their timing correction (one family 50, 54,
    // 58, 62, 66, 71, 75 %; another 50, 54, 58, 63, 67, 71 %), by the same formula. As on those machines the notes are
    // first put on the grid (Quantize 100 %), then every second one is delayed: 50 % is the plain grid. LYNX's own
    // names, no machine's
    for (const auto* what : { "8ths", "16ths", "32nds" })
        for (const auto percent : classicSwingSteps())
        {
            const auto base = what[0] == '8' ? GrooveBase::eighth : what[0] == '1' ? GrooveBase::sixteenth : GrooveBase::thirtySecond;
            auto g = swing (what, base, percent);
            g.name += " %";
            g.quantize = 1.0f;
            bank.push_back ({ "Classic swing", std::move (g) });
        }

    bank.push_back ({ "Feel", shaped ("Laid back 16ths", GrooveBase::sixteenth, bar, [] (int i) { return std::pair { i % 2 == 1 ? 26 : (i % 4 == 2 ? 12 : 0), i % 4 == 0 ? 1.0f : 0.82f }; }) });
    bank.push_back ({ "Feel", shaped ("Pushed 16ths", GrooveBase::sixteenth, bar, [] (int i) { return std::pair { i % 2 == 1 ? -22 : (i % 4 == 2 ? -10 : 0), i % 4 == 0 ? 1.0f : 0.85f }; }) });
    bank.push_back ({ "Feel", shaped ("Late backbeat", GrooveBase::quarter, bar, [] (int i) { return std::pair { i % 2 == 1 ? 34 : 0, i % 2 == 1 ? 1.0f : 0.9f }; }) });
    bank.push_back ({ "Feel", shaped ("Early backbeat", GrooveBase::quarter, bar, [] (int i) { return std::pair { i % 2 == 1 ? -28 : 0, i % 2 == 1 ? 1.0f : 0.9f }; }) });
    bank.push_back ({ "Feel", shaped ("Loose 8ths", GrooveBase::eighth, 2 * bar, [] (int i) { return loose (i, 30, 0.25f); }) });
    bank.push_back ({ "Feel", shaped ("Loose 16ths", GrooveBase::sixteenth, 2 * bar, [] (int i) { return loose (i + 100, 22, 0.3f); }) });
    bank.push_back ({ "Feel", shaped ("Wobbly 16ths", GrooveBase::sixteenth, 2 * bar, [] (int i) { return loose (i + 500, 48, 0.4f); }) });

    const auto accent = [&] (const char* name, GrooveBase base, std::int64_t length, auto shape) {
        auto g = shaped (name, base, length, [shape] (int i) { return std::pair { 0, (float) shape (i) }; });
        g.velocity = 1.0f; // an accent groove does its work through Velocity
        bank.push_back ({ "Accent", std::move (g) });
    };
    accent ("Accent beats", GrooveBase::sixteenth, bar, [] (int i) { return i % 4 == 0 ? 1.0 : 0.6; });
    accent ("Accent off-beats", GrooveBase::eighth, bar, [] (int i) { return i % 2 == 1 ? 1.0 : 0.6; });
    accent ("Accent two and four", GrooveBase::quarter, bar, [] (int i) { return i % 2 == 1 ? 1.0 : 0.7; });
    accent ("Accent one", GrooveBase::quarter, bar, [] (int i) { return i == 0 ? 1.0 : 0.72; });
    accent ("Rolling 16ths", GrooveBase::sixteenth, bar, [] (int i) { return 0.7 + 0.3 * std::cos ((double) (i % 4) * 1.5707963267948966); });
    accent ("Rise over one bar", GrooveBase::sixteenth, bar, [] (int i) { return 0.4 + 0.6 * (double) i / 15.0; });
    accent ("Fall over one bar", GrooveBase::sixteenth, bar, [] (int i) { return 1.0 - 0.6 * (double) i / 15.0; });
    accent ("Rise over four bars", GrooveBase::eighth, 4 * bar, [] (int i) { return 0.35 + 0.65 * (double) i / 31.0; });

    for (const auto base : { GrooveBase::quarter, GrooveBase::eighth, GrooveBase::eighthTriplet, GrooveBase::sixteenth,
                             GrooveBase::sixteenthTriplet, GrooveBase::thirtySecond })
    {
        auto g = shaped ("", base, bar, [] (int) { return std::pair { 0, 1.0f }; });
        g.name = std::string ("Straight ") + baseName (base);
        g.quantize = 1.0f; // the plain grids quantise; their template moves nothing
        g.timing = 0.0f;
        bank.push_back ({ "Utility", std::move (g) });
    }
    for (auto& e : bank)
        tidy (e.groove);
    return bank;
}
} // namespace

const std::vector<int>& classicSwingSteps()
{
    static const std::vector<int> steps { 50, 54, 58, 62, 63, 66, 67, 71, 75 };
    return steps;
}

const std::vector<BankEntry>& factoryBank()
{
    static const auto bank = makeBank();
    return bank;
}

// --- round 190zb_c (G-grooveFiles 4e16ba): the binary groove file ---------------------------------------------------
// Older Live grooves are not XML but a serialised object graph (studied on groove files of the owner's install, read
// as data only; nothing of them ships). The file describes itself, so it is read by its own description:
//   "AB 1E 56 78", 5 header bytes, the root class (a tag), int32 class count, the classes:
//     tag = u8 0, u8 flags, u8 length, the ASCII name
//     class = tag, int32 field count (-1: a list or slot of tagged objects, -3: an array of one class), the fields:
//     field = uint32 length + UTF-16LE name, u8 kind (0x10 bool u8, 0x11 int32, 0x12 float, 0x14 string = uint32
//             length + UTF-16LE, 0x17 double, 0x18 int64, 0x31 uint32 length + bytes; 0x00: an object of the class whose
//             tag follows)
//   then the root object: its fields in order (objects inline); a list / slot: int32 (its id space), then per item a
//   tag, an int32 id and the item's fields, closed by an empty tag (3 zero bytes); an array: int32 count, the element
//   class's tag, the elements' fields.
// It is turned into the XML the newer files hold (an element per object, a primitive field as an attribute: <Name
// Value="..."/>, <MidiNoteEvent Time=".." Velocity=".." IsEnabled="true"/>), which fromGrooveElement reads.
namespace
{
constexpr std::uint8_t binaryAgrMagic[4] = { 0xAB, 0x1E, 0x56, 0x78 };

class BinaryAgr
{
public:
    BinaryAgr (const std::uint8_t* data, std::size_t size) : d (data), n (size) {}

    bool toXml (std::string& xml, std::string& why)
    {
        std::string root;
        if (n < 9 + 3 || std::memcmp (d, binaryAgrMagic, 4) != 0)
            return fail (why, "not a binary groove file");
        pos = 9;
        if (! tag (root) || root.empty())
            return fail (why, "damaged header");
        std::int32_t count = 0;
        if (! i32 (count) || count <= 0 || count > 4096)
            return fail (why, "damaged class list");
        for (std::int32_t c = 0; c < count; ++c)
            if (! readClass())
                return fail (why, "damaged class list");
        std::string body;
        if (! object (root, elementName (root), {}, body) && (body.empty() || written > maxXml))
            return fail (why, "damaged groove data");
        xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton>" + body + "</Ableton>\n";
        return true;
    }

private:
    struct Field
    {
        std::string name, type; // type: the class of a kind-0 field
        std::uint8_t kind = 0;
    };
    struct Class
    {
        std::int32_t count = 0;
        std::vector<Field> fields;
    };
    const std::uint8_t* d;
    std::size_t n, pos = 0, nodes = 0, written = 0;
    int depth = 0;
    std::map<std::string, Class> classes;
    static constexpr std::size_t maxNodes = 400000, maxXml = 64u << 20;

    static bool fail (std::string& why, const char* text)
    {
        why = text;
        return false;
    }
    bool has (std::size_t k) const noexcept { return pos <= n && k <= n - pos; }
    bool u8 (std::uint8_t& v)
    {
        if (! has (1)) return false;
        v = d[pos++];
        return true;
    }
    bool u32 (std::uint32_t& v)
    {
        if (! has (4)) return false;
        v = (std::uint32_t) d[pos] | (std::uint32_t) d[pos + 1] << 8 | (std::uint32_t) d[pos + 2] << 16 | (std::uint32_t) d[pos + 3] << 24;
        pos += 4;
        return true;
    }
    bool i32 (std::int32_t& v)
    {
        std::uint32_t u = 0;
        if (! u32 (u)) return false;
        v = (std::int32_t) u;
        return true;
    }
    bool tag (std::string& name)
    {
        if (! has (3)) return false;
        const auto length = (std::size_t) d[pos + 2];
        pos += 3;
        if (! has (length)) return false;
        name.assign ((const char*) d + pos, length);
        pos += length;
        for (const auto c : name)
            if ((unsigned char) c < 0x20 || (unsigned char) c > 0x7E) // ("Slot<Compound>": element names are made safe)
                return false;
        return true;
    }
    bool utf16 (std::uint32_t units, std::string& out)
    {
        if (units > (1u << 20) || ! has ((std::size_t) units * 2)) return false;
        out.clear();
        for (std::uint32_t i = 0; i < units; ++i)
        {
            std::uint32_t c = (std::uint32_t) d[pos] | (std::uint32_t) d[pos + 1] << 8;
            pos += 2;
            if (c >= 0xD800 && c < 0xDC00 && i + 1 < units)
            {
                const std::uint32_t low = (std::uint32_t) d[pos] | (std::uint32_t) d[pos + 1] << 8;
                if (low >= 0xDC00 && low < 0xE000)
                {
                    c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                    pos += 2;
                    ++i;
                }
            }
            if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
            if (c < 0x80) out += (char) c;
            else if (c < 0x800) { out += (char) (0xC0 | c >> 6); out += (char) (0x80 | (c & 0x3F)); }
            else if (c < 0x10000) { out += (char) (0xE0 | c >> 12); out += (char) (0x80 | (c >> 6 & 0x3F)); out += (char) (0x80 | (c & 0x3F)); }
            else { out += (char) (0xF0 | c >> 18); out += (char) (0x80 | (c >> 12 & 0x3F)); out += (char) (0x80 | (c >> 6 & 0x3F)); out += (char) (0x80 | (c & 0x3F)); }
        }
        return true;
    }
    // a class name as an XML element name ("Slot<Compound>" → "Slot_Compound_")
    static std::string elementName (std::string name)
    {
        for (auto& c : name)
            if (! std::isalnum ((unsigned char) c) && c != '_' && c != '-' && c != '.')
                c = '_';
        if (name.empty() || std::isdigit ((unsigned char) name[0]) || name[0] == '-' || name[0] == '.')
            name.insert (name.begin(), '_');
        return name;
    }

    bool readClass()
    {
        std::string name;
        Class c;
        if (! tag (name) || name.empty() || ! i32 (c.count) || c.count < -3 || c.count > 4096)
            return false;
        for (std::int32_t f = 0; f < c.count; ++f)
        {
            Field field;
            std::uint32_t length = 0;
            if (! u32 (length) || length == 0 || length > 256 || ! utf16 (length, field.name) || ! u8 (field.kind))
                return false;
            for (const auto ch : field.name)
                if (! std::isalnum ((unsigned char) ch) && ch != '_')
                    return false;
            // (kind 0 is also the first byte of the class tag that follows: u8 0, u8 flags, u8 length, the name)
            if (field.kind == 0 && (! (--pos, tag (field.type)) || field.type.empty()))
                return false;
            c.fields.push_back (std::move (field));
        }
        classes[name] = std::move (c);
        return true;
    }
    bool primitive (std::uint8_t kind, std::string& text)
    {
        char buf[40];
        switch (kind)
        {
            case 0x10: { std::uint8_t v = 0; if (! u8 (v)) return false; text = v != 0 ? "true" : "false"; return true; }
            case 0x11: { std::int32_t v = 0; if (! i32 (v)) return false; text = std::to_string (v); return true; }
            case 0x12:
            {
                std::uint32_t u = 0;
                if (! u32 (u)) return false;
                float v;
                std::memcpy (&v, &u, 4);
                std::snprintf (buf, sizeof (buf), "%.9g", std::isfinite (v) ? (double) v : 0.0);
                text = buf;
                return true;
            }
            case 0x17:
            {
                if (! has (8)) return false;
                std::uint64_t u = 0;
                for (int i = 7; i >= 0; --i)
                    u = u << 8 | d[pos + (std::size_t) i];
                pos += 8;
                double v;
                std::memcpy (&v, &u, 8);
                std::snprintf (buf, sizeof (buf), "%.17g", std::isfinite (v) ? v : 0.0);
                text = buf;
                return true;
            }
            case 0x14:
            {
                std::uint32_t units = 0;
                std::string s;
                if (! u32 (units) || ! utf16 (units, s)) return false;
                text = xml::escape (s);
                return true;
            }
            case 0x18: // int64 (a file size)
            {
                if (! has (8)) return false;
                std::uint64_t u = 0;
                for (int i = 7; i >= 0; --i)
                    u = u << 8 | d[pos + (std::size_t) i];
                pos += 8;
                text = std::to_string ((long long) u);
                return true;
            }
            case 0x31: // binary data (an alias of the file it was made from): skipped
            {
                std::uint32_t bytes = 0;
                if (! u32 (bytes) || ! has (bytes)) return false;
                pos += bytes;
                text.clear();
                return true;
            }
            default: return false; // (a kind whose size is unknown: the rest cannot be read)
        }
    }
    // One object of class `cls` as the element `element` (with `extra` attributes), appended to `out`
    bool object (const std::string& cls, const std::string& element, const std::string& extra, std::string& out)
    {
        const auto it = classes.find (cls);
        if (it == classes.end() || ++nodes > maxNodes || depth > 48 || written > maxXml)
            return false;
        const auto& c = it->second;
        ++depth;
        std::string attrs = extra, kids;
        bool ok = true;
        if (c.count >= 0)
        {
            for (const auto& f : c.fields)
            {
                if (f.kind == 0)
                    ok = object (f.type, f.name, {}, kids);
                else
                {
                    std::string text;
                    ok = primitive (f.kind, text);
                    attrs += " " + f.name + "=\"" + text + "\"";
                }
                if (! ok)
                    break;
            }
        }
        else if (c.count == -1) // a list / slot of tagged objects, closed by an empty tag
        {
            std::int32_t ids = 0;
            ok = i32 (ids);
            for (int items = 0; ok; ++items)
            {
                std::string itemClass;
                std::int32_t id = 0;
                if (! tag (itemClass))
                    ok = false;
                else if (itemClass.empty())
                    break;
                else if (items > 100000 || ! i32 (id))
                    ok = false;
                else
                {
                    const auto ic = classes.find (itemClass);
                    ok = ic != classes.end() && ic->second.count >= 0
                         && object (itemClass, elementName (itemClass), " Id=\"" + std::to_string (id) + "\"", kids);
                }
            }
        }
        else if (c.count == -3) // an array: count, the element class, the elements
        {
            std::int32_t count = 0;
            std::string itemClass;
            ok = i32 (count) && count >= 0 && count <= 1000000;
            if (ok && count > 0)
            {
                ok = tag (itemClass) && classes.count (itemClass) > 0 && classes[itemClass].count >= 0;
                for (std::int32_t i = 0; ok && i < count; ++i)
                    ok = object (itemClass, elementName (itemClass), {}, kids);
            }
        }
        else
            ok = false;
        --depth;
        // (also what was read of an object that could not be read to its end: the groove's fields come before the
        // file's own source information, which is all that may be left out)
        const auto before = out.size();
        out += "<" + element + attrs + (kids.empty() ? "/>" : ">" + kids + "</" + element + ">");
        written += out.size() - before;
        return ok && written <= maxXml;
    }
};

std::string number (double v)
{
    char buf[40];
    std::snprintf (buf, sizeof (buf), "%.10g", std::isfinite (v) ? v : 0.0);
    return buf;
}
} // namespace

bool isBinaryAgr (const std::uint8_t* data, std::size_t size) noexcept
{
    return data != nullptr && size >= 4 && std::memcmp (data, binaryAgrMagic, 4) == 0;
}

bool binaryAgrToXml (const std::uint8_t* data, std::size_t size, std::string& xmlText, std::string* error)
{
    std::string why;
    BinaryAgr reader (data, size);
    if (reader.toXml (xmlText, why))
        return true;
    if (error != nullptr)
        *error = why;
    return false;
}

// Round 190zb_c (G-grooveFiles 28cea1): a groove as the XML groove file Live 11 and later write, with what a groove
// needs (the template clip looping over its length, one note per point, the Base and the four amounts); every other
// clip setting is left to the reader's defaults.
std::string toAgrText (const Groove& g)
{
    const auto beats = (double) std::max<std::int64_t> (1, g.length) / (double) ppq;
    const auto name = xml::escape (g.name);
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"11.0_432\" Creator=\"LYNX SHARE\">\n"
                    "\t<Groove>\n\t\t<Name Value=\"" + name + "\" />\n\t\t<Clip>\n\t\t\t<Value>\n\t\t\t\t<MidiClip Id=\"0\" Time=\"0\">\n";
    const auto l = number (beats);
    s += "\t\t\t\t\t<CurrentStart Value=\"0\" />\n\t\t\t\t\t<CurrentEnd Value=\"" + l + "\" />\n\t\t\t\t\t<Loop>\n\t\t\t\t\t\t<LoopStart Value=\"0\" />\n"
         "\t\t\t\t\t\t<LoopEnd Value=\"" + l + "\" />\n\t\t\t\t\t\t<StartRelative Value=\"0\" />\n\t\t\t\t\t\t<LoopOn Value=\"true\" />\n"
         "\t\t\t\t\t\t<OutMarker Value=\"" + l + "\" />\n\t\t\t\t\t\t<HiddenLoopStart Value=\"0\" />\n\t\t\t\t\t\t<HiddenLoopEnd Value=\"" + l + "\" />\n"
         "\t\t\t\t\t</Loop>\n\t\t\t\t\t<Name Value=\"" + name + "\" />\n\t\t\t\t\t<Annotation Value=\"\" />\n"
         "\t\t\t\t\t<TimeSignature>\n\t\t\t\t\t\t<TimeSignatures>\n\t\t\t\t\t\t\t<RemoteableTimeSignature Id=\"0\">\n"
         "\t\t\t\t\t\t\t\t<Numerator Value=\"4\" />\n\t\t\t\t\t\t\t\t<Denominator Value=\"4\" />\n\t\t\t\t\t\t\t\t<Time Value=\"0\" />\n"
         "\t\t\t\t\t\t\t</RemoteableTimeSignature>\n\t\t\t\t\t\t</TimeSignatures>\n\t\t\t\t\t</TimeSignature>\n"
         "\t\t\t\t\t<Notes>\n\t\t\t\t\t\t<KeyTracks>\n\t\t\t\t\t\t\t<KeyTrack Id=\"0\">\n\t\t\t\t\t\t\t\t<Notes>\n";
    int noteId = 0;
    for (const auto& p : g.points)
        s += "\t\t\t\t\t\t\t\t\t<MidiNoteEvent Time=\"" + number ((double) p.tick / (double) ppq) + "\" Duration=\"0.0625\" Velocity=\""
             + number (std::round (std::clamp ((double) p.velocity, 0.0, 1.0) * 127.0 * 1000.0) / 1000.0)
             + "\" VelocityDeviation=\"0\" OffVelocity=\"64\" Probability=\"1\" IsEnabled=\"true\" NoteId=\"" + std::to_string (++noteId) + "\" />\n";
    s += "\t\t\t\t\t\t\t\t</Notes>\n\t\t\t\t\t\t\t\t<MidiKey Value=\"36\" />\n\t\t\t\t\t\t\t</KeyTrack>\n\t\t\t\t\t\t</KeyTracks>\n"
         "\t\t\t\t\t\t<NoteIdGenerator>\n\t\t\t\t\t\t\t<NextId Value=\"" + std::to_string (noteId + 1) + "\" />\n\t\t\t\t\t\t</NoteIdGenerator>\n"
         "\t\t\t\t\t</Notes>\n\t\t\t\t</MidiClip>\n\t\t\t</Value>\n\t\t</Clip>\n";
    s += "\t\t<Grid Value=\"" + std::to_string ((int) g.base) + "\" />\n"
         "\t\t<QuantizationAmount Value=\"" + number (std::round (g.quantize * 1000.0) / 10.0) + "\" />\n"
         "\t\t<TimingAmount Value=\"" + number (std::round (g.timing * 1000.0) / 10.0) + "\" />\n"
         "\t\t<RandomAmount Value=\"" + number (std::round (g.random * 1000.0) / 10.0) + "\" />\n"
         "\t\t<VelocityAmount Value=\"" + number (std::round (g.velocity * 1000.0) / 10.0) + "\" />\n"
         "\t\t<Annotation Value=\"\" />\n\t\t<Selection Value=\"false\" />\n\t\t<SourceContext />\n\t</Groove>\n</Ableton>\n";
    return s;
}

// --- a groove file of the user's -------------------------------------------------------------------------------------
bool parseAgr (std::string text, Groove& out, std::string* error)
{
    // round 190zb_c: the binary form, as its XML first
    if (isBinaryAgr ((const std::uint8_t*) text.data(), text.size()))
    {
        std::string converted;
        if (! binaryAgrToXml ((const std::uint8_t*) text.data(), text.size(), converted, error))
            return false;
        text = std::move (converted);
    }
    xml::Document doc;
    std::string parseError;
    if (! doc.parse (std::move (text), &parseError))
    {
        if (error != nullptr)
            *error = "not XML";
        return false;
    }
    const auto root = doc.root();
    const auto node = root.name() == "Groove" ? root : root.find ("Groove");
    if (! node)
    {
        if (error != nullptr)
            *error = "no groove in the file";
        return false;
    }
    return fromGrooveElement (node, out, error);
}

bool fromGrooveElement (const xml::Element& node, Groove& out, std::string* error)
{
    const auto fail = [&] (const char* why) {
        if (error != nullptr)
            *error = why;
        return false;
    };
    const auto clip = node.path ("Clip/Value/MidiClip");
    if (! clip)
        return fail ("the groove has no template");

    Groove g;
    g.name = node.value ("Name");
    g.base = (GrooveBase) std::clamp ((int) node.number ("Grid", 3.0), 0, (int) GrooveBase::thirtySecond);
    g.quantize = (float) (node.number ("QuantizationAmount", 0.0) / 100.0);
    g.timing = (float) (node.number ("TimingAmount", 100.0) / 100.0);
    g.random = (float) (node.number ("RandomAmount", 0.0) / 100.0);
    g.velocity = (float) (node.number ("VelocityAmount", 0.0) / 100.0);

    // the template: the clip's notes between its loop points, in beats
    const auto from = clip.number ("Loop/LoopStart", 0.0);
    auto to = clip.number ("Loop/LoopEnd", 0.0);
    if (to <= from)
        to = from + 4.0;
    g.length = std::max<std::int64_t> (1, (std::int64_t) std::llround ((to - from) * ppq));
    for (const auto& keyTrack : clip.path ("Notes/KeyTracks").children ("KeyTrack"))
        for (const auto& n : keyTrack.path ("Notes").children ("MidiNoteEvent"))
        {
            if (n.hasAttr ("IsEnabled") && n.attr ("IsEnabled") == "false")
                continue;
            const auto time = std::strtod (n.attr ("Time").c_str(), nullptr) - from;
            const auto tick = (std::int64_t) std::llround (time * ppq);
            if (tick < 0 || tick >= g.length)
                continue;
            g.points.push_back ({ tick, (float) std::clamp (std::strtod (n.attr ("Velocity").c_str(), nullptr) / 127.0, 0.0, 1.0) });
        }
    if (g.points.empty())
        return fail ("the groove's template has no notes");
    tidy (g);
    // several notes in one Base slot (a chord in the template): the loudest speaks for the slot
    const auto step = baseTicks (g.base);
    std::vector<GroovePoint> kept;
    for (const auto& p : g.points)
    {
        const auto slot = (p.tick + step / 2) / step;
        if (! kept.empty() && (kept.back().tick + step / 2) / step == slot)
        {
            if (p.velocity > kept.back().velocity)
                kept.back() = p;
            continue;
        }
        kept.push_back (p);
    }
    g.points = std::move (kept);
    out = std::move (g);
    return true;
}
} // namespace lynx::groove
