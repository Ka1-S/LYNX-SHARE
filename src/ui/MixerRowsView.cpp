#include "ui/MixerRowsView.h"
#include "engine/SafeText.h"

#include "core/KnobWheel.h" // (issue #457)
#include "core/ProjectContents.h"
#include "core/SessionMixer.h"
#include "engine/AudioEngine.h"
#include "ui/FlMods.h"
#include "ui/I18n.h"
#include "ui/PlaylistComponent.h"
#include "ui/ShotShowing.h"
#include "ui/Theme.h"
#include "ui/ValueControl.h" // (issue #457: wheelTurnsKnobs)
#include "ui/WideMeterPaint.h"
#include "ui/WorkflowExtras.h"

namespace lynx
{
MixerRowsView::MixerRowsView (AudioEngine& e, PlaylistComponent& p) : engine (e), playlist (p)
{
    setOpaque (true);
    refresh();
}

int MixerRowsView::contentHeight() const
{
    return dividerHeight + (int) rows.size() * rowHeight();
}

juce::Rectangle<int> MixerRowsView::dividerArea() const
{
    return mixerrows::atTop ? juce::Rectangle<int> (0, sectionHeight() - dividerHeight, getWidth(), dividerHeight) : juce::Rectangle<int> (0, 0, getWidth(), dividerHeight);
}

// issue #410 (round 190vm): unpinned, the section scrolls with the tracks; the Playlist gives this view the part in view
// (its bounds) and how far the section's top lies above it (the offset): drawing and the mouse work in the section's own
// coordinates
void MixerRowsView::setSection (int height, int contentOffset)
{
    if (height == section && contentOffset == offset)
        return;
    section = height;
    offset = contentOffset;
    repaint();
}

int MixerRowsView::rowsTop() const { return mixerrows::atTop ? 0 : dividerHeight; }

void MixerRowsView::refresh()
{
    auto now = mixerrows::shownRows (engine.getSong());
    if (now != rows)
    {
        rows = std::move (now);
        for (auto it = peakMax.begin(); it != peakMax.end();)
            it = std::find (rows.begin(), rows.end(), it->first) == rows.end() ? peakMax.erase (it) : std::next (it);
    }
    repaint();
}

// the rows share what the section has: 48 px each when they fit, down to 24
juce::Rectangle<int> MixerRowsView::rowArea (int r) const
{
    const auto n = juce::jmax (1, (int) rows.size());
    const auto h = juce::jlimit (juce::jmin (24, rowHeight()), rowHeight(), (sectionHeight() - dividerHeight) / n);
    return { 0, rowsTop() + r * h, getWidth(), h };
}

std::pair<int, int> MixerRowsView::slotDropAt (juce::Point<int> local) const
{
    const auto r = rowAt (local.y);
    return { r >= 0 && r < (int) rows.size() ? rows[(std::size_t) r] : -1, -1 };
}

void MixerRowsView::slotDropped (const slotdrag::Payload& payload, juce::Point<int> local)
{
    const auto insert = slotDropAt (local).first;
    if (insert >= 0 && slotdrag::apply (payload, insert, -1).index >= 0 && onSelectInsert != nullptr)
        onSelectInsert (insert);
}

int MixerRowsView::rowAt (int y) const
{
    for (int r = 0; r < (int) rows.size(); ++r)
        if (rowArea (r).contains (0, y))
            return r;
    return -1;
}

// The header sits in the Playlist's track header column (its x and width), the meter at the column's right edge as on
// the track headers; the name on the first line, M S and the volume's value on the second, the fader under them.
juce::Rectangle<int> MixerRowsView::meterArea (int r) const
{
    const auto row = rowArea (r);
    return { playlist.headerWidth - widemeter::width, row.getY() + 1, widemeter::width - 1, row.getHeight() - 3 };
}

juce::Rectangle<int> MixerRowsView::muteButton (int r) const
{
    const auto row = rowArea (r);
    return { 6, row.getY() + juce::jmin (19, row.getHeight() / 2), 14, 13 };
}

juce::Rectangle<int> MixerRowsView::soloButton (int r) const
{
    if (r < 0 || r >= (int) rows.size() || rows[(std::size_t) r] == 0) // (the Master has no solo)
        return {};
    return muteButton (r).translated (16, 0);
}

juce::Rectangle<int> MixerRowsView::faderArea (int r) const
{
    const auto row = rowArea (r);
    if (row.getHeight() < 40)
        return {};
    return { 6, row.getBottom() - 10, juce::jmax (10, playlist.headerWidth - widemeter::width - 10), 5 };
}

float MixerRowsView::levelsOf (int insert, int side, bool peak) const
{
    const auto found = playlist.headerLevels.find (insert);
    if (found == playlist.headerLevels.end())
        return 0.0f;
    return peak ? found->second[(std::size_t) side].peak : found->second[(std::size_t) side].level;
}

void MixerRowsView::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto& song = engine.getSong();
    g.fillAll (colour::bg1);
    // the divider (as the Pattern Blocks section's): a grip in the middle
    g.setOrigin (0, -offset); // (issue #410: unpinned, the part of the section in view)
    const auto divider = dividerArea(); // (issue #410: under the rows at the top of the Playlist)
    g.setColour (colour::bg3);
    g.fillRect (divider);
    g.setColour (colour::textSecondary.withAlpha (0.6f));
    g.fillRect (getWidth() / 2 - 14, divider.getY() + 1, 28, 1);
    g.fillRect (getWidth() / 2 - 14, divider.getY() + 3, 28, 1);

