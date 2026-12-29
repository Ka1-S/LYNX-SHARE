#include "ui/TempoDetectionDialog.h" // round 190zk-C
#include "ui/WorkflowExtras.h"
#include "engine/SafeText.h"
#include "engine/PluginSandbox.h" // round 190wx: crash-prone plugins in a separate process

#include <utility>
#include "core/WorkClock.h" // (issue #498)
#include "core/PluginTitle.h" // round 190zs (#522)
#include "core/InputExtras.h" // round 190yw
#include "core/WriteBlock.h" // round 191s
#include "core/Discover.h" // round 191u
#include "core/GaplessMp3.h" // round 190zb_c (G-audioDecode bc876b)
#include "core/ClipCues.h" // (issues #376, #377)
#include "ui/Theme.h" // (issue #422)
#include "ui/Motion.h" // (round 190yl: panelFade)
#include "core/EscClose.h"
#include "core/MarkerPlan.h" // round 190sv (#304)
#include "core/RulerGestures.h" // round 190nq (#227)
#include "core/Sections.h"      // round 190ol (P1)
#include "core/ChordLane.h"     // round 190pf (P13)

#include "core/TrackClips.h"
#include "core/TrackStates.h"
#include "core/TrackVersions.h" // round 190pe (P20)

#include "core/LaneView.h"
#include "core/SimpleTracks.h"
#include "core/LayoutStyle.h"
#include "core/LiveScaleControl.h" // round 190oo (O-5)
#include "core/MidiDrop.h"
#include "core/LoopAnalysis.h" // round 190kx
#include "core/PlaylistViewOptions.h"
#include "core/PlaylistTrackOps.h"
#include "core/PickerSelection.h"
#include "core/TakeCleanup.h"
#include "core/TransportEdit.h"
#include "core/MuteKeys.h"
#include "core/ArrowKeys.h" // round 190tb
#include "core/SaveExtras.h" // round 190qo (#215, #251)
#include "core/StartPage.h"
#include "core/TrackOnly.h"
#include "core/WheelZones.h"
#include "core/RangeEdit.h" // round 190pa (P14)
#include "core/ZoomAnchor.h" // round 190qr (#276)
#include "core/EditorFeel.h" // round 190ro (D-2: zoomanchor::lynxKeys)
#include "core/ExportDone.h" // round 190qr (#280)
#include "core/AutomationCreate.h" // round 194t (#594)
#include "core/PatternRename.h" // round 194t (#563 / #557)
#include "core/WindowTitle.h" // round 193b (#566)
#include "core/ClipHandle.h" // round 190qr (#274)
#include "core/MiddleLine.h" // round 192e (#277)
#include "core/PluginPicks.h" // round 190qi (rollup 0.1.32 step 3: the extras' switches)
#include "core/MidiPreview.h"
#include "core/BrowserTags.h"
#include "core/BrowserDoubleClick.h" // round 190se (issue #323)
#include "ui/BrowserComponent.h" // round 190vj
#include "ui/WindowPlaces.h" // round 192c
#include "ui/RecentDownloads.h" // round 190vj
#include "core/MarkerJump.h"  // round 190so (#312)
#include "core/MetronomeVoice.h" // round 190zb (F-metronome)
#include "core/CaptureCue.h"     // round 190zb (F-captureMidi)
#include "core/StepEdit.h"       // round 190zb (F-stepEdit)
#include "core/MixerRows.h"   // round 190so (#294, #295)
#include "core/PinnedTracks.h" // round 190so (#293)
#include "core/TrackSpacers.h" // round 190yr (#503)
#include "core/PastePreview.h" // round 190yv (B-Q2)
#include "core/ViewExtras.h"  // round 190so (#294, #305, #343)
#include "core/SlotAltClick.h" // round 190sr (issue #320)
#include "core/EditorGestures.h" // round 190sr (issue #273)
#include "core/TrackHeaderLayout.h" // round 190ss (#300)
#include "core/FadeDefaults.h" // round 190tr (#349)
#include "core/SliceExtras.h" // round 190st (#339, #340)
#include "core/FileMarkers.h" // round 190st (#316)
#include "core/RowGrid.h" // round 190y6 (#451)
#include "core/ClipWarp.h"    // round 190st (#314)
#include "core/StretchGrip.h" // round 190st (#291)
#include "core/LatencyTransport.h" // round 190te (#356)
#include "core/RoutingCables.h" // round 190sw (issue #292)
#include "core/OsPaste.h"       // round 190tp (issue #366)
#include "core/TrackMoveDrag.h" // round 190tp (issue #365)
#include "ui/SlotCopyDrag.h" // round 190ua (issue #370)
#include "core/RackGroup.h" // round 190ut (issue #390)
#include "core/RackOps.h"   // round 190vq (issue #407: patternclone::keepNames)
#include "core/OutputGuard.h" // round 190wm (issue #468)
#include "core/LoopGuard.h"   // round 191m (issue #468)
#include "core/MixerOps.h" // round 190zk: showSleepingSlots (LYNX extra "mixer.sleepingSlots")
#include "core/Pdc.h" // round 190zk: automatedSlotFade (LYNX extra "mixer.automatedSlotFade")
#include "core/TrackHeaderLayout.h" // round 190wm (issue #476: trackheader::ioOneClick)
#include "core/PlaylistMouseExtras.h" // round 190xm (#477, #489, #490)
#include "core/TrackerShown.h" // Discussion #486 (round 193d)
#include "core/StepPreview.h" // issue #536 (round 191k-B)
#include "engine/AudioEngine.h"
#include "engine/MidiFileIo.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"

namespace lynx::workflowextras
{
namespace
{
AudioEngine* boundEngine = nullptr;

// Track-only mode switched on in a project made with the Channel rack: one step gives each instrument its own track
void offerTracksForEveryInstrument()
{
    if (boundEngine == nullptr || ! trackonly::active())
        return;
    const auto count = trackonly::withoutTrack (boundEngine->getSong());
    if (count == 0)
        return;
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Track-only mode"),
                                        tr ("{0} instruments of this project have no track of their own. Give each one an instrument track now? (One step: Edit › Undo takes it back.)",
                                            { juce::String (count) }),
                                        tr ("Yes"), tr ("No"), nullptr, juce::ModalCallbackFunction::create ([] (int result) {
                                            if (result == 1 && boundEngine != nullptr)
                                                boundEngine->editSong ([] (Song& s) { trackonly::assignAll (s); });
                                        }));
}
} // namespace

void bind (AudioEngine* engine) { boundEngine = engine; }

bool channelRackOpened()
{
    // issue #246 (round 190oq): the Channel rack opens in Track-only mode too (FL keeps an instrument track's channel in
    // its Channel rack); a hint says what it lists, once per session
    static bool told = false;
    if (! trackonly::active() || std::exchange (told, true))
        return false;
    ui::postHint ({ tr ("Track-only mode: the Channel rack lists the instruments of the instrument tracks; each plays through its track's mixer track"), {} }, 4000);
    return true;
}

bool trackOnlySwitchedOn()
{
    // (the rack is hidden when the mode comes on, not again at every other switch)
    static bool last = false;
    const auto now = trackonly::active();
    return now && ! std::exchange (last, now);
}

void addLayoutItems (juce::PopupMenu& menu, bool patternLayout)
{
    menu.addSeparator();
    menu.addItem (tr ("Track-only mode (1 track = 1 instrument, the Channel rack hidden)"), patternLayout, trackonly::enabled(),
                  [] { setExtra ("layout.trackOnly", ! trackonly::enabled()); });
    // round 190qu (Discord 11-24, sidthenugget): a pattern project into 1 track = 1 instrument, with FL's Split by channel
    menu.addItem (tr ("Convert project to Track-only..."), patternLayout && boundEngine != nullptr, false, [] { runAction ("layout.convertTrackOnly"); });
}

// Round 190qu: "Convert project to Track-only" (trackonly::convertProject) after a confirmation; switches the mode on
static void convertToTrackOnly()
{
    if (boundEngine == nullptr)
        return;
    juce::AlertWindow::showOkCancelBox (
        juce::MessageBoxIconType::QuestionIcon, tr ("Convert project to Track-only"),
        tr ("Every pattern clip of the arrangement is split by channel (Patterns › Split by channel) and each part goes onto its instrument's own track, at the same place. The song sounds the same; one step: Edit › Undo takes it back. Track-only mode is switched on."),
        tr ("Convert"), tr ("Cancel"), nullptr, juce::ModalCallbackFunction::create ([] (int result) {
            if (result != 1 || boundEngine == nullptr)
                return;
            trackonly::ConvertReport report;
            boundEngine->editSong ([&report] (Song& s) { report = trackonly::convertProject (s); });
            if (! trackonly::enabled())
                setExtra ("layout.trackOnly", true);
            ui::postHint ({ tr ("Track-only: {0} clips on their instruments' tracks, {1} patterns split, {2} tracks made",
                                { juce::String (report.clipsMoved), juce::String (report.patternsSplit), juce::String (report.tracksMade) }), {} }, 5000);
        }));
}

