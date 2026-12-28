// --- Project safety: backups, "save new version", crash recovery, packages (core/ProjectSafety.h) - REA round 118 ---

TEST (safety_backup_names_like_fl)
{
    using namespace lynx::safety;
    const auto a = backupName ("Night Drive", BackupKind::autosaved, 2026, 10, 20, 14, 9);
    CHECK (a == "Night Drive (autosaved on 2026-10-20 at 14h09)");
    const auto o = backupName ("Night Drive", BackupKind::overwritten, 2026, 1, 2, 3, 4);
    CHECK (o == "Night Drive (overwritten on 2026-01-02 at 03h04)");
    CHECK (isBackupOf (a, "Night Drive") && isBackupOf (o, "Night Drive") && isBackupOf (a + "_3", "Night Drive"));
    CHECK (isBackupOf ("Night Drive (2026-10-16 09.05.03)", "Night Drive")); // older LYNX names
    CHECK (isBackupOf ("Night Drive", "Night Drive"));
    CHECK (! isBackupOf ("Night Drive 2 (autosaved on 2026-10-20 at 14h09)", "Night Drive"));
    CHECK (! isBackupOf ("Night Drive (autosaved on 2026-10-20 at 14h0x)", "Night Drive"));
    CHECK (! isBackupOf ("Night Drive (saved on 2026-10-20 at 14h09)", "Night Drive"));
    CHECK (backupKind (o) == BackupKind::overwritten && backupKind (a) == BackupKind::autosaved);
    CHECK (backupKind ("Song (2026-10-16 09.05.03)") == BackupKind::autosaved);
}

TEST (safety_backup_rotation_by_time)
{
    using namespace lynx::safety;
    const std::vector<BackupFile> files { { "Song (autosaved on 2026-10-20 at 10h00)", 100 },
                                          { "Song (overwritten on 2026-10-20 at 09h00)", 50 },
                                          { "Song (2026-10-19 23.00.00)", 10 },
                                          { "Song", 5 },
                                          { "Other (autosaved on 2026-10-20 at 11h00)", 200 },
                                          { "Song (autosaved on 2026-10-20 at 10h00)_2", 150 } };
    const auto gone = backupsToRemove (files, "Song", 2);
    CHECK (gone.size() == 3);
    CHECK (gone.size() == 3 && gone[0] == "Song" && gone[1] == "Song (2026-10-19 23.00.00)" && gone[2] == "Song (overwritten on 2026-10-20 at 09h00)");
    CHECK (backupsToRemove (files, "Song", 10).empty() && backupsToRemove (files, "Other", 1).empty());
    CHECK (newestBackup (files, "Song") == "Song (autosaved on 2026-10-20 at 10h00)_2");
    CHECK (newestBackup (files, "Nope").empty());

    const std::vector<BackupFile> ow { { "A (overwritten on 2026-10-20 at 09h00)", 90 }, { "A (autosaved on 2026-10-20 at 08h00)", 80 } };
    CHECK (newestBackup (ow, "A") == "A (overwritten on 2026-10-20 at 09h00)");
    CHECK (newestBackup (ow, "A", false) == "A (autosaved on 2026-10-20 at 08h00)");
}

