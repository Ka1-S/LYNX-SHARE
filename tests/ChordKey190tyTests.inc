// Round 190ty (issue #369, esiowry): the Chord helper reads the key from the selected chord AND the chords before it, with
// the scale the user set as a strong hint; the selected chord's root no longer forces the tonic (core/ModalHelper.h,
// "the key the chords imply").
#include "core/ModalHelper.h"

namespace chordkey190ty
{
using namespace lynx::modalhelp;
// a chord as keys from its root key and intervals
inline std::vector<int> ch (int root, std::initializer_list<int> intervals)
{
    std::vector<int> out;
    for (const auto i : intervals)
        out.push_back (root + i);
    return out;
}
inline std::vector<int> maj (int root) { return ch (root, { 0, 4, 7 }); }
inline std::vector<int> mnr (int root) { return ch (root, { 0, 3, 7 }); }
inline std::vector<int> dom7 (int root) { return ch (root, { 0, 4, 7, 10 }); }
inline std::vector<int> min7 (int root) { return ch (root, { 0, 3, 7, 10 }); }
inline std::vector<int> maj7 (int root) { return ch (root, { 0, 4, 7, 11 }); }
inline bool is (const Analysis& a, int tonic, Mode mode) { return a.valid && a.key.tonic == tonic && a.key.mode == mode; }
inline std::string figure (const Analysis& a) { return numeralFigure (a.key, a.chord, a.quality); }
} // namespace chordkey190ty

TEST (chordkey190ty_issue369_c_f_dm7_is_c_major_ii7)
{
    using namespace chordkey190ty;
    // the issue's progression: C, F, then Dm7 selected (D5 F5 A5 C6) — C Ionian, Dm7 = ii7 (it read D Dorian, i)
    auto a = analyse ({ 62, 65, 69, 72 }, { maj (60), maj (65) });
    CHECK (is (a, 0, Mode::ionian) && a.contextChords == 2);
    CHECK (numeral (a.key, a.chord.root, a.quality) == "ii" && figure (a) == "ii7");
    CHECK (spelledName (spellIn (a.key, a.chord.root, a.quality), lynx::notenames::Style::english) == "D");
    CHECK (a.runnerUp.has_value() && a.score > a.runnerUpScore);
    // the same with the issue's own scale set (C Major in the Piano roll): C Ionian, by a wider margin
    const auto hinted = analyse ({ 62, 65, 69, 72 }, { maj (60), maj (65) }, KeyHint (0, { 0, 2, 4, 5, 7, 9, 11 }));
    CHECK (is (hinted, 0, Mode::ionian) && hinted.hinted && hinted.score - hinted.runnerUpScore > a.score - a.runnerUpScore);
    // the related keys and the borrowed chords follow the inferred key: C's parallel minor first, borrowings as C's
    const auto keys = relatedKeys (a);
    CHECK (! keys.empty() && keys[0].scale.tonic == 0 && keys[0].scale.mode == Mode::aeolian);
    const auto chords = borrowedChords (a, keys[0]);
    CHECK (! chords.empty() && chords[0].numeral == "iv" && chords[0].chord.root == 5);
    // the movement stays from the selected chord's root (D → F: up a minor 3rd)
    CHECK (! chords.empty() && chords[0].move.up == 3);
    // the screenshot's own voicings: Cmaj9 (C5 E5 G5 B5 D6), Fmaj9 (F5 A5 C6 E6 G6), Dm9 selected (D5 F5 A5 C6 E6)
    const auto shot = analyse ({ 62, 65, 69, 72, 76 }, { { 60, 64, 67, 71, 74 }, { 65, 69, 72, 76, 79 } });
    CHECK (is (shot, 0, Mode::ionian) && numeral (shot.key, shot.chord.root, shot.quality) == "ii");
    // the header's "the selected chord's root" keeps the helper's first rule: D as the tonic, Dm7 = i7
    const auto fromChord = analyse ({ 62, 65, 69, 72 }, { maj (60), maj (65) }, std::nullopt, 2);
    CHECK (fromChord.key.tonic == 2 && fromChord.forcedTonic && figure (fromChord) == "i7");
}

TEST (chordkey190ty_minor_key_with_its_dominant)
{
    using namespace chordkey190ty;
    // Am Dm E7: A minor (Aeolian with the harmonic minor's raised 7th), E7 = V7
    auto a = analyse (dom7 (64), { mnr (57), mnr (62) });
    CHECK (is (a, 9, Mode::aeolian) && figure (a) == "V7");
    // the Andalusian cadence Am G F E: A minor, E = V
    a = analyse (maj (64), { mnr (57), maj (55), maj (53) });
    CHECK (is (a, 9, Mode::aeolian) && numeral (a.key, a.chord.root, a.quality) == "V");
    // A7 → Dm: the V → i cadence makes D minor
    CHECK (is (analyse (mnr (62), { dom7 (57) }), 2, Mode::aeolian));
}

