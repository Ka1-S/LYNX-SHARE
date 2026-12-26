#include "ui/Workspace.h"
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "core/ViewExtras.h" // round 190so (#305)
#include "core/KeyMap.h" // round 190uk (the Browser key of the empty-desktop line)
#include "engine/SafeWrite.h"
#include "ui/HowTo.h" // round 190qx
#include "ui/Motion.h"
#include "ui/TextCache.h"
#include "ui/ReusedPaths.h" // round 190yn (the panel frame's edge)
#include "ui/ThemeSettings.h"

#include "engine/PluginHost.h"
#include "ui/EditorTools.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/NativeChild.h"
#include "ui/Theme.h"
#include "ui/ValueControl.h"
#include "ui/WindowOwner.h"

#include <algorithm>
#include <vector>
#include "core/DockStack.h"

namespace lynx
{
namespace
{
// a child window's alpha switches its drawing surface (Direct2D: opaque swap chain <-> layered bitmap, each made new)
#if JUCE_WINDOWS
constexpr bool nativeAlphaFlashes = true;
#else
constexpr bool nativeAlphaFlashes = false;
#endif
} // namespace

using workspace::Panel;

namespace
{
constexpr int edge = 4; // frame border that resizes the panel

juce::Rectangle<int> toJuce (const workspace::Rect& r)
{
    return { r.x, r.y, r.w, r.h };
}

workspace::Rect toRect (juce::Rectangle<int> r)
{
    return { r.getX(), r.getY(), r.getWidth(), r.getHeight() };
}

juce::File stateFile()
{
    return PluginHost::settingsFolder().getChildFile ("workspace.txt");
}
} // namespace

// --- a panel: title strip + content ------------------------------------------------------------

class PanelFrame final : public juce::Component,
                         public ui::HintSource
{
public:
    PanelFrame (Workspace& w, Panel p) : owner (w), panel (p)
    {
        for (auto* b : { &menuButton, &dockButton, &maximiseButton, &closeButton })
        {
            b->setFlat (true);
            b->setIconSizing (0.62f, 14.0f); // fine glyphs, like the toolbar
            b->setWantsKeyboardFocus (false);
            b->setMouseClickGrabsKeyboardFocus (false);
            addAndMakeVisible (b);
        }

        addAndMakeVisible (titleLabel);
        menuButton.onClick = [this] { showMenu(); };
        menuButton.setTooltip (tr ("Window options: detach, maximize, close and this panel's own settings"));
        dockButton.onClick = [this] { owner.setDetached (panel, false); };
        dockButton.setTooltip (tr ("Dock the panel back into the main window"));
        maximiseButton.onClick = [this] { owner.toggleMaximised (panel); };
        closeButton.onClick = [this] { owner.hide (panel); };
        closeButton.setTooltip (tr ("Close the panel (its F-key shows it again)"));
        ui::setQuickTip (menuButton, tr ("Window options"));
        ui::setQuickTip (dockButton, tr ("Dock"));
        ui::setQuickTip (closeButton, tr ("Close"));
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        // paints every pixel: the panels it covers (a maximised Mixer over the Playlist, a floating Piano roll)
        // are not painted under it (round 151: the hidden Playlist cost 13-19 ms a frame behind the Mixer)
        setOpaque (true);
        refreshButtons();
    }

    ~PanelFrame() override
    {
        if (content != nullptr)
            content->removeMouseListener (this);
    }

    void releaseContent()
    {
        if (content != nullptr)
            content->removeMouseListener (this);
        content = nullptr;
        sharer = nullptr;
    }

    void setContent (juce::Component& c, const juce::String& t, Icon i)
    {
        content = &c;
        sharer = dynamic_cast<SharesTitleBar*> (&c);
        title = t;
        icon = i;
        addAndMakeVisible (c);
        c.addMouseListener (this, true); // a click anywhere in the panel activates it
        raiseTitleBar();
        resized();
    }

    void setTitle (const juce::String& t)
    {
        if (title != t)
        {
            title = t;
            resized();
            titleLabel.repaint();
        }
    }

    void setTitleTooltip (const juce::String& t) { titleTooltip = t; }

    void setAccessory (juce::Component* c, int width)
    {
        if (accessory != nullptr)
            removeChildComponent (accessory);

        accessory = c;
        accessoryWidth = width;

        if (accessory != nullptr)
            addAndMakeVisible (accessory);

        raiseTitleBar();
        resized();
    }

    void setFocused (bool f)
    {
        if (focused != f)
        {
            focused = f;
            repaint();
            titleLabel.repaint();
        }
    }

    void refreshButtons()
    {
        const auto detached = owner.isDetached (panel);
        dockButton.setVisible (detached);
        // issue #192: a docked Browser takes its side of the main window, as FL's: nothing to maximize
        maximiseButton.setVisible (! detached && ! owner.isBrowserDockedPanel (panel));
        maximiseButton.setIcon (owner.isMaximised (panel) ? Icon::restore : Icon::maximise);
        maximiseButton.setTooltip (owner.isMaximised (panel) ? tr ("Restore the panel size (double-click the title)")
                                                              : tr ("Maximize the panel (double-click the title)"));
        ui::setQuickTip (maximiseButton, owner.isMaximised (panel) ? tr ("Restore") : tr ("Maximize"));
        resized();
    }

    void showMenu()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (title);

        if (owner.onPanelMenu)
        {
            juce::PopupMenu own;
            owner.onPanelMenu (panel, own);

            if (own.getNumItems() > 0)
            {
                for (juce::PopupMenu::MenuItemIterator it (own); it.next();)
                    menu.addItem (it.getItem());
                menu.addSeparator();
            }
        }

        const auto detached = owner.isDetached (panel);
        if (panel == Panel::browser) // issue #192: FL's two dock sites (its Browser docks by a drag of its title, as here too)
        {
            const auto side = owner.getBrowserDock();
            menu.addItem (tr ("Docked left"), true, ! detached && side == workspace::Dock::left, [this] { owner.dockBrowser (workspace::Dock::left); });
            menu.addItem (tr ("Docked right"), true, ! detached && side == workspace::Dock::right, [this] { owner.dockBrowser (workspace::Dock::right); });
        }
        menu.addItem (tr ("Detached (own window)"), true, detached, [this, detached] { owner.setDetached (panel, ! detached); });
        if (! owner.isBrowserDockedPanel (panel))
            menu.addItem (tr ("Maximized"), ! detached, owner.isMaximised (panel), [this] { owner.toggleMaximised (panel); });
        menu.addItem (tr ("Close"), [this] { owner.hide (panel); });
        // round 190qx (the owner's "make the options easy"): a short guide to this window and its Learn tutorial
        {
            const howto::Window guides[] = { howto::Window::playlist, howto::Window::channelRack, howto::Window::pianoRoll, howto::Window::mixer,
                                             howto::Window::browser };
            howto::addMenuItem (menu, owner.howToFor ? owner.howToFor (panel) : guides[juce::jlimit (0, workspace::panelCount - 1, (int) panel)], this);
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton));
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.fillAll (colour::bg2);
        auto strip = getLocalBounds().removeFromTop (Workspace::titleHeight);
        g.setColour (colour::bg3);
        g.fillRect (strip);
        g.setColour (colour::border);
        g.fillRect (strip.removeFromBottom (1));
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        using namespace theme;

        if (focused) // the focused panel gets the accent along its title
        {
            g.setColour (colour::accent);
            g.fillRect (0, 0, getWidth(), 2);
        }

