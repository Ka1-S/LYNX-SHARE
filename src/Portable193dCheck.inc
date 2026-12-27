    // Round 193d, issue #441 (0.1.36): the Windows portable build updates in place. Here: the zip unpacked beside the program's files
    // (good, damaged and hostile ones), the bar's words, and that a recording or an export holds the restart back. The swap itself
    // is in tests/Portable193dTests.inc, the whole way on Windows in .github/workflows/updater-windows.yml.
    // --portable193dtest <report> [<shot prefix> [<a release's portable zip>]] and --selftest "portable193d".
    juce::String portable193dCheck (juce::String& log, const juce::String& shots = {}, const juce::File& releaseZip = {})
    {
        using namespace lynx;
        Xm190Kit kit { log, shots };
        const auto root = juce::File::createTempFile ("lynx-portable193d");
        root.createDirectory();
        const auto folder = root.getChildFile ("LYNX SHARE");
        const auto work = folder.getChildFile (portable::workFolderName);
        const juce::String top = "LYNX-9.9.9-beta-windows-x64/";
        using Entries = std::vector<std::pair<juce::String, juce::String>>;
        const auto fill = [&] {
            folder.deleteRecursively();
            folder.getChildFile ("licenses").createDirectory();
            folder.getChildFile ("LYNX.exe").replaceWithText ("old program");
            folder.getChildFile ("onnxruntime.dll").replaceWithText ("old onnx");
            folder.getChildFile ("Demo.lynx").replaceWithText ("the user's song");
            folder.getChildFile ("licenses/a.txt").replaceWithText ("a");
        };
        const auto zipOf = [&] (const Entries& entries) {
            const auto file = root.getChildFile ("LYNX-9.9.9-beta-windows-x64.zip");
            file.deleteFile();
            juce::ZipFile::Builder builder;
            for (const auto& [name, text] : entries)
                builder.addEntry (new juce::MemoryInputStream (text.toRawUTF8(), text.getNumBytesAsUTF8(), true), 6, name, juce::Time (2026, 11, 26, 12, 0));
            juce::FileOutputStream out (file);
            builder.writeToStream (out, nullptr);
            return file;
        };
        const auto names = [&] (const juce::File& f) {
            juce::StringArray out;
            for (const auto& e : f.findChildFiles (juce::File::findFiles, true))
                out.add (e.getRelativePathFrom (f).replaceCharacter ('\\', '/'));
            out.sort (false);
            return out.joinIntoString (" ");
        };
        const auto unpack = [&] (const juce::File& zip, const std::function<bool()>& cancelled = {}) {
            const portable::Lock lock (portableupdate::pathOf (folder));
            return portableupdate::unpack (zip, folder, "9.9.9", "0.1.36", cancelled);
        };
        const Entries good { { top + "LYNX.exe", "new program" }, { top + "onnxruntime.dll", "new onnx" }, { top + "Demo.lynx", "new demo" }, { top + "licenses/a.txt", "a" }, { top + "licenses/b.txt", "b" } };
        {
            fill();
            const auto before = names (folder);
            const auto r = unpack (zipOf (good));
            kit.check ("a good zip is unpacked and ready", r.ok && names (work.getChildFile ("new")) == "LYNX.exe licenses/a.txt licenses/b.txt onnxruntime.dll", r.log + " " + names (work));
            const auto swapped = portable::swapIn (portableupdate::pathOf (folder));
            kit.check ("the swap puts them in and leaves the user's song", swapped.ok && folder.getChildFile ("LYNX.exe").loadFileAsString() == "new program"
                                                                               && folder.getChildFile ("Demo.lynx").loadFileAsString() == "the user's song" && folder.getChildFile ("licenses/b.txt").existsAsFile(),
                       lynx::utf8text::toJuce (swapped.error));
            portable::clear (portableupdate::pathOf (folder));
            kit.check ("nothing of the update stays behind", ! work.exists() && names (folder) != before);
        }
        // what an earlier update left never stops the next one
        {
            fill();
            work.getChildFile ("new").createDirectory();
            work.getChildFile ("old").createDirectory();
            work.getChildFile ("new/LYNX.exe").replaceWithText ("junk");
            work.getChildFile ("old/LYNX.exe").replaceWithText ("junk");
            work.getChildFile ("plan.txt").replaceWithText ("junk");
            work.getChildFile ("swapping").replaceWithText ("1");
            const auto r = unpack (zipOf (good));
            const auto ready = portable::stateOf (portableupdate::pathOf (folder)) == portable::State::prepared;
            kit.check ("a folder left behind by an earlier update doesn't stop this one", r.ok && ready && portable::swapIn (portableupdate::pathOf (folder)).ok
                                                                                             && folder.getChildFile ("LYNX.exe").loadFileAsString() == "new program", r.log);
        }
        // names that would leave the folder, or that nobody wants: nothing at all is unpacked
        const auto refused = [&] (const juce::String& what, const Entries& more) {
            fill();
            const auto outside = names (root);
            auto entries = good;
            entries.insert (entries.end(), more.begin(), more.end());
            const auto zip = zipOf (entries);
            const auto r = unpack (zip);
            kit.check (what + " is refused", ! r.ok && r.error.isNotEmpty() && ! work.getChildFile ("new").exists() && ! work.getChildFile ("plan.txt").exists(), r.log);
            zip.deleteFile();
            work.deleteRecursively();
            kit.check (what + ": no file anywhere changed", names (root) == outside.replace (" " + zip.getFileName(), {}).replace (zip.getFileName() + " ", {}), names (root));
        };
        refused ("a name that climbs out", { { top + "../../evil.txt", "x" } });
        refused ("a name from the root", { { "/tmp/evil193d.txt", "x" } });
        refused ("a drive's name", { { top + "C:/evil.txt", "x" } });
        refused ("the same name twice", { { top + "lynx.EXE", "x" } });
        refused ("the update's own folder", { { top + ".lynx-update/plan.txt", "x" } });
        {
            fill();
            const auto r = unpack (zipOf ({ { top + "onnxruntime.dll", "x" } }));
            kit.check ("a zip without LYNX.exe is refused", ! r.ok && ! work.getChildFile ("plan.txt").exists(), r.log);
            const auto zip = zipOf (good);
            juce::MemoryBlock bytes;
            zip.loadFileAsData (bytes);
            zip.replaceWithData (bytes.getData(), bytes.getSize() / 2);
            const auto cut = unpack (zip);
            kit.check ("half a zip is refused", ! cut.ok && ! work.getChildFile ("plan.txt").exists(), cut.log);
            int asked = 0;
            const auto stopped = unpack (zipOf (good), [&asked] { return ++asked > 2; });
            kit.check ("Cancel ends it", ! stopped.ok && stopped.cancelled && ! work.getChildFile ("plan.txt").exists());
            // a new file of the program under a name the user already has
            fill();
            folder.getChildFile ("mine.dll").replaceWithText ("the user's");
            auto more = good;
            more.push_back ({ top + "mine.dll", "the program's" });
            const auto inTheWay = unpack (zipOf (more));
            kit.check ("a file of the user's in the way is named and stays", ! inTheWay.ok && inTheWay.error.contains ("mine.dll") && folder.getChildFile ("mine.dll").loadFileAsString() == "the user's", inTheWay.error);
        }
        if (releaseZip.existsAsFile())
        {
            fill();
            const auto started = juce::Time::getMillisecondCounterHiRes();
            const auto r = unpack (releaseZip);
            log << "     " << releaseZip.getFileName() << ": " << juce::String (juce::Time::getMillisecondCounterHiRes() - started, 0) << " ms, " << names (work.getChildFile ("new")) << "\n";
            kit.check ("a release's zip is unpacked and ready", r.ok && portable::swapIn (portableupdate::pathOf (folder)).ok && folder.getChildFile ("LYNX.exe").getSize() > (20 << 20), r.log);
        }
        root.deleteRecursively();

       #if JUCE_LINUX || JUCE_WINDOWS
        // the restart waits for a recording or an export; the bar's words
        {
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
            Xm190Kit::closeModals();
            bool busy = true;
            int asked = 0;
            updater::setHost ({ [&asked] (std::function<void()>) { ++asked; }, [] { return juce::File(); }, [&busy] { return busy; } });
            updater::UpdateBar bar;
            bar.setSize (1100, updater::UpdateBar::height);
            const auto restart = [&] {
                bar.showForSnapshot (3); // (ready)
                bar.updateButtonForChecks().triggerClick();
                Xm190Kit::settle (60);
                const auto told = juce::Component::getCurrentlyModalComponent() != nullptr;
                Xm190Kit::closeModals();
                return told;
            };
            const auto told = restart();
            kit.check ("while recording or exporting, Restart now says to wait and asks nothing", told && asked == 0, juce::String (asked));
            kit.check ("and the bar keeps its button", bar.updateButtonForChecks().isVisible() && bar.isVisible());
            busy = false;
            restart();
            kit.check ("after it, Restart now goes on to the save question", asked == 1, juce::String (asked));
            {
                kit.check ("no export runs", ! ExportJob::anyRunning());
                const auto wav = juce::File::createTempFile (".wav");
                ExportSettings settings;
                bool during = false;
                ExportJob job (Song::makeDefault(), settings, wav);
                juce::String error;
                job.run ([&during] (double) { during = during || ExportJob::anyRunning(); return true; }, error);
                kit.check ("an export counts while it runs, and not after", during && ! ExportJob::anyRunning(), error);
                wav.deleteFile();
            }
            for (const auto& [state, name] : { std::pair<int, const char*> { 3, "ready" }, { 7, "folder-read-only" }, { 8, "preparing" } })
            {
                bar.showForSnapshot (state);
                kit.snap (bar, {}, juce::String ("bar-") + name);
            }
            bar.showForSnapshot (-1);
            updater::setHost ({});
        }
       #endif
        return kit.result;
    }
