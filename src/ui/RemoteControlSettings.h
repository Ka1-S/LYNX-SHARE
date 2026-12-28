#pragma once

#include <functional>
#include <juce_core/juce_core.h>

#include "core/RemoteOsc.h"

namespace lynx
{
class AudioEngine;
class RemoteOsc;
class RemoteWeb;
}

namespace lynx::remoteui
{
// Message-thread settings and status for the application-owned local API.
bool enabled();
bool active();
juce::String status();
void setEnabled (bool);
void setRuntimeStatus (bool active, const juce::String& detail = {});
void install (std::function<void (bool)> enable);
void shutdown(); // (also stops OSC and the phone remote, and MCP)

// Round 196m (issue #465): "Let AI assistants on this PC control LYNX (MCP)", its own switch, off by default
// (mcp-control.txt in the settings folder; LYNX_MCP_ENABLED=1 turns it on only together with LYNX_TEST_MODE=1).
// On, LYNX runs the MCP listener (engine/RemoteControl.h, kind mcp) that `LYNX --mcp` (engine/McpServer.h) talks to.
bool mcpEnabled();
bool mcpActive();
juce::String mcpStatus();
void setMcpEnabled (bool);
void setMcpRuntimeStatus (bool active, const juce::String& detail = {});
void installMcp (std::function<void (bool)> enable);

// Round 190zz-C (audit I-remoteControl fc6f76 / 6ea82d): OSC (engine/RemoteOsc.h) and the phone remote
// (engine/RemoteWeb.h), both off by default; their settings are osc.txt in the settings folder (core/RemoteOsc.h's
// Settings). Settings › General › Remote control › "OSC and phone remote..." (ui/RemoteOscDialog.h) changes them.
void installOsc (AudioEngine& engine); // once, at start-up: starts what the settings turn on
// (the checks) stop both and forget the engine and the cached settings (they are read from the file again)
void uninstallOsc();
AudioEngine* oscInstalledEngine();
osc::Settings oscSettings();
void setOscSettings (const osc::Settings& settings); // saves it and restarts what changed
RemoteOsc* oscServer();                 // nullptr while off (or when it could not start: oscError())
RemoteWeb* webServer();
juce::String oscError();
juce::String webError();
}
