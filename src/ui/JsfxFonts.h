#pragma once

// The text of JSFX displays (issue #568, round 193a): gfx_setfont / gfx_drawstr with JUCE's fonts, the same way on every
// system. The functions of the table run on the threads that run @gfx.

#include <juce_gui_basics/juce_gui_basics.h>

struct ysfx_lynx_font_host_s;

namespace lynx::jsfx
{
const ysfx_lynx_font_host_s* fontHost();
} // namespace lynx::jsfx
