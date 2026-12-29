// Round 190zp sub-round B (audit C-browser:2.25:1ef910; Live 12 captures 190zp raw/lb-*.png, lead GUI session 2): Live's Browser
// parts the Clip-launch layout's Browser lacked, in Live's look only (the Pattern and Simple layouts keep FL's / BandLab's):
//  - a search shows Live's yellow "Results" bar with Clear and Add Label (lb-search-kick.png; Info View "Add Label — Adds the
//    current search results and active filters into a user label in the browser's sidebar", lb-savesearch-hover.png); the
//    label goes under Library, named after the search (lb03-c.png; LYNX opens its rename box at once); its menu: Rename, Remove
//    from Sidebar, Default Icon and an icon grid (lb-label-menu.png);
//  - the content's bottom row "Tags: <the selected item's tags> Add..." (lb-sample-rclick.png), Add... an inline field
//    ("Assign New Tag", lb-tag-add.png);
//  - the columns menu on the Name header (right-click, or its "⋯"; lb-columns-rclick.png / lb-columns-dots.png): Date
//    Modified, Size, Type, Rank (LYNX has no search rank: greyed), Place, Hide All Extra Columns, Show File Extensions;
//  - an item's menu starts with Show in Places, Show in Explorer, Show Similar Files (lb-sample-rclick.png; the colour labels
//    after them were round 190cy's).
// The labels and the columns are the user's (browser-live.txt in the settings folder, core/BrowserLabels.h), never in a project.
// Included at the end of BrowserComponent.cpp. Nothing here paints while idle.

juce::File BrowserComponent::liveStateFile()
{
    return PluginHost::settingsFolder().getChildFile ("browser-live.txt");
}

browserlabels::State& BrowserComponent::liveState()
{
    static browserlabels::State state = [] {
        const auto file = liveStateFile();
        return readPrefs && safewrite::existsLatest (file) ? browserlabels::fromText (safewrite::loadTextLatest (file).toStdString()) : browserlabels::State {};
    }();
    return state;
}

void BrowserComponent::saveLiveState()
{
    if (! readPrefs) // (--shots / checks: the profile's file is not written either)
        return;
    liveStateFile().getParentDirectory().createDirectory();
    safewrite::saveWithoutSync (liveStateFile(), lynx::utf8text::toJuce (browserlabels::toText (liveState())));
}

void BrowserComponent::liveStateChanged()
{
    for (auto* b : liveBrowsers())
        if (b->liveLayout)
        {
            b->sidebar->refresh();
            b->resized();
            b->tree->repaint();
            b->results->repaint();
            b->repaint();
        }
}

bool BrowserComponent::liveSearchShown() const
{
    return liveLayout && (searchBox.getText().trim().isNotEmpty() || tagFilterActive());
}

void BrowserComponent::syncLiveResultsBar()
{
    if (liveSearchShown() != ! liveResultsBar.isEmpty())
    {
        resized();
        repaint();
    }
}

Icon BrowserComponent::liveLabelIcon (int icon)
{
    // LYNX's vectors for Live's icon grid (Default Icon = the first)
    static constexpr Icon icons[] = { Icon::filter, Icon::folder, Icon::note, Icon::audioFile, Icon::preset, Icon::plugin,
                                      Icon::drumBrush, Icon::keyboard, Icon::mic, Icon::loop };
    return icons[(std::size_t) juce::jlimit (0, (int) std::size (icons) - 1, icon)];
}

void BrowserComponent::addLiveLabelFromSearch()
{
    if (! liveLayout)
        return;
    auto& state = liveState();
    browserlabels::Label label;
    label.query = searchBox.getText().trim().toStdString();
    label.name = browserlabels::newName (state.labels, label.query);
    label.category = (int) liveSelection.category;
    label.path = liveSelection.path;
    state.labels.push_back (label);
    saveLiveState();
    liveLabel = (int) state.labels.size() - 1;
    liveStateChanged();
    if (! labelRenameSkipped)
        renameLiveLabel (liveLabel); // (Live: the new label in rename mode)
}

