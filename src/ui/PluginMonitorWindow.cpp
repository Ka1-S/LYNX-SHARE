#include "ui/PluginMonitorWindow.h"
#include <map>
#include <set>
#include "ui/ExportDialog.h" // (round 190zp-c: freezeChannel / unfreezeChannel)
#include "engine/SafeText.h"

#include "core/PluginMonitor.h"
#include "core/RackRenderer.h"
#include "engine/AudioEngine.h"
#include "engine/PluginHost.h"    // (round 190zx: PluginInstrument / PluginEffect)
#include "engine/PluginSandbox.h" // (round 190zx: sandboxBlockCost)
#include "ui/I18n.h"
#include "ui/RowHover.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
namespace
{
using namespace settingsui;

juce::String percent (double v)
{
    return v < 0.05 ? juce::String ("-") : v < 10.0 ? juce::String (v, 1) + "%" : juce::String (juce::roundToInt (v)) + "%";
}

// round 190of: a call's length, "-" for none
juce::String milliseconds (double ms)
{
    return ms < 0.005 ? juce::String ("-") : ms < 10.0 ? juce::String (ms, 2) + " ms" : juce::String (ms, 1) + " ms";
}

juce::Colour loadColour (double v)
{
    return v < 25.0 ? theme::colour::meterLow : v < 60.0 ? theme::colour::meterMid : theme::colour::meterClip;
}

juce::String describeDropoutInfo (const AudioEngine::DropoutInfo& d)
{
    if (d.count == 0)
        return {};
    auto text = tr ("Dropouts since the start: {0} (the last {1} s ago).", { juce::String ((juce::int64) d.count), juce::String (d.secondsAgo) });
    const auto load = juce::String (juce::roundToInt (d.load * 100.0));
    if (d.cause == dropouts::Cause::system)
        text << " " << tr ("Cause: driver or system latency (the load was only {0}%). Try a larger buffer or another driver.", { load });
    else if (d.slowest.isNotEmpty())
        text << " " << tr ("Cause: the processing took longer than the buffer ({0} ms). Slowest in that block: {1} ({2} ms).",
                           { juce::String (d.bufferMs, 1), d.slowest, juce::String (d.slowestMs, 1) });
    else
        text << " " << tr ("Cause: the processing came near the buffer's limit ({0}%). Try a larger buffer, or freeze the heaviest channels.", { load });
    return text;
}

class MonitorTable final : public juce::Component,
                           public juce::TooltipClient
{
public:
    std::vector<perfmon::Row> rows;
    perfmon::SortBy sort = perfmon::SortBy::current;
    std::function<void()> onSort;
    std::function<juce::String (const perfmon::Source&)> describe;
    AudioEngine* engine = nullptr; // (round 190zc-W: a row's Bypass)
    juce::String emptyText;         // round 190zc-W (C-pluginMonitor cbbc63): why the table is empty
    static constexpr int headerHeight = 24, rowHeight = 22;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg0);
        const auto cols = columns();
        // header
        g.setColour (theme::colour::bg3);
        g.fillRect (0, 0, getWidth(), headerHeight);
        g.setFont (theme::font (theme::type::small, true));
        // (round 190of: + Longest and Spikes, the calls that make the sound stutter)
        const juce::String names[] = { tr ("Plugin"), tr ("Where"), tr ("Now"), tr ("Average"), tr ("Peak"), tr ("Longest"), tr ("Spikes") };
        const auto keys = sortKeys();
        for (int c = 0; c < columnCount; ++c)
        {
            const auto on = keys[c] == sort && c != 1;
            g.setColour (on ? theme::colour::textPrimary : theme::colour::textSecondary);
            g.drawText (names[c].toUpperCase() + (on ? lynx::utf8text::toJuce (c == 0 ? " \xe2\x96\xb4" : " \xe2\x96\xbe") : juce::String()),
                        cols[c].withTrimmedLeft (8).withTrimmedRight (8).withHeight (headerHeight), c >= 2 ? juce::Justification::centredRight : juce::Justification::centredLeft);
        }
        g.setColour (theme::colour::border);
        g.fillRect (0, headerHeight - 1, getWidth(), 1);

