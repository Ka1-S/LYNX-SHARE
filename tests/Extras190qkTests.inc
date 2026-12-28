// Round 190qk: which LYNX extras are on by default, and how a profile follows a default (core/ExtrasDefaults.h). The
// preferences' own initial values are checked against the list by --selftest's item extras190qk (the UI ones live in the
// app); here the list itself and the ui-options.txt rules.

#include "core/ExtrasDefaults.h"

TEST (extras190qk_default_lists)
{
    using namespace lynx;
    std::set<std::string_view> ids;
    for (const auto& item : extras::items)
        ids.insert (item.id);
    // every id the lists name is an extra of the page, once
    std::set<std::string_view> named;
    for (const auto id : extras::onSince0132)
        CHECK (ids.count (id) == 1 && named.insert (id).second);
    for (const auto id : extras::onBefore0132)
        CHECK (ids.count (id) == 1 && named.insert (id).second);
    // FL's own: on before 0.1.32 already. Round 191u: menus.flExact is the one switch FL-exact turns on to take LYNX's own
    // menu sections away (0.1.34's menus); it is off by default
    for (const auto id : extras::onInFlExact)
        CHECK (ids.count (id) == 1 && (extras::defaultOnBefore0132 (id) || id == "menus.flExact"));
    CHECK (! extras::defaultOn ("menus.flExact") && ! extras::defaultOnBefore0132 ("menus.flExact") && extras::flExactOn ("menus.flExact"));
    CHECK (std::size (extras::onSince0132) == 13); // (round 190rs: playlist.routingHints; round 190ti: PR #268's veil off, #360)
    // the five turned on are views only (none changes a key, click, file or sound; rollup 0.1.32 step 2 added PR #268's
    // veil; round 190ro took round 190qh's two Mixer views and PR #267's veil out again, below)
    for (const auto* id : { "pianoRoll.chordHighlight", "playlist.trackInserts",
                            "simple.projectName", "controlBar.liveScale" })
        CHECK (extras::defaultOn (id) && ! extras::defaultOnBefore0132 (id) && ! extras::flExactOn (id));
    // rollup 0.1.32 step 3, the owner's decisions: #287's MIDI drop (FL ignores a .mid dropped there), #238's track colors
    // and round 190qi's LYNX-only plugin / Browser lists are on too; FL-exact turns them off
    // round 190ro (EXTRAS-2.md ON-1): the gain handle that stays in view (only where FL shows none)
    for (const auto* id : { "playlist.midiDrop", "theme.tracksFromAccent", "plugins.recent", "plugins.oneRow", "browser.midiPreview",
                            "browser.tabCompletes", "playlist.gainHandleFollowsView",
                            // round 190ro (ON-2): new, empty Clip-launch projects only (tests/Extras190roTests.inc)
                            "project.clipLaunchStrips",
                            // round 190rs (G-01): the routing hint on unassigned track headers (text only)
                            "playlist.routingHints" })
        CHECK (extras::defaultOn (id) && ! extras::defaultOnBefore0132 (id) && ! extras::flExactOn (id));
    // the ones that change a gesture, a shortcut, a file or the sound stay off
    for (const auto* id : { "playlist.wheelZones", "editing.tempTools", "transport.wToStart", "detail.windowKey", "editing.muteKeyToggles", "editing.plainArrowsMove",
                            "playlist.rulerSeeksAnyTool", "playlist.rangeEdits", "playlist.headerWidth", "playlist.pointerClick",
                            "project.linkTracks", "mixer.followPlaylist",
                            "mixer.keepLostLinks", "record.lastLoopPassPlays", "playlist.clipLanesFolded", "mixer.loudness", "midi.gamepad",
                            "polyEdit.prepareOnOpen", "layout.trackOnly",
                            "playlist.shadeFadedAudio", "general.hoverValues", // (visual, but over the paint / idle CPU gates)
                            // rollup 0.1.32 step 2: rounds 190qo, 190qr, 190ld's audio editor wheel, 190qg's Grouped toolbar
                            "file.alwaysCollect", "export.noDialog", "editing.zoomAtSongPosition",
                            "file.saveWindowAlways", // round 190ue (PR #373): FL's Save as... of a saved project is the file dialog
                            "export.doneSound", "export.doneWindow", "audioEditor.wheelScrolls", "toolbar.grouped",
                            "editing.zoomKeysLynx", // round 190ro (D-2): FL 2026 zooms around the pointer, a second Shift+5 does nothing
                            // round 190ro (EXTRAS-2.md OFF-1): 19 px off every FL Mixer fader and meter, +1.6 % a column
                            "mixer.peakValues", "mixer.correlation",
                            // round 190ro: +17.7 % / +24.5 % a Playlist frame with a track selected (0.1.33: a cached veil)
                            "playlist.dimUnselectedTracks",
                            // round 190se (issue #323): FL 2026's double click on a sample only previews it
                            "browser.doubleClickAdds",
                            // round 190sr (issue #320): FL 2026's Alt+click on a slot opens the effect
                            "mixer.altClickDeletes",
                            // round 190sr (issue #273): FL 2026's Select tool only selects
                            "editing.selectToolResizes",
                            // round 190up (PR #384): FL 2026's Shift adds in stretch mode with Draw, toggles with Select
                            "pianoRoll.shiftSelectsInDraw" })
        CHECK (! extras::defaultOn (id) && ! extras::flExactOn (id));
    // FL-exact: FL's own two on, the stretched clips' loop (issue #25) off
    CHECK (extras::flExactOn ("general.escCloses") && extras::flExactOn ("general.startPage"));
    CHECK (! extras::flExactOn ("general.stretchedClipsLoop") && extras::defaultOn ("general.stretchedClipsLoop"));
    // every extra but the game controller and the Soft look (round 190qw: kept in the theme) is kept in ui-options.txt;
    // round 190zb: Value Scaling and the learn detection are MIDI settings (midi-settings.txt, read by the engine)
    for (const auto& item : extras::items)
        CHECK (extras::uiKeyOf (item).empty() == (item.id == "midi.gamepad" || item.id == "theme.softLook" || item.id == "theme.tracksFromAccent"
                                                  || item.id == "midi.valueScaling" || item.id == "midi.learnDetect"));
    // the Soft look (round 190qw) is off by default and in FL-exact
    CHECK (! extras::defaultOn ("theme.softLook") && ! extras::flExactOn ("theme.softLook"));
}