void BrowserComponent::showLiveLabel (int label)
{
    const auto& labels = liveState().labels;
    if (! juce::isPositiveAndBelow (label, (int) labels.size()))
        return;
    const auto l = labels[(std::size_t) label];
    browserplaces::Entry entry;
    entry.category = (browserplaces::Category) juce::jlimit (0, (int) browserplaces::Category::addFolder - 1, l.category);
    entry.group = entry.category >= browserplaces::Category::packs ? browserplaces::Group::places : browserplaces::Group::library;
    entry.path = l.path;
    entry.label = browserplaces::categoryLabel (entry.category);
    searchBox.setText (lynx::utf8text::toJuce (l.query), juce::dontSendNotification);
    showLiveEntry (entry);
    liveLabel = label; // (after showLiveEntry, which forgets the label)
    sidebar->repaint();
    runSearch();
}

void BrowserComponent::renameLiveLabel (int label)
{
    if (! juce::isPositiveAndBelow (label, (int) liveState().labels.size()))
        return;
    auto* window = new juce::AlertWindow (tr ("Rename"), {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", lynx::utf8text::toJuce (liveState().labels[(std::size_t) label].name));
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([window, label] (int result) {
        const auto name = window->getTextEditorContents ("name").trim();
        if (result != 1 || name.isEmpty() || ! juce::isPositiveAndBelow (label, (int) liveState().labels.size()))
            return;
        liveState().labels[(std::size_t) label].name = name.toStdString();
        saveLiveState();
        liveStateChanged();
    }), true);
}

void BrowserComponent::removeLiveLabel (int label)
{
    auto& labels = liveState().labels;
    if (! juce::isPositiveAndBelow (label, (int) labels.size()))
        return;
    labels.erase (labels.begin() + label);
    saveLiveState();
    for (auto* b : liveBrowsers())
        b->liveLabel = b->liveLabel == label ? -1 : b->liveLabel > label ? b->liveLabel - 1 : b->liveLabel;
    liveStateChanged();
}

juce::PopupMenu BrowserComponent::liveLabelMenu (int label)
{
    juce::PopupMenu menu;
    if (! juce::isPositiveAndBelow (label, (int) liveState().labels.size()))
        return menu;
    juce::Component::SafePointer<BrowserComponent> safe (this);
    // (Live writes Ctrl+R beside Rename; the sidebar takes no keys in LYNX, so no key is shown)
    menu.addItem (tr ("Rename"), [safe, label] {
        if (safe != nullptr)
            safe->renameLiveLabel (label);
    });
    menu.addItem (tr ("Remove from Sidebar"), [safe, label] {
        if (safe != nullptr)
            safe->removeLiveLabel (label);
    });
    menu.addSeparator();
    const auto current = liveState().labels[(std::size_t) label].icon;
    menu.addItem (tr ("Default Icon"), true, current == 0, [label] {
        liveState().labels[(std::size_t) label].icon = 0;
        saveLiveState();
        liveStateChanged();
    });
    for (int icon = 1; icon < 10; ++icon)
    {
        juce::PopupMenu::Item item;
        item.text = juce::String::repeatedString (" ", 1); // (an icon of the grid: its picture says it)
        item.isTicked = current == icon;
        constexpr int px = 32;
        juce::Image picture (juce::Image::ARGB, px, px, true);
        {
            juce::Graphics g (picture);
            icons::draw (g, liveLabelIcon (icon), juce::Rectangle<float> (4.0f, 4.0f, px - 8.0f, px - 8.0f), theme::colour::textPrimary);
        }
        item.setImage (std::make_unique<juce::DrawableImage> (picture));
        item.action = [label, icon] {
            if (! juce::isPositiveAndBelow (label, (int) liveState().labels.size()))
                return;
            liveState().labels[(std::size_t) label].icon = icon;
            saveLiveState();
            liveStateChanged();
        };
        menu.addItem (std::move (item));
        if (icon == 5)
            menu.addColumnBreak();
    }
    return menu;
}

juce::PopupMenu BrowserComponent::liveColumnsMenu()
{
    juce::PopupMenu menu;
    const auto c = liveState().columns;
    const auto toggle = [] (bool browserlabels::Columns::*field) {
        return [field] {
            auto& columns = liveState().columns;
            columns.*field = ! (columns.*field);
            saveLiveState();
            liveStateChanged();
        };
    };
    menu.addItem (tr ("Date Modified"), true, c.dateModified, toggle (&browserlabels::Columns::dateModified));
    menu.addItem (tr ("Size"), true, c.size, toggle (&browserlabels::Columns::size));
    menu.addItem (tr ("Type"), true, c.type, toggle (&browserlabels::Columns::type));
    menu.addItem (tr ("Rank"), false, false, [] {}); // (Live's search rank: LYNX's search has none)
    menu.addItem (tr ("Place"), true, c.place, toggle (&browserlabels::Columns::place));
    menu.addSeparator();
    menu.addItem (tr ("Hide All Extra Columns"), c.any(), false, [] {
        auto& columns = liveState().columns;
        columns.dateModified = columns.size = columns.type = columns.place = false;
        saveLiveState();
        liveStateChanged();
    });
    menu.addItem (tr ("Show File Extensions"), true, c.extensions, toggle (&browserlabels::Columns::extensions));
    return menu;
}

// The extra columns' widths, right to left from the row's end (Place, Type, Size, Date Modified, as Live adds them)
std::vector<std::pair<int, int>> BrowserComponent::liveColumnSlots()
{
    std::vector<std::pair<int, int>> out; // (column id 0 date / 1 size / 2 type / 3 place, width)
    const auto& c = liveState().columns;
    if (c.place)
        out.push_back ({ 3, 84 });
    if (c.type)
        out.push_back ({ 2, 52 });
    if (c.size)
        out.push_back ({ 1, 56 });
    if (c.dateModified)
        out.push_back ({ 0, 104 });
    return out;
}

int BrowserComponent::liveNameMinimum (int width)
{
    return juce::jmin (juce::roundToInt ((float) width * 0.55f), 130);
}

// The columns' places in a list (or its header) `width` px wide, ending 16 px in (the list's scroll bar or the header's
// "⋯"). Name keeps its icon (39 px) and at least liveNameMinimum: the columns take their whole widths in Live's order
// (Date Modified, Size, Type, Place) and those that no longer fit are left out from the right, as a narrow Live Browser
// (lead's review of round 190zp-B: halved columns squeezed the names to "Kick ..." until two rows read the same)
std::vector<BrowserComponent::LiveColumnCell> BrowserComponent::liveColumnCells (int width)
{
    const auto right = width - 16, nameRight = 39 + liveNameMinimum (width);
    std::vector<LiveColumnCell> out;
    auto used = 0;
    const auto slots = liveColumnSlots(); // (right to left)
    for (auto it = slots.rbegin(); it != slots.rend(); ++it)
    {
        if (nameRight + used + it->second > right)
            break;
        out.push_back ({ it->first, 0, it->second });
        used += it->second;
    }
    auto x = right - used;
    for (auto& cell : out)
    {
        cell.x = x;
        x += cell.width;
    }
    return out;
}

juce::String BrowserComponent::liveColumnText (int column, const juce::File& file, const juce::File& base)
{
    if (file == juce::File() || file.isDirectory())
        return {};
    switch (column)
    {
        case 0: return file.getLastModificationTime().formatted ("%d %b %Y, %H:%M");
        case 1: return lynx::utf8text::toJuce (browserlabels::sizeText (file.getSize()));
        case 2: return file.getFileExtension().trimCharactersAtStart (".").toUpperCase();
        case 3: return base != juce::File() ? base.getFileName() : file.getParentDirectory().getFileName();
        default: return {};
    }
}

void BrowserComponent::paintLiveParts (juce::Graphics& g)
{
    using namespace theme;
    if (! liveResultsBar.isEmpty()) // Live's yellow Results bar
    {
        g.setColour (colour::warning);
        g.fillRect (liveResultsBar);
        g.setColour (livelook::ink);
        g.setFont (font (type::caption, true));
        g.drawText (tr ("Results"), liveResultsBar.withTrimmedLeft (6), juce::Justification::centredLeft, false);
    }
    if (! liveColumnsDots.isEmpty()) // the Name header's "⋯" (its column titles too)
    {
        g.setColour (colour::textSecondary);
        const auto c = liveColumnsDots.toFloat().getCentre();
        for (int k = -1; k <= 1; ++k)
            g.fillEllipse (juce::Rectangle<float> (2.0f, 2.0f).withCentre ({ c.x + (float) k * 4.0f, c.y }));
        g.setFont (font (type::caption, true));
        for (const auto& cell : liveColumnCells (nameHeader.getWidth()))
        {
            const auto title = cell.id == 0 ? tr ("Date Modified") : cell.id == 1 ? tr ("Size") : cell.id == 2 ? tr ("Type") : tr ("Place");
            const auto box = juce::Rectangle<int> (nameHeader.getX() + cell.x, nameHeader.getY(), cell.width, nameHeader.getHeight() - 1);
            g.setColour (colour::bg3); // (over the "Name" title where the name's room is short)
            g.fillRect (box);
            g.setColour (colour::textSecondary);
            g.drawText (title, box.withTrimmedLeft (4), juce::Justification::centredLeft, true);
        }
    }
    if (! liveTagsRow.isEmpty()) // "Tags: <chips> Add..."
    {
        g.setColour (colour::bg3);
        g.fillRect (liveTagsRow);
        auto row = liveTagsRow.reduced (6, 2);
        g.setFont (font (type::caption));
        g.setColour (colour::textSecondary);
        const auto title = tr ("Tags:");
        g.drawText (title, row.removeFromLeft (juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), title) + 6), juce::Justification::centredLeft, false);
        liveTagChips.clear();
        const auto item = activeList().selectedItem();
        for (const auto& tag : item.empty() ? std::vector<std::string>() : shownTags().tagsOf (item))
        {
            const auto text = lynx::utf8text::toJuce (tag);
            const auto w = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 10;
            if (w > row.getWidth() - 40)
                break;
            const auto chip = row.removeFromLeft (w);
            g.setColour (colour::bg5);
            g.fillRoundedRectangle (chip.toFloat().reduced (0.0f, 1.0f), 2.0f);
            g.setColour (colour::textPrimary);
            g.drawText (text, chip, juce::Justification::centred, false);
            liveTagChips.add (text);
            row.removeFromLeft (4);
        }
        liveTagAdd = row.withWidth (juce::jmin (row.getWidth(), 56));
        g.setColour (item.empty() ? colour::textDisabled : colour::textSecondary);
        if (liveTagField == nullptr || ! liveTagField->isVisible())
            g.drawText (tr ("Add..."), liveTagAdd, juce::Justification::centredLeft, false);
    }
}

