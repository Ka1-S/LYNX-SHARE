// Round 190ss (0.1.33 block C, the customisation group; design /mnt/e/lynx-work/custom_190ss/DESIGN.md), included at the end of
// MainComponent.cpp:
//  - #297 the user's own toolbar presets, with FL 2026's names (toolbar menu › Presets: "Factory presets", "User presets",
//    "Save preset as...", "Delete preset"; FL's live check 11-29, raw/fl-09c.png). They keep the whole look: panels, order,
//    One row, Grouped, Separators, icon size, widths set by hand and the pinned actions (core/ToolbarLayout.h toString).
//  - #352 the actions pinned from the command palette (a row's right-click › Pin to toolbar): their own row under the
//    toolbar while something is pinned, or the Pinned actions panel when the user shows it.
//  - #306 the Working time panel (hidden by default).
//  - #307 a middle click on the typing keyboard button opens the instrument it plays (FL does nothing on that click).
//  - nynsai: the toolbar's panels resized by hand in its edit mode (toolbar::EditOverlay; FL's hint, position, pattern,
//    output monitor panels).
// Nothing here paints or ticks while unused: no pins = no row; the panel hidden = no timer; the pins' states are asked for
// only when they show and something changed.

#include "ui/MainComponent.h" // (included at the end of MainComponent.cpp)

#include "core/LynxExtras.h"
#include "core/TrackHeaderLayout.h"
#include "core/ViewExtras.h"
#include "platform/Paths.h"

namespace lynx
{
namespace
{
// Issue #459 (round 190wc): a pin as a menu item (the » chip's menu, the toolbar's "⋯" and overflow submenus). A click or
// Enter runs it; a right-click opens the pin's own menu (Run, Name and info..., Move, Unpin), as a right-click on its chip does.
// JUCE runs a menu item on the release of any button, so the item notes which button pressed it (`rightClick`, read by
// the item's action). A greyed pin is never run by the menu: its right-click opens the pin's menu from here.
class PinMenuItem final : public juce::PopupMenu::CustomComponent
{
public:
    PinMenuItem (juce::String t, bool enabled, bool ticked, std::shared_ptr<bool> right, std::function<void()> menu)
        : juce::PopupMenu::CustomComponent (true), text (std::move (t)), active (enabled), tick (ticked), rightClick (std::move (right)),
          openMenu (std::move (menu))
    {
    }
    void getIdealSize (int& width, int& height) override
    {
        getLookAndFeel().getIdealPopupMenuItemSize (text, false, theme::menus::itemHeight(), width, height);
    }
    void paint (juce::Graphics& g) override
    {
        getLookAndFeel().drawPopupMenuItem (g, getLocalBounds(), false, active, active && isItemHighlighted(), tick, false, text, {}, nullptr, nullptr);
    }
    void mouseDown (const juce::MouseEvent& e) override { *rightClick = e.mods.isPopupMenu(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (active || ! e.mods.isPopupMenu() || ! openMenu)
            return;
        juce::PopupMenu::dismissAllActiveMenus();
        juce::MessageManager::callAsync (openMenu);
    }
    // the checks: a press of the item as a mouse button would make it (true = the right one)
    void pressFor (bool right) { *rightClick = right; }

private:
    juce::String text;
    bool active, tick;
    std::shared_ptr<bool> rightClick;
    std::function<void()> openMenu;
};
} // namespace

// A one-line text box (the generator presets' "Save preset" box, ui/GeneratorPresetMenu)
void MainComponent::askText (juce::Component& owner, const juce::String& title, const juce::String& initial, std::function<void (const juce::String&)> done)
{
    auto* window = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, &owner);
    window->addTextEditor ("name", initial);
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::Component> safe (&owner);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([window, safe, done = std::move (done)] (int result) {
        const auto text = window->getTextEditorContents ("name").trim();
        if (result != 1 || text.isEmpty() || safe == nullptr || ! done)
            return;
        done (text);
    }), true);
}

