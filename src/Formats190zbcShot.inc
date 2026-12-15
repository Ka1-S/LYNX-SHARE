// Round 190zb_c (sub-round c of 190zb: formats, Edison undo, fast scan, export options, grooves, missing files).
// LYNX --formats190zbcshot <outdir>: off screen, nothing saved to the settings, the windows this round changed, at 100 %
// and @150, with <outdir>/formats190zbc-checks.txt (one "ok" / "FAIL" line per check, result=OK / FAIL):
//   edison-menu.png / edison-menu.txt  the audio editor's main menu after two edits: Edit has FL Edison's Undo backwards
//                                       (Ctrl+Alt+Z), Undo (Ctrl+Z), Undo history, Undo mix (envelope) / (spectral) ›
//                                       and Enable undo for large samples (Edison_x64.dll EditMenu, REA round 190zb_c)
//   edison-undomix-spectral.png        the Undo mix (spectral) tool on the oldest state (Edison's TMEEQToolForm, shared
//                                       with Paste mix (spectral))
//   pluginmanager-fastscan.png         the Plugin manager with "Verify plugins" unticked and a Not verified row (FL's
//                                       Plugin Manager: chkVerifyPlugins beside "Find installed plugins")
//   export.png                         the export window's right column with Resampling (FL's TRenderForm Quality ›
//                                       Resampling, QualityInterpolationCombo) and Dither off by default
//   groovepool.png                     the Groove Pool after a binary .agr file was imported (LYNX's Clip-launch pool)
//   missingfiles-candidates.png        the Missing files window: a row with three copies found, best match first
// No FL window is copied: each mirrors the FL form named above (DFM dumps in edscr167/dfmall) in LYNX's own look.

