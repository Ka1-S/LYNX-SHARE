#include "ui/TypeAhead.h"
#include "engine/SafeText.h"
#include "ui/PluginManager.h"

#include "core/PluginCatalog.h"
#include "core/PluginScanPolicy.h"
#include "core/Preferences.h"
#include "core/Yabridge.h"
#include "engine/AudioEngine.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "platform/Paths.h"
#include "ui/RowHover.h"
#include "ui/DemoMode.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/PluginWindow.h"
#include "ui/Theme.h"
#include "ui/PaintStamp.h"
#include "ui/TextCache.h"
#include "ui/ToolWindow.h"
#include "ui/ValueControl.h"
#include "ui/YabridgeWindow.h"

namespace lynx
{
namespace
{
juce::String u8 (const std::string& s) { return lynx::utf8text::toJuce (s); }

enum Column
{
    favouriteColumn = 1,
    nameColumn,
    vendorColumn,
    typeColumn,
    formatColumn,
    statusColumn,
    fileColumn,
    bitsColumn, // (FL's Bits column, round 176a; Windows x64 only)
    separateColumn, // (round 190gg, LYNX-own: "always run in a separate process")
    hiddenColumn    // (round 190qi, LYNX-own: left out of the plugin lists)
};
constexpr int filterCount = 6;

juce::String statusText (prefs::PluginStatus s)
{
    switch (s)
    {
        case prefs::PluginStatus::failed: return tr ("Failed to load");
        case prefs::PluginStatus::missingFile: return tr ("File not found");
        case prefs::PluginStatus::notVerified: return tr ("Not verified"); // (round 190zb_c: found by a fast scan)
        case prefs::PluginStatus::ok: break;
    }
    return trc ("@plugin status: OK");
}

// sample rows for --snapshot (free plugins; one failed, one moved away)
std::vector<prefs::PluginRow> sampleRows()
{
    using prefs::PluginStatus;
    return {
        { "Vital", "Vital Audio", "VST3", "Synth", "C:\\Program Files\\Common Files\\VST3\\Vital.vst3", "VST3-Vital", true, PluginStatus::ok, true },
        { "Surge XT", "Surge Synth Team", "CLAP", "Synth", "C:\\Program Files\\Common Files\\CLAP\\Surge XT.clap", "CLAP-Surge", true, PluginStatus::ok, true },
        { "Dexed", "Digital Suburban", "VST3", "Synth", "C:\\Program Files\\Common Files\\VST3\\Dexed.vst3", "VST3-Dexed", true, PluginStatus::ok, false },
        { "TDR Nova", "Tokyo Dawn Labs", "VST3", "EQ", "C:\\Program Files\\Common Files\\VST3\\TDR Nova.vst3", "VST3-Nova", false, PluginStatus::ok, true },
        { "Valhalla Supermassive", "Valhalla DSP", "VST3", "Reverb", "C:\\Program Files\\Common Files\\VST3\\ValhallaSupermassive.vst3", "VST3-VS", false, PluginStatus::ok, false, {}, true },
        { "OTT", "Xfer Records", "VST3", "Dynamics", "C:\\Program Files\\Common Files\\VST3\\OTT.vst3", "VST3-OTT", false, PluginStatus::ok, false },
        { "Surge XT Effects", "Surge Synth Team", "CLAP", "Fx", "C:\\Program Files\\Common Files\\CLAP\\Surge XT Effects.clap", "CLAP-SurgeFx", false, PluginStatus::ok, false, {}, false, true },
        { "Spectral Gate", "", "VST3", "", "D:\\Old plugins\\SpectralGate.vst3", "", false, PluginStatus::failed, false },
        { "Analog Strings", "Free Instruments", "VST3", "Synth", "E:\\VST3\\Analog Strings.vst3", "VST3-AS", true, PluginStatus::missingFile, false },
    };
}

class PluginManagerPanel final : public juce::Component,
                                 public demo::CellSource,
                                 private juce::TableListBoxModel,
                                 private juce::Timer
{
public:
    PluginManagerPanel (AudioEngine& e, bool keep, std::function<void()> folders)
        : engine (e), host (e.getPluginHost()), persistent (keep), onFolders (std::move (folders))
    {
        search.setTextToShowWhenEmpty (tr ("Search name, vendor, format or file"), theme::colour::textDisabled);
        focusOnOpen (search); // (issue #244)
        search.setFont (theme::font (theme::type::body));
        search.setIndents (8, 6);
        search.onTextChange = [this] { refilter(); };
        addAndMakeVisible (search);

        const char* filterNames[] = { TR_NOOP ("All"), TR_NOOP ("Instruments"), TR_NOOP ("Effects"), TR_NOOP ("Favorites"), TR_NOOP ("Failed"),
                                      TR_NOOP ("Hidden") };
        for (int i = 0; i < filterCount; ++i)
        {
            auto& b = filterButtons[(std::size_t) i];
            b.setButtonText (tr (filterNames[i]));
            b.setClickingTogglesState (true);
            b.setRadioGroupId (8201);
            b.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < filterCount - 1 ? juce::Button::ConnectedOnRight : 0));
            b.onClick = [this, i] {
                if (filterButtons[(std::size_t) i].getToggleState())
                {
                    filter = (prefs::PluginFilter) i;
                    refilter();
                }
            };
            addAndMakeVisible (b);
        }
        filterButtons[0].setToggleState (true, juce::dontSendNotification);

        count.setFont (theme::font (theme::type::small));
        count.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        count.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (count);

