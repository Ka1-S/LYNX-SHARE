#include "ui/SectionPicker.h"

#include <algorithm>

#include "ui/I18n.h"
#include "ui/TextCache.h"
#include "ui/Theme.h"
#include "ui/WindowHints.h"
#include "ui/WindowOwner.h"

namespace lynx::sectionpicker
{
namespace
{
int widthOf (const juce::String& text) { return juce::roundToInt (std::ceil (textcache::stringWidth (theme::font (theme::type::body), text))); }

// The columns' places, the same in the heading and in every row
struct Columns
{
    int name = 0, start = 0, length = 0;
    static constexpr int left = 28, gap = 20; // (the tick and its gap)
};

class RowButton final : public juce::ToggleButton
{
public:
    explicit RowButton (const Columns& c) : columns (c) {}

    void show (const Row& row)
    {
        start = row.start;
        length = row.length;
        setButtonText (row.name);
        setTitle (row.name + ", " + tr ("Start") + " " + row.start + ", " + tr ("Length") + " " + row.length); // (screen readers)
        setTooltip (widthOf (row.name) > columns.name ? row.name : juce::String());
        setToggleState (row.on, juce::dontSendNotification);
        repaint();
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        if (highlighted || hasKeyboardFocus (false))
            g.fillAll (theme::colour::bg3);
        const auto tick = 16.0f;
        getLookAndFeel().drawTickBox (g, *this, 4.0f, ((float) getHeight() - tick) * 0.5f, tick, tick, getToggleState(), true, highlighted, down);
        g.setFont (theme::font (theme::type::body));
        g.setColour (getToggleState() ? theme::colour::textPrimary : theme::colour::textSecondary);
        auto x = Columns::left;
        for (const auto& [text, width] : { std::pair (getButtonText(), columns.name), std::pair (start, columns.start), std::pair (length, columns.length) })
        {
            g.drawText (text, x, 0, width, getHeight(), juce::Justification::centredLeft, true);
            x += width + Columns::gap;
        }
    }

private:
    const Columns& columns;
    juce::String start, length;
};

class Picker final : public juce::Component, private juce::ListBoxModel
{
public:
    Picker (std::vector<Row> r, std::function<void (std::vector<bool>)> d) : rows (std::move (r)), done (std::move (d))
    {
        const auto widest = [this] (juce::String Row::* text, const juce::String& heading) {
            auto w = juce::jmax (48, widthOf (heading));
            for (const auto& row : rows)
                w = juce::jmax (w, widthOf (row.*text));
            return w + 4;
        };
        columns.name = juce::jlimit (150, 340, widest (&Row::name, tr ("Name"))); // (a longer name ends in "..." and has a tooltip)
        columns.start = widest (&Row::start, tr ("Start"));
        columns.length = widest (&Row::length, tr ("Length"));

        list.setModel (this);
        list.setRowHeight (rowHeight);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setWantsKeyboardFocus (false); // (the rows' ticks take the focus themselves)
        addAndMakeVisible (list);
        allButton.setButtonText (tr ("All"));
        noneButton.setButtonText (tr ("None"));
        okButton.setButtonText (tr ("OK"));
        allButton.onClick = [this] { setAll (true); };
        noneButton.onClick = [this] { setAll (false); };
        okButton.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        okButton.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        okButton.onClick = [this] { finish(); };
        for (auto* b : { &allButton, &noneButton, &okButton })
            addAndMakeVisible (b);
        okButton.setComponentID ("sections.ok");
        allButton.setComponentID ("sections.all");
        noneButton.setComponentID ("sections.none");
        list.updateContent();

        const auto shown = juce::jlimit (3, 14, (int) rows.size());
        const auto scroll = (int) rows.size() > shown ? list.getVerticalScrollBar().getWidth() + 4 : 0;
        const auto buttons = buttonWidth (allButton) + buttonWidth (noneButton) + buttonWidth (okButton) + 8 + 24;
        setSize (2 * margin + juce::jmax (buttons, Columns::left + columns.name + columns.start + columns.length + 2 * Columns::gap + scroll),
                 margin + headingHeight + shown * rowHeight + 14 + buttonHeight + margin);
        list.updateContent();
    }

