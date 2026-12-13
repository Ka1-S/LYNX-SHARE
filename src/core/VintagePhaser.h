#pragma once

// FL Studio's Vintage Phaser, rebuilt from the behaviour decoded in docs/analise/REA_rodada29.md §3 (clean-room;
// the reference model matches the installation's engine bit-exactly on the linear paths). Parameters are the
// engine's 36 normalised values in the core's order (VST indices 22 and 23 swapped).

#include <memory>
#include <optional>
#include <vector>

#include "core/Effects.h"

namespace lynx
{
constexpr int vintagePhaserParamCount = 36;

std::unique_ptr<Effect> makeVintagePhaser();

// FL state (version + 36 raw ints [+ 1 byte]) → the effect's parameters; nullopt if not a Vintage Phaser state
std::optional<EffectSlot> vintagePhaserFromFl (const std::vector<std::uint8_t>& state);
// Round 190y9: the exact inverse, the state FL 2026 saves (version 3, the 36 raw ints in VST order, the editor byte 0 as
// in every FL 2026 preset): the .flp export of a slot LYNX made or edited
std::vector<std::uint8_t> vintagePhaserToFl (const EffectParams& params);
// FL's parameter k (VST order) ↔ the slot's (core order): the engine swaps VST indices 22 and 23
constexpr int vintagePhaserCoreIndex (int vst) noexcept { return vst == 22 ? 23 : vst == 23 ? 22 : vst; }
} // namespace lynx