        auto& header = table.getHeader();
        const auto flags = juce::TableHeaderComponent::visible | juce::TableHeaderComponent::resizable | juce::TableHeaderComponent::sortable;
        header.addColumn (juce::String::fromUTF8 ("\xe2\x98\x85"), favouriteColumn, 30, 30, 30, juce::TableHeaderComponent::visible);
        header.addColumn (tr ("Name"), nameColumn, 190, 80, 400, flags);
        header.addColumn (tr ("Vendor"), vendorColumn, 140, 60, 300, flags);
        header.addColumn (tr ("Type"), typeColumn, 90, 60, 160, flags);
        header.addColumn (tr ("Format"), formatColumn, 64, 50, 100, flags);
        if (bridge32Supported())
            header.addColumn (tr ("Bits"), bitsColumn, 52, 40, 80, flags & ~juce::TableHeaderComponent::sortable);
        // (round 192a: never narrower than their words in this language; the File column gives the room. The title's font and
        // edges are LookAndFeel_V2::drawTableHeaderColumn's, the sort arrow's 13 px included)
        const auto titleWidth = [] (const juce::String& t) { return juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)), t) + 14; };
        auto statusWidth = titleWidth (tr ("Status")) + 13;
        for (const auto s : { prefs::PluginStatus::ok, prefs::PluginStatus::failed, prefs::PluginStatus::missingFile, prefs::PluginStatus::notVerified })
            statusWidth = juce::jmax (statusWidth, juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::body), statusText (s)) + 30);
        const auto separateWidth = titleWidth (tr ("Separate process"));
        const auto hiddenWidth = titleWidth (tr ("Hidden"));
        const auto more = juce::jmax (0, statusWidth - 110) + juce::jmax (0, separateWidth - 116) + juce::jmax (0, hiddenWidth - 64);
        header.addColumn (tr ("Status"), statusColumn, juce::jmax (110, statusWidth), statusWidth, juce::jmax (200, statusWidth), flags);
        header.addColumn (tr ("Separate process"), separateColumn, juce::jmax (116, separateWidth), separateWidth, juce::jmax (180, separateWidth), flags & ~juce::TableHeaderComponent::sortable);
        header.addColumn (tr ("Hidden"), hiddenColumn, juce::jmax (64, hiddenWidth), hiddenWidth, juce::jmax (120, hiddenWidth), flags & ~juce::TableHeaderComponent::sortable);
        header.addColumn (tr ("File"), fileColumn, juce::jmax (120, 300 - more), 80, 2000, flags);
        header.setSortColumnId (nameColumn, true);
        header.setStretchToFitActive (true);
        header.setColour (juce::TableHeaderComponent::backgroundColourId, theme::colour::bg3);
        header.setColour (juce::TableHeaderComponent::textColourId, theme::colour::textSecondary);
        header.setColour (juce::TableHeaderComponent::outlineColourId, theme::colour::border);
        table.setModel (this);
        table.setRowHeight (26);
        table.setHeaderHeight (26);
        table.setMultipleSelectionEnabled (false);
        table.setColour (juce::ListBox::backgroundColourId, theme::colour::bg0);
        table.setColour (juce::ListBox::outlineColourId, theme::colour::border);
        table.setOutlineThickness (1);
        addAndMakeVisible (table);
        rowHover.attach (table); // (round 190yq, audit K-feedback 2456cc: the row under the mouse)
        // an empty list is not "no plugins": LYNX's own instruments and effects are never listed here (GitHub issue #2)
        emptyHint.setText (tr ("No third-party plugins found yet ({0}). Press Find new plugins, or add folders with Plugin folders...", { platform::pluginFormatNames() })
                               + "\n\n"
                               + tr ("LYNX SHARE's own instruments and effects are not listed here: they are always available from the Channel Rack's + button, "
                                     "a mixer insert slot or the Quick-add palette (F8)."),
                           juce::dontSendNotification);
        emptyHint.setFont (theme::font (theme::type::body));
        emptyHint.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        emptyHint.setJustificationType (juce::Justification::centred);
        emptyHint.setInterceptsMouseClicks (false, false);
        addChildComponent (emptyHint);

        progress.setColour (juce::ProgressBar::foregroundColourId, theme::colour::accent);
        progress.setPercentageDisplay (false);
        addChildComponent (progress);
        scanStatus.setFont (theme::font (theme::type::small));
        scanStatus.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        scanStatus.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (scanStatus);

        scanNew.onClick = [this] { startScan (false); };
        rescanAll.onClick = [this] { confirmRescanAll(); };
        stop.onClick = [this] { host.cancelBackgroundScan(); };
        skip.onClick = [this] { host.skipScanWindow(); }; // (round 190wx, C13: the plugin's window waits for the user)
        foldersButton.onClick = [this] {
            if (onFolders)
                onFolders();
        };
        addFile.onClick = [this] { chooseFile(); };
        // round 197a (research row 15, Linux only): yabridge's helper, only when yabridgectl is installed (otherwise nothing changes)
        if (persistent)
            yabridgectl = findYabridgectl();
        if (yabridgectl.isNotEmpty())
        {
            yabridgeButton.setButtonText (tr ("yabridge..."));
            yabridgeButton.setComponentID ("pluginManager.yabridge");
            ui::setHint (yabridgeButton, tr ("Windows plugins through yabridge: its status, the plugins it made, and Sync."));
            yabridgeButton.onClick = [this] { openYabridge(); };
            addAndMakeVisible (yabridgeButton);
        }
        for (auto* b : { &scanNew, &rescanAll, &stop, &foldersButton, &addFile })
            addAndMakeVisible (b);
        addChildComponent (skip);
        verifyBox.setToggleState (! persistent || host.verifyPlugins(), juce::dontSendNotification);
        verifyBox.setTooltip (tr ("Retrieve more information from each plugin. This can take a long time!") + "\n"
                              // (round 191k-B: a CLAP's own descriptors are read too, as FL's fast scan does)
                              + tr ("Off: a fast scan lists the new plugin files without verifying them (VST3 plugins that carry their own description and CLAP plugins become usable at once)."));
        verifyBox.onClick = [this] {
            if (persistent)
                host.setVerifyPlugins (verifyBox.getToggleState());
        };
        verifyBox.setComponentID ("pluginManager.verify");
        addAndMakeVisible (verifyBox);
        skip.setTooltip (tr ("Stop waiting for this plugin's window. It is listed as failed: right-click > Try again to answer its window later."));
        scanNew.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        scanNew.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);

        // round 190pl: by component ID for --demo (docs/DEMO_MODE.md); the table's rows are its cells (row = the row shown)
        setComponentID ("pluginManager");
        search.setComponentID ("pluginManager.search");
        table.setComponentID ("pluginManager.list");
        scanNew.setComponentID ("pluginManager.scanNew");
        rescanAll.setComponentID ("pluginManager.rescanAll");
        // (round 190yq, 40b5b3: FL's hint for its "Rescan previously verified plugins" option, which this button is)
        rescanAll.setTooltip (tr ("Rescan all plugins, even if they were already scanned before"));
        stop.setComponentID ("pluginManager.stop");
        skip.setComponentID ("pluginManager.skip");
        foldersButton.setComponentID ("pluginManager.folders");
        addFile.setComponentID ("pluginManager.addFile");
        scanStatus.setComponentID ("pluginManager.status");
        static const char* filterIds[] { "all", "instruments", "effects", "favourites", "failed", "hidden" };
        for (int i = 0; i < filterCount; ++i)
            filterButtons[(std::size_t) i].setComponentID (juce::String ("pluginManager.filter.") + filterIds[i]);

        // round 190yv (pluginManager 7eb558): what each control does, in the hint bar (the table's cells keep their tooltips)
        ui::setHint (search, tr ("Search the plugins by name, vendor, format or file."));
        const char* filterHints[] = { TR_NOOP ("Show every plugin."), TR_NOOP ("Show only instruments."), TR_NOOP ("Show only effects."),
                                      TR_NOOP ("Show only your favorite plugins."), TR_NOOP ("Show the plugins the scan couldn't load."),
                                      TR_NOOP ("Show the plugins left out of the plugin lists.") };
        for (int i = 0; i < filterCount; ++i)
            ui::setHint (filterButtons[(std::size_t) i], tr (filterHints[i]));
        ui::setHint (scanNew, tr ("Scan the plugin folders for plugins that are not listed yet."));
        ui::setHint (rescanAll, tr ("Rescan all plugins, even if they were already scanned before"));
        ui::setHint (stop, tr ("Stop the scan. The plugins found so far stay listed."));
        ui::setHint (skip, tr ("Stop waiting for this plugin's window. It is listed as failed: right-click > Try again to answer its window later."));
        ui::setHint (foldersButton, tr ("Choose the folders the scan looks in."));
        ui::setHint (addFile, tr ("Add one plugin file to the list."));
        ui::setHint (table, tr ("Plugin list: click the star to make a plugin a favorite. Right-click a plugin for more."), true);

        lastFinished = host.backgroundScan().finished;
        reload();
        updateScan();
        if (persistent)
            startTimerHz (4);
        setSize (1040, 600);
    }

    juce::Rectangle<int> demoCellBounds (int row, int) const override
    {
        if (row < 0 || row >= (int) visible.size())
            return {};
        return getLocalArea (&table, table.getRowPosition (row, true));
    }
    juce::Rectangle<int> demoCellNamed (int, const juce::String& name) const override
    {
        for (int i = 0; i < (int) visible.size(); ++i)
            if (lynx::utf8text::toJuce (rows[(std::size_t) visible[(std::size_t) i]].name) == name)
                return demoCellBounds (i, 0);
        return {};
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (14, 12);
        auto top = area.removeFromTop (30);
        search.setBounds (top.removeFromLeft (juce::jmin (300, top.getWidth() / 3)));
        top.removeFromLeft (12);
        for (auto& b : filterButtons)
            b.setBounds (top.removeFromLeft (90));
        count.setBounds (top);
        area.removeFromTop (10);

        auto bottom = area.removeFromBottom (30);
        addFile.setBounds (bottom.removeFromRight (150));
        bottom.removeFromRight (8);
        foldersButton.setBounds (bottom.removeFromRight (140));
        if (yabridgectl.isNotEmpty()) // (round 197a)
        {
            bottom.removeFromRight (8);
            yabridgeButton.setBounds (bottom.removeFromRight (110));
        }
        bottom.removeFromRight (16);
        scanNew.setBounds (bottom.removeFromLeft (170));
        bottom.removeFromLeft (8);
        verifyBox.setBounds (bottom.removeFromLeft (juce::jlimit (110, 190, juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::body), verifyBox.getButtonText()) + 40)));
        bottom.removeFromLeft (8);
        rescanAll.setBounds (bottom.removeFromLeft (120));
        bottom.removeFromLeft (8);
        stop.setBounds (bottom.removeFromLeft (80));
        bottom.removeFromLeft (8);
        skip.setBounds (bottom.removeFromLeft (80));
        area.removeFromBottom (8);
        auto status = area.removeFromBottom (22);
        if (progress.isVisible())
        {
            progress.setBounds (status.removeFromLeft (200).reduced (0, 5));
            status.removeFromLeft (10);
        }
        scanStatus.setBounds (status);
        area.removeFromBottom (6);
        table.setBounds (area);
        emptyHint.setBounds (area.withTrimmedTop (table.getHeaderHeight()).reduced (40, 20));
    }

