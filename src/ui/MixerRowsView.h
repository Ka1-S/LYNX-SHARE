#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/MixerRows.h"
#include "ui/HintBar.h"
#include "ui/SlotCopyDrag.h"

namespace lynx
{
class AudioEngine;
class PlaylistComponent;

// Round 190so (issue #294, yannikthegenius; kainproctor on Discord 11-25; core/MixerRows.h): the Playlist's section of
// mixer rows, under the clip tracks (above the Pattern Blocks section when both show), as Live and Bitwig keep their return
// / effect tracks and the Master at the bottom of the arrangement. LYNX extra "Master and return rows at the bottom of the
// Playlist", off by default. One row per return insert, then the Master. A row's header sits in the Playlist's track
// header column: its colour, its name, M (mute) and S (solo; not on the Master), its volume as a thin fader with the value
// (drag, wheel, double-click = 0 dB), and the wide meter with the peak (a press on the value resets it). The lane shows
// the grid and the playhead; it holds no clips. A click on the name selects the insert in the Mixer; a double click opens
// the Mixer on it. The divider at the top drags the section's height; right-click: which rows show.
class MixerRowsView final : public juce::Component,
                            public ui::HintSource,
                            public slotdrag::Target
{
public:
    // issue #370 (round 190ua): an effect dragged from a mixer slot onto a row: a copy in its insert's first free slot
    std::pair<int, int> slotDropAt (juce::Point<int> local) const override;
    void slotDropped (const slotdrag::Payload& payload, juce::Point<int> local) override;
    MixerRowsView (AudioEngine& engine, PlaylistComponent& playlist);

    static constexpr int dividerHeight = 6;
    static constexpr int rowHeight = 48;
    int contentHeight() const; // the divider and every row

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify (const juce::MouseEvent& e, float scale) override; // (issue #290, round 190sv: the Playlist's pinch zoom)
    ui::Hint hintAt (juce::Point<int> position) override;

    void refresh();                 // the song or the rows changed
    bool step (double playheadTick); // a display frame: meters and playhead; true while a meter moves
    const std::vector<int>& insertsShown() const noexcept { return rows; }
    std::function<void (int insert)> onSelectInsert;   // (the main window: the Mixer's selection)
    std::function<void (int insert)> onOpenMixer;

    // for the shot route: the parts of row `r`
    juce::Rectangle<int> rowArea (int r) const;
    juce::Rectangle<int> muteButton (int r) const;
    juce::Rectangle<int> soloButton (int r) const;
    juce::Rectangle<int> faderArea (int r) const;
    juce::Rectangle<int> meterArea (int r) const;

private:
    int rowAt (int y) const;
    float levelsOf (int insert, int side, bool peak) const;
    AudioEngine& engine;
    PlaylistComponent& playlist;
    std::vector<int> rows;
    std::map<int, widemeter::PeakMax> peakMax;
    std::map<int, std::array<float, 4>> shownLevels; // per insert: what the meters showed (level L/R, hold L/R)
    double shownPlayhead = -1.0;
    enum class Drag { none, divider, fader };
    Drag drag = Drag::none;
    int dragRow = -1, dragStartHeight = 0;
    float dragStartVolume = 0.0f;
};
} // namespace lynx
