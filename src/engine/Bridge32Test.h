#pragma once

#include <juce_core/juce_core.h>

namespace lynx
{
// LYNX.exe --bridge32test <32-bit test plugin> <report> [--compare <its 64-bit build>] (round 176a): scan, open, play,
// automate, transport, state, sample rate / block sizes, editor and crash isolation of the 32-bit bridge, plus its cost
// per block. Returns the process exit code (0 = OK). Windows x64 only (elsewhere: SKIPPED).
int runBridge32Test (const juce::String& pluginPath, const juce::String& reportPath, const juce::String& comparePath);

// LYNX.exe --bridge32bench <plugin 32-bit .dll> <the same plugin's 64-bit .dll> <report> (round 190zu-C, M-thirdPartyLoad
// 47d67e): the cost of hosting one third-party VST2 three ways — in LYNX's process (64-bit), in a separate 64-bit process
// and in the 32-bit bridge — at 64 / 128 / 256 / 512-sample blocks, 48 kHz: wall time per block (median / p99) and exact
// CPU cycles per block (QueryThreadCycleTime of the calling thread + QueryProcessCycleTime of the plugin's process), scan /
// open times, reported latency and the measured lag of the output against the in-process one. An instrument plays a held
// chord, an effect gets white noise. Measurement only. Windows x64 only (elsewhere: SKIPPED).
int runBridge32Bench (const juce::String& plugin32, const juce::String& plugin64, const juce::String& reportPath);
} // namespace lynx