private:
    // --- data --------------------------------------------------------------------------------------------------
    void reload()
    {
        allSeparate = persistent && pluginSandboxEnabled(); // (read once: the column draws it on every row)
        if (! persistent)
        {
            rows = sampleRows();
            for (auto& r : rows) // (round 192a: Vital is on LYNX's own list, Dexed crashed on this computer)
            {
                r.knownToCrash = pluginListedAsCrashProne (u8 (r.name));
                r.crashedBefore = r.name == "Dexed";
            }
            refilter();
            return;
        }

        rows.clear();
        const auto& favourites = host.favourites();
        const auto separate = pluginsAlwaysSeparate();
        const auto crashed = pluginsRememberedAsCrashed(); // (round 192a)
        const auto types = host.getKnownPlugins().getTypes();
        // FL's Bits column and "Combine 32 and 64 bit versions of a plugin" (round 176a): one row for both builds
        std::vector<std::string> bits ((std::size_t) types.size());
        if (bridge32Supported())
        {
            std::vector<std::pair<std::string, bool>> builds;
            // issue #209: what is known (no plugin file opened here); the rest is looked at on a background thread
            for (const auto& t : types)
                builds.emplace_back (PluginHost::bitnessKey (t), knownPlugin32Bit (t).value_or (false));
            bits = plugincatalog::combinedBits (builds);
            refreshPluginBitness (types, [safe = juce::Component::SafePointer<PluginManagerPanel> (this)] {
                if (safe != nullptr)
                    safe->reload();
            });
        }
        for (int i = 0; i < types.size(); ++i)
        {
            const auto& t = types.getReference (i);
            if (bridge32Supported() && bits[(std::size_t) i].empty())
                continue;
            prefs::PluginRow r;
            r.bits = bits[(std::size_t) i];
            r.name = t.name.toStdString();
            r.vendor = t.manufacturerName.toStdString();
            r.format = t.pluginFormatName.toStdString();
            r.category = t.category.toStdString();
            r.file = t.fileOrIdentifier.toStdString();
            r.id = t.createIdentifierString().toStdString();
            r.instrument = t.isInstrument;
            r.favourite = favourites.count (r.id) > 0;
            r.separate = separate.contains (t.name.trim(), true);
            r.crashedBefore = crashed.contains (t.name.trim(), true);
            r.knownToCrash = pluginListedAsCrashProne (t.name);
            r.hidden = host.isHidden (r.id);
            if (juce::File::isAbsolutePath (t.fileOrIdentifier) && ! juce::File (t.fileOrIdentifier).exists())
                r.status = prefs::PluginStatus::missingFile;
            rows.push_back (r);
        }
        for (const auto& f : host.getKnownPlugins().getBlacklistedFiles())
        {
            prefs::PluginRow r;
            r.name = juce::File::createFileWithoutCheckingPath (f).getFileNameWithoutExtension().toStdString();
            r.format = scanpolicy::formatOfFile (f.toStdString());
            r.file = f.toStdString();
            r.status = prefs::PluginStatus::failed;
            rows.push_back (r);
        }
        // round 190zb_c (H-scan ac4ab4): the files a fast scan found and no scan has examined yet
        for (const auto& f : host.unverifiedFiles())
            rows.push_back (unverifiedRow (f));
        refilter();
    }

