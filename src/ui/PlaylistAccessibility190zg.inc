// Round 190zg-b (K-a11yScreenReader d5a8e4; ui/AccessibilityLynx.h): what a screen reader reads from the Playlist's
// painted track headers. Once a reader asks for the Playlist, each track gets an invisible stand-in at its header: a list
// item named as the track ("Track 3", its own name), its state as its value ("Selected, Muted"), press = select,
// showMenu = the track menu, toggle = mute (the header's LED). Their places follow the song's changes and the size;
// without a reader nothing is made.

std::unique_ptr<juce::AccessibilityHandler> PlaylistComponent::createAccessibilityHandler()
{
    a11yOn = true;
    setFocusContainerType (juce::Component::FocusContainerType::focusContainer); // (a reader walks into its stand-ins; not the keys' Tab order)
    syncA11yTracks();
    return a11y::panelHandler (*this, juce::AccessibilityRole::list, [] { return tr ("Playlist"); });
}

void PlaylistComponent::syncA11yTracks()
{
    if (! a11yOn)
        return;
    const auto count = numTracks();
    auto valid = [this] (int t) { return t >= 0 && t < numTracks(); };
    auto title = [this, valid] (int t) {
        if (! valid (t))
            return juce::String();
        const auto& tracks = engine.getSong().playlistTracks;
        const auto own = t < (int) tracks.size() ? lynx::utf8text::toJuce (tracks[(std::size_t) t].name).trim() : juce::String();
        return own.isNotEmpty() ? own : tr ("Track {0}", { juce::String (t + 1) });
    };
    auto muted = [this] (int t) {
        const auto& tracks = engine.getSong().playlistTracks;
        return t >= 0 && t < (int) tracks.size() && tracks[(std::size_t) t].muted;
    };
    auto selected = [this] (int t) { return std::find (selectedTracks.begin(), selectedTracks.end(), t) != selectedTracks.end(); };
    while ((int) a11yTracks.size() > count)
    {
        removeChildComponent (a11yTracks.back().get());
        a11yTracks.pop_back();
    }
    while ((int) a11yTracks.size() < count)
    {
        const auto t = (int) a11yTracks.size();
        a11y::Spec s;
        s.role = juce::AccessibilityRole::listItem;
        s.title = [title, t] { return title (t); };
        s.valueText = [selected, muted, t] {
            juce::StringArray parts;
            if (selected (t))
                parts.add (tr ("Selected"));
            if (muted (t))
                parts.add (tr ("Muted"));
            return parts.joinIntoString (", ");
        };
        s.press = [this, valid, t] {
            if (valid (t))
                selectTrack (t);
        };
        s.showMenu = [this, valid, t] {
            if (valid (t))
            {
                const ui::menukey::ScopedAnchor anchor (ui::menukey::anchorFor (*this, { 0, trackToY (t), headerWidth, heightOf (t) }));
                showTrackMenu (t);
            }
        };
        s.toggle = [this, valid, t] {
            if (valid (t))
                editTrack (t, [] (PlaylistTrack& track) { track.muted = ! track.muted; });
        };
        s.selected = [selected, t] { return selected (t); };
        s.checked = nullptr;
        auto proxy = std::make_unique<a11y::Proxy> (s);
        addAndMakeVisible (*proxy);
        proxy->toBack();
        a11yTracks.push_back (std::move (proxy));
    }
    for (int t = 0; t < count; ++t)
        a11yTracks[(std::size_t) t]->setBounds (0, trackToY (t), juce::jmax (1, headerWidth), juce::jmax (1, heightOf (t)));
}
