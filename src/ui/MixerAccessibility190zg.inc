// Round 190zg-b (ui/AccessibilityLynx.h). K-a11yScreenReader d5a8e4: what a screen reader reads from the Mixer's painted
// strips; C-mixer f869ab: the keyboard's focus ring on the selected strip.
//
// Once a reader asks for the strips, each insert gets an invisible stand-in at its strip: a list item named as the track
// ("Master", "Insert 1", its own name), its state as its value ("Selected, Muted"), press = select, showMenu = its menu
// (as Shift+F10); inside it the fader and the pan knob as sliders with the hint's value text, set as a drag sets them.
// Without a reader nothing is made.

std::unique_ptr<juce::AccessibilityHandler> MixerStrips::createAccessibilityHandler()
{
    a11yOn = true;
    setFocusContainerType (juce::Component::FocusContainerType::focusContainer); // (a reader walks into its stand-ins; not the keys' Tab order)
    syncA11yStrips();
    return a11y::panelHandler (*this, juce::AccessibilityRole::list, [] { return tr ("Mixer"); });
}

void MixerStrips::syncA11yStrips()
{
    if (! a11yOn)
        return;
    const auto& song = engine.getSong();
    const auto count = (int) song.mixer.size();
    auto valid = [this] (int t) { return t >= 0 && t < (int) engine.getSong().mixer.size(); };
    auto name = [this, valid] (int t) {
        if (! valid (t))
            return juce::String();
        const auto own = lynx::utf8text::toJuce (engine.getSong().mixer[(std::size_t) t].name).trim();
        return own.isNotEmpty() ? own : t == 0 ? tr ("Master") : tr ("Insert {0}", { juce::String (t) });
    };
    while ((int) a11yStrips.size() > count)
    {
        removeChildComponent (a11yStrips.back().get());
        a11yStrips.pop_back();
    }
    while ((int) a11yStrips.size() < count)
    {
        const auto t = (int) a11yStrips.size();
        a11y::Spec s;
        s.role = juce::AccessibilityRole::listItem;
        s.title = [name, t] { return name (t); };
        s.valueText = [this, valid, t] {
            if (! valid (t))
                return juce::String();
            juce::StringArray parts;
            if (std::find (selection.begin(), selection.end(), t) != selection.end())
                parts.add (tr ("Selected"));
            const auto& track = engine.getSong().mixer[(std::size_t) t];
            if (track.muted)
                parts.add (tr ("Muted"));
            if (track.solo)
                parts.add (tr ("Solo"));
            parts.add (specFor (Part::fader, t).text (valueOf (Part::fader, t)));
            return parts.joinIntoString (", ");
        };
        s.press = [this, valid, t] {
            if (valid (t))
            {
                selectTrack (t);
                if (onSelectionChanged)
                    onSelectionChanged (t);
            }
        };
        s.showMenu = [this, valid, t] {
            if (valid (t))
            {
                selectTrack (t);
                openMenuForSelected();
            }
        };
        s.selected = [this, t] { return std::find (selection.begin(), selection.end(), t) != selection.end(); };
        auto proxy = std::make_unique<a11y::Proxy> (s, true);
        for (const auto part : { Part::fader, Part::pan })
        {
            a11y::Spec knob;
            knob.role = juce::AccessibilityRole::slider;
            knob.title = [this, valid, part, t] { return valid (t) ? specFor (part, t).name : juce::String(); };
            a11y::Value v;
            v.get = [this, valid, part, t] { return valid (t) ? valueOf (part, t) : 0.0; };
            v.set = [this, valid, part, t] (double x) {
                if (valid (t))
                {
                    setValue (part, t, x);
                    repaint();
                }
            };
            v.text = [this, valid, part, t] (double x) { return valid (t) ? specFor (part, t).text (x) : juce::String(); };
            v.parse = [this, valid, part, t] (const juce::String& typed) { return valid (t) ? specFor (part, t).parse (typed) : std::nullopt; };
            const auto spec = specFor (part, t);
            v.minimum = spec.minimum;
            v.maximum = spec.maximum;
            v.interval = spec.interval;
            knob.value = v;
            proxy->children.push_back (std::make_unique<a11y::Proxy> (knob));
        }
        for (auto& child : proxy->children)
            proxy->addAndMakeVisible (*child);
        addAndMakeVisible (*proxy);
        proxy->toBack();
        a11yStrips.push_back (std::move (proxy));
    }
    for (int t = 0; t < count; ++t)
    {
        auto& proxy = *a11yStrips[(std::size_t) t];
        const auto x = stripX (t);
        const auto shown = ! isHidden (t) && x != hiddenX;
        proxy.setVisible (shown);
        if (! shown)
            continue;
        const auto bounds = juce::Rectangle<int> (x, 0, juce::jmax (1, stripWidthOf (t)), juce::jmax (1, getHeight()));
        proxy.setBounds (bounds);
        if (proxy.children.size() == 2)
        {
            proxy.children[0]->setBounds (faderArea (t) - bounds.getPosition());
            proxy.children[1]->setBounds (panArea (t) - bounds.getPosition());
        }
    }
}

// C-mixer f869ab: the selected strip's focus ring while the keys move the selection (FL's Left / Right, Alt+Left / Right,
// Shift+F10), as the dialogs' buttons and the Simple layout's pads show theirs (ui/DialogFrame.h); a click hides it
void MixerStrips::paintKeyRing (juce::Graphics& g)
{
    if (! keyRing || (keysHere && ! keysHere()) || selected < 0 || selected >= (int) engine.getSong().mixer.size() || isHidden (selected))
        return;
    const auto box = juce::Rectangle<int> (stripX (selected), 0, stripWidthOf (selected), getHeight()).toFloat().reduced (1.5f);
    g.setColour (theme::colour::accent);
    g.drawRoundedRectangle (box, theme::radius::sm, 2.0f);
}