    ~Picker() override { list.setModel (nullptr); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (margin);
        auto bottom = r.removeFromBottom (buttonHeight);
        allButton.setBounds (bottom.removeFromLeft (buttonWidth (allButton)));
        bottom.removeFromLeft (8);
        noneButton.setBounds (bottom.removeFromLeft (buttonWidth (noneButton)));
        okButton.setBounds (bottom.removeFromRight (buttonWidth (okButton)));
        r.removeFromBottom (14);
        heading = r.removeFromTop (headingHeight);
        list.setBounds (r);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textSecondary);
        auto x = heading.getX() + Columns::left;
        for (const auto& [text, width] : { std::pair (tr ("Name"), columns.name), std::pair (tr ("Start"), columns.start), std::pair (tr ("Length"), columns.length) })
        {
            g.drawText (text, x, heading.getY(), width, heading.getHeight(), juce::Justification::centredLeft, true);
            x += width + Columns::gap;
        }
        g.setColour (theme::colour::border);
        g.fillRect (heading.getX(), heading.getBottom() - 1, heading.getWidth(), 1);
    }

private:
    static constexpr int margin = 16, rowHeight = 28, headingHeight = 24, buttonHeight = 28;
    static int buttonWidth (const juce::TextButton& b) { return juce::jmax (72, widthOf (b.getButtonText()) + 28); }

    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int row, bool, juce::Component* existing) override
    {
        if (row < 0 || row >= (int) rows.size())
        {
            delete existing;
            return nullptr;
        }
        auto* button = static_cast<RowButton*> (existing != nullptr ? existing : new RowButton (columns));
        button->show (rows[(std::size_t) row]);
        button->onClick = [this, button, row] {
            rows[(std::size_t) row].on = button->getToggleState();
            follow();
        };
        return button;
    }
    juce::String getNameForRow (int row) override { return juce::isPositiveAndBelow (row, (int) rows.size()) ? rows[(std::size_t) row].name : juce::String(); }

    void setAll (bool on)
    {
        for (auto& row : rows)
            row.on = on;
        list.updateContent();
        follow();
    }

    void follow() { okButton.setEnabled (std::any_of (rows.begin(), rows.end(), [] (const Row& r) { return r.on; })); }

    void finish()
    {
        std::vector<bool> on;
        for (const auto& row : rows)
            on.push_back (row.on);
        auto then = std::move (done);
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0); // deletes this list (later): only `then` and `on` after this point
        if (then)
            then (std::move (on));
    }

    std::vector<Row> rows;
    std::function<void (std::vector<bool>)> done;
    Columns columns;
    juce::ListBox list;
    juce::TextButton allButton, noneButton, okButton;
    juce::Rectangle<int> heading;
};
} // namespace

juce::String buttonText (int on, int count)
{
    return on == count ? tr ("All") : tr ("{0} of {1}", { juce::String (on), juce::String (count) }) + "...";
}

juce::String buttonText (const std::vector<Row>& rows)
{
    return buttonText ((int) std::count_if (rows.begin(), rows.end(), [] (const Row& r) { return r.on; }), (int) rows.size());
}

std::unique_ptr<juce::Component> make (std::vector<Row> rows, std::function<void (std::vector<bool>)> done)
{
    return std::make_unique<Picker> (std::move (rows), std::move (done));
}

void open (std::vector<Row> rows, std::function<void (std::vector<bool>)> done)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (make (std::move (rows), std::move (done)).release());
    options.dialogTitle = tr ("Sections to export");
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
        keepAboveMainWindow (*dialog);
}
} // namespace lynx::sectionpicker
