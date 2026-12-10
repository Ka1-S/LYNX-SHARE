#pragma once

// Round 170e3: FL's "Step edit" (Options › Step edit, Ctrl+E, toolbar StepEditBtn [DFM]; the action hands its
// checked state to the editor [DECOMP 0xf1e740], REA_rodada169k #4). With the transport stopped, notes played on a MIDI
// keyboard or the typing keyboard are written into the current pattern at the position, one snap step long; when every
// key is released the position moves on by the snap step, so a chord lands on one step and the next note on the next.
// No JUCE: the UI feeds it the played notes and moves the song position to `position` afterwards.

#include "core/Song.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace lynx::stepedit
{
struct Played
{
    int channel = 0;
    int key = 60;
    float velocity = 0.78f;
    bool on = true;
    bool skip = false; // round 190xr: the sustain pedal went down ("press it to skip steps", FL's manual): a skip, not a note
};

class Writer
{
public:
    // A new position (seek, or step edit turned on): forgets the keys held so far.
    void reset (std::int64_t at) noexcept
    {
        position = std::max<std::int64_t> (0, at);
        held = 0;
        heldNotes.clear();
    }

    std::int64_t getPosition() const noexcept { return position; }
    int heldKeys() const noexcept { return held; }

    // Applies one played note to `pattern`; returns true when the position moved on (every key released).
    bool play (const Played& p, Pattern& pattern, std::int64_t step)
    {
        step = std::max<std::int64_t> (1, step);
        if (p.on)
        {
            Note n;
            n.start = position;
            n.length = step;
            n.channel = p.channel;
            n.key = std::clamp (p.key, 0, 127);
            n.velocity = std::clamp (p.velocity, 0.0f, 1.0f);
            // the same key again on this step replaces the note instead of stacking a second one
            auto& notes = pattern.notes;
            notes.erase (std::remove_if (notes.begin(), notes.end(),
                                         [&n] (const Note& o) { return o.channel == n.channel && o.key == n.key && o.start == n.start; }),
                         notes.end());
            const auto at = std::upper_bound (notes.begin(), notes.end(), n.start, [] (std::int64_t t, const Note& o) { return t < o.start; });
            notes.insert (at, n);
            ++held;
            if (heldNotes.size() < 128)
                heldNotes.push_back ({ n.channel, n.key, n.start });
            return false;
        }
        if (held <= 0)
            return false; // a key that was held before step edit started
        heldNotes.erase (std::remove_if (heldNotes.begin(), heldNotes.end(), [&p] (const HeldNote& h) { return h.channel == p.channel && h.key == std::clamp (p.key, 0, 127); }),
                         heldNotes.end());
        if (--held > 0)
            return false;
        heldNotes.clear();
        position += step;
        return true;
    }

    // Round 190xr: FL's step edit keys (manual "Step edit", recording_step.htm: "Step back: Use the Number pad (/) key.
    // Replace an existing note or fill a missed step." / "Skip forward: Use the number pad (*) to jump to the next step.
    // Leaves an empty space between notes." / "Hold a note on your keyboard and press the 'Skip forward' shortcut (*) to
    // increase the length of the note"). skip(): the position moves on a step; the notes still held grow by that step
    // (returns true when it changed `pattern`). back(): the position goes back a step (not before 0); false at 0.
    bool skip (Pattern& pattern, std::int64_t step)
    {
        step = std::max<std::int64_t> (1, step);
        auto changed = false;
        for (const auto& h : heldNotes)
            for (auto& n : pattern.notes)
                if (n.channel == h.channel && n.key == h.key && n.start == h.start)
                {
                    n.length = position + step - n.start + step; // up to the end of the step it reaches now
                    changed = true;
                }
        position += step;
        return changed;
    }

    bool back (std::int64_t step) noexcept
    {
        step = std::max<std::int64_t> (1, step);
        if (position <= 0)
            return false;
        position = std::max<std::int64_t> (0, position - step);
        return true;
    }

private:
    struct HeldNote
    {
        int channel = 0, key = 0;
        std::int64_t start = 0;
    };
    std::int64_t position = 0;
    int held = 0;
    std::vector<HeldNote> heldNotes; // the notes written for the keys still down (their start), for skip()
};

// Round 170e5: how far a step moves. FL's toolbar snap is the step-edit step too ([STR] hint
// "Main snap / quantization / step edit step"), so: the main snap's size when it has one (a fraction of a step, a beat,
// a bar); a snap without a size of its own (none, the zoom's lines, events) moves by the Piano roll's grid, and by
// one step when that is free too (single ticks would stack every note on one spot).
inline std::int64_t stepLength (std::int64_t mainSnapTicks, std::int64_t editorGridTicks) noexcept
{
    if (mainSnapTicks > 0)
        return mainSnapTicks;
    return editorGridTicks > 1 ? editorGridTicks : (std::int64_t) ticksPerStep;
}
} // namespace lynx::stepedit
