#include "core/ProjectSafety.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <set>
#include <string_view>

#include "core/MissingFiles.h"
#include "core/Preferences.h"
#include "core/SafeNumbers.h"

namespace lynx::safety
{
namespace
{
const char* kindWord (BackupKind kind) { return kind == BackupKind::overwritten ? "overwritten" : "autosaved"; }

std::string lower (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}

// "_<digits>" at the end: where it starts, or npos
std::size_t versionSuffix (const std::string& s)
{
    auto i = s.size();
    while (i > 0 && std::isdigit ((unsigned char) s[i - 1]))
        --i;
    if (i == s.size() || i < 2 || s[i - 1] != '_')
        return std::string::npos;
    return i - 1;
}

// " (autosaved on dddd-dd-dd at ddhdd)" / " (overwritten on ...)", optionally followed by "_N"
bool isNewStamp (const std::string& rest)
{
    auto body = rest;
    if (const auto v = versionSuffix (body); v != std::string::npos)
        body = body.substr (0, v);

    for (auto kind : { BackupKind::autosaved, BackupKind::overwritten })
    {
        const auto head = std::string (" (") + kindWord (kind) + " on ";
        const std::string pattern = "dddd-dd-dd at ddhdd)";
        if (body.size() != head.size() + pattern.size() || body.compare (0, head.size(), head) != 0)
            continue;
        bool ok = true;
        for (std::size_t i = 0; i < pattern.size() && ok; ++i)
        {
            const auto c = body[head.size() + i];
            ok = pattern[i] == 'd' ? std::isdigit ((unsigned char) c) != 0 : c == pattern[i];
        }
        if (ok)
            return true;
    }
    return false;
}

std::vector<BackupFile> backupsOf (const std::vector<BackupFile>& files, const std::string& stem)
{
    std::vector<BackupFile> mine;
    for (const auto& f : files)
        if (isBackupOf (f.name, stem))
            mine.push_back (f);
    std::sort (mine.begin(), mine.end(), [] (const BackupFile& a, const BackupFile& b) {
        return a.time != b.time ? a.time < b.time : a.name < b.name;
    });
    return mine;
}

char separatorOf (const std::string& path) { return path.find ('\\') != std::string::npos && path.find ('/') == std::string::npos ? '\\' : '/'; }
} // namespace

std::string backupName (const std::string& stem, BackupKind kind, int year, int month, int day, int hour, int minute)
{
    char stamp[64];
    std::snprintf (stamp, sizeof (stamp), " (%s on %04d-%02d-%02d at %02dh%02d)", kindWord (kind), year, month, day, hour, minute);
    return stem + stamp;
}

bool isBackupOf (const std::string& name, const std::string& stem)
{
    if (prefs::isBackupOf (name, stem))
        return true;
    return name.size() > stem.size() && name.compare (0, stem.size(), stem) == 0 && isNewStamp (name.substr (stem.size()));
}

namespace
{
constexpr const char* olderCopyHead = " (as saved by ";
constexpr const char* olderCopyUnknown = "an older version";
} // namespace

std::string olderVersionCopyName (const std::string& stem, const std::string& savedBy)
{
    return stem + olderCopyHead + (savedBy.empty() ? std::string (olderCopyUnknown) : savedBy) + ")";
}

bool isOlderVersionCopy (const std::string& name)
{
    auto body = name;
    if (const auto v = versionSuffix (body); v != std::string::npos)
        body = body.substr (0, v);
    const auto at = body.rfind (olderCopyHead);
    if (at == std::string::npos || at == 0 || body.back() != ')')
        return false;
    const auto from = at + std::strlen (olderCopyHead);
    const auto by = body.substr (from, body.size() - 1 - from);
    return by == olderCopyUnknown || (! by.empty() && std::isdigit ((unsigned char) by[0]) != 0 && by.find_first_of (" ()") == std::string::npos);
}

bool isOlderVersionCopyOf (const std::string& name, const std::string& stem)
{
    return name.size() > stem.size() && name.compare (0, stem.size(), stem) == 0 && name.compare (stem.size(), std::strlen (olderCopyHead), olderCopyHead) == 0
           && name.find (olderCopyHead, stem.size() + 1) == std::string::npos && isOlderVersionCopy (name);
}

BackupKind backupKind (const std::string& name)
{
    // (an older version's copy is the file a save replaced too: never what the next start offers after a crash)
    return name.find (" (overwritten on ") != std::string::npos || isOlderVersionCopy (name) ? BackupKind::overwritten : BackupKind::autosaved;
}

std::vector<BackupFile> datedAheadIsOld (std::vector<BackupFile> files, std::int64_t nowMs)
{
    for (auto& f : files)
        if (f.time > nowMs + 2 * 60 * 60 * 1000)
            f.time -= std::int64_t (1) << 62;
    return files;
}

bool isRescueCopy (const std::string& name)
{
    const std::string word = "recovered ", stamp = "dddd-dd-dd dd-dd-dd";
    if (name.size() != word.size() + stamp.size() || name.compare (0, word.size(), word) != 0)
        return false;
    for (std::size_t i = 0; i < stamp.size(); ++i)
        if (const auto c = name[word.size() + i]; stamp[i] == 'd' ? std::isdigit ((unsigned char) c) == 0 : c != stamp[i])
            return false;
    return true;
}

std::vector<std::string> backupsToRemove (const std::vector<BackupFile>& files, const std::string& stem, int keep, const std::string& justWritten)
{
    auto mine = backupsOf (files, stem);
    mine.erase (std::remove_if (mine.begin(), mine.end(), [] (const BackupFile& f) { return isRescueCopy (f.name); }), mine.end());
    std::stable_partition (mine.begin(), mine.end(), [&] (const BackupFile& f) { return f.name != justWritten; }); // (the last = the newest)
    const auto k = (std::size_t) std::max (1, keep);
    std::vector<std::string> gone;
    for (std::size_t i = 0; i + k < mine.size(); ++i)
        gone.push_back (mine[i].name);
    return gone;
}

std::string newestBackup (const std::vector<BackupFile>& files, const std::string& stem, bool includeOverwritten)
{
    auto mine = backupsOf (files, stem);
    for (auto it = mine.rbegin(); it != mine.rend(); ++it)
        if (includeOverwritten || backupKind (it->name) != BackupKind::overwritten)
            return it->name;
    return {};
}

std::string crashRecoveryCandidate (const std::vector<BackupFile>& files, std::int64_t sessionStart)
{
    const BackupFile* best = nullptr;
    for (const auto& f : files)
        if (f.time >= sessionStart && backupKind (f.name) != BackupKind::overwritten && ! isTemporarySaveName (f.name)
            && (best == nullptr || f.time > best->time || (f.time == best->time && f.name > best->name)))
            best = &f;
    return best != nullptr ? best->name : std::string();
}

std::string sessionMarkerText (std::int64_t startMs, std::uint32_t pid, std::uint64_t processStart)
{
    return "start=" + std::to_string (startMs) + "\npid=" + std::to_string (pid) + "\nprocessStart=" + std::to_string (processStart) + "\n";
}

bool parseSessionMarker (const std::string& text, SessionMarker& out)
{
    out = {};
    auto value = [&text] (const char* key) -> std::string {
        const auto at = text.find (key);
        if (at == std::string::npos)
            return {};
        const auto from = at + std::strlen (key);
        return text.substr (from, text.find ('\n', from) - from);
    };
    try
    {
        if (text.find ("start=") == std::string::npos)
        {
            // an older LYNX's marker: the start time alone
            const auto first = text.find_first_of ("0123456789");
            if (first == std::string::npos)
                return false;
            out.startMs = std::stoll (text.substr (first));
            out.legacy = true;
            return true;
        }
        out.startMs = std::stoll (value ("start="));
        // (round 190xd: read without exceptions; a damaged number is a damaged marker, as when std::stoul threw)
        const auto pid = safenum::readULongLong (value ("pid="));
        const auto ps = value ("processStart=");
        const auto start = ps.empty() ? std::optional<unsigned long long> (0) : safenum::readULongLong (ps);
        if (! pid.has_value() || *pid > 0xffffffffull || ! start.has_value())
            return false;
        out.pid = (std::uint32_t) *pid;
        out.processStart = *start;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::int64_t newestEndedSession (const std::vector<SessionMarker>& markers, const std::function<bool (std::uint32_t, std::uint64_t)>& running)
{
    std::int64_t newest = -1;
    for (const auto& m : markers)
        if (m.legacy || ! running || ! running (m.pid, m.processStart))
            newest = std::max (newest, m.startMs);
    return newest;
}

bool isTemporarySaveName (const std::string& name)
{
    const auto at = name.rfind ("_temp");
    if (at == std::string::npos)
        return false;
    const auto digits = name.size() - (at + 5);
    if (digits < 1 || digits > 8)
        return false;
    for (auto i = at + 5; i < name.size(); ++i)
        if (! std::isxdigit ((unsigned char) name[i]))
            return false;
    return true;
}

bool isStaleSaveTemp (const std::string& fileName, const std::string& stem)
{
    static const std::string ext = ".lynx";
    if (fileName.size() < 1 + 5 + 1 + ext.size() || fileName[0] != '.' || fileName.compare (fileName.size() - ext.size(), ext.size(), ext) != 0)
        return false;
    auto name = fileName.substr (1, fileName.size() - 1 - ext.size());
    // the number getNonexistentChildFile adds when the first name was taken: "2" ... or "(2)"
    if (! name.empty() && name.back() == ')')
    {
        const auto open = name.rfind ('(');
        if (open == std::string::npos || open + 2 >= name.size()
            || ! std::all_of (name.begin() + (std::ptrdiff_t) open + 1, name.end() - 1, [] (char c) { return c >= '0' && c <= '9'; }))
            return false;
        name = name.substr (0, open);
        while (! name.empty() && name.back() == ' ')
            name.pop_back();
    }
    // ("_2" ...: the number goes after an underscore when the name already ends in a digit)
    if (const auto under = name.find_last_of ('_'); under != std::string::npos && under + 1 < name.size() && under > 0
        && std::isdigit ((unsigned char) name[under - 1]) && name.compare (under, 5, "_temp") != 0
        && std::all_of (name.begin() + (std::ptrdiff_t) under + 1, name.end(), [] (char c) { return c >= '0' && c <= '9'; }))
        name = name.substr (0, under);
    const auto at = name.rfind ("_temp");
    if (at == std::string::npos || (! stem.empty() && name.compare (0, at, stem) != 0) || (! stem.empty() && at != stem.size()))
        return false;
    // 1-8 hex digits (the random number), then possibly decimal digits of the added number: the whole tail is hex
    // digits either way; at most 8 + 4 of them
    const auto tail = name.size() - (at + 5);
    if (tail < 1 || tail > 12)
        return false;
    for (auto i = at + 5; i < name.size(); ++i)
        if (! std::isxdigit ((unsigned char) name[i]))
            return false;
    return true;
}

std::string uniqueName (const std::string& stem, const std::function<bool (const std::string&)>& taken)
{
    if (! taken || ! taken (stem))
        return stem;
    for (int n = 2;; ++n)
        if (const auto name = stem + "_" + std::to_string (n); ! taken (name))
            return name;
}

std::string nextVersionName (const std::string& stem, const std::function<bool (const std::string&)>& taken)
{
    auto base = stem;
    long long n = 1;
    if (const auto v = versionSuffix (stem); v != std::string::npos && stem.size() - v <= 10)
    {
        n = safenum::toLongLong (stem.substr (v + 1), 1);
        base = stem.substr (0, v);
    }
    for (;;)
    {
        const auto name = base + "_" + std::to_string (++n);
        if (! taken || ! taken (name))
            return name;
    }
}

// --- the Versions panel (round 190ap) -------------------------------------------------------------------------------
namespace versions
{
std::string familyOf (const std::string& stem, int* number)
{
    if (number != nullptr)
        *number = 1;
    // (the same rule as nextVersionName: a trailing "_<digits>", at most 9 of them, with something before it)
    const auto v = versionSuffix (stem);
    if (v == std::string::npos || stem.size() - v > 10)
        return stem;
    if (number != nullptr)
        *number = (int) std::min<long long> (safenum::toLongLong (stem.substr (v + 1), 1), 2000000000LL);
    return stem.substr (0, v);
}

std::vector<Entry> list (const std::vector<FileInfo>& projectFolder, const std::vector<FileInfo>& backupFolder, const std::string& currentStem,
                         bool currentIsSaved, const Labels& versionLabels, const Labels& backupLabels)
{
    std::vector<Entry> out;
    const auto family = familyOf (currentStem);
    const auto labelOf = [] (const Labels& labels, const std::string& name) {
        const auto it = labels.find (name);
        return it != labels.end() ? it->second : std::string();
    };

    std::set<std::string> members { currentStem }; // whose backups count
    if (currentIsSaved)
        for (const auto& f : projectFolder)
        {
            int number = 1;
            if (familyOf (f.name, &number) != family)
                continue;
            members.insert (f.name);
            out.push_back ({ f.name, Kind::version, number, f.time, f.size, f.name == currentStem, labelOf (versionLabels, f.name) });
        }

    for (const auto& f : backupFolder)
        for (const auto& m : members)
            if (isBackupOf (f.name, m) || isOlderVersionCopyOf (f.name, m))
            {
                out.push_back ({ f.name, backupKind (f.name) == BackupKind::overwritten ? Kind::overwritten : Kind::autosaved, 0, f.time, f.size, false,
                                 labelOf (backupLabels, f.name) });
                break;
            }

    std::sort (out.begin(), out.end(), [] (const Entry& a, const Entry& b) {
        if (a.time != b.time)
            return a.time > b.time;
        if (a.kind != b.kind)
            return (int) a.kind < (int) b.kind;
        return a.name > b.name;
    });
    return out;
}

std::string labelsFileName (const std::string& family) { return family + ".version-labels.txt"; }

std::string cleanLabel (const std::string& text)
{
    std::string s;
    for (const auto c : text)
        s += (c == '\t' || c == '\n' || c == '\r') ? ' ' : c;
    const auto first = s.find_first_not_of (' ');
    if (first == std::string::npos)
        return {};
    s = s.substr (first, s.find_last_not_of (' ') - first + 1);
    if (s.size() > 80)
    {
        auto cut = (std::size_t) 80;
        while (cut > 0 && ((unsigned char) s[cut] & 0xC0) == 0x80) // (not inside a UTF-8 character)
            --cut;
        s = s.substr (0, cut);
    }
    return s;
}

std::string labelsToText (const Labels& labels)
{
    std::string text;
    for (const auto& [name, label] : labels)
        if (const auto clean = cleanLabel (label); ! clean.empty() && ! name.empty() && name.find_first_of ("\t\n\r") == std::string::npos)
            text += name + "\t" + clean + "\n";
    return text;
}

Labels labelsFromText (const std::string& text)
{
    Labels labels;
    std::size_t at = 0;
    while (at < text.size())
    {
        auto end = text.find ('\n', at);
        if (end == std::string::npos)
            end = text.size();
        auto line = text.substr (at, end - at);
        at = end + 1;
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        const auto tab = line.find ('\t');
        if (tab == std::string::npos || tab == 0)
            continue;
        if (const auto label = cleanLabel (line.substr (tab + 1)); ! label.empty())
            labels[line.substr (0, tab)] = label;
    }
    return labels;
}

Labels pruned (const Labels& labels, const std::function<bool (const std::string&)>& exists)
{
    Labels kept;
    for (const auto& [name, label] : labels)
        if (! exists || exists (name))
            kept[name] = label;
    return kept;
}

std::vector<BackupFile> withoutLabelled (const std::vector<BackupFile>& files, const Labels& labels)
{
    std::vector<BackupFile> out;
    for (const auto& f : files)
        if (const auto it = labels.find (f.name); it == labels.end() || cleanLabel (it->second).empty())
            out.push_back (f);
    return out;
}

std::string copyName (const Entry& entry, const std::string& currentStem)
{
    auto base = entry.name;
    if (entry.kind != Kind::version)
    {
        // a backup: "<stem> (autosaved on ...)" / the older "<stem> (2026-10-16 19.50.03)" -> "<stem>"
        // (the plain older name "<stem>" has no stamp to drop)
        const auto at = base.rfind (" (");
        const auto stamped = at != std::string::npos && at > 0
                             && (base.compare (at + 2, 13, "autosaved on ") == 0 || base.compare (at + 2, 15, "overwritten on ") == 0
                                 || (at + 2 < base.size() && std::isdigit ((unsigned char) base[at + 2]) != 0));
        if (stamped)
            base = base.substr (0, at);
    }
    if (base.empty())
        base = currentStem;
    return base + " (copy)";
}

int agoValue (std::int64_t seconds, int& unit) noexcept
{
    const auto s = std::max<std::int64_t> (0, seconds);
    if (s < 3600)
    {
        unit = 0;
        return (int) (s / 60);
    }
    if (s < 2 * 86400)
    {
        unit = 1;
        return (int) (s / 3600);
    }
    unit = 2;
    return (int) std::min<std::int64_t> (s / 86400, 100000);
}
} // namespace versions

bool isRelativePath (const std::string& path)
{
    if (path.empty())
        return false;
    if (path[0] == '/' || path[0] == '\\')
        return false;
    if (path.size() >= 2 && path[1] == ':' && std::isalpha ((unsigned char) path[0]))
        return false;
    if (path.find ("://") != std::string::npos)
        return false;
    return true;
}

std::string joinPath (const std::string& folder, const std::string& relative)
{
    if (folder.empty())
        return relative;
    const auto sep = separatorOf (folder);
    auto rel = relative;
    for (auto& c : rel)
        if (c == '/' || c == '\\')
            c = sep;
    while (! rel.empty() && rel[0] == sep)
        rel.erase (0, 1);
    return (folder.back() == '/' || folder.back() == '\\') ? folder + rel : folder + sep + rel;
}

std::string recordingName (const std::string& projectStem, int year, int month, int day, int hour, int minute, int second,
                           const std::string& insertName)
{
    char stamp[32];
    std::snprintf (stamp, sizeof (stamp), "%04d-%02d-%02d %02d-%02d-%02d", year, month, day, hour, minute, second);
    auto name = (projectStem.empty() ? std::string ("untitled") : projectStem) + "_" + stamp;
    if (! insertName.empty())
        name += "_" + insertName;
    return name;
}

bool samePath (const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        auto x = (unsigned char) a[i], y = (unsigned char) b[i];
        if (x == '\\')
            x = '/';
        if (y == '\\')
            y = '/';
        if (std::tolower (x) != std::tolower (y))
            return false;
    }
    return true;
}

std::vector<std::string> unusedRecordings (const std::vector<std::string>& recorded, const std::vector<std::string>& referenced)
{
    std::vector<std::string> unused;
    for (const auto& file : recorded)
    {
        const auto same = [&file] (const std::string& other) { return samePath (file, other); };
        if (file.empty() || std::any_of (referenced.begin(), referenced.end(), same) || std::any_of (unused.begin(), unused.end(), same))
            continue;
        unused.push_back (file);
    }
    return unused;
}

std::vector<std::string> referencedSamples (const Song& song)
{
    std::vector<std::string> paths;
    for (const auto& m : findMissingSamples (song, [] (const std::string&) { return false; }))
        paths.push_back (m.path);
    return paths;
}

std::map<std::string, std::string> packagePlan (const Song& song, const std::string& subfolder)
{
    std::map<std::string, std::string> plan;
    std::set<std::string> used; // lower-case file names already given out
    for (const auto& path : referencedSamples (song))
    {
        const auto file = pathFileName (path);
        if (file.empty())
            continue;
        const auto dot = file.rfind ('.');
        const auto stem = dot == std::string::npos || dot == 0 ? file : file.substr (0, dot);
        const auto ext = dot == std::string::npos || dot == 0 ? std::string() : file.substr (dot);
        const auto name = uniqueName (stem, [&] (const std::string& s) { return used.count (lower (s + ext)) > 0; }) + ext;
        used.insert (lower (name));
        plan[path] = subfolder.empty() ? name : subfolder + "/" + name;
    }
    return plan;
}

int resolveProjectSamples (Song& song, const std::string& projectFolder, const std::function<bool (const std::string&)>& fileExists)
{
    if (projectFolder.empty() || ! fileExists)
        return 0;

    std::map<std::string, std::string> moves;
    for (const auto& path : referencedSamples (song))
    {
        if (isRelativePath (path))
        {
            moves[path] = joinPath (projectFolder, path); // even if it is not there: the Missing files dialog shows a full path
            continue;
        }
        if (fileExists (path))
            continue;
        const auto file = pathFileName (path);
        if (file.empty())
            continue;
        for (const char* sub : { "", "samples", "Samples", "Audio", "Audio/Recorded" })
        {
            const auto candidate = joinPath (*sub != 0 ? joinPath (projectFolder, sub) : projectFolder, file);
            if (fileExists (candidate))
            {
                moves[path] = candidate;
                break;
            }
        }
    }
    return moves.empty() ? 0 : applyRelocations (song, moves);
}

int compareVersions (const std::string& a, const std::string& b)
{
    const auto numbers = [] (const std::string& v) {
        std::vector<long> parts;
        long n = 0;
        bool inNumber = false;
        for (const auto c : v)
        {
            if (std::isdigit ((unsigned char) c))
            {
                n = std::min (n * 10 + (c - '0'), 1000000000L);
                inNumber = true;
            }
            else if (c == '.' && inNumber)
            {
                parts.push_back (n);
                n = 0;
                inNumber = false;
            }
            else
                break; // the suffix ("-alpha", " beta") is not compared
        }
        if (inNumber)
            parts.push_back (n);
        return parts;
    };
    const auto x = numbers (a), y = numbers (b);
    for (std::size_t i = 0; i < std::max (x.size(), y.size()); ++i)
    {
        const auto p = i < x.size() ? x[i] : 0L, q = i < y.size() ? y[i] : 0L;
        if (p != q)
            return p < q ? -1 : 1;
    }
    return 0;
}

std::string withProjectExtension (const std::string& name, const std::string& extension)
{
    const auto lower = [] (std::string text) {
        for (auto& c : text)
            if (c >= 'A' && c <= 'Z')
                c = (char) (c - 'A' + 'a');
        return text;
    };
    if (name.size() >= extension.size() && lower (name.substr (name.size() - extension.size())) == lower (extension))
        return name;
    return name + extension;
}

bool isFileArgument (const std::string& argument)
{
    return ! argument.empty() && argument.front() != '-' && ! isDesktopFieldCode (argument);
}

bool isDesktopFieldCode (const std::string& argument)
{
    // (the desktop entry spec's field codes, current and deprecated; "%%" alone is a literal "%", not a code)
    return argument.size() == 2 && argument[0] == '%' && std::string_view ("fFuUickdDnNvm").find (argument[1]) != std::string_view::npos;
}

std::string fileArgumentPath (const std::string& argument, const std::function<bool (const std::string&)>& exists)
{
    if (argument.find ("%%") == std::string::npos || (exists && exists (argument)))
        return argument;
    std::string unescaped;
    for (std::size_t i = 0; i < argument.size(); ++i)
    {
        unescaped += argument[i];
        if (argument[i] == '%' && i + 1 < argument.size() && argument[i + 1] == '%')
            ++i;
    }
    return exists && exists (unescaped) ? unescaped : argument;
}

int startupFileArgument (const std::vector<std::string>& arguments)
{
    std::size_t i = 0;
    while (i < arguments.size() && isDesktopFieldCode (arguments[i]))
        ++i;
    return i < arguments.size() && isFileArgument (arguments[i]) ? (int) i : -1;
}

std::vector<std::string> filesInCommandLine (const std::string& commandLine)
{
    std::vector<std::string> files;
    std::string token;
    bool quoted = false, inToken = false;
    const auto finish = [&] {
        if (inToken && isFileArgument (token))
            files.push_back (token);
        token.clear();
        inToken = false;
    };
    for (std::size_t i = 0; i < commandLine.size(); ++i)
    {
        const auto c = commandLine[i];
        if (c == '\\' && i + 1 < commandLine.size() && commandLine[i + 1] == '"')
        {
            token += '"';
            inToken = true;
            ++i;
        }
        else if (c == '"')
        {
            quoted = ! quoted;
            inToken = true;
        }
        else if (c == ' ' && ! quoted)
            finish();
        else
        {
            token += c;
            inToken = true;
        }
    }
    finish();
    return files;
}
} // namespace lynx::safety
