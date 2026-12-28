#pragma once

// Issue #215 (round 190ng): wildcards in the export file name (LYNX's own; FL names the file after the project). The
// names follow REAPER's render wildcards, which the issue points to: "$project_$year-$month-$day" -> "MySong_2026-11-19".
// The Export window keeps the template with its other choices (and in its presets), shows the name it gives, and offers
// the wildcards in a list to click. Every resolved name is made safe for Windows, macOS and Linux file systems.
//
// Stems: "$track" (or "$insert") left in the name the file dialog gets is filled per stem file (stemFileName): one file
// per stem named by the template. In a one-file export "$track" is "Master".
// No JUCE: tests/Issues190ngTests.inc.

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#ifndef TR_NOOP
 #define TR_NOOP(text) text // marks a literal for translation (tools/i18n_keys.py scans core too)
#endif

namespace lynx::exportnaming
{
inline constexpr const char* defaultTemplate = "$project";

struct Wildcard
{
    std::string_view token;   // "$project"
    std::string_view meaning; // the list's text (English key, translated by the window)
    std::string_view example; // what it gives for the window's example
};

// The list the window offers, in its order (the dialog groups them as listed).
inline constexpr Wildcard wildcards[] = {
    { "$project", TR_NOOP ("Project name"), "MySong" },
    { "$date", TR_NOOP ("Date (year-month-day)"), "2026-11-19" },
    { "$year", TR_NOOP ("Year"), "2026" },
    { "$year2", TR_NOOP ("Year, two digits"), "26" },
    { "$month", TR_NOOP ("Month (01-12)"), "11" },
    { "$monthname", TR_NOOP ("Month name"), "November" },
    { "$day", TR_NOOP ("Day of the month"), "19" },
    { "$time", TR_NOOP ("Time (hours-minutes)"), "21-35" },
    { "$hour", TR_NOOP ("Hour (00-23)"), "21" },
    { "$minute", TR_NOOP ("Minute"), "35" },
    { "$second", TR_NOOP ("Second"), "07" },
    // Issue #483 (round 190xm): the numbers alone, each with a twin that adds the unit
    { "$bpm", TR_NOOP ("Tempo (BPM)"), "128" },
    { "$bpmunit", TR_NOOP ("Tempo with its unit"), "128BPM" },
    { "$key", TR_NOOP ("Project key"), "A minor" },
    { "$samplerateunit", TR_NOOP ("Sample rate with its unit (Hz)"), "48000Hz" }, // (#483: the twins sit next to their numbers,
    { "$samplerate", TR_NOOP ("Sample rate (Hz)"), "48000" },                         //  and #392's kHz right after the Hz one)
    { "$sampleratekhz", TR_NOOP ("Sample rate (kHz)"), "48" }, // (issue #392: 44.1, 48, 88.2, 96)
    { "$sampleratekhzunit", TR_NOOP ("Sample rate with its unit (kHz)"), "48kHz" },
    { "$bitdepth", TR_NOOP ("Bit depth or bitrate"), "24" },
    { "$bitdepthunit", TR_NOOP ("Bit depth or bitrate with its unit"), "24bit" },
    { "$format", TR_NOOP ("Format"), "WAV" },
    { "$track", TR_NOOP ("Stem name (mixer track or channel; Master for one file)"), "Master" },
    { "$insert", TR_NOOP ("Mixer track of the stem (same as $track)"), "Master" },
    { "$section", TR_NOOP ("Section name (with one file per section; Song for one file)"), "Song" }, // (discussion #404)
    { "$pattern", TR_NOOP ("Current pattern"), "Pattern 1" },
    { "$take", TR_NOOP ("Take: the first number not used yet in the folder"), "3" },
};

// What the wildcards stand for in one export.
struct Context
{
    std::string project = "Untitled";
    int year = 2000, month = 1, day = 1, hour = 0, minute = 0, second = 0;
    double bpm = 120.0;
    std::string key;            // "A minor" (empty: no key set)
    int sampleRate = 44100;
    std::string bitDepth;       // "24bit", "320kbps"... (with its unit; $bitdepth gives the number alone, issue #483)
    std::string format = "WAV";
    std::string track = "Master";
    std::string section = "Song";
    std::string pattern;
    // $take: true when a file of that resolved name (without extension) already exists; null = take 1
    std::function<bool (const std::string&)> exists;
};

inline std::string twoDigits (int v)
{
    const auto s = std::to_string (v < 0 ? 0 : v);
    return s.size() < 2 ? "0" + s : s;
}

inline std::string bpmText (double bpm)
{
    const auto hundredths = (long long) (bpm * 100.0 + 0.5);
    auto s = std::to_string (hundredths / 100);
    if (const auto frac = hundredths % 100; frac != 0)
    {
        s += "." + twoDigits ((int) frac);
        if (s.back() == '0')
            s.pop_back();
    }
    return s;
}

inline std::string monthName (int month)
{
    static const char* names[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    return month >= 1 && month <= 12 ? names[month - 1] : std::string();
}

// The value of `token` (without "$"), or false when it is not a wildcard. `take` is the take number to use.
// Issue #392: the sample rate in kHz as people write it: 44.1, 48, 88.2, 96, 176.4, 22.05; no trailing zeros, a decimal point
// only when the rate is not a whole number of kHz.
inline std::string khzText (int hz)
{
    auto s = std::to_string (hz / 1000);
    if (auto frac = hz % 1000; frac > 0)
    {
        auto digits = std::to_string (1000 + frac).substr (1); // (three digits: 100 -> "100", 50 -> "050")
        while (! digits.empty() && digits.back() == '0')
            digits.pop_back();
        s += "." + digits;
    }
    return s;
}

// Issue #483: the leading number of "24bit" / "320kbps" ("24", "320"); the text itself when it has no number
inline std::string numberPart (const std::string& withUnit)
{
    std::size_t n = 0;
    while (n < withUnit.size() && ((withUnit[n] >= '0' && withUnit[n] <= '9') || withUnit[n] == '.'))
        ++n;
    return n > 0 ? withUnit.substr (0, n) : withUnit;
}

inline bool valueOf (std::string_view token, const Context& c, int take, std::string& out)
{
    if (token == "project") out = c.project;
    else if (token == "date") out = std::to_string (c.year) + "-" + twoDigits (c.month) + "-" + twoDigits (c.day);
    else if (token == "year") out = std::to_string (c.year);
    else if (token == "year2") out = twoDigits (c.year % 100);
    else if (token == "month") out = twoDigits (c.month);
    else if (token == "monthname") out = monthName (c.month);
    else if (token == "day") out = twoDigits (c.day);
    else if (token == "time") out = twoDigits (c.hour) + "-" + twoDigits (c.minute);
    else if (token == "hour") out = twoDigits (c.hour);
    else if (token == "minute") out = twoDigits (c.minute);
    else if (token == "second") out = twoDigits (c.second);
    else if (token == "bpm") out = bpmText (c.bpm);
    else if (token == "bpmunit") out = bpmText (c.bpm) + "BPM";
    else if (token == "key") out = c.key;
    else if (token == "samplerate") out = std::to_string (c.sampleRate);
    else if (token == "samplerateunit") out = std::to_string (c.sampleRate) + "Hz";
    else if (token == "sampleratekhz") out = khzText (c.sampleRate);
    else if (token == "sampleratekhzunit") out = khzText (c.sampleRate) + "kHz";
    else if (token == "bitdepth") out = numberPart (c.bitDepth);
    else if (token == "bitdepthunit") out = c.bitDepth;
    else if (token == "format") out = c.format;
    else if (token == "track" || token == "insert") out = c.track;
    else if (token == "section") out = c.section;
    else if (token == "pattern") out = c.pattern;
    else if (token == "take") out = std::to_string (take);
    else return false;
    return true;
}

inline bool isTokenChar (char ch) noexcept
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
}

// `text` with every wildcard replaced; the longest wildcard that starts after a "$" wins ("$year2" before "$year",
// "$projectX" = "$project" + "X"); "$$" is a "$"; anything else stays as typed. `keep` (optional): wildcards left as they
// are (the stems' "$track").
inline std::string substitute (std::string_view text, const Context& c, int take, const std::vector<std::string_view>& keep = {})
{
    std::string out;
    for (std::size_t i = 0; i < text.size();)
    {
        if (text[i] != '$')
        {
            out += text[i++];
            continue;
        }
        if (i + 1 < text.size() && text[i + 1] == '$')
        {
            out += '$';
            i += 2;
            continue;
        }
        auto end = i + 1;
        while (end < text.size() && isTokenChar (text[end]))
            ++end;
        bool done = false;
        for (auto len = end - i - 1; len > 0 && ! done; --len)
        {
            std::string lower;
            for (auto k = i + 1; k < i + 1 + len; ++k)
                lower += (char) ((text[k] >= 'A' && text[k] <= 'Z') ? text[k] - 'A' + 'a' : text[k]);
            std::string value;
            if (valueOf (lower, c, take, value))
            {
                bool kept = false;
                for (const auto k : keep)
                    kept = kept || k.substr (1) == lower;
                out += kept ? std::string (text.substr (i, len + 1)) : value;
                i += len + 1;
                done = true;
            }
        }
        if (! done)
            out += text[i++];
    }
    return out;
}

// A name every file system takes: no < > : " / \ | ? * or control characters (each becomes "_"), no spaces or dots at
// the end, no Windows device name (CON, NUL, COM1...: "_" before it), at most `maxBytes` (cut on a UTF-8 boundary), and
// never empty ("Untitled"). A "$" stays (the stems' "$track" goes through the file dialog).
inline std::string sanitise (std::string name, std::size_t maxBytes = 180)
{
    std::string clean;
    for (const auto ch : name)
        clean += std::string_view ("<>:\"/\\|?*").find (ch) != std::string_view::npos || (unsigned char) ch < 32 || ch == 127 ? '_' : ch;
    while (! clean.empty() && (clean.front() == ' '))
        clean.erase (clean.begin());
    if (clean.size() > maxBytes)
    {
        auto cut = maxBytes;
        while (cut > 0 && ((unsigned char) clean[cut] & 0xC0) == 0x80) // (not inside a UTF-8 sequence)
            --cut;
        clean.resize (cut);
    }
    while (! clean.empty() && (clean.back() == ' ' || clean.back() == '.'))
        clean.pop_back();
    if (clean.empty())
        return "Untitled";
    std::string upper;
    for (const auto ch : clean.substr (0, clean.find ('.')))
        upper += (char) ((ch >= 'a' && ch <= 'z') ? ch - 'a' + 'A' : ch);
    static const char* reserved[] = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
                                      "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
    for (const auto* r : reserved)
        if (upper == r)
            return "_" + clean;
    return clean;
}

// Issue #483 (round 190xm): "$bitdepth" used to give "24bit" / "320kbps"; it now gives the number and "$bitdepthunit" the
// old text. A template saved before (export settings and presets without "nameTemplateV=2") gets every "$bitdepth" turned
// into "$bitdepthunit", so the names it gives stay the same ("$bitdepthX" -> "$bitdepthunitX": the longest wildcard still
// wins; "$$bitdepth" is a literal "$" and stays).
inline std::string migrateBitDepth483 (std::string_view text)
{
    std::string out;
    for (std::size_t i = 0; i < text.size();)
    {
        if (text[i] == '$' && i + 1 < text.size() && text[i + 1] == '$')
        {
            out += "$$";
            i += 2;
            continue;
        }
        if (text[i] == '$' && i + 9 <= text.size())
        {
            std::string lower;
            for (auto k = i + 1; k < i + 9; ++k)
                lower += (char) ((text[k] >= 'A' && text[k] <= 'Z') ? text[k] - 'A' + 'a' : text[k]);
            if (lower == "bitdepth")
            {
                out += text.substr (i, 9);
                out += "unit";
                i += 9;
                continue;
            }
        }
        out += text[i++];
    }
    return out;
}

// `text` with one wildcard filled (`token` without "$"), everything else left as it is (round 193c: "$section" of a name whose
// other wildcards were filled before the file dialog)
inline std::string substituteOnly (std::string_view text, const Context& c, std::string_view token)
{
    std::string out, value;
    valueOf (token, c, 1, value);
    for (std::size_t i = 0; i < text.size();)
    {
        auto same = text[i] == '$' && i + 1 + token.size() <= text.size() && (i == 0 || text[i - 1] != '$');
        for (std::size_t k = 0; same && k < token.size(); ++k)
        {
            const auto ch = text[i + 1 + k];
            same = (ch >= 'A' && ch <= 'Z' ? (char) (ch - 'A' + 'a') : ch) == token[k];
        }
        if (same)
        {
            out += value;
            i += 1 + token.size();
        }
        else
            out += text[i++];
    }
    return out;
}

inline bool hasSectionWildcard (std::string_view text)
{
    Context c;
    c.section = "";
    return substituteOnly (text, c, "section").size() != text.size();
}

inline bool hasStemWildcard (std::string_view text)
{
    for (std::size_t i = 0; i + 1 < text.size(); ++i)
        if (text[i] == '$' && (i == 0 || text[i - 1] != '$'))
        {
            auto end = i + 1;
            while (end < text.size() && isTokenChar (text[end]))
                ++end;
            std::string lower;
            for (auto k = i + 1; k < end; ++k)
                lower += (char) ((text[k] >= 'A' && text[k] <= 'Z') ? text[k] - 'A' + 'a' : text[k]);
            if (lower.rfind ("track", 0) == 0 || lower.rfind ("insert", 0) == 0)
                return true;
        }
    return false;
}

// Issue #215 follow-up (round 190qb): a "/" (or a backslash) in the template puts the file in folders, made inside the folder the
// export goes to ("BOUNCE/$project_$date" or "/BOUNCE/..." -> "BOUNCE/MySong_2026-11-20", as in
// REAPER's render file name). The template is split before the wildcards are filled, so a "/" in a value (a project named
// "AC/DC") still becomes "_". Each folder is made safe like a file name; empty, "." and ".." folders are dropped, so a
// name never leaves the export folder. Folders take the one-file values ("$track" = "Master").
inline std::vector<std::string_view> splitFolders (std::string_view templ)
{
    std::vector<std::string_view> parts;
    std::size_t from = 0;
    for (std::size_t i = 0; i <= templ.size(); ++i)
        if (i == templ.size() || templ[i] == '/' || templ[i] == '\\')
        {
            parts.push_back (templ.substr (from, i - from));
            from = i + 1;
        }
    return parts;
}

inline bool hasFolders (std::string_view templ)
{
    return templ.find_first_of ("/\\") != std::string_view::npos;
}

// Issue #483 follow-up (round 191m, yannikthegenius: "LYNX doesn't adapt the variables in correspondence to the file
// format"): the wildcards whose value depends on the format ($bitdepth, $bitdepthunit, $format). With several formats
// ticked, each file fills them with its own format's values (resolveAt with that format's Context and the main file's take).
inline bool hasFormatWildcard (std::string_view text)
{
    for (std::size_t i = 0; i + 1 < text.size(); ++i)
        if (text[i] == '$' && (i == 0 || text[i - 1] != '$'))
        {
            auto end = i + 1;
            while (end < text.size() && isTokenChar (text[end]))
                ++end;
            std::string lower;
            for (auto k = i + 1; k < end; ++k)
                lower += (char) ((text[k] >= 'A' && text[k] <= 'Z') ? text[k] - 'A' + 'a' : text[k]);
            if (lower.rfind ("bitdepth", 0) == 0 || lower.rfind ("format", 0) == 0)
                return true;
        }
    return false;
}

namespace detail
{
inline bool blankTemplate (std::string_view t) { return t.find_first_not_of (' ') == std::string_view::npos; }
inline bool anyTake (std::string_view t)
{
    std::string lower;
    for (const auto ch : t)
        lower += (char) ((ch >= 'A' && ch <= 'Z') ? ch - 'A' + 'a' : ch);
    return lower.find ("$take") != std::string::npos;
}
// the template's folders and its file part ("BOUNCE/" alone: the project's name in that folder)
inline std::pair<std::vector<std::string_view>, std::string_view> templateParts (std::string_view templ)
{
    auto parts = splitFolders (blankTemplate (templ) ? std::string_view (defaultTemplate) : templ);
    auto fileTemplate = parts.back();
    parts.pop_back();
    if (blankTemplate (fileTemplate))
        fileTemplate = defaultTemplate;
    return { parts, fileTemplate };
}
} // namespace detail

// The file name (without extension) a template gives with take number `take`, its folders before it ("BOUNCE/Mixes/MySong",
// always "/" between them). `stems`: "$track" / "$insert" stay in the file's own name for the per-stem files.
// `sections` (round 193c): "$section" stays too, for the file of each section.
inline std::string resolveAt (std::string_view templ, const Context& c, bool stems, int take, bool sections = false)
{
    const auto [parts, fileTemplate] = detail::templateParts (templ);
    std::vector<std::string_view> keep;
    if (stems)
        keep = { "$track", "$insert" };
    if (sections)
        keep.push_back ("$section");
    std::string path;
    for (const auto part : parts)
    {
        if (detail::blankTemplate (part))
            continue;
        const auto folder = sanitise (substitute (part, c, take));
        if (folder == "Untitled" && (part.find_first_not_of (". ") == std::string_view::npos))
            continue; // ("." / ".." / dots only: never a step out of the export folder)
        path += folder + "/";
    }
    return path + sanitise (substitute (fileTemplate, c, take, keep));
}

// The take resolve() uses: 1 without "$take", else the first number from 1 whose name (folders included) `c.exists`
// doesn't report (at most 9999).
inline int takeOf (std::string_view templ, const Context& c, bool stems = false, bool sections = false)
{
    const auto [parts, fileTemplate] = detail::templateParts (templ);
    bool takes = detail::anyTake (fileTemplate);
    for (const auto part : parts)
        takes = takes || detail::anyTake (part);
    if (! takes)
        return 1;
    int take = 1;
    for (; take < 10000; ++take)
        if (c.exists == nullptr || ! c.exists (resolveAt (templ, c, stems, take, sections)))
            break;
    return take < 10000 ? take : 9999;
}

// The file name (without extension) a template gives, with its folders before it ("BOUNCE/Mixes/MySong", always "/"
// between them). `stems`: "$track" / "$insert" stay in the file's own name for the per-stem files. The take is the first
// number from 1 whose name (folders included) `c.exists` doesn't report (at most 9999).
inline std::string resolve (std::string_view templ, const Context& c, bool stems = false, bool sections = false)
{
    return resolveAt (templ, c, stems, takeOf (templ, c, stems, sections), sections);
}

// Issue #483 (round 191m): the other format's name from the main format's. `main` and `other` are the template's names for
// the two formats (resolveAt with the same take); every file of the export is named from `main` (a stem fills "$track" in
// it, a section adds its name), so the part where they differ, `from` -> `to`, is the change: once, its last place in the
// file's path (the folders the user chose before it stay). Empty `from`: the names are the same.
struct FormatRename
{
    std::string from, to;
};

inline FormatRename formatRename (const std::string& main, const std::string& other)
{
    if (main == other)
        return {};
    std::size_t a = 0;
    while (a < main.size() && a < other.size() && main[a] == other[a])
        ++a;
    std::size_t b = 0;
    while (b < main.size() - a && b < other.size() - a && main[main.size() - 1 - b] == other[other.size() - 1 - b])
        ++b;
    // (whole UTF-8 characters, whole "$track" wildcards: the change starts at a character's first byte)
    while (a > 0 && ((unsigned char) main[a] & 0xC0) == 0x80)
        --a;
    while (b > 0 && main.size() - b < main.size() && ((unsigned char) main[main.size() - b] & 0xC0) == 0x80)
        --b;
    auto from = main.substr (a, main.size() - a - b);
    auto to = other.substr (a, other.size() - a - b);
    if (from.empty()) // (only added text: take the character before it, so there is a place to find)
    {
        if (a == 0)
            return { main, other };
        auto start = a - 1;
        while (start > 0 && ((unsigned char) main[start] & 0xC0) == 0x80)
            --start;
        from = main.substr (start, main.size() - start - b);
        to = other.substr (start, other.size() - start - b);
    }
    return { from, to };
}

// `path` ("/" between folders) with the rename applied at the last place `from` is found; unchanged when it is not there
inline std::string applyRename (const std::string& path, const FormatRename& r)
{
    if (r.from.empty())
        return path;
    const auto at = path.rfind (r.from);
    if (at == std::string::npos)
        return path;
    return path.substr (0, at) + r.to + path.substr (at + r.from.size());
}
} // namespace lynx::exportnaming
