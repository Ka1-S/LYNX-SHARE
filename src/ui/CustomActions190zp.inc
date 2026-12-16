// Round 190zp-c (ledger C-palette 3a8b63; core/CustomActions.h): Custom actions — a user's named list of command-palette
// actions run in order as one (REAPER's custom actions, round 190zc's option a). Nine slots = the key-map actions
// custom.1 .. custom.9 (no keys by default; Manage shortcuts binds one, as any action). The palette lists the named ones
// ("Custom: <name>") and "Custom actions..." (this window). Kept per user in custom-actions.json; never in a project.
// Included at the end of MainComponent.cpp (outside any namespace: it opens lynx).

namespace lynx
{
namespace customui
{
juce::File file() { return platform::settingsFile ("custom-actions.json"); }

customactions::Set& set()
{
    static customactions::Set s;
    static bool read = false;
    if (! read)
    {
        read = true;
        const auto root = lynx::safejson::parse (file().loadFileAsString());
        if (const auto* list = root["actions"].getArray())
            for (int i = 0; i < juce::jmin (list->size(), customactions::slots); ++i)
            {
                auto& a = s.actions[(std::size_t) i];
                a.name = (*list)[i]["name"].toString().toStdString();
                if (const auto* steps = (*list)[i]["steps"].getArray())
                    for (const auto& st : *steps)
                        customactions::addStep (s, i, st.toString().toStdString());
            }
    }
    return s;
}

void save()
{
    juce::Array<juce::var> list;
    for (const auto& a : set().actions)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", juce::String::fromUTF8 (a.name.c_str()));
        juce::Array<juce::var> steps;
        for (const auto& st : a.steps)
            steps.add (juce::String::fromUTF8 (st.c_str()));
        o->setProperty ("steps", steps);
        list.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("version", 1);
    root->setProperty ("actions", list);
    file().getParentDirectory().createDirectory();
    file().replaceWithText (juce::JSON::toString (juce::var (root), true));
}

juce::String nameOf (int slot)
{
    const auto& a = set().actions[(std::size_t) slot];
    return a.name.empty() ? tr ("Custom action {0}", { juce::String (slot + 1) }) : juce::String::fromUTF8 (a.name.c_str());
}

// The window: a slot, its name, its steps (in order) and the palette's entries to add from
class Panel final : public juce::Component, private juce::ListBoxModel
{
public:
    struct Host
    {
        std::function<std::vector<PaletteItem>()> items;   // the palette's entries (to pick steps from)
        std::function<juce::String (const std::string&)> textOf; // a step's shown name
        std::function<void (int slot)> run;
    };
    explicit Panel (Host h) : host (std::move (h))
    {
        for (int i = 0; i < customactions::slots; ++i)
            slotBox.addItem (nameOf (i), i + 1);
        slotBox.setSelectedId (1, juce::dontSendNotification);
        slotBox.onChange = [this] { showSlot(); };
        slotBox.setTitle (tr ("Custom actions"));
        addAndMakeVisible (slotBox);
        nameLabel.setText (tr ("Name"), juce::dontSendNotification);
        addAndMakeVisible (nameLabel);
        name.setTitle (tr ("Name"));
        name.onTextChange = [this] {
            set().actions[(std::size_t) slot()].name = name.getText().trim().toStdString();
            slotBox.changeItemText (slot() + 1, nameOf (slot()));
            save();
        };
        addAndMakeVisible (name);
        runButton.setButtonText (tr ("Run"));
        runButton.onClick = [this] {
            if (host.run)
                host.run (slot());
        };
        addAndMakeVisible (runButton);
        stepsLabel.setText (tr ("Steps, in order"), juce::dontSendNotification);
        addAndMakeVisible (stepsLabel);
        steps.setModel (&stepsModel);
        steps.setTitle (tr ("Steps, in order"));
        addAndMakeVisible (steps);
        removeButton.setButtonText (tr ("Remove last step"));
        removeButton.onClick = [this] {
            customactions::removeLastStep (set(), slot());
            save();
            showSlot();
        };
        addAndMakeVisible (removeButton);
        search.setTextToShowWhenEmpty (tr ("Search actions"), theme::colour::textDisabled);
        search.setTitle (tr ("Search actions"));
        search.onTextChange = [this] { filter(); };
        search.onReturnKey = [this] { addSelected(); };
        addAndMakeVisible (search);
        results.setModel (this);
        results.setTitle (tr ("Search actions"));
        addAndMakeVisible (results);
        addButton.setButtonText (tr ("Add step"));
        addButton.onClick = [this] { addSelected(); };
        addAndMakeVisible (addButton);
        note.setText (tr ("A key for it: Manage shortcuts, \"Custom action {0}\"", { juce::String (1) }), juce::dontSendNotification);
        note.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (note);
        all = host.items ? host.items() : std::vector<PaletteItem> {};
        all.erase (std::remove_if (all.begin(), all.end(), [] (const PaletteItem& p) {
                       return p.run == nullptr || p.entry.kind == actionsearch::Kind::recent || customactions::slotOf (p.entry.id) >= 0
                              || p.entry.id.rfind ("customui:", 0) == 0;
                   }),
                   all.end());
        filter();
        showSlot();
        setSize (720, 440);
    }

