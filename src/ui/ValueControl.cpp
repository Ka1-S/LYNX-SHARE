#include "ui/ValueControl.h"
#include "ui/HintBar.h" // (round 190yl: titleFromHint)
#include "ui/FlMods.h" // (issue #393: FL's Ctrl role, ⌘ on a Mac, as the texts say)

#include <cmath>

#include "core/KnobWheel.h" // (issue #302, round 190sr)
#include "core/LayoutStyle.h" // (round 190td)
#include "core/SessionKeys.h" // (round 190yl: Live's Ctrl+M / Ctrl+K captions)
#include "core/ValueMath.h"
#include "ui/AutomationUi.h"
#include "ui/I18n.h"
#include "ui/MenuKey.h" // (round 190yv, K-a11yKeyboard 4d044a: menukey::place)
#include "ui/Motion.h" // (issue #501, round 190yv: the read-out's glide and fade)
#include "ui/TextCache.h" // (round 190zx: drawFittingText)
#include "ui/Theme.h"
#include "ui/ToolWindow.h"
#include "ui/WindowOwner.h"

namespace lynx::ui
{
namespace
{
constexpr const char* hintProperty = "lynxHint";
constexpr const char* hintMenuProperty = "lynxHintMenu";
constexpr const char* hintAutoProperty = "lynxHintAuto";
constexpr const char* ownContractProperty = "lynxOwnContract";
constexpr const char* ownMenuProperty = "lynxOwnMenu";
constexpr const char* ownReadoutProperty = "lynxOwnReadout"; // (issue #445)
constexpr const char* configuredProperty = "lynxContract";
constexpr const char* wheelWithoutCtrlProperty = "lynxWheelWithoutCtrl"; // (issue #457)
constexpr const char* sensitivityProperty = "lynxDragPixels";

juce::String number (double v, int decimals)
{
    // juce::String (v, 0) prints every digit ("96.1953%" on the channel's VOL knob): 0 decimals = a whole number
    auto s = decimals <= 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
    if (s.containsChar ('.'))
        s = s.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return s == "-0" ? juce::String ("0") : s;
}

std::optional<double> leadingNumber (const juce::String& typed)
{
    const auto t = typed.trim().replaceCharacter (',', '.');
    const auto digits = t.initialSectionContainingOnly ("+-0123456789.");

    if (digits.isEmpty() || digits.containsOnly ("+-."))
        return std::nullopt;

    return digits.getDoubleValue();
}
} // namespace

// --- specs -------------------------------------------------------------------------------------

juce::String ValueSpec::text (double value) const
{
    if (toText)
        return toText (value);

    return number (value, interval >= 1.0 ? 0 : 3);
}

std::optional<double> ValueSpec::parse (const juce::String& typed) const
{
    auto value = fromText ? fromText (typed) : leadingNumber (typed);

    if (! value || ! std::isfinite (*value))
        return std::nullopt;

    auto v = juce::jlimit (minimum, maximum, *value);
    return controls::snapToInterval (v, minimum, interval);
}

juce::String utilityVolumeText (double volume)
{
    const auto v = controls::clampUtilityVolume (volume);
    const auto gain = controls::utilityGain (v);
    const auto db = gain > 0.0f ? juce::String (20.0 * std::log10 ((double) gain), 1) + " dB" : juce::String ("-inf dB");
    return juce::String (juce::roundToInt (v * 100.0)) + "% (" + (gain > 1.0f ? "+" : "") + db + ")";
}

ValueSpec percentSpec (const juce::String& name, double defaultValue)
{
    ValueSpec s;
    s.name = name;
    s.defaultValue = defaultValue;
    s.toText = [] (double v) { return number (v * 100.0, 0) + "%"; };
    s.fromText = [] (const juce::String& t) -> std::optional<double> {
        if (const auto v = leadingNumber (t))
            return *v / 100.0;
        return std::nullopt;
    };
    return s;
}

ValueSpec panSpec (const juce::String& name)
{
    ValueSpec s;
    s.name = name;
    s.minimum = -1.0;
    s.maximum = 1.0;
    s.defaultValue = 0.0;
    s.flWheelStep = 0.06; // (round 190td: FL's pan knobs, 6 % a notch: captures 190tb C2 / D2; Ctrl as a channel knob's)
    s.flWheelFine = 2.0 / 3.0;
    s.toText = [] (double v) {
        const auto percent = juce::roundToInt (std::abs (v) * 100.0);
        return percent == 0 ? tr ("Centered") : (v < 0 ? tr ("{0}% left", { juce::String (percent) }) : tr ("{0}% right", { juce::String (percent) }));
    };
    // typed: -50 / 50, or "50 L" / "50 R"
    s.fromText = [] (const juce::String& t) -> std::optional<double> {
        const auto lower = t.toLowerCase();
        auto v = leadingNumber (lower);

        if (! v)
        {
            if (lower.trim().startsWith ("c"))
                return 0.0;
            v = leadingNumber (lower.retainCharacters ("0123456789.,"));
        }

        if (! v)
            return std::nullopt;

        auto pan = *v / 100.0;
        const auto trimmed = lower.trim();
        if (trimmed.contains ("left") || trimmed.contains ("esq") || trimmed.startsWithChar ('l') || trimmed.endsWithChar ('l')) // "50 L", "50% left", "esquerda"
            pan = -std::abs (pan);
        return pan;
    };
    return s;
}

ValueSpec faderSpec (const juce::String& name, double defaultValue)
{
    ValueSpec s;
    s.name = name;
    s.defaultValue = defaultValue;
    s.pixelsForRange = 200.0;
    // round 190td (item 77, capture 190td F3): FL's mixer fader, 1 % of its 0-125 % a notch, Ctrl about a third of it
    s.flWheelStep = 1.0 / 125.0;
    s.flWheelFine = 1.0 / 3.0;
    s.flWheelStop = (double) unityFader; // (Alt+wheel: 0 %, 100 % = 0 dB, 125 %)
    s.toText = [] (double v) {
        const auto gain = faderGain ((float) v);
        return gain <= 1.0e-5f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dB";
    };
    s.fromText = [] (const juce::String& t) -> std::optional<double> {
        if (t.trim().startsWithIgnoreCase ("-inf"))
            return 0.0;

        const auto db = leadingNumber (t);
        if (! db)
            return std::nullopt;

        // invert the fader curve (monotonic) by bisection
        const auto target = juce::Decibels::decibelsToGain (*db, -200.0);
        double lo = 0.0, hi = 1.0;
        for (int i = 0; i < 40; ++i)
        {
            const auto mid = (lo + hi) / 2.0;
            (faderGain ((float) mid) < target ? lo : hi) = mid;
        }
        return (lo + hi) / 2.0;
    };
    return s;
}

std::function<std::optional<double> (const juce::String&)> inverseOf (std::function<juce::String (double)> toText, double minimum,
                                                                      double maximum)
{
    return [toText, minimum, maximum] (const juce::String& typed) -> std::optional<double> {
        const auto wanted = leadingNumber (typed);

        if (! wanted)
            return std::nullopt;

        std::optional<double> best;
        double bestDistance = 0.0;
        constexpr int steps = 2000;

        for (int i = 0; i <= steps; ++i)
        {
            const auto v = minimum + (maximum - minimum) * i / steps;
            if (const auto shown = leadingNumber (toText (v)))
                if (const auto d = std::abs (*shown - *wanted); ! best || d < bestDistance)
                {
                    best = v;
                    bestDistance = d;
                }
        }

        return best;
    };
}

ValueSpec digitWheel (ValueSpec spec)
{
    spec.interval = juce::jmax (1.0, spec.interval);
    spec.wheelPerNotch = 1.0; // (PR #39's field: one insert per notch)
    spec.digitWheel = true;   // (round 190tv: FL's drag law, Shift and Alt)
    spec.pixelsForRange = digitWheelPixelsPerStep * juce::jmax (1.0, (spec.maximum - spec.minimum) / spec.interval);
    return spec;
}

// --- gestures ----------------------------------------------------------------------------------

void ValueDrag::begin (const juce::MouseEvent& e, double value)
{
    startValue = value;
    anchorY = e.position.y;
    scale = controls::fineScale (flmods::ctrl (e.mods), e.mods.isShiftDown());
    digitCtrl = flmods::ctrl (e.mods);
    active = true;
}

std::function<void (const AutomationTarget&)> onTweak;
std::function<void (const juce::String&)> onWheelStep;

void reportTweak (const ValueSpec& spec)
{
    if (spec.target && onTweak)
        onTweak (*spec.target);
}

static bool switchReport = false; // (message thread)
bool reportingSwitch() noexcept { return switchReport; }

void reportTweak (const AutomationTarget& target)
{
    if (! onTweak)
        return;
    const juce::ScopedValueSetter<bool> reporting (switchReport, true);
    onTweak (target);
}

double ValueDrag::update (const juce::MouseEvent& e, const ValueSpec& spec)
{
    reportTweak (spec);
    if (spec.digitWheel) // round 190tv (FL 2026 live check): a step every 8 px (Ctrl 32), the value rounded half to even
    {
        const auto ctrl = flmods::ctrl (e.mods);
        if (ctrl != digitCtrl) // switching mid-drag: continue from the value shown now
        {
            startValue = controls::digitWheelDrag (startValue, anchorY - e.position.y, digitCtrl, spec.minimum, spec.maximum);
            anchorY = e.position.y;
            digitCtrl = ctrl;
        }
        return controls::digitWheelDrag (startValue, anchorY - e.position.y, ctrl, spec.minimum, spec.maximum);
    }
    const auto nowScale = controls::fineScale (flmods::ctrl (e.mods), e.mods.isShiftDown());

    if (nowScale != scale) // switching mid-drag: continue from where the value is now
    {
        startValue = controls::dragValueScaled (startValue, anchorY - e.position.y, spec.minimum, spec.maximum, spec.pixelsForRange, scale);
        anchorY = e.position.y;
        scale = nowScale;
    }

    const auto v = controls::dragValueScaled (startValue, anchorY - e.position.y, spec.minimum, spec.maximum, spec.pixelsForRange, scale);
    return controls::snapToInterval (v, spec.minimum, spec.interval);
}

bool isResetClick (const juce::MouseEvent& e) noexcept
{
    return e.mods.isMiddleButtonDown() || (e.mods.isLeftButtonDown() && e.mods.isAltDown() && ! flmods::ctrl (e.mods));
}

namespace
{
controls::WheelScrollLatch& wheelLatch() noexcept
{
    static controls::WheelScrollLatch latch;
    return latch;
}
}

void noteWheelScroll() noexcept { wheelLatch().scrolled (juce::Time::getMillisecondCounterHiRes()); }
bool wheelScrolling() noexcept { return wheelLatch().scrolling (juce::Time::getMillisecondCounterHiRes()); }

double wheelNotchSize() noexcept
{
   #if JUCE_WINDOWS
    return 120.0 * 0.5 / 256.0;
   #elif JUCE_LINUX || JUCE_BSD
    return 50.0 / 256.0;
   #else
    return 0.12;
   #endif
}

namespace
{
struct WheelGesture
{
    controls::WheelGestureLatch latch;
    juce::Component::SafePointer<juce::Component> owner; // what the running gesture started on
    juce::Time lastEvent;
    juce::Component* lastEventComponent = nullptr;
};

WheelGesture& wheelGesture() noexcept
{
    static WheelGesture g;
    return g;
}

// Every wheel event is seen here once (the knob's own handler and the global listener both call it; the second sees the
// same event time and does nothing).
void observeWheelGesture (const juce::MouseEvent& e) noexcept
{
    auto& g = wheelGesture();

    if (g.lastEvent == e.eventTime && g.lastEventComponent == e.originalComponent)
        return;

    g.lastEvent = e.eventTime;
    g.lastEventComponent = e.originalComponent;

    if (g.latch.begins ((double) e.eventTime.toMilliseconds()))
        g.owner = e.originalComponent;
}

// The nearest ancestor view that scrolls (the Viewport of a Settings page, the mixer, a plugin editor...).
juce::Viewport* scrollingViewOf (juce::Component* c)
{
    for (auto* vp = c != nullptr ? c->findParentComponentOfClass<juce::Viewport>() : nullptr; vp != nullptr;
         vp = vp->findParentComponentOfClass<juce::Viewport>())
        if (vp->canScrollVertically() || vp->canScrollHorizontally())
            return vp;

    return nullptr;
}

// A control inside a scrolling view takes the wheel only when the gesture started on it; otherwise the view keeps
// scrolling (forward: hand the event to the view, for a control that does not bubble it up itself, as a juce::Slider does).
bool wheelGestureAllows (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel, bool forward)
{
    observeWheelGesture (e);
    auto* c = e.eventComponent;
    auto* view = scrollingViewOf (c);

    if (view == nullptr)
        return true; // (not in a scrolling view: the wheel on a knob changes it, as in FL)

    const auto* owner = wheelGesture().owner.getComponent();

    if (owner != nullptr && (owner == c || c->isParentOf (owner)))
        return true;

    if (forward)
        view->mouseWheelMove (e.getEventRelativeTo (view), wheel);

    return false;
}

std::optional<double> wheelValueImpl (double value, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel, const ValueSpec& spec, bool forward);
}

bool wheelGestureTakes (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) { return wheelGestureAllows (e, wheel, true); }

std::optional<double> wheelValue (double value, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel, const ValueSpec& spec)
{
    return wheelValueImpl (value, e, wheel, spec, true);
}

namespace
{
std::optional<double> wheelValueImpl (double value, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel, const ValueSpec& spec, bool forward)
{
    if (! wheelGestureAllows (e, wheel, forward))
        return std::nullopt;

    const auto delta = std::abs (wheel.deltaY) >= std::abs (wheel.deltaX) ? wheel.deltaY : -wheel.deltaX;

    if (delta == 0.0f || wheelScrolling() || ! wheelTurnsKnobs (e))
        return std::nullopt;

    const auto notches = (wheel.isReversed ? -1.0 : 1.0) * controls::wheelNotches (delta, wheelNotchSize());
    reportTweak (spec);
    const auto fineCtrl = flmods::ctrl (e.mods) && knobwheel::ctrlIsFine (knobwheel::mode()); // (#302: Ctrl turns it in "Only with Ctrl")
    const auto pattern = layoutstyle::current() == layoutstyle::Style::pattern;
    if (pattern && onWheelStep && notches != 0.0) // round 190tv: FL merges a spin's notches into one undo step
        onWheelStep (spec.name);

    // round 190tv (FL 2026 live check): FL's number wheel in the Pattern layout: Shift two steps, Ctrl one, Alt the next stop
    if (spec.digitWheel && pattern)
        return controls::flDigitWheelValue (value, notches, spec.minimum, spec.maximum, spec.flWheelStop, e.mods.isShiftDown(), e.mods.isAltDown());

    // round 190td (item 77): FL's steps and modifiers in the Pattern layout (Shift x2, Ctrl a fine share, Alt the next stop)
    if (spec.wheelPerNotch <= 0.0 && layoutstyle::current() == layoutstyle::Style::pattern)
        return controls::flWheelValue (value, notches, spec.minimum, spec.maximum, spec.flWheelStop,
                                       spec.flWheelStep > 0.0 ? spec.flWheelStep : 0.05 * (spec.maximum - spec.minimum), spec.flWheelFine,
                                       controls::flWheelMods (fineCtrl, e.mods.isShiftDown(), e.mods.isAltDown()));

    if (spec.wheelPerNotch > 0.0)
    {
        const auto step = juce::jmax (spec.wheelPerNotch * controls::fineScale (fineCtrl, e.mods.isShiftDown()), spec.interval);
        // one step per wheel notch (round 168s: `notches` now counts a click as one notch on every platform; a fast
        // spin that the system sends as one event of several notches moves that many steps)
        return juce::jlimit (spec.minimum, spec.maximum, value + notches * step);
    }

    return controls::wheelValueScaled (value, notches, spec.minimum, spec.maximum, controls::fineScale (fineCtrl, e.mods.isShiftDown()), spec.interval);
}
} // namespace

bool wheelTurnsKnobs (const juce::MouseEvent& e) noexcept
{
    if (knobwheel::turns (knobwheel::mode(), flmods::ctrl (e.mods)))
        return true;
    // (issue #457: a script's sliders are the plugin's own: with nothing to scroll under them they need no Ctrl)
    const auto* c = e.eventComponent;
    const auto* slider = c == nullptr ? nullptr : dynamic_cast<const juce::Slider*> (c) != nullptr ? c : c->findParentComponentOfClass<juce::Slider>();
    return knobwheel::mode() == knobwheel::withCtrl && slider != nullptr && (bool) slider->getProperties()[wheelWithoutCtrlProperty];
}
void setWheelWithoutCtrl (juce::Slider& slider, bool on) { slider.getProperties().set (wheelWithoutCtrlProperty, on); }

// --- menu --------------------------------------------------------------------------------------

namespace
{
// FL's value menu › "Set..." (round 190mv, DF-146; capture 190mv A10, fl-knob-set.png): a 162 × 206 window "Knob" holding one
// big knob for fine adjusting — the value on its cap, the control's name under it. A drag over the whole travel of the
// big knob is three times the small control's, so each pixel moves the value a third as much (Ctrl / Shift finer still,
// the wheel, Alt-click or a double-click reset, as on every LYNX control).
class SetKnobPanel final : public juce::Component
{
public:
    SetKnobPanel (ValueSpec s, double current, std::function<void (double)> set) : spec (std::move (s)), value (current), setter (std::move (set))
    {
        spec.pixelsForRange *= 3.0;
        setRepaintsOnMouseActivity (true);
        setSize (162, 206 - 26); // (the window's title bar makes FL's 206)
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.fillAll (colour::bg1);
        auto area = getLocalBounds().toFloat().reduced (10.0f, 8.0f);
        const auto caption = area.removeFromBottom (22.0f);
        const auto size = juce::jmin (area.getWidth(), area.getHeight());
        const auto box = juce::Rectangle<float> (size, size).withCentre (area.getCentre());
        const auto v = (float) juce::jlimit (0.0, 1.0, (value - spec.minimum) / juce::jmax (1e-9, spec.maximum - spec.minimum));
        constexpr float sweep = juce::MathConstants<float>::pi * 1.5f;
        const auto radius = size * 0.5f - 4.0f;
        juce::Path track, arc;
        track.addCentredArc (box.getCentreX(), box.getCentreY(), radius, radius, 0.0f, -sweep * 0.5f, sweep * 0.5f, true);
        g.setColour (colour::bg6);
        g.strokePath (track, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // a bipolar control fills from its centre (FL's ring)
        const auto from = spec.minimum < 0.0 && spec.maximum > 0.0 ? 0.5f : 0.0f;
        arc.addCentredArc (box.getCentreX(), box.getCentreY(), radius, radius, 0.0f, -sweep * 0.5f + sweep * juce::jmin (from, v),
                           -sweep * 0.5f + sweep * juce::jmax (from, v), true);
        g.setColour (isMouseOverOrDragging() ? colour::accent : colour::knobArc);
        g.strokePath (arc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto cap = box.reduced (16.0f);
        g.setColour (colour::bg4);
        g.fillEllipse (cap);
        g.setColour (colour::border);
        g.drawEllipse (cap, 1.0f);
        // the pointer
        const auto angle = -sweep * 0.5f + sweep * v;
        const auto tip = box.getCentre().getPointOnCircumference (cap.getWidth() * 0.5f - 3.0f, angle);
        const auto base = box.getCentre().getPointOnCircumference (cap.getWidth() * 0.5f - 11.0f, angle);
        g.setColour (colour::textPrimary);
        g.drawLine ({ base, tip }, 2.5f);
        g.setColour (colour::textPrimary);
        g.setFont (font (type::body, true));
        g.drawFittedText (spec.text (value), cap.reduced (8.0f).toNearestInt(), juce::Justification::centred, 2, 1.0f);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::small));
        g.drawFittedText (spec.name, caption.toNearestInt(), juce::Justification::centred, 1, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isResetClick (e))
        {
            apply (spec.defaultValue);
            return;
        }
        drag.begin (e, value);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag.isActive())
            apply (drag.update (e, spec));
    }
    void mouseUp (const juce::MouseEvent&) override { drag.end(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { apply (spec.defaultValue); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (const auto v = wheelValue (value, e, wheel, spec))
            apply (*v);
    }
    double valueForTests() const noexcept { return value; }

private:
    void apply (double v)
    {
        value = juce::jlimit (spec.minimum, spec.maximum, v);
        setter (value);
        repaint();
    }
    ValueSpec spec;
    double value;
    std::function<void (double)> setter;
    ValueDrag drag;
};
} // namespace

std::unique_ptr<juce::Component> makeSetKnob (const ValueSpec& spec, double current, std::function<void (double)> set)
{
    return std::make_unique<SetKnobPanel> (spec, current, std::move (set));
}

namespace
{
// round 190yv (C-controlMenu f0e1ec): a value menu's edit under the undo step name `action` (core/UndoNames.h). The name of
// an edit its caller names itself (editSong with an action: "knob tweak (Channel volume)") wins; this one names the rest
void namedValueEdit (AudioEngine* engine, undonames::Action action, const std::function<void()>& edit)
{
    if (engine == nullptr)
    {
        edit();
        return;
    }
    const AudioEngine::NamedEdit named (*engine, action);
    edit();
}

// round 190yv (C-controlMenu f0e1ec): the value menus' hint-bar texts (one place: FL's and Live's menus share them)
juce::String resetHint() { return tr ("Sets the control back to its default value"); }
} // namespace

void addValueItems (juce::PopupMenu& menu, juce::Component& target, AudioEngine* engine, const ValueSpec& spec, double current,
                    std::function<void (double)> set)
{
    // in FL's order (REA round 149 [EXEC]: FL's parameter menu): Reset, Automation, Remote control, Value
    // round 190yv (C-controlMenu f0e1ec): each row has its hint-bar text; Reset and Paste value are named undo steps
    juce::Component::SafePointer<juce::Component> safe (&target);
    addItemWithHint (menu, tr ("Reset ({0})", { spec.text (spec.defaultValue) }), true, [spec, set, engine] {
        namedValueEdit (engine, undonames::Action::valueReset, [&] { set (spec.defaultValue); });
    }, resetHint());
    if (! spec.presets.empty()) // round 190zx: FL's "Set" submenu (Time GATE / Arpeggiator TIME: 1/4 step .. 4 steps)
    {
        juce::PopupMenu presets;
        for (const auto& [name, value] : spec.presets)
            presets.addItem (name, true, std::abs (current - value) < 1.0e-6, [set, value = value] { set (value); });
        menu.addSubMenu (tr ("Set"), presets);
    }

    if (engine != nullptr && spec.target)
        addAutomationItem (menu, *engine, *spec.target, true);
    else
        menu.addSeparator();

    // FL's Copy value / Paste value: the position within the control's range, so it pastes into another kind of control
    static double copied = -1.0;
    const auto range = spec.maximum - spec.minimum;
    menu.addSectionHeader (tr ("Value"));
    addItemWithHint (menu, tr ("Copy value"), range > 0.0, [spec, current, range] { copied = (current - spec.minimum) / range; },
                     tr ("Copies where the control stands in its range, to paste into any control"));
    addItemWithHint (menu, tr ("Paste value"), copied >= 0.0 && range > 0.0, [spec, set, range, engine] {
        namedValueEdit (engine, undonames::Action::valuePaste, [&] { set (juce::jlimit (spec.minimum, spec.maximum, spec.minimum + copied * range)); });
    }, tr ("Sets the control to the copied place in its range"));
    addItemWithHint (menu, tr ("Type in value..."), true, [safe, spec, current, set] {
        if (safe == nullptr)
            return;
        if (spec.typeInSpec != nullptr && spec.toTypeIn && spec.fromTypeIn) // (round 190mv: other units, FL's Master pitch in Hz)
            typeValue (*safe, *spec.typeInSpec, spec.toTypeIn (current), [set, from = spec.fromTypeIn] (double v) { set (from (v)); });
        else
            typeValue (*safe, spec, current, set);
    }, tr ("Type the exact value"));
    // FL's "Set..." (round 190mv, DF-146): the big knob window
    addItemWithHint (menu, tr ("Set..."), range > 0.0, [spec, current, set] {
        openToolWindow (makeSetKnob (spec, current, set), tr ("Knob"), "set-knob");
    }, tr ("Opens a big knob in its own window for fine adjusting"));
}

void addLiveValueItems (juce::PopupMenu& menu, juce::Component& target, AudioEngine* engine, const ValueSpec& spec, double current,
                        std::function<void (double)> set)
{
    using sessionkeys::Command;
    const auto automatable = engine != nullptr && spec.target.has_value();
    // round 190yv (C-controlMenu f0e1ec): hint-bar texts; Return to Default is a named undo step (as FL's menu's Reset)
    const auto showHint = tr ("Shows this control's automation lane");
    addItemWithHint (menu, tr ("Show Automation"), automatable, [engine, t = spec.target] {
        if (engine != nullptr && t)
            createAutomationLane (*engine, *t);
    }, showHint);
    addItemWithHint (menu, tr ("Show Automation In New Lane"), automatable, [engine, t = spec.target] {
        if (engine != nullptr && t)
            createAutomationLane (*engine, *t);
    }, showHint);
    menu.addSeparator();
    addItemWithHint (menu, tr ("Return to Default"), true, [spec, set, engine] {
        namedValueEdit (engine, undonames::Action::valueReset, [&] { set (spec.defaultValue); });
    }, resetHint());
    menu.addSeparator();
    const auto mapItem = [&] (const char* text, Command key, bool keyMode, const juce::String& hint) {
        addItemWithHint (menu, tr (text) + sessionkeys::menuKey (key, layoutstyle::Style::clipLaunch), automatable && onValueMenuEditMap != nullptr,
                         [keyMode, t = spec.target] {
                             if (onValueMenuEditMap != nullptr && t)
                                 onValueMenuEditMap (keyMode, *t);
                         }, hint);
    };
    mapItem (TR_NOOP ("Edit MIDI Map"), Command::midiMapMode, false, tr ("Links this control to a MIDI controller"));
    mapItem (TR_NOOP ("Edit Key Map"), Command::keyMapMode, true, tr ("Links this control to a computer key"));
    menu.addSeparator();
    addItemWithHint (menu, tr ("Copy Parameter Name"), spec.name.isNotEmpty(), [name = spec.name] { juce::SystemClipboard::copyTextToClipboard (name); },
                     tr ("Copies the control's name to the clipboard"));
    // FL's menu (LYNX's links, events, initial value, Copy / Paste / Type in value, Set...) stays one step away
    juce::PopupMenu more;
    if (spec.name.isNotEmpty())
        more.addSectionHeader (spec.name + ": " + spec.text (current));
    addValueItems (more, target, engine, spec, current, std::move (set));
    menu.addSeparator();
    menu.addSubMenu (tr ("More (FL Studio's menu)"), more);
}

void showValueMenu (juce::Component& target, AudioEngine* engine, const ValueSpec& spec, double current, std::function<void (double)> set,
                    const std::function<void (juce::PopupMenu&)>& extra)
{
    juce::PopupMenu menu;
    const auto own = [&] {
        if (extra != nullptr)
            menu.addSeparator(), extra (menu);
    };

    if (layoutstyle::current() == layoutstyle::Style::clipLaunch) // round 190yl: Live's menu (capture 190yl L4)
    {
        addLiveValueItems (menu, target, engine, spec, current, std::move (set));
        own();
        menu.showMenuAsync (menukey::place (juce::PopupMenu::Options().withTargetComponent (&target).withMousePosition())); // (round 190yv: from the keyboard at the control)
        return;
    }
    if (layoutstyle::current() == layoutstyle::Style::simple) // round 190yl (audit C-controlMenu 11055c): a beginner's two rows
    {
        juce::PopupMenu full;
        if (spec.name.isNotEmpty())
            full.addSectionHeader (spec.name + ": " + spec.text (current));
        addValueItems (full, target, engine, spec, current, std::move (set));
        if (spec.name.isNotEmpty())
            menu.addSectionHeader (spec.name + ": " + spec.text (current));
        for (juce::PopupMenu::MenuItemIterator it (full); it.next();)
            if (const auto& item = it.getItem(); item.subMenu == nullptr && (item.text.startsWith (tr ("Reset ({0})", { spec.text (spec.defaultValue) })) || item.text == tr ("Type in value...")))
                menu.addItem (juce::PopupMenu::Item (item));
        own();
        menu.addSeparator();
        menu.addSubMenu (tr ("More..."), full); // (the key "More" means "increase" in some tables)
        menu.showMenuAsync (menukey::place (juce::PopupMenu::Options().withTargetComponent (&target).withMousePosition())); // (round 190yv: from the keyboard at the control)
        return;
    }

    if (spec.name.isNotEmpty())
        menu.addSectionHeader (spec.name + ": " + spec.text (current));

    addValueItems (menu, target, engine, spec, current, std::move (set));
    own();
    menu.showMenuAsync (menukey::place (juce::PopupMenu::Options().withTargetComponent (&target).withMousePosition())); // (round 190yv: from the keyboard at the control)
}

void typeValue (juce::Component& target, const ValueSpec& spec, double current, std::function<void (double)> set)
{
    juce::ignoreUnused (target);
    auto* window = new juce::AlertWindow (tr ("Type value"), spec.name, juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("value", spec.text (current));
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));