// Round 193b (#553): a pin's name and the note its tooltip ends with, from its menu's and Customize's "Name and info..."
void MainComponent::askPinTexts (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) toolbarLayout.pins.size()))
        return;
    struct InfoField final : public juce::Component
    {
        InfoField()
        {
            label.setText (tr ("Info (the last line of its tooltip)"), juce::dontSendNotification);
            label.setFont (theme::font (theme::type::small));
            label.setColour (juce::Label::textColourId, theme::colour::textSecondary);
            label.setBorderSize ({});
            text.setComponentID ("pin.info");
            text.setMultiLine (true, true);
            text.setReturnKeyStartsNewLine (false); // (Return is OK, as in the name's field)
            text.setInputRestrictions (toolbarlayout::maxPinInfo);
            text.setTitle (label.getText());
            text.setFont (theme::font (theme::type::body)); // (as the name's field)
            addAndMakeVisible (label);
            addAndMakeVisible (text);
            setSize (412, 92);
        }
        void resized() override
        {
            auto r = getLocalBounds();
            label.setBounds (r.removeFromTop (20));
            text.setBounds (r);
        }
        juce::Label label;
        juce::TextEditor text;
    };
    const auto pin = toolbarLayout.pins[(std::size_t) index];
    auto info = std::make_shared<InfoField>();
    info->text.setText (lynx::utf8text::toJuce (pin.info), false);
    auto* window = new ui::dialog::Alert (tr ("Name and info of the pinned action"), {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", lynx::utf8text::toJuce (pin.name), tr ("Name"));
    window->addCustomComponent (info.get());
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    info->text.onReturnKey = [window] { window->exitModalState (1); };
    info->text.onEscapeKey = [window] { window->exitModalState (0); };
    const juce::Component::SafePointer<MainComponent> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([window, info, safe, pin] (int result) {
        if (result != 1 || safe == nullptr)
            return;
        auto layout = safe->toolbarLayout;
        const auto at = layout.indexOfPin (pin.id); // (it may have moved meanwhile)
        if (at < 0)
            return;
        auto& changed = layout.pins[(std::size_t) at];
        if (const auto name = window->getTextEditorContents ("name").trim().toStdString(); ! name.empty() && name != pin.name)
        {
            changed.name = name;
            changed.renamed = true;
        }
        changed.info = info->text.getText().replaceCharacters ("\r\n\t", "   ").trim().toStdString();
        safe->setToolbarLayout (layout);
    }), true);
}

