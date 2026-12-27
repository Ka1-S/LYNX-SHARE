#pragma once

// Round 190yw (0.1.35 audit leftovers, B10): LYNX extras from Ableton Live for the FL layouts
// (Settings › LYNX extras; core/LynxExtras.h). No JUCE: tests/Misc190ywTests.inc.
//
//  - "midi.mapModesPattern" (audit F-midiLearn:6.0:814d4a): Live's MIDI Map Mode / Key Map Mode (round 190ef, ui/MapMode.h)
//    in the Pattern layout too, switched from Options › MIDI Map Mode / Key Map Mode. Their keys stay the Clip-launch
//    layout's: FL's Ctrl+M is File › Import › MIDI file (FLEngine EEImportMIDIMenu, ShortCut Ctrl+M) and keeps that
//    meaning. Round 193a (issue #497): MIDI Map Mode is on by default (it takes no key of FL's: one more item in the
//    Options menu). "midi.keyMapPattern", Key Map Mode and a project's key mappings there, stays off by default: a mapped
//    computer key takes a plain key from FL's shortcuts. FL-exact turns both off.
//  - "typing.velocityKeys" (audit F-typingKeyboard:3.0:b5a415): Live's computer MIDI keyboard sets the velocity of the
//    notes it plays with C (down) and V (up), in steps of 20 (Live's manual, "Computer MIDI Keyboard"). In FL's typing
//    keyboard C and V are notes (E and F of the Z row, FL's default layout), so on, they step the velocity instead and
//    those two notes are not typed: off by default in every layout (all of them use FL's typing layouts).

namespace lynx::inputextras
{
inline bool mapModesInPattern = true;  // MIDI Map Mode; ui-options.txt "mapModesPattern" (written only when off)
inline bool keyMapInPattern = false;   // Key Map Mode; ui-options.txt "keyMapPattern" (written only when on)
inline bool velocityKeys = false;      // ui-options.txt "typingVelocityKeys"
// "pianoRoll.undoItems" (audit J-undo:3.0:648480): the Piano roll's Edit menu starts with the main Edit menu's Undo items.
// FL Studio's Piano roll Edit menu has none (FLEngine DFM EEEditMenu: Cut, Copy, Paste, ...; its Undo is the main Edit
// menu's): a LYNX extra, on by default (no FL gesture changes, two menu items only); off and in FL-exact the Piano roll's
// Edit menu is FL's.
inline bool pianoRollUndo = true;      // ui-options.txt "pianoRollUndoItems"
// "menus.shortcutsClose" (issue #533, round 191j; cmake/LynxPatchJuce.cmake fix 471): a shortcut pressed while a menu or
// a context menu is open closes it and runs, as menus do in macOS apps and most editors. FL Studio 2026 keeps such keys
// in the open menu and does nothing (File menu open + F9 / Ctrl+Z: no Mixer, no undo; captured 12-19). A LYNX extra, on by
// default (no FL gesture changes: FL does nothing there); off, and in FL-exact, the menu keeps the key as FL's does.
inline bool menuShortcuts = true;      // ui-options.txt "menuShortcutsClose"

// Which keys an open menu hands on (when one of LYNX's shortcuts has them): those with Ctrl, Cmd or Alt, and the function
// keys F1-F24 (FL's window keys F5-F9 among them). Plain keys stay the menu's: letters jump to items (accelerators,
// type-to-jump), arrows / Return / Space / Esc move in it and choose, and FL's Delete with a menu open does nothing
// (REA_rodada165z-b row 7). Shift alone does not count.
constexpr bool menuKeyLeaves (bool ctrl, bool command, bool alt, bool functionKey, bool isShortcut, bool extraOn) noexcept
{
    return extraOn && isShortcut && (ctrl || command || alt || functionKey);
}

// Whether a map mode may be on in a layout: always in Clip-launch; in Pattern with its extra; never in Simple
constexpr bool mapModesAllowed (bool clipLaunch, bool patternLayout, bool extraOn) noexcept
{
    return clipLaunch || (patternLayout && extraOn);
}

// Live's computer keyboard velocity: 100 at the start, C / V step 20 down / up, kept in 1..127
constexpr int defaultTypingVelocity = 100;
constexpr int stepTypingVelocity (int velocity, int direction) noexcept
{
    const auto next = velocity + (direction < 0 ? -20 : direction > 0 ? 20 : 0);
    return next < 1 ? 1 : next > 127 ? 127 : next;
}
// The key's step: -1 for C, +1 for V, 0 for any other key (a letter's upper-case code)
constexpr int velocityKeyStep (int upperKeyCode) noexcept
{
    return upperKeyCode == 'C' ? -1 : upperKeyCode == 'V' ? 1 : 0;
}
} // namespace lynx::inputextras