    if (auto* editor = window->getTextEditor ("value"))
        editor->selectAll();

    window->enterModalState (true, juce::ModalCallbackFunction::create ([window, spec, set] (int result) {
                                 if (result != 1)
                                     return;

                                 if (const auto v = spec.parse (window->getTextEditorContents ("value")))
                                     set (*v);
                             }),
                             true);
    keepAboveMainWindow (*window);
}

// --- value read-out ------------------------------------------------------------------------------

namespace
{
class ValueTip final : public juce::Component,
                       private juce::Timer
{
public:
    ValueTip()
    {
        setInterceptsMouseClicks (false, false);
        setAlwaysOnTop (true);
        setOpaque (false);
    }

    void show (juce::Component& over, juce::Rectangle<int> control, const juce::String& newText, bool transient, bool eased = false)
    {
        auto* top = over.getTopLevelComponent();

        if (top == nullptr || ! over.isShowing())
            return;

        if (getParentComponent() != top)
            top->addChildComponent (this);

        text = newText;
        const auto f = juce::Font (theme::font (theme::type::small, true));
        const auto width = juce::GlyphArrangement::getStringWidthInt (f, text) + 22;
        const auto r = top->getLocalArea (&over, control);
        auto b = juce::Rectangle<int> (width, 23).withCentre ({ r.getCentreX(), r.getY() - 14 });

        if (b.getY() < 2) // no room above: below the control
            b.setY (r.getBottom() + 3);

        // issue #501 (round 190yv, item 2): the hover read-out (`eased`; Settings › General › "Show a control's value next to the
        // mouse"): with Settings › General › Animations on, a shown read-out glides to its new place
        // (an exponential ease-out over ~0.1 s, driven by the display's vertical blank) instead of jumping with every pointer
        // move, and a new one fades in over motion::fastMs. Animations off: it jumps and shows at once, as before. Nothing
        // runs once it has landed.
        const auto target = b.constrainedWithin (top->getLocalBounds().reduced (2));
        const auto wasShown = isVisible() && getParentComponent() == top && owner != nullptr;
        const auto motion = eased && ui::motion::enabled(); // (a drag's or a wheel step's read-out sits at its control: at once)
        if (! motion || ! wasShown || target.getPosition() == getPosition())
        {
            setBounds (target);
            gliding = false;
        }
        else
        {
            if (! gliding)
                glidePos = getPosition().toFloat();
            setSize (target.getWidth(), target.getHeight());
            glideTo = target.getPosition().toFloat();
            gliding = true;
        }
        fading = motion && ! wasShown;
        setAlpha (fading ? 0.0f : 1.0f);
        if ((gliding || fading) && vblank.isEmpty())
        {
            lastFrame = 0.0;
            vblank = juce::VBlankAttachment (this, [this] (double seconds) { frame (seconds); });
        }
        lastFrameMs = juce::Time::getMillisecondCounterHiRes();
        toFront (false);
        setVisible (true);
        repaint();

        // issue #299 (round 190ri): the tip is the window's, not the control's — it stays where it was put. It is watched
        // while it shows: it goes once its control moves (the page scrolled), is hidden (the page or window changed), its
        // window loses the focus, or — no button held — the pointer is no longer on the control (a drag whose release was
        // missed left it on screen for good)
        owner = &over;
        controlArea = control;
        shownAt = over.localAreaToGlobal (control);
        focused = over.getPeer() != nullptr && over.getPeer()->isFocused();
        hideAt = transient ? juce::Time::getMillisecondCounterHiRes() + 900.0 : 0.0;
        startTimer (60);
    }

    void hide()
    {
        stopTimer();
        owner = nullptr;
        gliding = fading = false;
        vblank = juce::VBlankAttachment();
        setAlpha (1.0f);
        setVisible (false);
    }

    // issue #501 (round 190yv): one frame of the glide / fade; true while it still moves (checks step it with their own times)
    bool frame (double seconds)
    {
        const auto dt = lastFrame > 0.0 ? juce::jlimit (0.001, 0.05, seconds - lastFrame) : 1.0 / 60.0;
        lastFrame = seconds;
        lastFrameMs = juce::Time::getMillisecondCounterHiRes();
        if (gliding)
        {
            const auto k = (float) (1.0 - std::exp (-dt / glideTau));
            glidePos += (glideTo - glidePos) * k;
            if (glidePos.getDistanceFrom (glideTo) < 0.5f)
            {
                glidePos = glideTo;
                gliding = false;
            }
            setTopLeftPosition (glidePos.roundToInt());
        }
        if (fading)
        {
            const auto a = juce::jmin (1.0f, getAlpha() + (float) (dt * 1000.0 / ui::motion::fastMs));
            setAlpha (a);
            fading = a < 1.0f;
        }
        return gliding || fading;
    }
    bool movingForCheck() const noexcept { return gliding || fading; }
    juce::Point<int> glideTargetForCheck() const noexcept { return glideTo.roundToInt(); }

    // one pass of the watch (the timer's; tests call it); true when it hid the tip
    bool check()
    {
        if (! isVisible())
            return false;
        auto* over = owner.getComponent();
        const auto pointerOff = [over] {
            const auto pointer = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
            return ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() && ! theme::pointOnVisiblePart (*over, pointer);
        };
        if ((hideAt > 0.0 && juce::Time::getMillisecondCounterHiRes() >= hideAt) || over == nullptr || ! over->isShowing()
            || over->localAreaToGlobal (controlArea) != shownAt || (focused && (over->getPeer() == nullptr || ! over->getPeer()->isFocused()))
            || (hideAt == 0.0 && pointerOff()))
        {
            hide();
            return true;
        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        // a small glassy pill with an accent edge (round 122: the value pop-up while dragging)
        const auto r = getLocalBounds().toFloat().reduced (1.0f, 1.5f);
        const auto corner = r.getHeight() * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), corner);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff30333c), 0.0f, r.getY(), juce::Colour (0xff1e2026), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, corner);
        g.setColour (colour::accent.withAlpha (theme::alpha::bold));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + corner, r.getRight() - corner);
        g.setColour (colour::textPrimary);
        g.setFont (font (type::small, true));
        g.drawText (text, getLocalBounds(), juce::Justification::centred, false);
    }

