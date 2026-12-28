#include "core/NoteFinePitch.h"
#include "core/LayoutStyle.h"
#include "engine/SafeText.h"
#include "ui/Motion.h"
#include "ui/FlMods.h"
#include "ui/EditorTools.h"
#include "ui/WorkflowExtras.h" // (issue #591: the grid lines switch)
#include "core/GridFollowsSnap.h"

#include <algorithm>

#include "core/MeterGrid.h"
#include "core/NoteEdit.h"
#include "core/NoLength.h" // (issue #531: "Infinite")
#include "core/NoteTools.h"
#include "core/NoteRepeat.h"
#include "core/NoteConditions.h"
#include "core/PlaylistMouseExtras.h" // round 190xm (#477)
#include "ui/PianoRollComponent.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx
{
// --- edit tools ------------------------------------------------------------------------

const std::vector<EditToolInfo>& editTools()
{
    static const std::vector<EditToolInfo> list {
        // FL's tool names (owner decision E1, details DE-58, round 190ld; were Pencil / Brush / Drum brush / Eraser / Knife /
        // Lasso / Listen)
        { EditTool::pencil, Icon::draw, TR_NOOP ("Draw"), TR_NOOP ("Click adds, drag moves, drag an edge resizes"), 'P' },
        { EditTool::brush, Icon::brush, TR_NOOP ("Paint"), TR_NOOP ("Drag to paint a run of notes or clips"), 'B' },
        { EditTool::drumPaint, Icon::drumBrush, TR_NOOP ("Paint drum sequencer"),
          TR_NOOP ("Drag to paint one short hit per grid cell, on whatever key is under the mouse"), 'N' },
        { EditTool::eraser, Icon::erase, TR_NOOP ("Delete"), TR_NOOP ("Click or drag to delete"), 'D' },
        { EditTool::mute, Icon::mute, TR_NOOP ("Mute"), TR_NOOP ("Click or drag to mute or unmute"), 'T' },
        { EditTool::knife, Icon::knife, TR_NOOP ("Slice"), TR_NOOP ("Drag a line to cut; a click cuts at the cursor"), 'C' },
        { EditTool::lasso, Icon::select, TR_NOOP ("Select"), TR_NOOP ("Click or drag to select (Shift adds)"), 'E' },
        { EditTool::zoom, Icon::zoom, TR_NOOP ("Zoom"), TR_NOOP ("Click zooms in, drag a range to zoom to it; right-click zooms out"), 'Z' },
        { EditTool::listen, Icon::listen, TR_NOOP ("Playback"), TR_NOOP ("Click or drag to hear what is under the cursor"), 'Y' },
        { EditTool::slip, Icon::slip, TR_NOOP ("Slip"), TR_NOOP ("Drag inside a clip to move its content under it"), 'S' },
    };
    return list;
}

const char* editToolId (EditTool tool)
{
    switch (tool)
    {
        case EditTool::pencil: return "pencil";
        case EditTool::brush: return "brush";
        case EditTool::drumPaint: return "drumPaint";
        case EditTool::eraser: return "eraser";
        case EditTool::mute: return "mute";
        case EditTool::knife: return "knife";
        case EditTool::lasso: return "lasso";
        case EditTool::zoom: return "zoom";
        case EditTool::listen: return "listen";
        case EditTool::slip: return "slip";
    }
    return "pencil";
}

const EditToolInfo& editToolInfo (EditTool tool)
{
    for (const auto& t : editTools())
        if (t.tool == tool)
            return t;

    return editTools().front();
}

namespace
{
void setKeyTip (IconButton& button, const EditToolInfo& info, const juce::String& key)
{
    button.setTooltip (tr (info.name) + (key.isNotEmpty() ? " (" + key + ")" : juce::String()) + "\n" + tr (info.description) + "\n"
                       + tr ("Every tool: right-click deletes, Alt ignores the grid, Ctrl+drag selects"));
    ui::setQuickTip (button, tr (info.name), key);
}
} // namespace

namespace
{
// Round 170e3: the tools in three groups, each in its own well (FL users look for them the same way): drawing
// (pencil, brushes), changing (delete, mute, cut, slip) and looking (select, zoom, listen).
int toolGroup (EditTool t)
{
    switch (t)
    {
        case EditTool::pencil:
        case EditTool::brush:
        case EditTool::drumPaint: return 0;
        case EditTool::eraser:
        case EditTool::mute:
        case EditTool::knife:
        case EditTool::slip: return 1;
        default: return 2;
    }
}
constexpr int toolGroupGap = 6;
} // namespace

void ToolStrip::refreshKeys (const std::function<juce::String (EditTool)>& keyOf)
{
    keyCaptions.clear();
    for (std::size_t i = 0; i < tools.size() && i < buttons.size(); ++i)
    {
        const auto key = keyOf (tools[i]);
        setKeyTip (*buttons[i], editToolInfo (tools[i]), key);
        keyCaptions[tools[i]] = key; // (round 190xw: the "More tools" menu's key column)
    }
}

ToolStrip::ToolStrip (bool includeSlip)
{
    for (int group = 0; group < 3; ++group)
    for (const auto& info : editTools())
    {
        // the Playlist has Slip, the Piano Roll the drum brush
        if ((info.tool == EditTool::slip && ! includeSlip) || (info.tool == EditTool::drumPaint && includeSlip))
            continue;
        if (toolGroup (info.tool) != group) // drawing, changing, looking (round 170e3)
            continue;

        auto button = std::make_unique<IconButton> (info.name, info.icon);
        button->setRadioGroupId (0x7001);
        button->setClickingTogglesState (true);
        button->setFlat (true);
        button->setWantsKeyboardFocus (false);
        button->setMouseClickGrabsKeyboardFocus (false);
        button->setOnColour (theme::colour::accent.withAlpha (theme::alpha::fill)); // round 170e3: the tool in use reads at once
        button->setIconColourWhenOn (theme::colour::accentHover);
        setKeyTip (*button, info, juce::String::charToString ((juce::juce_wchar) info.key));
        button->setToggleState (info.tool == tool, juce::dontSendNotification);
        button->onClick = [this, t = info.tool] {
            if (tool != t)
            {
                tool = t;
                if (onChange)
                    onChange (t);
            }
        };
        if (info.tool == EditTool::zoom) // FL: right-clicking the Zoom icon gives quick-zoom options (round 190mp, DE-74)
            button->onRightClick = [this, b = button.get()] {
                if (onZoomMenu != nullptr)
                    onZoomMenu (*b);
            };
        addAndMakeVisible (*button);
        buttons.push_back (std::move (button));
        tools.push_back (info.tool);
    }
    // round 190xw: the compact strip's "More tools" button (hidden while every tool shows)
    moreButton.setFlat (true);
    moreButton.setWantsKeyboardFocus (false);
    moreButton.setMouseClickGrabsKeyboardFocus (false);
    moreButton.setOnColour (theme::colour::accent.withAlpha (theme::alpha::fill));
    moreButton.setIconColourWhenOn (theme::colour::accentHover);
    moreButton.setTooltip (tr ("More tools"));
    moreButton.setComponentID ("moreTools"); // (rollup 190yj: the Tools guide's Show me rings it for a tool the short set hides)
    moreButton.onClick = [this] {
        moreButton.setToggleState (! toolShown (tool), juce::dontSendNotification);
        moreToolsMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreButton));
    };
    addChildComponent (moreButton);
    // round 190y0 (issue #426): the Razor switch (hidden until offered)
    razorButton.setFlat (true);
    razorButton.setClickingTogglesState (true);
    razorButton.setWantsKeyboardFocus (false);
    razorButton.setMouseClickGrabsKeyboardFocus (false);
    razorButton.setOnColour (theme::colour::accent.withAlpha (theme::alpha::fill));
    razorButton.setIconColourWhenOn (theme::colour::accentHover);
    razorButton.setTooltip (tr ("Razor edits") + "\n" + tr ("On: a drag over the tracks draws a range (clips and automation), whatever the tool; drag inside it to move it, Ctrl+drag to copy it, Delete to clear it"));
    ui::setQuickTip (razorButton, tr ("Razor edits"), {});
    razorButton.onClick = [this] {
        if (onRazorChange)
            onRazorChange (razorButton.getToggleState());
    };
    addChildComponent (razorButton);
}

void ToolStrip::setRazorOffered (bool offered)
{
    if (offered == razorOffered)
        return;
    razorOffered = offered;
    razorButton.setVisible (offered);
    resized();
    repaint();
}

void ToolStrip::setRazorOn (bool on)
{
    razorButton.setToggleState (on, juce::dontSendNotification);
}

