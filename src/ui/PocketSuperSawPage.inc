// Round 190zv-C1 (A-PocketSuperSaw 71aa96): FL Studio Mobile's own SuperSaw page for the Pocket SuperSaw channel, in
// place of the generic knob grid: the tabs OSC / FILTER / LFO / LEVEL / MOD / VOICES / FX with FLM's controls in FLM's
// places and kinds (slim vertical sliders with a growing handle, full rings with the value inside, up / down steppers,
// upright switches, the SUPERSAW / SUPERSYNC pair, the LFO's mode list), drawn by LYNX code in the Pocket editors' look
// (ui/PocketEditors.inc) with FLM's generator yellow. Positions are FL pixels of the module card at 100 %
// (fxcap035_190zv/gui/flshots/ss_*.png, origin = the tab row's top-left at x 717, y 335 of those shots).
//
// Every control edits one of the channel's own parameters through the ModelPanel's (hidden) knob of that parameter, so
// undo, automation, the knob's right-click menu, MIDI links and the modulation rings stay as they were; no new
// parameter and no DSP change. The SUPERSYNC state of OSC (Sync, Pulse Width, the sync envelope, Amount, Flip), the LFO's
// Tmp Sync rate stepper and Poly's drop-down list follow FL's later shots (ss_osc_supersync, ss_lfo_tmpsync, ss_voices_up).

namespace sawpage
{
namespace f = pocketsaw::flm;
constexpr int P (int flmId) noexcept { return flmId - 1; } // LYNX's parameter index of FLM's parameter

class Page final : public juce::Component, public juce::TooltipClient
{
public:
    // the knob of a LYNX parameter index (nullptr: none); the knob's own right-click menu
    using KnobOf = std::function<juce::Slider* (int)>;
    using MenuOf = std::function<void (int, juce::Slider&, juce::Rectangle<int>)>; // (the control's area in the page)

    Page (KnobOf k, MenuOf m) : knobOf (std::move (k)), menuOf (std::move (m))
    {
        build();
        setSize ((int) std::ceil (kW * 1.4f), (int) std::ceil (kH * 1.4f));
    }

    static constexpr float kW = 420.0f, kH = 196.0f, kX0 = 6.0f, kY0 = 4.0f; // the page in FL pixels, the card's origin in it
    static constexpr int tabCount = 7;

    // --- the check's hooks (selftest pocketui190yz "supersaw")
    std::vector<int> heldParams() const
    {
        std::set<int> held;
        for (const auto& e : els)
            if (e.p >= 0) held.insert (e.p);
        return { held.begin(), held.end() };
    }
    // the controls a tab shows in a state (bit 0 = SuperSync on, bit 1 = the LFO in Tmp Sync)
    int controlsOn (int t, int state) const
    {
        int n = 0;
        for (const auto& e : els)
            if (e.tab == t && e.p >= 0 && whenHolds (e, state)) ++n;
        return n;
    }
    void showTab (int t)
    {
        tab = juce::jlimit (0, tabCount - 1, t);
        repaint();
    }
    juce::String shownText (int p) const
    {
        for (const auto& e : els)
            if (e.p == p && e.k != K::slider && e.k != K::toggle) return valueText (e);
        for (const auto& e : els)
            if (e.p == p) return valueText (e);
        return {};
    }
    static juce::StringArray& squeezed()
    {
        static juce::StringArray list;
        return list;
    }

    void resized() override
    {
        sc = juce::jmin ((float) getWidth() / kW, (float) getHeight() / kH);
        ox = ((float) getWidth() - kW * sc) * 0.5f;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (cBack());
        const auto card = rect ({ -2.0f, -2.0f, 412.0f, 186.0f });
        g.setColour (cCard());
        g.fillRect (card);
        g.setColour (cYellow()); // the module's bottom edge, as FLM draws it
        g.fillRect (card.withTop (card.getBottom() - 1.5f * sc));
        paintTabs (g);
        const auto state = stateNow();
        for (int i = 0; i < (int) els.size(); ++i)
            if (els[(std::size_t) i].tab == tab && whenHolds (els[(std::size_t) i], state)) paintEl (g, els[(std::size_t) i], i == dragEl);
    }

