// Round 190zg-c (audit K-scaling 599de9): the one-time Interface size hint (core/ScaleAdvice.h), included in
// MainComponent.cpp. A notice at the lower right on the first start that qualifies: "Use 150 %" applies the size at once
// (as Settings › General › Interface size and the toolbar's menu do); ui-scale-hint.txt keeps that it was shown.

#include "core/ScaleAdvice.h"

namespace lynx
{
void MainComponent::offerInterfaceSize (bool force)
{
    const auto flag = platform::settingsFile ("ui-scale-hint.txt");
    if (! force && (! persistent || platform::testMode() || safewrite::existsLatest (flag)))
        return;
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    if (display == nullptr)
        display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    if (display == nullptr)
        return;
    // the screen in device pixels: the logical width times the system's scale (the global Interface size is not in it)
    const auto systemScale = display->scale / (double) juce::Desktop::getInstance().getGlobalScaleFactor();
    const auto physicalWidth = juce::roundToInt (display->totalArea.getWidth() * display->scale);
    auto percent = scaleadvice::suggested (physicalWidth, systemScale, toolbarLayout.uiScale);
    // round 197a (research row 12): on Linux, the desktop's own scale (GNOME / KDE under Wayland) when JUCE did not take it
    // through XWayland: the step nearest to it, named as the desktop's
    int desktopPercent = 0;
   #if JUCE_LINUX
    {
        const auto env = [] (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}).toStdString(); };
        const auto config = [] (const char* name) {
            const auto base = juce::SystemStats::getEnvironmentVariable ("XDG_CONFIG_HOME", {});
            const auto dir = juce::File::isAbsolutePath (base) ? juce::File (base)
                                                               : juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".config");
            const auto f = dir.getChildFile (name);
            return f.existsAsFile() && f.getSize() < 1024 * 1024 ? f.loadFileAsString().toStdString() : std::string();
        };
        scaleadvice::DesktopScaleSources sources;
        sources.gdkScale = env ("GDK_SCALE");
        sources.gdkDpiScale = env ("GDK_DPI_SCALE");
        sources.qtScaleFactor = env ("QT_SCALE_FACTOR");
        sources.kdeglobals = config ("kdeglobals");
        sources.kwinrc = config ("kwinrc");
        sources.monitorsXml = config ("monitors.xml");
        const auto desktop = scaleadvice::desktopScale (sources);
        if (const auto step = scaleadvice::suggestedForDesktop (desktop, systemScale, toolbarLayout.uiScale); step > 0)
        {
            percent = step;
            desktopPercent = juce::roundToInt (desktop * 100.0);
        }
    }
   #endif
    if (! force)
        safewrite::saveWithoutSync (flag, "1");
    if (percent == 0)
        return;
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    ui::notify (ui::interfaceSizeNotice (percent, desktopPercent, [safe, percent] {
        if (safe == nullptr)
            return;
        auto layout = safe->toolbarLayout;
        layout.uiScale = percent;
        safe->setToolbarLayout (layout);
    }));
}
} // namespace lynx
