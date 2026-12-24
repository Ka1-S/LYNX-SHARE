// Helix's new page (round 192c, step 2 of helix036_192c/PROPOSAL.md: the frame). Included in the anonymous namespace of
// HelixEditor.cpp, whose controls (Ctl, Menu, Tab) and pictures it uses. Behind a hidden switch (helixcards::useNewPage):
// today's page is untouched until this one is the default, and the Device View's card keeps HelixPanel.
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

    bool any (int index, std::uint8_t what = changed | driven) const
    {
        return index >= 0 && index < (int) at.size() && (at[(std::size_t) index] & what) != 0;
    }
    void measure (const Page& page)
    {
        at.assign ((std::size_t) w::stateSize, 0);
        sources = {};
        modulations = 0;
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
                if (const auto cell = w::cellIndex (t, s); differs (cell) && own (cell) != 0.0f)
                {
                    rows[(std::size_t) t] = sources[(std::size_t) s] = true;
                    ++modulations;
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
class Pick final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Style { page, row, button, link, source };
    Pick (Page& p, Style s) : page (p), style (s) { setRepaintsOnMouseActivity (true); }
    juce::String text;
    bool chosen = false, lit = true; // (lit: its text in full colour; off: something that is switched off or rests)
    int badge = 0, dragSource = -1;  // (the modulation source it drags, w::src)
    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto l = page.look();
        const auto r = getLocalBounds().toFloat();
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
            case Style::button: write (r.reduced (3.0f, 0.0f), juce::Justification::centred, 10.5f); break;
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
        if (onClick != nullptr && ! e.mods.isPopupMenu())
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

private:
    Page& page;
    Style style;
};

class HelixPage final : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private juce::ChangeListener
{
public:
    static constexpr int pageWidth = 1016, pageHeight = 536;
    HelixPage (AudioEngine& e, std::function<ChannelDef* (Song&)> locate, int channel)
        : page { e, std::move (locate), channel, false }, wave (page), filters (page), sourceView (page), matrix (page), partials (page)
    {
        page.modTab = allSources; // (the grid shows every source)
        page.refresh = [this] { refreshAll(); };
        for (auto* c : std::initializer_list<juce::Component*> { &wave, &filters, &sourceView, &matrix, &partials })
            addChildComponent (*c);
        // the first source that sounds
        for (int i = sourceCount - 1; i >= 0; --i)
            if (page.value (sourceSwitch (i)) > 0.5)
                view.source = i;
        page.engine.addChangeListener (this);
        setSize (pageWidth, pageHeight);
        refreshAll();
    }
    ~HelixPage() override { page.engine.removeChangeListener (this); }

    // --- "Show all controls": one choice for every Helix window
    static bool& showAll()
    {
        static bool all = allFile().loadFileAsString().contains ("showAll=1");
        return all;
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
        opened.fill (v.more);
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
        c->ring = (float) ring;
        place (*c, { x, y, wide, std::max (ring, row) + 31 });
    }
    void box (int index, const juce::String& name, int x, int y, int wide, int high = 29)
    {
        auto& c = boxes[index];
        if (c == nullptr)
            c = std::make_unique<Ctl> (page, index, Ctl::Kind::box, name, curveOf (index));
        c->captionCentred = true;
        place (*c, { x, y, wide, high });
    }
    Menu& menu (int key, const std::function<std::unique_ptr<Menu>()>& make, juce::Rectangle<int> r)
    {
        auto& m = menus[key];
        if (m == nullptr)
        {
            m = make();
            m->boxed = true;
            m->setComponentID ("helixpick." + juce::String (key));
        }
        place (*m, r);
        return *m;
    }
    Menu& menu (int index, juce::Rectangle<int> r) // (a stepped parameter's)
    {
        return menu (index, [this, index] { return Menu::of (page, [index] { return index; }); }, r);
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
                if (index == w::ext3Base + w::ext3::specOn)
                    switchSpectral (page); // (its partials are made with it)
                else
                    flip (index);
            });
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
        for (const auto on : { w::extBase + w::ext::distOn, w::ext2Base + w::ext2::shiftOn, w::extBase + w::ext::chorusOn, w::extBase + w::ext::delayOn,
                               w::extBase + w::ext::reverbOn, w::ext2Base + w::ext2::eqOn, w::ext2Base + w::ext2::mbOn })
            fx += page.value (on) > 0.5 ? 1 : 0;
        const juce::String names[3] { tr ("Sound"), tr ("Effects"), tr ("Modulation") };
        for (int i = 0; i < 3; ++i)
        {
            auto& p = pick (pageKey + i, Pick::Style::page, names[i], { 8 + i * 158, 8, 150, 26 });
            p.chosen = view.page == i;
            p.badge = i == 1 ? fx : i == 2 ? use.modulations : 0;
            p.onClick = [this, i] { view.page = i, refreshAll(); };
        }
        auto& all = pick (allKey, Pick::Style::button, tr ("Show all controls"), { 868, 11, 140, 20 });
        all.chosen = showAll();
        all.onClick = [this] {
            showAll() = ! showAll();
            safewrite::replaceWithText (allFile(), juce::String ("showAll=") + (showAll() ? "1" : "0") + "\n");
            refreshAll();
        };
    }

    void sources()
    {
        const auto o = panel (8, 42, 540, 296);
        const juce::String names[sourceCount] { tr ("Osc 1"), tr ("Osc 2"), tr ("Osc 3"), tr ("Sub"), tr ("Noise"), tr ("Sample"), tr ("Granular"), tr ("Spectral") };
        for (int i = 0; i < sourceCount; ++i)
        {
            const auto y = o.y + 7 + i * 35;
            auto& p = pick (sourceKey + i, Pick::Style::row, names[i], { o.x + 6, y, 112, 31 });
            p.chosen = view.source == i;
            p.lit = page.value (sourceSwitch (i)) > 0.5;
            p.onClick = [this, i] { view.source = i, refreshAll(); };
            square (sourceSwitch (i), o.x + 10, y + 9, tr ("On"));
        }
        const int x = o.x + 124, wide = 404;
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
        menu (O (w::osc::effectMode), { x, low + 16, 76, 20 });
        knob (O (w::osc::effect1), first[mode], x + 77, low, 66, 34);
        knob (O (w::osc::effect2), second[mode], x + 143, low, 66, 34);
        say (tr ("Warp 2"), { x + 212, low, 96, 14 });
        menu (w::warpModeIndex (k), { x + 212, low + 16, 96, 20 });
        knob (w::warpAmountIndex (k), tr ("Amount"), x + 314, low, wide - 314, 34);
    }
    void small (bool sub, int x, int y, int wide)
    {
        wells.push_back ({ x, y + 34, wide, 150 }); // (its picture: step 3)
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
        say (loaded ? u8 (data.sampleName) : tr ("No sample"), { x, y + 8, wide - 154, 20 }, ! loaded);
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
            wells.push_back (picture); // (the waveform: step 3)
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
                button (E2 (w::ext2::sampleLoop), tr ("Loop"), { x, y + 232, 72, 20 });
                button (E3 (w::ext3::sampleClean), tr ("Clean"), { x + 78, y + 232, 72, 20 });
                say (tr ("Warp 2"), { x + 170, y + 216, 110, 14 });
                menu (E2 (w::ext2::sampleWarpMode), { x + 170, y + 232, 110, 20 });
                knob (E2 (w::ext2::sampleWarpAmount), tr ("Amount"), x + 290, low, wide - 290, 34);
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
        const auto o = panel (556, 42, 252, 296);
        const juce::String names[2] { tr ("Filter 1"), tr ("Filter 2") };
        for (int k = 0; k < 2; ++k)
        {
            const auto on = w::filterBase (k) + w::flt::on;
            auto& p = pick (filterKey + k, Pick::Style::row, names[k], { o.x + 6 + k * 121, o.y + 6, 119, 22 });
            p.chosen = view.filter == k;
            p.lit = page.value (on) > 0.5;
            p.onClick = [this, k] { view.filter = k, refreshAll(); };
            square (on, o.x + 10 + k * 121, o.y + 11, tr ("Filter on / off"));
        }
        const auto k = view.filter, b = w::filterBase (k);
        // a control without effect stands here only with "Show all controls", or while something drives it
        const auto wanted = [this] (int index) { return showAll() || use.any (index, HelixUse::driven) || page.noEffect (index).isEmpty(); };
        const bool slope = wanted (b + w::flt::slope), morph = wanted (b + w::flt::morph);
        menu (typeKey + k, [this, k] { return std::make_unique<Menu> (page, [this, k] { return typeName (k); }, [this, k] (juce::PopupMenu& m) { typeMenu (m, k); }); },
              { o.x + 10, o.y + 34, slope ? 158 : 232, 20 });
        for (int s = 0; s < 2 && slope; ++s)
        {
            auto& p = pick (slopeKey + s, Pick::Style::button, s == 0 ? "12" : "24", { o.x + 174 + s * 35, o.y + 34, 33, 20 });
            p.chosen = (page.value (b + w::flt::slope) > 0.5) == (s == 1);
            p.setTooltip (page.tipOf (b + w::flt::slope, tr ("Slope: 12 dB / 24 dB per octave (lit: 24)")));
            p.onClick = [this, b, s] { choose (b + w::flt::slope, s); };
        }
        const bool open = more (filterMore + k, { o.x + 10, o.y + 277, 150, 16 });
        const auto high = open ? 84 : 112, row = o.y + 68 + high;
        place (filters, { o.x + 10, o.y + 60, 232, high });
        if (morph)
        {
            knob (b + w::flt::freq, tr ("Frequency"), o.x + 8, row, 80, 46);
            knob (b + w::flt::res, tr ("Resonance"), o.x + 88, row, 76, 36, 46);
            knob (b + w::flt::morph, tr ("Morph"), o.x + 164, row, 80, 36, 46);
        }
        else
        {
            knob (b + w::flt::freq, tr ("Frequency"), o.x + 10, row, 116, 46);
            knob (b + w::flt::res, tr ("Resonance"), o.x + 126, row, 116, 36, 46);
        }
        if (! open)
            return;
        const auto low = row + 78;
        const auto circuit = (int) std::lround (page.value (b + w::flt::type)) <= 1 ? b + w::flt::circuitLpHp : b + w::flt::circuitBpNoMo;
        say (tr ("Circuit"), { o.x + 10, low, 74, 14 });
        menu (circuit, { o.x + 10, low + 15, 74, 20 });
        box (b + w::flt::drive, tr ("Drive"), o.x + 90, low, 52, 35);
        say (tr ("Routing"), { o.x + 148, low, 94, 14 });
        menu (w::routing, { o.x + 148, low + 15, 94, 20 });
    }

    void voice()
    {
        const auto o = panel (816, 42, 192, 296);
        knob (w::volume, tr ("Volume"), o.x + 4, o.y + 8, 92, 46);
        knob (w::transpose, tr ("Transpose"), o.x + 96, o.y + 8, 92, 36, 46);
        const bool poly = page.value (w::monoPoly) > 0.5;
        auto& p = pick (polyKey, Pick::Style::button, poly ? tr ("Poly") : tr ("Mono"), { o.x + 10, o.y + 90, 84, 20 });
        p.chosen = true;
        p.onClick = [this] { flip (w::monoPoly), refreshAll(); };
        // Glide is Mono's, the number of voices Poly's; the other one stands under More while it is at work
        const bool both = showAll() || use.any (poly ? w::glide : w::polyVoices, HelixUse::driven);
        const auto glide = [this] (int x, int y) { box (w::glide, tr ("Glide"), x, y, 83); };
        if (poly)
            menu (w::polyVoices, { o.x + 100, o.y + 90, 82, 20 });
        else
            glide (o.x + 99, o.y + 86);
        say (tr ("Unison"), { o.x + 10, o.y + 115, 170, 14 });
        menu (w::unisonMode, { o.x + 10, o.y + 130, 172, 20 });
        const bool open = more (voiceMore, { o.x + 10, o.y + 277, 150, 16 });
        if ((int) std::lround (page.value (w::unisonMode)) != w::unisonNone || open)
        {
            // (one Voices value for 92 and 786: step 3. Until then the knob is the device's, dimmed while Unison+ sets the count)
            knob (w::unisonVoices, tr ("Voices"), o.x + 4, o.y + 152, 92, 34);
            knob (w::unisonAmount, tr ("Amount"), o.x + 96, o.y + 152, 92, 34);
        }
        if (open)
        {
            box (w::extBase + w::ext::unisonWidth, tr ("Width"), o.x + 10, o.y + 217, 54);
            box (w::extBase + w::ext::unisonBlend, tr ("Blend"), o.x + 69, o.y + 217, 54);
            say (tr ("Stack"), { o.x + 128, o.y + 217, 54, 13 }, true, 10.5f, juce::Justification::centred);
            menu (w::extBase + w::ext::unisonStack, { o.x + 128, o.y + 231, 54, 15 });
        }
        if (both && poly)
            glide (o.x + 99, o.y + 247);
        else if (both)
            menu (w::polyVoices, { o.x + 100, o.y + 252, 82, 20 });
    }

    // the seven effects as the sound runs through them
    void effects()
    {
        struct Fx
        {
            const char* name;
            int on, menu, toggle;
            std::vector<std::pair<int, const char*>> knobs;
        };
        const auto X = [] (int i) { return w::extBase + i; };
        const auto Y = [] (int i) { return w::ext2Base + i; };
        const std::array<Fx, 7> all { {
            { "Distortion", X (w::ext::distOn), X (w::ext::distMode), -1, { { X (w::ext::distDrive), "Drive" }, { X (w::ext::distMix), "Mix" } } },
            { "Shift", Y (w::ext2::shiftOn), -1, -1, { { Y (w::ext2::shift), "Shift" }, { Y (w::ext2::shiftMix), "Mix" } } },
            { "Chorus", X (w::ext::chorusOn), -1, -1, { { X (w::ext::chorusRate), "Rate" }, { X (w::ext::chorusDepth), "Depth" }, { X (w::ext::chorusMix), "Mix" } } },
            { "Delay", X (w::ext::delayOn), X (w::ext::delayTime), X (w::ext::delayPingPong), { { X (w::ext::delayFeedback), "Feedback" }, { X (w::ext::delayMix), "Mix" } } },
            { "Reverb", X (w::ext::reverbOn), -1, -1, { { X (w::ext::reverbSize), "Size" }, { X (w::ext::reverbDamp), "Damp" }, { X (w::ext::reverbMix), "Mix" } } },
            { "EQ", Y (w::ext2::eqOn), -1, -1, { { Y (w::ext2::eqLow), "Low" }, { Y (w::ext2::eqMidFreq), "Freq" }, { Y (w::ext2::eqMid), "Mid" }, { Y (w::ext2::eqHigh), "High" } } },
            { "Multiband", Y (w::ext2::mbOn), -1, -1, { { Y (w::ext2::mbDepth), "Depth" }, { Y (w::ext2::mbTime), "Time" }, { Y (w::ext2::mbUp), "Up" },
                                                        { Y (w::ext2::mbDown), "Down" }, { Y (w::ext2::mbGain), "Gain" } } },
        } };
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto& f = all[(std::size_t) i];
            const auto o = panel (i > 3 ? 512 : 8, 42 + (i > 3 ? i - 4 : i) * 75, 496, 71);
            const bool on = page.value (f.on) > 0.5;
            square (f.on, o.x + 11, o.y + 13, tr ("On"));
            say (juce::String (i + 1) + ". " + tr (f.name), { o.x + 28, o.y + 10, 118, 18 }, ! on, 12.0f);
            // an effect that is off shows its controls while one of them is driven, or with "Show all controls"
            bool shown = on || showAll() || use.any (f.menu, HelixUse::driven) || use.any (f.toggle, HelixUse::driven);
            for (const auto& [index, name] : f.knobs)
                shown = shown || use.any (index, HelixUse::driven);
            if (! shown)
                continue;
            if (f.menu >= 0)
                menu (f.menu, { o.x + 154, o.y + 12, 88, 20 });
            if (f.toggle >= 0)
                button (f.toggle, tr ("Ping-Pong"), { o.x + 154, o.y + 40, 88, 20 });
            const auto step = std::min (80, 240 / (int) f.knobs.size());
            int x = o.x + 250;
            for (const auto& [index, name] : f.knobs)
            {
                knob (index, tr (name), x, o.y + 1, step, 32);
                x += step;
            }
        }
    }

    // the grid with every source, the notes' own sources to drag, the matrix's two global values
    void modulation()
    {
        const auto o = panel (8, 42, 680, 296);
        place (matrix, { o.x + 10, o.y + 8, 660, 280 });
        const auto m = panel (696, 42, 312, 296);
        say (tr ("MIDI"), { m.x + 12, m.y + 9, 288, 16 }, false, 12.0f);
        say (tr ("Drag onto a knob to modulate it"), { m.x + 12, m.y + 27, 288, 14 });
        const std::pair<int, juce::String> notes[8] { { w::src::velocity, tr ("Velocity") }, { w::src::note, tr ("Note") }, { w::src::pitchBend, tr ("Pitch Bend") },
                                                      { w::src::pressure, tr ("Pressure") }, { w::src::modWheel, tr ("Mod Wheel") }, { w::src::random, tr ("Random") },
                                                      { w::src::notePitchBend, tr ("Note PB") }, { w::src::slide, tr ("Slide") } };
        for (int i = 0; i < 8; ++i)
            pick (dragKey + notes[i].first, Pick::Style::source, notes[i].second, { m.x + 10 + (i % 2) * 148, m.y + 48 + (i / 2) * 27, 144, 23 }).dragSource = notes[i].first;
        say (tr ("Global"), { m.x + 12, m.y + 170, 288, 16 }, false, 12.0f);
        knob (w::timeScale, tr ("Time"), m.x + 12, m.y + 192, 140, 44);
        knob (w::modAmount, tr ("Amount"), m.x + 160, m.y + 192, 140, 44);
    }

    void modulators()
    {
        const auto o = panel (8, 346, 640, 182);
        const std::pair<int, juce::String> names[modulatorCount] { { w::src::amp, tr ("Amp") }, { w::src::env2, tr ("Env 2") }, { w::src::env3, tr ("Env 3") }, { w::src::lfo1, tr ("LFO 1") },
                                                                   { w::src::lfo2, tr ("LFO 2") }, { w::src::chaos1, tr ("Chaos 1") }, { w::src::chaos1 + 1, tr ("Chaos 2") } };
        const auto font = theme::font (10.5f);
        std::array<int, modulatorCount> widths {};
        int needed = 0;
        for (int i = 0; i < modulatorCount; ++i)
            needed += widths[(std::size_t) i] = (int) std::ceil (lynx::textcache::stringWidth (font, names[i].second)) + 24;
        for (int i = 0, x = o.x + 10; i < modulatorCount; ++i) // (the room left over, or missing, shared by all)
        {
            const auto wide = std::max (40, widths[(std::size_t) i] + (620 - needed) / modulatorCount);
            auto& p = pick (dragKey + names[i].first, Pick::Style::source, names[i].second, { x, o.y + 8, wide - 4, 22 });
            p.dragSource = names[i].first;
            p.chosen = view.modulator == i;
            p.lit = i == 0 || use.sources[(std::size_t) names[i].first];
            p.setTooltip (tr ("Drag onto a knob to modulate it"));
            p.onClick = [this, i] { view.modulator = i, refreshAll(); };
            x += wide;
        }
        const juce::Rectangle<int> picture (o.x + 10, o.y + 36, 356, 120), link (o.x + 10, o.y + 162, 150, 16);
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
        const auto x = o.x + 374, wide = 58;
        const std::pair<int, juce::String> stages[4] { { b + w::env::attack, tr ("Attack") }, { b + w::env::decay, tr ("Decay") }, { b + w::env::sustain, tr ("Sustain") },
                                                       { b + w::env::release, tr ("Release") } };
        for (int i = 0; i < 4; ++i)
            knob (stages[i].first, stages[i].second, x + i * 64, o.y + (open ? 32 : 58), 64, open ? 32 : 40);
        if (! open)
            return;
        box (b + w::env::attackSlope, tr ("Slope A"), x, o.y + 100, wide);
        box (b + w::env::decaySlope, tr ("Slope D"), x + 64, o.y + 100, wide);
        box (b + w::env::releaseSlope, tr ("Slope R"), x + 128, o.y + 100, wide);
        say (tr ("Loop"), { x + 192, o.y + 100, wide, 13 }, true, 10.5f, juce::Justification::centred);
        menu (b + w::env::loopMode, { x + 192, o.y + 114, wide, 15 });
        if (k == 0) // (Amp has no levels of its own)
            return;
        box (b + w::env::initial, tr ("Initial"), x, o.y + 131, wide);
        box (b + w::env::peak, tr ("Peak"), x + 64, o.y + 131, wide);
        box (b + w::env::final, tr ("Final"), x + 128, o.y + 131, wide);
    }
    void lfo (int k, juce::Point<int> o, juce::Rectangle<int> picture, juce::Rectangle<int> link)
    {
        place (sourceView, picture);
        const auto b = w::lfoBase (k);
        const auto x = o.x + 376;
        say (tr ("Shape"), { x, o.y + 34, 100, 14 });
        menu (shapeKey + k, [this, k] { return std::make_unique<Menu> (page, [this, k] { return shapeName (k); }, [this, k] (juce::PopupMenu& m) { shapeMenu (m, k); }); },
              { x, o.y + 50, 100, 20 });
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
        wells.push_back (picture); // (its curve: step 3)
        const auto b = w::ext2Base + w::ext2::chaosMode + k * w::ext2::chaosStride;
        say (tr ("Mode"), { o.x + 376, o.y + 42, 130, 14 });
        menu (b, { o.x + 376, o.y + 58, 130, 20 });
        knob (b + 1, tr ("Rate"), o.x + 510, o.y + 42, 60, 44);
        knob (b + 2, tr ("Amount"), o.x + 572, o.y + 42, 60, 44);
    }

    void macros()
    {
        const auto o = panel (656, 346, 352, 182);
        say (tr ("Macros"), { o.x + 12, o.y + 10, 200, 16 }, false, 12.0f);
        const bool eight = more (macrosMore, { o.x + 12, o.y + 162, 60, 16 }, juce::String::fromUTF8 ("5\xe2\x80\x93" "8"));
        for (int j = 0; j < (eight ? w::macroCount : w::plusMacroCount); ++j)
        {
            const auto x = o.x + 8 + (j % 4) * 84, y = o.y + (eight ? 30 + (j / 4) * 66 : 34);
            knob (w::macroIndex (j), juce::String (j + 1), x, y, 84, eight ? 30 : 46);
            auto& handle = pick (dragKey + w::src::macro1 + j, Pick::Style::source, {}, { x + 2, y, 15, 16 });
            handle.dragSource = w::src::macro1 + j;
            handle.setTooltip (tr ("Drag onto a knob to modulate it"));
        }
        if (! eight)
            say (tr ("Drag onto a knob to modulate it"), { o.x + 80, o.y + 162, 260, 16 }, true, 10.0f, juce::Justification::centredRight);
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
               filterKey = -910, typeKey = -905, slopeKey = -900, polyKey = -895, shapeKey = -890, dragKey = -880 };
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
    std::map<int, std::unique_ptr<Ctl>> knobs, boxes;
    std::map<int, std::unique_ptr<Menu>> menus;
    std::map<int, std::unique_ptr<Tab>> squares;
    std::map<int, std::unique_ptr<Pick>> picks;
    std::vector<juce::Component*> placed;
    std::vector<Text> texts;
    std::vector<juce::Rectangle<int>> panels, wells;
    juce::Rectangle<int> sourceArea;
    std::unique_ptr<juce::FileChooser> chooser;
};