        if (rows.empty())
        {
            g.setColour (theme::colour::textDisabled);
            g.setFont (theme::font (theme::type::body));
            g.drawFittedText (emptyText.isNotEmpty() ? emptyText : tr ("Nothing to show"), getLocalBounds().withTrimmedTop (headerHeight).reduced (16, 8),
                              juce::Justification::centred, 3);
            return;
        }

        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto y = headerHeight + i * rowHeight;
            if (y > getHeight())
                break;
            const auto& r = rows[(std::size_t) i];
            if (r.source.key == selectedKey) // round 190yv (pluginMonitor d4d7bf): the selected row (a click, Up / Down)
            {
                g.setColour (theme::colour::accentMuted);
                g.fillRect (0, y, getWidth(), rowHeight);
            }
            else if (i == rowHover.row()) // (round 190yq, audit K-feedback 2456cc: the row under the mouse, to read across it)
                ui::RowHover::fill (g, { 0, y, getWidth(), rowHeight });
            else if (i % 2 == 1)
            {
                g.setColour (theme::colour::bg1);
                g.fillRect (0, y, getWidth(), rowHeight);
            }
            g.setFont (theme::font (theme::type::body, r.source.plugin));
            g.setColour (theme::colour::textPrimary);
            g.drawText (lynx::utf8text::toJuce (r.source.name), cols[0].withY (y).withHeight (rowHeight).reduced (8, 0), juce::Justification::centredLeft, true);
            g.setFont (theme::font (theme::type::small));
            g.setColour (theme::colour::textSecondary);
            g.drawText (describe ? describe (r.source) : lynx::utf8text::toJuce (r.source.where), cols[1].withY (y).withHeight (rowHeight).reduced (8, 0),
                        juce::Justification::centredLeft, true);

