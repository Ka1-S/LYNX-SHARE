#pragma once

// Round 190so (issue #295, core/MixerRows.h › widemeter): the wide stereo meter of the Playlist's track headers and of its
// mixer rows. Rows widemeter::scaleFrom px tall or taller: the highest peak since a reset on top, the dB marks left of the
// two bars; shorter rows: the value left of the bars (from widemeter::valueFrom px), else the bars alone. -60..+6 dB, as the
// Mixer's scale; green under -18 dB, yellow to -6 dB, red above (the Mixer's colours). Header only.

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/MixerRows.h"
#include "ui/Theme.h"

namespace lynx::ui
{
// The value box of a meter drawn in `area` (empty: none at that height); a press there resets the peak.
inline juce::Rectangle<int> wideMeterValueBox (juce::Rectangle<int> area)
{
    if (area.getHeight() >= widemeter::scaleFrom)
        return area.withHeight (12);
    if (area.getHeight() + 4 >= widemeter::valueFrom)
        return area.withWidth (juce::jmax (0, area.getWidth() - 13));
    return {};
}

// `level` / `peak`: the bar and the hold line of each side (linear gain); `peakMax`: the value shown.
inline void paintWideMeter (juce::Graphics& g, juce::Rectangle<int> area, const float level[2], const float peak[2], float peakMax)
{
    using namespace theme;
    g.setColour (colour::bg0);
    g.fillRect (area);
    const auto tall = area.getHeight() >= widemeter::scaleFrom;
    const auto valueBox = wideMeterValueBox (area);
    auto bars = area.reduced (1, 2);
    if (tall)
    {
        bars = bars.withTrimmedTop (13).withTrimmedLeft (14);
        g.setColour (colour::bg2);
        g.fillRect (valueBox.reduced (1, 1));
    }
    else
        bars = bars.withLeft (bars.getRight() - 11);
    const auto text = juce::String (widemeter::peakText (peakMax));
    if (! valueBox.isEmpty())
    {
        g.setColour (peakMax >= 0.999f ? colour::meterClip : colour::textPrimary);
        g.setFont (font (tall ? 9.0f : 8.5f, true));
        g.drawText (text, tall ? valueBox : valueBox.withTrimmedRight (1), tall ? juce::Justification::centred : juce::Justification::centredRight, false);
    }
    const auto top = (float) bars.getY(), bottom = (float) bars.getBottom(), span = bottom - top;
    if (tall)
    {
        g.setColour (colour::textSecondary);
        g.setFont (font (theme::px (7.0f)));
        const auto all = area.getHeight() >= 60;
        for (const auto db : widemeter::marks)
        {
            if (! all && (db == -18.0f || db == -42.0f))
                continue;
            const auto y = bottom - widemeter::position (db) * span;
            g.drawText (juce::String ((int) db), juce::Rectangle<float> ((float) area.getX(), y - 5.0f, 13.0f, 10.0f), juce::Justification::centredRight, false);
        }
    }
    const auto sideWidth = juce::jmax (1, (bars.getWidth() - 1) / 2);
    const auto yAt = [&] (float db) { return bottom - widemeter::position (db) * span; };
    for (int side = 0; side < 2; ++side)
    {
        const auto bar = juce::Rectangle<float> ((float) (bars.getX() + side * (sideWidth + 1)), top, (float) sideWidth, span);
        g.setColour (colour::bg3);
        g.fillRect (bar);
        const auto levelY = yAt (widemeter::gainToDb (level[side]));
        struct Band { float from, to; juce::Colour c; };
        const Band bands[] = { { -60.0f, -18.0f, colour::meterLow }, { -18.0f, -6.0f, colour::meterMid }, { -6.0f, 6.0f, colour::meterClip } };
        for (const auto& b : bands)
        {
            const auto y0 = juce::jmax (levelY, yAt (b.to)), y1 = yAt (b.from);
            if (y1 > y0)
            {
                g.setColour (b.c);
                g.fillRect (juce::Rectangle<float> (bar.getX(), y0, bar.getWidth(), y1 - y0));
            }
        }
        if (peak[side] > 0.001f)
        {
            g.setColour (colour::textPrimary);
            g.fillRect (juce::Rectangle<float> (bar.getX(), juce::jmax (top, yAt (widemeter::gainToDb (peak[side])) - 1.0f), bar.getWidth(), 1.0f));
        }
    }
}
} // namespace lynx::ui