    const auto gridX = playlist.headerWidth;
    const auto right = getWidth() - playlist.scrollBarSize;
    for (int r = 0; r < (int) rows.size(); ++r)
    {
        const auto insert = rows[(std::size_t) r];
        if (insert < 0 || insert >= (int) song.mixer.size())
            continue;
        const auto& m = song.mixer[(std::size_t) insert];
        const auto row = rowArea (r);
        if (! g.clipRegionIntersects (row))
            continue;
        // the lane: the bars of the arrangement, as faint lines
        g.setColour (colour::bg2);
        g.fillRect (gridX, row.getY(), right - gridX, row.getHeight() - 1);
        g.setColour (colour::gridBar.withMultipliedAlpha (0.7f));
        const auto from = (std::int64_t) juce::jmax (0.0, playlist.xToTick (gridX)), to = (std::int64_t) playlist.xToTick (right) + 1;
        const auto barPixels = (double) song.barTicks() * playlist.pixelsPerTick;
        const auto every = barPixels < 12.0 ? 4 : 1;
        for (const auto& b : song.barsBetween (from, to))
            if ((b.number - 1) % every == 0)
                g.fillRect ((int) playlist.tickToX ((double) b.tick), row.getY(), 1, row.getHeight() - 1);
        g.setColour (colour::bg0);
        g.fillRect (0, row.getBottom() - 1, right, 1);

        // the header plate
        const auto plate = juce::Rectangle<int> (0, row.getY(), gridX - widemeter::width, row.getHeight() - 1);
        g.setColour (colour::bg3);
        g.fillRect (plate);
        g.setColour (m.colour != 0 ? juce::Colour (m.colour) : (insert == 0 ? colour::textSecondary : colour::accent.withSaturation (0.35f)));
        g.fillRect (plate.withWidth (3));
        g.setColour (m.muted ? colour::textDisabled : colour::textPrimary);
        g.setFont (font (type::small, true));
        g.drawFittedText (lynx::utf8text::toJuce (projectcontents::insertName (song, insert)), plate.withTrimmedLeft (6).withHeight (juce::jmin (18, row.getHeight() / 2)),
                          juce::Justification::centredLeft, 1, 1.0f);
        // M and S
        const auto button = [&] (juce::Rectangle<int> b, const char* label, bool on, juce::Colour lit) {
            if (b.isEmpty())
                return;
            g.setColour (on ? lit : colour::bg4);
            g.fillRoundedRectangle (b.toFloat(), 2.0f);
            g.setColour (on ? colour::bg0 : colour::textSecondary);
            g.setFont (font (theme::px (9.0f), true));
            g.drawText (label, b, juce::Justification::centred, false);
        };
        button (muteButton (r), "M", m.muted, colour::meterMid);
        button (soloButton (r), "S", m.solo, colour::meterLow);
        // the volume: its value, and the fader on rows tall enough
        const auto db = sessionmixer::volumeText (m.volume);
        g.setColour (colour::textSecondary);
        g.setFont (font (theme::px (9.0f)));
        const auto valueLeft = (soloButton (r).isEmpty() ? muteButton (r) : soloButton (r)).getRight() + 3;
        g.drawText (juce::String (db), juce::Rectangle<int> (valueLeft, muteButton (r).getY(), juce::jmax (0, plate.getRight() - 3 - valueLeft), 13),
                    juce::Justification::centredRight, false);
        if (const auto fader = faderArea (r); ! fader.isEmpty())
        {
            g.setColour (colour::bg0);
            g.fillRoundedRectangle (fader.toFloat(), 2.0f);
            g.setColour (colour::textSecondary);
            g.fillRoundedRectangle (fader.toFloat().withWidth ((float) fader.getWidth() * juce::jlimit (0.0f, 1.0f, m.volume)), 2.0f);
            const auto unity = (float) fader.getX() + (float) fader.getWidth() * unityFader;
            g.setColour (colour::textPrimary.withAlpha (0.5f));
            g.fillRect (juce::Rectangle<float> (unity, (float) fader.getY() - 1.0f, 1.0f, (float) fader.getHeight() + 2.0f));
        }
        // the meter
        const float level[2] = { levelsOf (insert, 0, false), levelsOf (insert, 1, false) };
        const float hold[2] = { levelsOf (insert, 0, true), levelsOf (insert, 1, true) };
        const auto found = peakMax.find (insert);
        ui::paintWideMeter (g, meterArea (r), level, hold, found == peakMax.end() ? 0.0f : found->second.gain);
    }
    // the playhead over the lanes
    if (playlist.playheadTick >= 0.0)
    {
        const auto x = (float) playlist.tickToX (playlist.playheadTick);
        if (x >= (float) gridX && x < (float) right)
        {
            g.setColour (colour::playhead);
            g.fillRect (juce::Rectangle<float> (x - 0.5f, (float) rowsTop(), 1.5f, (float) (sectionHeight() - dividerHeight)));
        }
    }
}

