#include "ui/PluginLoadingWindow.h"

#include "engine/PluginLoads.h"
#include "engine/PluginSandbox.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
namespace
{
juce::String loadingText (const juce::String& plugin) { return tr ("Loading {0}...", { plugin }); }
// round 192a (Q84): why nothing seems to happen: a few load at a time, and this one waits for its turn
juce::String waitingText (const PluginLoad* load)
{
    const auto ahead = load != nullptr ? sandboxedLoadAheadOf (*load) : juce::String();
    return ahead.isNotEmpty() ? tr ("Waiting for {0} to get ready...", { ahead }) : juce::String();
}

class LoadingPanel final : public juce::Component, private juce::Timer
{
public:
    LoadingPanel (juce::String plugin, std::shared_ptr<const PluginLoad> l, std::function<void()> whenThere)
        : name (std::move (plugin)), load (std::move (l)), open (std::move (whenThere))
    {
        setSize (360, 110);
        waits = waitingText (load.get());
        setTitle ((loadingText (name) + " " + waits).trim()); // (screen readers)
        if (load != nullptr)
            startTimerHz (25);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg1);
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::px (14.0f)));
        g.drawFittedText (waits.isEmpty() ? loadingText (name) : loadingText (name) + "\n" + waits, getLocalBounds().reduced (12), juce::Justification::centred, 4);
    }

private:
    void timerCallback() override
    {
        if (! load->taken && ! load->cancelled)
        {
            if (const auto now = waitingText (load.get()); now != waits)
            {
                waits = now;
                setTitle ((loadingText (name) + " " + waits).trim());
                repaint();
            }
            return;
        }
        stopTimer();
        const auto there = load->taken;
        const auto next = std::move (open);
        closeToolWindowOf (*this);
        if (there && next) // (`this` lives on until the message loop)
            next();
    }

    const juce::String name;
    const std::shared_ptr<const PluginLoad> load;
    std::function<void()> open;
    juce::String waits;
};

juce::String keyOf (const PluginLoad& load) { return "pluginloading:" + juce::String::toHexString ((juce::int64) (juce::pointer_sized_int) &load); }
} // namespace

namespace PluginLoadingWindows
{
bool open (AudioEngine& engine, AudioEngine::HostedSlot where, std::function<void()> whenThere)
{
    const auto load = engine.loadingPlugin (where);
    if (load == nullptr)
        return false;
    if (auto* window = findToolWindow (keyOf (*load)))
        window->toFront (true);
    else
        openToolWindow (std::make_unique<LoadingPanel> (load->name, load, std::move (whenThere)), load->name, keyOf (*load));
    return true;
}

bool isOpen (const AudioEngine& engine, AudioEngine::HostedSlot where)
{
    const auto load = engine.loadingPlugin (where);
    return load != nullptr && findToolWindow (keyOf (*load)) != nullptr;
}

bool close (const AudioEngine& engine, AudioEngine::HostedSlot where)
{
    const auto load = engine.loadingPlugin (where);
    return load != nullptr && closeToolWindow (keyOf (*load));
}

std::unique_ptr<juce::Component> makePanel (const juce::String& plugin) { return std::make_unique<LoadingPanel> (plugin, nullptr, nullptr); }
} // namespace PluginLoadingWindows

namespace ui
{
juce::String loadingOr (const AudioEngine& engine, AudioEngine::HostedSlot where, const juce::String& name, const juce::Font& font, float width,
                        NarrowPlace narrow)
{
    const auto load = engine.loadingPlugin (where);
    if (load == nullptr)
        return name;
    const auto whole = loadingText (load->name);
    return juce::GlyphArrangement::getStringWidth (font, whole) <= width ? whole : narrow == NarrowPlace::showsName ? name : tr ("Loading...");
}

juce::String loadingOr (const AudioEngine& engine, AudioEngine::HostedSlot where)
{
    const auto load = engine.loadingPlugin (where);
    return load != nullptr ? (loadingText (load->name) + " " + waitingText (load.get())).trim() : juce::String();
}
} // namespace ui
} // namespace lynx
