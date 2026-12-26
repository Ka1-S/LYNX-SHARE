#include "ui/LatencyNotice.h"
#include "engine/SafeText.h"

#include "core/LatencyOffer.h"
#include "engine/PluginHost.h"
#include "engine/SafeWrite.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/DialogFrame.h"
#include "ui/ButtonRow.h" // round 190zp-a (issue #518 sweep)

#include <tuple>

namespace lynx::latencynotice
{
namespace
{
juce::File offeredFile() { return PluginHost::settingsFolder().getChildFile ("latency-offered.txt"); }
std::set<std::string> loadOffered() { return latencyoffer::parse (safewrite::loadTextLatest (offeredFile()).toStdString()); }
} // namespace

bool shouldOffer (const juce::String& type, const juce::String& output, const juce::String& input, const std::map<std::string, int>& measured)
{
    return latencyoffer::shouldOffer (loadOffered(), type.toStdString(), output.toStdString(), input.toStdString(), measured);
}

void markOffered (const juce::String& type, const juce::String& output, const juce::String& input)
{
    auto offered = loadOffered();
    offered.insert (latencyoffer::pairKey (type.toStdString(), output.toStdString(), input.toStdString()));
    safewrite::saveSetting (offeredFile(), lynx::utf8text::toJuce (latencyoffer::format (offered)));
}

Card::Card (juce::String d, std::function<void (bool)> onChoice) : devices (std::move (d)), choice (std::move (onChoice))
{
    setComponentID ("latency.notice");
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    measureButton.setButtonText (tr ("Measure..."));
    measureButton.setTooltip (tr ("Opens Settings > Audio at the latency ping; nothing plays until you click Measure there"));
    laterButton.setButtonText (tr ("Not now"));
    laterButton.setTooltip (tr ("The ping stays in Settings > Audio > Recording; this note does not come back for these devices"));
    for (auto [b, measure, id] : { std::tuple { &measureButton, true, "latency.notice.measure" }, std::tuple { &laterButton, false, "latency.notice.later" } })
    {
        ui::dialog::styleButton (*b, measure);
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        b->setComponentID (id);
        b->onClick = [this, m = measure] {
            if (choice != nullptr)
                choice (m);
        };
        addAndMakeVisible (*b);
    }
    setSize (width, height);
}

void Card::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r.translated (0.0f, 3.0f), theme::radius::lg + 1.0f);
    g.setColour (theme::colour::bg2);
    g.fillRoundedRectangle (r, theme::radius::lg);
    g.setColour (theme::colour::borderStrong);
    g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::lg, 1.0f);
    g.setColour (theme::colour::accent);
    g.fillRoundedRectangle (r.getX() + 8.0f, r.getY() + 12.0f, 3.0f, 58.0f, 1.5f);

    auto area = getLocalBounds().reduced (22, 12).withTrimmedLeft (2);
    g.setColour (theme::colour::textPrimary);
    g.setFont (theme::font (theme::type::body, true));
    g.drawFittedText (tr ("New audio devices"), area.removeFromTop (18), juce::Justification::centredLeft, 1, 1.0f);
    g.setColour (theme::colour::textSecondary);
    g.setFont (theme::font (theme::type::body));
    g.drawFittedText (tr ("{0}: measure the recording latency once, so takes land in time?", { devices }),
                      area.removeFromTop (44), juce::Justification::centredLeft, 3, 1.0f); // (never squeezed: a longer translation wraps or ends in "...")
}

void Card::resized()
{
    auto row = getLocalBounds().reduced (14, 12).removeFromBottom (28);
    row.removeFromLeft (8);
    // (round 190zp-a, the issue #518 sweep: one gap between the buttons whatever their texts measure)
    const auto measureW = ui::buttonrow::widthOf (measureButton, 28, 96), laterW = ui::buttonrow::widthOf (laterButton, 28, 84);
    measureButton.setBounds (row.removeFromLeft (juce::jmin (measureW, juce::jmax (8, row.getWidth() - laterW - ui::buttonrow::gap))));
    laterButton.setBounds (row.removeFromRight (juce::jmin (laterW, juce::jmax (8, row.getWidth() - ui::buttonrow::gap))));
}
} // namespace lynx::latencynotice
