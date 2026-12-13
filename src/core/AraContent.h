#pragma once

// Round 190yd (ledger B12): what LYNX and an ARA plugin (Melodyne...) tell each other besides the audio and the regions
// (core/AraRegions.h). Header only, no JUCE, no ARA SDK: engine/AraHost.cpp turns these into ARA content readers and back;
// tests check them on any platform (tests/Ara190ydTests.inc).
//
//  - key / chords to the plugin: the musical context's key signatures (the project key, then the key markers of the
//    Playlist and of the pattern clips as the song plays them) and sheet chords (the Chord lane). As Studio One / Cubase
//    hand their scale and chord track to Melodyne, so its scale snapping and chord view follow the song;
//  - read back: the notes, key and tempo the plugin found (or edited) in a clip's audio, as LYNX notes / key / BPM;
//  - shared undo: when the user edits in the plugin's window, LYNX takes the plugin's document archive into the song as
//    one undo step; an undo / redo gives the plugin that archive back (ARA 2 restoreObjectsFromArchive into the existing
//    document). EditWatch decides when an archive is taken;
//  - "Stop editing" asks first when the channel holds edits.
//
// ARA conventions used here (ARAInterface.h, ARA 2.0 Final): key / chord roots as an index on the circle of fifths from C
// (F = -1, G = 1, Bb = -2, F# = 6...); a key's intervals[i] != 0 = the interval i semitones above the root is in the key;
// chord intervals the same (0xFF = used, function not given; all zero = "no chord", a gap of the Chord lane); positions
// in quarter notes of the musical context's tempo map (LYNX: tick / ppq).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/AraRegions.h"
#include "core/ChordLane.h"
#include "core/KeyRegions.h"
#include "core/ProjectKey.h"
#include "core/Song.h"