    int slot() const { return juce::jlimit (0, customactions::slots - 1, slotBox.getSelectedId() - 1); }
    void selectSlotForCheck (int s) { slotBox.setSelectedId (s + 1, juce::sendNotificationSync); }
    void searchForCheck (const juce::String& text) { search.setText (text, true); }
    int resultCountForCheck() const { return (int) shown.size(); }
    void addFirstResultForCheck()
    {
        results.selectRow (0);
        addSelected();
    }
    juce::StringArray stepTextsForCheck() const
    {
        juce::StringArray out;
        for (const auto& st : set().actions[(std::size_t) slot()].steps)
            out.add (host.textOf ? host.textOf (st) : juce::String (st));
        return out;
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        auto top = r.removeFromTop (28);
        slotBox.setBounds (top.removeFromLeft (220));
        top.removeFromLeft (12);
        nameLabel.setBounds (top.removeFromLeft (juce::jmax (40, juce::roundToInt (juce::GlyphArrangement::getStringWidth (nameLabel.getFont(), nameLabel.getText()))) + 8));
        runButton.setBounds (top.removeFromRight (80));
        top.removeFromRight (8);
        name.setBounds (top);
        r.removeFromTop (10);
        note.setBounds (r.removeFromBottom (22));
        auto left = r.removeFromLeft (r.getWidth() / 2 - 6);
        r.removeFromLeft (12);
        stepsLabel.setBounds (left.removeFromTop (22));
        removeButton.setBounds (left.removeFromBottom (28).removeFromLeft (160));
        left.removeFromBottom (6);
        steps.setBounds (left);
        search.setBounds (r.removeFromTop (26));
        r.removeFromTop (6);
        addButton.setBounds (r.removeFromBottom (28).removeFromLeft (120));
        r.removeFromBottom (6);
        results.setBounds (r);
    }

private:
    // the results (this model) and the steps (stepsModel)
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size()))
            return;
        const auto& e = all[(std::size_t) shown[(std::size_t) row]].entry;
        if (selected)
            g.fillAll (theme::colour::accent.withAlpha (theme::alpha::wash));
        // the place on the right (at most a third of the row), the action's text in what is left (no overlap)
        const auto where = juce::String::fromUTF8 (e.where.c_str());
        const auto small = theme::font (theme::type::caption);
        const auto whereW = juce::jmin (w / 3, juce::roundToInt (juce::GlyphArrangement::getStringWidth (small, where)) + 4);
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::body));
        g.drawText (juce::String::fromUTF8 (e.text.c_str()), 6, 0, juce::jmax (0, w - 18 - whereW), h, juce::Justification::centredLeft, true);
        g.setColour (theme::colour::textSecondary);
        g.setFont (small);
        g.drawText (where, w - 6 - whereW, 0, whereW, h, juce::Justification::centredRight, true);
    }
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { addSelected(); }

    struct StepsModel final : public juce::ListBoxModel
    {
        Panel& owner;
        explicit StepsModel (Panel& o) : owner (o) {}
        int getNumRows() override { return (int) set().actions[(std::size_t) owner.slot()].steps.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            const auto& list = set().actions[(std::size_t) owner.slot()].steps;
            if (! juce::isPositiveAndBelow (row, (int) list.size()))
                return;
            if (selected)
                g.fillAll (theme::colour::accent.withAlpha (theme::alpha::wash));
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::body));
            const auto text = owner.host.textOf ? owner.host.textOf (list[(std::size_t) row]) : juce::String (list[(std::size_t) row]);
            g.drawText (juce::String (row + 1) + ". " + text, 6, 0, w - 12, h, juce::Justification::centredLeft, true);
        }
    };

    void filter()
    {
        shown.clear();
        const auto q = search.getText().trim().toLowerCase();
        for (int i = 0; i < (int) all.size() && (int) shown.size() < 300; ++i)
        {
            const auto& e = all[(std::size_t) i].entry;
            if (q.isEmpty() || juce::String::fromUTF8 (e.text.c_str()).toLowerCase().contains (q) || juce::String (e.english).toLowerCase().contains (q)
                || juce::String::fromUTF8 (e.where.c_str()).toLowerCase().contains (q))
                shown.push_back (i);
        }
        results.updateContent();
        results.selectRow (0);
        results.repaint();
    }
    void addSelected()
    {
        const auto row = results.getSelectedRow();
        if (! juce::isPositiveAndBelow (row, (int) shown.size()))
            return;
        customactions::addStep (set(), slot(), all[(std::size_t) shown[(std::size_t) row]].entry.id);
        save();
        showSlot();
    }
    void showSlot()
    {
        name.setText (juce::String::fromUTF8 (set().actions[(std::size_t) slot()].name.c_str()), juce::dontSendNotification);
        steps.updateContent();
        steps.repaint();
        runButton.setEnabled (set().used (slot()));
        removeButton.setEnabled (set().used (slot()));
        note.setText (tr ("A key for it: Manage shortcuts, \"Custom action {0}\"", { juce::String (slot() + 1) }), juce::dontSendNotification);
    }

    Host host;
    std::vector<PaletteItem> all;
    std::vector<int> shown;
    StepsModel stepsModel { *this };
    juce::ComboBox slotBox;
    juce::Label nameLabel, stepsLabel, note;
    juce::TextEditor name, search;
    juce::TextButton runButton, removeButton, addButton;
    juce::ListBox steps, results;
};
} // namespace customui

