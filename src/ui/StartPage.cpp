#include "ui/StartPage.h"
#include "engine/SafeText.h"

#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx::startpageui
{
namespace
{
constexpr int pad = 20, rowHeight = 64, templateRowHeight = 50, footerHeight = 44, captionHeight = 28;

juce::String u8 (const std::string& s) { return lynx::utf8text::toJuce (s); }

// the date column, in FL's Welcome window's words (core/StartPage.h)
juce::String whenText (std::int64_t now, std::int64_t then)
{
    const auto a = startpage::ago (now, then);
    using Kind = startpage::Ago::Kind;
    switch (a.kind)
    {
        case Kind::seconds: return tr ("seconds ago");
        case Kind::minutes: return tr ("{0}m ago", { juce::String (a.minutes) });
        case Kind::hours: return tr ("{0}h {1}m ago", { juce::String (a.hours), juce::String (a.minutes) });
        case Kind::days: return a.days == 1 ? tr ("1 day ago") : tr ("{0} days ago", { juce::String (a.days) }); // (round 190sc: FL writes "1 days ago")
        case Kind::unknown: break;
    }
    return {};
}

class CloseButton final : public juce::Button
{
public:
    CloseButton() : juce::Button ("close") { setTooltip (tr ("Close (Esc): keep the project that is open")); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (4.0f);
        if (over || down)
        {
            g.setColour (theme::colour::bg4);
            g.fillRoundedRectangle (r, theme::radius::md);
        }
        r = r.withSizeKeepingCentre (10.0f, 10.0f);
        g.setColour (over ? theme::colour::textPrimary : theme::colour::textSecondary);
        g.drawLine (r.getX(), r.getY(), r.getRight(), r.getBottom(), 1.6f);
        g.drawLine (r.getRight(), r.getY(), r.getX(), r.getBottom(), 1.6f);
    }
};

class Card final : public juce::Component,
                   public juce::DragAndDropContainer, // (issue #418: a template row dragged inside the page)
                   public juce::DragAndDropTarget,
                   private juce::ListBoxModel,
                   private juce::KeyListener
{
public:
    explicit Card (Host h) : host (std::move (h))
    {
        setComponentID ("startpage.card");
        setWantsKeyboardFocus (true);
        now = host.nowMs > 0 ? host.nowMs : juce::Time::currentTimeMillis();

        closeButton.setComponentID ("startpage.close");
        closeButton.onClick = [this] { if (host.close) host.close(); };
        addAndMakeVisible (closeButton);

        search.setTextToShowWhenEmpty (tr ("Search recent projects"), theme::colour::textDisabled);
        search.setFont (theme::font (theme::type::body));
        search.setIndents (28, 6);
        search.setComponentID ("startpage.search");
        search.addKeyListener (this);
        search.onTextChange = [this] { refilter(); };
        search.onReturnKey = [this] { openSelected(); };
        search.onEscapeKey = [this] {
            if (search.getText().isNotEmpty())
                search.clear();
            else if (host.close)
                host.close();
        };
        addAndMakeVisible (search);

        for (auto* list : { &recentList, &templateList })
        {
            list->setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            list->setOutlineThickness (0);
            addAndMakeVisible (*list);
        }
        recentList.setModel (this);
        recentList.setRowHeight (rowHeight);
        recentList.setComponentID ("startpage.recent");
        recentList.addKeyListener (this);
        templateModel.card = this; // (before setModel: the list asks for its rows at once)
        computeOrder(); // (issue #418: the user's order of the templates)
        templateList.setModel (&templateModel);
        templateList.setRowHeight (templateRowHeight);
        templateList.setComponentID ("startpage.templates");
        templateList.setRowSelectedOnMouseDown (false); // (issue #418: a press can start a drag; the click opens on release)

        atStart.setButtonText (tr ("Show the start page when LYNX starts"));
        atStart.setToggleState (host.showAtStart, juce::dontSendNotification);
        atStart.setComponentID ("startpage.atStart");
        atStart.onClick = [this] { if (host.setShowAtStart) host.setShowAtStart (atStart.getToggleState()); };
        addAndMakeVisible (atStart);

        refilter();
    }

    // --- shots / tests (rows: the recent projects shown, "Other projects..." not counted)
    void type (const juce::String& t)
    {
        search.setText (t, juce::dontSendNotification); // (a TextEditor posts its change: filtered here at once)
        refilter();
    }
    // --- issue #418 (round 190vm): the user's order of the templates -------------------------------------------------------
    std::vector<std::string> names() const
    {
        std::vector<std::string> out;
        for (const auto& t : host.templates)
            out.push_back (t.toStdString());
        return out;
    }
    void computeOrder() { order = startpage::orderedEntries (names(), host.templateOrder); }
    int entryAt (int position) const
    {
        return position >= 0 && position < (int) order.size() ? order[(std::size_t) position] : juce::jlimit (0, juce::jmax (0, (int) host.templates.size() - 1), position);
    }
    void moveTemplate (int from, int to) // (positions in the templates, 0 = the first under "New project...")
    {
        const auto n = (int) order.size();
        if (from < 0 || from >= n || from == to)
            return;
        host.templateOrder = startpage::movedEntry (names(), order, from, juce::jlimit (0, n - 1, to));
        computeOrder();
        if (host.saveOrder)
            host.saveOrder (host.templateOrder);
        templateList.updateContent();
        templateList.selectRow (juce::jlimit (0, n - 1, to) + firstTemplateRow());
        templateList.repaint();
    }
    void resetOrder()
    {
        host.templateOrder.clear();
        computeOrder();
        if (host.saveOrder)
            host.saveOrder (host.templateOrder);
        templateList.updateContent();
        templateList.repaint();
    }
    void showTemplateMenu (int row)
    {
        const auto at = row - firstTemplateRow(), n = (int) order.size();
        if (at < 0 || at >= n)
            return;
        juce::PopupMenu menu;
        juce::Component::SafePointer<Card> safe (this);
        menu.addItem (tr ("Move to the top"), at > 0, false, [safe, at] { if (safe != nullptr) safe->moveTemplate (at, 0); });
        menu.addItem (tr ("Move up"), at > 0, false, [safe, at] { if (safe != nullptr) safe->moveTemplate (at, at - 1); });
        menu.addItem (tr ("Move down"), at < n - 1, false, [safe, at] { if (safe != nullptr) safe->moveTemplate (at, at + 1); });
        menu.addSeparator();
        menu.addItem (tr ("Reset the order"), ! host.templateOrder.empty(), false, [safe] { if (safe != nullptr) safe->resetOrder(); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&templateList).withMousePosition());
    }
    int templateRowAt (juce::Point<int> inCard) const
    {
        const auto local = templateList.getLocalPoint (this, inCard);
        auto row = templateList.getRowContainingPosition (local.x, local.y);
        const auto first = firstTemplateRow(), last = first + juce::jmax (0, (int) order.size() - 1);
        if (row < 0)
            row = local.y < 0 ? first : last;
        return juce::jlimit (first, last, row);
    }
    static int draggedRow (const SourceDetails& d)
    {
        const auto text = d.description.toString();
        return text.startsWith ("lynx.startpage.template:") ? text.fromFirstOccurrenceOf (":", false, false).getIntValue() : -1;
    }
    bool isInterestedInDragSource (const SourceDetails& d) override { return draggedRow (d) >= firstTemplateRow(); }
    // round 190zg-A: rows of the left list: 0 "New project...", then the task starters, then the templates
    int firstTemplateRow() const noexcept { return 1 + (int) host.tasks.size(); }
    void itemDragMove (const SourceDetails& d) override
    {
        dragFrom = draggedRow (d);
        dragTo = templateRowAt (d.localPosition);
        templateList.repaint();
    }
    void itemDragExit (const SourceDetails&) override
    {
        dragFrom = dragTo = -1;
        templateList.repaint();
    }
    void itemDropped (const SourceDetails& d) override
    {
        const auto from = draggedRow (d), to = templateRowAt (d.localPosition);
        dragFrom = dragTo = -1;
        moveTemplate (from - firstTemplateRow(), to - firstTemplateRow());
    }
    juce::StringArray templateRows() const
    {
        juce::StringArray out;
        for (std::size_t i = 0; i < order.size(); ++i)
            out.add (host.templates[(std::size_t) order[i]]);
        return out;
    }
    // a click on a row of "Start a new project"
    void runRow (int row)
    {
        const auto first = firstTemplateRow();
        if (row == 0)
        {
            if (host.newProject)
                host.newProject();
        }
        else if (row >= 1 && row < first)
        {
            if (const auto& run = host.tasks[(std::size_t) row - 1].run)
                run();
        }
        else if (row >= first && row - first < (int) host.templates.size() && host.newFromTemplate)
            host.newFromTemplate (entryAt (row - first));
    }
    juce::StringArray startRows() const
    {
        juce::StringArray out { tr ("New project...") };
        for (const auto& t : host.tasks)
            out.add (t.name);
        out.addArray (templateRows());
        return out;
    }
    std::vector<int> order;     // the templates as shown: indices into host.templates
    int dragFrom = -1, dragTo = -1; // (rows of the template list while one is dragged)

    int shownRows() const noexcept { return (int) shown.size(); }
    void selectRow (int r) { recentList.selectRow (r + firstRecentRow()); }
    bool openSelectedNow() { return openSelected(); }
    juce::TextEditor& searchBox() noexcept { return search; }

    void paint (juce::Graphics& g) override
    {
        const auto card = getLocalBounds();
        ui::dialog::paintFrame (g, card.toFloat(), ui::dialog::Kind::overlay, true);
        ui::dialog::paintTitle (g, card, tr ("Start page"));
        // FL's two panels (its Welcome window: "Start a new project" | "Recent projects"), each a darker well with its
        // caption tab
        for (const auto& [panel, caption] : { std::pair { leftPanel, tr ("Start a new project") }, std::pair { rightPanel, tr ("Recent projects") } })
        {
            g.setColour (theme::colour::bg1);
            g.fillRoundedRectangle (panel.toFloat(), theme::radius::md);
            g.setColour (theme::colour::border);
            g.drawRoundedRectangle (panel.toFloat().reduced (0.5f), theme::radius::md, 1.0f);
            g.setFont (theme::font (theme::type::small, true));
            g.setColour (theme::colour::textSecondary);
            g.drawText (caption, panel.withHeight (captionHeight).reduced (12, 0), juce::Justification::centredLeft);
        }
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textDisabled);
        const auto count = search.getText().trim().isEmpty() ? juce::String ((int) host.recent.size())
                                                             : tr ("{0} of {1}", { juce::String ((int) shown.size()), juce::String ((int) host.recent.size()) });
        g.drawText (count, rightPanel.withHeight (captionHeight).reduced (12, 0), juce::Justification::centredRight);
        if (shown.empty() && search.getText().trim().isNotEmpty())
        {
            g.setFont (theme::font (theme::type::body));
            g.drawFittedText (tr ("No recent project matches the search."), recentList.getBounds().withHeight (60).reduced (8, 0), juce::Justification::centred, 2);
        }
        else if (host.recent.empty())
        {
            g.setFont (theme::font (theme::type::body));
            g.drawFittedText (tr ("No recent projects yet: the projects you open or save are listed here."),
                              recentList.getBounds().withTrimmedTop (rowHeight + 8).withHeight (60).reduced (8, 0), juce::Justification::centred, 2);
        }
        g.setColour (theme::colour::border);
        g.fillRect (1, getHeight() - footerHeight, getWidth() - 2, 1);
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textDisabled);
        g.drawText (tr ("Enter: open  ·  Esc: keep the current project"), footerArea.withTrimmedLeft (atStart.getRight() - footerArea.getX() + 12),
                    juce::Justification::centredRight);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        // the magnifier in the search box (LYNX vector)
        const auto b = search.getBounds().toFloat();
        const auto c = juce::Point<float> (b.getX() + 14.0f, b.getCentreY() - 1.0f);
        g.setColour (theme::colour::textSecondary);
        g.drawEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f, 1.5f);
        g.drawLine (c.x + 3.6f, c.y + 3.6f, c.x + 7.0f, c.y + 7.0f, 1.8f);
    }

    void resized() override
    {
        const auto w = getWidth();
        closeButton.setBounds (w - 14 - 30, ui::dialog::accentStrip + 7, 30, 30);
        auto body = getLocalBounds().withTrimmedTop (ui::dialog::titleRowHeight + 1).withTrimmedBottom (footerHeight).reduced (pad, pad - 6);
        leftPanel = body.removeFromLeft ((body.getWidth() - pad) / 2);
        body.removeFromLeft (pad);
        rightPanel = body;
        templateList.setBounds (leftPanel.withTrimmedTop (captionHeight).reduced (6, 4));
        auto right = rightPanel.withTrimmedTop (captionHeight).reduced (6, 4);
        search.setBounds (right.removeFromTop (30));
        right.removeFromTop (6);
        recentList.setBounds (right);
        footerArea = getLocalBounds().removeFromBottom (footerHeight).reduced (pad, 0);
        const auto toggleWidth = juce::jmin (360, footerArea.getWidth() / 2);
        atStart.setBounds (footerArea.withWidth (toggleWidth).withSizeKeepingCentre (toggleWidth, 26).withX (footerArea.getX()));
    }

    void visibilityChanged() override
    {
        if (isShowing())
            focusSearch();
    }
    void parentHierarchyChanged() override
    {
        if (isShowing())
            focusSearch();
    }
    void focusSearch()
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Card> (this)] {
            if (safe != nullptr && safe->isShowing())
                safe->search.grabKeyboardFocus();
        });
    }

    bool keyPressed (const juce::KeyPress& key) override { return handleKey (key); }

