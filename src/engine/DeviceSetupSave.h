#pragma once
// Issue #512 (round 190yw): the audio device setup LYNX saves (audio-device.xml) and a window keeps to open again.
//
// JUCE's AudioDeviceManager::createStateXml() leaves the buffer size out when it equals the device's default buffer.
// LYNX's own PipeWire device reports the buffer it last opened as its default (so that when a chosen device is
// unplugged and JUCE falls back to "System default" with the default size, the user's buffer is kept): its buffer was
// therefore never saved, and the next start opened PipeWire at 256 samples whatever Settings › Audio had chosen.
// Here the open device's buffer is written whenever JUCE left it out of a PipeWire setup.
//
// The other drivers keep JUCE's rule: their default does not follow the open buffer (ALSA 512, DirectSound 2560,
// WASAPI the device period, ASIO the size the driver's own panel sets), so a buffer equal to the default comes back as
// that default; JACK's buffer is the JACK server's and is the only size it offers.
#include "engine/PipeWireDevice.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <memory>

namespace lynx
{
inline std::unique_ptr<juce::XmlElement> deviceSetupToSave (const juce::AudioDeviceManager& devices)
{
    auto state = devices.createStateXml();
    if (state == nullptr || state->hasAttribute ("audioDeviceBufferSize"))
        return state;
    if (auto* device = devices.getCurrentAudioDevice();
        device != nullptr && device->getTypeName() == pipeWireTypeName && state->getStringAttribute ("deviceType") == pipeWireTypeName)
        if (const auto block = device->getCurrentBufferSizeSamples(); block > 0)
            state->setAttribute ("audioDeviceBufferSize", block);
    return state;
}
} // namespace lynx
