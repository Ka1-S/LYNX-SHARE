#pragma once

// Round 190vg (0.1.34 block D; core/ToolsGuide.h has the rows, the tour's stops and the saved state): LYNX's Tools guide
// and its coach mark. LYNX's own design: the dark tool-window look, the red accent.
//
//  - The guide (Help › Tools guide..., the palette's "Tools guide"): a search box, group chips (All, Windows, Toolbar,
//    Editing tools, Instruments, Effects, Help and search) and the list; each row says what the tool is, when to use it
//    and its keys; the bar under the list has Show me, How to use... (a window's guide card) and Wiki page (a built-in
//    plugin's page). Enter or a double-click = Show me.
//  - Show me: the guide closes, the window opens (as F5-F9 or its menu item would) and a ring goes round the control with
//    a small card beside it (name, what it is; Got it · Back to the guide). Nothing of it catches clicks except the
//    card's buttons; any click elsewhere closes it. No timer while it shows (it follows the window by listeners).
//  - The tour of the main windows: the same coach mark, six stops (Back · Next · Skip tour). Offered once, after the
//    first-run welcome card (a small card at the bottom: Start the tour · No thanks); Help › Tour of the main windows.

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ToolsGuide.h"

namespace lynx::toolsguide
{
// Round 190zp-a (audit K-icons 987a9c): the glyph (Icon, as an int; 0 = none) a row shows, for the wiki's page titles
// (LYNX --toolsguideglyphs writes them as pictures)
int glyphOf (const std::string& rowId);

struct Host
{
    std::function<juce::Component*()> window;                      // the main window's content
    std::function<layoutstyle::Style()> layout;                     // the layout shown now
    std::function<juce::Component* (const std::string&)> panel;    // "playlist", "clipGrid", "detail", "hintBar"... (on screen or not)
    std::function<void (const std::string&)> open;                  // "panel:<id>" / "action:<key-map id>"
    std::function<juce::String (const std::string&)> keys;          // a key-map action's keys as shown ("" = none)
    std::function<void (int)> howto;                                // a window's How to use... card (howto::Window)
    std::function<std::vector<Row>()> pluginRows;                   // the built-in instruments and effects (MainToolsGuide.cpp)
    std::function<void (const std::string&)> tryIt;                 // (round 191u) a FeatureMap entry's Try it (its tryIt text)
};

class Guide
{
public:
    // `persistent`: the state is read from and written to the settings folder (false: snapshots, tests)
    Guide (Host host, bool persistent);
    ~Guide();
    Guide (const Guide&) = delete;
    Guide& operator= (const Guide&) = delete;

    static juce::File stateFile();
    const State& state() const noexcept { return saved; }

    // every row of the layout shown now: the hand-written ones, the editing tools, the plugins
    std::vector<Row> rows (bool withPlugins = true) const; // (round 191u: false = without the plugins, the palette's guide rows)

    // --- the window
    void showWindow();
    void showWindowOn (int group); // (round 191u: Help › What LYNX can do... opens it on Group::lynxOwn, the search cleared)
    void closeWindow();
    juce::Component* windowContent() const; // (null: closed)

    // --- Show me: opens what the row needs and rings its control; false when the row is unknown
    bool showMe (const std::string& rowId, bool fromGuide = false);
    void closeCoach();
    bool coachShowing() const;

    // --- the tour
    void offerTour();          // the first-run card (once: State::tourOffered)
    void startTour();          // Help › Tour of the main windows
    void skipTour();
    int tourStep() const noexcept { return stop; } // -1: no tour; 0..5 a stop
    int tourStopCount() const;

    // --- checks and shots
    juce::Component* locate (const Row& row) const;              // its control on screen now (null: none)
    juce::Component* coachTargetForCheck() const;
    juce::Rectangle<int> ringForCheck() const;                   // in the coach mark's window
    juce::Component* cardForCheck() const;
    juce::Component* layerForCheck() const;
    void clickForCheck (const juce::String& button);             // "gotIt", "guide", "next", "back", "skip", "start", "noThanks"
    void setQueryForCheck (const juce::String& query, int group); // in the open window
    int listedForCheck() const;                                  // rows the open window lists
    juce::StringArray rowMenuForCheck (int row) const;           // round 190yv (cc2a29): a listed row's right-click menu items
    juce::StringArray detailsForCheck() const;                   // round 190zc-D (9df309): the detail pane's what / when / where
    bool chipEnabledForCheck (int group) const;                  // round 190zc-D (f8d158): a group chip can be clicked (-1 = All)
    void settleForCheck();                                       // runs a pending Show me retry now

    class Window;
    class Card;
    class Layer;

private:
    enum class Mode { none, showMe, tour, offer };
    void showCoach (Mode mode, const Row* row, juce::Component* target);
    juce::Component* openAndLocate (const Row& row);
    void place();
    void retry();
    void save();
    void tourGo (int index);

    Host host;
    bool persistent;
    State saved;
    Mode mode = Mode::none;
    int stop = -1;
    bool backToGuide = false;
    Row shownRow;
    juce::Component::SafePointer<juce::Component> target, shownIn;
    std::unique_ptr<Card> card;
    std::unique_ptr<Layer> layer;
    class Follow;
    std::unique_ptr<Follow> follow;
    class Retry;
    std::unique_ptr<Retry> retryTimer;
    std::string pendingRow;
    bool pendingTour = false;
    // what the window showed last (Back to the guide opens it the same way)
    juce::String lastQuery;
    int lastGroup = -1;
    std::string lastSelected;
    juce::Component::SafePointer<juce::Component> windowContentPtr;
};
} // namespace lynx::toolsguide