// --- settings ---------------------------------------------------------------------------------------------------------
bool readUiOption (const juce::String& key, bool on)
{
    if (key == "wheelZones")
        wheelzones::setEnabled (on);
    else if (key == "tempTools")
        temptool::setEnabled (on);
    else if (key == "midiDrop")
        mididrop::setPlaylistDrop (on);
    else if (key == "trackOnly")
        trackonly::setEnabled (on);
    else if (key == "headerWidthDrag") // round 190jq (issue #164)
        headerwidth::draggable = on;
    else if (key == "pointerClickButton") // round 190jq (issue #191): the switch's button, then the switch
        pointerclick::buttonShown = on;
    else if (key == "pointerClick")
        pointerclick::on = on && pointerclick::buttonShown;
    else if (key == "clipLanesPattern") // round 190jq (issue #191.3)
        cliplanes::patternOn = on;
    else if (key == "clipLanesLive")
        cliplanes::liveOn = on;
    else if (key == "wToStart") // issue #195: REAPER's W goes to the start (LYNX extra)
        transportedit::setWGoesToStart (on);
    else if (key == "simpleLoopDetect") // round 190kx: Simple drops take the tempo and key found in the audio
        loopanalysis::dropDetects() = on;
    else if (key == "escClosesWindows") // issue #217 (round 190ng): FL's Esc closes the focused window
        escclose::enabled() = on;
    else if (key == "titleVersion") // round 193b (issue #566)
        windowtitle::versionShown = on;
    else if (key == "escClearsSelection") // round 190td (D1): the first Esc clears the selection
        escclose::clearsSelectionFirst() = on;
    else if (key == "trackClipsShown") // round 190ne: track clips listed in the pattern selector too (the Picker group's switch)
        trackclips::setShownInSelector (on);
    else if (key == "rulerSeeksAnyTool") // issue #227 (round 190nq, LYNX extra)
        ruler::seekWithAnyTool() = on;
    else if (key == "zoomAtSongPosition") // issue #276 (round 190qr, LYNX extra)
        zoomanchor::atSongPosition() = on;
    else if (key == "zoomKeysLynx") // round 190ro (D-2): round 190qe's zoom keys, a LYNX extra
        zoomanchor::lynxKeys() = on;
    else if (key == "exportDoneSound") // issue #280 (round 190qr, LYNX extra)
        exportdone::sound() = on;
    else if (key == "exportDoneWindow")
        exportdone::window() = on;
    else if (key == "automationEditorOnCreate") // issue #594 (round 194t, LYNX extra)
        autocreate::opensEditor() = on;
    else if (key == "patternRenamesTrack") // issues #563 / #557 (round 194t, LYNX extra)
        patternrename::renamesTrack() = on;
    else if (key == "clipGainInTitle") // issue #274 (round 192e, LYNX extra)
        cliphandle::gainInTitle() = on;
    else if (key == "gainHandleFollowsView") // issue #274 (round 190qr, LYNX extra)
        cliphandle::gainFollowsView() = on;
    else if (key == "sectionsLane") // round 190ol (P1): the Pattern layout's Sections lane
        sections::patternLaneOn() = on;
    else if (key == "chordLane") // round 190pf (P13): the Chord lane, every layout
        chordlane::laneOn() = on;
    else if (key == "prChordHighlight") // round 190pf (P13): the Piano roll lights the Chord lane's chord
        chordlane::pianoRollHighlight() = on;
    else if (key == "clipLanesFoldedLive") // round 190oo (CS O-3, LYNX extra)
        cliplanes::foldedOnOpen = on;
    else if (key == "liveScaleControl") // round 190oo (O-5, LYNX extra)
        livescale::shown = on;
    else if (key == "trackStates") // round 190op (P4, LYNX extra): Hide / Deactivate in the Pattern layout's menus
        trackstates::patternMenus() = on;
    else if (key == "trackVersions") // round 190pe (P20, LYNX extra): Track versions in the Pattern layout's track menu
        trackversions::patternMenus() = on;
    else if (key == "muteKeyToggles") // issue #249 (round 190oq, LYNX extra)
        mutekeys::setToggles (on);
    else if (key == "plainArrowsMove") // round 190tb (LYNX extra): the plain arrows move the selection in the Pattern layout
        arrowkeys::setPlainMoves (on);
    else if (key == "startPage") // issue #252 (round 190oq; on by default, FL-exact)
        startpage::setEnabled (on);
    else if (key == "rangeEdits") // round 190pa (P14, LYNX extra): Ctrl+Alt+drag ranges in the Pattern layout
        rangeedit::patternLayoutOn() = on;
    else if (key == "alwaysCollect") // issue #251 (round 190qo, LYNX extra)
        saveextras::setAlwaysCollect (on);
    else if (key == "exportNoDialog") // issue #215 (round 190qo, LYNX extra)
        saveextras::setExportNoDialog (on);
    else if (key == "saveWindowAlways") // PR #373 (round 190ue, LYNX extra)
        saveextras::setSaveWindowAlways (on);
    else if (key == "simpleDropStrip") // round 190qu (Discord 11-24): the Simple drop strip under the tracks, always
        simpletracks::dropStripAlways = on;
    else if (key == "crashProneSeparate") // round 190wx (C11): crash-prone plugins in a separate process
        setCrashProneSeparate (on);
    else if (key == "trackerShown") // Discussion #486 (round 193d)
        trackerview::shown = on;
    else if (key == "simpleTrackerTab") // round 190yl (C-simpleDock 18b4fd)
        simpletracks::trackerTab = on;
    else if (key == "pluginRecent") // round 190qi's lists (rollup 0.1.32 step 3: switches on the extras page)
        pluginpicks::recentShown() = on;
    else if (key == "pluginOneRow")
        pluginpicks::oneRowPerPlugin() = on;
    else if (key == "browserMidiPreview")
        midipreview::enabled() = on;
    else if (key == "browserTabCompletes")
        browsertags::tabCompletes() = on;
    else if (key == "browserDoubleClickAdds") // issue #323 (round 190se, LYNX extra)
        browserclick::doubleClickAdds() = on;
    else if (key == "browserRecentDownloads") // round 190vj (Recent downloads)
        recentdownloads::shown() = on;
    // round 190so (0.1.33 block A3, the Playlist view group)
    else if (key == "pinnedTracks")
        pinned::enabled = on;
    else if (key == "trackSpacers") // issue #503 (round 190yr)
        spacers::enabled = on;
    else if (key == "mixerSpacers") // issue #503 (round 190yv: the Mixer's)
        spacers::mixer::enabled = on;
    else if (key == "playlistMixerRows")
        mixerrows::shown = on;
    else if (key == "timeSelectionDrag") // issue #409 (round 190vm)
        ruler::timeSelectionDrag() = on;
    else if (key == "routingCables") // issue #292 (round 190sw)
        routecables::on = on;
    else if (key == "mixerRowsReturns")
        mixerrows::returnsShown = on;
    else if (key == "mixerRowsTop") // issue #410 (round 190vm)
        mixerrows::atTop = on;
    else if (key == "mixerRowsPinned")
        mixerrows::pinned = on;
    else if (key == "mixerRowsMaster")
        mixerrows::masterShown = on;
    else if (key == "playlistWideMeters")
        widemeter::on = on;
    else if (key == "toolbarMeterValues")
        toolbarextras::meterValues = on;
    else if (key == "secondaryTime")
        toolbarextras::secondaryTime = on;
    else if (key == "markerNumberKeys")
        markerjump::numberKeys = on;
    else if (key == "emptyDoubleClick")
        emptyworkspace::doubleClick = on;
    else if (key == "sliceEscape") // round 190st (#339)
        sliceextras::escapeCancels = on;
    else if (key == "sliceHoverLine") // round 190st (#340)
        sliceextras::hoverLine = on;
    else if (key == "workTimeActive") // issue #498 (round 190xm)
        workclock::activeOnly = on;
    else if (key == "mapModesPattern") // round 190yw (F-midiLearn)
    {
        // (until 0.1.35 one switch for both, written only when on; since round 193a written only when off)
        inputextras::mapModesInPattern = on;
        inputextras::keyMapInPattern = on;
    }
    else if (key == "keyMapPattern") // round 193a
        inputextras::keyMapInPattern = on;
    else if (key == "typingVelocityKeys") // round 190yw (F-typingKeyboard)
        inputextras::velocityKeys = on;
    else if (key == "pianoRollUndoItems") // round 190yw (J-undo, LYNX extra, on)
        inputextras::pianoRollUndo = on;
    else if (key == "menuShortcutsClose") // issue #533 (round 191j, LYNX extra, on)
        inputextras::menuShortcuts = on;
    else if (key == "mp3GaplessNew") // round 190zb_c (G-audioDecode bc876b, LYNX extra, off)
        gaplessmp3::newSamples = on;
    else if (key == "channelVolumeCue") // issue #376 (round 190xm)
        clipcues::channelVolume = on;
    else if (key == "insertSoloCue") // issue #377 (round 190xm)
        clipcues::insertSolo = on;
    else if (key == "areaTones") // issue #422 (round 190xm)
        theme::colour::areas::tones = on;
    else if (key == "panelFade") // round 190yl (K-animation)
        ui::motion::panelFade() = on;
    else if (key == "smoothView") // issue #501 (round 190yr)
        ui::motion::smoothView() = on;
    else if (key == "fileMarkerHints") // round 190st (#316)
        filemarkers::hintsOn = on;
    else if (key == "stretchSpeeds") // round 190st (#314)
        clipwarp::showSpeeds = on;
    else if (key == "tempoBeatPreview") // round 190zk-C
        ui::tempopreview::shown = on;
    else if (key == "trackDragMoves") // round 190tp (#365)
        trackmovedrag::plainDragMoves = on;
    else if (key == "pasteOsFiles") // round 190tp (#366)
        ospaste::enabled = on;
    else if (key == "stretchGrip") // round 190st (#291)
        stretchgrip::patternOn = on;
    else if (key == "stretchGripOther")
        stretchgrip::otherOn = on;
    else if (key == "stretchFromPosition") // round 192e (#291)
        stretchgrip::fromSongPosition = on;
    else if (key == "softMiddleLine") // round 192e (#277)
        middleline::softOn = on;
    else if (key == "hideMiddleLine")
        middleline::hidden = on;
    else if (key == "autoWarpDrop") // round 190ug
        clipwarp::dropAutoWarpPattern = on;
    else if (key == "autoWarpDropClipLaunch")
        clipwarp::dropAutoWarpClipLaunch = on;
    else if (key == "latencyTransport") // round 190te (#356)
        latencytransport::patternOn.store (on);
    else if (key == "latencyTransportOther")
        latencytransport::otherOn.store (on);
    else if (key == "alwaysPianoRoll")
        patternclipopen::enabled() = on;
    else if (key == "slotAltClickDeletes") // issue #320 (round 190sr, LYNX extra)
        slotaltclick::deletes() = on;
    else if (key == "slotDragCopy") // issue #370 (round 190ua, LYNX extra)
        slotdragcopy::enabled() = on;
    else if (key == "rackStepLengths") // issue #451 (round 190y6, LYNX extra, on)
        rowgrid::offered() = on;
    else if (key == "rackShiftDragSelection") // issue #390 (round 190ut, LYNX extra, on)
        rackgroup::shiftDrag() = on;
    else if (key == "rackSelectionControls") // issue #390 (round 190ut, LYNX extra, off)
        rackgroup::plainGestures() = on;
    else if (key == "rackStepPreview") // issue #536 (round 191k-B, LYNX extra, on)
        steppreview::enabled() = on;
    else if (key == "cloneKeepsNames") // issue #407 (round 190vq, LYNX extra, on)
        patternclone::keepNames() = on;
    else if (key == "uniqueClonesChannels") // issue #456 (round 190wm, LYNX extra, off)
        patternclone::uniqueClonesChannels() = on;
    else if (key == "ioOneClick") // issue #476 (round 190wm, LYNX extra, off)
        trackheader::ioOneClick() = on;
    else if (key == "simpleFxCount") // issue #467 (round 190wm, LYNX extra, off)
        simpletracks::fxShowsCount = on;
    else if (key == "outputGuard") // issue #468 (round 190wm, LYNX extra, on)
        outputguard::enabled().store (on);
    else if (key == "loopGuard") // issue #468 (round 191m, LYNX extra, on)
        loopguard::enabled().store (on);
    else if (key == "explainBlockedWrites") // round 191s (LYNX extra, on)
        writeblock::explain = on;
    else if (key == "automatedSlotFade") // round 190zk (190zh decision 1, LYNX extra, on)
        automatedSlotFade().store (on);
    else if (key == "sleepingSlots") // round 190zk (E-smartDisable a24bfd, LYNX extra, on)
        mixerops::showSleepingSlots().store (on);
    else if (key == "selectToolResizes") // issue #273 (round 190sr, LYNX extra)
        gesture::selectToolResizes() = on;
    else if (key == "pinnedActions") // round 190ss (#352)
        toolbarextras::pinnedActions = on;
    else if (key == "keyboardMiddleClick") // round 190ss (#307)
        toolbarextras::keyboardMiddleClick = on;
    else if (key == "headerRoom") // round 190ss (#300)
        toolbarextras::headerRoom = on;
    else if (key == "commandMarkers") // issue #304 (round 190sv, LYNX extra)
        markers::commandMarkersOn() = on;
    else if (key == "rangeMarkers") // issue #304 (round 190sv, LYNX extra)
        markers::rangeMarkersOn() = on;
    else if (key == "simpleWheelByTrack") // round 190xm (#488, #489)
        plmouse::simpleWheelByTrack = on;
    else if (key == "pastePreview") // round 190yv (B-Q2)
        pastepreview::enabled = on;
    else if (key == "zoomKeepsTrackTop") // round 190xm (#490)
        plmouse::zoomKeepsTrackTop = on;
    else if (key == "rightClickDeletesClips") // round 190xm (#477)
        plmouse::rightClickDeletesEverywhere = on;
    else if (key == "shortToolSets") // round 190xw (B8)
        layoutstyle::shortToolSets = on;
    else if (key == "metronomeExtras") // round 190zb (F-metronome)
        metronome::extrasOn.store (on);
    else if (key == "captureReadyCue") // round 190zb (F-captureMidi)
        capturecue::shown = on;
    else if (key == "pluginFormatInTitle") // round 190zs (#522)
        plugintitle::showFormat = on;
    else if (key == "pluginPopOutButton") // round 191u (item d2)
        discover::popOutButton = on;
    else if (key == "rememberDrawnSizes") // round 192c
        windowplaces::rememberDrawnSizes = on;
    else if (key == "menusFlExact") // round 191u (items c1, c2, e1)
        discover::menusFlExact = on;
    else if (key == "toolbarSearchField") // round 191u (item a1)
        discover::searchField = on;
    else if (key == "menusLynxCategory") // round 191u (item b1)
        discover::lynxCategory = on;
    else if (key == "startPageSuggestions") // round 191u (item b1)
        discover::startSuggestions = on;
    else if (key == "toolbarLayoutSwitch") // round 191u (item c3)
        discover::layoutSwitch = on;
    else if (key == "tipsLayoutSuggest") // round 191u (item c4)
        discover::layoutSuggest = on;
    else if (key == "tipsDidYouKnow") // round 191u (item f1)
        discover::didYouKnow = on;
    else if (key == "stepEditLengthKeys") // round 190zb (F-stepEdit)
        stepedit::lengthKeysOn = on;
    else
        return false;
    return true;
}

