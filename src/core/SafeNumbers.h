#pragma once

// Numbers read from text without exceptions (round 190xd, audit W6-L-4 / L-fuzz).
//
// A keys.json with "F99999999999" stopped every start: std::stoi threw std::out_of_range in keys::parseChord and nothing
// caught it (the safe start then set the whole settings folder aside). 27 std::sto* calls had no try around them. These
// read a number the way std::stoi / std::stoll / std::stoul / std::stoull do (leading white space, a sign, digits in
// `base`, "0x" allowed for base 16, the reading stops at the first other character; `pos` gets the number of characters
// read) and never throw:
//   - read*: std::nullopt when the text has no number or the number does not fit the type (where std:: would throw);
//   - to*: the same with a fallback value instead of std::nullopt.
// The unsigned readers refuse a minus sign (std::stoul would wrap "-1" round to the largest value).

#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>

namespace lynx::safenum
{
namespace detail
{
// the first character that is not white space, as std::isspace in the "C" locale
inline std::size_t skipSpace (const std::string& s) noexcept
{
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r' || s[i] == '\f' || s[i] == '\v'))
        ++i;
    return i;
}
} // namespace detail

inline std::optional<long long> readLongLong (const std::string& s, std::size_t* pos = nullptr, int base = 10) noexcept
{
    if (pos != nullptr)
        *pos = 0;
    const char* begin = s.c_str();
    char* end = nullptr;
    const auto savedErrno = errno;
    errno = 0;
    const auto value = std::strtoll (begin, &end, base);
    const auto range = errno == ERANGE;
    errno = savedErrno;
    if (end == begin || range)
        return std::nullopt;
    if (pos != nullptr)
        *pos = (std::size_t) (end - begin);
    return value;
}

inline std::optional<unsigned long long> readULongLong (const std::string& s, std::size_t* pos = nullptr, int base = 10) noexcept
{
    if (pos != nullptr)
        *pos = 0;
    if (const auto first = detail::skipSpace (s); first < s.size() && s[first] == '-')
        return std::nullopt;
    const char* begin = s.c_str();
    char* end = nullptr;
    const auto savedErrno = errno;
    errno = 0;
    const auto value = std::strtoull (begin, &end, base);
    const auto range = errno == ERANGE;
    errno = savedErrno;
    if (end == begin || range)
        return std::nullopt;
    if (pos != nullptr)
        *pos = (std::size_t) (end - begin);
    return value;
}

inline std::optional<int> readInt (const std::string& s, std::size_t* pos = nullptr, int base = 10) noexcept
{
    std::size_t read = 0;
    const auto v = readLongLong (s, &read, base);
    if (pos != nullptr)
        *pos = 0;
    if (! v.has_value() || *v < std::numeric_limits<int>::min() || *v > std::numeric_limits<int>::max())
        return std::nullopt;
    if (pos != nullptr)
        *pos = read;
    return (int) *v;
}

inline std::optional<unsigned long> readULong (const std::string& s, std::size_t* pos = nullptr, int base = 10) noexcept
{
    std::size_t read = 0;
    const auto v = readULongLong (s, &read, base);
    if (pos != nullptr)
        *pos = 0;
    if (! v.has_value() || *v > std::numeric_limits<unsigned long>::max()) // (32 bits on Windows)
        return std::nullopt;
    if (pos != nullptr)
        *pos = read;
    return (unsigned long) *v;
}

inline int toInt (const std::string& s, int fallback = 0, int base = 10) noexcept { return readInt (s, nullptr, base).value_or (fallback); }
inline long long toLongLong (const std::string& s, long long fallback = 0, int base = 10) noexcept { return readLongLong (s, nullptr, base).value_or (fallback); }
inline unsigned long toULong (const std::string& s, unsigned long fallback = 0, int base = 10) noexcept { return readULong (s, nullptr, base).value_or (fallback); }
inline unsigned long long toULongLong (const std::string& s, unsigned long long fallback = 0, int base = 10) noexcept
{
    return readULongLong (s, nullptr, base).value_or (fallback);
}
} // namespace lynx::safenum
