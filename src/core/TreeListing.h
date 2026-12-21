#pragma once

// Round 191p (the 0.1.35 idle regression vs 0.1.34): when the toolbar's RAM readout lists the process tree again.
//
// Round 190yf (M-memory) made the readout count the processes LYNX started (the plugin sandbox's hosts, the 32-bit bridge,
// the Browser's indexer, the scan child...) and theirs, by listing every process of the system every 2 s. On Windows a
// listing is CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS): the kernel copies every process and every thread of the
// system, ~23 M cycles (6.5 ms) on the release PC with 261 processes, so the empty project at rest used 0.3 % of a core
// more than 0.1.34 (2.2 vs 1.8 %, and 8 x Surge stopped 6.8 vs 6.5 %; round 191o's table). Linux reads every /proc/<pid>/stat.
//
// The tree only changes when a process starts or ends. Ends are seen on every read (a helper that is gone is dropped
// then: its memory can no longer be read). Starts:
//  - every program LYNX starts goes through juce::ChildProcess (the sandbox's hosts, the scan child, the indexer, the
//    pictures of the plugins, ffmpeg, the desktop's tools), which counts them (JUCE fix 510, cmake/LynxPatchJuce.cmake;
//    the downloader's own start adds itself): a new start lists the tree again at the next read;
//  - a program that a plugin or a helper starts by itself is found by a listing every `quietMs`;
//  - the memory breakdown (a click on the readout) always lists afresh.
// No JUCE: tests/Idle191pTests.inc.

#include <cstdint>

namespace lynx::treelisting
{
constexpr std::uint32_t quietMs = 30000; // (6.5 ms each 30 s on that PC: 0.02 % of a core)

// Whether the next read lists the process tree again. `startsNow` / `startsThen`: the count of programs this process
// started, now and at the last listing (it may wrap); `elapsedMs`: since that listing.
constexpr bool due (bool listedBefore, bool fresh, std::uint32_t startsNow, std::uint32_t startsThen, std::uint32_t elapsedMs) noexcept
{
    return ! listedBefore || fresh || startsNow != startsThen || elapsedMs >= quietMs;
}
} // namespace lynx::treelisting
