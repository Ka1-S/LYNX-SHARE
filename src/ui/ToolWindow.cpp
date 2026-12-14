#include "core/EscClose.h"
#include "ui/ToolWindow.h"

#include "platform/Paths.h"
#include "ui/Theme.h"
#include "ui/WindowHints.h"
#include "ui/WindowOwner.h"

#include <map>

namespace lynx
{
namespace
{
// round 190wt: where each kind of tool window was last closed (kind = the key up to its first ':')
juce::String placeKind (const juce::String& key) { return key.upToFirstOccurrenceOf (":", false, false); }
juce::File placesFile() { return platform::settingsFile ("window-places.txt"); }
std::map<juce::String, juce::Rectangle<int>>& places()
{
    static std::map<juce::String, juce::Rectangle<int>> map;
    static bool read = false;
    if (! read)
    {
        read = true;
        juce::StringArray lines;
        lines.addLines (placesFile().loadFileAsString());
        for (const auto& line : lines)
        {
            juce::StringArray parts;
            parts.addTokens (line, "\t", "");
            if (parts.size() == 5 && parts[0].isNotEmpty())
                map[parts[0]] = { parts[1].getIntValue(), parts[2].getIntValue(), parts[3].getIntValue(), parts[4].getIntValue() };
        }
    }
    return map;
}
void writePlaces()
{
    juce::StringArray lines;
    for (const auto& [kind, r] : places())
        lines.add (kind + "\t" + juce::String (r.getX()) + "\t" + juce::String (r.getY()) + "\t" + juce::String (r.getWidth()) + "\t" + juce::String (r.getHeight()));
    if (lines.isEmpty())
        placesFile().deleteFile();
    else
        placesFile().replaceWithText (lines.joinIntoString ("\n") + "\n");
}
void rememberPlace (const juce::String& key, juce::Rectangle<int> bounds)
{
    if (key.isEmpty() || bounds.isEmpty())
        return;
    auto& map = places();
    const auto it = map.find (placeKind (key));
    if (it != map.end() ? it->second == bounds : map.size() >= 400) // (a cap: Patcher node windows have a kind each)
        return;
    map[placeKind (key)] = bounds;
    writePlaces();
}

// the guard of a tool window's content (the content itself, or what its scrolling wrapper shows)
CloseGuard* guardOf (juce::Component* content)
{
    if (auto* guard = dynamic_cast<CloseGuard*> (content))
        return guard;
    if (auto* viewport = dynamic_cast<juce::Viewport*> (content))
        return dynamic_cast<CloseGuard*> (viewport->getViewedComponent());
    return nullptr;
}
std::uint64_t windowsStamp = 0; // (round 190xm: toolWindowsStamp)

class ToolWindow final : public juce::DocumentWindow
{
public:
    ToolWindow (const juce::String& title, const juce::String& k)
        : juce::DocumentWindow (title, theme::colour::bg2, juce::DocumentWindow::closeButton, windowhints::addToDesktopNow), key (k)
    {
        setUsingNativeTitleBar (true);
        all().add (this);
        ++windowsStamp;
    }

    ~ToolWindow() override
    {
        all().removeFirstMatchingValue (this);
        ++windowsStamp;
    }

    void closeButtonPressed() override { requestClose(); }

    // round 190wt: the content's guard first (the audio editor asks about unsent edits)
    void requestClose()
    {
        auto* guard = guardOf (getContentComponent());
        if (guard == nullptr
            || ! guard->askBeforeClose ([safe = juce::Component::SafePointer<ToolWindow> (this)] {
                   if (safe != nullptr)
                       safe->closeSoon();
               }))
            closeSoon();
    }

    // #244 follow-up (hotfix 0.1.31.2, round 190ra; Linux COSMIC / Wayland): a window manager that activates the new window
    // only after openToolWindow returned (XWayland under a Wayland compositor) left the caret out of the search box: the
    // early requests found the window not focused yet, and on its activation JUCE gave the focus to the window itself
    // (nothing inside had had it), so typing went nowhere. When the window itself gets the focus, or becomes the active
    // window with nothing of it focused, the marked box takes it.
    void focusGained (FocusChangeType) override { focusMarkedSoon(); }
    void activeWindowStatusChanged() override
    {
        juce::DocumentWindow::activeWindowStatusChanged();
        if (! isActiveWindow())
            return;
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        if (focused == nullptr || focused == this || ! isParentOf (focused))
            focusMarkedSoon();
    }
    void focusMarkedSoon()
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ToolWindow> (this)] {
            if (safe == nullptr || ! safe->isShowing())
                return;
            auto* focused = juce::Component::getCurrentlyFocusedComponent();
            if (focused != nullptr && focused != safe.getComponent() && safe->isParentOf (focused))
                return; // (something of the window has it: the user's choice)
            if (auto* target = focusOnOpenTarget (*safe); target != nullptr && target->isShowing())
                target->grabKeyboardFocus();
        });
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey && escclose::enabled()) // (issue #217: the switch keeps it open)
        {
            requestClose();
            return true;
        }
        return juce::DocumentWindow::keyPressed (k);
    }

    void closeSoon()
    {
        // round 170h: hiding the active window let Windows activate another program (seen: the terminal), so after
        // File › New › Create, Esc or a note tool's Accept the shortcuts and Space did nothing until a click in LYNX.
        // The main window takes the activation first, as a closing plugin window does (round 165q).
        if (isActiveWindow())
            activateMainWindow();
        if (isVisible() && ! isMinimised() && ! isFullScreen())
            rememberPlace (key, getBounds()); // (round 190wt: it reopens here)
        setVisible (false);
        ++windowsStamp;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (this)] { delete safe.getComponent(); });
    }

    static juce::Array<ToolWindow*>& all()
    {
        static juce::Array<ToolWindow*> windows;
        return windows;
    }

    juce::String key;
};
constexpr const char* focusMark = "lynxFocusOnOpen";

