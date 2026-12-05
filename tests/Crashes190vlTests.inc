// Round 190vl (yannikthegenius, LYNX 0.1.33 Linux AppImage): #401 / #403, both crash reports one stack overflow
// (QuickTipWindow::getDesktopScaleFactor <-> juce::Component::getApproximateScaleFactorForComponent) when the pointer went onto
// a quick tip's bubble; #402, the About window shorter than its text drew its last lines under the buttons. The window
// parts run in --selftest "round190vl" (src/Round190vlCheck.inc); here the dialog rule and the bubble's guard in the source.

#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/DialogRules.h"

namespace crashes190vl
{
inline std::string sourceText (const char* relative)
{
    const auto here = std::filesystem::path (__FILE__).parent_path().parent_path() / "src";
    for (const auto& root : { here, std::filesystem::current_path() / "src", std::filesystem::current_path().parent_path() / "src" })
        if (std::filesystem::is_regular_file (root / relative))
        {
            std::ifstream in (root / relative, std::ios::binary);
            std::stringstream s;
            s << in.rdbuf();
            return s.str();
        }
    return {};
}

// the body of the function whose definition starts with `head` (up to the closing brace at the start of a line)
inline std::string bodyOf (const std::string& text, const std::string& head)
{
    const auto at = text.find (head);
    if (at == std::string::npos)
        return {};
    const auto end = text.find ("\n}", at);
    return end == std::string::npos ? std::string() : text.substr (at, end - at);
}
} // namespace crashes190vl

TEST (crashes190vl_402_dialog_parts_scroll_above_the_buttons)
{
    using lynx::dialogrules::scrollArea;
    // at the full height the parts fit: no scrolling area (the window lays out and paints as before)
    CHECK (! scrollArea (45, 520, 520).scrolls());
    CHECK (! scrollArea (45, 300, 520).scrolls());
    // one pixel short: they scroll, from under the title row to 8 px above the buttons
    const auto shortByOne = scrollArea (45, 520, 519);
    CHECK (shortByOne.scrolls() && shortByOne.top == 45 && shortByOne.height == 474 && shortByOne.contentHeight == 475);
    // yannik's About, 219 px tall: the button row at 219 - 48, the area above it, every part reachable by scrolling
    const auto about = scrollArea (45, 560, 219 - 48 - 8);
    CHECK (about.scrolls() && about.height == 118 && about.contentHeight == 515 && about.top + about.height <= 219 - 48);
    // no room at all for an area (under 8 px): the window shows what it can, nothing negative
    CHECK (! scrollArea (45, 560, 50).scrolls());
    CHECK (! scrollArea (45, 560, 30).scrolls());
    CHECK (scrollArea (45, 560, 53).scrolls() && scrollArea (45, 560, 53).height == 8);
}

TEST (crashes190vl_401_403_the_quick_tip_never_asks_its_own_scale)
{
    // The bubble's window scale came from the component under the mouse; on X11 that can be the bubble itself, whose scale
    // is this function: an endless loop (0.1.33's crash reports). The window's scale goes through scaleForPointerOn, which
    // answers the last good scale for the bubble (or a child of it) and for a question that comes back round.
    const auto text = crashes190vl::sourceText ("ui/HintBar.cpp");
    CHECK (! text.empty());
    const auto window = crashes190vl::bodyOf (text, "float QuickTipWindow::getDesktopScaleFactor() const");
    CHECK (! window.empty());
    CHECK (window.find ("scaleForPointerOn") != std::string::npos);
    CHECK (window.find ("return scaleFor (") == std::string::npos);
    const auto guard = crashes190vl::bodyOf (text, "float QuickTipWindow::scaleForPointerOn (const juce::Component* underMouse) const");
    CHECK (! guard.empty());
    CHECK (guard.find ("underMouse == this") != std::string::npos);
    CHECK (guard.find ("isParentOf (underMouse)") != std::string::npos);
    CHECK (guard.find ("askingScale") != std::string::npos);
    // the guard comes before the question (scaleFor) is asked
    CHECK (guard.find ("underMouse == this") < guard.find ("scaleFor (underMouse)"));
    // no other window overrides its scale from the component under the mouse without the same guard
    const auto header = crashes190vl::sourceText ("ui/HintBar.h");
    CHECK (header.find ("float scaleForPointerOn (const juce::Component* underMouse) const;") != std::string::npos);
}
