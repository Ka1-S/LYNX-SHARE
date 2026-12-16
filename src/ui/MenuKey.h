#pragma once

// round 190yv (K-a11yKeyboard 4d044a): the keyboard's context-menu keys. Shift+F10 and the Menu key (Windows' Apps key,
// X11's Menu) open the context menu of the focused or selected object, as a right-click on it would, placed at it (the
// selected item's centre, else the component's centre). Without them every context menu needed a mouse.
//
// How the keys arrive (JUCE 8): Shift+F10 is an ordinary KeyPress (keyPressed). The Menu key is not: JUCE's Windows peer
// (VK_APPS, juce_Windowing_windows.cpp doKeyDown) and its X11 peer (XK_Menu, juce_XWindowSystem_linux.cpp, a keysym that
// is neither a character nor in its key list) only report it as a key state change, so a keyStateChanged asks
// appsKeyWentDown(). macOS keyboards have no Menu key; Shift+F10 (fn+Shift+F10) works there too.
//
// Who opens what (openFor):
//  0. a focused text box: its own Cut / Copy / Paste menu, at the caret (also inside an editor that has a menu);
//  1. a component that implements ContextMenuTarget (the Channel rack, Piano roll, Browser, Tracker) opens its own menu for
//     its selection; menukey::place() puts that menu at the item (its Options get the item's screen area). A target that
//     has nothing to open says so (false) and nothing else happens;
//  2. otherwise a right-click (popup-menu modifiers) is synthesised on the focused component, through its mouseDown /
//     mouseUp: at a ListBox's or TreeView's selected row, else at its centre. Never on a window's root component, and never
//     inside a component marked noSyntheticClick (an editor where a right-click erases or draws: the Piano roll, the Event
//     editor, FL's Playlist).
// Message thread only.

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace lynx::ui
{
// An editor that opens its context menu for its selection from the keyboard. True when a menu opened.
struct ContextMenuTarget
{
    virtual ~ContextMenuTarget() = default;
    virtual bool openContextMenuFromKeyboard() = 0;
    // round 190zg-b (K-a11yKeyboard 8571de): the menu openContextMenuFromKeyboard opens, built but not shown, for the command
    // palette: its items run the same code as when picked from the menu. `title` names what it is for ("Channel: Kick").
    // An empty menu when nothing is selected.
    virtual juce::PopupMenu contextMenuForPalette (juce::String& title)
    {
        title = {};
        return {};
    }
    // round 190zp-c (8571de, extended): the panel's other right-click menus that apply to what is selected now (a Playlist
    // track's header menu, the ruler at the playhead, a Mixer slot's menu), each with its title; none by default
    virtual void moreContextMenusForPalette (std::vector<std::pair<juce::String, juce::PopupMenu>>& menus) { juce::ignoreUnused (menus); }
};

namespace menukey
{
// A component property: never synthesise a right-click inside this component (its right-click edits: erases notes, draws)
inline constexpr const char* noSyntheticClick = "lynxNoMenuKeyClick";
inline void refuseSyntheticClick (juce::Component& c) { c.getProperties().set (noSyntheticClick, true); }

// The Menu key's code as JUCE's peers write their keys (0 where there is none): Windows VK_APPS (0x5D) and X11 XK_Menu
// (0xff67, whose low byte JUCE keeps), each with the platform's extended-key flag, the bits F1Key has above its low byte
inline int appsKeyCode() noexcept
{
   #if JUCE_WINDOWS
    return 0x5D | (juce::KeyPress::F1Key & ~0xff);
   #elif defined (JUCE_LINUX) || defined (JUCE_BSD)
    return 0x67 | (juce::KeyPress::F1Key & ~0xff);
   #else
    return 0;
   #endif
}

// Shift+F10 (no Ctrl / Alt / Cmd), or the Menu key if a platform ever hands it over as a key press
inline bool isMenuKey (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (key.getKeyCode() == juce::KeyPress::F10Key && mods.isShiftDown() && ! mods.isCtrlDown() && ! mods.isAltDown() && ! mods.isCommandDown())
        return true;
    const auto apps = appsKeyCode();
    return apps != 0 && key.getKeyCode() == apps;
}

// For keyStateChanged: true once when the Menu key went down since the last call (a held key auto-repeats nothing)
inline bool appsKeyWentDown()
{
    static bool wasDown = false;
    const auto code = appsKeyCode();
    const auto down = code != 0 && juce::KeyPress::isKeyCurrentlyDown (code);
    const auto went = down && ! wasDown;
    wasDown = down;
    return went;
}

// Where a menu opened from the keyboard goes (screen coordinates), while openFor runs; none for a mouse's menu
inline std::optional<juce::Rectangle<int>>& anchorArea()
{
    static std::optional<juce::Rectangle<int>> area;
    return area;
}
struct ScopedAnchor
{
    explicit ScopedAnchor (juce::Rectangle<int> screenArea) : previous (anchorArea()) { anchorArea() = screenArea; }
    ~ScopedAnchor() { anchorArea() = previous; }
    ScopedAnchor (const ScopedAnchor&) = delete;
    ScopedAnchor& operator= (const ScopedAnchor&) = delete;
    std::optional<juce::Rectangle<int>> previous;
};
inline bool fromKeyboard() { return anchorArea().has_value(); }
// A menu's Options: at the keyboard's anchor while one is set (else as given: at the mouse, at the button...)
inline juce::PopupMenu::Options place (juce::PopupMenu::Options options)
{
    if (const auto& area = anchorArea())
        return options.withTargetScreenArea (*area);
    return options;
}

// `area` (in c's coordinates) cut to the part of c on screen, inside every parent (a viewport's view); empty when hidden
inline juce::Rectangle<int> visiblePart (const juce::Component& c, juce::Rectangle<int> area)
{
    auto r = area.getIntersection (c.getLocalBounds());
    for (auto* p = c.getParentComponent(); p != nullptr && ! r.isEmpty(); p = p->getParentComponent())
        r = r.getIntersection (c.getLocalArea (p, p->getLocalBounds()));
    return r;
}

// An item's screen area for ScopedAnchor: its visible part (or the visible middle of c when the item is out of view); a
// large item (a selection of notes) gives its centre
inline juce::Rectangle<int> anchorFor (const juce::Component& c, juce::Rectangle<int> item)
{
    auto r = visiblePart (c, item);
    if (r.isEmpty())
        r = visiblePart (c, c.getLocalBounds()).withSizeKeepingCentre (1, 1);
    if (r.getWidth() > 400 || r.getHeight() > 120)
        r = r.withSizeKeepingCentre (1, 1);
    return c.localAreaToGlobal (r);
}

inline bool insideRefused (const juce::Component* c)
{
    for (auto* p = c; p != nullptr; p = p->getParentComponent())
        if ((bool) p->getProperties().getWithDefault (noSyntheticClick, false))
            return true;
    return false;
}

// A popup-menu right-click at `local` (c's coordinates) on the component there, mouseDown then mouseUp. The modifiers:
// the right button, which every platform's popupMenuClickModifier holds (isPopupMenu() is true; macOS's adds Control,
// left out so FL's Ctrl role, ⌘ or Control, does not read the click as Ctrl+right-click). False when refused.
inline bool rightClick (juce::Component& c, juce::Point<int> local)
{
    auto* target = c.getComponentAt (local);
    if (target == nullptr)
        target = &c;
    if (insideRefused (target))
        return false;
    const auto at = target->getLocalPoint (&c, local).toFloat();
    const juce::ModifierKeys mods (juce::ModifierKeys::rightButtonModifier);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, mods, juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f,
                              0.0f, target, target, now, at, now, 1, false);
    juce::Component::SafePointer<juce::Component> safe (target);
    target->mouseDown (e);
    if (safe != nullptr)
        safe->mouseUp (e);
    return true;
}

// The point of a list's or tree's selected row in c (scrolled into view first); none when c is neither or has none
inline std::optional<juce::Point<int>> selectedRowPoint (juce::Component& c)
{
    for (auto* p = &c; p != nullptr; p = p->getParentComponent())
    {
        if (auto* list = dynamic_cast<juce::ListBox*> (p))
        {
            const auto row = list->getSelectedRow();
            if (row < 0)
                return std::nullopt;
            list->scrollToEnsureRowIsOnscreen (row);
            return c.getLocalPoint (list, list->getRowPosition (row, true).getCentre());
        }
        if (auto* tree = dynamic_cast<juce::TreeView*> (p))
        {
            auto* item = tree->getNumSelectedItems() > 0 ? tree->getSelectedItem (0) : nullptr;
            if (item == nullptr)
                return std::nullopt;
            tree->scrollToKeepItemVisible (item);
            return c.getLocalPoint (tree, item->getItemPosition (true).getCentre());
        }
    }
    return std::nullopt;
}

// Opens the context menu of `c` (the focused component) as the comment at the top says. True when one opened (or a
// right-click went to it).
inline bool openFor (juce::Component* c)
{
    if (c == nullptr || ! c->isShowing())
        return false;
    // a text box keeps its own menu (Cut / Copy / Paste...) even inside an editor that has one: at its caret
    if (auto* text = dynamic_cast<juce::TextEditor*> (c); text != nullptr && ! insideRefused (c))
    {
        const auto caret = text->getCaretRectangle().getCentre();
        const ScopedAnchor anchor (c->localAreaToGlobal (juce::Rectangle<int> (caret.x, caret.y, 1, 1)));
        return rightClick (*c, caret);
    }
    for (auto* p = c; p != nullptr; p = p->getParentComponent())
        if (auto* target = dynamic_cast<ContextMenuTarget*> (p))
            return target->openContextMenuFromKeyboard();
    // a window's root (the main window's content, a dialog's) is no object: a click in its middle would land on whatever
    // panel is there
    auto* parent = c->getParentComponent();
    if (parent == nullptr || parent == c->getTopLevelComponent() || ! c->isEnabled() || insideRefused (c))
        return false;
    const auto point = selectedRowPoint (*c).value_or (c->getLocalBounds().getCentre());
    const ScopedAnchor anchor (c->localAreaToGlobal (juce::Rectangle<int> (point.x, point.y, 1, 1)));
    return rightClick (*c, point);
}

// The keys' handler: the focused component; `panel` (the main window's focused panel) when the keyboard focus is on none
// or on one of its parents (the main window keeps the keys while its panels show)
inline bool openForFocused (juce::Component* panel = nullptr)
{
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    if (panel != nullptr && panel->isShowing() && (focused == nullptr || focused->isParentOf (panel)))
        focused = panel;
    return openFor (focused);
}
} // namespace menukey

