// Round 190zs-B (LYNX SHARE 0.1.35): issue #523 (FL's Piano roll Porta toggle) and the 190zo follow-ups 5b (FL preset
// folders cached per process) and 5c (start-up settings writes off the message thread).

// FL 2026 (FLEngine_x64.dll, TEventEditForm key handler 0xe52bb0): S toggles SlideBtn, O toggles PortaBtn (Piano roll)
TEST (pianoroll190zsB_porta_key_is_O)
{
    using namespace lynx::keys;
    KeyMap map;
    CHECK (map.conflicts().empty());
    CHECK (map.find ({ 'O' }, Context::pianoRoll, false) == "pianoRoll.porta");
    CHECK (map.find ({ 'S' }, Context::pianoRoll, false) == "pianoRoll.slide");
    CHECK (map.find ({ 'O' }, Context::pianoRoll, true).empty()); // typing piano on: the letter plays a note
    CHECK (map.find ({ 'P', ctrl }, Context::pianoRoll, false) == "pianoRoll.portamento"); // (the selection's porta stays)
}

// --- follow-up 5b: FL's preset folders and files through the process cache (natives::withFileCache) ----------------------
namespace flcache190zsB
{
namespace fs = std::filesystem;

struct Tree
{
    fs::path root = fs::temp_directory_path() / ("lynx-flcache190zsB-" + processTempTag());
    std::shared_ptr<int> listings = std::make_shared<int> (0), reads = std::make_shared<int> (0);

    Tree() { fs::remove_all (root); }
    ~Tree()
    {
        std::error_code ec;
        fs::remove_all (root, ec);
    }
    void write (const fs::path& file, const std::string& bytes) const
    {
        fs::create_directories (file.parent_path());
        std::ofstream (file, std::ios::binary) << bytes;
    }
    // an hour ago: a folder that did not change lately (a listing of it is kept)
    static void settle (const fs::path& p) { fs::last_write_time (p, fs::file_time_type::clock::now() - std::chrono::hours (1)); }

    lynx::natives::FlAccess access() const
    {
        lynx::natives::FlAccess fl;
        fl.roots.data = (root / "Data").string();
        fl.roots.factoryData = root.string();
        fl.fileExists = [] (const std::string& p) { return fs::is_regular_file (lynx::natives::flcache::localPath (p)); };
        fl.readFile = [n = reads] (const std::string& p) {
            ++*n;
            std::ifstream f (lynx::natives::flcache::localPath (p), std::ios::binary);
            return std::vector<std::uint8_t> ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
        };
        fl.listPresets = [n = listings] (const std::string& folder) {
            ++*n;
            std::vector<std::string> out;
            std::error_code ec;
            for (const auto& e : fs::recursive_directory_iterator (lynx::natives::flcache::localPath (folder), ec))
                if (e.is_regular_file())
                    out.push_back (e.path().string());
            std::sort (out.begin(), out.end());
            return out;
        };
        return fl;
    }
};
} // namespace flcache190zsB

