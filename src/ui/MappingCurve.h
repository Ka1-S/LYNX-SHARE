#pragma once

// Round 190zb (audit F-midiLearn:4.5:a0b90c): FL Studio's "Mapping" window (DFM TEnvMapForm, 227 × 318 with FL's 26 px
// caption strip: an envelope editor 225 × 243 at (1, 26), Reset 60 × 29 at (26, 289), Accept 60 × 29 at (164, 289), Enter
// accepts), opened by Options › MIDI › "Edit mapping curve" beside "Link note on velocity to" (FLEngine 0x1366d70 →
// 0xfe0650, captioned "Note on velocity mapping"). The curve: core/VelocityMap.h. Editing as in FL's envelope editors:
// drag a point; right-click empty space adds a point, right-click a point removes it; drag the small circle between two
// points up or down to bend that segment (double-click it: straight again).

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/VelocityMap.h"

namespace lynx
{
// The modal-free window; `accept` gets the curve when Accept is pressed (the window then closes).
void openMappingCurve (const juce::String& caption, std::vector<velmap::Point> points, std::function<void (std::vector<velmap::Point>)> accept);
void closeMappingCurve();

// Just the panel (shot route and tests): `close` runs after Accept.
std::unique_ptr<juce::Component> makeMappingCurvePanel (std::vector<velmap::Point> points, std::function<void (std::vector<velmap::Point>)> accept,
                                                        std::function<void()> close = {});
std::vector<velmap::Point> mappingCurvePanelPoints (juce::Component& panel);
void mappingCurvePanelSetPoints (juce::Component& panel, std::vector<velmap::Point> points);
void mappingCurvePanelPress (juce::Component& panel, int button); // 0 Reset, 1 Accept
} // namespace lynx
