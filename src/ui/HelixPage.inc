// Helix's new page (round 192c, step 2 of helix036_192c/PROPOSAL.md: the frame). Included in the anonymous namespace of
// HelixEditor.cpp, whose controls (Ctl, Menu, Tab) and pictures it uses. The channel window's page since step 3; the one
// before it can still be opened for comparing (helixcards::useNewPage), and the Device View's card keeps HelixPanel.
//
//  - three pages: Sound, Effects (in the signal's order), Modulation; the modulators and the macros stay under all three;
//  - "More..." in a section shows the rest of that section; the window keeps its size, the picture gives the room;
//  - a section opens by itself while a control inside is at work: another value than a new Helix has, automated, linked to a
//    controller, or moved by a modulation. So no patch hides what makes its sound;
//  - "Show all controls" opens every More and shows what has no effect now, dimmed. Remembered for every Helix window.
//
// arrange() says what stands where for the state in force; a control is made the first time it is needed, one per engine
// parameter. It writes nothing to the channel: only the controls' own handlers do.

// what is at work in the channel, by engine index (measured when the song changes, not when painting)
struct HelixUse
{
    static constexpr std::uint8_t changed = 1, driven = 2; // another value than a new Helix has; automated, linked, modulated
    std::vector<std::uint8_t> at;                          // by engine index
    std::array<bool, w::allSourceCount> sources {};        // the modulation sources in a cell a new Helix does not have
    int modulations = 0;                                   // those cells
    std::vector<std::pair<int, int>> cells;                // every cell with an amount: target, source
    std::set<std::pair<int, int>> added;                   // those of them that count in `modulations`
    std::array<std::vector<int>, w::macroCount> macros {}; // the targets each macro moves

    bool any (int index, std::uint8_t what = changed | driven) const
    {
        return index >= 0 && index < (int) at.size() && (at[(std::size_t) index] & what) != 0;
    }
    void measure (const Page& page)
    {
        at.assign ((std::size_t) w::stateSize, 0);
        sources = {};
        modulations = 0;
        cells.clear(), added.clear();
        for (auto& m : macros)
            m.clear();
        const auto* c = page.def();
        if (c == nullptr)
            return;
        static const auto fresh = helixDefaults();
        const auto& state = c->modelParams;
        const auto own = [&state] (int index) { return index < (int) state.size() ? state[(std::size_t) index] : fresh[(std::size_t) index]; };
        const auto differs = [&own] (int index) {
            const auto a = own (index), b = fresh[(std::size_t) index];
            return std::abs (a - b) > 1.0e-5f * std::max (1.0f, std::abs (b));
        };
        for (const auto& p : helixEngineParams())
            if (p.index < (int) at.size() && p.index != w::ext3Base + w::ext3::sampleClean && differs (p.index)) // (Clean: off in older channels, on in new ones)
                at[(std::size_t) p.index] |= changed;
        // the modulation: its rows, and the parameters they move
        std::array<bool, w::allTargetCount> rows {};
        for (int t = 0; t < w::allTargetCount; ++t)
            for (int s = 0; s < w::allSourceCount; ++s)
                if (const auto cell = w::cellIndex (t, s); own (cell) != 0.0f)
                {
                    cells.emplace_back (t, s);
                    if (! differs (cell))
                        continue;
                    rows[(std::size_t) t] = sources[(std::size_t) s] = true;
                    ++modulations;
                    added.emplace (t, s);
                    if (s >= w::src::macro1 && s < w::src::macro1 + w::macroCount)
                        macros[(std::size_t) (s - w::src::macro1)].push_back (t);
                }
        for (const auto& p : helixEngineParams())
            if (const auto row = w::targetOfParam (p.index); row >= 0 && row < w::allTargetCount && rows[(std::size_t) row] && p.index < (int) at.size())
                at[(std::size_t) p.index] |= driven;
        // automation, controllers, event lanes and the song's own modulators
        const auto drive = [this, &page] (const AutomationTarget& t) {
            if (t.kind == AutomationTargetKind::channelParam && page.channel >= 0 && t.index == page.channel && t.param >= 0 && t.param < (int) at.size())
                at[(std::size_t) t.param] |= driven;
        };
        const Song& song = page.engine.getSong();
        for (const auto& a : song.automations)
        {
            drive (a.target);
            for (const auto& link : a.links)
                drive (link.target);
        }
        for (const auto& l : song.midiLinks)
            drive (l.target);
        for (const auto& m : song.remoteMappings)
            if (m.action == RemoteAction::parameter)
                drive (m.target);
        for (const auto& p : song.patterns)
            for (const auto& lane : p.events)
                drive (lane.target);
        for (const auto& m : song.modulators)
            for (const auto& r : m.routes)
                drive (r.target);
    }
};

// --- a tab, a row of the source list, a button, the "More..." link or a modulation source to drag ----------------------
class Pick final : public juce::Component, public juce::SettableTooltipClient, public juce::DragAndDropTarget, private juce::Timer
{
public:
    enum class Style { page, row, button, link, source, off }; // (off: the bar in the picture of a source or a filter that is off)
    Pick (Page& p, Style s) : page (p), style (s) { setRepaintsOnMouseActivity (true); }
    juce::String text;
    bool chosen = false, lit = true; // (lit: its text in full colour; off: something that is switched off or rests)
    int badge = 0, dragSource = -1;  // (the modulation source it drags, w::src)
    std::function<void()> onClick;
    std::vector<int> values; // (the parameters of its right-click menu)

    void paint (juce::Graphics& g) override
    {
        const auto l = page.look();
        const auto r = getLocalBounds().toFloat();
        if (style == Style::off)
        {
            const auto call = trc ("@sound source: Switch on");
            const auto wide = std::clamp (lynx::textcache::stringWidth (theme::font (11.0f), call) + 22.0f, 70.0f, r.getWidth() * 0.5f);
            auto bar = r;
            const auto button = bar.removeFromRight (wide).reduced (3.0f);
            const auto lit = theme::buttonColours (themes::ButtonKind::secondary, true, isMouseOver() ? 1.0f : 0.0f, false, true);
            g.setColour (l.line);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (l.text);
            ui::drawFittingText (g, text, bar.withTrimmedLeft (10.0f), juce::Justification::centredLeft, theme::font (11.5f), 7.0f);
            g.setColour (lit.fill);
            g.fillRoundedRectangle (button, 3.0f);
            g.setColour (lit.content);
            ui::drawFittingText (g, call, button.reduced (4.0f, 0.0f), juce::Justification::centred, theme::font (11.0f), 7.0f);
            return;
        }
        const bool hot = isMouseOver() && (onClick != nullptr || dragSource >= 0);
        const auto textColour = lit || chosen ? l.text : l.dim;
        const auto write = [&] (juce::Rectangle<float> area, juce::Justification just, float size) {
            g.setColour (textColour);
            ui::drawFittingText (g, text, area, just, theme::font (size), 7.0f);
        };
        if (style != Style::link && (chosen || hot || style != Style::row))
        {
            g.setColour (chosen ? l.line : hot ? l.bg.brighter (0.12f) : l.bg.brighter (0.05f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        switch (style)
        {
            case Style::page:
            {
                if (chosen)
                {
                    g.setColour (l.accent);
                    g.fillRect (r.withTop (r.getBottom() - 2.0f));
                }
                if (badge <= 0)
                {
                    write (r.reduced (6.0f, 0.0f), juce::Justification::centred, 12.5f);
                    break;
                }
                write (r.reduced (6.0f, 0.0f).withTrimmedRight (24.0f), juce::Justification::centred, 12.5f);
                const auto disc = juce::Rectangle<float> (r.getRight() - 26.0f, r.getCentreY() - 7.5f, 20.0f, 15.0f);
                g.setColour (l.outer);
                g.fillRoundedRectangle (disc, 7.5f);
                g.setColour (l.text);
                g.setFont (theme::font (9.5f));
                g.drawText (juce::String (badge), disc, juce::Justification::centred, false);
                break;
            }
            case Style::row: write (r.withTrimmedLeft (22.0f).withTrimmedRight (2.0f), juce::Justification::centredLeft, 11.5f); break;
            case Style::button:
                if (chosen) // (as a page's tab: which one of a row is chosen has to be seen)
                {
                    g.setColour (l.accent);
                    g.fillRect (r.withTop (r.getBottom() - 2.0f).reduced (2.0f, 0.0f));
                }
                write (r.reduced (3.0f, 0.0f), juce::Justification::centred, 10.5f);
                break;
            case Style::off: break;
            case Style::link:
            {
                g.setColour (hot ? l.text : l.dim);
                juce::Path arrow;
                const auto y = r.getCentreY();
                if (chosen)
                    arrow.addTriangle (1.0f, y - 2.0f, 7.0f, y - 2.0f, 4.0f, y + 2.5f);
                else
                    arrow.addTriangle (2.0f, y - 3.0f, 2.0f, y + 3.0f, 6.5f, y);
                g.fillPath (arrow);
                ui::drawFittingText (g, text, r.withTrimmedLeft (11.0f), juce::Justification::centredLeft, theme::font (10.5f), 7.0f);
                break;
            }
            case Style::source:
            {
                g.setColour (l.dim); // (six dots: it can be picked up)
                for (int i = 0; i < 6; ++i)
                    g.fillEllipse (4.0f + 3.5f * (float) (i % 2), r.getCentreY() - 5.0f + 4.0f * (float) (i / 2), 2.0f, 2.0f);
                if (text.isNotEmpty())
                    write (r.withTrimmedLeft (15.0f).withTrimmedRight (2.0f), juce::Justification::centredLeft, 10.5f);
                break;
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && ! values.empty())
            paramMenu (*this, page, values);
        else if (onClick != nullptr && ! e.mods.isPopupMenu())
        {
            const auto click = onClick; // (a copy: the click arranges the page anew, this control too)
            click();
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragSource < 0 || e.getDistanceFromDragStart() < 5)
            return;
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this); c != nullptr && ! c->isDragAndDropActive())
            c->startDragging (juce::String (modDragPrefix) + juce::String (dragSource), this);
    }
    // a modulation source held over a page's tab or a source's name for a moment opens it, so that it can be dropped there
    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        return (style == Style::page || style == Style::row) && onClick != nullptr && d.description.toString().startsWith (modDragPrefix);
    }
    void itemDragEnter (const SourceDetails&) override
    {
        if (! chosen)
            startTimer (450);
    }
    void itemDragExit (const SourceDetails&) override { stopTimer(); }
    void itemDropped (const SourceDetails&) override { stopTimer(); }
    void timerCallback() override
    {
        stopTimer();
        if (const auto click = onClick; click != nullptr && page.dragged >= 0)
            click();
    }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        a11y::Spec s;
        s.role = juce::AccessibilityRole::button;
        s.title = [this] {
            const auto name = getTitle().isNotEmpty() ? getTitle() : text;
            return style == Style::off ? name + ": " + trc ("@sound source: Switch on") : name;
        };
        s.help = [this] { return getTooltip(); };
        s.selected = [this] { return chosen; };
        s.press = [this] {
            if (const auto click = onClick; click != nullptr)
                click();
        };
        if (! values.empty())
            s.showMenu = [this] { paramMenu (*this, page, values); };
        return std::make_unique<a11y::Handler> (*this, s);
    }

private:
    Page& page;
    Style style;
};

