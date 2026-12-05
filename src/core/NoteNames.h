#pragma once

// Note names as FL's Settings › General › Note names / Black notes (REA round 165f [DFM TMIDIForm: "English",
// "Germanic", "Solfege (do, re, mi, ...)"; "Sharps - #", "Flats - ♭"]). The choice is global (the UI reads it).
// Octave numbers stay FL's: key 60 = C5.

#include <atomic>
#include <string>

namespace lynx::notenames
{
enum class Style
{
    english,
    germanic, // B natural is H, B flat is B
    solfege   // do, re, mi, fa, sol, la, si
};

inline std::atomic<int> currentStyle { 0 };
inline std::atomic<bool> currentFlats { false };
// LYNX (Busy Works Beats' video, round 170a): the Piano roll can name every key, not only the Cs; Settings › General and
// the Piano roll's menu switch it. Round 190jo (design190ia FM-17, FL-exact): off by default, FL names only the Cs.
// Round 190vt (QW-F15): FL's View › Keyboard options › Key labels (EEKBLabelNone / All / Octaves / Highlighted, and the
// EEKBLabelWhiteOnly check): None, All notes, Root notes (FL's default: the C keys, or the chosen scale's root), Highlighted
// notes (the keys of the scale highlighting; without one, the roots), and "White notes only" (no names on the black keys;
// ticked by default and greyed in Root notes, as FL 2026 shows it: live check 190vp raw/m07c.png). Saved as
// pianoRollKeyLabels / pianoRollKeyLabelsWhite; the old pianoRollEveryKeyName (on = "every key named") reads as All notes
// without White notes only, off as Root notes. LYNX's "Note names on every key" (Settings, the Piano roll menu) = All notes
// with White notes only off.
enum class KeyLabels
{
    none = 0,
    all = 1,
    root = 2,
    highlighted = 3
};
inline std::atomic<int> keyLabels { (int) KeyLabels::root };
inline std::atomic<bool> whiteKeysOnly { true };
inline KeyLabels keyLabelMode() noexcept
{
    const auto m = keyLabels.load (std::memory_order_relaxed);
    return m >= 0 && m <= 3 ? (KeyLabels) m : KeyLabels::root;
}
inline bool everyKeyNamed() noexcept { return keyLabelMode() == KeyLabels::all && ! whiteKeysOnly.load (std::memory_order_relaxed); }
// LYNX's "Note names on every key" switch: on = All notes on every key, off = Root notes (FL's default)
inline void setEveryKeyNamed (bool on) noexcept
{
    keyLabels.store ((int) (on ? KeyLabels::all : KeyLabels::root));
    if (on)
        whiteKeysOnly.store (false);
}
// Whether the Piano roll's key `key` shows its name: `root` = it is a root key (C, or the chosen scale's root); `inScale` =
// it is one of the highlighted keys; `scaleShown` = a scale is highlighted at all.
inline bool labelsKey (int key, bool root, bool inScale, bool scaleShown) noexcept
{
    const auto pc = ((key % 12) + 12) % 12;
    const auto black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    const auto white = ! (black && whiteKeysOnly.load (std::memory_order_relaxed));
    switch (keyLabelMode())
    {
        case KeyLabels::none: return false;
        case KeyLabels::all: return white;
        case KeyLabels::highlighted: return scaleShown ? inScale && white : root;
        case KeyLabels::root: break;
    }
    return root;
}

inline Style style() noexcept { return (Style) currentStyle.load (std::memory_order_relaxed); }
inline bool flats() noexcept { return currentFlats.load (std::memory_order_relaxed); }

// The name of pitch class 0..11 (0 = C).
inline std::string pitchName (int pitchClass, Style s, bool useFlats)
{
    static const char* english[2][12] = { { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" },
                                          { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" } };
    static const char* germanic[2][12] = { { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "B", "H" },
                                           { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "B", "H" } };
    static const char* solfege[2][12] = { { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" },
                                          { "Do", "Reb", "Re", "Mib", "Mi", "Fa", "Solb", "Sol", "Lab", "La", "Sib", "Si" } };
    const auto pc = ((pitchClass % 12) + 12) % 12;
    const auto f = useFlats ? 1 : 0;
    switch (s)
    {
        case Style::germanic: return germanic[f][pc];
        case Style::solfege: return solfege[f][pc];
        default: return english[f][pc];
    }
}

inline std::string pitchName (int pitchClass) { return pitchName (pitchClass, style(), flats()); }

// "C5" for key 60 (FL's octave numbering), in the current style.
inline std::string keyName (int key) { return pitchName (key) + std::to_string (key / 12); }
} // namespace lynx::notenames
