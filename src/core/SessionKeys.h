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

#include "core/KeyMap.h"
#include "core/KeyText.h" // (round 190zp-B: captions in the platform's key names)
#include "core/LayoutStyle.h"

#include <string>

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

// Round 190zp-B (audit K-consistency ea7f32 / K-platformConventions b715f1: inline "\t<key>" captions): each command's key
// as a chord, and the caption a menu row shows made from it in the platform's key names (core/KeyText.h; Live's "Del").
constexpr keys::Chord chordOf (Command c) noexcept
{
    using namespace keys;
    switch (c)
    {
        case Command::gridNewMidiClip: return { 'M', (std::uint8_t) (ctrl | shift) };
        case Command::audioInsertWarpMarkers: return { 'I', ctrl };
        case Command::audioQuantize: return { 'U', ctrl };
        case Command::gridInsertScene: return { 'I', ctrl };
        case Command::gridCaptureInsertScene: return { 'I', (std::uint8_t) (ctrl | shift) };
        case Command::gridRename: return { 'R', ctrl };
        case Command::drawMode: return { 'B', none };
        case Command::midiMapMode: return { 'M', ctrl };
        case Command::keyMapMode: return { 'K', ctrl };
        case Command::freezeTrack: return { 'F', (std::uint8_t) (ctrl | shift | alt) };
        case Command::gridDeactivateClip: return { '0', none };
        case Command::splitClips: return { 'E', ctrl };
        case Command::gridCropClip: return { 'J', (std::uint8_t) (ctrl | shift) };
        case Command::gridDuplicateTrack: return { 'D', ctrl };
        case Command::gridDeleteTrack: return { del, none };
        case Command::gridInsertMidiTrack: return { 'T', (std::uint8_t) (ctrl | shift) };
        case Command::gridInsertReturnTrack: return { 'T', (std::uint8_t) (ctrl | alt) };
        case Command::gridFollowChain: return { enter, (std::uint8_t) (ctrl | shift) };
    }
    return {};
}

// A key's caption in a menu row: "\t" and the chord in the platform's key names (core/KeyText.h: "Ctrl+X" on Windows /
// Linux, "⌘X" on macOS); FL's and Live's menus write Delete as "Del". The clip grid's and the Device View's own keys too.
inline std::string caption (keys::Chord chord)
{
    auto text = keytext::chordLabel (chord, keytext::displayOs());
    if (keytext::displayOs() != modmap::Os::mac && chord.key == keys::del)
        text = text.substr (0, text.size() - std::string ("Delete").size()) + "Del";
    return text.empty() ? std::string() : "\t" + text;
}

// the key's text for a menu row ("\tCtrl+I"), empty where the key does not act
inline std::string menuKey (Command c, layoutstyle::Style style)
{
    if (! defaultKeyActs (c, style))
        return {};
    // (round 190uk, issue #378: on a Mac ⌘M is macOS's Minimize; the toolbar's MIDI button switches the mode there)
    if (c == Command::midiMapMode && modmap::hostOs() == modmap::Os::mac)
        return {};
    return caption (chordOf (c));
}
inline std::string menuKey (Command c) { return menuKey (c, layoutstyle::current()); }
} // namespace lynx::sessionkeys