            // "now": a bar under the number (full width = 100% of one core)
            auto now = cols[2].withY (y).withHeight (rowHeight).reduced (8, 5);
            g.setColour (theme::colour::bg4);
            g.fillRoundedRectangle (now.toFloat(), 2.0f);
            g.setColour (loadColour (r.current).withAlpha (0.55f));
            g.fillRoundedRectangle (now.toFloat().withWidth ((float) now.getWidth() * (float) juce::jlimit (0.0, 1.0, r.current / 100.0)), 2.0f);
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::monoFont (theme::type::small));
            g.drawText (percent (r.current), now.reduced (4, 0), juce::Justification::centredRight);
            g.setColour (theme::colour::textSecondary);
            g.drawText (percent (r.average), cols[3].withY (y).withHeight (rowHeight).reduced (8, 0), juce::Justification::centredRight);
            g.setColour (r.peak >= 60.0 ? theme::colour::meterClip : theme::colour::textSecondary);
            g.drawText (percent (r.peak), cols[4].withY (y).withHeight (rowHeight).reduced (8, 0), juce::Justification::centredRight);
            // round 190of: the longest single call (red past the device's buffer) and the spikes
            g.setColour (bufferMs > 0.0 && r.longestMs >= 0.5 * bufferMs ? theme::colour::meterClip : theme::colour::textSecondary);
            g.drawText (milliseconds (r.longestMs), cols[5].withY (y).withHeight (rowHeight).reduced (8, 0), juce::Justification::centredRight);
            g.setColour (r.spikes > 0 ? theme::colour::meterClip : theme::colour::textSecondary);
            g.drawText (r.spikes > 0 ? juce::String ((juce::int64) r.spikes) : juce::String ("-"), cols[6].withY (y).withHeight (rowHeight).reduced (8, 0),
                        juce::Justification::centredRight);
        }
    }

    // the header's hints (round 190of: what Longest and Spikes count)
    juce::String getTooltip() override
    {
        const auto mouse = getMouseXYRelative();
        if (mouse.y >= headerHeight)
            return {};
        const auto cols = columns();
        if (cols[5].contains (mouse.x, cols[5].getY()))
            return tr ("The longest single call since the reset, in milliseconds (red: half of the audio buffer or more)");
        if (cols[6].contains (mouse.x, cols[6].getY()))
            return tr ("Calls that took more than half of the time their own audio lasts: one plugin alone near the deadline, what makes the sound stutter");
        return {};
    }

    // round 190yv (pluginMonitor d4d7bf): a click on a row selects it and gives the table the keys (Up / Down, Ctrl+C);
    // a right-click selects it too and opens Copy table / Copy row. The selection follows the plugin, not the place: the
    // rows re-sort four times a second.
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.y < headerHeight)
            return;
        const auto i = (e.y - headerHeight) / rowHeight;
        if (juce::isPositiveAndBelow (i, (int) rows.size()))
            select (i);
        grabKeyboardFocus();
        if (e.mods.isPopupMenu())
            showMenu();
    }

    // round 190zc-W (C-pluginMonitor fb5edd, UX-pluginMonitor-D02): a double-click opens the row's plugin, as its menu's Open
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.y >= headerHeight && selectedRow() >= 0)
            runRowCommand (selectedRow(), 0);
    }

    // the row's commands: 0 Open, 1 Bypass (an effect slot), 2 Show in the Mixer. False: nothing to do for that row.
    bool runRowCommand (int row, int command)
    {
        if (! juce::isPositiveAndBelow (row, (int) rows.size()))
            return false;
        const auto src = rows[(std::size_t) row].source;
        const auto effect = src.track >= 0 && src.slot >= 0;
        if (command == 0)
        {
            if (effect && PluginMonitorHooks::openEffect)
                PluginMonitorHooks::openEffect (src.track, src.slot);
            else if (src.channel >= 0 && PluginMonitorHooks::openChannel)
                PluginMonitorHooks::openChannel (src.channel);
            else
                return false;
            return true;
        }
        if (command == 1)
        {
            if (! effect || engine == nullptr)
                return false;
            engine->editSong ([t = src.track, slot = src.slot] (Song& s) {
                if (juce::isPositiveAndBelow (t, (int) s.mixer.size()) && juce::isPositiveAndBelow (slot, (int) s.mixer[(std::size_t) t].effects.size()))
                    s.mixer[(std::size_t) t].effects[(std::size_t) slot].enabled = ! s.mixer[(std::size_t) t].effects[(std::size_t) slot].enabled;
            });
            return true;
        }
        if (command == 3) // round 190zp-c (C-pluginMonitor fb5edd): an instrument row's channel frozen (or unfrozen), as the rack's Freeze
        {
            if (effect || engine == nullptr || ! juce::isPositiveAndBelow (src.channel, (int) engine->getSong().channels.size()))
                return false;
            if (engine->getSong().channels[(std::size_t) src.channel].freeze.on())
                unfreezeChannel (*engine, src.channel);
            else
                freezeChannel (*engine, src.channel);
            return true;
        }
        if (command == 2 && PluginMonitorHooks::showInMixer)
        {
            auto track = src.track;
            if (! effect && engine != nullptr && juce::isPositiveAndBelow (src.channel, (int) engine->getSong().channels.size()))
                track = engine->getSong().channels[(std::size_t) src.channel].mixerTrack;
            if (track < 0)
                return false;
            PluginMonitorHooks::showInMixer (track);
            return true;
        }
        return false;
    }
    bool slotBypassed (int row) const
    {
        if (engine == nullptr || ! juce::isPositiveAndBelow (row, (int) rows.size()))
            return false;
        const auto& src = rows[(std::size_t) row].source;
        const auto& song = engine->getSong();
        return juce::isPositiveAndBelow (src.track, (int) song.mixer.size()) && juce::isPositiveAndBelow (src.slot, (int) song.mixer[(std::size_t) src.track].effects.size())
               && ! song.mixer[(std::size_t) src.track].effects[(std::size_t) src.slot].enabled;
    }


    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress ('c', juce::ModifierKeys::commandModifier, 0))
        {
            juce::SystemClipboard::copyTextToClipboard (tableText());
            return true;
        }
        const auto at = selectedRow();
        if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
        {
            if (! rows.empty())
                select (at < 0 ? 0 : juce::jlimit (0, (int) rows.size() - 1, at + (k == juce::KeyPress::upKey ? -1 : 1)));
            return true;
        }
        if (k == juce::KeyPress::homeKey || k == juce::KeyPress::endKey)
        {
            if (! rows.empty())
                select (k == juce::KeyPress::homeKey ? 0 : (int) rows.size() - 1);
            return true;
        }
        return false;
    }

    void showMenu()
    {
        juce::PopupMenu menu;
        menu.addItem (tr ("Copy table"), ! rows.empty(), false, [safe = juce::Component::SafePointer<MonitorTable> (this)] {
            if (safe != nullptr)
                juce::SystemClipboard::copyTextToClipboard (safe->tableText());
        });
        const auto row = selectedRow();
        menu.addItem (tr ("Copy row"), row >= 0, false, [safe = juce::Component::SafePointer<MonitorTable> (this), row] {
            if (safe != nullptr && juce::isPositiveAndBelow (row, (int) safe->rows.size()))
                juce::SystemClipboard::copyTextToClipboard (safe->rowLine (safe->rows[(std::size_t) row]));
        });
        // round 190zc-W (C-pluginMonitor fb5edd): the slow plugin found, act on it here (FL's monitor names it only)
        if (row >= 0)
        {
            const auto& src = rows[(std::size_t) row].source;
            const auto effect = src.track >= 0 && src.slot >= 0;
            menu.addSeparator();
            menu.addItem (tr ("Open"), [safe = juce::Component::SafePointer<MonitorTable> (this), row] {
                if (safe != nullptr)
                    safe->runRowCommand (row, 0);
            });
            menu.addItem (tr ("Bypass"), effect, slotBypassed (row), [safe = juce::Component::SafePointer<MonitorTable> (this), row] {
                if (safe != nullptr)
                    safe->runRowCommand (row, 1);
            });
            menu.addItem (tr ("Show in Mixer"), PluginMonitorHooks::showInMixer != nullptr, false, [safe = juce::Component::SafePointer<MonitorTable> (this), row] {
                if (safe != nullptr)
                    safe->runRowCommand (row, 2);
            });
            // round 190zp-c (C-pluginMonitor fb5edd): a heavy instrument frozen from here (ticked while it is)
            const auto frozen = ! effect && engine != nullptr && juce::isPositiveAndBelow (src.channel, (int) engine->getSong().channels.size())
                                && engine->getSong().channels[(std::size_t) src.channel].freeze.on();
            menu.addItem (trc ("@channel: Freeze"), ! effect && src.channel >= 0, frozen, [safe = juce::Component::SafePointer<MonitorTable> (this), row] {
                if (safe != nullptr)
                    safe->runRowCommand (row, 3);
            });
        }
        if (menuForCheck != nullptr)
            *menuForCheck = menu;
        else
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }
    juce::PopupMenu* menuForCheck = nullptr; // (round 190zp-c: checks read the row menu instead of opening it)

    // the table as tab-separated text: the header line, then one line per row, the numbers as shown
    juce::String tableText() const
    {
        auto text = headerLine() + "\n";
        for (const auto& r : rows)
            text << rowLine (r) << "\n";
        return text;
    }

    int selectedRow() const
    {
        for (int i = 0; i < (int) rows.size(); ++i)
            if (rows[(std::size_t) i].source.key == selectedKey)
                return i;
        return -1;
    }

    void select (int i)
    {
        if (! juce::isPositiveAndBelow (i, (int) rows.size()))
            return;
        selectedKey = rows[(std::size_t) i].source.key;
        // (keeps the row in the window's scrolling view)
        if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
        {
            const auto top = headerHeight + i * rowHeight;
            const auto view = viewport->getViewArea();
            if (top - headerHeight < view.getY())
                viewport->setViewPosition (view.getX(), juce::jmax (0, top - headerHeight));
            else if (top + rowHeight > view.getBottom())
                viewport->setViewPosition (view.getX(), top + rowHeight - view.getHeight());
        }
        repaint();
    }

    // round 190zp-c (C-pluginMonitor c01379): a click on column `c`'s header, as checks make it; the sort it gives
    int sortByColumnForCheck (int c)
    {
        const auto keys = sortKeys();
        if (juce::isPositiveAndBelow (c, columnCount))
        {
            sort = keys[(std::size_t) c];
            if (onSort)
                onSort();
        }
        return (int) sort;
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.y >= headerHeight)
            return;
        const auto cols = columns();
        const auto keys = sortKeys();
        for (int c = 0; c < columnCount; ++c)
            if (cols[c].contains (e.x, cols[c].getY()))
            {
                sort = keys[c];
                if (onSort)
                    onSort();
            }
    }

    MonitorTable()
    {
        setWantsKeyboardFocus (true); // round 190yv (d4d7bf): Up / Down and Ctrl+C after a click on the table
        rowHover.attach (*this,
                         [this] (juce::Point<int> p) {
                             const auto i = p.y >= headerHeight ? (p.y - headerHeight) / rowHeight : -1;
                             return juce::isPositiveAndBelow (i, (int) rows.size()) ? i : -1;
                         },
                         [this] (int i) {
                             if (i >= 0)
                                 repaint (0, headerHeight + i * rowHeight, getWidth(), rowHeight);
                         });
    }

    int idealHeight() const { return headerHeight + juce::jmax (1, (int) rows.size()) * rowHeight; }
    double bufferMs = 0.0; // the device's buffer (round 190of: Longest turns red from half of it)
    ui::RowHover rowHover; // (round 190yq)
    int selectedKey = -1;  // round 190yv (d4d7bf): the selected row's source (perfmon::Source::key), -1 = none

