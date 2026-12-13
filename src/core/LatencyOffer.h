#pragma once

// The latency ping, offered once per new pair of audio devices (round 190xd, audit W6 gap 14; LYNX's own: FL has no
// round-trip measurement). Takes are placed by the latency the driver reports; some drivers report too little (PipeWire
// reported one buffer short until 0.1.35, USB interfaces leave out their converters), and the ping (Settings › Audio ›
// Recording › Measure) gets the real round trip. A small card offers it the first time a device pair with an input is in
// use and nothing is measured for it yet. It never runs the ping by itself (the ping plays clicks).
// No JUCE here: the main window (ui/LatencyNotice.h) and the tests share it.

#include <map>
#include <set>
#include <sstream>
#include <string>

namespace lynx::latencyoffer
{
// The pair a measurement belongs to: driver type, output device, input device (takes::setupKey without rate and buffer).
inline std::string pairKey (const std::string& type, const std::string& output, const std::string& input)
{
    return type + '|' + output + '|' + input;
}

// The pairs already offered, one per line (latency-offered.txt in the settings folder).
inline std::set<std::string> parse (const std::string& text)
{
    std::set<std::string> pairs;
    std::istringstream in (text);
    for (std::string line; std::getline (in, line);)
    {
        while (! line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (! line.empty())
            pairs.insert (line);
    }
    return pairs;
}

inline std::string format (const std::set<std::string>& pairs)
{
    std::string text;
    for (const auto& p : pairs)
        text += p + '\n';
    return text;
}

// Whether to offer the ping for this pair now: an input device is open (nothing to record otherwise), the pair was never
// offered, and no round trip is measured for it at any rate or buffer size (`measured`: RecordingSettings::measured,
// keyed by takes::setupKey = pair|rate|buffer).
inline bool shouldOffer (const std::set<std::string>& offered, const std::string& type, const std::string& output, const std::string& input,
                         const std::map<std::string, int>& measured)
{
    if (type.empty() || output.empty() || input.empty())
        return false;
    const auto key = pairKey (type, output, input);
    if (offered.count (key) != 0)
        return false;
    const auto prefix = key + '|';
    for (const auto& m : measured)
        if (m.first.compare (0, prefix.size(), prefix) == 0 && m.second > 0)
            return false;
    return true;
}
} // namespace lynx::latencyoffer
