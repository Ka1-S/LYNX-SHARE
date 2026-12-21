#include "ui/PluginPicker.h"
#include "engine/SafeText.h"

#include <algorithm>
#include <optional>

#include "core/Discover.h"   // (round 191u: menus.lynxCategory)
#include "core/FeatureMap.h" // (round 191u: LYNX's own instruments)
#include "core/PluginCatalog.h"
#include "core/PluginPicks.h"
#include "core/Vfx.h"
#include "ui/DemoMode.h"
#include "ui/I18n.h"
#include "ui/PluginManager.h"
#include "ui/PluginPickerView.h"
#include "ui/QuickPick.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "ui/TextCache.h"
#include "ui/PaintStamp.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"
#include "platform/Paths.h"
#include "core/SafeNumbers.h"

namespace lynx
{
namespace
{
// the catalog's category names, for the translation table (core/PluginCatalog.cpp names them in English)
[[maybe_unused]] const char* const categoryNames[] = { TR_NOOP ("Synth"),     TR_NOOP ("Sampler"),        TR_NOOP ("Drum"),          TR_NOOP ("Piano & keys"),
                                                       TR_NOOP ("Other"),     TR_NOOP ("Delay & reverb"), TR_NOOP ("Distortion"),    TR_NOOP ("Dynamics"),
                                                       TR_NOOP ("EQ & filter"), TR_NOOP ("Modulation"),   TR_NOOP ("Pitch & vocal"), TR_NOOP ("Analyzer"), TR_NOOP ("Visual"),
                                                       TR_NOOP ("Utility") };

const juce::String star = juce::String::fromUTF8 ("\xe2\x98\x85");

// One row of the left column: a filter.
struct Group
{
    enum class Kind { all, favourites, recent, category, heading, vendor, lynx } kind = Kind::all; // (lynx: round 191u)
    std::string value;
    int count = 0;
};

class PluginPicker final : public juce::Component,
                           public demo::CellSource,
                           private juce::TextEditor::Listener,
                           private juce::KeyListener
{
public:
    PluginPicker (AudioEngine& e, bool instruments, std::function<void (PluginRef)> chosen, std::function<void (ChannelDef)> builtIn)
        : engine (e), onChosen (std::move (chosen)), onBuiltIn (std::move (builtIn))
    {
        buildEntries();
        // issue #209: the Bits column from what is known; the plugins nobody looked at yet are read on a background
        // thread (each first read of a plugin's file waits for the virus scanner), and the list follows when it is done
        const auto types = engine.getPluginHost().getKnownPlugins().getTypes();
        refreshPluginBitness (types, [safe = juce::Component::SafePointer<PluginPicker> (this)] {
            if (safe != nullptr)
                safe->bitsChanged();
        });

        for (auto* b : { &instrumentsTab, &effectsTab })
        {
            b->setClickingTogglesState (false);
            b->setColour (juce::TextButton::buttonOnColourId, theme::colour::accentMuted);
            addAndMakeVisible (*b);
        }
        instrumentsTab.onClick = [this] { setKind (true); };
        effectsTab.onClick = [this] { setKind (false); };

        search.setTextToShowWhenEmpty (tr ("Find (name, vendor, format or category)"), theme::colour::textDisabled);
        search.addListener (this);
        search.addKeyListener (this);
        addAndMakeVisible (search);

        groups.onClick = [this] (int row) {
            if (row >= 0 && row < (int) groupRows.size() && groupRows[(std::size_t) row].kind != Group::Kind::heading)
            {
                group = row;
                refresh();
            }
        };
        addAndMakeVisible (groups);
        list.picker = this;
        addAndMakeVisible (list);

        manageButton.onClick = [this] { showPluginManager (engine, {}); };
        scanButton.onClick = [this] { engine.getPluginHost().startBackgroundScan(); };
        addButton.onClick = [this] { choose (list.getSelectedRow()); };
        for (auto* b : { &manageButton, &scanButton, &addButton })
            addAndMakeVisible (*b);
        countLabel.setFont (theme::font (theme::type::small));
        countLabel.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (countLabel);
        // round 190zc-W (C-pluginPicker 899b2a, C03): an empty list says why and what to do ("0 of N" said neither)
        emptyLine.setFont (theme::font (theme::type::body));
        emptyLine.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        emptyLine.setJustificationType (juce::Justification::centredTop);
        emptyLine.setInterceptsMouseClicks (false, false);
        addChildComponent (emptyLine);

        // round 190pl: by component ID for --demo (docs/DEMO_MODE.md); the list's rows are cells (column = the row shown,
        // "name": by the plugin's name)
        setComponentID ("pluginChooser");
        search.setComponentID ("pluginChooser.search");
        instrumentsTab.setComponentID ("pluginChooser.instruments");
        effectsTab.setComponentID ("pluginChooser.effects");
        manageButton.setComponentID ("pluginChooser.manage");
        scanButton.setComponentID ("pluginChooser.scan");
        addButton.setComponentID ("pluginChooser.add");

        setKind (instruments);
        setSize (760, 520);
    }

    juce::Rectangle<int> demoCellBounds (int, int row) const override
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size()))
            return {};
        return getLocalArea (&list, list.getRowPosition (row, true));
    }
    juce::Rectangle<int> demoCellNamed (int, const juce::String& name) const override
    {
        for (int i = 0; i < (int) shown.size(); ++i)
            if (lynx::utf8text::toJuce (entries[(std::size_t) shown[(std::size_t) i]].name) == name)
                return demoCellBounds (0, i);
        return {};
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    // The plugins as the list shows them. FL's Bits column and its "Combine 32 and 64 bit versions" (round 176a; Windows
    // x64, where 32-bit plugins run): from the answers already known (issue #209: no plugin file is opened here), a
    // plugin not looked at yet counts as 64-bit until refreshPluginBitness() says otherwise
    void buildEntries()
    {
        entries.clear();
        const auto& renamed = engine.getPluginHost().pluginNames(); // (the Plugin database's names: "1_EQ", round 165c)
        const auto types = engine.getPluginHost().getKnownPlugins().getTypes();
        std::vector<std::string> bits (types.size());
        if (bridge32Supported())
        {
            std::vector<std::pair<std::string, bool>> builds;
            for (const auto& type : types)
                builds.emplace_back (PluginHost::bitnessKey (type), knownPlugin32Bit (type).value_or (false));
            bits = plugincatalog::combinedBits (builds);
        }
        std::vector<plugincatalog::Entry> builds;
        const auto& host = engine.getPluginHost();
        for (int i = 0; i < types.size(); ++i)
        {
            const auto& type = types.getReference (i);
            if (bridge32Supported() && bits[(std::size_t) i].empty())
                continue; // the 32-bit build of a "32+64" plugin: its 64-bit entry stands for both
            const auto id = type.createIdentifierString().toStdString();
            if (host.isHidden (id))
                continue; // round 190qi: hidden in the Plugin manager (its "Hidden" filter shows it again)
            const auto it = renamed.find (id);
            builds.push_back ({ id, type.name.toStdString(), type.manufacturerName.toStdString(), type.pluginFormatName.toStdString(),
                                type.category.toStdString(), type.isInstrument, it != renamed.end() ? it->second : std::string(),
                                bits[(std::size_t) i] });
        }
        // round 190qi (core/PluginPicks.h): a plugin installed as VST2 / VST3 / CLAP is one row, the build a pick loads
        // (VST3 › CLAP › VST2, round 190rk) standing for the others (a right-click picks another)
        std::vector<pluginpicks::Item> items;
        items.reserve (builds.size());
        for (const auto& b : builds)
            items.push_back ({ b.name, b.vendor, b.format, b.instrument });
        members.clear();
        for (const auto& group : pluginpicks::groupByFormat (items))
        {
            entries.push_back (builds[(std::size_t) group.preferred()]);
            std::vector<plugincatalog::Entry> all;
            for (const auto m : group.members)
                all.push_back (builds[(std::size_t) m]);
            members.push_back (std::move (all));
        }
        if (onBuiltIn) // FL's VFX note effects, built in (round 164b)
            for (const auto kind : vfx::allKinds)
            {
                entries.push_back ({ builtInPrefix + std::to_string ((int) kind), vfx::flName (kind), "LYNX SHARE", "Built-in", "Note effect", true });
                members.push_back ({ entries.back() });
            }
        // round 191u (round 2, item b1; extra menus.lynxCategory): LYNX's own instruments (Helix, Tetra...), listed under
        // the "LYNX SHARE" chip; a pick makes them as the Channel rack's menu does
        if (onBuiltIn && discover::lynxCategoryShown())
            for (const auto& e : quickpick::generatorEntries (engine))
                if (e.available && e.key.rfind ("lynx:gen:", 0) == 0 && featuremap::isOwnPlugin (quickpick::builtinName (e.key)) && ! host.isHidden (e.key))
                {
                    entries.push_back ({ e.key, e.label.toStdString(), "LYNX SHARE", "Built-in", "Synth", true });
                    members.push_back ({ entries.back() });
                }
        // the Category column's text, once (round 190qi: it was worked out from the name on every paint of every row)
        categoryText.clear();
        for (const auto& e : entries)
            categoryText.push_back (tr (juce::String (plugincatalog::categoryOf (e))));
    }

    // the row of entry `index` holds the build `id` (any of its formats)
    int entryWithBuild (const std::string& id) const
    {
        for (int i = 0; i < (int) members.size(); ++i)
            for (const auto& m : members[(std::size_t) i])
                if (m.id == id)
                    return i;
        return -1;
    }

    // the background look at the plugins' files found new answers: the same list, its Bits column (and the "32+64"
    // pairs) as they really are; the filter, the group and the highlighted plugin stay
    void bitsChanged()
    {
        const auto row = list.getSelectedRow();
        const auto selectedId = row >= 0 && row < (int) shown.size() ? entries[(std::size_t) shown[(std::size_t) row]].id : std::string();
        const auto keepGroup = group;
        buildEntries();
        setKind (instruments);
        if (keepGroup < (int) groupRows.size())
        {
            group = keepGroup;
            refresh();
        }
        for (int i = 0; i < (int) shown.size(); ++i)
            if (entries[(std::size_t) shown[(std::size_t) i]].id == selectedId)
            {
                list.selectRow (i);
                break;
            }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10);
        auto top = area.removeFromTop (28);
        instrumentsTab.setBounds (top.removeFromLeft (110));
        top.removeFromLeft (4);
        effectsTab.setBounds (top.removeFromLeft (110));
        top.removeFromLeft (10);
        search.setBounds (top);
        area.removeFromTop (8);
        auto bottom = area.removeFromBottom (28);
        addButton.setBounds (bottom.removeFromRight (90));
        bottom.removeFromRight (6);
        scanButton.setBounds (bottom.removeFromRight (130));
        bottom.removeFromRight (6);
        manageButton.setBounds (bottom.removeFromRight (130));
        countLabel.setBounds (bottom);
        area.removeFromBottom (8);
        groups.setBounds (area.removeFromLeft (190));
        area.removeFromLeft (8);
        list.setBounds (area);
        emptyLine.setBounds (area.reduced (16, 40));
    }

    void parentHierarchyChanged() override
    {
        if (isShowing())
            search.grabKeyboardFocus();
    }

    bool keyPressed (const juce::KeyPress& key) override { return handleKey (key); }
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override { return handleKey (key); }

    // --- the plugin list -------------------------------------------------------------------------------------------
    class PluginList final : public juce::ListBox,
                             private juce::ListBoxModel
    {
    public:
        PluginList()
        {
            setModel (this);
            setRowHeight (22);
            setColour (juce::ListBox::backgroundColourId, theme::colour::bg1);
            setOutlineThickness (0);
            setWantsKeyboardFocus (false);
            setHeaderComponent (std::make_unique<Header>());
        }

        PluginPicker* picker = nullptr;

        // the columns: star, name, vendor, format, bits, category (fractions of the width after the star). Bits (FL's
        // column, round 176a) only where 32-bit plugins run (Windows x64); elsewhere it has no width.
        static constexpr int starWidth = 26, columnCount = 5;
        static juce::Rectangle<int> column (int index, int width, int height)
        {
            // (round 190qi: the Format column holds the format chips of every build of the plugin)
            static const float withBits[] = { 0.0f, 0.38f, 0.58f, 0.76f, 0.83f, 1.0f };
            static const float withoutBits[] = { 0.0f, 0.40f, 0.62f, 0.81f, 0.81f, 1.0f };
            const auto* splits = bridge32Supported() ? withBits : withoutBits;
            const auto rest = (float) (width - starWidth);
            const auto x0 = starWidth + (int) (rest * splits[index]), x1 = starWidth + (int) (rest * splits[index + 1]);
            return { x0 + 6, 0, juce::jmax (0, x1 - x0 - 8), height };
        }

    private:
        struct Header final : public juce::Component
        {
            Header() { setSize (100, 22); }
            void paint (juce::Graphics& g) override
            {
                g.fillAll (theme::colour::bg3);
                g.setColour (theme::colour::textSecondary);
                g.setFont (theme::font (theme::type::caption, true));
                textcache::drawText (g, star, juce::Rectangle<int> (0, 0, starWidth, getHeight()), juce::Justification::centred);
                const juce::String titles[] = { tr ("Name"), tr ("Vendor"), tr ("Format"), bridge32Supported() ? tr ("Bits") : juce::String(), tr ("Category") };
                for (int i = 0; i < columnCount; ++i)
                    textcache::drawText (g, titles[i], column (i, getWidth(), getHeight()), juce::Justification::centredLeft);
                g.setColour (theme::colour::border);
                g.fillRect (0, getHeight() - 1, getWidth(), 1);
            }
        };

        int getNumRows() override { return picker != nullptr ? (int) picker->shown.size() : 0; }

        void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
        {
            if (picker == nullptr || row < 0 || row >= (int) picker->shown.size())
                return;
            const auto& e = picker->entries[(std::size_t) picker->shown[(std::size_t) row]];
            if (selected)
            {
                g.setColour (theme::colour::accentMuted);
                g.fillRect (0, 0, width, height);
            }
            else if (row % 2 == 1)
            {
                g.setColour (theme::colour::bg2.withAlpha (0.45f));
                g.fillRect (0, 0, width, height);
            }
            const auto entryIndex = picker->shown[(std::size_t) row];
            const auto favourite = picker->isFavouriteEntry (entryIndex);
            g.setColour (favourite ? theme::colour::accent : theme::colour::textDisabled.withAlpha (0.5f));
            g.setFont (theme::font (theme::type::body));
            textcache::drawText (g, star, juce::Rectangle<int> (0, 0, starWidth, height), juce::Justification::centred);
            const juce::String cells[] = { lynx::utf8text::toJuce (e.shownName()), lynx::utf8text::toJuce (e.vendor),
                                           {}, lynx::utf8text::toJuce (e.bits),
                                           picker->categoryText[(std::size_t) entryIndex] };
            for (int i = 0; i < columnCount; ++i)
            {
                if (i == 2)
                {
                    // (the colour under the chips: the row's own, over the list's)
                    const auto under = selected ? theme::colour::accentMuted
                                       : row % 2 == 1 ? theme::colour::bg1.overlaidWith (theme::colour::bg2.withAlpha (0.45f)) : theme::colour::bg1;
                    paintFormatChips (g, picker->members[(std::size_t) entryIndex], picker->pickedBuild (row), column (i, width, height), under);
                    continue;
                }
                g.setColour (i == 0 ? theme::colour::textPrimary : theme::colour::textSecondary);
                g.setFont (theme::font (i == 0 ? theme::type::body : theme::type::small));
                textcache::drawText (g, cells[i], column (i, width, height), juce::Justification::centredLeft, true);
            }
        }

        // Round 190qi: the build a pick loads as a chip (the accent's muted fill), the plugin's other formats as outlined
        // chips after it while they fit, else "+n"
        static void paintFormatChips (juce::Graphics& g, const std::vector<plugincatalog::Entry>& builds, int picked, juce::Rectangle<int> area,
                                      juce::Colour under)
        {
            if (builds.empty())
                return;
            const auto font = theme::font (theme::type::caption, true);
            auto x = area.getX();
            const auto chipH = juce::jmin (area.getHeight() - 6, 15), y = area.getCentreY() - chipH / 2;
            const auto first = juce::jlimit (0, (int) builds.size() - 1, picked);
            const auto widthOf = [&font] (const juce::String& text) { return (int) std::ceil (textcache::stringWidth (font, text)) + 8; };
            // (each chip an opaque stamp over the row's colour: drawn once per format, row colour and scale, then copied,
            // ui/PaintStamp.h)
            auto chip = [&] (const juce::String& text, bool main) {
                const auto w = widthOf (text);
                paintstamp::stamp (g, (main ? "pickerchip1|" : "pickerchip0|") + text + juce::String::toHexString ((juce::int64) theme::colour::accentMuted.getARGB()),
                                   { x, y, w, chipH }, [&font, text, main] (juce::Graphics& cg, juce::Rectangle<float> box) {
                    if (main)
                    {
                        cg.setColour (theme::colour::accentMuted);
                        cg.fillRoundedRectangle (box, 3.0f);
                        cg.setColour (theme::colour::textPrimary);
                    }
                    else
                    {
                        cg.setColour (theme::colour::border);
                        cg.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);
                        cg.setColour (theme::colour::textDisabled);
                    }
                    cg.setFont (font);
                    cg.drawText (text, box, juce::Justification::centred, false);
                }, under);
                x += w + 3;
            };
            chip (lynx::utf8text::toJuce (builds[(std::size_t) first].format), true);
            const auto others = (int) builds.size() - 1;
            int drawn = 0;
            for (int i = 0; i < (int) builds.size(); ++i)
            {
                if (i == first)
                    continue;
                const auto text = lynx::utf8text::toJuce (builds[(std::size_t) i].format);
                const auto rest = others - drawn;
                if (x + widthOf (text) + (rest > 1 ? 24 : 0) > area.getRight())
                {
                    g.setFont (font);
                    g.setColour (theme::colour::textDisabled);
                    textcache::drawText (g, "+" + juce::String (rest), juce::Rectangle<int> (x, area.getY(), juce::jmax (0, area.getRight() - x), area.getHeight()),
                                         juce::Justification::centredLeft);
                    return;
                }
                chip (text, false);
                ++drawn;
            }
        }

        void listBoxItemClicked (int row, const juce::MouseEvent& e) override
        {
            if (picker != nullptr && e.mods.isPopupMenu()) // round 190qi: another format, favourite, hide
            {
                selectRow (row);
                picker->showRowMenu (row);
                return;
            }
            if (picker != nullptr && e.x < starWidth) // the star: favourite on / off (the Plugin manager's favourites)
                picker->toggleFavourite (row);
        }

        void listBoxItemDoubleClicked (int row, const juce::MouseEvent& e) override
        {
            if (picker != nullptr && e.x >= starWidth)
                picker->choose (row);
        }

        void returnKeyPressed (int row) override
        {
            if (picker != nullptr)
                picker->choose (row);
        }
    };

