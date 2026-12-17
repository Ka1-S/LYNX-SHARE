#pragma once

// Round 190zz-C (audit I-remoteControl fc6f76 / 6ea82d, LYNX's own): Settings › General › Remote control › "OSC and
// phone remote..." — OSC (TouchOSC, Lemur) and the phone remote on / off, their ports, "Allow devices on this network",
// the phone's address and pairing code, and the devices that sent something (Allow / Ignore) or are allowed (Forget).
// The servers and settings are ui/RemoteControlSettings.h's.

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::remoteui
{
void showOscDialog();                             // modal, above the main window
std::unique_ptr<juce::AlertWindow> makeOscDialog(); // (the shot routes)
}
