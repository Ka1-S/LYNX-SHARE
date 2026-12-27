// Issue #441 (round 193d): the Windows portable zip updates in place (core/PortableUpdate.h). A folder like the real one, with
// the user's own files in it: the swap, a stop after every single step of it (as when the power goes), a file that can't be
// replaced, names in the zip that would leave the folder, and what is never touched.
#include "core/PortableUpdate.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>

#if ! defined(_WIN32)
 #include <unistd.h>
#endif

namespace portable193d
{
namespace fs = std::filesystem;
using Files = std::map<std::string, std::string>;

inline void write (const fs::path& file, const std::string& text)
{
    fs::create_directories (file.parent_path());
    std::ofstream (file, std::ios::binary) << text;
}
// every file of the folder with its text, .lynx-update aside
inline Files read (const fs::path& folder)
{
    Files out;
    for (const auto& e : fs::recursive_directory_iterator (folder))
        if (const auto name = e.path().lexically_relative (folder).generic_string(); e.is_regular_file() && name.rfind (".lynx-update", 0) != 0)
        {
            std::ifstream in (e.path(), std::ios::binary);
            out[name].assign (std::istreambuf_iterator<char> (in), {});
        }
    return out;
}
struct Folder
{
    fs::path path = fs::temp_directory_path() / ("lynx-portable193d-" + std::to_string (++count) + "-" + std::to_string ((unsigned long long) std::chrono::steady_clock::now().time_since_epoch().count()));
    static inline int count = 0;
    Folder() { fs::create_directories (path); }
    ~Folder() { std::error_code e; fs::remove_all (path, e); }
    // the old version, and what a user keeps beside it
    void old()
    {
        for (const auto& [n, t] : oldFiles())
            write (path / n, t);
    }
    static Files oldFiles()
    {
        return { { "LYNX.exe", "old program" }, { "onnxruntime.dll", "old onnx" }, { "LICENSE", "licence" }, { "THIRD_PARTY.md", "old list" },
                 { "licenses/a.txt", "a" }, { "licenses/b.txt", "old b" }, { "Demo.lynx", "the user's song in the demo" }, { "My song.lynx", "song" },
                 { "Plugins/mine.dll", "a plug-in" }, { "notes.txt", "notes" }, { "licenses/my note.txt", "mine" } };
    }
    static Files newFiles()
    {
        return { { "LYNX.exe", "new program" }, { "onnxruntime.dll", "new onnx" }, { "LICENSE", "licence" }, { "THIRD_PARTY.md", "new list" },
                 { "licenses/a.txt", "a" }, { "licenses/b.txt", "new b" }, { "licenses/c.txt", "c" }, { "PRIVACY.md", "privacy" }, { "Demo.lynx", "new demo" } };
    }
    static Files updated()
    {
        auto all = oldFiles();
        for (const auto& [n, t] : newFiles())
            if (n != "Demo.lynx")
                all[n] = t;
        return all;
    }
    std::vector<std::string> unpack (const Files& files) const
    {
        std::vector<std::string> names;
        for (const auto& [n, t] : files)
            names.push_back (n);
        names = lynx::portable::wanted (names, path);
        for (const auto& n : names)
            write (lynx::portable::workFolder (path) / "new" / n, files.at (n));
        return names;
    }
};
} // namespace portable193d