void MainComponent::initCustomise()
{
    for (auto* c : std::initializer_list<juce::Component*> { &pinnedBar, &workTimePanel })
    {
        addChildComponent (c);
        c->setMouseClickGrabsKeyboardFocus (false);
    }
    pinnedBar.setComponentID ("toolbar.pinned");
    workTimePanel.setComponentID ("toolbar.worktime");
    const juce::Component::SafePointer<MainComponent> safe (this);

    // #306: the saved total plus this session; "since save" = what the next save adds
    workTimePanel.totalSeconds = [safe] { return safe != nullptr ? safe->engine.workSecondsNow() : 0.0; };
    workTimePanel.sessionSeconds = [safe] {
        return safe != nullptr ? juce::jmax (0.0, safe->engine.workSecondsNow() - safe->engine.getSong().info.workSeconds) : 0.0;
    };
    workTimePanel.onMenu = [safe] {
        if (safe != nullptr)
            safe->showWorkTimeMenu();
    };

    // #352
    pinnedBar.onRun = [safe] (int i) {
        if (safe != nullptr)
            safe->runPin (i);
    };
    pinnedBar.onMenu = [safe] (int i) {
        if (safe != nullptr)
            safe->showPinMenu (i);
    };
    pinnedBar.onBarMenu = [safe] {
        if (safe != nullptr)
            safe->pinnedBarMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&safe->pinnedBar).withMousePosition());
    };
    pinnedBar.onWantStates = [safe] {
        if (safe != nullptr)
            safe->refreshPinStates();
    };
    pinnedBar.onMove = [safe] (int from, int to) {
        if (safe == nullptr)
            return;
        // (round 190xm, #458: the places on the shown page; the other pages' pins keep theirs)
        auto layout = safe->toolbarLayout;
        layout.movePinOnPage (layout.shownPinPage(), from, to);
        safe->setToolbarLayout (layout);
    };
    pinnedBar.onMore = [safe] (int first) {
        if (safe == nullptr)
            return;
        juce::PopupMenu menu;
        const auto all = safe->pinnedActionsMenu();
        // (round 190xm, #458: the shown page's pins from the chip `first` on; the menu has one item per pin, in order)
        const auto onPage = safe->toolbarLayout.pinsOnPage (safe->toolbarLayout.shownPinPage());
        int index = 0;
        for (juce::PopupMenu::MenuItemIterator it (all); it.next();)
            if (it.getItem().action != nullptr)
                if (const auto at = std::find (onPage.begin(), onPage.end(), index++); at != onPage.end() && at - onPage.begin() >= first)
                    menu.addItem (it.getItem());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&safe->pinnedBar).withMousePosition());
    };
    // round 190xm (#458): the pin pages
    pinnedBar.onPage = [safe] (int page) {
        if (safe != nullptr)
            safe->showPinPage (page);
    };
    pinnedBar.onPageMenu = [safe] {
        if (safe != nullptr)
            safe->showPinPagesMenu();
    };
    pinnedBar.onPinToPage = [safe] (int pin, int page) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (pin, (int) safe->toolbarLayout.pins.size()))
            return;
        auto layout = safe->toolbarLayout;
        layout.pins[(std::size_t) pin].page = juce::jlimit (0, layout.pinPageCount() - 1, page);
        safe->setToolbarLayout (layout);
        ui::postHint ({ tr ("Moved to page {0}: {1}", { juce::String (page + 1), lynx::utf8text::toJuce (layout.pins[(std::size_t) pin].name) }) }, 2500);
    };
    // the palette's row menu and its pins
    ActionSearchOverlay::rowMenuHook() = [safe] (juce::PopupMenu& menu, const actionsearch::Entry& e) {
        if (safe == nullptr || ! toolbarextras::pinnedActions || e.kind == actionsearch::Kind::recent)
            return;
        const auto pinned = safe->isPinned (e.id);
        // (issue #429, round 190vm: one name, the tick shows the state)
        menu.addItem (tr ("Pin to toolbar"), true, pinned, [safe, id = e.id, name = lynx::utf8text::toJuce (e.text)] {
            if (safe != nullptr)
                safe->pinAction (id, name);
        });
    };
    ActionSearchOverlay::pinnedHook() = [safe] (const std::string& id) { return safe != nullptr && toolbarextras::pinnedActions && safe->isPinned (id); };

    // #307
    typingPianoButton.onMiddleClick = [safe] {
        if (safe != nullptr && toolbarextras::keyboardMiddleClick) // (off: nothing, as in FL)
            safe->openPlayedInstrument();
    };
}

// --- #297: presets ---------------------------------------------------------------------------------------------------------

juce::File MainComponent::userPresetsFile() { return platform::settingsFile ("toolbar-presets.txt"); }

void MainComponent::readUserPresets()
{
    if (std::exchange (userPresetsRead, true) || ! persistent)
        return; // (an off-screen window, --selftest and the shots: in memory only)
    userPresets = toolbarlayout::presetsFromText (userPresetsFile().loadFileAsString().toStdString(), toolbarLayout.uiScale);
}

void MainComponent::writeUserPresets()
{
    if (! persistent)
        return;
    userPresetsFile().replaceWithText (lynx::utf8text::toJuce (toolbarlayout::presetsToText (userPresets)));
}

