#pragma once

// Round 190td (QUEUE 0.1.33 item 72): the text of an undo step in the layout shown now (core/UndoNames.h): FL's name in
// the Pattern layout, Live's in Clip-launch (both in English, as the apps show them), LYNX's translated one in Simple.
// `list`: a list row (the History, the hint after an undo: FL capitalises there), not a menu item ("Undo ...").

#include <juce_core/juce_core.h>
#include "engine/SafeText.h"

#include "core/History.h"
#include "core/LayoutStyle.h"
#include "core/UndoNames.h"
#include "ui/I18n.h"

namespace lynx::ui
{
inline juce::String undoStepName (const ChangeLabel& label, bool list)
{
    const auto app = undonames::inLayout (label.action, label.actionArg, layoutstyle::current(), list);
    if (! app.empty())
        return lynx::utf8text::toJuce (app);
    // (round 190zp: a context key "@context: text" - the Notes window's name - is shown through trc)
    auto text = label.text != nullptr && label.text[0] == '@' ? trc (label.text) : tr (label.text);
    return text.replace ("{0}", lynx::utf8text::toJuce (label.arg));
}
} // namespace lynx::ui