private:
    juce::String headerLine() const
    {
        return juce::StringArray { tr ("Plugin"), tr ("Where"), tr ("Now"), tr ("Average"), tr ("Peak"), tr ("Longest"), tr ("Spikes") }.joinIntoString ("\t");
    }
    juce::String rowLine (const perfmon::Row& r) const
    {
        return juce::StringArray { lynx::utf8text::toJuce (r.source.name), describe ? describe (r.source) : lynx::utf8text::toJuce (r.source.where),
                                   percent (r.current), percent (r.average), percent (r.peak), milliseconds (r.longestMs),
                                   r.spikes > 0 ? juce::String ((juce::int64) r.spikes) : juce::String ("-") }
            .joinIntoString ("\t");
    }

    static constexpr int columnCount = 7;
    static std::array<perfmon::SortBy, columnCount> sortKeys()
    {
        return { perfmon::SortBy::name, perfmon::SortBy::name, perfmon::SortBy::current, perfmon::SortBy::average, perfmon::SortBy::peak,
                 perfmon::SortBy::longest, perfmon::SortBy::spikes };
    }
    std::array<juce::Rectangle<int>, columnCount> columns() const
    {
        const auto w = getWidth();
        const auto num = 84;
        const auto name = juce::jmax (120, (w - 5 * num) * 45 / 100);
        std::array<juce::Rectangle<int>, columnCount> c;
        c[0] = { 0, 0, name, getHeight() };
        c[1] = { name, 0, w - name - 5 * num, getHeight() };
        c[2] = { w - 5 * num, 0, num + 20, getHeight() };
        c[3] = { w - 4 * num + 20, 0, num - 20, getHeight() };
        c[4] = { w - 3 * num, 0, num, getHeight() };
        c[5] = { w - 2 * num, 0, num, getHeight() };
        c[6] = { w - num, 0, num, getHeight() };
        return c;
    }
};

