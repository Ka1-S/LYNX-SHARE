#pragma once

// Round 190zb_b (audit J-safeStart be1c9f): a safe start (core/StartupGuard.h: the last start did not finish, or
// LYNX --safe-mode) said so in one notice that went away after 15 s; for the rest of the session nothing showed that
// the start-up project, the plugin scan and the saved layout had been skipped. This slim strip stays under the toolbar
// for the whole safe session (the update bar's look: bg3 with the accent edge) with "Restart normally" (asks to save,
// then starts LYNX SHARE again: the start after a safe one is a normal one) and a ✕ that hides it.
// A LYNX-own strip (FL has no safe start). Header-only.

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx
{
class SafeStartBar final : public juce::Component
{
public:
    static constexpr int height = 28;
    std::function<void()> onRestart, onClose;

    SafeStartBar()
    {
        setComponentID ("safeStart.bar");
        message.setText (tr ("Safe start: LYNX SHARE started without third-party plugins, the start-up project and the saved layout."),
                         juce::dontSendNotification);
        message.setFont (theme::font (theme::type::body));
        message.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        message.setMinimumHorizontalScale (1.0f);
        message.setTooltip (message.getText());
        addAndMakeVisible (message);
        restart.setButtonText (tr ("Restart normally"));
        restart.setComponentID ("safeStart.restart");
        restart.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        restart.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        restart.onClick = [this] {
            if (onRestart)
                onRestart();
        };
        addAndMakeVisible (restart);
        close.setButtonText (juce::String::fromUTF8 ("\xc3\x97")); // ×
        close.setTooltip (tr ("Hide"));
        close.onClick = [this] {
            if (onClose)
                onClose();
        };
        addAndMakeVisible (close);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg3);
        g.setColour (theme::colour::accent);
        g.fillRect (0, 0, 3, getHeight());
        g.setColour (theme::colour::border);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (0, 3).withTrimmedLeft (12).withTrimmedRight (4);
        close.setBounds (r.removeFromRight (r.getHeight() + 4));
        r.removeFromRight (6);
        restart.setBounds (r.removeFromRight (juce::jmax (110, restart.getBestWidthForHeight (r.getHeight()) + 16)));
        r.removeFromRight (8);
        message.setBounds (r);
    }

    // (shots / text-fit) the message's width needed vs the width it has
    bool messageFits() const
    {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText (message.getFont(), message.getText(), 0.0f, 0.0f);
        return glyphs.getBoundingBox (0, -1, true).getWidth() + (float) message.getBorderSize().getLeftAndRight() <= (float) message.getWidth() + 0.5f;
    }
    juce::Button& restartButton() { return restart; }

private:
    juce::Label message;
    juce::TextButton restart, close;
};
} // namespace lynx