void ToolStrip::setShownTools (std::vector<EditTool> shown)
{
    if (shown == shownTools)
        return;
    shownTools = std::move (shown);
    moreButton.setVisible (showsMoreButton());
    refreshMoreButton();
    resized();
    repaint();
}

void ToolStrip::setOverflow (bool on, std::function<void (juce::PopupMenu&)> more)
{
    overflowItems = std::move (more);
    if (on == overflow)
        return;
    overflow = on;
    resized();
    repaint();
}

int ToolStrip::widthOfButtons (int count, int height) const
{
    const auto groups = 1 + (count > 0 ? 1 : 0) + (razorOffered ? 1 : 0);
    return (count + 1 + (razorOffered ? 1 : 0)) * toolbarlayout::toolButtonWidth (iconSize, height) + (groups - 1) * toolGroupGap;
}

void ToolStrip::refreshMoreButton()
{
    // a hidden tool in use: the button lights with its icon (the strip's other buttons are all off then)
    auto shown = toolShown (tool);
    if (overflow) // (round 192e: a tool that didn't fit)
        for (std::size_t i = 0; i < tools.size(); ++i)
            if (tools[i] == tool)
                shown = shown && buttons[i]->isVisible();
    const auto hiddenInUse = showsMoreButton() && ! shown;
    moreButton.setIcon (hiddenInUse ? editToolInfo (tool).icon : Icon::more);
    moreButton.setToggleState (hiddenInUse, juce::dontSendNotification);
    moreButton.setTooltip (hiddenInUse ? tr ("More tools") + " (" + tr (editToolInfo (tool).name) + ")" : tr ("More tools"));
}

juce::PopupMenu ToolStrip::moreToolsMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Tools"));
    for (const auto t : tools)
    {
        const auto& info = editToolInfo (t);
        const auto key = keyCaptions.find (t);
        menu.addItem (tr (info.name) + (key != keyCaptions.end() && key->second.isNotEmpty() ? "\t" + key->second : juce::String()), true, t == tool,
                      [safe = juce::Component::SafePointer<ToolStrip> (this), t] {
                          if (safe != nullptr)
                              safe->setTool (t);
                      });
    }
    if (razorOffered) // (round 190y0, issue #426)
    {
        menu.addSeparator();
        menu.addItem (tr ("Razor edits"), true, razorButton.getToggleState(), [safe = juce::Component::SafePointer<ToolStrip> (this)] {
            if (safe != nullptr && safe->onRazorChange != nullptr)
                safe->onRazorChange (! safe->razorButton.getToggleState());
        });
    }
    if (overflow && overflowItems != nullptr) // (round 192e: what the toolbar has no room for)
    {
        menu.addSeparator();
        overflowItems (menu);
    }
    if (overflow && ! isCompact())
        return menu; // (every tool is asked for already: there is no room)
    menu.addSeparator();
    menu.addItem (tr ("Show every tool on the toolbar"), true, ! isCompact(), [safe = juce::Component::SafePointer<ToolStrip> (this), all = isCompact()] {
        if (safe != nullptr && safe->onShowAll != nullptr)
            safe->onShowAll (all);
    });
    return menu;
}

void ToolStrip::setFlPlaylistLook (bool on)
{
    if (on == flPlaylistLook)
        return;
    flPlaylistLook = on;
    const auto at = [this] (EditTool t) { return (std::size_t) (std::find (tools.begin(), tools.end(), t) - tools.begin()); };
    if (const auto knife = at (EditTool::knife), slip = at (EditTool::slip); knife < tools.size() && slip < tools.size())
    {
        std::swap (tools[knife], tools[slip]);
        std::swap (buttons[knife], buttons[slip]);
    }
    if (const auto eraser = at (EditTool::eraser); eraser < tools.size())
        buttons[eraser]->setIcon (on ? Icon::deleteTool : Icon::erase);
    if (const auto slip = at (EditTool::slip); slip < tools.size())
        buttons[slip]->setIcon (on ? Icon::slipArrows : Icon::slip);
    resized();
    repaint();
}

void ToolStrip::setTool (EditTool newTool)
{
    for (std::size_t i = 0; i < tools.size(); ++i)
        if (tools[i] == newTool)
        {
            tool = newTool;
            buttons[i]->setToggleState (true, juce::dontSendNotification);

            for (std::size_t j = 0; j < buttons.size(); ++j)
                if (j != i)
                    buttons[j]->setToggleState (false, juce::dontSendNotification);
            refreshMoreButton(); // (round 190xw)

            if (onChange)
                onChange (tool);
            return;
        }
}


int ToolStrip::getIdealWidth (int height) const
{
    int groups = 0, shown = 0, lastGroup = -1;
    for (std::size_t i = 0; i < tools.size(); ++i)
        if (toolShown (tools[i]))
        {
            groups += toolGroup (tools[i]) != lastGroup ? 1 : 0;
            lastGroup = toolGroup (tools[i]);
            ++shown;
        }
    if (showsMoreButton()) // (round 190xw: the "More tools" button, a group of its own)
    {
        ++shown;
        ++groups;
    }
    if (razorOffered) // (round 190y0: the Razor switch, a group of its own)
    {
        ++shown;
        ++groups;
    }
    return shown * toolbarlayout::toolButtonWidth (iconSize, height) + juce::jmax (0, groups - 1) * toolGroupGap;
}

void ToolStrip::resized()
{
    const auto size = getHeight();
    const auto width = toolbarlayout::toolButtonWidth (iconSize, size);
    const auto icon = toolbarlayout::toolIconPx (iconSize);

    wells.clear();
    int x = 0, lastGroup = -1;
    // (round 190xw: a compact strip keeps room for its "More tools" button at the end; round 190y0: and the Razor switch)
    const auto end = getWidth() - (showsMoreButton() ? width + toolGroupGap : 0) - (razorOffered ? width + toolGroupGap : 0);
    auto cut = false; // (round 192e: the first button that doesn't fit ends the row; "More tools" comes right after the last shown)
    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        if (! toolShown (tools[i]))
        {
            buttons[i]->setVisible (false);
            continue;
        }
        const auto newGroup = toolGroup (tools[i]) != lastGroup;
        const auto gap = newGroup && lastGroup >= 0 ? toolGroupGap : 0;
        // (narrower than its ideal width: a button that does not fit whole goes)
        const auto fits = ! cut && x + gap + width <= end;
        cut = ! fits;
        if (! fits)
        {
            buttons[i]->setVisible (false);
            continue;
        }
        x += gap;
        lastGroup = toolGroup (tools[i]);
        if (newGroup || wells.empty())
            wells.push_back ({ x, 0, 0, size });
        buttons[i]->setIconSizing (1.0f, icon);
        buttons[i]->setBounds (x, 0, width, size);
        buttons[i]->setVisible (true);
        x += width;
        wells.back().setRight (x);
    }
    if (razorOffered) // (round 190y0: the Razor switch in its own well, after the tools)
    {
        if (lastGroup >= 0)
            x += toolGroupGap;
        lastGroup = 99;
        razorButton.setIconSizing (1.0f, icon);
        razorButton.setBounds (x, 0, width, size);
        const auto fits = x + width <= getWidth();
        razorButton.setVisible (fits);
        if (fits)
            wells.push_back ({ x, 0, width, size });
        x += width;
    }
    if (showsMoreButton())
    {
        if (lastGroup >= 0)
            x += toolGroupGap;
        moreButton.setIconSizing (1.0f, icon);
        moreButton.setBounds (x, 0, width, size);
        const auto fits = x + width <= getWidth();
        moreButton.setVisible (fits);
        if (fits)
            wells.push_back ({ x, 0, width, size });
    }
    else
        moreButton.setVisible (false);
    if (overflow)
        refreshMoreButton();
}

void ToolStrip::paint (juce::Graphics& g)
{
    if (buttons.empty())
        return;
    for (const auto& r : wells)
    {
        const auto well = r.toFloat().reduced (0.5f);
        g.setColour (theme::colour::bg1.withAlpha (0.55f));
        g.fillRoundedRectangle (well, theme::radius::md);
        g.setColour (theme::colour::border);
        g.drawRoundedRectangle (well, theme::radius::md, 1.0f);
    }
}

void ToolStrip::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (wheel.deltaY != 0.0f)
        step (wheel.deltaY < 0.0f ? 1 : -1);
}

void ToolStrip::step (int direction)
{
    if (tools.empty() || direction == 0)
        return;
    // (round 190xw: a compact strip steps through the tools it shows)
    std::vector<EditTool> order;
    for (const auto t : tools)
        if (toolShown (t))
            order.push_back (t);
    if (order.empty())
        return;
    const auto found = std::find (order.begin(), order.end(), tool);
    const auto at = found == order.end() ? (direction > 0 ? -1 : (int) order.size()) : (int) (found - order.begin());
    const auto next = juce::jlimit (0, (int) order.size() - 1, at + (direction > 0 ? 1 : -1));
    if (order[(std::size_t) next] != tool)
        setTool (order[(std::size_t) next]);
}