void MainComponent::addPresetItems (juce::PopupMenu& presets)
{
    readUserPresets();
    const auto mine = toolbarlayout::matchingUserPreset (userPresets, toolbarLayout);
    const auto factory = mine >= 0 ? toolbarlayout::presetCount : toolbarlayout::matchingPreset (toolbarLayout);
    presets.addSectionHeader (tr ("Factory presets"));
    for (int p = 0; p < toolbarlayout::presetCount; ++p)
        presets.addItem (tr (toolbarlayout::presetName ((toolbarlayout::Preset) p)), true, factory == p, [this, p] {
            auto layout = toolbarlayout::applyPreset (toolbarLayout, (toolbarlayout::Preset) p);
            layout.visible = true;
            setToolbarLayout (layout);
        });
    if (! userPresets.empty())
    {
        presets.addSectionHeader (tr ("User presets"));
        for (int i = 0; i < (int) userPresets.size(); ++i)
            presets.addItem (lynx::utf8text::toJuce (userPresets[(std::size_t) i].name), true, mine == i, [this, i] {
                if (juce::isPositiveAndBelow (i, (int) userPresets.size()))
                    setToolbarLayout (toolbarlayout::applyUserPreset (toolbarLayout, userPresets[(std::size_t) i]));
            });
    }
    presets.addSeparator();
    presets.addItem (tr ("Save preset as..."), [this] { savePresetAs(); });
    presets.addItem (tr ("Delete preset"), mine >= 0, false, [this, mine] { deleteUserPreset (mine); });
    presets.addItem (tr ("Manage presets..."), [this] { showCustomize (0); });
}

void MainComponent::savePresetAs (std::function<void()> then)
{
    readUserPresets();
    const auto mine = toolbarlayout::matchingUserPreset (userPresets, toolbarLayout);
    const auto initial = mine >= 0 ? lynx::utf8text::toJuce (userPresets[(std::size_t) mine].name) : tr ("My toolbar");
    askText (*this, tr ("Save preset as"), initial, [safe = juce::Component::SafePointer<MainComponent> (this), then] (const juce::String& name) {
        if (safe == nullptr)
            return;
        const auto store = [safe, name, then] {
            if (safe == nullptr)
                return;
            toolbarlayout::savePreset (safe->userPresets, name.toStdString(), safe->toolbarLayout);
            safe->writeUserPresets();
            if (safe->toolbarEditor != nullptr)
                safe->toolbarEditor->layoutChanged(); // (the edit tray's preset box lists it)
            ui::postHint ({ tr ("Toolbar preset saved: {0}", { name }) }, 3000);
            if (then)
                then();
        };
        const auto exists = std::any_of (safe->userPresets.begin(), safe->userPresets.end(),
                                         [&name] (const auto& p) { return lynx::utf8text::toJuce (p.name).equalsIgnoreCase (name); });
        if (! exists)
            return store();
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Save preset as"),
                                            tr ("A toolbar preset named \"{0}\" exists. Replace it?", { name }), tr ("Replace"), tr ("Cancel"), safe.getComponent(),
                                            juce::ModalCallbackFunction::create ([store] (int r) {
                                                if (r == 1)
                                                    store();
                                            }));
    });
}

void MainComponent::deleteUserPreset (int index)
{
    readUserPresets();
    if (! juce::isPositiveAndBelow (index, (int) userPresets.size()))
        return;
    const auto name = lynx::utf8text::toJuce (userPresets[(std::size_t) index].name);
    userPresets.erase (userPresets.begin() + index);
    writeUserPresets();
    if (toolbarEditor != nullptr)
        toolbarEditor->layoutChanged();
    ui::postHint ({ tr ("Toolbar preset deleted: {0}", { name }) }, 3000);
}

// --- #352: pinned actions ------------------------------------------------------------------------------------------------

void MainComponent::pinAction (const std::string& id, const juce::String& name)
{
    auto layout = toolbarLayout;
    if (const auto at = layout.indexOfPin (id); at >= 0)
    {
        layout.pins.erase (layout.pins.begin() + at);
        ui::postHint ({ tr ("Unpinned from the toolbar: {0}", { name }) }, 3000);
    }
    else
    {
        layout.pins.push_back ({ id, name.toStdString(), false });
        layout.pins.back().page = layout.shownPinPage(); // (round 190xm, #458: on the page shown)
        layout.visible = true;
        ui::postHint ({ tr ("Pinned to the toolbar: {0}", { name }) }, 3000);
    }
    setToolbarLayout (layout);
}

