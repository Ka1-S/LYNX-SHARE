#pragma once
// LYNX's own PipeWire client (round 161): an audio device type that talks to the PipeWire daemon directly, with
// libpipewire-0.3.so.0 loaded at run time (no link-time dependency: without PipeWire the type is simply not offered).
//
// Playback and capture are PipeWire streams named "LYNX" (pw-link / qpwgraph show LYNX:output_FL, LYNX:input_FL…)
// processed on PipeWire's real-time data thread, at the quantum asked for with node.latency. The "Default" devices
// follow the system's default output / input (WirePlumber moves the streams when it changes or the device goes away);
// a named device pins the stream to that sink / source. The device list follows hot-plugging.
#include <juce_audio_devices/juce_audio_devices.h>
#include <memory>

namespace lynx
{
inline constexpr const char* pipeWireTypeName = "PipeWire";

// The PipeWire device type, or nullptr when libpipewire is missing or no PipeWire daemon answers (Linux only).
std::unique_ptr<juce::AudioIODeviceType> makePipeWireDeviceType();

// What the PipeWire client found, for diagnostics (--audiodevices, the Settings page): library version, daemon.
juce::String describePipeWire();

// Round 197a (research row 11): the open project's name (empty: none). LYNX's streams keep node.name "LYNX"; their description
// becomes "LYNX SHARE – <project>" and media.name "<project>" (prefs::pipewireNames), at once for open streams (within half a
// second) and for every stream opened later. Any thread.
void setPipeWireSessionName (const juce::String& project);

// Round 197a: PipeWire's graph clock (the "settings" metadata's clock.*), read over a short connection of its own; 0 = not set.
// answered false: no libpipewire or no daemon.
struct PipeWireGraph
{
    bool answered = false;
    int rate = 0, quantum = 0, minQuantum = 0, maxQuantum = 0, forceQuantum = 0, forceRate = 0;
};
PipeWireGraph readPipeWireGraph();

// Round 197a: the frames of the last cycle of a PipeWire device's playback stream; 0 for another device or before the first cycle.
int pipeWireRunningQuantum (juce::AudioIODevice* device);
} // namespace lynx