        if (! owner.isDetached (panel))
        {
            g.setColour (focused ? colour::borderStrong.brighter (0.15f) : colour::borderStrong);
            ui::paths::drawRect (g, getLocalBounds(), 1); // (round 190yn: four rectangles, not an edge table of the whole panel)
        }
    }

    std::vector<juce::Rectangle<int>> titleButtons (const juce::Component& in) const // (round 192e, for the check)
    {
        std::vector<juce::Rectangle<int>> all;
        for (const juce::Component* b : std::initializer_list<const juce::Component*> { &dockButton, &maximiseButton, &closeButton })
            if (b->isVisible() && ! b->getBounds().isEmpty())
                all.push_back (in.getLocalArea (this, b->getBounds()));
        return all;
    }

    // the width the menu button and the title take at the left of the title bar
    int titleWidth() const
    {
        const auto text = juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (theme::font (theme::type::body, true)), title));
        return 4 + menuSize + 6 + text + 12 + (accessory != nullptr ? accessoryWidth + 8 : 0);
    }

    void resized() override
    {
        auto strip = getLocalBounds().removeFromTop (Workspace::titleHeight).reduced (4, 3);
        const auto buttonsRight = strip.getRight();
        closeButton.setBounds (strip.removeFromRight (strip.getHeight()));
        strip.removeFromRight (2);

        if (maximiseButton.isVisible())
        {
            maximiseButton.setBounds (strip.removeFromRight (strip.getHeight()));
            strip.removeFromRight (2);
        }

        if (dockButton.isVisible())
            dockButton.setBounds (strip.removeFromRight (strip.getHeight()));

        const auto rightInset = getWidth() - (strip.getRight() - 4);
        juce::ignoreUnused (buttonsRight);

        menuButton.setBounds (4, 3, menuSize, Workspace::titleHeight - 6);
        // #229 (round 190nq): a narrow panel first drops its caption, as FL's Channel rack does, then gives the title tools
        // only the room left before the buttons (they hide what doesn't fit) instead of running under them
        // (round 192e: beside title tools the editor's own toolbar keeps the room of its "More tools" button)
        const auto toolsEnd = strip.getRight() - (accessory != nullptr && sharer != nullptr ? 52 : 0);
        const auto fullLabel = titleWidth() - (accessory != nullptr ? accessoryWidth + 8 : 0);
        const auto labelWidth = workspace::titleCaptionFits (fullLabel, accessory != nullptr ? accessoryWidth : 0, toolsEnd)
                                    ? fullLabel : 4 + menuSize + 6;
        titleLabel.setBounds (0, 0, labelWidth, Workspace::titleHeight - 1);

        if (accessory != nullptr)
            accessory->setBounds (labelWidth, 1, workspace::titleToolsRoom (labelWidth, accessoryWidth, toolsEnd), Workspace::titleHeight - 2);

        if (content != nullptr)
        {
            const auto inset = owner.isDetached (panel) || owner.isMaximised (panel) ? 0 : edge;

            if (sharer != nullptr)
            {
                // the editor's toolbar runs along the title row, between the title and the buttons
                content->setBounds (getLocalBounds().withTrimmedTop (1).reduced (inset, 0).withTrimmedBottom (inset));
                // (round 192e: from where the title tools really end, when the caption or some of their room went)
                const auto left = accessory != nullptr ? accessory->getRight() + 8 : titleWidth();
                sharer->setTitleBarInsets (juce::jmax (0, left - inset), juce::jmax (0, rightInset - inset));
            }
            else
                content->setBounds (getLocalBounds().withTrimmedTop (Workspace::titleHeight).reduced (inset, 0).withTrimmedBottom (inset));
        }
    }

    // --- mouse: activation, title drag, edge resize -----------------------------------------------

    int edgesAt (juce::Point<int> p) const
    {
        if (owner.isDetached (panel) || owner.isMaximised (panel))
            return 0;

        if (owner.isBrowserDockedPanel (panel)) // issue #192: its inner edge only (the width of its column)
        {
            if (owner.getBrowserDock() == workspace::Dock::left)
                return p.x >= getWidth() - edge ? (int) workspace::right : 0;
            return p.x < edge ? (int) workspace::left : 0;
        }

        int edges = 0;
        if (p.x < edge)
            edges |= workspace::left;
        if (p.x >= getWidth() - edge)
            edges |= workspace::right;
        if (p.y >= getHeight() - edge)
            edges |= workspace::bottom;
        if (p.y < 3)
            edges |= workspace::top;
        return edges;
    }

    // True for a press on the title bar: the frame's own strip, or (for an editor sharing it) the bare
    // background of the editor's toolbar row.
    bool isOnTitleBar (const juce::MouseEvent& e)
    {
        if (e.eventComponent == this || e.eventComponent == &titleLabel)
            return e.getEventRelativeTo (this).y < Workspace::titleHeight;

        if (sharer == nullptr || content == nullptr || e.eventComponent == nullptr)
            return false;

        // the editor itself (not one of its controls)
        const auto bare = e.eventComponent == content || dynamic_cast<SharesTitleBar*> (e.eventComponent) != nullptr;
        return bare && e.getEventRelativeTo (this).y < Workspace::titleHeight;
    }

    // round 190mv (DF-107): the floating Browser's Auto-hide follows the mouse in and out of the whole frame
    void mouseEnter (const juce::MouseEvent&) override
    {
        if (panel == Panel::browser)
            owner.browserHovered (true);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (panel == Panel::browser)
            owner.browserHovered (false);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this)
            return;

        const auto edges = edgesAt (e.getPosition());
        using C = juce::MouseCursor;
        const auto horizontal = (edges & (workspace::left | workspace::right)) != 0;
        const auto vertical = (edges & (workspace::top | workspace::bottom)) != 0;

        if (horizontal && vertical)
            setMouseCursor ((edges & workspace::left) != 0 ? ((edges & workspace::top) ? C::TopLeftCornerResizeCursor : C::BottomLeftCornerResizeCursor)
                                                           : ((edges & workspace::top) ? C::TopRightCornerResizeCursor : C::BottomRightCornerResizeCursor));
        else if (horizontal)
            setMouseCursor (C::LeftRightResizeCursor);
        else if (vertical)
            setMouseCursor (C::UpDownResizeCursor);
        else
            setMouseCursor (C::NormalCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.activate (panel);
        keepPressRaisedEditorsInFront (e); // (issue #191: a window this press opened stays in front of the panel)
        dragging = false;
        const auto onTitle = isOnTitleBar (e);

        if (e.eventComponent != this && ! onTitle)
            return;

        if (e.mods.isPopupMenu() && onTitle)
        {
            if (owner.onTitleRightClick)
                owner.onTitleRightClick (panel, e);
            return;
        }

        dragEdges = e.eventComponent == this ? edgesAt (e.getPosition()) : 0;
        dragging = dragEdges != 0 || (onTitle && ! owner.isDetached (panel) && ! owner.isMaximised (panel));
        startBounds = owner.frameBounds (*this); // (the desktop's coordinates: the frame may be a native child, issue #116)
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging || (getParentComponent() == nullptr && ! nativechild::isAttached (*this)))
            return;

        // in JUCE's screen coordinates, which are the desktop's too (a native child frame has no parent component)
        const auto delta = e.getScreenPosition() - e.getMouseDownScreenPosition();
        auto r = startBounds;

        if (dragEdges == 0)
            r = r.translated (delta.x, delta.y);
        else
        {
            if (dragEdges & workspace::left)
                r.setLeft (juce::jmin (r.getRight() - workspace::minWidth, r.getX() + delta.x));
            if (dragEdges & workspace::right)
                r.setRight (juce::jmax (r.getX() + workspace::minWidth, r.getRight() + delta.x));
            if (dragEdges & workspace::top)
                r.setTop (juce::jmin (r.getBottom() - workspace::minHeight, r.getY() + delta.y));
            if (dragEdges & workspace::bottom)
                r.setBottom (juce::jmax (r.getY() + workspace::minHeight, r.getBottom() + delta.y));
        }

        // keep the title strip reachable
        const auto parent = owner.getLocalBounds();
        r.setY (juce::jlimit (0, juce::jmax (0, parent.getHeight() - Workspace::titleHeight), r.getY()));

        if (panel == Panel::browser && dragEdges != 0 && owner.isBrowserDockedPanel (panel))
        {
            // issue #192: the docked column's width, as the layout keeps it (full height, at its edge); the maximized
            // panels and the others follow at once, as FL's desktop does
            owner.frameMoved (panel, owner.dockedBrowserBoundsForWidth (r.getWidth()));
            return;
        }
        if (panel == Panel::browser && dragEdges == 0 && (owner.isBrowserDockedPanel (panel) || owner.getBrowserDock() == workspace::Dock::none))
        {
            // the title: the Browser docks at the side it is let go on (mouseUp); off the main window it detaches into its
            // own window there (FL: "drop it anywhere on the screen"). It stays put meanwhile (the panels in front of it are
            // native windows on Windows, a moving Browser would go under them): the hint bar says where it will go.
            const auto inside = owner.getScreenBounds().contains (e.getScreenPosition());
            const auto right = owner.getLocalPoint (nullptr, e.getScreenPosition()).x >= owner.getWidth() / 2;
            ui::postHint ({ ! inside ? tr ("Detached (own window)") : right ? tr ("Docked right") : tr ("Docked left"), {} });
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            return;
        }

        if (! e.mods.isAltDown()) // Alt: no snapping
        {
            std::vector<workspace::Rect> others;
            for (const auto& o : owner.otherPanelBounds (panel))
                others.push_back (toRect (o));
            r = toJuce (workspace::snap (toRect (r), others, parent.getWidth(), parent.getHeight(), 8, dragEdges));
        }

        // issue #192: the docked Browser's column is not part of the desktop the panels move in (FL's windows stay beside
        // its dock site); they can still go past the other edges
        if (panel != Panel::browser && owner.isBrowserDockedPanel (Panel::browser))
        {
            const auto area = owner.getMaximisedArea (panel);
            if (owner.getBrowserDock() == workspace::Dock::left && r.getX() < area.getX())
                r = dragEdges == 0 ? r.withX (area.getX()) : r.withLeft (area.getX());
            else if (owner.getBrowserDock() == workspace::Dock::right && r.getRight() > area.getRight())
                r = dragEdges == 0 ? r.withX (area.getRight() - r.getWidth()) : r.withRight (area.getRight());
        }

        owner.placeFrame (*this, r);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragging && panel == Panel::browser && dragEdges == 0
            && (owner.isBrowserDockedPanel (panel) || owner.getBrowserDock() == workspace::Dock::none))
        {
            dragging = false;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            owner.browserTitleDropped (e.getScreenPosition(), e.getDistanceFromDragStart() >= 4);
            return;
        }

        if (dragging)
            owner.frameMoved (panel, owner.frameBounds (*this));

        dragging = false;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (isOnTitleBar (e) && ! owner.isDetached (panel) && ! owner.isBrowserDockedPanel (panel))
            owner.toggleMaximised (panel);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (isOnTitleBar (e) && owner.onTitleWheel)
            owner.onTitleWheel (panel, e, wheel);
    }

    ui::Hint hintAt (juce::Point<int> p) override
    {
        ui::Hint h;

        if (edgesAt (p) != 0)
            h.text = tr ("Drag the edge to resize the panel");
        else if (p.y < Workspace::titleHeight)
            h.text = title + ": " + (titleTooltip.isNotEmpty() ? titleTooltip + "   " : juce::String())
                     + (owner.isDetached (panel) ? tr ("Docks back with the button on the right")
                        : owner.isBrowserDockedPanel (panel) || panel == Panel::browser
                            ? tr ("Drag to dock it at the left or right side, or off the window to detach it")
                            : tr ("Drag to move (Alt: no snapping), double-click to maximize"));
        return h;
    }

    juce::String getTitle() const { return title; }
    juce::String getTitleTooltip() const { return titleTooltip; }
    bool isFocusedPanel() const { return focused; }