class PluginMonitorPanel final : public juce::Component,
                                 private juce::Timer
{
public:
    PluginMonitorPanel (AudioEngine& e, bool live) : engine (e), measuring (live)
    {
        styleLabel (findLabel, tr ("Find"));
        addAndMakeVisible (findLabel);
        styleEditor (find);
        find.setTextToShowWhenEmpty (tr ("plugin, channel or insert"), theme::colour::textDisabled);
        find.onTextChange = [this] { refreshRows(); };
        addAndMakeVisible (find);
        pluginsOnly.setButtonText (tr ("Plugins only"));
        pluginsOnly.setTooltip (tr ("Only third-party plugins (VST3 / CLAP), not LYNX SHARE's own instruments and effects"));
        pluginsOnly.onClick = [this] { refreshRows(); };
        addAndMakeVisible (pluginsOnly);
        freeze.setButtonText (tr ("Freeze"));
        freeze.setTooltip (tr ("Stops updating the numbers"));
        addAndMakeVisible (freeze);
        resetOnPlay.setButtonText (tr ("Reset on play"));
        resetOnPlay.setTooltip (tr ("Averages and peaks start again each time playback starts"));
        resetOnPlay.setToggleState (true, juce::dontSendNotification);
        addAndMakeVisible (resetOnPlay);
        reset.onClick = [this] {
            monitor.reset();
            refreshRows();
        };
        addAndMakeVisible (reset);

        total.setFont (theme::font (theme::type::body, true));
        total.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        addAndMakeVisible (total);
        note.setFont (theme::font (theme::type::small));
        note.setColour (juce::Label::textColourId, theme::colour::textDisabled);
        note.setText (tr ("100% = one processor core busy for the whole time the audio lasts"), juce::dontSendNotification);
        addAndMakeVisible (note);
        // round 191d (NOTES-SWEEP C35, pro-audit PD-RDO-02): the heaviest mixer tracks in all (core/PluginMonitor.h trackSums)
        tracksLine.setFont (theme::font (theme::type::small));
        tracksLine.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        tracksLine.setMinimumHorizontalScale (1.0f);
        tracksLine.setTooltip (tr ("Each mixer track in all: its effects plus the instruments of the channels routed to it"));
        addChildComponent (tracksLine);
        // round 190gg (B5): the dropouts and their cause, over the table's foot
        dropoutLine.setFont (theme::font (theme::type::small));
        dropoutLine.setColour (juce::Label::textColourId, theme::colour::warning);
        dropoutLine.setMinimumHorizontalScale (1.0f);
        addChildComponent (dropoutLine);

        table.describe = [this] (const perfmon::Source& s) { return describe (s); };
        table.engine = &engine;
        table.onSort = [this] { refreshRows(); };
        viewport.setViewedComponent (&table, false);
        focusOnOpen (table); // round 190yv (d4d7bf): the window opens with the keys on the table (Up / Down, Ctrl+C)
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);

        if (measuring)
        {
            if (auto* times = engine.getProcessTimes())
                times->enabled.store (true);
            startTimerHz (4);
        }
        timerCallback();
        setSize (840, 380); // (round 190of: 720 before Longest / Spikes)
    }

    ~PluginMonitorPanel() override
    {
        if (measuring)
            if (auto* times = engine.getProcessTimes())
                times->enabled.store (false);
    }

    // --snapshot: plausible numbers for the demo project
    void fillWithSamples()
    {
        const auto list = perfmon::sources (engine.getSong());
        std::vector<std::uint64_t> busy (perfmon::keyCount, 0);
        monitor.update (list, busy, 0, 0);
        std::uint64_t audio = 0, wall = 0;
        perfmon::CallStats calls; // (round 190of: longest calls and spikes, a few on the heaviest)
        calls.longestNs.assign (perfmon::keyCount, 0);
        calls.spikes.assign (perfmon::keyCount, 0);
        table.bufferMs = 256.0 * 1000.0 / 48000.0;
        for (int step = 1; step <= 6; ++step)
        {
            audio += 250'000'000;
            std::uint64_t sum = 0;
            for (const auto& s : list)
            {
                const auto weight = (double) ((s.key * 2654435761u) % 97) / 97.0;
                const auto load = (s.plugin ? 0.09 : 0.012) + weight * weight * (s.track >= 0 ? 0.05 : 0.035) * (1.0 + 0.3 * std::sin (step + s.key));
                const auto ns = (std::uint64_t) (load * 250'000'000.0);
                busy[(std::size_t) s.key] += ns;
                sum += ns;
                const auto block = load * table.bufferMs * 1.0e6; // one call of an average block, ns
                calls.longestNs[(std::size_t) s.key] = (std::uint32_t) (block * (1.4 + 2.5 * weight * weight));
            }
            // the two heaviest show a few spikes (a plugin near the deadline now and then)
            if (step % 2 == 0)
            {
                std::vector<std::pair<std::uint64_t, int>> heaviest;
                for (const auto& s : list)
                    heaviest.push_back ({ busy[(std::size_t) s.key], s.key });
                std::sort (heaviest.rbegin(), heaviest.rend());
                for (std::size_t k = 0; k < heaviest.size() && k < 2; ++k)
                    calls.spikes[(std::size_t) heaviest[k].second] += 2 - k;
            }
            wall += sum + 4'000'000;
            monitor.update (list, busy, audio, wall, &calls);
        }
        // (a sample dropout of the second kind: the driver late while the load was low)
        AudioEngine::DropoutInfo sample;
        sample.count = 2;
        sample.system = 2;
        sample.secondsAgo = 14;
        sample.cause = dropouts::Cause::system;
        sample.load = 0.23;
        sample.bufferMs = 10.7;
        setDropoutText (describeDropoutInfo (sample));
        refreshRows();
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    MonitorTable& tableForCheck() noexcept { return table; } // (round 190yv: checks)
    juce::String emptyForCheck (const juce::String& text, bool only) // (round 190zc-W: checks; empty = the table has rows)
    {
        find.setText (text, false);
        pluginsOnly.setToggleState (only, juce::dontSendNotification);
        refreshRows();
        return table.rows.empty() ? table.emptyText : juce::String();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (14, 12);
        auto top = area.removeFromTop (28);
        findLabel.setBounds (top.removeFromLeft (44));
        find.setBounds (top.removeFromLeft (200));
        top.removeFromLeft (12);
        pluginsOnly.setBounds (top.removeFromLeft (120));
        reset.setBounds (top.removeFromRight (80));
        top.removeFromRight (8);
        resetOnPlay.setBounds (top.removeFromRight (124));
        top.removeFromRight (6);
        freeze.setBounds (top.removeFromRight (84));
        area.removeFromTop (10);
        auto bottom = area.removeFromBottom (20);
        total.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2));
        note.setBounds (bottom);
        if (tracksLine.isVisible()) // (round 191d, C35)
        {
            area.removeFromBottom (2);
            tracksLine.setBounds (area.removeFromBottom (18));
        }
        if (dropoutLine.isVisible())
        {
            area.removeFromBottom (2);
            dropoutLine.setBounds (area.removeFromBottom (34));
        }
        area.removeFromBottom (6);
        viewport.setBounds (area);
        table.setSize (area.getWidth() - (table.idealHeight() > area.getHeight() ? viewport.getScrollBarThickness() : 0), juce::jmax (area.getHeight(), table.idealHeight()));
    }