namespace lynx::ara
{
// --- the circle of fifths ------------------------------------------------------------------------------------------------
inline int pitchClassOfFifths (int fifths) noexcept { return ((fifths * 7) % 12 + 12) % 12; }

// A pitch class as a circle-of-fifths index: the spelling of a major key's tonic (C G D A E B F#, Db Ab Eb Bb F), of a
// minor key's tonic (A E B F# C# G# D#, Bb F C G D), or a chord root (as a major key's tonic)
inline int fifthsOf (int pitchClass, bool minor = false) noexcept
{
    const auto f = (7 * (((pitchClass % 12) + 12) % 12)) % 12; // 0..11 in sharps
    return minor ? (f <= 9 ? f : f - 12) : (f <= 6 ? f : f - 12);
}

// --- key / chords to the plugin --------------------------------------------------------------------------------------------
struct KeySig
{
    int root = 0; // circle of fifths
    std::array<std::uint8_t, 12> intervals {};
    std::string name;
    double quarters = 0.0;
    bool operator== (const KeySig&) const = default;
};

struct SheetChord
{
    int root = 0, bass = 0; // circle of fifths
    std::array<std::uint8_t, 12> intervals {}; // all zero: no chord here (a gap of the lane)
    std::string name;
    double quarters = 0.0;
    bool operator== (const SheetChord&) const = default;
};

inline KeySig keySig (const projectkey::Key& k, double quarters)
{
    KeySig s;
    s.root = fifthsOf (k.root, projectkey::isMinor (k));
    for (const auto d : projectkey::intervals (k))
        s.intervals[(std::size_t) (((d % 12) + 12) % 12)] = 0xFF;
    s.name = projectkey::name (k);
    s.quarters = quarters;
    return s;
}

// The song's keys in time order: the project key at 0, then every key marker of the Playlist and of the pattern clips
// where the song plays it (a "Default" marker brings the project key back; a "Black notes" one names no key: the key
// before it goes on). Empty when the song names no key anywhere.
inline std::vector<KeySig> keySignatures (const Song& song)
{
    const auto project = projectkey::get (song);
    std::vector<Marker> marks;
    for (const auto& m : song.markers())
        if (keyregions::isKeyMarker (m) && m.tick >= 0)
            marks.push_back (m);
    for (const auto& m : keyregions::songKeyMarkers (song))
        marks.push_back (m);
    std::stable_sort (marks.begin(), marks.end(), [] (const Marker& a, const Marker& b) { return a.tick < b.tick; });
    std::vector<KeySig> out;
    if (project)
        out.push_back (keySig (*project, 0.0));
    for (const auto& m : marks)
    {
        auto k = keyregions::keyOf (m);
        if (! k && m.keyFlScale == keyregions::defaultScale)
            k = project;
        if (! k)
            continue;
        const auto at = (double) m.tick / (double) ppq;
        auto s = keySig (*k, at);
        if (! out.empty() && out.back().quarters >= at)
            out.back() = s; // (two at one place: the later one)
        else if (out.empty() || out.back().root != s.root || out.back().intervals != s.intervals)
            out.push_back (s);
    }
    if (! out.empty())
        out.front().quarters = 0.0; // (ARA: the first key also holds before it)
    return out;
}

inline SheetChord sheetChord (const SongChord& c)
{
    SheetChord s;
    s.root = fifthsOf (c.root);
    s.bass = c.bass >= 0 ? fifthsOf (c.bass) : s.root;
    for (const auto i : chordlane::intervals (c))
        s.intervals[(std::size_t) (((i % 12) + 12) % 12)] = 0xFF;
    s.name = chordlane::name (c, s.root < 0);
    s.quarters = (double) c.start / (double) ppq;
    return s;
}

// The Chord lane as ARA sheet chords: each chord where it starts, and a "no chord" where a gap begins (ARA: a chord
// holds until the next one). Empty without chords.
inline std::vector<SheetChord> sheetChords (const Song& song)
{
    std::vector<SheetChord> out;
    const auto& lane = song.chords();
    for (std::size_t i = 0; i < lane.size(); ++i)
    {
        const auto& c = lane[i];
        if (c.length <= 0)
            continue;
        if (! out.empty() && (double) c.start / (double) ppq > out.back().quarters && i > 0 && lane[i - 1].end() < c.start)
        {
            SheetChord gap;
            gap.quarters = (double) lane[i - 1].end() / (double) ppq;
            out.push_back (gap);
        }
        out.push_back (sheetChord (c));
    }
    if (! lane.empty() && ! out.empty())
    {
        SheetChord end; // (after the last chord: none)
        end.quarters = (double) lane.back().end() / (double) ppq;
        out.push_back (end);
    }
    return out;
}

// --- read back ----------------------------------------------------------------------------------------------------------
// A note as the plugin reports it (ARA content type "notes"): seconds (of the source, or of the timeline for a playback
// region), MIDI pitch (-1: none, e.g. a percussive note), level 0..1
struct ReadNote
{
    double start = 0.0, length = 0.0;
    int pitch = -1;
    float volume = 0.0f;
    bool operator== (const ReadNote&) const = default;
};

struct ReadBack
{
    std::vector<ReadNote> notes;  // timeline seconds, sorted by start
    bool notesAvailable = false;
    std::vector<TempoEntry> tempos; // the plugin's beat grid of the audio (source seconds, quarters)
    std::vector<KeySig> keys;       // the key(s) it found or the user set in it
    std::vector<SheetChord> chords;
    std::string from; // where the notes came from: "region", "modification" or "source"
};

// A note of the source (seconds of the sample) where region `r` plays it (timeline seconds), cut to the region; false
// when it lies outside
inline bool toTimeline (const Region& r, ReadNote& n) noexcept
{
    const auto scale = r.sourceDuration > 0.0 ? r.playDuration / r.sourceDuration : 1.0;
    const auto a = std::max (n.start, r.sourceStart), b = std::min (n.start + n.length, r.sourceStart + r.sourceDuration);
    if (b <= a)
        return false;
    n.start = r.playStart + (a - r.sourceStart) * scale;
    n.length = (b - a) * scale;
    return true;
}

// The tempo of a plugin's beat grid (BPM; 0 = none): the first stretch of its tempo entries
inline double bpmOf (const std::vector<TempoEntry>& tempos) noexcept
{
    for (std::size_t i = 1; i < tempos.size(); ++i)
    {
        const auto ds = tempos[i].seconds - tempos[i - 1].seconds, dq = tempos[i].quarters - tempos[i - 1].quarters;
        if (ds > 1.0e-6 && dq > 1.0e-9)
            return 60.0 * dq / ds;
    }
    return 0.0;
}

// A key signature as LYNX's project key: the first of FL's reference scales with exactly its intervals (nullopt: no
// scale of that shape, or no interval at all)
inline std::optional<projectkey::Key> projectKeyOf (const KeySig& s)
{
    std::vector<int> used;
    for (int i = 0; i < 12; ++i)
        if (s.intervals[(std::size_t) i] != 0)
            used.push_back (i);
    if (used.empty())
        return std::nullopt;
    const auto& scales = notetools::flReferenceScales();
    for (int i = 0; i < (int) scales.size(); ++i)
    {
        auto d = scales[(std::size_t) i].intervals;
        for (auto& v : d)
            v = ((v % 12) + 12) % 12;
        std::sort (d.begin(), d.end());
        d.erase (std::unique (d.begin(), d.end()), d.end());
        if (d == used)
            return projectkey::Key { pitchClassOfFifths (s.root), i };
    }
    return std::nullopt;
}

// --- shared undo: when to take the plugin's document into the song --------------------------------------------------------
// Polled 10 times a second per document (AraHost's heartbeat). `changes` = how many audio modification changes the plugin
// has reported so far; the host absorbs the ones its own edits cause (absorb, after each edit of its own and after a
// restore). A change while the plugin's editor is open and its analysis is done is the user's: once the plugin is quiet
// for `quietMs` and no mouse button is down, one undo step. Before that, the first archive after the analysis is the
// baseline (what an undo back to "no edit" restores), and changes the user cannot have made (editor closed, analysing)
// only refresh the archive the song holds (no undo step).
struct EditWatch
{
    std::uint64_t seen = 0;
    bool baselineTaken = false;
    bool userPending = false, refreshPending = false;
    double lastChangeMs = 0.0;
    static constexpr double quietMs = 450.0;