private:
    // the title text (a child, so it stays visible over an editor sharing the title row)
    struct TitleLabel final : juce::Component, ui::HintSource
    {
        explicit TitleLabel (PanelFrame& f) : frame (f) { setInterceptsMouseClicks (false, false); }

        void paint (juce::Graphics& g) override
        {
            using namespace theme;
            g.setColour (colour::bg3);
            g.fillRect (getLocalBounds().withTrimmedTop (2));
            g.setColour (frame.isFocusedPanel() ? colour::textPrimary : colour::textSecondary);
            g.setFont (font (type::body, true));
            g.drawFittedText (frame.getTitle(), getLocalBounds().withTrimmedLeft (4 + menuSize + 6).withTrimmedRight (8),
                              juce::Justification::centredLeft, 1, 1.0f);
        }

        ui::Hint hintAt (juce::Point<int> p) override { return frame.hintAt (p); }

        PanelFrame& frame;
    };

    void raiseTitleBar()
    {
        titleLabel.toFront (false);

        for (auto* c : { (juce::Component*) accessory, (juce::Component*) &menuButton, (juce::Component*) &dockButton,
                         (juce::Component*) &maximiseButton, (juce::Component*) &closeButton })
            if (c != nullptr)
                c->toFront (false);
    }

    static constexpr int menuSize = 22;

    Workspace& owner;
    Panel panel;
    juce::Component* content = nullptr;
    SharesTitleBar* sharer = nullptr;
    juce::Component* accessory = nullptr;
    int accessoryWidth = 0;
    juce::String title, titleTooltip;
    Icon icon = Icon::none;
    bool focused = false, dragging = false;
    int dragEdges = 0;
    juce::Rectangle<int> startBounds;
    TitleLabel titleLabel { *this };
    IconButton menuButton { "menu", Icon::panelMenu }, dockButton { "dock", Icon::dock }, maximiseButton { "maximise", Icon::maximise },
        closeButton { "close", Icon::close };
};

// --- a detached panel's native window -----------------------------------------------------------

// Detached windows snap to the screen edges, the main window and the other detached panels while they are
// moved or resized (Alt held: no snapping). The native title bar's moves come through the constrainer.
class SnapConstrainer final : public juce::ComponentBoundsConstrainer
{
public:
    std::function<std::vector<juce::Rectangle<int>>()> others;

    void checkBounds (juce::Rectangle<int>& bounds, const juce::Rectangle<int>& previous, const juce::Rectangle<int>& limits,
                      bool stretchingTop, bool stretchingLeft, bool stretchingBottom, bool stretchingRight) override
    {
        juce::ComponentBoundsConstrainer::checkBounds (bounds, previous, limits, stretchingTop, stretchingLeft, stretchingBottom, stretchingRight);

        if (juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown() || previous.isEmpty())
            return;

        const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (bounds);

        if (display == nullptr)
            return;

        const auto area = display->userArea;
        auto local = [&area] (juce::Rectangle<int> r) { return workspace::Rect { r.getX() - area.getX(), r.getY() - area.getY(), r.getWidth(), r.getHeight() }; };
        std::vector<workspace::Rect> rects;

        if (others)
            for (const auto& o : others())
                rects.push_back (local (o));

        const auto edges = (stretchingLeft ? workspace::left : 0) | (stretchingTop ? workspace::top : 0) | (stretchingRight ? workspace::right : 0)
                           | (stretchingBottom ? workspace::bottom : 0);

        if (edges == 0 && bounds.getWidth() != previous.getWidth()) // a resize the window manager reports without edges
            return;

        const auto r = workspace::snap (local (bounds), rects, area.getWidth(), area.getHeight(), 10, edges);
        bounds = { r.x + area.getX(), r.y + area.getY(), r.w, r.h };
    }
};

class DetachedPanelWindow final : public juce::DocumentWindow, private juce::Timer
{
public:
    DetachedPanelWindow (Workspace& w, Panel p, PanelFrame& frame, juce::Rectangle<int> screenBounds)
        : juce::DocumentWindow ("LYNX SHARE - " + frame.getTitle(), theme::colour::bg2, DocumentWindow::closeButton | DocumentWindow::maximiseButton),
          owner (w),
          panel (p)
    {
        setUsingNativeTitleBar (true);
        getProperties().set ("lynxPanel", true); // a panel, not a tool window: Ctrl+F12 / F12 leave it open
        setResizable (true, false);
        snapping.setSizeLimits (workspace::minWidth, workspace::minHeight + Workspace::titleHeight, 10000, 10000);
        snapping.others = [this] { return owner.otherWindowScreenBounds (panel); };
        setConstrainer (&snapping);
        setContentNonOwned (&frame, false);

        if (screenBounds.isEmpty() || juce::Desktop::getInstance().getDisplays().getDisplayForRect (screenBounds) == nullptr)
            centreWithSize (juce::jmax (500, frame.getWidth()), juce::jmax (300, frame.getHeight()));
        else
        {
            setBounds (screenBounds);
            wanted = screenBounds;
        }

        getProperties().set ("lynxOwnKeys", true); // (its keyPressed hands every key to the main window itself)
        setVisible (true);
        keepAboveMainWindow (*this);
        if (! wanted.isEmpty())
            startTimer (150); // (settle: below)
    }

    ~DetachedPanelWindow() override { stopTimer(); }

    // Issue #62: a window manager places a new window where it likes (WSLg put a Mixer saved at 300,200 at 6,27, and that
    // place was then saved): until the window has settled, its saved place is put back and the manager's is not saved
    void settle()
    {
        if (wanted.isEmpty())
            return;
        const auto delta = wanted.getPosition() - getBounds().getPosition();
        if (delta.isOrigin() && getBounds().getWidth() == wanted.getWidth() && getBounds().getHeight() == wanted.getHeight())
            return;
        // some managers report the place a frame away from the one asked (WSLg: 32 px up and left of it, so the saved
        // place crept 32 px at every start): the window is where it was asked, that difference is added to what is saved
        if (std::abs (delta.x) <= 64 && std::abs (delta.y) <= 64 && getBounds().getWidth() == wanted.getWidth()
            && getBounds().getHeight() == wanted.getHeight())
        {
            reportOffset = delta;
            return;
        }
        if (juce::Desktop::getInstance().getDisplays().getDisplayForRect (wanted) != nullptr)
            setBounds (wanted);
    }

    bool settling() const noexcept { return ! wanted.isEmpty(); }

    void closeButtonPressed() override { owner.hide (panel); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        return owner.onKeyInDetachedWindow != nullptr && owner.onKeyInDetachedWindow (key);
    }

    void moved() override
    {
        juce::DocumentWindow::moved();
        if (! settling())
            owner.detachedWindowMoved (panel, savedBounds());
    }

    void resized() override
    {
        juce::DocumentWindow::resized();
        if (! settling())
            owner.detachedWindowMoved (panel, savedBounds());
    }

    // the user moves or resizes it: that is the place now
    void mouseDown (const juce::MouseEvent& e) override
    {
        wanted = {};
        juce::DocumentWindow::mouseDown (e);
    }

    void activeWindowStatusChanged() override
    {
        if (isActiveWindow())
            owner.activate (panel);
    }

private:
    void timerCallback() override
    {
        settle();
        if (++settleTicks >= 14) // ~2 s after it opened (or after the main window came up): settled
        {
            stopTimer();
            wanted = {};
            owner.detachedWindowMoved (panel, savedBounds());
        }
    }

public:
    void settleAgain() // (the main window came up: the manager may have moved it again)
    {
        if (wanted.isEmpty())
            return;
        settleTicks = 0;
        settle();
        startTimer (150);
    }

private:
    Workspace& owner;
    Panel panel;
    SnapConstrainer snapping;
    juce::Rectangle<int> savedBounds() const { return getBounds() + reportOffset; }

    juce::Rectangle<int> wanted; // the saved place, until the window has settled
    juce::Point<int> reportOffset;
    int settleTicks = 0;
};

// --- the desktop -------------------------------------------------------------------------------

