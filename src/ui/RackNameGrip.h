#pragma once

// Round 190zg-b (C-channelRack fa277b, ledger rack-0183): FL's Channel rack splitter, the "⋮" grip in the rack's title bar
// after the filter box. FL 2026 (FLEngine_x64.dll's title-bar form and its handlers, clean-room notes in
// /home/kauan/lynx-scratch190zg/b/rea; capture C-channelRack-rack-preview-on-4bar-fl.png): a 6 x 26 px grip with a
// left-right resize cursor and the hint "Drag to resize channel buttons"; a drag sets the channel buttons' width (FL: 77 to
// 346 px, 100 % = 84 px, so 92 % to 412 %); released off the 100 / 200 / 300 / 400 % stops it is the "Custom (N%)" width
// of Options › Channel button width; a right-click puts back 100 %, a double-click is "Size to fit".

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/ChannelRackComponent.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx::ui
{
class RackNameGrip final : public juce::Component
{
public:
    RackNameGrip (ChannelRackComponent& r, std::function<void()> saved) : rack (r), onSaved (std::move (saved))
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setRepaintsOnMouseActivity (true);
        ui::setHint (*this, tr ("Drag to resize channel buttons"));
        setTitle (tr ("Channel button width"));
    }

    static constexpr int width = 6;

    // the percent a width in pixels is (ChannelRackComponent::widthForPercent backwards), FL's 92 % to 412 %
    static int percentFor (int pixels) noexcept
    {
        return juce::jlimit (ChannelRackComponent::minButtonPercent, ChannelRackComponent::maxButtonPercent,
                             juce::roundToInt (100.0 * (1.0 + ((double) pixels / 150.0 - 1.0) / 1.05)));
    }
    // a drag's end: the stop it is near (within 2 %), else a custom width
    static int snapped (int percent) noexcept
    {
        for (const auto stop : { 100, 200, 300, 400 })
            if (std::abs (percent - stop) <= 2)
                return stop;
        return percent;
    }

    void paint (juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        g.setColour (isMouseOverOrDragging() ? theme::colour::textPrimary : theme::colour::textSecondary);
        for (const auto dy : { -5.0f, 0.0f, 5.0f })
            g.fillEllipse (c.x - 1.0f, c.y + dy - 1.0f, 2.0f, 2.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            set (100); // FL: a right-click puts back 100 %
            return;
        }
        startWidth = ChannelRackComponent::nameWidth;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || startWidth <= 0)
            return;
        dragged = percentFor (startWidth + e.getDistanceFromDragStartX());
        rack.setButtonWidth (dragged);
        rack.resized();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (startWidth > 0 && dragged > 0)
            set (snapped (dragged));
        startWidth = 0;
        dragged = 0;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            set (0); // FL: Size to fit
    }

private:
    ChannelRackComponent& rack;
    std::function<void()> onSaved;
    int startWidth = 0, dragged = 0;

    void set (int percent)
    {
        rack.setButtonWidth (percent);
        rack.resized();
        if (onSaved)
            onSaved();
    }
};
} // namespace lynx::ui
