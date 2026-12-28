// Round 192c (Discussion 534, LYNX extra): an automation clip of the Playlist in the Piano roll's lane, under the notes it plays
// with. What the lane shows is worked out by core/RollClips.h; the points are edited as on the clip in the Playlist
// (PlaylistComponent's automation editing): click adds a point, drag moves it between its neighbours and inside the clip,
// the ring between two points bends, Alt+click deletes, right-click opens the point's menu.

#include "ui/PianoRollComponent.h"

#include "core/FlCurve.h"
#include "engine/AudioEngine.h"
#include "engine/SafeText.h"
#include "ui/AutomationUi.h"
#include "ui/FlMods.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/ReusedPaths.h"
#include "ui/TextCache.h"
#include "ui/Theme.h"

namespace lynx
{
// the clip picked in the chooser; under the MPE tab the lanes are the notes' and none shows, but the choice stays for afterwards
int PianoRollComponent::clipLaneIndex() const noexcept
{
    return mpeStacked ? -1 : clipLaneChosen();
}

int PianoRollComponent::clipLaneChosen() const noexcept
{
    const auto k = laneId() - clipLaneIdBase;
    return k >= 0 && k < (int) clipLanes.size() ? k : -1;
}

rollclips::Place PianoRollComponent::clipLanePlace() const
{
    if (clipDragging()) // (the song moves on under a drag: the lane stays where the press was)
        return clipDrag.place;
    const auto& song = engine.getSong();
    // (in Pattern mode the position is the pattern's own, no place in the Playlist: the earliest clip, as with a click on the ruler)
    return rollclips::placeOf (song, song.currentPattern, song.mode == PlayMode::song ? engine.getTransport().positionTicks.load() : -1.0);
}

PianoRollComponent::ClipLaneView PianoRollComponent::clipLaneView() const
{
    ClipLaneView v;
    v.area = velocityArea();
    if (const auto k = clipLaneIndex(); k >= 0)
    {
        v.place = clipLanePlace();
        v.lane = rollclips::laneOf (engine.getSong(), v.place, clipLanes[(std::size_t) k].automation);
    }
    return v;
}

float PianoRollComponent::ClipLaneView::yOf (float value) const noexcept
{
    return (float) area.getBottom() - 2.0f - ((float) area.getHeight() - 8.0f) * value;
}

float PianoRollComponent::ClipLaneView::valueOf (float y) const noexcept
{
    return juce::jlimit (0.0f, 1.0f, ((float) area.getBottom() - 2.0f - y) / juce::jmax (1.0f, (float) area.getHeight() - 8.0f));
}

juce::Point<float> PianoRollComponent::clipPointAt (const ClipLaneView& v, const rollclips::Piece& piece, int point) const
{
    const auto& p = engine.getSong().automations[(std::size_t) v.lane.automation].points[(std::size_t) point];
    return { (float) tickToX ((double) (rollclips::songTickOf (engine.getSong(), piece, p.tick) - v.place.origin)), v.yOf (p.value) };
}

// the ring between a point and the next (x < 0: no room for one, as on the Playlist's clip)
juce::Point<float> PianoRollComponent::clipHandleAt (const ClipLaneView& v, const rollclips::Piece& piece, int point) const
{
    const auto& song = engine.getSong();
    const auto& a = song.automations[(std::size_t) v.lane.automation];
    if (point < 0 || point + 1 >= (int) a.points.size())
        return { -1.0f, -1.0f };
    const auto &p = a.points[(std::size_t) point], &q = a.points[(std::size_t) point + 1];
    const auto middle = 0.5 * (double) (p.tick + q.tick);
    const auto at = middle + (double) rollclips::songTickOf (song, piece, 0);
    if ((double) (q.tick - p.tick) * pixelsPerTick < 16.0 || at < (double) piece.from || at > (double) piece.to)
        return { -1.0f, -1.0f };
    return { (float) tickToX (at - (double) v.place.origin), v.yOf (a.valueAt (middle)) };
}

// what is under the mouse: the piece, a point or the ring after one
PianoRollComponent::ClipLaneHit PianoRollComponent::clipLaneHit (const ClipLaneView& v, juce::Point<int> pos) const
{
    ClipLaneHit hit;
    if (v.lane.automation < 0)
        return hit;
    const auto& song = engine.getSong();
    const auto count = (int) song.automations[(std::size_t) v.lane.automation].points.size();
    for (int k = 0; k < (int) v.lane.pieces.size(); ++k)
    {
        const auto& piece = v.lane.pieces[(std::size_t) k];
        for (int i = count - 1; i >= 0; --i)
        {
            const auto at = rollclips::songTickOf (song, piece, song.automations[(std::size_t) v.lane.automation].points[(std::size_t) i].tick);
            if (at >= piece.from && at <= piece.to && clipPointAt (v, piece, i).getDistanceFrom (pos.toFloat()) <= 6.0f)
                return { k, i, -1 };
        }
    }
    for (int k = 0; k < (int) v.lane.pieces.size(); ++k)
        for (int i = 0; i + 1 < count; ++i)
            if (const auto h = clipHandleAt (v, v.lane.pieces[(std::size_t) k], i); h.x >= 0.0f && h.getDistanceFrom (pos.toFloat()) <= 5.0f)
                return { k, -1, i };
    if (const auto* piece = rollclips::pieceAt (v.lane, xToTick (pos.x) + (double) v.place.origin))
        hit.piece = (int) (piece - v.lane.pieces.data());
    return hit;
}

// the automation's name; with its clip's track (and bar) where another in the list has the same one
juce::String PianoRollComponent::clipLaneName (int index) const
{
    const auto& lane = clipLanes[(std::size_t) index];
    auto name = lane.name.empty() ? tr ("Automation clip") : lynx::utf8text::toJuce (lane.name);
    const auto needs = rollclips::nameNeeds (clipLanes, lane);
    if (needs != rollclips::NameNeeds::nothing)
        name = tr ("{0} (track {1})", { name, juce::String (lane.track + 1) });
    if (needs == rollclips::NameNeeds::trackAndBar)
        name = tr ("{0} (bar {1})", { name, juce::String (engine.getSong().barAt (lane.start).number) });
    return name;
}

juce::String PianoRollComponent::clipLaneTitle (const ClipLaneView& v) const
{
    const auto k = clipLaneIndex();
    const auto name = k >= 0 ? clipLaneName (k) : tr ("Automation clip");
    if (! v.place.valid())
        return name;
    const auto& song = engine.getSong();
    const auto bar = song.barAt (v.place.origin + v.place.from).number;
    const auto track = song.playlist[(std::size_t) v.place.clip].track + 1;
    return v.place.atPosition ? tr ("{0} - Playlist bar {1}, track {2} (at the song position)", { name, juce::String (bar), juce::String (track) })
                              : tr ("{0} - Playlist bar {1}, track {2} (the pattern's earliest clip)", { name, juce::String (bar), juce::String (track) });
}

void PianoRollComponent::paintClipLane (juce::Graphics& g)
{
    const auto v = clipLaneView();
    if (v.lane.automation < 0)
        return;
    const auto& song = engine.getSong();
    const auto& automation = song.automations[(std::size_t) v.lane.automation];
    const auto xOf = [&] (std::int64_t songTick) { return (float) tickToX ((double) (songTick - v.place.origin)); };
    const auto clip = g.getClipBounds().toFloat().getIntersection (v.area.toFloat());

    // where the clip does not play, or another automation of the same control decides: dimmed, nothing to draw there
    auto dimFrom = (float) v.area.getX();
    const auto dim = [&] (float to) {
        if (to > dimFrom)
        {
            g.setColour (theme::colour::bg0.withAlpha (0.45f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (dimFrom, (float) v.area.getY() + 1.0f, to, (float) v.area.getBottom()).getIntersection (v.area.toFloat()));
        }
    };
    for (const auto& piece : v.lane.pieces)
    {
        dim (xOf (piece.from));
        dimFrom = juce::jmax (dimFrom, xOf (piece.to));
    }
    dim ((float) v.area.getRight());
    if (v.lane.pieces.empty() && v.lane.covered.empty())
    {
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::small));
        textcache::drawText (g, tr ("This automation clip does not play here"), v.area.reduced (8, 4), juce::Justification::centredLeft, true);
        return;
    }

