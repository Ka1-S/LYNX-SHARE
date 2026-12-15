// Round 190zg-c (audit K-scaling 599de9): the one-time Interface size hint (core/ScaleAdvice.h), included in
// MainComponent.cpp. A notice at the lower right on the first start that qualifies: "Use 150 %" applies the size at once
// (as Settings › General › Interface size and the toolbar's menu do); ui-scale-hint.txt keeps that it was shown.

#include "core/ScaleAdvice.h"

namespace lynx
{
void MainComponent::offerInterfaceSize (bool force)
{
    const auto flag = platform::settingsFile ("ui-scale-hint.txt");
    if (! force && (! persistent || platform::testMode() || flag.existsAsFile()))
        return;
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    if (display == nullptr)
        display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    if (display == nullptr)
        return;
    // the screen in device pixels: the logical width times the system's scale (the global Interface size is not in it)
    const auto systemScale = display->scale / (double) juce::Desktop::getInstance().getGlobalScaleFactor();
    const auto physicalWidth = juce::roundToInt (display->totalArea.getWidth() * display->scale);
    const auto percent = scaleadvice::suggested (physicalWidth, systemScale, toolbarLayout.uiScale);
    if (! force)
        flag.replaceWithText ("1");
    if (percent == 0)
        return;
    ui::Notice n;
    n.kind = ui::Notice::Kind::info;
    n.id = "ui.scaleHint";
    n.text = percent > 100 ? tr ("A high-resolution screen: Interface size {0} % may read better", { juce::String (percent) })
                           : tr ("A small screen: Interface size {0} % shows more", { juce::String (percent) });
    n.detail = tr ("Change it any time in Settings › General › Interface size.");
    n.actionText = tr ("Use {0} %", { juce::String (percent) });
    n.holdMs = 15000;
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    n.action = [safe, percent] {
        if (safe == nullptr)
            return;
        auto layout = safe->toolbarLayout;
        layout.uiScale = percent;
        safe->setToolbarLayout (layout);
    };
    ui::notify (std::move (n));
}
} // namespace lynx