public:
    static prefs::PluginRow unverifiedRow (const juce::String& f)
    {
        prefs::PluginRow r;
        r.name = juce::File::createFileWithoutCheckingPath (f).getFileNameWithoutExtension().toStdString();
        r.format = scanpolicy::formatOfFile (f.toStdString());
        r.file = f.toStdString();
        r.status = prefs::PluginStatus::notVerified;
        return r;
    }
private:

    void refilter()
    {
        auto sort = prefs::PluginSort::name;
        switch (table.getHeader().getSortColumnId())
        {
            case vendorColumn: sort = prefs::PluginSort::vendor; break;
            case typeColumn: sort = prefs::PluginSort::type; break;
            case formatColumn: sort = prefs::PluginSort::format; break;
            case statusColumn: sort = prefs::PluginSort::status; break;
            default: break;
        }
        visible = prefs::visiblePlugins (rows, search.getText().toStdString(), filter, sort, ! table.getHeader().isSortedForwards());
        rowHover.reset(); // (round 190yq: the rows moved under the mouse)
        table.updateContent();
        table.repaint();
        emptyHint.setVisible (persistent && rows.empty());

        int instruments = 0, effects = 0, failed = 0;
        for (const auto& r : rows)
            if (r.status != prefs::PluginStatus::notVerified) // (round 190zb_c: not counted until examined)
                (r.status != prefs::PluginStatus::ok ? failed : r.instrument ? instruments : effects)++;
        count.setText (tr ("{0} instruments, {1} effects, {2} with problems", { juce::String (instruments), juce::String (effects), juce::String (failed) }),
                       juce::dontSendNotification);
    }

    const prefs::PluginRow* rowAt (int row) const
    {
        return juce::isPositiveAndBelow (row, (int) visible.size()) ? &rows[(std::size_t) visible[(std::size_t) row]] : nullptr;
    }

    // issue #182: typing in the table jumps to the plugin whose name starts with it (ui/TypeAhead.h)
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (! table.hasKeyboardFocus (true))
            return false;
        const auto row = ui::typeAheadRow (&table, key, table.getSelectedRow(), getNumRows(), [this] (int r) {
            const auto* p = rowAt (r);
            return p != nullptr ? u8 (p->name) : juce::String();
        });
        if (row < 0)
            return false;
        table.selectRow (row);
        return true;
    }

    // --- table -------------------------------------------------------------------------------------------------
    int getNumRows() override { return (int) visible.size(); }

    void paintRowBackground (juce::Graphics& g, int row, int, int, bool selected) override
    {
        if (selected)
            g.fillAll (theme::colour::accentMuted);
        else if (row == rowHover.row()) // (round 190yq, 2456cc)
            ui::RowHover::fill (g, g.getClipBounds());
        else if (row % 2 == 1)
            g.fillAll (theme::colour::bg1.withAlpha (0.5f));
    }

    void paintCell (juce::Graphics& g, int row, int column, int width, int height, bool) override
    {
        const auto* r = rowAt (row);
        if (r == nullptr)
            return;
        const auto ok = r->status == prefs::PluginStatus::ok;
        g.setFont (theme::font (theme::type::body));
        auto text = [&] (const juce::String& s, juce::Colour c) {
            g.setColour (c);
            textcache::drawText (g, s, 8, 0, width - 12, height, juce::Justification::centredLeft, true); // (round 190qi: the laid-out text kept)
        };
        switch (column)
        {
            case favouriteColumn:
                if (r->id.empty())
                    break;
                g.setColour (r->favourite ? theme::colour::warning : theme::colour::textDisabled.withAlpha (0.6f));
                g.setFont (theme::font (theme::type::title));
                textcache::drawText (g, lynx::utf8text::toJuce (r->favourite ? "\xe2\x98\x85" : "\xe2\x98\x86"), 0, 0, width, height, juce::Justification::centred);
                break;
            case nameColumn: text (u8 (r->name), ok && ! r->hidden ? theme::colour::textPrimary : theme::colour::textSecondary); break;
            case vendorColumn: text (u8 (r->vendor), theme::colour::textSecondary); break;
            case typeColumn:
                text (r->status == prefs::PluginStatus::failed || r->status == prefs::PluginStatus::notVerified ? juce::String ("-") : r->instrument ? tr ("Instrument") : tr ("Effect"),
                      theme::colour::textSecondary);
                break;
            case formatColumn: text (u8 (r->format), theme::colour::textSecondary); break;
            case bitsColumn: text (u8 (r->bits), theme::colour::textSecondary); break;
            case separateColumn:
            {
                if (r->id.empty() || r->status == prefs::PluginStatus::failed)
                    break;
                if (r->bits == "32") // (always in the 32-bit bridge)
                {
                    text (juce::String ("-"), theme::colour::textDisabled);
                    break;
                }
                // (round 192a: what the plugin does, whoever decided it; greyed where a click here can't change it)
                const auto fixed = allSeparate || (r->knownToCrash && ! r->separate);
                paintCheckbox (g, height, r->separate || r->crashedBefore || fixed, fixed);
                break;
            }
            case hiddenColumn:
            {
                if (r->id.empty())
                    break;
                paintCheckbox (g, height, r->hidden, false);
                break;
            }
            case statusColumn:
            {
                const auto colour = ok                                               ? theme::colour::ledOn
                                    : r->status == prefs::PluginStatus::failed      ? theme::colour::accent
                                    : r->status == prefs::PluginStatus::notVerified ? theme::colour::textDisabled
                                                                                    : theme::colour::warning;
                g.setColour (colour);
                g.fillEllipse (8.0f, height * 0.5f - 3.5f, 7.0f, 7.0f);
                g.setColour (ok ? theme::colour::textSecondary : colour);
                textcache::drawText (g, statusText (r->status), 22, 0, width - 26, height, juce::Justification::centredLeft, true);
                break;
            }
            case fileColumn:
                g.setFont (theme::font (theme::type::small));
                text (u8 (r->file), theme::colour::textDisabled);
                break;
            default: break;
        }
    }

    // the Separate process / Hidden columns' box (round 190qi: a stamp, drawn once per state and scale, ui/PaintStamp.h)
    static void paintCheckbox (juce::Graphics& g, int height, bool ticked, bool dim)
    {
        const auto key = juce::String ("pmcheck|") + (ticked ? "1" : "0") + (dim ? "1" : "0") + juce::String::toHexString ((juce::int64) theme::colour::accent.getARGB());
        paintstamp::stamp (g, key, { 10, height / 2 - 7, 14, 14 }, [ticked, dim] (juce::Graphics& cg, juce::Rectangle<float> box) {
            cg.setColour (theme::colour::bg0);
            cg.fillRoundedRectangle (box, 3.0f);
            cg.setColour (dim ? theme::colour::border : theme::colour::borderStrong);
            cg.drawRoundedRectangle (box, 3.0f, 1.0f);
            if (ticked)
            {
                cg.setColour (dim ? theme::colour::textDisabled : theme::colour::accent);
                cg.setFont (theme::font (theme::type::body, true));
                cg.drawText (juce::String::fromUTF8 ("\xe2\x9c\x93"), box.toNearestInt(), juce::Justification::centred);
            }
        });
    }

    void sortOrderChanged (int, bool) override { refilter(); }

    void cellClicked (int row, int column, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            table.selectRow (row);
            showRowMenu (row);
            return;
        }
        if (column == favouriteColumn)
            toggleFavourite (row);
        if (column == separateColumn)
            toggleSeparate (row);
        if (column == hiddenColumn)
            toggleHidden (row);
    }

    // round 190xw (C-pluginManager, UX-pluginManager-D02; FL 2026's Plugin Manager on screen, raw/f25-f26): a double-click
    // on a name only selects the row, as FL's (its star stays as it was); the Favourite is the star column's click alone
    void cellDoubleClicked (int, int, const juce::MouseEvent&) override {}

    void backgroundClicked (const juce::MouseEvent&) override { table.deselectAllRows(); }