private:
    void timerCallback() override
    {
        if (check())
            return;
        // (issue #501: the vertical blank is let go once the read-out landed; a window without vertical blanks lands it here)
        if (! gliding && ! fading && ! vblank.isEmpty())
            vblank = juce::VBlankAttachment();
        else if ((gliding || fading) && juce::Time::getMillisecondCounterHiRes() - lastFrameMs > 120.0)
        {
            if (gliding)
                setTopLeftPosition ((glidePos = glideTo).roundToInt());
            setAlpha (1.0f);
            gliding = fading = false;
        }
    }

    // issue #501 (round 190yv): the glide (35 ms time constant: ~95 % of the way in 0.1 s) and the fade-in
    static constexpr double glideTau = 0.035;
    juce::VBlankAttachment vblank;
    juce::Point<float> glidePos, glideTo;
    bool gliding = false, fading = false;
    double lastFrame = 0.0, lastFrameMs = 0.0;

    juce::String text;
    juce::Component::SafePointer<juce::Component> owner;
    juce::Rectangle<int> controlArea, shownAt;
    bool focused = false;
    double hideAt = 0.0; // (a flash: when it goes)
};

// Owns the tip; deleted by JUCE before the message loop goes away.
struct ValueTipHolder final : juce::DeletedAtShutdown
{
    ValueTip tip;
    static ValueTipHolder*& instance()
    {
        static ValueTipHolder* holder = nullptr;
        return holder;
    }
    ~ValueTipHolder() override { instance() = nullptr; }
};

