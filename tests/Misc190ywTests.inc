// Round 190yw (0.1.35 audit leftovers, sub-round c): the pure parts.
#include "core/MissingFiles.h"
#include "core/Preferences.h"

TEST (misc190yw_missing_names_text_lists_samples_then_plugins_once)
{
    using namespace lynx;
    std::vector<MissingFile> files (4);
    files[0].path = "C:\\Samples\\Drums\\kick.wav";
    files[1].path = "/home/me/snare.wav";
    files[2].path = "D:\\Old\\found.wav";
    files[2].found = "E:\\New\\found.wav"; // (found on this PC: not missing any more)
    files[3].path = "E:\\Other\\kick.wav";  // (the same name again: once)
    files[3].skipped = true;
    std::vector<MissingPlugin> plugins (2);
    plugins[0].name = "Serum";
    plugins[1].name = "Massive X";
    CHECK (missingNamesText (files, plugins) == "kick.wav\nsnare.wav\nSerum\nMassive X\n");
    CHECK (missingNamesText ({}, {}).empty());
}

TEST (misc190yw_backup_before_an_edit_follows_fl_levels)
{
    using namespace lynx;
    using prefs::EditBackup;
    // "Never": nothing, risky or not
    CHECK (prefs::editBackup (0, false, false, false, false) == EditBackup::none);
    CHECK (prefs::editBackup (0, true, true, false, false) == EditBackup::none);
    // a plain level: a deletion backs up (postponed while playing), a risky edit does not
    CHECK (prefs::editBackup (2, false, false, false, false) == EditBackup::now);
    CHECK (prefs::editBackup (2, false, false, true, false) == EditBackup::postpone);
    CHECK (prefs::editBackup (2, false, true, false, false) == EditBackup::none);
    // FL's "& before risky operations" levels: both, even while playing; never in the middle of a recording
    CHECK (prefs::editBackup (5, true, true, true, false) == EditBackup::now);
    CHECK (prefs::editBackup (1, true, false, true, false) == EditBackup::now);
    CHECK (prefs::editBackup (1, true, true, true, true) == EditBackup::postpone);
}

#include "core/Lv2Path.h"

TEST (misc190yw_lv2_manifest_names_each_plugin_and_its_binary)
{
    using namespace lynx;
    const std::string ttl = "@prefix lv2:  <http://lv2plug.in/ns/lv2core#> .\n"
                            "@prefix rdfs: <http://www.w3.org/2000/01/rdf-schema#> .\n"
                            "PREFIX ex: <http://example.org/plugins/>\n"
                            "# a comment with <not an IRI> and \"quotes\"\n"
                            "<http://example.org/amp>\n"
                            "    a lv2:Plugin ;\n"
                            "    lv2:binary <amp%20x.so> ;\n"
                            "    rdfs:seeAlso <amp.ttl> .\n"
                            "ex:synth a lv2:Plugin, lv2:InstrumentPlugin ; rdfs:label \"Synth; with. dots\"@en ; lv2:binary <synth.so> .\n"
                            "<http://example.org/ui> a <http://lv2plug.in/ns/extensions/ui#X11UI> ; lv2:binary <ui.so> .\n"
                            "ex:noBinary a lv2:Plugin ; lv2:port [ a lv2:InputPort ; lv2:index 0 ] .\n";
    const auto plugins = lv2path::manifestPlugins (ttl);
    CHECK (plugins.size() == 3);
    if (plugins.size() == 3)
    {
        CHECK (plugins[0].uri == "http://example.org/amp");
        CHECK (plugins[0].binary == "amp%20x.so");
        CHECK (plugins[1].uri == "http://example.org/plugins/synth");
        CHECK (plugins[1].binary == "synth.so");
        CHECK (plugins[2].uri == "http://example.org/plugins/noBinary");
        CHECK (plugins[2].binary.empty());
    }
    CHECK (lv2path::manifestPlugins ("").empty());
    CHECK (lv2path::manifestPlugins ("<broken").empty());
}

#include "core/InputExtras.h"
#include "core/ExtrasDefaults.h"

TEST (misc190yw_map_modes_and_typing_velocity_extras)
{
    using namespace lynx;
    // the map modes: Clip-launch always, Pattern with the extra, Simple never
    CHECK (inputextras::mapModesAllowed (true, false, false));
    CHECK (! inputextras::mapModesAllowed (false, true, false));
    CHECK (inputextras::mapModesAllowed (false, true, true));
    CHECK (! inputextras::mapModesAllowed (false, false, true));
    // Live's computer keyboard velocity: C / V step 20, kept in 1..127
    CHECK (inputextras::velocityKeyStep ('C') == -1 && inputextras::velocityKeyStep ('V') == 1 && inputextras::velocityKeyStep ('X') == 0);
    CHECK (inputextras::stepTypingVelocity (inputextras::defaultTypingVelocity, 1) == 120);
    CHECK (inputextras::stepTypingVelocity (120, 1) == 127);
    CHECK (inputextras::stepTypingVelocity (127, 1) == 127);
    CHECK (inputextras::stepTypingVelocity (100, -1) == 80);
    CHECK (inputextras::stepTypingVelocity (20, -1) == 1);
    CHECK (inputextras::stepTypingVelocity (1, -1) == 1);
    // LYNX extras, off in FL-exact, their variables start as their defaults: MIDI Map Mode on (round 193a, #497), the ones that take
    // keys from FL's off
    CHECK (extras::defaultOn ("midi.mapModesPattern") && ! extras::flExactOn ("midi.mapModesPattern") && inputextras::mapModesInPattern);
    CHECK (! extras::defaultOn ("midi.keyMapPattern") && ! extras::flExactOn ("midi.keyMapPattern") && ! inputextras::keyMapInPattern);
    CHECK (! extras::defaultOn ("typing.velocityKeys") && ! extras::flExactOn ("typing.velocityKeys") && ! inputextras::velocityKeys);
    bool mapListed = false, keyMapListed = false, velocityListed = false;
    for (const auto& item : extras::items)
    {
        mapListed = mapListed || (item.id == "midi.mapModesPattern" && extras::uiKeyOf (item) == "mapModesPattern");
        keyMapListed = keyMapListed || (item.id == "midi.keyMapPattern" && extras::uiKeyOf (item) == "keyMapPattern");
        velocityListed = velocityListed || (item.id == "typing.velocityKeys" && extras::uiKeyOf (item) == "typingVelocityKeys");
    }
    CHECK (mapListed && keyMapListed && velocityListed);
}

// J-undo (the coordinator's decision): FL's Piano roll Edit menu has no Undo, so the Undo items there are a LYNX extra,
// on by default, off in FL-exact (then the menu is FL's)
TEST (misc190yw_piano_roll_undo_items_are_an_extra)
{
    using namespace lynx;
    CHECK (extras::defaultOn ("pianoRoll.undoItems") && ! extras::flExactOn ("pianoRoll.undoItems"));
    CHECK (inputextras::pianoRollUndo == extras::defaultOn ("pianoRoll.undoItems"));
    bool listed = false;
    for (const auto& item : extras::items)
        if (item.id == std::string_view ("pianoRoll.undoItems"))
            listed = item.note.ends_with ("Its only switch is here.") && extras::uiKeyOf (item) == "pianoRollUndoItems";
    CHECK (listed);
}
