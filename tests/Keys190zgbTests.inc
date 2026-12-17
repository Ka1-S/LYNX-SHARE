// Round 190zg-b (0.1.35 UX part 3, sub-round B): the Audio editor's and the Tracker's keys in the key map (ledger
// C-audioEditor 39ca92, C-tracker 0ab5c1). FL Edison's defaults from Edison_x64.dll's menu ShortCut values; the key map's
// typing-keyboard rule keeps plain letters for the notes while the typing keyboard is on (R no longer records at once).

namespace keys190zgb
{
using namespace lynx::keys;

inline bool has (const KeyMap& map, const char* id, Chord c)
{
    const auto& chords = map.chordsFor (id);
    return std::find (chords.begin(), chords.end(), c) != chords.end();
}
} // namespace keys190zgb

TEST (keys190zgb_audio_editor_actions_have_fl_edisons_keys)
{
    using namespace lynx::keys;
    using keys190zgb::has;
    const KeyMap map (lynx::oskeys::Platform::flReference());
    // Edison's WAVOptionsMenu (Delphi ShortCut: 0x4000 Ctrl, 0x2000 Shift, 0x8000 Alt + the virtual key)
    struct Row
    {
        const char* id;
        Chord chord;
    };
    const Row rows[] = {
        { "audioEditor.open", { 'O', ctrl } },               // LoadSampleMenu 16463
        { "audioEditor.saveAs", { 'S', ctrl } },             // SaveSampleMenu 16467
        { "audioEditor.properties", { f2, none } },          // WAVPropMenu 113
        { "audioEditor.cut", { 'X', ctrl } },                // WCutMenu 16472
        { "audioEditor.copy", { 'C', ctrl } },               // WCopyMenu 16451
        { "audioEditor.pasteInsert", { 'V', ctrl } },        // WPasteMenu 16470
        { "audioEditor.pasteReplace", { 'V', alt } },        // WRPasteMenu 32854
        { "audioEditor.pasteMix", { 'V', shift } },          // WMPasteMenu 8278
        { "audioEditor.pasteMixEnvelope", { 'V', (std::uint8_t) (ctrl | shift) } }, // WEMPasteMenu 24662
        { "audioEditor.pasteMixSpectral", { 'V', (std::uint8_t) (ctrl | alt) } },   // WSMPasteMenu 49238
        { "audioEditor.pasteStretch", { 'T', (std::uint8_t) (ctrl | shift) } },     // WSPasteMenu 24660
        { "audioEditor.pasteDrum", { 'T', shift } },         // WDPasteMenu 8276
        { "audioEditor.clear", { del, shift } },             // WClearMenu 8238
        { "audioEditor.delete", { del, none } },             // WDelMenu 46
        { "audioEditor.trim", { del, ctrl } },               // WTrimMenu 16430
        { "audioEditor.deleteAfterLoop", { del, alt } },     // DelAfterLoopMenu 32814
        { "audioEditor.insertSilence", { insert, none } },   // WSilenceMenu 45
        { "audioEditor.clickFree", { 'C', none } },          // CFEditingMenu 67
        { "audioEditor.cancelEnvelopes", { 'E', alt } },     // CancelVolMapMenu 32837
        { "audioEditor.addPoints", { 'P', none } },          // VolMapAddPointsMenu 80
        { "audioEditor.mixdownEnvelopes", { 'E', ctrl } },   // MixVolMapMenu 16453
        { "audioEditor.amp", { 'A', alt } },                 // AmpMenu 32833
        { "audioEditor.normalize", { 'N', ctrl } },          // NormalizeMenu 16462
        { "audioEditor.fadeIn", { 'F', ctrl } },             // FadeInMenu 16454
        { "audioEditor.fadeOut", { 'F', alt } },             // FadeOutMenu 32838
        { "audioEditor.reverse", { left, alt } },            // ReverseMenu 32805
        { "audioEditor.stretch", { 'T', alt } },             // StretchMenu 32852
        { "audioEditor.drumStretch", { 'T', ctrl } },        // DLStretchMenu 16468
        { "audioEditor.claw", { 'W', alt } },                // ClawMachineMenu 32855
        { "audioEditor.acquireThreshold", { 'N', alt } },    // GetNoiseThresMenu 32846
        { "audioEditor.reverb", { 'R', ctrl } },             // ReverbMenu 16466
        { "audioEditor.blur", { 'B', ctrl } },               // BlurMenu 16450
        { "audioEditor.equalize", { 'Q', ctrl } },           // EqualizeMenu 16465
        { "audioEditor.acquireNoiseProfile", { 'U', alt } }, // DenoisePrintMenu 32853
        { "audioEditor.denoise", { 'U', ctrl } },            // DenoiseMenu 16469
        { "audioEditor.matchSpectrum", { 'M', ctrl } },      // SpecMatchMenu 16461
        { "audioEditor.tuneLoop", { 'L', ctrl } },           // LoopToolMenu 16460
        { "audioEditor.addRegion", { 'M', alt } },           // AddRgnMenu 32845
        { "audioEditor.addMarker", { 'M', none } },          // AddMarkerMenu 77
        { "audioEditor.setLoop", { 'L', alt } },             // AddLoopMenu 32844
        { "audioEditor.deleteMarkers", { del, (std::uint8_t) (ctrl | shift) } }, // DelRegionsMenu 24622
        { "audioEditor.renameAll", { f2, ctrl } },           // RenameRegionsMenu 16497
        { "audioEditor.autoSlice", { 'S', alt } },           // AutoMediumMenu 32851
        { "audioEditor.spectrum", { 'S', none } },           // ViewSpecMenu 83
        { "audioEditor.snapGrid", { '1', none } },           // SnapGridMenu 49 ... SnapPeriodMenu 53
        { "audioEditor.snapRegions", { '2', none } },
        { "audioEditor.snapSamples", { '3', none } },
        { "audioEditor.snapZeroCrossing", { '4', none } },
        { "audioEditor.snapPitchPeriod", { '5', none } },
        { "audioEditor.deselect", { up, none } },            // DeselMenu 38
        { "audioEditor.selectZoomed", { 'A', ctrl } },       // SelZoomMenu 16449
        { "audioEditor.selectPreviousRegion", { left, none } }, // SelPrevRegionMenu 37
        { "audioEditor.selectNextRegion", { right, none } }, // SelNextRegionMenu 39
        { "audioEditor.zoomIn", { pageUp, none } },          // ZoomInMenu 33
        { "audioEditor.zoomOut", { pageDown, none } },       // ZoomOutMenu 34
        { "audioEditor.zoomOutFull", { home, none } },       // ZoomOutFullMenu 36
        { "audioEditor.zoomSelection", { end, none } },      // ZoomSelMenu 35
        { "audioEditor.zoomLeft", { left, ctrl } },          // ZoomLSelMenu 16421
        { "audioEditor.zoomRight", { right, ctrl } },        // ZoomRSelMenu 16423
        { "audioEditor.playStop", { space, none } },         // PlayBtn hint '^^Space'
        { "audioEditor.record", { 'R', none } },             // RecBtn hint '^^R'
        { "audioEditor.loop", { 'L', none } },               // LoopBtn hint '^^L'
        { "audioEditor.follow", { 'A', none } },             // AutoScrollBtn hint '^^A'
        { "audioEditor.slave", { 'H', none } },              // SyncBtn hint '^^H'
        { "audioEditor.muteInput", { 'I', none } },          // SoundBtn hint '^^I'
    };
    for (const auto& r : rows)
    {
        const auto* a = findAction (r.id);
        CHECK (a != nullptr);
        if (a == nullptr)
            continue;
        CHECK (a->context == Context::audioEditor);
        if (! has (map, r.id, r.chord))
            std::printf ("  %s lacks %s\n", r.id, toString (r.chord).c_str());
        CHECK (has (map, r.id, r.chord));
        // the menus show Edison's key: it comes first
        CHECK (! map.chordsFor (r.id).empty() && map.chordsFor (r.id).front() == r.chord);
        CHECK (map.find (r.chord, Context::audioEditor, false) == r.id);
    }
    // LYNX's earlier keys that Edison does not use stay as second keys; Home / End are Edison's zooms
    CHECK (has (map, "audioEditor.delete", { backspace, none }) && has (map, "audioEditor.deselect", { escape, none }));
    CHECK (has (map, "audioEditor.zoomOutFull", { 'F', none }) && has (map, "audioEditor.zoomIn", { '=', shift }) && has (map, "audioEditor.zoomOut", { '-', none }));
    CHECK (has (map, "audioEditor.nextEnvelope", { 'E', none }));
    CHECK (map.chordsFor ("audioEditor.cursorStart").empty() && map.chordsFor ("audioEditor.cursorEnd").empty() && map.chordsFor ("audioEditor.selectAll").empty());
    // no two Audio editor actions share a key
    for (const auto& [x, y] : map.conflicts())
        CHECK (findAction (x)->context != Context::audioEditor && findAction (y)->context != Context::audioEditor);
}

