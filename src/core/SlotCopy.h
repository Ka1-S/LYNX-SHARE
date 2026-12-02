#pragma once

// Issue #370 (round 190ua, esiowry): copying a mixer effect onto another insert by dragging it.
//
// FL Studio 2026 (checked live 12-02, /mnt/e/lynx-work/slotdrag370_190ua/raw, docs/analise/REA_rodada190ua.md): the slot's
// ▸ menu item "Save preset as..." is a drag source (its hint bar: "Dragging <name>.fst"); dropped on
//   - a Mixer strip (any part of it, in every layout, the Master and the source's own insert too): the effect is copied
//     into the insert's first free slot (the lowest empty one), History "Insert effect plugin";
//   - a slot of the Effects panel: an empty slot takes the copy, a filled one is replaced, History "Replace effect plugin";
//   - a full insert: FL's box "Error | There are no available effect slots on the mixer track." [OK] (FL still adds an
//     empty History row; LYNX adds none).
// It is always a copy (Ctrl, Shift and Alt change nothing), the target insert is selected and the copy's window opens.
// What travels is FL's preset: the plugin's state (a hosted VST's chunk too: Supermassive's Feedback 64.8 % came along)
// and the slot's name; the slot's mix knob and its on/off LED start at their defaults (100 %, on) as for any new plugin.
//
// LYNX extra "mixer.slotDragCopy" (on by default, Settings › LYNX extras): dragging a slot's name out of the Effects panel
// onto a strip copies it with the slot's exact state (its mix, its LED and the rest as well). FL does nothing there.
//
// Pure functions over the Song (no JUCE): tests/SlotCopy190uaTests.inc. The live state of a hosted plugin is read by the
// caller (AudioEngine::liveEffectSlot) before the copy is made.

#include <algorithm>
#include <utility>

#include "core/MixerOps.h"
#include "core/Song.h"

namespace lynx::slotcopy
{
enum class Mode
{
    flPreset, // FL's "Save preset as..." drag: the plugin and its name; the slot's mix and LED back to their defaults
    exact     // the LYNX extra: the slot as it is (mix, LED, lock, A/B too)
};

// The lowest empty row of insert `track` among the rows it shows (mixerops::effectRowCount), or -1 when every row holds an
// effect or the insert already has maxEffectSlots effects.
inline int firstFreeRow (const Song& song, int track)
{
    if (track < 0 || track >= (int) song.mixer.size())
        return -1;
    const auto& mt = song.mixer[(std::size_t) track];
    if ((int) mt.effects.size() >= maxEffectSlots)
        return -1;
    const auto rows = mixerops::effectRowCount (mt);
    for (int r = 0; r < rows; ++r)
        if (mixerops::effectAtRow (mt.effects, r) < 0)
            return r;
    return -1;
}

// The copy of `source` as it lands on insert `toTrack` in `mode`: a new device (a new running instance, no automation
// of its own), the side input dropped when it would be its own insert.
inline EffectSlot copyOf (EffectSlot source, int toTrack, Mode mode)
{
    source.instance.renew();
    if (source.sidechain == toTrack)
        source.sidechain = -1;
    if (source.sidechain2 == toTrack)
        source.sidechain2 = -1;
    if (mode == Mode::flPreset)
    {
        // a new plugin's slot (FL: the copy's knob at 100 %, its LED on, the source's spare state not in the preset)
        source.mix = 1.0f;
        source.enabled = true;
        source.lockState = false;
        source.abOther.clear();
        source.abShowingB = false;
    }
    return source;
}

struct Result
{
    int index = -1;        // the copy's effect index on the target insert; -1: nothing changed
    bool replaced = false; // it replaced the effect in that row (FL: "replace effect plugin")
    bool full = false;     // the target had no free slot (FL's error box)
};

// Puts a copy of `source` (the dragged effect with its live state) on insert `toTrack`: in `row` (an empty row: there; a
// filled one: replaced), or with `row` < 0 in the insert's first free row. Dropping an effect on its own slot changes
// nothing (`fromTrack` / `fromIndex`: where it came from; -1 when unknown).
inline Result put (Song& song, const EffectSlot& source, int fromTrack, int fromIndex, int toTrack, int row, Mode mode)
{
    Result result;
    if (toTrack < 0 || toTrack >= (int) song.mixer.size())
        return result;
    auto& effects = song.mixer[(std::size_t) toTrack].effects;
    const auto there = row >= 0 ? mixerops::effectAtRow (effects, row) : -1;
    if (there >= 0)
    {
        if (toTrack == fromTrack && there == fromIndex)
            return result;
        auto copy = copyOf (source, toTrack, mode);
        copy.row = effects[(std::size_t) there].row;
        effects[(std::size_t) there] = std::move (copy);
        result.index = there;
        result.replaced = true;
        return result;
    }
    if (row < 0 || row >= maxEffectSlots)
        row = firstFreeRow (song, toTrack);
    if (row < 0 || (int) effects.size() >= maxEffectSlots)
    {
        result.full = true;
        return result;
    }
    result.index = mixerops::insertEffectAtRow (song, toTrack, copyOf (source, toTrack, mode), row);
    result.full = result.index < 0;
    return result;
}
} // namespace lynx::slotcopy
