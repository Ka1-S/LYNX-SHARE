#pragma once

// Round 193c (issue #548): the batch converter behind ui/ConvertWindow.

#include <juce_core/juce_core.h>

#include "core/ConvertSettings.h"

namespace lynx::convert
{
enum class State
{
    waiting,
    running,
    done,
    skipped, // the name was taken and the choice is "Skip the file"
    failed
};

struct Row
{
    juce::File source;
    juce::File root;     // the folder it was added with (its subfolders are kept below it), or nothing
    juce::String format; // "WAV 24 bit, 48 kHz, stereo"
    double seconds = 0.0;
    State state = State::waiting;
    float progress = 0.0f; // running: 0..1
    juce::String target;   // the new file's name
    juce::String note;     // why it failed or was skipped; for a finished file, what to know about it
};
} // namespace lynx::convert
