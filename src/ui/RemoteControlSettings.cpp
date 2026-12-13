#include "ui/RemoteControlSettings.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "platform/Paths.h"
#include "ui/I18n.h"
#include "ui/DemoMode.h"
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
}
}
