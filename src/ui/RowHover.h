#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <utility>

#include "ui/Theme.h"

// Round 190yq (audit K-feedback 2456cc): one row-hover rule for LYNX's own lists. The row under the mouse gets a lighter
// fill, as the Undo history (round 190wt) and the Command palette (round 190yl) do, so a list shows which row a click
// takes. A RowHover watches one component (and its children, so a ListBox's row components count) and asks the list
// which row sits under the mouse; the list's paint asks `row()` and draws `fill` under that row's text.
//
// Lists that use it: Manage shortcuts, the Tools guide, the Plugin manager, the Plugin performance monitor and the Tracker (plus
// History / the palette, which have their own copy from before). tests/UiText190yqTests.inc keeps the list honest.
namespace lynx::ui
{
class RowHover final : private juce::MouseListener
{
public:
    using RowAt = std::function<int (juce::Point<int>)>; // the row at a point of the watched component, -1 = none
    using RepaintRow = std::function<void (int)>;

    RowHover() = default;
    ~RowHover() override { detach(); }

    // Watches `c` and its children. `rowAt` gets points in c's own coordinates.
    void attach (juce::Component& c, RowAt rowAt, RepaintRow repaintRow)
    {
        detach();
        watched = &c;
        at = std::move (rowAt);
        repaint = std::move (repaintRow);
        c.addMouseListener (this, true);
    }

    // The usual case: a ListBox (or TableListBox) and its rows.
    void attach (juce::ListBox& list)
    {
        juce::Component::SafePointer<juce::ListBox> safe (&list);
        attach (list,
                [safe] (juce::Point<int> p) { return safe != nullptr ? safe->getRowContainingPosition (p.x, p.y) : -1; },
                [safe] (int r) {
                    if (safe != nullptr && r >= 0)
                        safe->repaintRow (r);
                });
    }

    void detach()
    {
        if (watched != nullptr)
            watched->removeMouseListener (this);
        watched = nullptr;
        hover = -1;
    }

    int row() const noexcept { return hover; }

    // Forgets the row (the list was refiltered or scrolled under a still mouse); the next move finds it again.
    void reset() { set (-1); }

    // The hover fill: the theme's raised surface over the panels (bg3), or one step lighter where bg3 already marks the
    // selected row (the Tools guide).
    static void fill (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour over = theme::colour::bg3)
    {
        g.setColour (over);
        g.fillRect (area);
    }

    // (round 190yq: checks and shots set the row as a mouse would)
    void setForCheck (int r) { set (r); }

private:
    void mouseMove (const juce::MouseEvent& e) override { follow (e); }
    void mouseDrag (const juce::MouseEvent& e) override { follow (e); }
    void mouseEnter (const juce::MouseEvent& e) override { follow (e); }
    void mouseExit (const juce::MouseEvent& e) override
    {
        // (moving from one row component to the next sends an exit first, at the new place: only leaving the whole list
        // clears it)
        if (watched == nullptr || ! watched->getLocalBounds().contains (e.getEventRelativeTo (watched).getPosition()))
            set (-1);
    }

    void follow (const juce::MouseEvent& e)
    {
        if (watched == nullptr || ! at)
            return;
        set (at (e.getEventRelativeTo (watched).getPosition()));
    }

    void set (int r)
    {
        if (r < 0)
            r = -1;
        if (r == hover)
            return;
        const auto old = std::exchange (hover, r);
        if (repaint)
        {
            repaint (old);
            repaint (hover);
        }
    }

    juce::Component::SafePointer<juce::Component> watched;
    RowAt at;
    RepaintRow repaint;
    int hover = -1;

    JUCE_DECLARE_NON_COPYABLE (RowHover)
};
} // namespace lynx::ui