    const auto points = (int) automation.points.size();
    const auto paintPiece = [&] (const rollclips::Piece& piece, bool covered) {
        const auto x0 = xOf (piece.from), x1 = xOf (piece.to);
        if (x1 < clip.getX() - 5.0f || x0 > clip.getRight() + 5.0f)
            return;
        // (as on the Playlist's clip: a sample every 2 px on the piece's own grid, square corners where the curve jumps)
        juce::Path curve;
        auto lastX = 0.0f, lastY = 0.0f;
        auto started = false;
        const auto yAt = [&] (float x) {
            const auto t = juce::jlimit ((double) piece.from, (double) piece.to, (double) v.place.origin + xToTick (0) + (double) x / pixelsPerTick);
            return v.yOf (rollclips::valueAt (song, v.lane, piece, t));
        };
        for (auto k = (int) std::floor (juce::jmax (0.0f, clip.getX() - 4.0f - x0) / 2.0f);; ++k)
        {
            const auto x = juce::jmin (x1, x0 + 2.0f * (float) k);
            const auto y = yAt (x);
            if (! std::exchange (started, true))
                curve.startNewSubPath (x, y);
            else
                automationLineTo (curve, lastX, lastY, x, y, [&] { return yAt (0.5f * (lastX + x)); });
            lastX = x;
            lastY = y;
            if (x >= x1 || x > clip.getRight() + 4.0f)
                break;
        }
        g.setColour (theme::colour::automation.brighter (0.3f).withMultipliedAlpha (covered ? 0.35f : 1.0f));
        ui::paths::strokePath (g, curve, 1.5f);
        if (covered) // (its curve goes on under the other one's: no points to move, that would not be heard)
            return;

        g.setColour (theme::colour::automation.brighter (0.2f).withAlpha (0.9f));
        for (int i = 0; i + 1 < points; ++i)
            if (const auto h = clipHandleAt (v, piece, i); h.x >= 0.0f && h.x > clip.getX() - 5.0f && h.x < clip.getRight() + 5.0f)
                ui::paths::drawEllipse (g, { h.x - 3.0f, h.y - 3.0f, 6.0f, 6.0f }, 1.2f);
        for (int i = 0; i < points; ++i)
        {
            const auto at = rollclips::songTickOf (song, piece, automation.points[(std::size_t) i].tick);
            if (at < piece.from || at > piece.to)
                continue;
            const auto p = clipPointAt (v, piece, i);
            if (p.x < clip.getX() - 5.0f || p.x > clip.getRight() + 5.0f)
                continue;
            g.setColour (theme::colour::bg0);
            ui::paths::fillEllipse (g, { p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f });
            g.setColour (theme::colour::automation.brighter (0.5f));
            ui::paths::fillEllipse (g, { p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f });
        }
    };
    for (const auto& piece : v.lane.covered)
        paintPiece (piece, true);
    for (const auto& piece : v.lane.pieces)
        paintPiece (piece, false);
}

