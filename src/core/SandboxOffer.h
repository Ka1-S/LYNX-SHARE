#pragma once

// Round 190zb_b (0.1.35 audit H-sandbox fbd1aa, H-vst3 bd1ba2, H-vst2 750417): what the "closed unexpectedly" dialog
// offers after a crash it can pin on a plugin. 94 % of the crash reports that named plugins (0.1.30 to 0.1.34) ran
// everything in LYNX's own process, and the sandbox caught every crash of 49 plugins in tests (round 190wx), but a user
// whose session just crashed was never told he could keep that plugin, or every plugin, out of LYNX's process.
// - the plugin itself: "Run <plugin> in a separate process from now on" (ticked), unless it runs separately anyway (the
//   user's list, or the crash-prone extra, which takes every plugin that crashed on this computer). Round 192a (issue #556): not
//   ticked when its window was merely open, unless it was open the last time too; and the answer decides: a plugin that is
//   offered goes on no list before it, nor when the tick is taken away;
// - every plugin, once per profile (the first crash pinned on a plugin): "Run every plugin in a separate process"
//   (not ticked: it costs memory and start-up time, the user decides). Never when every plugin runs separately already;
// - a VST2 gets one more line: the format has no way for a plugin to fail safely, so it may well crash again.
// The global default (Settings › General › Plugin processes: in LYNX SHARE's process) does not change here: that is an
// owner decision (notes of round 190zb_b). No JUCE here (tests/Safety190zbbTests.inc).

#include <string>
#include <string_view>
#include <vector>

namespace lynx::sandboxoffer
{
struct Facts
{
    std::string editorPlugin;  // the plugin whose editor was opening / shown when the session ended ("" none)
    std::string crashedPlugin; // the plugin module the crash's top frames are in ("" none)
    std::string format;        // the offered plugin's format as the session listed it ("VST", "VST3", "CLAP"...; "" unknown)
    bool sandboxOn = false;    // Settings › Plugin processes is not "In LYNX SHARE's process": every plugin runs apart already
    bool crashProneOn = true;  // the LYNX extra "Crash-prone plugins run in a separate process" (round 190wx)
    bool alwaysSeparate = false; // the offered plugin is on the user's own list (Plugin wrapper › Always run in a separate process)
    bool onlyOpen = false;       // round 192a: the editor's plugin: its window was open, and nothing says more against it
    bool openLastTime = false;   // ... and it was open when the session before ended like this too
    bool everyOfferMade = false; // the one-time "every plugin" offer was made before (sandbox-offer.txt)
};

struct Offer
{
    std::string plugin;          // the plugin the dialog names ("" = no offer at all)
    bool offerPlugin = false;    // the "Run <plugin> in a separate process" choice
    bool offerEvery = false;     // the one-time "Run every plugin in a separate process" choice
    bool vst2 = false;           // the plugin is a VST2 (one more line in the dialog)
    bool ticked = true;          // (round 192a) the choice is ticked when the dialog opens
    bool separateAnyway = false; // it runs separately from now on without being asked (the crash-prone extra)
    bool any() const noexcept { return offerPlugin || offerEvery; }
};

inline bool sameName (std::string_view a, std::string_view b) // (ASCII case ignored)
{
    const auto low = [] (char c) { return c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c; };
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (low (a[i]) != low (b[i]))
            return false;
    return true;
}

// Round 192a: whether something speaks against the plugin whose editor was open (not only that it was open)
inline bool suspected (const Facts& facts)
{
    return ! facts.onlyOpen || facts.openLastTime || sameName (facts.editorPlugin, facts.crashedPlugin);
}

inline Offer decide (const Facts& facts)
{
    Offer offer;
    if (facts.sandboxOn)
        return offer; // (every plugin runs in a process apart already)
    const bool editor = ! facts.editorPlugin.empty();
    offer.plugin = editor ? facts.editorPlugin : facts.crashedPlugin;
    if (offer.plugin.empty() || offer.plugin == "?")
    {
        offer.plugin.clear();
        return offer;
    }
    // the crash-prone extra takes every plugin that crashed here (rememberPluginCrash) from its next load on; an editor's
    // crash is offered as before (round 157a): the user's own list keeps it apart even with the extra off
    offer.separateAnyway = facts.crashProneOn && ! facts.alwaysSeparate;
    offer.offerPlugin = ! facts.alwaysSeparate && (editor || ! facts.crashProneOn);
    offer.ticked = ! editor || suspected (facts);
    offer.offerEvery = ! facts.everyOfferMade;
    offer.vst2 = facts.format == "VST" || facts.format == "VST2";
    return offer;
}

// The format of `name` in a session's plugin lines ("name|vendor|format|version[|separate process]", crashreporter's
// Session::plugins): the first line whose name equals `name` (ASCII case ignored), "" when none.
inline std::string formatOf (const std::vector<std::string>& pluginLines, std::string_view name)
{
    const auto same = [] (std::string_view a, std::string_view b) {
        if (a.size() != b.size())
            return false;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            auto x = (unsigned char) a[i], y = (unsigned char) b[i];
            if (x >= 'A' && x <= 'Z')
                x = (unsigned char) (x - 'A' + 'a');
            if (y >= 'A' && y <= 'Z')
                y = (unsigned char) (y - 'A' + 'a');
            if (x != y)
                return false;
        }
        return true;
    };
    for (const auto& line : pluginLines)
    {
        std::vector<std::string_view> parts;
        std::string_view rest (line);
        for (;;)
        {
            const auto bar = rest.find ('|');
            parts.push_back (rest.substr (0, bar));
            if (bar == std::string_view::npos)
                break;
            rest.remove_prefix (bar + 1);
        }
        if (parts.size() >= 3 && same (parts[0], name))
            return std::string (parts[2]);
    }
    return {};
}

// The file that remembers the one-time "every plugin" offer (in the settings folder; any content)
inline constexpr const char* offerMadeFile = "sandbox-offer.txt";
} // namespace lynx::sandboxoffer
