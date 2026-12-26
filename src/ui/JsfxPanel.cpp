#include "ui/JsfxPanel.h"

#include <algorithm>

#include "engine/JsfxFormat.h"
#include "ui/I18n.h"
#include "ui/JsfxDisplay.h"
#include "ui/Theme.h"
#include "ui/ValueControl.h"

namespace lynx
{
namespace
{
constexpr int panelWidth = 480, rowHeight = 30, headerHeight = 54, noteHeight = 22, pad = 12, maxVisibleRows = 18;

// One slider's row: its name, and a bar (a number) or a menu (an enum, a file slider)
class Row final : public juce::Component
{
public:
    Row (jsfx::Instance& i, juce::AudioProcessorParameter& p, const jsfx::Slider& s) : instance (i), parameter (p), slider (s)
    {
        using namespace theme::colour;
        if (slider.isEnum || slider.isFile)
        {
            menu = std::make_unique<juce::ComboBox>();
            for (int k = 0; k < slider.choices.size(); ++k)
                menu->addItem (slider.choices[k].isNotEmpty() ? slider.choices[k] : juce::String (k), k + 1);
            if (slider.choices.isEmpty())
                menu->setTextWhenNoChoicesAvailable (slider.isFile ? tr ("(no files)") : juce::String());
            menu->onChange = [this] {
                if (updating) return;
                const auto k = menu->getSelectedItemIndex();
                if (k >= 0)
                {
                    parameter.beginChangeGesture();
                    jsfx::setSliderValue (instance, slider.index, slider.minimum + k);
                    parameter.endChangeGesture();
                }
            };
            addAndMakeVisible (*menu);
        }
        else
        {
            // (a bar with its value written inside it, editable by a double-click on the text... as the generic panel)
            bar = std::make_unique<juce::Slider> (juce::Slider::LinearBar, juce::Slider::TextBoxLeft);
            bar->setRange (0.0, 1.0, 0.0);
            bar->setColour (juce::Slider::trackColourId, accent.withAlpha (theme::alpha::half));
            bar->setColour (juce::Slider::backgroundColourId, bg0);
            bar->setColour (juce::Slider::textBoxTextColourId, textPrimary);
            bar->setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            bar->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            bar->setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (theme::alpha::half));
            bar->setTextValueSuffix ({});
            bar->textFromValueFunction = [this] (double v) { return parameter.getText ((float) v, 32); };
            bar->valueFromTextFunction = [this] (const juce::String& t) { return (double) parameter.getValueForText (t); };
            bar->setDoubleClickReturnValue (true, (double) parameter.getDefaultValue());
            bar->setVelocityModeParameters (1.0, 1, 0.0, true, juce::ModifierKeys::ctrlModifier); // (Ctrl: fine steps)
            bar->onDragStart = [this] { parameter.beginChangeGesture(); };
            bar->onDragEnd = [this] { parameter.endChangeGesture(); };
            bar->onValueChange = [this] {
                if (! updating)
                    parameter.setValueNotifyingHost ((float) bar->getValue());
            };
            addAndMakeVisible (*bar);
        }
        setTooltip();
        refresh();
        if (bar != nullptr)
            bar->updateText(); // (a value that did not move keeps JUCE's own number format otherwise)
    }

    // the script's value now (it may change it itself); true when it moved
    bool refresh()
    {
        const auto v = parameter.getValue();
        if (std::abs (v - shown) < 1.0e-7f)
            return false;
        shown = v;
        const juce::ScopedValueSetter<bool> quiet (updating, true);
        if (menu != nullptr)
            menu->setSelectedItemIndex ((int) std::lround (jsfx::sliderValue (instance, slider.index) - slider.minimum), juce::dontSendNotification);
        if (bar != nullptr)
            bar->setValue (v, juce::dontSendNotification);
        return true;
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::body));
        g.drawFittedText (slider.name, getLocalBounds().withWidth (labelWidth()).withTrimmedLeft (pad), juce::Justification::centredLeft, 1, 1.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedLeft (labelWidth()).withTrimmedRight (pad).reduced (0, 4);
        if (menu != nullptr) menu->setBounds (area);
        if (bar != nullptr) bar->setBounds (area);
    }

