#pragma once

// Round 190vi (issue #400): file paths in LYNX's own (non-JUCE) code are UTF-8 std::strings. On Windows the narrow
// file APIs read a char path in the ANSI code page, not UTF-8: std::ifstream / std::ofstream / std::fstream of a
// std::string, std::fopen, and std::filesystem::path built from a std::string (libc++ and MSVC both convert it with
// CP_ACP) — so a folder or file name with ä ö ü ß é, CJK or an emoji names another file, or none ("Export failed /
// … could not be written" for "Frau unterm Türschlitz durchschieben.wav"). Every path that leaves a std::string for the
// file system goes through this header instead: on Windows it becomes UTF-16 (std::filesystem::path holds wchar_t
// there, and the streams' path constructors open it with _wfopen); elsewhere the bytes stay as they are.
// juce::File and its streams use the wide APIs already; tests/UnicodePath190viTests.inc keeps src/ on this header.
//
//   std::ifstream in (upath::fromUtf8 (path), std::ios::binary);
//   std::FILE* f = upath::openFile (path, "rb");
//   const auto name = upath::toUtf8 (p.filename());           // never p.string() (ANSI on Windows, may throw)

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>

namespace lynx::upath
{
#if defined(_WIN32)
// UTF-8 -> UTF-16. Lenient: a byte that is not valid UTF-8 becomes U+FFFD (the open then fails cleanly; no exception)
inline std::wstring wide (std::string_view s)
{
    std::wstring out;
    out.reserve (s.size());
    for (std::size_t i = 0; i < s.size();)
    {
        const auto c = (unsigned char) s[i];
        const int extra = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        std::uint32_t cp = extra == 0 ? c : extra == 1 ? (c & 0x1Fu) : extra == 2 ? (c & 0x0Fu) : (c & 0x07u);
        bool valid = extra >= 0 && i + (std::size_t) extra < s.size();
        for (int k = 1; valid && k <= extra; ++k)
        {
            const auto b = (unsigned char) s[i + (std::size_t) k];
            valid = (b & 0xC0) == 0x80;
            cp = (cp << 6) | (b & 0x3Fu);
        }
        if (! valid || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        {
            out.push_back ((wchar_t) 0xFFFD);
            ++i;
            continue;
        }
        i += (std::size_t) extra + 1;
        if (cp >= 0x10000)
        {
            cp -= 0x10000;
            out.push_back ((wchar_t) (0xD800 + (cp >> 10)));
            out.push_back ((wchar_t) (0xDC00 + (cp & 0x3FF)));
        }
        else
            out.push_back ((wchar_t) cp);
    }
    return out;
}

// UTF-16 -> UTF-8 (a lone surrogate becomes U+FFFD)
inline std::string utf8 (std::wstring_view w)
{
    std::string out;
    out.reserve (w.size());
    for (std::size_t i = 0; i < w.size(); ++i)
    {
        std::uint32_t cp = (std::uint16_t) w[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < w.size() && (std::uint16_t) w[i + 1] >= 0xDC00 && (std::uint16_t) w[i + 1] <= 0xDFFF)
            cp = 0x10000 + ((cp - 0xD800) << 10) + ((std::uint16_t) w[++i] - 0xDC00);
        else if (cp >= 0xD800 && cp <= 0xDFFF)
            cp = 0xFFFD;
        if (cp < 0x80)
            out.push_back ((char) cp);
        else if (cp < 0x800)
        {
            out.push_back ((char) (0xC0 | (cp >> 6)));
            out.push_back ((char) (0x80 | (cp & 0x3F)));
        }
        else if (cp < 0x10000)
        {
            out.push_back ((char) (0xE0 | (cp >> 12)));
            out.push_back ((char) (0x80 | ((cp >> 6) & 0x3F)));
            out.push_back ((char) (0x80 | (cp & 0x3F)));
        }
        else
        {
            out.push_back ((char) (0xF0 | (cp >> 18)));
            out.push_back ((char) (0x80 | ((cp >> 12) & 0x3F)));
            out.push_back ((char) (0x80 | ((cp >> 6) & 0x3F)));
            out.push_back ((char) (0x80 | (cp & 0x3F)));
        }
    }
    return out;
}
#endif

// a UTF-8 path as a std::filesystem::path (for the streams, std::filesystem's functions and operator/)
inline std::filesystem::path fromUtf8 (std::string_view utf8Path)
{
#if defined(_WIN32)
    return std::filesystem::path (wide (utf8Path));
#else
    return std::filesystem::path (std::string (utf8Path));
#endif
}

// a std::filesystem::path (or a part of one: filename(), stem(), extension()) as UTF-8
inline std::string toUtf8 (const std::filesystem::path& p)
{
#if defined(_WIN32)
    return utf8 (p.native());
#else
    return p.native();
#endif
}

// std::fopen of a UTF-8 path (_wfopen on Windows); nullptr when it cannot be opened
inline std::FILE* openFile (std::string_view utf8Path, const char* mode)
{
#if defined(_WIN32)
    std::wstring m;
    for (const char* c = mode; *c != 0; ++c)
        m.push_back ((wchar_t) *c);
    return _wfopen (wide (utf8Path).c_str(), m.c_str());
#else
    return std::fopen (std::string (utf8Path).c_str(), mode);
#endif
}
} // namespace lynx::upath
