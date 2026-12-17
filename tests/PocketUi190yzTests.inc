// Round 190yz (0.1.35, owner decision 4 a): the FL Studio Mobile module pages of 18 more Pocket effects
// (src/ui/PocketEditors190yz.inc; the pages themselves are checked by --selftest "pocketui190yz", src/PocketUi190yzCheck.inc).
// Every caption the pages mark for translation has an entry in every language table, and every new page is registered
// as the effect's window.
TEST (pocketui190yz_page_captions_are_translated_and_pages_registered)
{
    using namespace i18ntest;
    // (round 190zv-C1: and FL Studio Mobile's SuperSaw page, src/ui/PocketSuperSawPage.inc, its tr ("...") texts too)
    const auto saw = readFile ("src/ui/PocketSuperSawPage.inc");
    const auto pages = readFile ("src/ui/PocketEditors190yz.inc") + saw;
    std::set<std::string> keys;
    for (std::size_t at = pages.find ("TR_NOOP (\""); at != std::string::npos; at = pages.find ("TR_NOOP (\"", at + 1))
    {
        const auto from = at + 10;
        keys.insert (pages.substr (from, pages.find ('"', from) - from));
    }
    for (std::size_t at = saw.find ("tr (\""); at != std::string::npos; at = saw.find ("tr (\"", at + 1))
    {
        const auto from = at + 5;
        keys.insert (saw.substr (from, saw.find ('"', from) - from));
    }
    CHECK (keys.count ("ModWheel Amount") == 1 && keys.count ("{0} Voices") == 1);
    CHECK (keys.size() > 60);
    int tables = 0, missing = 0;
    for (const auto& entry : std::filesystem::directory_iterator ("resources/i18n"))
    {
        if (entry.path().extension() != ".txt")
            continue;
        ++tables;
        std::vector<std::string> duplicates;
        const auto table = parseTable (readFile (entry.path()), duplicates);
        for (const auto& k : keys)
            if (const auto it = table.find (k); it == table.end() || it->second.empty())
                if (++missing <= 10)
                    std::printf ("  %s: no \"%s\"\n", entry.path().stem().string().c_str(), k.c_str());
    }
    CHECK (tables == 14);
    CHECK (missing == 0);
    CHECK (readFile ("src/ui/ChannelSettings.cpp").find ("#include \"ui/PocketSuperSawPage.inc\"") != std::string::npos);
    const auto editors = readFile ("src/ui/ProEditors.cpp");
    for (const auto* cls : { "PocketCompressorEditor", "PocketAutoduckEditor", "PocketFlangerEditor", "PocketPhaserEditor", "PocketSpacerEditor",
                             "PocketSpreaderEditor", "PocketTremoloEditor", "PocketWowFlutterEditor", "PocketWaveshaperEditor", "PocketCombEditor",
                             "PocketGraphicEqEditor", "PocketMultibandEditor", "PocketTapeStopEditor", "PocketEqEditor", "PocketFilterEditor",
                             "PocketReverb2Editor", "PocketReverbEditor" })
        CHECK (editors.find (std::string ("std::make_unique<") + cls + ">") != std::string::npos);
}
