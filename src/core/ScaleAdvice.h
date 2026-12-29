#pragma once

// Round 190zg-c (audit K-scaling 599de9): a one-time hint on the first start when the screen asks for another Interface
// size (Settings › General; toolbarlayout::uiScales). JUCE-free, so the rule is tested in the core tests.
//
// - A 4K screen (3840 px wide or more) that the system does not scale (under 125 %): LYNX's 13 px text is tiny there, so
//   150 % is offered (200 % would show a 1920 px desk, the size LYNX is laid out for, but halves the room; 150 % keeps
//   2560 px of room, the common choice for a 27" 4K screen).
// - A screen narrower than 1366 px (in the system's own scaled pixels): the toolbar folds its panels and the windows
//   do not fit, so the largest smaller step that gives at least 1366 px of room is offered (90 % for 1280 px).
// - Nothing when the user has already chosen a size (anything but 100 %), or when the screen is in between.

#include <array>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>
#include <string_view>

namespace lynx::scaleadvice
{
inline constexpr int fourKWidth = 3840, smallWidth = 1366;
inline constexpr std::array<int, 2> smallerSteps { 90, 80 }; // (toolbarlayout::uiScales below 100, largest first)

// the Interface size to offer (percent), or 0 for none
inline int suggested (int physicalWidth, double systemScale, int currentPercent) noexcept
{
    if (currentPercent != 100 || physicalWidth <= 0)
        return 0;
    const auto scale = systemScale > 0.0 ? systemScale : 1.0;
    if (physicalWidth >= fourKWidth && scale < 1.25)
        return 150;
    const auto logical = (double) physicalWidth / scale;
    if (logical >= smallWidth)
        return 0;
    for (const auto step : smallerSteps)
        if (logical * 100.0 / step >= smallWidth)
            return step;
    return smallerSteps.back();
}
// ---- Round 197a (research row 12): the Linux desktop's own scale, read at the first start ---------------------------------
// GNOME and KDE under Wayland scale their own windows (125 %, 150 %...), but LYNX runs through XWayland, where JUCE often sees
// a scale of 1: LYNX's 13 px text then looks tiny beside the rest of the desktop. The desktop's choice is read from where the
// desktops keep it (environment and settings files only, no program is run), and when JUCE did not apply it the one-time
// Interface size notice offers the step nearest to it. Nothing changes unless the user clicks.

// a number of "Key=1.5"-style lines inside [group] of an INI file (kdeglobals [KScreen] ScaleFactor, kwinrc [Xwayland] Scale);
// 0 when it is not there or not a number
inline double iniNumber (std::string_view text, std::string_view group, std::string_view key)
{
    std::istringstream in { std::string (text) };
    std::string line;
    bool inside = false;
    while (std::getline (in, line))
    {
        while (! line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        const auto first = line.find_first_not_of (" \t");
        if (first == std::string::npos)
            continue;
        line = line.substr (first);
        if (line.front() == '[')
        {
            inside = line == "[" + std::string (group) + "]";
            continue;
        }
        if (! inside || line.rfind (std::string (key), 0) != 0)
            continue;
        auto rest = std::string_view (line).substr (key.size());
        while (! rest.empty() && (rest.front() == ' ' || rest.front() == '\t'))
            rest.remove_prefix (1);
        if (rest.empty() || rest.front() != '=')
            continue;
        const auto value = std::string (rest.substr (1));
        char* end = nullptr;
        const auto v = std::strtod (value.c_str(), &end);
        return end != value.c_str() && std::isfinite (v) ? v : 0.0;
    }
    return 0.0;
}

// GNOME's ~/.config/monitors.xml: the <scale> of the primary logical monitor of the first configuration (Mutter writes the
// current one first), else the first one's; 0 when none
inline double gnomeMonitorsScale (std::string_view xml)
{
    const auto configEnd = xml.find ("</configuration>");
    const auto config = xml.substr (0, configEnd);
    double first = 0.0;
    for (std::size_t at = config.find ("<logicalmonitor>"); at != std::string_view::npos; at = config.find ("<logicalmonitor>", at + 1))
    {
        const auto end = config.find ("</logicalmonitor>", at);
        const auto monitor = config.substr (at, end == std::string_view::npos ? std::string_view::npos : end - at);
        const auto tag = monitor.find ("<scale>");
        if (tag == std::string_view::npos)
            continue;
        const auto value = std::string (monitor.substr (tag + 7, 16));
        const auto v = std::strtod (value.c_str(), nullptr);
        if (! (v > 0.0 && v < 10.0))
            continue;
        if (monitor.find ("<primary>yes</primary>") != std::string_view::npos)
            return v;
        if (first == 0.0)
            first = v;
    }
    return first;
}

struct DesktopScaleSources
{
    std::string gdkScale, gdkDpiScale, qtScaleFactor; // the environment's values ("" = not set)
    std::string kdeglobals, kwinrc, monitorsXml;      // the files' texts ("" = no file)
};

// the desktop's scale (1.0 = none known); the user's explicit environment first, then KDE, then GNOME
inline double desktopScale (const DesktopScaleSources& s)
{
    const auto number = [] (const std::string& text) {
        char* end = nullptr;
        const auto v = std::strtod (text.c_str(), &end);
        return end != text.c_str() && std::isfinite (v) && v > 0.0 && v < 10.0 ? v : 0.0;
    };
    const auto gdk = number (s.gdkScale), gdkDpi = number (s.gdkDpiScale);
    if (gdk > 0.0 || gdkDpi > 0.0)
        return (gdk > 0.0 ? gdk : 1.0) * (gdkDpi > 0.0 ? gdkDpi : 1.0);
    if (const auto qt = number (s.qtScaleFactor); qt > 0.0)
        return qt;
    if (const auto kde = iniNumber (s.kdeglobals, "KScreen", "ScaleFactor"); kde > 0.0 && kde < 10.0)
        return kde;
    if (const auto xwayland = iniNumber (s.kwinrc, "Xwayland", "Scale"); xwayland > 0.0 && xwayland < 10.0)
        return xwayland;
    if (const auto gnome = gnomeMonitorsScale (s.monitorsXml); gnome > 0.0)
        return gnome;
    return 1.0;
}

// the Interface size step (toolbarlayout::uiScales from 110 up) nearest to what the desktop asks beyond what JUCE applies, or 0:
// nothing when the user chose a size already, the desktop asks under 125 %, or JUCE's scale covers it (within 0.12)
inline int suggestedForDesktop (double desktop, double systemScale, int currentPercent) noexcept
{
    constexpr std::array<int, 6> steps { 110, 125, 150, 175, 200, 250 };
    const auto system = systemScale > 0.0 ? systemScale : 1.0;
    if (currentPercent != 100 || desktop < 1.25 || desktop - system < 0.12)
        return 0;
    const auto wanted = desktop / system * 100.0;
    auto best = steps.front();
    for (const auto step : steps)
        if (std::abs (step - wanted) < std::abs (best - wanted))
            best = step;
    return best;
}
} // namespace lynx::scaleadvice
