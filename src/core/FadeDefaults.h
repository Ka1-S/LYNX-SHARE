#pragma once

// Round 190tr (#349 part 2, LYNX extra; 0.1.33): "Clip fades and crossfades", REAPER's Preferences › Project › Media item
// defaults ("Defaults for media item fades/crossfades", yannik's pictures in #349) for LYNX's audio clips:
//  - the default fade: its length and shape (FL's S curve or straight), used by the switches below;
//  - the default crossfade: its length and shape (S curve, or equal power), used by a split's crossfade;
//  - Imported and dropped audio clips: fade in and out;
//  - Recorded audio clips: fade in and out;
//  - Split audio clips: fade both sides of the cut, and/or a crossfade (No crossfade / left / right / centered).
// FL Studio has no such page: its audio clips have per-clip fades and the project's "Automatic crossfades" for overlaps,
// and a fresh cut there is seamless (round 190sr). So every switch is off by default and nothing changes: the values are
// today's (no fade on a new, recorded or cut clip). The settings are the user's (ui-options.txt "clipFades"), never the
// project's: what they do is ordinary clip fades in the project, so a project plays the same on another computer, and the
// .flp export writes them as FL clip fades (marked manual, as FL marks a fade the user set).
//
// Where they apply: the Playlist's drop and add paths (PlaylistComponent's addAudioClip, playlistops::dropOnHeader,
// simpletracks::addAudio), the take placement (core/TakeRecording.cpp placeTakeClips), and splitClip (core/Song.cpp) while a
// SplitScope is open — the Playlist's cut gestures open one (Knife, Split here, Ctrl+E, split at the song position, Chop, a
// time selection's Split). Export crops, Track versions and Quick render never open one. No JUCE: tests/Menus190trTests.inc.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>

#include "core/Song.h"

#ifndef TR_NOOP
 #define TR_NOOP(text) text
#endif

namespace lynx::fadedefaults
{
enum class Shape : std::uint8_t
{
    sCurve,     // FL's default fade curve (an audio clip's fade with no tension; the automatic crossfade's curve)
    straight,   // FL's shape 1 (Clip::linearFades)
    equalPower, // constant power (sin / cos: Clip::fadeCurve, the comp crossfade's curve) — crossfades only
};

enum class SplitCrossfade : std::uint8_t
{
    none,     // FL: the pieces touch (a fresh cut plays seamlessly)
    left,     // the right piece starts `crossfade` earlier
    right,    // the left piece goes on `crossfade` longer
    centred,  // half each
};

constexpr int minMs = 1, maxFadeMs = 2000, maxCrossfadeMs = 1000;

struct Defaults
{
    int fadeMs = 5;          // REAPER's default (0:00.005)
    Shape fadeShape = Shape::sCurve;
    int crossfadeMs = 10;
    Shape crossfadeShape = Shape::sCurve;
    bool imported = false;   // imported and dropped audio clips get a fade in and out
    bool recorded = false;   // recorded audio clips too
    bool split = false;      // both sides of a cut get a fade
    SplitCrossfade splitCrossfade = SplitCrossfade::none;

    bool operator== (const Defaults&) const = default;
    bool isDefault() const noexcept { return *this == Defaults {}; }
    bool anyOn() const noexcept { return imported || recorded || split || splitCrossfade != SplitCrossfade::none; }

