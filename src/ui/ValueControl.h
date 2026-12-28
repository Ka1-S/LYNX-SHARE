#pragma once

#include <vector>

#include <functional>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ValueMath.h"
#include "engine/AudioEngine.h"

// LYNX's control contract (docs/WORKFLOW_FL.md, P1 items 7 and 8). Every knob, fader, route box and
// number display behaves the same way:
//   - drag up/down to change, Ctrl+drag for fine steps;
//   - mouse wheel = small step (Ctrl+wheel finer);
//   - Alt+click or middle-click resets to the default (double-click also resets);
//   - right-click opens one menu: Type value..., Reset, then Create automation clip / Link to MIDI
//     controller / Unlink when the control can be automated.
// Custom-painted controls (rack knobs, mixer faders, effect knobs) use ValueSpec + ValueDrag +
// showValueMenu(); plain juce::Sliders get the same contract from installSliderContract().
//
// The hint strip reads `hintFor()`: a HintSource component describes what is under the mouse, other
// components use their hint property or tooltip.
namespace lynx::ui
{
struct ValueSpec
{
    juce::String name;                 // "Kick - Volume"
    double minimum = 0.0, maximum = 1.0, defaultValue = 0.0;
    double interval = 0.0;             // > 0: integer-like controls (route box)
    double pixelsForRange = 150.0;     // drag distance that sweeps the whole range
    double wheelPerNotch = 0.0;        // > 0: value change per wheel notch; 0 = 2% of the range (a 500-wide range moved 10)
                                       // (FL's number wheels, digitWheel(): one interval per notch, round 168s)
    // round 190td (item 77): FL's wheel in the Pattern layout (controls::flWheelValue): the step a notch (0 = 5 % of the
    // range, a plugin knob's) and the share of it Ctrl takes. Not used where wheelPerNotch is set.
    double flWheelStep = 0.0;
    double flWheelFine = 0.5;
    std::optional<double> flWheelStop; // an Alt+wheel stop between the ends (a fader's 0 dB; a digit wheel's last stop)
    bool digitWheel = false;           // FL's number wheel (digitWheel(): its drag law and its Pattern-layout wheel, round 190tv)
    // shown value <-> stored value (e.g. 0..1 volume shown as "78%"). Both optional.
    std::function<juce::String (double)> toText;
    std::function<std::optional<double> (const juce::String&)> fromText;
    std::optional<AutomationTarget> target; // automatable: adds the automation / MIDI items
    // the menu's "Type in value..." asks in other units (round 190mv, DF-22: FL's Master pitch asks for the tuning of A in
    // Hz): that spec, and the conversions from / to this control's value. Empty = this spec.
    std::shared_ptr<const ValueSpec> typeInSpec;
    std::function<double (double)> toTypeIn, fromTypeIn;
    // round 190zx (FL 2026 capture: the Channel settings' Time GATE and Arpeggiator TIME knobs): FL's "Set" submenu right
    // after Reset, values by name ("1/4 step" ... "4 steps"); empty = none
    std::vector<std::pair<juce::String, double>> presets;