// gives the marked component the focus unless it has it already (false: nothing marked or not showing)
bool focusMarked (juce::Component& root)
{
    auto* target = focusOnOpenTarget (root);
    if (target == nullptr || ! target->isShowing())
        return false;
    if (! target->hasKeyboardFocus (false))
        target->grabKeyboardFocus();
    return true;
}
} // namespace

void focusOnOpen (juce::Component& c)
{
    c.getProperties().set (focusMark, true);
    c.setWantsKeyboardFocus (true);
}

juce::Component* focusOnOpenTarget (juce::Component& root)
{
    if (root.getProperties().contains (focusMark))
        return &root;
    for (auto* child : root.getChildren())
        if (auto* found = focusOnOpenTarget (*child))
            return found;
    return nullptr;
}

juce::DocumentWindow* openToolWindow (std::unique_ptr<juce::Component> content, const juce::String& title, const juce::String& key, bool resizable, bool show)
{
    // (issue #179 audit: the old window goes away after this call, not during it. Its shortcut can arrive from inside the
    // old window itself (the Tempo tapper's key pressed in the Tempo tapper), and deleting it there freed the window
    // whose key handler was still running.)
    if (key.isNotEmpty())
        if (auto* old = dynamic_cast<ToolWindow*> (findToolWindow (key)))
            old->closeSoon();

    auto* window = new ToolWindow (title, key);
    window->setContentOwned (fitContentToScreen (std::move (content)).release(), true); // (scrolls when taller than the screen)
    window->setResizable (resizable, false);
    if (resizable)
        window->setResizeLimits (juce::jmax (320, window->getWidth() / 3), juce::jmax (200, window->getHeight() / 3), 8192, 8192);

    if (auto* main = juce::TopLevelWindow::getActiveTopLevelWindow())
        window->setCentrePosition (main->getScreenBounds().getCentre());
    else
        window->centreWithSize (window->getWidth(), window->getHeight());
    // round 190wt: where the last window of its kind was (FL reopens its windows where they were), when that is still on a
    // screen; a resizable one at that size too
    if (const auto place = rememberedToolWindowPlace (key); ! place.isEmpty())
    {
        auto wanted = resizable ? place : place.withSize (window->getWidth(), window->getHeight());
        const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (wanted);
        if (display != nullptr && display->userArea.intersects (wanted.withHeight (juce::jmin (wanted.getHeight(), 40))))
            window->setBounds (wanted.constrainedWithin (display->userArea));
    }

    windowhints::prepare (*window); // (round 190xm, issues #487 / #499: hints and place before it is shown)
    if (show) // PR #509 (FKHR26): false = the caller docks it with dockOrKeepAbove (window, true), which shows it once, in place
    {
        window->setVisible (true);
        keepAboveMainWindow (*window);
        window->toFront (true);
    }
    // issue #244: a window with a search box opens with the caret in it (the "Find an effect" and "Manage shortcuts"
    // windows did not: the content was added before the window showed, so its own focus request found it hidden)
    if (focusMarked (*window))
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (window)] {
            if (safe != nullptr && safe->isShowing())
                focusMarked (*safe);
        });
    return window;
}

void requestCloseToolWindowOf (juce::Component& content)
{
    if (auto* window = content.findParentComponentOfClass<ToolWindow>())
        window->requestClose();
}

juce::Rectangle<int> rememberedToolWindowPlace (const juce::String& key)
{
    if (key.isEmpty())
        return {};
    const auto& map = places();
    const auto it = map.find (placeKind (key));
    return it != map.end() ? it->second : juce::Rectangle<int>();
}

void forgetToolWindowPlace (const juce::String& key)
{
    auto& map = places();
    if (map.erase (placeKind (key)) > 0)
        writePlaces();
}

void closeToolWindowOf (juce::Component& content)
{
    if (auto* window = content.findParentComponentOfClass<ToolWindow>())
        window->closeSoon();
}

void closeAllToolWindows()
{
    while (! ToolWindow::all().isEmpty())
        delete ToolWindow::all().getLast();
}

juce::DocumentWindow* findToolWindow (const juce::String& key)
{
    for (auto* w : ToolWindow::all())
        if (w->key == key && w->isVisible())
            return w;
    return nullptr;
}

bool closeToolWindow (const juce::String& key)
{
    if (auto* w = dynamic_cast<ToolWindow*> (findToolWindow (key)))
    {
        w->closeSoon();
        return true;
    }
    return false;
}

std::uint64_t toolWindowsStamp() noexcept { return windowsStamp; }
} // namespace lynx