    const jsfx::Slider slider;
    juce::Slider* barForWheel() const { return bar.get(); }

private:
    jsfx::Instance& instance;
    juce::AudioProcessorParameter& parameter;
    std::unique_ptr<juce::Slider> bar;
    std::unique_ptr<juce::ComboBox> menu;
    float shown = -1.0f;
    bool updating = false;

    int labelWidth() const { return juce::jmin (200, getWidth() * 2 / 5); }
    void setTooltip()
    {
        const auto tip = tr ("slider{0} of the script", { juce::String (slider.index + 1) });
        if (menu != nullptr) menu->setTooltip (tip);
        if (bar != nullptr) bar->setTooltip (tip + " · " + tr ("[double-click] default, [Ctrl] drag: fine"));
    }
};

class Panel final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    Panel (juce::AudioProcessor& p, jsfx::Instance& i) : AudioProcessorEditor (p), instance (i)
    {
        setOpaque (true);
        const auto& params = p.getParameters();
        for (const auto& s : jsfx::sliders (instance))
            if (juce::isPositiveAndBelow (s.parameter, params.size()))
                rows.push_back (std::make_unique<Row> (instance, *params[s.parameter], s));
        for (auto& r : rows)
            content.addChildComponent (*r);
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
        layoutRows();
        if (! jsfx::hasGfx (instance))
        {
            fitSliders();
            return;
        }
        // its own display (issue #568): it opens on it, at the size the script asks for; "Sliders" lists its sliders
        display = JsfxDisplay::make (instance);
        addChildComponent (*display);
        const auto tab = [this] (juce::TextButton& b, const juce::String& text, int edges, bool showsDisplay) {
            b.setButtonText (text);
            b.setConnectedEdges (edges);
            b.setColour (juce::TextButton::buttonOnColourId, theme::colour::accent.withAlpha (theme::alpha::half));
            b.onClick = [this, showsDisplay] { showDisplay (showsDisplay); };
            addChildComponent (b);
        };
        tab (displayTab, tr ("Display"), juce::Button::ConnectedOnRight, true);
        tab (slidersTab, tr ("Sliders"), juce::Button::ConnectedOnLeft, false);
        displayTab.setVisible (! rows.empty());
        slidersTab.setVisible (! rows.empty());
        setResizable (true, false);
        setResizeLimits (minimumWidth, headerHeight + 60, 8192, 8192);
        showDisplay (true);
    }

    ~Panel() override { stopTimer(); }

    JsfxDisplay* getDisplay() const { return display.get(); }
    juce::String note() const { return noteText(); }
    // the script's display, or the list of its sliders; each keeps the size the user gave it
    void showDisplay (bool on)
    {
        if (display == nullptr)
            return;
        if (modeShown)
            (displayShown ? displayArea : slidersArea) = juce::Point<int> (getWidth(), getHeight() - top());
        displayShown = on;
        modeShown = true;
        displayTab.setToggleState (on, juce::dontSendNotification);
        slidersTab.setToggleState (! on, juce::dontSendNotification);
        display->setVisible (on);
        viewport.setVisible (! on);
        noteShown = noteText();
        auto area = on ? displayArea : slidersArea;
        if (on && area.x == 0)
        {
            area = jsfx::displaySize (instance);
            area = { area.x > 0 ? area.x : 480, area.y > 0 ? area.y : 320 };
            // (never larger than the screen has room for: such a script gets a smaller gfx_w / gfx_h, as in a window made smaller)
            if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            {
                area.x = juce::jmin (area.x, juce::jmax (minimumWidth, screen->userArea.getWidth() - 60));
                area.y = juce::jmin (area.y, juce::jmax (120, screen->userArea.getHeight() - 120 - top()));
            }
        }
        if (! on && area.x == 0)
            area = { panelWidth, slidersHeight() };
        setSize (juce::jmax (minimumWidth, area.x), top() + area.y);
        resized();
        repaint();
    }

    int rowsShown() const { return (int) std::count (visible.begin(), visible.end(), true); }

    void paint (juce::Graphics& g) override
    {
        using namespace theme::colour;
        g.fillAll (bg2);
        auto header = getLocalBounds().removeFromTop (headerHeight);
        g.setColour (bg3);
        g.fillRect (header);
        g.setColour (border);
        g.fillRect (header.removeFromBottom (1));
        auto text = header.reduced (pad, 8);
        if (slidersTab.isVisible())
            text.removeFromRight (getWidth() - displayTab.getX() - pad + 8);
        // the script's delay (pdc_delay), when it has one
        if (const auto pdc = jsfx::latency (instance); pdc > 0)
        {
            const auto badge = tr ("PDC {0} smp", { juce::String (pdc) });
            const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::small), badge)) + 14;
            auto b = text.removeFromRight (w).withSizeKeepingCentre (w, 20).toFloat();
            g.setColour (bg4);
            g.fillRoundedRectangle (b, theme::radius::md);
            g.setColour (textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawText (badge, b, juce::Justification::centred);
        }
        g.setColour (textPrimary);
        g.setFont (theme::font (theme::type::title, true));
        g.drawFittedText (jsfx::scriptName (instance), text.removeFromTop (20), juce::Justification::centredLeft, 1, 1.0f);
        g.setColour (textSecondary);
        g.setFont (theme::font (theme::type::small));
        const auto author = jsfx::scriptAuthor (instance);
        g.drawFittedText ((author.isNotEmpty() ? author + "  ·  " : juce::String()) + "JSFX  ·  " + jsfx::relativeId (instance), text,
                          juce::Justification::centredLeft, 1, 1.0f);
        // one line under the header (noteText)
        if (const auto note = noteText(); note.isNotEmpty())
        {
            auto line = getLocalBounds().withTrimmedTop (headerHeight).removeFromTop (noteHeight).reduced (pad, 0);
            g.setColour (jsfx::scriptChanged (instance) ? warning : textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawFittedText (note, line, juce::Justification::centredLeft, 1, 1.0f);
        }
        if (rows.empty() && display == nullptr)
        {
            g.setColour (textDisabled);
            g.setFont (theme::font (theme::type::body));
            g.drawText (tr ("This script has no sliders."), getLocalBounds().withTrimmedTop (top()), juce::Justification::centred);
        }
    }

    void resized() override
    {
        const auto below = getLocalBounds().withTrimmedTop (top());
        auto tabs = getLocalBounds().removeFromTop (headerHeight).withTrimmedRight (pad).removeFromRight (2 * tabWidth).withSizeKeepingCentre (2 * tabWidth, 24);
        displayTab.setBounds (tabs.removeFromLeft (tabWidth));
        slidersTab.setBounds (tabs);
        if (display != nullptr)
            display->setBounds (below);
        viewport.setBounds (below);
        content.setSize (juce::jmax (1, viewport.getMaximumVisibleWidth()), content.getHeight());
        for (auto& r : rows)
            r->setSize (content.getWidth(), rowHeight);
        layoutRows();
    }