ValueTip& valueTip()
{
    auto*& holder = ValueTipHolder::instance();
    if (holder == nullptr)
        holder = new ValueTipHolder();
    return holder->tip;
}
} // namespace

void showValueTip (juce::Component& over, juce::Rectangle<int> control, const juce::String& text)
{
    valueTip().show (over, control, text, false);
}

void showHoverValueTip (juce::Component& over, juce::Rectangle<int> control, const juce::String& text)
{
    valueTip().show (over, control, text, false, true);
}

void flashValueTip (juce::Component& over, juce::Rectangle<int> control, const juce::String& text)
{
    valueTip().show (over, control, text, true);
}

bool checkValueTipNow()
{
    auto* holder = ValueTipHolder::instance();
    return holder != nullptr && holder->tip.check();
}

// issue #501 (round 190yv): the read-out's glide for checks: steps one frame `ms` after the last, true while it moves
bool stepValueTipForCheck (double ms)
{
    auto* holder = ValueTipHolder::instance();
    if (holder == nullptr)
        return false;
    static double t = 1000.0;
    t += ms / 1000.0;
    return holder->tip.movingForCheck() && holder->tip.frame (t);
}

juce::Rectangle<int> valueTipBoundsForCheck()
{
    auto* holder = ValueTipHolder::instance();
    return holder != nullptr ? holder->tip.getBounds() : juce::Rectangle<int>();
}