public:
    // (round 190wx, --round190wxshot) the Status tooltip of the first failed row shown
    juce::String failedTooltipForShot()
    {
        for (int row = 0; row < (int) visible.size(); ++row)
            if (const auto* r = rowAt (row); r != nullptr && r->status == prefs::PluginStatus::failed)
                return getCellTooltip (row, statusColumn);
        return {};
    }

    juce::String getCellTooltip (int row, int column) override
    {
        const auto* r = rowAt (row);
        if (r == nullptr)
            return {};
        if (column == favouriteColumn)
            return tr ("Favorite: listed first when adding a plugin");
        if (column == separateColumn)
            return allSeparate ? tr ("Every plugin runs in a separate process (Options > General settings).")
                   : r->knownToCrash && ! r->separate && r->bits != "32"
                       ? tr ("LYNX SHARE always runs this plugin in a separate process because of known problems. To switch that off for all plugins: Settings › LYNX extras › \"{0}\".",
                             { tr ("Crash-prone plugins run in a separate process (LYNX)") })
                   : r->crashedBefore && r->bits != "32"
                       ? tr ("This plugin crashed or stopped responding here before, so it runs in a separate process. Click to forget that: from its next load it runs inside LYNX SHARE again.")
                                          : tr ("Always run this plugin in a separate process (click to switch).") + " " + PluginWindows::alwaysSeparateHint();
        if (column == hiddenColumn)
            return tr ("Hidden: left out of the plugin lists (picker, menus, Quick-add palette). Projects still load it; click to switch.");
        if (column == statusColumn && r->status == prefs::PluginStatus::failed)
        {
            // round 190wx (C14): why, when the scan knows it (the engine's English detail, as the error boxes' "Detail")
            const auto why = persistent ? host.scanFailureReason (u8 (r->file)) : shotReason;
            return tr ("The scan couldn't load this file (it crashed, hung or isn't a plugin). Right-click > Try again.")
                   + (why.isEmpty() ? juce::String() : "\n" + tr ("Detail: {0}", { why }));
        }
        // round 190yi (notes B33, 190wt error-text item 10): the missing file's cell says what to do next too
        if (column == statusColumn && r->status == prefs::PluginStatus::missingFile)
            return tr ("This file is no longer there (moved, renamed or uninstalled). Find new plugins finds it in its new place; right-click > Remove from the list drops this row.");
        if (column == statusColumn && r->status == prefs::PluginStatus::notVerified)
            return tr ("Found by a fast scan: not examined yet, so it is not in the plugin lists. Find new plugins with Verify plugins on, or right-click > Verify (scan this file now).");
        if (column == formatColumn && yabridge::bridged (r->file)) // (round 197a)
            return tr ("A Windows plugin, through yabridge: {0}", { u8 (r->file) });
        return u8 (r->file);
    }

    // --- actions -----------------------------------------------------------------------------------------------
    // round 197a: the yabridge window, with the plugins of the list that yabridge made
    void openYabridge()
    {
        std::vector<BridgedPlugin> bridged;
        for (const auto& r : rows)
            if (yabridge::bridged (r.file))
                bridged.push_back ({ u8 (r.name), u8 (r.format), u8 (r.file) });
        showYabridgeWindow (yabridgectl, std::move (bridged), [safe = juce::Component::SafePointer<PluginManagerPanel> (this)] {
            if (safe != nullptr && ! safe->host.backgroundScan().running)
                safe->startScan (false);
        });
    }

    void toggleFavourite (int row)
    {
        const auto* r = rowAt (row);
        if (r == nullptr || r->id.empty())
            return;
        const auto on = ! r->favourite;
        if (persistent)
            host.setFavourite (r->id, on);
        rows[(std::size_t) visible[(std::size_t) row]].favourite = on;
        if (filter == prefs::PluginFilter::favourites)
            refilter();
        else
            table.repaintRow (row);
    }

    // Round 190qi (core/PluginPicks.h): the plugin out of / back into the plugin lists (the pickers, the menus, the
    // Quick-add palette); projects that use it still load it
    void toggleHidden (int row)
    {
        const auto* r = rowAt (row);
        if (r == nullptr || r->id.empty())
            return;
        const auto on = ! r->hidden;
        if (persistent)
            host.setHidden (r->id, on);
        rows[(std::size_t) visible[(std::size_t) row]].hidden = on;
        if (filter == prefs::PluginFilter::hidden)
            refilter();
        else
            table.repaintRow (row);
    }

    // Round 190gg (B1): the plugin on / off the "always in a separate process" list. On: its instances in the open
    // project move to their own processes now (as the crash prompt's choice); off: new instances and other projects run
    // it inside LYNX again (an instance keeps its own Processing › "Run in a separate process").
    // Round 192a: a plugin that is ticked because it crashed here before is forgotten by the same click.
    void toggleSeparate (int row)
    {
        const auto* r = rowAt (row);
        if (r == nullptr || r->id.empty() || r->status == prefs::PluginStatus::failed || r->bits == "32" || allSeparate)
            return;
        if (r->knownToCrash && ! r->separate) // (round 192a: LYNX's own list; its switch is in the hint)
            return;
        const auto on = ! r->separate && ! r->crashedBefore;
        const auto name = u8 (r->name);
        if (persistent)
        {
            if (on)
                PluginWindows::alwaysRunSeparately (engine, name);
            else
            {
                setPluginAlwaysSeparate (name, false);
                forgetPluginCrash (name);
            }
        }
        for (auto& other : rows) // (both are kept by name: its other formats too)
            if (u8 (other.name).equalsIgnoreCase (name))
            {
                other.separate = on;
                other.crashedBefore = false;
            }
        table.repaint();
    }

