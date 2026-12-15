#pragma once

// Round 190ih (PLAN R12, owner decision L1): Ableton Live's keyboard shortcuts in the Clip-launch layout. Live's
// manual (Keyboard Shortcuts; Live Concepts 3.6; Arrangement View 6.13) gives them; in this layout they take Live's
// meaning, as round 190cm did for Ctrl+I / Ctrl+R (core/SessionKeys.h). In the Pattern (FL) and Simple layouts
// nothing changes: the chords fall through to LYNX's key map there.
//
//   Tab           toggle Session ↔ Arrangement view       (LYNX: the clip grid ↔ the Playlist; from "Both", the grid)
//   O             metronome on / off                      (FL layout: Ctrl+M, which is MIDI Map Mode here)
//   F9            Arrangement Record (recording on / off)  (FL layout: F9 = Mixer)
//   Ctrl+Shift+F9 Session Record (the selected scene)
//   F10           Back to Arrangement                     (FL layout: F10 = MIDI settings)
//   M             Computer MIDI Keyboard on / off          (FL layout: Ctrl+T)
//   Ctrl+Alt+B    show / hide the Browser                 (FL layout: Alt+F8)
//   Ctrl+Shift+F  Follow on / off                         (the Playlist's follow)
//   Ctrl+J        Consolidate (LYNX's consolidate of the Playlist selection, which renders it to audio)
//   Ctrl+D        Duplicate the Playlist's selected clips (issue #412, round 190vm; FL's Ctrl+D is Deselect, its Duplicate
//                 Ctrl+B, both kept in the Pattern layout). Only with the Playlist focused and clips selected; elsewhere the
//                 key goes on (the clip grid's own Ctrl+D, Deselect)
// Not here yet (they need the clip grid or the Playlist, edited by another round): 0 = deactivate the selected clip,
// Ctrl+E = split, Shift+? = Info View.
//
// Round 190yl (owner decision D6 12-13 = 190vp OWNER-Q 5 / L-Q1; audit C-clipGrid 81904b, K-a11yKeyboard db39cb):
//   Alt+0 … Alt+7  focus the Control Bar, Session View, Arrangement View, Clip View, Device View, the Browser, the Groove
//                  Pool, Help View [Live 12 Trial's own lessons, "Keyboard Navigation": "Alt + 0 focus the Control Bar" …
//                  "Alt + 7 focus Help View"]. In the Pattern layout Alt+1 … Alt+0 stay FL's recent projects (File › Recent
//                  lists them in every layout). LYNX's Help View is the Tools guide.
//   Ctrl+T         Insert Audio Track, Ctrl+Shift+T Insert MIDI Track (Live's Create menu) with any panel focused (190rs
//                  had them on the focused clip grid only and left Ctrl+T to the typing keyboard; M is Live's switch for it)
//   Shift+O / M / H  the single-letter keys still act while the Computer MIDI Keyboard is on [the same lessons, "Keyboard
//                  Workflow": "Shortcuts that contain a single letter key … can now be used even when the Computer MIDI
//                  Keyboard is enabled by adding Shift"]
// and Live's Computer MIDI Keyboard layout (liveTypingKey below) for the typing keyboard in this layout.

#include "core/KeyMap.h"
#include "core/LayoutStyle.h"

