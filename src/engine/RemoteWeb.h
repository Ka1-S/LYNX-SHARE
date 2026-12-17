#pragma once

// Round 190zz-C (audit I-remoteControl:0.8:6ea82d, LYNX's own): the phone remote — a small web page LYNX SHARE serves
// (HTTP on the settings' web port) with transport, tempo, the selected channel and the first 16 mixer tracks. The rules
// (pairing, tokens, Host / Origin checks, limits) are core/RemoteWeb.h; the page's commands are the OSC endpoint's
// (core/RemoteOsc.h, run by RemoteOsc::apply on the message thread). Off unless Settings turn it on.

#include <memory>
#include <string>

#include <juce_core/juce_core.h>

namespace lynx
{
class AudioEngine;

class RemoteWeb final
{
public:
    // Message thread (the page's texts are translated here). nullptr and `error` when the port cannot be opened.
    static std::unique_ptr<RemoteWeb> create (AudioEngine& engine, int port, bool lan, juce::String& error);
    ~RemoteWeb();

    int port() const noexcept;
    juce::String pairingCode() const;  // the 6 digits a browser must type (new each time the remote starts)
    int pairedBrowsers() const;
    // the addresses a phone can open: http://<this computer's network address>:<port>/ (127.0.0.1 when not on the LAN)
    juce::StringArray urls() const;

    struct Stats
    {
        int requests = 0, refused = 0, paired = 0, wrongCodes = 0, commands = 0;
    };
    Stats stats() const;

private:
    struct Impl;
    explicit RemoteWeb (std::unique_ptr<Impl>);
    std::unique_ptr<Impl> impl;
};
} // namespace lynx
