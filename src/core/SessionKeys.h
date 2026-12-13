#pragma once

#include "core/ModifierMap.h"

// Round 190cm (the 0.1.27 rollup, coordinator's decision): the Ableton-style keys must not hide FL-layout globals.
// Three of the reference DAW's keys clash with a global shortcut of LYNX's key map (core/KeyMap.cpp):
//   Ctrl+Shift+M  new empty MIDI clip in the clip grid (round 190bv)      × file.exportMidi
//   Ctrl+I        insert warp markers in the audio editor (round 190cg)   × record.waitForInput
//   Ctrl+U        quantize audio in the audio editor (round 190cg)        (free in the key map today)
// Round 190ef adds the reference's keys for the scene, draw and map commands (its menu file names them, see
// docs/analise/REA_rodada190ef.md):
//   Ctrl+I        Insert Scene, with the clip grid focused                × record.waitForInput
//   Ctrl+Shift+I  Capture and Insert Scene, with the clip grid focused    (free in the key map today)
//   Ctrl+R        Rename the selected scene / track, clip grid focused    × file.exportWav (round 190xt; was file.export)
//   B             Draw Mode on / off                                      × playlist.tool.brush, pianoRoll.tool.brush
//   Ctrl+M        MIDI Map Mode on / off                                  × transport.metronome
//   Ctrl+K        Key Map Mode on / off                                   × rack.graphEditor (Channel Rack focus)
// Round 190ff adds the reference's Freeze Track key (its clip menu shows it [SHOT live190ei/shots/live-audioclip-context-menu.png]):
//   Ctrl+Shift+Alt+F  Freeze / Unfreeze the selected track, clip grid focused  (free in the key map today)
// Round 190im adds two more of the reference's keys (its Keyboard Shortcuts: "Deactivate Selected Clip 0", "Split Ctrl+E"):
//   0             Deactivate / Activate the selected clip, clip grid focused    (free in the key map today)
//   Ctrl+E        Split the Playlist's selected clips                           × record.stepEdit
// Round gap190og adds the reference's Crop Clip key (its clip menu shows it [SHOT details2_190ld/shots/ref/live-clip-menu.png]):
//   Ctrl+Shift+J  Crop Clip on the selected MIDI clip, clip grid focused         (free in the key map today)
// Round 190ug adds the reference's Create Follow Action Chain key (its clip menu with several clips selected shows it
// [LIVE 12.4.16, /mnt/e/lynx-work/ableton034_190ug/raw/l08c.png]):
//   Ctrl+Shift+Enter  Create Follow Action Chain on the selected clips, clip grid focused (Ctrl+Enter keeps launching
//                     the scene; free in the key map today)
// They act as default keys only in the Clip-launch (Ableton-style) layout: there the panel's key wins, as in the
// reference. In FL's Pattern layout and in the Simple layout the commands stay in their menus without a key, the
// chord is not taken and falls through to the key map — "Recording waits for input" keeps Ctrl+I and "Export a MIDI
// file" keeps Ctrl+Shift+M. The same rule as the hot-swap key Q (core/HotSwap.h keyActsInLayout). No JUCE here.

#include "core/LayoutStyle.h"

namespace lynx::sessionkeys
{
enum class Command
{
    gridNewMidiClip, audioInsertWarpMarkers, audioQuantize,
    gridInsertScene, gridCaptureInsertScene, gridRename, // round 190ef
    drawMode, midiMapMode, keyMapMode,                   // round 190ef
    freezeTrack,                                         // round 190ff: Freeze / Unfreeze Track, the clip grid focused
    gridDeactivateClip, // round 190im (R12): 0 = Deactivate / Activate the selected clip, the clip grid focused
    splitClips,         // round 190im (R12): Ctrl+E = Split the Playlist's selected clips (at the time selection's edges / the playhead)
    gridCropClip,       // round gap190og (detail-020): Ctrl+Shift+J = Crop Clip on the selected MIDI clip, the clip grid focused
    // round 190rs (G-30, coordinator 11-26): Live's track keys, the clip grid focused. With a track's title selected Ctrl+D
    // duplicates the track and Del deletes it (a selected clip keeps its own Ctrl+D / Del); Ctrl+Shift+T inserts a MIDI
    // track and Ctrl+Alt+T a return track. Live's Insert Audio Track key, Ctrl+T, stays LYNX's typing keyboard (global).
    gridDuplicateTrack, gridDeleteTrack, gridInsertMidiTrack, gridInsertReturnTrack,
    gridFollowChain // round 190ug (session-048): Ctrl+Shift+Enter = Create Follow Action Chain on the selected clips
};

constexpr bool defaultKeyActs (Command, layoutstyle::Style style) noexcept { return style == layoutstyle::Style::clipLaunch; }
// … in the layout the main window shows now
inline bool defaultKeyActs (Command c) noexcept { return defaultKeyActs (c, layoutstyle::current()); }

// the key's text for a menu row ("\tCtrl+I"), empty where the key does not act
inline const char* menuKey (Command c, layoutstyle::Style style) noexcept
{
    if (! defaultKeyActs (c, style))
        return "";
    switch (c)
    {
        case Command::gridNewMidiClip: return "\tCtrl+Shift+M";
        case Command::audioInsertWarpMarkers: return "\tCtrl+I";
        case Command::audioQuantize: return "\tCtrl+U";
        case Command::gridInsertScene: return "\tCtrl+I";
        case Command::gridCaptureInsertScene: return "\tCtrl+Shift+I";
        case Command::gridRename: return "\tCtrl+R";
        case Command::drawMode: return "\tB";
        // (round 190uk, issue #378: on a Mac ⌘M is macOS's Minimize; the toolbar's MIDI button switches the mode there)
        case Command::midiMapMode: return modmap::hostOs() == modmap::Os::mac ? "" : "\tCtrl+M";
        case Command::keyMapMode: return "\tCtrl+K";
        case Command::freezeTrack: return "\tCtrl+Shift+Alt+F";
        case Command::gridDeactivateClip: return "\t0";
        case Command::splitClips: return "\tCtrl+E";
        case Command::gridCropClip: return "\tCtrl+Shift+J";
        case Command::gridDuplicateTrack: return "\tCtrl+D";
        case Command::gridDeleteTrack: return "\tDel";
        case Command::gridInsertMidiTrack: return "\tCtrl+Shift+T";
        case Command::gridInsertReturnTrack: return "\tCtrl+Alt+T";
        case Command::gridFollowChain: return "\tCtrl+Shift+Enter";
    }
    return "";
}
inline const char* menuKey (Command c) noexcept { return menuKey (c, layoutstyle::current()); }
} // namespace lynx::sessionkeys