TEST (flcache190zsB_listing_follows_the_folders)
{
    using namespace lynx;
    using flcache190zsB::Tree;
    namespace fs = std::filesystem;
    natives::flcache::setEnabled (true);
    natives::flcache::clear();
    natives::flcache::setRecheckMs (0); // (every call looks at the folders' times)
    Tree t;
    const auto folder = t.root / "Data" / "Patches" / "Plugin presets" / "Generators" / "Sytrus";
    t.write (folder / "A.fst", "aaaa");
    t.write (folder / "Pads" / "B.fst", "bbbbbb");
    Tree::settle (folder / "Pads");
    Tree::settle (folder);
    const auto fl = natives::withFileCache (t.access());
    CHECK (fl.fileCached);
    const auto first = fl.listPresets (folder.string());
    CHECK (first.size() == 2);
    CHECK (fl.listPresets (folder.string()) == first);
    CHECK (*t.listings == 1); // (the second answer came from the cache: one stat per folder, no listing)

    // a new preset in a sub-folder: listed again, and not kept while the folder changed only now
    t.write (folder / "Pads" / "C.fst", "c");
    const auto withC = fl.listPresets (folder.string());
    CHECK (withC.size() == 3);
    CHECK (*t.listings == 2);
    CHECK (fl.listPresets (folder.string()) == withC);
    CHECK (*t.listings == 3);
    Tree::settle (folder / "Pads");
    CHECK (fl.listPresets (folder.string()) == withC);
    CHECK (fl.listPresets (folder.string()) == withC);
    CHECK (*t.listings == 4);
    // a preset taken away from the folder itself
    fs::remove (folder / "A.fst");
    CHECK (fl.listPresets (folder.string()).size() == 2);

    // off (LYNX_FL_CACHE=0): the access as it is
    natives::flcache::setEnabled (false);
    const auto plain = natives::withFileCache (t.access());
    CHECK (! plain.fileCached);
    const auto before = *t.listings;
    plain.listPresets (folder.string());
    plain.listPresets (folder.string());
    CHECK (*t.listings == before + 2);
    natives::flcache::setEnabled (true);

    // a listing just checked is answered as it is for a second (several channels made at once)
    Tree::settle (folder);
    Tree::settle (folder / "Pads");
    natives::flcache::setRecheckMs (0);
    fl.listPresets (folder.string()); // (kept: its folders are quiet again)
    natives::flcache::setRecheckMs (60000);
    const auto now = fl.listPresets (folder.string());
    const auto listed = *t.listings;
    t.write (folder / "D.fst", "d");
    CHECK (fl.listPresets (folder.string()) == now);
    CHECK (*t.listings == listed);
    natives::flcache::setRecheckMs (1000);
}