bool valueTipShown()
{
    auto* holder = ValueTipHolder::instance();
    return holder != nullptr && holder->tip.isVisible();
}

void hideValueTip()
{
    if (auto* holder = ValueTipHolder::instance())
        holder->tip.hide();
}

// --- hints -------------------------------------------------------------------------------------

void drawFittingText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification just, juce::Font font,
                      float minHeight, float room)
{
    // round 190zx (owner: plugin windows' paint; integration 6 measured ui::drawFittingText 17.4 M -> 28.3 M instructions in
    // Lattice Mod's paint after 190zp-a's caption room): the widths come from ui::textcache (shaped once per font and text,
    // not at every paint) and the glyphs are drawn from its kept layouts; the same widths, sizes and glyphs as before
    room = juce::jmax (area.getWidth(), room);
    auto width = textcache::stringWidth (font, text);
    for (auto h = font.getHeight(); width > room && h > minHeight;)
    {
        h = juce::jmax (minHeight, h - 0.5f);
        font = font.withHeight (h);
        width = textcache::stringWidth (font, text);
    }
    g.setFont (font);
    auto box = area;
    if (width > area.getWidth() && room > area.getWidth())
    {
        const auto w = juce::jmin (room, width + 2.0f);
        box = just.testFlags (juce::Justification::left)    ? area.withWidth (w)
              : just.testFlags (juce::Justification::right) ? area.withLeft (area.getRight() - w)
                                                            : area.withSizeKeepingCentre (w, area.getHeight());
    }
    textcache::drawFittedText (g, text, box.toNearestInt(), just, 1, 1.0f);
}

