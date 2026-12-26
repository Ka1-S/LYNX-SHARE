// Round 190xm (0.1.35's GitHub issues, part "pins"), included at the end of MainComponent.cpp after ui/Customise190ss.inc.
// The pinned actions (LYNX's own, round 190ss #352) get:
//  - #458 pin pages: the bar shows one page's pins, with ‹ 1 2 3 › at its right end while there are two or more pages
//    (each page its own set, e.g. one per workflow; core/ToolbarLayout.h Layout::pinPages). A page that does not fit keeps
//    the » chip; pages are made by the user (New page), never by the width, so a page stays the set the user made.
//  - #430 a colour per pin (its menu › Set color: the "Change color" menu of tracks and clips, Default = no colour)
//  - #425 the pins show their shortcuts (PinnedBar), switch: the bar's menu › Show their shortcuts
//  - #438 a pin flashes the accent when it runs (PinnedBar::flash)
// The key-map actions of #424 (clip gain), #449 (Start page), #453 (Manage shortcuts) and the pages' next / previous are
// run by MainComponent::runAction and PlaylistComponent::runAction.

namespace lynx
{
void MainComponent::pinsToBar()
{
    if (! toolbarextras::pinnedActions)
    {
        pinnedBar.setPages (1, 0);
        pinnedBar.setPins ({});
        return;
    }
    const auto page = toolbarLayout.shownPinPage();
    const auto indices = toolbarLayout.pinsOnPage (page);
    std::vector<toolbarlayout::Pin> pins;
    for (const auto i : indices)
        pins.push_back (toolbarLayout.pins[(std::size_t) i]);
    juce::StringArray names;
    for (int p = 0; p < toolbarLayout.pinPageCount(); ++p)
        names.add (lynx::utf8text::toJuce (toolbarLayout.pinPageName (p)));
    pinnedBar.setShowKeys (toolbarLayout.pinKeys);
    pinnedBar.setPages (toolbarLayout.pinPageCount(), page, names);
    pinnedBar.setPins (pins, indices);
}

// #438: the actions that open a window are "on" while it is open (their pins stay lit); -1: an action without a state
int MainComponent::keyActionOn (const std::string& id) const
{
    if (id == "view.shortcutManager")
        return findToolWindow ("shortcuts") != nullptr ? 1 : 0;
    if (id == "view.startPage")
        return isStartPageShowing() ? 1 : 0;
    if (id == "help.shortcuts")
        return helpWindow != nullptr ? 1 : 0;
    if (id == "view.notes")
        return isNotesShowing() ? 1 : 0;
    if (id == "view.lyrics") // (round 190zc-W)
        return isLyricsShowing() ? 1 : 0;
    return -1;
}

void MainComponent::showPinPage (int page)
{
    auto layout = toolbarLayout;
    layout.pinPage = juce::jlimit (0, layout.pinPageCount() - 1, page);
    if (layout.pinPage == toolbarLayout.shownPinPage())
        return;
    setToolbarLayout (layout);
    pinStatesStamp = 0;
    refreshPinStates();
}

void MainComponent::stepPinPage (int delta)
{
    if (toolbarLayout.pinPageCount() <= 1)
    {
        ui::postHint ({ tr ("Pinned actions: one page only (the pinned actions' menu › New page)") }, 2500);
        return;
    }
    auto layout = toolbarLayout;
    layout.stepPinPage (delta);
    showPinPage (layout.pinPage);
    const auto name = lynx::utf8text::toJuce (toolbarLayout.pinPageName (toolbarLayout.shownPinPage()));
    ui::postHint ({ tr ("Page {0} of {1}", { juce::String (toolbarLayout.shownPinPage() + 1), juce::String (toolbarLayout.pinPageCount()) })
                    + (name.isNotEmpty() ? ": " + name : juce::String()) }, 2000);
}

void MainComponent::addPinPageItems (juce::PopupMenu& menu)
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    const auto edit = [safe] (std::function<void (toolbarlayout::Layout&)> change) {
        if (safe == nullptr)
            return;
        auto layout = safe->toolbarLayout;
        change (layout);
        safe->setToolbarLayout (layout);
        safe->pinStatesStamp = 0;
        safe->refreshPinStates();
    };
    const auto count = toolbarLayout.pinPageCount(), shown = toolbarLayout.shownPinPage();
    juce::PopupMenu pages;
    for (int p = 0; p < count; ++p)
    {
        const auto name = lynx::utf8text::toJuce (toolbarLayout.pinPageName (p));
        const auto n = (int) toolbarLayout.pinsOnPage (p).size();
        pages.addItem (tr ("Page {0}", { juce::String (p + 1) }) + (name.isNotEmpty() ? ": " + name : juce::String()) + "  (" + juce::String (n) + ")", true,
                       p == shown, [safe, p] {
                           if (safe != nullptr)
                               safe->showPinPage (p);
                       });
    }
    pages.addSeparator();
    pages.addItem (tr ("New page"), count < toolbarlayout::maxPinPages, false, [edit] { edit ([] (toolbarlayout::Layout& l) { l.addPinPage(); }); });
    pages.addItem (tr ("Rename this page..."), [safe, shown, edit] {
        if (safe == nullptr)
            return;
        askText (*safe, tr ("Rename the pin page"), lynx::utf8text::toJuce (safe->toolbarLayout.pinPageName (shown)),
                 [edit, shown] (const juce::String& name) { edit ([shown, name] (toolbarlayout::Layout& l) { l.setPinPageName (shown, name.toStdString()); }); });
    });
    pages.addItem (tr ("Delete this page (its pins go to the page before it)"), count > 1, false,
                   [edit, shown] { edit ([shown] (toolbarlayout::Layout& l) { l.removePinPage (shown); }); });
    menu.addSubMenu (count > 1 ? tr ("Pin pages ({0})", { juce::String (count) }) : tr ("Pin pages"), pages);
    menu.addItem (tr ("Show their shortcuts"), true, toolbarLayout.pinKeys, [edit] { edit ([] (toolbarlayout::Layout& l) { l.pinKeys = ! l.pinKeys; }); });
}