private:
    // --- the left column -------------------------------------------------------------------------------------------
    class GroupList final : public juce::ListBox,
                            private juce::ListBoxModel
    {
    public:
        GroupList()
        {
            setModel (this);
            setRowHeight (22);
            setColour (juce::ListBox::backgroundColourId, theme::colour::bg1);
            setOutlineThickness (0);
            setWantsKeyboardFocus (false);
        }

        std::vector<Group>* rows = nullptr;
        int* current = nullptr;
        std::function<void (int)> onClick;

    private:
        int getNumRows() override { return rows != nullptr ? (int) rows->size() : 0; }

        void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool) override
        {
            if (rows == nullptr || row < 0 || row >= (int) rows->size())
                return;
            const auto& r = (*rows)[(std::size_t) row];
            if (r.kind == Group::Kind::heading)
            {
                g.setColour (theme::colour::textDisabled);
                g.setFont (theme::font (theme::type::caption, true));
                textcache::drawText (g, tr (juce::String (r.value)).toUpperCase(), juce::Rectangle<int> (8, 0, width - 12, height),
                                     juce::Justification::bottomLeft);
                return;
            }
            const auto selected = current != nullptr && *current == row;
            if (selected)
            {
                g.setColour (theme::colour::accentMuted);
                g.fillRect (0, 0, width, height);
                g.setColour (theme::colour::accent);
                g.fillRect (0, 0, 2, height);
            }
            juce::String name;
            switch (r.kind)
            {
                case Group::Kind::all: name = tr ("All"); break;
                case Group::Kind::favourites: name = star + " " + tr ("Favorites"); break;
                case Group::Kind::recent: name = tr ("Recent"); break;
                case Group::Kind::category: name = tr (juce::String (r.value)); break;
                case Group::Kind::vendor: name = lynx::utf8text::toJuce (r.value); break;
                case Group::Kind::lynx: name = "LYNX SHARE"; break; // (round 191u; the product's name)
                case Group::Kind::heading: break;
            }
            const auto indent = r.kind == Group::Kind::vendor || r.kind == Group::Kind::category ? 16 : 8;
            g.setColour (r.count == 0 ? theme::colour::textDisabled : theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::body, selected));
            textcache::drawText (g, name, juce::Rectangle<int> (indent, 0, width - indent - 36, height), juce::Justification::centredLeft, true);
            g.setColour (theme::colour::textDisabled);
            g.setFont (theme::font (theme::type::caption));
            textcache::drawText (g, juce::String (r.count), juce::Rectangle<int> (width - 40, 0, 32, height), juce::Justification::centredRight);
        }

        void listBoxItemClicked (int row, const juce::MouseEvent&) override
        {
            if (onClick)
                onClick (row);
        }
    };

    void setKind (bool instrumentsNow)
    {
        instruments = instrumentsNow;
        instrumentsTab.setToggleState (instruments, juce::dontSendNotification);
        effectsTab.setToggleState (! instruments, juce::dontSendNotification);
        groupRows.clear();
        const auto& favourites = engine.getPluginHost().favourites();
        groupRows.push_back ({ Group::Kind::all, {}, plugincatalog::countIn (entries, instruments, {}) });
        (void) favourites;
        int favouriteCount = 0;
        for (int i = 0; i < (int) entries.size(); ++i)
            favouriteCount += entries[(std::size_t) i].instrument == instruments && isFavouriteEntry (i) ? 1 : 0;
        groupRows.push_back ({ Group::Kind::favourites, {}, favouriteCount });
        if (pluginpicks::recentShown()) // (rollup 0.1.32 step 3: the extra's switch)
            groupRows.push_back ({ Group::Kind::recent, {}, (int) recentRows ({}).size() }); // round 190qi
        if (discover::lynxCategoryShown()) // round 191u (b1): LYNX's own (the built-in rows above), when this kind has any
            if (const auto n = (int) std::count_if (entries.begin(), entries.end(), [this] (const plugincatalog::Entry& e) { return e.instrument == instruments && e.vendor == "LYNX SHARE"; }); n > 0)
                groupRows.push_back ({ Group::Kind::lynx, "LYNX SHARE", n });
        groupRows.push_back ({ Group::Kind::heading, TR_NOOP ("Categories"), 0 });
        for (const auto& c : plugincatalog::categories (instruments))
            groupRows.push_back ({ Group::Kind::category, c, plugincatalog::countIn (entries, instruments, c) });
        groupRows.push_back ({ Group::Kind::heading, TR_NOOP ("Vendors"), 0 });
        for (const auto& v : plugincatalog::vendors (entries, instruments))
        {
            int n = 0;
            for (const auto& e : entries)
                n += e.instrument == instruments && e.vendor == v ? 1 : 0;
            groupRows.push_back ({ Group::Kind::vendor, v, n });
        }
        groups.rows = &groupRows;
        groups.current = &group;
        group = 0;
        groups.updateContent();
        groups.repaint();
        refresh();
    }

    void refresh()
    {
        plugincatalog::Filter f;
        f.instruments = instruments;
        f.query = search.getText().toStdString();
        if (group >= 0 && group < (int) groupRows.size())
        {
            const auto& r = groupRows[(std::size_t) group];
            f.favouritesOnly = r.kind == Group::Kind::favourites;
            if (r.kind == Group::Kind::category)
                f.category = r.value;
            if (r.kind == Group::Kind::vendor || r.kind == Group::Kind::lynx) // (round 191u: the LYNX SHARE rows' vendor)
                f.vendor = r.value;
        }
        recentShown = group >= 0 && group < (int) groupRows.size() && groupRows[(std::size_t) group].kind == Group::Kind::recent;
        if (recentShown)
        {
            const auto rows = recentRows (f.query);
            shown.clear();
            recentBuild.clear();
            for (const auto& [entry, id] : rows)
            {
                shown.push_back (entry);
                recentBuild.push_back (id);
            }
        }
        else
            shown = plugincatalog::select (entries, favouriteRows(), f);
        list.updateContent();
        list.selectRow (shown.empty() ? -1 : 0);
        list.repaint();
        groups.repaint();
        const auto total = plugincatalog::countIn (entries, instruments, {});
        countLabel.setText (instruments ? tr ("{0} of {1} instruments", { juce::String ((int) shown.size()), juce::String (total) })
                                        : tr ("{0} of {1} effects", { juce::String ((int) shown.size()), juce::String (total) }),
                            juce::dontSendNotification);
        addButton.setEnabled (! shown.empty());
        emptyLine.setText (! shown.empty() ? juce::String()
                           : total == 0 ? (instruments ? tr ("No instruments found yet. Click Scan for new plugins, or add plugin folders in Manage plugins...")
                                                       : tr ("No effects found yet. Click Scan for new plugins, or add plugin folders in Manage plugins..."))
                           : search.getText().isNotEmpty() ? tr ("Nothing matches \"{0}\". Check the spelling, or clear the search to see every plugin.", { search.getText() })
                                                          : tr ("Nothing in this group. Pick All on the left, or star a plugin to make it a favorite."),
                           juce::dontSendNotification);
        emptyLine.setVisible (shown.empty());
    }