TEST (chordkey190ty_mixolydian_choice_documented)
{
    using namespace chordkey190ty;
    // C B♭ F (F selected): C Mixolydian — I ♭VII IV, the same numerals as C major with a borrowed ♭VII. LYNX picks the
    // mode whose notes hold every chord (B♭ is Mixolydian's own 7th); a C major scale set turns it into C Ionian.
    auto a = analyse (maj (65), { maj (60), maj (58) });
    CHECK (is (a, 0, Mode::mixolydian) && numeral (a.key, a.chord.root, a.quality) == "IV");
    CHECK (numeral (a.key, 10, Quality::major) == "\xe2\x99\xad" "VII");
    const auto hinted = analyse (maj (65), { maj (60), maj (58) }, KeyHint (Scale { 0, Mode::ionian }));
    CHECK (is (hinted, 0, Mode::ionian) && numeral (hinted.key, hinted.chord.root, hinted.quality) == "IV");
    CHECK (numeral (hinted.key, 10, Quality::major) == "\xe2\x99\xad" "VII");
    // B♭ F C (C selected) ends on F major's V: F Ionian (no first-chord C to say otherwise)
    a = analyse (maj (60), { maj (58), maj (65) });
    CHECK (is (a, 5, Mode::ionian) && numeral (a.key, a.chord.root, a.quality) == "V");
}

TEST (chordkey190ty_common_progressions)
{
    using namespace chordkey190ty;
    // Am F G C (the discussion's mockup): C Ionian, C = I (the G → C cadence)
    CHECK (is (analyse (maj (60), { mnr (57), maj (53), maj (55) }), 0, Mode::ionian));
    // ii V I: Dm7 G7 Cmaj7 — C Ionian, Cmaj7 = Imaj7; Dm7 G7 alone — G7 is C's V7 (a dominant 7th never reads as the tonic)
    auto a = analyse (maj7 (60), { min7 (62), dom7 (55) });
    CHECK (is (a, 0, Mode::ionian) && figure (a) == "Imaj7");
    a = analyse (dom7 (55), { min7 (62) });
    CHECK (is (a, 0, Mode::ionian) && figure (a) == "V7");
    // C F G Dm: C Ionian, Dm = ii
    CHECK (is (analyse (mnr (62), { maj (60), maj (65), maj (67) }), 0, Mode::ionian));
    // Cm A♭ B♭: C Aeolian
    CHECK (is (analyse (maj (58), { mnr (60), maj (56) }), 0, Mode::aeolian));
    // a lone chord: its own major or natural minor (equal evidence: Ionian / Aeolian over the modes)
    CHECK (is (analyse (maj (60)), 0, Mode::ionian) && is (analyse (mnr (62)), 2, Mode::aeolian));
    // the diminished sevenths' figures: Bø7 in C = viiø7, G♯°7 in A harmonic minor = vii°7
    lynx::prtools::Chord halfDim, fullDim;
    halfDim.root = 11, halfDim.intervals = { 0, 3, 6, 10 };
    fullDim.root = 8, fullDim.intervals = { 0, 3, 6, 9 };
    CHECK (numeralFigure ({ 0, Mode::ionian }, halfDim, Quality::diminished) == "vii\xc3\xb8" "7");
    CHECK (numeralFigure ({ 9, Mode::harmonicMinor }, fullDim, Quality::diminished) == "vii\xc2\xb0" "7");
}

TEST (chordkey190ty_scale_hint_decides_ambiguity)
{
    using namespace chordkey190ty;
    const KeyHint cMajor (0, { 0, 2, 4, 5, 7, 9, 11 }), aMinor (9, { 0, 2, 3, 5, 7, 8, 10 });
    // F G: C major's IV V without a hint; with A minor set, A minor's VI VII; with C major set, C's IV V
    CHECK (is (analyse (maj (67), { maj (65) }), 0, Mode::ionian));
    CHECK (is (analyse (maj (67), { maj (65) }, aMinor), 9, Mode::aeolian));
    CHECK (is (analyse (maj (67), { maj (65) }, cMajor), 0, Mode::ionian));
    // Am F C G (G selected): the hint picks between the relative keys
    const std::vector<std::vector<int>> loop { mnr (57), maj (53), maj (60) };
    CHECK (is (analyse (maj (55), loop, cMajor), 0, Mode::ionian));
    CHECK (is (analyse (maj (55), loop, aMinor), 9, Mode::aeolian));
    // clear evidence wins over a hint: D G A Bm with C major set stays D major
    CHECK (is (analyse (mnr (59), { maj (62), maj (67), maj (69) }, cMajor), 2, Mode::ionian));
    // and Am Dm E7 with C major set is still A minor (the relative key's notes are a hint too)
    CHECK (is (analyse (dom7 (64), { mnr (57), mnr (62) }, cMajor), 9, Mode::aeolian));
    // a pentatonic hint is a hint too: C major pentatonic makes F G read in C
    CHECK (is (analyse (maj (67), { maj (65) }, KeyHint (0, { 0, 2, 4, 7, 9 })), 0, Mode::ionian));
    // an empty hint is no hint
    CHECK (! analyse (maj (67), { maj (65) }, KeyHint()).hinted);
    // a fixed mode still searches the tonic: the Dorian that holds F and G best is D Dorian
    const auto dorian = analyse (maj (67), { maj (65) }, std::nullopt, std::nullopt, Mode::dorian);
    CHECK (dorian.key.mode == Mode::dorian && dorian.key.tonic == 2 && dorian.forcedMode);
    // a fixed harmonic minor is read as Aeolian and shown as the harmonic minor
    const auto hm = analyse (dom7 (64), { mnr (57), mnr (62) }, std::nullopt, std::nullopt, Mode::harmonicMinor);
    CHECK (hm.key.tonic == 9 && hm.key.mode == Mode::harmonicMinor);
}