void setHint (juce::Component& c, const juce::String& text, bool hasMenu, bool automatable)
{
    c.getProperties().set (hintProperty, text);
    c.getProperties().set (hintMenuProperty, hasMenu);
    c.getProperties().set (hintAutoProperty, automatable);
    titleFromHint (c, text); // (round 190yl, bf9ad7: a screen reader's name for an icon control)
}

// --- round 190yv (C-controlMenu f0e1ec): menu item hints -------------------------------------------------------------------
namespace
{
struct MenuHintState
{
    juce::String shown;                                // the hint posted now ("" none)
    juce::Component::SafePointer<juce::Component> menu; // the menu window it belongs to (modal while it shows)
    int generation = 0;                                // a newer hint (or none) ends the older one's keep-alive
};
MenuHintState& menuHintState()
{
    static MenuHintState state;
    return state;
}
constexpr int menuHintHoldMs = 700; // (posted again every 250 ms while its menu shows)

void stopMenuHint()
{
    auto& state = menuHintState();
    if (state.shown.isEmpty())
        return;
    state.shown.clear();
    state.menu = nullptr;
    ++state.generation;
    clearPostedHint();
}

void keepMenuHint (int generation)
{
    // (Timer::callAfterDelay's invoker is DeletedAtShutdown: a pending one at quit is no leak)
    juce::Timer::callAfterDelay (250, [generation] {
        auto& state = menuHintState();
        if (generation != state.generation || state.shown.isEmpty())
            return;
        if (state.menu == nullptr || ! state.menu->isShowing())
        {
            stopMenuHint(); // (the menu closed without a pick)
            return;
        }
        postHint ({ state.shown, {}, false, false }, menuHintHoldMs);
        keepMenuHint (generation);
    });
}

void showMenuHint (const juce::String& hint)
{
    auto& state = menuHintState();
    if (hint.isEmpty())
    {
        stopMenuHint();
        return;
    }
    if (hint == state.shown) // (the same row painted again)
        return;
    state.shown = hint;
    state.menu = juce::Component::getCurrentlyModalComponent(); // (an open menu window is modal, a sub-menu's too)
    ++state.generation;
    postHint ({ hint, {}, false, false }, menuHintHoldMs);
    keepMenuHint (state.generation);
}

struct MenuItemHint final : juce::PopupMenu::CustomCallback
{
    explicit MenuItemHint (juce::String h) : hint (std::move (h)) {}
    bool menuItemTriggered() override
    {
        stopMenuHint();
        return true; // (the item runs as before)
    }
    juce::String hint;
};
} // namespace

void setMenuItemHint (juce::PopupMenu::Item& item, const juce::String& hint)
{
    if (item.customCallback == nullptr || dynamic_cast<MenuItemHint*> (item.customCallback.get()) != nullptr) // (never replaces another callback)
        item.customCallback = hint.isEmpty() ? nullptr : new MenuItemHint (hint);
}

juce::String menuItemHint (const juce::PopupMenu::Item& item)
{
    if (const auto* h = dynamic_cast<const MenuItemHint*> (item.customCallback.get()))
        return h->hint;
    return {};
}

void menuItemHighlighted (const juce::PopupMenu::Item& item)
{
    showMenuHint (item.isSeparator || item.isSectionHeader ? juce::String() : menuItemHint (item));
}

void addItemWithHint (juce::PopupMenu& menu, const juce::String& text, bool enabled, std::function<void()> action, const juce::String& hint)
{
    juce::PopupMenu::Item item (text);
    item.isEnabled = enabled;
    item.action = std::move (action);
    setMenuItemHint (item, hint);
    menu.addItem (std::move (item));
}

juce::String menuHintShownForCheck()
{
    return menuHintState().shown;
}

Hint valueHint (const ValueSpec& spec, double value, const juce::String& gesture)
{
    Hint h;
    h.text = spec.name + (gesture.isNotEmpty() ? " - " + gesture : juce::String());
    h.value = spec.text (value);
    h.automatable = spec.target.has_value();
    h.hasMenu = true;
    return h;
}

