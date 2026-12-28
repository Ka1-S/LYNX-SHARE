#pragma once

#include <juce_core/juce_core.h>

namespace lynx
{
// Round 192b: what is known about an export that does not stop (Exporter.cpp), for the box that says so (ui/WindowOwner.cpp, which can't
// include the engine's headers on Windows)
struct StuckExport
{
    bool running = false;     // an export is in its work
    bool withPlugins = false; // ... and its song plays hosted plugins
    juce::String plugin;      // the plugin that has not come back from its block for `seconds`, or the one the export waits for; may be empty
};
StuckExport stuckExport (double seconds); // message thread
} // namespace lynx