    // "fade=5;fadeShape=0;xfade=10;xfadeShape=0;imported=0;recorded=0;split=0;splitXfade=0" (empty for the default)
    std::string toString() const
    {
        if (isDefault())
            return {};
        return "fade=" + std::to_string (fadeMs) + ";fadeShape=" + std::to_string ((int) fadeShape) + ";xfade=" + std::to_string (crossfadeMs)
               + ";xfadeShape=" + std::to_string ((int) crossfadeShape) + ";imported=" + (imported ? "1" : "0") + ";recorded=" + (recorded ? "1" : "0")
               + ";split=" + (split ? "1" : "0") + ";splitXfade=" + std::to_string ((int) splitCrossfade);
    }
    static Defaults fromString (const std::string& text)
    {
        Defaults d;
        std::istringstream in (text);
        std::string part;
        while (std::getline (in, part, ';'))
        {
            const auto eq = part.find ('=');
            if (eq == std::string::npos)
                continue;
            const auto key = part.substr (0, eq);
            const auto value = std::atoi (part.c_str() + eq + 1);
            if (key == "fade")
                d.fadeMs = std::clamp (value, minMs, maxFadeMs);
            else if (key == "fadeShape")
                d.fadeShape = value == 1 ? Shape::straight : Shape::sCurve;
            else if (key == "xfade")
                d.crossfadeMs = std::clamp (value, minMs, maxCrossfadeMs);
            else if (key == "xfadeShape")
                d.crossfadeShape = value == 2 ? Shape::equalPower : Shape::sCurve;
            else if (key == "imported")
                d.imported = value != 0;
            else if (key == "recorded")
                d.recorded = value != 0;
            else if (key == "split")
                d.split = value != 0;
            else if (key == "splitXfade")
                d.splitCrossfade = (SplitCrossfade) std::clamp (value, 0, 3);
        }
        return d;
    }
};

// the user's settings (Settings › Project › Clip fades and crossfades; ui-options.txt "clipFades")
inline Defaults& current()
{
    static Defaults d;
    return d;
}

inline const char* shapeName (Shape s)
{
    switch (s)
    {
        case Shape::straight: return TR_NOOP ("Straight");
        case Shape::equalPower: return TR_NOOP ("Equal power");
        case Shape::sCurve: break;
    }
    return TR_NOOP ("S curve (FL)");
}
inline const char* splitCrossfadeName (SplitCrossfade s)
{
    switch (s)
    {
        case SplitCrossfade::left: return TR_NOOP ("Crossfade left of the cut");
        case SplitCrossfade::right: return TR_NOOP ("Crossfade right of the cut");
        case SplitCrossfade::centred: return TR_NOOP ("Crossfade centered on the cut");
        case SplitCrossfade::none: break;
    }
    return TR_NOOP ("No crossfade (FL)");
}

inline std::int64_t msToTicks (int ms, double bpm) noexcept
{
    const auto ticks = (double) ms / 1000.0 * std::max (1.0, bpm) / 60.0 * ppq;
    return std::max<std::int64_t> (1, (std::int64_t) std::llround (ticks));
}

// a side's curve: 0 the fade-in, 1 the fade-out
inline void setShape (Clip& c, int side, Shape shape) noexcept
{
    const auto bit = (std::uint8_t) (side == 0 ? 1u : 2u);
    c.linearFades = (std::uint8_t) (shape == Shape::straight ? (c.linearFades | bit) : (c.linearFades & ~bit));
    c.fadeCurve = (std::uint8_t) (shape == Shape::equalPower ? (c.fadeCurve | bit) : (c.fadeCurve & ~bit));
    if (side == 0)
        c.fadeInTension = 0.0f;
    else
        c.fadeOutTension = 0.0f;
}

// A fade in and out of `ticks` on an audio clip that has none (at most half the clip each). Marked manual (FL's fade
// flags bits 0 / 1), as FL marks a fade set on purpose, so the .flp export keeps it.
inline void fadeEdges (Clip& c, std::int64_t ticks, Shape shape) noexcept
{
    if (c.kind != ClipKind::audio || ticks <= 0 || c.length < 4)
        return;
    const auto f = std::min (ticks, c.length / 2);
    if (c.fadeIn <= 0)
    {
        c.fadeIn = f;
        c.flFadeFlags |= 1u;
        setShape (c, 0, shape);
    }
    if (c.fadeOut <= 0)
    {
        c.fadeOut = f;
        c.flFadeFlags |= 2u;
        setShape (c, 1, shape);
    }
}

inline void onImported (Clip& c, double bpm, const Defaults& d = current()) noexcept
{
    if (d.imported)
        fadeEdges (c, msToTicks (d.fadeMs, bpm), d.fadeShape);
}
inline void onRecorded (Clip& c, double bpm, const Defaults& d = current()) noexcept
{
    if (d.recorded)
        fadeEdges (c, msToTicks (d.fadeMs, bpm), d.fadeShape);
}

// --- a cut -----------------------------------------------------------------------------------------------------------
struct SplitFades
{
    std::int64_t fade = 0;      // ticks each side of the cut gets (0: none)
    Shape fadeShape = Shape::sCurve;
    std::int64_t crossfade = 0; // ticks the pieces overlap by (0: none)
    Shape crossfadeShape = Shape::sCurve;
    SplitCrossfade where = SplitCrossfade::none;
};

inline const SplitFades*& activeSplit() noexcept
{
    thread_local const SplitFades* active = nullptr;
    return active;
}

// Open while a Playlist cut gesture runs (the settings at the song's tempo): splitClip gives the pieces the fades. Opens
// nothing when every split switch is off.
class SplitScope
{
public:
    explicit SplitScope (double bpm, const Defaults& d = current())
    {
        if (! d.split && d.splitCrossfade == SplitCrossfade::none)
            return;
        fades.fade = d.split ? msToTicks (d.fadeMs, bpm) : 0;
        fades.fadeShape = d.fadeShape;
        fades.crossfade = d.splitCrossfade != SplitCrossfade::none ? msToTicks (d.crossfadeMs, bpm) : 0;
        fades.crossfadeShape = d.crossfadeShape;
        fades.where = d.splitCrossfade;
        previous = activeSplit();
        activeSplit() = &fades;
        open = true;
    }
    ~SplitScope()
    {
        if (open)
            activeSplit() = previous;
    }
    SplitScope (const SplitScope&) = delete;
    SplitScope& operator= (const SplitScope&) = delete;

private:
    SplitFades fades;
    const SplitFades* previous = nullptr;
    bool open = false;
};

// splitClip's last step (left = the piece before the cut, right = the one after; they touch at the cut): the fades, then
// the crossfade. A crossfade needs audio on the other side: the left piece can only go on as far as the right piece
// lasts and the right one start as early as the left one starts; a reversed clip gets the fades only.
inline void applySplit (Clip& left, Clip& right, const SplitFades& f) noexcept
{
    if (left.kind != ClipKind::audio)
        return;
    if (f.fade > 0)
    {
        left.fadeOut = std::max<std::int64_t> (0, std::min (f.fade, left.length - left.fadeIn));
        right.fadeIn = std::max<std::int64_t> (0, std::min (f.fade, right.length - right.fadeOut));
        if (left.fadeOut > 0)
        {
            left.flFadeFlags |= 2u;
            setShape (left, 1, f.fadeShape);
        }
        if (right.fadeIn > 0)
        {
            right.flFadeFlags |= 1u;
            setShape (right, 0, f.fadeShape);
        }
    }
    if (f.crossfade <= 0 || f.where == SplitCrossfade::none || left.reversed)
        return;
    const auto room = std::min (left.length - left.fadeIn, right.length - right.fadeOut) - 1;
    const auto x = std::min (f.crossfade, room);
    if (x <= 0)
        return;
    const auto before = f.where == SplitCrossfade::left ? x : f.where == SplitCrossfade::right ? std::int64_t (0) : x / 2; // the right piece starts earlier
    const auto after = x - before;                                                                                      // the left piece goes on
    right.start -= before;
    right.offset -= before;
    right.length += before;
    left.length += after;
    left.fadeOut = x;
    right.fadeIn = x;
    left.flFadeFlags |= 2u;
    right.flFadeFlags |= 1u;
    setShape (left, 1, f.crossfadeShape);
    setShape (right, 0, f.crossfadeShape);
}
} // namespace lynx::fadedefaults