TEST (portable193d_names_in_the_zip)
{
    using lynx::portable::relativeName;
    std::string out;
    CHECK (relativeName ("LYNX-0.1.36-beta-windows-x64/LYNX.exe", out) && out == "LYNX.exe");
    CHECK (relativeName ("LYNX-0.1.36-beta-windows-x64/licenses/x y.txt", out) && out == "licenses/x y.txt");
    CHECK (relativeName ("top\\licenses\\x.txt", out) && out == "licenses/x.txt");
    CHECK (relativeName ("top/", out) && out.empty() && relativeName ("top/licenses/", out) && out.empty());
    for (const auto* bad : { "", "/", "/LYNX.exe", "LYNX.exe", "top/../LYNX.exe", "../top/LYNX.exe", "top/./x", "top//x", "C:/x", "top/C:/x", "top/x:stream", "top/licenses/../../x",
                             "top\\..\\x", "\\\\server\\share\\x", "top/x.", "top/x ", "top/.../x", "top/NUL", "top/con.txt", "top/licenses/com1.txt", "top/a*", "top/a\nb",
                             "top/.lynx-update/plan.txt", "top/.LYNX-update/x" })
        CHECK (! relativeName (bad, out));
    // the plan is read back the same, and refuses the same names and a cut end
    lynx::portable::Plan plan { "0.1.37", "0.1.36", { { "licenses/a.txt", std::string (64, 'a'), true }, { "LYNX.exe", std::string (64, 'b'), true } } }, back;
    const auto text = lynx::portable::formatPlan (plan);
    CHECK (lynx::portable::parsePlan (text, back) && back.version == "0.1.37" && back.from == "0.1.36" && back.items.size() == 2 && back.items[0].name == "licenses/a.txt" && back.items[0].replaces);
    CHECK (! lynx::portable::parsePlan (text.substr (0, text.size() - 4), back));
    auto evil = text;
    evil.replace (evil.find ("licenses/a.txt"), 14, "../../evil.txt");
    CHECK (! lynx::portable::parsePlan (evil, back));
}

TEST (portable193d_only_the_programs_files_change)
{
    using namespace portable193d;
    Folder f;
    f.old();
    const auto names = f.unpack (Folder::newFiles());
    CHECK (names.back() == "LYNX.exe" && std::find (names.begin(), names.end(), "Demo.lynx") == names.end());
    CHECK (lynx::portable::prepare (f.path, names, "2", "1").ok);
    CHECK (read (f.path) == Folder::oldFiles() && lynx::portable::stateOf (f.path) == lynx::portable::State::prepared);
    CHECK (lynx::portable::swapIn (f.path).ok);
    CHECK (read (f.path) == Folder::updated() && lynx::portable::stateOf (f.path) == lynx::portable::State::finished);
    // (a new version that doesn't start: the old one back, whole)
    CHECK (lynx::portable::putBack (f.path).ok && read (f.path) == Folder::oldFiles());
    lynx::portable::clear (f.path);
    CHECK (lynx::portable::stateOf (f.path) == lynx::portable::State::none && ! fs::exists (lynx::portable::workFolder (f.path)));

    // LYNX.exe on its own in a folder of other things: only it is replaced
    Folder bare;
    write (bare.path / "LYNX.exe", "old program"), write (bare.path / "LICENSE", "of another program"), write (bare.path / "photo.jpg", "x");
    const auto one = bare.unpack (Folder::newFiles());
    CHECK (one == (std::vector<std::string> { "LYNX.exe" }) && lynx::portable::prepare (bare.path, one, "2", "1").ok && lynx::portable::swapIn (bare.path).ok);
    CHECK (read (bare.path) == (Files { { "LYNX.exe", "new program" }, { "LICENSE", "of another program" }, { "photo.jpg", "x" } }));

    // a package with a new file whose name the user already has: nothing is changed, and it says which
    Folder own;
    own.old();
    write (own.path / "extra.dll", "the user's");
    auto more = Folder::newFiles();
    more["extra.dll"] = "the program's";
    const auto stopped = lynx::portable::prepare (own.path, own.unpack (more), "2", "1");
    CHECK (! stopped.ok && stopped.inTheWay && stopped.file == "extra.dll");
    auto was = Folder::oldFiles();
    was["extra.dll"] = "the user's";
    CHECK (read (own.path) == was);
}

