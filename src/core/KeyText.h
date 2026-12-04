#pragma once

// Issue #393 (round 190uv): every text that names a key shows the key of the platform LYNX runs on.
//
// LYNX's texts are written with FL Studio's Windows key names ("Search (Ctrl+F)", "Ctrl+click", "[Alt] no snap"). On a
// Mac that read "Ctrl" where the key is ⌘. Two kinds of text, two rules:
//  - a key of a key-map ACTION (Search the Browser, Undo, Typing keyboard...): the text has a {0} placeholder, filled with
//    the action's current key as the platform's menus write it (chordLabel: "Ctrl+F" on Windows and Linux, "⌘F" on macOS,
//    #378's moved keys and the user's own keys included; ui/KeyText.h);
//  - a mouse modifier or a key a panel reads itself ("Ctrl+click", "[Alt] no snap", "Alt+Up moves the item"): on macOS
//    FL for Mac's names, as LYNX's input code reads them (core/ModifierMap.h: FL's Ctrl role is ⌘ or Control, Alt is ⌥),
//    applied to every translated text (platformText, from ui/I18n.cpp's tr()).
// Windows and Linux texts stay as written. Pure functions, no JUCE: tests/KeyText190uvTests.inc formats texts for macOS,
// Windows and Linux on any machine.

#include "core/ModifierMap.h"

#include <string>
#include <vector>

namespace lynx::keys
{
struct Chord;
class KeyMap;
}

namespace lynx::keytext
{
using modmap::Os;

// The platform whose key names the texts use: modmap::hostOs() unless a check formats for another one (I18n's
// setKeyTextOs, which also starts tr()'s caches again). Any thread.
Os displayOs() noexcept;
void setDisplayOs (Os os) noexcept;

// A key's name on `os`: keys::toString's names ("F5", "Space", "Up", "Numpad +"); on macOS the glyphs its menus show
// for the keys that have one (↑ ↓ ← → ↩ ⌫ ⌦ ⎋ ⇥)
std::string keyName (int key, Os os);

// A key-map chord as `os`'s menus write it. Windows / Linux: keys::toString ("Ctrl+Shift+F"). macOS: Apple's style with
// FL for Mac's keys (FL's Ctrl -> ⌘, Alt -> ⌥, Apple's order ⌥⇧⌘): "⌘F", "⇧⌘Space", "⌥⌘Q", "⌘↑", "F5". "" for no key.
std::string chordLabel (const keys::Chord& chord, Os os);
// chordLabel read back: a key text in `os`'s style ("⇧⌘F", "⌥↑") or keys::toString's ("Ctrl+Shift+F", any platform) -> the
// chord; an invalid chord for a text that is not one key
keys::Chord parseLabel (const std::string& text, Os os);

// The first key of action `actionId` in `map` as chordLabel writes it; "" when the action has no key (unbound, or one the
// platform keeps: Metronome on macOS)
std::string actionLabel (const keys::KeyMap& map, const std::string& actionId, Os os);

// A translated text (`shown`, the translation of `english`) with the platform's key names. Windows / Linux: unchanged.
// macOS: a key chord written in it ("Ctrl+F", "Strg+Umschalt+F", "Alt+Up/Down") as chordLabel writes it ("⌘F", "⇧⌘F",
// "⌥↑/↓"), and the modifiers of gestures and of the keys a panel reads ("Ctrl+click", "[Ctrl]", "Alt: free") with FL for
// Mac's names (⌘, ⌥). Only the modifiers the English text names as keys change: Turkish "Alt" also means "lower" ("Alt
// orta" = Low mid) and stays where the English has no Alt. English texts that use the words as names ("Alt solo selected
// track(s)", a "Ctrl" MIDI controller label) stay too (namesNotKeys).
std::string platformText (const std::string& english, const std::string& shown, Os os);
// platformText for an English text
inline std::string platformText (const std::string& english, Os os) { return platformText (english, english, os); }

// The key chords with a modifier an English text names ("Search (Ctrl+F)" -> Ctrl+F; "Alt+Up/Down" -> Alt+Up, Alt+Down), the
// ones platformText rewrites (tests: a text naming an action's key must take it from the key map instead)
std::vector<keys::Chord> chordsIn (const std::string& english);

// The English texts whose "Ctrl" / "Alt" are names, not keys (FL's "Alt solo", Live's "MIDI Ctrl", a plugin's "Alt" switch)
const std::vector<std::string>& namesNotKeys();

// A text with key placeholders filled: {0}, {1}... by `keys` (chordLabel / actionLabel texts). A key that is empty (the
// action has none on this platform) leaves its placeholder out with the brackets around it ("Search ({0})" -> "Search",
// "[{0}] typing piano" -> "typing piano"); a placeholder that stands alone becomes "—".
std::string fillKeys (std::string text, const std::vector<std::string>& keys);
} // namespace lynx::keytext
