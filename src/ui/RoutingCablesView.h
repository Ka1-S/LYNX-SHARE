#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/RoutingCables.h"
#include "ui/HintBar.h"

namespace lynx
{
class AudioEngine;
class PlaylistComponent;

// Issue #292 (round 190sw, core/RoutingCables.h): the gutter of routing cables left of the Playlist's track headers, a
// LYNX extra (off by default). A socket on each row that shows a mixer insert (linked Playlist tracks, the Master and return
// rows); the selected track's socket is filled, and its cables leave it to the left, run down or up their lane and enter
// the other end's socket with an arrow (REAPER's "Graphical Sends" look, the issue's link). An insert with no row is a
// numbered tag at the gutter's foot. Hint bar: what the cable under the mouse is. A click on a socket selects its track; a
// double click on a cable or a tag opens the Mixer on that insert.
//
// The Playlist's area (PlaylistArea) lays it out left of the Playlist only while the extra is on; off, it is hidden and
// takes no width, so nothing is painted. The Playlist calls stale() when it paints or the song changes: the gutter repaints
// only when the rows, the selection or the routing moved (cableSignature).
class RoutingCablesView final : public juce::Component,
                                public ui::HintSource
{
public:
    RoutingCablesView (AudioEngine& engine, PlaylistComponent& playlist);

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    ui::Hint hintAt (juce::Point<int> position) override;

    void stale();                           // the Playlist painted or the song changed: repaint if anything moved
    std::function<void (int insert)> onOpenMixerInsert; // (the main window: shows the Mixer on that insert)

    // One end of a cable or a socket, laid out (local coordinates)
    struct Socket
    {
        int track = -1;   // a Playlist track (-1: a mixer row or a tag)
        int insert = -1;  // the insert it shows (-1: an unlinked track)
        juce::Point<float> at;
        bool tag = false; // an insert with no row: a numbered tag
        juce::Rectangle<float> tagBounds;
    };
    struct Laid
    {
        routecables::Cable cable;
        juce::Path path;
        juce::Point<float> arrowTip;
        bool arrowRight = true;
    };
    struct Layout
    {
        std::vector<Socket> sockets;
        std::vector<Laid> cables;
        int source = -1;      // index into sockets of the selected track's socket (-1: none shown)
        int sourceTrack = -1; // the selected track
    };
    Layout layout() const; // (also for the checks)
    std::uint64_t cableSignature() const;

private:
    int laidCableAt (const Layout& l, juce::Point<float> p) const;
    int socketAt (const Layout& l, juce::Point<float> p) const;
    juce::String describe (const routecables::Cable& c) const;
    AudioEngine& engine;
    PlaylistComponent& playlist;
    std::uint64_t paintedSignature = 0;
    int hotCable = -1;
};
} // namespace lynx