TEST (extras190qk_user_set_list_text)
{
    using namespace lynx;
    CHECK (extras::parseUserSet ("").empty());
    CHECK ((extras::parseUserSet (" a.b , c.d,,\r") == std::set<std::string> { "a.b", "c.d" }));
    CHECK (extras::userSetText ({ "z.z", "a.a" }) == "a.a,z.z");
    CHECK (extras::parseUserSet (extras::userSetText ({ "x.y", "p.q" })) == (std::set<std::string> { "x.y", "p.q" }));
}

TEST (extras190qk_a_0131_profile_follows_the_new_defaults)
{
    using namespace lynx;
    const auto kept = extras::userSet();
    // a 0.1.31 file (no list): every extra written, the user had switched the wheel zones on and Esc off
    std::vector<std::string> lines { "typingPiano=1",     "wheelZones=1",          "shadeFadedAudio=0",  "hoverValues=0",   "prChordHighlight=0",
                                     "trackInserts=0",    "simpleProjectName=0",   "liveScaleControl=0", "escClosesWindows=0", "startPage=1",
                                     "stretchedClipsLoop=1", "tempTools=0",       "pointerClickButton=0", "pointerClick=0" };
    extras::followDefaults (lines);
    CHECK (extras::userSet() == (std::set<std::string> { "general.escCloses", "playlist.wheelZones" }));
    const std::vector<std::string> after { "typingPiano=1",     "wheelZones=1",          "shadeFadedAudio=0",  "hoverValues=0",   "prChordHighlight=1",
                                           "trackInserts=1",    "simpleProjectName=1",   "liveScaleControl=1", "escClosesWindows=0", "startPage=1",
                                           "stretchedClipsLoop=1", "tempTools=0",       "pointerClickButton=0", "pointerClick=0" };
    CHECK (lines == after);
    // written again: the list holds the two the user set (and the values the defaults)
    const std::string text = "\nwheelZones=1\nshadeFadedAudio=0\nescClosesWindows=0\ntempTools=0";
    CHECK (extras::noteUserChoices (text) == "\nextrasUserSet=general.escCloses,playlist.wheelZones");
    extras::userSet() = kept;
}