// Issue #116: native child frames follow the main window's native window (made again) and the desktop's place in it
// and the main window's scale (moved to a display with another scale: they are placed again and the docked editors told)
struct Workspace::PeerWatch final : juce::ComponentMovementWatcher, juce::ComponentPeer::ScaleFactorListener
{
    explicit PeerWatch (Workspace& w) : juce::ComponentMovementWatcher (&w), owner (w) { watchScale(); }
    ~PeerWatch() override
    {
        if (peer != nullptr && juce::ComponentPeer::isValidPeer (peer))
            peer->removeScaleFactorListener (this);
    }
    void componentMovedOrResized (bool wasMoved, bool) override
    {
        if (wasMoved)
            owner.rehostNativeFrames();
    }
    void componentPeerChanged() override
    {
        watchScale();
        owner.rehostNativeFrames();
        owner.applyLayout(); // (a panel left plain while there was no native window yet)
    }
    void componentVisibilityChanged() override { owner.applyLayout(); }
    void nativeScaleFactorChanged (double) override
    {
        // (after JUCE has resized the main window for the new scale)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Workspace> (&owner)] {
            if (safe != nullptr)
                nativechild::followParentScale (*safe);
        });
    }
    void watchScale()
    {
        if (peer != nullptr && juce::ComponentPeer::isValidPeer (peer))
            peer->removeScaleFactorListener (this);
        peer = owner.getPeer();
        if (peer != nullptr)
            peer->addScaleFactorListener (this);
    }
    Workspace& owner;
    juce::ComponentPeer* peer = nullptr;
};

// --- round 190jy: docked LYNX editors drawn by the main window (queue item 44) ------------------------------------
namespace
{
// stands for an editor drawn here in the native stacking order of the main window's children: never shown
struct EditorAnchor final : juce::Component
{
    EditorAnchor()
    {
        setOpaque (true);
        setInterceptsMouseClicks (false, false);
        setSize (1, 1);
        getProperties().set ("lynxEditorAnchor", true);
    }
    void paint (juce::Graphics&) override {}
};
} // namespace

struct Workspace::EditorWindow
{
    juce::Component::SafePointer<juce::Component> window;
    std::unique_ptr<juce::Component> anchor;
};

struct Workspace::EditorWatch final : juce::ComponentListener
{
    explicit EditorWatch (Workspace& w) : owner (w) {}
    void componentMovedOrResized (juce::Component&, bool, bool) override
    {
        // the editor at its new place in the main window's frame first, then the holes: no frame shows the panel's
        // hole at the new place before the editor is drawn there (a strip of the desktop's backdrop on each drag step)
        if (auto* peer = owner.getPeer(); peer != nullptr && owner.isShowing())
            peer->performAnyPendingRepaintsNow();
        owner.updateEditorHoles();
    }
    void componentVisibilityChanged (juce::Component&) override { owner.updateEditorHoles(); }
    void componentBroughtToFront (juce::Component& c) override { owner.raiseEditorWindow (c); }
    void componentBeingDeleted (juce::Component& c) override
    {
        c.removeComponentListener (this);
        auto& list = owner.editorWindowList;
        for (auto it = list.begin(); it != list.end(); ++it)
            if ((*it)->window.getComponent() == &c)
            {
                if ((*it)->anchor != nullptr)
                    nativechild::detach (*(*it)->anchor);
                list.erase (it);
                break;
            }
        // (after it is gone: the holes it made are closed)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Workspace> (&owner)] {
            if (safe == nullptr)
                return;
            safe->updateEditorHoles();
            if (safe->editorWindowList.empty())
                nativechild::setStackingListener (nullptr);
        });
    }
    Workspace& owner;
};

// Issue #327 (round 190sj, Windows): a docked panel is a native child window of the main window there (issue #116), and a
// click can give it the system's keyboard focus. Its keys then reached only the global actions (the secondary windows'
// path, nativechild::forwardUnusedKeys): the Piano roll's Shift / Ctrl+arrows, tools and the other panel keys did nothing,
// and Ctrl+T in the Playlist switched the typing keyboard instead of FL's marker. They take the main window's own key
// handling now, as a detached panel's window does. (Its key-down stays taken on Windows, as the forwarder's was: JUCE
// would otherwise post it on to the main window, which would press it a second time.)
struct Workspace::PanelKeyRouter final : juce::KeyListener
{
    explicit PanelKeyRouter (Workspace& w) : owner (w) {}
    Workspace& owner;

    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        return owner.onKeyInDetachedWindow != nullptr && owner.onKeyInDetachedWindow (key);
    }

    bool keyStateChanged (bool isKeyDown, juce::Component* origin) override
    {
       #if JUCE_WINDOWS
        return isKeyDown && origin != nullptr && nativechild::isAttached (*origin);
       #else
        juce::ignoreUnused (isKeyDown, origin);
        return false;
       #endif
    }
};

Workspace::Workspace()
{
    for (int i = 0; i < workspace::panelCount; ++i)
    {
        frames[(std::size_t) i] = std::make_unique<PanelFrame> (*this, (Panel) i);
        addChildComponent (*frames[(std::size_t) i]);
    }

    panelKeyRouter = std::make_unique<PanelKeyRouter> (*this);
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    if (nativechild::dockingEnabled())
        peerWatch = std::make_unique<PeerWatch> (*this);
}

Workspace::~Workspace()
{
    saveState (true);
    nativeFader.reset();
    peerWatch.reset();
    // the native child frames go before the main window's native window does
    for (auto& f : frames)
    {
        nativechild::detach (*f);
        f->removeKeyListener (panelKeyRouter.get());
    }
    for (auto& f : dockedFrames)
        if (f != nullptr)
            nativechild::detach (*f);
    // round 190jy: the editors drawn here go back to their owners (no parent), their anchors before the main window's
    // native window goes
    if (! editorWindowList.empty())
        nativechild::setStackingListener (nullptr);
    for (auto& e : editorWindowList)
    {
        if (auto* w = e->window.getComponent())
        {
            w->removeComponentListener (editorWatch.get());
            if (w->getParentComponent() == this)
                removeChildComponent (w);
        }
        if (e->anchor != nullptr)
            nativechild::detach (*e->anchor);
    }
    editorWindowList.clear();

    for (auto& w : windows)
        if (w != nullptr)
            w->clearContentComponent();

    for (auto& w : windows)
        w.reset();
}

void Workspace::setContent (Panel panel, juce::Component& content, const juce::String& title, Icon icon)
{
    frames[(std::size_t) panel]->setContent (content, title, icon);
}

void Workspace::releaseContent (Panel panel)
{
    frames[(std::size_t) panel]->releaseContent();
}

void Workspace::setTitle (Panel panel, const juce::String& title)
{
    frames[(std::size_t) panel]->setTitle (title);

    if (auto& w = windows[(std::size_t) panel])
        w->setName ("LYNX SHARE - " + title);
}

juce::String Workspace::getTitle (Panel panel) const
{
    return frames[(std::size_t) panel]->getTitle();
}

void Workspace::setTitleTooltip (Panel panel, const juce::String& tooltip)
{
    frames[(std::size_t) panel]->setTitleTooltip (tooltip);
}

std::vector<juce::Rectangle<int>> Workspace::titleButtonsForCheck (Panel panel) const
{
    return frames[(std::size_t) panel]->titleButtons (*this);
}

void Workspace::setTitleAccessory (Panel panel, juce::Component* accessory, int width)
{
    frames[(std::size_t) panel]->setAccessory (accessory, width);
}

bool Workspace::isPanelVisible (Panel panel) const { return layout[panel].visible; }
bool Workspace::isMaximised (Panel panel) const { return layout[panel].maximised; }
bool Workspace::isDetached (Panel panel) const { return layout[panel].detached; }

bool Workspace::toggle (Panel panel)
{
    const auto before = layout.freeArea();
    const auto visible = layout.toggle (panel);
    if (panel == Panel::browser) // issue #192 (Alt+F8): the panels follow the free area, as FL's windows do
        layout.followFreeArea (before);
    applyLayout (true);
    if (visible)
        nativeToFront (panel);
    return visible;
}

void Workspace::show (Panel panel)
{
    const auto before = layout.freeArea();
    layout.show (panel);
    if (panel == Panel::browser) // issue #192
        layout.followFreeArea (before);
    applyLayout (true);
    nativeToFront (panel);
}

void Workspace::nativeToFront (Panel panel)
{
    // issue #116: a panel called by its key (F5..F9) or maximised comes in front of the docked plugin windows too, as a
    // click on it does (applyLayout keeps them where they were among the panels)
    if (auto& frame = *frames[(std::size_t) panel]; isNativePanel (panel) && nativechild::isAttached (frame) && frame.isVisible())
        frame.toFront (false);
    nativechild::raiseOverlays();
}

void Workspace::hide (Panel panel)
{
    const auto before = layout.freeArea();
    layout.hide (panel);
    if (panel == Panel::browser) // issue #192: the closed Browser leaves the whole desktop to the others
        layout.followFreeArea (before);
    applyLayout (true);
}

void Workspace::toggleMaximised (Panel panel)
{
    layout.toggleMaximised (panel);
    applyLayout();
    nativeToFront (panel);
}

void Workspace::setDetached (Panel panel, bool detached)
{
    pristine = false;
    restoredState.clear();
    const auto freeBefore = layout.freeArea(); // (issue #192: a Browser that detaches or docks again moves the free area)
    layout[panel].detached = detached;

    if (detached)
    {
        layout[panel].maximised = false;

        if (layout[panel].windowBounds.w <= 0 && isShowing()) // first time: where the panel is, on screen
        {
            const auto screen = localAreaToGlobal (frameBounds (*frames[(std::size_t) panel]));
            layout[panel].windowBounds = toRect (screen);
        }
    }

    layout.show (panel);
    if (panel == Panel::browser) // issue #192: back at its side, or gone from it
    {
        layout.placeDockedBrowser();
        layout.followFreeArea (freeBefore);
    }
    applyLayout();
    saveState(); // issue #62: remembered at once (a session that does not close cleanly keeps it too)
}

