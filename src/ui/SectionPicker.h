#pragma once

// Discussion #404 (round 193c): the list behind the Export window's "3 of 5..." button: every marker section or section of the
// Sections lane with its tick, name, start and length. The ticked ones become files.

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::sectionpicker
{
struct Row
{
    juce::String name, start, length;
    bool on = true;
};

// "All", or "3 of 5..."
juce::String buttonText (const std::vector<Row>& rows);
juce::String buttonText (int on, int count);

// Opens the list. OK (only with at least one tick) gives the ticks in the rows' order; Escape and the
// close button change nothing.
void open (std::vector<Row> rows, std::function<void (std::vector<bool>)> done);

// The list as a component (the checks and pictures; `open` shows this one)
std::unique_ptr<juce::Component> make (std::vector<Row> rows, std::function<void (std::vector<bool>)> done);
} // namespace lynx::sectionpicker
