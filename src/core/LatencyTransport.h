#pragma once

// Issue #356 (round 190te): latency-compensated transport for effects later in a chain, a LYNX extra.
//
// A tempo-synced effect (ShaperBox, LFOTool, MUVMNT-LFO, Gross Beat…) placed after an effect that reports latency (a
// linear-phase EQ, a look-ahead limiter) on the same insert gets audio the delay compensation holds back by that latency,
// but is told the song position of the insert's input: its LFO / volume shape runs early by the latency. FL Studio does
// the same (the reporter's check, and FL's own REA: each slot gets the mixer's position). REAPER and Bitwig tell each
// plugin the position of the audio it gets: the insert's position delayed by the latency in front of it.
//
// With the extra on, every effect slot is told the position of its own audio: the song position delayed by the PDC
// plan's lag of that slot (core/Pdc.h PdcPlan::slotInput: the insert's input alignment, which counts the instruments'
// latency, plus the active slots before it). Without automatic PDC, the latency of the active slots before it on the
// insert. Hosted plugins read it from LYNX's play head (VST3 / VST2 / CLAP / LV2 / AU / JSFX, in LYNX's process, in a
// separate process or through the 32-bit bridge: engine/PluginHost.cpp TimelinePlayHead, hostPlayHeadTick), LYNX's own
// tempo-synced effects from Effect::setSongPosition.
//
// An FL project played with the extra on can sound different from FL's own render (a synced effect after a latent one
// moves by that latency), so it is off in the Pattern (FL) layout and on in the Clip-launch and Simple layouts, each
// with its own switch in Settings › LYNX extras ("plugins.latencyTransport", "plugins.latencyTransportOther";
// ui/WorkflowExtras.cpp keeps them in ui-options.txt). Not saved in projects. Read on the audio thread. No JUCE.

#include <atomic>

#include "core/LayoutStyle.h"

namespace lynx::latencytransport
{
inline std::atomic<bool> patternOn { false }; // "plugins.latencyTransport": the Pattern (FL) layout
inline std::atomic<bool> otherOn { true };    // "plugins.latencyTransportOther": the Clip-launch and Simple layouts

// on for the layout shown now (the renderer asks once per chunk)
inline bool enabled() noexcept
{
    return (layoutstyle::current() == layoutstyle::Style::pattern ? patternOn : otherOn).load (std::memory_order_relaxed);
}

// The lag of slot `slot` (samples) when the plan has one: `slotInput` = PdcPlan::slotInput[track][slot] (automatic
// PDC), else `chainBefore` = the latency of the active slots before it on its insert
inline int slotLate (bool automaticPdc, int slotInput, int chainBefore) noexcept
{
    const auto late = automaticPdc ? slotInput : chainBefore;
    return late > 0 ? late : 0;
}
} // namespace lynx::latencytransport
