#pragma once

// Round 193c (issue #548): Tools › Convert audio files..., LYNX's own window (FL Studio has none): a list of files that is
// filled by drag and drop or by choosing, the format, the place and the name of the new files, and a few changes to the
// sound that are all off. The work runs in the background (engine/AudioConvert); the window can be closed meanwhile.

#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/AudioConvert.h"

namespace lynx::convertui
{
// (shots) the window's content showing these rows and choices, without any work behind it
std::unique_ptr<juce::Component> makeForShot (const std::vector<convert::Row>& rows, const convert::Settings& settings, bool running);
} // namespace lynx::convertui