public:
    juce::String emptyTextForCheck (const juce::String& query)
    {
        search.setText (query, false);
        refresh();
        return emptyLine.isVisible() ? emptyLine.getText() : juce::String();
    }

private:

    bool isFavourite (const std::string& id) const { return engine.getPluginHost().favourites().count (id) > 0; }
    // round 190qi: a row is a favourite when any of its builds is (a VST2 starred before 0.1.32 keeps its star)
    bool isFavouriteEntry (int index) const
    {
        if (! juce::isPositiveAndBelow (index, (int) members.size()))
            return false;
        const auto& builds = members[(std::size_t) index];
        return std::any_of (builds.begin(), builds.end(), [this] (const plugincatalog::Entry& b) { return isFavourite (b.id); });
    }
    // the shown rows' ids that count as favourites (plugincatalog::select reads the row's own id)
    std::set<std::string> favouriteRows() const
    {
        std::set<std::string> out;
        for (int i = 0; i < (int) entries.size(); ++i)
            if (isFavouriteEntry (i))
                out.insert (entries[(std::size_t) i].id);
        return out;
    }

    // round 190qi: the recent picks of this kind still listed, newest first, as (row, the build picked); `query` filters
    // them like the list
    std::vector<std::pair<int, std::string>> recentRows (const std::string& query) const
    {
        std::vector<std::pair<int, std::string>> out;
        plugincatalog::Filter f;
        f.instruments = instruments;
        f.query = query;
        f.favouritesFirst = false;
        const auto passing = plugincatalog::select (entries, {}, f);
        for (const auto& key : pluginpicks::recentShown() ? engine.getPluginHost().recentPlugins() : std::vector<std::string>()) // (the extra's switch)
        {
            const auto entry = entryWithBuild (key);
            if (entry < 0 || std::find (passing.begin(), passing.end(), entry) == passing.end()
                || std::any_of (out.begin(), out.end(), [entry] (const auto& r) { return r.first == entry; }))
                continue;
            out.emplace_back (entry, key);
        }
        return out;
    }

    // the build a pick of `row` loads: in Recent the one picked last, else the preferred one (index into its builds)
    int pickedBuild (int row) const
    {
        if (! recentShown || ! juce::isPositiveAndBelow (row, (int) recentBuild.size()) || ! juce::isPositiveAndBelow (row, (int) shown.size()))
            return 0;
        const auto& builds = members[(std::size_t) shown[(std::size_t) row]];
        for (int i = 0; i < (int) builds.size(); ++i)
            if (builds[(std::size_t) i].id == recentBuild[(std::size_t) row])
                return i;
        return 0;
    }

    void toggleFavourite (int row)
    {
        if (row < 0 || row >= (int) shown.size())
            return;
        const auto index = shown[(std::size_t) row];
        auto& host = engine.getPluginHost();
        if (isFavouriteEntry (index)) // (off for every build of it)
        {
            for (const auto& b : members[(std::size_t) index])
                if (isFavourite (b.id))
                    host.setFavourite (b.id, false);
        }
        else
            host.setFavourite (entries[(std::size_t) index].id, true);
        // the counts change; the list keeps its order until the next filter (the row does not jump away)
        for (auto& r : groupRows)
            if (r.kind == Group::Kind::favourites)
            {
                r.count = 0;
                for (int i = 0; i < (int) entries.size(); ++i)
                    r.count += entries[(std::size_t) i].instrument == instruments && isFavouriteEntry (i) ? 1 : 0;
            }
        list.repaintRow (row);
        groups.repaint();
    }

    // Round 190qi: the row's menu — add one of its other formats (only this pick: the row keeps its order), the
    // favourite star, hide it from the pickers (the Plugin manager shows it again)
    void showRowMenu (int row)
    {
        if (row < 0 || row >= (int) shown.size())
            return;
        const auto index = shown[(std::size_t) row];
        const auto& builds = members[(std::size_t) index];
        const auto builtIn = entries[(std::size_t) index].id.rfind (builtInPrefix, 0) == 0 || entries[(std::size_t) index].id.rfind ("lynx:gen:", 0) == 0; // (round 191u: LYNX's own too)
        juce::PopupMenu menu;
        juce::Component::SafePointer<PluginPicker> safe (this);
        if (! builtIn)
        {
            menu.addSectionHeader (lynx::utf8text::toJuce (entries[(std::size_t) index].shownName()));
            const auto picked = pickedBuild (row);
            for (int i = 0; i < (int) builds.size(); ++i)
            {
                const auto format = lynx::utf8text::toJuce (builds[(std::size_t) i].format);
                menu.addItem (i == picked ? tr ("Add as {0} (default)", { format }) : tr ("Add as {0}", { format }), [safe, row, i] {
                    if (safe != nullptr)
                        safe->choose (row, i);
                });
            }
            menu.addSeparator();
        }
        // (issue #429, round 190wm: one name, the tick shows the state; audit 190wd C5)
        menu.addItem (tr ("Favorite"), true, isFavouriteEntry (index), [safe, row] {
            if (safe != nullptr)
                safe->toggleFavourite (row);
        });
        if (! builtIn)
            menu.addItem (tr ("Hide from the plugin lists"), [safe, index] {
                if (safe == nullptr)
                    return;
                for (const auto& b : safe->members[(std::size_t) index])
                    safe->engine.getPluginHost().setHidden (b.id, true);
                safe->bitsChanged(); // (the same list without it)
            });
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }

