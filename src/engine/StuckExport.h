#pragma once

#include <atomic>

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

// Work that writes one file behind a box (a zipped loop package, a DAWproject file) makes one of these on its own thread for as long as it
// runs: the box reads how much processor time it has used. An hour of audio being decoded on a slow computer has nothing to show for
// a while, but it uses the processor; a disk that never answers does not (engine/PluginHost.cpp).
class BoxWorker
{
public:
    explicit BoxWorker (const juce::Thread& t);
    ~BoxWorker();
    static long long cpuMs (const juce::Thread& t); // any thread; -1: that thread has none
    static bool has (const juce::Thread& t);        // any thread
    static bool any();                              // any thread: such a file is being written
    // Its box's Cancel (progressWindowTick), and whether it was clicked, for the work between two steps. Not Thread::threadShouldExit: a
    // quit says that too, and the file the user asked for is still written to its end then
    static void cancel (const juce::Thread& t);
    bool cancelled() const noexcept { return stop.load (std::memory_order_acquire); }

private:
    const juce::Thread* const thread;
    std::atomic<bool> stop { false };
    JUCE_DECLARE_NON_COPYABLE (BoxWorker)
};
} // namespace lynx
