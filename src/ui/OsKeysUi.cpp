#include "ui/OsKeysUi.h"
#include "core/KeyText.h"

#include <algorithm>

#include "ui/ShortcutManager.h"

namespace lynx::oskeysui
{
namespace
{
Hooks& hooks()
{
    static Hooks h;
    return h;
}

bool macMonitorOn = false;

void perform (oskeys::Job job)
{
    if (performedForCheck)
    {
        performedForCheck (job);
        return;
    }
    using J = oskeys::Job;
    auto& h = hooks();
    auto* active = juce::TopLevelWindow::getActiveTopLevelWindow();
    switch (job)
    {
        case J::quit:
            if (h.quit)
                h.quit();
            else if (auto* app = juce::JUCEApplicationBase::getInstance())
                app->systemRequestedQuit();
            return;
        case J::closeWindow:
            if (h.closeFocusedWindow)
                h.closeFocusedWindow();
            return;
        case J::closeAllWindows:
            if (h.closeAllWindows)
                h.closeAllWindows();
            return;
        case J::fullScreen:
            // through JUCE, so the window keeps its own state (LYNX's MainWindow keeps "full screen" for the next start)
            if (auto* rw = dynamic_cast<juce::ResizableWindow*> (active))
            {
                rw->setFullScreen (! rw->isFullScreen());
                return;
            }
            break;
        case J::minimise:
            if (auto* rw = dynamic_cast<juce::ResizableWindow*> (active))
            {
                rw->setMinimised (true);
                return;
            }
            break;
        case J::none:
        case J::settings:
        case J::system:
            return;
        case J::hide:
        case J::hideOthers:
        case J::minimiseAll:
        case J::cycleWindows:
            break;
    }
#if JUCE_MAC
    macDo (job);
#endif
}
} // namespace

std::function<void (oskeys::Job)> performedForCheck;

oskeys::Raw rawOf (const juce::KeyPress& key)
{
    const auto chord = chordFromKeyPress (key, keys::Context::global); // (the system's keys: no place of their own)
    const auto mods = key.getModifiers();
    oskeys::Raw r;
    r.key = chord.key;
    r.shift = mods.isShiftDown();
    r.alt = mods.isAltDown();
#if JUCE_MAC
    r.command = mods.isCommandDown();
    r.control = mods.isCtrlDown();
#else
    r.control = mods.isCtrlDown();
#endif
    return r;
}

Route route (const oskeys::Raw& key, const keys::KeyMap& map, oskeys::Platform platform, std::string* action)
{
    const auto* r = oskeys::reserved (key, platform);
    if (r == nullptr || r->flKeeps)
        return Route::normal;
    const auto chord = oskeys::chordOf (key, platform.os);
    if (chord.isValid() && map.userBinds (chord))
        return Route::normal; // (the user's own key: his choice wins)
    if (r->lynxAction != nullptr && chord.isValid())
    {
        const auto& chords = map.chordsFor (r->lynxAction);
        if (std::find (chords.begin(), chords.end(), chord) != chords.end())
        {
            if (action != nullptr)
                *action = r->lynxAction;
            return Route::toAction;
        }
    }
    return Route::toSystem;
}

Route route (const oskeys::Raw& key, const keys::KeyMap& map, oskeys::Platform platform)
{
    return route (key, map, platform, nullptr);
}

Route route (const juce::KeyPress& key, const keys::KeyMap& map, std::string* action)
{
    return route (rawOf (key), map, map.platform(), action);
}

Route route (const juce::KeyPress& key, const keys::KeyMap& map)
{
    return route (key, map, nullptr);
}

void setHooks (Hooks h)
{
    hooks() = std::move (h);
}

Hooks currentHooks()
{
    return hooks();
}

bool takeMacKey (const oskeys::Raw& key)
{
    const auto platform = oskeys::keymapPlatform();
    if (platform.os != oskeys::Os::mac)
        return false;
    const auto* r = oskeys::reserved (key, platform);
    if (r == nullptr || r->flKeeps || r->job == oskeys::Job::none || r->job == oskeys::Job::system || r->job == oskeys::Job::settings)
        return false;
    // the Shortcut manager waiting for new keys gets them all (the user may want ⌘H for an action: it warns)
    if (auto* focused = juce::Component::getCurrentlyFocusedComponent(); focused != nullptr && (bool) focused->getProperties()["lynxCatchesKeys"])
        return false;
    if (const auto chord = oskeys::chordOf (key, platform.os); chord.isValid() && hooks().userBinds && hooks().userBinds (chord))
        return false;
    perform (r->job);
    return true;
}

juce::String withoutMacMidiMapKey (const juce::String& text)
{
    if (keytext::displayOs() != modmap::Os::mac) // (issue #393: a check formats the Mac's texts on any platform)
        return text;
    const auto macKey = juce::String::fromUTF8 ("\xe2\x8c\x98M"); // (issue #393: tr() writes Ctrl+M as ⌘M on a Mac)
    auto at = text.indexOf ("Ctrl+M");
    if (at < 0)
        at = text.indexOf ("Strg+M"); // (the German tables' Ctrl)
    if (at < 0)
        at = text.indexOf (macKey);
    if (at < 0)
        return text;
    // the parentheses around it, ASCII or full-width
    int open = -1, close = -1;
    for (int i = at; i >= 0 && open < 0; --i)
        if (text[i] == '(' || text[i] == (juce::juce_wchar) 0xff08)
            open = i;
    for (int i = at; i < text.length() && close < 0; ++i)
        if (text[i] == ')' || text[i] == (juce::juce_wchar) 0xff09)
            close = i;
    if (open < 0 || close < 0)
        return text.replace ("Ctrl+M", "MIDI").replace ("Strg+M", "MIDI").replace (macKey, "MIDI");
    return (text.substring (0, open).trimEnd() + text.substring (close + 1)).trimEnd();
}

bool installMacKeyMonitor()
{
#if JUCE_MAC
    if (! macMonitorOn)
        macMonitorOn = macInstallMonitor();
#endif
    return macMonitorOn;
}

bool macKeyMonitorInstalled() noexcept
{
    return macMonitorOn;
}
} // namespace lynx::oskeysui