private:
    // FL's first row "Other projects..." (only without a search), then the recent projects. Round 190yl (audit
    // C-startPage 6a8fd1): a search that matches nothing keeps the row, so the list never leaves a dead end.
    int firstRecentRow() const noexcept { return search.getText().trim().isEmpty() || shown.empty() ? 1 : 0; }

    static void paintRowBack (juce::Graphics& g, juce::Rectangle<int> area, bool selected)
    {
        g.setColour (selected ? theme::colour::bg3 : theme::colour::bg2);
        g.fillRoundedRectangle (area.toFloat(), theme::radius::md);
        if (selected)
        {
            g.setColour (theme::colour::accent);
            g.fillRoundedRectangle (area.toFloat().withWidth (3.0f), 1.5f);
        }
    }

    // --- the recent list (ListBoxModel)
    int getNumRows() override { return (int) shown.size() + firstRecentRow(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        auto area = juce::Rectangle<int> (0, 0, width, height).reduced (0, 3);
        paintRowBack (g, area, selected);
        area = area.reduced (12, 6);
        const auto titleFont = theme::font (theme::type::body, true), lineFont = theme::font (theme::type::small);
        if (row < firstRecentRow())
        {
            g.setFont (titleFont);
            g.setColour (theme::colour::accent);
            g.drawText (tr ("Other projects..."), area.removeFromTop (20), juce::Justification::centredLeft, true);
            g.setFont (lineFont);
            g.setColour (theme::colour::textSecondary);
            g.drawText (tr ("Choose another project to open"), area.removeFromTop (16), juce::Justification::centredLeft, true);
            return;
        }
        const auto index = row - firstRecentRow();
        if (index < 0 || index >= (int) shown.size())
            return;
        const auto& r = host.recent[(std::size_t) shown[(std::size_t) index]];
        g.setFont (titleFont);
        g.setColour (r.exists ? theme::colour::accent : theme::colour::textDisabled);
        g.drawText (u8 (r.name), area.removeFromTop (20), juce::Justification::centredLeft, true);
        g.setFont (lineFont);
        g.setColour (r.exists ? theme::colour::textSecondary : theme::colour::textDisabled);
        // FL's line: "<size>  <date time>  (<ago>)"
        const auto line = r.exists ? u8 (startpage::sizeText (r.bytes)) + "   " + juce::Time (r.modifiedMs).formatted ("%Y-%m-%d %H:%M:%S") + "   ("
                                         + whenText (now, r.modifiedMs) + ")"
                                   : tr ("Missing");
        g.drawText (line, area.removeFromTop (16), juce::Justification::centredLeft, true);
        g.setColour (theme::colour::textDisabled);
        g.drawText (u8 (r.folder), area.removeFromTop (16), juce::Justification::centredLeft, true);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        recentList.selectRow (row);
        openSelected();
    }
    // round 190yl (audit C-startPage 907248): a recent project's right-click: Open, Locate... (a missing one), Show in
    // folder, Remove from the list
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            return;
        const auto index = row - firstRecentRow();
        if (index < 0 || index >= (int) shown.size())
            return;
        recentList.selectRow (row);
        const auto r = host.recent[(std::size_t) shown[(std::size_t) index]];
        const auto path = u8 (r.path);
        juce::PopupMenu menu;
        menu.addItem (tr ("Open"), r.exists, false, [this] { openSelected(); });
        if (host.locate != nullptr)
            menu.addItem (tr ("Locate..."), ! r.exists, false, [this, path] { host.locate (path); });
        menu.addItem (tr ("Show in folder"), r.exists, false, [path] { juce::File (path).revealToUser(); });
        if (host.forget != nullptr)
        {
            menu.addSeparator();
            menu.addItem (tr ("Remove from the list"), [safe = juce::Component::SafePointer<Card> (this), path] {
                if (safe == nullptr)
                    return;
                safe->host.forget (path);
                auto& list = safe->host.recent;
                list.erase (std::remove_if (list.begin(), list.end(), [&path] (const startpage::Recent& x) { return u8 (x.path) == path; }), list.end());
                safe->refilter();
                safe->recentList.updateContent();
            });
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }
    void returnKeyPressed (int) override { openSelected(); }
    juce::String getTooltipForRow (int row) override
    {
        const auto index = row - firstRecentRow();
        return index >= 0 && index < (int) shown.size() ? u8 (host.recent[(std::size_t) shown[(std::size_t) index]].path) : juce::String();
    }

    // --- the templates ("Start a new project")
    struct TemplateModel final : public juce::ListBoxModel
    {
        Card* card = nullptr;
        int getNumRows() override { return card->firstTemplateRow() + (int) card->host.templates.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
        {
            auto area = juce::Rectangle<int> (0, 0, width, height).reduced (0, 3);
            paintRowBack (g, area, selected);
            area = area.reduced (12, 6);
            // (JUCE may ask for a row past getNumRows(): nothing to draw there)
            if (row < 0 || row >= getNumRows())
                return;
            const auto& details = card->host.templateDetails;
            const auto first = card->firstTemplateRow();
            const auto task = row >= 1 && row < first ? &card->host.tasks[(std::size_t) row - 1] : nullptr; // (round 190zg-A)
            const auto entry = row < first ? -1 : card->entryAt (row - first); // (issue #418: the user's order)
            const auto name = row == 0 ? tr ("New project...") : task != nullptr ? task->name : card->host.templates[(std::size_t) entry];
            const auto detail = row == 0 ? tr ("Choose a template, the tempo and where to save") : task != nullptr ? task->detail
                                         : (entry < (int) details.size() ? details[(std::size_t) entry] : juce::String());
            if (row >= first && card->dragTo == row && card->dragFrom != row) // (issue #418: where a dragged row goes)
            {
                g.setColour (theme::colour::accent);
                g.fillRect (0, card->dragFrom < row ? height - 2 : 0, width, 2);
            }
            g.setFont (theme::font (theme::type::body, true));
            g.setColour (theme::colour::accent);
            g.drawText (name, area.removeFromTop (20), juce::Justification::centredLeft, true);
            g.setFont (theme::font (theme::type::small));
            g.setColour (theme::colour::textSecondary);
            g.drawText (detail, area.removeFromTop (16), juce::Justification::centredLeft, true);
        }
        void listBoxItemClicked (int row, const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) // (issue #418: a template's menu: its place in the list)
            {
                card->showTemplateMenu (row);
                return;
            }
            card->runRow (row);
        }
        // issue #418 (round 190vm): a template row's menu, and a drag that moves it (the list's own drag, a row's image)
        void backgroundClicked (const juce::MouseEvent&) override {}
        juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
        {
            return rows.size() == 1 && rows[0] >= card->firstTemplateRow() ? juce::var ("lynx.startpage.template:" + juce::String (rows[0])) : juce::var();
        }
        juce::String getTooltipForRow (int row) override
        {
            return row >= card->firstTemplateRow() && row < getNumRows() ? tr ("Start a new project from this template (drag it or right-click it to change the order)")
                                                                          : juce::String();
        }
    };

    bool keyPressed (const juce::KeyPress& key, juce::Component*) override { return handleKey (key); }

    bool handleKey (const juce::KeyPress& key)
    {
        const auto code = key.getKeyCode();
        int delta = 0;
        if (code == juce::KeyPress::upKey)
            delta = -1;
        else if (code == juce::KeyPress::downKey)
            delta = 1;
        else if (code == juce::KeyPress::pageUpKey)
            delta = -6;
        else if (code == juce::KeyPress::pageDownKey)
            delta = 6;
        if (delta != 0)
        {
            const auto row = startpage::moveRow (recentList.getSelectedRow(), delta, getNumRows());
            if (row >= 0)
            {
                recentList.selectRow (row);
                recentList.scrollToEnsureRowIsOnscreen (row);
            }
            return true;
        }
        if (key == juce::KeyPress::returnKey)
            return openSelected();
        if (key == juce::KeyPress::escapeKey)
        {
            if (search.getText().isNotEmpty())
                search.clear();
            else if (host.close)
                host.close();
            return true;
        }
        return false;
    }

    void refilter()
    {
        shown = startpage::filter (host.recent, search.getText().toStdString()); // (core lowers it, keeping OR / AND / NOT)
        recentList.updateContent();
        // the first recent project (FL selects the row clicked; Enter opens the selection)
        recentList.selectRow (shown.empty() ? (firstRecentRow() > 0 ? 0 : -1) : firstRecentRow());
        repaint();
    }

    bool openSelected()
    {
        const auto row = recentList.getSelectedRow();
        if (row >= 0 && row < firstRecentRow())
        {
            if (host.openDialog)
                host.openDialog();
            return true;
        }
        const auto index = row - firstRecentRow();
        if (index < 0 || index >= (int) shown.size())
            return false;
        const auto& r = host.recent[(std::size_t) shown[(std::size_t) index]];
        if (host.open)
            host.open (u8 (r.path));
        return true;
    }

    Host host;
    std::int64_t now = 0;
    std::vector<int> shown;
    TemplateModel templateModel; // (before the lists: they go first, their model after them)
    CloseButton closeButton;
    juce::TextEditor search;
    juce::ListBox recentList, templateList;
    juce::ToggleButton atStart;
    juce::Rectangle<int> leftPanel, rightPanel, footerArea;
};