// A palette entry by its id, built from the one place it comes from (one menu, the key map, the extras), not the whole
// palette; the palette's own list as the last resort. A missing entry has no `run` (the pin shows greyed).
PaletteItem MainComponent::resolvePaletteEntry (const std::string& id)
{
    const auto find = [&id] (std::vector<PaletteItem>& items) -> PaletteItem {
        for (auto& p : items)
            if (p.entry.id == id)
                return std::move (p);
        return {};
    };
    std::vector<PaletteItem> items;
    if (id.rfind ("menu:", 0) == 0)
    {
        // "menu:File > Export > MP3 file...": the menu named first (a main menu, or a panel's own menu)
        // (round 190ss: the path is English since the coordinator's review; a name of the bar is matched by its English key)
        const auto path = juce::String::fromUTF8 (id.c_str() + 5);
        const auto top = path.upToFirstOccurrenceOf (" > ", false, false);
        const juce::ScopedValueSetter<bool> indexingNames (indexingMenusForPalette, true); // (round 190xw: PATTERNS too)
        const auto names = getMenuBarNames();
        auto index = -1;
        for (int i = 0; i < names.size() && index < 0; ++i)
            if (englishMenuPath (names[i]) == top || names[i] == top)
                index = i;
        if (index >= 0)
        {
            addMenuItems (items, getMenuForIndex (index, names[index]), names[index]);
            menuBar.getProperties().set ("lynxOneColumnMenu", false); // (as the palette: getMenuForIndex set it for the View menu)
        }
        else
        {
            const std::pair<Panel, const char*> panels[] = { { Panel::playlist, TR_NOOP ("Playlist") }, { Panel::channelRack, TR_NOOP ("Channel Rack") },
                                                             { Panel::pianoRoll, TR_NOOP ("Piano Roll") }, { Panel::mixer, TR_NOOP ("Mixer") },
                                                             { Panel::browser, TR_NOOP ("Browser") } };
            for (const auto& [panel, name] : panels)
                if (juce::String (name) == top || tr (name) == top || englishMenuPath (tr (name)) == top)
                {
                    const juce::ScopedValueSetter<bool> indexing (indexingMenusForPalette, true);
                    juce::PopupMenu own;
                    addPanelMenuItems (panel, own);
                    addMenuItems (items, own, tr (name));
                }
        }
        return find (items);
    }
    if (id.rfind ("extra:", 0) == 0)
    {
        const auto extraId = id.substr (6);
        for (const auto& x : extras::items)
            if (x.id == extraId)
            {
                PaletteItem p;
                p.entry.kind = actionsearch::Kind::extra;
                p.entry.id = id;
                p.entry.text = tr (std::string (x.title).c_str()).toStdString();
                p.entry.state = (lynxExtraOn (engine, settingsHooks(), extraId) ? tr ("on") : tr ("off")).toStdString();
                const juce::Component::SafePointer<MainComponent> safe (this);
                p.run = [safe, extraId] {
                    if (safe == nullptr)
                        return false;
                    const auto hooks = safe->settingsHooks();
                    setLynxExtra (safe->engine, hooks, extraId, ! lynxExtraOn (safe->engine, hooks, extraId), true);
                    return true;
                };
                return p;
            }
        return {};
    }
    if (id.find (':') == std::string::npos) // a key-map action
    {
        for (auto& e : actionSearchEntries (keyMap))
            if (e.id == id)
            {
                PaletteItem p;
                p.entry = std::move (e);
                if (const auto on = keyActionOn (id); on >= 0) // (round 190xm, #438: a window it opens is open: the pin is lit)
                    p.entry.state = (on == 1 ? tr ("on") : tr ("off")).toStdString();
                const juce::Component::SafePointer<MainComponent> safe (this);
                p.run = [safe, id] { return safe != nullptr && safe->runAction (id); };
                return p;
            }
        return {};
    }
    items = commandPaletteItems(); // (settings pages and options: the palette's own list)
    return find (items);
}

void MainComponent::runPin (int index)
{
    if (! std::exchange (pinsMigrated, true))
        migratePins();
    if (! juce::isPositiveAndBelow (index, (int) toolbarLayout.pins.size()))
        return;
    ++pinsRun190wc;
    const auto pin = toolbarLayout.pins[(std::size_t) index];
    auto item = resolvePaletteEntry (pin.id);
    const auto name = lynx::utf8text::toJuce (pin.name);
    if (item.run == nullptr || ! item.entry.enabled || ! item.run())
        ui::postHint ({ tr ("{0}: can't run now", { name }), {}, false, false }, 3000);
    else
    {
        pinnedBar.flash (index); // (round 190xm, #438: the chip lights in the accent and fades)
        auto& recent = ActionSearchOverlay::recentIds(); // (as a run from the palette: it goes first there)
        recent.erase (std::remove (recent.begin(), recent.end(), pin.id), recent.end());
        recent.insert (recent.begin(), pin.id);
    }
    // its state after the run (a switch turned on or off), once the action's own messages have run
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
        {
            safe->pinStatesStamp = 0;
            safe->refreshPinStates();
        }
    });
}

