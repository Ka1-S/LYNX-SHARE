#pragma once

// The latency ping's offer in the main window (round 190xd, core/LatencyOffer.h): once per new pair of audio devices
// with an input, a small card in the bottom-right corner, "Measure..." (Settings › Audio, at the ping) or "Not now".
// Never over a dialog, never while playing or recording; it never runs the ping itself.

#include <functional>
#include <map>
#include <string>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::latencynotice
{
class Card final : public juce::Component
{
public:
    static constexpr int width = 380, height = 124;
    Card (juce::String devices, std::function<void (bool measure)> onChoice);
    void paint (juce::Graphics& g) override;
    void resized() override;
    juce::TextButton& measureButtonForChecks() { return measureButton; }
    juce::TextButton& laterButtonForChecks() { return laterButton; }

private:
    juce::String devices;
    std::function<void (bool)> choice;
    juce::TextButton measureButton, laterButton;
};

// The device pair now (`type`, `output`, `input` of the open device; empty: none) and whether to offer the ping for it
// (core/LatencyOffer.h shouldOffer with latency-offered.txt and the measured round trips). markOffered remembers it.
bool shouldOffer (const juce::String& type, const juce::String& output, const juce::String& input, const std::map<std::string, int>& measured);
void markOffered (const juce::String& type, const juce::String& output, const juce::String& input);
} // namespace lynx::latencynotice
