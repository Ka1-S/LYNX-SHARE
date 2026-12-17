#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/AudioEngine.h"

namespace lynx
{
// Opening an FL Studio project behind a progress panel (round 112, docs/analise/REA_rodada112.md).
//
// Before, the open ran in one block on the message thread after a "Finding this project's plugins..." window that
// sat at 0 % while it listed the plugin folders and while each plugin file was described; then the window froze while
// the samples were decoded and every hosted plugin was created. Now the stages are:
//   1. targeted plugin scan, only for plugins not known and not already searched for (a thread);
//   2. read, parse and import the project, decode its samples in parallel (a thread);
//   3. create the hosted plugins one per message-loop turn ("Loading Auto-Tune Pro... 3/12");
//   4. build the rack (message thread, everything is ready by then).
// The panel covers the main window (input goes nowhere meanwhile), its bar only moves forward and it says what is
// loading. Phase times are written to %APPDATA%\LYNX\load.log (core/LoadTrace.h).
//
// `done (ok, error)` runs on the message thread once the project is in (or failed). The panel deletes itself.
void openFlpWithProgress (juce::Component& parent, AudioEngine& engine, const juce::File& file,
                          std::function<void (bool ok, const juce::String& error)> done);

// Round 190zo-D (owner decision 2 of 190zo-C): opening a .lynx project behind the same panel. Before, the open read every
// sample on the message thread (AudioEngine::setSong): a cold or busy disk froze the window for up to a minute. Now:
//   1. the project file is read (the caller, message thread: fast);
//   2. its samples are read and decoded on a background thread (AudioEngine::preloadSongSamples: the same parallel
//      decode setSong does), the panel saying "Loading samples... 3 of 24"; nothing of the new project has reached the
//      engine yet, so the project you had stays as it was: its undo history, autosave and the Remote API's view of it;
//   3. `apply (song)` puts the project in the engine on the message thread (setSong finds its samples decoded; the
//      hosted plugins are created and named on the panel as they are), then the open's bookkeeping runs as before
//      (recent files, the missing files list...).
// The panel covers the main window (input goes nowhere: edits can't race the open). Play pressed meanwhile (Space, a
// controller, the Remote API) is remembered and starts the new project once it is in (AudioEngine::setOpeningProject).
// Cancel (offered after a moment, or Escape then): `apply` never runs and the project you had is usable at once; a
// file being decoded finishes alone in the background, its result dropped. The window closing: the reading is stopped
// and joined (cancelProjectLoad). The panel deletes itself. It stays clear for its first quarter second, so a quick open
// does not flash it.
void openLynxWithProgress (juce::Component& parent, AudioEngine& engine, const juce::File& file, Song song,
                           std::function<void (Song)> apply);

// The running .lynx open's status line as the panel shows it ("" when none: for the checks)
juce::String lynxLoadStatus();
// The running .lynx open's Cancel, as its button does (for the checks); false when there is no such open
bool cancelLynxLoad();
// The running .lynx open's panel drawn at once, not after its first quarter second (for the shots)
void showLynxLoadForTest();

// True while an open started by openFlpWithProgress or openLynxWithProgress is running (a second open is refused meanwhile).
bool projectLoadRunning();

// Drops an open in progress (the main window is closing): its thread is joined before the engine goes away.
void cancelProjectLoad();

// Writes the finished trace to %APPDATA%\LYNX\load.log (also used by the synchronous opens).
void writeLoadLog();
} // namespace lynx