// Round 190ss (coordinator review): pins of menu items saved before their ids were English ("menu:Datei > Neu"), read
// back into the English path when the current language's table knows the parts and the item is there; saved at once
void MainComponent::migratePins()
{
    auto layout = toolbarLayout;
    bool changed = false;
    for (auto& pin : layout.pins)
    {
        if (pin.id.rfind ("menu:", 0) != 0)
            continue;
        const auto shown = juce::String::fromUTF8 (pin.id.c_str() + 5);
        const auto english = ("menu:" + englishMenuPath (shown)).toStdString();
        if (english == pin.id || layout.indexOfPin (english) >= 0)
            continue;
        if (resolvePaletteEntry (english).run != nullptr)
        {
            pin.id = english;
            changed = true;
        }
    }
    if (changed)
        setToolbarLayout (layout);
}

void MainComponent::refreshPinStates()
{
    // issue #433 (round 190vu): never while the constructor runs. A pin's state is asked through its menu (a pin of
    // "File > ..." builds the whole File menu), and the menus reach members made later in the constructor (the live
    // session manager): with "File > Start page..." pinned, every start of 0.1.33 crashed in the constructor's first
    // layout. The constructor's end asks them once (menusReady).
    if (! menusReady || toolbarLayout.pins.empty() || ! toolbarextras::pinnedActions)
        return;
    if (! std::exchange (pinsMigrated, true))
        migratePins();
    std::vector<toolbar::PinnedBar::State> states;
    // (round 190xm: the shown page's pins only, #458; with their shortcuts, #425)
    for (const auto index : toolbarLayout.pinsOnPage (toolbarLayout.shownPinPage()))
    {
        const auto& pin = toolbarLayout.pins[(std::size_t) index];
        const auto item = resolvePaletteEntry (pin.id);
        toolbar::PinnedBar::State st;
        st.enabled = item.run != nullptr && item.entry.enabled;
        st.lit = item.entry.state == tr ("on").toStdString();
        st.keys = lynx::utf8text::toJuce (item.entry.keys).upToFirstOccurrenceOf ("   ", false, false).trim(); // (the first one)
        st.function = lynx::utf8text::toJuce (item.entry.text); // (#553)
        if (item.run == nullptr)
            st.why = tr ("this action isn't there now: its menu item, LYNX extra or setting may be off");
        else if (! item.entry.enabled)
            st.why = tr ("it is greyed in its menu too");
        states.push_back (st);
    }
    pinnedBar.setStates (std::move (states));
    pinStatesStamp = engine.getPublishCount();
    pinWindowsStamp = toolWindowsStamp(); // (round 190xm, #438)
}

juce::PopupMenu MainComponent::pinnedActionsMenu()
{
    if (! std::exchange (pinsMigrated, true))
        migratePins();
    juce::PopupMenu menu;
    for (int i = 0; i < (int) toolbarLayout.pins.size(); ++i)
    {
        const auto& pin = toolbarLayout.pins[(std::size_t) i];
        const auto item = resolvePaletteEntry (pin.id);
        juce::PopupMenu::Item entry (lynx::utf8text::toJuce (pin.name));
        entry.isEnabled = item.run != nullptr && item.entry.enabled;
        entry.isTicked = item.entry.state == tr ("on").toStdString();
        // issue #459 (round 190wc): a right-click opens the pin's menu, as on its chip, instead of running it
        const juce::Component::SafePointer<MainComponent> safe (this);
        const auto openMenu = [safe, i] {
            if (safe != nullptr)
                safe->showPinMenu (i);
        };
        auto right = std::make_shared<bool> (false);
        entry.customComponent = new PinMenuItem (entry.text, entry.isEnabled, entry.isTicked, right, openMenu);
        entry.action = [safe, i, right, openMenu] {
            if (safe == nullptr)
                return;
            if (std::exchange (*right, false))
                openMenu();
            else
                safe->runPin (i);
        };
        menu.addItem (std::move (entry));
    }
    if (toolbarLayout.pins.empty())
        menu.addItem (tr ("Nothing pinned: right-click a row of the command palette › Pin to toolbar"), false, false, [] {});
    menu.addSeparator();
    menu.addItem (tr ("Pinned actions..."), [this] { showCustomize (1); });
    return menu;
}

