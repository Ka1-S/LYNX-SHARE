#pragma once

// Round 190zp-B / 191i (audit C-settings 6fa113, K-lang-en 0b99f8): words that name FL Studio where FL's Pattern layout is in
// use; the Clip-launch (Live) and Simple (BandLab) layouts show the same line without FL's name, whose users do not know FL's
// behaviour. Both are translated keys (TR_NOOP at the call site).

#include <initializer_list>

#include "core/LayoutStyle.h"
#include "ui/I18n.h"

namespace lynx::layoutwords
{
inline juce::String fl (const char* inPattern, const char* elsewhere)
{
    return tr (layoutstyle::current() == layoutstyle::Style::pattern ? inPattern : elsewhere);
}

inline juce::String fl (const char* inPattern, const char* elsewhere, std::initializer_list<juce::String> args)
{
    return tr (layoutstyle::current() == layoutstyle::Style::pattern ? inPattern : elsewhere, args);
}
} // namespace lynx::layoutwords