private:
    juce::String describe (const perfmon::Source& s) const
    {
        const auto& song = engine.getSong();
        if (s.channel >= 0)
        {
            const auto name = s.channel < (int) song.channels.size() ? lynx::utf8text::toJuce (song.channels[(std::size_t) s.channel].name) : juce::String();
            return tr ("Channel {0}", { juce::String (s.channel + 1) }) + (name.isNotEmpty() && name != lynx::utf8text::toJuce (s.name) ? " - " + name : juce::String())
                   + processCost (s);
        }
        const auto track = s.track == 0 ? tr ("Master") : tr ("Insert {0}", { juce::String (s.track) });
        return track + "  ·  " + tr ("slot {0}", { juce::String (s.slot + 1) }) + processCost (s);
    }

    // round 190zx (audit H-bridge32 18abbc): a plugin in a separate process or the 32-bit bridge pays a round trip per
    // block; its row says what that costs on average since the window opened ("32-bit bridge +0.12 ms a block"): the
    // audio thread's whole call minus the plugin's own processBlock time in the child (SandboxBlockCost)
    juce::String processCost (const perfmon::Source& s) const
    {
        if (! s.plugin)
            return {};
        const juce::AudioPluginInstance* instance = nullptr;
        std::shared_ptr<void> hold; // (keeps the plugin alive while it is read)
        if (s.channel >= 0)
        {
            auto instrument = engine.getChannelInstrument (s.channel);
            if (auto* p = dynamic_cast<PluginInstrument*> (instrument.get()))
                instance = &p->getInstance();
            hold = instrument;
        }
        else if (s.track >= 0 && s.slot >= 0)
        {
            auto effect = engine.getEffect (s.track, s.slot);
            if (auto* p = dynamic_cast<PluginEffect*> (effect.get()))
                instance = &p->getInstance();
            hold = effect;
        }
        if (instance == nullptr || ! isSandboxedPlugin (*instance))
            return {};
        const auto now = sandboxBlockCost (*instance);
        auto& base = costBase[s.key];
        if (base.blocks > now.blocks) // (another instance in that slot since)
            base = {};
        if (base.blocks == 0 && now.blocks > 0 && ! costSeen.count (s.key))
        {
            base = now; // (counted from the window's first look at it)
            costSeen.insert (s.key);
        }
        const auto kind = isBridged32 (*instance) ? tr ("32-bit bridge") : tr ("separate process");
        const auto blocks = now.blocks - base.blocks;
        if (blocks < 8)
            return "  ·  " + kind;
        const auto perBlock = ((now.totalMs - base.totalMs) - (now.pluginMs - base.pluginMs)) / (double) blocks;
        return "  ·  " + tr ("{0} +{1} ms a block", { kind, juce::String (std::max (0.0, perBlock), 2) });
    }
    mutable std::map<int, SandboxBlockCost> costBase;
    mutable std::set<int> costSeen;

    void timerCallback() override
    {
        if (! measuring)
            return;
        const auto playing = engine.getTransport().playing.load();
        if (playing && ! wasPlaying && resetOnPlay.getToggleState())
            monitor.reset();
        wasPlaying = playing;
        if (freeze.getToggleState())
            return;

        auto* times = engine.getProcessTimes();
        if (times == nullptr)
            return;
        std::vector<std::uint64_t> busy (perfmon::keyCount, 0);
        perfmon::CallStats calls; // (round 190of)
        calls.longestNs.assign (perfmon::keyCount, 0);
        calls.spikes.assign (perfmon::keyCount, 0);
        for (int c = 0; c < perfmon::channelKeys && c < ProcessTimes::channels; ++c)
        {
            busy[(std::size_t) c] = times->channelNs[(std::size_t) c].load (std::memory_order_relaxed);
            calls.longestNs[(std::size_t) c] = times->channelLongestNs[(std::size_t) c].exchange (0, std::memory_order_relaxed);
            calls.spikes[(std::size_t) c] = times->channelSpikes[(std::size_t) c].load (std::memory_order_relaxed);
        }
        for (std::size_t k = 0; k < times->effectNs.size(); ++k)
        {
            busy[(std::size_t) perfmon::channelKeys + k] = times->effectNs[k].load (std::memory_order_relaxed);
            calls.longestNs[(std::size_t) perfmon::channelKeys + k] = times->effectLongestNs[k].exchange (0, std::memory_order_relaxed);
            calls.spikes[(std::size_t) perfmon::channelKeys + k] = times->effectSpikes[k].load (std::memory_order_relaxed);
        }
        monitor.update (perfmon::sources (engine.getSong()), busy, times->audioNs.load(), times->wallNs.load(), &calls);
        if (auto* device = engine.getDeviceManager().getCurrentAudioDevice(); device != nullptr && device->getCurrentSampleRate() > 0.0)
            table.bufferMs = device->getCurrentBufferSizeSamples() * 1000.0 / device->getCurrentSampleRate();
        setDropoutText (describeDropouts (engine));
        refreshRows();
    }

    // round 191d (NOTES-SWEEP C35): "Heaviest mixer tracks: Insert 3 14%, Master 6%, Insert 1 2.1%" (the three highest;
    // empty when nothing costs anything yet)
    juce::String tracksText (const std::vector<perfmon::TrackSum>& sums) const
    {
        juce::StringArray parts;
        for (const auto& t : sums)
        {
            if (parts.size() == 3)
                break;
            if (t.current < 0.05)
                continue;
            parts.add ((t.track == 0 ? tr ("Master") : tr ("Insert {0}", { juce::String (t.track) })) + " " + percent (t.current));
        }
        return parts.isEmpty() ? juce::String() : tr ("Heaviest mixer tracks: {0}", { parts.joinIntoString (", ") });
    }

    void setTracksText (const juce::String& text)
    {
        tracksLine.setText (text, juce::dontSendNotification);
        if (tracksLine.isVisible() != text.isNotEmpty())
            tracksLine.setVisible (text.isNotEmpty()); // (refreshRows lays out after)
    }