juce::PopupMenu quickZoomMenu (const std::string& prefix, const std::function<bool (const std::string&)>& run,
                               const std::function<juce::String (const std::string&)>& keyText, bool performanceClips)
{
    juce::PopupMenu menu;
    const auto add = [&] (const char* id, const juce::String& text, bool enabled = true) {
        const auto full = prefix + id;
        menu.addItem (text + (keyText != nullptr ? keyText (full) : juce::String()), enabled, false, [run, full] {
            if (run != nullptr)
                run (full);
        });
    };
    add ("zoomIn", tr ("Zoom in"));
    add ("zoomOut", tr ("Zoom out"));
    menu.addSeparator();
    add ("zoom1", tr ("Quick zoom 1"));
    add ("zoom2", tr ("Quick zoom 2"));
    add ("zoom3", tr ("Quick zoom 3"));
    menu.addSeparator();
    add ("zoomAll", tr ("Zoom out far"));
    add ("zoomSelection", tr ("Zoom on selection"));
    menu.addSeparator();
    if (prefix == "playlist.")
        add ("zoomPerformance", tr ("Zoom on performance clips"), performanceClips);
    else
        menu.addItem (tr ("Step sequencer mode zoom"), false, false, [] {}); // (FL's Shift+6 in the Piano roll; not in LYNX)
    return menu;
}

juce::PopupMenu toolModeMenu (const ToolStrip& strip, const std::function<void (EditTool)>& choose, const juce::PopupMenu& mainMenu)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Mode"));
    for (const auto t : strip.toolList())
    {
        const auto& info = editToolInfo (t);
        juce::PopupMenu::Item item (tr (info.name));
        item.isTicked = t == strip.getTool();
        // FL's column shows each tool's icon (capture 190mp A3.2); the one in use in the accent colour (a picture at twice
        // the size, so it stays sharp)
        constexpr int px = 32;
        juce::Image picture (juce::Image::ARGB, px, px, true);
        {
            juce::Graphics g (picture);
            icons::draw (g, info.icon, juce::Rectangle<float> (2.0f, 2.0f, px - 4.0f, px - 4.0f),
                         item.isTicked ? theme::colour::accent : theme::colour::textSecondary);
        }
        item.setImage (std::make_unique<juce::DrawableImage> (picture));
        item.action = [choose, t] {
            if (choose != nullptr)
                choose (t);
        };
        menu.addItem (std::move (item));
    }
    menu.addColumnBreak();
    for (juce::PopupMenu::MenuItemIterator it (mainMenu); it.next();)
        menu.addItem (it.getItem());
    return menu;
}

// --- cursors ---------------------------------------------------------------------------

namespace
{
// A tool icon as a cursor: drawn at 2x, light strokes with a dark outline so it reads on the dark grid
// and on bright notes alike. `hot` is the hotspot on the icon's 24-unit grid.
juce::MouseCursor iconCursor (Icon icon, juce::Point<float> hot)
{
    constexpr int size = 24, scale = 2;
    juce::Image image (juce::Image::ARGB, size * scale, size * scale, true);
    {
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale ((float) scale));
        const auto area = juce::Rectangle<float> (0.0f, 0.0f, (float) size, (float) size);

        for (auto [dx, dy] : { std::pair { -1.0f, 0.0f }, { 1.0f, 0.0f }, { 0.0f, -1.0f }, { 0.0f, 1.0f },
                               { -0.7f, -0.7f }, { 0.7f, 0.7f }, { -0.7f, 0.7f }, { 0.7f, -0.7f } })
            icons::draw (g, icon, area.translated (dx, dy), theme::colour::bg0);

        icons::draw (g, icon, area, theme::colour::textPrimary);
    }

    return juce::MouseCursor (juce::ScaledImage (image, (double) scale), hot.roundToInt());
}
} // namespace

juce::MouseCursor editorCursor (gesture::Cursor cursor)
{
    using C = gesture::Cursor;
    // icons are drawn with a margin (fitted into the 24x24 box), so the hotspots are the icon's tips
    static const auto pencil = iconCursor (Icon::draw, { 4.0f, 20.0f });
    static const auto brush = iconCursor (Icon::brush, { 4.0f, 20.0f });
    static const auto eraser = iconCursor (Icon::erase, { 6.0f, 18.0f });
    static const auto mute = iconCursor (Icon::mute, { 12.0f, 12.0f });
    static const auto knife = iconCursor (Icon::knife, { 4.0f, 20.0f });
    static const auto zoom = iconCursor (Icon::zoom, { 10.0f, 10.0f });
    static const auto listen = iconCursor (Icon::listen, { 12.0f, 12.0f });
    static const auto slip = iconCursor (Icon::slip, { 12.0f, 12.0f });

    switch (cursor)
    {
        case C::draw: return pencil;
        case C::paint: return brush;
        case C::erase: return eraser;
        case C::mute: return mute;
        case C::slice: return knife;
        case C::zoom: return zoom;
        case C::listen: return listen;
        case C::slip: return slip;
        case C::move: return juce::MouseCursor::UpDownLeftRightResizeCursor;
        case C::copy: return juce::MouseCursor::CopyingCursor;
        case C::resizeH: return juce::MouseCursor::LeftRightResizeCursor;
        case C::resizeV: return juce::MouseCursor::UpDownResizeCursor;
        case C::select: return juce::MouseCursor::CrosshairCursor;
        case C::point: return juce::MouseCursor::PointingHandCursor;
        case C::pan: return juce::MouseCursor::DraggingHandCursor;
        case C::normal: break;
    }

    return juce::MouseCursor::NormalCursor;
}

juce::String actionHint (gesture::Action action, bool playlist)
{
    using A = gesture::Action;
    const auto common = tr ("[RMB] delete  [Ctrl][LMB] select  [Alt] no snap");

    switch (action)
    {
        case A::create:
            return (playlist ? tr ("[LMB] place the Picker's clip, drag to position it")
                             : tr ("[LMB] add a note, drag to position it"))
                   + "  " + common;
        case A::paint:
            return (playlist ? tr ("[LMB] drag paints clips end to end") : tr ("[LMB] drag paints a run of notes  [Shift] one at a time"))
                   + "  " + common;
        case A::move:
            // (round 190rw: in the Clip-launch and Simple layouts a right-click on a clip opens its menu, as Live and BandLab)
            // (#477, round 190xm: the LYNX extra "Right-click deletes Playlist clips in every layout")
            return (playlist ? (layoutstyle::current() == layoutstyle::Style::pattern || plmouse::rightClickDeletesEverywhere
                                    ? tr ("Clip: [LMB] drag moves  [Shift][LMB] copies  [2xLMB] opens  [RMB] deletes")
                                    : tr ("Clip: [LMB] drag moves  [Shift][LMB] copies  [2xLMB] opens  [RMB] menu"))
                             : tr ("Note: [LMB] drag moves  [Shift][LMB] copies  [2xLMB] properties  [RMB] deletes  [Alt][Wheel] velocity"));
        case A::copyMove: return playlist ? tr ("[Shift][LMB] drags a copy of the clip (selection)") : tr ("[Shift][LMB] drags a copy of the note (selection)");
        case A::resizeRight:
            return (playlist ? tr ("Clip end: [LMB] drag resizes") : tr ("Note end: [LMB] drag resizes")) + "  " + tr ("[Alt] no snap");
        case A::resizeLeft:
            return (playlist ? tr ("Clip start: [LMB] drag trims, the content stays in place") : tr ("Note start: [LMB] drag resizes, the end stays"))
                   + "  " + tr ("[Alt] no snap");
        case A::slipContent: return tr ("[LMB] drag slides the clip's content inside it (the clip stays)");
        case A::toggleSelect: return tr ("[Ctrl][LMB] adds to / removes from the selection");
        // (round 190ut: FL's Playlist Shift box adds clips or takes them out, as the Piano roll's, round 190up)
        case A::boxSelect: return playlist ? tr ("[LMB] drag draws a selection box  [Shift] adds or takes out") : tr ("[LMB] drag draws a selection box  [Shift] adds");
        case A::erase: return tr ("[LMB] click or drag deletes");
        case A::toggleMute: return tr ("[LMB] click or drag mutes / unmutes");
        case A::slice: return tr ("[LMB] drag a line to cut across, a click cuts here") + "  " + tr ("[Alt] no snap");
        case A::zoomRange: return tr ("[LMB] click zooms in, drag a range to zoom to it  [RMB] zooms out");
        case A::listen: return playlist ? tr ("[LMB] click or drag plays from here") : tr ("[LMB] click or drag plays the notes under the cursor");
        case A::fade: return tr ("Fade: [LMB] drag sets its length");
        case A::fadeTension: return tr ("Fade tension: [LMB] drag up / down bends the curve  [Alt][LMB] resets  [RMB] menu");
        case A::clipGain: return tr ("Clip gain: [LMB] drag up / down (the selected clips together)  [RMB] menu");
        case A::movePoint: return tr ("Point: [LMB] drag moves, then [Shift] keeps time, [Ctrl] keeps value  [Alt] no snap  [RMB] menu");
        case A::addPoint: return tr ("Curve: [LMB] or [RMB] adds a point (hold and drag to place it)");
        case A::bendSegment: return tr ("Tension: [LMB] drag up / down bends the segment ([Ctrl] fine)  [RMB] straight");
        case A::openMenu: return tr ("[LMB] clip menu");
        case A::none: break;
    }

    return {};
}