    juce::String text (double value) const;
    std::optional<double> parse (const juce::String& typed) const;
};

// FL's number wheel on an integer spec (TVectorDigiWheel, round 168s [SHOT] r168s c_f14 / c_f17): one wheel notch = one
// step, a drag moves one step every 8 pixels, rounded half to even (Ctrl: every 32; controls::digitWheelDrag), so a
// track number can be picked exactly. Round 190tv (FL 2026 live check, 112 drags) measured the 8 px and the rounding;
// 168s' 7.5 px came from one 30 px drag. In the Pattern layout the wheel takes FL's Shift (two steps) and Alt (the next
// stop: the minimum, `flWheelStop` or the maximum).
constexpr double digitWheelPixelsPerStep = controls::digitWheelPixels;
ValueSpec digitWheel (ValueSpec spec);

// The usual specs.
ValueSpec percentSpec (const juce::String& name, double defaultValue);          // 0..1 shown as 0..100%
ValueSpec panSpec (const juce::String& name);                                   // -1..1 shown as L50 / C / R50
ValueSpec faderSpec (const juce::String& name, double defaultValue);            // 0..1 fader shown in dB

// A utility volume (metronome, Browser preview; core/ValueMath.h utilityGain) as "71% (-6.0 dB)".
juce::String utilityVolumeText (double volume);

// A type-in parser for any display function: finds the value whose shown number is closest to the
// typed one (searches the range in fine steps, so it also works for non-linear curves).
std::function<std::optional<double> (const juce::String&)> inverseOf (std::function<juce::String (double)> toText, double minimum,
                                                                      double maximum);

// One drag gesture on a custom-painted control.
class ValueDrag
{
public:
    void begin (const juce::MouseEvent& e, double value);
    // New value for the current mouse position (Ctrl held = fine, Ctrl+Shift = ultra-fine; the switch is seamless mid-drag).
    double update (const juce::MouseEvent& e, const ValueSpec& spec);
    bool isActive() const noexcept { return active; }
    void end() noexcept { active = false; }

private:
    double startValue = 0.0;
    float anchorY = 0.0f;
    double scale = 1.0; // controls::fineScale of the modifiers held
    bool active = false;
    bool digitCtrl = false; // (round 190tv: a digit wheel's Ctrl, a quarter of the speed)
};

// FL's "Last tweaked" (REA round 143): drags and wheel steps of a control with a target report it here (the main
// window passes it to AudioEngine::noteTweaked). Other controls call reportTweak themselves.
extern std::function<void (const AutomationTarget&)> onTweak;
void reportTweak (const ValueSpec& spec);
// a switch, a list, a slot button: what sets a value without a spec. Its undo step stays with "Undo knob tweaks" off (the
// setting is about knobs, faders and sliders): reportingSwitch() is true while onTweak runs for one of these
void reportTweak (const AutomationTarget& target);
bool reportingSwitch() noexcept;
// Round 190tv (issue #364): a wheel notch of a control in the Pattern layout (wheelValue calls it with the spec's name
// right before the caller's edit); the main window passes it to AudioEngine::wheelStepForUndo (FL merges a spin's
// notches into one undo step).
extern std::function<void (const juce::String& control)> onWheelStep;

// FL's value menu › "Set..." (round 190mv, DF-146): the big knob for fine adjusting, as a window's content
std::unique_ptr<juce::Component> makeSetKnob (const ValueSpec& spec, double current, std::function<void (double)> set);

// Alt+left-click or middle-click.
bool isResetClick (const juce::MouseEvent& e) noexcept;

// Value after a wheel move over the control (nothing if the wheel did not move vertically, or while the wheel is
// scrolling a view: wheelScrolling).
std::optional<double> wheelValue (double value, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel, const ValueSpec& spec);
// Issue #302 (round 190sr): whether the wheel may turn a knob or fader now (Settings › General › "Mouse wheel on knobs and
// faders", core/KnobWheel.h); when not, wheelValue gives nothing and the panels scroll instead.
bool wheelTurnsKnobs (const juce::MouseEvent& e) noexcept;
// Issue #457: with "Only with Ctrl held" the plain wheel turns this slider all the same ("Never" stays never)
void setWheelWithoutCtrl (juce::Slider& slider, bool on);
// One wheel notch's deltaY on this platform (what wheelValue counts as one step); offscreen checks send it.
double wheelNotchSize() noexcept;

// Round 169c (issue #32): a view that scrolled with the wheel calls noteWheelScroll(); while the wheel keeps turning
// (controls::WheelScrollLatch), wheelScrolling() is true and the controls the pointer passes over keep scrolling the
// view instead of changing (wheelValue gives nothing).
void noteWheelScroll() noexcept;
bool wheelScrolling() noexcept;
// Round 190vy (issue #437): inside a scrolling view (a Viewport that can scroll) a control takes the wheel only when the
// wheel gesture (events less than 300 ms apart) started on it; else the view scrolls (the event goes to it) and this is false.
// wheelValue asks it itself; a control that reads the wheel on its own asks it first.
bool wheelGestureTakes (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel);
// Checks only: a wheel event at `position` (the component's own coordinates) at time `ms`, delivered as the Desktop does
// (the global listeners, then the component's handler, which bubbles up the parents).
void sendWheelForTests (juce::Component& target, juce::Point<float> position, juce::int64 ms, const juce::MouseWheelDetails& wheel, juce::ModifierKeys mods = {});
// Issue #519 (round 190zp-c): the same in JUCE's order — the enter when `entered` (the pointer stood still while the page
// scrolled a control under it), the component's own handler, then the Desktop's listeners — without a mouse move first
void sendWheelAsJuceDoes (juce::Component& target, juce::Point<float> position, juce::int64 ms, const juce::MouseWheelDetails& wheel, bool entered);

// The right-click menu. `set` receives the new value (typed or reset). `engine` may be null when the
// control cannot be automated.
// `extra` (round 192c): the control's own items, below
void showValueMenu (juce::Component& target, AudioEngine* engine, const ValueSpec& spec, double current, std::function<void (double)> set,
                    const std::function<void (juce::PopupMenu&)>& extra = {});
// Round 190yl (audit C-controlMenu 846138, Live capture 190yl L4): in the Clip-launch layout the menu is Live 12's device
// parameter menu — Show Automation, Show Automation In New Lane / Return to Default / Edit MIDI Map Ctrl+M, Edit Key Map
// Ctrl+K / Copy Parameter Name — with FL's whole menu under "More". The map modes are the main window's: it sets this
// (`keyMode` false: MIDI Map Mode), the parameter selected in the mode.
inline std::function<void (bool keyMode, const AutomationTarget& target)> onValueMenuEditMap;
void addLiveValueItems (juce::PopupMenu& menu, juce::Component& target, AudioEngine* engine, const ValueSpec& spec, double current,
                        std::function<void (double)> set);

// A juce::Slider's parameter menu in FL's order (name: value, Reset, Automation, Remote control, Value), with the
// automation items when `target` is set. A slider that shows it itself calls setOwnMenu, so the app-wide slider
// contract does not open its plain value menu on top of it (two menus at once, round 165z-b).
void showSliderMenu (juce::Slider& slider, AudioEngine* engine, const std::optional<AutomationTarget>& target);
void setOwnMenu (juce::Slider& slider);
// Issue #445 (round 190xm): a slider whose value is already shown beside it (a dB read-out drawn by its owner) gets no
// floating value bubble while dragged (the bubble covered the title above it)
void setOwnReadout (juce::Slider& slider);

// A context menu's title band in the colour of what it is about (FL tints a mixer track's menu with the track's
// colour; LYNX draws a band in its own style): `kind` in small caps ("Mixer track"), then `name`. A transparent
// colour draws a neutral band.
// `onDoubleClick` (optional): a double-click on the title closes the menu and calls it (rename, issue #12).
void addItemHeader (juce::PopupMenu& menu, const juce::String& kind, const juce::String& name, juce::Colour colour,
                    std::function<void()> onDoubleClick = {});
void addValueItems (juce::PopupMenu& menu, juce::Component& target, AudioEngine* engine, const ValueSpec& spec, double current,
                    std::function<void (double)> set);

// "Type value" dialog (asynchronous).
void typeValue (juce::Component& target, const ValueSpec& spec, double current, std::function<void (double)> set);

// --- value read-out --------------------------------------------------------------------------------
// A small floating label with the value, shown next to the control while it is dragged (FL shows the
// value in the hint bar; LYNX also shows it at the control so the eye can stay there).
//   showValueTip: during a drag (stays until hideValueTip, normally on mouse up);
//   flashValueTip: after a wheel step or a reset click (fades out on its own).
// `control` is the control's area in `over`'s coordinates; the tip sits above it.
void showValueTip (juce::Component& over, juce::Rectangle<int> control, const juce::String& text);
void flashValueTip (juce::Component& over, juce::Rectangle<int> control, const juce::String& text);
// issue #501 (round 190yv): the hover read-out's showValueTip, which glides after the pointer and fades in (Animations on)
void showHoverValueTip (juce::Component& over, juce::Rectangle<int> control, const juce::String& text);
// (issue #299, round 190ri; tests) one pass of the tip's watch now — true when it hid the tip — and whether it shows
bool checkValueTipNow();
bool valueTipShown();
// issue #501 (round 190yv): checks step the read-out's glide / fade by hand; its bounds now
bool stepValueTipForCheck (double ms);
juce::Rectangle<int> valueTipBoundsForCheck();
void hideValueTip();

// --- hints -----------------------------------------------------------------------------------------

struct Hint
{
    juce::String text;         // what the control does
    juce::String value;        // its current value ("" if none)
    bool automatable = false;  // can be automated / linked to MIDI
    bool hasMenu = false;      // right-click opens a menu
    // round 190oa (DF-45, FL manual "Icon display" + capture 190oa A3): FL's status icon beside the hint — a red circle
    // with "!" on a hint that asks for attention ("Waiting for input..."), a piano keyboard on a played note's hint
    enum class Mark : std::uint8_t { none, warning, note };
    Mark mark = Mark::none;