// why nothing can be drawn at `x`
juce::String PianoRollComponent::clipLaneClosedText (const ClipLaneView& v, int x) const
{
    return rollclips::isCovered (v.lane, xToTick (x) + (double) v.place.origin) ? tr ("Another automation clip of this control plays here")
                                                                                 : tr ("This automation clip does not play here");
}

void PianoRollComponent::clipLaneDown (const juce::MouseEvent& e)
{
    const auto v = clipLaneView();
    const auto hit = clipLaneHit (v, e.getPosition());
    if (hit.piece < 0) // (nothing is drawn there, and no clip made longer for it)
    {
        ui::postHint ({ clipLaneClosedText (v, e.x), {} }, 2500);
        return;
    }
    const auto a = v.lane.automation;
    const auto& song = engine.getSong();
    const auto& points = song.automations[(std::size_t) a].points;
    const auto right = e.mods.isRightButtonDown();

    if (hit.point >= 0 && right)
    {
        automationPointMenu (engine, a, hit.point).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        return;
    }
    if (hit.point >= 0 && e.mods.isAltDown())
    {
        if (points.size() > 1)
            engine.editSong ([a, i = hit.point] (Song& s) { eraseAutomationPoint (s.automations[(std::size_t) a].points.edit(), i); });
        repaint (v.area);
        return;
    }
    if (hit.handle >= 0 && right)
    {
        automationPointMemory().tension = 0.0f;
        engine.editSong ([a, i = hit.handle] (Song& s) { setAutomationSegmentTension (s.automations[(std::size_t) a].points.edit(), i, 0.0f); });
        repaint (v.area);
        return;
    }

    clipDrag = {};
    clipDrag.place = v.place;
    clipDrag.piece = v.lane.pieces[(std::size_t) hit.piece];
    clipDrag.automation = a;
    if (hit.handle >= 0)
    {
        const auto& p = points[(std::size_t) hit.handle];
        automationPointMemory() = { p.mode < flcurve::modeCount ? (int) p.mode : 0, p.tension };
        clipDrag.point = hit.handle;
        clipDrag.tension = p.tension;
        clipDrag.sign = points[(std::size_t) hit.handle + 1].value >= p.value ? -1.0f : 1.0f;
        clipDrag.y = e.y;
        drag = Drag::clipBend;
    }
    else
    {
        clipDrag.point = hit.point;
        if (hit.point < 0)
        {
            const auto m = automationPointMemory();
            AutomationPoint p;
            p.tick = clipLaneTick (e.x, ! e.mods.isAltDown());
            p.value = e.mods.isShiftDown() ? song.automations[(std::size_t) a].valueAt ((double) p.tick) : v.valueOf ((float) e.y);
            // on the tick of one of the clip's points: that one moves. A second point there left a jump, and at the first point the
            // note that starts on it with the old value (its value holds up to and on its tick). Of several on one tick the one that is
            // heard there: the first of the clip, else the last
            auto there = -1;
            for (int i = 0; i < (int) points.size(); ++i)
                if (points[(std::size_t) i].tick == p.tick)
                {
                    there = i;
                    if (i == 0)
                        break;
                }
            engine.editSong ([a, p, m, there, &added = clipDrag.point] (Song& s) {
                auto& list = s.automations[(std::size_t) a].points.edit();
                if (there >= 0)
                    list[(std::size_t) there].value = p.value, added = there;
                else
                    added = insertAutomationPoint (list, p, m.mode, m.tension);
            });
        }
        drag = Drag::clipPoint;
    }
    clipDrag.mods = e.mods;
    repaint (v.area);
}