bool readUiValue (const juce::String& key, const juce::String& value)
{
    if (key == "metronomeSubdivisions") // round 190zb (F-metronome): 1...4
    {
        metronome::subdivisionSetting.store (juce::jlimit (1, metronome::maxSubdivisions, value.getIntValue()));
        return true;
    }
    if (key == "metronomeAccents") // round 190zb: the accented beats, bit 0 = the first
    {
        metronome::accentSetting.store ((std::uint32_t) value.getLargeIntValue());
        return true;
    }
    if (key == "mixerRowsRowHeight") // issue #410 (round 190vm): the mixer rows' height
    {
        mixerrows::rowHeight = mixerrows::clampRowHeight (value.getIntValue());
        return true;
    }
    if (key == "secondaryTimeUnit") // round 190so (#343): the second readout's unit (core/ViewExtras.h)
    {
        toolbarextras::secondaryUnit = toolbarextras::unitFromInt (value.getIntValue());
        return true;
    }
    if (key == "trackHeader") // round 190ss (#300): the linked headers' elements (core/TrackHeaderLayout.h)
    {
        trackheader::current() = trackheader::Layout::fromString (value.trim().toStdString());
        return true;
    }
    if (key == "clipFades") // round 190tr (#349): Settings › Project › Clip fades and crossfades (core/FadeDefaults.h)
    {
        fadedefaults::current() = fadedefaults::Defaults::fromString (value.trim().toStdString());
        return true;
    }
    if (key != "headerWidthExtra") // round 190jq (issue #164): px added to the header column's own width
        return false;
    headerwidth::extra = headerwidth::clampExtra (value.getIntValue());
    return true;
}