void MixerRowsView::repaintInserts (const std::vector<int>& inserts)
{
    for (int r = 0; r < (int) rows.size(); ++r)
        if (std::find (inserts.begin(), inserts.end(), rows[(std::size_t) r]) != inserts.end())
            repaint (inView (rowArea (r)));
}

bool MixerRowsView::step (double playheadTick)
{
    if (! ui::showingOrShot (*this))
        return false;
    auto moving = false;
    for (int r = 0; r < (int) rows.size(); ++r)
    {
        const auto insert = rows[(std::size_t) r];
        const std::array<float, 4> now { levelsOf (insert, 0, false), levelsOf (insert, 1, false), levelsOf (insert, 0, true), levelsOf (insert, 1, true) };
        auto changed = peakMax[insert].take (juce::jmax (now[0], now[1]));
        auto& shown = shownLevels[insert];
        if (now != shown)
        {
            shown = now;
            changed = true;
        }
        moving = moving || now[0] > 0.0f || now[1] > 0.0f || now[2] > 0.0f || now[3] > 0.0f;
        if (changed)
            repaint (inView (meterArea (r)));
    }
    if (playheadTick != shownPlayhead)
    {
        const auto column = [this] (double t) {
            return t < 0.0 ? juce::Rectangle<int>() : inView (juce::Rectangle<int> ((int) std::floor (playlist.tickToX (t)) - 2, rowsTop(), 5, sectionHeight() - dividerHeight));
        };
        const auto before = column (shownPlayhead), after = column (playheadTick);
        shownPlayhead = playheadTick;
        if (! before.isEmpty())
            repaint (before);
        if (! after.isEmpty())
            repaint (after);
    }
    return moving;
}