TEST (portable193d_stopped_after_every_step)
{
    using namespace portable193d;
    using lynx::portable::State;
    int steps = 0;
    for (int stopAt = 1;; ++stopAt)
    {
        Folder f;
        f.old();
        CHECK (lynx::portable::prepare (f.path, f.unpack (Folder::newFiles()), "2", "1").ok);
        int at = 0;
        const auto r = lynx::portable::swapIn (f.path, [&] (const std::string&) { return ++at != stopAt; });
        if (r.ok)
        {
            steps = at;
            break;
        }
        const auto now = read (f.path);
        CHECK (now.count ("LYNX.exe") == 1 && (now.at ("LYNX.exe") == "old program" || now.at ("LYNX.exe") == "new program"));
        for (const auto& [n, t] : now) // (every file is whole: the old one or the new one)
            CHECK ((Folder::oldFiles().count (n) > 0 && Folder::oldFiles().at (n) == t) || Folder::updated().at (n) == t);
        // the next start
        const auto state = lynx::portable::stateOf (f.path);
        if (state == State::interrupted)
        {
            CHECK (now.at ("LYNX.exe") == "old program");
            // and that one may be cut off as well, anywhere
            for (int again = 1; again < 12; ++again)
            {
                int k = 0;
                if (lynx::portable::putBack (f.path, [&] (const std::string&) { return ++k != again; }).ok)
                    break;
                CHECK (lynx::portable::stateOf (f.path) == State::interrupted && read (f.path).at ("LYNX.exe") == "old program");
            }
            CHECK (read (f.path) == Folder::oldFiles());
        }
        else if (state == State::prepared)
            CHECK (now == Folder::oldFiles());
        else
            CHECK (state == State::finished && now == Folder::updated());
        lynx::portable::clear (f.path);
    }
    CHECK (steps == 11); // (4 copies kept, the mark, 6 files put in)
}

TEST (portable193d_a_new_file_was_damaged_or_the_plan_is_gone)
{
    using namespace portable193d;
    Folder f;
    f.old();
    CHECK (lynx::portable::prepare (f.path, f.unpack (Folder::newFiles()), "2", "1").ok);
    write (lynx::portable::workFolder (f.path) / "new" / "onnxruntime.dll", "new on");
    const auto r = lynx::portable::swapIn (f.path);
    CHECK (! r.ok && r.unchanged && r.file == "onnxruntime.dll" && read (f.path) == Folder::oldFiles());
    fs::remove (lynx::portable::workFolder (f.path) / "plan.txt");
    CHECK (! lynx::portable::swapIn (f.path).ok && read (f.path) == Folder::oldFiles() && lynx::portable::stateOf (f.path) == lynx::portable::State::prepared);
}

#if ! defined(_WIN32)
TEST (portable193d_a_file_that_cant_be_replaced)
{
    using namespace portable193d;
    if (::geteuid() == 0)
        return; // (root may write everywhere)
    Folder f;
    f.old();
    CHECK (lynx::portable::prepare (f.path, f.unpack (Folder::newFiles()), "2", "1").ok);
    fs::permissions (f.path / "licenses", fs::perms::owner_read | fs::perms::owner_exec); // (its files can't be renamed over)
    const auto r = lynx::portable::swapIn (f.path);
    fs::permissions (f.path / "licenses", fs::perms::owner_all);
    CHECK (! r.ok && r.file.rfind ("licenses/", 0) == 0 && r.unchanged);
    CHECK (read (f.path) == Folder::oldFiles() && lynx::portable::stateOf (f.path) == lynx::portable::State::prepared);
    // a link in the place of licenses/: nothing is written through it
    Folder g, elsewhere;
    g.old();
    fs::remove_all (g.path / "licenses");
    fs::create_directory_symlink (elsewhere.path, g.path / "licenses");
    const auto s = lynx::portable::prepare (g.path, g.unpack (Folder::newFiles()), "2", "1");
    CHECK (! s.ok && s.inTheWay && fs::is_empty (elsewhere.path));
    // clearing: a file of someone else's in there keeps its folder and nothing more
    write (lynx::portable::workFolder (f.path) / "theirs.txt", "x");
    lynx::portable::clear (f.path);
    CHECK (read (lynx::portable::workFolder (f.path)).size() == 1 && read (f.path) == Folder::oldFiles());
    // one update at a time
    lynx::portable::Lock lock (f.path);
    CHECK (lock.held() && lynx::portable::lockedByAnother (f.path) && ! lynx::portable::lockedByAnother (g.path));
}
#endif