TEST (extras190qk_the_users_choice_stays)
{
    using namespace lynx;
    const auto kept = extras::userSet();
    // 0.1.32's file: the user switched the inserts column off; the chord highlight was never set
    std::vector<std::string> lines { "trackInserts=0", "prChordHighlight=0", "extrasUserSet=playlist.trackInserts" };
    extras::followDefaults (lines);
    CHECK (lines[0] == "trackInserts=0" && lines[1] == "prChordHighlight=1");
    CHECK (extras::userSet() == std::set<std::string> { "playlist.trackInserts" });
    // an empty list (after Recommended): every extra at its default
    std::vector<std::string> reset { "trackInserts=0", "wheelZones=1", "extrasUserSet=" };
    extras::followDefaults (reset);
    CHECK (reset[0] == "trackInserts=1" && reset[1] == "wheelZones=0" && extras::userSet().empty());
    // a value switched back to its default stays in the list (the user set it), one away joins it
    extras::userSet() = { "playlist.trackInserts" };
    CHECK (extras::noteUserChoices ("\ntrackInserts=1\nprChordHighlight=0\nwheelZones=0")
           == "\nextrasUserSet=pianoRoll.chordHighlight,playlist.trackInserts");
    // keys are matched whole ("pointerClick" is not "pointerClickButton")
    extras::userSet().clear();
    CHECK (extras::noteUserChoices ("\npointerClick=1\npointerClickButton=0") == "\nextrasUserSet=");
    // a new profile: no lines, nothing to change, an empty list
    std::vector<std::string> none;
    extras::followDefaults (none);
    CHECK (none.empty() && extras::userSet().empty());
    extras::userSet() = kept;
}

// Round 190ro (EXTRAS-2.md OFF-1): the Mixer's peak values and correlation bars, on in the 0.1.32 rollup's steps 2-4, are off
// again. A profile written by such a build that never switched them (not in the user-set list) follows the new default;
// one whose user switched them (in the list) keeps the choice, on or off.
TEST (extras190ro_mixer_extras_off_again)
{
    using namespace lynx;
    const auto kept = extras::userSet();
    CHECK (! extras::defaultOn ("mixer.peakValues") && ! extras::defaultOn ("mixer.correlation"));
    CHECK (! extras::defaultOnBefore0132 ("mixer.peakValues") && ! extras::flExactOn ("mixer.correlation"));
    // a rollup build's file: both written at the old default (on), the user had only set the inserts column
    std::vector<std::string> followed { "mixerPeakValues=1", "mixerCorrelation=1", "trackInserts=0", "extrasUserSet=playlist.trackInserts" };
    extras::followDefaults (followed);
    CHECK ((followed == std::vector<std::string> { "mixerPeakValues=0", "mixerCorrelation=0", "trackInserts=0", "extrasUserSet=playlist.trackInserts" }));
    // the user switched the peak values off and then on again (it stays in the list), the bars were never touched
    std::vector<std::string> chosen { "mixerPeakValues=1", "mixerCorrelation=1", "extrasUserSet=mixer.peakValues" };
    extras::followDefaults (chosen);
    CHECK (chosen[0] == "mixerPeakValues=1" && chosen[1] == "mixerCorrelation=0");
    // a 0.1.31 file has neither key: nothing to change, nothing set
    std::vector<std::string> old { "wheelZones=0" };
    extras::followDefaults (old);
    CHECK (old == std::vector<std::string> { "wheelZones=0" } && extras::userSet().empty());
    // switched on from the page later: it joins the list when written
    CHECK (extras::noteUserChoices ("\nmixerPeakValues=1\nmixerCorrelation=0") == "\nextrasUserSet=mixer.peakValues");
    extras::userSet() = kept;
}