// --- the pictures of the sources that had none: the sub's wave, the noise's spectrum, the sample (the grains' place in it) and
// a chaos source's curve. Drawn by the engine's own laws. A drag on the sample moves Start, on the grains Position.
class SoundPicture final : public juce::Component
{
public:
    enum class Kind { sub, noise, sample, grains, chaos };
    explicit SoundPicture (Page& p) : page (p) {}
    void show (Kind k, int chaosSource = 0)
    {
        kind = k, chaos = chaosSource;
        setInterceptsMouseClicks (dragged() >= 0, false);
        setMouseCursor (dragged() >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    void paint (juce::Graphics& g) override
    {
        const auto l = page.look();
        const auto all = getLocalBounds().toFloat();
        g.setColour (l.dark);
        g.fillRoundedRectangle (all, 3.0f);
        const auto r = all.reduced (10.0f, 10.0f);
        const auto X = [this] (int i) { return page.value (w::extBase + i); };
        const auto E3 = [this] (int i) { return page.value (w::ext3Base + i); };
        juce::Path path;
        const auto to = [&path] (int i, float x, float y) { i == 0 ? path.startNewSubPath (x, y) : path.lineTo (x, y); };
        switch (kind)
        {
            case Kind::sub: // the sine crossfades into a 40 % pulse, all of it by Tone 40 %; four periods of Osc 1's note, two, one
            {
                const auto mix = std::min (1.0, std::clamp (page.value (w::subTone), 0.0, 1.0) / 0.4);
                const auto cycles = 4 >> std::clamp ((int) std::lround (page.value (w::subTranspose)), 0, 2);
                const auto* c = page.def();
                const bool fitted = c == nullptr || c->engineRev >= 21;
                const auto n = std::max (2, (int) r.getWidth() * 2);
                for (int i = 0; i <= n; ++i)
                {
                    const auto ph = std::fmod ((double) i / n * cycles, 1.0);
                    const auto pulse = fitted ? (std::fmod (ph + 0.044, 1.0) < 0.6 ? 1.0 : -1.0) - 0.2 : (ph < 0.4 ? 1.0 : -1.0) + 0.2;
                    auto y = std::sin (2.0 * juce::MathConstants<double>::pi * ph);
                    y += (pulse * 0.92 - y) * mix;
                    to (i, r.getX() + r.getWidth() * (float) i / (float) n, r.getCentreY() - (float) y * r.getHeight() * 0.42f);
                }
                break;
            }
            case Kind::noise: // white through one pole: low pass below the middle of Color, high pass above; 20 Hz ... 20 kHz, 0 ... -36 dB
            {
                const auto c = std::clamp (X (w::ext::noiseColour), 0.0, 1.0);
                const auto corner = c <= 0.5 ? 150.0 * std::pow (20000.0 / 150.0, 2.0 * c) : 20.0 * std::pow (300.0, 2.0 * c - 1.0);
                const auto n = std::max (2, (int) r.getWidth());
                for (int i = 0; i <= n; ++i)
                {
                    const auto q = 20.0 * std::pow (1000.0, (double) i / n) / corner;
                    const auto power = c <= 0.5 ? 1.0 / (1.0 + q * q) : q * q / (1.0 + q * q);
                    const auto db = std::clamp (10.0 * std::log10 (std::max (power, 1.0e-9)), -36.0, 0.0);
                    to (i, r.getX() + r.getWidth() * (float) i / (float) n, r.getY() + r.getHeight() * (float) (-db / 36.0));
                }
                auto under = path;
                under.lineTo (r.getRight(), r.getBottom());
                under.lineTo (r.getX(), r.getBottom());
                under.closeSubPath();
                g.setColour ((lit ? l.accent : l.dim).withAlpha (0.2f));
                g.fillPath (under);
                break;
            }
            case Kind::chaos: // eight turns, as the engine makes them from one start
            {
                const auto b = w::ext2Base + w::ext2::chaosMode + chaos * w::ext2::chaosStride;
                const auto mode = std::clamp ((int) std::lround (page.value (b)), 0, 2);
                const auto amount = page.value (b + 2);
                w::ChaosState state;
                state.start (7u + (std::uint32_t) chaos);
                for (int i = 0; i <= 256; ++i)
                {
                    const auto v = (double) w::chaosStep (mode, state, i == 0 ? 0.0 : 8.0 / 256.0) * amount;
                    to (i, r.getX() + r.getWidth() * (float) i / 256.0f, r.getCentreY() - (float) std::clamp (v, -1.0, 1.0) * r.getHeight() * 0.48f);
                }
                break;
            }
            case Kind::sample:
            case Kind::grains:
            {
                const auto& data = page.userData();
                if (data.sample.frames() <= 0)
                {
                    g.setColour (l.dim);
                    ui::drawFittingText (g, tr ("No sample: drop an audio file here"), r, juce::Justification::centred, theme::font (11.5f), 7.0f);
                    return;
                }
                measure (data.sample, (int) r.getWidth());
                const auto place = [&r] (double at) { return r.getX() + r.getWidth() * (float) std::clamp (at, 0.0, 1.0); };
                const auto start = kind == Kind::sample ? page.value (w::ext2Base + w::ext2::sampleStart) : 0.0;
                for (int i = 0; i < (int) peaks.size(); ++i)
                {
                    const auto x = r.getX() + (float) i;
                    const auto [low, high] = peaks[(std::size_t) i];
                    g.setColour (lit && x >= place (start) ? l.accent2 : l.dim); // (before Start: not played)
                    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x, r.getCentreY() - high * r.getHeight() * 0.48f - 0.5f, x + 1.0f, r.getCentreY() - low * r.getHeight() * 0.48f + 0.5f));
                }
                const auto at = kind == Kind::sample ? start : E3 (w::ext3::grainPosition);
                if (kind == Kind::grains) // (where grains start: Position with Spray around it)
                {
                    const auto spray = 0.5 * std::clamp (E3 (w::ext3::grainSpray), 0.0, 1.0);
                    g.setColour ((lit ? l.accent : l.dim).withAlpha (0.22f));
                    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (place (at - spray), all.getY(), place (at + spray), all.getBottom()));
                }
                g.setColour (lit ? l.accent : l.dim);
                g.fillRect (place (at) - 1.0f, all.getY(), 2.0f, all.getHeight());
                return;
            }
        }
        g.setColour (lit ? l.accent : l.dim);
        g.strokePath (path, juce::PathStrokeType (1.8f));
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        held = ! e.mods.isPopupMenu() && dragged() >= 0 && page.userData().sample.frames() > 0;
        if (held)
            from = page.value (dragged()), drag.begin (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! held)
            return;
        drag.update (e);
        page.setAll ({ { dragged(), std::clamp (from + drag.way.x / ((double) getWidth() - 20.0), 0.0, 1.0) } });
        if (page.refresh)
            page.refresh();
    }
    void mouseUp (const juce::MouseEvent&) override { held = false; }
    bool lit = true; // (the source is on)

private:
    int dragged() const { return kind == Kind::sample ? w::ext2Base + w::ext2::sampleStart : kind == Kind::grains ? w::ext3Base + w::ext3::grainPosition : -1; }
    // the sample's lowest and highest value per column, made once per sample and width
    void measure (const w::SampleBuffer& sample, int columns)
    {
        if (stamp == page.cache->stamp && (int) peaks.size() == columns)
            return;
        stamp = page.cache->stamp;
        peaks.assign ((std::size_t) std::max (0, columns), { 0.0f, 0.0f });
        const auto n = (std::int64_t) sample.frames();
        for (int i = 0; i < columns; ++i)
        {
            const auto a = n * i / columns, b = std::max (a + 1, n * (i + 1) / columns);
            auto& [low, high] = peaks[(std::size_t) i];
            for (auto k = a; k < std::min (b, n); ++k)
                low = std::min (low, sample.l[(std::size_t) k]), high = std::max (high, sample.l[(std::size_t) k]);
        }
    }
    Page& page;
    Kind kind = Kind::sub;
    int chaos = 0, stamp = -1;
    std::vector<std::pair<float, float>> peaks;
    HandleDrag drag;
    bool held = false;
    double from = 0.0;
};

// --- the modulation amounts as rows: a source (and its target), a bar to drag, the amount, a cross that takes it away. The panel
// at a knob has the rows of one target, the Modulation page's list all of them --------------------------------------------
class AmountRow final : public juce::Component, public ui::HintSource
{
public:
    AmountRow (Page& p, const MatrixView& m, int t, int s, bool names) : page (p), matrix (m), target (t), source (s), withTarget (names)
    {
        setRepaintsOnMouseActivity (true);
        setComponentID ("helixamount." + juce::String (cell()));
    }
    std::function<void (bool gone)> touched; // (its row stays at 0 until it is taken away)
    int cell() const { return w::cellIndex (target, source); }
    bool isDragged() const { return dragging; }
    double amount() const { return page.value (cell()); }
    ui::ValueSpec spec() const { return matrix.cellSpec (target, source); }
    void set (double v)
    {
        touched (false);
        if (v != amount())
            page.set (cell(), v);
        if (page.refresh)
            page.refresh();
    }
    void remove()
    {
        touched (true);
        if (amount() != 0.0)
            page.set (cell(), 0.0);
        if (page.refresh)
            page.refresh();
    }
    juce::Rectangle<int> cross() const { return getLocalBounds().removeFromRight (22); }
    juce::Rectangle<int> bar() const { return getLocalBounds().withTrimmedLeft (withTarget ? 270 : 86).withTrimmedRight (22 + 62).reduced (0, getHeight() / 2 - 4); }

    void paint (juce::Graphics& g) override
    {
        const auto l = page.look();
        const auto r = getLocalBounds();
        g.setColour (l.bg.brighter (isMouseOverOrDragging() ? 0.12f : 0.05f));
        g.fillRoundedRectangle (r.reduced (0, 1).toFloat(), 3.0f);
        const auto font = theme::font (11.0f);
        g.setColour (l.text);
        ui::drawFittingText (g, tr (u8 (w::sourceName (source))), juce::Rectangle<int> (8, 0, withTarget ? 92 : 74, r.getHeight()).toFloat(), juce::Justification::centredLeft, font, 7.0f);
        if (withTarget)
        {
            const auto y = (float) r.getHeight() * 0.5f;
            juce::Path arrow;
            arrow.addArrow ({ 104.0f, y, 118.0f, y }, 1.4f, 6.0f, 5.0f);
            g.setColour (l.dim);
            g.fillPath (arrow);
            g.setColour (l.text);
            ui::drawFittingText (g, matrix.rowName (target), juce::Rectangle<int> (126, 0, 138, r.getHeight()).toFloat(), juce::Justification::centredLeft, font, 7.0f);
        }
        const auto track = bar().toFloat();
        const auto a = (float) std::clamp (amount(), -1.0, 1.0), middle = track.getCentreX(), way = a * track.getWidth() * 0.5f;
        g.setColour (l.dark);
        g.fillRoundedRectangle (track, 3.0f);
        g.setColour (l.accent2);
        g.fillRect (juce::Rectangle<float> (std::min (middle, middle + way), track.getY() + 1.0f, std::abs (way), track.getHeight() - 2.0f));
        g.setColour (l.dim);
        g.fillRect (middle - 0.5f, track.getY() - 2.0f, 1.0f, track.getHeight() + 4.0f);
        g.setColour (l.text);
        ui::drawFittingText (g, page.amountText (target, amount()), r.withTrimmedRight (24).removeFromRight (56).toFloat(), juce::Justification::centredRight, font, 7.0f);
        const auto x = cross().toFloat().getCentre();
        g.setColour (isMouseOver() && cross().contains (getMouseXYRelative()) ? l.text : l.dim);
        g.drawLine (x.x - 3.5f, x.y - 3.5f, x.x + 3.5f, x.y + 3.5f, 1.4f);
        g.drawLine (x.x - 3.5f, x.y + 3.5f, x.x + 3.5f, x.y - 3.5f, 1.4f);
    }
    ui::Hint hintAt (juce::Point<int> at) override
    {
        return cross().contains (at) ? ui::Hint { spec().name + " - " + tr ("Remove"), {}, false, true } : ui::valueHint (spec(), amount(), ui::valueGestures());
    }
    void mouseMove (const juce::MouseEvent&) override { repaint (cross()); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (e.mods.isPopupMenu())
            showMenu();
        else if (cross().contains (e.getPosition()))
            remove();
        else if (ui::isResetClick (e))
            set (0.0);
        else if (e.x >= bar().getX() - 6)
            dragging = true, start = amount(), hand.begin (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override // (sideways along the bar, or up and down as a knob; Ctrl: fine)
    {
        if (! dragging)
            return;
        hand.update (e);
        if (const auto v = std::clamp (start + (hand.way.x - hand.way.y) / std::max (100.0, bar().getWidth() * 0.5), -1.0, 1.0); v != amount())
            set (v);
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.x >= bar().getX() - 6 && ! cross().contains (e.getPosition()))
            set (0.0);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wh) override
    {
        const bool there = e.x >= bar().getX() - 6 && ! cross().contains (e.getPosition());
        if (const auto v = there ? ui::wheelValue (amount(), e, wh, spec()) : std::nullopt)
            set (*v);
        else
            juce::Component::mouseWheelMove (e, wh); // (the list scrolls)
    }
    void showMenu()
    {
        ui::showValueMenu (*this, &page.engine, spec(), amount(), [safe = juce::Component::SafePointer<AmountRow> (this)] (double v) {
            if (safe != nullptr)
                safe->set (v);
        }, [this] (juce::PopupMenu& m) {
            m.addItem (tr ("Remove"), [safe = juce::Component::SafePointer<AmountRow> (this)] {
                if (safe != nullptr)
                    safe->remove();
            });
        });
    }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        a11y::Spec s;
        s.role = juce::AccessibilityRole::slider;
        s.title = [this] { return spec().name; };
        s.help = [this] { return hintAt ({}).text; };
        s.value = a11y::Value::of (spec(), [this] { return amount(); }, [this] (double v) { set (v); });
        s.showMenu = [this] { showMenu(); };
        return std::make_unique<a11y::Handler> (*this, s);
    }

private:
    Page& page;
    const MatrixView& matrix;
    const int target, source;
    const bool withTarget;
    bool dragging = false;
    double start = 0.0;
    HandleDrag hand;
};