void MainComponent::showPinMenu (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) toolbarLayout.pins.size()))
        return;
    const juce::Component::SafePointer<MainComponent> safe (this);
    const auto edit = [safe, index] (std::function<void (toolbarlayout::Layout&)> change) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (index, (int) safe->toolbarLayout.pins.size()))
            return;
        auto layout = safe->toolbarLayout;
        change (layout);
        safe->setToolbarLayout (layout);
    };
    const auto count = (int) toolbarLayout.pins.size();
    juce::PopupMenu menu;
    menu.addItem (tr ("Run"), [safe, index] {
        if (safe != nullptr)
            safe->runPin (index);
    });
    menu.addItem (tr ("Name and info..."), [safe, index] { // (#553)
        if (safe != nullptr)
            safe->askPinTexts (index);
    });
    // (round 190xm, #458: beside it on its page)
    const auto left = toolbarLayout.pinNeighbour (index, -1), right = toolbarLayout.pinNeighbour (index, 1);
    juce::ignoreUnused (count);
    menu.addItem (tr ("Move left"), left >= 0, false, [edit, index, left] { edit ([index, left] (toolbarlayout::Layout& l) { std::swap (l.pins[(std::size_t) index], l.pins[(std::size_t) left]); }); });
    menu.addItem (tr ("Move right"), right >= 0, false,
                  [edit, index, right] { edit ([index, right] (toolbarlayout::Layout& l) { std::swap (l.pins[(std::size_t) index], l.pins[(std::size_t) right]); }); });
    addPinItems190xm (menu, index); // (round 190xm: #430 Set color, #458 Move to page)
    menu.addSeparator();
    menu.addItem (tr ("Unpin"), [edit, index] { edit ([index] (toolbarlayout::Layout& l) { l.pins.erase (l.pins.begin() + index); }); });
    menu.addSeparator();
    menu.addItem (tr ("Show them as a toolbar panel"), true, toolbarLayout.isShown (toolbarlayout::Group::pinned), [edit] {
        edit ([] (toolbarlayout::Layout& l) { l.setShown (toolbarlayout::Group::pinned, ! l.isShown (toolbarlayout::Group::pinned)); });
    });
    menu.addItem (tr ("Pinned actions..."), [safe] {
        if (safe != nullptr)
            safe->showCustomize (1);
    });
    lastPinMenu190wc = index;
    menu.showMenuAsync (pinMenuOptions (index));
}

// where a pin's menu opens (issue #459: also from a menu, while the pins' row or panel may be hidden: then at the mouse
// only): at the mouse, as every right-click menu, or under its button when the mouse is not on it (issue #552: the target
// component, set after the mouse position, sent it to the row's left end)
juce::PopupMenu::Options MainComponent::pinMenuOptions (int index) const
{
    auto options = juce::PopupMenu::Options();
    if (! pinnedBar.isShowing())
        return options.withMousePosition();
    options = options.withTargetComponent (const_cast<toolbar::PinnedBar*> (&pinnedBar)).withMousePosition();
    for (int chip = 0; pinnedBar.pinIndexOf (chip) >= 0; ++chip)
        if (const auto r = pinnedBar.chipBounds (chip); pinnedBar.pinIndexOf (chip) == index && ! r.isEmpty())
            if (const auto onScreen = pinnedBar.localAreaToGlobal (r); ! onScreen.contains (juce::Desktop::getMousePosition()))
                return options.withTargetScreenArea (onScreen);
    return options;
}

