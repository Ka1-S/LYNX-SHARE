#pragma once

// Round 190zg-b (K-a11yScreenReader d5a8e4): what a screen reader reads from LYNX's painted controls.
//
// LYNX draws most of its controls itself (a Channel rack row, its pan / volume knobs, a Mixer strip are pixels of one
// big component, not JUCE widgets), so a screen reader saw one unnamed box per panel. This gives them:
//  - valueHandler(): a juce::AccessibilityHandler with a ValueInterface (a knob's title, its value as the hint shows it,
//    its range, set from the reader) and the press / showMenu actions;
//  - Proxy: an empty, see-through child component standing for a painted thing (a rack row, a knob, a mixer strip) at
//    its bounds, with its role, title, value text and actions as std::functions. A panel makes its proxies only once a
//    screen reader asks for the panel (createAccessibilityHandler), so without one nothing changes: no children, no
//    paint, no work. They are mouse-transparent and paint nothing.
//
// Linux has no AT-SPI bridge in JUCE 8 (K-a11yScreenReader f8a667): the handlers exist there and the checks walk them,
// but no reader receives them.

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/ValueControl.h"

namespace lynx::a11y
{
// A value (knob / fader / number box) read and set as its control does
struct Value
{
    std::function<double()> get;
    std::function<void (double)> set;  // empty: read-only
    std::function<juce::String (double)> text;
    std::function<std::optional<double> (const juce::String&)> parse;
    double minimum = 0.0, maximum = 1.0, interval = 0.0;

    static Value of (const ui::ValueSpec& spec, std::function<double()> get, std::function<void (double)> set)
    {
        Value v;
        v.get = std::move (get);
        v.set = std::move (set);
        v.text = [spec] (double x) { return spec.text (x); };
        v.parse = [spec] (const juce::String& t) { return spec.parse (t); };
        v.minimum = spec.minimum;
        v.maximum = spec.maximum;
        v.interval = spec.interval;
        return v;
    }
};

class ValueInterface final : public juce::AccessibilityValueInterface
{
public:
    explicit ValueInterface (Value v) : value (std::move (v)) {}
    bool isReadOnly() const override { return ! value.set; }
    double getCurrentValue() const override { return value.get ? value.get() : 0.0; }
    juce::String getCurrentValueAsString() const override { return value.text ? value.text (getCurrentValue()) : juce::String (getCurrentValue()); }
    void setValue (double v) override
    {
        if (value.set)
            value.set (juce::jlimit (value.minimum, value.maximum, v));
    }
    void setValueAsString (const juce::String& typed) override
    {
        if (value.parse)
            if (const auto v = value.parse (typed))
                setValue (*v);
    }
    AccessibleValueRange getRange() const override { return { { value.minimum, value.maximum }, value.interval }; }

private:
    Value value;
};

// What a proxy (or a handler made here) says and does
struct Spec
{
    juce::AccessibilityRole role = juce::AccessibilityRole::unspecified;
    std::function<juce::String()> title;
    std::function<juce::String()> help;        // the hint's text
    std::function<juce::String()> valueText;   // a row's state ("Muted, selected, Insert 2"): read-only text value
    std::optional<Value> value;                // a knob's value (a ValueInterface)
    std::function<void()> press;               // the main action (select / toggle)
    std::function<void()> showMenu;            // the right-click menu (at the thing, as Shift+F10 opens it)
    std::function<void()> toggle;
    std::function<bool()> selected, checked;   // its state flags
};

class TextValue final : public juce::AccessibilityTextValueInterface
{
public:
    explicit TextValue (std::function<juce::String()> t) : text (std::move (t)) {}
    bool isReadOnly() const override { return true; }
    juce::String getCurrentValueAsString() const override { return text ? text() : juce::String(); }
    void setValueAsString (const juce::String&) override {}

private:
    std::function<juce::String()> text;
};

class Handler final : public juce::AccessibilityHandler
{
public:
    Handler (juce::Component& c, const Spec& s)
        : juce::AccessibilityHandler (c, s.role, actionsOf (s), interfacesOf (s)), spec (s)
    {
    }
    juce::String getTitle() const override { return spec.title ? spec.title() : juce::String(); }
    juce::String getHelp() const override { return spec.help ? spec.help() : juce::String(); }
    juce::AccessibleState getCurrentState() const override
    {
        // (a row scrolled out of view is still read: a list's items all are)
        auto state = juce::AccessibilityHandler::getCurrentState().withAccessibleOffscreen();
        if (spec.selected)
            state = state.withSelectable();
        if (spec.selected && spec.selected())
            state = state.withSelected();
        if (spec.checked)
            state = state.withCheckable();
        if (spec.checked && spec.checked())
            state = state.withChecked();
        return state;
    }

private:
    Spec spec;

