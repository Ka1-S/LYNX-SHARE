// Round 190wx (0.1.35 robustness batch 7, audit W5): a bad file or plugin never crashes, hangs, fills the disk or eats the
// RAM. The repro files of /mnt/e/lynx-work/190ww/CRASHES.md run in tools/fuzz/robust190wx.sh (capped); these are the
// core rules the fixes rest on, with small inputs made here.

#include "core/PluginScanPolicy.h"
#include "core/SafeLimits.h"
#include "core/Sfz.h"
#include "core/XmlLite.h"

TEST (robust190wx_json_depth_scan_ignores_strings)
{
    using namespace lynx::saferead;
    const std::string flat = R"({"a":[1,2,{"b":"[[[[[[[[[[[["}]})";
    CHECK (jsonNestingDepth (flat.data(), flat.size()) == 3);
    std::string deep (100000, '[');
    CHECK (jsonNestingDepth (deep.data(), deep.size()) > maxNesting); // (stops counting past the limit)
    const std::string escaped = R"(["\"[[[[", {"x": "\\"}])";
    CHECK (jsonNestingDepth (escaped.data(), escaped.size()) == 2);
}

TEST (robust190wx_damaged_mark_and_size_helpers)
{
    using namespace lynx::saferead;
    CHECK (isDamaged (damaged ("elements nested too deep")));
    CHECK (isDamaged ("Couldn't open x: " + damaged ("y")));
    CHECK (! isDamaged ("file not found"));
    std::uint64_t out = 0;
    CHECK (! mulOk<std::uint64_t> (1ull << 40, 1ull << 40, out));
    CHECK (mulOk<std::uint64_t> (1000, 1000, out) && out == 1000000);
    // a header claiming 2^32 items of 16 bytes in a 1 kB file: 64 fit
    CHECK (clampToFile (1ull << 32, 1024, 16) == 64);
    CHECK (clampToFile (10, 1024, 16) == 10);
    CHECK (clampToFile (1ull << 32, 1ull << 40, 1, 500) == 500);
}

TEST (robust190wx_xml_nesting_and_recursion_guard)
{
    // G-1 / L-8 class: 100,000 nested elements are refused as damaged, not walked by recursive readers
    std::string deep;
    for (int i = 0; i < 100000; ++i)
        deep += "<a>";
    lynx::xml::Document doc;
    std::string error;
    CHECK (! doc.parse (deep, &error));
    CHECK (lynx::saferead::isDamaged (error));
    // a real document nests far less than the limit
    std::string fine;
    for (int i = 0; i < 200; ++i)
        fine += "<a>";
    for (int i = 0; i < 200; ++i)
        fine += "</a>";
    lynx::xml::Document ok;
    CHECK (ok.parse (fine, &error));
    // the guard counts per thread and gives the depth back
    {
        lynx::saferead::RecursionGuard outer;
        CHECK (! outer.tooDeep());
    }
}

TEST (robust190wx_sfz_include_cycle_and_define_bomb_are_refused)
{
    using namespace lynx;
    // L-6 class: a file including itself ends, as damaged or with nothing read, never in a loop
    const auto self = [] (const std::string&) -> std::optional<std::string> { return std::string ("#include \"me.sfz\"\n<region> sample=a.wav\n"); };
    const auto cycle = sfz::parse ("#include \"me.sfz\"\n", self);
    CHECK (cycle.regions.size() < 1000);
    // a #define that doubles itself 40 times: refused at the output budget
    std::string bomb = "#define $A0 xx\n";
    for (int i = 1; i <= 40; ++i)
        bomb += "#define $A" + std::to_string (i) + " $A" + std::to_string (i - 1) + "$A" + std::to_string (i - 1) + "\n";
    bomb += "<region> sample=$A40.wav\n";
    const auto expanded = sfz::parse (bomb);
    CHECK (! expanded.damaged.empty());
    // an ordinary file still reads
    const auto plain = sfz::parse ("<group> lokey=1\n<region> sample=a.wav\n<region> sample=b.wav\n");
    CHECK (plain.damaged.empty() && plain.regions.size() == 2);
}

TEST (robust190wx_scan_waits_while_the_child_shows_a_window)
{
    using namespace lynx::scanpolicy;
    // C13: the parent sees the window itself (the child's report can be blocked by the plugin): never killed while it shows
    ChildWatch box;
    for (int t = 0; t <= 2 * busyCapMs; t += 500)
        box.windowSeen (t, true);
    CHECK (box.waitingForWindow());
    CHECK (! box.expired (2 * busyCapMs));
    // the user answered it at 10 min: the limits run again from then (sits still: stallMs later it ends)
    box.windowSeen (2 * busyCapMs + 500, false);
    CHECK (! box.waitingForWindow());
    CHECK (! box.expired (2 * busyCapMs + stallMs - 1));
    CHECK (box.expired (2 * busyCapMs + stallMs));
    // no window and no sign of work: the old 30 s rule
    ChildWatch quiet;
    quiet.windowSeen (500, false);
    CHECK (quiet.expired (baseTimeoutMs));
}

TEST (robust190wx_json_from_files_goes_through_safejson)
{
    // G-1 / L-8: juce::JSON::parse recurses once per level; files, the clipboard and the network are parsed through
    // engine/SafeJson.h, which refuses a text nested past saferead::maxNesting first. Only tests and checks may call it.
    namespace fs = std::filesystem;
    const auto src = fs::path (__FILE__).parent_path().parent_path() / "src";
    if (! fs::is_directory (src))
        return; // (the sources are not beside this build)
    std::vector<std::string> offenders;
    for (const auto& entry : fs::recursive_directory_iterator (src))
    {
        if (! entry.is_regular_file())
            continue;
        const auto name = entry.path().filename().string();
        const auto ext = entry.path().extension().string();
        if (ext != ".cpp" && ext != ".h" && ext != ".inc")
            continue;
        if (name == "SafeJson.h" || name == "Main.cpp" || name.find ("Check") != std::string::npos || name.find ("Shot") != std::string::npos
            || name.find ("Test.cpp") != std::string::npos)
            continue;
        std::ifstream in (entry.path());
        const std::string text ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        if (text.find ("juce::JSON::parse") != std::string::npos)
            offenders.push_back (name);
    }
    CHECK (offenders.empty());
    for (const auto& o : offenders)
        std::printf ("  juce::JSON::parse outside engine/SafeJson.h: %s\n", o.c_str());
}
