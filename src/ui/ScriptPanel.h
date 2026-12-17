#pragma once

// The form of a script's ScriptDialog (core/ScriptDialog.h), shared by the audio editor's scripts (Edison, round 167c)
// and the Piano roll's scripts (round 190as). FL uses one form for both ("Configure script"): the controls the script
// asks for, Preview (automatic, when a control changes), Regenerate, Reset, Edit script and Accept.
// Round 190zp-a (audit C-scriptPanel 7f78c5, FL 2026's "Humanize Tool" capture ux4035_190zp/raw/fl-scriptdialog.png): as
// FL lays it out: the title at the left of the title row with the Preview LED and × at its right, the description in a
// dark box, each number as its name, a value box and a knob (two columns when the script asks for many), lists as boxes,
// Reset and Regenerate at the bottom left, Accept at the right and no Cancel (× closes).

#include <cmath>
#include "engine/SafeText.h"
#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ScriptDialog.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
// what differs between the hosts: the accept button's text (Edison: "Run"; the Piano roll, FL's own word: "Accept"),
// whether Preview starts ticked, and `dismissed`: called when the panel goes away without being accepted
struct ScriptPanelOptions
{
    juce::String acceptText;
    bool previewOn = false;
    std::function<void()> dismissed;
};

class ScriptPanel final : public juce::Component,
                          private juce::Timer
{
public:
    using Answer = std::function<void (const scriptform::Form&)>;

    using Options = ScriptPanelOptions;

    ScriptPanel (scriptform::Form f, Answer runAction, Answer previewAction, std::function<void()> editAction, Options panelOptions = {})
        : form (std::move (f)), defaults (form), run (std::move (runAction)), preview (std::move (previewAction)), edit (std::move (editAction)),
          options (std::move (panelOptions))
    {
        header.setText (lynx::utf8text::toJuce (form.title), juce::dontSendNotification);
        ui::dialog::styleTitle (header); // (round 190oo, WG-6: the one dialog title row, 44 px)
        header.setJustificationType (juce::Justification::centredLeft); // (round 190zp-a: FL's title sits at the left)
        addAndMakeVisible (header);
        description.setText (lynx::utf8text::toJuce (form.description), juce::dontSendNotification);
        description.setFont (theme::font (theme::type::body));
        description.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        description.setJustificationType (juce::Justification::topLeft);
        description.setMinimumHorizontalScale (1.0f);
        description.setVisible (! form.description.empty());
        addChildComponent (description);

        using T = scriptform::Control::Type;
        for (std::size_t i = 0; i < form.controls.size(); ++i)
        {
            const auto& c = form.controls[i];
            auto* label = labels.add (new juce::Label ({}, lynx::utf8text::toJuce (c.name)));
            label->setFont (theme::font (theme::type::body));
            label->setColour (juce::Label::textColourId, theme::colour::textSecondary);
            label->setJustificationType (juce::Justification::centredRight); // (FL: the name right-aligned before its box)
            label->setMinimumHorizontalScale (1.0f);
            label->setTooltip (lynx::utf8text::toJuce (c.hint));
            addAndMakeVisible (label);
            std::unique_ptr<juce::Component> editor;
            switch (c.type)
            {
                case T::value:
                case T::knob:
                case T::knobInt:
                {
                    // (round 190zp-a: FL's value box and knob, the box editable)
                    auto s = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxLeft);
                    const auto lo = std::min (c.minimum, c.maximum), hi = std::max (c.minimum, c.maximum);
                    s->setRange (lo, hi > lo ? hi : lo + 1.0, c.type == T::knobInt ? 1.0 : 0.0);
                    s->setNumDecimalPlacesToDisplay (c.type == T::knobInt ? 0 : 3);
                    s->setValue (c.value, juce::dontSendNotification);
                    s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, valueBoxWidth, 22);
                    if (lo < 0.0 && hi > 0.0) // (FL: an offset's knob draws from its centre, round 190zp-a)
                        s->getProperties().set ("lynxBipolar", true);
                    s->onValueChange = [this, i, p = s.get()] {
                        form.controls[i].value = p->getValue();
                        changed();
                    };
                    editor = std::move (s);
                    break;
                }
                case T::combo:
                {
                    auto b = std::make_unique<juce::ComboBox>();
                    for (std::size_t o = 0; o < c.options.size(); ++o)
                        b->addItem (lynx::utf8text::toJuce (c.options[o]), (int) o + 1);
                    b->setSelectedItemIndex ((int) c.value, juce::dontSendNotification);
                    b->onChange = [this, i, p = b.get()] {
                        form.controls[i].value = juce::jmax (0, p->getSelectedItemIndex());
                        changed();
                    };
                    editor = std::move (b);
                    break;
                }
                case T::checkbox:
                {
                    auto b = std::make_unique<juce::ToggleButton>();
                    b->setToggleState (c.value != 0.0, juce::dontSendNotification);
                    b->onClick = [this, i, p = b.get()] {
                        form.controls[i].value = p->getToggleState() ? 1.0 : 0.0;
                        changed();
                    };
                    editor = std::move (b);
                    break;
                }
                case T::text:
                {
                    auto t = std::make_unique<juce::TextEditor>();
                    t->setText (lynx::utf8text::toJuce (c.text), false);
                    t->onTextChange = [this, i, p = t.get()] {
                        form.controls[i].text = p->getText().toStdString();
                        changed();
                    };
                    editor = std::move (t);
                    break;
                }
                case T::surface:
                {
                    auto l = std::make_unique<juce::Label> (juce::String {}, tr ("(LYNX SHARE has no Control Surface presets: use FL Studio for them)"));
                    l->setFont (theme::font (theme::type::caption));
                    l->setColour (juce::Label::textColourId, theme::colour::textDisabled);
                    editor = std::move (l);
                    break;
                }
            }
            addAndMakeVisible (*editor);
            editors.push_back (std::move (editor));
        }

        previewToggle.setButtonText (tr ("Preview"));
        previewToggle.setTooltip (tr ("Automatic preview when controls are modified"));
        previewToggle.onClick = [this] {
            if (previewToggle.getToggleState())
                startTimer (1);
            else
                stopTimer();
        };
        regenerateButton.setButtonText (tr ("Regenerate"));
        regenerateButton.onClick = [this] { startTimer (1); };
        resetButton.setButtonText (tr ("Reset"));
        resetButton.onClick = [this] { reset(); };
        editButton.setButtonText (tr ("Edit script"));
        editButton.onClick = [this] {
            if (edit)
                edit();
        };
        runButton.setButtonText (options.acceptText.isNotEmpty() ? options.acceptText : tr ("Run"));
        ui::dialog::styleButton (runButton, true); // (WG-6: ... Cancel | Accept, the one accent button at the far right)
        runButton.onClick = [this] {
            stopTimer();
            accepted = true;
            const auto f = form;
            auto action = run;
            closeToolWindowOf (*this); // (deletes this)
            if (action)
                action (f);
        };
        cancelButton.setButtonText (tr ("Cancel"));
        cancelButton.onClick = [this] { closeToolWindowOf (*this); };
        // (round 190zp-a: FL has no Cancel button: its × in the title row closes the form)
        closeButton.setTooltip (tr ("Close"));
        closeButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        closeButton.setColour (juce::TextButton::textColourOffId, theme::colour::textSecondary);
        closeButton.onClick = [this] { cancelButton.triggerClick(); };
        for (juce::Component* b : { (juce::Component*) &previewToggle, (juce::Component*) &regenerateButton, (juce::Component*) &resetButton,
                                    (juce::Component*) &editButton, (juce::Component*) &runButton, (juce::Component*) &closeButton })
            addAndMakeVisible (*b);
        addChildComponent (cancelButton);
        editButton.setVisible (edit != nullptr);
        previewToggle.setVisible (preview != nullptr);
        regenerateButton.setVisible (preview != nullptr);

        if (preview != nullptr && options.previewOn)
        {
            previewToggle.setToggleState (true, juce::dontSendNotification);
            startTimer (1); // (the first preview: the script with its starting values)
        }

        // (round 190zp-a: FL's two columns of controls when a script asks for many, as its Humanize Tool's nine)
        columns = form.controls.size() > 5 ? 2 : 1;
        const auto rows = ((int) form.controls.size() + columns - 1) / columns;
        // (round 190zp-a: a column wide enough for its longest list option, as FL's "Quasi-Normal")
        int comboExtra = 0;
        for (auto& e : editors)
            if (auto* box = dynamic_cast<juce::ComboBox*> (e.get()))
            {
                const auto f = theme::font (theme::type::body); // (the boxes' font at their 24 px; a box not yet sized has none)
                for (int o = 0; o < box->getNumItems(); ++o)
                    comboExtra = juce::jmax (comboExtra, (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, box->getItemText (o))) + comboChrome - (valueBoxWidth + 36));
            }
        const auto width = juce::jmax (500, 2 * theme::space::lg + columns * (columnWidth() + comboExtra) + (columns - 1) * columnGap) + buttonWidths().extra;
        // (the description takes the lines it needs: FL's scripts explain themselves in a paragraph, in its dark box)
        if (! form.description.empty())
        {
            juce::AttributedString text;
            text.setWordWrap (juce::AttributedString::byWord);
            text.append (description.getText(), description.getFont());
            juce::TextLayout layout;
            layout.createLayout (text, (float) (width - 2 * theme::space::lg - 2 * descriptionPad - 8));
            descriptionHeight = juce::jlimit (22, 200, (int) std::ceil (layout.getHeight()) + 6);
        }
        // (round 190oo WG-13: wider by what the translated buttons add, see buttonWidths; WG-6: the title row)
        setSize (width, 24 + 34 + titleGrowth + (form.description.empty() ? 0 : descriptionHeight + 2 * descriptionPad + 12) + rows * 36 + 52);
    }

    ~ScriptPanel() override
    {
        if (! accepted && options.dismissed)
            options.dismissed();
    }

    void paint (juce::Graphics& g) override
    {
        ui::dialog::paintFrame (g, getLocalBounds().toFloat(), ui::dialog::Kind::window);
        if (description.isVisible()) // (round 190zp-a: FL's dark box behind the script's description)
        {
            g.setColour (theme::colour::bg0);
            g.fillRoundedRectangle (description.getBounds().expanded (descriptionPad).toFloat(), theme::radius::sm);
        }
    }

    void resized() override
    {
        auto title = ui::dialog::titleRow (getLocalBounds());
        // (round 190zp-a: FL's title row: the title at the left, the Preview LED and × at the right)
        closeButton.setBounds (title.removeFromRight (title.getHeight()).reduced (6));
        const auto w = buttonWidths(); // (round 190oo WG-13: translated widths; WG-6: the primary at the far right)
        if (previewToggle.isVisible())
            previewToggle.setBounds (title.removeFromRight (w.preview).reduced (0, 8));
        header.setBounds (title.withTrimmedLeft (theme::space::lg - 4));
        auto area = ui::dialog::bodyOf (getLocalBounds()).reduced (theme::space::lg);
        if (description.isVisible())
        {
            description.setBounds (area.removeFromTop (descriptionHeight + 2 * descriptionPad).reduced (descriptionPad));
            area.removeFromTop (12);
        }
        const auto rows = ((int) editors.size() + columns - 1) / juce::jmax (1, columns);
        const auto columnW = columns > 1 ? (area.getWidth() - (columns - 1) * columnGap) / columns : area.getWidth();
        for (std::size_t i = 0; i < editors.size(); ++i)
        {
            const auto column = (int) i % columns, row = (int) i / columns;
            auto cell = juce::Rectangle<int> (area.getX() + column * (columnW + columnGap), area.getY() + row * 36, columnW, 28);
            labels[(int) i]->setBounds (cell.removeFromLeft (labelWidth));
            cell.removeFromLeft (6);
            if (dynamic_cast<juce::Slider*> (editors[i].get()) != nullptr)
                cell = cell.withWidth (juce::jmin (cell.getWidth(), valueBoxWidth + 36)); // (FL: the box, the knob beside it)
            else if (auto* box = dynamic_cast<juce::ComboBox*> (editors[i].get()))
            {
                // (round 190zp-a: at least as wide as its longest option and the arrow, inside the column: FL's "Quasi-Normal")
                auto longest = 0.0f;
                const auto f = theme::font (theme::type::body); // (the boxes' font at their 24 px; a box not yet sized has none)
                for (int o = 0; o < box->getNumItems(); ++o)
                    longest = juce::jmax (longest, juce::GlyphArrangement::getStringWidth (f, box->getItemText (o)));
                cell = cell.withWidth (juce::jmin (cell.getWidth(), juce::jmax (valueBoxWidth + 36, (int) std::ceil (longest) + comboChrome))).reduced (0, 2);
            }
            editors[i]->setBounds (cell);
        }
        juce::ignoreUnused (rows);
        auto buttons = area.removeFromBottom (30);
        // FL: Reset · Regenerate at the left, Accept at the right (LYNX's Edit script after Regenerate)
        resetButton.setBounds (buttons.removeFromLeft (w.reset));
        buttons.removeFromLeft (6);
        regenerateButton.setBounds (buttons.removeFromLeft (w.regenerate));
        buttons.removeFromLeft (6);
        editButton.setBounds (buttons.removeFromLeft (w.edit));
        runButton.setBounds (buttons.removeFromRight (w.run));
        cancelButton.setBounds (0, 0, 0, 0);
    }

