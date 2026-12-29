// Round 190am: the list behind Settings > LYNX extras (core/LynxExtras.h).

#include "core/LynxExtras.h"
#include "core/Preferences.h"

TEST (extras190am_extras_list)
{
    using namespace lynx;
    std::set<std::string_view> ids, keys;
    int count = 0;
    for (const auto& item : extras::items)
    {
        ++count;
        CHECK (! item.id.empty() && ! item.section.empty() && ! item.title.empty() && ! item.note.empty());
        CHECK (ids.insert (item.id).second);            // one line per extra
        CHECK (keys.insert (item.settingsKey).second);  // one preference per line: nothing is stored twice
        // "file:key" of the preference the feature already has
        const auto colon = item.settingsKey.find (':');
        CHECK (colon != std::string_view::npos && colon > 0 && colon + 1 < item.settingsKey.size());
        CHECK (item.settingsKey.substr (0, colon) == "ui-options.txt" || item.settingsKey.substr (0, colon) == "midi-settings.txt"
               || item.settingsKey.substr (0, colon) == "theme.lynxtheme"); // (round 190qw: the Soft look lives in the theme)
        CHECK (item.note.back() == '.'); // one line of explanation, a sentence
        // ... that names the switch's own place (rollup 0.1.32 step 3: round 190qi's lists have no other switch, and say so)
        CHECK (item.note.find ("Also ") != std::string_view::npos || item.note.find ("Its only switch is here.") != std::string_view::npos);
    }
    CHECK (count == 162); // (round 194t: windows.automationEditorOnCreate #594; round 193a: midi.keyMapPattern #497; round 193d: general.tracker, Discussion #486; round 193b: general.titleVersion #566; round 192e: playlist.clipGainInTitle, playlist.stretchFromPosition, playlist.softMiddleLine; round 191u: plugins.popOutButton, menus.flExact, toolbar.searchField, menus.lynxCategory, startPage.suggestions, toolbar.layoutSwitch, tips.layoutSuggest, tips.didYouKnow; round 191s: files.explainBlockedWrites; round 191m: audio.loopGuard #468; round 191k-B: rack.stepPreview #536; round 191j: menus.shortcutsClose #533; round 190zs: plugins.formatInTitle #522; round 190zg: audioEditor.alternateUndo, audioEditor.largeUndo (D6 of round 190zb); round 190zk: mixer.automatedSlotFade, mixer.sleepingSlots; round 190zk-C: playlist.tempoBeatPreview; round 190zb_c: files.mp3Gapless; round 190zb_a: midi.valueScaling, midi.learnDetect, metronome.accents, record.captureReady, stepEdit.lengthKeys; round 190yv: mixer.trackSpacers #503, simple.pastePreview B-Q2; round 190yw: midi.mapModesPattern, typing.velocityKeys, pianoRoll.undoItems; round 190yr: appearance.smoothView #501, playlist.trackSpacers #503; round 190yl: appearance.panelFade, simple.trackerTab; round 190y6: rack.stepLengths, issue #451; round 190xw: playlist.shortToolSets; round 190xm lead: files.workTimeActive #498, playlist.channelVolumeCue #376, playlist.insertSoloCue #377, appearance.areaTones #422; round 190xm part pl: simple.wheelByTrack, playlist.zoomKeepsTrackTop, playlist.rightClickDeletes, issues #489 #490 #477; round 190y1: mixer.loudnessSimple, mixer.phase; round 190wx: plugins.crashProneSeparate; round 190wm: patterns.uniqueClonesChannels, issue #456; playlist.ioOneClick, issue #476; simple.fxCount, issue #467; audio.outputGuard, issue #468; round 190vm: playlist.timeSelectionDrag, issue #409; round 190vq: patterns.cloneKeepsNames, issue #407; round 190vj: browser.recentDownloads; round 190ug: audio.autoWarpDrop, audio.autoWarpDropClipLaunch, owner decision; round 190ut: rack.shiftDragSelection, rack.selectionControls, issue #390; round 190up: pianoRoll.shiftSelectsInDraw, PR #384; round 190ue: file.saveWindowAlways, PR #373; round 190ua: mixer.slotDragCopy, issue #370; round 190tr: clipFades.imported, clipFades.recorded, clipFades.split, issue #349; round 190tp: playlist.dragMovesTracks, issue #365; editing.pasteOsFiles, issue #366; round 190te: plugins.latencyTransport, plugins.latencyTransportOther, issue #356; round 190td: general.escClearsSelection, owner decision D1; round 190tb: editing.plainArrowsMove; round 190sw: playlist.routingCables, issue #292; round 190sv: markers.commands, markers.range, issue #304; round 190st: playlist.sliceEscape, playlist.sliceHoverLine, playlist.fileMarkerHints, playlist.stretchSpeeds, playlist.stretchGrip, playlist.stretchGripOther; round 190ss: toolbar.pinnedActions, toolbar.workTime, toolbar.keyboardMiddleClick, playlist.headerRoom; round 190sr: mixer.altClickDeletes, issue #320; editing.selectToolResizes, issue #273; PR #344, FKHR26: playlist.alwaysPianoRoll; round 190so: playlist.pinnedTracks, playlist.mixerRows, playlist.wideMeters, toolbar.meterValues, toolbar.secondaryTime, playlist.markerNumberKeys, general.emptyDoubleClick; round 190se: browser.doubleClickAdds, issue #323; round 190rs: playlist.routingHints; round 190ro: editing.zoomKeysLynx; rollup 0.1.32 step 3: theme.tracksFromAccent, plugins.recent, plugins.oneRow, browser.midiPreview, browser.tabCompletes listed; round 190qw: theme.softLook; round 190qu: simple.dropStrip; rollup 0.1.32 step 2: mixer.peakValues, mixer.correlation, audioEditor.wheelScrolls, toolbar.grouped listed; round 190qk: general.stretchedClipsLoop, listed; round 190qr: editing.zoomAtSongPosition, playlist.gainHandleFollowsView, export.doneSound, export.doneWindow; round 190qo: file.alwaysCollect, export.noDialog; round 190qm: playlist.darkenMutedTracks, PR #268, on by default; round 190qj: playlist.dimUnselectedTracks, PR #267, on by default; round 190pm: simple.touchMode; round 190pf: playlist.chordLane, pianoRoll.chordHighlight; round 190pe: playlist.trackVersions; round 190pa: playlist.rangeEdits; round 190oq: editing.muteKeyToggles, general.startPage; round 190op: playlist.trackStates; round 190on: pianoRoll.stackedLanes; round 190ol: playlist.sectionsLane; round 190oo: playlist.shadeFadedAudio, project.clipLaunchStrips, simple.projectName, playlist.clipLanesFolded, controlBar.liveScale; round 190nq: playlist.rulerSeeksAnyTool; round 190ng: general.escCloses; round 190lo: polyEdit.prepareOnOpen; round 190kx: simple.loopDetect; round 190gz: project.linkTracks; round 190ht: playlist.trackInserts; round 190io: mixer.stripInserts; round 190iu: wheel zones, temporary tools, MIDI drop, Track-only; round 190jq: header width, pointer click, clip lanes; round 190jz: transport.wToStart)
    for (const auto* id : { "mixer.loudness", "mixer.usedOnly", "mixer.keepLostLinks", "mixer.followPlaylist", "playlist.automationLanes",
                            "pianoRoll.songBarsRuler", "general.hoverValues", "playlist.trackInserts", "mixer.stripInserts", "playlist.dimUnselectedTracks" })
        CHECK (ids.count (id) == 1);
    // the one kept in the MIDI settings is off in a fresh profile and round-trips under the key the list names
    prefs::MidiPrefs midi;
    CHECK (! midi.gamepad);
    midi.gamepad = true;
    CHECK (midi.toText().find ("gamepad=1") != std::string::npos && prefs::MidiPrefs::fromText (midi.toText()).gamepad);
}