TEST (safety_backup_rotation_never_costs_the_new_or_a_rescue_copy) // round 192b
{
    using namespace lynx::safety;
    // the clock was set back: the copy just written carries the oldest time
    const std::vector<BackupFile> back { { "Song (autosaved on 2026-10-20 at 10h00)", 100 },
                                         { "Song (autosaved on 2026-10-20 at 11h00)", 200 },
                                         { "Song (autosaved on 2026-10-20 at 09h00)", 50 } };
    CHECK (backupsToRemove (back, "Song", 2) == std::vector<std::string> { "Song (autosaved on 2026-10-20 at 09h00)" });
    CHECK (backupsToRemove (back, "Song", 2, "Song (autosaved on 2026-10-20 at 09h00)") == std::vector<std::string> { "Song (autosaved on 2026-10-20 at 10h00)" });
    CHECK (backupsToRemove (back, "Song", 1, "Song (autosaved on 2026-10-20 at 09h00)").size() == 2);
    CHECK (backupsToRemove (back, "Song", 0, "Song (autosaved on 2026-10-20 at 09h00)").size() == 2); // (one at least)
    CHECK (backupsToRemove (back, "Song", 3, "Song (autosaved on 2026-10-20 at 09h00)").empty());
    CHECK (backupsToRemove (back, "Song", 2, "gone").size() == 1);
    // the clock was ahead: copies dated over two hours ahead go first, and are not the last backup
    const std::int64_t hour = 60 * 60 * 1000, now = 1000000 * hour;
    const std::vector<BackupFile> ahead { { "Song (autosaved on 2027-01-20 at 10h00)", now + 600 * hour },
                                          { "Song (autosaved on 2027-01-20 at 10h02)", now + 601 * hour },
                                          { "Song (autosaved on 2026-12-26 at 10h00)", now - hour },
                                          { "Song (autosaved on 2026-12-26 at 11h30)", now + hour } }; // (a little ahead: as it is)
    CHECK (backupsToRemove (datedAheadIsOld (ahead, now), "Song", 3) == std::vector<std::string> { "Song (autosaved on 2027-01-20 at 10h00)" });
    CHECK (backupsToRemove (datedAheadIsOld (ahead, now), "Song", 2).back() == "Song (autosaved on 2027-01-20 at 10h02)");
    CHECK (backupsToRemove (datedAheadIsOld (ahead, now), "Song", 1).back() == "Song (autosaved on 2026-12-26 at 10h00)");
    CHECK (newestBackup (ahead, "Song") == "Song (autosaved on 2027-01-20 at 10h02)" && newestBackup (datedAheadIsOld (ahead, now), "Song") == "Song (autosaved on 2026-12-26 at 11h30)");
    // a rescue copy opened as the project: its backups are counted, itself never
    const std::string rescue = "recovered 2026-10-20 10-05-00";
    const std::vector<BackupFile> opened { { rescue, 1 }, { rescue + " (autosaved on 2026-10-20 at 10h10)", 2 }, { rescue + " (autosaved on 2026-10-20 at 10h12)", 3 } };
    CHECK (backupsToRemove (opened, rescue, 2).empty());
    CHECK (backupsToRemove (opened, rescue, 1) == std::vector<std::string> { rescue + " (autosaved on 2026-10-20 at 10h10)" });
    CHECK (isRescueCopy (rescue) && ! isRescueCopy (rescue + "_2") && ! isRescueCopy ("recovered 2026-10-20") && ! isRescueCopy ("Recovered 2026-10-20 10-05-00")
           && ! isRescueCopy ("recovered 2026-10-20 10-05-0x") && ! isRescueCopy (""));
}

TEST (safety_crash_recovery_candidate)
{
    using namespace lynx::safety;
    const std::vector<BackupFile> files { { "Beat (autosaved on 2026-10-20 at 10h00)", 100 },
                                          { "recovered 2026-10-20 10-05-00", 105 },
                                          { "Beat (overwritten on 2026-10-20 at 10h06)", 106 },
                                          { "Old (autosaved on 2026-10-19 at 10h00)", 10 } };
    CHECK (crashRecoveryCandidate (files, 50) == "recovered 2026-10-20 10-05-00"); // the overwritten copy is older content
    CHECK (crashRecoveryCandidate (files, 101) == "recovered 2026-10-20 10-05-00");
    CHECK (crashRecoveryCandidate (files, 200).empty()); // nothing written in that session
}

TEST (safety_older_version_copy) // round 192b: kept before a newer LYNX first saves over a project
{
    using namespace lynx::safety;
    const auto copy = olderVersionCopyName ("Song", "0.1.34"), unknown = olderVersionCopyName ("Song", "");
    CHECK (copy == "Song (as saved by 0.1.34)" && unknown == "Song (as saved by an older version)");
    for (const auto& c : { copy, unknown, copy + "_2" })
        CHECK (isOlderVersionCopy (c) && isOlderVersionCopyOf (c, "Song") && ! isOlderVersionCopyOf (c, "Son") && ! isOlderVersionCopyOf (c, "Song_2")
               && ! isBackupOf (c, "Song") && backupKind (c) == BackupKind::overwritten);
    for (const auto& c : { std::string ("Song"), std::string (" (as saved by 0.1.34)"), std::string ("Song (as saved by Bob)"), std::string ("Song (as saved by )"),
                           copy + " (autosaved on 2026-12-28 at 10h00)" })
        CHECK (! isOlderVersionCopy (c));
    // never rotated, never the last backup, never offered after a crash; a backup of the opened copy itself is
    const std::vector<BackupFile> files { { "Song (autosaved on 2026-12-28 at 10h00)", 1 }, { "Song (autosaved on 2026-12-28 at 10h02)", 2 }, { copy, 3 } };
    CHECK (backupsToRemove (files, "Song", 1) == std::vector<std::string> { "Song (autosaved on 2026-12-28 at 10h00)" });
    CHECK (newestBackup (files, "Song") == "Song (autosaved on 2026-12-28 at 10h02)" && crashRecoveryCandidate (files, 1) == "Song (autosaved on 2026-12-28 at 10h02)");
    CHECK (crashRecoveryCandidate ({ { copy + " (autosaved on 2026-12-28 at 10h05)", 5 } }, 1) == copy + " (autosaved on 2026-12-28 at 10h05)");
    CHECK (savedByOlderVersion ("0.1.34", "0.1.35.1") && savedByOlderVersion ("0.1.35.1", "0.1.36") && savedByOlderVersion ("", "0.1.36")
           && ! savedByOlderVersion ("0.1.36", "0.1.36") && ! savedByOlderVersion ("0.1.36-beta", "0.1.36") && ! savedByOlderVersion ("0.1.37", "0.1.36"));
    // listed in the Versions panel with the project's other backups
    const auto listed = versions::list ({ { "Song", 9, 1 } }, { { copy, 3, 1 }, { "Other (as saved by 0.1.34)", 4, 1 } }, "Song", true, {}, {});
    CHECK (listed.size() == 2 && listed[1].name == copy && listed[1].kind == versions::Kind::overwritten);
}

