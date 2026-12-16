#pragma once

// Round 190zp-a (audit K-typography e4efdd): the CJK face LYNX brings on Linux ("LYNX CJK", resources/fonts/LynxCJK-*.otf,
// Noto Sans CJK SC cut to the CJK tables' characters by tools/make_cjk_subset.py). ui/Theme.cpp's applyLanguageFont uses
// it only when no CJK font is installed. nullptr where LYNX brings none (Windows, macOS). (Its own header: ui/Theme.h is
// included by almost every file.)

#include <juce_graphics/juce_graphics.h>

namespace lynx::theme
{
juce::Typeface::Ptr bundledCjkFace (bool bold);
}