// Round 190ro (the coordinator's option (c), 11-26): PR #267's "Dim unselected tracks" is off by default again (its veil cost
// +17.7 % / +24.5 % a Playlist frame with a track selected). A profile from a 0.1.32 rollup build that never switched it follows
// the new off; one whose user switched it (in the user-set list) keeps the choice; a 0.1.31 file never had the key.
TEST (extras190ro_dim_unselected_off_again)
{
    using namespace lynx;
    const auto kept = extras::userSet();
    CHECK (! extras::defaultOn ("playlist.dimUnselectedTracks") && ! extras::defaultOnBefore0132 ("playlist.dimUnselectedTracks"));
    std::vector<std::string> followed { "dimUnselectedTracks=1", "darkenMutedTracks=1", "extrasUserSet=playlist.trackInserts" };
    extras::followDefaults (followed);
    CHECK (followed[0] == "dimUnselectedTracks=0" && followed[1] == "darkenMutedTracks=0"); // (#360: off since round 190ti)
    std::vector<std::string> chosen { "dimUnselectedTracks=1", "extrasUserSet=playlist.dimUnselectedTracks" };
    extras::followDefaults (chosen);
    CHECK (chosen[0] == "dimUnselectedTracks=1" && extras::userSet().count ("playlist.dimUnselectedTracks") == 1);
    extras::userSet().clear();
    CHECK (extras::noteUserChoices ("\ndimUnselectedTracks=1") == "\nextrasUserSet=playlist.dimUnselectedTracks");
    extras::userSet() = kept;
}

// Issue #360 (round 190ti): PR #268's "Darken switched-off tracks" is off by default (FL 2026 greys only the clips and header
// plates of the tracks a solo or an LED switches off, live check 11-30). A 0.1.32 profile that never switched it follows the
// new off; one whose user switched it keeps the choice.
TEST (extras190ti_darken_switched_off_tracks_off)
{
    using namespace lynx;
    const auto kept = extras::userSet();
    CHECK (! extras::defaultOn ("playlist.darkenMutedTracks") && ! extras::defaultOnBefore0132 ("playlist.darkenMutedTracks"));
    std::vector<std::string> followed { "darkenMutedTracks=1", "extrasUserSet=playlist.trackInserts" };
    extras::followDefaults (followed);
    CHECK (followed[0] == "darkenMutedTracks=0");
    std::vector<std::string> chosen { "darkenMutedTracks=1", "extrasUserSet=playlist.darkenMutedTracks" };
    extras::followDefaults (chosen);
    CHECK (chosen[0] == "darkenMutedTracks=1");
    extras::userSet() = kept;
}

// Round 193d (Discussion #486): "Show the Tracker" is new in 0.1.36 and on. A profile the page's FL-exact button set in 0.1.35
// (every extra in the user-set list, no line for this one) keeps the Tracker; the button pressed from now on hides it, for good.
TEST (extras193d_tracker_stays_for_an_fl_exact_profile)
{
    using namespace lynx;
    const auto kept = extras::userSet();
    CHECK (extras::defaultOn ("general.tracker") && ! extras::flExactOn ("general.tracker") && extras::gestureDefault ("general.tracker"));
    std::vector<std::string> before;
    std::string set;
    for (const auto& item : extras::items)
        if (const auto key = extras::uiKeyOf (item); ! key.empty() && item.id != "general.tracker")
        {
            before.push_back (std::string (key) + "=" + (extras::flExactOn (item.id) ? "1" : "0"));
            set += (set.empty() ? "" : ",") + std::string (item.id);
        }
    before.push_back ("extrasUserSet=" + set);
    auto after = before;
    extras::followDefaults (after);
    CHECK (after == before); // (every choice stays, and nothing switches the Tracker off)
    CHECK (extras::userSet().count ("general.tracker") == 0);
    // FL-exact pressed in this version: written as a choice, and kept
    CHECK (extras::noteUserChoices ("\ntrackerShown=0").find ("general.tracker") != std::string::npos);
    std::vector<std::string> now { "trackerShown=0", "extrasUserSet=general.tracker" };
    extras::followDefaults (now);
    CHECK (now[0] == "trackerShown=0");
    extras::userSet() = kept;
}
