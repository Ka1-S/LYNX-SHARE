#pragma once

// FL's notes of no length (round 190tc; QUEUE-0.1.33 items 5, 18, 24, 59). An .flp note of length 0 — a Channel rack
// step, a step drawn in the Piano roll, a note FL's "Discard lengths" (Shift+D) made with the snap off — is a note of its
// own kind in FL:
//  - FL 2026 draws every one of them in the Piano roll as a pill 7 px wide at any zoom, centred on its start, with no
//    name (syn272.flp, community_190ri raw/sy1.png; slide notes of no length: core/StepSlide.h, issue #272);
//  - FL plays it by its channel's kind, and never ends it at a length of its own:
//      * a generator (a plugin or a native synth) ends it when the channel's next note starts (REA_rodada190oz §5);
//      * FL's Sampler (and an audio clip channel) sends it no note-off at all: with the volume envelope on it sounds
//        past the channel's next notes, to the sample's end (FL 2026 renders rel50 / rel50-2steps, issues309_190rt;
//        same key, loops and clip ends: flparity1_190tc art/), a one-shot plays its sample out either way;
//      * a Layer channel's step reaches its children as a one-step note (as LYNX imported it before).
// LYNX keeps it as Note::held with the length the editors work with — one step, or 1 tick for a slide (StepSlide.h) — so
// everything that reads a note's length (the Channel rack's steps, exports to other formats, the pattern's length) sees
// what it saw before; the .flp export writes it back with length 0. Once the note gets another length it is an ordinary
// note. Old projects keep their notes: only .flp imports (from this round on every length-0 note, not only generators'),
// and Discard lengths make notes of no length.

#include "core/Song.h"
#include "core/StepSlide.h"

namespace lynx::nolength
{
// the note has no length (FL's length 0)
inline bool is (const Note& n) noexcept { return n.heldStep() || stepslide::is (n); }

// the note loses its length: it keeps its start, key and the rest; true when it changed
inline bool make (Note& n) noexcept
{
    if (is (n))
        return false;
    if (n.slide)
        stepslide::make (n);
    else
    {
        n.held = true;
        n.length = ticksPerStep;
    }
    return true;
}

// FL's "Discard lengths" (Shift+D) on one note (issue #551, round 192e, REA_rodada192e §1): the note gets the snap's length,
// a shorter one grows to it; with the snap off (1 tick) it gets none. True when it changed.
inline bool discard (Note& n, std::int64_t snapTicks) noexcept
{
    if (snapTicks <= 1)
        return make (n);
    const auto changed = is (n) || n.length != snapTicks;
    n.held = false;
    n.length = snapTicks;
    return changed;
}

// Issue #531 (round 191j): FL's Note properties call a note of no length "Infinite": its Duration wheel turned down to 0
// shows "Infinite" (below 0 it stays there), Accept makes the note one of no length (drawn as the pill), and such a note's
// window is titled "Step properties" with Duration "Infinite" (FL 2026 captured 12-19, issues035_191j/gui). On: make(n).
// Off: an ordinary note one step long (a slide of no length too), its start, key and the rest kept. True when it changed.
inline bool setInfinite (Note& n, bool on) noexcept
{
    if (on)
        return make (n);
    if (! is (n))
        return false;
    n.held = false;
    n.length = ticksPerStep;
    return true;
}

// how a note of no length plays on a channel
enum class Rule : std::uint8_t
{
    untilNextNote, // a generator: its "off" comes when the channel's next note starts (round 190oz)
    noOff,         // FL's Sampler / an audio clip channel: no "off" at all
    oneStep        // a Layer: an ordinary one-step note to its children
};

// FL's Sampler here: LYNX's Sampler or audio clip voice that is not an FL plugin generator LYNX plays on its sampler
// (Slicex, DirectWave, FPC, FL Keys / DrumSynth Live stand-ins keep FL's generator rule: they carry FlOrigin or FL's
// Init.Vol velocity law). No channel (a bare pattern): the generator rule, as before.
inline Rule ruleFor (const ChannelDef* c) noexcept
{
    if (c == nullptr)
        return Rule::untilNextNote;
    if (c->instrument == InstrumentKind::layer)
        return Rule::oneStep;
    if ((c->instrument == InstrumentKind::sampler || c->instrument == InstrumentKind::audioClip) && c->flOrigin.empty()
        && ! c->sampler.flVelocityLaw)
        return Rule::noOff;
    return Rule::untilNextNote;
}

constexpr float pillWidth = stepslide::pillWidth; // pixels, FL's (7 at any zoom)
} // namespace lynx::nolength