// --- grid --------------------------------------------------------------------------------

namespace grid
{
const std::vector<Option>& options()
{
    static const std::vector<Option> list {
        { Kind::none, 1, TR_NOOP ("No snap") },
        { Kind::screen, 0, TR_NOOP ("Line (follows zoom)") },
        { Kind::nearest, 0, TR_NOOP ("Events (edges)") },
        { Kind::ticks, ticksPerStep / 6, TR_NOOP ("1/6 step") },
        { Kind::ticks, ticksPerStep / 4, TR_NOOP ("1/4 step") },
        { Kind::ticks, ticksPerStep / 3, TR_NOOP ("1/3 step") },
        { Kind::ticks, ticksPerStep / 2, TR_NOOP ("1/2 step") },
        { Kind::ticks, ticksPerStep, TR_NOOP ("Step") },
        { Kind::ticks, ppq / 3, TR_NOOP ("1/3 beat") },
        { Kind::ticks, ppq / 2, TR_NOOP ("1/2 beat") },
        { Kind::ticks, ppq, TR_NOOP ("Beat") },
        { Kind::bar, 0, TR_NOOP ("Bar") },
    };
    return list;
}

juce::String shortName (const juce::String& translatedName)
{
    auto cut = translatedName.length();
    for (const auto* open : { " (", "(", "\xef\xbc\x88" /* U+FF08 fullwidth ( */ })
        if (const auto at = translatedName.indexOf (lynx::utf8text::toJuce (open)); at > 0)
            cut = juce::jmin (cut, at);
    return translatedName.substring (0, cut).trimEnd();
}

juce::String mainText()
{
    const auto& option = options()[(std::size_t) juce::jlimit (0, (int) options().size() - 1, EditorGlobals::get().getGridOption())];
    const auto name = shortName (tr (option.name)); // (round 190wt: the short label that fits in KO / ZH too)
    // round 190xw (B8): only FL's Pattern layout has a main toolbar snap to follow; the Simple and Clip-launch layouts
    // name the entry by what it does
    if (layoutstyle::current() != layoutstyle::Style::pattern)
        return tr ("Snap: {0}", { name });
    return tr ("Main: {0}", { name });
}

int comboWidthFor (juce::ComboBox& box, int minWidth, int maxWidth, bool widestItem, const juce::StringArray& alsoTexts)
{
    juce::Label* label = nullptr;
    for (auto* child : box.getChildren())
        if (auto* l = dynamic_cast<juce::Label*> (child))
            label = l;
    if (label == nullptr || box.getWidth() <= 0 || label->getWidth() <= 0)
        return minWidth;
    const auto font = label->getFont();
    auto textWidth = juce::GlyphArrangement::getStringWidth (font, box.getText());
    if (widestItem)
        for (int i = 0; i < box.getNumItems(); ++i)
            textWidth = juce::jmax (textWidth, juce::GlyphArrangement::getStringWidth (font, box.getItemText (i)));
    for (const auto& t : alsoTexts)
        textWidth = juce::jmax (textWidth, juce::GlyphArrangement::getStringWidth (font, t));
    const auto around = box.getWidth() - label->getWidth() + label->getBorderSize().getLeftAndRight();
    return juce::jlimit (minWidth, juce::jmax (minWidth, maxWidth), (int) std::ceil (textWidth) + around + 2);
}

int editorBoxWidth (juce::ComboBox& box)
{
    // (issue #590: the "Main" entry follows the toolbar snap, so each name it can take counts as well)
    juce::StringArray mains;
    for (const auto& option : options())
    {
        const auto name = shortName (tr (option.name));
        mains.add (tr ("Main: {0}", { name }));
        mains.add (tr ("Snap: {0}", { name }));
    }
    return comboWidthFor (box, 128, 190, true, mains);
}

void fillEditorBox (juce::ComboBox& box)
{
    box.clear (juce::dontSendNotification);
    // the snap in the toolbar it follows, by name ("Main: Line"; round 170e: "Main (toolbar snap)" did not say
    // what it snaps to, and Busy Works could not tell it was a snap at all)
    box.addItem (mainText(), followId);
    box.addSeparator();

    for (int i = 0; i < (int) options().size(); ++i)
        box.addItem (tr (options()[(std::size_t) i].name), i + 2);

    box.setSelectedId (followId, juce::dontSendNotification);
}

void fillGlobalBox (juce::ComboBox& box)
{
    box.clear (juce::dontSendNotification);

    for (int i = 0; i < (int) options().size(); ++i)
        box.addItem (tr (options()[(std::size_t) i].name), i + 1);

    box.setSelectedId (EditorGlobals::get().getGridOption() + 1, juce::dontSendNotification);
}

const Option& resolve (const juce::ComboBox& editorBox)
{
    const auto id = editorBox.getSelectedId();
    const auto index = id <= followId ? EditorGlobals::get().getGridOption() : id - 2;
    return options()[(std::size_t) juce::jlimit (0, (int) options().size() - 1, index)];
}

juce::String describe (const Option& option)
{
    switch (option.kind)
    {
        case Kind::none: return tr ("free: notes and clips move by single ticks");
        case Kind::screen: return tr ("snaps to the grid lines drawn at this zoom (zoom in for a finer grid)");
        case Kind::nearest: return tr ("snaps to the nearest start or end of another note or clip (ghost notes too); elsewhere to the lines");
        case Kind::bar: return tr ("snaps to whole bars");
        case Kind::ticks: break;
    }
    return tr ("a fixed grid of {0}", { tr (option.name) });
}
} // namespace grid

// --- icon drop-down (round 170e) ---------------------------------------------------------------------

void IconComboBox::setIcon (Icon newIcon)
{
    if (icon != newIcon)
    {
        icon = newIcon;
        resized();
        repaint();
    }
}

void IconComboBox::setTextShown (bool on)
{
    if (textShown != on)
    {
        textShown = on;
        resized();
    }
}

juce::Rectangle<float> IconComboBox::iconArea() const
{
    if (icon == Icon::none)
        return {};
    const auto size = juce::jlimit (12.0f, 16.0f, (float) getHeight() - 8.0f);
    return { 7.0f, ((float) getHeight() - size) * 0.5f, size, size };
}

void IconComboBox::paint (juce::Graphics& g)
{
    juce::ComboBox::paint (g);
    if (icon == Icon::none)
        return;
    const auto lit = iconLit != nullptr && iconLit();
    const auto colour = ! isEnabled() ? theme::colour::textDisabled : lit ? theme::colour::accent : theme::colour::textSecondary;
    icons::draw (g, icon, iconArea(), colour);
}

void IconComboBox::resized()
{
    juce::ComboBox::resized();
    if (icon == Icon::none)
        return;
    // the text starts after the icon
    for (auto* child : getChildren())
        if (auto* label = dynamic_cast<juce::Label*> (child))
        {
            label->setVisible (textShown);
            const auto right = juce::roundToInt (iconArea().getRight()) + 1;
            if (label->getX() < right)
                label->setBounds (label->getBounds().withLeft (right));
        }
}

SnapBox::SnapBox (bool isEditor) : IconComboBox (isEditor ? Icon::magnet : Icon::none), editor (isEditor)
{
    setScrollWheelEnabled (true);
    if (editor)
    {
        // FL's editor snap is a magnet button (TEventEditForm.SnapBtn, "Snap to grid"): the magnet, lit while it snaps
        iconLit = [this] { return getSelectedId() > 0 && grid::resolve (*this).kind != grid::Kind::none; };
        watch.owner = this;
        EditorGlobals::get().addChangeListener (&watch);
    }
}

SnapBox::~SnapBox()
{
    if (editor)
        EditorGlobals::get().removeChangeListener (&watch);
}