bool MainComponent::runCustomAction (int slot)
{
    const auto ran = customactions::run (customui::set(), slot, [this] (const std::string& id) {
        auto item = resolvePaletteEntry (id);
        return item.run != nullptr && item.entry.enabled && item.run();
    });
    const auto all = customui::set().used (slot) ? (int) customui::set().actions[(std::size_t) slot].steps.size() : 0;
    if (ran < all || all == 0)
        ui::postHint ({ tr ("{0}: can't run now", { customui::nameOf (slot) }), {}, false, false }, 3000);
    return all > 0 && ran == all;
}

void MainComponent::addCustomActionsToPalette (std::vector<PaletteItem>& items)
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    // the key map's custom.N rows (listed with every action): the unused slots leave the palette, the used ones show
    // their names (Manage shortcuts keeps all nine, to bind keys)
    items.erase (std::remove_if (items.begin(), items.end(),
                                 [] (const PaletteItem& p) {
                                     const auto slot = customactions::slotOf (p.entry.id);
                                     return slot >= 0 && ! customui::set().used (slot);
                                 }),
                 items.end());
    for (auto& p : items)
        if (const auto slot = customactions::slotOf (p.entry.id); slot >= 0)
        {
            p.entry.text = tr ("Custom: {0}", { customui::nameOf (slot) }).toStdString();
            p.entry.english = "Custom: " + customui::set().actions[(std::size_t) slot].name;
            p.entry.where = tr ("Custom actions").toStdString();
            p.run = [safe, slot] { return safe != nullptr && safe->runCustomAction (slot); };
        }
    PaletteItem editor;
    editor.entry.id = "customui:edit";
    editor.entry.text = tr ("Custom actions...").toStdString();
    editor.entry.english = "Custom actions...";
    editor.entry.where = tr ("Custom actions").toStdString();
    editor.run = [safe] {
        if (safe != nullptr)
            safe->showCustomActions();
        return safe != nullptr;
    };
    items.push_back (std::move (editor));
}

void MainComponent::showCustomActions()
{
    if (auto* open = findToolWindow ("custom-actions"))
    {
        open->toFront (true);
        return;
    }
    openToolWindow (makeCustomActionsPanel(), tr ("Custom actions"), "custom-actions", true);
}

std::unique_ptr<juce::Component> MainComponent::makeCustomActionsPanel()
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    customui::Panel::Host host;
    host.items = [safe] { return safe != nullptr ? safe->commandPaletteItems() : std::vector<PaletteItem> {}; };
    host.textOf = [safe] (const std::string& id) {
        if (safe == nullptr)
            return juce::String (id);
        const auto item = safe->resolvePaletteEntry (id);
        return item.entry.text.empty() ? juce::String (id) + " (" + tr ("not found") + ")" : juce::String::fromUTF8 (item.entry.text.c_str());
    };
    host.run = [safe] (int slot) {
        if (safe != nullptr)
            safe->runCustomAction (slot);
    };
    return std::make_unique<customui::Panel> (std::move (host));
}

void MainComponent::customActionForCheck (int slot, const juce::String& name, const std::vector<std::string>& steps)
{
    if (slot < 0 || slot >= customactions::slots)
        return;
    auto& a = customui::set().actions[(std::size_t) slot];
    a.name = name.toStdString();
    a.steps.clear();
    for (const auto& st : steps)
        customactions::addStep (customui::set(), slot, st);
    customui::save();
}
} // namespace lynx
