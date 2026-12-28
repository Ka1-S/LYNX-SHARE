#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx::ui
{
// Round 192a: the user closed LYNX, its windows are gone, and after 10 s the disk still has not taken the project. This small
// window says so, so nobody thinks LYNX is gone (and switches the PC off). It can't be closed: LYNX ends by itself. "Show
// details": the file and how long it takes so far.
class SavingWindow final : public juce::DocumentWindow
{
public:
    explicit SavingWindow (const juce::File& file) : DocumentWindow ("LYNX SHARE", theme::colour::bg2, 0)
    {
        setUsingNativeTitleBar (true);
        setResizable (false, false);
        setContentOwned (new Content (file), true);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }
    void closeButtonPressed() override {}

private:
    struct Content final : public juce::Component, private juce::Timer
    {
        explicit Content (const juce::File& f) : file (f)
        {
            title.setText (tr ("Saving {0} to disk...", { file.getFileNameWithoutExtension() }), juce::dontSendNotification);
            title.setFont (theme::font (theme::type::title, true));
            title.setColour (juce::Label::textColourId, theme::colour::textPrimary);
            details.setFont (theme::font (theme::type::body));
            details.setColour (juce::Label::textColourId, theme::colour::textSecondary);
            details.setJustificationType (juce::Justification::topLeft);
            details.setMinimumHorizontalScale (1.0f);
            show.setButtonText (tr ("Show details"));
            show.onClick = [this] {
                show.setVisible (false);
                details.setVisible (true);
                setSize (width, tall);
            };
            addAndMakeVisible (title);
            addAndMakeVisible (show);
            addChildComponent (details);
            timerCallback();
            startTimer (1000);
            setSize (width, low);
        }
        void timerCallback() override
        {
            const auto seconds = juce::roundToInt ((juce::Time::getMillisecondCounterHiRes() - since) / 1000.0) + shownAfter;
            details.setText (file.getFullPathName() + "\n\n" + tr ("The disk is slow to answer. LYNX SHARE closes by itself once the disk has taken the file ({0} s so far).", { juce::String (seconds) }),
                             juce::dontSendNotification);
        }
        void paint (juce::Graphics& g) override { dialog::paintFrameUnderBar (g, getLocalBounds()); }
        void resized() override
        {
            auto area = getLocalBounds().reduced (dialog::padding, 18);
            title.setBounds (area.removeFromTop (26));
            area.removeFromTop (10);
            details.setBounds (area);
            show.setBounds (area.removeFromTop (dialog::buttonHeight).removeFromLeft (juce::jmax (110, show.getBestWidthForHeight (dialog::buttonHeight))));
        }
        static constexpr int width = 440, low = 104, tall = 196;
        static constexpr int shownAfter = 10; // s
        const juce::File file;
        const double since = juce::Time::getMillisecondCounterHiRes();
        juce::Label title, details;
        juce::TextButton show;
    };
};
} // namespace lynx::ui