// the point's tick (in the automation) for a place in the lane, kept inside the piece the press was on
std::int64_t PianoRollComponent::clipLaneTick (int x, bool snapped) const
{
    const auto at = juce::jlimit (clipDrag.piece.from, juce::jmax (clipDrag.piece.from, clipDrag.piece.to - (clipDrag.piece.endHeard ? 0 : 1)), snap (xToTick (x), snapped) + clipDrag.place.origin);
    return rollclips::pointTickOf (engine.getSong(), clipDrag.piece, at);
}

void PianoRollComponent::clipLaneDrag (const juce::MouseEvent& e)
{
    const auto& song = engine.getSong();
    const auto a = clipDrag.automation, i = clipDrag.point;
    if (a < 0 || a >= (int) song.automations.size() || clipDrag.piece.clip >= (int) song.playlist.size())
        return;
    const auto v = clipLaneView();
    const auto& points = song.automations[(std::size_t) a].points;
    if (drag == Drag::clipBend)
    {
        if (i < 0 || i + 1 >= (int) points.size())
            return;
        // (a drag over the lane's height bends the segment fully; Ctrl: 4x finer)
        const auto range = juce::jmax (30.0f, (float) v.area.getHeight() - 8.0f) * (flmods::ctrl (e.mods) ? 4.0f : 1.0f);
        const auto tension = juce::jlimit (-1.0f, 1.0f, clipDrag.tension + clipDrag.sign * (float) (clipDrag.y - e.y) / range);
        automationPointMemory().tension = tension;
        engine.editSong ([a, i, tension] (Song& s) { setAutomationSegmentTension (s.automations[(std::size_t) a].points.edit(), i, tension); });
    }
    else
    {
        if (i < 0 || i >= (int) points.size())
            return;
        const auto& p = points[(std::size_t) i];
        auto tick = clipLaneTick (e.x, ! e.mods.isAltDown());
        if (i > 0)
            tick = juce::jmax (tick, points[(std::size_t) i - 1].tick);
        if (i + 1 < (int) points.size())
            tick = juce::jmin (tick, points[(std::size_t) i + 1].tick);
        auto value = v.valueOf ((float) e.y);
        // (Shift pressed after the click keeps the time, Ctrl the value)
        if (e.mods.isShiftDown() && ! clipDrag.mods.isShiftDown())
            tick = p.tick;
        if (flmods::ctrl (e.mods) && ! flmods::ctrl (clipDrag.mods))
            value = p.value;
        engine.editSong ([a, i, tick, value] (Song& s) {
            auto& list = s.automations[(std::size_t) a].points.edit();
            list[(std::size_t) i].tick = tick;
            list[(std::size_t) i].value = value;
        });
    }
    repaint (v.area);
}

ui::Hint PianoRollComponent::clipLaneHint (juce::Point<int> p) const
{
    ui::Hint hint;
    const auto v = clipLaneView();
    const auto hit = clipLaneHit (v, p);
    if (hit.piece < 0)
        hint.text = clipLaneClosedText (v, p.x); // (the reason alone: the title stands in the lane, and with it the hint bar cut the reason off)
    else
    {
        const auto& automation = engine.getSong().automations[(std::size_t) v.lane.automation];
        // (on a point only what is done there: the hint bar cuts the whole text off before it comes to that)
        hint.text = hit.point >= 0 && automation.points.size() > 1
                        ? tr ("Delete") + ": [Alt][LMB]  /  [RMB] > " + tr ("Delete")
                        : tr ("Automation clip: [LMB] add or move a point  drag a ring: bend  [Alt][LMB] on a point: delete, or [RMB] > Delete. Changes the clip wherever it is used");
        hint.value = automationPointValueText (engine, automation.target, v.valueOf ((float) p.y));
    }
    return hint;
}
} // namespace lynx