juce::String uiOptionsText()
{
    return "\nwheelZones=" + juce::String (wheelzones::enabled() ? 1 : 0) + "\ntempTools=" + juce::String (temptool::enabled() ? 1 : 0)
           + "\nmidiDrop=" + juce::String (mididrop::playlistDrop() ? 1 : 0) + "\ntrackOnly=" + juce::String (trackonly::enabled() ? 1 : 0)
           // round 190jq (the button before its switch: the loader reads them in this order)
           + "\nheaderWidthDrag=" + juce::String (headerwidth::draggable ? 1 : 0) + "\nheaderWidthExtra=" + juce::String (headerwidth::clampExtra (headerwidth::extra))
           + "\npointerClickButton=" + juce::String (pointerclick::buttonShown ? 1 : 0) + "\npointerClick=" + juce::String (pointerclick::on ? 1 : 0)
           + "\nclipLanesPattern=" + juce::String (cliplanes::patternOn ? 1 : 0) + "\nclipLanesLive=" + juce::String (cliplanes::liveOn ? 1 : 0)
           + "\nwToStart=" + juce::String (transportedit::wGoesToStart() ? 1 : 0) // (round 190jz, issue #195)
           + "\nsimpleLoopDetect=" + juce::String (loopanalysis::dropDetects().load() ? 1 : 0) // (round 190kx)
           + "\nescClosesWindows=" + juce::String (escclose::enabled() ? 1 : 0) // (round 190ng, issue #217)
           + "\ntitleVersion=" + juce::String (windowtitle::versionShown ? 1 : 0) // (round 193b, issue #566)
           + "\nescClearsSelection=" + juce::String (escclose::clearsSelectionFirst() ? 1 : 0) // (round 190td, D1)
           + "\ntrackClipsShown=" + juce::String (trackclips::shownInSelector() ? 1 : 0) // (round 190ne)
           + "\nrulerSeeksAnyTool=" + juce::String (ruler::seekWithAnyTool() ? 1 : 0) // (round 190nq, issue #227)
           + "\nzoomAtSongPosition=" + juce::String (zoomanchor::atSongPosition() ? 1 : 0) // (round 190qr, issue #276)
           + "\nzoomKeysLynx=" + juce::String (zoomanchor::lynxKeys() ? 1 : 0) // (round 190ro, D-2)
           + "\nexportDoneSound=" + juce::String (exportdone::sound() ? 1 : 0) + "\nexportDoneWindow=" + juce::String (exportdone::window() ? 1 : 0) // (#280)
           + "\nautomationEditorOnCreate=" + juce::String (autocreate::opensEditor() ? 1 : 0) // (round 194t, issue #594)
           + "\npatternRenamesTrack=" + juce::String (patternrename::renamesTrack() ? 1 : 0) // (round 194t, issues #563 / #557)
           + "\ngainHandleFollowsView=" + juce::String (cliphandle::gainFollowsView() ? 1 : 0) // (round 190qr, issue #274)
           + "\nclipGainInTitle=" + juce::String (cliphandle::gainInTitle() ? 1 : 0) // (round 192e, issue #274)
           + "\nsectionsLane=" + juce::String (sections::patternLaneOn() ? 1 : 0) // (round 190ol, P1)
           + "\nchordLane=" + juce::String (chordlane::laneOn() ? 1 : 0) // (round 190pf, P13)
           + "\nprChordHighlight=" + juce::String (chordlane::pianoRollHighlight() ? 1 : 0) // (round 190pf, P13)
           + "\nclipLanesFoldedLive=" + juce::String (cliplanes::foldedOnOpen ? 1 : 0) // (round 190oo, CS O-3)
           + "\nliveScaleControl=" + juce::String (livescale::shown ? 1 : 0) // (round 190oo, O-5)
           + "\ntrackStates=" + juce::String (trackstates::patternMenus() ? 1 : 0) // (round 190op, P4)
           + "\ntrackVersions=" + juce::String (trackversions::patternMenus() ? 1 : 0) // (round 190pe, P20)
           + "\nmuteKeyToggles=" + juce::String (mutekeys::toggles() ? 1 : 0) // (round 190oq, issue #249)
           + "\nplainArrowsMove=" + juce::String (arrowkeys::plainMoves() ? 1 : 0) // (round 190tb)
           + "\nstartPage=" + juce::String (startpage::enabled() ? 1 : 0) // (round 190oq, issue #252)
           + "\nrangeEdits=" + juce::String (rangeedit::patternLayoutOn() ? 1 : 0) // (round 190pa, P14)
           + "\nalwaysCollect=" + juce::String (saveextras::alwaysCollect() ? 1 : 0) // (round 190qo, issue #251)
           + "\nexportNoDialog=" + juce::String (saveextras::exportNoDialog() ? 1 : 0) // (round 190qo, issue #215)
           + "\nsaveWindowAlways=" + juce::String (saveextras::saveWindowAlways() ? 1 : 0) // (round 190ue, PR #373)
           + "\nsimpleDropStrip=" + juce::String (simpletracks::dropStripAlways ? 1 : 0) // (round 190qu)
           + "\nsimpleTrackerTab=" + juce::String (simpletracks::trackerTab ? 1 : 0) // (round 190yl)
           + "\ntrackerShown=" + juce::String (trackerview::shown ? 1 : 0) // (#486, round 193d)
           // (round 190qi's lists; rollup 0.1.32 step 3)
           + "\ncrashProneSeparate=" + juce::String (crashProneSeparate() ? 1 : 0) // (round 190wx)
           + "\npluginRecent=" + juce::String (pluginpicks::recentShown() ? 1 : 0) + "\npluginOneRow=" + juce::String (pluginpicks::oneRowPerPlugin() ? 1 : 0)
           + "\nbrowserMidiPreview=" + juce::String (midipreview::enabled() ? 1 : 0) + "\nbrowserTabCompletes=" + juce::String (browsertags::tabCompletes() ? 1 : 0)
           + "\nbrowserDoubleClickAdds=" + juce::String (browserclick::doubleClickAdds() ? 1 : 0) // (round 190se, issue #323)
           + "\nbrowserRecentDownloads=" + juce::String (recentdownloads::shown().load() ? 1 : 0) // (round 190vj)
           // (round 190so, 0.1.33 block A3)
           + "\ntrackSpacers=" + juce::String (spacers::enabled ? 1 : 0) // (issue #503, round 190yr)
           + "\nmixerSpacers=" + juce::String (spacers::mixer::enabled ? 1 : 0) // (issue #503, round 190yv)
           + "\npinnedTracks=" + juce::String (pinned::enabled ? 1 : 0) + "\nplaylistMixerRows=" + juce::String (mixerrows::shown ? 1 : 0)
           + "\nroutingCables=" + juce::String (routecables::on ? 1 : 0) // (round 190sw, issue #292)
           + "\ntimeSelectionDrag=" + juce::String (ruler::timeSelectionDrag() ? 1 : 0) // (round 190vm, issue #409)
           + "\nmixerRowsReturns=" + juce::String (mixerrows::returnsShown ? 1 : 0) + "\nmixerRowsMaster=" + juce::String (mixerrows::masterShown ? 1 : 0)
           + "\nmixerRowsTop=" + juce::String (mixerrows::atTop ? 1 : 0) + "\nmixerRowsPinned=" + juce::String (mixerrows::pinned ? 1 : 0) // (round 190vm, #410)
           + "\nmixerRowsRowHeight=" + juce::String (mixerrows::clampRowHeight (mixerrows::rowHeight))
           + "\nplaylistWideMeters=" + juce::String (widemeter::on ? 1 : 0) + "\ntoolbarMeterValues=" + juce::String (toolbarextras::meterValues ? 1 : 0)
           + "\nsecondaryTime=" + juce::String (toolbarextras::secondaryTime ? 1 : 0)
           + "\nsecondaryTimeUnit=" + juce::String (toolbarextras::unitToInt (toolbarextras::secondaryUnit))
           + "\nmarkerNumberKeys=" + juce::String (markerjump::numberKeys ? 1 : 0) + "\nemptyDoubleClick=" + juce::String (emptyworkspace::doubleClick ? 1 : 0)
           + "\nalwaysPianoRoll=" + juce::String (patternclipopen::enabled() ? 1 : 0)
           + "\nslotAltClickDeletes=" + juce::String (slotaltclick::deletes() ? 1 : 0) // (round 190sr, issue #320)
           + "\nslotDragCopy=" + juce::String (slotdragcopy::enabled() ? 1 : 0) // (round 190ua, issue #370)
           + "\nrackShiftDragSelection=" + juce::String (rackgroup::shiftDrag() ? 1 : 0) // (round 190ut, issue #390)
           + "\nrackStepLengths=" + juce::String (rowgrid::offered() ? 1 : 0) // (round 190y6, issue #451)
           + "\nrackSelectionControls=" + juce::String (rackgroup::plainGestures() ? 1 : 0)
           + "\nrackStepPreview=" + juce::String (steppreview::enabled() ? 1 : 0) // (round 191k-B, issue #536)
           + "\ncloneKeepsNames=" + juce::String (patternclone::keepNames() ? 1 : 0) // (round 190vq, issue #407)
           // (round 190wm: issues #456, #476, #467, #468)
           + "\nuniqueClonesChannels=" + juce::String (patternclone::uniqueClonesChannels() ? 1 : 0) + "\nioOneClick=" + juce::String (trackheader::ioOneClick() ? 1 : 0)
           + "\nsimpleFxCount=" + juce::String (simpletracks::fxShowsCount ? 1 : 0) + "\noutputGuard=" + juce::String (outputguard::enabled().load() ? 1 : 0) + "\nloopGuard=" + juce::String (loopguard::enabled().load() ? 1 : 0) + "\nexplainBlockedWrites=" + juce::String (writeblock::explain ? 1 : 0)
           + "\nautomatedSlotFade=" + juce::String (automatedSlotFade().load() ? 1 : 0) // (round 190zk)
           + "\nsleepingSlots=" + juce::String (mixerops::showSleepingSlots().load() ? 1 : 0) // (round 190zk)
           + "\nselectToolResizes=" + juce::String (gesture::selectToolResizes() ? 1 : 0) // (round 190sr, issue #273)
           // (round 190ss, 0.1.33 block C)
           + "\npinnedActions=" + juce::String (toolbarextras::pinnedActions ? 1 : 0) + "\nkeyboardMiddleClick=" + juce::String (toolbarextras::keyboardMiddleClick ? 1 : 0)
           + "\nheaderRoom=" + juce::String (toolbarextras::headerRoom ? 1 : 0)
           + "\ntrackHeader=" + juce::String (trackheader::current().toString())
           + "\nclipFades=" + juce::String (fadedefaults::current().toString()) // (round 190tr, #349)
           + "\nsliceEscape=" + juce::String (sliceextras::escapeCancels ? 1 : 0) + "\nsliceHoverLine=" + juce::String (sliceextras::hoverLine ? 1 : 0)
           + "\nworkTimeActive=" + juce::String (workclock::activeOnly ? 1 : 0) // (issue #498, round 190xm)
           + "\nchannelVolumeCue=" + juce::String (clipcues::channelVolume ? 1 : 0) + "\ninsertSoloCue=" + juce::String (clipcues::insertSolo ? 1 : 0) // (#376, #377)
           + "\nareaTones=" + juce::String (theme::colour::areas::tones ? 1 : 0) // (#422)
           + "\npanelFade=" + juce::String (ui::motion::panelFade() ? 1 : 0) // (round 190yl)
           + "\nsmoothView=" + juce::String (ui::motion::smoothView() ? 1 : 0) // (issue #501, round 190yr)
           + "\nfileMarkerHints=" + juce::String (filemarkers::hintsOn ? 1 : 0) + "\nstretchSpeeds=" + juce::String (clipwarp::showSpeeds ? 1 : 0)
           + "\ntempoBeatPreview=" + juce::String (ui::tempopreview::shown ? 1 : 0) // (round 190zk-C)
           + "\ntrackDragMoves=" + juce::String (trackmovedrag::plainDragMoves ? 1 : 0) + "\npasteOsFiles=" + juce::String (ospaste::enabled ? 1 : 0) // (round 190tp)
           + "\nstretchGrip=" + juce::String (stretchgrip::patternOn ? 1 : 0) + "\nstretchGripOther=" + juce::String (stretchgrip::otherOn ? 1 : 0)
           + "\nstretchFromPosition=" + juce::String (stretchgrip::fromSongPosition ? 1 : 0) // (round 192e, #291)
           + "\nsoftMiddleLine=" + juce::String (middleline::softOn ? 1 : 0) + "\nhideMiddleLine=" + juce::String (middleline::hidden ? 1 : 0) // (round 192e, #277)
           + "\nautoWarpDrop=" + juce::String (clipwarp::dropAutoWarpPattern ? 1 : 0) // (round 190ug)
           + "\nautoWarpDropClipLaunch=" + juce::String (clipwarp::dropAutoWarpClipLaunch ? 1 : 0)
           + "\nlatencyTransport=" + juce::String (latencytransport::patternOn.load() ? 1 : 0) // (round 190te, issue #356)
           + "\nlatencyTransportOther=" + juce::String (latencytransport::otherOn.load() ? 1 : 0)
           + "\ncommandMarkers=" + juce::String (markers::commandMarkersOn() ? 1 : 0) // (round 190sv, issue #304)
           + "\nrangeMarkers=" + juce::String (markers::rangeMarkersOn() ? 1 : 0)
           // (round 190xm: #488 / #489, #490, #477)
           + "\npastePreview=" + juce::String (pastepreview::enabled ? 1 : 0) // (round 190yv, B-Q2)
           + "\nsimpleWheelByTrack=" + juce::String (plmouse::simpleWheelByTrack ? 1 : 0) + "\nzoomKeepsTrackTop=" + juce::String (plmouse::zoomKeepsTrackTop ? 1 : 0)
           + "\nrightClickDeletesClips=" + juce::String (plmouse::rightClickDeletesEverywhere ? 1 : 0)
           + "\nshortToolSets=" + juce::String (layoutstyle::shortToolSets ? 1 : 0) // (round 190xw, B8)
           // (round 190yw: written only when on)
           + (inputextras::mapModesInPattern ? juce::String() : juce::String ("\nmapModesPattern=0")) // (round 193a: only when off; the key one after it)
           + (inputextras::keyMapInPattern ? juce::String ("\nkeyMapPattern=1") : juce::String())
           + (inputextras::velocityKeys ? juce::String ("\ntypingVelocityKeys=1") : juce::String())
           + (gaplessmp3::newSamples ? juce::String ("\nmp3GaplessNew=1") : juce::String()) // (round 190zb_c: written only when on)
           + "\npianoRollUndoItems=" + juce::String (inputextras::pianoRollUndo ? 1 : 0) // (round 190yw, J-undo: on by default)
           + (inputextras::menuShortcuts ? juce::String() : juce::String ("\nmenuShortcutsClose=0")) // (issue #533: written only when off)
           // (round 190zb, F-metronome: written only when set)
           + (metronome::extrasOn.load() ? juce::String ("\nmetronomeExtras=1") : juce::String())
           + (capturecue::shown ? juce::String() : juce::String ("\ncaptureReadyCue=0"))
           + (plugintitle::showFormat ? juce::String() : juce::String ("\npluginFormatInTitle=0")) // (round 190zs, #522: written only when off)
           // (round 191u: the pop-out button written only when off, FL-exact menus only when on)
           + (discover::popOutButton ? juce::String() : juce::String ("\npluginPopOutButton=0"))
           + (windowplaces::rememberDrawnSizes ? juce::String() : juce::String ("\nrememberDrawnSizes=0")) // (round 192c)
           + (discover::menusFlExact ? juce::String ("\nmenusFlExact=1") : juce::String())
           + (discover::searchField ? juce::String() : juce::String ("\ntoolbarSearchField=0"))
           + (discover::lynxCategory ? juce::String() : juce::String ("\nmenusLynxCategory=0"))
           + (discover::startSuggestions ? juce::String() : juce::String ("\nstartPageSuggestions=0"))
           + (discover::layoutSwitch ? juce::String() : juce::String ("\ntoolbarLayoutSwitch=0"))
           + (discover::layoutSuggest ? juce::String() : juce::String ("\ntipsLayoutSuggest=0"))
           + (discover::didYouKnow ? juce::String() : juce::String ("\ntipsDidYouKnow=0"))
           + (stepedit::lengthKeysOn ? juce::String ("\nstepEditLengthKeys=1") : juce::String())
           + (metronome::subdivisionSetting.load() != 1 ? "\nmetronomeSubdivisions=" + juce::String (metronome::subdivisionSetting.load()) : juce::String())
           + (metronome::accentSetting.load() != 0 ? "\nmetronomeAccents=" + juce::String ((juce::int64) metronome::accentSetting.load()) : juce::String());
}

// Round 190zb (audit F-metronome:3.0:795ee0, core/MetronomeVoice.h clickAt): the metronome menu's LYNX items, shown while
// the extra "metronome.accents" is on: the clicks between the beats and the accented beats of a bar of `beatsPerBar`.
void addMetronomeExtraItems (juce::PopupMenu& menu, int beatsPerBar, std::function<void()> saved)
{
    if (! metronome::extrasOn.load())
        return;
    menu.addSeparator();
    juce::PopupMenu subdivisions;
    const auto now = metronome::subdivisionSetting.load();
    static constexpr const char* names[] = { "Beats only", "Eighths", "Triplets", "Sixteenths" };
    for (int n = 1; n <= metronome::maxSubdivisions; ++n)
        subdivisions.addItem (tr (names[n - 1]), true, now == n, [n, saved] {
            metronome::subdivisionSetting.store (n);
            if (saved)
                saved();
        });
    menu.addSubMenu (tr ("Subdivisions (LYNX)"), subdivisions);
    juce::PopupMenu accents;
    const auto mask = metronome::accentSetting.load();
    accents.addItem (tr ("First beat (FL Studio)"), true, mask == 0, [saved] {
        metronome::accentSetting.store (0);
        if (saved)
            saved();
    });
    accents.addSeparator();
    const auto beats = juce::jlimit (1, 31, beatsPerBar); // (bit 31 marks "none accented")
    for (int b = 0; b < beats; ++b)
    {
        const auto on = mask == 0 ? b == 0 : ((mask >> b) & 1u) != 0;
        accents.addItem (tr ("Beat {0}", { juce::String (b + 1) }), true, on, [b, mask, saved] {
            auto m = mask == 0 ? 1u : mask; // (FL's rule written out: the first beat accented)
            m ^= 1u << b;
            metronome::accentSetting.store (m == 1u ? 0u : m == 0u ? 0x80000000u : m); // (none accented: a bit past any bar)
            if (saved)
                saved();
        });
    }
    menu.addSubMenu (tr ("Accents (LYNX)"), accents);
}

