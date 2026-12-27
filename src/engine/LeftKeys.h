#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

// The keys a plugin's window leaves unused (discussion #345, round 192a), in LYNX's process (ui/WindowOwner.cpp) and in a
// plugin's own (engine/SandboxWorker.cpp) alike. JUCE's component around a VST3 view swallows them, but its key listeners run first.
namespace lynx::leftkeys
{
// True once per press: a held key's repeats must not start and stop playback. The release is looked up, not waited for: it may
// go to another window, or stay in the plugin.
class OncePerPress final : private juce::Timer
{
public:
    bool first (const juce::KeyPress& key)
    {
        if (held.isValid() && key == held && held.isCurrentlyDown())
            return false;
        held = key;
        startTimer (15);
        return true;
    }

private:
    void timerCallback() override
    {
        if (held.isCurrentlyDown())
            return;
        held = {};
        stopTimer();
    }

    juce::KeyPress held;
};

class Listener final : public juce::KeyListener
{
public:
    explicit Listener (std::function<bool (const juce::KeyPress&, juce::Component&)> f) : left (std::move (f)) {}

    // on the plugin's editor and everything in it (again is harmless: JUCE adds a listener once)
    void listenTo (juce::Component& editor)
    {
        editor.addKeyListener (this);
        for (auto* child : editor.getChildren())
            listenTo (*child);
    }

    bool keyPressed (const juce::KeyPress& key, juce::Component* from) override { return from != nullptr && left (key, *from); }

private:
    std::function<bool (const juce::KeyPress&, juce::Component&)> left;
};
} // namespace lynx::leftkeys
