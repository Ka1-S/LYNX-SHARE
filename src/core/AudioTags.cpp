#include "core/AudioTags.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace lynx::audiotags
{
namespace
{
using Bytes = std::vector<std::uint8_t>;
constexpr std::size_t mostBytes = 4 << 20; // of one text or marker part (a cover picture is larger, and not wanted)

std::uint32_t be32 (const std::uint8_t* p) { return ((std::uint32_t) p[0] << 24) | ((std::uint32_t) p[1] << 16) | ((std::uint32_t) p[2] << 8) | p[3]; }
std::uint32_t le32 (const std::uint8_t* p) { return ((std::uint32_t) p[3] << 24) | ((std::uint32_t) p[2] << 16) | ((std::uint32_t) p[1] << 8) | p[0]; }
int be16 (const std::uint8_t* p) { return (p[0] << 8) | p[1]; }

Bytes part (const soundstream::Input& in, std::uint64_t at, std::uint64_t size)
{
    if (at >= in.size)
        return {};
    Bytes b ((std::size_t) std::min<std::uint64_t> ({ size, in.size - at, mostBytes }));
    b.resize (in.read (at, b.data(), b.size()));
    return b;
}

void addUtf8 (std::string& s, std::uint32_t c)
{
    if (c == 0)
        return;
    if (c < 0x80)
        s += (char) c;
    else if (c < 0x800)
        s += { (char) (0xC0 | (c >> 6)), (char) (0x80 | (c & 63)) };
    else if (c < 0x10000)
        s += { (char) (0xE0 | (c >> 12)), (char) (0x80 | ((c >> 6) & 63)), (char) (0x80 | (c & 63)) };
    else
        s += { (char) (0xF0 | (c >> 18)), (char) (0x80 | ((c >> 12) & 63)), (char) (0x80 | ((c >> 6) & 63)), (char) (0x80 | (c & 63)) };
}

bool validUtf8 (const std::string& s)
{
    for (std::size_t i = 0; i < s.size();)
    {
        const auto c = (unsigned char) s[i];
        const auto more = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (more < 0 || i + (std::size_t) more >= s.size())
            return false;
        for (int k = 1; k <= more; ++k)
            if (((unsigned char) s[i + (std::size_t) k] & 0xC0) != 0x80)
                return false;
        i += (std::size_t) more + 1;
    }
    return true;
}

std::string clean (std::string s)
{
    if (const auto zero = s.find ('\0'); zero != std::string::npos)
        s.resize (zero);
    while (! s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\n'))
        s.pop_back();
    return s;
}

// Bytes of an unnamed encoding: UTF-8 when they are, else Latin-1
std::string text (const std::uint8_t* p, std::size_t n)
{
    auto s = clean (std::string ((const char*) p, n));
    if (validUtf8 (s))
        return s;
    std::string out;
    for (const auto c : s)
        addUtf8 (out, (unsigned char) c);
    return out;
}

// `take` keeps the first value a file gives
void take (std::string& to, std::string value)
{
    if (to.empty())
        to = std::move (value);
}

void named (Tags& t, std::string key, std::string value) // Vorbis comments, APEv2
{
    for (auto& c : key)
        c = c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
    value = clean (std::move (value));
    if (! validUtf8 (value))
        return;
    if (key == "TITLE") take (t.title, value);
    else if (key == "ARTIST") take (t.artist, value);
    else if (key == "ALBUM") take (t.album, value);
    else if (key == "COMMENT" || key == "DESCRIPTION") take (t.comment, value);
    else if (key == "GENRE") take (t.genre, value);
    else if (key == "DATE" || key == "YEAR") take (t.date, value);
    else if (key == "TRACKNUMBER" || key == "TRACK") take (t.track, value);
}

void vorbisComments (Tags& t, const std::uint8_t* p, std::size_t n)
{
    if (n < 8)
        return;
    std::size_t at = 4 + (std::size_t) le32 (p);
    if (at + 4 > n || at < 4)
        return;
    const auto count = le32 (p + at);
    at += 4;
    for (std::uint32_t i = 0; i < count && at + 4 <= n; ++i)
    {
        const auto size = (std::size_t) le32 (p + at);
        at += 4;
        if (size > n - at)
            return;
        const std::string line ((const char*) p + at, size);
        at += size;
        if (const auto eq = line.find ('='); eq != std::string::npos)
            named (t, line.substr (0, eq), line.substr (eq + 1));
    }
}

// --- ID3 ------------------------------------------------------------------------------------------------------------
std::string id3Text (const std::uint8_t* p, std::size_t n)
{
    if (n < 1)
        return {};
    const auto encoding = p[0];
    ++p;
    --n;
    if (encoding == 0)
    {
        std::string out;
        for (std::size_t i = 0; i < n && p[i] != 0; ++i)
            addUtf8 (out, p[i]);
        return clean (out);
    }
    if (encoding == 3)
    {
        auto s = clean (std::string ((const char*) p, n));
        return validUtf8 (s) ? s : std::string();
    }
    bool little = false;
    if (encoding == 1 && n >= 2)
    {
        little = p[0] == 0xFF && p[1] == 0xFE;
        if (little || (p[0] == 0xFE && p[1] == 0xFF))
            p += 2, n -= 2;
    }
    const auto unit = [&] (std::size_t i) { return (std::uint32_t) (little ? p[i] | (p[i + 1] << 8) : (p[i] << 8) | p[i + 1]); };
    std::string out;
    for (std::size_t i = 0; i + 1 < n; i += 2)
    {
        auto c = unit (i);
        if (c == 0)
            break;
        if (c >= 0xD800 && c < 0xDC00 && i + 3 < n)
        {
            const auto low = unit (i + 2);
            if (low >= 0xDC00 && low < 0xE000)
            {
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                i += 2;
            }
        }
        if (c < 0xD800 || c >= 0xE000)
            addUtf8 (out, c);
    }
    return clean (out);
}

const char* const id3Genres[] = { "Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz", "Metal", "New Age", "Oldies", "Other",
                                  "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno", "Industrial", "Alternative", "Ska", "Death Metal", "Pranks", "Soundtrack",
                                  "Euro-Techno", "Ambient", "Trip-Hop", "Vocal", "Jazz+Funk", "Fusion", "Trance", "Classical", "Instrumental", "Acid", "House",
                                  "Game", "Sound Clip", "Gospel", "Noise", "AlternRock", "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop",
                                  "Instrumental Rock", "Ethnic", "Gothic", "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream",
                                  "Southern Rock", "Comedy", "Cult", "Gangsta", "Top 40", "Christian Rap", "Pop/Funk", "Jungle", "Native American", "Cabaret",
                                  "New Wave", "Psychadelic", "Rave", "Showtunes", "Trailer", "Lo-Fi", "Tribal", "Acid Punk", "Acid Jazz", "Polka", "Retro",
                                  "Musical", "Rock & Roll", "Hard Rock" };

std::string genreName (const std::string& s) // "(17)" and "17" -> "Rock"
{
    auto digits = s;
    if (! digits.empty() && digits.front() == '(')
        digits = digits.substr (1, digits.find (')') == std::string::npos ? std::string::npos : digits.find (')') - 1);
    if (digits.empty() || digits.size() > 3 || digits.find_first_not_of ("0123456789") != std::string::npos)
        return s;
    const auto n = (std::size_t) std::stoi (digits);
    return n < std::size (id3Genres) ? id3Genres[n] : s;
}

// An ID3v2 tag at `at`; returns its size in the file (0: none)
std::uint64_t id3v2 (Tags& t, const soundstream::Input& in, std::uint64_t at)
{
    const auto head = part (in, at, 10);
    if (head.size() < 10 || std::memcmp (head.data(), "ID3", 3) != 0 || head[3] < 2 || head[3] > 4)
        return 0;
    const auto version = head[3];
    const auto safe = [] (const std::uint8_t* p) { return ((std::uint32_t) (p[0] & 0x7f) << 21) | ((std::uint32_t) (p[1] & 0x7f) << 14) | ((std::uint32_t) (p[2] & 0x7f) << 7) | (p[3] & 0x7f); };
    const auto size = (std::uint64_t) safe (head.data() + 6);
    const auto whole = 10 + size + (version == 4 && (head[5] & 16) != 0 ? 10 : 0);
    auto p = at + 10;
    const auto end = std::min (in.size, at + 10 + size);
    const auto resync = [] (Bytes& b) { // (a 0 the writer put after every 0xFF)
        std::size_t to = 0;
        for (std::size_t i = 0; i < b.size(); ++i)
        {
            b[to++] = b[i];
            if (b[i] == 0xFF && i + 1 < b.size() && b[i + 1] == 0)
                ++i;
        }
        b.resize (to);
    };
    const auto allUnsynced = (head[5] & 0x80) != 0;
    // (the whole tag in memory only when it must be undone; frames are read one by one, pictures passed over)
    Bytes undone;
    soundstream::Input frames = in;
    std::uint64_t last = end;
    if (allUnsynced && version < 4)
    {
        undone = part (in, p, end - p);
        resync (undone);
        frames = { undone.size(), [&undone] (std::uint64_t from, void* into, std::size_t n) {
                      if (from >= undone.size())
                          return (std::size_t) 0;
                      n = std::min (n, undone.size() - (std::size_t) from);
                      std::memcpy (into, undone.data() + from, n);
                      return n;
                  } };
        p = 0;
        last = undone.size();
    }
    if (version > 2 && (head[5] & 0x40) != 0) // an extended header
    {
        const auto x = part (frames, p, 4);
        if (x.size() == 4)
            p += version == 4 ? std::max<std::uint64_t> (6, safe (x.data())) : (std::uint64_t) be32 (x.data()) + 4;
    }
    const std::uint64_t frameHead = version == 2 ? 6 : 10;
    for (int n = 0; n < 4096 && p + frameHead <= last; ++n)
    {
        const auto h = part (frames, p, frameHead);
        if (h.size() < frameHead || h[0] == 0)
            break;
        const std::string id ((const char*) h.data(), version == 2 ? 3 : 4);
        const auto bytes = version == 2 ? ((std::uint64_t) h[3] << 16) | (h[4] << 8) | h[5] : version == 4 ? (std::uint64_t) safe (h.data() + 4) : (std::uint64_t) be32 (h.data() + 4);
        p += frameHead;
        if (bytes > last - p)
            break;
        static const std::map<std::string, std::string Tags::*> fields {
            { "TIT2", &Tags::title }, { "TT2", &Tags::title }, { "TPE1", &Tags::artist }, { "TP1", &Tags::artist }, { "TALB", &Tags::album }, { "TAL", &Tags::album },
            { "TCON", &Tags::genre }, { "TCO", &Tags::genre }, { "TYER", &Tags::date }, { "TYE", &Tags::date }, { "TDRC", &Tags::date }, { "TRCK", &Tags::track }, { "TRK", &Tags::track }
        };
        const auto field = fields.find (id);
        const auto isComment = id == "COMM" || id == "COM";
        const auto packed = version > 2 && (h[9] & (version == 4 ? 0x0C : 0xC0)) != 0; // (compressed or encrypted)
        if ((field != fields.end() || isComment) && bytes > 0 && ! packed)
        {
            auto b = part (frames, p, bytes);
            if (version == 4 && ((h[9] & 2) != 0 || allUnsynced))
                resync (b);
            if (version == 4 && (h[9] & 1) != 0 && b.size() > 4) // (a length before the data)
                b.erase (b.begin(), b.begin() + 4);
            if (field != fields.end())
            {
                auto value = id3Text (b.data(), b.size());
                take (t.*(field->second), field->second == &Tags::genre ? genreName (value) : value);
            }
            else if (b.size() > 4)
            {
                // encoding, language, a description up to its 0, the comment
                const auto wide = b[0] == 1 || b[0] == 2;
                std::size_t i = 4;
                while (i + (wide ? 1u : 0u) < b.size() && (b[i] != 0 || (wide && b[i + 1] != 0)))
                    i += wide ? 2 : 1;
                const auto described = i > 4 + (wide ? 2u : 0u); // ("iTunNORM" and the like are not the comment)
                i += wide ? 2 : 1;
                if (! described && i < b.size())
                {
                    Bytes c { b[0] };
                    c.insert (c.end(), b.begin() + (std::ptrdiff_t) i, b.end());
                    take (t.comment, id3Text (c.data(), c.size()));
                }
            }
        }
        p += bytes;
    }
    return whole;
}

void id3v1 (Tags& t, const soundstream::Input& in)
{
    if (in.size < 128)
        return;
    const auto b = part (in, in.size - 128, 128);
    if (b.size() < 128 || std::memcmp (b.data(), "TAG", 3) != 0)
        return;
    take (t.title, text (b.data() + 3, 30));
    take (t.artist, text (b.data() + 33, 30));
    take (t.album, text (b.data() + 63, 30));
    take (t.date, text (b.data() + 93, 4));
    take (t.comment, text (b.data() + 97, b[125] == 0 ? 28 : 30));
    if (b[125] == 0 && b[126] != 0)
        take (t.track, std::to_string (b[126]));
    if (b[127] < std::size (id3Genres))
        take (t.genre, id3Genres[b[127]]);
}

void apeV2 (Tags& t, const soundstream::Input& in)
{
    for (const auto back : { (std::uint64_t) 32, (std::uint64_t) 160 }) // (an ID3v1 tag may follow)
    {
        if (in.size < back)
            return;
        const auto f = part (in, in.size - back, 32);
        if (f.size() < 32 || std::memcmp (f.data(), "APETAGEX", 8) != 0)
            continue;
        const auto size = (std::uint64_t) le32 (f.data() + 12);
        const auto end = in.size - back + 32;
        if (size < 32 || size > end)
            return;
        const auto b = part (in, end - size, size - 32);
        std::size_t at = 0;
        for (std::uint32_t i = 0; i < le32 (f.data() + 16) && at + 9 < b.size(); ++i)
        {
            const auto bytes = (std::size_t) le32 (b.data() + at), flags = (std::size_t) le32 (b.data() + at + 4);
            at += 8;
            const auto zero = std::find (b.begin() + (std::ptrdiff_t) at, b.end(), 0);
            if (zero == b.end())
                return;
            const std::string key (b.begin() + (std::ptrdiff_t) at, zero);
            at = (std::size_t) (zero - b.begin()) + 1;
            if (bytes > b.size() - at)
                return;
            if ((flags & 6) == 0) // (text)
                named (t, key, std::string ((const char*) b.data() + at, bytes));
            at += bytes;
        }
        return;
    }
}

// --- WAV ------------------------------------------------------------------------------------------------------------
void readWav (Tags& t, const soundstream::Input& in)
{
    struct Cue
    {
        std::int64_t start = 0, length = 0;
        std::string name;
    };
    std::map<std::uint32_t, Cue> cues;
    std::vector<std::uint32_t> order;
    std::map<std::uint32_t, std::pair<std::int64_t, std::string>> notes; // adtl: length, name
    std::uint64_t at = 12, longData = 0;
    for (int chunks = 0; chunks < 4096 && at + 8 <= in.size; ++chunks)
    {
        const auto h = part (in, at, 8);
        if (h.size() < 8)
            break;
        const std::string id ((const char*) h.data(), 4);
        auto size = (std::uint64_t) le32 (h.data() + 4);
        at += 8;
        if (id == "ds64")
            if (const auto b = part (in, at, 28); b.size() >= 16)
                longData = le32 (b.data() + 8) | ((std::uint64_t) le32 (b.data() + 12) << 32);
        if (id == "data" && size == 0xffffffffu && longData > 0)
            size = longData;
        if (id == "cue ")
        {
            const auto b = part (in, at, size);
            for (std::size_t i = 4; b.size() >= 4 && i + 24 <= b.size() && order.size() < le32 (b.data()); i += 24)
            {
                const auto key = le32 (b.data() + i);
                if (cues.emplace (key, Cue { (std::int64_t) le32 (b.data() + i + 20), 0, {} }).second)
                    order.push_back (key);
                else
                    break;
            }
        }
        else if (id == "smpl")
        {
            const auto b = part (in, at, std::min<std::uint64_t> (size, 60));
            if (b.size() >= 36)
            {
                if (const auto key = le32 (b.data() + 12); key < 128)
                    t.rootKey = (int) key;
                if (le32 (b.data() + 28) > 0 && b.size() >= 60)
                {
                    t.loopStart = le32 (b.data() + 44);
                    t.loopEnd = (std::int64_t) le32 (b.data() + 48) + 1; // (the chunk names the last frame played)
                }
            }
        }
        else if (id == "LIST" && size >= 4)
        {
            const auto b = part (in, at, size);
            const std::string kind ((const char*) b.data(), std::min<std::size_t> (4, b.size()));
            for (std::size_t i = 4; i + 8 <= b.size();)
            {
                const std::string sub ((const char*) b.data() + i, 4);
                const auto n = (std::size_t) le32 (b.data() + i + 4);
                i += 8;
                if (n > b.size() - i)
                    break;
                const auto* p = b.data() + i;
                if (kind == "INFO")
                {
                    if (sub == "INAM") take (t.title, text (p, n));
                    else if (sub == "IART") take (t.artist, text (p, n));
                    else if (sub == "IPRD") take (t.album, text (p, n));
                    else if (sub == "ICMT") take (t.comment, text (p, n));
                    else if (sub == "IGNR") take (t.genre, text (p, n));
                    else if (sub == "ICRD") take (t.date, text (p, n));
                    else if (sub == "ITRK" || sub == "IPRT") take (t.track, text (p, n));
                }
                else if (kind == "adtl" && n >= 4)
                {
                    auto& note = notes[le32 (p)];
                    if (sub == "labl")
                        note.second = text (p + 4, n - 4);
                    else if (sub == "ltxt" && n >= 8)
                        note.first = le32 (p + 4);
                }
                i += n + (n & 1);
            }
        }
        else if (id == "id3 " || id == "ID3 ")
            id3v2 (t, in, at);
        at += size + (size & 1);
    }
    for (const auto key : order)
    {
        const auto& c = cues[key];
        const auto n = notes.find (key);
        const auto length = n != notes.end() ? n->second.first : 0;
        t.marks.push_back ({ c.start, length > 0 ? c.start + length : c.start, n != notes.end() ? n->second.second : std::string() });
    }
}

// --- AIFF -----------------------------------------------------------------------------------------------------------
void readAiff (Tags& t, const soundstream::Input& in)
{
    std::map<int, Mark> marks;
    std::vector<int> order;
    int loopMode = 0, loopFrom = 0, loopTo = 0;
    std::uint64_t at = 12;
    for (int chunks = 0; chunks < 4096 && at + 8 <= in.size; ++chunks)
    {
        const auto h = part (in, at, 8);
        if (h.size() < 8)
            break;
        const std::string id ((const char*) h.data(), 4);
        const auto size = (std::uint64_t) be32 (h.data() + 4);
        at += 8;
        if (id == "NAME" || id == "AUTH" || id == "ANNO")
        {
            const auto b = part (in, at, size);
            take (id == "NAME" ? t.title : id == "AUTH" ? t.artist : t.comment, text (b.data(), b.size()));
        }
        else if (id == "MARK")
        {
            const auto b = part (in, at, size);
            const auto count = b.size() >= 2 ? be16 (b.data()) : 0;
            std::size_t i = 2;
            for (int n = 0; n < count && i + 7 <= b.size(); ++n)
            {
                const auto key = be16 (b.data() + i);
                const auto where = (std::int64_t) be32 (b.data() + i + 2);
                const auto length = (std::size_t) b[i + 6];
                i += 7;
                if (length > b.size() - i)
                    break;
                if (marks.emplace (key, Mark { where, where, text (b.data() + i, length) }).second)
                    order.push_back (key);
                i += length + ((length & 1) == 0 ? 1 : 0); // (the name and its length byte: an even number together)
            }
        }
        else if (id == "INST")
        {
            const auto b = part (in, at, 20);
            if (b.size() >= 14)
            {
                t.rootKey = b[0] < 128 ? b[0] : -1;
                loopMode = be16 (b.data() + 8);
                loopFrom = be16 (b.data() + 10);
                loopTo = be16 (b.data() + 12);
            }
        }
        else if (id == "ID3 ")
            id3v2 (t, in, at);
        at += size + (size & 1);
    }
    const auto from = marks.find (loopFrom), to = marks.find (loopTo);
    const auto loop = loopMode != 0 && from != marks.end() && to != marks.end() && to->second.start > from->second.start;
    if (loop)
    {
        t.loopStart = from->second.start;
        t.loopEnd = to->second.start;
    }
    for (const auto key : order)
        if (! loop || (key != loopFrom && key != loopTo)) // (the loop's own two markers are the loop)
            t.marks.push_back (marks[key]);
}

// --- FLAC, Ogg ------------------------------------------------------------------------------------------------------
void readFlac (Tags& t, const soundstream::Input& in, std::uint64_t at)
{
    at += 4;
    for (int blocks = 0; blocks < 1024; ++blocks)
    {
        const auto h = part (in, at, 4);
        if (h.size() < 4)
            return;
        const auto size = ((std::uint64_t) h[1] << 16) | (h[2] << 8) | h[3];
        const auto type = h[0] & 0x7f;
        if (type == 4)
        {
            const auto b = part (in, at + 4, size);
            vorbisComments (t, b.data(), b.size());
        }
        else if (type == 5) // the CUESHEET: each track's start (offset + its index 01, or its first index)
        {
            const auto b = part (in, at + 4, size);
            std::size_t p = 396;
            const auto tracks = b.size() >= p ? (int) b[395] : 0;
            const auto be64 = [&b] (std::size_t i) { return (std::int64_t) (((std::uint64_t) be32 (b.data() + i) << 32) | be32 (b.data() + i + 4)); };
            for (int n = 0; n < tracks && p + 36 <= b.size(); ++n)
            {
                const auto offset = be64 (p);
                const auto number = (int) b[p + 8], indices = (int) b[p + 35];
                p += 36;
                auto start = (std::int64_t) 0;
                bool found = false;
                for (int i = 0; i < indices && p + 12 <= b.size(); ++i, p += 12)
                    if (i == 0 || (b[p + 8] == 1 && ! found))
                    {
                        start = be64 (p);
                        found = b[p + 8] == 1;
                    }
                if (number != 170 && number != 255) // (the lead-out)
                    t.marks.push_back ({ offset + start, offset + start, "Track " + std::to_string (number) });
            }
        }
        if ((h[0] & 0x80) != 0)
            return;
        at += 4 + size;
    }
}

void readOgg (Tags& t, const soundstream::Input& in, std::uint64_t at)
{
    // the second packet of the first stream, over as many pages as it takes
    Bytes packet;
    int packets = 0;
    std::uint32_t serial = 0;
    for (int pages = 0; pages < 512 && packet.size() < mostBytes; ++pages)
    {
        const auto h = part (in, at, 27);
        if (h.size() < 27 || std::memcmp (h.data(), "OggS", 4) != 0)
            return;
        const auto lacing = part (in, at + 27, h[26]);
        std::uint64_t body = 0;
        for (const auto l : lacing)
            body += l;
        if (pages == 0)
            serial = le32 (h.data() + 14);
        if (serial == le32 (h.data() + 14))
        {
            const auto b = part (in, at + 27 + h[26], body);
            std::size_t p = 0;
            for (const auto l : lacing)
            {
                if (l > b.size() - p)
                    return;
                if (packets == 1)
                    packet.insert (packet.end(), b.begin() + (std::ptrdiff_t) p, b.begin() + (std::ptrdiff_t) (p + l));
                p += l;
                if (l < 255 && ++packets == 2)
                {
                    const auto head = packet.size() > 8 && std::memcmp (packet.data(), "OpusTags", 8) == 0 ? 8u : 7u;
                    if (packet.size() > head)
                        vorbisComments (t, packet.data() + head, packet.size() - head);
                    return;
                }
            }
        }
        at += 27 + (std::uint64_t) h[26] + body;
    }
}

// --- writing --------------------------------------------------------------------------------------------------------
void put (Bytes& b, const char* id) { b.insert (b.end(), id, id + 4); }
void put (Bytes& b, const std::string& s) { b.insert (b.end(), s.begin(), s.end()); }
void putLe32 (Bytes& b, std::uint32_t v) { for (int k = 0; k < 4; ++k) b.push_back ((std::uint8_t) (v >> (8 * k))); }
void putBe32 (Bytes& b, std::uint32_t v) { for (int k = 3; k >= 0; --k) b.push_back ((std::uint8_t) (v >> (8 * k))); }
void putBe16 (Bytes& b, int v) { b.push_back ((std::uint8_t) (v >> 8)); b.push_back ((std::uint8_t) v); }
void chunk (Bytes& b, const char* id, const Bytes& body, bool bigEndian)
{
    put (b, id);
    bigEndian ? putBe32 (b, (std::uint32_t) body.size()) : putLe32 (b, (std::uint32_t) body.size());
    b.insert (b.end(), body.begin(), body.end());
    if (body.size() & 1)
        b.push_back (0);
}
} // namespace

Tags read (const soundstream::Input& in)
{
    Tags t;
    const auto head = part (in, 0, 12);
    if (head.size() < 12)
        return t;
    const auto is = [] (const Bytes& b, std::size_t at, const char* tag) { return b.size() >= at + 4 && std::memcmp (b.data() + at, tag, 4) == 0; };
    if ((is (head, 0, "RIFF") || is (head, 0, "RF64") || is (head, 0, "BW64")) && is (head, 8, "WAVE"))
        readWav (t, in);
    else if (is (head, 0, "FORM") && (is (head, 8, "AIFF") || is (head, 8, "AIFC")))
        readAiff (t, in);
    else if (is (head, 0, "OggS"))
        readOgg (t, in, 0);
    else if (is (head, 0, "wvpk"))
    {
        apeV2 (t, in);
        id3v1 (t, in);
    }
    else
    {
        std::uint64_t at = 0;
        for (int n = 0; n < 8; ++n)
        {
            const auto size = id3v2 (t, in, at);
            if (size == 0)
                break;
            at += size;
        }
        if (is (part (in, at, 4), 0, "fLaC"))
            readFlac (t, in, at);
        else
        {
            apeV2 (t, in);
            id3v1 (t, in);
        }
    }
    return t;
}

void moveTo (Tags& t, std::int64_t first, int from, int to, std::int64_t frames)
{
    // `first` and `frames` count in the new rate, as the converter does
    const auto moved = [&] (std::int64_t f) { return (std::int64_t) std::llround ((double) f * to / from) - first; };
    std::vector<Mark> kept;
    for (auto m : t.marks)
    {
        const auto region = m.end > m.start;
        m.start = moved (m.start);
        m.end = region ? moved (m.end) : m.start;
        if (region ? m.end <= 0 || m.start >= frames : m.start < 0 || m.start > frames)
            continue;
        m.start = std::clamp<std::int64_t> (m.start, 0, frames);
        m.end = std::clamp<std::int64_t> (m.end, m.start, frames);
        kept.push_back (std::move (m));
    }
    t.marks = std::move (kept);
    if (t.loops())
    {
        t.loopStart = moved (t.loopStart);
        t.loopEnd = moved (t.loopEnd);
        if (t.loopStart < 0 || t.loopEnd > frames || t.loopEnd <= t.loopStart)
            t.loopStart = t.loopEnd = 0;
    }
}

std::vector<std::uint8_t> wavChunks (const Tags& t, int sampleRate)
{
    Bytes out;
    if (! t.marks.empty())
    {
        Bytes cue, adtl;
        putLe32 (cue, (std::uint32_t) t.marks.size());
        put (adtl, "adtl");
        std::uint32_t key = 0;
        for (const auto& m : t.marks)
        {
            ++key;
            putLe32 (cue, key);
            putLe32 (cue, (std::uint32_t) m.start);
            put (cue, "data");
            putLe32 (cue, 0);
            putLe32 (cue, 0);
            putLe32 (cue, (std::uint32_t) m.start);
            if (! m.name.empty())
            {
                Bytes b;
                putLe32 (b, key);
                put (b, m.name);
                b.push_back (0);
                chunk (adtl, "labl", b, false);
            }
            if (m.end > m.start)
            {
                Bytes b;
                putLe32 (b, key);
                putLe32 (b, (std::uint32_t) (m.end - m.start));
                put (b, "rgn ");
                putLe32 (b, 0);
                putLe32 (b, 0);
                chunk (adtl, "ltxt", b, false);
            }
        }
        chunk (out, "cue ", cue, false);
        if (adtl.size() > 4)
            chunk (out, "LIST", adtl, false);
    }
    if (t.loops() || t.rootKey >= 0)
    {
        Bytes b;
        for (const auto v : { 0u, 0u, sampleRate > 0 ? (std::uint32_t) (1.0e9 / sampleRate) : 0u, (std::uint32_t) (t.rootKey >= 0 ? t.rootKey : 60), 0u, 0u, 0u, t.loops() ? 1u : 0u, 0u })
            putLe32 (b, v);
        if (t.loops())
            for (const auto v : { 0u, 0u, (std::uint32_t) t.loopStart, (std::uint32_t) (t.loopEnd - 1), 0u, 0u })
                putLe32 (b, v);
        chunk (out, "smpl", b, false);
    }
    if (t.anyText())
    {
        Bytes info;
        put (info, "INFO");
        for (const auto& [id, value] : { std::pair<const char*, const std::string&> { "INAM", t.title }, { "IART", t.artist }, { "IPRD", t.album }, { "ICMT", t.comment }, { "IGNR", t.genre },
                                         { "ICRD", t.date }, { "ITRK", t.track } })
            if (! value.empty())
            {
                Bytes b;
                put (b, value);
                b.push_back (0);
                chunk (info, id, b, false);
            }
        chunk (out, "LIST", info, false);
    }
    return out;
}

std::vector<std::uint8_t> aiffChunks (const Tags& t)
{
    Bytes out;
    // a marker is a place only: a region's end is a second one; the loop is two more
    std::vector<std::pair<std::int64_t, std::string>> places;
    for (const auto& m : t.marks)
    {
        places.emplace_back (m.start, m.name);
        if (m.end > m.start)
            places.emplace_back (m.end, m.name + " (end)");
    }
    auto loopFrom = 0;
    if (t.loops())
    {
        loopFrom = (int) places.size() + 1;
        places.emplace_back (t.loopStart, "Loop start");
        places.emplace_back (t.loopEnd, "Loop end");
    }
    if (places.size() > 0xffff)
        places.resize (0xffff);
    if (! places.empty())
    {
        Bytes b;
        putBe16 (b, (int) places.size());
        int key = 0;
        for (const auto& [where, name] : places)
        {
            putBe16 (b, ++key);
            putBe32 (b, (std::uint32_t) where);
            auto n = std::min<std::size_t> (name.size(), 254);
            while (n > 0 && n < name.size() && ((unsigned char) name[n] & 0xC0) == 0x80)
                --n;
            b.push_back ((std::uint8_t) n);
            put (b, name.substr (0, n));
            if ((n & 1) == 0)
                b.push_back (0);
        }
        chunk (out, "MARK", b, true);
    }
    if (t.loops() || t.rootKey >= 0)
    {
        Bytes b { (std::uint8_t) (t.rootKey >= 0 ? t.rootKey : 60), 0, 0, 127, 1, 127, 0, 0 };
        putBe16 (b, t.loops() ? 1 : 0);
        putBe16 (b, t.loops() ? loopFrom : 0);
        putBe16 (b, t.loops() ? loopFrom + 1 : 0);
        for (int i = 0; i < 6; ++i)
            b.push_back (0);
        chunk (out, "INST", b, true);
    }
    for (const auto& [id, value] : { std::pair<const char*, const std::string&> { "NAME", t.title }, { "AUTH", t.artist }, { "ANNO", t.comment } })
        if (! value.empty())
        {
            Bytes b;
            put (b, value);
            chunk (out, id, b, true);
        }
    // (AIFF has no fields for the rest: an ID3 chunk, as other programs write it)
    if (! (t.album.empty() && t.genre.empty() && t.date.empty() && t.track.empty()))
        chunk (out, "ID3 ", id3 (t), true);
    return out;
}

std::vector<std::uint8_t> id3 (const Tags& t)
{
    if (! t.anyText())
        return {};
    // UTF-16 with its byte order, what every reader of ID3v2.3 takes
    const auto wide = [] (Bytes& b, const std::string& s) {
        b.push_back (0xFF);
        b.push_back (0xFE);
        for (std::size_t i = 0; i < s.size();)
        {
            const auto c = (unsigned char) s[i];
            const auto more = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
            if (more < 0 || i + (std::size_t) more >= s.size())
            {
                ++i;
                continue;
            }
            auto v = (std::uint32_t) (more == 0 ? c : c & (0x3F >> more));
            for (int k = 1; k <= more; ++k)
                v = (v << 6) | ((unsigned char) s[i + (std::size_t) k] & 63);
            i += (std::size_t) more + 1;
            const auto unit = [&b] (std::uint32_t u) {
                b.push_back ((std::uint8_t) u);
                b.push_back ((std::uint8_t) (u >> 8));
            };
            if (v >= 0x10000)
            {
                unit (0xD800 + ((v - 0x10000) >> 10));
                unit (0xDC00 + ((v - 0x10000) & 0x3FF));
            }
            else
                unit (v);
        }
    };
    Bytes frames;
    const auto frame = [&frames] (const char* id, const Bytes& body) {
        put (frames, id);
        putBe32 (frames, (std::uint32_t) body.size());
        frames.push_back (0);
        frames.push_back (0);
        frames.insert (frames.end(), body.begin(), body.end());
    };
    const auto year = t.date.substr (0, 4);
    for (const auto& [id, value] : { std::pair<const char*, const std::string&> { "TIT2", t.title }, { "TPE1", t.artist }, { "TALB", t.album }, { "TCON", t.genre }, { "TYER", year }, { "TRCK", t.track } })
        if (! value.empty())
        {
            Bytes b { 1 };
            wide (b, value);
            frame (id, b);
        }
    if (! t.comment.empty())
    {
        Bytes b { 1, 'e', 'n', 'g', 0xFF, 0xFE, 0, 0 };
        wide (b, t.comment);
        frame ("COMM", b);
    }
    Bytes out { 'I', 'D', '3', 3, 0, 0 };
    for (int k = 3; k >= 0; --k)
        out.push_back ((std::uint8_t) ((frames.size() >> (7 * k)) & 0x7f));
    out.insert (out.end(), frames.begin(), frames.end());
    return out;
}

std::vector<std::uint8_t> vorbisComment (const Tags& t, const std::string& vendor)
{
    Bytes out;
    putLe32 (out, (std::uint32_t) vendor.size());
    put (out, vendor);
    std::vector<std::string> lines;
    for (const auto& [key, value] : { std::pair<const char*, const std::string&> { "TITLE", t.title }, { "ARTIST", t.artist }, { "ALBUM", t.album }, { "COMMENT", t.comment }, { "GENRE", t.genre },
                                      { "DATE", t.date }, { "TRACKNUMBER", t.track } })
        if (! value.empty())
            lines.push_back (std::string (key) + "=" + value);
    putLe32 (out, (std::uint32_t) lines.size());
    for (const auto& l : lines)
    {
        putLe32 (out, (std::uint32_t) l.size());
        put (out, l);
    }
    return out;
}
} // namespace lynx::audiotags