class Overlay final : public juce::Component
{
public:
    explicit Overlay (Host host) : card (std::move (host))
    {
        setComponentID ("startpage.overlay");
        setWantsKeyboardFocus (true);
        addAndMakeVisible (card);
    }

    void paint (juce::Graphics& g) override { ui::dialog::paintDim (g, getLocalBounds()); }

    void resized() override
    {
        const auto area = getLocalBounds().reduced (16);
        card.setBounds (area.withSizeKeepingCentre (juce::jmin (cardWidth, area.getWidth()), juce::jmin (cardHeight, area.getHeight())));
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        card.keyPressed (key);
        return true; // (the window's keys stay with the page while it shows)
    }
    bool keyStateChanged (bool) override { return true; }

    Card card;
};

Card* cardOf (juce::Component& c)
{
    if (auto* card = dynamic_cast<Card*> (&c))
        return card;
    if (auto* overlay = dynamic_cast<Overlay*> (&c))
        return &overlay->card;
    return nullptr;
}
} // namespace

std::unique_ptr<juce::Component> makeOverlay (Host host) { return std::make_unique<Overlay> (std::move (host)); }

std::unique_ptr<juce::Component> makeCard (Host host)
{
    auto card = std::make_unique<Card> (std::move (host));
    card->setSize (cardWidth, cardHeight);
    return card;
}