    bool isEmpty() const noexcept { return text.isEmpty() && value.isEmpty(); }
};

// Components that paint several controls themselves describe the one at `position`.
class HintSource
{
public:
    virtual ~HintSource() = default;
    virtual Hint hintAt (juce::Point<int> position) = 0;
};

// One line of text fitted the way FL fits its captions (round 165): in `area`, or over up to `room` px of free space
// around it (by the justification) when that is wider; the font shrinks down to `minHeight`, then the text is cut with
// "…" (issue #379, round 190ul: it was narrowed down to 60 % first, squeezed glyphs).
void drawFittingText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification just, juce::Font font,
                      float minHeight = 7.5f, float room = 0.0f);

// A fixed hint for a component (stored in its properties; wins over the tooltip).
void setHint (juce::Component& c, const juce::String& text, bool hasMenu = false, bool automatable = false);

// round 190yv (C-controlMenu f0e1ec): a hint-bar text for a menu item, as FL's hint bar describes the highlighted menu item.
// The item carries it (a PopupMenu::CustomCallback that lets the item run as before); the menu look calls
// menuItemHighlighted for the highlighted row it draws (ui/Theme.cpp), which posts the item's hint while that menu shows
// (an item without one takes the hint away). Copies of the item (Customize › Menus, the Simple layout's short menu) keep it.
void setMenuItemHint (juce::PopupMenu::Item& item, const juce::String& hint);
juce::String menuItemHint (const juce::PopupMenu::Item& item); // "" when none
void menuItemHighlighted (const juce::PopupMenu::Item& item);
// menu.addItem (text, enabled, false, action) with a hint
void addItemWithHint (juce::PopupMenu& menu, const juce::String& text, bool enabled, std::function<void()> action, const juce::String& hint);
juce::String menuHintShownForCheck(); // the menu hint the bar is given now ("" none)

// The hint for the component under the mouse (walks up to the parents).
Hint hintFor (juce::Component* component, juce::Point<int> positionInComponent);

// Hint for a value control described by a spec.
Hint valueHint (const ValueSpec& spec, double value, const juce::String& gesture = {});

// Gives every juce::Slider in the app the contract (installed once, by the main window): right-click
// menu, middle-click reset, Ctrl-drag fine, finer Ctrl+wheel. Sliders with the property
// "lynxOwnContract" set are left alone.
void installSliderContract();
void uninstallSliderContract();
} // namespace lynx::ui
