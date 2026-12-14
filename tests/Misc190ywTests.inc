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