namespace lynx::livekeys
{
enum class Command
{
    none, toggleView, metronome, arrangementRecord, sessionRecord, backToArrangement, computerKeyboard, browser, follow, consolidate,
    continuePlay, // round 190ld (DL-66): Live's Shift+Space "Continue Play" from where the song stopped
    optimizeHeight, // round 190vt (QW-L2): Live's H "Optimize Arrangement Height" (a toggle; the typing keyboard keeps H when on)
    optimizeWidth,  // round 190yv (audit 611380; capture 190yv V2, the Arrangement's "H W" buttons): Live's W, "Optimize
                    // Arrangement Width" (a toggle; the typing keyboard keeps W, Shift+W still acts)
    duplicate,    // round 190vm (issue #412): Ctrl+D duplicates the Playlist's selected clips
    // round 190yl: Live's focus keys and its Create menu's track keys
    focusControlBar, focusSession, focusArrangement, focusClipView, focusDeviceView, focusBrowser, focusGroovePool, focusHelp,
    insertAudioTrack, insertMidiTrack
};

constexpr Command commandFor (keys::Chord chord, layoutstyle::Style style) noexcept
{
    using namespace keys;
    if (style != layoutstyle::Style::clipLaunch)
        return Command::none;
    const auto key = chord.key >= 'a' && chord.key <= 'z' ? chord.key - 'a' + 'A' : chord.key;
    switch (chord.mods)
    {
        case none:
            if (key == tab) return Command::toggleView;
            if (key == 'O') return Command::metronome;
            if (key == f9) return Command::arrangementRecord;
            if (key == f10) return Command::backToArrangement;
            if (key == 'M') return Command::computerKeyboard;
            if (key == 'H') return Command::optimizeHeight;
            if (key == 'W') return Command::optimizeWidth; // (round 190yv)
            return Command::none;
        case ctrl | shift:
            if (key == f9) return Command::sessionRecord;
            if (key == 'F') return Command::follow;
            if (key == 'T') return Command::insertMidiTrack; // (round 190yl)
            return Command::none;
        case ctrl | alt:
            return key == 'B' ? Command::browser : Command::none;
        case shift:
            if (key == space) return Command::continuePlay;
            // round 190yl: Live 12's Shift + a single-letter key while the Computer MIDI Keyboard takes the plain letter
            if (key == 'O') return Command::metronome;
            if (key == 'M') return Command::computerKeyboard;
            if (key == 'H') return Command::optimizeHeight;
            if (key == 'W') return Command::optimizeWidth; // (round 190yv)
            return Command::none;
        case ctrl:
            if (key == 'T') return Command::insertAudioTrack; // (round 190yl)
            return key == 'J' ? Command::consolidate : key == 'D' ? Command::duplicate : Command::none;
        case alt: // round 190yl: Live's Navigate menu
            switch (key)
            {
                case '0': return Command::focusControlBar;
                case '1': return Command::focusSession;
                case '2': return Command::focusArrangement;
                case '3': return Command::focusClipView;
                case '4': return Command::focusDeviceView;
                case '5': return Command::focusBrowser;
                case '6': return Command::focusGroovePool;
                case '7': return Command::focusHelp;
                default: return Command::none;
            }
        default:
            return Command::none;
    }
}

// the key's text for a menu row ("\tO"), empty where the key does not act
constexpr const char* menuKey (Command c, layoutstyle::Style style) noexcept
{
    if (style != layoutstyle::Style::clipLaunch)
        return "";
    switch (c)
    {
        case Command::toggleView: return "\tTab";
        case Command::metronome: return "\tO";
        case Command::arrangementRecord: return "\tF9";
        case Command::sessionRecord: return "\tCtrl+Shift+F9";
        case Command::backToArrangement: return "\tF10";
        case Command::computerKeyboard: return "\tM";
        case Command::browser: return "\tCtrl+Alt+B";
        case Command::follow: return "\tCtrl+Shift+F";
        case Command::consolidate: return "\tCtrl+J";
        case Command::continuePlay: return "\tShift+Space";
        case Command::optimizeHeight: return "\tH";
        case Command::optimizeWidth: return "\tW"; // (round 190yv)
        case Command::duplicate: return "\tCtrl+D";
        case Command::focusControlBar: return "\tAlt+0";
        case Command::focusSession: return "\tAlt+1";
        case Command::focusArrangement: return "\tAlt+2";
        case Command::focusClipView: return "\tAlt+3";
        case Command::focusDeviceView: return "\tAlt+4";
        case Command::focusBrowser: return "\tAlt+5";
        case Command::focusGroovePool: return "\tAlt+6";
        case Command::focusHelp: return "\tAlt+7";
        case Command::insertAudioTrack: return "\tCtrl+T";
        case Command::insertMidiTrack: return "\tCtrl+Shift+T";
        case Command::none: break;
    }
    return "";
}
// Round 190yl (K-a11yKeyboard db39cb / K-layoutClipLaunch 424aad: FL's typing keyboard took Live's B and M): Live's
// Computer MIDI Keyboard [Live 12 manual, "Using the Computer Keyboard to Play MIDI": the middle row A … ; plays white
// keys, the row above (W E T Y U O P) black keys, Z / X shift the octave, C / V the velocity in steps of 20; the A key is
// C3 = MIDI 60 at the start, velocity 100]. Used by the typing keyboard in the Clip-launch layout while its layout is
// FL's default Piano; every other key (B, M, N, Q, R, I, 1-0...) stays a shortcut there.
struct LiveTyping
{
    int semitone = -1;    // 0 = the octave's C (the A key) … 16 = E above (;)
    int octaveStep = 0;   // Z: -1, X: +1
    int velocityStep = 0; // C: -1, V: +1
    constexpr bool taken() const noexcept { return semitone >= 0 || octaveStep != 0 || velocityStep != 0; }
};

constexpr LiveTyping liveTypingKey (int key) noexcept
{
    const auto k = key >= 'a' && key <= 'z' ? key - 'a' + 'A' : key;
    constexpr char row[] = "AWSEDFTGYHUJKOLP;";
    for (int i = 0; row[i] != 0; ++i)
        if (row[i] == k)
            return { i, 0, 0 };
    if (k == 'Z') return { -1, -1, 0 };
    if (k == 'X') return { -1, 1, 0 };
    if (k == 'C') return { -1, 0, -1 };
    if (k == 'V') return { -1, 0, 1 };
    return {};
}

constexpr int liveTypingBaseNote = 60;      // the A key at the start (Live's C3)
constexpr int liveTypingVelocityStart = 100;
constexpr int liveTypingVelocityStep = 20;
constexpr int liveTypingOctaveMin = -5, liveTypingOctaveMax = 4; // (C-2 … C7 on the A key)
} // namespace lynx::livekeys