namespace
{
juce::String sliderName (juce::Slider& s)
{
    if (s.getTooltip().isNotEmpty())
        return s.getTooltip().upToFirstOccurrenceOf ("\n", false, false);

    // a label attached to the slider, or the closest label above it
    if (auto* parent = s.getParentComponent())
    {
        juce::Label* best = nullptr;
        int bestDistance = 60;

        for (auto* child : parent->getChildren())
            if (auto* label = dynamic_cast<juce::Label*> (child))
            {
                if (label->getAttachedComponent() == &s)
                    return label->getText();

                const auto d = std::abs (label->getBounds().getCentreX() - s.getBounds().getCentreX())
                               + std::abs (label->getBottom() - s.getY());
                if (label->isVisible() && label->getBottom() <= s.getY() + 4 && d < bestDistance)
                {
                    best = label;
                    bestDistance = d;
                }
            }

        if (best != nullptr)
            return best->getText();
    }

    return s.getName().isNotEmpty() ? s.getName() : tr ("Knob");
}

ValueSpec sliderSpec (juce::Slider& s)
{
    ValueSpec spec;
    spec.name = sliderName (s);
    spec.minimum = s.getMinimum();
    spec.maximum = s.getMaximum();
    spec.interval = s.getInterval();
    spec.defaultValue = s.isDoubleClickReturnEnabled() ? s.getDoubleClickReturnValue() : s.getMinimum();
    juce::Component::SafePointer<juce::Slider> safe (&s);
    spec.toText = [safe] (double v) { return safe != nullptr ? safe->getTextFromValue (v) : juce::String (v); };
    spec.fromText = [safe] (const juce::String& t) -> std::optional<double> {
        if (safe == nullptr || ! leadingNumber (t))
            return std::nullopt;
        return safe->getValueFromText (t);
    };
    return spec;
}

juce::Slider* sliderOf (juce::Component* c)
{
    if (auto* s = dynamic_cast<juce::Slider*> (c))
        return s;

    return c != nullptr ? c->findParentComponentOfClass<juce::Slider>() : nullptr;
}

bool takesContract (juce::Slider* s)
{
    return s != nullptr && ! s->getProperties().contains (ownContractProperty) && s->getSliderStyle() != juce::Slider::IncDecButtons
           && s->getSliderStyle() != juce::Slider::TwoValueHorizontal && s->getSliderStyle() != juce::Slider::TwoValueVertical
           && s->getSliderStyle() != juce::Slider::ThreeValueHorizontal && s->getSliderStyle() != juce::Slider::ThreeValueVertical;
}

void configure (juce::Slider& s)
{
    if (s.getProperties().contains (configuredProperty))
        return;

    s.getProperties().set (configuredProperty, true);
    s.getProperties().set (sensitivityProperty, s.getMouseDragSensitivity());
    s.setVelocityModeParameters (1.0, 1, 0.0, false); // Ctrl means "fine", not "velocity mode"
    s.setScrollWheelEnabled (false);                  // the wheel is handled below (small steps, Ctrl finer)
    s.setPopupMenuEnabled (false);
}

// sliders that show no value of their own get the floating read-out
bool wantsValueTip (juce::Slider& s)
{
    // (issue #299, round 190ri: a slider showing JUCE's own value bubble — setPopupDisplayEnabled — gets no second one)
    // (issue #445, round 190xm: nor one whose owner shows its value beside it)
    return s.getTextBoxPosition() == juce::Slider::NoTextBox && s.getCurrentPopupDisplay() == nullptr && ! s.getProperties().contains (ownReadoutProperty);
}

// `scale` = controls::fineScale: 1 plain, fineFactor with Ctrl, ultraFineFactor with Ctrl+Shift
void setFine (juce::Slider& s, double scale)
{
    const auto base = (int) s.getProperties().getWithDefault (sensitivityProperty, 250);
    const auto wanted = scale < 1.0 ? (int) (base / scale) : base;

    if (s.getMouseDragSensitivity() != wanted)
        s.setMouseDragSensitivity (wanted);
}

// Issue #519 (round 190zp-c): where each scrolling view stood after the last mouse event the contract saw. A slider that
// takes a wheel gesture (it started on it) has already passed the event up to its view (its own wheel is off so that a
// gesture started elsewhere scrolls past it): the view is put back where it stood, so turning a knob never scrolls the page.
constexpr const char* wheelViewPosProperty = "lynxWheelViewPos";
void keepViewPosition (juce::Component* c)
{
    if (auto* view = scrollingViewOf (c))
        view->getProperties().set (wheelViewPosProperty, view->getViewPosition().toString());
}
void restoreViewPosition (juce::Component* c)
{
    auto* view = scrollingViewOf (c);
    if (view == nullptr || ! view->getProperties().contains (wheelViewPosProperty))
        return;
    const auto parts = juce::StringArray::fromTokens (view->getProperties()[wheelViewPosProperty].toString(), ",", "");
    if (parts.size() == 2)
    {
        const juce::Point<int> before (parts[0].trim().getIntValue(), parts[1].trim().getIntValue());
        if (view->getViewPosition() != before)
            view->setViewPosition (before);
    }
}

struct SliderContract final : juce::MouseListener
{
    // Issue #519 (round 190zp-c): a slider the pointer reaches without moving (the page scrolled it under a still pointer)
    // gets the contract on the enter JUCE sends before that wheel event; before, its own JUCE wheel took the event and the
    // page stopped scrolling
    void mouseEnter (const juce::MouseEvent& e) override
    {
        if (auto* s = sliderOf (e.eventComponent); takesContract (s))
            configure (*s);
        keepViewPosition (e.eventComponent);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        keepViewPosition (e.eventComponent);
        if (auto* s = sliderOf (e.eventComponent); takesContract (s))
            configure (*s);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* s = sliderOf (e.eventComponent);

        if (! takesContract (s) || ! s->isEnabled())
            return;

        configure (*s);
        setFine (*s, controls::fineScale (flmods::ctrl (e.mods), e.mods.isShiftDown()));
        juce::Component::SafePointer<juce::Slider> safe (s);
        auto set = [safe] (double v) {
            if (safe != nullptr)
                safe->setValue (v, juce::sendNotificationSync);
        };

        if (e.mods.isPopupMenu())
        {
            if (! s->getProperties().contains (ownMenuProperty)) // (a knob with its own parameter menu shows only that)
                showValueMenu (*s, nullptr, sliderSpec (*s), s->getValue(), set);
        }
        else if (e.mods.isMiddleButtonDown())
            set (sliderSpec (*s).defaultValue);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        keepViewPosition (e.eventComponent); // (#519: a scroll bar dragged)
        if (auto* s = sliderOf (e.eventComponent); takesContract (s))
        {
            setFine (*s, controls::fineScale (flmods::ctrl (e.mods), e.mods.isShiftDown()));
            if (wantsValueTip (*s) && ! e.mods.isPopupMenu())
                showValueTip (*s, s->getLocalBounds(), s->getTextFromValue (s->getValue()));
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (auto* s = sliderOf (e.eventComponent); takesContract (s))
        {
            setFine (*s, 1.0);
            if (wantsValueTip (*s))
                hideValueTip();
        }
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        observeWheelGesture (e); // (every wheel event, over a control or not: where the gesture started)
        auto* s = sliderOf (e.eventComponent);
        const juce::ScopeGuard kept { [c = juce::Component::SafePointer<juce::Component> (e.eventComponent)] { keepViewPosition (c.getComponent()); } };

        if (! takesContract (s) || ! s->isEnabled())
            return;

        const bool overChild = e.eventComponent != s && e.eventComponent != nullptr && s->isParentOf (e.eventComponent);
        if (! s->getProperties().contains (configuredProperty))
        {
            configure (*s); // (#519: from the next event on; this one JUCE's slider had already)
            if (! overChild)  // (round 191m: over its box JUCE's slider gets it after this, and leaves it to the contract now)
                return;
        }

        if (const auto v = wheelValueImpl (s->getValue(), e, wheel, sliderSpec (*s), false)) // (a juce::Slider bubbles the wheel to its view itself)
        {
            restoreViewPosition (s); // (#519: the knob's gesture: the page stays where it was)
            s->setValue (*v, juce::sendNotificationSync);
            if (wantsValueTip (*s))
                flashValueTip (*s, s->getLocalBounds(), s->getTextFromValue (s->getValue()));
        }
        else if (overChild)
        {
            // Issue #519 (round 191m): over the value box that covers a bar slider (or a slider's text box) the box's own
            // handler drops the wheel, and the slider's late copy of it is left to this contract (JUCE fix 490): the event
            // the knob does not take goes up to the page from here, as from the slider itself (a page scroll goes on).
            s->juce::Component::mouseWheelMove (e.getEventRelativeTo (s), wheel);
        }
    }
};

std::unique_ptr<SliderContract>& contract()
{
    static std::unique_ptr<SliderContract> instance;
    return instance;
}
} // namespace

void showSliderMenu (juce::Slider& slider, AudioEngine* engine, const std::optional<AutomationTarget>& target)
{
    auto spec = sliderSpec (slider);
    spec.target = target;
    juce::Component::SafePointer<juce::Slider> safe (&slider);
    showValueMenu (slider, engine, spec, slider.getValue(), [safe] (double v) {
        if (safe != nullptr)
            safe->setValue (v, juce::sendNotificationSync);
    });
}

void setOwnMenu (juce::Slider& slider)
{
    slider.getProperties().set (ownMenuProperty, true);
}

void setOwnReadout (juce::Slider& slider)
{
    slider.getProperties().set (ownReadoutProperty, true);
}

Hint hintFor (juce::Component* component, juce::Point<int> position)
{
    for (auto* c = component; c != nullptr; c = c->getParentComponent())
    {
        if (auto* source = dynamic_cast<HintSource*> (c))
        {
            auto h = source->hintAt (position);
            if (! h.isEmpty())
                return h;
        }

        if (auto* s = dynamic_cast<juce::Slider*> (c))
        {
            Hint h;
            h.text = c->getProperties().contains (hintProperty) ? c->getProperties()[hintProperty].toString() : sliderName (*s);
            h.value = s->getTextFromValue (s->getValue());
            h.hasMenu = true;
            h.automatable = (bool) c->getProperties().getWithDefault (hintAutoProperty, false);
            return h;
        }

        if (c->getProperties().contains (hintProperty))
        {
            Hint h;
            h.text = c->getProperties()[hintProperty].toString();
            h.hasMenu = c->getProperties()[hintMenuProperty];
            h.automatable = c->getProperties()[hintAutoProperty];
            return h;
        }

        if (auto* client = dynamic_cast<juce::TooltipClient*> (c))
            if (const auto tip = client->getTooltip(); tip.isNotEmpty())
            {
                Hint h;
                h.text = tip.replace ("\n", "   ");
                return h;
            }

        if (auto* parent = c->getParentComponent())
            position = parent->getLocalPoint (c, position);
    }

    return {};
}

void sendWheelAsJuceDoes (juce::Component& target, juce::Point<float> position, juce::int64 ms, const juce::MouseWheelDetails& wheel, bool entered)
{
    const auto time = juce::Time (ms);
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const juce::MouseEvent e (source, position, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, time, position, time, 0, false);
    if (entered && contract() != nullptr)
        contract()->mouseEnter (e); // (JUCE: the component under the still pointer changed: the enter comes first)
    target.mouseWheelMove (e, wheel); // (JUCE: the component's own handler, which may pass it up to its view)
    if (contract() != nullptr)
        contract()->mouseWheelMove (e, wheel); // (then the Desktop's listeners)
}

void sendWheelForTests (juce::Component& target, juce::Point<float> position, juce::int64 ms, const juce::MouseWheelDetails& wheel, juce::ModifierKeys mods)
{
    const auto time = juce::Time (ms);
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const juce::MouseEvent e (source, position, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, time, position, time, 0, false);

    if (contract() != nullptr)
    {
        contract()->mouseMove (e);
        contract()->mouseWheelMove (e, wheel);
    }

    target.mouseWheelMove (e, wheel);
}

void installSliderContract()
{
    if (contract() == nullptr)
    {
        contract() = std::make_unique<SliderContract>();
        juce::Desktop::getInstance().addGlobalMouseListener (contract().get());
    }
}

void uninstallSliderContract()
{
    if (contract() != nullptr)
    {
        juce::Desktop::getInstance().removeGlobalMouseListener (contract().get());
        contract().reset();
    }
}
namespace
{
class ItemHeader final : public juce::PopupMenu::CustomComponent
{
public:
    ItemHeader (juce::String k, juce::String n, juce::Colour c, std::function<void()> dc = {})
        : juce::PopupMenu::CustomComponent (false), kind (std::move (k)), name (std::move (n)), colour (c), onDoubleClick (std::move (dc))
    {
        if (onDoubleClick)
            setMouseCursor (juce::MouseCursor::IBeamCursor);
    }

