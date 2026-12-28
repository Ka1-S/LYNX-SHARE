// Round 192b: the Plugin database's files are written whole or not at all, and an empty entry that an earlier LYNX left
// (killed in the middle of a write, or a full disk) is written again instead of counting as an entry the user deleted.
// (included after PluginDb190baTests.inc: its TempRoot and plugins)

#if ! defined(_WIN32)
 #include <csignal>
 #include <sys/resource.h>
#endif

namespace plugindb192b
{
using namespace plugindb190ba;
struct Killed {};
// `work` with LYNX killed in the middle of its n-th write (what is on the disk stays as it is at that moment)
template <typename Work>
inline bool killedInWrite (int n, Work&& work)
{
    lynx::plugindb::inWriteForTest() = [n]() mutable {
        if (--n == 0)
            throw Killed();
    };
    bool killed = false;
    try
    {
        work();
    }
    catch (const Killed&)
    {
        killed = true;
    }
    lynx::plugindb::inWriteForTest() = nullptr;
    return killed;
}
inline void emptyFile (const fs::path& p) { std::ofstream out (p, std::ios::binary | std::ios::trunc); }
// Maximus in the user's folder "Mine", named "My Max"
inline lynx::plugindb::State mine (const TempRoot& t)
{
    lynx::plugindb::State state;
    lynx::plugindb::refresh (t.root, plugins(), state);
    state.folders.effects.insert ("Mine");
    state.folders.of["lynx:fx:Maximus"] = "Mine";
    state.names["lynx:fx:Maximus"] = "My Max";
    lynx::plugindb::apply (t.root, plugins(), state);
    lynx::plugindb::refresh (t.root, plugins(), state);
    return state;
}
inline bool maximusThere (const lynx::plugindb::State& s, const std::string& name)
{
    const auto of = s.folders.of.find ("lynx:fx:Maximus");
    const auto shown = s.names.find ("lynx:fx:Maximus");
    return s.folders.hidden.empty() && of != s.folders.of.end() && of->second == "Mine" && shown != s.names.end() && shown->second == name;
}
} // namespace plugindb192b

TEST (plugindb192b_killed_in_a_write_loses_nothing)
{
    using namespace plugindb192b;
    { // another letter case of the name: the same file is written again
        TempRoot t;
        auto state = mine (t);
        CHECK (maximusThere (state, "My Max"));
        state.names["lynx:fx:Maximus"] = "MY MAX";
        CHECK (killedInWrite (1, [&] { lynx::plugindb::apply (t.root, plugins(), state); }));
        lynx::plugindb::forgetSession (t.root);
        lynx::plugindb::refresh (t.root, plugins(), state);
        CHECK (maximusThere (state, "MY MAX") || maximusThere (state, "My Max"));
    }
    { // a move into a folder where the file name is taken
        TempRoot t;
        auto state = mine (t);
        fs::create_directories (t.fx ("Other"));
        fs::copy_file (u8 (t.root) / "Installed/Effects/VST3/Pro-Q 3.lynxplugin", t.fx ("Other/My Max.lynxplugin"));
        lynx::plugindb::refresh (t.root, plugins(), state);
        state.folders.of["lynx:fx:Maximus"] = "Other";
        CHECK (killedInWrite (1, [&] { lynx::plugindb::apply (t.root, plugins(), state); }));
        lynx::plugindb::forgetSession (t.root);
        lynx::plugindb::refresh (t.root, plugins(), state);
        CHECK (state.folders.hidden.empty() && state.folders.of.count ("lynx:fx:Maximus") == 1);
        CHECK (state.names.count ("lynx:fx:Maximus") == 1 && state.names["lynx:fx:Maximus"] == "My Max");
    }
    { // the list of what LYNX has seen: a plugin the user deleted stays out
        TempRoot t;
        auto state = mine (t);
        fs::remove (t.fx ("LYNX SHARE/Facet EQ.lynxplugin"));
        lynx::plugindb::refresh (t.root, plugins(), state);
        CHECK (state.folders.hidden.count ("lynx:fx:Facet EQ") == 1);
        auto more = plugins();
        more.push_back ({ "lynx:fx:New One", "New One", "LYNX", false, true, "LYNX SHARE" });
        CHECK (killedInWrite (2, [&] { lynx::plugindb::refresh (t.root, more, state); })); // (1 = its entry, 2 = the list)
        lynx::plugindb::forgetSession (t.root);
        lynx::plugindb::refresh (t.root, more, state);
        CHECK (state.folders.hidden == (std::set<std::string> { "lynx:fx:Facet EQ" }));
        CHECK (t.has (t.fx ("LYNX SHARE/New One.lynxplugin")) && ! t.has (t.fx ("LYNX SHARE/Facet EQ.lynxplugin")));
    }
}