private:
    jsfx::Instance& instance;
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Row>> rows;
    std::vector<bool> visible;
    int pdcShown = -1;
    static constexpr int minimumWidth = 300, tabWidth = 70;
    JsfxDisplay::Ptr display; // (nullptr: the script has none, or it did not compile)
    juce::TextButton displayTab, slidersTab;
    bool displayShown = false, modeShown = false;
    juce::Point<int> displayArea, slidersArea; // below the header; 0: not shown yet
    juce::String noteShown;

    juce::String noteText() const
    {
        if (jsfx::scriptChanged (instance))
            return tr ("The script changed since this project was saved: its settings may not fit.");
        if (const auto file = jsfx::refusedFile (instance); file.isNotEmpty() && display != nullptr)
            return tr ("This script can't open {0}. Drop the file on the display to allow it.", { juce::File (file).getFileName() });
        if (const auto file = jsfx::unreadableFile (instance); file.isNotEmpty())
            return tr ("This script can't read {0}: only WAV and FLAC audio files.", { juce::File (file).getFileName() });
        if (const auto why = jsfx::displayProblem (instance); why.isNotEmpty())
            return tr ("This script's own display does not work here: {0}", { why });
        return {};
    }
    // Issue #568 (round 193a): a script that hides all its sliders (they are in its own display, which LYNX does not draw)
    // lists them all: an empty window helps nobody
    bool rowWanted (std::size_t k) const { return allHidden() || jsfx::sliderVisible (instance, rows[k]->slider.index); }
    bool allHidden() const
    {
        return std::none_of (rows.begin(), rows.end(), [this] (const auto& r) { return jsfx::sliderVisible (instance, r->slider.index); });
    }
    int top() const { return headerHeight + (noteText().isNotEmpty() ? noteHeight : 0) + (displayShown ? 0 : 4); }
    int slidersHeight() const { return juce::jmax (2, juce::jmin (rowsShown(), maxVisibleRows)) * rowHeight + 10; }
    void fitSliders() { setSize (panelWidth, top() + slidersHeight()); }

    // the visible sliders one under the other; the window is as tall as they are (up to maxVisibleRows, then it scrolls)
    void layoutRows()
    {
        visible.resize (rows.size());
        auto y = 0;
        for (std::size_t k = 0; k < rows.size(); ++k)
        {
            const auto on = rowWanted (k);
            visible[k] = on;
            rows[k]->setVisible (on);
            if (on)
            {
                rows[k]->setBounds (0, y, content.getWidth(), rowHeight);
                y += rowHeight;
            }
        }
        content.setSize (juce::jmax (1, content.getWidth()), juce::jmax (1, y + 6));
        // (issue #457: the whole list in the window: the wheel has nothing to scroll and is the slider's, without Ctrl too)
        const auto fits = content.getHeight() <= viewport.getHeight();
        for (auto& r : rows)
            if (auto* b = r->barForWheel())
                ui::setWheelWithoutCtrl (*b, fits);
    }

    void visibilityChanged() override { isShowing() ? startTimerHz (15) : stopTimer(); }
    void parentHierarchyChanged() override { isShowing() ? startTimerHz (15) : stopTimer(); }

    // (only while the window is on screen) the values the script or the automation moved, sliders it showed or hid,
    // its delay
    void timerCallback() override { update(); }

