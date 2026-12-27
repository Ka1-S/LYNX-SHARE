#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/AudioEngine.h"

namespace lynx
{
// Round 192a2: a slot whose plugin still loads in its own process (engine/PluginLoads.h). The user asked for its window: a small one
// says "Loading <plugin>..." until the plugin is there, then `open` runs (the caller finds the slot again by its instance: it may
// have moved) and this one closes. Closed by the user, nothing opens; gone with the slot, too.
namespace PluginLoadingWindows
{
// False: that slot does not load, nothing was opened
bool open (AudioEngine& engine, AudioEngine::HostedSlot where, std::function<void()> open);
bool isOpen (const AudioEngine& engine, AudioEngine::HostedSlot where);
bool close (const AudioEngine& engine, AudioEngine::HostedSlot where); // (false: there was none)
// The window's content (pictures)
std::unique_ptr<juce::Component> makePanel (const juce::String& plugin);
} // namespace PluginLoadingWindows

namespace ui
{
// What a slot's or a channel's name place shows while its plugin loads: "Loading <plugin>...". Where that does not fit: a mixer
// slot its name, as once it is loaded (several that all say "Loading..." tell nobody which is which; the hint and the pointer's
// tip say that it loads), a channel "Loading...". `name` when it does not load
enum class NarrowPlace { showsName, saysLoading };
juce::String loadingOr (const AudioEngine& engine, AudioEngine::HostedSlot where, const juce::String& name, const juce::Font& font, float width, NarrowPlace narrow);
// The whole "Loading <plugin>..." (hints), "" when it does not load
juce::String loadingOr (const AudioEngine& engine, AudioEngine::HostedSlot where);
} // namespace ui
} // namespace lynx