#if ! defined(_WIN32)
TEST (plugindb192b_a_full_disk_loses_nothing)
{
    using namespace plugindb192b;
    TempRoot t;
    auto state = mine (t);
    state.names["lynx:fx:Maximus"] = "Second name";
    struct rlimit before {};
    getrlimit (RLIMIT_FSIZE, &before);
    auto none = before;
    none.rlim_cur = 0;
    std::fflush (nullptr);
    auto* const handler = std::signal (SIGXFSZ, SIG_IGN);
    setrlimit (RLIMIT_FSIZE, &none); // (no file takes a byte)
    lynx::plugindb::apply (t.root, plugins(), state);
    setrlimit (RLIMIT_FSIZE, &before);
    std::signal (SIGXFSZ, handler);
    lynx::plugindb::forgetSession (t.root);
    lynx::plugindb::refresh (t.root, plugins(), state);
    CHECK (maximusThere (state, "My Max")); // (as it was: the change did not fit)
}
#endif

TEST (plugindb192b_an_empty_entry_of_an_earlier_lynx_comes_back)
{
    using namespace plugindb192b;
    TempRoot t;
    auto state = mine (t);
    fs::create_directories (t.fx ("Third"));
    fs::copy_file (u8 (t.root) / "Installed/Effects/VST3/Pro-Q 3.lynxplugin", t.fx ("Third/Pro-Q 3.lynxplugin"));
    fs::remove (t.fx ("LYNX SHARE/Facet EQ.lynxplugin")); // (this one the user deleted)
    lynx::plugindb::refresh (t.root, plugins(), state);
    CHECK (state.folders.of.at ("VST3-ProQ-1234") == "Third");

    emptyFile (t.fx ("Mine/My Max.lynxplugin"));
    emptyFile (t.fx ("Dynamics/Fruity Limiter.lynxplugin"));
    emptyFile (t.fx ("Third/Pro-Q 3.lynxplugin"));
    emptyFile (t.fx ("Third/Nobody knows.lynxplugin"));
    // what an earlier LYNX made of it: the built-in ones hidden, their folder forgotten (the names are kept)
    auto lost = state;
    lost.folders.hidden = { "lynx:fx:Facet EQ", "lynx:fx:Maximus", "lynx:fx:Fruity Limiter" };
    lost.folders.of.erase ("lynx:fx:Maximus");
    for (auto s : { state, lost })
    {
        lynx::plugindb::forgetSession (t.root);
        lynx::plugindb::refresh (t.root, plugins(), s);
        CHECK (s.folders.hidden == (std::set<std::string> { "lynx:fx:Facet EQ" }));
        CHECK (s.folders.of.count ("lynx:fx:Maximus") == 1 && s.folders.of["lynx:fx:Maximus"] == "Mine");
        CHECK (s.names.count ("lynx:fx:Maximus") == 1 && s.names["lynx:fx:Maximus"] == "My Max");
        CHECK (s.folders.of.count ("VST3-ProQ-1234") == 1 && s.folders.of["VST3-ProQ-1234"] == "Third"); // (two plugins have this name: the one that was here)
        CHECK (s.names.count ("lynx:fx:Fruity Limiter") == 0 && fs::file_size (t.fx ("Third/Nobody knows.lynxplugin")) == 0);
        emptyFile (t.fx ("Mine/My Max.lynxplugin"));
        emptyFile (t.fx ("Dynamics/Fruity Limiter.lynxplugin"));
    }
}