bool runFormats190zbcShot (const juce::String& outDir)
{
    using namespace lynx;
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
    const juce::File dir (outDir);
    dir.createDirectory();
    juce::StringArray checks;
    bool allOk = true;
    const auto check = [&checks, &allOk] (const juce::String& what, bool ok) {
        checks.add ((ok ? "ok   " : "FAIL ") + what);
        allOk = allOk && ok;
    };
    const auto both = [&dir] (juce::Component& c, const juce::String& name) {
        savePng (lynx::shot::paint (c, lynx::theme::panel), dir.getChildFile (name + ".png").getFullPathName());
        savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), dir.getChildFile (name + "@150.png").getFullPathName());
    };
    AudioEngine engine (false);

    // --- Edison: Edit menu and Undo mix (spectral) ---------------------------------------------------------------
    {
        audioedit::Document d;
        d.title = "Shot";
        d.audio.sampleRate = 44100.0;
        const std::size_t frames = 44100;
        d.audio.channels.assign (2, std::vector<float> (frames));
        for (std::size_t i = 0; i < frames; ++i)
        {
            const auto t = (double) i / 44100.0;
            const auto v = (float) (0.5 * std::sin (2.0 * 3.141592653589793 * 220.0 * t) * std::exp (-t * 3.0));
            d.audio.channels[0][i] = v;
            d.audio.channels[1][i] = v * 0.8f;
        }
        auto editor = lynx::makeAudioEditorForSnapshot (engine, d, false);
        editor->setSize (1120, 600);
        auto panel = lynx::audioEditorUndoMixSpectralForSnapshot (*editor, 2, 2); // (two Reverse edits: 3 states)
        check ("edison_undo_mix_spectral_panel", panel != nullptr);
        if (panel != nullptr)
        {
            if (panel->getWidth() <= 0)
                panel->setSize (560, 420);
            both (*panel, "edison-undomix-spectral");
        }
        const auto lines = lynx::audioEditorMenuForSnapshot (*editor);
        dir.getChildFile ("edison-menu.txt").replaceWithText (lines.joinIntoString ("\n") + "\n");
        const auto has = [&lines] (const char* text) { // (the menu in the language of the run: --lang)
            for (const auto& l : lines)
                if (l.contains (tr (text)))
                    return true;
            return false;
        };
        check ("edison_menu_undo_backwards", has ("Undo backwards"));
        check ("edison_menu_undo_mix_envelope", has ("Undo mix (envelope)"));
        check ("edison_menu_undo_mix_spectral", has ("Undo mix (spectral)"));
        check ("edison_menu_large_samples", has ("Enable undo for large samples"));
        saveMenus (juce::StringArray { "Edison" }, std::vector<juce::PopupMenu> { lynx::audioEditorMainMenuForSnapshot (*editor) },
                   dir.getChildFile ("edison-menu.png").getFullPathName());
    }

    // --- the Plugin manager: Verify plugins off, a Not verified row -----------------------------------------------
    if (auto manager = lynx::makePluginManagerPanelForFastScanShot (engine))
    {
        if (manager->getWidth() <= 0)
            manager->setSize (960, 560);
        both (*manager, "pluginmanager-fastscan");
        check ("plugin_manager_fast_scan_panel", true);
    }
    else
        check ("plugin_manager_fast_scan_panel", false);

    // --- the export window: Resampling and Dither -----------------------------------------------------------------
    if (auto exportPanel = lynx::makeExportPanel (engine, 0))
    {
        both (*exportPanel, "export");
        check ("export_dither_off_by_default", exportopts::Options {}.dither == exportopts::DitherMode::none);
        check ("export_resampling_default", exportopts::Options {}.resampling == 5);
    }

    // --- the Groove Pool after a binary groove file (written here, the layout of core/Groove.cpp) --------------------
    {
        std::vector<std::uint8_t> b;
        const auto u8 = [&b] (int v) { b.push_back ((std::uint8_t) v); };
        const auto i32 = [&u8] (std::int32_t v) { for (int i = 0; i < 4; ++i) u8 ((int) ((std::uint32_t) v >> (8 * i) & 0xFF)); };
        const auto f32 = [&i32] (float v) { std::uint32_t u; std::memcpy (&u, &v, 4); i32 ((std::int32_t) u); };
        const auto f64 = [&u8] (double v) { std::uint64_t u; std::memcpy (&u, &v, 8); for (int i = 0; i < 8; ++i) u8 ((int) (u >> (8 * i) & 0xFF)); };
        const auto tag = [&b, &u8] (const std::string& n, int flags) { u8 (0); u8 (flags); u8 ((int) n.size()); b.insert (b.end(), n.begin(), n.end()); };
        const auto wide = [&i32, &u8] (const std::string& s) { i32 ((std::int32_t) s.size()); for (const auto c : s) { u8 (c); u8 (0); } };
        const auto field = [&] (const std::string& n, int kind, const std::string& type) { wide (n); u8 (kind); if (kind == 0) { u8 (0); u8 ((int) type.size()); b.insert (b.end(), type.begin(), type.end()); } };
        for (const int c : { 0xAB, 0x1E, 0x56, 0x78, 3, 0x99, 0, 0, 0 })
            u8 (c);
        tag ("Groove", 0); i32 (14);
        tag ("Groove", 0); i32 (4); field ("Name", 0, "RemoteableString"); field ("Clip", 0, "RemoteableSlot"); field ("Grid", 0, "RemoteableEnum"); field ("TimingAmount", 0, "UserFloat");
        tag ("RemoteableString", 0); i32 (1); field ("Value", 0x14, {});
        tag ("RemoteableSlot", 0); i32 (1); field ("Value", 0, "Slot<Compound>");
        tag ("Slot<Compound>", 0); i32 (-1);
        tag ("MidiClip", 9); i32 (2); field ("Loop", 0, "Loop"); field ("Notes", 0, "MidiNotes");
        tag ("Loop", 1); i32 (2); field ("LoopStart", 0, "RemoteableDouble"); field ("LoopEnd", 0, "RemoteableDouble");
        tag ("RemoteableDouble", 0); i32 (1); field ("Value", 0x17, {});
        tag ("MidiNotes", 0); i32 (1); field ("KeyTracks", 0, "RemoteableList");
        tag ("RemoteableList", 0); i32 (-1);
        tag ("KeyTrack", 0); i32 (1); field ("Notes", 0, "RemoteableArray");
        tag ("RemoteableArray", 0); i32 (-3);
        tag ("MidiNoteEvent", 1); i32 (2); field ("Time", 0x17, {}); field ("Velocity", 0x12, {});
        tag ("RemoteableEnum", 0); i32 (1); field ("Value", 0x11, {});
        tag ("UserFloat", 0); i32 (1); field ("Value", 0x12, {});
        wide ("Shuffle 62 (binary)");
        i32 (1); tag ("MidiClip", 9); i32 (0);
        f64 (0.0); f64 (2.0);
        i32 (1); tag ("KeyTrack", 0); i32 (0);
        i32 (8); tag ("MidiNoteEvent", 1);
        for (int i = 0; i < 8; ++i) { f64 (i * 0.25 + (i % 2 == 1 ? 0.06 : 0.0)); f32 (i % 2 == 0 ? 120.0f : 80.0f); }
        tag ("", 0); tag ("", 0);
        i32 (3); f32 (100.0f);
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-formats190zbc-shot.agr");
        file.replaceWithData (b.data(), b.size());
        const auto id = lynx::importGrooveFile (engine, file);
        file.deleteFile();
        check ("groove_binary_agr_imported", id != 0 && engine.getSong().grooves.grooves.size() == 1
                                                 && engine.getSong().grooves.grooves[0].points.size() == 8);
        auto pool = lynx::makeGroovePool (engine);
        pool->setSize (640, lynx::groovePoolHeight (engine));
        both (*pool, "groovepool");
        const auto exported = dir.getChildFile ("groovepool-export.agr");
        if (! engine.getSong().grooves.grooves.empty())
            check ("groove_export_written", lynx::exportGrooveFile (engine.getSong().grooves.grooves[0], exported) && exported.getSize() > 0);
    }

    // --- Missing files: candidates best first ---------------------------------------------------------------------
    {
        MissingFilesInfo info;
        info.projectName = "Shot";
        MissingFile kick;
        kick.path = "C:\\Users\\someone\\Samples\\Drums\\Kicks\\Kick 01.wav";
        kick.usedBy = { "Kick" };
        MissingFile snare;
        snare.path = "C:\\Users\\someone\\Samples\\Drums\\Snare 02.wav";
        snare.usedBy = { "Snare" };
        info.files = { kick, snare };
        auto panel = lynx::makeMissingFilesPanelForCandidatesShot (info, 0, { "D:\\Backup\\Kick 01.wav", "D:\\Library\\Drums\\Kicks\\Kick 01.wav",
                                                                              "E:\\Old\\Kicks\\Kick 01.wav" });
        both (*panel, "missingfiles-candidates");
        MissingFile m;
        m.path = kick.path;
        const auto ranked = rankCandidates (m, { "D:\\Backup\\Kick 01.wav", "D:\\Library\\Drums\\Kicks\\Kick 01.wav", "E:\\Old\\Kicks\\Kick 01.wav" });
        check ("missing_candidates_best_first", ranked.size() == 3 && ranked[0] == "D:\\Library\\Drums\\Kicks\\Kick 01.wav");
    }

    dir.getChildFile ("formats190zbc-checks.txt").replaceWithText (checks.joinIntoString ("\n") + "\nresult=" + (allOk ? "OK" : "FAIL") + "\n");
    return allOk;
}
