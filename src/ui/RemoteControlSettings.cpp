#include "ui/RemoteControlSettings.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "platform/Paths.h"
#include "ui/I18n.h"
#include "ui/DemoMode.h"
#include "engine/RemoteOsc.h"
#include "engine/RemoteWeb.h"
#include <optional>

namespace lynx::remoteui
{
namespace
{
std::optional<bool> requested;
bool running = false;
juce::String detail;
std::function<void (bool)> change;
juce::File settingsFile() { return platform::settingsFile ("remote-control.txt"); }

// round 196m: MCP
std::optional<bool> mcpRequested;
bool mcpRunning = false;
juce::String mcpDetail;
std::function<void (bool)> mcpChange;
juce::File mcpFile() { return platform::settingsFile ("mcp-control.txt"); }

// round 190zz-C: OSC and the phone remote
AudioEngine* oscEngine = nullptr;
std::optional<osc::Settings> oscSaved;
std::unique_ptr<RemoteOsc> oscRunning;
std::unique_ptr<RemoteWeb> webRunning;
juce::String oscProblem, webProblem;
juce::File oscFile() { return platform::settingsFile ("osc.txt"); }

void startOsc (const osc::Settings& s, bool restartOsc, bool restartWeb)
{
    if (restartOsc)
    {
        oscRunning = nullptr;
        oscProblem = {};
        if (oscEngine != nullptr && s.enabled)
            oscRunning = RemoteOsc::create (*oscEngine, s, oscProblem);
    }
    if (restartWeb)
    {
        webRunning = nullptr;
        webProblem = {};
        if (oscEngine != nullptr && s.web)
            webRunning = RemoteWeb::create (*oscEngine, s.webPort, s.lan, webProblem);
    }
}
}
bool enabled()
{
    if (demo::active()) // (round 190np: --demo drives LYNX through the API)
        return true;
    if (! requested)
    {
        const auto forced = juce::SystemStats::getEnvironmentVariable ("LYNX_CONTROL_ENABLED", {}).trim();
        requested = forced.isNotEmpty() ? forced == "1" : settingsFile().loadFileAsString().trim() == "1";
    }
    return *requested;
}
bool active() { return running; }
juce::String status()
{
    if (detail.isNotEmpty()) return detail;
    return lynx::utf8text::toJuce (running ? TR_NOOP ("Remote control active — local clients can read and edit this project.")
                   : enabled() ? TR_NOOP ("Remote control could not start. Disable and re-enable to retry.")
                               : TR_NOOP ("Remote control is off."));
}
void setEnabled (bool on)
{
    if (on == enabled()) return;
    if (! safewrite::replaceWithText (settingsFile(), on ? "1\n" : "0\n"))
    {
        if (! on)
        {
            requested = false;
            if (change) change (false);
        }
        detail = lynx::utf8text::toJuce (TR_NOOP ("The remote control setting could not be saved. Check that the settings folder can be written."));
        return;
    }
    requested = on;
    detail = {};
    if (change) change (on);
}
void setRuntimeStatus (bool on, const juce::String& message)
{
    running = on;
    detail = message;
}
void install (std::function<void (bool)> enable)
{
    change = std::move (enable);
    if (change) change (enabled());
}
void shutdown()
{
    change = {};
    running = false;
    mcpChange = {};
    mcpRunning = false;
    oscRunning = nullptr;
    webRunning = nullptr;
    oscEngine = nullptr;
}

bool mcpEnabled()
{
    if (! mcpRequested)
    {
        const auto forced = juce::SystemStats::getEnvironmentVariable ("LYNX_MCP_ENABLED", {}).trim();
        mcpRequested = forced.isNotEmpty() && platform::testMode() ? forced == "1" : mcpFile().loadFileAsString().trim() == "1";
    }
    return *mcpRequested;
}
bool mcpActive() { return mcpRunning; }
juce::String mcpStatus()
{
    if (mcpDetail.isNotEmpty()) return mcpDetail;
    return lynx::utf8text::toJuce (mcpRunning ? TR_NOOP ("MCP on — AI assistants on this PC can read and edit this project. Each change is one undo step.")
                       : mcpEnabled() ? TR_NOOP ("MCP could not start. Turn it off and on again to retry.")
                                      : TR_NOOP ("MCP is off."));
}
void setMcpEnabled (bool on)
{
    if (on == mcpEnabled()) return;
    if (! safewrite::replaceWithText (mcpFile(), on ? "1\n" : "0\n"))
    {
        if (! on)
        {
            mcpRequested = false;
            if (mcpChange) mcpChange (false);
        }
        mcpDetail = lynx::utf8text::toJuce (TR_NOOP ("The MCP setting could not be saved. Check that the settings folder can be written."));
        return;
    }
    mcpRequested = on;
    mcpDetail = {};
    if (mcpChange) mcpChange (on);
}
void setMcpRuntimeStatus (bool on, const juce::String& message)
{
    mcpRunning = on;
    mcpDetail = message;
}
void installMcp (std::function<void (bool)> enable)
{
    mcpChange = std::move (enable);
    if (mcpChange) mcpChange (mcpEnabled());
}

osc::Settings oscSettings()
{
    if (! oscSaved)
        oscSaved = osc::settingsFromText (safewrite::loadTextLatest (oscFile()).toStdString());
    return *oscSaved;
}

void installOsc (AudioEngine& engine)
{
    oscEngine = &engine;
    startOsc (oscSettings(), true, true);
}

void uninstallOsc()
{
    oscRunning = nullptr;
    webRunning = nullptr;
    oscEngine = nullptr;
    oscSaved.reset();
    oscProblem = webProblem = {};
}

AudioEngine* oscInstalledEngine() { return oscEngine; }

void setOscSettings (const osc::Settings& s)
{
    const auto old = oscSettings();
    if (s == old)
        return;
    // the allowed devices are kept by the running endpoint too: only a change of how it listens restarts it
    const bool restartOsc = s.enabled != old.enabled || s.lan != old.lan || s.port != old.port || s.replyPort != old.replyPort || s.feedback != old.feedback
                            || (oscRunning == nullptr && s.enabled);
    const bool restartWeb = s.web != old.web || s.lan != old.lan || s.webPort != old.webPort || (webRunning == nullptr && s.web);
    oscSaved = s;
    safewrite::saveSetting (oscFile(), juce::String (osc::toText (s)));
    startOsc (s, restartOsc, restartWeb);
}

RemoteOsc* oscServer() { return oscRunning.get(); }
RemoteWeb* webServer() { return webRunning.get(); }
juce::String oscError() { return oscProblem; }
juce::String webError() { return webProblem; }
}
