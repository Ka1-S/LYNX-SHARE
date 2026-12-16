#pragma once

// Round 190zp-a: core/CaptionRoom.h (a caption box widened into the free room beside its item) on juce rectangles, for
// the generic plugin editors (PluginEditors.cpp's NativeEffectEditor, ChannelSettings.cpp's ModelPanel).

#include <juce_graphics/juce_graphics.h>

#include "core/CaptionRoom.h"
#include "engine/SafeText.h"
#include "ui/I18n.h"

namespace lynx::ui::captionroom
{
inline lynx::captionroom::Box box (juce::Rectangle<float> r) noexcept { return { r.getX(), r.getY(), r.getRight(), r.getBottom() }; }

// `forEachOther (visit)` calls visit (juce::Rectangle<float>, isSection) for every OTHER item drawn now
template <typename ForEachOther>
juce::Rectangle<float> widen (juce::Rectangle<float> caption, juce::Rectangle<float> own, juce::Rectangle<float> bounds, float maxGrow, float pad,
                              juce::Justification j, ForEachOther&& forEachOther)
{
    using lynx::captionroom::Align;
    const auto align = j.testFlags (juce::Justification::left) ? Align::left : j.testFlags (juce::Justification::right) ? Align::right : Align::centre;
    const auto b = lynx::captionroom::widen (box (caption), box (own), box (bounds), maxGrow, pad, align, [&] (auto&& visit) {
        forEachOther ([&] (juce::Rectangle<float> r, bool section) { visit (box (r), section); });
    });
    return { b.left, caption.getY(), b.right - b.left, caption.getHeight() };
}

// The language's short form of a plugin editor's caption, "@knob caption: <English>" in its table (de "@knob caption:
// Feedback" = "Feedb."), for a caption that does not fit even in the room beside it; empty when the table has none
inline juce::String shortForm (const char* english)
{
    if (english == nullptr || *english == 0)
        return {};
    const auto source = lynx::utf8text::toJuce (english);
    const auto brief = trc (("@knob caption: " + source).toRawUTF8());
    return brief == source ? juce::String() : brief;
}
} // namespace lynx::ui::captionroom
