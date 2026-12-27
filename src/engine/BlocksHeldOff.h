#pragma once

namespace lynx
{
// Round 192a: true on the message thread of a plugin's own process while that process keeps the audio thread out of the plugin
// (SandboxSlot::setUp). The CLAP host lets the next block call stop_processing before it deactivates a plugin; here none
// comes, and every set-up waited half a second for it (silence after a rate change, a later start and end of an export).
inline thread_local bool blocksHeldOff = false;

struct ScopedBlocksHeldOff
{
    ScopedBlocksHeldOff() noexcept { blocksHeldOff = true; }
    ~ScopedBlocksHeldOff() { blocksHeldOff = false; }
    ScopedBlocksHeldOff (const ScopedBlocksHeldOff&) = delete;
    ScopedBlocksHeldOff& operator= (const ScopedBlocksHeldOff&) = delete;
};
} // namespace lynx
