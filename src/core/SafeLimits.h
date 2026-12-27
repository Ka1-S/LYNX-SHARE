#pragma once

// Round 190wx (0.1.35 robustness): the shared limits every file reader uses, so that a damaged or hostile file can
// never crash LYNX (stack overflow, heap overflow), hang it, fill the disk or eat the RAM. No JUCE, header only.
//
// - One nesting limit for every recursive reader (JSON, XML and the tree walks over them): `maxNesting`, checked by
//   the XML parser itself (core/XmlLite.cpp), by the JSON pre-scan (`jsonNestingDepth`, used by engine/SafeJson.h) and
//   by `RecursionGuard` in any reader that recurses on its own (readers that follow references add a visited set).
// - Checked arithmetic for sizes taken from a file (`mulOk` / `addOk`), and `clampToFile` for lengths a header claims.
// - `DamagedFile`: the exception a reader throws (or the reason it returns, prefixed by `damagedMark`) when a file is
//   refused as damaged. The app turns it into one translated "damaged file" message (ui/CouldNotOpen.h).

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

#if defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
#elif defined(__ARM_NEON) && defined(__aarch64__)
 #include <arm_neon.h>
#endif

namespace lynx::saferead
{
// Deeper than any real project (Live sets with 8 levels of nested racks reach about 90 XML levels; LYNX's own JSON
// about 12). 256 recursive frames stay far below the smallest thread stack LYNX reads files on (1 MB on Windows).
inline constexpr int maxNesting = 256;

// The reason text of a file refused as damaged starts with this mark (English; translated at the message box).
inline constexpr std::string_view damagedMark = "damaged file: ";

inline std::string damaged (std::string_view detail) { return std::string (damagedMark) + std::string (detail); }
// (anywhere in the text: readers put their own context in front, "project.xml is not valid XML: damaged file: ...")
inline bool isDamaged (std::string_view reason) { return reason.find (damagedMark) != std::string_view::npos; }

struct DamagedFile : std::runtime_error
{
    explicit DamagedFile (const std::string& detail) : std::runtime_error (damaged (detail)) {}
};

// (jsonNestingDepth) Which of the 16 characters at `text` the scan has to look at: brackets, braces, quotes, backslashes.
// `jsonMarkBits` bits for each character, the first one lowest.
#if defined(__SSE2__) || defined(_M_X64)
inline constexpr int jsonMarkBits = 1;
inline std::uint64_t jsonMarks (const char* text) noexcept
{
    const auto c = _mm_loadu_si128 (reinterpret_cast<const __m128i*> (text));
    const auto is = [] (__m128i v, char x) { return _mm_cmpeq_epi8 (v, _mm_set1_epi8 (x)); };
    const auto folded = _mm_or_si128 (c, _mm_set1_epi8 (0x20)); // '[' and '{', ']' and '}' differ in this bit
    const auto brackets = _mm_or_si128 (is (folded, '{'), is (folded, '}'));
    const auto quotes = _mm_or_si128 (_mm_or_si128 (is (c, '"'), is (c, '\'')), is (c, '\\'));
    return (std::uint64_t) (unsigned) _mm_movemask_epi8 (_mm_or_si128 (brackets, quotes));
}
#elif defined(__ARM_NEON) && defined(__aarch64__)
inline constexpr int jsonMarkBits = 4;
inline std::uint64_t jsonMarks (const char* text) noexcept
{
    const auto c = vld1q_u8 (reinterpret_cast<const std::uint8_t*> (text));
    const auto is = [] (uint8x16_t v, char x) { return vceqq_u8 (v, vdupq_n_u8 ((std::uint8_t) x)); };
    const auto folded = vorrq_u8 (c, vdupq_n_u8 (0x20));
    const auto brackets = vorrq_u8 (is (folded, '{'), is (folded, '}'));
    const auto quotes = vorrq_u8 (vorrq_u8 (is (c, '"'), is (c, '\'')), is (c, '\\'));
    const auto nibbles = vshrn_n_u16 (vreinterpretq_u16_u8 (vorrq_u8 (brackets, quotes)), 4);
    return vget_lane_u64 (vreinterpret_u64_u8 (nibbles), 0) & 0x1111111111111111ull;
}
#else
inline constexpr int jsonMarkBits = 1;
inline std::uint64_t jsonMarks (const char* text) noexcept
{
    std::uint64_t marks = 0;
    for (int k = 0; k < 16; ++k)
        if (const char c = text[k]; c == '"' || c == '\'' || c == '\\' || (c | 0x20) == '{' || (c | 0x20) == '}')
            marks |= 1ull << k;
    return marks;
}
#endif

// The deepest '[' / '{' nesting of a JSON text, outside strings. Stops counting at `stopAt` (returns it): a linear scan
// with no allocation, run before the (recursive) parser sees the text. Strings in single quotes count too: JUCE's parser
// takes them (round 190yb: brackets inside a '…' string hid the real nesting from this scan).
// (round 192d) It runs over every project that is opened, and most of a project is blanks and digits: only the marked
// characters are visited.
inline int jsonNestingDepth (const char* text, std::size_t size, int stopAt = maxNesting + 1) noexcept
{
    int depth = 0, deepest = 0;
    char quote = 0;           // the open string's quote, 0 outside strings
    std::size_t escaped = size; // the character after a string's last backslash
    const auto visit = [&] (std::size_t i) { // true: `stopAt` is reached
        const char c = text[i];
        if (quote != 0)
        {
            if (i == escaped)
                return false;
            if (c == '\\')
                escaped = i + 1;
            else if (c == quote)
                quote = 0;
        }
        else if (c == '"' || c == '\'')
            quote = c;
        else if (c == '[' || c == '{')
            return ++depth > deepest && (deepest = depth) >= stopAt;
        else if ((c == ']' || c == '}') && depth > 0)
            --depth;
        return false;
    };
    std::size_t i = 0;
    for (; size - i >= 16; i += 16)
        for (auto marks = jsonMarks (text + i); marks != 0; marks &= marks - 1)
            if (visit (i + (std::size_t) (std::countr_zero (marks) / jsonMarkBits)))
                return stopAt;
    for (; i < size; ++i)
        if (visit (i))
            return stopAt;
    return deepest;
}

// One recursion counter per thread, shared by every recursive reader: a reader opens a guard per level and stops
// (skips the subtree or refuses the file) when `tooDeep()`. Shared, so readers that call each other (an XML walk that
// parses a JSON state that holds an XML preset...) add up to one limit.
class RecursionGuard
{
public:
    explicit RecursionGuard (int limit = maxNesting) noexcept : over (++depth() > limit) {}
    ~RecursionGuard() { --depth(); }
    RecursionGuard (const RecursionGuard&) = delete;
    RecursionGuard& operator= (const RecursionGuard&) = delete;
    bool tooDeep() const noexcept { return over; }
    static int current() noexcept { return depth(); }

private:
    static int& depth() noexcept
    {
        thread_local int d = 0;
        return d;
    }
    bool over;
};

// a × b and a + b without wrapping (false when the result does not fit)
template <typename T>
inline bool mulOk (T a, T b, T& out) noexcept { return ! __builtin_mul_overflow (a, b, &out); }
template <typename T>
inline bool addOk (T a, T b, T& out) noexcept { return ! __builtin_add_overflow (a, b, &out); }

// A count a header claims, limited to what `bytesLeft` bytes of `bytesPerItem` each can hold (and to `hardCap`).
inline std::uint64_t clampToFile (std::uint64_t claimed, std::uint64_t bytesLeft, std::uint64_t bytesPerItem,
                                  std::uint64_t hardCap = std::numeric_limits<std::uint64_t>::max()) noexcept
{
    const auto fits = bytesPerItem == 0 ? claimed : bytesLeft / bytesPerItem;
    auto n = claimed < fits ? claimed : fits;
    return n < hardCap ? n : hardCap;
}

// In-memory sample limits, independent of the file's own rate (a 200 MHz header must not scale a cap): 10 minutes at
// 192 kHz per channel in RAM, rates LYNX accepts from a file.
inline constexpr std::uint64_t maxInMemoryFrames = 600ull * 192000ull;
inline constexpr double minFileRate = 1000.0, maxFileRate = 768000.0;
// Playlist clips one import may create (FL projects hold well under 100,000)
inline constexpr std::size_t maxImportedClips = 1000000;
// Notes one imported pattern may hold (a looped clip's passes copy its notes; round 190yb: a damaged loop made billions)
inline constexpr std::size_t maxPatternNotes = 2000000;
// Folder levels an imported track may sit at (round 191d, B18: a damaged set's chain of groups nested every row one
// level deeper; real sets use a handful)
inline constexpr int maxTrackNest = 32;
// The most frames any sample may claim (streamed from disk): 4 hours at 192 kHz.
inline constexpr std::uint64_t maxStreamFrames = 4ull * 3600ull * 192000ull;
} // namespace lynx::saferead