void SnapBox::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // (JUCE's box hands every notch it doesn't use to its parent: issue #590 saw the Playlist's tracks scroll)
    if (isEnabled() && ! isPopupActive() && ! juce::approximatelyEqual (wheel.deltaY, 0.0f))
        juce::ComboBox::mouseWheelMove (e.getEventRelativeTo (this), wheel);
}

void SnapBox::showPopup()
{
    if (! offersGridLines)
        return juce::ComboBox::showPopup();
    // JUCE's own popup with one more item: the options as JUCE shows them (the shown one ticked), then the switch
    auto menu = *getRootMenu();
    const auto selected = getSelectedId();
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
        if (auto& item = it.getItem(); item.itemID != 0 && item.itemID == selected)
            item.isTicked = true;
    constexpr int gridLinesId = 0x7f59100; // (no snap option has an id near it)
    menu.addSeparator();
    menu.addItem (juce::PopupMenu::Item (tr ("Grid lines follow the snap value (LYNX)")).setID (gridLinesId).setTicked (gridsnap::followsSnap()));
    auto options = juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()).withMaximumNumColumns (1)
                       .withStandardItemHeight (getHeight());
    if (auto* label = dynamic_cast<juce::Label*> (getChildComponent (0)))
        options = getLookAndFeel().getOptionsForComboBoxPopupMenu (*this, *label);
    menu.setLookAndFeel (&getLookAndFeel()); // (as JUCE's own ComboBox::showPopup)
    menu.showMenuAsync (options, juce::ModalCallbackFunction::forComponent (+[] (int result, SnapBox* box) {
        if (box == nullptr)
            return;
        box->hidePopup();
        if (result == gridLinesId)
        {
            workflowextras::setExtra ("playlist.gridFollowsSnap", ! gridsnap::followsSnap());
            if (auto* parent = box->getParentComponent())
                parent->repaint();
        }
        else if (result != 0)
            box->setSelectedId (result);
    }, this));
}

void SnapBox::refreshMainText()
{
    if (! editor || getNumItems() == 0)
        return;
    // (round 190xw: read the pick first; JUCE's getSelectedId() is 0 once the label no longer matches the item's text)
    const auto following = getSelectedId() == grid::followId;
    changeItemText (grid::followId, grid::mainText());
    if (following) // the label shows the new name
        setSelectedId (grid::followId, juce::dontSendNotification);
    repaint();
}

ui::Hint SnapBox::hintAt (juce::Point<int>)
{
    ui::Hint h;
    h.text = getProperties().contains ("lynxHint") ? getProperties()["lynxHint"].toString() : getTooltip();
    h.hasMenu = true;

    if (getSelectedId() <= 0)
        return h;

    const auto followsMain = editor && getSelectedId() == grid::followId;
    const auto& option = followsMain ? grid::options()[(std::size_t) juce::jlimit (0, (int) grid::options().size() - 1,
                                                                                    EditorGlobals::get().getGridOption())]
                                     : editor ? grid::resolve (*this)
                                              : grid::options()[(std::size_t) juce::jlimit (0, (int) grid::options().size() - 1, getSelectedId() - 1)];
    const auto what = followsMain ? tr ("Main: follows the toolbar snap, now {0}", { tr (option.name) }) + " - " + grid::describe (option)
                                  : tr (option.name) + ": " + grid::describe (option);
    h.text = h.text.isEmpty() ? what : what + "  |  " + h.text;
    h.value = grid::shortName (tr (option.name));
    return h;
}

EditorGlobals& EditorGlobals::get()
{
    static EditorGlobals globals;
    return globals;
}

void EditorGlobals::setGridOption (int option)
{
    option = juce::jlimit (0, (int) grid::options().size() - 1, option);

    if (option != gridOption)
    {
        if (gridOption != grid::noneOption)
            lastGridOption = gridOption;
        gridOption = option;
        sendChangeMessage();
    }
}

void EditorGlobals::toggleGrid()
{
    setGridOption (gridOption == grid::noneOption ? lastGridOption : grid::noneOption);
    // FL does the same (Backspace in the Playlist toggles the toolbar snap to "(none)", r168s f05), but the only sign is
    // the toolbar box: issue #32 #3 read it as "snap stops working until relaunch". Say it in the hint bar too.
    ui::Hint h;
    h.text = gridOption == grid::noneOption ? tr ("Snap off: notes and clips move freely. [Backspace] turns snap back on")
                                            : tr ("Snap on: {0}. [Backspace] turns it off", { tr (grid::options()[(std::size_t) gridOption].name) });
    ui::postHint (h, 3000);
}

void EditorGlobals::setDefaultNoteLength (std::int64_t ticks)
{
    if (ticks != defaultNoteLength)
    {
        defaultNoteLength = juce::jmax<std::int64_t> (0, ticks);
        sendChangeMessage();
    }
}

void EditorGlobals::setFollowing (bool pianoRoll, bool on, bool save)
{
    auto& flag = pianoRoll ? followPianoRoll : followPlaylist;
    // (round 190im, R15: a Follow click while it is paused resumes it, as Live's; it stays on)
    if (const auto view = pianoRoll ? FollowView::pianoRoll : FollowView::playlist; isFollowPaused (view))
    {
        resumeFollow (view);
        if (! on && flag)
        {
            sendChangeMessage();
            return;
        }
    }

    if (flag != on)
    {
        flag = on;
        sendChangeMessage();
        if (save && onOptionsChanged)
            onOptionsChanged();
    }
}

void EditorGlobals::setFollowingView (FollowView v, bool on, bool save)
{
    if (v == FollowView::playlist || v == FollowView::pianoRoll)
        return setFollowing (v == FollowView::pianoRoll, on, save);
    auto& flag = v == FollowView::channelRack ? followRack : followAudioEditor;
    if (isFollowPaused (v))
    {
        resumeFollow (v);
        if (! on && flag)
        {
            sendChangeMessage();
            return;
        }
    }
    if (flag != on)
    {
        flag = on;
        sendChangeMessage();
        if (save && onOptionsChanged)
            onOptionsChanged();
    }
}

GlobalGridBox::GlobalGridBox() : SnapBox (false)
{
    grid::fillGlobalBox (*this);
    setTooltip (tr ("Global grid: used by the Piano Roll and Playlist when their grid follows it. Backspace turns it off and on; "
                    "right-click sets the length of new notes"));
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    onChange = [this] {
        if (getSelectedId() > 0)
            EditorGlobals::get().setGridOption (getSelectedId() - 1);
    };
    EditorGlobals::get().addChangeListener (this);
}

GlobalGridBox::~GlobalGridBox()
{
    EditorGlobals::get().removeChangeListener (this);
}

void GlobalGridBox::mouseDown (const juce::MouseEvent& e)
{
    if (flmods::popup (e.mods))
    {
        showDefaultLengthMenu (this);
        return;
    }

    juce::ComboBox::mouseDown (e);
}

void GlobalGridBox::showDefaultLengthMenu (juce::Component* target)
{
    struct Length
    {
        const char* name;
        std::int64_t ticks;
    };
    static const Length lengths[] = {
        { TR_NOOP ("Last clicked note"), 0 }, { TR_NOOP ("1/4 step"), ticksPerStep / 4 }, { TR_NOOP ("1/2 step"), ticksPerStep / 2 },
        { TR_NOOP ("Step"), ticksPerStep },   { TR_NOOP ("1/2 beat"), ppq / 2 },          { TR_NOOP ("Beat"), ppq },
        { TR_NOOP ("2 beats"), 2 * ppq },     { TR_NOOP ("Bar"), 4 * ppq },
    };

    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Default note length"));
    const auto current = EditorGlobals::get().getDefaultNoteLength();

    for (const auto& l : lengths)
        menu.addItem (tr (l.name), true, current == l.ticks, [ticks = l.ticks] { EditorGlobals::get().setDefaultNoteLength (ticks); });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void GlobalGridBox::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSelectedId (EditorGlobals::get().getGridOption() + 1, juce::dontSendNotification);
}

// --- overview strip ------------------------------------------------------------------------

OverviewBar::OverviewBar()
{
    setOpaque (true);
    ui::setHint (*this, tr ("Overview: [LMB] drag the window to scroll, drag its edges to zoom, drag elsewhere to jump there  "
                            "[2xLMB] show everything"));
}

void OverviewBar::setRange (double newTotal, double newStart, double newLength)
{
    newTotal = juce::jmax (1.0, newTotal);

    if (newTotal != total || newStart != start || newLength != length)
    {
        total = newTotal;
        start = newStart;
        length = newLength;
        positionX = positionXFor (position); // (round 190im: the line moves with the scale)
        repaint();
    }
}

int OverviewBar::positionXFor (double units) const
{
    return units < 0.0 || total <= 0.0 ? -1 : (int) std::floor (units / total * (double) getWidth());
}

