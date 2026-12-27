#include "ui/RoutingCablesView.h"
#include "engine/SafeText.h"

#include <cmath>

#include "core/ProjectContents.h"
#include "engine/AudioEngine.h"
#include "ui/I18n.h"
#include "ui/MixerRowsView.h"
#include "ui/PlaylistComponent.h"
#include "ui/Theme.h"

namespace lynx
{
namespace
{
constexpr float socketRadius = 4.0f;
constexpr float tagHeight = 14.0f;
} // namespace

RoutingCablesView::RoutingCablesView (AudioEngine& e, PlaylistComponent& p) : engine (e), playlist (p)
{
    setOpaque (true);
    setInterceptsMouseClicks (true, false);
}

std::uint64_t RoutingCablesView::cableSignature() const
{
    const auto& song = engine.getSong();
    auto h = routecables::signature (song);
    const auto mix = [&h] (std::int64_t v) { h = (h ^ (std::uint64_t) v) * 1099511628211ull; };
    mix (playlist.scrollY);
    mix (playlist.bandScroll);
    mix (playlist.pinnedRows);
    mix (playlist.currentTrack);
    mix ((std::int64_t) playlist.selectedTracks.size());
    mix (playlist.trackTops.empty() ? 0 : playlist.trackTops.back());
    mix ((std::int64_t) playlist.trackTops.size());
    mix (playlist.tracksTop());
    mix (playlist.getY() - getY());
    mix (playlist.getHeight());
    mix (getHeight());
    if (playlist.mixerRows != nullptr && playlist.mixerRows->isVisible())
    {
        mix (playlist.mixerRows->getY());
        mix (playlist.mixerRows->getHeight());
        mix (playlist.mixerRows->contentOffset()); // (issue #410)
        for (const auto i : playlist.mixerRows->insertsShown())
            mix (i);
    }
    return h;
}

void RoutingCablesView::stale()
{
    if (! isVisible())
        return;
    if (const auto s = cableSignature(); s != paintedSignature)
        repaint();
}

RoutingCablesView::Layout RoutingCablesView::layout() const
{
    Layout l;
    const auto& song = engine.getSong();
    const auto dy = (float) (playlist.getY() - getY());
    const auto socketX = (float) getWidth() - 9.0f;
    const auto grid = playlist.gridArea();
    const auto band = playlist.pinnedBand();
    const auto bandTop = playlist.tracksTop(), scrolledTop = bandTop + band, bottom = grid.getBottom();

    // the selected track: the current one, else a lone selection
    auto selected = playlist.currentTrack;
    if (selected < 0 && playlist.selectedTracks.size() == 1)
        selected = playlist.selectedTracks.front();
    l.sourceTrack = selected;

    // the Playlist rows: a socket on each row that shows an insert, and on the selected one
    std::vector<int> socketOfTrack ((std::size_t) juce::jmax (0, playlist.numTracks()), -1);
    for (int t = 0; t < playlist.numTracks(); ++t)
    {
        if (playlist.projection.isChild (t))
            continue;
        const auto h = playlist.heightOf (t);
        if (h < 8)
            continue;
        const auto y = playlist.trackToY (t);
        const auto pinned = playlist.pinnedRows > 0 && playlist.projection.row (t) < playlist.pinnedRows;
        const auto centre = y + juce::jmin (h, 48) / 2;
        if (pinned ? (centre < bandTop || centre >= scrolledTop) : (centre < scrolledTop || centre >= bottom))
            continue;
        const auto insert = autolink::linkedInsertOf (song, t);
        if (insert < 0 && t != selected)
            continue;
        socketOfTrack[(std::size_t) t] = (int) l.sockets.size();
        l.sockets.push_back ({ t, insert, { socketX, (float) centre + dy }, false, {} });
    }
    // the Master and return rows (#294)
    std::vector<std::pair<int, int>> rowSockets; // insert, socket
    if (playlist.mixerRows != nullptr && playlist.mixerRows->isVisible())
    {
        const auto& rows = playlist.mixerRows->insertsShown();
        for (int r = 0; r < (int) rows.size(); ++r)
        {
            // (issue #410, round 190vm: the part of the section in view; its rows may lie above or below it)
            const auto area = playlist.mixerRows->rowArea (r).translated (0, playlist.mixerRows->getY() - playlist.mixerRows->contentOffset())
                                  .getIntersection (playlist.mixerRows->getBounds());
            const auto top = area.getY();
            if (area.getBottom() <= top)
                continue;
            const auto centre = (float) (top + juce::jmin (area.getBottom() - top, 48) / 2);
            rowSockets.emplace_back (rows[(std::size_t) r], (int) l.sockets.size());
            l.sockets.push_back ({ -1, rows[(std::size_t) r], { socketX, centre + dy }, false, {} });
        }
    }

    if (selected < 0 || selected >= (int) socketOfTrack.size() || socketOfTrack[(std::size_t) selected] < 0)
        return l;
    l.source = socketOfTrack[(std::size_t) selected];

    // the other end of each cable: a row that shows the insert, else a tag
    const auto cables = routecables::cablesOf (song, selected);
    std::vector<int> ends;
    auto tagBottom = (float) bottom + dy - 3.0f;
    std::vector<std::pair<int, int>> tags; // insert, socket
    for (const auto& c : cables)
    {
        int end = -1;
        if (c.insert > 0)
        {
            const auto t = routecables::trackOfInsert (song, c.insert, [&] (int track) {
                return track < (int) socketOfTrack.size() && socketOfTrack[(std::size_t) track] >= 0 && track != selected;
            });
            if (t >= 0)
                end = socketOfTrack[(std::size_t) t];
        }
        if (end < 0)
            for (const auto& [insert, socket] : rowSockets)
                if (insert == c.insert)
                    end = socket;
        if (end < 0)
            for (const auto& [insert, socket] : tags)
                if (insert == c.insert)
                    end = socket;
        if (end < 0)
        {
            // an insert with no row in view: a numbered tag at the foot of the tracks, stacked upwards
            const auto label = c.insert == 0 ? juce::String ("M") : juce::String (c.insert);
            const auto w = juce::jmax (tagHeight, juce::GlyphArrangement::getStringWidth (theme::font (theme::px (10.0f), true), label) + 8.0f);
            const auto box = juce::Rectangle<float> ((float) getWidth() - 3.0f - w, tagBottom - tagHeight, w, tagHeight);
            tagBottom -= tagHeight + 3.0f;
            tags.emplace_back (c.insert, (int) l.sockets.size());
            end = (int) l.sockets.size();
            l.sockets.push_back ({ -1, c.insert, { box.getX(), box.getCentreY() }, true, box });
        }
        ends.push_back (end);
    }

    // lanes: shorter cables nearer the headers
    const auto from = l.sockets[(std::size_t) l.source].at;
    std::vector<int> spans;
    for (const auto e : ends)
        spans.push_back ((int) std::abs (l.sockets[(std::size_t) e].at.y - from.y));
    const auto lane = routecables::lanes (spans);
    // the lanes use the gutter's width: the first 10 px left of the sockets, the last 3 px from its left edge
    const auto n = (float) cables.size();
    const auto step = n > 1.0f ? juce::jlimit (2.0f, 6.0f, (socketX - 13.0f) / (n - 1.0f)) : 0.0f;
    for (std::size_t k = 0; k < cables.size(); ++k)
    {
        const auto& c = cables[k];
        const auto& other = l.sockets[(std::size_t) ends[k]];
        // outgoing: from the selected socket to the other end; incoming: the other way
        auto a = c.outgoing() ? from : other.at;
        auto b = c.outgoing() ? other.at : from;
        const auto aTag = ! c.outgoing() && other.tag, bTag = c.outgoing() && other.tag;
        const auto laneX = juce::jmax (2.0f, socketX - 10.0f - step * (float) lane[k]);
        const auto startX = aTag ? a.x : a.x - socketRadius - 1.0f;
        const auto endX = bTag ? b.x - 1.0f : b.x - socketRadius - 2.0f;
        const auto dyAB = b.y - a.y;
        const auto r = juce::jmin (5.0f, std::abs (dyAB) * 0.5f, juce::jmax (0.0f, juce::jmin (startX, endX) - laneX));
        const auto sgn = dyAB >= 0.0f ? 1.0f : -1.0f;
        juce::Path p;
        p.startNewSubPath (startX, a.y);
        p.lineTo (laneX + r, a.y);
        p.quadraticTo (laneX, a.y, laneX, a.y + sgn * r);
        p.lineTo (laneX, b.y - sgn * r);
        p.quadraticTo (laneX, b.y, laneX + r, b.y);
        p.lineTo (endX, b.y);
        l.cables.push_back ({ c, p, { endX, b.y }, true });
    }
    return l;
}

void RoutingCablesView::paint (juce::Graphics& g)
{
    using namespace theme;
    paintedSignature = cableSignature();
    const auto dy = playlist.getY() - getY();
    g.fillAll (colour::bg0);
    // the ruler's band above the tracks, as the headers' corner
    g.setColour (colour::bg1);
    g.fillRect (0, 0, getWidth(), juce::jmax (0, playlist.tracksTop() + dy));
    g.setColour (colour::border);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());