void Workspace::activate (Panel panel)
{
    // (a native panel comes in front of the docked plugin windows on every click, as FL's: they are not in `layout`)
    if (layout.focused == panel && (layout[panel].detached || layout.isFrontmost (panel)) && ! isNativePanel (panel))
        return;

    layout.bringToFront (panel);

    if (! layout[panel].detached && ! isBackgroundPanel (panel))
        frames[(std::size_t) panel]->toFront (false);
    nativechild::raiseOverlays();

    setFocusedPanel (panel);
}

juce::Rectangle<int> Workspace::getPanelBounds (Panel panel) const
{
    return toJuce (layout[panel].bounds);
}

void Workspace::fitPanelContent (Panel panel, int contentWidth, int contentHeight)
{
    auto& state = layout[panel];

    if (! layoutReady || state.maximised || state.detached)
        return;

    restoredState.clear(); // (sized to its content now: scaled from here on)
    auto r = state.bounds;
    if (contentWidth > 0)
        r.w = contentWidth + 2 * edge;
    if (contentHeight > 0)
        r.h = contentHeight + titleHeight + edge;

    // grows to the left (or up) rather than past the desktop's edge (issue #192: or into a docked Browser's column)
    const auto area = layout.freeArea();
    r.x = juce::jlimit (area.x, juce::jmax (area.x, area.right() - r.w), r.x);
    r.y = juce::jlimit (0, juce::jmax (0, getHeight() - r.h), r.y);

    r.w = juce::jlimit (workspace::minWidth, juce::jmax (workspace::minWidth, getWidth() - r.x), r.w);
    r.h = juce::jlimit (workspace::minHeight, juce::jmax (workspace::minHeight, getHeight() - r.y), r.h);
    state.bounds = r;
    applyLayout();
}

void Workspace::setFocusedPanel (Panel panel)
{
    const auto changed = layout.focused != panel;
    layout.focused = panel;

    for (int i = 0; i < workspace::panelCount; ++i)
        frames[(std::size_t) i]->setFocused ((Panel) i == panel);

    if (changed && onFocusChanged)
        onFocusChanged (panel);
}

bool Workspace::browserCanRoll() const
{
    const auto& b = layout[Panel::browser];
    return browserAutoHide && b.visible && ! b.detached && ! b.maximised && ! layout.browserDocked();
}

void Workspace::setBrowserAutoHide (bool on)
{
    if (browserAutoHide == on)
        return;
    browserAutoHide = on;
    browserRolled = false; // (switched on: it rolls up once the mouse leaves it)
    applyLayout();
}

void Workspace::placeBrowserRoll()
{
    // only the Browser's frame moves (no new stacking order or focus: the mouse just passed over it)
    if (! layoutReady || ! browserCanRoll())
        return;
    auto bounds = toJuce (layout[Panel::browser].bounds);
    if (browserRolled)
        bounds.setHeight (titleHeight);
    placeFrame (*frames[(std::size_t) Panel::browser], bounds);
}

void Workspace::browserHovered (bool inside)
{
    if (! browserCanRoll())
    {
        browserRolled = false;
        return;
    }
    if (inside)
    {
        if (browserRolled) // the mouse on the title strip: out at once (FL: under 150 ms)
        {
            browserRolled = false;
            placeBrowserRoll();
        }
        return;
    }
    // out: rolls up once the mouse has stayed away a moment (FL: within 300 ms); not during a drag out of it
    juce::Timer::callAfterDelay (200, [safe = juce::Component::SafePointer<Workspace> (this)] {
        if (safe == nullptr || safe->browserRolled || ! safe->browserCanRoll())
            return;
        auto& frame = *safe->frames[(std::size_t) Panel::browser];
        const auto mouse = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
        if (frame.isShowing() && frame.getScreenBounds().contains (mouse))
            return;
        if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) // (a drag from it, a resize: it stays)
        {
            safe->browserHovered (false); // (looks again later)
            return;
        }
        safe->browserRolled = true;
        safe->placeBrowserRoll();
    });
}

void Workspace::frameMoved (Panel panel, juce::Rectangle<int> bounds)
{
    if (panel == Panel::browser && isBrowserRolledUp()) // (round 190mv: the rolled-up strip keeps the full height saved)
        bounds.setHeight (layout[panel].bounds.h);
    if (! (layout[panel].bounds == toRect (bounds)))
    {
        pristine = false; // moved or resized by hand
        restoredState.clear();
    }

    const auto freeBefore = layout.freeArea();
    layout[panel].bounds = toRect (bounds);

    // issue #192: a docked Browser's new width moves the free area's edge: the maximized panels fill the new free area
    // and the others move with its edge (as FL's windows do)
    if (panel == Panel::browser && layout.browserDocked())
    {
        layout.placeDockedBrowser();
        layout.followFreeArea (freeBefore);
        applyLayout();
    }
}

bool Workspace::isBrowserDockedPanel (Panel panel) const
{
    return panel == Panel::browser && layout.browserDocked();
}

workspace::Dock Workspace::getBrowserDock() const
{
    return layout.browserDock;
}

juce::Rectangle<int> Workspace::dockedBrowserBoundsForWidth (int width) const
{
    auto l = layout;
    l[Panel::browser].bounds.w = width;
    if (l.browserDock == workspace::Dock::none)
        l.browserDock = workspace::Dock::left;
    l.placeDockedBrowser();
    return toJuce (l[Panel::browser].bounds);
}

juce::Rectangle<int> Workspace::getMaximisedArea (Panel panel) const
{
    return toJuce (layout.maximisedArea (panel));
}

void Workspace::dockBrowser (workspace::Dock side)
{
    pristine = false;
    restoredState.clear();
    const auto before = layout.freeArea();
    if (layout[Panel::browser].detached)
    {
        if (auto& w = windows[(std::size_t) Panel::browser]; w != nullptr) // (the window's place, for a later detach)
            layout[Panel::browser].windowBounds = toRect (w->getBounds());
        layout[Panel::browser].detached = false;
    }
    layout.show (Panel::browser);
    layout.browserDock = side;
    layout.placeDockedBrowser();
    layout.followFreeArea (before);
    applyLayout();
    saveState();
}

void Workspace::browserTitleDropped (juce::Point<int> screenPosition, bool moved)
{
    if (! moved) // a click on the title: the Browser stays where it was
    {
        applyLayout();
        return;
    }
    // let go off the main window: FL's undocked Browser, a window of its own where it was dropped
    if (isShowing() && ! getScreenBounds().contains (screenPosition))
    {
        const auto& b = layout[Panel::browser].bounds;
        const auto size = localAreaToGlobal (juce::Rectangle<int> (0, 0, b.w, juce::jmin (b.h, juce::jmax (300, getHeight() * 3 / 4))));
        layout[Panel::browser].windowBounds = toRect (size.withPosition (screenPosition - juce::Point<int> (60, 12)));
        setDetached (Panel::browser, true);
        return;
    }
    // inside: docked at the side of the window it was let go on
    const auto local = getLocalPoint (nullptr, screenPosition);
    dockBrowser (local.x >= getWidth() / 2 ? workspace::Dock::right : workspace::Dock::left);
}

std::vector<juce::Rectangle<int>> Workspace::otherWindowScreenBounds (Panel panel) const
{
    std::vector<juce::Rectangle<int>> out;

    if (auto* top = getTopLevelComponent(); top != nullptr && top->isShowing())
        out.push_back (top->getScreenBounds());

    for (int i = 0; i < workspace::panelCount; ++i)
        if ((Panel) i != panel && windows[(std::size_t) i] != nullptr && windows[(std::size_t) i]->isVisible())
            out.push_back (windows[(std::size_t) i]->getBounds());

    return out;
}

void Workspace::detachedWindowMoved (Panel panel, juce::Rectangle<int> screenBounds)
{
    if (layout[panel].detached)
        layout[panel].windowBounds = toRect (screenBounds);
}

std::vector<juce::Rectangle<int>> Workspace::otherPanelBounds (Panel panel) const
{
    std::vector<juce::Rectangle<int>> out;

    for (int i = 0; i < workspace::panelCount; ++i)
        if ((Panel) i != panel && layout[(Panel) i].visible && ! layout[(Panel) i].detached && ! layout[(Panel) i].maximised)
            out.push_back (frameBounds (*frames[(std::size_t) i]));

    return out;
}

bool Workspace::isNativePanel (Panel panel) const
{
    // every floating panel (the Playlist, Channel rack, Piano roll and Mixer, slice 2); the Browser is a background
    // panel, always below them and the docked plugin windows, so it stays a plain component (REA_rodada181c)
    return nativechild::dockingEnabled() && ! isBackgroundPanel (panel) && ! layout[panel].detached;
}

juce::Component& Workspace::getFrame (Panel panel) const
{
    return *frames[(std::size_t) panel];
}