// Round 192b: a first start writes an entry per plugin while the user's project opens. The entries wait until the project is there, for five seconds at most.
TEST (plugindb192b_a_first_starts_entries_wait_while_a_project_opens)
{
    using namespace plugindb192b;
    TempRoot t;
    lynx::plugindb::State state;
    const auto entry = t.fx ("LYNX SHARE/Facet EQ.lynxplugin");
    std::thread writer;
    std::atomic<bool> done { false };
    {
        const lynx::plugindb::HoldWrites opening;
        writer = std::thread ([&] {
            lynx::plugindb::refresh (t.root, plugins(), state);
            done = true;
        });
        std::this_thread::sleep_for (std::chrono::milliseconds (300));
        CHECK (! done && ! fs::exists (entry));
    }
    const auto released = std::chrono::steady_clock::now();
    writer.join();
    CHECK (std::chrono::steady_clock::now() - released < std::chrono::seconds (3));
    CHECK (done && fs::exists (entry));
    // a new entry goes straight to its place: no second file is made for it (each cost Windows a scan and a rename)
    TempRoot second;
    lynx::plugindb::State other;
    int beside = 0;
    lynx::plugindb::inWriteForTest() = [&] {
        for (const auto* folder : { "Effects", "Generators", "Installed" })
            if (std::error_code ec; fs::is_directory (u8 (second.root) / folder, ec))
                for (const auto& f : fs::recursive_directory_iterator (u8 (second.root) / folder))
                    beside += f.path().extension() == ".lynxpart";
    };
    const auto before = lynx::plugindb::written().files;
    lynx::plugindb::refresh (second.root, plugins(), other);
    lynx::plugindb::inWriteForTest() = nullptr;
    CHECK (beside == 0);
    CHECK (lynx::plugindb::written().files >= before + 4 + 7); // (4 built-in ones in the tree, all 7 under Installed)
}

#if ! defined(_WIN32)
TEST (plugindb192b_killed_while_a_first_start_makes_the_entries)
{
    using namespace plugindb192b;
    for (const int n : { 1, 2, 3, 4 }) // (the n-th file of all is cut off: what is there is empty)
    {
        TempRoot t;
        lynx::plugindb::State state;
        killedInWrite (n, [&] { lynx::plugindb::refresh (t.root, plugins(), state); });
        lynx::plugindb::forgetSession (t.root);
        lynx::plugindb::State again;
        lynx::plugindb::refresh (t.root, plugins(), again);
        CHECK (again.folders.hidden.empty());
        for (const auto& p : plugins())
            if (p.builtin)
            {
                bool there = false;
                for (const auto& f : fs::recursive_directory_iterator (u8 (t.root) / (p.instrument ? "Generators" : "Effects")))
                    there = there || (f.is_regular_file() && fs::file_size (f.path()) > 0 && f.path().stem().string().find (p.name) == 0);
                CHECK (there);
            }
    }
}
#endif

