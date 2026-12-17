#pragma once

// Round 190zz-C (audit I-remoteControl:1.0:fc6f76, LYNX's own): the OSC endpoint (UDP). core/RemoteOsc.h has the rules
// (addresses, limits, the device gate); docs/REMOTE_OSC.md the user's view. A thread reads the datagrams; what an allowed
// device asks for runs on the message thread through the controller path (AudioEngine::applyTargetValues: one edit
// outside the undo history, as a MIDI link moves a fader); a 10 Hz timer sends the values back to the allowed devices.
// Off unless Settings turn it on (ui/RemoteControlSettings.cpp owns it).

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <juce_core/juce_core.h>

#include "core/RemoteOsc.h"

namespace lynx
{
class AudioEngine;

class RemoteOsc final
{
public:
    // Listens on settings.port (127.0.0.1, or every interface with settings.lan). nullptr and `error` when it cannot.
    // Message thread; the engine must outlive the object.
    static std::unique_ptr<RemoteOsc> create (AudioEngine& engine, const osc::Settings& settings, juce::String& error);
    ~RemoteOsc();

    int port() const noexcept;
    bool listensOnNetwork() const noexcept;

    // Devices (message thread). A waiting device sent something but is not allowed yet; nothing it sent ran.
    std::vector<osc::Gate::Waiting> waitingDevices() const;
    std::vector<std::string> allowedDevices() const;
    void allow (const std::string& address);
    void forget (const std::string& address);
    void ignore (const std::string& address);
    std::function<void()> onDevicesChanged; // a device started waiting (message thread)

    // What a command does (message thread): also the phone page's way in (engine/RemoteWeb.cpp) and the tests'.
    static bool apply (AudioEngine& engine, const osc::Command& command);
    // The values the feedback reports (message thread).
    static osc::State currentState (const AudioEngine& engine);

    struct Stats
    {
        int packets = 0, malformed = 0, oversized = 0, waiting = 0, limited = 0, commands = 0, applied = 0, feedbackSent = 0;
    };
    Stats stats() const;
    // tests: one feedback round now (instead of the timer's)
    void sendFeedbackNow();

private:
    struct Impl;
    explicit RemoteOsc (std::unique_ptr<Impl>);
    std::unique_ptr<Impl> impl;
};
} // namespace lynx