public:
    juce::String tracksTextForCheck() const { return tracksLine.getText(); } // (round 191d: checks)

private:
    void setDropoutText (const juce::String& text)
    {
        dropoutLine.setText (text, juce::dontSendNotification);
        dropoutLine.setTooltip (text);
        if (dropoutLine.isVisible() != text.isNotEmpty())
        {
            dropoutLine.setVisible (text.isNotEmpty());
            resized();
        }
    }

    void refreshRows()
    {
        auto rows = monitor.rows (find.getText().toStdString(), table.sort);
        if (pluginsOnly.getToggleState())
            rows.erase (std::remove_if (rows.begin(), rows.end(), [] (const perfmon::Row& r) { return ! r.source.plugin; }), rows.end());
        table.rows = std::move (rows);
        // round 190zc-W (C-pluginMonitor cbbc63): an empty table says which case it is and what to do
        if (table.rows.empty())
        {
            const auto anything = ! monitor.rows ({}, table.sort).empty();
            table.emptyText = ! anything ? tr ("No instruments or effects to measure yet: add a channel or an effect, then play the song.")
                              : find.getText().isNotEmpty() ? tr ("Nothing matches \"{0}\". Clear Find to see every plugin.", { find.getText() })
                                                            : tr ("No third-party plugins in this project. Switch off Plugins only to see LYNX SHARE's own.");
        }
        total.setText (tr ("Whole rack: {0} (peak {1})", { percent (monitor.rackCurrent()), percent (monitor.rackPeak()) }), juce::dontSendNotification);
        setTracksText (tracksText (perfmon::trackSums (monitor.rows(), engine.getSong())));
        resized();
        table.repaint();
    }

    AudioEngine& engine;
    bool measuring = true, wasPlaying = false;
    perfmon::Monitor monitor;
    juce::Label findLabel, total, note, dropoutLine, tracksLine;
    juce::TextEditor find;
    juce::ToggleButton pluginsOnly, freeze, resetOnPlay;
    juce::TextButton reset { tr ("Reset") };
    juce::Viewport viewport;
    MonitorTable table;
};
} // namespace