TEST (safety_unique_and_version_names)
{
    using namespace lynx::safety;
    std::set<std::string> taken { "Song", "Song_2", "Beat_7", "Beat_8" };
    auto isTaken = [&] (const std::string& s) { return taken.count (s) > 0; };
    CHECK (uniqueName ("Free", isTaken) == "Free");
    CHECK (uniqueName ("Song", isTaken) == "Song_3");
    CHECK (nextVersionName ("Song", isTaken) == "Song_3");   // Song_2 exists
    CHECK (nextVersionName ("Song_2", isTaken) == "Song_3");
    CHECK (nextVersionName ("Beat_7", isTaken) == "Beat_9");
    CHECK (nextVersionName ("Mix", {}) == "Mix_2");
    CHECK (nextVersionName ("Mix_v2", {}) == "Mix_v2_2");    // "_v2" is not a version number
    CHECK (nextVersionName ("_5", {}) == "_5_2");            // nothing before the underscore
}

TEST (safety_paths_and_package_plan)
{
    using namespace lynx::safety;
    CHECK (isRelativePath ("samples/kick.wav") && ! isRelativePath ("C:\\x\\kick.wav") && ! isRelativePath ("/home/a.wav")
           && ! isRelativePath ("\\\\server\\a.wav") && ! isRelativePath (""));
    CHECK (joinPath ("C:\\Projects\\Beat", "samples/kick.wav") == "C:\\Projects\\Beat\\samples\\kick.wav");
    CHECK (joinPath ("/home/u/Beat/", "samples/kick.wav") == "/home/u/Beat/samples/kick.wav");

    lynx::Song song;
    auto add = [&] (lynx::InstrumentKind kind, const std::string& path) {
        lynx::ChannelDef c;
        c.instrument = kind;
        c.samplePath = path;
        song.channels.push_back (c);
    };
    add (lynx::InstrumentKind::sampler, "D:\\Drums\\Kick.wav");
    add (lynx::InstrumentKind::sampler, "E:\\Other\\kick.wav"); // same file name, another file
    add (lynx::InstrumentKind::audioClip, "D:\\Vox\\lead.flac");
    add (lynx::InstrumentKind::sampler, "D:\\Drums\\Kick.wav"); // used twice: one entry
    add (lynx::InstrumentKind::synth, "D:\\ignored.wav");       // not a sample user
    CHECK (referencedSamples (song).size() == 3);

    const auto plan = packagePlan (song);
    CHECK (plan.size() == 3);
    CHECK (plan.at ("D:\\Drums\\Kick.wav") == "samples/Kick.wav");
    CHECK (plan.at ("E:\\Other\\kick.wav") == "samples/kick_2.wav");
    CHECK (plan.at ("D:\\Vox\\lead.flac") == "samples/lead.flac");

    // a package opened in /x/Beat: relative paths go inside it; a moved sample is found next to the project
    lynx::applyRelocations (song, plan);
    song.channels[2].samplePath = "C:\\Old place\\lead.flac";
    std::set<std::string> disk { "/x/Beat/samples/Kick.wav", "/x/Beat/Audio/lead.flac" };
    const auto changed = resolveProjectSamples (song, "/x/Beat", [&] (const std::string& p) { return disk.count (p) > 0; });
    CHECK (changed == 4);
    CHECK (song.channels[0].samplePath == "/x/Beat/samples/Kick.wav" && song.channels[3].samplePath == "/x/Beat/samples/Kick.wav");
    CHECK (song.channels[1].samplePath == "/x/Beat/samples/kick_2.wav"); // not on disk: still a full path for the Missing files dialog
    CHECK (song.channels[2].samplePath == "/x/Beat/Audio/lead.flac");
    CHECK (resolveProjectSamples (song, "/x/Beat", [&] (const std::string& p) { return disk.count (p) > 0; }) == 0);
}