void OverviewBar::setPosition (double units)
{
    position = units;
    const auto x = positionXFor (units);
    if (x == positionX)
        return;
    // the line and the trail left of it (a few pixels), old and new
    const auto strip = [this] (int at) { return juce::Rectangle<int> (at - 6, 0, 8, getHeight()); };
    if (positionX >= 0)
        repaint (strip (positionX));
    if (x >= 0)
        repaint (strip (x));
    positionX = x;
}

juce::Rectangle<float> OverviewBar::windowArea() const
{
    const auto w = (double) getWidth();
    const auto x0 = (float) (start / total * w), x1 = (float) ((start + length) / total * w);
    return { x0, 0.0f, juce::jmax (3.0f, x1 - x0), (float) getHeight() - 1.0f };
}

gesture::OverviewGrab OverviewBar::grabAt (int x) const
{
    return gesture::overviewGrabAt (x, getWidth(), total, { start, length });
}

void OverviewBar::updateCursor (gesture::OverviewGrab g)
{
    using G = gesture::OverviewGrab;
    setMouseCursor (g == G::left || g == G::right ? juce::MouseCursor::LeftRightResizeCursor
                    : g == G::move               ? juce::MouseCursor::DraggingHandCursor
                                                 : juce::MouseCursor::PointingHandCursor);

    if (g != hoverGrab)
    {
        hoverGrab = g;
        repaint();
    }
}

void OverviewBar::paint (juce::Graphics& g)
{
    using namespace theme::colour;
    const auto area = getLocalBounds().toFloat();
    g.fillAll (bg0);

    if (paintContent)
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (getLocalBounds().withTrimmedBottom (1));
        paintContent (g, area.withTrimmedBottom (1.0f), total);
    }

    // outside the window: dimmed; the window: a light frame, its edges lit while hovered or dragged
    const auto win = windowArea();
    g.setColour (bg0.withAlpha (0.5f));
    g.fillRect (area.withRight (win.getX()));
    g.fillRect (area.withLeft (win.getRight()));
    g.setColour (textPrimary.withAlpha (hoverGrab == gesture::OverviewGrab::move || dragging ? 0.08f : 0.04f));
    g.fillRect (win);
    g.setColour (textSecondary.withAlpha (0.55f));
    g.drawRect (win, 1.0f);

    const auto lit = dragging ? grab : hoverGrab;
    g.setColour (accent);
    if (lit == gesture::OverviewGrab::left)
        g.fillRect (win.withWidth (2.0f));
    if (lit == gesture::OverviewGrab::right)
        g.fillRect (win.withLeft (win.getRight() - 2.0f));

    g.setColour (border);
    g.fillRect (area.withTop (area.getBottom() - 1.0f));

    // round 190im (R5, DC-6): the song position while playing — FL draws a 1 px line with a short glow behind it
    // (shots/fl-overview-stopped-vs-playing.png: ≈4 px fading in); LYNX's playhead colour (decision PL1), the glow only
    // with Animations on
    if (const auto px = positionXFor (position); px >= 0)
    {
        const auto x = (float) px;
        if (ui::motion::enabled())
        {
            g.setGradientFill (juce::ColourGradient (playhead.withAlpha (0.0f), x - 4.0f, 0.0f, playhead.withAlpha (0.45f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 4.0f, 0.0f, 4.0f, area.getHeight() - 1.0f));
        }
        g.setColour (playhead);
        g.fillRect (juce::Rectangle<float> (x, 0.0f, 1.0f, area.getHeight() - 1.0f));
    }
}

void OverviewBar::mouseMove (const juce::MouseEvent& e)
{
    updateCursor (grabAt (e.x));
}

void OverviewBar::mouseExit (const juce::MouseEvent&)
{
    if (! dragging && hoverGrab != gesture::OverviewGrab::none)
    {
        hoverGrab = gesture::OverviewGrab::none;
        repaint();
    }
}

void OverviewBar::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown())
        return;

    grab = grabAt (e.x);
    grabFrom = { start, length };
    dragging = true;
    // round 190uo (issue #383): outside the window the press waits to become a drag (a click meant for the ruler just
    // under the strip moved the whole view); FL 2026 does not jump on a click either
    jumpPending = grab == gesture::OverviewGrab::none;

    repaint();
}

void OverviewBar::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    if (jumpPending) // jump: once a drag, centre the window on the press, then drag it
    {
        if (! gesture::overviewPressBecomesDrag (e.getDistanceFromDragStartX(), e.getDistanceFromDragStartY()))
            return;
        jumpPending = false;
        grabFrom = gesture::overviewCentredOn (e.getMouseDownX() / juce::jmax (1.0, (double) getWidth()) * total, grabFrom, total);
    }

    const auto w = gesture::overviewDrag (grab, grabFrom, e.getDistanceFromDragStartX(), getWidth(), total, minLength);

    if (onChange)
        onChange (w.start, w.length);
}

void OverviewBar::mouseUp (const juce::MouseEvent& e)
{
    dragging = false;
    jumpPending = false;
    grab = gesture::OverviewGrab::none;
    updateCursor (grabAt (e.x));
    repaint();
}

void OverviewBar::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onShowAll)
        onShowAll();
}

// --- Note inspector ------------------------------------------------------------------------

