#pragma once

#include <array>
#include <functional>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ToolbarLayout.h"
#include "core/TrackHeaderLayout.h" // round 190ss (Customize › Track header)
#include "ui/MenuEditorPage.h"         // round 190tr (Customize › Menus, #300)
#include "engine/AudioEngine.h"
#include "ui/Icons.h"
#include "ui/MotionOverlay.h"
#include "ui/HintBar.h"
#include "ui/ValueControl.h"

// Widgets of the main toolbar (docs/WORKFLOW_FL.md section 5.1), each with its own hint: the song position
// slider, the time display, master volume and pitch, the CPU / memory / polyphony meter and the output
// monitor. Laid out by MainComponent::resized().
namespace lynx::toolbar
{
// A thin slider under the time display: where the playhead is in the song (Song mode) or in the
// current pattern (Pattern mode). Click or drag to move the playhead; the wheel moves it by a bar.
class SongPositionBar final : public juce::Component,
                              public ui::HintSource
{
public:
    explicit SongPositionBar (AudioEngine& e);
    void update(); // from the main window's timer
    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    double length() const;
    double position() const;
    void seekTo (int x);
    juce::Rectangle<float> track() const;
    AudioEngine& engine;
    double shownFraction = -1.0;
    std::uint64_t shownRange = 0; // (round 192e: the Piano roll's range as drawn, packed)
    // round 190yt (190yp's D6: Song::songLength walks every clip; this bar asked it at every timer tick): the length kept
    // for the engine's publish / open count, the mode and the current pattern it was worked out for
    mutable double lengthKept = 1.0;
    mutable std::uint64_t lengthPublish = ~std::uint64_t { 0 }, lengthOpen = 0;
    mutable int lengthMode = -1, lengthPattern = -2;
    bool dragging = false;
};

// Round 190yl (audit C-liveArrangement 2c7ece, capture 190yl L2): Live's Loop Start and Loop Length boxes in the
// Clip-launch control bar, around the Punch-In / Loop / Punch-Out switches ("3. 1. 1" and "4. 0. 0": bars. beats.
// sixteenths, the start counted from 1, the length from 0). A vertical drag moves the part under the mouse (bars, beats or
// sixteenths), a double-click types the value; with no loop yet the boxes are dimmed and the first edit makes one.
class LoopField final : public juce::Component,
                        public ui::HintSource
{
public:
    enum class Kind { start, length };
    LoopField (AudioEngine& e, Kind k);
    void update();
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    void typeIn(); // the box that asks for the value (a double-click, the "⋯" menu's row)
    // "3. 1. 1" (a start, from 1) or "4. 0. 0" (a length, from 0); `bar` / `beat` in ticks (a sixteenth is ppq / 4)
    static juce::String format (std::int64_t ticks, bool length, std::int64_t bar, std::int64_t beat);
    // the ticks of "3.1.1" / "4" / "2.2" (a start counts from 1, a length from 0); nullopt when it isn't one
    static std::optional<std::int64_t> parse (const juce::String& text, bool length, std::int64_t bar, std::int64_t beat);
    juce::String textForSnapshot() const;

private:
    std::int64_t value() const;  // the start or the length, in ticks (a default range when there is no loop)
    void set (std::int64_t ticks); // one undo step
    AudioEngine& engine;
    Kind kind;
    juce::String shown;
    int dragPart = 0;          // 0 bars, 1 beats, 2 sixteenths
    std::int64_t dragFrom = 0; // the value at the press
};

// The time display: bar : beat : step, minutes : seconds : hundredths or SMPTE time code (a click switches; the
// right-click menu picks the mode and the SMPTE frame rate, as FL's time display menu).
class TimeDisplay final : public juce::Component,
                          public ui::HintSource
{
public:
    explicit TimeDisplay (AudioEngine& e) : engine (e)
    {
        setRepaintsOnMouseActivity (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    juce::PopupMenu buildMenu(); // the right-click menu (modes, SMPTE rates), as showMenu shows it
    void update();
    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& e) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    bool showsTime() const noexcept { return mode == Mode::clock || mode == Mode::smpte; }
    juce::String textForSnapshot() const { return text(); } // round 190kn (--details190knshot)
    juce::PopupMenu secondaryUnitMenu(); // round 190so (#343): "Secondary time unit" (also the second readout's right-click)
    // round 190iv: the Simple capsule's time segment, or Live's 17 px position box ("1. 1. 1"); FL's look is unchanged
    void setLook (toolbarlayout::Look l);

    enum class Mode
    {
        bars,  // the Pattern toolbar: FL's B:S:T ("1:01:00", round 190jo FM-6); the other looks: bar : beat : step
        clock,
        smpte,
        beats  // round 190jo: LYNX's "1 : 1 : 1" (bar : beat : step) kept in the Pattern toolbar's menu
    };

    juce::String textFor (Mode m) const; // round 190so: the readout in another mode (the second readout, #343)

private:
    juce::String text() const;
    void showMenu();
    void paintLook (juce::Graphics& g);
    toolbarlayout::Look look = toolbarlayout::Look::fl;
    AudioEngine& engine;
    juce::String shown;
    juce::uint32 shownAt = 0; // (round 190jo) when `shown` last changed: the B:S:T ticks repaint at most every 100 ms
    bool red = false;           // (round 190jj) the Simple capsule's recording / count-in time
    double linkProgress = -1.0; // (round 190gl) the Link session's progress bar while the transport waits / is stopped
    // (round 190kz) the FL look's fitted digit height and caption width, worked out again only when the readout's length,
    // the box or the mode change (the digits are a monospaced font): shaping the text twice per paint was ~4 % of the
    // message thread while playing
    struct Fit
    {
        int length = -1, width = -1, height = -1, mode = -1;
        float scale = 0.0f, digits = 0.0f, caption = 0.0f;
    } fit;
    Mode mode = Mode::bars;
    int smpteRate = 5; // timecode::rates index (30 fps)
};

// Round 190so (issue #343, LYNX extra "A second time readout beside the song position", off): the song position in a second
// unit beside the time display (REAPER's "Secondary time unit", Logic's two-line display); the main display is unchanged.
// A click steps the unit (time, SMPTE, bars), the right-click menu is the time display's "Secondary time unit".
class SecondaryTime final : public juce::Component,
                            public ui::HintSource
{
public:
    explicit SecondaryTime (TimeDisplay& m) : main (m)
    {
        setRepaintsOnMouseActivity (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void update();
    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& e) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    juce::String textForSnapshot() const { return main.textFor (modeNow()); }

private:
    TimeDisplay::Mode modeNow() const;
    TimeDisplay& main;
    juce::String shown;
    juce::uint32 shownAt = 0;
};

// Master volume (the Master insert's fader) or master pitch (cents, Song::masterPitch): a small knob with
// its name and value beside it.
class MasterKnob final : public juce::Component,
                         public ui::HintSource
{
public:
    enum class Kind
    {
        volume,
        pitch
    };

    MasterKnob (AudioEngine& e, Kind k);
    void update(); // repaints when the song's value changed
    // Round 190jj (capture190ji §1c, shots/bl-c-headers-and-master-meter.png): in the Simple top bar the master volume is
    // BandLab's: a speaker, a slider whose rail is the master meter (two thin bars, left over right, green to yellow,
    // falling in ~0.6 s with no peak hold, a short stub at rest) and the value in dB. Other looks keep the knob.
    void setLook (toolbarlayout::Look l);
    bool isSlider() const noexcept { return look == toolbarlayout::Look::simple && kind == Kind::volume; }
    // round 190oa (DF-21, owner decision F1): outside Simple the volume knob is FL's main (monitor) volume, the song's
    // mainVolume on the device output; Simple's BandLab slider stays the Master insert's fader
    bool monitor() const noexcept { return kind == Kind::volume && ! isSlider(); }
    // one frame of the meter (the main window's 30 Hz timer, Simple only): repaints the rail when a bar moved a pixel
    void tickMeter (double nowMs);
    static constexpr int sliderWidth = 196; // speaker 20 + rail 112 + value 64
    juce::Rectangle<float> sliderRail() const;
    std::array<float, 2> meterForSnapshot (std::array<float, 2> levels) { meter = levels; repaint(); return meter; }
    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    ui::ValueSpec spec() const;
    double value() const;
    void setValue (double v);
    bool available() const;
    AudioEngine& engine;
    Kind kind;
    ui::ValueDrag drag;
    double shown = -1.0;
    toolbarlayout::Look look = toolbarlayout::Look::fl;
    std::array<float, 2> meter {};        // the bars shown, as rail fractions (the fader law: 0 dBFS at the 0 dB mark)
    std::array<int, 2> meterPixels { -1, -1 };
    double meterMs = -1.0;
    bool sliderDrag = false;
    void paintSlider (juce::Graphics& g);
    void setFromRail (float x);
};

// A small light that blinks while MIDI arrives from the enabled input devices (like FL's MIDI activity light).
// A click reconnects the MIDI inputs (closes and opens them again).
class MidiActivityLight final : public juce::Component,
                                public juce::SettableTooltipClient,
                                public ui::HintSource
{
public:
    // `count` = the engine's running count of received messages; call ~30 times a second. Round 190ld (FL's Sync
    // indicator colours, manual "Toolbar panels"): `projectLinked` / `globalLinked` = the engine's counts of messages a
    // project link / a global link took: orange = handled by a project link, blue = by a global link, green = used by
    // no link, grey = nothing.
    void update (std::uint32_t count, const juce::StringArray& activeInputs, std::uint32_t projectLinked = 0, std::uint32_t globalLinked = 0);
    // FL's MIDI Sync light (round 190ld): "Blinks at the beginning of each beat and signals blue at the beginning of each
    // bar" while master sync is sent (FL: "works only when the Enable MIDI Output option ... is checked")
    void beat (bool barStart);
    enum class Kind : std::uint8_t { unhandled, project, global, beat, bar };
    Kind litKind() const noexcept { return kind; }
    bool isLit() const noexcept { return litFrames > 0; }
    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& e) override;
    ui::Hint hintAt (juce::Point<int> position) override;

    std::function<void()> onReconnect;

private:
    std::uint32_t lastCount = 0, lastProject = 0, lastGlobal = 0;
    bool seenCount = false;
    int litFrames = 0;
    Kind kind = Kind::unhandled, paintedKind = Kind::unhandled;
    juce::StringArray inputs;
};

// CPU load, memory used by LYNX and the polyphony (notes sounding now), in two rows.
class PerformanceMeter final : public juce::Component,
                               public ui::HintSource
{
public:
    void setValues (double cpu01, std::int64_t memoryBytes, int polyphony);
    static inline std::int64_t benchMemory = 0; // round 191d (notes C3): --paintbench's frozen RAM read-out (0 = live)
    // Real-time health (REA round 87): callbacks that missed their deadline (the crackles), the highest load since
    // the last update and the heaviest channels / effects ("name 12%").
    // `deviceUnderruns`: the driver's own count (−1: it does not report one), shown like FL's "N underruns".
    void setRealtime (std::uint64_t overDeadline, std::uint64_t lateCalls, double peakLoad, const juce::StringArray& heaviest,
                      int deviceUnderruns = -1);
    // After dropouts on Windows shared mode: the ASIO driver to suggest (round 160; empty = none)
    void setDriverTip (const juce::String& asioDriver) { driverTip = asioDriver; }
    // Round 190xv (pro audit DET:47): the open device's buffer, so the hint says what the deadline is ("256 samples =
    // 5.8 ms at 44,100 Hz"); 0 = no device
    void setDeviceBuffer (int samples, double sampleRate) { bufferSamples = samples; bufferRate = sampleRate; }
    // Round 190gg (B5): the dropouts since the start, the last one's time and cause (ui/PluginMonitorWindow.h
    // describeDropouts), at the end of the CPU hint
    void setDropouts (const juce::String& text) { dropoutText = text; }
    // Round 190ok (owner decision D1): an imported FL project with Smart disable off on most of its effects and a heavy
    // stopped load: the tip that points at Tools › Macros › "Switch smart disable for all plugins" (empty = none)
    void setSmartDisableTip (const juce::String& text) { smartTipText = text; }
    const juce::String& smartDisableTip() const noexcept { return smartTipText; }
    // Round 190of (P24, the split CPU meter): render-ahead's counters (core/RenderAhead.h Stats liveNs / aheadNs /
    // audioNs, counted up); the hint shows the live part and the part rendered ahead since the last call
    void setSplit (std::uint64_t liveNs, std::uint64_t aheadNs, std::uint64_t audioNs);
    double liveShare() const noexcept { return splitLive; }   // (tests / shots: the last figures, 1 = one core)
    double aheadShare() const noexcept { return splitAhead; }
    // round 190iv: Live's CPU box ("26 %" over an orange load bar, 54 x 17); FL's look is unchanged
    void setLook (toolbarlayout::Look l);
    void paint (juce::Graphics& g) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    // round 190kn (FL's CPU panel, DF-26 / 27 / 28): a double-click opens the Plugin performance monitor; right-click: the
    // refresh rate (Slow / Medium / Fast, FL's names) and the monitor; the bar's box carries FL's running CPU graph.
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    juce::PopupMenu makeMenu(); // the right-click menu (shots)
    std::function<void()> onOpenMonitor, onRefreshChanged;
    // Round 190zo-C (ledgers M-memory:3.0:79df70, E-streaming:2.0:3771c3): a click on the RAM readout (LYNX extra; a
    // double-click still opens the monitor, FL's gesture) opens what the memory is made of. The main window fills the
    // engine's parts; the meter adds the processes' own figures.
    struct MemoryParts
    {
        std::int64_t samplesRam = 0, stretchedRam = 0, mapped = 0, mappedResident = -1, undo = 0, ramBudget = 0, diskCache = -1;
        int samples = 0, mappedCount = 0, budgetMapped = 0, undoSteps = 0;
        // the meter's own: this process's working set, its helper processes' (plugin sandboxes, bridges) and how many
        std::int64_t self = 0, children = 0;
        int childCount = 0;
    };
    std::function<MemoryParts()> memoryParts;
    std::function<std::int64_t()> diskCacheBytes; // (slow: called on a background thread)
    std::function<void()> onOpenCacheSettings;
    void mouseUp (const juce::MouseEvent& e) override;
    void showMemoryBreakdown();
    std::unique_ptr<juce::Component> makeMemoryBreakdown(); // (its content; tests / shots)
    MemoryParts currentMemoryParts() const; // (tests / shots)
    // the rows the breakdown shows: {name, value, note} (English names through tr; tests / shots read them)
    static std::vector<std::array<juce::String, 3>> breakdownRows (const MemoryParts& parts);
    static int childProcessCount(); // the helper processes processTreeMemoryBytes counted last
    enum Refresh { slow, medium, fast };
    static inline int refresh = medium;   // saved in the UI options ("cpuRefresh")
    // round 190ld: FL's "Misc" radio pair, what the panel's second number shows: the voice count (FL's default) or the
    // frames per second of the display (LYNX: frames in which something on screen moved). Saved ("cpuView").
    enum SecondView { voiceCount, framesPerSecond };
    static inline int secondView = voiceCount;
    void setFramesPerSecond (int fps);
    // FL's info lines under Misc ("Handles: 753 (GDI) / 569 (USER)", "Threads: 41"): this process's own counts
    static int threadCount();
    static std::pair<int, int> guiHandles(); // {GDI, USER}; {-1, -1} where the OS has no such count
    static int refreshTicks() noexcept { return refresh == slow ? 16 : refresh == fast ? 4 : 8; } // of the main 30 Hz timer
    static constexpr int historySize = 96; // the running graph's points (one per update; 25 s at Medium)
    juce::Rectangle<float> graphArea() const; // (tests / shots; empty in the Live look)
    int historyCount() const noexcept { return cpuHistoryCount; }

    static std::int64_t processMemoryBytes(); // working set of this process (0 if unknown)
    // round 190yf (M-memory): the working set of this process and of the processes it started (bridged plugin hosts,
    // helpers), as the perf harness counts it; the toolbar's RAM readout. Message thread. Round 191p: the processes are
    // listed again only after this process started a program, every 30 s, or with `fresh` (core/TreeListing.h)
    static std::int64_t processTreeMemoryBytes (bool fresh = false);
    static int processTreeListings(); // (round 191p: how many listings so far; the self-test)
    static std::int64_t processPrivateBytes(); // memory only this process holds (Windows: private bytes; else the working set)

private:
    std::uint64_t overDeadline = 0, lateCalls = 0, underruns = 0;
    int deviceUnderruns = -1;
    juce::String driverTip, dropoutText, smartTipText;
    int bufferSamples = 0; // (round 190xv)
    double bufferRate = 0.0;
    double peakLoad = 0.0;
    juce::StringArray heaviest;
    juce::uint32 lastGlitchAt = 0; // ms counter of the last new over-deadline callback (0 = none)
    double cpu = 0.0, cpuSmoothed = 0.0;
    std::uint64_t lastLiveNs = 0, lastAheadNs = 0, lastAudioNs = 0; // (round 190of)
    double splitLive = 0.0, splitAhead = 0.0;
    toolbarlayout::Look look = toolbarlayout::Look::fl;
    std::int64_t memory = 0;
    int voices = 0, peakVoices = 0, fps = 0;
    std::array<float, historySize> cpuHistory {}; // oldest first (round 190kn)
    int cpuHistoryCount = 0;
    juce::int64 paintedSignature = -1;
    bool glitchShown = false;
    int clickSerial = 0; // (round 190zo-C: a second click of a double-click cancels the breakdown its first one asked for)
    juce::Rectangle<float> barBox() const;
};

// The output: a display of what is heard and a peak meter (red after clipping, for a while). Like FL's
// output panel, the display has modes (right-click menu, or a click steps through them): the oscilloscope,
// a long scrolling view of the level, and a spectrum (low frequencies on the left).
// FL's Chord detection panel (round 181b, REA_rodada181b.md): names the chord being played on MIDI and the typing
// keyboard, and the notes selected in the Piano Roll. Right-click: chord style and display delay.
class ChordPanel final : public juce::Component,
                         public ui::HintSource
{
public:
    void setText (const juce::String& newText);
    const juce::String& getText() const { return text; }
    std::function<void()> onMenu;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    juce::String text { "---" };
};

// Round 190ss (#306, LYNX extra; hidden by default): the project's working time as Project info counts it (FL's Settings ›
// Info "working time": the saved total plus this session), "WORKING TIME" over h:mm:ss, "since save h:mm:ss" under it. It
// repaints once a second, only while it is on the screen (no timer otherwise). A click opens its menu (onMenu).
class WorkTimePanel final : public juce::Component,
                            public ui::HintSource,
                            private juce::Timer
{
public:
    std::function<double()> totalSeconds, sessionSeconds;
    std::function<void()> onMenu;
    static juce::String format (double seconds); // "1:23:45" / "0:12:05"
    void update();

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override { visibilityChanged(); }
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    void timerCallback() override { update(); }
    juce::String total, session;
};

// Round 190ss (#352, LYNX extra): the actions pinned from the command palette, as text chips: in their own row under the
// toolbar (`rows` = 1; shown only while something is pinned) or as the "Pinned actions" toolbar panel (`rows` = 2). The
// chips are painted here (no child per pin); their states (lit = a switch that is on, greyed = can't run now) are asked
// for when the bar shows, when the mouse comes over it, after a click, and when the song changes (MainComponent).
// Round 190xm (LYNX's own): #425 a chip shows its action's shortcut after its name (dimmer, as the command palette; the
// first thing left out when the chip is squeezed), #430 a pin's own colour, #438 a run flashes the chip in the accent
// (a ~1 s fade; a timer only while one fades), #458 pin pages: the bar shows one page's pins (setPins with their indices
// in the layout), with the page arrows and numbers at its right end while there are two or more pages.
class PinnedBar final : public juce::Component,
                        public ui::HintSource,
                        public ui::QuickTipSource,
                        private juce::Timer
{
public:
    struct State
    {
        bool enabled = true, lit = false;
        juce::String why;  // the hint when it can't run
        juce::String keys; // round 190xm (#425): its shortcuts ("" = none), the first one first, three spaces between them
                           // (round 193b, #561: all of them)
        juce::String function; // round 192e (#553): what it runs, by the function's own name (a renamed pin's tooltip)
    };
    // the pins the bar shows (one page's); `indices`: their places in the layout's pins (empty: 0, 1, 2...). The callbacks
    // get those places (onRun, onMenu, onPinToPage); onMove and onMore get the chips' places on the page.
    void setPins (const std::vector<toolbarlayout::Pin>& pins, std::vector<int> indices = {});
    void setRows (int rows);
    void setStates (std::vector<State> states); // (one per chip shown)
    // round 190xm (#458): `count` pages (1: no page control), `shown` the page shown, their names ("" = "Page N")
    void setPages (int count, int shown, juce::StringArray names = {});
    void setShowKeys (bool on); // (#425: Layout::pinKeys)
    void flash (int pinIndex);  // (#438: the pin just ran)
    bool hasPins() const noexcept { return ! names.isEmpty(); }
    int idealWidth (int height) const;          // the one-row bar: every chip; the panel: its two rows
    int chipAt (juce::Point<int> p) const;      // -1: none
    juce::Rectangle<int> chipBounds (int index) const;
    int pinIndexOf (int chip) const noexcept { return juce::isPositiveAndBelow (chip, (int) pinIndex.size()) ? pinIndex[(std::size_t) chip] : -1; }
    std::function<void (int)> onRun, onMenu;    // a pin's index
    std::function<void()> onBarMenu;            // a right-click beside the chips
    std::function<void()> onWantStates;         // asks the owner to call setStates
    std::function<void (int from, int to)> onMove; // a chip dragged sideways
    std::function<void (int first)> onMore;     // the "»" chip: the pins from `first` on did not fit
    std::function<void (int page)> onPage;      // (#458) a page arrow or number clicked, or the wheel over them
    std::function<void()> onPageMenu;           // (#458) a right-click on the page control
    std::function<void (int pin, int page)> onPinToPage; // (#458) a chip dropped on a page number
    bool framed = false;                        // the Grouped look: the row in a raised frame
    bool caption = true;                        // the row's "PINNED" caption (not on the one-row toolbar's panel)
    int firstHidden() const noexcept { return firstCut; } // -1: every chip shows
    // (checks) the page control's parts: -10 previous, -11 next, -100 - n page n; -1 none
    int pagePartAt (juce::Point<int> p) const;
    juce::Rectangle<int> pagePartBounds (int part) const;
    bool keyShownForCheck (int chip) const noexcept { return juce::isPositiveAndBelow (chip, (int) keyShown.size()) && keyShown[(std::size_t) chip]; }
    bool keyRoomForCheck (int chip) const; // (shown, and its room holds the whole text)
    juce::String keysShownForCheck (int chip) const { return keyShownForCheck (chip) ? keysShown (chip) : juce::String(); } // (#561)
    float flashLevelForCheck (int chip) const;
    int pageControlWidth() const;               // 0: no page control
    int captionLead() const;                    // (round 190xm) the "PINNED" caption's room (its translation's width)

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override; // (#458: over the pages)
    ui::Hint hintAt (juce::Point<int> position) override;
    // round 192e (#553): a pin's whole name, the function's own name when it was renamed, and its shortcut, also when the
    // row doesn't show shortcuts or cuts the name; round 193b: every shortcut (#561) and the user's note below (#553)
    juce::String quickTipAt (juce::Point<int> position, juce::Rectangle<int>& target) const override;

private:
    void layoutChips();
    void layoutChips (bool allKeys); // (round 193b, #561) true: every shortcut of each pin, false: the first and "..."
    juce::String keysShown (int chip) const;
    void timerCallback() override;
    juce::StringArray names, ids, notes; // (notes: round 193b, #553)
    bool everyKey = true;                // (#561) as laid out
    std::vector<int> pinIndex;              // chip -> the pin's index in the layout
    std::vector<juce::Colour> colours;      // (#430) transparent: none
    std::vector<State> states;
    std::vector<juce::Rectangle<int>> chips;
    std::vector<bool> keyShown;             // (#425) the chip has room for its shortcut
    std::vector<std::pair<int, double>> flashes; // (#438) pin index, start (ms)
    int rows = 1, hover = -1, pressed = -1, dragTo = -1, firstCut = -1, dragPage = -1;
    int pageCount = 1, pageShown = 0;
    juce::StringArray pageNames;
    bool showKeys = true;
    juce::Rectangle<int> moreChip, pageArea;
    std::vector<std::pair<int, juce::Rectangle<int>>> pageParts; // (#458) part id, bounds
    bool dragging = false;
};

// The project key (round 184a S11, design §3.1; LYNX's own panel): "Key" over the key's name ("A minor", "none"). A click
// opens the Key menu (root, scale, None, Guess from notes). Hidden by default; the Simple and Clip-launch workflows show it.
class KeyPanel final : public juce::Component,
                       public ui::HintSource
{
public:
    KeyPanel() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void setText (const juce::String& keyName); // "" = no key
    const juce::String& getText() const { return text; }
    std::function<void()> onClick;
    // round 190iv: BandLab's Key capsule ("D min"; "Key" while none) in Simple, Live's key box in Clip-launch
    void setLook (toolbarlayout::Look l);
    // Round 190oo (O-5, core/LiveScaleControl.h): Live's three-part scale control, in the Live look while
    // livescale::shown is on. `on`: a key is set; `root` / `mode`: what the choosers show (the last key while off).
    void setScaleParts (bool on, const juce::String& root, const juce::String& mode);
    bool threeParts() const noexcept;
    // a left click on one of the three parts (0 the switch, 1 the root, 2 the mode); a right click still runs onClick
    std::function<void (int part)> onPart;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseMove (const juce::MouseEvent&) override; // (round 190oo: the hovered part)
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    juce::String text;
    toolbarlayout::Look look = toolbarlayout::Look::fl;
    bool scaleOn = false;
    juce::String rootText { "C" }, modeText { "Major" };
    int hoveredPart = -1;
    void paintThreeParts (juce::Graphics& g);
};

// Ableton Link's switch (round 190gl), as the reference DAW's control bar has it (its manual's "The Link Toggle in the
// Control Bar"): "Link" while off; on, the number of other peers ("0 Links", "1 Link", "2 Links"), lit; the arrow beside
// it opens the drop-down (Link on / off, Configure Link...). In FL's Pattern layout it is LYNX's own small switch,
// hidden until the user shows it (Settings › Link › Show Link Toggle, or the toolbar's edit mode).
// Live's phase-nudge buttons (round 190mv, DL-51; capture 190mv B2, live-phase-nudge.png): a 16 px box with four upright
// bars, no box at rest, grey under the mouse, orange (255,194,129) with black bars while held. Held, the song runs a
// little slower (down) or faster (up) — Live's "Temporarily decrease / increase song tempo to synchronize to external
// music"; let go, the tempo is back. Clip-launch layout only.
class PhaseNudge final : public juce::Component,
                         public ui::HintSource
{
public:
    PhaseNudge (AudioEngine& e, bool up) : engine (e), faster (up) { setRepaintsOnMouseActivity (true); }
    ~PhaseNudge() override { release(); }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { release(); }
    ui::Hint hintAt (juce::Point<int>) override;
    bool isHeldForTests() const noexcept { return held; }

private:
    void release();
    AudioEngine& engine;
    bool faster;
    bool held = false;
    double base = 0.0;
};

class LinkToggle final : public juce::Component,
                         public ui::HintSource
{
public:
    explicit LinkToggle (AudioEngine& e) : engine (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void()> onConfigure; // "Configure Link...": Settings › Link
    void update();                     // the main window's timer: peers, on / off
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    ui::Hint hintAt (juce::Point<int> position) override;
    static int idealWidth (int height);
    juce::String text() const;         // what the switch shows now (tests)
    juce::PopupMenu makeMenu();        // the drop-down (shots)
    void setLook (toolbarlayout::Look l); // round 190iv: Live's 17 px box in the Clip-launch control bar

private:
    static constexpr int arrowWidth = 12;
    // the switch's box: a short row in the middle of the toolbar's height (as small as the reference's toggle)
    juce::Rectangle<int> boxArea() const { return getLocalBounds().withSizeKeepingCentre (getWidth(), juce::jmin (getHeight(), 20)); }
    juce::Rectangle<int> arrowArea() const { return boxArea().removeFromRight (arrowWidth); }
    void showMenu();
    AudioEngine& engine;
    bool on = false;
    int peers = 0;
    toolbarlayout::Look look = toolbarlayout::Look::fl;
};

// The chord near the hint bar (View › Toolbars): outlined text with no box, over whatever is below the bar, as in FL.
class ChordHint final : public juce::Component
{
public:
    ChordHint() { setInterceptsMouseClicks (false, false); }
    void setText (const juce::String& newText);
    void paint (juce::Graphics& g) override;

private:
    juce::String text;
};

class OutputMonitor final : public juce::Component,
                            public ui::HintSource
{
public:
    explicit OutputMonitor (AudioEngine& e) : engine (e)
    {
        gpuDisplay.setLive (true);
        gpuDisplay.onHidden = [this] { repaint(); }; // (the overlay went by itself: the view paints the display again)
    }
    // one display frame (round 174e: at the display's refresh; the falloffs and the long view's scroll go by time, as
    // they did at 30 Hz). Returns true while the display moves (false once a silent output has fallen to zero).
    bool update (double nowMs);
    void paint (juce::Graphics& g) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    void mouseDown (const juce::MouseEvent& e) override;
    // round 190kn (FL's output panel, DF-23 / DF-25): the left / right peak bars beside the display, and the level at
    // the pointer when it is over them (FL: "hovering your cursor over most peak meters will show the value at the
    // pointer position"). Public for the shot route and tests.
    juce::Rectangle<float> barsArea() const;
    juce::Rectangle<float> barArea (int side) const;
    static float levelAt (float x01) noexcept;        // the bar's position 0..1 -> dB (-60..0)
    void setSidesForShot (float left, float right, bool clipLeft, bool clipRight);

    enum Mode
    {
        oscilloscope,
        longView,
        spectrum,
        modeCount_
    };
    static constexpr int modeCount = (int) modeCount_;
    static inline int mode = oscilloscope; // shared by every instance; saved in the UI options
    // FL's Oscilloscope › "Stereo" (round 190mv, DF-24; capture 190mv A8: off = one line, on = the left side above the right,
    // each its own line): saved in the UI options
    static inline bool stereoScope = false;
    void setScopeSidesForShot (float leftPhase, float rightPhase); // (--details190mvshot: two sines)
    static juce::String modeName (int m);
    // issue #419 (round 190vm, yannikthegenius): what the scope draws of the output it copied. A value that is not a number
    // (a plugin's NaN / infinity) becomes 0 (it drew a line from top to bottom on a repaint of the stopped display), and a
    // level under what can show (scopeVisible, -80 dB: a noise floor, denormals) becomes the flat line (it moved by
    // fractions of a pixel between repaints: the display flickered between a dash and a cross while nothing played).
    // Returns the level (the largest magnitude).
    static constexpr float scopeVisible = 1.0e-4f;
    static float steadyScope (std::array<float, 1024>& samples, std::array<float, 1024>& side) noexcept;
    std::function<void()> onModeChanged;   // the main window saves the choice

    // diagnostics (LYNX_OVERLAY_STATS / --selftest): frames this display showed on the GPU overlay instead of a repaint
    static std::atomic<int>& overlayFrames();

private:
    void setMode (int newMode);
    // Round 190kz: while it moves, the whole display (background, meter, scope) is a picture on the GPU overlay
    // (ui/MotionOverlay: a DirectComposition visual over the main window) painted in software each frame, so the main
    // window runs no Direct2D frame and no present for it. Profiled (Windows, Thief playing, toolbar at the display's
    // rate): the main window's frames were ~58 % of the message thread's cycles (EndDraw 28 %, the display's paint 11 %,
    // present 11 %), nearly all for this display. The repaint stays the fallback whenever the overlay cannot show it
    // (another platform, drawing with the CPU, something in front of it). LYNX_SCOPE_OVERLAY=0: always the repaint.
    void frameChanged();      // the display's picture changed this frame: on the overlay, else a repaint
    void stopOverlay();       // it stopped moving: the view paints itself again
    void paintDisplay (juce::Graphics& g, bool software);
    ui::MotionOverlay gpuDisplay { *this, [this] (juce::Graphics& g, float x) {
        g.addTransform (juce::AffineTransform::translation (x, 0.0f));
        paintDisplay (g, true);
    } };
    std::uint64_t overlayKey = 0; // a new value each frame: the overlay paints its picture again
    juce::Path wave;              // the scope's path, its storage kept from frame to frame
    AudioEngine& engine;
    std::array<float, 1024> samples {};
    std::array<float, 1024> sideSamples {}; // (round 190mv: Stereo)
    juce::Image scopeImage, scopeNative; // the oscilloscope's stroke, drawn in software, and its copy for the window (round 174e2)
    std::array<float, 256> history {};     // long view: one peak per 1/30 s, oldest first
    std::array<float, 128> bands {};       // spectrum: smoothed level per band, 0..1
    float peak = 0.0f, held = 0.0f;
    std::array<float, 2> sidePeak {}, sideHeld {};   // (round 190kn) the stereo bars: falling peak and hold line per side
    std::array<float, 2> sideMax {};                 // (round 190so, #294) the highest peak per side since a reset
    juce::Rectangle<float> valuesArea() const;       // (round 190so) the numbers beside the bars (empty: the extra is off)
    std::array<double, 2> sideHoldMs {}, sideClipMs {};
    float column = 0.0f;                   // the long view's next column: the loudest frame since the last one
    double holdMs = 0.0, clipMs = 0.0, columnMs = 0.0, lastMs = 0.0;
    double silentMs = 0.0; // how long the output has been silent: once everything has decayed, no more repaints
};

// --- round 190iv: the Simple top bar's and the Clip-launch control bar's own fields ------------------------------------
// The song's time signature ("4 / 4"): a segment of the Simple tempo capsule (BandLab) or Live's 17 px box. A click opens
// the signatures (the Pattern menu's "Song time signature" list). update() from the main window's timer repaints only
// when the signature changed.
class SignatureBox final : public juce::Component,
                           public ui::HintSource
{
public:
    explicit SignatureBox (AudioEngine& e) : engine (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void setLook (toolbarlayout::Look l);
    void update();
    juce::String text() const;
    juce::PopupMenu makeMenu();
    juce::PopupMenu simpleMenu (bool numerator); // round 190ol (P6): the Simple look's two BandLab lists
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    AudioEngine& engine;
    juce::String shown;
    int shownSignature = -1;
    toolbarlayout::Look look = toolbarlayout::Look::live;
};

// Live's global launch quantisation ("1 Bar ▾") in the control bar (it was the clip grid's footer box, design190ia CL-25).
class QuantBox final : public juce::Component,
                       public ui::HintSource
{
public:
    explicit QuantBox (AudioEngine& e) : engine (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void update();
    juce::String text() const;
    juce::PopupMenu makeMenu();
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    AudioEngine& engine;
    juce::String shown;
    int shownQuant = -1;
};

// The Simple top bar's "Last saved" status (design190ia SG-17; BandLab's "Last Saved" at its top right): a 14 px icon
// before the text, the whole item a 24 px pill that saves (Ctrl+S). Four states (toolbarlayout::SaveState).
class SaveStatus final : public juce::Component,
                         public ui::HintSource
{
public:
    SaveStatus() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void set (toolbarlayout::SaveState state, const juce::String& text); // repaints only on a change
    toolbarlayout::SaveState getState() const noexcept { return state; }
    const juce::String& getText() const noexcept { return text; }
    std::function<void()> onSave;
    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    ui::Hint hintAt (juce::Point<int> position) override;

private:
    toolbarlayout::SaveState state = toolbarlayout::SaveState::fresh;
    juce::String text;
    bool known = false;
};

// "Customize" (round 190ss: was "Customize toolbar"; 0.1.33 block C, one place for how LYNX looks): tabs
//  - Toolbar: the presets (FL's Factory / User presets: Save as..., Update, Rename..., Delete), the panels in toolbar order,
//    each with a check box and, for the panels that stretch, its width (Auto / px); Move up / Move down (Alt+Up / Down);
//    One row, Grouped look, Separators; the icon size and the Interface size; Reset to default
//  - Pinned actions (#352): where they show, their order, Rename / Unpin, Add (opens the command palette)
//  - Track header (#300): the linked track headers' elements, volume as fader or knob, the I/O column
//  - Menus (#300, round 190tr): the user's own menus (ui/MenuEditorPage.h)
// Every change applies at once (Host::setLayout, ...).
class CustomizePanel final : public juce::Component,
                             private juce::ScrollBar::Listener // (issue #460)
{
public:
    struct Host
    {
        std::function<toolbarlayout::Layout()> layout;
        std::function<void (const toolbarlayout::Layout&)> setLayout;
        std::function<std::vector<toolbarlayout::UserPreset>()> presets;
        std::function<void (std::function<void()>)> saveAs;   // asks a name, saves the toolbar as it is now; then
        std::function<void (int)> updatePreset, deletePreset;
        std::function<void (int, std::function<void()>)> renamePreset; // asks the new name; then
        std::function<void()> openPalette;                    // Pinned actions › Add...
        std::function<void (int)> renamePin;                  // asks the pin's name
        std::function<juce::String (const std::string&)> pinKeys; // a pin's shortcut, by its id (round 190xm, #425; may be empty)
        // round 190zc-W (C-customize e8394c): where a pin's action is, in the user's language ("File > Export",
        // "Piano Roll"); empty: the action isn't there now (its menu item, LYNX extra or setting is off)
        std::function<juce::String (const std::string&)> pinPlace;
        std::function<void()> headerChanged;                  // trackheader::current() changed (the Playlist, the settings)
        std::function<bool (const char*)> extraOn;            // the LYNX extras the pages switch (their own settings)
        std::function<void (const char*, bool)> setExtra;
        MenuEditorPage::Host menus;                           // round 190tr (#300): Customize › Menus
    };
    CustomizePanel (Host host, int tab);
    explicit CustomizePanel (const toolbarlayout::Layout& layout); // (a picture: no host; changes stay in the panel)
    std::function<void (const toolbarlayout::Layout&)> onChange;   // (with the second constructor)
    void paint (juce::Graphics& g) override;
    void resized() override;
    // round 190xt (audit C-customize "no hover"): the row under the mouse gets a faint tint (Panels and Pinned actions)
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    int hoverRowForCheck() const noexcept { return hoverRow; } // (round 190xt: checks / shots)
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override; // (issue #460: the pins' list)
    // round 190zc-W (C-customize 37bc6f, UX-customize-D03): a panel's row is dragged up or down (Move up / Move down stay)
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    bool dragRowForCheck (int fromRow, int toRow); // (checks: the drag as rows; true when the order changed)
    bool keyPressed (const juce::KeyPress& key) override;
    void select (toolbarlayout::Group g);
    void showTab (int tab);
    // issue #460 (round 190wc): the Pinned actions list scrolls; the first row shown and the rows that fit (the checks)
    int pinsScrolled() const noexcept { return pinScroll; }
    int pinRowsShown() const;
    void selectPin (int index); // (and scrolls it into view)
    // (checks, round 193b) the explanation with letters `stretch` times as wide, laid out again: the end of its text and the top of
    // the row under it, and whether every letter is there
    struct PinNote
    {
        int bottom = 0, next = 0, lines = 0;
        bool whole = false;
    };
    PinNote pinNoteForCheck (float stretch);
    int currentTab() const noexcept { return tab; }
    void refresh(); // the toolbar changed elsewhere (its menu, the edit mode)

    static constexpr int tabCount = 4; // (round 190tr: Menus)
    MenuEditorPage* menusPage() noexcept { return menuPage.get(); }

private:
    void rebuild();
    void changed();
    void move (int delta);
    void refreshPresetBox();
    void refreshPins();
    void scrollPinsTo (int first);
    void scrollBarMoved (juce::ScrollBar*, double start) override { scrollPinsTo (juce::roundToInt (start)); }
    void refreshHeader();
    juce::Rectangle<int> listArea() const;
    juce::Rectangle<int> pinListArea() const;
    // (round 193b) the Pinned actions page's explanation, laid out in as many lines as it needs; what is under it moves down
    void layoutPinNote (float stretch = 1.0f);
    int pinNoteHeight() const;
    juce::TextLayout pinNote;
    juce::Colour pinNoteColour;
    int pinNoteWidth = 0; // the page's, when it was laid out
    juce::String pinKeysOf (const std::string& id); // (round 190xm, #425: Host::pinKeys, kept per pin)
    std::vector<std::pair<std::string, juce::String>> pinKeyCache;
    std::vector<std::pair<std::string, juce::String>> pinPlaceCache; // (round 190zc-W)
    juce::String pinPlaceOf (const std::string& id);
    juce::Rectangle<int> pageArea() const;
    static constexpr int rowHeight = 24;
    Host host;
    toolbarlayout::Layout layout;
    toolbarlayout::Group selected = toolbarlayout::Group::transport;
    int hoverRow = -1; // (round 190xt: the list row under the mouse, -1 none)
    bool dragMoved = false; // (round 190zc-W: a row was dragged; the layout is sent once, on mouse up)
    void dragTo (int row);
    int tab = 0, selectedPin = 0;
    std::array<juce::TextButton, tabCount> tabButtons;
    // Toolbar
    juce::ComboBox presetBox;
    juce::TextButton saveAsButton, updateButton, renameButton, deleteButton;
    juce::OwnedArray<juce::ToggleButton> checks;
    juce::OwnedArray<juce::ComboBox> widthBoxes; // (one per row; hidden for the panels that keep their width)
    juce::TextButton upButton, downButton, resetButton;
    juce::ToggleButton oneRowSwitch, groupedSwitch, separatorsSwitch;
    juce::ComboBox iconSizeBox, scaleBox;
    // Pinned actions
    juce::ComboBox pinPlaceBox;
    juce::TextButton pinAddButton, pinRenameButton, pinUpButton, pinDownButton, pinRemoveButton;
    juce::ScrollBar pinBar { true }; // (issue #460: shown while more pins than rows)
    int pinScroll = 0;
    // Track header
    std::array<juce::ToggleButton, trackheader::elementCount> headerChecks;
    juce::ToggleButton insertsSwitch, metersSwitch, roomSwitch, ioClickSwitch; // (ioClickSwitch: issue #476, round 190wm)
    juce::ComboBox volumeAsBox;
    juce::TextButton headerDefaultButton;
    // Menus (round 190tr, #300)
    std::unique_ptr<MenuEditorPage> menuPage;
};
// The toolbar's edit mode (FL's toolbar "Edit", interpreted; REA_rodada115): while it is on, the toolbar's panels
// show their outlines and names and do not react to clicks; a tray under the toolbar lists every panel.
//  - drag a panel sideways to move it (an accent line shows where it lands)
//  - drag a panel down into the tray to remove it; drag a panel from the tray onto the toolbar to add it there
//  - double-click a panel in the tray: add / remove it; right-click a panel: remove, move left / right
//  - presets (LYNX's own), "Reset" and "Done" (Esc or Enter) on the tray
class EditOverlay final : public juce::Component,
                          public ui::HintSource
{
public:
    using Bounds = std::array<juce::Rectangle<int>, toolbarlayout::groupCount>;
    struct Host
    {
        std::function<toolbarlayout::Layout()> layout;
        std::function<void (const toolbarlayout::Layout&)> setLayout;
        std::function<Bounds()> panels;                       // each shown panel's area, in this component's coordinates
        std::function<juce::Rectangle<int>()> fixedArea;      // the menu and the hint bar (cannot move)
        std::function<juce::Image (juce::Rectangle<int>)> snapshot; // how a panel looks (for the drag image)
        std::function<void()> done;
        std::function<int()> hintWidth; // round 190ss: the hint column's width now (its grip's start)
        std::function<std::vector<toolbarlayout::UserPreset>()> userPresets; // round 190ss: listed in the preset box too
    };

    static constexpr int trayHeight = 92;

    EditOverlay (Host host, int toolbarHeight);
    void setToolbarHeight (int height);
    void layoutChanged(); // the layout changed elsewhere: the preset box follows

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;
    ui::Hint hintAt (juce::Point<int> position) override;

    static Icon groupIcon (toolbarlayout::Group g);

private:
    juce::Rectangle<int> trayArea() const { return { 0, toolbarHeight, getWidth(), trayHeight }; }
    juce::Rectangle<int> chipArea() const;
    juce::Rectangle<int> chipBounds (int index) const; // index in the default order
    int panelAt (juce::Point<int> p) const;            // group or -1
    // round 190ss (nynsai; FL's edit mode resizes its hint, position, pattern and output panels by their right edge): the
    // grip under a point: a resizable panel (its group), the hint column (groupCount) or -1
    int gripAt (juce::Point<int> p) const;
    int gripX (int target) const;                      // the grip's x (-1: none)
    int resizeTarget = -1, resizeStart = 0, hoverGrip = -1;
    void fillPresetBox();
    static constexpr int userPresetId = 100;
    int chipAt (juce::Point<int> p) const;             // group or -1
    int dropX() const;                                 // where the dragged panel would land (x of the accent line), -1 none
    void apply (toolbarlayout::Layout layout);
    void showPanelMenu (toolbarlayout::Group g, bool inTray);
    void move (toolbarlayout::Group g, int delta);

    Host host;
    int toolbarHeight = 0;
    int hoverPanel = -1, hoverChip = -1;
    int pressedGroup = -1;
    bool pressedInTray = false, dragging = false;
    juce::Point<int> dragPos, grabOffset;
    juce::Image dragImage;
    juce::ComboBox presetBox;
    juce::TextButton resetButton, doneButton;
};
} // namespace lynx::toolbar