    // issue #12: a double-click on the title renames (the pattern's, the mixer insert's menu); the menu closes first
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! onDoubleClick)
            return;
        auto action = onDoubleClick;
        juce::PopupMenu::dismissAllActiveMenus();
        juce::MessageManager::callAsync (std::move (action));
    }

    void getIdealSize (int& width, int& height) override
    {
        const juce::Font big (theme::font (theme::type::body, true)), small (theme::font (theme::type::caption, true));
        width = juce::jmax (160, juce::jmax (juce::GlyphArrangement::getStringWidthInt (big, name), juce::GlyphArrangement::getStringWidthInt (small, kind)) + 32);
        height = kind.isNotEmpty() ? 40 : 28;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat().reduced (4.0f, 3.0f);
        const auto base = colour.isTransparent() ? colour::bg5 : tame (colour);
        g.setColour (base.withAlpha (0.9f));
        g.fillRoundedRectangle (r, radius::md);
        g.setColour (base.brighter (0.25f));
        g.fillRoundedRectangle (r.removeFromLeft (4.0f), 2.0f);
        const auto text = base.getPerceivedBrightness() > 0.6f ? colour::bg0 : colour::textPrimary;
        auto area = getLocalBounds().reduced (14, 4);
        if (kind.isNotEmpty())
        {
            g.setFont (font (type::caption - 1.0f, true));
            g.setColour (text.withAlpha (0.7f));
            g.drawText (caps (kind), area.removeFromTop (13), juce::Justification::bottomLeft, true);
        }
        g.setFont (font (type::body, true));
        g.setColour (text);
        g.drawText (name, area, juce::Justification::centredLeft, true);
    }

private:
    juce::String kind, name;
    juce::Colour colour;
    std::function<void()> onDoubleClick;
};
} // namespace

void addItemHeader (juce::PopupMenu& menu, const juce::String& kind, const juce::String& name, juce::Colour colour,
                    std::function<void()> onDoubleClick)
{
    juce::PopupMenu::Item item (name);
    item.customComponent = new ItemHeader (kind, name, colour, std::move (onDoubleClick));
    item.isEnabled = false;
    menu.addItem (std::move (item));
}
} // namespace lynx::ui
