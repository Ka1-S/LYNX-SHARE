#pragma once

#include <optional>

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/PluginHost.h"

namespace lynx
{
class AudioEngine;

// First-run setup (small and skippable; Options > Setup wizard reopens it): language, audio device with a test
// sound, plugin folders (the standard VST3/CLAP folders plus the ones FL Studio uses on this PC), and a plugin
// scan that runs in the background (it keeps going after the window closes): "Scan now", or Finish with "Look for new
// plugins in the background at every start" ticked; unticked, Finish scans nothing (core/AutoScanPolicy.h).
// It is shown as an overlay on top of the main window (`makeSetupWizardOverlay`: the caller adds it over its whole
// area and deletes it, asynchronously, when `onClose` runs — after Skip, Finish or Escape).
// `onLanguage(id)` runs when another language was chosen (the caller saves it and offers a restart).
// Round 184a S17 (design D21): the wizard also offers the three layout styles (core/LayoutStyle.h), with `layoutStyle`
// (the current one; Pattern workflow on a first start) selected; `onLayoutStyle(style)` runs on Finish when another
// one was chosen. Skip changes nothing.
std::unique_ptr<juce::Component> makeSetupWizardOverlay (AudioEngine& engine, std::function<void (const juce::String&)> onLanguage,
                                                         std::function<void()> onClose, int layoutStyle = 0,
                                                         std::function<void (int)> onLayoutStyle = {});

// The wizard's panel alone (its natural size), for --snapshot mode.
std::unique_ptr<juce::Component> makeSetupWizardContent (AudioEngine& engine, std::function<void (const juce::String&)> onLanguage,
                                                         std::function<void()> onClose, int layoutStyle = 0,
                                                         std::function<void (int)> onLayoutStyle = {});

// Round 190yv (K-onboarding:4.0:ac1f8a): the next wizard made is the welcome card's "More setup": the card has asked for
// the language and the layout already, so that wizard leaves both out (the audio driver, FL Studio, plugin folders and
// updates stay). Used once: the wizard made after it (Options › Setup wizard) asks for everything again.
void setupWizardAfterWelcomeCard();
// Round 190yv (ac1f8a, tests): whether that wizard (its content, makeSetupWizardContent) shows the Language and Workflow
// rows, and whether it shows the "no audio device" row with its Audio settings / Continue without audio buttons
bool setupWizardAsksLanguageForTests (juce::Component& content);
bool setupWizardShowsNoDeviceForTests (juce::Component& content);

// Issue #529 (round 191c, pictures and checks): the plugin scan's state the next wizards show instead of the running
// scan's (nullopt: the real one). Returns whether that wizard's scan bar is shown and what it says.
void setupWizardScanStateForShots (std::optional<PluginHost::ScanState> state);
bool setupWizardScanBarForTests (juce::Component& content, juce::String& text);

// Whether the wizard was finished or skipped once (%APPDATA%\LYNX\setup-done.txt).
bool setupWizardDone();
void markSetupWizardDone();

// "Scan for new plugins at every start" (on by default; set in the wizard).
bool backgroundScanAtStart();
void setBackgroundScanAtStart (bool on);
} // namespace lynx