std::optional<bool> extraOn (std::string_view id)
{
    if (id == "playlist.wheelZones")
        return wheelzones::enabled();
    if (id == "editing.tempTools")
        return temptool::enabled();
    if (id == "playlist.midiDrop")
        return mididrop::playlistDrop();
    if (id == "layout.trackOnly")
        return trackonly::enabled();
    if (id == "playlist.headerWidth") // round 190jq
        return headerwidth::draggable;
    if (id == "playlist.pointerClick")
        return pointerclick::buttonShown;
    if (id == "playlist.clipLanes") // (the Pattern layout's switch; the Clip-launch layout has its own, on by default)
        return cliplanes::patternOn;
    if (id == "transport.wToStart")
        return transportedit::wGoesToStart();
    if (id == "simple.loopDetect") // round 190kx
        return loopanalysis::dropDetects().load();
    if (id == "general.escCloses") // round 190ng (issue #217)
        return escclose::enabled();
    if (id == "general.titleVersion") // round 193b (issue #566)
        return windowtitle::versionShown;
    if (id == "general.escClearsSelection") // round 190td (D1)
        return escclose::clearsSelectionFirst();
    if (id == "playlist.rulerSeeksAnyTool") // round 190nq (issue #227)
        return ruler::seekWithAnyTool();
    if (id == "editing.zoomAtSongPosition") // round 190qr (issue #276)
        return zoomanchor::atSongPosition();
    if (id == "editing.zoomKeysLynx") // round 190ro (D-2)
        return zoomanchor::lynxKeys();
    if (id == "export.doneSound") // round 190qr (issue #280)
        return exportdone::sound();
    if (id == "export.doneWindow")
        return exportdone::window();
    if (id == "windows.automationEditorOnCreate") // round 194t (issue #594)
        return autocreate::opensEditor();
    if (id == "playlist.patternRenamesTrack") // round 194t (issues #563 / #557)
        return patternrename::renamesTrack();
    if (id == "playlist.gainHandleFollowsView") // round 190qr (issue #274)
        return cliphandle::gainFollowsView();
    if (id == "playlist.clipGainInTitle") // round 192e (issue #274)
        return cliphandle::gainInTitle();
    if (id == "playlist.sectionsLane") // round 190ol (P1)
        return sections::patternLaneOn();
    if (id == "playlist.chordLane") // round 190pf (P13)
        return chordlane::laneOn();
    if (id == "pianoRoll.chordHighlight") // round 190pf (P13)
        return chordlane::pianoRollHighlight();
    if (id == "playlist.clipLanesFolded") // round 190oo (CS O-3)
        return cliplanes::foldedOnOpen;
    if (id == "controlBar.liveScale") // round 190oo (O-5)
        return livescale::shown;
    if (id == "playlist.trackStates") // round 190op (P4)
        return trackstates::patternMenus();
    if (id == "playlist.trackVersions") // round 190pe (P20)
        return trackversions::patternMenus();
    if (id == "editing.muteKeyToggles") // round 190oq (issue #249)
        return mutekeys::toggles();
    if (id == "editing.plainArrowsMove") // round 190tb
        return arrowkeys::plainMoves();
    if (id == "general.startPage") // round 190oq (issue #252)
        return startpage::enabled();
    if (id == "playlist.rangeEdits") // round 190pa (P14)
        return rangeedit::patternLayoutOn();
    if (id == "file.alwaysCollect") // round 190qo (issue #251)
        return saveextras::alwaysCollect();
    if (id == "export.noDialog") // round 190qo (issue #215)
        return saveextras::exportNoDialog();
    if (id == "file.saveWindowAlways") // round 190ue (PR #373)
        return saveextras::saveWindowAlways();
    if (id == "simple.dropStrip") // round 190qu
        return simpletracks::dropStripAlways;
    if (id == "plugins.crashProneSeparate") // round 190wx (C11)
        return crashProneSeparate();
    if (id == "general.tracker") // Discussion #486 (round 193d)
        return trackerview::shown;
    if (id == "simple.trackerTab") // round 190yl
        return simpletracks::trackerTab;
    if (id == "plugins.recent") // round 190qi (rollup 0.1.32 step 3)
        return pluginpicks::recentShown();
    if (id == "plugins.oneRow")
        return pluginpicks::oneRowPerPlugin();
    if (id == "browser.midiPreview")
        return midipreview::enabled();
    if (id == "browser.tabCompletes")
        return browsertags::tabCompletes();
    if (id == "browser.doubleClickAdds") // round 190se (issue #323)
        return browserclick::doubleClickAdds();
    if (id == "browser.recentDownloads") // round 190vj
        return recentdownloads::shown().load();
    // round 190so (0.1.33 block A3)
    if (id == "playlist.pinnedTracks")
        return pinned::enabled;
    if (id == "playlist.trackSpacers") // issue #503 (round 190yr)
        return spacers::enabled;
    if (id == "mixer.trackSpacers") // issue #503 (round 190yv)
        return spacers::mixer::enabled;
    if (id == "playlist.mixerRows")
        return mixerrows::shown;
    if (id == "playlist.timeSelectionDrag") // round 190vm (issue #409)
        return ruler::timeSelectionDrag();
    if (id == "playlist.routingCables") // round 190sw (issue #292)
        return routecables::on;
    if (id == "playlist.wideMeters")
        return widemeter::on;
    if (id == "toolbar.meterValues")
        return toolbarextras::meterValues;
    if (id == "toolbar.pinnedActions") // round 190ss
        return toolbarextras::pinnedActions;
    if (id == "toolbar.keyboardMiddleClick")
        return toolbarextras::keyboardMiddleClick;
    if (id == "playlist.headerRoom")
        return toolbarextras::headerRoom;
    if (id == "clipFades.imported") // round 190tr (#349)
        return fadedefaults::current().imported;
    if (id == "clipFades.recorded")
        return fadedefaults::current().recorded;
    if (id == "clipFades.split")
        return fadedefaults::current().split;
    if (id == "toolbar.secondaryTime")
        return toolbarextras::secondaryTime;
    if (id == "playlist.markerNumberKeys")
        return markerjump::numberKeys;
    if (id == "general.emptyDoubleClick")
        return emptyworkspace::doubleClick;
    if (id == "simple.wheelByTrack") // round 190xm (#488, #489)
        return plmouse::simpleWheelByTrack;
    if (id == "simple.pastePreview") // round 190yv (B-Q2)
        return pastepreview::enabled;
    if (id == "playlist.zoomKeepsTrackTop") // round 190xm (#490)
        return plmouse::zoomKeepsTrackTop;
    if (id == "playlist.rightClickDeletes") // round 190xm (#477)
        return plmouse::rightClickDeletesEverywhere;
    if (id == "playlist.shortToolSets") // round 190xw (B8)
        return layoutstyle::shortToolSets;
    if (id == "playlist.sliceEscape") // round 190st (#339)
        return sliceextras::escapeCancels;
    if (id == "playlist.sliceHoverLine") // round 190st (#340)
        return sliceextras::hoverLine;
    if (id == "files.workTimeActive") // issue #498 (round 190xm)
        return workclock::activeOnly;
    if (id == "midi.mapModesPattern") // round 190yw
        return inputextras::mapModesInPattern;
    if (id == "midi.keyMapPattern") // round 193a
        return inputextras::keyMapInPattern;
    if (id == "metronome.accents") // round 190zb
        return metronome::extrasOn.load();
    if (id == "record.captureReady") // round 190zb
        return capturecue::shown;
    if (id == "plugins.formatInTitle") // round 190zs (#522)
        return plugintitle::showFormat;
    if (id == "plugins.popOutButton") // round 191u (d2)
        return discover::popOutButton;
    if (id == "plugins.drawnSizes") // round 192c
        return windowplaces::rememberDrawnSizes;
    if (id == "menus.flExact") // round 191u (c1, c2, e1)
        return discover::menusFlExact;
    if (id == "toolbar.searchField") // round 191u (a1)
        return discover::searchField;
    if (id == "menus.lynxCategory") // round 191u (b1)
        return discover::lynxCategory;
    if (id == "startPage.suggestions") // round 191u (b1)
        return discover::startSuggestions;
    if (id == "toolbar.layoutSwitch") // round 191u (c3)
        return discover::layoutSwitch;
    if (id == "tips.layoutSuggest") // round 191u (c4)
        return discover::layoutSuggest;
    if (id == "tips.didYouKnow") // round 191u (f1)
        return discover::didYouKnow;
    if (id == "stepEdit.lengthKeys") // round 190zb
        return stepedit::lengthKeysOn;
    if (id == "typing.velocityKeys") // round 190yw
        return inputextras::velocityKeys;
    if (id == "pianoRoll.undoItems") // round 190yw (J-undo)
        return inputextras::pianoRollUndo;
    if (id == "menus.shortcutsClose") // issue #533 (round 191j)
        return inputextras::menuShortcuts;
    if (id == "files.mp3Gapless") // round 190zb_c (G-audioDecode bc876b)
        return gaplessmp3::newSamples;
    if (id == "playlist.channelVolumeCue") // issue #376 (round 190xm)
        return clipcues::channelVolume;
    if (id == "playlist.insertSoloCue") // issue #377 (round 190xm)
        return clipcues::insertSolo;
    if (id == "appearance.areaTones") // issue #422 (round 190xm)
        return theme::colour::areas::tones;
    if (id == "appearance.panelFade") // round 190yl (K-animation)
        return ui::motion::panelFade();
    if (id == "appearance.smoothView") // issue #501 (round 190yr)
        return ui::motion::smoothView();
    if (id == "playlist.fileMarkerHints") // round 190st (#316)
        return filemarkers::hintsOn;
    if (id == "playlist.stretchSpeeds") // round 190st (#314)
        return clipwarp::showSpeeds;
    if (id == "playlist.tempoBeatPreview") // round 190zk-C
        return ui::tempopreview::shown;
    if (id == "playlist.dragMovesTracks") // round 190tp (#365)
        return trackmovedrag::plainDragMoves;
    if (id == "editing.pasteOsFiles") // round 190tp (#366)
        return ospaste::enabled;
    if (id == "playlist.stretchGrip") // round 190st (#291)
        return stretchgrip::patternOn;
    if (id == "playlist.stretchFromPosition") // round 192e (#291)
        return stretchgrip::fromSongPosition;
    if (id == "playlist.softMiddleLine") // round 192e (#277)
        return middleline::law() == middleline::Law::soft;
    if (id == "playlist.stretchGripOther")
        return stretchgrip::otherOn;
    if (id == "audio.autoWarpDrop") // round 190ug
        return clipwarp::dropAutoWarpPattern;
    if (id == "audio.autoWarpDropClipLaunch")
        return clipwarp::dropAutoWarpClipLaunch;
    if (id == "plugins.latencyTransport") // round 190te (#356)
        return latencytransport::patternOn.load();
    if (id == "plugins.latencyTransportOther")
        return latencytransport::otherOn.load();
    if (id == "playlist.alwaysPianoRoll")
        return patternclipopen::enabled();
    if (id == "mixer.altClickDeletes") // round 190sr (issue #320)
        return slotaltclick::deletes();
    if (id == "mixer.slotDragCopy") // round 190ua (issue #370)
        return slotdragcopy::enabled();
    if (id == "rack.shiftDragSelection") // round 190ut (issue #390)
        return rackgroup::shiftDrag();
    if (id == "rack.stepLengths") // round 190y6 (issue #451)
        return rowgrid::offered();
    if (id == "rack.selectionControls")
        return rackgroup::plainGestures();
    if (id == "rack.stepPreview") // round 191k-B (issue #536)
        return steppreview::enabled();
    if (id == "patterns.cloneKeepsNames") // round 190vq (issue #407)
        return patternclone::keepNames();
    if (id == "patterns.uniqueClonesChannels") // round 190wm (issue #456)
        return patternclone::uniqueClonesChannels();
    if (id == "playlist.ioOneClick") // round 190wm (issue #476)
        return trackheader::ioOneClick();
    if (id == "simple.fxCount") // round 190wm (issue #467)
        return simpletracks::fxShowsCount;
    if (id == "audio.outputGuard") // round 190wm (issue #468)
        return outputguard::enabled().load();
    if (id == "audio.loopGuard") // round 191m (issue #468)
        return loopguard::enabled().load();
    if (id == "files.explainBlockedWrites") // round 191s
        return writeblock::explain;
    if (id == "mixer.automatedSlotFade") // round 190zk (190zh decision 1)
        return automatedSlotFade().load();
    if (id == "mixer.sleepingSlots") // round 190zk (E-smartDisable a24bfd)
        return mixerops::showSleepingSlots().load();
    if (id == "editing.selectToolResizes") // round 190sr (issue #273)
        return gesture::selectToolResizes();
    if (id == "markers.commands") // round 190sv (issue #304)
        return markers::commandMarkersOn();
    if (id == "markers.range") // round 190sv (issue #304)
        return markers::rangeMarkersOn();
    return std::nullopt;
}

