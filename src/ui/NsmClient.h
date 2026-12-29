#pragma once

// Round 197a (research row 10; LYNX's own, Linux): LYNX SHARE as a client of the Non / New Session Manager (core/NsmProtocol.h).
// It starts only when NSM_URL is set (NSM started LYNX): announce, then NSM's open / save go to MainComponent::nsmOpen /
// nsmSave, and unsaved changes are reported as they come and go. Without NSM_URL nothing here runs.

namespace lynx
{
class MainComponent;

// Starts the client when NSM_URL names an OSC-over-UDP address; false (and nothing started) otherwise. Message thread.
bool startNsmClient (MainComponent& ui);
// Ends it (before the window goes). Message thread.
void stopNsmClient();
// Whether LYNX runs under a session manager now.
bool nsmActive();
} // namespace lynx