void Workspace::placeFrame (juce::Component& frame, juce::Rectangle<int> bounds)
{
    nativechild::place (frame, *this, bounds);
}

juce::Rectangle<int> Workspace::frameBounds (const juce::Component& frame) const
{
    return nativechild::boundsIn (frame, *this);
}

void Workspace::rehostNativeFrames()
{
    for (auto& f : frames)
        nativechild::refresh (*f, *this);
    for (auto& f : dockedFrames)
        if (f != nullptr)
            nativechild::refresh (*f, *this);
    for (auto& e : editorWindowList) // (round 190jy: the anchors of the editors drawn here)
        if (e->anchor != nullptr)
            nativechild::refresh (*e->anchor, *this);
    updateEditorHoles();
}

void Workspace::addDockedFrame (juce::Component& frame)
{
    removeDockedFrame (frame);
    dockedFrames.emplace_back (&frame);
    if (peerWatch == nullptr)
        peerWatch = std::make_unique<PeerWatch> (*this);
}

void Workspace::removeDockedFrame (juce::Component& frame)
{
    dockedFrames.erase (std::remove_if (dockedFrames.begin(), dockedFrames.end(),
                                        [&frame] (const auto& f) { return f == nullptr || f.getComponent() == &frame; }),
                        dockedFrames.end());
}

void Workspace::fitDockedWindows()
{
    // (not while the main window is being built or is tiny: a window restored with the project keeps its size)
    if (getWidth() < 240 || getHeight() < 160 || ! isShowing())
        return;
    std::vector<juce::Component::SafePointer<juce::Component>> windows (dockedFrames.begin(), dockedFrames.end());
    for (auto& e : editorWindowList)
        if (e->window != nullptr)
            windows.emplace_back (e->window.getComponent());
    for (auto& w : windows)
        if (w != nullptr && w->isVisible())
            fitDockedWindow (*w);
}

juce::Rectangle<int> Workspace::placeForDockedFrame (int width, int height) const
{
    // FL opens a plugin window near the top-left of the workspace, the next one a step down and right
    int open = 0;
    for (const auto& f : dockedFrames)
        if (f != nullptr && f->isVisible())
            ++open;
    for (const auto& e : editorWindowList) // (round 190jy)
        if (e->window != nullptr && e->window->isVisible())
            ++open;
    const auto step = 24 * (open % 8);
    // (issue #192: from the free area's left edge, beside a Browser docked at the left)
    const auto area = toJuce (layout.freeArea());
    auto r = juce::Rectangle<int> (area.getX() + 60 + step, 40 + step, width, height);
    r.setX (juce::jlimit (area.getX(), juce::jmax (area.getX(), area.getRight() - width), r.getX()));
    r.setY (juce::jlimit (0, juce::jmax (0, getHeight() - height), r.getY()));
    return r;
}

// --- round 190jy: docked LYNX editors drawn by the main window (queue item 44) ------------------------------------

bool Workspace::addEditorWindow (juce::Component& window, juce::Rectangle<int> bounds)
{
   #if JUCE_WINDOWS
    if (window.getParentComponent() != nullptr || window.isOnDesktop() || hasEditorWindow (window) || getPeer() == nullptr)
        return false;
    auto entry = std::make_unique<EditorWindow>();
    entry->window = &window;
    entry->anchor = std::make_unique<EditorAnchor>();
    if (! nativechild::attach (*entry->anchor, *this, 0))
        return false;
    if (editorWatch == nullptr)
        editorWatch = std::make_unique<EditorWatch> (*this);
    window.setBounds (bounds);
    addChildComponent (window); // (its own visibility stays as it is)
    window.getProperties().set ("lynxEditorInMainWindow", true);
    editorWindowList.push_back (std::move (entry));
    window.addComponentListener (editorWatch.get());
    nativechild::setStackingListener ([safe = juce::Component::SafePointer<Workspace> (this)] {
        if (safe != nullptr)
            safe->updateEditorHoles();
    });
    if (peerWatch == nullptr)
        peerWatch = std::make_unique<PeerWatch> (*this);
    return true; // (the caller puts it in the stacking order: raiseEditorWindow, or where it was)
   #else
    juce::ignoreUnused (window, bounds);
    return false;
   #endif
}

void Workspace::removeEditorWindow (juce::Component& window)
{
    for (auto it = editorWindowList.begin(); it != editorWindowList.end(); ++it)
        if ((*it)->window.getComponent() == &window)
        {
            if (editorWatch != nullptr)
                window.removeComponentListener (editorWatch.get());
            if (window.getParentComponent() == this)
                removeChildComponent (&window);
            window.getProperties().remove ("lynxEditorInMainWindow");
            if ((*it)->anchor != nullptr)
                nativechild::detach (*(*it)->anchor);
            editorWindowList.erase (it);
            break;
        }
    updateEditorHoles();
    if (editorWindowList.empty())
        nativechild::setStackingListener (nullptr);
}

bool Workspace::hasEditorWindow (const juce::Component& window) const
{
    return std::any_of (editorWindowList.begin(), editorWindowList.end(), [&window] (const auto& e) { return e->window.getComponent() == &window; });
}

std::vector<juce::Component*> Workspace::editorWindows() const
{
    std::vector<juce::Component*> out;
    for (const auto& e : editorWindowList)
        if (auto* w = e->window.getComponent())
            out.push_back (w);
    return out;
}

juce::Component* Workspace::editorAnchorForTest (const juce::Component& window) const
{
    for (const auto& e : editorWindowList)
        if (e->window.getComponent() == &window)
            return e->anchor.get();
    return nullptr;
}

void Workspace::raiseEditorWindow (juce::Component& window)
{
    if (raisingEditor)
        return;
    for (const auto& e : editorWindowList)
        if (e->window.getComponent() == &window)
        {
            const juce::ScopedValueSetter<bool> guard (raisingEditor, true);
            if (e->anchor != nullptr && nativechild::isAttached (*e->anchor))
                e->anchor->toFront (false); // (its native window to the top of the main window's children)
            window.toFront (false);         // (and in front of the other editors drawn here)
            nativechild::raiseOverlays();   // (the floaters and overlays stay in front; the holes follow)
            break;
        }
    updateEditorHoles();
}

void Workspace::childrenChanged()
{
    // round 190jy: an editor drawn here that came in front of the desktop's other children without a focus grab
    // (Component::toFront (false) tells no listener): its anchor comes in front of the native windows too, as a
    // docked window's toFront brings it in front of them. Children added or removed are not a reorder.
    const auto count = getNumChildComponents();
    const auto reordered = count == childCountSeen;
    childCountSeen = count;
    if (! reordered || raisingEditor || editorWindowList.empty() || count == 0)
        return;
    if (auto* last = getChildComponent (count - 1); last != nullptr && hasEditorWindow (*last))
        raiseEditorWindow (*last);
}

void Workspace::keepEditorWindowsOnTop()
{
    if (editorWindowList.empty())
        return;
    const juce::ScopedValueSetter<bool> guard (raisingEditor, true);
    // in the anchors' stacking order, so the editors drawn here overlap each other as their anchors say
    auto ordered = editorWindows();
   #if JUCE_WINDOWS
    std::stable_sort (ordered.begin(), ordered.end(), [this] (juce::Component* a, juce::Component* b) {
        auto* aa = editorAnchorForTest (*a);
        auto* ab = editorAnchorForTest (*b);
        return aa != nullptr && ab != nullptr && nativechild::isAbove (ab->getWindowHandle(), aa->getWindowHandle());
    });
   #endif
    for (auto* w : ordered)
        if (w->getParentComponent() == this)
            w->toFront (false);
}

void Workspace::updateEditorHoles()
{
   #if JUCE_WINDOWS
    if (updatingHoles)
        return;
    const juce::ScopedValueSetter<bool> guard (updatingHoles, true);
    auto* top = getTopLevelComponent();
    auto* peer = top != nullptr ? top->getPeer() : nullptr;
    if (peer == nullptr)
        return;
    editorWindowList.erase (std::remove_if (editorWindowList.begin(), editorWindowList.end(), [] (const auto& e) { return e->window == nullptr; }),
                            editorWindowList.end());
    const auto children = nativechild::attachedChildren (peer->getNativeHandle()); // (bottom up)
    std::vector<dockstack::PhysicalRect> rects (editorWindowList.size());
    for (std::size_t i = 0; i < editorWindowList.size(); ++i)
        if (auto* w = editorWindowList[i]->window.getComponent(); w != nullptr && w->isVisible() && w->getParentComponent() == this)
        {
            const auto r = nativechild::physicalInTop (*this, w->getBounds());
            rects[i] = { r.getX(), r.getY(), r.getWidth(), r.getHeight() };
        }
    const auto anchorOf = [this] (juce::Component* c) {
        for (std::size_t i = 0; i < editorWindowList.size(); ++i)
            if (editorWindowList[i]->anchor.get() == c)
                return (int) i;
        return -1;
    };
    const auto above = dockstack::editorsAbove (children, anchorOf, [&rects] (int i) { return rects[(std::size_t) i].w > 0 && rects[(std::size_t) i].h > 0; });
    for (std::size_t k = 0; k < children.size(); ++k)
    {
        auto* c = children[k];
        if (anchorOf (c) >= 0 || ! c->isVisible())
            continue;
        const auto wr = nativechild::rectInParentWindow (*c);
        std::vector<dockstack::PhysicalRect> editors;
        for (const auto i : above[k])
            editors.push_back (rects[(std::size_t) i]);
        std::vector<juce::Rectangle<int>> holes;
        for (const auto& h : dockstack::holesIn ({ wr.getX(), wr.getY(), wr.getWidth(), wr.getHeight() }, editors))
            holes.push_back ({ h.x, h.y, h.w, h.h });
        nativechild::setHoles (*c, holes);
    }
   #endif
}