    static juce::AccessibilityActions actionsOf (const Spec& s)
    {
        juce::AccessibilityActions actions;
        if (s.press)
            actions.addAction (juce::AccessibilityActionType::press, s.press);
        if (s.showMenu)
            actions.addAction (juce::AccessibilityActionType::showMenu, s.showMenu);
        if (s.toggle)
            actions.addAction (juce::AccessibilityActionType::toggle, s.toggle);
        return actions;
    }
    static juce::AccessibilityHandler::Interfaces interfacesOf (const Spec& s)
    {
        if (s.value)
            return { std::unique_ptr<juce::AccessibilityValueInterface> (std::make_unique<ValueInterface> (*s.value)) };
        if (s.valueText)
            return { std::unique_ptr<juce::AccessibilityValueInterface> (std::make_unique<TextValue> (s.valueText)) };
        return {};
    }
};

// An invisible, mouse-transparent stand-in for a painted thing. `container`: it holds proxies of its own (a rack row's
// knobs) the reader walks into.
class Proxy final : public juce::Component
{
public:
    Proxy (Spec s, bool container = false) : spec (std::move (s))
    {
        setInterceptsMouseClicks (false, false);
        setWantsKeyboardFocus (false);
        setPaintingIsUnclipped (true);
        if (container)
            setFocusContainerType (juce::Component::FocusContainerType::focusContainer);
        setTitle (spec.title ? spec.title() : juce::String());
    }
    void paint (juce::Graphics&) override {}
    void update (Spec s)
    {
        spec = std::move (s);
        setTitle (spec.title ? spec.title() : juce::String());
        invalidateAccessibilityHandler(); // (the reader gets the new title / actions)
    }
    const Spec& getSpec() const noexcept { return spec; }

    std::vector<std::unique_ptr<Proxy>> children; // (a row's knobs; added by the owner)

private:
    Spec spec;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return std::make_unique<Handler> (*this, spec); }
};

// A panel's handler: a named group / list whose children are its proxies
inline std::unique_ptr<juce::AccessibilityHandler> panelHandler (juce::Component& panel, juce::AccessibilityRole role, std::function<juce::String()> title)
{
    Spec s;
    s.role = role;
    s.title = std::move (title);
    return std::make_unique<Handler> (panel, s);
}

// Every handler under `root` (depth first), for the checks: role, title, value text
struct Node
{
    juce::AccessibilityRole role;
    juce::String title, value;
    int depth = 0;
    bool press = false, showMenu = false, toggle = false, hasValueInterface = false;
};

inline void walk (juce::AccessibilityHandler& h, std::vector<Node>& out, int depth = 0, int limit = 4000)
{
    if ((int) out.size() >= limit)
        return;
    Node n;
    n.role = h.getRole();
    n.title = h.getTitle();
    n.depth = depth;
    if (auto* v = h.getValueInterface())
    {
        n.value = v->getCurrentValueAsString();
        n.hasValueInterface = true;
    }
    const auto& actions = h.getActions();
    n.press = actions.contains (juce::AccessibilityActionType::press);
    n.showMenu = actions.contains (juce::AccessibilityActionType::showMenu);
    n.toggle = actions.contains (juce::AccessibilityActionType::toggle);
    out.push_back (n);
    for (auto* child : h.getChildren())
        if (child != nullptr)
            walk (*child, out, depth + 1, limit);
}
} // namespace lynx::a11y
