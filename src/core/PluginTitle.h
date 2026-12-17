#pragma once

// Round 190zs (issues #521 / #522, yannikthegenius): the title of a hosted (third-party) plugin's window.
//  - #521: every plugin window says what it is and where it is, in the format LYNX's own effect windows use: a Mixer
//    slot's "<plugin> - <insert> (slot N)" (the Master: "Master"; an insert without a name: "Insert N"). A Channel rack
//    plugin keeps its channel's name (FL titles a generator's window with its channel too).
//  - #522: the plugin's format in brackets after its name, "Compressor [VST3]" ("[VST2]", "[CLAP]", "[LV2]", "[AU]";
//    a 32-bit plugin in the bridge: "[VST2 32-bit]"). A LYNX extra, on by default (visual only: no gesture, file or sound
//    changes), "plugins.formatInTitle" in Settings › LYNX extras; off in FL-exact (FL's plugin windows show no format).
//    LYNX's own effects and instruments are no plugin format: their titles never get one.
// No JUCE: tests/PluginTitle190zsTests.inc.

#include <string>
#include <string_view>

namespace lynx::plugintitle
{
inline bool showFormat = true; // ui-options.txt "pluginFormatInTitle" (written only when off)

// JUCE's AudioPluginFormat names ("VST3", "VST", "CLAP", "LV2", "AudioUnit", "LADSPA", ...) as the title shows them;
// empty for anything else (LYNX's own, an unknown name)
inline std::string formatTag (std::string_view formatName, bool bits32 = false)
{
    std::string tag;
    if (formatName == "VST3")
        tag = "VST3";
    else if (formatName == "VST")
        tag = "VST2"; // (JUCE calls VST 2.x "VST"; VST2 tells it from VST3 at a glance)
    else if (formatName == "CLAP")
        tag = "CLAP";
    else if (formatName == "LV2")
        tag = "LV2";
    else if (formatName == "AudioUnit" || formatName == "AU")
        tag = "AU";
    else if (formatName == "LADSPA")
        tag = "LADSPA";
    if (! tag.empty() && bits32)
        tag += " 32-bit";
    return tag;
}

// "<name>[ [tag]]" (the tag only when `withFormat` and there is one)
inline std::string nameWithFormat (std::string_view name, std::string_view tag, bool withFormat)
{
    std::string out (name);
    if (withFormat && ! tag.empty())
        out.append (" [").append (tag).append ("]");
    return out;
}

// A Mixer slot's window: "<name>[ [tag]] - <where> (<slot>)". `where` = the insert's shown name ("Master", "Insert 3" or
// its own name); `slotText` = the translated "slot N".
inline std::string forSlot (std::string_view name, std::string_view tag, bool withFormat, std::string_view where, std::string_view slotText)
{
    auto out = nameWithFormat (name, tag, withFormat);
    out.append (" - ").append (where).append (" (").append (slotText).append (")");
    return out;
}
} // namespace lynx::plugintitle
