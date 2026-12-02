#pragma once

// Issue #370 (round 190ua): dragging a mixer effect onto another insert copies it (core/SlotCopy.h has FL 2026's rules).
//
// Two sources start the drag:
//   - FL's: the slot ▸ menu's "Save preset as..." item (slotdrag::menuItem). FL closes the menu as the drag starts and a
//     ghost of the item follows the mouse; the hint bar says "Dragging <name>".
//   - the LYNX extra "mixer.slotDragCopy": a slot's name dragged out of the Effects panel (EffectsPanel::mouseDrag).
// The drag follows the mouse itself (a timer while it runs, nothing when idle): the menu it may start from is gone at
// once, so JUCE's drag and drop (which needs its source component until the drop) can't carry it.
//
// Drop targets implement slotdrag::Target (the Mixer's strips in every layout, the Effects panel's slots, the Playlist's
// mixer rows); slotdrag::apply does the copy for all of them: one named undo step, FL's error box on a full insert.

#include <functional>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/SlotCopy.h"

namespace lynx
{
class AudioEngine;
}

namespace lynx::slotdrag
{
struct Payload
{
    AudioEngine* engine = nullptr;
    int track = -1, slot = -1;     // the dragged effect (insert, effect index)
    std::uint64_t instance = 0;    // its running identity (the drop finds it again if the chain changed meanwhile)
    slotcopy::Mode mode = slotcopy::Mode::flPreset;
    juce::String name;             // what the hint bar says is dragged
    // FL's insert menu › File › "Save mixer track state as..." dragged (round 190ua, the issue's follow-up): the whole
    // track `track` (its effects with their running states, level, pan, stereo, EQ, name and colour; not its routing)
    // goes onto the track it is dropped on, replacing what that track had (FL: "load mixer state")
    bool wholeTrack = false;
};

// The payload of effect `slot` of insert `track` (nullopt: no such effect).
std::optional<Payload> payloadFor (AudioEngine& engine, int track, int slot, slotcopy::Mode mode);
// The payload of the whole mixer track `track` (nullopt: no such track).
std::optional<Payload> trackPayloadFor (AudioEngine& engine, int track);

// A component that takes a dragged effect.
struct Target
{
    virtual ~Target() = default;
    // The insert a drop at `local` lands on and the row (−1: the insert's first free slot); insert −1: nothing here.
    virtual std::pair<int, int> slotDropAt (juce::Point<int> local) const = 0;
    // Runs the drop (slotdrag::apply, then the target's own follow-up: select the insert, open the copy's window).
    virtual void slotDropped (const Payload& payload, juce::Point<int> local) = 0;
};

// The copy itself: effect `payload` onto insert `toTrack`, row `row` (−1: the first free one), with the effect's running
// state (AudioEngine::liveEffectSlot). One undo step: "insert effect plugin" (FL), or "replace effect plugin" when it
// replaced a filled slot. A full insert: FL's box "There are no available effect slots on the mixer track." and nothing
// changes. Returns what happened.
// A whole track's payload: the state onto `toTrack` (row ignored), one undo step "load mixer state"; index 0 = done.
slotcopy::Result apply (const Payload& payload, int toTrack, int row);

// The drag. begin() takes over the mouse until its button is released (Escape cancels): `ghost` (FL: the dragged menu item)
// follows the mouse, kept at `grabOffset` from it.
void begin (const Payload& payload, const juce::Image& ghost, juce::Point<int> grabOffset);
bool active() noexcept;
void cancel();
// The Target under screen point `screen` (with the point in its coordinates), or nullptr.
Target* targetAt (juce::Point<int> screen, juce::Point<int>& local);
// The same inside `root` (a point in root's coordinates): the checks find the targets of a window that isn't on screen.
Target* targetIn (juce::Component& root, juce::Point<int> point, juce::Point<int>& local);
// The checks start a drag without a ghost window on the screen.
bool& noGhost() noexcept;
// The text of the last message box apply() showed (the checks read it beside the open box).
juce::String& lastMessage();
// The ghost picture of the last drag begun (the checks' shots).
juce::Image& lastGhost();
// Drops `payload` at `screen` (the drag's release; also the checks' way in): true when a target took it.
bool dropAt (const Payload& payload, juce::Point<int> screen);

// FL's draggable "Save preset as..." menu item: `onClick` runs on a click (as a plain item; nothing when `clickable` is
// false, drawn greyed then), a drag of the item starts the copy drag of `payload` (when it is set).
juce::PopupMenu::Item menuItem (const juce::String& text, bool clickable, std::function<void()> onClick, std::optional<Payload> payload);

// --selftest / --round190uatest: the custom component of a menu item made by menuItem (nullptr: none), to drive its drag
juce::PopupMenu::CustomComponent* menuItemComponent (const juce::PopupMenu::Item& item);
} // namespace lynx::slotdrag

namespace lynx::slotdragcopy
{
// The LYNX extra "mixer.slotDragCopy" (Settings › LYNX extras, ui-options.txt "slotDragCopy", on by default): a slot's name
// dragged out of the Effects panel onto a strip copies the effect with the slot's exact state.
inline bool& enabled() noexcept
{
    static bool on = true;
    return on;
}
} // namespace lynx::slotdragcopy
