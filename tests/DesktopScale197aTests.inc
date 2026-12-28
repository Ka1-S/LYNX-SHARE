// Round 197a (research row 12): the Linux desktop's own scale read at the first start (core/ScaleAdvice.h), from made-up
// environment values and settings files of KDE (kdeglobals, kwinrc) and GNOME (monitors.xml).

#include "core/ScaleAdvice.h"

TEST (desktopscale197a_sources)
{
    using namespace lynx::scaleadvice;
    CHECK (iniNumber ("[General]\nScaleFactor=2\n[KScreen]\nScaleFactor=1.5\nScreenScaleFactors=eDP-1=1.5;\n", "KScreen", "ScaleFactor") == 1.5);
    CHECK (iniNumber ("[KScreen]\r\nScaleFactor = 1.25\r\n", "KScreen", "ScaleFactor") == 1.25);
    CHECK (iniNumber ("[General]\nScaleFactor=2\n", "KScreen", "ScaleFactor") == 0.0);
    CHECK (iniNumber ("[KScreen]\nScaleFactorX=2\nScaleFactor=abc\n", "KScreen", "ScaleFactor") == 0.0);
    CHECK (iniNumber ("[Xwayland]\nScale=1.75\n", "Xwayland", "Scale") == 1.75);
    const char* monitors = "<monitors version=\"2\"><configuration>"
                           "<logicalmonitor><x>0</x><y>0</y><scale>1</scale><monitor><monitorspec><connector>HDMI-1</connector></monitorspec></monitor></logicalmonitor>"
                           "<logicalmonitor><x>1920</x><y>0</y><scale>1.5</scale><primary>yes</primary></logicalmonitor>"
                           "</configuration><configuration><logicalmonitor><scale>2</scale><primary>yes</primary></logicalmonitor></configuration></monitors>";
    CHECK (gnomeMonitorsScale (monitors) == 1.5);
    CHECK (gnomeMonitorsScale ("<monitors><configuration><logicalmonitor><scale>1.25</scale></logicalmonitor></configuration></monitors>") == 1.25);
    CHECK (gnomeMonitorsScale ("") == 0.0);

    DesktopScaleSources s;
    CHECK (desktopScale (s) == 1.0); // nothing known
    s.monitorsXml = monitors;
    CHECK (desktopScale (s) == 1.5);
    s.kwinrc = "[Xwayland]\nScale=1.25\n";
    CHECK (desktopScale (s) == 1.25); // KDE before GNOME
    s.kdeglobals = "[KScreen]\nScaleFactor=2\n";
    CHECK (desktopScale (s) == 2.0);
    s.qtScaleFactor = "1.75";
    CHECK (desktopScale (s) == 1.75); // the user's own environment first
    s.gdkScale = "2";
    s.gdkDpiScale = "0.75";
    CHECK (desktopScale (s) == 1.5);
    s.gdkScale = "x";
    s.gdkDpiScale = "";
    CHECK (desktopScale (s) == 1.75); // (a value that is no number is not there)
}

TEST (desktopscale197a_suggestion)
{
    using namespace lynx::scaleadvice;
    CHECK (suggestedForDesktop (1.5, 1.0, 100) == 150);
    CHECK (suggestedForDesktop (1.25, 1.0, 100) == 125);
    CHECK (suggestedForDesktop (2.0, 1.0, 100) == 200);
    CHECK (suggestedForDesktop (1.6, 1.0, 100) == 150); // the nearest step
    CHECK (suggestedForDesktop (3.0, 1.0, 100) == 250); // the largest step
    CHECK (suggestedForDesktop (1.5, 1.5, 100) == 0);   // JUCE took the desktop's scale already
    CHECK (suggestedForDesktop (2.0, 1.95, 100) == 0);
    CHECK (suggestedForDesktop (1.5, 1.0, 125) == 0);   // the user chose a size
    CHECK (suggestedForDesktop (1.1, 1.0, 100) == 0);   // under 125 %: nothing
    CHECK (suggestedForDesktop (1.0, 1.0, 100) == 0);
    CHECK (suggestedForDesktop (2.0, 1.25, 100) == 150); // what JUCE applies counts: 2 / 1.25 = 160 % -> 150 %
}