// issue #571 (round 193b2): the line between the mixer rows and the tracks shows that it can be dragged, as every other one
void MixerRowsView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (dividerArea().contains (e.getPosition().translated (0, offset)) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void MixerRowsView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    const auto p = e.getPosition().translated (0, offset); // (issue #410: the section's own coordinates)
    if (dividerArea().contains (p) && ! e.mods.isPopupMenu())
    {
        // pinned: the section's height (as before); unpinned (issue #410): the rows' height
        drag = mixerrows::pinned ? Drag::divider : Drag::rowHeight;
        dragStartHeight = sectionHeight();
        dragStartRowHeight = rowHeight();
        return;
    }
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (tr ("Mixer rows (LYNX)"));
        // round 190vl (#403): unticking the last row shown (the Master of a song without returns) left the section empty
        // while its switch stayed on, and switching it on again showed nothing (the choice is saved): that untick now
        // hides the mixer rows, as "Hide the mixer rows" does, and the rows keep their choice for the next time.
        // (A SafePointer: the menu is asynchronous.)
        const auto toggle = [safe = juce::Component::SafePointer<MixerRowsView> (this)] (bool& which) {
            if (safe == nullptr)
                return;
            which = ! which;
            if (mixerrows::rows (safe->engine.getSong()).empty())
            {
                which = ! which;
                workflowextras::setExtra ("playlist.mixerRows", false);
                return;
            }
            safe->playlist.refreshViewOptions();
            if (workflowextras::onChanged)
                workflowextras::onChanged();
        };
        menu.addItem (tr ("Returns"), true, mixerrows::returnsShown, [toggle] { toggle (mixerrows::returnsShown); });
        // (issue #294, round 192e: the tick says what shows; the Master that shows because nothing else does is the last row)
        const auto masterShows = std::find (rows.begin(), rows.end(), 0) != rows.end();
        menu.addItem (tr ("Master"), true, masterShows, [toggle, masterShows] {
            mixerrows::masterShown = masterShows;
            toggle (mixerrows::masterShown);
        });
        // issue #410 (round 190vm): the place, pinned or scrolling, the rows' height
        menu.addSeparator();
        const auto changed = [this] {
            playlist.refreshViewOptions();
            if (workflowextras::onChanged)
                workflowextras::onChanged();
        };
        menu.addItem (tr ("At the bottom of the Playlist"), true, ! mixerrows::atTop, [changed] { mixerrows::atTop = false; changed(); });
        menu.addItem (tr ("At the top of the Playlist"), true, mixerrows::atTop, [changed] { mixerrows::atTop = true; changed(); });
        menu.addItem (tr ("Pinned (stays in view while the tracks scroll)"), true, mixerrows::pinned, [changed] {
            mixerrows::pinned = ! mixerrows::pinned;
            changed();
        });
        juce::PopupMenu heights;
        for (const auto& [label, h] : { std::pair<const char*, int> { TR_NOOP ("Small"), 32 }, { TR_NOOP ("Normal"), 48 }, { TR_NOOP ("Large"), 72 },
                                        { TR_NOOP ("Extra large"), 96 } })
            heights.addItem (tr (label), true, rowHeight() == h, [changed, h = h] {
                mixerrows::rowHeight = h;
                changed();
            });
        menu.addSubMenu (tr ("Row height"), heights);
        menu.addSeparator();
        menu.addItem (tr ("Hide the mixer rows"), [] { workflowextras::setExtra ("playlist.mixerRows", false); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        return;
    }
    const auto r = rowAt (p.y);
    if (r < 0)
        return;
    const auto insert = rows[(std::size_t) r];
    if (meterArea (r).contains (p))
    {
        if (e.mods.isAltDown())
            peakMax.clear();
        else
            peakMax[insert] = {};
        repaint();
        return;
    }
    if (muteButton (r).expanded (1).contains (p))
    {
        engine.editSong ([insert] (Song& s) {
            if (insert >= 0 && insert < (int) s.mixer.size())
                s.mixer[(std::size_t) insert].muted = ! s.mixer[(std::size_t) insert].muted;
        });
        repaint();
        return;
    }
    if (soloButton (r).expanded (1).contains (p))
    {
        engine.editSong ([insert, exclusive = ! e.mods.isCommandDown()] (Song& s) { sessionmixer::solo (s, insert, exclusive); });
        repaint();
        return;
    }
    if (faderArea (r).expanded (0, 4).contains (p))
    {
        drag = Drag::fader;
        dragRow = r;
        const auto f = faderArea (r);
        const auto v = juce::jlimit (0.0f, 1.0f, (float) (p.x - f.getX()) / (float) juce::jmax (1, f.getWidth()));
        dragStartVolume = v;
        engine.editLevels ([insert, v] (Song& s) {
            if (insert >= 0 && insert < (int) s.mixer.size())
                s.mixer[(std::size_t) insert].volume = v;
        });
        repaint (inView (rowArea (r)));
        return;
    }
    if (p.x < playlist.headerWidth && onSelectInsert)
        onSelectInsert (insert);
}

void MixerRowsView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::divider)
    {
        // (issue #410: at the top of the Playlist the divider is below the rows: dragging down makes the section taller)
        playlist.setMixerRowsHeight (dragStartHeight + (mixerrows::atTop ? 1 : -1) * e.getDistanceFromDragStartY());
        return;
    }
    if (drag == Drag::rowHeight) // (issue #410, unpinned: the divider sets the rows' height)
    {
        const auto n = juce::jmax (1, (int) rows.size());
        const auto h = mixerrows::clampRowHeight (dragStartRowHeight + (mixerrows::atTop ? 1 : -1) * e.getDistanceFromDragStartY() / n);
        if (h != mixerrows::rowHeight)
        {
            mixerrows::rowHeight = h;
            playlist.refreshViewOptions();
        }
        return;
    }
    if (drag == Drag::fader && dragRow >= 0 && dragRow < (int) rows.size())
    {
        const auto insert = rows[(std::size_t) dragRow];
        const auto f = faderArea (dragRow);
        const auto v = juce::jlimit (0.0f, 1.0f, (float) (e.x - f.getX()) / (float) juce::jmax (1, f.getWidth()));
        engine.editLevels ([insert, v] (Song& s) {
            if (insert >= 0 && insert < (int) s.mixer.size())
                s.mixer[(std::size_t) insert].volume = v;
        });
        repaint (inView (rowArea (dragRow)));
    }
}