void Workspace::restoreDetachedWindows()
{
    for (int i = 0; i < workspace::panelCount; ++i)
        if (auto& w = windows[(std::size_t) i]; w != nullptr && layout[(Panel) i].detached && layout[(Panel) i].visible)
        {
            w->settleAgain();
            keepAboveMainWindow (*w); // (Windows: owned by the main window, which did not exist when it was built)
            w->toFront (false);
        }
}

bool Workspace::isDetachedWindowActive() const
{
    for (const auto& w : windows)
        if (w != nullptr && w->isVisible() && w->isActiveWindow())
            return true;

    return false;
}

// Round 190i (issue #116): the open / close fade of round 179a for the panels that are native child windows. A child
// window can't fade as a component does (the animator's picture of a closing panel would be a window of its own), so
// the window's own alpha moves: the system blends it over whatever is behind it, a docked plugin editor included.
// An opening panel is shown at alpha 0 and rises; a closing one stays shown while it falls and is hidden at the end.
// The timer runs only during a fade.
struct Workspace::NativeFader final : private juce::Timer
{
    // where `frame` is heading: shown or not (a frame that is fading out counts as hidden)
    bool heading (const juce::Component& frame) const
    {
        for (const auto& f : fades)
            if (f.frame == &frame)
                return f.in;
        return frame.isVisible();
    }
    int direction (const juce::Component& frame) const
    {
        for (const auto& f : fades)
            if (f.frame == &frame)
                return f.in ? 1 : -1;
        return 0;
    }
    void start (juce::Component& frame, bool in)
    {
        const auto fading = direction (frame) != 0;
        drop (frame);
        if (in && ! fading)
            frame.setAlpha (0.0f); // (turning round in the middle of a fade: from the alpha it has)
        if (in)
            frame.setVisible (true);
        fades.push_back ({ &frame, in, juce::Time::getMillisecondCounterHiRes() });
        if (! isTimerRunning())
            startTimerHz (60);
    }
    // ends a fade at once: full alpha, shown or hidden as the caller sets it next
    void stop (juce::Component& frame)
    {
        if (direction (frame) == 0)
            return;
        drop (frame);
        frame.setAlpha (1.0f);
    }
    double scale = 1.0;

private:
    struct Fade
    {
        juce::Component::SafePointer<juce::Component> frame;
        bool in;
        double last; // ms, the clock at the previous step
    };
    std::vector<Fade> fades;

    void drop (const juce::Component& frame)
    {
        std::erase_if (fades, [&frame] (const Fade& f) { return f.frame == &frame; });
    }
    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        for (auto& f : fades)
        {
            if (f.frame == nullptr)
                continue;
            const auto step = (float) ((now - f.last) / (ui::motion::panelFadeMs * juce::jmax (0.01, scale)));
            f.last = now;
            const auto alpha = juce::jlimit (0.0f, 1.0f, f.frame->getAlpha() + (f.in ? step : -step));
            const auto ended = f.in ? alpha >= 1.0f : alpha <= 0.0f;
            if (! ended && f.frame->isVisible())
            {
                f.frame->setAlpha (alpha);
                continue;
            }
            if (! f.in)
                f.frame->setVisible (false);
            f.frame->setAlpha (1.0f); // (opaque again: the window leaves the layered mode)
            f.frame = nullptr;
        }
        std::erase_if (fades, [] (const Fade& f) { return f.frame == nullptr; });
        if (fades.empty())
            stopTimer();
    }
};

int Workspace::nativeFadeDirection (Panel panel) const
{
    return nativeFader != nullptr ? nativeFader->direction (*frames[(std::size_t) panel]) : 0;
}

void Workspace::setNativeFadeScale (double scale)
{
    if (nativeFader == nullptr)
        nativeFader = std::make_unique<NativeFader>();
    nativeFader->scale = scale;
}

void Workspace::applyLayout (bool fadePanels)
{
    if (! layoutReady)
        return;

    struct Fade
    {
        PanelFrame* frame;
        bool in;
    };
    std::vector<Fade> fades;
    std::array<bool, workspace::panelCount> nativeShown {}; // (native panels that were hidden and show now)

    for (int i = 0; i < workspace::panelCount; ++i)
    {
        const auto panel = (Panel) i;
        const auto& state = layout[panel];
        auto& frame = *frames[(std::size_t) i];
        auto& window = windows[(std::size_t) i];

        if (state.visible && onWillShow != nullptr) // (round 183a: a docked content comes back first)
            onWillShow (panel);

        if (state.detached)
        {
            if (window == nullptr)
            {
                if (nativeFader != nullptr)
                    nativeFader->stop (frame);
                nativechild::detach (frame);
                frame.removeKeyListener (panelKeyRouter.get());
                removeChildComponent (&frame);
                frame.setVisible (true);
                frame.setSize (state.bounds.w, state.bounds.h);
                window = std::make_unique<DetachedPanelWindow> (*this, panel, frame, toJuce (state.windowBounds));
            }

            if (window->isVisible() != state.visible)
                window->setVisible (state.visible);

            if (state.visible && layout.focused == panel)
                window->toFront (false);
        }
        else
        {
            if (window != nullptr)
            {
                window->clearContentComponent();
                window.reset();
                addChildComponent (frame);
            }

            // issue #116: a native child window of the main window (developer switch), or a plain child component
            if (isNativePanel (panel) && ! nativechild::isAttached (frame))
            {
                removeChildComponent (&frame);
                if (nativechild::attach (frame, *this))
                    frame.addKeyListener (panelKeyRouter.get()); // (issue #327: not nativechild::forwardUnusedKeys, the global keys only)
                else
                    addChildComponent (frame); // (no native window yet: PeerWatch tries again when it comes)
            }
            else if (! isNativePanel (panel) && nativechild::isAttached (frame))
            {
                if (nativeFader != nullptr)
                    nativeFader->stop (frame);
                nativechild::detach (frame);
                frame.removeKeyListener (panelKeyRouter.get());
                addChildComponent (frame);
            }

            // issue #192: a maximized panel fills what a docked Browser leaves (FL's desktop beside its dock site)
            auto placed = state.maximised ? toJuce (layout.maximisedArea (panel)) : toJuce (state.bounds);
            if (panel == Panel::browser && isBrowserRolledUp()) // round 190mv (DF-107): FL's Auto-hide rolls it up to its title
                placed.setHeight (titleHeight);
            placeFrame (frame, placed);
            if (nativechild::isAttached (frame))
            {
                // a panel the user opens or closes fades as the plain ones below do, by its window's alpha (round 190i)
                if (nativeFader == nullptr)
                    nativeFader = std::make_unique<NativeFader>();
                const auto show = state.visible && isVisible();
                const auto shown = nativeFader->heading (frame);
                nativeShown[(std::size_t) i] = show && ! shown;
                // (round 190ev, issue #152 "flickering windows": not on Windows, where a fade by the window's alpha
                // flashed the panel at its start and its end; core/DockStack.h panelFades)
                if (show != shown && dockstack::panelFades (fadePanels && ui::motion::enabled() && ui::motion::panelFade(), true, nativeAlphaFlashes) && isShowing())
                    nativeFader->start (frame, show);
                else if (show != shown)
                {
                    nativeFader->stop (frame);
                    frame.setVisible (show);
                }
            }
            // a panel the user opens or closes fades in or out (Settings › General › Animations, round 179a), after
            // the stacking order below is set
            else if (fadePanels && ui::motion::enabled() && ui::motion::panelFade() && isShowing() && frame.isVisible() != state.visible)
                fades.push_back ({ &frame, state.visible });
            else
            {
                if (state.visible && frame.getAlpha() < 1.0f && ! juce::Desktop::getInstance().getAnimator().isAnimating (&frame))
                    frame.setAlpha (1.0f);
                frame.setVisible (state.visible);
            }
        }

        frame.refreshButtons();
    }

    // stacking order (back to front): the background panels first, then the floating ones. Issue #116: native panels
    // are only moved when they are out of order, and then just above the panel before them, so a docked plugin window
    // keeps its place among them (a layout change elsewhere doesn't hide it); a panel that shows now comes in front of
    // everything (F7, F9: as a click on it, FL brings it in front of the docked plugin windows).
    juce::Component* nativeBelow = nullptr;
    for (auto panel : layout.stacking())
    {
        auto& frame = *frames[(std::size_t) panel];
        if (! nativechild::isAttached (frame))
        {
            frame.toFront (false);
            continue;
        }
        if (nativeShown[(std::size_t) panel])
            frame.toFront (false);
        else
            nativechild::keepAbove (frame, nativeBelow);
        nativeBelow = &frame;
    }

    // The animator's timer runs only during a fade. Closing fades a picture of the panel placed right behind it (so
    // after the stacking above), and the panel itself is hidden at once. Opening: the frame is opaque (it hides what is
    // under it, round 151), which would show black under a half-transparent frame, so it is not opaque until the fade ends.
    auto& animator = juce::Desktop::getInstance().getAnimator();
    for (const auto& fade : fades)
    {
        if (! fade.in)
        {
            animator.fadeOut (fade.frame, ui::motion::panelFadeMs);
            continue;
        }
        fade.frame->setOpaque (false);
        animator.fadeIn (fade.frame, ui::motion::panelFadeMs);
        juce::Timer::callAfterDelay (ui::motion::panelFadeMs + 40, [frame = juce::Component::SafePointer<PanelFrame> (fade.frame)] {
            if (frame != nullptr && ! juce::Desktop::getInstance().getAnimator().isAnimating (frame))
                frame->setOpaque (true);
        });
    }

    keepEditorWindowsOnTop(); // (round 190jy: above a plain frame added again)
    nativechild::raiseOverlays();
    setFocusedPanel (layout.focused);
    repaint();
}