public:
    // round 191u (checks): the "LYNX SHARE" group shown, the names it lists (empty: no such group)
    juce::StringArray showLynxGroupForCheck()
    {
        juce::StringArray rows;
        for (int i = 0; i < (int) groupRows.size(); ++i)
            if (groupRows[(std::size_t) i].kind == Group::Kind::lynx)
            {
                group = i;
                refresh();
                for (const auto e : shown)
                    rows.add (lynx::utf8text::toJuce (entries[(std::size_t) e].name));
            }
        return rows;
    }

private:
    void choose (int row, int build = -1)
    {
        if (row < 0 || row >= (int) shown.size() || ! onChosen)
            return;
        const auto& builds = members[(std::size_t) shown[(std::size_t) row]];
        if (build < 0)
            build = pickedBuild (row);
        const auto e = builds[(std::size_t) juce::jlimit (0, (int) builds.size() - 1, build)];
        engine.getPluginHost().notePluginPicked (e.id); // (round 190qi: Recent)
        if (e.id.rfind ("lynx:gen:", 0) == 0) // round 191u: one of LYNX's own instruments
        {
            std::optional<ChannelDef> c;
            for (const auto& g : quickpick::generatorEntries (engine))
                if (g.key == e.id)
                    c = g.make();
            auto chosen = std::move (onBuiltIn);
            onChosen = nullptr;
            closeToolWindowOf (*this);
            if (chosen && c)
                chosen (std::move (*c));
            return;
        }
        if (e.id.rfind (builtInPrefix, 0) == 0)
        {
            ChannelDef c;
            vfx::makeChannel (c, (vfx::Kind) safenum::toInt (e.id.substr (builtInPrefix.size())));
            auto chosen = std::move (onBuiltIn);
            onChosen = nullptr;
            closeToolWindowOf (*this);
            if (chosen)
                chosen (std::move (c));
            return;
        }
        PluginRef ref;
        ref.id = e.id;
        ref.name = e.name;
        auto chosen = std::move (onChosen);
        onChosen = nullptr;
        closeToolWindowOf (*this); // (deletes this picker: nothing of it is used below)
        chosen (ref);
    }

    bool handleKey (const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::returnKey)
        {
            choose (list.getSelectedRow());
            return true;
        }
        if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
        {
            const auto count = (int) shown.size();
            if (count > 0)
            {
                const auto row = juce::jlimit (0, count - 1, list.getSelectedRow() + (key == juce::KeyPress::upKey ? -1 : 1));
                list.selectRow (row);
                list.scrollToEnsureRowIsOnscreen (row);
            }
            return true;
        }
        if (key == juce::KeyPress::tabKey)
        {
            setKind (! instruments);
            return true;
        }
        return false;
    }

    void textEditorTextChanged (juce::TextEditor&) override { refresh(); }
    void textEditorReturnKeyPressed (juce::TextEditor&) override { choose (list.getSelectedRow()); }

    AudioEngine& engine;
    std::function<void (PluginRef)> onChosen;
    std::function<void (ChannelDef)> onBuiltIn;
    inline static const std::string builtInPrefix = "lynx:vfx:";
    std::vector<plugincatalog::Entry> entries;               // one row per plugin: its preferred build (round 190qi)
    std::vector<std::vector<plugincatalog::Entry>> members;  // every build of each row, the preferred one first
    std::vector<juce::String> categoryText;                  // each row's category, translated
    std::vector<int> shown;
    std::vector<std::string> recentBuild; // the Recent group: the build picked last, per shown row
    bool recentShown = false;
    std::vector<Group> groupRows;
    int group = 0;
    bool instruments = true;
    juce::TextButton instrumentsTab { tr ("Instruments") }, effectsTab { tr ("Effects") };
    juce::TextEditor search;
    GroupList groups;
    PluginList list;
    juce::TextButton manageButton { tr ("Manage plugins...") }, scanButton { tr ("Scan for new plugins") }, addButton { tr ("Add") };
    juce::Label countLabel, emptyLine;
};
} // namespace

