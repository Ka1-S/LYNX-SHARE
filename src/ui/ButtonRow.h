#pragma once

// Round 190zp-a (issue #518, macOS: the Ko-fi support note's "Support" stuck to "Not now"): a row of buttons laid out
// left to right with one gap between every two, aligned to the row's right edge. The cards placed their first button at
// the left and the others from the right, so a font that measures wider (macOS, a translation, a larger Text size) closed
// the gap in the middle. `needed` says how wide the row must be, for a card that grows to hold it.

#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::ui::buttonrow
{
inline constexpr int gap = 8;

// a button's width: what its text needs (getBestWidthForHeight + `padding`), at least `minimum`
inline int widthOf (juce::TextButton& b, int height, int minimum, int padding = 18)
{
    return juce::jmax (minimum, b.getBestWidthForHeight (height) + padding);
}

inline int needed (const std::vector<std::pair<juce::Component*, int>>& buttons)
{
    int w = 0;
    for (const auto& b : buttons)
        w += b.second;
    return w + juce::jmax (0, (int) buttons.size() - 1) * gap;
}

// `buttons` (left to right, each with its width) at the right of `row`, `gap` apart; when the row is too narrow, each
// button gives up the same share of its width (the gaps stay)
inline void placeRight (juce::Rectangle<int> row, const std::vector<std::pair<juce::Component*, int>>& buttons)
{
    if (buttons.empty())
        return;
    const auto over = juce::jmax (0, needed (buttons) - row.getWidth());
    const auto cut = (over + (int) buttons.size() - 1) / (int) buttons.size();
    auto x = row.getRight();
    for (auto it = buttons.rbegin(); it != buttons.rend(); ++it)
    {
        const auto w = juce::jmax (8, it->second - cut);
        it->first->setBounds (x - w, row.getY(), w, row.getHeight());
        x -= w + gap;
    }
}
} // namespace lynx::ui::buttonrow
