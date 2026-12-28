#pragma once

// Round 197a (research row 2): Help › Check this Linux system... and Settings › Audio's "Check this system..." button: a
// window that reads how this Linux system is set up for audio (core/LinuxSystemCheck.h has the rules) and shows each finding
// with a plain fix to copy. It reads only; nothing is changed on the system. Linux only (elsewhere it does nothing).

#include <juce_audio_devices/juce_audio_devices.h>

#include "core/LinuxSystemCheck.h"

namespace lynx
{
class AudioEngine;

// What this system and LYNX's open device are like now (Linux; elsewhere empty facts). Reads files, limits and PipeWire's
// settings: may take a moment when PipeWire answers slowly, so the window calls it off the message thread.
syscheck::Facts readLinuxSystemFacts (juce::AudioDeviceManager& devices);

// The window (one at a time).
void showLinuxSystemCheck (AudioEngine& engine);

// The quit: waits (at most maxMs) for a check that is still reading, so no reader is inside libpipewire while the process ends.
void waitForLinuxSystemChecks (int maxMs);
// The checks still reading (after that wait: the quit then ends through crashguard::exitNow, without static destructors).
int linuxSystemChecksLeft();
} // namespace lynx