class AmountList final : public juce::Component
{
public:
    using Cells = std::vector<std::pair<int, int>>; // (target, source)
    AmountList (Page& p, const MatrixView& m, bool names, int high) : page (p), matrix (m), withTarget (names), rowHigh (high) {}
    // the cells at work, of one target or of all, and those that were at work since the list was opened. With `added` the
    // sound's own rows stand first, then a line and those that every new sound has. A row does not change its part while
    // the mouse is on the list: it would go away under the hand (settle() then says that it is time)
    void show (const Cells& cells, int target = -1, const std::set<std::pair<int, int>>* added = nullptr)
    {
        shown.clear();
        for (const auto& c : cells)
            if (target < 0 || c.first == target)
                shown.push_back (c);
        for (const auto& c : held)
            if ((target < 0 || c.first == target) && std::find (shown.begin(), shown.end(), c) == shown.end())
                shown.push_back (c);
        const bool stay = isBusy();
        std::map<std::pair<int, int>, int> now;
        waits = false;
        for (const auto& c : shown)
        {
            const auto was = part.find (c);
            const bool atWork = std::find (cells.begin(), cells.end(), c) != cells.end();
            const auto next = added == nullptr ? 0 : atWork ? (added->count (c) != 0 ? 0 : 1) : was != part.end() ? was->second : 0;
            const bool keeps = stay && was != part.end() && was->second != next;
            waits = waits || keeps;
            now[c] = keeps ? was->second : next;
        }
        part = std::move (now);
        std::sort (shown.begin(), shown.end(), [this] (const auto& a, const auto& b) { return std::make_pair (part[a], a) < std::make_pair (part[b], b); });
        own = (int) std::count_if (shown.begin(), shown.end(), [this] (const auto& c) { return part[c] == 0; });
        resized();
    }
    void forget() { held.clear(), part.clear(), waits = false, scroll = 0; }
    bool isBusy() const { return isMouseOver (true) || std::any_of (rows.begin(), rows.end(), [] (const auto& r) { return r.second->isDragged(); }); }
    bool settle() const { return waits && ! isBusy(); }
    int ownCount() const { return own; } // (the rows above the line)
    void reveal (int target, int source)
    {
        const auto at = topOf ((int) (std::find (shown.begin(), shown.end(), std::make_pair (target, source)) - shown.begin()));
        scroll = std::clamp (scroll, at + rowHigh - getHeight(), at);
        resized();
    }
    int count() const { return (int) shown.size(); }
    int rowHeight() const { return rowHigh; }
    void setRowHeight (int high) { rowHigh = high; }
    void resized() override
    {
        scroll = std::clamp (scroll, 0, std::max (0, topOf (count()) - getHeight()));
        const auto wide = getWidth() - (topOf (count()) > getHeight() ? 8 : 0);
        std::set<int> used;
        for (int i = 0; i < count(); ++i)
        {
            const auto [t, s] = shown[(std::size_t) i];
            auto& row = rows[w::cellIndex (t, s)];
            if (row == nullptr)
            {
                row = std::make_unique<AmountRow> (page, matrix, t, s, withTarget);
                row->touched = [this, c = std::make_pair (t, s)] (bool gone) {
                    if (gone)
                        held.erase (c);
                    else
                        held.insert (c);
                };
                addChildComponent (*row);
            }
            row->setBounds (0, topOf (i) - scroll, wide, rowHigh);
            row->setExplicitFocusOrder (i + 1);
            row->setVisible (row->getBottom() > 0 && row->getY() < getHeight());
            row->repaint();
            used.insert (row->cell());
        }
        for (auto& [index, row] : rows)
            if (used.count (index) == 0)
                row->setVisible (false);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto l = page.look();
        if (own < count())
        {
            g.setColour (l.dim);
            ui::drawFittingText (g, tr ("In every new sound"), juce::Rectangle<int> (8, own * rowHigh - scroll, getWidth() - 20, lineHigh).toFloat(), juce::Justification::centredLeft, theme::font (10.5f), 7.0f);
        }
        const auto all = topOf (count());
        if (all <= getHeight())
            return;
        const auto high = (float) getHeight(), thumb = std::max (16.0f, high * high / (float) all);
        g.setColour (l.dark);
        g.fillRoundedRectangle ((float) getWidth() - 5.0f, 0.0f, 5.0f, high, 2.5f);
        g.setColour (l.dim);
        g.fillRoundedRectangle ((float) getWidth() - 5.0f, (high - thumb) * (float) scroll / (float) (all - getHeight()), 5.0f, thumb, 2.5f);
    }
    void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); } // (on the scroll bar: the rows cover the rest)
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (const auto all = topOf (count()); all > getHeight() && e.getMouseDownX() >= getWidth() - 8)
            scroll = (int) std::lround ((double) e.y / getHeight() * all - getHeight() * 0.5), resized();
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wh) override
    {
        scroll -= (int) std::lround (wh.deltaY * (wh.isReversed ? -90.0f : 90.0f));
        resized();
    }

private:
    static constexpr int lineHigh = 18;
    int topOf (int i) const { return i * rowHigh + (own < count() && i >= own ? lineHigh : 0); }

    Page& page;
    const MatrixView& matrix;
    const bool withTarget;
    int rowHigh, scroll = 0, own = 0;
    bool waits = false;
    Cells shown;
    std::map<std::pair<int, int>, int> part; // (0: the sound's own, 1: in every new sound)
    std::set<std::pair<int, int>> held;
    std::map<int, std::unique_ptr<AmountRow>> rows; // (kept: a row may ask to go from within its own click)
};

// what modulates one control, at the control: opened by a source dropped on it, by a click on its ring or from its menu
class AmountPanel final : public juce::Component
{
public:
    static constexpr int wide = 264, head = 26, foot = 24;
    AmountPanel (Page& p, const MatrixView& m) : page (p), matrix (m), list (p, m, false, 24), adder (p, Pick::Style::link)
    {
        setComponentID ("helixamounts");
        setWantsKeyboardFocus (true);
        addAndMakeVisible (list);
        addAndMakeVisible (adder);
        adder.setComponentID ("helixamounts.add");
        adder.onClick = [this] {
            if (add != nullptr)
                add (target);
        };
    }
    std::function<void (int target)> add;
    std::function<void()> close;
    int target = -1;
    juce::Component::SafePointer<juce::Component> owner;
    void open (int row, juce::Component& at)
    {
        if (row != target)
            list.forget();
        target = row, owner = &at;
    }
    // the rows in force, and its place on the page: below its control, or above it, or beside it
    juce::Rectangle<int> update (const AmountList::Cells& cells, juce::Rectangle<int> room)
    {
        adder.text = tr ("Add a modulation");
        setTitle (matrix.rowName (target));
        list.show (cells, target);
        const auto n = std::max (1, list.count());
        list.setRowHeight (std::min (24, (room.getHeight() - head - foot) / n));
        const auto high = head + foot + n * list.rowHeight();
        const auto at = owner != nullptr && getParentComponent() != nullptr ? getParentComponent()->getLocalArea (owner, owner->getLocalBounds()) : juce::Rectangle<int>();
        auto r = juce::Rectangle<int> (at.getCentreX() - wide / 2, at.getBottom() + 4, wide, high);
        if (r.getBottom() > room.getBottom() && at.getY() - 4 - high >= room.getY())
            r.setY (at.getY() - 4 - high);
        else if (r.getBottom() > room.getBottom())
            r.setX (at.getRight() + 4 + wide <= room.getRight() ? at.getRight() + 4 : at.getX() - 4 - wide);
        return r.constrainedWithin (room);
    }
    AmountList& rows() { return list; }
    void resized() override
    {
        list.setBounds (6, head, getWidth() - 12, getHeight() - head - foot);
        adder.setBounds (12, getHeight() - foot + 3, getWidth() - 24, 17);
    }
    void paint (juce::Graphics& g) override
    {
        const auto l = page.look();
        const auto r = getLocalBounds().toFloat();
        g.fillAll (l.outer);
        g.setColour (l.accent2);
        g.drawRect (r, 1.0f);
        g.setColour (l.text);
        ui::drawFittingText (g, matrix.rowName (target), r.withHeight ((float) head).withTrimmedLeft (12.0f).withTrimmedRight (30.0f), juce::Justification::centredLeft, theme::font (12.0f), 7.0f);
        if (list.count() == 0)
        {
            g.setColour (l.dim);
            ui::drawFittingText (g, tr ("Drag onto a knob to modulate it"), list.getBounds().reduced (6, 0).toFloat(), juce::Justification::centredLeft, theme::font (10.5f), 7.0f);
        }
        const auto x = cross().toFloat().getCentre();
        g.setColour (l.text);
        g.drawLine (x.x - 4.0f, x.y - 4.0f, x.x + 4.0f, x.y + 4.0f, 1.5f);
        g.drawLine (x.x - 4.0f, x.y + 4.0f, x.x + 4.0f, x.y - 4.0f, 1.5f);
    }
    juce::Rectangle<int> cross() const { return { getWidth() - 28, 0, 28, head }; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (cross().contains (e.getPosition()) && close != nullptr)
            close();
    }
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key != juce::KeyPress::escapeKey || close == nullptr)
            return false;
        close();
        return true;
    }

private:
    Page& page;
    const MatrixView& matrix;
    AmountList list;
    Pick adder;
};

class HelixPage final : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private juce::ChangeListener, private juce::Timer
{
public:
    static constexpr int pageWidth = 960, pageHeight = 536; // (960: whole in a 1000 px window)
    HelixPage (AudioEngine& e, std::function<ChannelDef* (Song&)> locate, int channel)
        : page (madePage (e, std::move (locate), channel)), wave (page), filters (page), sourceView (page), matrix (page), partials (page), sound (page), curve (page),
          list (page, matrix, true, 23), amounts (page, matrix)
    {
        page.openAmounts = [this] (int index, juce::Component& at) { openAmounts (w::targetOfParam (index), at); };
        amounts.close = [this] { closeAmounts(); };
        amounts.add = [this] (int target) { addModulation (amounts, target); };
        addMouseListener (&elsewhere, true); // (a click beside the panel closes it)
        view.grid = gridChosen();
        page.resting = [this] (int index) { return restsWith (index); };
        page.modTab = allSources; // (the grid shows every source)
        page.refresh = [this] { refreshAll(); };
        for (auto* c : std::initializer_list<juce::Component*> { &wave, &filters, &sourceView, &matrix, &partials, &sound, &curve })
            addChildComponent (*c), c->setAccessible (false); // (pictures of values that have their own controls)
        addChildComponent (list), addChildComponent (amounts);
        // the first source that sounds
        view.source = firstSounding();
        page.engine.addChangeListener (this);
        setSize (pageWidth, pageHeight);
        refreshAll();
    }
    ~HelixPage() override
    {
        removeMouseListener (&elsewhere);
        page.engine.removeChangeListener (this);
    }

    // --- "Show all controls": one choice for every Helix window
    static bool& showAll()
    {
        static bool all = safewrite::loadTextLatest (allFile()).contains ("showAll=1");
        return all;
    }
    static bool& gridChosen() // (the Modulation page: the grid instead of the list)
    {
        static bool grid = safewrite::loadTextLatest (allFile()).contains ("grid=1");
        return grid;
    }
    static void keepChoices()
    {
        safewrite::saveSetting (allFile(), juce::String ("showAll=") + (showAll() ? "1" : "0") + "\ngrid=" + (gridChosen() ? "1" : "0") + "\n");
    }
    static juce::File allFile() { return platform::settingsFile ("helix-page.txt"); }

    // what the page shows (this window only, never in the project)
    using View = helixcards::PageView;
    void show (const View& v)
    {
        view.page = std::clamp (v.page, 0, 2);
        view.source = std::clamp (v.source, 0, sourceCount - 1);
        view.filter = std::clamp (v.filter, 0, 1);
        view.modulator = std::clamp (v.modulator, 0, modulatorCount - 1);
        view.grid = v.grid;
        closeAmounts (false);
        opened.fill (v.more);
        refreshAll();
    }

    helixcards::ModulationList modulationList() const { return { use.modulations, list.ownCount(), list.count() }; }

    // the page came into a window, or the window moved its preset box
    void frameChanged()
    {
        if (getParentComponent() != nullptr && channelPresetBoxAbove (*this) != presetAbove)
            refreshAll();
    }
    void parentHierarchyChanged() override { frameChanged(); }

    // another preset in the channel: its own sections open, a source that sounds; the page stays
    void presetLoaded()
    {
        opened.fill (false);
        list.forget(), closeAmounts (false);
        if (page.value (sourceSwitch (view.source)) < 0.5)
            view.source = firstSounding();
        if (page.value (w::filterBase (view.filter) + w::flt::on) < 0.5)
            view.filter = 0;
        refreshAll();
    }

    void paint (juce::Graphics& g) override
    {
        const auto l = page.look();
        g.fillAll (l.outer);
        g.setColour (l.bg);
        for (const auto& r : panels)
            g.fillRoundedRectangle (r.toFloat(), 4.0f);
        g.setColour (l.dark);
        for (const auto& r : wells)
            g.fillRoundedRectangle (r.toFloat(), 3.0f);
        for (const auto& t : texts)
        {
            g.setColour (t.dim ? l.dim : l.text);
            ui::drawFittingText (g, t.text, t.area.toFloat(), t.just, theme::font (t.size), 7.0f);
        }
    }
    void resized() override { arrange(); }