// Round 192b: what is left of an entry whose writing was cut off is not always empty. Cut at each byte: the plugin stays where it was, under its name, and
// the file is whole again; the rest of the tree is not touched.
TEST (plugindb192b_an_entry_cut_at_any_byte_comes_back)
{
    using namespace plugindb192b;
    const auto text = [] (const fs::path& p) {
        std::ifstream in (p, std::ios::binary);
        return std::string (std::istreambuf_iterator<char> (in), {});
    };
    TempRoot t;
    const auto kept = mine (t); // (Maximus in "Mine" as "My Max")
    const auto files = { t.fx ("Mine/My Max.lynxplugin"), t.fx ("LYNX SHARE/Facet EQ.lynxplugin"), t.gen ("Synth classic/Sytrus.lynxplugin") };
    int wrong = 0, tried = 0;
    for (const auto& file : files)
    {
        const auto whole = text (file);
        CHECK (whole.size() > 60);
        for (std::size_t n = 0; n + 1 < whole.size(); ++n)
            for (const bool zeros : { false, true }) // (a power cut: the length is right, the rest is zeros)
            {
                if (zeros && n % 7 != 0)
                    continue;
                {
                    std::ofstream out (file, std::ios::binary | std::ios::trunc);
                    out << whole.substr (0, n) << std::string (zeros ? whole.size() - n : 0, '\0');
                }
                fs::last_write_time (file, fs::file_time_type::clock::now() - std::chrono::seconds (++tried)); // (not the tick it was read in)
                lynx::plugindb::forgetSession (t.root);
                auto state = kept;
                lynx::plugindb::refresh (t.root, plugins(), state);
                wrong += ! (state == kept) || text (file) != whole;
            }
    }
    CHECK (tried > 200 && wrong == 0); // (only the very last line break may be missing: nothing is lost then)
    // an entry an earlier LYNX wrote has no last line: it is read as it is, and stays as it is
    const auto file = t.fx ("LYNX SHARE/Facet EQ.lynxplugin");
    const std::string old = "LYNX plugin 1\nkey=lynx:fx:Facet EQ\nname=Facet EQ\nformat=LYNX\nkind=effect\nfile=Facet EQ\n";
    const auto installed = u8 (t.root) / "Installed/Effects/LYNX/Facet EQ.lynxplugin";
    for (const auto& f : { file, installed })
        std::ofstream (f, std::ios::binary | std::ios::trunc) << old;
    fs::remove (u8 (t.root) / "installed.index");
    lynx::plugindb::forgetSession (t.root);
    auto state = kept;
    lynx::plugindb::refresh (t.root, plugins(), state);
    CHECK (state == kept && text (file) == old && text (installed) == old);
    // one of those cut off before its key comes back too; a file that is none of LYNX's own is left alone
    for (const std::string& part : { old.substr (0, 5), old.substr (0, 14), old.substr (0, 17), std::string ("not an entry") })
    {
        std::ofstream (file, std::ios::binary | std::ios::trunc) << part;
        lynx::plugindb::forgetSession (t.root);
        state = kept;
        lynx::plugindb::refresh (t.root, plugins(), state);
        const auto ours = part[0] == 'L';
        CHECK ((state == kept) == ours && (text (file) == part) == ! ours);
    }
}

// Round 192b: LYNX ends while a project still opens: the entries do not wait for the open then
TEST (plugindb192b_a_quit_does_not_wait_for_an_open)
{
    using namespace plugindb192b;
    TempRoot t;
    lynx::plugindb::State state;
    const lynx::plugindb::HoldWrites opening;
    std::thread writer ([&] { lynx::plugindb::refresh (t.root, plugins(), state); });
    std::this_thread::sleep_for (std::chrono::milliseconds (200));
    const auto quit = std::chrono::steady_clock::now();
    lynx::plugindb::neverWait (true);
    writer.join();
    lynx::plugindb::neverWait (false);
    CHECK (std::chrono::steady_clock::now() - quit < std::chrono::seconds (2)); // (else five seconds from the open's begin)
}

// Two LYNX windows make the same new entry at the same moment, and theirs is longer (another plugin of that name): one of the two, whole, no mixture
TEST (plugindb192b_two_windows_make_the_same_entry)
{
    using namespace plugindb192b;
    TempRoot t;
    auto theirs = plugins();
    for (auto& p : theirs)
        p.key += " as another window has it, which is longer";
    lynx::plugindb::State state, other;
    fs::path file;
    std::string ours, whole;
    const auto text = [&file] {
        std::ifstream in (file, std::ios::binary);
        return std::string (std::istreambuf_iterator<char> (in), {});
    };
    bool inside = false;
    lynx::plugindb::inWriteForTest() = [&] { // (the other window, while this one has the file open)
        if (std::exchange (inside, true))
            return;
        for (const auto& f : fs::recursive_directory_iterator (u8 (t.root)))
            if (f.path().extension() == ".lynxplugin")
                file = f.path();
        CHECK (! file.empty() && text().empty()); // (made, nothing in it yet)
        lynx::plugindb::refresh (t.root, theirs, other);
        whole = text();
    };
    lynx::plugindb::refresh (t.root, plugins(), state);
    lynx::plugindb::inWriteForTest() = nullptr;
    lynx::plugindb::Entry entry;
    CHECK (whole.size() > 60 && lynx::plugindb::parseEntry (text(), entry));
    CHECK (text() == lynx::plugindb::formatEntry (entry));
}
