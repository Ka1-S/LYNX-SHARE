// Round 190zp-c (K-a11yScreenReader d5a8e4, after 190zg-b's rack / mixer / playlist; ui/AccessibilityLynx.h): what a screen
// reader reads from the Piano roll's painted notes. Once a reader asks for the Piano roll, each note of the pattern (up to
// 1024) gets an invisible stand-in at its rectangle: a list item named as its key ("C5"), its place, length and velocity as
// its value ("bar 2 beat 1, 4 steps, velocity 78 %, selected"), press = select only it. Notes out of view stay listed;
// without a reader nothing is made.

std::unique_ptr<juce::AccessibilityHandler> PianoRollComponent::createAccessibilityHandler()
{
    a11yOn = true;
    setFocusContainerType (juce::Component::FocusContainerType::focusContainer);
    syncA11yNotes();
    return a11y::panelHandler (*this, juce::AccessibilityRole::list, [] { return tr ("Piano Roll"); });
}

void PianoRollComponent::syncA11yNotes()
{
    if (! a11yOn)
        return;
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto count = juce::jmin ((int) notes.size(), 1024);
    auto valid = [this] (int i) { return i >= 0 && i < (int) currentPattern (engine.getSong()).notes.size(); };
    while ((int) a11yNotes.size() > count)
    {
        removeChildComponent (a11yNotes.back().get());
        a11yNotes.pop_back();
    }
    while ((int) a11yNotes.size() < count)
    {
        const auto i = (int) a11yNotes.size();
        a11y::Spec s;
        s.role = juce::AccessibilityRole::listItem;
        s.title = [this, valid, i] { return valid (i) ? keyName (currentPattern (engine.getSong()).notes[(std::size_t) i].key) : juce::String(); };
        s.valueText = [this, valid, i] {
            if (! valid (i))
                return juce::String();
            const auto& n = currentPattern (engine.getSong()).notes[(std::size_t) i];
            const auto bar = n.start / (4 * ppq), beat = (n.start % (4 * ppq)) / ppq;
            auto text = tr ("bar {0} beat {1}, {2} steps, velocity {3} %", { juce::String (bar + 1), juce::String (beat + 1),
                                                                             juce::String ((double) n.length / (double) ticksPerStep, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."),
                                                                             juce::String (juce::roundToInt (n.velocity * 100.0f)) });
            if (std::binary_search (selection.begin(), selection.end(), i))
                text << ", " << tr ("Selected");
            if (n.muted)
                text << ", " << tr ("Muted");
            return text;
        };
        s.press = [this, valid, i] {
            if (valid (i))
            {
                selection = { i };
                repaint();
            }
        };
        s.selected = [this, i] { return std::binary_search (selection.begin(), selection.end(), i); };
        auto proxy = std::make_unique<a11y::Proxy> (s, true);
        addAndMakeVisible (*proxy);
        proxy->toBack();
        a11yNotes.push_back (std::move (proxy));
    }
    for (int i = 0; i < count; ++i)
    {
        // every note stays in the reader's list (a note scrolled out of view sits at the nearest edge, 1 px; the handler
        // reports it offscreen-capable): the list is the pattern's, not only what the view shows
        const auto r = noteRect (notes[(std::size_t) i]).getSmallestIntegerContainer();
        auto& proxy = *a11yNotes[(std::size_t) i];
        const auto inside = r.getIntersection (getLocalBounds());
        proxy.setVisible (true);
        proxy.setBounds (! inside.isEmpty() ? inside
                                            : juce::Rectangle<int> (juce::jlimit (0, juce::jmax (0, getWidth() - 1), r.getX()),
                                                                    juce::jlimit (0, juce::jmax (0, getHeight() - 1), r.getY()), 1, 1));
    }
}
