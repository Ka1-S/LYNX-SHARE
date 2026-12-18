// Round 190vg (0.1.34 block D): the Tools guide's rows, tour, state, targets and search (core/ToolsGuide.h) and the built-in
// plugins' words generated from the site catalogue (core/ToolsGuideCatalog.h, tools/gen_tools_guide.py). The app check
// (--round190vgtest, --selftest "round190vg") runs Show me and the tour on a real main window in the three layouts.

#include <set>

#include "core/PluginHelp.h"
#include "core/ToolsGuide.h"
#include "core/ToolsGuideCatalog.h"

TEST (toolsguide190vg_rows_and_tour)
{
    using namespace lynx::toolsguide;
    std::set<std::string> ids;
    for (const auto& i : items())
    {
        CHECK (ids.insert (i.id).second); // (unique ids)
        CHECK (*i.name != 0 && *i.what != 0 && i.layouts != 0 && (i.layouts & ~(unsigned) every) == 0);
        CHECK (! parseTarget (i.target).empty());
        CHECK (std::string (i.open).empty() || std::string (i.open).rfind ("panel:", 0) == 0 || std::string (i.open).rfind ("action:", 0) == 0
               || std::string (i.open).rfind ("window:", 0) == 0);
        // round 190yn: a "window:" open is one the host knows (ui/MainToolsGuide.cpp), and the row rings that window
        if (std::string (i.open).rfind ("window:", 0) == 0)
        {
            static const std::set<std::string> hostWindows { "window:lyrics", "window:customize", "window:plugin-manager", "window:plugin-monitor",
                                                             "window:new-project" };
            CHECK (hostWindows.count (i.open) == 1);
            CHECK (std::string (i.target).rfind (i.open, 0) == 0);
        }
        if (std::string (i.action).size() > 0)
            CHECK (lynx::keys::findAction (i.action) != nullptr); // (the keys shown come from the key map)
        if (std::string (i.open).rfind ("action:", 0) == 0)
            CHECK (lynx::keys::findAction (std::string (i.open).substr (7)) != nullptr);
    }
    for (const auto s : { lynx::layoutstyle::Style::pattern, lynx::layoutstyle::Style::clipLaunch, lynx::layoutstyle::Style::simple })
    {
        const auto stops = tourStops (s);
        CHECK (stops.size() == (s == lynx::layoutstyle::Style::simple ? 6u : 7u)); // (round 191d, A15d: + the first step in a new song)
        for (const auto& id : stops)
        {
            const auto* i = findItem (id);
            CHECK (i != nullptr);
            CHECK (i != nullptr && (i->layouts & layoutBit (s)) != 0);
        }
    }
    CHECK (lynx::keys::findAction ("help.toolsGuide") != nullptr && lynx::keys::findAction ("help.toolsGuide")->defaults.empty());
}

TEST (toolsguide190vg_state_and_targets)
{
    using namespace lynx::toolsguide;
    State s;
    CHECK (shouldOffer (s));
    CHECK (parse (serialize (s)) == s);
    s.tourOffered = true;
    CHECK (! shouldOffer (s));
    CHECK (parse (serialize (s)) == s);
    s.tourDone = true;
    CHECK (parse (serialize (s)) == s);
    CHECK (! shouldOffer (parse ("tourDone=1\r\n")));
    CHECK (shouldOffer (parse ("garbage\nother=1\n")));

    const auto t = parseTarget ("tip:Plugin picker|in:pianoRoll/tip:Draw|id:mixer.slots|bogus|panel:|window:tracker|in:noslash");
    CHECK (t.size() == 4);
    CHECK (t[0].kind == "tip" && t[0].value == "Plugin picker" && t[0].scope.empty());
    CHECK (t[1].kind == "tip" && t[1].value == "Draw" && t[1].scope == "pianoRoll");
    CHECK (t[2].kind == "id" && t[2].value == "mixer.slots");
    CHECK (t[3].kind == "window" && t[3].value == "tracker");
}

TEST (toolsguide190vg_search)
{
    using namespace lynx::toolsguide;
    std::vector<Row> rows;
    const auto row = [&rows] (const char* id, Group g, const char* name, const char* what, const char* category = "") {
        Row r;
        r.id = id;
        r.group = g;
        r.name = r.english = name;
        r.what = r.whatEnglish = what;
        r.category = category;
        rows.push_back (r);
    };
    row ("win.mixer", Group::windows, "Mixer", "Inserts with effect slots and faders");
    row ("tb.metronome", Group::toolbar, "Metronome", "A click on every beat");
    row ("fx.atrium", Group::effects, "Atrium", "Room and chamber reverb", "Reverb");
    row ("fx.edison", Group::effects, "Edison", "Audio recorder and editor", "Routing");
    row ("gen.sakura", Group::instruments, "Sakura", "Physical-modelling string synth", "Synths");
    CHECK (filter (rows, "", -1).size() == rows.size());
    CHECK (filter (rows, "", -1).front() == 0); // (list order for an empty query)
    CHECK (filter (rows, "", (int) Group::effects).size() == 2);
    const auto reverb = filter (rows, "reverb", -1); // (found by its words and its category, not only its name)
    CHECK (reverb.size() == 1 && rows[(std::size_t) reverb.front()].id == "fx.atrium");
    const auto loose = filter (rows, "mtrnm", -1);
    CHECK (loose.size() == 1 && rows[(std::size_t) loose.front()].id == "tb.metronome");
    CHECK (filter (rows, "MIXER", -1).size() == 1);
    CHECK (filter (rows, "zzqq", -1).empty());
    CHECK (filter (rows, "synth", (int) Group::effects).empty());
}

TEST (toolsguide190vg_catalogue)
{
    using namespace lynx::toolsguide;
    std::set<std::string> cats, ids;
    for (const auto& c : catalog::categories)
        cats.insert (c.id);
    int n = 0, otherIds = 0;
    for (const auto& p : catalog::plugins)
    {
        ++n;
        CHECK (ids.insert (p.id).second);
        CHECK (cats.count (p.category) == 1);
        CHECK (std::string (p.what).size() > 10);
        // the id is core/PluginHelp.h's page id of the name: the guide finds a plugin's words from its name (the site keeps one
        // second entry under another id: "fx-frequency-shifter-2", LYNX's own Frequency shifter beside FL's)
        const auto gen = std::string (p.id).rfind ("gen-", 0) == 0;
        if (std::string (p.id) != std::string (gen ? "gen-" : "fx-") + lynx::pluginhelp::slug (p.name))
            ++otherIds;
    }
    CHECK (n >= 200);
    CHECK (otherIds <= 1);
}