void MainComponent::showPinPagesMenu()
{
    juce::PopupMenu menu;
    addPinPageItems (menu);
    // (the pages' submenu's items at the top level: a right-click on the page control is about them)
    juce::PopupMenu flat;
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        if (it.getItem().subMenu != nullptr)
        {
            for (juce::PopupMenu::MenuItemIterator sub (*it.getItem().subMenu); sub.next();)
                flat.addItem (sub.getItem());
            flat.addSeparator();
        }
        else
            flat.addItem (it.getItem());
    auto options = juce::PopupMenu::Options();
    if (pinnedBar.isShowing())
        options = options.withTargetComponent (&pinnedBar); // (first: it sets the place too, issue #552)
    flat.showMenuAsync (options.withMousePosition());
}

void MainComponent::addPinItems190xm (juce::PopupMenu& menu, int index)
{
    if (! juce::isPositiveAndBelow (index, (int) toolbarLayout.pins.size()))
        return;
    const juce::Component::SafePointer<MainComponent> safe (this);
    const auto& pin = toolbarLayout.pins[(std::size_t) index];
    const auto id = pin.id;
    // #430: the colour menu of tracks and clips (Default = no colour, LYNX's palette, Custom color...)
    const auto mouse = juce::Rectangle<int> (juce::Desktop::getMousePosition(), juce::Desktop::getMousePosition()).expanded (1);
    menu.addSubMenu (tr ("Set color"), ui::colourMenu (pin.colour, [safe, id] (std::uint32_t colour) {
                         if (safe == nullptr)
                             return;
                         auto layout = safe->toolbarLayout;
                         if (const auto at = layout.indexOfPin (id); at >= 0)
                         {
                             layout.pins[(std::size_t) at].colour = colour;
                             safe->setToolbarLayout (layout);
                         }
                     }, mouse));
    // #458: to another page
    juce::PopupMenu pages;
    const auto count = toolbarLayout.pinPageCount();
    const auto on = juce::jlimit (0, count - 1, pin.page);
    const auto moveTo = [safe, id] (int page, bool newPage) {
        if (safe == nullptr)
            return;
        auto layout = safe->toolbarLayout;
        const auto at = layout.indexOfPin (id);
        if (at < 0 || (newPage && ! layout.addPinPage()))
            return;
        layout.pins[(std::size_t) at].page = newPage ? layout.pinPageCount() - 1 : page;
        layout.pinPage = layout.pins[(std::size_t) at].page; // (the page it went to shows: the user sees where it is)
        safe->setToolbarLayout (layout);
        safe->pinStatesStamp = 0;
        safe->refreshPinStates();
    };
    for (int p = 0; p < count; ++p)
    {
        const auto name = lynx::utf8text::toJuce (toolbarLayout.pinPageName (p));
        pages.addItem (tr ("Page {0}", { juce::String (p + 1) }) + (name.isNotEmpty() ? ": " + name : juce::String()), p != on, p == on, [moveTo, p] { moveTo (p, false); });
    }
    pages.addSeparator();
    pages.addItem (tr ("New page"), count < toolbarlayout::maxPinPages, false, [moveTo] { moveTo (0, true); });
    menu.addSubMenu (tr ("Move to page"), pages);
}
} // namespace lynx