public:
    void update()
    {
        if (viewport.isVisible())
            for (auto& r : rows)
                r->refresh();
        if (noteText() != noteShown) // (a file it may not open; the line takes its room from the display)
        {
            noteShown = noteText();
            resized();
            repaint();
        }
        auto layout = false;
        for (std::size_t k = 0; k < rows.size(); ++k)
            layout = layout || rowWanted (k) != visible[k];
        if (layout)
            layoutRows();
        if (const auto pdc = jsfx::latency (instance); pdc != pdcShown)
        {
            pdcShown = pdc;
            repaint (0, 0, getWidth(), headerHeight);
        }
    }
};
} // namespace

juce::AudioProcessorEditor* makeJsfxPanel (juce::AudioProcessor& processor)
{
    if (auto* instance = jsfx::asJsfx (&processor))
        return new Panel (processor, *instance);
    return nullptr;
}

int jsfxPanelRowsShown (juce::AudioProcessorEditor& editor, bool update)
{
    auto* panel = dynamic_cast<Panel*> (&editor);
    if (panel != nullptr && update)
        panel->update();
    return panel != nullptr ? panel->rowsShown() : -1;
}

JsfxDisplay* jsfxPanelDisplay (juce::AudioProcessorEditor& editor)
{
    const auto* panel = dynamic_cast<const Panel*> (&editor);
    return panel != nullptr ? panel->getDisplay() : nullptr;
}

void jsfxPanelShowDisplay (juce::AudioProcessorEditor& editor, bool display)
{
    if (auto* panel = dynamic_cast<Panel*> (&editor))
        panel->showDisplay (display);
}

juce::String jsfxPanelNote (juce::AudioProcessorEditor& editor)
{
    const auto* panel = dynamic_cast<const Panel*> (&editor);
    return panel != nullptr ? panel->note() : juce::String();
}
} // namespace lynx