private:
    // the title row (WG-6) against the old 26 px header line and its 8 px gap
    static constexpr int titleGrowth = ui::dialog::titleRowHeight + 1 - 26 - 8;
    // (round 190zp-a: FL's control cells: the name, the value box, the knob; the dark description box's inner margin)
    static constexpr int labelWidth = 130, valueBoxWidth = 70, columnGap = 20, descriptionPad = 8;
    static constexpr int comboChrome = 48; // (a list box's arrow, gaps and its label's borders around the text: theme positionComboBoxText)
    static constexpr int columnWidth() { return labelWidth + 6 + valueBoxWidth + 36; }
    int columns = 1;
    // Round 190oo (design review 2, WG-13): the buttons take the width their translation needs (de "Übernehmen" was
    // "Überneh..." in 70 px, ru "Прослушивание" squeezed in 84); English keeps its widths (they are the minimum), and the
    // form grows by what the shown buttons add.
    struct ButtonWidths
    {
        int preview = 84, regenerate = 92, cancel = 70, run = 70, edit = 82, reset = 64, extra = 0;
    };

    ButtonWidths buttonWidths() const
    {
        ButtonWidths w;
        const auto font = theme::font (theme::type::body);
        const auto text = [&font] (const juce::Button& b, int padding, int minWidth) {
            return juce::jlimit (minWidth, minWidth + 120, (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, b.getButtonText())) + padding);
        };
        const auto before = (previewToggle.isVisible() ? w.preview + w.regenerate : 0) + w.run + (editButton.isVisible() ? w.edit : 0) + w.reset;
        w.preview = text (previewToggle, 30, w.preview); // (the tick box, its gap and the text)
        w.regenerate = text (regenerateButton, 18, w.regenerate);
        w.cancel = text (cancelButton, 18, w.cancel);
        w.run = text (runButton, 18, w.run);
        w.edit = text (editButton, 18, w.edit);
        w.reset = text (resetButton, 18, w.reset);
        const auto after = (previewToggle.isVisible() ? w.preview + w.regenerate : 0) + w.run + (editButton.isVisible() ? w.edit : 0) + w.reset;
        w.extra = juce::jmin (260, after - before);
        return w;
    }

    void changed()
    {
        if (previewToggle.getToggleState())
            startTimer (250); // (a drag previews once it pauses)
    }

    void timerCallback() override
    {
        stopTimer();
        if (preview)
            preview (form);
    }

    void reset()
    {
        using T = scriptform::Control::Type;
        form = defaults;
        for (std::size_t i = 0; i < form.controls.size(); ++i)
        {
            const auto& c = form.controls[i];
            auto* e = editors[i].get();
            if (auto* s = dynamic_cast<juce::Slider*> (e))
                s->setValue (c.value, juce::dontSendNotification);
            else if (auto* b = dynamic_cast<juce::ComboBox*> (e))
                b->setSelectedItemIndex ((int) c.value, juce::dontSendNotification);
            else if (auto* t = dynamic_cast<juce::ToggleButton*> (e))
                t->setToggleState (c.value != 0.0, juce::dontSendNotification);
            else if (auto* x = dynamic_cast<juce::TextEditor*> (e); x != nullptr && c.type == T::text)
                x->setText (lynx::utf8text::toJuce (c.text), false);
        }
        changed();
    }

    scriptform::Form form, defaults;
    Answer run, preview;
    std::function<void()> edit;
    Options options;
    bool accepted = false;
    juce::Label header, description;
    int descriptionHeight = 36;
    juce::OwnedArray<juce::Label> labels;
    std::vector<std::unique_ptr<juce::Component>> editors;
    // FL's Preview LED in the title row (round 190zp-a): a round light, lit while previewing, and its name
    struct PreviewLed final : juce::ToggleButton
    {
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            auto r = getLocalBounds().toFloat();
            const auto led = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.2f);
            g.setColour (theme::colour::bg0);
            g.fillEllipse (led);
            g.setColour (getToggleState() ? theme::colour::accent : theme::colour::bg4);
            g.fillEllipse (led.reduced (2.0f));
            g.setColour (over ? theme::colour::textPrimary : theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::body));
            g.drawText (getButtonText(), r.withTrimmedLeft (4.0f), juce::Justification::centredLeft, true);
        }
    };
    PreviewLed previewToggle;
    juce::TextButton regenerateButton, resetButton, editButton, runButton, cancelButton, closeButton { juce::String::fromUTF8 ("\xc3\x97") };
};
} // namespace lynx