TEST (keys190zgb_typing_keyboard_keeps_the_letters_and_remaps_follow)
{
    using namespace lynx::keys;
    KeyMap map (lynx::oskeys::Platform::flReference());
    // typing keyboard off: R records, 1 snaps to the grid; on: they are the piano's (no action), modified keys still act
    CHECK (map.find ({ 'R', none }, Context::audioEditor, false) == "audioEditor.record");
    CHECK (map.find ({ 'R', none }, Context::audioEditor, true).empty());
    CHECK (map.find ({ '1', none }, Context::audioEditor, true).empty());
    CHECK (map.find ({ 'C', none }, Context::audioEditor, true).empty());
    CHECK (map.find ({ 'F', ctrl }, Context::audioEditor, true) == "audioEditor.fadeIn");
    CHECK (map.find ({ space, none }, Context::audioEditor, true) == "audioEditor.playStop");
    CHECK (map.find ({ del, ctrl }, Context::audioEditor, true) == "audioEditor.trim");
    // a remap moves the key: the old one no longer records
    map.setChords ("audioEditor.record", { { 'R', (std::uint8_t) (ctrl | shift) } });
    CHECK (map.find ({ 'R', (std::uint8_t) (ctrl | shift) }, Context::audioEditor, false) == "audioEditor.record");
    CHECK (map.find ({ 'R', none }, Context::audioEditor, false) != "audioEditor.record");
    // outside the editor its keys do nothing of its own
    CHECK (map.find ({ 'F', ctrl }, Context::playlist, false).rfind ("audioEditor.", 0) != 0);
    CHECK (map.find ({ 'P', none }, Context::global, false) != "audioEditor.addPoints");
}