    enum class Act
    {
        none,
        baseline, // take the archive into the song, no undo step
        step      // take the archive into the song as one undo step
    };

    void absorb (std::uint64_t changes) noexcept
    {
        if (changes > seen)
            refreshPending = baselineTaken; // (the plugin's follow-up of the host's edit: the song's archive follows)
        seen = changes;
    }

    Act poll (std::uint64_t changes, bool analysing, bool editorOpen, bool mouseDown, double nowMs) noexcept
    {
        if (changes > seen)
        {
            if (editorOpen && ! analysing && baselineTaken)
                userPending = true;
            else
                refreshPending = baselineTaken;
            seen = changes;
            lastChangeMs = nowMs;
        }
        if (analysing)
            return Act::none;
        if (! baselineTaken)
        {
            baselineTaken = true;
            refreshPending = userPending = false;
            return Act::baseline;
        }
        if ((userPending || refreshPending) && (mouseDown || nowMs - lastChangeMs < quietMs))
            return Act::none;
        if (userPending)
        {
            userPending = refreshPending = false;
            return Act::step;
        }
        if (refreshPending)
        {
            refreshPending = false;
            return Act::baseline;
        }
        return Act::none;
    }
};

// --- "Stop editing in <plugin>" ------------------------------------------------------------------------------------------
// Whether the menu asks first: the channel's audio was edited in the plugin (in this session), or its edits came from a
// saved document and the plugin's notes of the edited audio differ from those of the source (or can't be compared).
inline bool notesDiffer (const std::vector<ReadNote>& edited, const std::vector<ReadNote>& source) noexcept
{
    if (edited.size() != source.size())
        return true;
    for (std::size_t i = 0; i < edited.size(); ++i)
        if (edited[i].pitch != source[i].pitch || std::abs (edited[i].start - source[i].start) > 0.001
            || std::abs (edited[i].length - source[i].length) > 0.001 || std::abs (edited[i].volume - source[i].volume) > 0.01f)
            return true;
    return false;
}
} // namespace lynx::ara
