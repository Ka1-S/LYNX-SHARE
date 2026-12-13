#pragma once

// Braid's modulation matrix page (round 190xs). Owner decision (go-with-recommended, 0.1.35): Braid gets a matrix page
// modelled on Live's Meld matrix, so a Braid made inside LYNX can use its LFOs and modulation envelopes (before, their 52
// knobs only acted through routes an imported Meld brought along).
//
// What Live's Meld shows [SHOT 190xs raw/l03…l24, live150-*: Live 12.4.16, read on screen; drawn here by LYNX code in
// LYNX's palette]: one engine at a time (A / B); three tabs that share the same rows — Matrix (the engine's own amp
// envelope, modulation envelope, LFO 1, LFO 1 FX, LFO 2, and the voice spread), MIDI (velocity, key pitch, pitch bend,
// pressure, mod wheel, random) and MPE (velocity, note pitch bend, slide, pressure); a row per target of the engine that has
// an amount anywhere; Copy to B / Copy to A copies the tab's amounts to the other engine, Clear (Live's "X") clears them;
// cells read in percent, the pitch rows in semitones (amount × 48); right-click "Return to Default", Delete or a double-click
// set a cell to 0. LYNX adds rows from an "Add target" menu (Live adds the parameter last clicked on its panel).

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;
struct ChannelDef;
struct Song;

namespace braidmatrix
{
enum Tab { matrixTab, midiTab, mpeTab };
// the columns (Braid's source numbers) of a tab for engine k (0 = A, 1 = B)
std::vector<int> columns (int engine, int tab);
// a column's name (the same for both engines: "Amp Env", "LFO 1", "Vel"…), translated
juce::String columnName (int source);
// a cell's text as Live writes it: the pitch rows in semitones (amount × 48), the others in percent; empty for 0
juce::String cellText (int target, double amount);
// the amount a drag of `pixels` (up = positive) adds to a cell: 100 px for the full range, a tenth with Shift; snapped to
// 1 % (pitch rows: 0.1 semitone)
double dragAmount (int target, double start, int pixels, bool fine);

class Page final : public juce::Component, public juce::TooltipClient, private juce::ChangeListener
{
public:
    Page (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate, int channel);
    ~Page() override;

    static constexpr int pageWidth = 640, pageHeight = 318;

    void showEngine (int k);
    int engineShown() const noexcept { return shownEngine; }
    void showTab (int t);
    int tab() const noexcept { return shownTab; }
    // the targets listed (Braid's target numbers, engine A's 0…24 or B's 25…49): the ones with an amount, and the added ones
    std::vector<int> rows() const;
    // the engine's targets not listed yet (the Add target menu)
    std::vector<int> addable() const;
    void addRow (int target);
    double amount (int target, int source) const;
    void setAmount (int target, int source, double value, bool undoable = true);
    void copyToOther(); // Copy to B / Copy to A: this tab's amounts, one undo step
    void clearTab();    // Clear: this tab's amounts on the shown engine, one undo step
    // the cell (row index into rows(), column index into the tab's columns) on the page
    juce::Rectangle<int> cellBounds (int row, int column) const;
    // the texts this page paints or shows that do not fit their place (the text-fit check)
    juce::StringArray cutTexts() const;
    // the Add target / cell menus as items (the menu sweep): runs item `index` of the menu (0 = Add target, 1 = a cell's
    // right-click menu on the selected cell); false when it has no such item
    int menuItemCount (int menu) const;
    bool runMenuItem (int menu, int index);
    void selectCell (int target, int source);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    bool keyPressed (const juce::KeyPress& key) override;
    juce::String getTooltip() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshButtons();
    std::pair<int, int> hit (juce::Point<int> p) const; // target, source (−1 = none)
    juce::Rectangle<int> gridArea() const;
    int visibleRows() const;
    void clampScroll();
    juce::Colour engineColour() const;
    void showAddMenu();
    void showCellMenu (int target, int source);
    const ChannelDef* def() const;

    AudioEngine& engine;
    std::function<ChannelDef* (Song&)> locate;
    int channel = -1;
    int shownEngine = 0, shownTab = matrixTab, scroll = 0;
    std::vector<int> extra; // rows added with no amount yet (this page only, as Live's temporary row)
    int selTarget = -1, selSource = -1;
    int dragTarget = -1, dragSource = -1, dragStartY = 0;
    double dragStart = 0.0;
    bool dragMoved = false;
    juce::TextButton engineA { "A" }, engineB { "B" }, matrixButton, midiButton, mpeButton, addButton, copyButton, clearButton;
};
} // namespace braidmatrix

// the page for a channel's (or a Patcher node's: channel −1) Braid
std::unique_ptr<juce::Component> makeBraidMatrixPage (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate, int channel);
} // namespace lynx
