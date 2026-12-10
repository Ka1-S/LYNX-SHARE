#pragma once

// Issue #315 (round 190y1, a LYNX extra on top of FL): "Create pre-FX volume automation" in one step.
//
// What FL users do by hand (the owner's answer on #315): put Fruity Balance in the mixer track's FIRST effect slot, then
// right-click its Volume knob › "Create automation clip". Slot 1 runs before every other effect of the insert, so that
// clip is the track's pre-FX volume, while the fader's own clip stays post-FX. This file does the same steps on the Song:
//  - the Balance: the insert's first effect when it is already a plain Fruity Balance (not part of a Master look or a
//    Simple goal knob); else a new Fruity Balance (FL's defaults) goes into slot 1. An empty slot 1 just takes it; a taken
//    slot 1 makes room: the effects from slot 1 down to the first empty slot move one slot down, so their order is kept
//    and the effects after that gap stay where they are (what an FL user does by dragging them down one by one). The
//    insert is full when no slot from 1 to the last one (maxEffectSlots) is free: nothing changes then.
//  - the clip: FL's "Create automation clip" on that Volume knob, placed as FL places it (core/PlaylistOps.h
//    autoclipplace: the time selection, else the playback position or the song start, on the first free track), its two
//    points at the knob's value.
// Everything happens in one Song edit, so the caller makes it ONE undo step. No JUCE: tests/PreFx190y1Tests.inc.

#include <cstdint>
#include <string>

#include "core/Effects.h"
#include "core/MixerOps.h"
#include "core/PlaylistOps.h"
#include "core/Song.h"

namespace lynx::prefx
{
constexpr int balanceVolumeParam = 1; // Fruity Balance's Volume (core/Effects.cpp: Balance 0, Volume 1)

// The Fruity Balance this feature may use as it is: insert `track`'s first effect (lowest slot), when it is a plain one.
inline int firstBalance (const Song& song, int track) noexcept
{
    if (track < 0 || track >= (int) song.mixer.size())
        return -1;
    const auto& fx = song.mixer[(std::size_t) track].effects;
    if (fx.empty())
        return -1;
    const auto& first = fx[0]; // (the chain's order is the slots' order: effect 0 sits in the lowest slot)
    return first.kind == EffectKind::fruityBalance && first.look == 0 && first.goal == 0 ? 0 : -1;
}

// Makes slot `row` of insert `track` empty: the effects from `row` down to the first empty slot move one slot down
// (automations follow them). False, and nothing moved, when every slot from `row` to the last one is taken.
inline bool makeRoomAtRow (Song& song, int track, int row)
{
    if (track < 0 || track >= (int) song.mixer.size() || row < 0 || row >= maxEffectSlots)
        return false;
    auto empty = row;
    while (empty < maxEffectSlots && mixerops::effectAtRow (song.mixer[(std::size_t) track].effects, empty) >= 0)
        ++empty;
    if (empty >= maxEffectSlots)
        return false;
    for (auto r = empty - 1; r >= row; --r) // (from the bottom up: each one lands in the slot just emptied)
        mixerops::moveEffectToRow (song, track, mixerops::effectAtRow (song.mixer[(std::size_t) track].effects, r), r + 1);
    return true;
}

struct Balance
{
    int slot = -1;        // the Balance's effect index on the insert (-1: the insert is full or does not exist)
    bool added = false;   // a new Fruity Balance was put into slot 1
    bool shifted = false; // ... and the effects that were in slot 1 and below moved one slot down
};

// The pre-FX Fruity Balance of insert `track` (see the top of the file).
inline Balance ensureBalance (Song& song, int track)
{
    if (track < 0 || track >= (int) song.mixer.size())
        return {};
    if (const auto first = firstBalance (song, track); first >= 0)
        return { first, false, false };
    const auto taken = mixerops::effectAtRow (song.mixer[(std::size_t) track].effects, 0) >= 0;
    if (taken && ! makeRoomAtRow (song, track, 0))
        return {};
    const auto at = mixerops::insertEffectAtRow (song, track, makeEffectSlot (EffectKind::fruityBalance), 0);
    return { at, at >= 0, taken && at >= 0 };
}

// FL's "Create automation clip" on `target` (ui/AutomationUi.cpp addAutomationClip uses it too): a new automation named
// `name` with two points at `value`, and its clip, placed by autoclipplace. Returns the automation's index.
inline int appendAutomationClip (Song& s, const AutomationTarget& target, const std::string& name, float value, bool atPlayback,
                                 std::int64_t playTick)
{
    const auto place = autoclipplace::forNewClip (s, atPlayback, playTick);

    Automation a;
    a.name = name;
    a.target = target;
    a.points = { { 0, value, 0.0f }, { place.length, value, 0.0f } };
    a.colour = autoclipplace::colourFor (target); // FL: by parameter (round 190jd)
    s.automations.push_back (std::move (a));

    Clip clip;
    clip.kind = ClipKind::automation;
    clip.automation = (int) s.automations.size() - 1;
    clip.track = place.track;
    clip.start = place.start;
    clip.length = place.length;
    s.playlist.push_back (clip);
    return (int) s.automations.size() - 1;
}

struct Created
{
    Balance balance;
    int automation = -1; // the new automation's index; -1 = nothing was made (the insert is full)
    AutomationTarget target;
};

// The whole one-step action on the Song: the Balance, then the clip on its Volume (`name`: the clip's name, e.g.
// "Insert 3 - Pre-FX volume").
inline Created create (Song& s, int track, const std::string& name, bool atPlayback, std::int64_t playTick)
{
    Created made;
    made.balance = ensureBalance (s, track);
    if (made.balance.slot < 0)
        return made;
    made.target = { AutomationTargetKind::effectParam, track, made.balance.slot, balanceVolumeParam };
    const auto value = s.targetValue (made.target);
    made.automation = appendAutomationClip (s, made.target, name, value >= 0.0f ? value : 0.8f, atPlayback, playTick);
    return made;
}
} // namespace lynx::prefx