void MixerRowsView::mouseUp (const juce::MouseEvent&)
{
    drag = Drag::none;
    dragRow = -1;
}

void MixerRowsView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto p = e.getPosition().translated (0, offset);
    const auto r = rowAt (p.y);
    if (dividerArea().contains (p))
    {
        playlist.setMixerRowsHeight (contentHeight()); // (every row at its full height)
        return;
    }
    if (r < 0)
        return;
    const auto insert = rows[(std::size_t) r];
    if (faderArea (r).expanded (0, 4).contains (p)) // (0 dB, as the Mixer's faders)
    {
        engine.editLevels ([insert] (Song& s) {
            if (insert >= 0 && insert < (int) s.mixer.size())
                s.mixer[(std::size_t) insert].volume = unityFader;
        });
        repaint (inView (rowArea (r)));
        return;
    }
    if (p.x < playlist.headerWidth - widemeter::width && ! muteButton (r).expanded (1).contains (p) && ! soloButton (r).expanded (1).contains (p) && onOpenMixer)
        onOpenMixer (insert);
}

// issue #290 (round 190sv): a touchpad pinch zooms the Playlist's time line, as Ctrl+wheel over here does
void MixerRowsView::mouseMagnify (const juce::MouseEvent& e, float scale)
{
    playlist.mouseMagnify (e.getEventRelativeTo (&playlist), scale);
}