juce::String pluginPickerEmptyTextForCheck (AudioEngine& engine, bool instruments, const juce::String& query)
{
    PluginPicker picker (engine, instruments, [] (PluginRef) {}, nullptr);
    picker.setSize (720, 480);
    return picker.emptyTextForCheck (query);
}

juce::String pluginPickerTimings (AudioEngine& engine)
{
    // issue #209 (--pickertime): how long each plugin list takes to open on the message thread, the first and the
    // second time, built as the app builds them (not shown), and how long the background look at the plugins' files
    // takes after the first one
    const auto ms = [] (auto&& make) {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        make();
        return juce::Time::getMillisecondCounterHiRes() - t0;
    };
    const auto types = engine.getPluginHost().getKnownPlugins().getTypes();
    int known = 0;
    for (const auto& t : types)
        known += knownPlugin32Bit (t).has_value() ? 1 : 0;
    juce::String out;
    out << "plugins=" << types.size() << " bits_known_before=" << known << "\n";
    const auto bitsStart = juce::Time::getMillisecondCounterHiRes();
    out << "list_instruments_first_ms=" << ms ([&] { PluginPicker p (engine, true, [] (PluginRef) {}, [] (ChannelDef) {}); }) << "\n";
    out << "list_instruments_second_ms=" << ms ([&] { PluginPicker p (engine, true, [] (PluginRef) {}, [] (ChannelDef) {}); }) << "\n";
    out << "list_effects_ms=" << ms ([&] { PluginPicker p (engine, false, [] (PluginRef) {}, nullptr); }) << "\n";
    out << "generator_menu_ms=" << ms ([&] {
        juce::PopupMenu menu;
        quickpick::addGeneratorMenu (menu, engine, [] (ChannelDef) {}, nullptr, nullptr, nullptr);
    }) << "\n";
    out << "picker_view_ms=" << ms ([&] { auto view = makePluginPickerView (engine, {}); }) << "\n";
    const auto done = waitForPluginBitness (600000);
    out << "background_bits_ms=" << (juce::Time::getMillisecondCounterHiRes() - bitsStart) << (done ? "" : " (still running)") << "\n";
    known = 0;
    for (const auto& t : types)
        known += knownPlugin32Bit (t).has_value() ? 1 : 0;
    out << "bits_known_after=" << known << "\n";
    return out;
}

std::unique_ptr<juce::Component> pluginPickerOnLynxForCheck (AudioEngine& engine, juce::StringArray& rows)
{
    auto picker = std::make_unique<PluginPicker> (engine, true, [] (PluginRef) {}, [] (ChannelDef) {});
    rows = picker->showLynxGroupForCheck();
    return picker;
}

void showPluginPicker (AudioEngine& engine, bool instruments, std::function<void (PluginRef)> onChosen, std::function<void (ChannelDef)> onBuiltIn)
{
    openToolWindow (std::make_unique<PluginPicker> (engine, instruments, std::move (onChosen), instruments ? std::move (onBuiltIn) : nullptr),
                    tr ("Plugin picker"), "pluginpicker");
}
} // namespace lynx