TEST (keys190zgb_tracker_keys_are_key_map_actions)
{
    using namespace lynx::keys;
    using keys190zgb::has;
    KeyMap map (lynx::oskeys::Platform::flReference());
    struct Row
    {
        const char* id;
        Chord chord;
    };
    const Row rows[] = {
        { "tracker.edit", { 'E', ctrl } },
        { "tracker.octaveUp", { numpadMultiply, none } },
        { "tracker.octaveDown", { numpadDivide, none } },
        { "tracker.editStepUp", { numpadMultiply, ctrl } },
        { "tracker.editStepDown", { numpadDivide, ctrl } },
        { "tracker.transposeUp", { up, ctrl } },
        { "tracker.transposeDown", { down, ctrl } },
        { "tracker.transposeOctaveUp", { up, (std::uint8_t) (ctrl | shift) } },
        { "tracker.transposeOctaveDown", { down, (std::uint8_t) (ctrl | shift) } },
        { "tracker.addColumn", { right, alt } },
        { "tracker.removeColumn", { left, alt } },
        { "tracker.nextTrack", { tab, none } },
        { "tracker.previousTrack", { tab, shift } },
        { "tracker.selectAll", { 'A', ctrl } },
        { "tracker.copy", { 'C', ctrl } },
        { "tracker.cut", { 'X', ctrl } },
        { "tracker.paste", { 'V', ctrl } },
        { "tracker.interpolate", { 'I', ctrl } },
        { "tracker.clear", { del, none } },
        { "tracker.insertRow", { insert, none } },
        { "tracker.deleteRow", { backspace, none } },
    };
    for (const auto& r : rows)
    {
        const auto* a = findAction (r.id);
        CHECK (a != nullptr && a->context == Context::tracker);
        CHECK (has (map, r.id, r.chord));
        CHECK (map.find (r.chord, Context::tracker, true) == r.id); // (no plain letter: the typing keyboard never takes them)
    }
    // "Add a note column (Alt+Right)" follows a remap
    map.setChords ("tracker.addColumn", { { right, (std::uint8_t) (alt | shift) } });
    CHECK (lynx::keytext::actionLabel (map, "tracker.addColumn", lynx::modmap::Os::windows) == "Shift+Alt+Right"
           || lynx::keytext::actionLabel (map, "tracker.addColumn", lynx::modmap::Os::windows) == "Alt+Shift+Right");
}