using menukey::isMenuKey;

// round 190yv (K-a11yKeyboard 7b2d68): accessors for a focus-order self-test. JUCE's Tab order of `root`'s keyboard-focusable
// components (its KeyboardFocusTraverser: explicit focus orders first, then top-to-bottom, left-to-right), each by its
// component ID, else its name, else its accessible title, else "?<index>"
namespace focusorder
{
inline juce::String nameOf (const juce::Component& c, int index)
{
    if (c.getComponentID().isNotEmpty())
        return c.getComponentID();
    if (c.getName().isNotEmpty())
        return c.getName();
    if (c.getTitle().isNotEmpty())
        return c.getTitle();
    return "?" + juce::String (index);
}

inline std::vector<juce::Component*> orderForCheck (juce::Component& root)
{
    if (auto traverser = root.createKeyboardFocusTraverser())
        return traverser->getAllComponents (&root);
    return {};
}

inline juce::StringArray namesForCheck (juce::Component& root)
{
    juce::StringArray names;
    int index = 0;
    for (auto* c : orderForCheck (root))
        names.add (nameOf (*c, index++));
    return names;
}

// The real walk: focuses the first component of the order, then presses Tab `steps` times (moveKeyboardFocusToSibling),
// naming the focused component after each step ("" when the focus left `root`). Needs `root` on screen.
inline juce::StringArray tabWalkForCheck (juce::Component& root, int steps)
{
    juce::StringArray names;
    const auto order = orderForCheck (root);
    if (order.empty())
        return names;
    order.front()->grabKeyboardFocus();
    for (int i = 0; i < steps; ++i)
    {
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        if (focused == nullptr || ! root.isParentOf (focused))
        {
            names.add ({});
            break;
        }
        const auto at = std::find (order.begin(), order.end(), focused);
        names.add (nameOf (*focused, at != order.end() ? (int) (at - order.begin()) : -1));
        focused->moveKeyboardFocusToSibling (true);
    }
    return names;
}
} // namespace focusorder
} // namespace lynx::ui