void typeForSnapshot (juce::Component& c, const juce::String& text)
{
    if (auto* card = cardOf (c))
        card->type (text);
}

int shownRowsForSnapshot (juce::Component& c)
{
    auto* card = cardOf (c);
    return card != nullptr ? card->shownRows() : -1;
}

void selectRowForSnapshot (juce::Component& c, int row)
{
    if (auto* card = cardOf (c))
        card->selectRow (row);
}

bool openSelectedForSnapshot (juce::Component& c)
{
    auto* card = cardOf (c);
    return card != nullptr && card->openSelectedNow();
}

juce::StringArray templateRowsForSnapshot (juce::Component& c)
{
    auto* card = cardOf (c);
    return card != nullptr ? card->templateRows() : juce::StringArray();
}

juce::StringArray startRowsForSnapshot (juce::Component& c)
{
    auto* card = cardOf (c);
    return card != nullptr ? card->startRows() : juce::StringArray();
}

void clickStartRowForSnapshot (juce::Component& c, int row)
{
    if (auto* card = cardOf (c))
        card->runRow (row);
}

void moveTemplateForSnapshot (juce::Component& c, int from, int to)
{
    if (auto* card = cardOf (c))
        card->moveTemplate (from, to);
}

juce::TextEditor* searchBoxForSnapshot (juce::Component& c)
{
    auto* card = cardOf (c);
    return card != nullptr ? &card->searchBox() : nullptr;
}
} // namespace lynx::startpageui