    const auto l = layout();
    for (std::size_t i = 0; i < l.sockets.size(); ++i)
    {
        const auto& s = l.sockets[i];
        if (s.tag || (int) i == l.source)
            continue;
        g.setColour (colour::borderStrong);
        g.drawEllipse (juce::Rectangle<float> (socketRadius * 2.0f, socketRadius * 2.0f).withCentre (s.at), 1.6f);
    }

    const auto& route = theme::routeColours(); // (shared with the marks in the track headers, #559)
    const auto drawCable = [&] (const Laid& c, bool hot) {
        const auto incoming = ! c.cable.outgoing();
        auto colourOf = [&] {
            switch (c.cable.kind)
            {
                case routecables::Kind::master: return route.out.withAlpha (theme::alpha::line);
                case routecables::Kind::send: return route.out.withAlpha (0.55f + 0.45f * juce::jlimit (0.0f, 1.0f, c.cable.level));
                case routecables::Kind::sidechain: return route.out.withAlpha (theme::alpha::strong);
                case routecables::Kind::receive: return route.in.withAlpha (0.55f + 0.45f * juce::jlimit (0.0f, 1.0f, c.cable.level));
                case routecables::Kind::sidechainIn: return route.in.withAlpha (0.9f);
                case routecables::Kind::plays: return colour::textSecondary.withAlpha (0.8f);
            }
            return route.out;
        };
        auto col = colourOf();
        if (hot)
            col = col.withAlpha (1.0f).brighter (0.25f);
        if (route.light) // (the dimmed ones too: 3:1 on the light gutter)
            col = theme::partOn (colour::bg0.overlaidWith (col), colour::bg0);
        const auto thickness = (c.cable.kind == routecables::Kind::master ? 1.4f : 2.0f) + (hot ? 0.8f : 0.0f);
        const juce::PathStrokeType stroke (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (col);
        if (c.cable.kind == routecables::Kind::sidechain || c.cable.kind == routecables::Kind::sidechainIn || c.cable.kind == routecables::Kind::plays)
        {
            juce::Path dashed;
            const float dashes[] = { 4.0f, 3.0f };
            stroke.createDashedStroke (dashed, c.path, dashes, 2);
            g.fillPath (dashed);
        }
        else
            g.strokePath (c.path, stroke);
        // the arrow into the far end (incoming cables: into the selected socket)
        juce::Path arrow;
        const auto tip = c.arrowTip.translated (2.0f, 0.0f);
        arrow.addTriangle (tip.x, tip.y, tip.x - 6.0f, tip.y - 3.5f, tip.x - 6.0f, tip.y + 3.5f);
        g.fillPath (arrow);
        juce::ignoreUnused (incoming);
    };
    for (int i = 0; i < (int) l.cables.size(); ++i)
        if (i != hotCable)
            drawCable (l.cables[(std::size_t) i], false);
    if (juce::isPositiveAndBelow (hotCable, (int) l.cables.size()))
        drawCable (l.cables[(std::size_t) hotCable], true);

    // tags: inserts with no row in view
    for (const auto& s : l.sockets)
        if (s.tag)
        {
            g.setColour (colour::bg3);
            g.fillRoundedRectangle (s.tagBounds, tagHeight * 0.5f);
            g.setColour (colour::borderStrong);
            g.drawRoundedRectangle (s.tagBounds.reduced (0.5f), tagHeight * 0.5f, 1.0f);
            g.setColour (colour::textPrimary);
            g.setFont (theme::font (theme::px (10.0f), true));
            g.drawText (s.insert == 0 ? juce::String ("M") : juce::String (s.insert), s.tagBounds, juce::Justification::centred, false);
        }

    if (l.source >= 0)
    {
        const auto at = l.sockets[(std::size_t) l.source].at;
        g.setColour (route.out);
        g.fillEllipse (juce::Rectangle<float> (socketRadius * 2.0f + 1.0f, socketRadius * 2.0f + 1.0f).withCentre (at));
    }
}

int RoutingCablesView::laidCableAt (const Layout& l, juce::Point<float> p) const
{
    auto best = -1;
    auto bestDistance = 4.5f;
    for (int i = 0; i < (int) l.cables.size(); ++i)
    {
        juce::Point<float> on;
        l.cables[(std::size_t) i].path.getNearestPoint (p, on);
        if (const auto d = on.getDistanceFrom (p); d < bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

int RoutingCablesView::socketAt (const Layout& l, juce::Point<float> p) const
{
    for (int i = 0; i < (int) l.sockets.size(); ++i)
    {
        const auto& s = l.sockets[(std::size_t) i];
        if (s.tag ? s.tagBounds.expanded (1.0f).contains (p) : s.at.getDistanceFrom (p) <= socketRadius + 3.0f)
            return i;
    }
    return -1;
}

juce::String RoutingCablesView::describe (const routecables::Cable& c) const
{
    const auto& song = engine.getSong();
    const auto name = c.insert == 0 ? tr ("the Master") : lynx::utf8text::toJuce (projectcontents::insertName (song, c.insert));
    const auto number = juce::String (c.insert);
    const auto db = [] (float gain) {
        return gain <= 0.0f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dB";
    };
    switch (c.kind)
    {
        case routecables::Kind::master: return tr ("Route to the Master: {0}", { db (c.level) });
        case routecables::Kind::send:
            return c.pre ? tr ("Send to {0} (insert {1}), pre-fader: {2}", { name, number, db (c.level) })
                         : tr ("Send to {0} (insert {1}): {2}", { name, number, db (c.level) });
        case routecables::Kind::sidechain: return tr ("Sidechain to {0} (insert {1})", { name, number });
        case routecables::Kind::receive: return tr ("Receives {0} (insert {1}): {2}", { name, number, db (c.level) });
        case routecables::Kind::sidechainIn: return tr ("Sidechain from {0} (insert {1})", { name, number });
        case routecables::Kind::plays: return tr ("Its clips play through {0} (insert {1})", { name, number });
    }
    return {};
}

ui::Hint RoutingCablesView::hintAt (juce::Point<int> position)
{
    ui::Hint h;
    const auto l = layout();
    const auto p = position.toFloat();
    if (const auto c = laidCableAt (l, p); c >= 0)
    {
        h.text = describe (l.cables[(std::size_t) c].cable) + "  " + tr ("[2xLMB] open the Mixer on it");
        return h;
    }
    if (const auto s = socketAt (l, p); s >= 0)
    {
        const auto& socket = l.sockets[(std::size_t) s];
        const auto& song = engine.getSong();
        const auto name = socket.insert == 0 ? tr ("the Master") : socket.insert > 0 ? lynx::utf8text::toJuce (projectcontents::insertName (song, socket.insert)) : juce::String();
        if (socket.tag)
            h.text = tr ("{0} (insert {1}) has no row in view  [2xLMB] open the Mixer on it", { name, juce::String (socket.insert) });
        else if (socket.track >= 0)
            h.text = tr ("Insert {0}: {1}  [LMB] show this track's cables", { juce::String (juce::jmax (0, socket.insert)), name });
        else
            h.text = name;
        return h;
    }
    h.text = tr ("Routing cables (LYNX): the selected track's route to the Master, its sends and its sidechains. Red leaves the track, blue comes in, dashed is a sidechain");
    return h;
}

void RoutingCablesView::mouseMove (const juce::MouseEvent& e)
{
    const auto hot = laidCableAt (layout(), e.position);
    if (hot != hotCable)
    {
        hotCable = hot;
        repaint();
    }
}

void RoutingCablesView::mouseExit (const juce::MouseEvent&)
{
    if (hotCable >= 0)
    {
        hotCable = -1;
        repaint();
    }
}

void RoutingCablesView::mouseDown (const juce::MouseEvent& e)
{
    const auto l = layout();
    if (const auto s = socketAt (l, e.position); s >= 0 && l.sockets[(std::size_t) s].track >= 0 && ! e.mods.isPopupMenu())
    {
        playlist.selectTrack (l.sockets[(std::size_t) s].track);
        playlist.repaint();
        repaint();
    }
}

void RoutingCablesView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto l = layout();
    auto insert = -1;
    if (const auto c = laidCableAt (l, e.position); c >= 0)
        insert = l.cables[(std::size_t) c].cable.insert;
    else if (const auto s = socketAt (l, e.position); s >= 0)
        insert = l.sockets[(std::size_t) s].insert;
    if (insert >= 0 && onOpenMixerInsert)
        onOpenMixerInsert (insert);
}
} // namespace lynx