juce::ChangeBroadcaster& changes()
{
    static juce::ChangeBroadcaster broadcaster;
    return broadcaster;
}

bool setExtra (std::string_view id, bool on)
{
    if (id == "playlist.wheelZones")
        wheelzones::setEnabled (on);
    else if (id == "editing.tempTools")
    {
        temptool::setEnabled (on);
        if (! on)
            tempTools().toolKey (temptool::Editor::none, 0, EditTool::pencil, EditTool::pencil, nullptr, nullptr); // (ends a hold)
    }
    else if (id == "playlist.midiDrop")
        mididrop::setPlaylistDrop (on);
    else if (id == "layout.trackOnly")
        trackonly::setEnabled (on);
    else if (id == "playlist.headerWidth") // round 190jq (issue #164; the dragged width is kept for when it is on again)
        headerwidth::draggable = on;
    else if (id == "playlist.pointerClick") // (issue #191: the toolbar switch, lit when shown)
        pointerclick::setButtonShown (on);
    else if (id == "playlist.clipLanes") // (issue #191.3)
        cliplanes::patternOn = on;
    else if (id == "transport.wToStart")
        transportedit::setWGoesToStart (on);
    else if (id == "simple.loopDetect") // round 190kx
        loopanalysis::dropDetects() = on;
    else if (id == "general.escCloses") // round 190ng (issue #217)
        escclose::enabled() = on;
    else if (id == "general.titleVersion") // round 193b (issue #566)
        windowtitle::versionShown = on;
    else if (id == "general.escClearsSelection") // round 190td (D1)
        escclose::clearsSelectionFirst() = on;
    else if (id == "playlist.rulerSeeksAnyTool") // round 190nq (issue #227)
        ruler::seekWithAnyTool() = on;
    else if (id == "editing.zoomAtSongPosition") // round 190qr (issue #276)
        zoomanchor::atSongPosition() = on;
    else if (id == "editing.zoomKeysLynx") // round 190ro (D-2)
        zoomanchor::lynxKeys() = on;
    else if (id == "export.doneSound") // round 190qr (issue #280)
        exportdone::sound() = on;
    else if (id == "export.doneWindow")
        exportdone::window() = on;
    else if (id == "windows.automationEditorOnCreate") // round 194t (issue #594)
        autocreate::opensEditor() = on;
    else if (id == "playlist.patternRenamesTrack") // round 194t (issues #563 / #557)
        patternrename::renamesTrack() = on;
    else if (id == "playlist.gainHandleFollowsView") // round 190qr (issue #274)
        cliphandle::gainFollowsView() = on;
    else if (id == "playlist.clipGainInTitle") // round 192e (issue #274)
        cliphandle::gainInTitle() = on;
    else if (id == "playlist.sectionsLane") // round 190ol (P1)
        sections::patternLaneOn() = on;
    else if (id == "playlist.chordLane") // round 190pf (P13)
        chordlane::laneOn() = on;
    else if (id == "pianoRoll.chordHighlight") // round 190pf (P13)
        chordlane::pianoRollHighlight() = on;
    else if (id == "playlist.clipLanesFolded") // round 190oo (CS O-3: from the next project opened)
        cliplanes::foldedOnOpen = on;
    else if (id == "controlBar.liveScale") // round 190oo (O-5)
        livescale::shown = on;
    else if (id == "playlist.trackStates") // round 190op (P4)
        trackstates::patternMenus() = on;
    else if (id == "playlist.trackVersions") // round 190pe (P20)
        trackversions::patternMenus() = on;
    else if (id == "editing.muteKeyToggles") // round 190oq (issue #249)
        mutekeys::setToggles (on);
    else if (id == "editing.plainArrowsMove") // round 190tb
        arrowkeys::setPlainMoves (on);
    else if (id == "general.startPage") // round 190oq (issue #252)
        startpage::setEnabled (on);
    else if (id == "playlist.rangeEdits") // round 190pa (P14)
        rangeedit::patternLayoutOn() = on;
    else if (id == "file.alwaysCollect") // round 190qo (issue #251)
        saveextras::setAlwaysCollect (on);
    else if (id == "export.noDialog") // round 190qo (issue #215)
        saveextras::setExportNoDialog (on);
    else if (id == "file.saveWindowAlways") // round 190ue (PR #373)
        saveextras::setSaveWindowAlways (on);
    else if (id == "simple.dropStrip") // round 190qu
        simpletracks::dropStripAlways = on;
    else if (id == "plugins.crashProneSeparate") // round 190wx (C11)
        setCrashProneSeparate (on);
    else if (id == "general.tracker") // Discussion #486 (round 193d; onChanged closes the window and lays the dock out)
        trackerview::shown = on;
    else if (id == "simple.trackerTab") // round 190yl (the dock lays its tabs out again when it next shows a track)
        simpletracks::trackerTab = on;
    else if (id == "plugins.recent") // round 190qi's lists (rollup 0.1.32 step 3; the lists read them when they open)
        pluginpicks::recentShown() = on;
    else if (id == "plugins.oneRow")
        pluginpicks::oneRowPerPlugin() = on;
    else if (id == "browser.midiPreview")
        midipreview::enabled() = on;
    else if (id == "browser.tabCompletes")
        browsertags::tabCompletes() = on;
    else if (id == "browser.doubleClickAdds") // round 190se (issue #323)
        browserclick::doubleClickAdds() = on;
    else if (id == "browser.recentDownloads") // round 190vj: the Browsers show or drop the entry
    {
        recentdownloads::shown() = on;
        BrowserComponent::recentDownloadsSwitchedEverywhere();
    }
    else if (id == "playlist.pinnedTracks") // round 190so (#293)
        pinned::enabled = on;
    else if (id == "playlist.trackSpacers") // issue #503 (round 190yr)
        spacers::enabled = on;
    else if (id == "mixer.trackSpacers") // issue #503 (round 190yv)
        spacers::mixer::enabled = on;
    else if (id == "playlist.mixerRows") // round 190so (#294, kainproctor)
    {
        mixerrows::shown = on;
        // round 190vl (#403): switched on with a row choice that shows nothing for this song (the Master hidden, no
        // return; saved by an earlier LYNX), the Master comes back, so the switch never shows an empty section
        if (on && boundEngine != nullptr && mixerrows::rows (boundEngine->getSong()).empty())
            mixerrows::masterShown = true;
    }
    else if (id == "playlist.timeSelectionDrag") // round 190vm (issue #409)
        ruler::timeSelectionDrag() = on;
    else if (id == "playlist.routingCables") // round 190sw (issue #292)
        routecables::on = on;
    else if (id == "playlist.wideMeters") // round 190so (#295)
        widemeter::on = on;
    else if (id == "toolbar.meterValues") // round 190so (#294)
        toolbarextras::meterValues = on;
    else if (id == "toolbar.pinnedActions") // round 190ss (#352)
        toolbarextras::pinnedActions = on;
    else if (id == "toolbar.keyboardMiddleClick") // round 190ss (#307)
        toolbarextras::keyboardMiddleClick = on;
    else if (id == "playlist.headerRoom") // round 190ss (#300)
        toolbarextras::headerRoom = on;
    else if (id == "clipFades.imported") // round 190tr (#349)
        fadedefaults::current().imported = on;
    else if (id == "clipFades.recorded")
        fadedefaults::current().recorded = on;
    else if (id == "clipFades.split")
        fadedefaults::current().split = on;
    else if (id == "toolbar.secondaryTime") // round 190so (#343)
        toolbarextras::secondaryTime = on;
    else if (id == "playlist.markerNumberKeys") // round 190so (#312)
        markerjump::numberKeys = on;
    else if (id == "general.emptyDoubleClick") // round 190so (#305)
        emptyworkspace::doubleClick = on;
    else if (id == "simple.wheelByTrack") // round 190xm (#488, #489)
        plmouse::simpleWheelByTrack = on;
    else if (id == "simple.pastePreview") // round 190yv (B-Q2)
        pastepreview::enabled = on;
    else if (id == "playlist.zoomKeepsTrackTop") // round 190xm (#490)
        plmouse::zoomKeepsTrackTop = on;
    else if (id == "playlist.rightClickDeletes") // round 190xm (#477)
        plmouse::rightClickDeletesEverywhere = on;
    else if (id == "playlist.shortToolSets") // round 190xw (B8): the Playlist toolbars follow at the next layout (setExtra's caller repaints)
        layoutstyle::shortToolSets = on;
    else if (id == "playlist.sliceEscape") // round 190st (#339)
        sliceextras::escapeCancels = on;
    else if (id == "playlist.sliceHoverLine") // round 190st (#340)
        sliceextras::hoverLine = on;
    else if (id == "files.workTimeActive") // issue #498 (round 190xm)
        workclock::activeOnly = on;
    else if (id == "midi.mapModesPattern") // round 190yw (MainComponent turns a map mode off at its next layout check)
        inputextras::mapModesInPattern = on;
    else if (id == "midi.keyMapPattern") // round 193a
        inputextras::keyMapInPattern = on;
    else if (id == "metronome.accents") // round 190zb
        metronome::extrasOn.store (on);
    else if (id == "record.captureReady") // round 190zb (the main window's timer redraws the dot)
        capturecue::shown = on;
    else if (id == "plugins.formatInTitle") // round 190zs (#522; open plugin windows follow within a second)
        plugintitle::showFormat = on;
    else if (id == "plugins.popOutButton") // round 191u (d2; a plugin window opened after shows it or not)
        discover::popOutButton = on;
    else if (id == "plugins.drawnSizes") // round 192c (a window opened after it follows)
        windowplaces::rememberDrawnSizes = on;
    else if (id == "menus.flExact") // round 191u (the menus are built when opened)
        discover::menusFlExact = on;
    else if (id == "toolbar.searchField") // round 191u (a1; onChanged lays the toolbar out again)
        discover::searchField = on;
    else if (id == "menus.lynxCategory") // round 191u (b1; menus are built when opened, the picker when shown)
        discover::lynxCategory = on;
    else if (id == "startPage.suggestions") // round 191u (b1; the page reads it when shown)
        discover::startSuggestions = on;
    else if (id == "toolbar.layoutSwitch") // round 191u (c3; onChanged lays the toolbar out again)
        discover::layoutSwitch = on;
    else if (id == "tips.layoutSuggest") // round 191u (c4)
        discover::layoutSuggest = on;
    else if (id == "tips.didYouKnow") // round 191u (f1)
        discover::didYouKnow = on;
    else if (id == "stepEdit.lengthKeys") // round 190zb
    {
        stepedit::lengthKeysOn = on;
        stepedit::lengthOverride = 0;
    }
    else if (id == "typing.velocityKeys") // round 190yw
        inputextras::velocityKeys = on;
    else if (id == "pianoRoll.undoItems") // round 190yw (J-undo)
        inputextras::pianoRollUndo = on;
    else if (id == "menus.shortcutsClose") // issue #533 (round 191j)
        inputextras::menuShortcuts = on;
    else if (id == "files.mp3Gapless") // round 190zb_c (G-audioDecode bc876b): MP3 samples added from now on
        gaplessmp3::newSamples = on;
    else if (id == "playlist.channelVolumeCue") // issue #376 (round 190xm)
        clipcues::channelVolume = on;
    else if (id == "playlist.insertSoloCue") // issue #377 (round 190xm)
        clipcues::insertSolo = on;
    else if (id == "appearance.panelFade") // round 190yl (K-animation)
        ui::motion::panelFade() = on;
    else if (id == "appearance.smoothView") // issue #501 (round 190yr)
        ui::motion::smoothView() = on;
    else if (id == "appearance.areaTones") // issue #422 (round 190xm)
    {
        theme::colour::areas::tones = on;
        for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
            if (auto* c = juce::Desktop::getInstance().getComponent (i))
                c->repaint();
    }
    else if (id == "playlist.fileMarkerHints") // round 190st (#316)
        filemarkers::hintsOn = on;
    else if (id == "playlist.stretchSpeeds") // round 190st (#314)
        clipwarp::showSpeeds = on;
    else if (id == "playlist.tempoBeatPreview") // round 190zk-C
        ui::tempopreview::shown = on;
    else if (id == "playlist.dragMovesTracks") // round 190tp (#365)
        trackmovedrag::plainDragMoves = on;
    else if (id == "editing.pasteOsFiles") // round 190tp (#366)
        ospaste::enabled = on;
    else if (id == "playlist.stretchGrip") // round 190st (#291)
        stretchgrip::patternOn = on;
    else if (id == "playlist.stretchFromPosition") // round 192e (#291)
        stretchgrip::fromSongPosition = on;
    else if (id == "playlist.softMiddleLine") // round 192e (#277: off is FL's line, the menu has "no line" too)
        middleline::set (on ? middleline::Law::soft : middleline::Law::asInFl);
    else if (id == "playlist.stretchGripOther")
        stretchgrip::otherOn = on;
    else if (id == "audio.autoWarpDrop") // round 190ug
        clipwarp::dropAutoWarpPattern = on;
    else if (id == "audio.autoWarpDropClipLaunch")
        clipwarp::dropAutoWarpClipLaunch = on;
    else if (id == "plugins.latencyTransport") // round 190te (#356)
        latencytransport::patternOn.store (on);
    else if (id == "plugins.latencyTransportOther")
        latencytransport::otherOn.store (on);
    else if (id == "playlist.alwaysPianoRoll")
        patternclipopen::enabled() = on;
    else if (id == "mixer.altClickDeletes") // round 190sr (issue #320)
        slotaltclick::deletes() = on;
    else if (id == "mixer.slotDragCopy") // round 190ua (issue #370)
        slotdragcopy::enabled() = on;
    else if (id == "rack.shiftDragSelection") // round 190ut (issue #390)
        rackgroup::shiftDrag() = on;
    else if (id == "rack.stepLengths") // round 190y6 (issue #451)
        rowgrid::offered() = on;
    else if (id == "rack.selectionControls")
        rackgroup::plainGestures() = on;
    else if (id == "rack.stepPreview") // round 191k-B (issue #536)
        steppreview::enabled() = on;
    else if (id == "patterns.cloneKeepsNames") // round 190vq (issue #407)
        patternclone::keepNames() = on;
    else if (id == "patterns.uniqueClonesChannels") // round 190wm (issue #456)
        patternclone::uniqueClonesChannels() = on;
    else if (id == "playlist.ioOneClick") // round 190wm (issue #476)
        trackheader::ioOneClick() = on;
    else if (id == "simple.fxCount") // round 190wm (issue #467)
        simpletracks::fxShowsCount = on;
    else if (id == "audio.outputGuard") // round 190wm (issue #468)
        outputguard::enabled().store (on);
    else if (id == "audio.loopGuard") // round 191m (issue #468)
        loopguard::enabled().store (on);
    else if (id == "files.explainBlockedWrites") // round 191s
        writeblock::explain = on;
    else if (id == "mixer.automatedSlotFade") // round 190zk (190zh decision 1)
        automatedSlotFade().store (on);
    else if (id == "mixer.sleepingSlots") // round 190zk (E-smartDisable a24bfd)
        mixerops::showSleepingSlots().store (on);
    else if (id == "editing.selectToolResizes") // round 190sr (issue #273)
        gesture::selectToolResizes() = on;
    else if (id == "markers.commands" || id == "markers.range") // round 190sv (issue #304)
    {
        (id == "markers.commands" ? markers::commandMarkersOn() : markers::rangeMarkersOn()) = on;
        if (boundEngine != nullptr) // (the audio thread's marker table follows)
            boundEngine->getTransport().publishMarkers (makeMarkerPlan (boundEngine->getSong()));
    }
    else
        return false;
    if (onChanged)
        onChanged();
    changes().sendChangeMessage();
    if (id == "layout.trackOnly" && on)
        offerTracksForEveryInstrument();
    return true;
}

