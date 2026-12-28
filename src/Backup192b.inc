    // Round 192b: the timed backup (MainComponent::autosave). Its file work, the name, the write and the deletion of the
    // oldest copies, runs on its own thread, and no order of events costs a copy that should be there: the write fails, a
    // copy cannot be deleted, the project changes or is saved meanwhile, the clock was set back, a rescue copy is the open
    // project, two LYNX windows back up at once, the system asks LYNX to close meanwhile. Included in the app class of
    // Main.cpp; part of stab190rpCheck (LYNX --recoverytest report.txt; --selftest "stab190rp").
    static void pumpFor192b (int ms, const std::function<bool()>& done = {})
    {
        const auto start = juce::Time::getMillisecondCounter();
        while (juce::Time::getMillisecondCounter() - start < (juce::uint32) ms)
        {
           #if JUCE_LINUX || JUCE_WINDOWS
            for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
           #elif JUCE_MAC
            for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
           #endif
            if (done && done())
                return;
            juce::Thread::sleep (2);
        }
    }

    // LYNX --backupwriter192b <backup folder> <n>: one of two LYNX that back up the same project name at once (see below).
    // Returns the number of backups made, or -1 when this process has another backup folder
    static int backupWriter192b (const juce::File& folder, int n)
    {
        using namespace lynx;
        if (autosaveFolder() != folder)
            return -1;
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setBackupsForTest ("Race 192b", 100);
        // (a project of the same name in a folder of this process: each save keeps the version it replaces)
        const auto project = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                 .getChildFile ("lynx-backup192b-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()))
                                 .getChildFile ("Race 192b" + juce::String (ProjectFile::extension));
        project.getParentDirectory().createDirectory();
        juce::String error;
        int made = 0;
        if (ProjectFile::save (offline.getSong(), project, error))
            for (int i = 0; i < n; ++i)
            {
                ui.backupNowForTest();
                pumpFor192b (20000, [&ui] { return ! ui.backupRunningForTest(); });
                bool saved = false;
                ui.saveNowForTest (project, [&saved] { saved = true; });
                pumpFor192b (20000, [&saved] { return saved; });
                made += saved && ! ui.backupRunningForTest() ? 1 : 0;
            }
        pumpFor192b (100);
        project.getParentDirectory().deleteRecursively();
        return made;
    }

    juce::String backup192bCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto folder = autosaveFolder();
        folder.createDirectory();
        const juce::String ext (ProjectFile::extension);
        const auto copiesOf = [&] (const juce::String& stem) {
            juce::StringArray names;
            for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, stem + "*" + ext))
                names.add (f.getFileNameWithoutExtension());
            names.sort (true);
            return names;
        };
        const auto clear = [&] (const juce::String& stem) {
            for (const auto& name : copiesOf (stem))
                folder.getChildFile (name + ext).deleteFile();
        };
        const auto now = juce::Time::getCurrentTime();
        // n copies of `stem`, a minute apart, the first the oldest; the last one `newest` from now
        const auto fill = [&] (const juce::String& stem, int n, juce::RelativeTime newest) {
            clear (stem);
            for (int i = 0; i < n; ++i)
            {
                const auto f = folder.getChildFile (stem + " (autosaved on 2020-01-02 at 10h0" + juce::String (i) + ")" + ext);
                f.replaceWithText ("{}");
                f.setLastModificationTime (now + newest - juce::RelativeTime::minutes (n - 1 - i));
            }
        };
        const auto old = [] (const juce::String& stem, int i) { return stem + " (autosaved on 2020-01-02 at 10h0" + juce::String (i) + ")"; };
        const auto made = [] (const juce::StringArray& names) {
            int n = 0;
            for (const auto& name : names)
                n += name.contains ("autosaved on 2020-") || ! name.contains ("autosaved on ") ? 0 : 1;
            return n;
        };
        const auto hourAgo = juce::RelativeTime::hours (-1);
        const juce::String stem ("Backup 192b"), other ("Other 192b");
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1200, 800);
            const auto settle = [&ui] {
                pumpFor192b (20000, [&ui] { return ! ui.backupRunningForTest(); });
                pumpFor192b (300);
            };

            // --- the window's thread does nothing after the start of the backup: the oldest copies go all the same
            ui.setBackupsForTest (stem, 3);
            fill (stem, 5, hourAgo);
            ui.backupNowForTest();
            for (int i = 0; i < 2000 && (copiesOf (stem).size() != 3 || made (copiesOf (stem)) != 1); ++i)
                juce::Thread::sleep (10); // (no message is handled here)
            check ("backup: the oldest copies are deleted off the window's thread", copiesOf (stem).size() == 3 && made (copiesOf (stem)) == 1,
                   copiesOf (stem).joinIntoString (", "));
            settle();
            check ("... and the newest ones stay", copiesOf (stem).size() == 3 && copiesOf (stem).contains (old (stem, 4)) && copiesOf (stem).contains (old (stem, 3)));

            // --- another window's backup, which waits on a busy disk since before this LYNX started, keeps its temporary file;
            // that of an old interrupted one goes
            const auto theirs = folder.getChildFile ("." + stem + " (autosaved on 2020-01-02 at 11h00)_temp12ab34" + ext);
            const auto interrupted = folder.getChildFile ("." + stem + " (autosaved on 2020-01-02 at 11h00)_temp12ab35" + ext);
            for (const auto& f : { theirs, interrupted })
                f.replaceWithText ("{");
            theirs.setLastModificationTime (now - juce::RelativeTime::minutes (40)); // (the self-test runs for less than that after its start)
            interrupted.setLastModificationTime (now - juce::RelativeTime::hours (6));
            fill (stem, 2, hourAgo);
            ui.backupNowForTest();
            settle();
            check ("backup: another window's file that is being written stays, an old interrupted one goes", theirs.existsAsFile() && ! interrupted.existsAsFile());
            theirs.deleteFile();
            interrupted.deleteFile();

            // --- the computer's clock was set back an hour: the older copies carry later times than the one just written
            fill (stem, 4, juce::RelativeTime::hours (1));
            ui.backupNowForTest();
            settle();
            check ("backup: the copy just written stays when the clock was set back", copiesOf (stem).size() == 3 && made (copiesOf (stem)) == 1,
                   copiesOf (stem).joinIntoString (", "));

            // --- the clock was ahead by a month for a while: those copies go first, they do not push the new ones out
            fill (stem, 3, juce::RelativeTime::days (30));
            for (int k = 1; k <= 4; ++k)
            {
                ui.backupNowForTest();
                settle();
                if (copiesOf (stem).size() != 3 || made (copiesOf (stem)) != juce::jmin (k, 3) || k == 4)
                {
                    check ("backup: copies dated ahead make room for the new ones", copiesOf (stem).size() == 3 && made (copiesOf (stem)) == juce::jmin (k, 3),
                           "after " + juce::String (k) + ": " + copiesOf (stem).joinIntoString (", "));
                    break;
                }
            }

            // --- a rescue copy ("recovered <date>.lynx") opened as the project: its backups are counted, itself never
            const juce::String rescue ("recovered 2020-01-02 03-04-05");
            const auto rescueFile = folder.getChildFile (rescue + ext);
            ui.setBackupsForTest (rescue, 3);
            clear (rescue);
            rescueFile.replaceWithText ("{}");
            rescueFile.setLastModificationTime (now - juce::RelativeTime::days (2));
            for (int k = 0; k < 5; ++k)
            {
                ui.backupNowForTest();
                settle();
            }
            check ("backup: a rescue copy is neither counted nor deleted", rescueFile.existsAsFile() && copiesOf (rescue).size() == 4 && made (copiesOf (rescue)) == 3,
                   copiesOf (rescue).joinIntoString (", "));
            clear (rescue);

            // --- another project is open before the backup is written: each project keeps its own copies
            ui.setBackupsForTest (stem, 3);
            fill (stem, 4, hourAgo);
            fill (other, 5, hourAgo);
            ui.backupNowForTest();
            ui.setBackupsForTest (other, 1);
            settle();
            check ("backup: the project changed meanwhile, its copies are untouched and the first one's number is kept",
                   copiesOf (other).size() == 5 && copiesOf (stem).size() == 3 && made (copiesOf (stem)) == 1,
                   copiesOf (other).joinIntoString (", ") + " / " + copiesOf (stem).joinIntoString (", "));
            clear (other);

            // --- the user saves while the backup is written: both copies are there, no more and no less than the number kept
            const auto project = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                     .getChildFile ("lynx-backup192b-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()))
                                     .getChildFile (stem + ext);
            project.getParentDirectory().createDirectory();
            juce::String error;
            check ("backup: a project to save over", ProjectFile::save (offline.getSong(), project, error), error);
            for (int k = 0; k < 6; ++k)
            {
                ui.setBackupsForTest (stem, 3);
                fill (stem, 5, hourAgo);
                bool saved = false;
                ui.backupNowForTest();
                ui.saveNowForTest (project, [&saved] { saved = true; });
                pumpFor192b (20000, [&saved] { return saved; });
                settle();
                const auto names = copiesOf (stem);
                int overwritten = 0;
                for (const auto& name : names)
                    overwritten += name.contains ("overwritten on") ? 1 : 0;
                if (! saved || names.size() != 3 || made (names) != 1 || overwritten != 1 || k == 5)
                {
                    check ("backup: a save meanwhile, both new copies and the newest old one stay", saved && names.size() == 3 && made (names) == 1 && overwritten == 1,
                           "round " + juce::String (k + 1) + ": " + names.joinIntoString (", "));
                    break;
                }
            }
            project.getParentDirectory().deleteRecursively();

            // --- the system asks LYNX to close while the timed backup of the same minute is still writing (rollup 0.1.36): the
            // close waits for nothing and has a copy of its own, with the newest state; the timed one, which ends later with an
            // older state and keeps one copy only, neither replaces it nor deletes it; the next start offers it
            {
                const auto marks = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-close192b-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
                marks.createDirectory();
                ui.setSessionMarkerForTest (marks.getChildFile ("session-running-test.txt"));
                ui.setBackupsForTest (stem, 1);
                const auto comments = [] (const juce::File& f) {
                    juce::String why;
                    const auto song = ProjectFile::load (f, why);
                    return song ? juce::String (song->info.comments) : "not read: " + why;
                };
                for (int k = 0; k < 3; ++k) // (a minute that ends in between gives two names by itself: again)
                {
                    clear (stem);
                    const auto minute = juce::Time::currentTimeMillis() / 60000;
                    juce::WaitableEvent named, go;
                    ui.setBackupWriteForTest ([&named, &go] { named.signal(); go.wait (20000); });
                    offline.editSong ([] (Song& song) { song.info.comments = "older"; });
                    ui.backupNowForTest();
                    const auto isNamed = named.wait (20000);
                    offline.editSong ([] (Song& song) { song.info.comments = "newest"; });
                    ui.closeAskedBySystem();
                    const auto stillWriting = ui.backupRunningForTest();
                    const auto sameMinute = juce::Time::currentTimeMillis() / 60000 == minute;
                    go.signal();
                    settle();
                    ui.setBackupWriteForTest ({});
                    const auto offered = MainComponent::takeBackupOfAskedClose (marks);
                    if (! sameMinute && k < 2)
                        continue;
                    const auto names = copiesOf (stem);
                    juce::StringArray states;
                    for (const auto& name : names)
                        states.add (comments (folder.getChildFile (name + ext)));
                    const auto detail = names.joinIntoString (", ") + " = " + states.joinIntoString (", ") + "; offered: " + offered.getFileName();
                    check ("backup: a close the system asks for does not wait for the timed backup", isNamed && stillWriting && sameMinute, detail);
                    check ("backup: both have a copy of their own in the same minute", names.size() == 2 && states.contains ("older") && states.contains ("newest"), detail);
                    check ("backup: the next start offers the close's copy, with the newest state", offered.existsAsFile() && comments (offered) == "newest", detail);
                    std::vector<safety::BackupFile> dated; // (as "Revert to last backup" looks at them)
                    for (const auto& name : names)
                        dated.push_back ({ name.toStdString(), folder.getChildFile (name + ext).getLastModificationTime().toMilliseconds() });
                    check ("backup: the last backup is the close's copy, though the timed one was finished after it",
                           comments (folder.getChildFile (lynx::utf8text::toJuce (safety::newestBackup (dated, stem.toStdString())) + ext)) == "newest", detail);
                    {
                        // another window goes on with a project of that name and keeps one backup
                        const auto mark = platform::settingsFile ("closed-by-system.txt");
                        const auto was = mark.existsAsFile() ? mark.loadFileAsString() : juce::String();
                        // (a copy of an earlier session's: this process holds the name of the one it has just written until it ends)
                        const auto earlier = folder.getChildFile (stem + " (autosaved on 2020-01-02 at 10h09)" + ext);
                        offered.copyFileTo (earlier);
                        mark.replaceWithText (earlier.getFileName());
                        const auto later = folder.getChildFile (stem + " (autosaved on 2099-01-01 at 10h00)" + ext);
                        offered.copyFileTo (later);
                        MainComponent::rotateBackupsForTest (folder, stem, 1, later.getFileNameWithoutExtension());
                        check ("backup: another window's rotation leaves the copy the next start offers", earlier.existsAsFile() && later.existsAsFile(), copiesOf (stem).joinIntoString (", "));
                        mark.deleteFile();
                        MainComponent::rotateBackupsForTest (folder, stem, 1, later.getFileNameWithoutExtension());
                        check ("backup: once offered it is a backup as any other", ! earlier.existsAsFile() && later.existsAsFile(), copiesOf (stem).joinIntoString (", "));
                        if (was.isNotEmpty())
                            mark.replaceWithText (was);
                    }
                    break;
                }
                ui.setSessionMarkerForTest ({});
                marks.deleteRecursively();
                clear (stem);
            }

           #if ! JUCE_WINDOWS
            // --- the disk is full (here: no file may grow past 1 KB): nothing is deleted, no half file is left
            ui.setBackupsForTest (stem, 3);
            fill (stem, 5, hourAgo);
            struct rlimit before {};
            getrlimit (RLIMIT_FSIZE, &before);
            auto tight = before;
            tight.rlim_cur = 1024;
            auto* const handler = signal (SIGXFSZ, SIG_IGN);
            setrlimit (RLIMIT_FSIZE, &tight);
            ui.backupNowForTest();
            pumpFor192b (20000, [&ui] { return ! ui.backupRunningForTest(); });
            setrlimit (RLIMIT_FSIZE, &before);
            signal (SIGXFSZ, handler);
            pumpFor192b (300);
            check ("backup: a write that fails deletes nothing", copiesOf (stem).size() == 5 && made (copiesOf (stem)) == 0
                       && folder.findChildFiles (juce::File::findFiles, false, "." + stem + "*").isEmpty(), copiesOf (stem).joinIntoString (", "));
           #else
            // --- the oldest copy cannot be deleted (another program has it open): it is one too many, nothing else goes for it
            ui.setBackupsForTest (stem, 3);
            fill (stem, 5, hourAgo);
            {
                juce::FileOutputStream held (folder.getChildFile (old (stem, 0) + ext)); // (open to write: Windows deletes a file that JUCE only reads)
                check ("backup: a copy held open", held.openedOk());
                ui.backupNowForTest();
                settle();
            }
            check ("backup: a copy that cannot be deleted costs no other", copiesOf (stem).size() == 4 && copiesOf (stem).contains (old (stem, 0)) && made (copiesOf (stem)) == 1 && copiesOf (stem).contains (old (stem, 4)),
                   copiesOf (stem).joinIntoString (", "));
            ui.backupNowForTest();
            settle();
            check ("... and goes with the next backup", copiesOf (stem).size() == 3 && ! copiesOf (stem).contains (old (stem, 0)), copiesOf (stem).joinIntoString (", "));
           #endif
            clear (stem);
        }

        // --- the sweep for interrupted saves, while another window puts its files in place: none of those is one it removed
        {
            const auto busy = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-sweep192b-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
            busy.createDirectory();
            const auto temp = [&] (int i) { return busy.getChildFile (".Song_temp" + juce::String::toHexString (0x1000 + i) + ext); };
            int removed = 0, sweeps = 0, placed = 0;
            for (int round = 0; round < 10; ++round)
            {
                constexpr int many = 300;
                for (int i = 0; i < many; ++i)
                    temp (i).replaceWithText ("a save being written");
                std::atomic<bool> done { false };
                std::thread other ([&] {
                    for (int i = many; --i >= 0;) // (the folder is mostly read from its start: the last ones are still to be looked at)
                        temp (i).moveFileTo (busy.getChildFile ("Song " + juce::String (round) + "-" + juce::String (i) + ext));
                    done = true;
                });
                while (! done)
                {
                    removed += MainComponent::sweepSaveTempsForTest (busy);
                    ++sweeps;
                }
                other.join();
                placed += many;
            }
            const auto there = busy.getNumberOfChildFiles (juce::File::findFiles, "Song *");
            check ("backup: the sweep counts no file that another window has just put in place", removed == 0 && there == placed,
                   juce::String (removed) + " counted in " + juce::String (sweeps) + " sweeps, " + juce::String (there) + " of " + juce::String (placed) + " files in place");
            busy.deleteRecursively();
        }

        // --- a saved theme's small picture: the old one is whole until the new one is there (a reader that has it open reads on)
        {
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-theme192b-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()) + ".png");
            juce::Image first (juce::Image::RGB, 120, 80, true), second (juce::Image::RGB, 90, 60, true);
            second.clear (second.getBounds(), juce::Colours::red);
            const auto wrote = themeui::savePicture (first, file);
            juce::MemoryBlock before, after;
            file.loadFileAsData (before);
           #if ! JUCE_WINDOWS // (Windows: a file that a reader has open keeps its place)
            juce::FileInputStream reader (file);
           #endif
            const auto wroteAgain = themeui::savePicture (second, file);
           #if ! JUCE_WINDOWS
            reader.readIntoMemoryBlock (after);
            check ("theme picture: the old one is not emptied while the new one is written", before.getSize() > 0 && after == before,
                   juce::String ((int) before.getSize()) + " bytes, then " + juce::String ((int) after.getSize()));
           #endif
            const auto shown = juce::ImageFileFormat::loadFrom (file);
            check ("theme picture: written twice, the second one is there", wrote && wroteAgain && shown.getWidth() == 90 && shown.getPixelAt (5, 5) == juce::Colours::red);
            file.deleteFile();
        }

        // --- two LYNX back up a project of the same name in the same minute: no copy takes the other's name
        clear ("Race 192b");
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        const int each = 20; // (backups, and as many saves over a project)
        juce::ChildProcess a, b;
        const juce::StringArray command { exe.getFullPathName(), "--backupwriter192b", folder.getFullPathName(), juce::String (each) };
        const auto started = a.start (command, 0) && b.start (command, 0);
        const auto ended = started && a.waitForProcessToFinish (120000) && b.waitForProcessToFinish (120000);
        if (! ended)
        {
            a.kill();
            b.kill();
        }
        const auto files = copiesOf ("Race 192b").size();
        check ("backup: two LYNX windows at once, every copy has a name of its own", ended && a.getExitCode() == 0 && b.getExitCode() == 0 && files == 4 * each,
               juce::String (files) + " files of " + juce::String (4 * each) + ", ended " + juce::String (ended ? "yes" : "no") + ", " + juce::String ((int) a.getExitCode())
                   + " / " + juce::String ((int) b.getExitCode()));
        clear ("Race 192b");
        return result;
    }