public:
    juce::PopupMenu rowMenu (int row) // (round 190zc-W: built apart from its showing, for the checks)
    {
        juce::PopupMenu menu;
        const auto* r = rowAt (row);
        if (r == nullptr)
            return menu;
        const auto file = u8 (r->file);
        if (! r->id.empty())
        {
            // (issue #429, round 190wm: one name, the tick shows the state; audit 190wd C5)
            menu.addItem (tr ("Favorite"), true, r->favourite, [this, row] { toggleFavourite (row); });
            // (issue #429, round 190vm: one name, the tick shows the state)
            menu.addItem (tr ("Hide from the plugin lists"), true, r->hidden, [this, row] { toggleHidden (row); });
            if (r->crashedBefore && r->bits != "32" && ! allSeparate) // (round 192a: the tick of the Separate process column, in words)
                menu.addItem (tr ("Forget that {0} crashed (from its next load it runs inside LYNX SHARE)", { u8 (r->name) }), [this, row] { toggleSeparate (row); });
        }
        if (r->status == prefs::PluginStatus::notVerified) // (round 190zb_c)
            menu.addItem (tr ("Verify (scan this file now)"), persistent && ! host.backgroundScan().running, false, [this, file] {
                host.startBackgroundScanOfFiles (juce::StringArray { file });
                updateScan();
            });
        if (r->status == prefs::PluginStatus::failed)
            menu.addItem (tr ("Try again (scan this file now)"), persistent && ! host.backgroundScan().running, false, [this, file] {
                host.forgetFile (file);
                host.startBackgroundScanOfFiles (juce::StringArray { file });
                reload();
                updateScan();
            });
        menu.addItem (tr ("Remove from the list"), persistent, false, [this, file] {
            host.forgetFile (file);
            reload();
        });
        menu.addSeparator();
        menu.addItem (tr ("Show in folder"), juce::File::isAbsolutePath (file) && juce::File (file).exists(), false,
                      [file] { juce::File (file).revealToUser(); });
        menu.addItem (tr ("Copy path"), [file] { juce::SystemClipboard::copyTextToClipboard (file); });
        return menu;
    }
    int rowCountForCheck() const { return (int) visible.size(); }
    juce::String rowNameForCheck (int row) const { const auto* r = rowAt (row); return r != nullptr ? u8 (r->name) : juce::String(); }
    bool rowFailedForCheck (int row) const { const auto* r = rowAt (row); return r != nullptr && r->status == prefs::PluginStatus::failed; }