bool runAction (const std::string& id)
{
    if (id == "playlist.wheelZones" || id == "editing.tempTools" || id == "playlist.midiDrop" || id == "layout.trackOnly" || id == "playlist.headerWidth"
        || id == "playlist.clipLanesFolded" || id == "controlBar.liveScale" // (round 190oo: CS O-3, O-5)
        || id == "simple.dropStrip" // (round 190qu)
        || id == "playlist.mixerRows" || id == "playlist.routingCables" || id == "playlist.wideMeters" || id == "toolbar.meterValues" || id == "toolbar.secondaryTime" // (round 190so)
        || id == "toolbar.pinnedActions" || id == "toolbar.keyboardMiddleClick" || id == "playlist.headerRoom" // (round 190ss)
        || id == "clipFades.imported" || id == "clipFades.recorded" || id == "clipFades.split" // (round 190tr, #349)
        || id == "rack.shiftDragSelection" || id == "rack.selectionControls") // (round 190ut, #390)
        return setExtra (id, ! extraOn (id).value_or (true));
    // round 190jq: the pointer-click switch itself (toolbar button, menu, key); on also shows its button
    if (id == "playlist.pointerClick")
    {
        pointerclick::setOn (! pointerclick::on);
        ui::postHint ({ tr ("Click on an empty spot selects and moves the song position (pointer click)"), pointerclick::on ? tr ("On") : tr ("Off"), false, false });
        if (onChanged)
            onChanged();
        return true;
    }
    // automation clips as lanes: the switch of the layout shown (Pattern / Clip-launch)
    if (id == "playlist.clipLanes")
    {
        const auto clipLaunch = layoutstyle::current() == layoutstyle::Style::clipLaunch;
        cliplanes::setShownIn (clipLaunch, ! cliplanes::shownIn (clipLaunch, false));
        if (onChanged)
            onChanged();
        return true;
    }
    if (id == "playlist.clipsToLanes") // #191.3
    {
        if (boundEngine == nullptr || ! autolanes::shown() || laneview::movableClips (boundEngine->getSong()).empty())
            return true;
        int moved = 0;
        boundEngine->editSong ([&moved] (Song& s) { moved = laneview::clipsToLanes (s); });
        ui::postHint ({ tr ("{0} automation clips moved into their tracks' lanes (Edit › Undo takes it back)", { juce::String (moved) }), {} }, 3000);
        if (onChanged)
            onChanged();
        return true;
    }
    if (id == "layout.convertTrackOnly") // round 190qu (Discord 11-24)
    {
        if (layoutstyle::current() == layoutstyle::Style::pattern)
            convertToTrackOnly();
        return true;
    }
    if (id == "playlist.lanesToClips") // round 190qu (Discord 11-24): the way back, every lane of the tracks a clip again
    {
        if (boundEngine == nullptr || laneview::laneCount (boundEngine->getSong()) == 0)
            return true;
        int made = 0;
        boundEngine->editSong ([&made] (Song& s) { made = autolanes::lanesToClips (s); });
        ui::postHint ({ tr ("{0} automation lanes turned back into clips (Edit › Undo takes it back)", { juce::String (made) }), {} }, 3000);
        if (onChanged)
            onChanged();
        return true;
    }
    return false;
}

