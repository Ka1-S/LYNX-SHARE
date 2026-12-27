#include "core/PortableUpdate.h"
#include "core/UpdateCheck.h" // Sha256Stream
#include "core/Utf8Path.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#else
 #include <cerrno>
 #include <cstring>
 #include <fcntl.h>
 #include <sys/file.h>
 #include <unistd.h>
#endif

namespace lynx::portable
{
namespace fs = std::filesystem;

namespace
{
std::string lower (std::string s)
{
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z')
            c = (char) (c - 'A' + 'a');
    return s;
}

fs::path utf8Path (const std::string& s) { return upath::fromUtf8 (s); }
fs::path at (const fs::path& base, const std::string& relative) { return base / utf8Path (relative); }

// one part of a path that Windows takes for what it says
bool plainName (const std::string& s)
{
    if (s.empty() || s == "." || s == ".." || s.back() == '.' || s.back() == ' ' || s.size() > 200)
        return false;
    for (const auto c : s)
        if ((unsigned char) c < 32 || std::string_view ("<>:\"|?*\\/").find (c) != std::string_view::npos)
            return false;
    const auto stem = lower (s.substr (0, s.find ('.')));
    static const std::set<std::string> devices { "con", "prn", "aux", "nul", "conin$", "conout$", "clock$" };
    if (devices.count (stem) > 0)
        return false;
    return ! (stem.size() == 4 && (stem.compare (0, 3, "com") == 0 || stem.compare (0, 3, "lpt") == 0) && stem[3] >= '0' && stem[3] <= '9');
}

std::string systemError()
{
#if defined(_WIN32)
    const auto code = GetLastError();
    return code == ERROR_SHARING_VIOLATION || code == ERROR_LOCK_VIOLATION || code == ERROR_USER_MAPPED_FILE || code == ERROR_ACCESS_DENIED
               ? "in use or protected (error " + std::to_string (code) + ")"
               : "error " + std::to_string (code);
#else
    return std::strerror (errno);
#endif
}

// what was written is on the disk, not only in memory
bool flush (const fs::path& file)
{
#if defined(_WIN32)
    const auto h = CreateFileW (file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    const auto ok = FlushFileBuffers (h) != 0;
    CloseHandle (h);
    return ok;
#else
    const auto fd = ::open (file.c_str(), O_WRONLY);
    if (fd < 0)
        return false;
    const auto ok = ::fsync (fd) == 0;
    ::close (fd);
    return ok;
#endif
}

// one rename: the name is the old file or the new one, never neither
bool replaceWith (const fs::path& from, const fs::path& to)
{
#if defined(_WIN32)
    if (const auto attributes = GetFileAttributesW (to.c_str()); attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0)
        SetFileAttributesW (to.c_str(), attributes & ~(DWORD) FILE_ATTRIBUTE_READONLY);
    // (a virus scanner or OneDrive holds a file for a moment: up to 3 s, then it counts as held)
    for (int i = 0;; ++i)
    {
        if (MoveFileExW (from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
            return true;
        const auto code = GetLastError();
        if (i >= 15 || (code != ERROR_SHARING_VIOLATION && code != ERROR_LOCK_VIOLATION && code != ERROR_ACCESS_DENIED))
            return false;
        Sleep (200);
        SetLastError (code);
    }
#else
    return ::rename (from.c_str(), to.c_str()) == 0;
#endif
}

bool copyFlushed (const fs::path& from, const fs::path& to)
{
    std::error_code e;
    fs::create_directories (to.parent_path(), e);
    fs::remove (to, e);
#if defined(_WIN32)
    if (CopyFileW (from.c_str(), to.c_str(), FALSE) == 0)
        return false;
    if (const auto attributes = GetFileAttributesW (to.c_str()); attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0)
        SetFileAttributesW (to.c_str(), attributes & ~(DWORD) FILE_ATTRIBUTE_READONLY);
#else
    if (! fs::copy_file (from, to, fs::copy_options::overwrite_existing, e))
    {
        errno = e.value();
        return false;
    }
#endif
    return flush (to);
}

bool writeFlushed (const fs::path& file, const std::string& text)
{
    {
        std::ofstream out (file, std::ios::binary | std::ios::trunc);
        out << text;
        out.flush();
        if (! out.good())
            return false;
    }
    return flush (file);
}

std::string readText (const fs::path& file)
{
    std::ifstream in (file, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return in.good() || in.eof() ? text.str() : std::string();
}

bool readPlan (const fs::path& folder, Plan& plan) { return parsePlan (readText (workFolder (folder) / "plan.txt"), plan); }

// nothing between the folder and the file leads elsewhere (a link in the place of licenses/)
bool staysInside (const fs::path& folder, const std::string& relative)
{
    auto p = folder;
    std::error_code e;
    for (std::size_t from = 0; from <= relative.size();)
    {
        const auto end = std::min (relative.find ('/', from), relative.size());
        p /= utf8Path (relative.substr (from, end - from));
        const auto status = fs::symlink_status (p, e);
        if (fs::is_symlink (status))
            return false;
#if defined(_WIN32)
        WIN32_FIND_DATAW found {};
        if (const auto h = FindFirstFileW (p.c_str(), &found); h != INVALID_HANDLE_VALUE)
        {
            FindClose (h);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && found.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT)
                return false; // (a junction; OneDrive's folders have a mark of another kind and are fine)
        }
#endif
        if (end < relative.size() && fs::exists (status) && ! fs::is_directory (status))
            return false;
        if (end == relative.size() && fs::exists (status) && ! fs::is_regular_file (status))
            return false;
        from = end + 1;
    }
    return true;
}
} // namespace

bool relativeName (const std::string& zipEntry, std::string& out)
{
    out.clear();
    auto name = zipEntry;
    std::replace (name.begin(), name.end(), '\\', '/'); // (older .NET zips)
    const bool folderEntry = ! name.empty() && name.back() == '/';
    if (folderEntry)
        name.pop_back();
    if (name.empty() || name.size() > 240)
        return false;
    std::vector<std::string> parts;
    for (std::size_t from = 0; from <= name.size();)
    {
        const auto end = std::min (name.find ('/', from), name.size());
        parts.push_back (name.substr (from, end - from));
        if (! plainName (parts.back()))
            return false;
        from = end + 1;
    }
    if (parts.size() < 2)
        return folderEntry; // (a file beside the top folder is none of ours)
    if (lower (parts[1]) == workFolderName)
        return false;
    if (folderEntry)
        return true;
    for (std::size_t i = 1; i < parts.size(); ++i)
        out += (i > 1 ? "/" : "") + parts[i];
    return true;
}

bool programFile (const std::string& relative)
{
    static const std::set<std::string> names { "lynx.exe", "lynx.pdb", "onnxruntime.dll", "license", "third_party.md", "privacy.md", "lynx-bridge32.exe",
                                               "lynx-asio.dll", "lynx-asio32.dll", "register lynx asio.bat", "unregister lynx asio.bat" };
    const auto name = lower (relative);
    return names.count (name) > 0 || name.rfind ("licenses/", 0) == 0;
}

std::string formatPlan (const Plan& plan)
{
    std::string s = "version=" + plan.version + "\nfrom=" + plan.from + "\n";
    for (const auto& i : plan.items)
        s += "file=" + i.sha256 + (i.replaces ? " 1 " : " 0 ") + i.name + "\n";
    return s + "end\n"; // (a file cut off by a power failure has no end)
}

bool parsePlan (const std::string& text, Plan& out)
{
    out = {};
    std::istringstream in (text);
    std::string line;
    bool ended = false;
    std::set<std::string> seen;
    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        if (line == "end")
        {
            ended = true;
            break;
        }
        if (line.rfind ("version=", 0) == 0)
            out.version = line.substr (8);
        else if (line.rfind ("from=", 0) == 0)
            out.from = line.substr (5);
        else if (line.rfind ("file=", 0) == 0)
        {
            Item item;
            std::string again;
            if (line.size() < 5 + 64 + 3 + 1 || line[69] != ' ' || (line[70] != '0' && line[70] != '1') || line[71] != ' ')
                return false;
            item.sha256 = line.substr (5, 64);
            item.replaces = line[70] == '1';
            item.name = line.substr (72);
            // (the plan is a file in a folder others may write to: its names are checked again)
            if (item.sha256.find_first_not_of ("0123456789abcdef") != std::string::npos || ! relativeName ("top/" + item.name, again) || again != item.name
                || ! seen.insert (lower (item.name)).second)
                return false;
            out.items.push_back (std::move (item));
        }
    }
    return ended && ! out.items.empty() && out.items.back().name == programName;
}

fs::path workFolder (const fs::path& folder) { return folder / workFolderName; }

std::string fileSha256 (const fs::path& file)
{
    std::ifstream in (file, std::ios::binary);
    if (! in.is_open())
        return {};
    update::Sha256Stream hash;
    const auto buffer = std::make_unique<std::array<char, 1 << 16>>();
    while (in.good())
    {
        in.read (buffer->data(), (std::streamsize) buffer->size());
        if (in.gcount() > 0)
            hash.add (buffer->data(), (std::size_t) in.gcount());
    }
    return in.eof() ? hash.finish() : std::string();
}

std::vector<std::string> wanted (const std::vector<std::string>& package, const fs::path& folder)
{
    std::vector<std::string> out;
    std::error_code e;
    const auto bare = std::none_of (package.begin(), package.end(), [&] (const std::string& n) {
        return n != programName && programFile (n) && n.find ('/') == std::string::npos && n != "LICENSE" && fs::exists (at (folder, n), e);
    });
    for (const auto& n : package)
    {
        const auto project = n.size() > 5 && lower (n.substr (n.size() - 5)) == ".lynx";
        if (n != programName && ! project && ! bare)
            out.push_back (n);
    }
    std::sort (out.begin(), out.end());
    if (std::find (package.begin(), package.end(), programName) != package.end())
        out.push_back (programName);
    return out;
}

Outcome prepare (const fs::path& folder, const std::vector<std::string>& names, const std::string& version, const std::string& from)
{
    Outcome r;
    const auto work = workFolder (folder);
    std::error_code e;
    Plan plan;
    plan.version = version, plan.from = from;
    for (const auto& n : names)
    {
        r.file = n;
        const auto target = at (folder, n), fresh = at (work / "new", n);
        const auto there = fs::exists (fs::symlink_status (target, e));
        if (! staysInside (folder, n) || (there && ! programFile (n)))
        {
            r.error = n + ": a file or folder of another kind is in the way";
            r.inTheWay = true;
            return r;
        }
        const auto sha = fileSha256 (fresh);
        if (sha.empty() || ! flush (fresh))
        {
            r.error = n + ": the new file can't be read";
            return r;
        }
        if (n != programName && there && fileSha256 (target) == sha)
            continue; // (the same file: it stays)
        plan.items.push_back ({ n, sha, there });
    }
    r.file.clear();
    if (plan.items.empty() || plan.items.back().name != programName)
    {
        r.error = "the package has no LYNX.exe";
        return r;
    }
    if (! writeFlushed (work / "plan.txt.part", formatPlan (plan)) || ! replaceWith (work / "plan.txt.part", work / "plan.txt"))
    {
        r.error = "plan.txt: " + systemError();
        return r;
    }
    r.ok = true;
    return r;
}

Outcome swapIn (const fs::path& folder, const Step& step)
{
    Outcome r;
    const auto work = workFolder (folder);
    const auto go = [&step] (const std::string& what) { return ! step || step (what); };
    const auto cut = [&r] { r.error = "stopped by the test"; return r; };
    Plan plan;
    if (! readPlan (folder, plan))
    {
        r.error = "plan.txt can't be read";
        return r;
    }
    // the new files are what was unpacked, and every old one has its copy, before anything is touched
    for (const auto& i : plan.items)
    {
        r.file = i.name;
        if (! staysInside (folder, i.name))
        {
            r.error = i.name + ": a link or a folder is in the way";
            return r;
        }
        if (fileSha256 (at (work / "new", i.name)) != i.sha256)
        {
            r.error = i.name + ": the new file is damaged";
            return r;
        }
        if (i.replaces)
        {
            const auto now = at (folder, i.name), kept = at (work / "old", i.name);
            if (! copyFlushed (now, kept) || fileSha256 (now) != fileSha256 (kept))
            {
                r.error = i.name + ": can't be kept aside, " + systemError();
                return r;
            }
            if (! go ("kept " + i.name))
                return cut();
        }
        else if (std::error_code e; fs::exists (fs::symlink_status (at (folder, i.name), e))) // (it came since the update was prepared)
        {
            r.error = i.name + ": a file is in the way";
            r.inTheWay = true;
            return r;
        }
    }
    r.file.clear();
    if (! writeFlushed (work / "swapping", "1\n"))
    {
        r.error = "swapping: " + systemError();
        return r;
    }
    r.unchanged = false;
    if (! go ("marked"))
        return cut();
    for (const auto& i : plan.items)
    {
        const auto to = at (folder, i.name);
        std::error_code e;
        fs::create_directories (to.parent_path(), e);
        if (! replaceWith (at (work / "new", i.name), to))
        {
            const auto why = i.name + ": " + systemError();
            const auto back = putBack (folder);
            r.error = why + (back.ok ? "" : "; not put back: " + back.error);
            r.file = i.name;
            r.unchanged = back.ok;
            return r;
        }
        if (! go ("replaced " + i.name))
            return cut();
    }
    r.ok = true;
    return r;
}

Outcome putBack (const fs::path& folder, const Step& step)
{
    Outcome r;
    const auto work = workFolder (folder);
    std::error_code e;
    Plan plan;
    if (! readPlan (folder, plan))
    {
        r.error = "plan.txt can't be read";
        r.unchanged = false;
        return r;
    }
    r.ok = true;
    // LYNX.exe first: from then on the program that starts is the old one again
    for (auto i = plan.items.rbegin(); i != plan.items.rend(); ++i)
    {
        const auto now = at (folder, i->name), kept = at (work / "old", i->name), copy = at (work / "back", i->name);
        if (! staysInside (folder, i->name))
        {
            r.ok = false, r.file = i->name, r.error = i->name + ": a link or a folder is in the way";
            continue;
        }
        if (! i->replaces)
        {
            if (fileSha256 (now) == i->sha256 && ! fs::remove (now, e)) // (only the file the update put there)
                r.ok = false, r.file = i->name, r.error = i->name + ": " + e.message();
        }
        else if (const auto old = fileSha256 (kept); old.empty())
            r.ok = false, r.file = i->name, r.error = i->name + ": its copy is gone";
        else if (fileSha256 (now) != old && (! copyFlushed (kept, copy) || ! replaceWith (copy, now)))
            r.ok = false, r.file = i->name, r.error = i->name + ": " + systemError();
        if (step && ! step ("put back " + i->name))
        {
            r.ok = false, r.error = "stopped by the test", r.unchanged = false;
            return r;
        }
    }
    r.unchanged = r.ok;
    if (r.ok)
        fs::remove (work / "swapping", e);
    return r;
}

State stateOf (const fs::path& folder)
{
    std::error_code e;
    const auto work = workFolder (folder);
    if (! fs::exists (work, e))
        return State::none;
    Plan plan;
    if (! fs::exists (work / "swapping", e) || ! readPlan (folder, plan))
        return State::prepared; // (the mark is written after the plan: without a plan nothing was replaced)
    return fileSha256 (folder / programName) == plan.items.back().sha256 ? State::finished : State::interrupted;
}

void clear (const fs::path& folder)
{
    std::error_code e;
    const auto work = workFolder (folder);
    fs::remove (work / "swapping", e); // (first: a cut here leaves only copies nobody needs)
    // (one by one: what can't go, such as the lock another process holds, keeps none of the others)
    for (const auto* name : { "plan.txt", "plan.txt.part", "new", "old", "back" })
        fs::remove_all (work / name, e);
    fs::remove (work / "lock", e);
    fs::remove (work, e);
}

Lock::Lock (const fs::path& folder)
{
    std::error_code e;
    fs::create_directory (workFolder (folder), e);
    const auto file = workFolder (folder) / "lock";
#if defined(_WIN32)
    SetFileAttributesW (workFolder (folder).c_str(), FILE_ATTRIBUTE_HIDDEN);
    handle = CreateFileW (file.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        handle = nullptr;
#else
    handle = ::open (file.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (handle >= 0 && ::flock (handle, LOCK_EX | LOCK_NB) != 0)
    {
        ::close (handle);
        handle = -1;
    }
#endif
}

Lock::~Lock()
{
#if defined(_WIN32)
    if (handle != nullptr)
        CloseHandle (handle);
#else
    if (handle >= 0)
        ::close (handle);
#endif
}

bool Lock::held() const noexcept
{
#if defined(_WIN32)
    return handle != nullptr;
#else
    return handle >= 0;
#endif
}

bool lockedByAnother (const fs::path& folder)
{
    std::error_code e;
    if (! fs::exists (workFolder (folder) / "lock", e))
        return false;
    return ! Lock (folder).held();
}
} // namespace lynx::portable