private:
    void showRowMenu (int row)
    {
        if (rowAt (row) != nullptr)
            rowMenu (row).showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }

    void startScan (bool all)
    {
        if (! persistent || host.backgroundScan().running)
            return;
        if (all)
            host.forgetAll();
        // round 190zb_c (H-scan ac4ab4): FL's "Verify plugins" off = its fast scan (Find new plugins only; Rescan all
        // always examines every file)
        fastRunning = ! all && ! verifyBox.getToggleState();
        if (fastRunning)
            host.startBackgroundFastScan();
        else
            host.startBackgroundScan();
        reload();
        updateScan();
    }

    void confirmRescanAll()
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Rescan all plugins"),
                                            // round 190yq (ledger C-pluginManager 40b5b3, flchg-0159): FL 2025's warning first, word for
                                            // word ("Rescanning all plugins can take a very long time.", PluginManager.exe), then what
                                            // LYNX does
                                            tr ("Rescanning all plugins can take a very long time. LYNX SHARE forgets every plugin it found (and the ones "
                                                "that failed) and examines all plugin folders again; it stays usable meanwhile. Are you sure?"),
                                            tr ("Rescan"), tr ("Cancel"), this,
                                            juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PluginManagerPanel> (this)] (int result) {
                                                if (safe != nullptr && result == 1)
                                                    safe->startScan (true);
                                            }));
    }

    void chooseFile()
    {
        // (round 190fw: and VST2 modules, e.g. Image-Line's "FL Studio VSTi.dll")
       #if JUCE_WINDOWS
        const juce::String patterns ("*.vst3;*.clap;*.dll");
       #elif JUCE_LINUX || JUCE_BSD
        const juce::String patterns ("*.vst3;*.clap;*.so");
       #else
        const juce::String patterns ("*.vst3;*.clap");
       #endif
        chooser = lynx::ui::makeFileChooser (tr ("Add a plugin file"), juce::File::getSpecialLocation (juce::File::userHomeDirectory),
                                                       patterns);
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectDirectories,
                              [safe = juce::Component::SafePointer<PluginManagerPanel> (this)] (const juce::FileChooser& c) {
                                  if (safe == nullptr || c.getResult() == juce::File() || ! safe->persistent)
                                      return;
                                  safe->host.forgetFile (c.getResult().getFullPathName());
                                  safe->host.startBackgroundScanOfFiles (juce::StringArray { c.getResult().getFullPathName() });
                                  safe->updateScan();
                              });
    }