void MainComponent::placePinnedRow()
{
    if (pinRowHeight > 0)
    {
        pinnedBar.caption = true;
        pinnedBar.setRows (1);
        pinnedBar.framed = toolbarLayout.grouped;
        pinnedBar.setBounds (4, toolbarHeight - pinRowHeight - 1, juce::jmax (0, getWidth() - 8), pinRowHeight);
        if (! pinnedBar.isVisible())
        {
            pinnedBar.setVisible (true);
            refreshPinStates();
        }
        return;
    }
    if (panelBounds[(std::size_t) toolbarlayout::Group::pinned].isEmpty() && pinnedBar.isVisible())
        pinnedBar.setVisible (false);
}

// the pinned bar's own right-click menu (round 190zp-c: a builder, so the checks read it)
juce::PopupMenu MainComponent::pinnedBarMenu()
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    juce::PopupMenu menu;
    menu.addItem (tr ("Pinned actions..."), [safe] {
        if (safe != nullptr)
            safe->showCustomize (1);
    });
    menu.addItem (tr ("Open the command palette to pin more"), [safe] {
        if (safe != nullptr)
            safe->showActionSearch();
    });
    menu.addSeparator();
    safe->addPinPageItems (menu); // (round 190xm: #458 the pages, #425 the shortcuts)
    menu.addSeparator();
    menu.addItem (tr ("Show them as a toolbar panel"), true, safe->toolbarLayout.isShown (toolbarlayout::Group::pinned), [safe] {
        if (safe == nullptr)
            return;
        auto layout = safe->toolbarLayout;
        layout.setShown (toolbarlayout::Group::pinned, ! layout.isShown (toolbarlayout::Group::pinned));
        safe->setToolbarLayout (layout);
    });
    return menu;
}

// --- #306 ----------------------------------------------------------------------------------------------------------------

void MainComponent::showWorkTimeMenu() { workTimeMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&workTimePanel)); }

juce::PopupMenu MainComponent::workTimeMenu() // (round 190zp-c: a builder, so the checks read it)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Working time") + ": " + toolbar::WorkTimePanel::format (engine.workSecondsNow()));
    menu.addItem (tr ("Reset working time..."), [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe == nullptr)
            return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Reset working time"),
                                            tr ("The project's working time starts again at 0:00:00 (Project info's \"Reset working time\")."), tr ("Reset"),
                                            tr ("Cancel"), safe.getComponent(), juce::ModalCallbackFunction::create ([safe] (int r) {
                                                if (r == 1 && safe != nullptr)
                                                {
                                                    safe->engine.resetWorkTime();
                                                    safe->workTimePanel.update();
                                                }
                                            }));
    });
    menu.addItem (tr ("Project info..."), [this] { openSettings ((int) SettingsPage::info); });
    menu.addSeparator();
    menu.addItem (tr ("Hide this panel"), [this] {
        auto layout = toolbarLayout;
        layout.setShown (toolbarlayout::Group::worktime, false);
        setToolbarLayout (layout);
    });
    return menu;
}

// --- #307 ----------------------------------------------------------------------------------------------------------------

void MainComponent::openPlayedInstrument()
{
    // the typing keyboard plays the selected channels (keyPressed: engine.getSelectedChannels()); the first one's window
    const auto selected = engine.getSelectedChannels();
    const auto& channels = engine.getSong().channels;
    const auto channel = selected.empty() ? -1 : selected.front();
    if (! juce::isPositiveAndBelow (channel, (int) channels.size()))
    {
        if (! workspace.isPanelVisible (Panel::channelRack))
            workspace.show (Panel::channelRack);
        ui::postHint ({ tr ("No channel is selected: the Channel rack shows the channels to pick one") }, 3000);
        return;
    }
    rack.toggleEditor (channel, true);
    ui::postHint ({ tr ("The instrument the typing keyboard plays: {0}", { lynx::utf8text::toJuce (channels[(std::size_t) channel].name) }) }, 2500);
}

// --- hand widths ---------------------------------------------------------------------------------------------------------

int MainComponent::handWidth (toolbarlayout::Group g, int natural, int least) const
{
    const auto w = toolbarLayout.widthOf (g);
    return w > 0 ? juce::jmax (least, w) : natural;
}
} // namespace lynx