void MixerRowsView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto r = rowAt (e.y);
    // the wheel on a header: the volume. Issue #457 (round 190wc): as Settings › "Mouse wheel on knobs and faders" says
    // (Always: the plain wheel, as before; Only with Ctrl held: Ctrl+wheel; Never: the Playlist scrolls); else the wheel
    // goes on to the Playlist (Ctrl+wheel: its zoom)
    const auto mode = knobwheel::mode();
    const auto turns = mode == knobwheel::withCtrl ? flmods::ctrl (e.mods) && ! e.mods.isAltDown() && ! e.mods.isShiftDown()
                                                   : mode == knobwheel::always && ! e.mods.isAnyModifierKeyDown();
    if (r >= 0 && e.x < playlist.headerWidth && turns)
    {
        const auto insert = rows[(std::size_t) r];
        const auto step = (wheel.deltaY > 0.0f ? 1.0f : -1.0f) * 0.01f;
        engine.editLevels ([insert, step] (Song& s) {
            if (insert >= 0 && insert < (int) s.mixer.size())
                s.mixer[(std::size_t) insert].volume = juce::jlimit (0.0f, 1.0f, s.mixer[(std::size_t) insert].volume + step);
        });
        repaint (inView (rowArea (r)));
        return;
    }
    playlist.mouseWheelMove (e.getEventRelativeTo (&playlist), wheel); // (over the lanes: the Playlist's time scroll and zoom)
}

ui::Hint MixerRowsView::hintAt (juce::Point<int> p)
{
    ui::Hint h;
    p = p.translated (0, offset); // (issue #410: the section's own coordinates)
    if (dividerArea().contains (p))
    {
        h.text = mixerrows::pinned ? tr ("Mixer rows (LYNX): drag to resize, double-click: every row, right-click: which rows show")
                                   : tr ("Mixer rows (LYNX): drag to change the rows' height, right-click: which rows show");
        return h;
    }
    const auto r = rowAt (p.y);
    if (r < 0)
        return h;
    const auto insert = rows[(std::size_t) r];
    const auto& song = engine.getSong();
    const auto name = lynx::utf8text::toJuce (projectcontents::insertName (song, insert));
    if (meterArea (r).contains (p))
        h.text = tr ("{0}: level, highest peak since a reset  [LMB] reset  [Alt+LMB] reset every row", { name });
    else if (muteButton (r).expanded (1).contains (p))
        h.text = tr ("Mute {0}", { name });
    else if (soloButton (r).expanded (1).contains (p))
        h.text = tr ("Solo {0}  [Ctrl+LMB] add to the solo", { name });
    else if (faderArea (r).expanded (0, 4).contains (p))
    {
        h.text = tr ("{0} volume  [drag] change  [double-click] 0 dB  [wheel] fine", { name });
        if (insert >= 0 && insert < (int) song.mixer.size())
            h.value = juce::String (sessionmixer::volumeText (song.mixer[(std::size_t) insert].volume)) + " dB";
    }
    else
        h.text = (insert == 0 ? tr ("Master (LYNX mixer row)") : tr ("Return {0} (LYNX mixer row: other inserts send to it)", { name }))
                 + "  " + tr ("[LMB] select in the Mixer  [double-click] open the Mixer  [RMB] rows");
    return h;
}
} // namespace lynx