void addPlaylistMenuItems (const std::function<void (const char*, const juce::String&, bool, bool)>& add)
{
    // (#191.3: shown while the lanes are on, with how many clips it would move)
    if (autolanes::shown())
    {
        const auto movable = boundEngine != nullptr ? (int) laneview::movableClips (boundEngine->getSong()).size() : 0;
        add ("playlist.clipsToLanes", tr ("Move automation clips into their tracks' lanes ({0})", { juce::String (movable) }), movable > 0, false);
        // round 190qu (Discord 11-24): and back
        const auto lanes = boundEngine != nullptr ? laneview::laneCount (boundEngine->getSong()) : 0;
        add ("playlist.lanesToClips", tr ("Turn automation lanes back into clips ({0})", { juce::String (lanes) }), lanes > 0, false);
    }
    // round 190qu (Discord 11-24): the Simple layout's drop strip once the project has tracks
    if (layoutstyle::current() == layoutstyle::Style::simple)
        add ("simple.dropStrip", tr ("Show the drop strip under the tracks when the project has tracks"), true, simpletracks::dropStripAlways);
    // round 190jq (issues #191.3, #191, #164)
    {
        const auto style = layoutstyle::current();
        add ("playlist.clipLanes", tr ("Automation clips as lanes under their tracks"), style != layoutstyle::Style::simple,
             cliplanes::shownIn (style == layoutstyle::Style::clipLaunch, style == layoutstyle::Style::simple));
        if (style == layoutstyle::Style::clipLaunch) // round 190oo (CS O-3, LYNX extra: Live folds its automation lanes)
            add ("playlist.clipLanesFolded", tr ("Automation lanes start folded when a project opens (Clip-launch layout)"), true, cliplanes::foldedOnOpen);
        add ("playlist.pointerClick", tr ("Click on an empty spot selects and moves the song position (pointer click)"), style != layoutstyle::Style::simple, pointerclick::on);
        add ("playlist.headerWidth", tr ("Drag the track header column's right edge to widen it"), style != layoutstyle::Style::simple, headerwidth::draggable);
    }
    add ("playlist.wheelZones", tr ("Wheel: scroll over the track headers, zoom over the arrangement"), true, wheelzones::enabled());
    add ("editing.tempTools", tr ("Hold a tool key for a temporary tool"), true, temptool::enabled());
    add ("playlist.midiDrop", tr ("MIDI files dropped on the Playlist become pattern clips"), true, mididrop::playlistDrop());
}

// --- #191.1 temporary tools -------------------------------------------------------------------------------------------
TempToolHold& tempTools()
{
    static TempToolHold instance;
    return instance;
}

void TempToolHold::toolKey (temptool::Editor editor, int keyCode, EditTool before, EditTool chosen, std::function<EditTool()> now,
                            std::function<void (EditTool)> back)
{
    if (keyCode == 0 || ! temptool::enabled())
    {
        hold.cancel(); // a tool picked by a menu or a click ends any hold: that choice stays
        stopTimer();
        toolNow = nullptr;
        restore = nullptr;
        return;
    }
    if (hold.press (editor, keyCode, before, chosen, juce::Time::getMillisecondCounter()))
    {
        toolNow = std::move (now);
        restore = std::move (back);
        startTimerHz (30); // (only while a key is held)
    }
}

void TempToolHold::releaseNow (std::uint32_t now)
{
    stopTimer();
    EditTool back = EditTool::pencil;
    const auto current = toolNow ? toolNow() : hold.held;
    if (hold.release (now, current, back) && restore)
        restore (back);
    toolNow = nullptr;
    restore = nullptr;
}

void TempToolHold::timerCallback()
{
    if (! hold.active())
    {
        stopTimer();
        return;
    }
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        hold.mouseUsed();
    if (! juce::KeyPress::isKeyCurrentlyDown (hold.keyCode))
        releaseNow (juce::Time::getMillisecondCounter());
}

// --- #191.2 MIDI files ------------------------------------------------------------------------------------------------
bool isMidiFile (const juce::String& path)
{
    const juce::File f (path);
    return f.hasFileExtension ("mid;midi;smf") && ! f.isDirectory();
}

bool anyMidiFile (const juce::StringArray& files)
{
    return std::any_of (files.begin(), files.end(), [] (const juce::String& f) { return isMidiFile (f); });
}

namespace
{
juce::String refusal (const std::string& error, const juce::File& file)
{
    if (error == "audio track")
        return tr ("{0}: an audio track can't hold MIDI. Drop it on an instrument track or an empty track", { file.getFileName() });
    if (error == "no notes")
        return tr ("{0} has no notes", { file.getFileName() });
    return tr ("{0}: no track free for it", { file.getFileName() });
}

// `apply` makes the edit; `placed` hears each real (not trial) result, to move on to the next place
template <typename Apply, typename Placed>
bool dropEach (AudioEngine& engine, const juce::StringArray& files, Apply&& apply, Placed&& placed)
{
    bool any = false;
    for (const auto& path : files)
    {
        if (! isMidiFile (path))
            continue;
        const juce::File file (path);
        juce::String error;
        const auto midi = MidiFileIo::parseFile (file, error);
        if (! midi)
        {
            ui::postNotice ({ tr ("{0} could not be read: {1}", { file.getFileName(), error }), {} }, 4000);
            continue;
        }
        const auto name = file.getFileNameWithoutExtension().toStdString();
        // (a refused drop leaves no undo step: tried on a copy first)
        auto trial = engine.getSong();
        if (const auto check = apply (trial, *midi, name); ! check.ok)
        {
            ui::postNotice ({ refusal (check.error, file), {} }, 4000);
            continue;
        }
        mididrop::Result r;
        engine.editSong ([&] (Song& s) { r = apply (s, *midi, name); });
        any = any || r.ok;
        if (r.ok)
            placed (r);
        if (r.ok)
            ui::postHint ({ tr ("MIDI file {0}: a clip of pattern \"{1}\"", { file.getFileName(), lynx::utf8text::toJuce (name) }), {} }, 2500);
    }
    return any;
}
} // namespace

bool dropMidiOnPlaylist (AudioEngine& engine, const juce::StringArray& files, int track, std::int64_t start, bool liveStyle)
{
    liveStyle = liveStyle || trackonly::active(); // (Track-only mode: one instrument per track, as Live's arrangement)
    int next = track;
    return dropEach (
        engine, files,
        [&next, start, liveStyle] (Song& s, const midiimport::ParsedMidi& midi, const std::string& name) {
            return mididrop::dropOnPlaylist (s, midi, name, next, start, liveStyle);
        },
        [&next] (const mididrop::Result& r) {
            if (! r.tracks.empty())
                next = *std::max_element (r.tracks.begin(), r.tracks.end()) + 1; // (several files: one below the other)
        });
}

bool dropMidiOnSlot (AudioEngine& engine, const juce::StringArray& files, int track, int scene)
{
    int next = scene;
    return dropEach (
        engine, files,
        [&next, track] (Song& s, const midiimport::ParsedMidi& midi, const std::string& name) { return mididrop::dropOnSlot (s, midi, name, track, next); },
        [&next] (const mididrop::Result&) { ++next; });
}

// --- #191.6 takes and recorded envelopes -----------------------------------------------------------------------------
void showPickerItemMenu (AudioEngine& engine, ClipKind kind, int index, std::function<void()> edited,
                         std::function<void (int channel, bool zoom)> selectInPlaylist, const std::vector<int>* picked)
{
    const auto& song = engine.getSong();
    juce::PopupMenu menu;
    std::vector<int> targets; // the picked entries, valid for this list
    if (picked != nullptr)
        for (const auto p : *picked)
        {
            const auto valid = kind == ClipKind::audio
                                   ? p >= 0 && p < (int) song.channels.size() && song.channels[(std::size_t) p].instrument == InstrumentKind::audioClip
                                   : kind == ClipKind::automation && p >= 0 && p < (int) song.automations.size();
            if (valid && std::find (targets.begin(), targets.end(), p) == targets.end())
                targets.push_back (p);
        }
    const auto addDeleteSelected = [&] {
        if (targets.size() <= 1)
            return;
        // (round 193d: by their ids: the song may have changed while the menu was open, e.g. a guest's edit)
        const auto ids = pickersel::idsOf ({ targets }, takecleanup::sourceIds (engine.getSong(), kind == ClipKind::automation));
        menu.addItem (tr ("Delete") + " (" + juce::String ((int) targets.size()) + ")", [&engine, kind, ids, project = engine.getOpenCount(), edited] {
            const auto now = pickersel::withIds (ids, takecleanup::sourceIds (engine.getSong(), kind == ClipKind::automation));
            if (engine.getOpenCount() == project && ! now.empty())
                engine.editSong ([kind, now] (Song& s) {
                    if (kind == ClipKind::audio)
                        takecleanup::deleteAudioClips (s, now);
                    else
                        takecleanup::deleteAutomations (s, now);
                });
            if (edited)
                edited();
        });
        menu.addSeparator();
    };
    if (kind == ClipKind::audio && index >= 0 && index < (int) song.channels.size())
    {
        const auto name = lynx::utf8text::toJuce (song.channels[(std::size_t) index].name);
        menu.addSectionHeader (name);
        addDeleteSelected();
        // round 190zg (ledger rack-0004): FL's channel menu from the Playlist picker has "Select in playlist" (FLEngine_x64
        // channel-menu handler 0x123bdd0, hint "Hold shift to also zoom on selection"): the channel's clips selected, with
        // Shift held zoomed on too, as the Patterns version (round 190vt)
        if (selectInPlaylist)
            menu.addItem (tr ("Select in playlist"), [index, selectInPlaylist] {
                selectInPlaylist (index, juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown());
            });
        menu.addItem (tr ("Delete (its clips and its channel)"), [&engine, index, edited] {
            engine.editSong ([index] (Song& s) { takecleanup::deleteAudioClip (s, index); });
            if (edited)
                edited();
        });
    }
    else if (kind == ClipKind::automation && index >= 0 && index < (int) song.automations.size())
    {
        const auto name = lynx::utf8text::toJuce (song.automations[(std::size_t) index].name);
        menu.addSectionHeader (name);
        addDeleteSelected();
        const auto uses = takecleanup::automationUses (song, index);
        menu.addItem (uses > 0 ? tr ("Delete (with its {0} clips)", { juce::String (uses) }) : tr ("Delete"), [&engine, index, edited] {
            engine.editSong ([index] (Song& s) { takecleanup::deleteAutomation (s, index); });
            if (edited)
                edited();
        });
    }
    else
        return;
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void addPickerCleanupItems (juce::PopupMenu& menu, AudioEngine& engine, std::function<void()> edited)
{
    const auto& song = engine.getSong();
    const auto audio = (int) pltracks::unusedAudioClipChannels (song).size();
    const auto automations = (int) takecleanup::unusedAutomations (song).size();
    menu.addItem (tr ("Purge unused audio clips") + " (" + juce::String (audio) + ")", audio > 0, false, [&engine, edited] {
        engine.editSong ([] (Song& s) { pltracks::purgeUnusedAudioClips (s); });
        if (edited)
            edited();
    });
    menu.addItem (tr ("Delete unused automation clips ({0})", { juce::String (automations) }), automations > 0, false, [&engine, edited] {
        engine.editSong ([] (Song& s) { takecleanup::deleteUnusedAutomations (s); });
        if (edited)
            edited();
    });
}

void addBrowserDeleteItem (juce::PopupMenu& menu, AudioEngine& engine, bool automation, int index)
{
    const auto& song = engine.getSong();
    if (automation)
    {
        if (index < 0 || index >= (int) song.automations.size())
            return;
        menu.addSeparator();
        menu.addItem (tr ("Delete"), [&engine, index] { engine.editSong ([index] (Song& s) { takecleanup::deleteAutomation (s, index); }); });
        return;
    }
    if (index < 0 || index >= (int) song.channels.size() || song.channels[(std::size_t) index].instrument != InstrumentKind::audioClip)
        return;
    menu.addSeparator();
    menu.addItem (tr ("Delete (its clips and its channel)"), [&engine, index] {
        engine.editSong ([index] (Song& s) { takecleanup::deleteAudioClip (s, index); });
    });
}
} // namespace lynx::workflowextras
