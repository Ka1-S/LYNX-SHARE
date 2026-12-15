// Round 190yq (0.1.35, audit batch B13 UI text / windows + B5 docs): FL's Picker panel › Show empty patterns
// (core/RackOps.h blankPattern), the Tools guide rows for the toolbar and the stretch / warp modes, and a lint that keeps
// LYNX's own lists on the shared row-hover helper (ui/RowHover.h).

#include "core/GeneratorPresets.h"
#include "core/RackOps.h"
#include "core/ToolsGuide.h"

#include <filesystem>
#include <fstream>

TEST (uitext190yq_blank_pattern_follows_fl_picker)
{
    using namespace lynx;
    Song s;
    s.patterns.resize (6);
    s.patterns[0].name = "Pattern 1";           // the current one: always listed
    s.patterns[1].name = "Pattern 2";           // empty, its number for a name: hidden (FL's "Pattern 9")
    s.patterns[2].name = "Zed";                 // empty, renamed: listed (FL keeps a renamed empty pattern)
    s.patterns[3].name = "";                    // empty, no name at all (an FL pattern): hidden
    s.patterns[4].name = "Pattern 5";
    s.patterns[4].colour = 0xff8040c0;          // empty, coloured: listed (FL's "BELL")
    s.patterns[5].name = "Pattern 6";
    Note n;
    s.patterns[5].notes.push_back (n);          // has a note: listed
    s.currentPattern = 0;
    CHECK (! blankPattern (s, 0));
    CHECK (blankPattern (s, 1));
    CHECK (! blankPattern (s, 2));
    CHECK (blankPattern (s, 3));
    CHECK (! blankPattern (s, 4));
    CHECK (! blankPattern (s, 5));
    s.currentPattern = 1; // the empty pattern being edited stays listed (FL, capture 190yq g09)
    CHECK (! blankPattern (s, 1));
    CHECK (blankPattern (s, 0));
    s.patterns[3].name = "Pattern 2b"; // not a plain number: a name of its own
    CHECK (! blankPattern (s, 3));
    s.patterns[0].markers.push_back ({}); // a pattern marker is content
    CHECK (! blankPattern (s, 0));
    CHECK (! blankPattern (s, -1) && ! blankPattern (s, 99));
}

TEST (uitext190yq_tools_guide_rows_for_toolbar_and_stretch_modes)
{
    using namespace lynx::toolsguide;
    // every toolbar button with a quick tip in MainComponent's toolbar now has a row (audit C-toolbar e041f5)
    for (const char* id : { "tb.stop", "tb.countIn", "tb.waitInput", "tb.blend", "tb.loopRecord", "tb.stepEdit", "tb.multilink", "tb.punch",
                            "tb.masterPitch", "tb.swing" })
    {
        const auto* item = findItem (id);
        CHECK (item != nullptr);
        if (item != nullptr)
        {
            CHECK (item->group == Group::toolbar);
            CHECK (std::string (item->target).rfind ("tip:", 0) == 0); // (Show me rings the button by its quick tip)
        }
    }
    int toolbarRows = 0;
    for (const auto& i : items())
        toolbarRows += i.group == Group::toolbar ? 1 : 0;
    CHECK (toolbarRows >= 25);
    // the stretch / warp modes (ledger E-timeStretch dceda5): one row per layout that lists them
    const auto* stretch = findItem ("help.stretchModes");
    const auto* warp = findItem ("help.warpModes");
    CHECK (stretch != nullptr && warp != nullptr);
    if (stretch != nullptr && warp != nullptr)
    {
        CHECK (stretch->layouts == pattern && warp->layouts == clipLaunch);
        CHECK (std::string (stretch->what).find ("Drums / transients") != std::string::npos);
        CHECK (std::string (warp->what).find ("Complex Pro") != std::string::npos);
    }
}

TEST (uitext190yq_custom_lists_use_the_row_hover_helper)
{
    // audit K-feedback 2456cc: LYNX's own lists light the row under the mouse through one helper. A list that is added here
    // must keep using it (History and the Command palette have their own copy from before, rounds 190wt / 190yl).
    namespace fs = std::filesystem;
    auto src = fs::path ("src");
    if (! fs::is_directory (src))
        src = fs::path (__FILE__).parent_path().parent_path() / "src";
    CHECK (fs::is_directory (src));
    if (! fs::is_directory (src))
        return;
    for (const char* file : { "ui/ShortcutManager.cpp", "ui/ToolsGuide.cpp", "ui/PluginManager.cpp", "ui/PluginMonitorWindow.cpp", "ui/TrackerComponent.cpp" /* round 190yv */ })
    {
        std::ifstream in (src / file);
        const std::string text ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        CHECK (text.find ("#include \"ui/RowHover.h\"") != std::string::npos);
        CHECK (text.find ("rowHover.attach") != std::string::npos);
        CHECK (text.find ("rowHover.row()") != std::string::npos);
    }
    for (const char* file : { "ui/HistoryPanel.cpp", "ui/ActionSearch.cpp" })
    {
        std::ifstream in (src / file);
        const std::string text ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        CHECK (text.find ("hoverRow") != std::string::npos);
    }
}

TEST (uitext190yq_generator_spare_state_flip_keeps_the_channel)
{
    // ledger C-pluginWrapper b68312: the channel window's Store / Flip with spare state (ui/ChannelSettings.cpp
    // ChannelPresetBar::flipSpare) swap the generator's sound through genpresets; the channel's name and own settings stay
    using namespace lynx;
    ChannelDef c;
    c.instrument = InstrumentKind::synth;
    c.name = "Lead";
    c.volume = 0.42f;
    c.mixerTrack = 5;
    c.synth.cutoff = 900.0f;
    const genpresets::Preset spare { c.name, c.instrument, genpresets::soundOf (c) }; // Store
    c.synth.cutoff = 6000.0f;
    c.synth.attack = 0.2f;
    auto stored = spare;
    stored.name = c.name;
    const auto flipped = genpresets::withPreset (c, stored); // Flip
    CHECK (flipped.has_value());
    if (flipped)
    {
        CHECK (flipped->synth.cutoff == 900.0f && flipped->synth.attack == 0.005f);
        CHECK (flipped->name == "Lead" && flipped->volume == 0.42f && flipped->mixerTrack == 5);
        CHECK (genpresets::sameSound (*flipped, spare.sound));
    }
    genpresets::Preset other = spare;
    other.kind = InstrumentKind::sampler; // a spare of another generator never lands
    CHECK (! genpresets::withPreset (c, other).has_value());
}