// D#92, round 180a: a dotted name keeps its dot; the string macOS hands to a running application
TEST (safety_project_extension_and_open_requests)
{
    using namespace lynx::safety;
    CHECK (withProjectExtension ("beat", ".lynx") == "beat.lynx");
    CHECK (withProjectExtension ("beat.v2", ".lynx") == "beat.v2.lynx");
    CHECK (withProjectExtension ("beat.lynx", ".lynx") == "beat.lynx");
    CHECK (withProjectExtension ("BEAT.LYNX", ".lynx") == "BEAT.LYNX");
    CHECK (withProjectExtension ("lynx", ".lynx") == "lynx.lynx");

    CHECK (isFileArgument ("beat.lynx") && isFileArgument ("/x/beat.lynx") && isFileArgument ("C:\\x\\beat.lynx"));
    CHECK (! isFileArgument ("") && ! isFileArgument ("--lang") && ! isFileArgument ("-psn_0_123"));

    using Files = std::vector<std::string>;
    CHECK (filesInCommandLine ("") == Files {});
    CHECK (filesInCommandLine ("/x/beat.lynx") == Files { "/x/beat.lynx" });
    CHECK (filesInCommandLine ("\"/My Beats/a b.lynx\"") == Files { "/My Beats/a b.lynx" });
    CHECK (filesInCommandLine ("\"/a b/c.lynx\" /d.lynx") == (Files { "/a b/c.lynx", "/d.lynx" }));
    CHECK (filesInCommandLine ("/say\\\"hi\\\".lynx") == Files { "/say\"hi\".lynx" });
    CHECK (filesInCommandLine ("-psn_0_123 /x/m\xc3\xbasica.lynx") == Files { "/x/m\xc3\xbasica.lynx" });
}

// Issue #346 (round 190sq): a desktop entry's field codes left in the command (Gear Lever's "<AppImage> %F" run from a
// keyboard shortcut) are no files; "%%" is an escaped "%"
TEST (safety_desktop_field_codes_190sq)
{
    using namespace lynx::safety;
    for (const auto* code : { "%f", "%F", "%u", "%U", "%i", "%c", "%k", "%d", "%D", "%n", "%N", "%v", "%m" })
        CHECK (isDesktopFieldCode (code) && ! isFileArgument (code));
    for (const auto* name : { "%%", "%x", "%", "%FF", "a%F", "%F.lynx", "100%.lynx", "beat.lynx" })
        CHECK (! isDesktopFieldCode (name));
    CHECK (isFileArgument ("%F.lynx") && isFileArgument ("100%.lynx") && isFileArgument ("%%"));

    CHECK (startupFileArgument ({}) == -1);
    CHECK (startupFileArgument ({ "%F" }) == -1);
    CHECK (startupFileArgument ({ "%U", "%i", "/x/beat.lynx" }) == 2);
    CHECK (startupFileArgument ({ "beat.lynx", "%F" }) == 0);
    CHECK (startupFileArgument ({ "--lang", "de" }) == -1 && startupFileArgument ({ "%F", "--lang", "de" }) == -1);

    using Files = std::vector<std::string>;
    CHECK (filesInCommandLine ("%F") == Files {});
    CHECK (filesInCommandLine ("%U /x/a.lynx %i") == Files { "/x/a.lynx" });

    const std::set<std::string> disk { "/x/100% beat.lynx", "/y/a%%b.lynx" };
    const auto exists = [&] (const std::string& p) { return disk.count (p) > 0; };
    CHECK (fileArgumentPath ("/x/100%% beat.lynx", exists) == "/x/100% beat.lynx"); // (escaped, only the unescaped name is there)
    CHECK (fileArgumentPath ("/y/a%%b.lynx", exists) == "/y/a%%b.lynx");            // (a real "%%" in the name wins)
    CHECK (fileArgumentPath ("/z/none%%.lynx", exists) == "/z/none%%.lynx");        // (neither: as given, "Could not open" names it)
    CHECK (fileArgumentPath ("/x/plain.lynx", exists) == "/x/plain.lynx");
}