TEST (flcache190zsB_file_bytes_follow_size_and_time)
{
    using namespace lynx;
    using flcache190zsB::Tree;
    namespace fs = std::filesystem;
    natives::flcache::setEnabled (true);
    natives::flcache::clear();
    Tree t;
    const auto file = t.root / "Data" / "Patches" / "Plugin presets" / "Generators" / "Sytrus" / "Default.fst";
    t.write (file, "0123456789");
    fs::last_write_time (file, fs::file_time_type::clock::now() - std::chrono::hours (2));
    const auto fl = natives::withFileCache (t.access());
    const std::vector<std::uint8_t> ten { '0', '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    CHECK (fl.readFile (file.string()) == ten);
    CHECK (fl.readFile (file.string()) == ten);
    CHECK (*t.reads == 1);
    CHECK (natives::flcache::stats().readHits == 1);
    // the same size, new bytes and a new time: read again
    t.write (file, "abcdefghij");
    fs::last_write_time (file, fs::file_time_type::clock::now() - std::chrono::hours (1));
    CHECK (fl.readFile (file.string()) == std::vector<std::uint8_t> ({ 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j' }));
    CHECK (*t.reads == 2);
    // another size
    t.write (file, "xyz");
    CHECK (fl.readFile (file.string()).size() == 3);
    CHECK (*t.reads == 3);
    // gone: read through (the access's own answer)
    fs::remove (file);
    CHECK (fl.readFile (file.string()).empty());
    CHECK (*t.reads == 4);
    CHECK (natives::flcache::stats().bytesHeld <= 64u << 20);
}

TEST (flcache190zsB_new_preset_seen_by_the_candidates)
{
    using namespace lynx;
    using flcache190zsB::Tree;
    natives::flcache::setEnabled (true);
    natives::flcache::clear();
    natives::flcache::setRecheckMs (0);
    Tree t;
    const auto folder = t.root / "Data" / "Patches" / "Plugin presets" / "Generators" / "Sytrus";
    t.write (folder / "Bass" / "Low.fst", "x");
    Tree::settle (folder / "Bass");
    Tree::settle (folder);
    const auto fl = t.access();
    const auto before = natives::presetCandidates ("Sytrus", true, fl);
    CHECK (before.size() == 1);
    CHECK (natives::presetCandidates ("Sytrus", true, fl) == before);
    t.write (folder / "Default.fst", "y"); // (FL saves a Default preset: it comes first)
    const auto after = natives::presetCandidates ("Sytrus", true, fl);
    CHECK (after.size() == 2);
    CHECK (! after.empty() && after.front().find ("Default.fst") != std::string::npos);
    // the same candidates as without the cache (the Default files found in the cached listing)
    natives::flcache::setEnabled (false);
    CHECK (natives::presetCandidates ("Sytrus", true, fl) == after);
    natives::flcache::setEnabled (true);
    natives::flcache::setRecheckMs (1000);
}

// the same channel for the same FL files, cold and warm, with the cache and without it (FL's own install, when the tests
// have it)
TEST (flcache190zsB_make_channel_same_with_and_without_cache)
{
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const auto fl = natives142::flAccess();
    // every engine's preset candidates: the same list, in the same order, with the cache (cold, warm) and without it
    for (const auto& e : natives::instrumentEngines())
    {
        if (std::string (e.presetFolder).empty())
            continue;
        natives::flcache::setEnabled (false);
        const auto plain = natives::presetCandidates (e.presetFolder, true, fl);
        natives::flcache::setEnabled (true);
        CHECK (natives::presetCandidates (e.presetFolder, true, fl) == plain);
        CHECK (natives::presetCandidates (e.presetFolder, true, fl) == plain);
    }
    for (const auto kind : { InstrumentKind::sytrus, InstrumentKind::morphine, InstrumentKind::toxic, InstrumentKind::kepler, InstrumentKind::transistorbass })
    {
        natives::flcache::setEnabled (false);
        const auto plain = natives::makeChannel (kind, fl);
        natives::flcache::setEnabled (true);
        natives::flcache::clear();
        const auto cold = natives::makeChannel (kind, fl);
        const auto warm = natives::makeChannel (kind, fl);
        CHECK (plain.has_value() == cold.has_value());
        CHECK (cold.has_value() == warm.has_value());
        if (plain && cold && warm)
        {
            CHECK (*cold == *plain);
            CHECK (*warm == *plain);
            CHECK (cold->pluginState == plain->pluginState);
        }
    }
    natives::flcache::clear();
}

// --- follow-up 5c: the start-up settings writes left on the message thread go through safewrite's writer thread --------
TEST (startupwrites190zsB_off_the_message_thread)
{
    using namespace i18ntest;
    const auto main = readFile ("src/ui/MainComponent.cpp");
    CHECK (main.find ("safewrite::replaceWithTextLater (counter, juce::String (shown + 1));") != std::string::npos);                  // windows-tip.txt
    CHECK (main.find ("safewrite::replaceWithTextLater (file, juce::String (JUCE_APPLICATION_VERSION_STRING) + \"\\n\");") != std::string::npos); // defaults-seen.txt
    const auto host = readFile ("src/engine/PluginHost.cpp");
    CHECK (host.find ("safewrite::replaceWithTextLater (retried, \"3\\n\");") != std::string::npos); // scan-retry.txt
    const auto browser = readFile ("src/ui/BrowserComponent.cpp");
    // the view files: every writer through the writer thread (one order per file), every reader sees what waits
    CHECK (browser.find ("safewrite::replaceWithText (file, lynx::utf8text::toJuce (v.toText()))") == std::string::npos);
    CHECK (browser.find ("safewrite::replaceWithText (file(), lynx::utf8text::toJuce (v.toText()))") == std::string::npos);
    CHECK (browser.find ("safewrite::replaceWithText (SampleBrowserHost::file()") == std::string::npos);
    CHECK (browser.find ("safewrite::loadTextLatest (viewFile (Role::samples))") != std::string::npos);
    // the indexer's hand-off file: written by the watcher's thread (startChild), not in start()
    const auto start = browser.find ("    bool start (const std::vector<std::string>& folders)");
    const auto child = browser.find ("    bool startChild (const juce::String& rootsText)");
    CHECK (start != std::string::npos && child != std::string::npos);
    if (start != std::string::npos && child != std::string::npos)
    {
        CHECK (browser.substr (start, child - start).find ("replaceWithText (indexRootsFile()") == std::string::npos);
        CHECK (browser.substr (child, 1200).find ("replaceWithText (indexRootsFile(), rootsText)") != std::string::npos);
    }
}
