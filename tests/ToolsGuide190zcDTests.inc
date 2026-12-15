// Round 190zc-D (0.1.35 audit B5 + the Tools guide window rows): the instruments' and effects' "when" line per catalogue
// category and "where" line per layout (C-toolsGuide e03a99), the search-only words of a row (B-Live*: Live's device names
// find the "Live devices" row), and the toolbar / chord tool rows (C-toolbar e041f5, D-chordTools 30a3a9). The window
// itself (glyphs, the detail pane, dimmed chips) is checked by --round190zcDtest.

#include <set>

#include "core/ToolsGuide.h"
#include "core/ToolsGuideCatalog.h"

TEST (toolsguide190zcD_plugin_when_and_where)
{
    using namespace lynx::toolsguide;
    std::set<std::string> lines;
    for (const auto& c : catalog::categories)
    {
        const std::string when = pluginWhen (c.id, true);
        CHECK (! when.empty() && when.rfind ("Use it ", 0) == 0);
        CHECK (when == pluginWhen (c.id, false)); // (a category's line is the same for both kinds)
        lines.insert (when);
    }
    CHECK (lines.size() == std::size (catalog::categories)); // (one line of its own per category)
    CHECK (std::string (pluginWhen ("", true)) != pluginWhen ("", false));
    CHECK (std::string (pluginWhen ("no such category", true)) == pluginWhen ("", true));
    for (const auto s : { lynx::layoutstyle::Style::pattern, lynx::layoutstyle::Style::clipLaunch, lynx::layoutstyle::Style::simple })
        for (const auto generator : { true, false })
            CHECK (std::string (pluginWhere (generator, s)).rfind ("Where: ", 0) == 0);
    CHECK (std::string (pluginWhere (true, lynx::layoutstyle::Style::simple)) != pluginWhere (true, lynx::layoutstyle::Style::pattern));
}

TEST (toolsguide190zcD_keywords_and_new_rows)
{
    using namespace lynx::toolsguide;
    std::vector<Row> rows;
    Row live;
    live.id = "help.liveDevices";
    live.group = Group::help;
    live.name = live.english = "Live devices in an opened set";
    live.what = live.whatEnglish = "Opening a Live set turns each Live device into LYNX's own.";
    const auto* item = findItem ("help.liveDevices");
    CHECK (item != nullptr && std::string (item->keywords).find ("Auto Filter Legacy") != std::string::npos);
    live.keywords = item != nullptr ? item->keywords : "";
    rows.push_back (live);
    Row other;
    other.id = "fx.delay";
    other.group = Group::effects;
    other.name = other.english = "Delay";
    other.what = other.whatEnglish = "Echoes in time with the song.";
    rows.push_back (other);
    for (const auto* q : { "Shifter", "Auto Filter Legacy", "CC Control", "Resonators", "Erosion Legacy" })
    {
        const auto found = filter (rows, q, -1);
        CHECK (found.size() == 1 && found[0] == 0);
    }
    // (without its words the row is not found by a device name)
    rows[0].keywords.clear();
    CHECK (filter (rows, "Shifter", -1).empty());
    // (audit D-warp 76d548 / D-audioToMidi b6e0c0: a tempo read at half or double, and audio to MIDI, find their tools)
    for (const auto* id : { "tool.autoWarp", "tool.detectTempo", "win.analyseSample" })
    {
        const auto* i = findItem (id);
        CHECK (i != nullptr && std::string (i->keywords).find ("half tempo") != std::string::npos);
    }
    const auto* convert = findItem ("tool.convertToMidi");
    CHECK (convert != nullptr && std::string (convert->keywords).find ("audio to MIDI") != std::string::npos);

    for (const auto* id : { "tb.open", "tb.redo", "tb.recordOptions", "tb.songTime", "tb.songPosition", "tb.detectedChord" })
    {
        const auto* i = findItem (id);
        CHECK (i != nullptr && i->group == Group::toolbar && (i->layouts & pattern) != 0);
        CHECK (i != nullptr && std::string (i->target).rfind ("tip:", 0) == 0);
    }
    for (const auto* id : { "tool.chordStamp", "tool.chordHelper", "tool.chordLane" })
    {
        const auto* i = findItem (id);
        CHECK (i != nullptr && i->group == Group::editing && *i->when != 0);
    }
    CHECK (std::string (findItem ("tool.chordHelper")->open) == "action:pianoRoll.chordHelper");
}
