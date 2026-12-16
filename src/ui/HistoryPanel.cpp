#include "ui/HistoryPanel.h"

#include "core/FlSettings.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"
#include "ui/UndoNameText.h"

namespace lynx
{
namespace
{
class HistoryPanel final : public juce::Component,
                           private juce::ListBoxModel,
                           private juce::ChangeListener,
                           private juce::Timer
{
public:
    explicit HistoryPanel (AudioEngine& e) : engine (e)
    {
        title.setText (tr ("Undo history"), juce::dontSendNotification);
        title.setFont (theme::font (theme::type::title, true));
        addAndMakeVisible (title);
        note.setFont (theme::font (theme::type::small));
        note.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (note);

        list.setModel (this);
        list.setRowHeight (24);
        list.setWantsKeyboardFocus (true);
        focusOnOpen (list); // round 190yv (history 414616): the window opens with the keys on the list (Up / Down / Enter)
        list.addMouseListener (this, true); // (round 190wt: the hover row)
        list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg1);
        list.setOutlineThickness (0);
        addAndMakeVisible (list);
        engine.addChangeListener (this);
        refresh();
        setSize (340, 420);
        startTimer (300); // (Settings › General › "Show recent changes at the top" switched while this is open)
    }

    ~HistoryPanel() override { engine.removeChangeListener (this); }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (labels.size() > 1) // (round 190wt, UX-history-D02: an empty history said nothing)
            return;
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::small));
        g.drawFittedText (tr ("Nothing to undo yet: your edits appear here as you make them."), list.getBounds().reduced (12).withTop (list.getY() + 34),
                          juce::Justification::centredTop, 3);
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (list.getRowContainingPosition (e.getEventRelativeTo (&list).x, e.getEventRelativeTo (&list).y)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void setHover (int row)
    {
        if (row == hoverRow)
            return;
        list.repaintRow (hoverRow);
        hoverRow = row;
        list.repaintRow (hoverRow);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10);
        title.setBounds (area.removeFromTop (24));
        // (round 190wt: "...Newest at the b..." at 340 px: the note takes a second line when one doesn't hold it)
        const auto noteFits = juce::GlyphArrangement::getStringWidth (note.getFont(), note.getText())
                              <= (float) (area.getWidth() - note.getBorderSize().getLeftAndRight());
        note.setMinimumHorizontalScale (1.0f);
        note.setBounds (area.removeFromTop (noteFits ? 22 : 36));
        area.removeFromTop (4);
        list.setBounds (area);
    }