TEST (keys190zgb_editors_read_their_keys_from_the_key_map)
{
    // the editors' keyPressed ask the key map: no single-letter literal acts on its own any more
    const auto audio = i18ntest::readFile ("src/ui/AudioEditor.cpp");
    const auto at = audio.find ("bool keyPressed (const juce::KeyPress& k) override");
    CHECK (at != std::string::npos);
    const auto body = audio.substr (at, audio.find ("bool runKeyAction (const std::string& id)", at) - at);
    for (const char* letter : { "c == 'r'", "c == 'l'", "c == 's'", "c == 'm'", "c == 'e'", "c == 'f'", "c >= '1'", "c == '+'" })
        CHECK (body.find (letter) == std::string::npos);
    CHECK (body.find ("keys::Context::audioEditor") != std::string::npos);
    const auto tracker = i18ntest::readFile ("src/ui/TrackerComponent.cpp");
    CHECK (tracker.find ("keys::Context::tracker") != std::string::npos);
    CHECK (tracker.find ("ui::keytext::action (\"tracker.addColumn\")") != std::string::npos);
    // the menus' key columns come from the key map (Undo / Redo are the editor's fixed keys)
    CHECK (audio.find ("\"\\tCtrl+X\"") == std::string::npos && audio.find ("\"\\tM\"") == std::string::npos && audio.find ("\"\\tF\"") == std::string::npos);
}

TEST (keys190zgb_mixer_menu_keys_come_from_the_key_map)
{
    // K-consistency ea7f32: the Mixer track menu's key column follows a remap (it wrote FL's default keys)
    const auto mixer = i18ntest::readFile ("src/ui/MixerComponent.cpp");
    for (const char* stale : { "\"\\tAlt+W\"", "\"\\tCtrl+E\"", "\"\\tShift+E\"", "\"\\tCtrl+L\"", "\"\\tCtrl+Shift+L\"", "\"\\tAlt+L\"", "\"\\tAlt+S\"",
                               "\"\\tAlt+Left\"", "\"\\tAlt+Right\"", "\"\\tAlt+R\"", "\"\\tShift+Alt+R\"", "\"\\tCtrl+Shift+S\"" })
        CHECK (mixer.find (stale) == std::string::npos);
    CHECK (mixer.find ("mixerKey (\"mixer.waveforms\")") != std::string::npos);
}
