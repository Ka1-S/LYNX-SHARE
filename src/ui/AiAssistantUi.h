#pragma once

// Round 197d (in-app AI assistant): View > AI assistant (Alt+F1, FL's Gopher key; moved where the desktop keeps it) and
// Settings > General > AI assistant > "Set up the AI assistant...". Off until the person enters their own API key; the
// conversation (engine/AiSession.h) lives while LYNX runs and is never saved.

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;
}

namespace lynx::aiui
{
// the panel (a resizable tool window that opens where it was last closed); again: closes it
void togglePanel (AudioEngine& engine, std::function<juce::String()> projectName);
void openPanel (AudioEngine& engine, std::function<juce::String()> projectName);
bool panelOpen();
// the setup window: provider, key (Test key), model, token limit
void openSetup();
// the main window is closing: stops a request and ends the session before the engine goes. It waits about 2 s at most;
// a request still under way then is left to the process's end (never killed), and leftBehind() says so: LYNX then ends
// through crashguard::exitNow (Main.cpp), before static destructors run
void shutdown();
bool leftBehind();
// one line for Settings > General (whether a key is set, which model)
juce::String setupSummary();
} // namespace lynx::aiui