public:
    juce::String shotWaitingFor, shotReason; // (round 190wx: --round190wxshot)
    void addRowForShot (prefs::PluginRow r)
    {
        rows.push_back (std::move (r));
        refilter();
    }
    void setVerifyForShot (bool on) { verifyBox.setToggleState (on, juce::dontSendNotification); }

    void updateScan()
    {
        auto state = persistent ? host.backgroundScan() : PluginHost::ScanState {};
        if (! persistent && shotWaitingFor.isNotEmpty())
        {
            state.running = state.waitingForWindow = true;
            state.progress = 0.42f;
            state.file = shotWaitingFor;
        }
        progressValue = state.progress;
        if (progress.isVisible() != state.running)
        {
            progress.setVisible (state.running);
            resized();
        }
        stop.setEnabled (state.running);
        skip.setVisible (state.waitingForWindow);
        scanNew.setEnabled (persistent && ! state.running);
        verifyBox.setEnabled (! state.running);
        rescanAll.setEnabled (persistent && ! state.running);
        addFile.setEnabled (persistent && ! state.running);
        if (state.waitingForWindow) // round 190wx (C13): as in FL Studio, the scan waits for the user
            scanStatus.setText (tr ("Waiting for {0}: it shows a window (a license or first-run box). Answer it, or Skip.", { state.file }),
                                juce::dontSendNotification);
        else if (state.running)
            scanStatus.setText (tr ("Scanning: {0}", { state.file }), juce::dontSendNotification);
        // round 190zc-W (C-pluginManager 959a8b, UX-pluginManager-D03): a selected plugin with a problem: its next step in the
        // status line (it was in a tooltip only; "File not found" had none in sight)
        else if (const auto* r = rowAt (table.getSelectedRow()); r != nullptr && r->status == prefs::PluginStatus::failed)
            scanStatus.setText (tr ("{0} failed to load: right-click it > Try again, or rescan all.", { u8 (r->name) }), juce::dontSendNotification);
        else if (r != nullptr && r->status == prefs::PluginStatus::missingFile)
            scanStatus.setText (tr ("{0}: the file is gone. Find new plugins finds it if it moved; right-click > Remove from the list drops the row.", { u8 (r->name) }),
                                juce::dontSendNotification);
        else if (state.finished > 0)
            scanStatus.setText (state.found == 1 ? tr ("Last scan: 1 new plugin.") : tr ("Last scan: {0} new plugins.", { juce::String (state.found) }),
                                juce::dontSendNotification);
        else
            scanStatus.setText (tr ("Each plugin file is examined in a separate process: one that crashes is marked as failed and skipped later; rescan it to try again."),
                                juce::dontSendNotification);
    }

    void selectedRowsChanged (int) override { updateScan(); } // (round 190zc-W, 959a8b)

    void timerCallback() override
    {
        const auto state = host.backgroundScan();
        updateScan();
        if (state.finished != lastFinished)
        {
            lastFinished = state.finished;
            reload();
            if (fastRunning) // FL's box when its fast scan ends ("Fast scan completed|...", FLEngine 0xd93a14)
            {
                fastRunning = false;
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Fast scan completed"),
                                                        tr ("The plugins found in the plugin folders have been added to the list. Plugins have not been verified as "
                                                            "working: the ones marked Not verified are examined by Find new plugins with Verify plugins on."),
                                                        {}, this);
            }
        }
        else if (state.running && ++ticks % 8 == 0)
            reload(); // show what was found so far
    }

    AudioEngine& engine;
    PluginHost& host;
    bool persistent, allSeparate = false;
    std::function<void()> onFolders;
    std::vector<prefs::PluginRow> rows;
    std::vector<int> visible;
    prefs::PluginFilter filter = prefs::PluginFilter::all;
    int lastFinished = 0, ticks = 0;
    bool fastRunning = false; // (round 190zb_c)
    double progressValue = 0.0;

    juce::TextEditor search;
    std::array<juce::TextButton, filterCount> filterButtons;
    juce::Label count, scanStatus, emptyHint;
    juce::TableListBox table;
    ui::RowHover rowHover; // (round 190yq; after the table: detached first)
    juce::ProgressBar progress { progressValue };
    juce::TextButton scanNew { tr ("Find new plugins") }, rescanAll { tr ("Rescan all...") }, stop { tr ("Stop") }, skip { tr ("Skip") },
        foldersButton { tr ("Plugin folders...") }, addFile { tr ("Add plugin file...") };
    // round 190zb_c (H-scan ac4ab4): FL Plugin Manager's chkVerifyPlugins, beside its "Find installed plugins" button
    juce::ToggleButton verifyBox { tr ("Verify plugins") };
    juce::TextButton yabridgeButton; // (round 197a: Linux, when yabridgectl is installed)
    juce::String yabridgectl;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

void showPluginManager (AudioEngine& engine, std::function<void()> onFolders)
{
    // round 190yl (audit C-pluginManager 7eb558): resizable, no smaller than its top row of filters needs
    if (auto* w = openToolWindow (std::make_unique<PluginManagerPanel> (engine, true, std::move (onFolders)), tr ("Plugin manager"), "plugin-manager", true))
        w->setResizeLimits (960, 420, 8192, 8192); // (round 190zb_c: 960 with the Verify plugins box in the bottom row)
}

std::unique_ptr<juce::Component> makePluginManagerPanel (AudioEngine& engine, bool persistent, std::function<void()> onFolders)
{
    return std::make_unique<PluginManagerPanel> (engine, persistent, std::move (onFolders));
}

juce::String pluginManagerSeparateHintForShot (juce::Component& panel, const juce::String& plugin)
{
    if (auto* p = dynamic_cast<PluginManagerPanel*> (&panel))
        for (int row = 0; row < p->rowCountForCheck(); ++row)
            if (p->rowNameForCheck (row) == plugin)
                return p->getCellTooltip (row, separateColumn);
    return {};
}

juce::PopupMenu pluginManagerRowMenuForCheck (juce::Component& panel, bool failedRow, const juce::String& plugin)
{
    auto* p = dynamic_cast<PluginManagerPanel*> (&panel);
    if (p == nullptr)
        return {};
    for (int row = 0; row < p->rowCountForCheck(); ++row)
        if (p->rowFailedForCheck (row) == failedRow && (plugin.isEmpty() || p->rowNameForCheck (row) == plugin))
            return p->rowMenu (row);
    return {};
}

std::unique_ptr<juce::Component> makePluginManagerPanelForShot (AudioEngine& engine, const juce::String& waitingFor, const juce::String& failedReason)
{
    auto panel = std::make_unique<PluginManagerPanel> (engine, false, std::function<void()> {});
    panel->shotWaitingFor = waitingFor;
    panel->shotReason = failedReason;
    panel->updateScan();
    panel->resized();
    return panel;
}

// round 190zb_c: the panel with one "Not verified" row and Verify plugins off (--formats190zbcshot)
std::unique_ptr<juce::Component> makePluginManagerPanelForFastScanShot (AudioEngine& engine)
{
    auto panel = std::make_unique<PluginManagerPanel> (engine, false, std::function<void()> {});
    panel->addRowForShot (PluginManagerPanel::unverifiedRow ("C:\\Program Files\\Steinberg\\VstPlugins\\OldSynth.dll"));
    panel->setVerifyForShot (false);
    panel->resized();
    return panel;
}

juce::String pluginManagerFailedTooltip (juce::Component& panel)
{
    if (auto* p = dynamic_cast<PluginManagerPanel*> (&panel))
        return p->failedTooltipForShot();
    return {};
}
} // namespace lynx