    juce::String getTooltip() override
    {
        const auto i = elAt (getMouseXYRelative().toFloat());
        if (i < 0) return {};
        const auto& e = els[(std::size_t) i];
        auto* k = knobOf (e.p);
        if (k == nullptr) return {};
        return k->getName() + ": " + lynx::utf8text::toJuce (pocketsaw::paramText (e.p, value (e.p)));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragEl = -1;
        const auto pos = e.position;
        if (pos.y < y (28.0f) && pos.y > y (-2.0f)) // the tabs
        {
            const auto t = (int) std::floor ((pos.x - x (2.0f)) / (sc * tabW));
            if (t >= 0 && t < tabCount) showTab (t);
            return;
        }
        const auto i = elAt (pos);
        if (i < 0) return;
        const auto& el = els[(std::size_t) i];
        auto* k = knobOf (el.p);
        if (k == nullptr) return;
        if (e.mods.isPopupMenu())
        {
            if (menuOf) menuOf (el.p, *k, hitRect (el).toNearestInt());
            return;
        }
        if (ui::isResetClick (e))
        {
            setValue (el.p, pocketsaw::defaults()[(std::size_t) el.p + 1]);
            return;
        }
        switch (el.k)
        {
            case K::stepper:
            {
                if (el.dropDown)
                {
                    showList (el);
                    return;
                }
                const auto up = pos.y < y (el.y);
                setValue (el.p, stepValue (el, juce::jlimit (0, (int) el.names.size() - 1, stepIndex (el) + (up ? 1 : -1))));
                return;
            }
            case K::toggle: setValue (el.p, on (el) ? 0.0f : 1.0f); return;
            case K::seg: case K::list:
            {
                const auto n = (int) el.names.size();
                const auto at = el.k == K::seg ? (int) ((pos.x - x (el.x)) / (sc * el.w / (float) n)) : (int) ((pos.y - y (el.y)) / (sc * el.h / (float) n));
                setValue (el.p, el.k == K::seg ? (float) juce::jlimit (0, n - 1, at) : listValue (juce::jlimit (0, n - 1, at)));
                return;
            }
            default: break;
        }
        dragEl = i;
        dragFrom = value (el.p);
        dragY = pos.y;
        if (k->onDragStart) k->onDragStart();
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragEl < 0) return;
        const auto& el = els[(std::size_t) dragEl];
        const auto span = el.k == K::slider ? (el.bottom - el.top) * sc : 160.0f * sc;
        const auto fine = e.mods.isShiftDown() || e.mods.isCtrlDown() ? 0.2f : 1.0f;
        setValue (el.p, juce::jlimit (0.0f, 1.0f, dragFrom + (dragY - e.position.y) / juce::jmax (1.0f, span) * fine));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragEl >= 0)
            if (auto* k = knobOf (els[(std::size_t) dragEl].p); k != nullptr && k->onDragEnd) k->onDragEnd();
        dragEl = -1;
        repaint();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const auto i = elAt (e.position);
        if (i < 0 || w.deltaY == 0.0f) return;
        const auto& el = els[(std::size_t) i];
        const auto up = w.deltaY > 0.0f;
        if (el.k == K::slider || el.k == K::ring)
            setValue (el.p, juce::jlimit (0.0f, 1.0f, value (el.p) + (up ? 0.02f : -0.02f)));
        else if (el.k == K::stepper)
            setValue (el.p, stepValue (el, juce::jlimit (0, (int) el.names.size() - 1, stepIndex (el) + (up ? 1 : -1))));
    }

