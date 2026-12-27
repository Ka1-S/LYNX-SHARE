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
