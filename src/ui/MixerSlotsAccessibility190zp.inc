// Round 190zp-c (K-a11yScreenReader d5a8e4, after 190zg-b's strips; ui/AccessibilityLynx.h): what a screen reader reads
// from the Mixer's painted effect slots. Once a reader asks for the slots panel, each slot row in view gets an invisible
// stand-in: a list item named as its effect ("Fruity Limiter", or "Slot 3" when empty), its state as its value ("Selected,
// Off"), press = select it, showMenu = its menu (as a right-click on it), toggle = its on / off LED. Without a reader
// nothing is made.

std::unique_ptr<juce::AccessibilityHandler> EffectsPanel::createAccessibilityHandler()
{
    a11yOn = true;
    setFocusContainerType (juce::Component::FocusContainerType::focusContainer);
    syncA11ySlots();
    return a11y::panelHandler (*this, juce::AccessibilityRole::list, [] { return tr ("Effects"); });
}

void EffectsPanel::syncA11ySlots()
{
    if (! a11yOn)
        return;
    const auto count = juce::jmax (0, rowCount());
    while ((int) a11ySlots.size() > count)
    {
        removeChildComponent (a11ySlots.back().get());
        a11ySlots.pop_back();
    }
    while ((int) a11ySlots.size() < count)
    {
        const auto row = (int) a11ySlots.size();
        a11y::Spec s;
        s.role = juce::AccessibilityRole::listItem;
        s.title = [this, row] {
            const auto* list = slots();
            const auto i = effectIn (row);
            return list != nullptr && i >= 0 && i < (int) list->size() ? quickpick::slotName (engine, (*list)[(std::size_t) i]) : tr ("Slot {0}", { juce::String (row + 1) });
        };
        s.valueText = [this, row] {
            const auto* list = slots();
            const auto i = effectIn (row);
            juce::StringArray parts;
            if (list == nullptr || i < 0 || i >= (int) list->size())
                return tr ("Empty");
            if (i == selectedSlot)
                parts.add (tr ("Selected"));
            parts.add ((*list)[(std::size_t) i].enabled ? tr ("On") : tr ("Off"));
            return parts.joinIntoString (", ");
        };
        s.press = [this, row] {
            if (const auto i = effectIn (row); i >= 0)
                selectSlot (i);
        };
        s.showMenu = [this, row] {
            if (const auto i = effectIn (row); i >= 0)
                showSlotMenu (i);
            else
                showAddMenu (row);
        };
        s.toggle = [this, row] {
            const auto i = effectIn (row);
            if (i < 0)
                return;
            engine.editSong ([t = track, i] (Song& song) {
                if (t >= 0 && t < (int) song.mixer.size() && i < (int) song.mixer[(std::size_t) t].effects.size())
                {
                    auto& slot = song.mixer[(std::size_t) t].effects[(std::size_t) i];
                    slot.enabled = ! slot.enabled;
                }
            });
        };
        s.selected = [this, row] { return effectIn (row) >= 0 && effectIn (row) == selectedSlot; };
        s.checked = [this, row] {
            const auto* list = slots();
            const auto i = effectIn (row);
            return list != nullptr && i >= 0 && i < (int) list->size() && (*list)[(std::size_t) i].enabled;
        };
        auto proxy = std::make_unique<a11y::Proxy> (s, true);
        addAndMakeVisible (*proxy);
        proxy->toBack();
        a11ySlots.push_back (std::move (proxy));
    }
    for (int row = 0; row < count; ++row)
    {
        const auto r = slotBounds (row);
        auto& proxy = *a11ySlots[(std::size_t) row];
        proxy.setVisible (! r.isEmpty());
        if (! r.isEmpty())
            proxy.setBounds (r);
    }
}
