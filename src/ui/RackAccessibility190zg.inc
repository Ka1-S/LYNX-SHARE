// Round 190zg-b (K-a11yScreenReader d5a8e4): what a screen reader reads from the Channel rack (ui/AccessibilityLynx.h).
// The rack is one painted component; once a reader asks for it, each channel gets an invisible stand-in at its row: a
// list item named as the channel, its state as its value ("Selected, Muted, Insert 2"), press = select, showMenu = the
// channel menu (as Shift+F10), toggle = mute; inside it the mute switch and the pan / volume knobs as a toggle and two
// sliders with the hint's value text. Without a reader nothing is made (a11yOn stays false).

std::unique_ptr<juce::AccessibilityHandler> ChannelRackComponent::createAccessibilityHandler()
{
    a11yOn = true;
    setFocusContainerType (juce::Component::FocusContainerType::focusContainer); // (a reader walks into its stand-ins; not the keys' Tab order)
    syncA11yRows();
    return a11y::panelHandler (*this, juce::AccessibilityRole::list, [] { return tr ("Channel Rack"); });
}

bool ChannelRackComponent::validChannel (int row) const
{
    return row >= 0 && row < (int) engine.getSong().channels.size();
}

a11y::Value ChannelRackComponent::a11yValue (Area area, int row)
{
    a11y::Value v;
    v.get = [this, area, row] { return validChannel (row) ? valueOf (area, row) : 0.0; };
    v.set = [this, area, row] (double x) {
        if (validChannel (row))
        {
            setValue (area, row, x);
            repaint();
        }
    };
    v.text = [this, area, row] (double x) { return validChannel (row) ? specFor (area, row).text (x) : juce::String(); };
    v.parse = [this, area, row] (const juce::String& t) { return validChannel (row) ? specFor (area, row).parse (t) : std::nullopt; };
    const auto spec = specFor (area, row);
    v.minimum = spec.minimum;
    v.maximum = spec.maximum;
    v.interval = spec.interval;
    return v;
}

void ChannelRackComponent::syncA11yRows()
{
    if (! a11yOn)
        return;
    const auto count = (int) engine.getSong().channels.size();
    while ((int) a11yRows.size() > count)
    {
        removeChildComponent (a11yRows.back().get());
        a11yRows.pop_back();
    }
    while ((int) a11yRows.size() < count)
    {
        const auto row = (int) a11yRows.size();
        a11y::Spec s;
        s.role = juce::AccessibilityRole::listItem;
        s.title = [this, row] { return validChannel (row) ? channelName (engine.getSong(), row) : juce::String(); };
        s.valueText = [this, row] {
            if (! validChannel (row))
                return juce::String();
            juce::StringArray parts;
            const auto selected = engine.getSelectedChannels();
            if (std::find (selected.begin(), selected.end(), row) != selected.end())
                parts.add (tr ("Selected"));
            if (engine.getSong().channels[(std::size_t) row].muted)
                parts.add (tr ("Muted"));
            parts.add (specFor (Area::route, row).text ((double) engine.getSong().channels[(std::size_t) row].mixerTrack));
            return parts.joinIntoString (", ");
        };
        s.press = [this, row] {
            if (validChannel (row))
            {
                engine.setSelectedChannel (row);
                repaint();
            }
        };
        s.showMenu = [this, row] {
            if (! validChannel (row))
                return;
            engine.setSelectedChannel (row);
            openContextMenuFromKeyboard();
        };
        s.toggle = [this, row] { toggleMute (row); };
        s.selected = [this, row] {
            const auto selected = engine.getSelectedChannels();
            return std::find (selected.begin(), selected.end(), row) != selected.end();
        };
        auto proxy = std::make_unique<a11y::Proxy> (s, true);

        a11y::Spec mute;
        mute.role = juce::AccessibilityRole::toggleButton;
        mute.title = [this, row] { return validChannel (row) ? channelName (engine.getSong(), row) + " - " + tr ("Mute") : juce::String(); };
        mute.toggle = [this, row] { toggleMute (row); };
        mute.press = mute.toggle;
        mute.checked = [this, row] { return validChannel (row) && engine.getSong().channels[(std::size_t) row].muted; };
        proxy->children.push_back (std::make_unique<a11y::Proxy> (mute));
        for (const auto area : { Area::pan, Area::volume })
        {
            a11y::Spec knob;
            knob.role = juce::AccessibilityRole::slider;
            knob.title = [this, area, row] { return validChannel (row) ? specFor (area, row).name : juce::String(); };
            knob.value = a11yValue (area, row);
            proxy->children.push_back (std::make_unique<a11y::Proxy> (knob));
        }
        for (auto& child : proxy->children)
            proxy->addAndMakeVisible (*child);
        addAndMakeVisible (*proxy);
        proxy->toBack(); // (under nothing: it paints nothing and takes no clicks)
        a11yRows.push_back (std::move (proxy));
    }
    for (int row = 0; row < count; ++row)
    {
        auto& proxy = *a11yRows[(std::size_t) row];
        const auto shown = isShown (row);
        proxy.setVisible (shown);
        if (! shown)
            continue;
        const auto bounds = juce::Rectangle<int> (stickyX, rowY (row), juce::jmax (1, getWidth() - stickyX), rowHeight);
        proxy.setBounds (bounds);
        if (proxy.children.size() == 3)
        {
            proxy.children[0]->setBounds (juce::Rectangle<int> (stickyX, rowY (row), muteWidth, rowHeight) - bounds.getPosition());
            proxy.children[1]->setBounds (controlBounds (Area::pan, row) - bounds.getPosition());
            proxy.children[2]->setBounds (controlBounds (Area::volume, row) - bounds.getPosition());
        }
    }
}
