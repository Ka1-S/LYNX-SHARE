#pragma once

// Round 190zp sub-round B (audit C-clipGrid:12.0:be0689; coordinator decision 190zg a-2 option b): Live 12's View › Overview
// (Ctrl+Alt+O) in the Session view of the Clip-launch layout. Live 12 shows the ARRANGEMENT's overview there (the song's
// clips in their colours, the section lines, the frame of the Arrangement's visible range) as a strip about 16 px tall at
// the top of the main area, above the track titles, across the whole width, off by default in the Session view (lead
// captures 190zg raw/lp06-overview.png, lp06-strip*.png; View menu lv02-view-session-menu.png: "Overview Ctrl+Alt+O",
// not ticked in the Session). It is not a map of the Session's columns.
//
// LYNX reuses the Playlist's own overview strip (OverviewBar with the Playlist's paintOverview), so a drag of its window
// scrolls / zooms the Arrangement as the Playlist's strip does. Painted only when something it shows changed: sync() runs
// on the clip grid's own frame step (the grid runs it only while it is on screen) and repaints when the song's stamp or
// the Arrangement's range moved; no timer of its own. Only in the Clip-launch layout's Session-only view (in "Both" the
// Arrangement shows its own strip); off by default (clipGridOverviewShown, kept with the UI settings).

#include <array>
#include <cstdint>
#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/EditorTools.h"
#include "ui/Theme.h"

namespace lynx
{
class SessionOverviewStrip final : public juce::Component
{
public:
    struct Source
    {
        std::function<void (juce::Graphics&, juce::Rectangle<float>, double total)> paint; // the miniature
        std::function<std::array<double, 3>()> range;                                      // total, start, length (ticks)
        std::function<std::uint64_t()> stamp;                                              // changes when the content does
        std::function<void (double start, double length)> onChange;                        // the window dragged
        std::function<void()> onShowAll;                                                   // double-click
    };
    static constexpr int height = 16; // (Live: ~12 px strip + its gap; LYNX's Playlist overview is 16 px too)

    explicit SessionOverviewStrip (Source s) : source (std::move (s))
    {
        setTitle ("Overview");
        bar.paintContent = [this] (juce::Graphics& g, juce::Rectangle<float> area, double total) {
            if (source.paint)
                source.paint (g, area, total);
        };
        bar.onChange = [this] (double start, double length) {
            if (source.onChange)
                source.onChange (start, length);
            sync();
        };
        bar.onShowAll = [this] {
            if (source.onShowAll)
                source.onShowAll();
            sync();
        };
        addAndMakeVisible (bar);
    }

    // Repaints when the song or the Arrangement's range changed since the last call (true: it did)
    bool sync()
    {
        if (! isVisible() || ! source.range)
            return false;
        const auto r = source.range();
        auto h = source.stamp ? source.stamp() : 0u;
        for (const auto v : r)
            h = h * 1099511628211ull ^ (std::uint64_t) juce::roundToInt (v * 16.0);
        if (h == shown)
            return false;
        shown = h;
        bar.setRange (r[0], r[1], r[2]);
        bar.repaint();
        ++repaints;
        return true;
    }

    void resized() override { bar.setBounds (getLocalBounds().withTrimmedBottom (2)); }
    void paint (juce::Graphics& g) override { g.fillAll (theme::livelook::separator); }
    void visibilityChanged() override { shown = 0; }

    int repaintsForCheck() const noexcept { return repaints; }
    OverviewBar& barForCheck() noexcept { return bar; }

private:
    Source source;
    OverviewBar bar;
    std::uint64_t shown = 0;
    int repaints = 0;
};
} // namespace lynx
