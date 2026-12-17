#pragma once

// Round 190zs (issue #524, yannikthegenius; LYNX extra): Delta listen per effect slot. A slot listened to as its delta
// plays only what it changes: its output minus its own input, delayed by the slot's latency as the PDC plan counts it
// (the plugin's reported latency, or the wrapper's override), so a slot that changes nothing (a gain of 1, a bypassed
// plugin) gives exact silence and a filter or a saturator plays only what it takes away or adds. The slots after it work
// on that difference, as after a plugin's own Δ button (FabFilter Pro-Q's "Δ", iZotope's "delta" solo).
//
// A monitoring switch, as a solo: the live engine only (RackState::Factories::deltaUnits, by the slot's running unit), never
// in the song, a saved project, an export or a render; cleared when another project opens. The Mixer's FX slot menu and
// the FX panel switch it; the slot shows "Δ" while it is on.
//
// Audio thread: no allocation (the stage and its delay line are made with the snapshot, RackState::buildDelta).
// Tests: tests/DeltaListen190zsTests.inc.

#include <algorithm>
#include <cstring>

#include "core/RackRenderer.h"

namespace lynx::deltalisten
{
// the slot's stage while it plays its delta (nullptr: it plays as usual — every slot of every export)
inline RackState::DeltaStage* stageFor (const RackState& state, int track, int slot) noexcept
{
    if (state.deltaSlots.empty() || ! lowlatency::bypassed (state.deltaSlots, track, slot))
        return nullptr;
    const auto at = (std::size_t) track * (std::size_t) maxEffectSlots + (std::size_t) slot;
    return at < state.deltaStages.size() ? state.deltaStages[at].get() : nullptr;
}

// before the slot runs: its input (n <= DeltaStage::capacity, the renderer's chunk)
inline void keepInput (RackState::DeltaStage& stage, const float* l, const float* r, int n) noexcept
{
    n = std::clamp (n, 0, RackState::DeltaStage::capacity);
    std::memcpy (stage.in.data(), l, sizeof (float) * (std::size_t) n);
    std::memcpy (stage.in.data() + RackState::DeltaStage::capacity, r, sizeof (float) * (std::size_t) n);
}

// after the slot ran (and its Mix): its output minus its input, delayed by its latency
inline void subtractInput (RackState::DeltaStage& stage, float* l, float* r, int n) noexcept
{
    n = std::clamp (n, 0, RackState::DeltaStage::capacity);
    auto* il = stage.in.data();
    auto* ir = stage.in.data() + RackState::DeltaStage::capacity;
    if (stage.delay != nullptr)
        stage.delay->process (il, ir, n);
    for (int k = 0; k < n; ++k)
    {
        l[k] -= il[k];
        r[k] -= ir[k];
    }
}

// a slot that does not run this block (switched off, its Mix at 0) changes nothing: its delta is silence. Its delay line
// is fed the input all the same, so the slot switched on again lines up at once.
inline void silenceUnchanged (const RackState& state, int track, int slot, float* l, float* r, int n) noexcept
{
    if (auto* stage = stageFor (state, track, slot))
    {
        keepInput (*stage, l, r, n);
        if (stage->delay != nullptr)
            stage->delay->process (stage->in.data(), stage->in.data() + RackState::DeltaStage::capacity, std::clamp (n, 0, RackState::DeltaStage::capacity));
        std::memset (l, 0, sizeof (float) * (std::size_t) std::max (0, n));
        std::memset (r, 0, sizeof (float) * (std::size_t) std::max (0, n));
    }
}
} // namespace lynx::deltalisten