namespace
{
class NoteInspector final : public juce::Component
{
public:
    NoteInspector (AudioEngine& e, std::vector<int> i, int f)
        : engine (e), indices (std::move (i)), focus (f)
    {
        const auto& song = engine.getSong();
        patternIndex = song.currentPattern;
        const auto& notes = song.patterns[(std::size_t) patternIndex].notes;

        for (auto index : indices)
            originals.push_back (notes[(std::size_t) index]);

        if (std::find (indices.begin(), indices.end(), focus) == indices.end())
            focus = indices.front();

        shown = notes[(std::size_t) focus];

        title.setText (indices.size() > 1 ? tr ("Note inspector: {0} notes", { juce::String ((int) indices.size()) }) : tr ("Note inspector"),
                       juce::dontSendNotification);
        title.setFont (theme::font (theme::type::title, true));
        title.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        addAndMakeVisible (title);

        addRow (velocity, TR_NOOP ("Velocity"), 0.0, 100.0, "%");
        addRow (pan, TR_NOOP ("Pan"), -100.0, 100.0, "");
        addRow (release, TR_NOOP ("Release"), 0.0, 100.0, "%");
        addRow (finePitch, TR_NOOP ("Fine pitch"), -(double) finepitch::maxCents, (double) finepitch::maxCents, " ct"); // (FL's ±1200, issue #540)
        addRow (modX, TR_NOOP ("Mod X"), 0.0, 100.0, "%");
        addRow (modY, TR_NOOP ("Mod Y"), 0.0, 100.0, "%");
        // FL's Note properties' REPEAT (issue #208, core/NoteRepeat.h): the note struck again at one of FL's rates
        addRow (repeat, TR_NOOP ("Repeat"), 0.0, (double) noterepeat::rateCount, "");
        repeat.slider.textFromValueFunction = [] (double v) {
            auto text = tr (juce::String (noterepeat::rateName (juce::roundToInt (v))));
            for (const char* word : { TR_NOOP ("dotted"), TR_NOOP ("triplet"), TR_NOOP ("Beat"), TR_NOOP ("Half step"), TR_NOOP ("Quarter step") })
                text = text.replace (word, tr (word));
            return text.replace ("(Step)", "(" + tr ("Step") + ")");
        };
        repeat.slider.setTextBoxStyle (juce::Slider::TextBoxRight, true, 110, 20);
        // FL's Note properties also have the colour group (its "Color group / MIDI channel" button, 1..16; round 168g)
        addRow (colour, TR_NOOP ("Color group"), 1.0, (double) noteColourCount, "");
        // Live 12's note Chance and Velocity Range (round 187c, LYNX additions)
        addRow (chance, TR_NOOP ("Chance"), 0.0, 100.0, "%");
        addRow (velocityRange, TR_NOOP ("Vel. range"), -100.0, 100.0, "%");
        // round 190pm (research190oe P19): ratchets, their velocity bend and the Condition (LYNX additions)
        addRow (ratchets, TR_NOOP ("Ratchets"), 1.0, (double) noterepeat::maxRatchets, "");
        ratchets.slider.textFromValueFunction = [] (double v) {
            const auto n = juce::roundToInt (v);
            return n <= 1 ? tr ("None") : tr ("{0} strikes", { juce::String (n) });
        };
        ratchets.slider.setTextBoxStyle (juce::Slider::TextBoxRight, true, 110, 20);
        ratchets.slider.setTooltip (tr ("Strikes the note this many times in even parts of its length (LYNX; FL's Repeat wins when set)"));
        addRow (ratchetVelocity, TR_NOOP ("Ratchet vel."), -100.0, 100.0, "%");
        ratchetVelocity.slider.setTooltip (tr ("The last strike's velocity change, the strikes between in a line (LYNX)"));
        addRow (condition, TR_NOOP ("Condition"), 0.0, (double) (noteconditions::presetCount - 1), "");
        condition.slider.textFromValueFunction = [this] (double v) {
            if (juce::roundToInt (v) == 0 && cycle.editor.getText().isNotEmpty()) // (a cycle of its own, e.g. 2+4:4)
                return cycle.editor.getText();
            Note n;
            noteconditions::apply (n, noteconditions::preset (juce::roundToInt (v)));
            return PianoRollComponent::conditionText (n);
        };
        condition.slider.setTextBoxStyle (juce::Slider::TextBoxRight, true, 110, 20);
        condition.slider.setTooltip (tr ("The loop passes the note plays on: first pass, not first, with Fill, or pass A of every B (LYNX)"));
        cycle.label.setText (tr ("Cycle passes"), juce::dontSendNotification);
        cycle.label.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        cycle.label.setFont (theme::font (theme::type::small));
        cycle.editor.setFont (theme::monoFont (theme::type::body));
        cycle.editor.setTooltip (tr ("The passes of a cycle the note plays on, e.g. 2:4 or 2+4:4 (empty: every pass)"));
        cycle.editor.onTextChange = [this] {
            cycle.touched = true;
            condition.slider.updateText();
        };
        condition.slider.onValueChange = [this] {
            condition.touched = true;
            Note n;
            noteconditions::apply (n, noteconditions::preset (juce::roundToInt (condition.slider.getValue())));
            cycle.editor.setText (juce::String (noteconditions::cycleText (n.cycle, n.cycleMask)), juce::dontSendNotification);
            cycle.touched = false;
        };
        addAndMakeVisible (cycle.label);
        addAndMakeVisible (cycle.editor);
        chance.slider.setTooltip (tr ("How likely the note is to play each time it comes round (LYNX; Live's note Chance)"));
        velocityRange.slider.setTooltip (tr ("Each time it plays, the velocity is drawn between the note's velocity and velocity + this range (LYNX)"));
        release.slider.setTooltip (tr ("Release velocity: sent with the note's end to the instruments that use it (plugins, Patcher)"));
        modX.slider.setTooltip (tr ("Free modulation value (kept with the note; not routed yet)"));
        modY.slider.setTooltip (modX.slider.getTooltip());

        for (auto* t : { &slide, &porta })
        {
            t->setColour (juce::ToggleButton::tickColourId, theme::colour::accent);
            t->onClick = [this, t] { (t == &slide ? slideTouched : portaTouched) = true; };
            addAndMakeVisible (*t);
        }
        slide.setButtonText (tr ("Slide"));
        porta.setButtonText (tr ("Porta"));
        // issue #531 (round 191j, core/NoLength.h setInfinite): FL's "Infinite" duration (its Duration wheel at 0, also typed
        // here as 0 or "Infinite" in Length) as a button of its own, as asked: the note gets no length
        infinite.setButtonText (tr ("Infinite"));
        infinite.setTooltip (tr ("A note of no length, as FL Studio's \"Infinite\" duration (Duration at 0): it has no end of its own, like a Channel rack step. Good for slide and porta notes"));
        infinite.setColour (juce::ToggleButton::tickColourId, theme::colour::accent);
        infinite.onClick = [this] {
            infiniteTouched = true;
            if (single) // (the Length row follows the button)
            {
                length.editor.setText (infinite.getToggleState() ? tr ("Infinite")
                                                                 : juce::String (noteedit::formatTime (nolength::is (shown) ? (std::int64_t) ticksPerStep : shown.length, engine.getSong().meter(), true)),
                                       juce::dontSendNotification);
                length.touched = true;
            }
        };
        addAndMakeVisible (infinite);

        single = indices.size() == 1;
        for (auto* row : { &time, &length })
        {
            row->label.setColour (juce::Label::textColourId, theme::colour::textSecondary);
            row->label.setFont (theme::font (theme::type::small));
            row->editor.setFont (theme::monoFont (theme::type::body));
            row->editor.setJustification (juce::Justification::centredLeft);
            row->editor.onTextChange = [row] { row->touched = true; };
            addChildComponent (row->label);
            addChildComponent (row->editor);
            row->label.setVisible (single);
            row->editor.setVisible (single);
        }
        time.label.setText (tr ("Time (bar:step:tick)"), juce::dontSendNotification);
        length.label.setText (tr ("Length (bars:steps:ticks)"), juce::dontSendNotification);
        length.editor.setComponentID ("noteInspector.length"); // (issue #531: found by --selftest "round191j")
        infinite.setComponentID ("noteInspector.infinite");

        applyButton.setButtonText (tr ("Apply"));
        revertButton.setButtonText (tr ("Revert"));
        applyButton.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        applyButton.onClick = [this] { apply(); };
        applyButton.setComponentID ("noteInspector.apply");
        revertButton.onClick = [this] { load(); };
        // FL's Reset (TPRNotePropForm ResetBtn): the levels back to their defaults (FL's wheel defaults VEL 100/128,
        // PAN / REL 64, MOD 128, PITCH 120 = LYNX's note defaults)
        resetButton.setButtonText (tr ("Reset"));
        resetButton.onClick = [this] { resetLevels(); };
        addAndMakeVisible (applyButton);
        addAndMakeVisible (revertButton);
        addAndMakeVisible (resetButton);

        load();
        for (auto* row : { &repeat, &ratchets, &condition }) // (round 190pm: their words, also for a value load() didn't change)
            row->slider.updateText();
        setSize (320, 34 + 14 * rowHeight + rowHeight + (single ? 2 * rowHeight : 0) + 44);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg3);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12, 8);
        title.setBounds (area.removeFromTop (26));

        for (auto* row : { &velocity, &pan, &release, &finePitch, &modX, &modY, &repeat, &colour, &chance, &velocityRange, &ratchets, &ratchetVelocity, &condition })
        {
            auto r = area.removeFromTop (rowHeight);
            row->label.setBounds (r.removeFromLeft (80));
            row->slider.setBounds (r);
        }
        {
            auto r = area.removeFromTop (rowHeight);
            cycle.label.setBounds (r.removeFromLeft (110));
            cycle.editor.setBounds (r.reduced (0, 2));
        }

        auto toggles = area.removeFromTop (rowHeight);
        const auto third = toggles.getWidth() / 3;
        slide.setBounds (toggles.removeFromLeft (third));
        porta.setBounds (toggles.removeFromLeft (third));
        infinite.setBounds (toggles); // (issue #531)

        if (single)
            for (auto* row : { &time, &length })
            {
                auto r = area.removeFromTop (rowHeight);
                row->label.setBounds (r.removeFromLeft (160));
                row->editor.setBounds (r.reduced (0, 2));
            }

        auto buttons = area.removeFromBottom (30);
        applyButton.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        revertButton.setBounds (buttons.removeFromRight (90));
        resetButton.setBounds (buttons.removeFromLeft (80));
    }

    void resetLevels()
    {
        const Note defaults;
        const auto set = [] (SliderRow& row, double v) {
            row.slider.setValue (v, juce::dontSendNotification);
            row.touched = true;
        };
        set (velocity, std::round (defaults.velocity * 100.0f));
        set (pan, 0.0);
        set (release, std::round (defaults.release * 100.0f));
        set (finePitch, 0.0);
        set (modX, std::round (defaults.modX * 100.0f));
        set (modY, std::round (defaults.modY * 100.0f));
        set (chance, 100.0);
        set (velocityRange, 0.0);
        set (repeat, 0.0);
        set (ratchets, 1.0);
        set (ratchetVelocity, 0.0);
        set (condition, 0.0);
        cycle.editor.setText ({}, juce::dontSendNotification);
        cycle.touched = true;
    }