private:
    enum class K { slider, ring, stepper, toggle, seg, list };
    struct El
    {
        K k = K::slider;
        int p = -1;
        int tab = 0;
        int when = 0;                    // 0 always; 1 SuperSaw mode, 2 SuperSync mode; 3 LFO in Hertz / One Shot, 4 in Tmp Sync
        float x = 0, y = 0;              // slider / ring / stepper: the centre's x (ring, stepper: its y); toggle, seg, list: top-left
        float top = 0, bottom = 0;       // slider: the handle's centre at 1 and at 0
        float r = 0, w = 0, h = 0;       // ring radius; toggle / seg / list size
        float capY = 40.0f;              // the caption's centre (toggle: its caption's left x in `w2`)
        const char* caption = nullptr;
        bool bipolar = false, thick = false, capRight = false;
        std::vector<const char*> names;  // stepper / seg / list options (English; tr'd when drawn)
        bool countNames = false;         // stepper: names built from a count (n Voices...): not tr'd as they are
        bool dropDown = false;           // stepper: a click opens the list of its options (FL's Poly, ss_voices_up.png)
    };
    std::vector<El> els;
    KnobOf knobOf;
    MenuOf menuOf;
    int tab = 0, dragEl = -1;
    float dragFrom = 0.0f, dragY = 0.0f, sc = 1.4f, ox = 0.0f;
    static constexpr float tabW = 398.0f / (float) tabCount;

    static juce::Colour cBack() { return juce::Colour (0xff21272b); }
    static juce::Colour cCard() { return juce::Colour (0xff394046); }
    static juce::Colour cTrack() { return juce::Colour (0xff31373b); }
    static juce::Colour cLine() { return juce::Colour (0xff434c51); }
    static juce::Colour cTabBox() { return juce::Colour (0xff434846); }
    static juce::Colour cText() { return juce::Colour (0xffc7ceda); }
    static juce::Colour cYellow() { return juce::Colour (0xfff6e34c); }

    float x (float u) const { return ox + (u + kX0) * sc; }
    float y (float u) const { return (u + kY0) * sc; }
    juce::Rectangle<float> rect (juce::Rectangle<float> u) const { return { x (u.getX()), y (u.getY()), u.getWidth() * sc, u.getHeight() * sc }; }

    float value (int p) const
    {
        if (auto* k = knobOf (p)) return juce::jlimit (0.0f, 1.0f, (float) k->getValue());
        return 0.0f;
    }
    void setValue (int p, float v)
    {
        if (auto* k = knobOf (p)) k->setValue (v, juce::sendNotificationSync);
        repaint();
    }
    int stateNow() const { return (value (P (f::superSync)) != 0.0f ? 1 : 0) | (juce::jlimit (0, 2, (int) (2.0f * value (P (f::lfoMode)))) == 2 ? 2 : 0); }
    static bool whenHolds (const El& e, int state)
    {
        switch (e.when)
        {
            case 1: return (state & 1) == 0;
            case 2: return (state & 1) != 0;
            case 3: return (state & 2) == 0;
            case 4: return (state & 2) != 0;
            default: return true;
        }
    }
    // FLM's steppers show round(v · (n − 1)) (the shot: Number of voices 0.5 -> "5 Voices", Arp range 0.5 -> "3 Oct", while
    // the engine's own law plays ⌊7v + 1⌋ = 4 voices); a step writes the option's value a hair above i / (n − 1), so the
    // engine's ⌊⌋ laws and the shown name agree on it
    int stepIndex (const El& e) const { return juce::jlimit (0, (int) e.names.size() - 1, (int) std::floor (value (e.p) * (float) (e.names.size() - 1) + 0.5f)); }
    static float stepValue (const El& e, int i) { return juce::jmin (1.0f, ((float) i + 1.0e-4f) / (float) std::max<std::size_t> (1, e.names.size() - 1)); }
    static float listValue (int i) { return (float) i * 0.5f; } // the LFO mode: ⌊2v⌋
    bool on (const El& e) const
    {
        const auto v = value (e.p);
        return e.p == P (f::pulseMode) || e.p == P (f::retrigPhases) ? v > 0.5f : v != 0.0f;
    }

    // --- the elements -------------------------------------------------------------------------------------------
    static El slider (int tab, int p, float cx, float capY, float top, float bottom, const char* caption, bool bipolar = false, int when = 0)
    {
        El e; e.k = K::slider; e.tab = tab; e.p = p; e.x = cx; e.capY = capY; e.top = top; e.bottom = bottom; e.caption = caption; e.bipolar = bipolar; e.when = when;
        return e;
    }
    static El ring (int tab, int p, float cx, float cy, float r, const char* caption, bool thick = false, int when = 0)
    {
        El e; e.k = K::ring; e.tab = tab; e.p = p; e.x = cx; e.y = cy; e.r = r; e.caption = caption; e.thick = thick; e.when = when;
        return e;
    }
    static El stepper (int tab, int p, float cx, const char* caption, std::vector<const char*> names, int when = 0, bool counted = false)
    {
        El e; e.k = K::stepper; e.tab = tab; e.p = p; e.x = cx; e.y = 109.2f; e.caption = caption; e.names = std::move (names); e.when = when; e.countNames = counted;
        return e;
    }
    static El toggle (int tab, int p, juce::Rectangle<float> pill, const char* caption, float capX, float capY, int when = 0)
    {
        El e; e.k = K::toggle; e.tab = tab; e.p = p; e.x = pill.getX(); e.y = pill.getY(); e.w = pill.getWidth(); e.h = pill.getHeight();
        e.caption = caption; e.top = capX; e.capY = capY; e.when = when;
        return e;
    }

    void build()
    {
        // OSC (FL: ss_osc.png): Pulse Mode, SUPERSAW / SUPERSYNC, Retrig; seven columns 57.6 px apart
        const float col[] { 31.0f, 88.6f, 146.2f, 203.8f, 261.4f, 319.0f, 376.6f };
        const float oy = 75.8f, ot = 97.5f, ob = 155.8f;
        els.push_back (toggle (0, P (f::pulseMode), { 11.0f, 32.0f, 19.0f, 34.6f }, TR_NOOP ("Pulse Mode"), 43.0f, 48.75f, 1));
        {
            El e; e.k = K::seg; e.tab = 0; e.p = P (f::superSync); e.x = 137.0f; e.y = 33.0f; e.w = 132.0f; e.h = 33.0f;
            e.names = { "SUPERSAW", "SUPERSYNC" };
            els.push_back (e);
        }
        els.push_back (toggle (0, P (f::retrigPhases), { 326.0f, 32.0f, 20.0f, 34.6f }, TR_NOOP ("Retrig"), 358.8f, 48.75f, 1));
        els.push_back (slider (0, P (f::pulseWidth), col[0], oy, ot, ob, TR_NOOP ("Pulse Width"), false, 1));
        els.push_back (slider (0, P (f::subLevel), col[1], oy, ot, ob, TR_NOOP ("Sub Osc"), false, 1));
        els.push_back (stepper (0, P (f::unison), col[2], TR_NOOP ("Unison"), { "Single", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12" }, 1, true));
        els.back().y = 127.1f;
        els.back().capY = oy;
        els.push_back (slider (0, P (f::detune), col[3], oy, ot, ob, TR_NOOP ("Detune"), false, 1));
        els.push_back (slider (0, P (f::unisonPan), col[4], oy, ot, ob, TR_NOOP ("Unison Pan"), false, 1));
        els.push_back (slider (0, P (f::detuneCurve), col[5], oy, ot, ob, TR_NOOP ("Dtn. Spread"), true, 1));
        els.push_back (slider (0, P (f::phasesOffset), col[6], oy, ot, ob, TR_NOOP ("Unison Phase"), false, 1));
        // the SUPERSYNC state (not on FL's default shot: FLM's own captions in the sync oscillator's parameter order)
        els.push_back (toggle (0, P (f::syncKbdDir), { 326.0f, 32.0f, 20.0f, 34.6f }, TR_NOOP ("Flip"), 358.8f, 48.75f, 2));
        els.push_back (slider (0, P (f::sync), col[0], oy, ot, ob, TR_NOOP ("Sync"), false, 2)); // (FL's ss_osc_supersync.png: "Sync")
        els.push_back (slider (0, P (f::syncPulseWidth), col[1], oy, ot, ob, TR_NOOP ("Pulse Width"), false, 2));
        els.push_back (slider (0, P (f::syncAttack), col[2], oy, ot, ob, TR_NOOP ("Attack"), false, 2));
        els.push_back (slider (0, P (f::syncDecay), col[3], oy, ot, ob, TR_NOOP ("Decay"), false, 2));
        els.push_back (slider (0, P (f::syncSustain), col[4], oy, ot, ob, TR_NOOP ("Sustain"), false, 2));
        els.push_back (slider (0, P (f::syncRelease), col[5], oy, ot, ob, TR_NOOP ("Release"), false, 2));
        els.push_back (slider (0, P (f::syncEgAmount), col[6], oy, ot, ob, TR_NOOP ("Amount"), true, 2));

        // FILTER (ss_filter.png): nine sliders 44.9 px apart
        const std::pair<int, const char*> filter[] { { f::cutoff, TR_NOOP ("Cutoff") }, { f::resonance, TR_NOOP ("Resonance") }, { f::filterKbd, TR_NOOP ("Kbd Trk") },
                                                     { f::filterVel, TR_NOOP ("Vel Trk") }, { f::filterAttack, TR_NOOP ("Attack") }, { f::filterDecay, TR_NOOP ("Decay") },
                                                     { f::filterSustain, TR_NOOP ("Sustain") }, { f::filterRelease, TR_NOOP ("Release") }, { f::filterEgAmount, TR_NOOP ("Amount") } };
        for (int i = 0; i < 9; ++i)
            els.push_back (slider (1, P (filter[i].first), 24.25f + 44.9f * (float) i, 40.0f, 60.8f, 155.8f, filter[i].second, filter[i].first == f::filterEgAmount));

        // LFO (ss_lfo.png): the mode list, Rate (a ring; a stepper of beats in Tmp Sync), Shape, Attack, Amount, Destination
        {
            El e; e.k = K::list; e.tab = 2; e.p = P (f::lfoMode); e.x = 2.0f; e.y = 31.7f; e.w = 62.0f; e.h = 135.0f;
            e.names = { TR_NOOP ("Hertz"), TR_NOOP ("One Shot"), TR_NOOP ("Tmp Sync") };
            els.push_back (e);
        }
        els.push_back (ring (2, P (f::lfoRate), 103.0f, 109.6f, 29.0f, TR_NOOP ("Rate"), false, 3));
        els.push_back (stepper (2, P (f::lfoBeat), 103.0f, TR_NOOP ("Rate"),
                                { "1/8", "1/4", "3/4", "1/2", TR_NOOP ("beat"), TR_NOOP ("2 beats"), TR_NOOP ("bar"), TR_NOOP ("2 bars"), TR_NOOP ("4 bars"), TR_NOOP ("8 bars") }, 4));
        els.push_back (stepper (2, P (f::lfoShape), 169.25f, TR_NOOP ("Shape"), { TR_NOOP ("Sine"), TR_NOOP ("Saw"), TR_NOOP ("Square"), TR_NOOP ("Random") }));
        els.push_back (ring (2, P (f::lfoFade), 237.2f, 109.6f, 29.0f, TR_NOOP ("Attack")));
        els.push_back (ring (2, P (f::lfoAmount), 305.1f, 109.6f, 29.0f, TR_NOOP ("Amount")));
        els.push_back (stepper (2, P (f::lfoDest), 371.3f, TR_NOOP ("Destination"),
                                { TR_NOOP ("Cutoff"), TR_NOOP ("Resonance"), TR_NOOP ("Pitch"), TR_NOOP ("Sync"), TR_NOOP ("Pulse Width"), TR_NOOP ("Detune"),
                                  TR_NOOP ("Level"), TR_NOOP ("Pan") }));

        // LEVEL (ss_level.png): Output Level (a big thick ring), Panning, the level envelope
        els.push_back (ring (3, P (f::level), 61.3f, 108.75f, 52.0f, TR_NOOP ("Output Level"), true));
        els.push_back (ring (3, P (f::pan), 170.4f, 108.75f, 43.6f, TR_NOOP ("Panning")));
        const std::pair<int, const char*> env[] { { f::levelAttack, TR_NOOP ("Attack") }, { f::levelDecay, TR_NOOP ("Decay") },
                                                  { f::levelSustain, TR_NOOP ("Sustain") }, { f::levelRelease, TR_NOOP ("Release") } };
        for (int i = 0; i < 4; ++i)
            els.push_back (slider (3, P (env[i].first), 238.8f + 47.65f * (float) i, 40.0f, 60.8f, 155.8f, env[i].second));

        // MOD (ss_mod.png): PW Range (the pitch wheel's range), ModWheel Amount, ModWheel Dest
        els.push_back (stepper (4, P (f::bendRange), 68.8f, TR_NOOP ("PW Range"), { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12" }, 0, true));
        els.push_back (ring (4, P (f::mwAmount), 203.8f, 109.6f, 54.0f, TR_NOOP ("ModWheel Amount")));
        els.push_back (stepper (4, P (f::mwDest), 338.0f, TR_NOOP ("ModWheel Dest"),
                                { TR_NOOP ("Cutoff"), TR_NOOP ("Resonance"), TR_NOOP ("Sync"), TR_NOOP ("Pulse Width"), TR_NOOP ("Detune"), TR_NOOP ("Level"),
                                  TR_NOOP ("Pan"), TR_NOOP ("LFO Amount"), TR_NOOP ("LFO Rate") }));

        // VOICES (ss_voices.png): Poly, Transp, Slide, the three switches, the arpeggiator
        els.push_back (stepper (5, P (f::voices), 27.2f, TR_NOOP ("Poly"), { "1", "2", "3", "4", "5", "6", "7", "8" }, 0, true));
        els.back().dropDown = true; // (a click lists "1 Voice" … "8 Voices", the current one marked)
        els.push_back (ring (5, P (f::transpose), 77.6f, 108.75f, 22.5f, TR_NOOP ("Transp")));
        els.push_back (slider (5, P (f::slideTime), 128.0f, 40.0f, 60.8f, 155.8f, TR_NOOP ("Slide")));
        els.push_back (toggle (5, P (f::slideHeld), { 160.5f, 35.0f, 20.0f, 35.0f }, TR_NOOP ("Legato"), 194.25f, 54.2f));
        els.push_back (toggle (5, P (f::slideStatic), { 160.5f, 80.8f, 20.0f, 35.0f }, TR_NOOP ("Constant"), 194.25f, 99.2f));
        els.push_back (toggle (5, P (f::mono), { 160.5f, 126.7f, 20.0f, 35.0f }, TR_NOOP ("Mono Mode"), 194.25f, 145.0f));
        els.push_back (stepper (5, P (f::arpRate), 279.7f, TR_NOOP ("Arp Rate"), { "1/8", "1/4", "3/8", "1/2", "3/4", TR_NOOP ("beat") }));
        els.push_back (stepper (5, P (f::arpRange), 329.7f, TR_NOOP ("Arp Range"), { "1", "2", "3", "4" }, 0, true));
        els.push_back (stepper (5, P (f::arpMode), 380.0f, TR_NOOP ("Arp Mode"),
                                { TR_NOOP ("Off"), TR_NOOP ("Up"), TR_NOOP ("Down"), TR_NOOP ("Up/Down"), TR_NOOP ("Up/Down 2"), TR_NOOP ("Random") }));

        // FX (ss_fx.png): Distortion, Gain (the output trim, a thick ring), the delay
        els.push_back (ring (6, P (f::distortion), 35.5f, 108.75f, 30.0f, TR_NOOP ("Distortion")));
        els.push_back (ring (6, P (f::trim), 102.6f, 108.75f, 29.0f, TR_NOOP ("Gain"), true));
        els.push_back (stepper (6, P (f::delayTime), 169.25f, TR_NOOP ("Delay Time"), { "1/4", "3/8", "1/2", "3/4", TR_NOOP ("beat") }));
        els.push_back (slider (6, P (f::delayFeedback), 237.2f, 40.0f, 60.8f, 155.8f, TR_NOOP ("Delay Fdbk")));
        els.push_back (slider (6, P (f::delayFilter), 303.8f, 40.0f, 60.8f, 155.8f, TR_NOOP ("Delay Filter"), true));
        els.push_back (ring (6, P (f::delayMix), 371.75f, 108.75f, 30.0f, TR_NOOP ("Delay Mix")));
    }

    // a stepper's / ring's text as FLM's page prints it (the shots: "Single", "5 Voices", "2 St", "3 Oct", "0.03 Hz",
    // "0.0", "100", "0 dB"); the tooltip keeps the engine's own units (pocketsaw::paramText)
    juce::String valueText (const El& e) const
    {
        const auto v = value (e.p);
        if (e.k == K::stepper || e.k == K::seg || e.k == K::list)
        {
            const auto i = e.k == K::stepper ? stepIndex (e) : e.k == K::seg ? (v != 0.0f ? 1 : 0) : juce::jlimit (0, 2, (int) (2.0f * v));
            return optionName (e, i);
        }
        return valueTextOf (e, v);
    }
    // option i's name as the page prints it
    juce::String optionName (const El& e, int i) const
    {
        {
            const juce::String name (e.names[(std::size_t) juce::jlimit (0, (int) e.names.size() - 1, i)]);
            if (! e.countNames) return e.k == K::seg ? name : tr (name);
            switch (e.p + 1)
            {
                case f::unison: return i == 0 ? tr ("Single") : tr ("{0} Voices", { name });
                case f::voices: return i == 0 ? tr ("1 Voice") : tr ("{0} Voices", { name });
                case f::bendRange: return tr ("{0} St", { name });
                case f::arpRange: return tr ("{0} Oct", { name });
                default: return name;
            }
        }
    }
    juce::String valueTextOf (const El& e, float v) const
    {
        if (e.k == K::toggle) return on (e) ? tr ("On") : tr ("Off");
        switch (e.p + 1)
        {
            case f::lfoRate: return lynx::utf8text::toJuce (pocketsaw::paramText (e.p, v));
            case f::pan: case f::lfoAmount: case f::mwAmount: return juce::String ((2.0 * (double) v - 1.0) * 100.0, 1);
            case f::transpose: return juce::String (pocketsaw::transposeSemitones (v));
            case f::trim:
            {
                const auto tenths = (int) (-180.0f * (1.0f - v));
                return tenths == 0 ? juce::String ("0 dB") : juce::String ((double) tenths * 0.1, 1) + " dB";
            }
            default: return juce::String ((int) (v * 100.0f)); // FLM's plain ⌊100v⌋ (Output Level 100, Attack 0, Distortion 0)
        }
    }

    // FL's drop-down of a stepper's options (Poly): the names, the current one ticked
    void showList (const El& el)
    {
        juce::PopupMenu menu;
        const auto now = stepIndex (el);
        for (int i = 0; i < (int) el.names.size(); ++i)
            menu.addItem (i + 1, optionName (el, i), true, i == now);
        juce::Component::SafePointer<Page> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (hitRect (el)).toNearestInt()),
                            [safe, p = el.p, el] (int r) {
                                if (safe != nullptr && r > 0)
                                    safe->setValue (p, stepValue (el, r - 1));
                            });
    }

public:
    // the options a drop-down stepper lists (selftest), empty for the others
    juce::StringArray listOf (int p) const
    {
        juce::StringArray out;
        for (const auto& e : els)
            if (e.p == p && e.k == K::stepper && e.dropDown)
                for (int i = 0; i < (int) e.names.size(); ++i)
                    out.add (optionName (e, i));
        return out;
    }

private:
    // --- hit testing ----------------------------------------------------------------------------------------------
    juce::Rectangle<float> hitRect (const El& e) const
    {
        switch (e.k)
        {
            case K::slider: return rect ({ e.x - 16.0f, e.top - 12.0f, 32.0f, e.bottom - e.top + 24.0f });
            case K::ring: return rect ({ e.x - e.r - 6.0f, e.y - e.r - 6.0f, 2.0f * e.r + 12.0f, 2.0f * e.r + 12.0f });
            case K::stepper: return rect ({ e.x - 26.0f, e.y - 27.0f, 52.0f, 54.0f });
            case K::toggle: return rect ({ e.x - 4.0f, e.y, e.top - e.x + 60.0f, e.h });
            default: return rect ({ e.x, e.y, e.w, e.h });
        }
    }
    int elAt (juce::Point<float> at) const
    {
        const auto state = stateNow();
        for (int i = 0; i < (int) els.size(); ++i)
        {
            const auto& e = els[(std::size_t) i];
            if (e.tab == tab && whenHolds (e, state) && hitRect (e).contains (at)) return i;
        }
        return -1;
    }

    // --- drawing --------------------------------------------------------------------------------------------------
    // a line of text shrunk (down to 60 %) until it fits its room (the Pocket pages' fitLabel; the check lists < 80 %)
    void fit (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, float size, juce::Colour c,
              juce::Justification j = juce::Justification::centred, bool bold = false) const
    {
        auto font = theme::font (size * sc, bold);
        const auto w = juce::GlyphArrangement::getStringWidth (font, t);
        if (w > r.getWidth() && w > 0.0f)
        {
            const auto s = r.getWidth() / w * 0.98f;
            font = theme::font (size * sc * juce::jmax (0.6f, s), bold);
            if (s < 0.8f) squeezed().addIfNotAlreadyThere (t + (s < 0.6f ? "\tCUT\t" : "\tsmall\t") + juce::String (s, 2));
        }
        g.setColour (c);
        g.setFont (font);
        g.drawText (t, r, j, false);
    }
    void caption (juce::Graphics& g, const El& e, float cx, float w) const
    {
        if (e.caption != nullptr) fit (g, rect ({ cx - w * 0.5f, e.capY - 7.0f, w, 14.0f }), tr (e.caption), 9.0f, cYellow(), juce::Justification::centred, true);
    }

    void paintTabs (juce::Graphics& g) const
    {
        static const char* const names[] { TR_NOOP ("OSC"), TR_NOOP ("FILTER"), TR_NOOP ("LFO"), TR_NOOP ("LEVEL"), TR_NOOP ("MOD"), TR_NOOP ("VOICES"), TR_NOOP ("FX") };
        g.setColour (cTabBox());
        g.fillRect (rect ({ 2.0f + tabW * (float) tab, -1.0f, tabW, 28.0f }));
        g.setColour (cLine());
        g.fillRect (rect ({ 2.0f, 27.0f, 398.0f, 2.5f }));
        for (int t = 0; t < tabCount; ++t)
            fit (g, rect ({ 2.0f + tabW * (float) t + 2.0f, 0.0f, tabW - 4.0f, 26.5f }), tr (names[t]), 12.0f, t == tab ? cText() : cYellow(), juce::Justification::centred, true);
        g.setColour (cText());
        g.fillRect (rect ({ 2.0f + tabW * (float) tab, 27.0f, tabW, 2.5f }));
    }

    void paintEl (juce::Graphics& g, const El& e, bool active) const
    {
        const auto yellow = cYellow();
        switch (e.k)
        {
            case K::slider:
            {
                caption (g, e, e.x, 56.0f);
                const auto v = value (e.p);
                const auto cx = x (e.x), top = y (e.top), bottom = y (e.bottom);
                const auto w = 5.0f * sc;
                g.setColour (cTrack());
                g.fillRoundedRectangle (juce::Rectangle<float> (cx - w * 0.5f, top - w * 0.5f, w, bottom - top + w), w * 0.5f);
                const auto hy = bottom - (bottom - top) * v;
                const auto from = e.bipolar ? (top + bottom) * 0.5f : bottom + w * 0.5f;
                g.setColour (yellow);
                g.fillRoundedRectangle (juce::Rectangle<float> (cx - w * 0.5f, juce::jmin (hy, from), w, std::abs (from - hy)), w * 0.5f);
                const auto d = (11.0f + 7.0f * v) * sc; // the handle grows with the value (FL: 11 px at 0, 18 px at 1)
                g.setColour (cTrack());
                g.fillEllipse (juce::Rectangle<float> (d + 7.0f * sc, d + 7.0f * sc).withCentre ({ cx, hy }));
                g.setColour (yellow);
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ cx, hy }));
                if (active)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.35f));
                    g.drawEllipse (juce::Rectangle<float> (d + 5.0f, d + 5.0f).withCentre ({ cx, hy }), 1.2f);
                }
                break;
            }
            case K::ring:
            {
                caption (g, e, e.x, juce::jmax (2.0f * e.r + 20.0f, 66.0f));
                const auto c = juce::Point<float> (x (e.x), y (e.y));
                const auto rad = e.r * sc;
                g.setColour (yellow);
                g.drawEllipse (juce::Rectangle<float> (2.0f * rad, 2.0f * rad).withCentre (c), (e.thick ? 6.5f : 3.0f) * sc);
                // 0 sits 18 degrees right of the bottom, 1 as far left of it, once round clockwise (the shots' dots)
                const auto a = juce::MathConstants<float>::pi * (1.1f + 1.8f * value (e.p));
                const auto dot = c + juce::Point<float> (std::sin (a), -std::cos (a)) * rad;
                const auto d = (e.thick ? 13.5f : e.r < 25.0f ? 10.0f : 12.0f) * sc;
                g.setColour (cCard());
                g.fillEllipse (juce::Rectangle<float> (d + 5.0f * sc, d + 5.0f * sc).withCentre (dot));
                g.setColour (yellow);
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (dot));
                if (active)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.35f));
                    g.drawEllipse (juce::Rectangle<float> (d + 5.0f, d + 5.0f).withCentre (dot), 1.2f);
                }
                fit (g, juce::Rectangle<float> (rad * 1.7f, rad).withCentre (c), valueText (e), e.r < 25.0f ? 12.5f : e.r > 40.0f ? 14.5f : 13.5f, yellow, juce::Justification::centred, true);
                break;
            }
            case K::stepper:
            {
                caption (g, e, e.x, 64.0f);
                const auto cx = x (e.x), cy = y (e.y);
                const auto chevron = [&] (float at, bool up) {
                    const auto w = 7.5f * sc, h = 3.75f * sc;
                    juce::Path p;
                    p.startNewSubPath (cx - w, at + (up ? h : -h));
                    p.lineTo (cx, at + (up ? -h : h));
                    p.lineTo (cx + w, at + (up ? h : -h));
                    g.setColour (yellow);
                    g.strokePath (p, juce::PathStrokeType (2.4f * sc, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
                };
                chevron (cy - 17.5f * sc, true);
                fit (g, juce::Rectangle<float> (60.0f * sc, 14.0f * sc).withCentre ({ cx, cy }), valueText (e), 12.5f, yellow, juce::Justification::centred, true);
                chevron (cy + 15.8f * sc, false);
                break;
            }
            case K::toggle:
            {
                const auto r = rect ({ e.x, e.y, e.w, e.h });
                const auto lit = on (e);
                g.setColour (cTrack());
                g.fillRoundedRectangle (r, r.getWidth() * 0.5f);
                const auto inset = r.getWidth() * 0.5f;
                const auto d = (lit ? 10.0f : 7.5f) * sc;
                g.setColour (lit ? yellow : cLine());
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ r.getCentreX(), lit ? r.getY() + inset : r.getBottom() - inset }));
                const auto big = e.tab == 5; // (the VOICES switches' captions are FLM's bigger ones)
                fit (g, rect ({ e.top, e.capY - 8.0f, big ? 120.0f : 56.0f, 16.0f }), tr (e.caption), big ? 11.0f : 9.0f, yellow, juce::Justification::centredLeft, big);
                break;
            }
            case K::seg:
            {
                const auto n = (int) e.names.size();
                const auto sel = value (e.p) != 0.0f ? 1 : 0;
                for (int i = 0; i < n; ++i)
                {
                    const auto cell = juce::Rectangle<float> (e.x + e.w * (float) i / (float) n, e.y, e.w / (float) n, e.h);
                    fit (g, rect (cell.withTrimmedBottom (6.0f)).reduced (1.0f * sc, 0.0f), e.names[(std::size_t) i], 10.5f, i == sel ? cText() : yellow,
                         juce::Justification::centred, true);
                    g.setColour (i == sel ? cText() : cLine());
                    g.fillRect (rect ({ cell.getX(), e.y + e.h - 2.5f, cell.getWidth(), 2.5f }));
                }
                break;
            }
            case K::list:
            {
                const auto n = (int) e.names.size();
                const auto sel = juce::jlimit (0, n - 1, (int) (2.0f * value (e.p)));
                const auto cellH = e.h / (float) n;
                for (int i = 0; i < n; ++i)
                    fit (g, rect ({ e.x, e.y + cellH * (float) i, e.w - 4.0f, cellH }), tr (e.names[(std::size_t) i]), 11.0f, i == sel ? cText() : yellow,
                         juce::Justification::centred, true);
                g.setColour (cLine()); // the selection bar's lane on the list's right, the chosen cell's part lit
                g.fillRect (rect ({ e.x + e.w + 1.5f, e.y, 3.3f, e.h }));
                g.setColour (cText());
                g.fillRect (rect ({ e.x + e.w + 1.5f, e.y + cellH * (float) sel, 3.3f, cellH }));
                break;
            }
        }
    }
};

// the page on its own values (selftest): knobs 0…1 that hold the channel's 59 values
class CheckHost final : public juce::Component
{
public:
    explicit CheckHost (const std::vector<float>& values)
    {
        for (int i = 0; i < pocketsaw::paramCount; ++i)
        {
            auto k = std::make_unique<juce::Slider>();
            k->setRange (0.0, 1.0, 0.0);
            k->setValue (i < (int) values.size() ? values[(std::size_t) i] : 0.0f, juce::dontSendNotification);
            knobs.push_back (std::move (k));
        }
        page = std::make_unique<Page> ([this] (int p) -> juce::Slider* { return p >= 0 && p < (int) knobs.size() ? knobs[(std::size_t) p].get() : nullptr; },
                                       Page::MenuOf {});
        addAndMakeVisible (*page);
        setSize (page->getWidth(), page->getHeight());
    }
    void resized() override { page->setBounds (getLocalBounds()); }
    std::vector<std::unique_ptr<juce::Slider>> knobs;
    std::unique_ptr<Page> page;
};
} // namespace sawpage
