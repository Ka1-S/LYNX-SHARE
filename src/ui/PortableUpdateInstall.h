#pragma once

// Issue #441 (round 193d): unpacks the portable zip beside the running version's files (core/PortableUpdate.h). Plain files, so it
// builds and is checked on every platform; only the Windows portable build updates with it (ui/Updater.cpp).

#include <juce_core/juce_core.h>

#include <functional>

#include "core/PortableUpdate.h"

namespace lynx::portableupdate
{
std::filesystem::path pathOf (const juce::File& file);

struct Unpacked
{
    bool ok = false, cancelled = false;
    juce::String error; // for the user, translated
    juce::String log;   // English
};
// Blocking (a background thread): the zip (already checked against its signed SHA-256) into <folder>/.lynx-update, ready for
// the swap. Nothing of the program is changed. The caller holds portable::Lock (folder).
Unpacked unpack (const juce::File& zip, const juce::File& folder, const std::string& version, const std::string& from,
                 const std::function<bool()>& cancelled, const std::function<void (float)>& progress = {});
} // namespace lynx::portableupdate