private:
    void refresh()
    {
        labels.clear();
        for (int i = 0; i < engine.getHistorySize(); ++i)
        {
            labels.add (ui::undoStepName (engine.getHistoryLabel (i), true)); // (round 190td: FL / Live / LYNX names)
        }

        position = engine.getHistoryPosition();
        // FL's General › Undo history › "Show recent changes at the top" (round 190bx, core/FlSettings.h)
        newestFirst = flsettings::options().historyNewestFirst.load();
        const auto noteBefore = note.getText();
        note.setText (newestFirst ? tr ("Click a step to go back (or forward) to it. Newest at the top.")
                                  : tr ("Click a step to go back (or forward) to it. Newest at the bottom."),
                      juce::dontSendNotification);
        if (note.getText() != noteBefore && getWidth() > 0)
            resized(); // (round 190wt: one line or two)
        list.updateContent();
        // round 190yv (history 414616): the keyboard's row starts at the current step, so Up / Down move from there (with
        // nothing selected the first Up / Down jumped to the oldest step)
        if (juce::isPositiveAndBelow (rowOf (position), labels.size()))
            list.selectRow (rowOf (position), true);
        list.scrollToEnsureRowIsOnscreen (rowOf (position));
        list.repaint();
    }

    int stepOf (int row) const noexcept { return flsettings::historyStepForRow (row, labels.size(), newestFirst); }
    int rowOf (int step) const noexcept { return flsettings::historyRowForStep (step, labels.size(), newestFirst); }

    void timerCallback() override
    {
        if (newestFirst != flsettings::options().historyNewestFirst.load())
            refresh();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (engine.getHistorySize() != labels.size() || engine.getHistoryPosition() != position)
            refresh();
        else if (labels.size() > 0) // the newest step may have been extended by a drag
        {
            labels.set (labels.size() - 1, ui::undoStepName (engine.getHistoryLabel (labels.size() - 1), true));
            list.repaintRow (rowOf (labels.size() - 1));
        }
    }

    int getNumRows() override { return labels.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        const auto step = stepOf (row);
        const auto current = step == position;
        const auto future = step > position;

        if (current)
        {
            g.setColour (theme::colour::accentMuted);
            g.fillRect (0, 0, width, height);
            g.setColour (theme::colour::accent);
            g.fillRect (0, 2, 3, height - 4);
        }
        else if (row == hoverRow) // (round 190wt, UX-history-D02: the row under the pointer)
        {
            g.setColour (theme::colour::bg3);
            g.fillRect (0, 0, width, height);
        }
        if (selected && ! current) // (the keyboard's row: Up / Down move it, Enter goes there; on the current step it starts)
        {
            // round 190yv (history 414616): the hover's fill under the outline too, so the keyboard's row reads as clearly
            // as the mouse's
            g.setColour (theme::colour::bg3);
            g.fillRect (0, 0, width, height);
            g.setColour (theme::colour::accent.withAlpha (theme::alpha::strong));
            g.drawRect (0, 0, width, height, 1);
        }

        g.setFont (theme::font (theme::type::caption));
        g.setColour (theme::colour::textDisabled);
        g.drawText (juce::String (step), 8, 0, 28, height, juce::Justification::centredRight);
        g.setFont (theme::font (theme::type::body, current));
        g.setColour (future ? theme::colour::textDisabled : theme::colour::textPrimary);
        g.drawText (labels[step], 44, 0, width - 50, height, juce::Justification::centredLeft, true);
    }

    // Round 190wt (audit W3 UX-history-D01): only a left click goes to a step. A right click (a user looking for a menu)
    // jumped the whole project there too, and the next edit then dropped the redo steps after it; now it opens the row's
    // menu, whose first item is that same jump.
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return showRowMenu (row);
        if (e.mods.isLeftButtonDown())
            engine.jumpToHistory (stepOf (row));
    }
    void returnKeyPressed (int row) override
    {
        if (juce::isPositiveAndBelow (row, labels.size()))
            engine.jumpToHistory (stepOf (row));
    }
    void showRowMenu (int row)
    {
        if (! juce::isPositiveAndBelow (row, labels.size()))
            return;
        const auto step = stepOf (row);
        list.selectRow (row);
        juce::PopupMenu menu;
        menu.addItem (step < position ? tr ("Undo to this step") : step > position ? tr ("Redo to this step") : tr ("Current step"), step != position, false,
                      [this, step] { engine.jumpToHistory (step); });
        menu.addItem (tr ("Copy name"), [name = labels[step]] { juce::SystemClipboard::copyTextToClipboard (name); });
        menu.addSeparator();
        addResetItem (menu);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (list.getComponentForRowNumber (row)).withMousePosition());
    }
    void backgroundClicked (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            return;
        juce::PopupMenu menu;
        addResetItem (menu);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&list).withMousePosition());
    }

public:
    // FL's "Reset history" (its History's menu, FL-PROOF Q2): every undo and redo step goes, after FL's question
    void addResetItem (juce::PopupMenu& menu)
    {
        menu.addItem (tr ("Reset history..."), engine.getHistorySize() > 1, false, [this] { askReset(); });
    }
    void askReset()
    {
        auto done = [safe = juce::Component::SafePointer<HistoryPanel> (this)] (int answer) {
            if (safe != nullptr && answer == 1)
                safe->engine.resetHistory();
        };
        if (resetAnswerForCheck != nullptr)
            return done (resetAnswerForCheck());
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle (tr ("Reset history"))
                                          .withMessage (tr ("Are you sure you want to reset the entire undo history? This can't be undone."))
                                          .withButton (tr ("Reset"))
                                          .withButton (tr ("Cancel"))
                                          .withAssociatedComponent (this),
                                      done);
    }
    static inline std::function<int()> resetAnswerForCheck; // (the check's answer: 1 Reset, 0 Cancel)

private:

    AudioEngine& engine;
    juce::Label title, note;
    juce::ListBox list;
    juce::StringArray labels;
    int position = 0;
    bool newestFirst = false;
    int hoverRow = -1;
};
} // namespace

std::unique_ptr<juce::Component> makeHistoryPanel (AudioEngine& engine)
{
    return std::make_unique<HistoryPanel> (engine);
}

void historyPanelResetForCheck (juce::Component& panel, bool confirm)
{
    if (auto* history = dynamic_cast<HistoryPanel*> (&panel))
    {
        HistoryPanel::resetAnswerForCheck = [confirm] { return confirm ? 1 : 0; };
        history->askReset();
        HistoryPanel::resetAnswerForCheck = nullptr;
    }
}
} // namespace lynx