void showPluginMonitor (AudioEngine& engine)
{
    // round 190yl (audit C-pluginMonitor d4d7bf): resizable, so a long table can be seen whole
    if (auto* w = openToolWindow (std::make_unique<PluginMonitorPanel> (engine, true), tr ("Plugin performance monitor"), "plugin-monitor", true))
        w->setResizeLimits (720, 300, 8192, 8192);
}

juce::String describeDropouts (AudioEngine& engine)
{
    return describeDropoutInfo (engine.dropoutInfo());
}

juce::String pluginMonitorTextForCheck (juce::Component& panel)
{
    auto* p = dynamic_cast<PluginMonitorPanel*> (&panel);
    return p != nullptr ? p->tableForCheck().tableText() : juce::String();
}

// round 191d (NOTES-SWEEP C35): the heaviest-tracks line as shown
juce::String pluginMonitorTracksTextForCheck (juce::Component& panel)
{
    auto* p = dynamic_cast<PluginMonitorPanel*> (&panel);
    return p != nullptr ? p->tracksTextForCheck() : juce::String ("no panel");
}

juce::String pluginMonitorEmptyTextForCheck (juce::Component& panel, const juce::String& find, bool pluginsOnly)
{
    auto* p = dynamic_cast<PluginMonitorPanel*> (&panel);
    return p != nullptr ? p->emptyForCheck (find, pluginsOnly) : juce::String ("no panel");
}

juce::PopupMenu pluginMonitorRowMenuForCheck (juce::Component& panel, int row)
{
    juce::PopupMenu menu;
    if (auto* p = dynamic_cast<PluginMonitorPanel*> (&panel))
    {
        auto& table = p->tableForCheck();
        table.select (row);
        table.menuForCheck = &menu;
        table.showMenu();
        table.menuForCheck = nullptr;
    }
    return menu;
}

int pluginMonitorSortForCheck (juce::Component& panel, int column)
{
    auto* p = dynamic_cast<PluginMonitorPanel*> (&panel);
    return p != nullptr ? p->tableForCheck().sortByColumnForCheck (column) : -1;
}

bool pluginMonitorRowCommandForCheck (juce::Component& panel, int row, int command)
{
    auto* p = dynamic_cast<PluginMonitorPanel*> (&panel);
    return p != nullptr && p->tableForCheck().runRowCommand (row, command);
}

int pluginMonitorKeyForCheck (juce::Component& panel, const juce::KeyPress& key)
{
    auto* p = dynamic_cast<PluginMonitorPanel*> (&panel);
    if (p == nullptr)
        return -2;
    if (key.isValid())
        p->tableForCheck().keyPressed (key);
    return p->tableForCheck().selectedRow();
}

std::unique_ptr<juce::Component> makePluginMonitorPanel (AudioEngine& engine)
{
    auto panel = std::make_unique<PluginMonitorPanel> (engine, false);
    panel->fillWithSamples();
    return panel;
}
} // namespace lynx