private:
    static constexpr int rowHeight = 26;

    struct SliderRow
    {
        juce::Label label;
        juce::Slider slider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        bool touched = false;
    };

    struct TextRow
    {
        juce::Label label;
        juce::TextEditor editor;
        bool touched = false;
    };

    void addRow (SliderRow& row, const char* name, double min, double max, const juce::String& suffix)
    {
        row.label.setText (tr (name), juce::dontSendNotification);
        row.label.setFont (theme::font (theme::type::small));
        row.label.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        row.slider.setRange (min, max, 1.0);
        row.slider.setTextValueSuffix (suffix);
        row.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
        row.slider.setColour (juce::Slider::trackColourId, theme::colour::accent);
        row.slider.onValueChange = [&row] { row.touched = true; };
        addAndMakeVisible (row.label);
        addAndMakeVisible (row.slider);
    }

    void load()
    {
        const auto set = [] (SliderRow& row, double v) {
            row.slider.setValue (v, juce::dontSendNotification);
            row.touched = false;
        };
        set (velocity, std::round (shown.velocity * 100.0f));
        set (pan, std::round (shown.pan * 100.0f));
        set (release, std::round (shown.release * 100.0f));
        set (finePitch, std::round (shown.finePitch));
        set (modX, std::round (shown.modX * 100.0f));
        set (modY, std::round (shown.modY * 100.0f));
        set (repeat, (double) shown.repeat);
        set (colour, (double) (shown.colour + 1));
        set (chance, std::round (shown.chance * 100.0f));
        set (velocityRange, std::round (shown.velocityRange * 100.0f));
        set (ratchets, (double) juce::jlimit (1, noterepeat::maxRatchets, shown.ratchets));
        set (ratchetVelocity, std::round (shown.ratchetVelocity * 100.0f));
        set (condition, (double) juce::jmax (0, noteconditions::presetOf (shown)));
        cycle.editor.setText (juce::String (noteconditions::cycleText (shown.cycle, shown.cycleMask)), juce::dontSendNotification);
        cycle.touched = false;
        cycle.editor.setColour (juce::TextEditor::outlineColourId, theme::colour::borderStrong);
        slide.setToggleState (shown.slide, juce::dontSendNotification);
        porta.setToggleState (shown.porta, juce::dontSendNotification);
        slideTouched = portaTouched = false;
        infinite.setToggleState (nolength::is (shown), juce::dontSendNotification); // (issue #531: FL's Duration "Infinite")
        infiniteTouched = false;
        const auto bpb = engine.getSong().meter();
        time.editor.setText (metergrid::formatPosition (timeMarkers(), bpb, shown.start), juce::dontSendNotification);
        length.editor.setText (nolength::is (shown) ? tr ("Infinite") : juce::String (noteedit::formatTime (shown.length, bpb, true)), juce::dontSendNotification);
        time.touched = length.touched = false;
        time.editor.setColour (juce::TextEditor::outlineColourId, theme::colour::borderStrong);
        length.editor.setColour (juce::TextEditor::outlineColourId, theme::colour::borderStrong);
    }

    // (issue #504, round 193d: the bars of the pattern's own signatures)
    const std::vector<Marker>& timeMarkers() const { return engine.getSong().patterns[(std::size_t) patternIndex].markers; }

    void apply()
    {
        const auto bpb = engine.getSong().meter();
        std::int64_t start = shown.start, len = shown.length;
        auto ok = true;

        if (single && time.touched && ! metergrid::parsePosition (time.editor.getText().toStdString(), timeMarkers(), bpb, start))
        {
            time.editor.setColour (juce::TextEditor::outlineColourId, theme::colour::warning);
            ok = false;
        }

        // issue #531: "Infinite" (or a length of 0, FL's Duration wheel at 0) makes a note of no length
        auto makeInfinite = ! single && infiniteTouched && infinite.getToggleState();
        auto makeFinite = ! single && infiniteTouched && ! infinite.getToggleState();
        if (single && length.touched)
        {
            const auto typed = length.editor.getText().trim();
            if (typed.equalsIgnoreCase ("Infinite") || typed.equalsIgnoreCase (tr ("Infinite")))
                makeInfinite = true;
            else if (! noteedit::parseTime (typed.toStdString(), bpb, len, true) || len < 0)
            {
                length.editor.setColour (juce::TextEditor::outlineColourId, theme::colour::warning);
                ok = false;
            }
            else
                makeInfinite = len == 0;
        }

        std::uint8_t cycleLength = 0;
        std::uint16_t cycleMask = 0;
        if (cycle.touched && ! noteconditions::parseCycle (cycle.editor.getText().toStdString(), cycleLength, cycleMask))
        {
            cycle.editor.setColour (juce::TextEditor::outlineColourId, theme::colour::warning);
            ok = false;
        }

        if (! ok)
        {
            repaint();
            return;
        }

        // only what was changed is written, so notes with different values keep theirs; FL: "piano roll note
        // properties edit" (round 190td, capture B5)
        engine.editSong (undonames::Action::noteProperties, [&] (Song& s) {
            if (patternIndex >= (int) s.patterns.size())
                return;

            auto& notes = s.patterns[(std::size_t) patternIndex].notes;

            for (std::size_t k = 0; k < indices.size(); ++k)
            {
                const auto i = indices[k];

                if (i >= (int) notes.size() || notes[(std::size_t) i].start != originals[k].start || notes[(std::size_t) i].key != originals[k].key)
                    continue; // the pattern changed under the inspector

                auto& n = notes[(std::size_t) i];
                if (velocity.touched) n.velocity = (float) velocity.slider.getValue() / 100.0f;
                if (pan.touched) n.pan = (float) pan.slider.getValue() / 100.0f;
                if (release.touched) n.release = (float) release.slider.getValue() / 100.0f;
                if (finePitch.touched) n.finePitch = (float) finePitch.slider.getValue();
                if (modX.touched) n.modX = (float) modX.slider.getValue() / 100.0f;
                if (modY.touched) n.modY = (float) modY.slider.getValue() / 100.0f;
                if (repeat.touched) n.repeat = juce::jlimit (0, noterepeat::rateCount, (int) repeat.slider.getValue());
                if (colour.touched) n.colour = juce::jlimit (0, noteColourCount - 1, (int) colour.slider.getValue() - 1);
                if (chance.touched) n.chance = (float) chance.slider.getValue() / 100.0f;
                if (velocityRange.touched) n.velocityRange = (float) velocityRange.slider.getValue() / 100.0f;
                if (ratchets.touched) n.ratchets = juce::roundToInt (ratchets.slider.getValue()) > 1 ? juce::roundToInt (ratchets.slider.getValue()) : 0;
                if (ratchetVelocity.touched) n.ratchetVelocity = (float) ratchetVelocity.slider.getValue() / 100.0f;
                if (condition.touched) noteconditions::apply (n, noteconditions::preset (juce::roundToInt (condition.slider.getValue())));
                if (cycle.touched)
                {
                    n.cycle = cycleLength;
                    n.cycleMask = cycleLength > 1 ? cycleMask : 0;
                }
                const auto wasInfinite = nolength::is (n); // (issue #531: a note of no length stays one when only Slide changes)
                if (slideTouched) n.slide = slide.getToggleState();
                if (portaTouched) n.porta = porta.getToggleState();
                auto finite = makeFinite;
                if (single)
                {
                    n.start = start;
                    if (length.touched && ! makeInfinite) // a length typed (or the Infinite button switched off): an ordinary note
                    {
                        n.length = len;
                        n.held = false;
                        finite = true;
                    }
                }
                if (finite)
                    nolength::setInfinite (n, false);
                else if (makeInfinite || wasInfinite) // (issue #531; a slide switched on or off: its no-length form, core/StepSlide.h)
                {
                    n.held = false;
                    nolength::make (n);
                }
            }

            if (chance.touched) // a probability group has one Chance (round 187c)
                notetools::spreadGroupChance (s.patterns[(std::size_t) patternIndex], indices);
            if (single)
                s.patterns[(std::size_t) patternIndex].sortNotes();
        });

        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
    }

    AudioEngine& engine;
    std::vector<int> indices;
    std::vector<Note> originals;
    int focus = 0, patternIndex = 0;
    Note shown;
    bool single = false, slideTouched = false, portaTouched = false, infiniteTouched = false;
    juce::Label title;
    SliderRow velocity, pan, release, finePitch, modX, modY, repeat, colour, chance, velocityRange, ratchets, ratchetVelocity, condition;
    juce::ToggleButton slide, porta, infinite; // (issue #531: infinite = FL's "Infinite" duration, a note of no length)
    TextRow time, length, cycle;
    juce::TextButton applyButton, revertButton, resetButton;
};
} // namespace

std::unique_ptr<juce::Component> makeNoteInspector (AudioEngine& engine, std::vector<int> indices, int focus)
{
    const auto& song = engine.getSong();
    const auto count = (int) song.activePattern().notes.size();
    indices.erase (std::remove_if (indices.begin(), indices.end(), [count] (int i) { return i < 0 || i >= count; }), indices.end());

    if (indices.empty())
        return nullptr;

    return std::make_unique<NoteInspector> (engine, std::move (indices), focus);
}

void showNoteInspector (AudioEngine& engine, std::vector<int> indices, int focus, juce::Rectangle<int> screenArea)
{
    if (auto content = makeNoteInspector (engine, std::move (indices), focus))
        juce::CallOutBox::launchAsynchronously (std::move (content), screenArea, nullptr);
}
} // namespace lynx