void Workspace::resized()
{
    if (getWidth() <= 0 || getHeight() <= 0)
        return;
    // round 191t: the docked plugin and editor windows fit the new size (shrunk when they can be, title bar and close button
    // inside), after the panels' layout below
    struct FitDocked
    {
        Workspace& w;
        ~FitDocked() { w.fitDockedWindows(); }
    } fitDocked { *this };

    if (! layoutReady)
    {
        layout = workspace::Layout::makeDefault (getWidth(), getHeight());

        bool restored = false;

        if (pendingState.isNotEmpty())
            if (auto saved = workspace::Layout::parse (pendingState.toStdString(), getWidth(), getHeight()))
            {
                layout = *saved;
                restored = true;
                restoredState = pendingState;
            }

        layoutReady = true;
        pristine = ! restored;
        applyLayout();

        if (! restored && onDefaultLayout)
            onDefaultLayout();
        return;
    }

    if (pristine)
    {
        layout.relayoutDefault (getWidth(), getHeight());
        applyLayout();

        if (onDefaultLayout)
            onDefaultLayout();
        return;
    }

    if (restoredState.isNotEmpty())
        if (const auto saved = workspace::Layout::parse (restoredState.toStdString(), getWidth(), getHeight()))
        {
            for (int i = 0; i < workspace::panelCount; ++i) // the rects only: what was shown/hidden since stays
                layout.panels[(std::size_t) i].bounds = saved->panels[(std::size_t) i].bounds;
            layout.width = saved->width;
            layout.height = saved->height;
            layout.placeDockedBrowser(); // (issue #192)
            applyLayout();
            return;
        }

    layout.resize (getWidth(), getHeight());
    applyLayout();
}

void Workspace::paint (juce::Graphics& g)
{
    using namespace theme;
    themeui::paintWorkspaceBackdrop (g, getLocalBounds()); // the theme's colour and image (Options › Theme, round 162d)

    // an empty desktop says how to bring the panels back (issue #305, round 190ri: also beside a docked Browser alone, in the
    // room it leaves)
    bool any = false;
    for (int i = 0; i < workspace::panelCount; ++i)
        if ((Panel) i != Panel::browser)
            any = any || (layout[(Panel) i].visible && ! layout[(Panel) i].detached);
    auto room = getLocalBounds();
    if (const auto& browserPanel = layout[Panel::browser]; browserPanel.visible && ! browserPanel.detached)
    {
        if (browserPanel.maximised)
            any = true;
        else
        {
            const auto b = juce::Rectangle<int> (browserPanel.bounds.x, browserPanel.bounds.y, browserPanel.bounds.w, browserPanel.bounds.h);
            room = b.getCentreX() < room.getCentreX() ? room.withLeft (juce::jmax (room.getX(), b.getRight()))
                                                       : room.withRight (juce::jmin (room.getRight(), b.getX()));
        }
    }

    if (! any)
    {
        // issue #305 (round 190ri, yannikthegenius): the only useful thing on an empty desktop was a small line in the disabled
        // text colour, lost on the dark backdrop and on any workspace image. Now LYNX's empty-state card (Onboarding.cpp's
        // EmptyHintCard: bg2, the strong border, 8 px corners) with the line at the title size in the primary text colour
        // (round 190uk: the Browser's key on this platform: GNOME keeps Alt+F8 for resizing windows, LYNX uses Shift+Alt+F8;
        // issue #393: the panels' keys from the live key map, as the platform writes them: ⌥F8 on a Mac)
        const auto text = trKeys ("{0} Playlist   {1} Channel Rack   {2} Piano Roll   {3} Mixer   {4} Browser",
                                  { ui::keytext::action ("panel.playlist"), ui::keytext::action ("panel.channelRack"), ui::keytext::action ("panel.pianoRoll"),
                                    ui::keytext::action ("panel.mixer"), ui::keytext::action ("panel.browser") });
        const auto area = room.reduced (20);
        const juce::Font lineFont (font (type::title));
        const auto textWidth = textcache::stringWidth (lineFont, text);
        const auto width = juce::jmin ((float) area.getWidth(), textWidth + 48.0f);
        const auto card = area.toFloat().withSizeKeepingCentre (width, lineFont.getHeight() + 30.0f);
        g.setColour (colour::bg2.withAlpha (0.96f));
        g.fillRoundedRectangle (card, 8.0f);
        g.setColour (colour::borderStrong);
        g.drawRoundedRectangle (card.reduced (0.5f), 8.0f, 1.0f);
        g.setFont (lineFont);
        g.setColour (colour::textPrimary);
        if (! emptyworkspace::doubleClick)
        {
            g.drawFittedText (text, card.toNearestInt().reduced (16, 0), juce::Justification::centred, 1, 1.0f);
            return;
        }
        // round 190so (issue #305, LYNX extra, on): a double click here shows the Playlist; the card's second line says so
        const auto second = tr ("Double-click here to show the Playlist");
        const juce::Font secondFont (font (type::body));
        const auto tall = card.withSizeKeepingCentre (card.getWidth(), lineFont.getHeight() + secondFont.getHeight() + 36.0f);
        g.setColour (colour::bg2.withAlpha (0.96f));
        g.fillRoundedRectangle (tall, 8.0f);
        g.setColour (colour::borderStrong);
        g.drawRoundedRectangle (tall.reduced (0.5f), 8.0f, 1.0f);
        auto inner = tall.toNearestInt().reduced (16, 14);
        g.setColour (colour::textPrimary);
        g.drawFittedText (text, inner.removeFromTop ((int) std::ceil (lineFont.getHeight())), juce::Justification::centred, 1, 1.0f);
        inner.removeFromTop (6);
        g.setFont (secondFont);
        g.setColour (colour::textSecondary);
        g.drawFittedText (second, inner, juce::Justification::centred, 1, 1.0f);
    }
}

// Round 190so (issue #305, LYNX extra "Double-click the empty workspace to show the Playlist", on): FL 2026 does nothing on a
// double click there (live check 190so); here it shows the Playlist (and brings it to the front)
void Workspace::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! emptyworkspace::doubleClick || e.eventComponent != this || ! e.mods.isLeftButtonDown())
        return;
    show (Panel::playlist);
}

void Workspace::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == this && e.mods.isMiddleButtonDown() && onMiddleClick)
        onMiddleClick();
}

void Workspace::resetLayout()
{
    layout = workspace::Layout::makeDefault (juce::jmax (1, getWidth()), juce::jmax (1, getHeight()));
    layoutReady = true;
    pristine = true;
    restoredState.clear();
    applyLayout();

    if (onDefaultLayout)
        onDefaultLayout();
}

int Workspace::bringBackOffscreen()
{
    const auto moved = layout.bringBackOffscreen();
    applyLayout();
    return moved;
}

juce::String Workspace::getLayoutText() const
{
    return juce::String (layout.serialise());
}

bool Workspace::applyLayoutText (const juce::String& text)
{
    if (! layoutReady)
    {
        if (! workspace::Layout::parse (text.toStdString(), 1000, 1000))
            return false;

        pendingState = text;
        return true;
    }

    const auto parsed = workspace::Layout::parse (text.toStdString(), getWidth(), getHeight());

    if (! parsed)
        return false;

    layout = *parsed;
    pristine = false;
    restoredState = text;
    applyLayout();
    return true;
}

juce::File Workspace::layoutsFolder()
{
    return PluginHost::settingsFolder().getChildFile ("layouts");
}

bool Workspace::saveLayoutAs (const juce::String& name)
{
    const auto folder = layoutsFolder();
    folder.createDirectory();
    return safewrite::replaceWithText (folder.getChildFile (juce::File::createLegalFileName (name) + ".txt"), getLayoutText());
}

bool Workspace::loadLayout (const juce::File& file)
{
    return applyLayoutText (file.loadFileAsString());
}

void Workspace::setPersistent (bool shouldPersist)
{
    persistent = shouldPersist;

    if (persistent && ! layoutReady)
        pendingState = (safewrite::flushPendingWrites(), stateFile().loadFileAsString()); // (round 190wv: a save still on its way lands first)
}

void Workspace::saveState (bool wait)
{
    if (persistent && layoutReady)
        safewrite::replaceWithTextLater (stateFile(), getLayoutText());
    if (wait)
        safewrite::flushPendingWrites();
}
} // namespace lynx