    // an audio file on the source shown: the oscillator's table, or the channel's sample
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return view.page == 0 && files.size() == 1 && isAudioFile (files[0]) && (view.source <= 2 || view.source >= 5);
    }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        if (files.size() != 1 || ! sourceArea.contains (x, y))
            return;
        juce::String note;
        if (view.source <= 2)
            (void) importTable (page, view.source, juce::File (files[0]), {}, note);
        else if (view.source >= 5)
            (void) loadSample (page, juce::File (files[0]), note, sourceSwitch (view.source));
        if (note.isNotEmpty())
            ui::flashValueTip (*this, juce::Rectangle<int> (x - 150, y - 10, 300, 20), note);
        refreshAll();
    }

private:
    static constexpr int sourceCount = 8, modulatorCount = 7, allSources = 5;
    // the sections with a "More..."
    enum Section { oscMore = 0, sampleMore = 3, grainMore, specMore, filterMore, voiceMore = filterMore + 2, envMore, lfoMore = envMore + 3, macrosMore = lfoMore + 2, sectionCount };

    static int sourceSwitch (int source)
    {
        const int switches[sourceCount] { w::oscIndex (0, w::osc::on), w::oscIndex (1, w::osc::on), w::oscIndex (2, w::osc::on), w::subOn, w::extBase + w::ext::noiseOn,
                                          w::ext2Base + w::ext2::sampleOn, w::ext3Base + w::ext3::grainOn, w::ext3Base + w::ext3::specOn };
        return switches[std::clamp (source, 0, sourceCount - 1)];
    }

    static Page madePage (AudioEngine& e, std::function<ChannelDef* (Song&)> locate, int channel)
    {
        Page p { e, std::move (locate), channel, false };
        p.plain = true;
        return p;
    }
    int firstSounding() const
    {
        for (int i = 0; i < sourceCount; ++i)
            if (page.value (sourceSwitch (i)) > 0.5)
                return i;
        return 0;
    }
    static juce::String sourceName (int source)
    {
        static const char* names[sourceCount] { "Osc 1", "Osc 2", "Osc 3", "Sub", "Noise", "Sample", "Granular", "Spectral" };
        return tr (names[std::clamp (source, 0, sourceCount - 1)]);
    }
    static juce::String filterName (int k) { return k == 0 ? tr ("Filter 1") : tr ("Filter 2"); }
    // is an oscillator that is off still heard, as the FM, AM or RM of another source? (Osc 1 reads Osc 2, the others Osc 1)
    bool feeds (int osc) const
    {
        const auto reads = [this] (int on, int mode) { return page.value (on) > 0.5 && page.value (mode) >= w::warp::fm - 0.5; };
        for (int k = 0; k < w::oscCount; ++k)
            if ((k == 0 ? 1 : 0) == osc && reads (w::oscIndex (k, w::osc::on), w::warpModeIndex (k)))
                return true;
        return osc == 0 && reads (w::ext2Base + w::ext2::sampleOn, w::ext2Base + w::ext2::sampleWarpMode);
    }
    // the effects, in the signal's order
    static constexpr int effectCount = 7, firstEffect = 10;
    static const char* effectName (int i)
    {
        static const char* names[effectCount] { "Distortion", "Shift", "Chorus", "Delay", "Reverb", "EQ", "Multiband" };
        return names[std::clamp (i, 0, effectCount - 1)];
    }
    static int effectSwitch (int i)
    {
        const int all[effectCount] { w::extBase + w::ext::distOn, w::ext2Base + w::ext2::shiftOn, w::extBase + w::ext::chorusOn, w::extBase + w::ext::delayOn,
                                     w::extBase + w::ext::reverbOn, w::ext2Base + w::ext2::eqOn, w::ext2Base + w::ext2::mbOn };
        return all[std::clamp (i, 0, effectCount - 1)];
    }
    static int effectLast (int i)
    {
        const int all[effectCount] { w::extBase + w::ext::distMix, w::ext2Base + w::ext2::shiftMix, w::extBase + w::ext::chorusMix, w::extBase + w::ext::delayMix,
                                     w::extBase + w::ext::reverbMix, w::ext2Base + w::ext2::eqHigh, w::ext2Base + w::ext2::mbGain };
        return all[std::clamp (i, 0, effectCount - 1)];
    }
    // the parameters that belong to one source (0 ... 7), filter (8, 9) or effect (10 ... 16), but its switch
    static const std::map<int, int>& owners()
    {
        static const auto all = [] {
            std::map<int, int> m;
            const auto range = [&m] (int from, int to, int owner) {
                for (int i = from; i <= to; ++i)
                    m[i] = owner;
            };
            for (int k = 0; k < w::oscCount; ++k)
            {
                for (int p = w::osc::on + 1; p < w::osc::stride; ++p)
                    m[w::oscIndex (k, p)] = k;
                m[w::warpModeIndex (k)] = m[w::warpAmountIndex (k)] = k;
            }
            range (w::subOn + 1, w::subTranspose, 3);
            range (w::extBase + w::ext::noiseLevel, w::extBase + w::ext::noiseColour, 4);
            range (w::ext2Base + w::ext2::sampleTranspose, w::ext2Base + w::ext2::sampleWarpAmount, 5);
            m[w::ext3Base + w::ext3::sampleClean] = 5;
            range (w::ext3Base + w::ext3::grainPosition, w::ext3Base + w::ext3::grainPan, 6);
            range (w::ext4Base + w::ext4::grainUnison, w::ext4Base + w::ext4::grainReverse, 6);
            range (w::ext3Base + w::ext3::specPosition, w::ext3Base + w::ext3::specPan, 7);
            range (w::ext4Base + w::ext4::specUnison, w::ext4Base + w::ext4::specWidth, 7);
            for (int k = 0; k < 2; ++k)
            {
                range (w::filterBase (k) + w::flt::on + 1, w::filterBase (k) + w::flt::stride - 1, 8 + k);
                m[w::extBase + w::ext::filterType + k] = 8 + k;
            }
            for (int i = 0; i < effectCount; ++i) // (10 ...: the effects, each a switch and the values after it)
                range (effectSwitch (i) + 1, effectLast (i), firstEffect + i);
            return m;
        }();
        return all;
    }
    // why a control changes nothing: its source or filter is off ("": it is on)
    juce::String restsWith (int index) const
    {
        const auto it = owners().find (index);
        if (it == owners().end())
            return {};
        const auto owner = it->second;
        const auto on = owner < sourceCount ? sourceSwitch (owner) : owner < firstEffect ? w::filterBase (owner - sourceCount) + w::flt::on : effectSwitch (owner - firstEffect);
        if (page.value (on) > 0.5 || (owner < w::oscCount && feeds (owner)))
            return {};
        return tr ("No effect while {0} is off", { owner < sourceCount ? sourceName (owner) : owner < firstEffect ? filterName (owner - sourceCount) : tr (effectName (owner - firstEffect)) });
    }
    // over the foot of a picture: what is shown is off, and one click switches it on
    void offBar (int key, const juce::String& name, int on, juce::Rectangle<int> picture)
    {
        if (page.value (on) > 0.5)
            return;
        auto& p = pick (offKey + key, Pick::Style::off, tr ("{0} is off", { name }), picture.reduced (4).removeFromBottom (28));
        p.values = { on };
        p.onClick = [this, on] { switchOver (on), refreshAll(); };
    }
    void switchOver (int index)
    {
        if (index == w::ext3Base + w::ext3::specOn)
            switchSpectral (page); // (its partials are made with it)
        else
            flip (index);
    }

    // the parameters behind a section's "More..."
    static std::vector<int> behind (int section)
    {
        const auto E2 = [] (int i) { return w::ext2Base + i; };
        const auto E3 = [] (int i) { return w::ext3Base + i; };
        const auto E4 = [] (int i) { return w::ext4Base + i; };
        if (section < sampleMore)
            return { w::oscIndex (section, w::osc::effectMode), w::oscIndex (section, w::osc::effect1), w::oscIndex (section, w::osc::effect2),
                     w::warpModeIndex (section), w::warpAmountIndex (section) };
        if (section == sampleMore)
            return { E2 (w::ext2::sampleLoop), E3 (w::ext3::sampleClean), E2 (w::ext2::sampleWarpMode), E2 (w::ext2::sampleWarpAmount) };
        if (section == grainMore)
            return { E3 (w::ext3::grainPitch), E3 (w::ext3::grainPan), E3 (w::ext3::grainSpread), E4 (w::ext4::grainReverse),
                     E4 (w::ext4::grainUnison), E4 (w::ext4::grainDetune), E4 (w::ext4::grainWidth) };
        if (section == specMore)
            return { E3 (w::ext3::specBand), E3 (w::ext3::specWidth), E3 (w::ext3::specPartials), E3 (w::ext3::specTranspose), E3 (w::ext3::specPan),
                     E4 (w::ext4::specUnison), E4 (w::ext4::specDetune), E4 (w::ext4::specWidth) };
        if (section < voiceMore)
        {
            const auto b = w::filterBase (section - filterMore);
            return { b + w::flt::circuitLpHp, b + w::flt::circuitBpNoMo, b + w::flt::drive, w::routing };
        }
        if (section == voiceMore)
            return { w::extBase + w::ext::unisonWidth, w::extBase + w::ext::unisonBlend, w::extBase + w::ext::unisonStack };
        if (section < lfoMore)
        {
            const auto b = w::envBase (section - envMore);
            std::vector<int> all { b + w::env::attackSlope, b + w::env::decaySlope, b + w::env::releaseSlope, b + w::env::loopMode };
            if (section > envMore) // (Amp has no levels of its own)
                all.insert (all.end(), { b + w::env::initial, b + w::env::peak, b + w::env::final });
            return all;
        }
        if (section < macrosMore)
        {
            const auto b = w::lfoBase (section - lfoMore);
            return { b + w::lfo::shaping, b + w::lfo::phase, b + w::lfo::attack, b + w::lfo::retrigger };
        }
        return { w::macroIndex (4), w::macroIndex (5), w::macroIndex (6), w::macroIndex (7) };
    }
    bool atWork (int section) const
    {
        for (const auto index : behind (section))
            if (use.any (index))
                return true;
        if (section == filterMore || section == filterMore + 1) // (two filters: how they are joined is part of the sound)
            return page.value (w::filterBase (0) + w::flt::on) > 0.5 && page.value (w::filterBase (1) + w::flt::on) > 0.5;
        if (section == macrosMore)
            for (int j = w::plusMacroCount; j < w::macroCount; ++j)
                if (use.sources[(std::size_t) (w::src::macro1 + j)])
                    return true;
        return false;
    }
    // is the section open, and its link: none while something at work holds it open (there is nothing to close). A section
    // that was at work stays open until its link closes it: it must not shut under the mouse at the way through the default
    bool more (int section, juce::Rectangle<int> link, const juce::String& text = tr ("More..."))
    {
        const bool working = atWork (section);
        auto& open = opened[(std::size_t) section];
        open = open || working;
        if (working || showAll())
            return true;
        auto& p = pick (moreKey + section, Pick::Style::link, text, link);
        p.chosen = open;
        p.onClick = [this, section] {
            auto& o = opened[(std::size_t) section];
            o = ! o;
            refreshAll();
        };
        return open;
    }

    // --- what stands on the page -------------------------------------------------------------------------------------
    struct Text
    {
        juce::String text;
        juce::Rectangle<int> area;
        juce::Justification just;
        bool dim;
        float size;
    };
    void say (const juce::String& text, juce::Rectangle<int> area, bool dim = true, float size = 10.5f, juce::Justification just = juce::Justification::centredLeft)
    {
        texts.push_back ({ text, area, just, dim, size });
    }
    void place (juce::Component& c, juce::Rectangle<int> r)
    {
        if (c.getParentComponent() != this)
            addChildComponent (c);
        if (c.getBounds() != r)
            c.setBounds (r);
        placed.push_back (&c);
    }
    static Curve curveOf (int index)
    {
        const auto E2 = [index] (int i) { return index == w::ext2Base + i; };
        const auto E3 = [index] (int i) { return index == w::ext3Base + i; };
        if (const auto c = sourceCurve (index); c != Curve::linear)
            return c;
        for (int k = 0; k < w::oscCount; ++k)
            if (index == w::oscIndex (k, w::osc::gain))
                return Curve::gain;
        for (int k = 0; k < 2; ++k)
            if (index == w::filterBase (k) + w::flt::freq)
                return Curve::freq;
        for (int k = 0; k < w::chaosCount; ++k)
            if (E2 (w::ext2::chaosRate + k * w::ext2::chaosStride))
                return Curve::rate;
        if (index == w::subGain || index == w::volume || E2 (w::ext2::sampleGain) || E3 (w::ext3::grainGain) || E3 (w::ext3::specGain))
            return Curve::gain;
        if (index == w::glide)
            return Curve::time;
        if (E2 (w::ext2::eqMidFreq) || E3 (w::ext3::grainSize) || E3 (w::ext3::grainDensity) || E3 (w::ext3::specBand) || E3 (w::ext3::specWidth))
            return Curve::logRange;
        return Curve::linear;
    }
    // a knob: `ring` px across in a row whose tallest ring is `row` px, so a row's names and values stand on one line
    void knob (int index, const juce::String& name, int x, int y, int wide, int ring, int row = 0)
    {
        auto& c = knobs[index];
        if (c == nullptr)
            c = std::make_unique<Ctl> (page, index, Ctl::Kind::knob, name, curveOf (index));
        c->setLabelIfOther (name);
        c->setTitle (name); // (a screen reader's name)
        c->ring = (float) ring;
        place (*c, { x, y, wide, std::max (ring, row) + 31 });
    }
    void box (int index, const juce::String& name, int x, int y, int wide, int high = 29)
    {
        auto& c = boxes[index];
        if (c == nullptr)
            c = std::make_unique<Ctl> (page, index, Ctl::Kind::box, name, curveOf (index));
        c->setTitle (name);
        c->captionCentred = true;
        place (*c, { x, y, wide, high });
    }
    Menu& menu (int key, const std::function<std::unique_ptr<Menu>()>& make, juce::Rectangle<int> r, const juce::String& title = {})
    {
        auto& m = menus[key];
        if (m == nullptr)
        {
            m = make();
            m->boxed = true;
            m->setTitle (title);
            m->setComponentID ("helixpick." + juce::String (key));
        }
        place (*m, r);
        return *m;
    }
    Menu& menu (int index, juce::Rectangle<int> r) // (a stepped parameter's)
    {
        auto& m = menu (index, [this, index] { return Menu::of (page, [index] { return index; }); }, r);
        m.values = { index };
        return m;
    }
    Pick& pick (int key, Pick::Style style, const juce::String& text, juce::Rectangle<int> r)
    {
        auto& p = picks[key];
        if (p == nullptr)
        {
            p = std::make_unique<Pick> (page, style);
            p->setComponentID ("helixpick." + juce::String (key));
        }
        p->text = text;
        place (*p, r);
        return *p;
    }
    void flip (int index) { page.set (index, page.value (index) > 0.5 ? 0.0 : 1.0); }
    // a switch as an on / off square, and as a button with its name
    void square (int index, int x, int y, const juce::String& tip = {})
    {
        auto& t = squares[index];
        if (t == nullptr)
        {
            t = std::make_unique<Tab> (page, juce::String(), [this, index] { return page.value (index) > 0.5; }, [this, index] {
                switchOver (index);
                if (page.value (index) > 0.5) // (switched on: also shown)
                {
                    for (int i = 0; i < sourceCount; ++i)
                        if (sourceSwitch (i) == index)
                            view.source = i;
                    for (int k = 0; k < 2; ++k)
                        if (w::filterBase (k) + w::flt::on == index)
                            view.filter = k;
                }
            });
            t->param = index;
            t->setComponentID ("helixpick." + juce::String (index));
            t->setTooltip (tip);
        }
        place (*t, { x, y, 13, 13 });
    }
    void button (int index, const juce::String& name, juce::Rectangle<int> r)
    {
        auto& t = squares[index];
        if (t == nullptr)
        {
            t = std::make_unique<Tab> (page, name, [this, index] { return page.value (index) > 0.5; }, [this, index] { flip (index); });
            t->switchStyle = true;
            t->param = index;
            t->setComponentID ("helixpick." + juce::String (index));
        }
        place (*t, r);
    }

    // --- the layout, by the state in force -----------------------------------------------------------------------------
    void arrange()
    {
        placed.clear(), texts.clear(), panels.clear(), wells.clear();
        page.osc = std::clamp (view.source, 0, 2);
        page.source = std::clamp (view.modulator, 0, 4);
        head();
        if (view.page == 0)
            sources(), filter(), voice();
        else if (view.page == 1)
            effects();
        else
            modulation();
        modulators();
        macros();
        if (view.page != 2)
            list.forget();
        if (amounts.target >= 0) // (it stands with its control: gone with it)
        {
            if (std::find (placed.begin(), placed.end(), amounts.owner.getComponent()) != placed.end())
                place (amounts, amounts.update (use.cells, getLocalBounds().reduced (6))), amounts.toFront (false);
            else
                amounts.target = -1;
        }
        int order = 0; // (a screen reader goes through the page as it is laid out, section by section)
        for (auto* c : placed)
            c->setExplicitFocusOrder (++order);
        for (auto* c : getChildren())
            c->setVisible (std::find (placed.begin(), placed.end(), c) != placed.end());
    }
    juce::Point<int> panel (int x, int y, int wide, int high)
    {
        panels.push_back ({ x, y, wide, high });
        return { x, y };
    }

    void head()
    {
        int fx = 0;
        for (int i = 0; i < effectCount; ++i)
            fx += page.value (effectSwitch (i)) > 0.5 ? 1 : 0;
        const juce::String names[3] { tr ("Sound"), tr ("Effects"), tr ("Modulation") };
        for (int i = 0; i < 3; ++i)
        {
            auto& p = pick (pageKey + i, Pick::Style::page, names[i], { 8 + i * 134, 8, 128, 26 });
            p.chosen = view.page == i;
            p.badge = i == 1 ? fx : i == 2 ? use.modulations : 0;
            if (i == 2)
                p.setTooltip (use.modulations > 0 ? tr ("The number counts the modulations this sound adds to those in every new sound") : juce::String());
            p.onClick = [this, i] { view.page = i, refreshAll(); };
        }
        // the preset: the title bar's list, name and steps (a channel's page only: the page of an instrument inside another
        // one has no bar), but where the window has the same box right above the page
        presetAbove = channelPresetBoxAbove (*this);
        if (page.channel >= 0 && ! presetAbove)
        {
            if (preset == nullptr)
            {
                preset = makeChannelPresetBox (page.engine, page.channel, [this] { presetLoaded(); });
                preset->setComponentID ("helixpreset");
            }
            place (*preset, { 424, 8, 372, 26 });
        }
        auto& all = pick (allKey, Pick::Style::button, tr ("Show all controls"), { 812, 11, 140, 20 });
        all.chosen = showAll();
        all.onClick = [this] {
            showAll() = ! showAll();
            keepChoices();
            refreshAll();
        };
    }

    void sources()
    {
        const auto o = panel (8, 42, 500, 296);
        for (int i = 0; i < sourceCount; ++i)
        {
            const auto y = o.y + 7 + i * 35;
            auto& p = pick (sourceKey + i, Pick::Style::row, sourceName (i), { o.x + 6, y, 112, 31 });
            p.chosen = view.source == i;
            p.lit = page.value (sourceSwitch (i)) > 0.5;
            p.values = { sourceSwitch (i) };
            p.onClick = [this, i] { view.source = i, refreshAll(); };
            square (sourceSwitch (i), o.x + 10, y + 9, tr ("On"));
        }
        const int x = o.x + 124, wide = 364;
        sourceArea = { x, o.y, wide, 296 };
        const juce::Rectangle<int> link (x, o.y + 277, 150, 16);
        if (view.source <= 2)
            oscillator (view.source, x, o.y, wide, link);
        else if (view.source <= 4)
            small (view.source == 3, x, o.y, wide);
        else
            sampled (view.source - 5, x, o.y, wide, link);
    }
    void oscillator (int k, int x, int y, int wide, juce::Rectangle<int> link)
    {
        const auto O = [k] (int field) { return w::oscIndex (k, field); };
        menu (tableKey + k, [this, k] { return std::make_unique<Menu> (page, [this, k] { return tableTitle (k); }, [this, k] (juce::PopupMenu& m) { tableMenu (m, k); }); },
              { x, y + 8, wide - 138, 20 });
        for (int d = 0; d < 2; ++d)
        {
            auto& p = pick (stepKey + d, Pick::Style::button, juce::String::fromUTF8 (d == 0 ? "\xe2\x97\x82" : "\xe2\x96\xb8"), { x + wide - 132 + d * 24, y + 8, 22, 20 });
            p.onClick = [this, d] { setTable (page.osc, (page.factoryTable (page.osc) + (d == 0 ? -1 : 1) + w::tableCount()) % w::tableCount()); };
        }
        pick (editKey, Pick::Style::button, tr ("Edit..."), { x + wide - 80, y + 8, 80, 20 }).onClick = [this] { openTableEditor (page, page.osc); };
        const bool open = more (oscMore + k, link);
        const auto high = open ? 96 : 172;
        place (wave, { x, y + 34, wide, high });
        offBar (k, sourceName (k), sourceSwitch (k), { x, y + 34, wide, high });
        const auto row = y + 40 + high, step = wide / 5;
        knob (O (w::osc::position), tr ("Position"), x, row, step, 34);
        knob (O (w::osc::gain), tr ("Gain"), x + step, row, step, 34);
        knob (O (w::osc::transpose), tr ("Semi"), x + 2 * step, row, step, 34);
        knob (O (w::osc::detune), tr ("Detune"), x + 3 * step, row, step, 34);
        knob (O (w::osc::pan), tr ("Pan"), x + 4 * step, row, step, 34);
        if (! open)
            return;
        const auto low = row + 69;
        const auto mode = std::clamp ((int) std::lround (page.value (O (w::osc::effectMode))), 0, 3);
        const juce::String first[4] { tr ("FX 1"), tr ("Tune"), tr ("PW"), tr ("Warp") }, second[4] { tr ("FX 2"), tr ("Amt"), tr ("Sync"), trc ("@oscillator effect: Fold") };
        menu (O (w::osc::effectMode), { x, low + 16, 74, 20 });
        knob (O (w::osc::effect1), first[mode], x + 75, low, 60, 34);
        knob (O (w::osc::effect2), second[mode], x + 135, low, 60, 34);
        say (tr ("Warp 2"), { x + 198, low, 96, 14 });
        menu (w::warpModeIndex (k), { x + 198, low + 16, 96, 20 });
        knob (w::warpAmountIndex (k), tr ("Amount"), x + 296, low, wide - 296, 34);
    }
    void small (bool sub, int x, int y, int wide)
    {
        const juce::Rectangle<int> picture (x, y + 34, wide, 150);
        const auto source = sub ? 3 : 4;
        sound.show (sub ? SoundPicture::Kind::sub : SoundPicture::Kind::noise);
        sound.lit = page.value (sourceSwitch (source)) > 0.5;
        place (sound, picture);
        offBar (source, sourceName (source), sourceSwitch (source), picture);
        const auto row = y + 200, step = wide / 4;
        if (! sub)
        {
            knob (w::extBase + w::ext::noiseLevel, tr ("Level"), x, row, step, 44);
            knob (w::extBase + w::ext::noiseColour, tr ("Color"), x + step, row, step, 44);
            return;
        }
        knob (w::subGain, tr ("Gain"), x, row, step, 44);
        knob (w::subTone, tr ("Tone"), x + step, row, step, 44);
        say (tr ("Octave"), { x + 2 * step + 20, row + 10, 120, 14 });
        for (int o = 0; o < 3; ++o)
        {
            auto& p = pick (octaveKey + o, Pick::Style::button, o == 0 ? juce::String ("0") : "-" + juce::String (o), { x + 2 * step + 20 + o * 38, row + 28, 34, 20 });
            p.chosen = (int) std::lround (page.value (w::subTranspose)) == o;
            p.values = { w::subTranspose };
            p.onClick = [this, o] { choose (w::subTranspose, o); };
        }
    }
    // the sample (0), the granular (1) and the spectral (2) oscillator: all play the channel's one sample
    void sampled (int which, int x, int y, int wide, juce::Rectangle<int> link)
    {
        const auto E2 = [] (int i) { return w::ext2Base + i; };
        const auto E3 = [] (int i) { return w::ext3Base + i; };
        const auto E4 = [] (int i) { return w::ext4Base + i; };
        const auto& data = page.userData();
        const bool loaded = data.sample.frames() > 0;
        auto& load = pick (loadKey, Pick::Style::button, tr ("Load..."), loaded || showAll() ? juce::Rectangle<int> (x + wide - 148, y + 8, 82, 20)
                                                                                             : juce::Rectangle<int> (x + wide / 2 - 50, y + 152, 100, 20));
        load.onClick = [this] { chooseSample(); };
        if (loaded)
            say (u8 (data.sampleName), { x, y + 8, wide - 154, 20 }, false);
        if (! loaded && ! showAll()) // (nothing to turn yet: the place for a file)
        {
            wells.push_back ({ x, y + 34, wide, 250 });
            say (tr ("No sample: drop an audio file here"), { x + 10, y + 126, wide - 20, 18 }, false, 12.5f, juce::Justification::centred);
            return;
        }
        menu (rootKey, [this] {
            auto m = std::make_unique<Menu> (page, [this] { return keyName ((int) std::lround (page.xv2 (w::ext2::sampleRoot))); }, [this] (juce::PopupMenu& items) { rootMenu (items); });
            m->setTooltip (tr ("Root key: the note that plays the sample at its own pitch"));
            return m;
        }, { x + wide - 60, y + 8, 60, 20 });
        const juce::Rectangle<int> picture (x, y + 34, wide, 96);
        if (which == 2)
            place (partials, picture);
        else
        {
            sound.show (which == 0 ? SoundPicture::Kind::sample : SoundPicture::Kind::grains);
            sound.lit = page.value (sourceSwitch (5 + which)) > 0.5;
            place (sound, picture);
        }
        if (loaded)
            offBar (5 + which, sourceName (5 + which), sourceSwitch (5 + which), picture);
        const auto row = y + 136, step = wide / 5, low = y + 209, last = y + 243;
        const auto five = [&] (const std::array<std::pair<int, const char*>, 5>& list) {
            for (int i = 0; i < 5; ++i)
                knob (list[(std::size_t) i].first, tr (list[(std::size_t) i].second), x + i * step, row, step, 34);
        };
        const auto quarters = [&] (int at, int from, std::initializer_list<std::pair<int, const char*>> list) {
            for (const auto& [index, name] : list)
                box (index, tr (name), x + from++ * (wide + 6) / 4, at, (wide - 18) / 4);
        };
        if (which == 0)
        {
            five ({ { { E2 (w::ext2::sampleStart), "Start" }, { E2 (w::ext2::sampleGain), "Gain" }, { E2 (w::ext2::sampleTranspose), "Semi" },
                      { E2 (w::ext2::sampleDetune), "Detune" }, { E2 (w::ext2::samplePan), "Pan" } } });
            if (more (sampleMore, link))
            {
                button (E2 (w::ext2::sampleLoop), tr ("Loop"), { x, y + 232, 70, 20 });
                button (E3 (w::ext3::sampleClean), tr ("Clean"), { x + 76, y + 232, 70, 20 });
                say (tr ("Warp 2"), { x + 158, y + 216, 110, 14 });
                menu (E2 (w::ext2::sampleWarpMode), { x + 158, y + 232, 110, 20 });
                knob (E2 (w::ext2::sampleWarpAmount), tr ("Amount"), x + 276, low, wide - 276, 34);
            }
        }
        else if (which == 1)
        {
            five ({ { { E3 (w::ext3::grainPosition), "Position" }, { E3 (w::ext3::grainSize), "Size" }, { E3 (w::ext3::grainDensity), "Density" },
                      { E3 (w::ext3::grainSpray), "Spray" }, { E3 (w::ext3::grainGain), "Gain" } } });
            if (more (grainMore, link))
            {
                quarters (low, 0, { { E3 (w::ext3::grainPitch), "Pitch" }, { E3 (w::ext3::grainPan), "Pan" }, { E3 (w::ext3::grainSpread), "Spread" },
                                    { E4 (w::ext4::grainReverse), "Reverse" } });
                say (tr ("Unison"), { x, last + 12, wide / 4 - 14, 16 }, true, 10.5f, juce::Justification::centredRight);
                quarters (last, 1, { { E4 (w::ext4::grainUnison), "Voices" }, { E4 (w::ext4::grainDetune), "Detune" }, { E4 (w::ext4::grainWidth), "Width" } });
            }
        }
        else
        {
            five ({ { { E3 (w::ext3::specPosition), "Position" }, { E3 (w::ext3::specStretch), "Stretch" }, { E3 (w::ext3::specShift), "Shift" },
                      { E3 (w::ext3::specTilt), "Tilt" }, { E3 (w::ext3::specGain), "Gain" } } });
            if (more (specMore, link))
            {
                int i = 0;
                for (const auto& [index, name] : std::initializer_list<std::pair<int, const char*>> { { E3 (w::ext3::specBand), "Band" }, { E3 (w::ext3::specWidth), "Width" },
                         { E3 (w::ext3::specPartials), "Partials" }, { E3 (w::ext3::specTranspose), "Semi" }, { E3 (w::ext3::specPan), "Pan" } })
                    box (index, tr (name), x + i++ * (wide + 4) / 5, low, (wide - 16) / 5);
                say (tr ("Unison"), { x, last + 12, wide / 4 - 14, 16 }, true, 10.5f, juce::Justification::centredRight);
                quarters (last, 1, { { E4 (w::ext4::specUnison), "Voices" }, { E4 (w::ext4::specDetune), "Detune" }, { E4 (w::ext4::specWidth), "Width" } });
            }
        }
    }

    void filter()
    {
        const auto o = panel (516, 42, 244, 296);
        for (int k = 0; k < 2; ++k)
        {
            const auto on = w::filterBase (k) + w::flt::on;
            auto& p = pick (filterKey + k, Pick::Style::row, filterName (k), { o.x + 6 + k * 117, o.y + 6, 115, 22 });
            p.chosen = view.filter == k;
            p.lit = page.value (on) > 0.5;
            p.values = { on };
            p.onClick = [this, k] { view.filter = k, refreshAll(); };
            square (on, o.x + 10 + k * 117, o.y + 11, tr ("Filter on / off"));
        }
        const auto k = view.filter, b = w::filterBase (k);
        // a control without effect stands here only with "Show all controls", or while something drives it
        const auto wanted = [this] (int index) { return showAll() || use.any (index, HelixUse::driven) || page.noEffectWhenOn (index).isEmpty(); };
        const bool slope = wanted (b + w::flt::slope), morph = wanted (b + w::flt::morph);
        menu (typeKey + k, [this, k] { return std::make_unique<Menu> (page, [this, k] { return typeName (k); }, [this, k] (juce::PopupMenu& m) { typeMenu (m, k); }); },
              { o.x + 10, o.y + 34, slope ? 150 : 224, 20 }).values = { b + w::flt::type, w::extBase + w::ext::filterType + k };
        for (int s = 0; s < 2 && slope; ++s)
        {
            auto& p = pick (slopeKey + s, Pick::Style::button, s == 0 ? "12" : "24", { o.x + 166 + s * 35, o.y + 34, 33, 20 });
            p.chosen = (page.value (b + w::flt::slope) > 0.5) == (s == 1);
            p.setTooltip (page.tipOf (b + w::flt::slope, tr ("Slope: 12 dB / 24 dB per octave (lit: 24)")));
            p.values = { b + w::flt::slope };
            p.onClick = [this, b, s] { choose (b + w::flt::slope, s); };
        }
        const bool open = more (filterMore + k, { o.x + 10, o.y + 277, 150, 16 });
        const auto high = open ? 84 : 112, row = o.y + 68 + high;
        place (filters, { o.x + 10, o.y + 60, 224, high });
        offBar (sourceCount + k, filterName (k), b + w::flt::on, { o.x + 10, o.y + 60, 224, high });
        if (morph)
        {
            knob (b + w::flt::freq, tr ("Frequency"), o.x + 6, row, 78, 46);
            knob (b + w::flt::res, tr ("Resonance"), o.x + 84, row, 78, 36, 46);
            knob (b + w::flt::morph, tr ("Morph"), o.x + 162, row, 76, 36, 46);
        }
        else
        {
            knob (b + w::flt::freq, tr ("Frequency"), o.x + 10, row, 112, 46);
            knob (b + w::flt::res, tr ("Resonance"), o.x + 122, row, 112, 36, 46);
        }
        if (! open)
            return;
        const auto low = row + 78;
        const auto circuit = (int) std::lround (page.value (b + w::flt::type)) <= 1 ? b + w::flt::circuitLpHp : b + w::flt::circuitBpNoMo;
        say (tr ("Circuit"), { o.x + 10, low, 72, 14 });
        menu (circuit, { o.x + 10, low + 15, 72, 20 });
        box (b + w::flt::drive, tr ("Drive"), o.x + 87, low, 52, 35);
        say (tr ("Routing"), { o.x + 144, low, 90, 14 });
        menu (w::routing, { o.x + 144, low + 15, 90, 20 });
    }

    void voice()
    {
        const auto o = panel (768, 42, 184, 296);
        knob (w::volume, tr ("Volume"), o.x + 4, o.y + 8, 88, 46);
        knob (w::transpose, tr ("Transpose"), o.x + 92, o.y + 8, 88, 36, 46);
        const bool poly = page.value (w::monoPoly) > 0.5;
        auto& p = pick (polyKey, Pick::Style::button, poly ? tr ("Poly") : tr ("Mono"), { o.x + 10, o.y + 90, 80, 20 });
        p.values = { w::monoPoly };
        p.onClick = [this] { flip (w::monoPoly), refreshAll(); };
        // Glide is Mono's, the number of voices Poly's; the other one stands under More while it is at work
        const bool both = showAll() || use.any (poly ? w::glide : w::polyVoices, HelixUse::driven);
        const auto glide = [this] (int x, int y) { box (w::glide, tr ("Glide"), x, y, 79); };
        if (poly)
            menu (w::polyVoices, { o.x + 96, o.y + 90, 78, 20 });
        else
            glide (o.x + 95, o.y + 86);
        say (tr ("Unison"), { o.x + 10, o.y + 115, 164, 14 });
        menu (w::unisonMode, { o.x + 10, o.y + 130, 164, 20 });
        const bool open = more (voiceMore, { o.x + 10, o.y + 277, 150, 16 });
        if ((int) std::lround (page.value (w::unisonMode)) != w::unisonNone || open)
        {
            // one Voices knob for the engine's two counts (Page::voices)
            knob (w::unisonVoices, tr ("Voices"), o.x + 4, o.y + 152, 88, 34);
            knobs[w::unisonVoices]->plusDriven = [this] { return use.any (Page::voicesPlus, HelixUse::driven); };
            knob (w::unisonAmount, tr ("Amount"), o.x + 92, o.y + 152, 88, 34);
        }
        if (open)
        {
            box (w::extBase + w::ext::unisonWidth, tr ("Width"), o.x + 10, o.y + 217, 51);
            box (w::extBase + w::ext::unisonBlend, tr ("Blend"), o.x + 66, o.y + 217, 51);
            say (tr ("Stack"), { o.x + 122, o.y + 217, 52, 13 }, true, 10.5f, juce::Justification::centred);
            menu (w::extBase + w::ext::unisonStack, { o.x + 122, o.y + 231, 52, 15 });
        }
        if (both && poly)
            glide (o.x + 95, o.y + 247);
        else if (both)
            menu (w::polyVoices, { o.x + 96, o.y + 252, 78, 20 });
    }

    // the seven effects as the sound runs through them
    void effects()
    {
        struct Fx
        {
            const char* name;
            int on, menu, toggle;
            std::vector<std::pair<int, const char*>> knobs;
            const char* does; // (said while it is off)
        };
        const auto X = [] (int i) { return w::extBase + i; };
        const auto Y = [] (int i) { return w::ext2Base + i; };
        const std::array<Fx, 7> all { {
            { "Distortion", X (w::ext::distOn), X (w::ext::distMode), -1, { { X (w::ext::distDrive), "Drive" }, { X (w::ext::distMix), "Mix" } }, "Adds overtones, from warm to harsh" },
            { "Shift", Y (w::ext2::shiftOn), -1, -1, { { Y (w::ext2::shift), "Shift" }, { Y (w::ext2::shiftMix), "Mix" } }, "Moves every frequency by the same amount: metallic, bell-like" },
            { "Chorus", X (w::ext::chorusOn), -1, -1, { { X (w::ext::chorusRate), "Rate" }, { X (w::ext::chorusDepth), "Depth" }, { X (w::ext::chorusMix), "Mix" } }, "Adds slightly detuned copies: wider and softer" },
            { "Delay", X (w::ext::delayOn), X (w::ext::delayTime), X (w::ext::delayPingPong), { { X (w::ext::delayFeedback), "Feedback" }, { X (w::ext::delayMix), "Mix" } }, "Echoes in time with the song" },
            { "Reverb", X (w::ext::reverbOn), -1, -1, { { X (w::ext::reverbSize), "Size" }, { X (w::ext::reverbDamp), "Damp" }, { X (w::ext::reverbMix), "Mix" } }, "Puts the sound in a room" },
            { "EQ", Y (w::ext2::eqOn), -1, -1, { { Y (w::ext2::eqLow), "Low" }, { Y (w::ext2::eqMidFreq), "Freq" }, { Y (w::ext2::eqMid), "Mid" }, { Y (w::ext2::eqHigh), "High" } }, "Makes lows, mids and highs louder or quieter" },
            { "Multiband", Y (w::ext2::mbOn), -1, -1, { { Y (w::ext2::mbDepth), "Depth" }, { Y (w::ext2::mbTime), "Time" }, { Y (w::ext2::mbUp), "Up" },
                                                        { Y (w::ext2::mbDown), "Down" }, { Y (w::ext2::mbGain), "Gain" } }, "Evens out lows, mids and highs, each by itself: dense and loud" },
        } };
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto& f = all[(std::size_t) i];
            const auto o = panel (i > 3 ? 484 : 8, 42 + (i > 3 ? i - 4 : i) * 75, 468, 71);
            const bool on = page.value (f.on) > 0.5;
            square (f.on, o.x + 11, o.y + 13, tr ("On"));
            say (juce::String (i + 1) + ". " + tr (f.name), { o.x + 28, o.y + 10, 104, 18 }, ! on, 12.0f);
            // an effect that is off shows its controls while one of them is driven, or with "Show all controls"
            bool shown = on || showAll() || use.any (f.menu, HelixUse::driven) || use.any (f.toggle, HelixUse::driven);
            for (const auto& [index, name] : f.knobs)
                shown = shown || use.any (index, HelixUse::driven);
            if (! shown)
            {
                say (tr (f.does), { o.x + 28, o.y + 34, 428, 20 }, true, 11.0f);
                continue;
            }
            if (f.menu >= 0)
                menu (f.menu, { o.x + 136, o.y + 12, 84, 20 });
            if (f.toggle >= 0)
                button (f.toggle, tr ("Ping-Pong"), { o.x + 136, o.y + 40, 84, 20 });
            const auto step = std::min (80, 240 / (int) f.knobs.size());
            int x = o.x + 224;
            for (const auto& [index, name] : f.knobs)
            {
                knob (index, tr (name), x, o.y + 1, step, 32);
                x += step;
            }
        }
        say (tr ("The sound runs through the effects from 1 to 7."), { 496, 42 + 3 * 75, 444, 71 }, true, 11.0f);
    }

    // the grid with every source, the notes' own sources to drag, the matrix's two global values
    void modulation()
    {
        const auto o = panel (8, 42, 636, 296);
        const juce::Rectangle<int> body (o.x + 10, o.y + 8, 616, 252);
        auto& add = pick (addKey, Pick::Style::button, view.grid ? tr ("Add a modulation target") : tr ("Add a modulation"), { o.x + 10, o.y + 266, 200, 22 });
        if (view.grid)
        {
            matrix.allMacros = showAll() || atWork (macrosMore);
            place (matrix, body);
            add.onClick = [this] { matrix.showAddMenu(); };
        }
        else
        {
            list.show (use.cells, -1, &use.added);
            place (list, body);
            if (list.count() == 0)
                say (tr ("Drag onto a knob to modulate it"), body.withHeight (24));
            add.onClick = [this, &add] { addModulation (add, -1); };
        }
        for (int i = 0; i < 2; ++i) // (the list of what is at work, or the grid of everything)
        {
            auto& p = pick (viewKey + i, Pick::Style::button, i == 0 ? trc ("@modulation view: List") : trc ("@modulation view: Grid"), { o.x + 446 + i * 91, o.y + 266, 89, 22 });
            p.chosen = view.grid == (i == 1);
            p.onClick = [this, i] {
                view.grid = gridChosen() = i == 1;
                keepChoices();
                refreshAll();
            };
        }
        const auto m = panel (652, 42, 300, 296);
        say (tr ("MIDI"), { m.x + 12, m.y + 9, 276, 16 }, false, 12.0f);
        say (tr ("Drag onto a knob to modulate it"), { m.x + 12, m.y + 27, 276, 14 });
        const std::pair<int, juce::String> notes[8] { { w::src::velocity, tr ("Velocity") }, { w::src::note, tr ("Note") }, { w::src::pitchBend, tr ("Pitch Bend") },
                                                      { w::src::pressure, tr ("Pressure") }, { w::src::modWheel, tr ("Mod Wheel") }, { w::src::random, tr ("Random") },
                                                      { w::src::notePitchBend, tr ("Note PB") }, { w::src::slide, tr ("Slide") } };
        for (int i = 0; i < 8; ++i)
            pick (dragKey + notes[i].first, Pick::Style::source, notes[i].second, { m.x + 10 + (i % 2) * 142, m.y + 48 + (i / 2) * 27, 138, 23 }).dragSource = notes[i].first;
        say (tr ("Global"), { m.x + 12, m.y + 170, 276, 16 }, false, 12.0f);
        knob (w::timeScale, tr ("Time"), m.x + 12, m.y + 192, 134, 44);
        knob (w::modAmount, tr ("Amount"), m.x + 154, m.y + 192, 134, 44);
    }

    void modulators()
    {
        const auto o = panel (8, 346, 606, 182);
        const std::pair<int, juce::String> names[modulatorCount] { { w::src::amp, tr ("Amp") }, { w::src::env2, tr ("Env 2") }, { w::src::env3, tr ("Env 3") }, { w::src::lfo1, tr ("LFO 1") },
                                                                   { w::src::lfo2, tr ("LFO 2") }, { w::src::chaos1, tr ("Chaos 1") }, { w::src::chaos1 + 1, tr ("Chaos 2") } };
        const auto font = theme::font (10.5f);
        std::array<int, modulatorCount> widths {};
        int needed = 0;
        for (int i = 0; i < modulatorCount; ++i)
            needed += widths[(std::size_t) i] = (int) std::ceil (lynx::textcache::stringWidth (font, names[i].second)) + 24;
        for (int i = 0, x = o.x + 10; i < modulatorCount; ++i) // (the room left over, or missing, shared by all)
        {
            const auto wide = std::max (40, widths[(std::size_t) i] + (588 - needed) / modulatorCount);
            auto& p = pick (dragKey + names[i].first, Pick::Style::source, names[i].second, { x, o.y + 8, wide - 4, 22 });
            p.dragSource = names[i].first;
            p.chosen = view.modulator == i;
            p.lit = i == 0 || use.sources[(std::size_t) names[i].first];
            p.setTooltip (tr ("Drag onto a knob to modulate it"));
            p.onClick = [this, i] { view.modulator = i, refreshAll(); };
            x += wide;
        }
        const juce::Rectangle<int> picture (o.x + 10, o.y + 36, 330, 120), link (o.x + 10, o.y + 162, 150, 16);
        if (view.modulator < 3)
            envelope (view.modulator, o, picture, link);
        else if (view.modulator < 5)
            lfo (view.modulator - 3, o, picture, link);
        else
            chaos (view.modulator - 5, o, picture);
    }
    void envelope (int k, juce::Point<int> o, juce::Rectangle<int> picture, juce::Rectangle<int> link)
    {
        place (sourceView, picture);
        const auto b = w::envBase (k);
        const bool open = more (envMore + k, link);
        const auto x = o.x + 348, step = 63, wide = 57;
        const std::pair<int, juce::String> stages[4] { { b + w::env::attack, tr ("Attack") }, { b + w::env::decay, tr ("Decay") }, { b + w::env::sustain, tr ("Sustain") },
                                                       { b + w::env::release, tr ("Release") } };
        for (int i = 0; i < 4; ++i)
            knob (stages[i].first, stages[i].second, x + i * step, o.y + (open ? 32 : 58), step, open ? 32 : 40);
        if (! open)
            return;
        box (b + w::env::attackSlope, tr ("Slope A"), x, o.y + 100, wide);
        box (b + w::env::decaySlope, tr ("Slope D"), x + step, o.y + 100, wide);
        box (b + w::env::releaseSlope, tr ("Slope R"), x + 2 * step, o.y + 100, wide);
        say (tr ("Loop"), { x + 3 * step, o.y + 100, wide, 13 }, true, 10.5f, juce::Justification::centred);
        menu (b + w::env::loopMode, { x + 3 * step, o.y + 114, wide, 15 });
        if (k == 0) // (Amp has no levels of its own)
            return;
        box (b + w::env::initial, tr ("Initial"), x, o.y + 131, wide);
        box (b + w::env::peak, tr ("Peak"), x + step, o.y + 131, wide);
        box (b + w::env::final, tr ("Final"), x + 2 * step, o.y + 131, wide);
    }
    void lfo (int k, juce::Point<int> o, juce::Rectangle<int> picture, juce::Rectangle<int> link)
    {
        place (sourceView, picture);
        const auto b = w::lfoBase (k);
        const auto x = o.x + 348;
        say (tr ("Shape"), { x, o.y + 34, 100, 14 });
        menu (shapeKey + k, [this, k] { return std::make_unique<Menu> (page, [this, k] { return shapeName (k); }, [this, k] (juce::PopupMenu& m) { shapeMenu (m, k); }); },
              { x, o.y + 50, 100, 20 }).values = { b + w::lfo::type, w::extBase + w::ext::lfoDraw + k };
        button (b + w::lfo::sync, tr ("Sync"), { x, o.y + 80, 100, 20 });
        const bool synced = page.value (b + w::lfo::sync) > 0.5;
        knob (b + (synced ? w::lfo::syncedRate : w::lfo::rate), tr ("Rate"), x + 110, o.y + 34, 68, 44);
        knob (b + w::lfo::amount, tr ("Amount"), x + 182, o.y + 34, 68, 44);
        if (! more (lfoMore + k, link))
            return;
        box (b + w::lfo::shaping, tr ("Morph"), x, o.y + 114, 80);
        box (b + w::lfo::phase, tr ("Offset"), x + 86, o.y + 114, 80);
        box (b + w::lfo::attack, tr ("Attack"), x + 172, o.y + 114, 80);
        square (b + w::lfo::retrigger, x, o.y + 153, tr ("Retrigger: the LFO restarts with every note"));
        say (tr ("Retrigger"), { x + 18, o.y + 152, 200, 16 });
    }
    void chaos (int k, juce::Point<int> o, juce::Rectangle<int> picture)
    {
        curve.show (SoundPicture::Kind::chaos, k);
        place (curve, picture);
        const auto b = w::ext2Base + w::ext2::chaosMode + k * w::ext2::chaosStride;
        say (tr ("Mode"), { o.x + 348, o.y + 42, 126, 14 });
        menu (b, { o.x + 348, o.y + 58, 126, 20 });
        knob (b + 1, tr ("Rate"), o.x + 477, o.y + 42, 62, 44);
        knob (b + 2, tr ("Amount"), o.x + 539, o.y + 42, 62, 44);
    }

    // what a macro moves, by name (read from the grid, nothing more is stored: it is right for every preset and after every
    // change); its number stands on its handle and in the grid's column
    juce::String macroName (int j) const
    {
        const auto& targets = use.macros[(std::size_t) j];
        return targets.empty() ? tr ("Macro") + " " + juce::String (j + 1)
               : targets.size() == 1 ? matrix.rowName (targets.front()) : tr ("{0} targets", { juce::String ((int) targets.size()) });
    }
    juce::StringArray movedBy (int j) const // (every target of a macro)
    {
        juce::StringArray moved;
        for (const auto t : use.macros[(std::size_t) j])
            moved.add (matrix.rowName (t));
        return moved;
    }
    void macros()
    {
        const auto o = panel (622, 346, 330, 182);
        say (tr ("Macros"), { o.x + 12, o.y + 10, 200, 16 }, false, 12.0f);
        const bool eight = more (macrosMore, { o.x + 12, o.y + 162, 60, 16 }, juce::String::fromUTF8 ("5\xe2\x80\x93" "8"));
        for (int j = 0; j < (eight ? w::macroCount : w::plusMacroCount); ++j)
        {
            const auto x = o.x + 7 + (j % 4) * 79, y = o.y + (eight ? 30 + (j / 4) * 66 : 34), ring = eight ? 30 : 46;
            knob (w::macroIndex (j), macroName (j), x, y, 79, ring);
            knobs[w::macroIndex (j)]->about = [this, j] { return movedBy (j).joinIntoString (", "); };
            auto& handle = pick (dragKey + w::src::macro1 + j, Pick::Style::source, juce::String (j + 1), { x + 1, y + ring + 17, 25, 15 });
            handle.dragSource = w::src::macro1 + j;
            handle.setTitle (tr ("Macro") + " " + juce::String (j + 1));
            const auto moved = movedBy (j);
            handle.setTooltip (moved.isEmpty() ? tr ("Drag onto a knob to modulate it") : moved.joinIntoString (", ") + "\n" + tr ("Drag onto a knob to modulate it"));
        }
        if (! eight)
            say (tr ("Drag onto a knob to modulate it"), { o.x + 78, o.y + 162, 240, 16 }, true, 10.5f, juce::Justification::centredRight);
    }

    // --- the menus that stand for two values ---------------------------------------------------------------------------
    void choose (int index, int v) // (what is chosen already writes nothing)
    {
        if ((int) std::lround (page.value (index)) != v)
            page.set (index, (double) v);
        refreshAll();
    }
    // a filter's type: Live's five and Filter+'s in one list; both values in one step
    juce::String typeName (int k) const
    {
        const auto f = page.filterView (k);
        return f.xtype != w::xfilter::live ? tr (u8 (w::paramText (w::extBase + w::ext::filterType + k, f.xtype)))
                                           : tr (u8 (w::paramText (w::filterBase (k) + w::flt::type, f.type)));
    }
    void typeMenu (juce::PopupMenu& m, int k)
    {
        const auto type = w::filterBase (k) + w::flt::type, own = w::extBase + w::ext::filterType + k;
        const auto f = page.filterView (k);
        for (int t = 0; t <= (int) paramOf (type).high; ++t)
            m.addItem (tr (u8 (w::paramText (type, t))), true, f.xtype == w::xfilter::live && f.type == t, [this, k, type, own, t] {
                std::vector<std::pair<int, double>> both;
                if (page.filterView (k).type != t)
                    both.emplace_back (type, (double) t);
                if (page.filterView (k).xtype != w::xfilter::live)
                    both.emplace_back (own, (double) w::xfilter::live);
                page.setAll (both);
                refreshAll();
            });
        m.addSeparator();
        for (int t = w::xfilter::live + 1; t < w::xfilter::count; ++t)
            m.addItem (tr (u8 (w::paramText (own, t))), true, f.xtype == t, [this, own, t] { choose (own, t); });
    }
    // an LFO's shape: the engine's, then the drawn curve
    juce::String shapeName (int k) const
    {
        const auto type = w::lfoBase (k) + w::lfo::type;
        return page.plusLive() && page.xv (w::ext::lfoDraw + k) > 0.5 ? tr ("Draw") : tr (u8 (w::paramText (type, page.value (type))));
    }
    void shapeMenu (juce::PopupMenu& m, int k)
    {
        const auto type = w::lfoBase (k) + w::lfo::type, draw = w::extBase + w::ext::lfoDraw + k;
        const bool drawn = page.plusLive() && page.value (draw) > 0.5;
        for (int t = 0; t <= (int) paramOf (type).high; ++t)
            m.addItem (tr (u8 (w::paramText (type, t))), true, ! drawn && (int) std::lround (page.value (type)) == t, [this, type, draw, drawn, t] {
                std::vector<std::pair<int, double>> both;
                if ((int) std::lround (page.value (type)) != t)
                    both.emplace_back (type, (double) t);
                if (drawn)
                    both.emplace_back (draw, 0.0);
                page.setAll (both);
                refreshAll();
            });
        m.addSeparator();
        m.addItem (tr ("Draw"), true, drawn, [this, draw] { choose (draw, 1); });
    }

    // --- the oscillators' tables and the channel's sample ----------------------------------------------------------------
    juce::String tableTitle (int k) const
    {
        return (page.playsUser (k) ? tr ("User") : tr (w::tableCategory (page.factoryTable (k)))) + " / " + page.tableNameOf (k);
    }
    void setTable (int k, int t)
    {
        (void) w::table (t); // (built here, off the audio thread)
        std::vector<std::pair<int, double>> both;
        if (page.factoryTable (k) != t)
            both.emplace_back (w::oscTableIndex (k), (double) t);
        if (page.playsUser (k)) // (a factory table chosen: the user table rests)
            both.emplace_back (w::ext2Base + w::ext2::userTable + k, 0.0);
        page.setAll (both);
        refreshAll();
    }
    void tableMenu (juce::PopupMenu& m, int k)
    {
        const auto current = page.factoryTable (k);
        const bool own = page.playsUser (k);
        for (const auto& category : w::tableCategories())
        {
            juce::PopupMenu sub;
            for (int t = 0; t < w::tableCount(); ++t)
                if (category == w::tableCategory (t))
                    sub.addItem (tr (w::tableName (t)), true, t == current && ! own, [this, k, t] { setTable (k, t); });
            m.addSubMenu (tr (u8 (category)), sub, true, nullptr, category == w::tableCategory (current) && ! own);
        }
        m.addSeparator();
        if (page.userTable (k) != nullptr)
            m.addItem (tr ("User table") + ": " + u8 (page.userData().tables[(std::size_t) k].name), true, own, [this, k] { choose (w::ext2Base + w::ext2::userTable + k, 1); });
        m.addItem (tr ("Edit table..."), [this, k] { openTableEditor (page, k); });
    }
    static juce::String keyName (int key) { return juce::MidiMessage::getMidiNoteName (key, true, true, 4); }
    void rootMenu (juce::PopupMenu& m)
    {
        const auto now = (int) std::lround (page.xv2 (w::ext2::sampleRoot));
        for (int octave = 0; octave < 11; ++octave)
        {
            juce::PopupMenu sub;
            for (int key = octave * 12; key < std::min (128, octave * 12 + 12); ++key)
                sub.addItem (keyName (key), true, key == now, [this, key] { choose (w::ext2Base + w::ext2::sampleRoot, key); });
            m.addSubMenu (keyName (octave * 12) + "...", sub, true, nullptr, now / 12 == octave);
        }
    }
    void chooseSample()
    {
        chooser = ui::makeFileChooser (tr ("Load a sample"), {}, audioPatterns());
        ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [safe = juce::Component::SafePointer<HelixPage> (this), on = sourceSwitch (std::max (5, view.source))] (const juce::FileChooser& c) {
                               if (safe == nullptr || ! c.getResult().existsAsFile())
                                   return;
                               juce::String note;
                               if (! loadSample (safe->page, c.getResult(), note, on) || note.isNotEmpty())
                                   ui::flashValueTip (*safe, safe->sourceArea, note);
                               safe->refreshAll();
                           });
    }

    // --- the modulation: the panel at a control, a source's amount on a target -------------------------------------------
    void openAmounts (int target, juce::Component& at)
    {
        if (target < 0)
            return;
        amounts.open (target, at);
        refreshAll();
        if (amounts.isShowing())
            amounts.grabKeyboardFocus(); // (Escape closes it; other keys go on to the window)
    }
    void closeAmounts (bool arranged = true)
    {
        if (amounts.target < 0)
            return;
        amounts.target = -1;
        amounts.setVisible (false);
        if (arranged)
            refreshAll();
    }
    struct Elsewhere final : juce::MouseListener
    {
        explicit Elsewhere (HelixPage& p) : owner (p) {}
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (owner.amounts.target >= 0 && e.eventComponent != &owner.amounts && ! owner.amounts.isParentOf (e.eventComponent))
                owner.closeAmounts (false);
        }
        HelixPage& owner;
    };
    void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails& d) override { page.dragged = Ctl::sourceOf (d), repaint(); }
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override { page.dragged = -1, repaint(); }

    // "Add a modulation": the source, then (from the list) the target
    void addModulation (juce::Component& at, int target)
    {
        juce::PopupMenu m;
        const auto add = [&] (int s) {
            m.addItem (tr (u8 (w::sourceName (s))), target < 0 || page.value (w::cellIndex (target, s)) == 0.0, false,
                       [safe = juce::Component::SafePointer<HelixPage> (this), where = juce::Component::SafePointer<juce::Component> (&at), target, s] {
                           if (safe == nullptr || where == nullptr)
                               return;
                           if (target >= 0)
                               safe->startModulation (target, s);
                           else
                               safe->chooseTarget (*where, s);
                       });
        };
        for (int s = w::src::amp; s <= w::src::lfo2; ++s)
            add (s);
        for (int k = 0; k < w::chaosCount; ++k)
            add (w::src::chaos1 + k);
        m.addSectionHeader (tr ("Macros"));
        for (int j = 0; j < w::macroCount; ++j)
            add (w::src::macro1 + j);
        m.addSectionHeader (tr ("MIDI"));
        for (int s = w::src::lfo2 + 1; s < w::sourceCount; ++s)
            add (s);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&at));
    }
    // the matrix's targets by the part of Helix they belong to
    static std::vector<std::pair<juce::String, std::vector<int>>> targetGroups()
    {
        std::vector<std::pair<juce::String, std::vector<int>>> all;
        const auto group = [&all] (const juce::String& name, int from, int to, std::vector<int> more = {}) {
            std::vector<int> rows;
            for (int t = from; t < to; ++t)
                rows.push_back (t);
            rows.insert (rows.end(), more.begin(), more.end());
            all.emplace_back (name, std::move (rows));
        };
        using namespace w::tgt;
        group (sourceName (0), 0, oscStride, { warpAmount });
        group (sourceName (1), oscStride, 2 * oscStride, { warpAmount + 1 });
        group (sourceName (2), osc3, osc3Warp + 1);
        group (sourceName (3), subTone, subGain + 1);
        group (sourceName (4), noiseLevel, noiseLevel + 1);
        group (sourceName (5), samplePitch, samplePan + 1);
        group (sourceName (6), grainPos, grainGain + 1);
        group (sourceName (7), specPos, specGain + 1);
        group (filterName (0), filterFreq, filterFreq + filterStride);
        group (filterName (1), filterFreq + filterStride, filterFreq + 2 * filterStride);
        group (tr ("Amp"), ampAttack, ampSustain + 1);
        group (tr ("Env 2"), w::tgt::env2, w::tgt::env3);
        group (tr ("Env 3"), w::tgt::env3, w::tgt::lfo1);
        group (tr ("LFO 1"), w::tgt::lfo1, w::tgt::lfo2);
        group (tr ("LFO 2"), w::tgt::lfo2, w::tgt::time);
        group (tr ("Effects"), w::tgt::shift, w::tgt::mbDepth + 1);
        group (tr ("Global"), w::tgt::time, w::tgt::glide + 1, { unisonBlend });
        return all;
    }
    void chooseTarget (juce::Component& at, int source)
    {
        juce::PopupMenu m;
        m.addSectionHeader (tr (u8 (w::sourceName (source))));
        for (const auto& [name, rows] : targetGroups())
        {
            juce::PopupMenu sub;
            for (const auto t : rows)
                sub.addItem (matrix.rowName (t), page.value (w::cellIndex (t, source)) == 0.0, false, [safe = juce::Component::SafePointer<HelixPage> (this), t, source] {
                    if (safe != nullptr)
                        safe->startModulation (t, source);
                });
            m.addSubMenu (name, sub);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&at));
    }