bool BrowserComponent::assignLiveTag (const juce::String& tag)
{
    const auto text = tag.trim();
    std::vector<std::string> items;
    auto& list = activeList();
    if (list.marked.size() > 1)
        items = list.marked;
    else if (const auto item = list.selectedItem(); ! item.empty())
        items.push_back (item);
    if (text.isEmpty() || items.empty())
        return false;
    auto changed = false;
    for (const auto& i : items)
        changed = tagStore().set (i, text.toStdString(), true) || changed;
    if (changed)
    {
        saveTags();
        tagsChanged();
    }
    repaint (liveTagsRow);
    return true;
}

void BrowserComponent::startLiveTagField()
{
    if (activeList().selectedItem().empty())
        return;
    if (liveTagField == nullptr)
    {
        liveTagField = std::make_unique<juce::TextEditor>();
        liveTagField->setTitle (tr ("Assign New Tag"));
        liveTagField->onReturnKey = [this] {
            assignLiveTag (liveTagField->getText());
            liveTagField->setVisible (false);
        };
        liveTagField->onEscapeKey = [this] { liveTagField->setVisible (false); };
        liveTagField->onFocusLost = [this] { liveTagField->setVisible (false); };
        addChildComponent (*liveTagField);
    }
    liveTagField->setText ({}, false);
    liveTagField->setBounds (liveTagAdd.withWidth (juce::jmax (90, liveTagAdd.getWidth())).expanded (0, 1));
    liveTagField->setVisible (true);
    liveTagField->grabKeyboardFocus();
}

void BrowserComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! liveLayout)
        return;
    const auto p = e.getPosition();
    if (! nameHeader.isEmpty() && nameHeader.contains (p) && (e.mods.isPopupMenu() || liveColumnsDots.expanded (3).contains (p)))
    {
        liveColumnsMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        return;
    }
    if (! liveTagAdd.isEmpty() && liveTagAdd.contains (p))
        startLiveTagField();
}

juce::StringArray BrowserComponent::liveTagChipsForCheck()
{
    repaint();
    juce::Image image (juce::Image::ARGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), true);
    juce::Graphics g (image);
    paintLiveParts (g); // (the chips are listed while they are painted)
    return liveTagChips;
}