public:
    void startModulation (int target, int source)
    {
        if (page.value (w::cellIndex (target, source)) == 0.0)
            page.set (w::cellIndex (target, source), page.firstAmount (target));
        refreshAll();
        if (view.page == 2 && ! view.grid)
            list.reveal (target, source);
    }

private:
    void timerCallback() override { followAutomation(); }

public:
    // the controls follow the automation while it plays, and what is switched by it (only this channel's values count)
    void followAutomation()
    {
        if (view.page == 2 && ! view.grid && list.settle())
            refreshAll();
        const auto& shown = page.engine.getAutomationDisplay();
        if (shown.getGeneration() == seenGeneration || page.channel < 0)
            return;
        seenGeneration = shown.getGeneration();
        std::vector<float> now;
        for (const auto& t : shown.automatedTargets())
            if (t.kind == AutomationTargetKind::channelParam && t.index == page.channel)
                now.push_back (shown.valueOf (t).value_or (-1.0f));
        if (now != automated)
        {
            automated = std::move (now);
            refreshAll();
        }
    }

private:
    bool presetAbove = false; // the window's own preset box stands above the page
    std::uint32_t seenGeneration = 0;
    std::vector<float> automated;

    void refreshAll()
    {
        use.measure (page);
        arrange();
        repaint();
        for (auto* c : placed)
            c->repaint();
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (page.def() != nullptr)
            refreshAll();
    }

    // keys of the controls that are no single parameter (a parameter's key is its engine index)
    enum Key { pageKey = -1000, allKey = -990, sourceKey = -980, moreKey = -960, tableKey = -940, stepKey = -930, editKey = -925, octaveKey = -920, loadKey = -915, rootKey = -914,
               filterKey = -910, typeKey = -905, slopeKey = -900, polyKey = -895, shapeKey = -890, dragKey = -880, addKey = -850, viewKey = -848, offKey = -840 };
    static_assert ((int) moreKey + (int) sectionCount <= (int) tableKey);

    Page page;
    View view;
    HelixUse use;
    std::array<bool, sectionCount> opened {}; // (by the user, or by a control that was at work)
    WaveDisplay wave;
    FilterDisplay filters;
    SourceDisplay sourceView;
    MatrixView matrix;
    PartialsView partials;
    SoundPicture sound, curve; // (the source's, the chaos source's)
    AmountList list;           // (the Modulation page's)
    AmountPanel amounts;       // (the one at a control; its target is -1 while it is closed)
    Elsewhere elsewhere { *this };
    std::unique_ptr<juce::Component> preset;
    std::map<int, std::unique_ptr<Ctl>> knobs, boxes;
    std::map<int, std::unique_ptr<Menu>> menus;
    std::map<int, std::unique_ptr<Tab>> squares;
    std::map<int, std::unique_ptr<Pick>> picks;
    std::vector<juce::Component*> placed;
    std::vector<Text> texts;
    std::vector<juce::Rectangle<int>> panels, wells;
    juce::Rectangle<int> sourceArea;
    std::unique_ptr<juce::FileChooser> chooser;
    ui::TimerWhileShowing whileShowing { *this, *this, 15 };
};
