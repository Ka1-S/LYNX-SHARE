// Round 190zz-A (190zv decision O4): Distructor's module bar and peak meters, included inside NativeEffectEditor's class
// body. FL's editor (Distructor_x64.dll's form and handlers, REA in the NOTES of round 190zz-A; LYNX's own drawing):
//  - under each module column a bar ◀ ⚙ ▶: ◀ / ▶ swap the module with the previous / next column's (column 1's ◀ with
//    column 4, column 4's ▶ with column 1), lit only when both columns hold a module; ⚙ opens the module menu ("Remove",
//    which FL confirms first), on an empty column a "+" with "Add": Distortion / Filter / Chorus / Speaker (the first
//    empty column only; the ones after it are dimmed). Each change is one undo step.
//  - five peak meters (the input, then each column's output; L and R) on FL's scale 0…39 dB (height fraction f shows
//    (42^f − 1) / 41), shown with SHOW PEAKMETERS: green bars, amber above −6 dB, red above 0 dB, a held peak line. The
//    effect measures them only while this editor shows them (distructor::PeakView); the timer repaints only the meter
//    strips that moved, nothing once they have fallen.

    static constexpr int dmMeters = lynx::distructor::PeakView::meters;
    std::array<float, 2 * dmMeters> dmShown {}, dmHold {}; // meter fractions (0…~1.09) per meter and side
    std::array<double, 2 * dmMeters> dmHoldMs {};
    double dmFrameMs = 0.0;
    int dmHoverColumn = -1, dmHoverPart = -1;

    bool isDistrMeter (const LayoutItem& item) const
    {
        return kind == EffectKind::distructor && item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "distrmeter") == 0;
    }
    bool isDistrBar (const LayoutItem& item) const
    {
        return kind == EffectKind::distructor && item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "distrbar") == 0;
    }

    // the modules the slot holds (columns 0…n−1; the state's cached view, cheap per paint)
    int dmModules() const
    {
        const auto* fx = current();
        if (fx == nullptr)
            return 0;
        for (int m = 0; m < lynx::distructor::maxModules; ++m)
            if (lynx::distructor::stateControl (fx->state.vec(), lynx::distructor::stateControlIndex (m, 0)).value_or (4) > 3)
                return m;
        return lynx::distructor::maxModules;
    }

    // a bar's three parts (FL: 65 | 66 | 65 of the column's width)
    juce::Rectangle<float> dmPart (juce::Rectangle<float> bar, int part) const
    {
        const auto w = bar.getWidth();
        const auto a = w * 65.0f / 196.0f, b = w * 131.0f / 196.0f;
        return part == 0 ? bar.withWidth (a) : part == 1 ? bar.withLeft (bar.getX() + a).withWidth (b - a) : bar.withLeft (bar.getX() + b);
    }
    int dmPartAt (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto r = rectOf (item);
        for (int part = 0; part < 3; ++part)
            if (dmPart (r, part).contains (p))
                return part;
        return -1;
    }
    // FL's button states (the plug-in's own rule): ◀ / ▶ need a module here and in the neighbour; ⚙ is usable on a
    // module and on the first empty column
    bool dmPartEnabled (int column, int part) const
    {
        const auto n = dmModules();
        const auto has = [n] (int c) { return c >= 0 && c < n; };
        if (part == 1)
            return column <= n;
        return has (column) && has (lynx::distructor::neighbourColumn (column, part == 2));
    }

    void paintDistrBar (juce::Graphics& g, const LayoutItem& item, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        const auto column = item.steps;
        skin::section (g, r, radius::md * s, true, juce::Colours::transparentBlack);
        const auto has = column < dmModules();
        for (int part = 0; part < 3; ++part)
        {
            const auto area = dmPart (r, part);
            const auto on = dmPartEnabled (column, part);
            const auto hot = on && dmHoverColumn == column && dmHoverPart == part;
            // (FL: a usable part is lit, an unusable one barely shows)
            g.setColour (! on ? colour::textDisabled.withAlpha (0.35f) : ! fx.enabled ? colour::textDisabled : hot ? accent : colour::textPrimary.withAlpha (0.85f));
            const auto c = area.getCentre();
            const auto u = juce::jmax (1.0f, s);
            if (part != 1) // ◀ / ▶
            {
                const auto h = 4.0f * s, w = 3.5f * s, dir = part == 0 ? -1.0f : 1.0f;
                juce::Path tri;
                tri.addTriangle (c.x + dir * w, c.y, c.x - dir * w * 0.6f, c.y - h, c.x - dir * w * 0.6f, c.y + h);
                g.fillPath (tri);
            }
            else if (has) // the gear
            {
                const auto ro = 5.5f * s, ri = 3.8f * s;
                juce::Path gear;
                for (int t = 0; t < 8; ++t)
                {
                    juce::Path tooth;
                    tooth.addRectangle (-1.3f * s, -ro, 2.6f * s, ro - ri + 1.0f * s);
                    tooth.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::twoPi * (float) t / 8.0f));
                    gear.addPath (tooth);
                }
                gear.addEllipse (-ri, -ri, 2.0f * ri, 2.0f * ri);
                gear.applyTransform (juce::AffineTransform::translation (c.x, c.y));
                g.fillPath (gear);
                g.setColour (colour::bg1);
                g.fillEllipse (juce::Rectangle<float> (3.0f * s, 3.0f * s).withCentre (c));
            }
            else // "+": add a module
            {
                const auto a = 4.5f * s;
                g.fillRect (juce::Rectangle<float> (2.0f * a, 1.4f * u).withCentre (c));
                g.fillRect (juce::Rectangle<float> (1.4f * u, 2.0f * a).withCentre (c));
            }
        }
    }

    // FL's meter: the scale's places (FL px of a 346-high meter: 0 dB at 47.5, f = 0 at 336.7), its numbers 0…39 (dB
    // under 0) with a line under each and one more at +3 dB, the bars L / R from the bottom
    float dmMeterY (juce::Rectangle<float> r, float fraction) const
    {
        const auto k = r.getHeight() / 346.0f;
        return r.getY() + (336.7f - 289.2f * fraction) * k;
    }
    void paintDistrMeter (juce::Graphics& g, const LayoutItem& item, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        const auto k = juce::jlimit (0, dmMeters - 1, item.steps);
        const auto u = juce::jmax (1.0f, s);
        // the bars (under the scale's text, as FL draws its scale bitmap first and the bars over it, half see-through)
        const auto inner = r.reduced (2.0f * s, 0.0f);
        const auto barW = (inner.getWidth() - 2.0f * s) * 0.5f;
        const auto yZero = dmMeterY (r, 1.0f), ySix = dmMeterY (r, lynx::distructor::meterFraction (0.5012f)), yBottom = dmMeterY (r, 0.0f);
        for (int c = 0; c < 2; ++c)
        {
            // (the shots' synthetic signal: a level per meter, the last module's output above 0 dB)
            static constexpr float demoLevels[2 * dmMeters] = { 0.35f, 0.30f, 0.55f, 0.50f, 0.80f, 0.72f, 1.10f, 0.97f, 0.62f, 0.58f };
            const auto shown = juce::jlimit (0.0f, 1.09f, demoDisplays ? lynx::distructor::meterFraction (demoLevels[2 * k + c]) : dmShown[(std::size_t) (2 * k + c)]);
            const auto x = inner.getX() + (float) c * (barW + 2.0f * s);
            if (shown > 0.002f)
            {
                const auto top = dmMeterY (r, shown);
                const auto bar = juce::Rectangle<float> (x, top, barW, yBottom - top);
                g.setColour (juce::Colour (177, 220, 74).withAlpha (fx.enabled ? 0.78f : 0.35f));
                g.fillRoundedRectangle (bar, 1.5f * s);
                if (top < ySix) // FL: amber above −6 dB, red above 0 dB
                {
                    g.setColour (juce::Colour (240, 196, 77).withAlpha (fx.enabled ? 1.0f : 0.4f));
                    g.fillRect (bar.withBottom (ySix));
                }
                if (top < yZero)
                {
                    g.setColour (juce::Colour (253, 120, 48).withAlpha (fx.enabled ? 1.0f : 0.4f));
                    g.fillRect (bar.withBottom (yZero));
                }
            }
            if (const auto hold = demoDisplays ? juce::jmin (1.09f, shown + 0.03f) : dmHold[(std::size_t) (2 * k + c)]; hold > 0.002f)
            {
                g.setColour (juce::Colour (240, 196, 77).withAlpha (fx.enabled ? 0.63f : 0.3f));
                g.fillRect (juce::Rectangle<float> (x, dmMeterY (r, juce::jmin (1.09f, hold)) - u, barW, 2.0f * u));
            }
        }
        // the scale: a line at +3 dB, then a number with a line under it every 3 dB down to 39
        g.setColour (colour::textDisabled.withAlpha (0.55f));
        const auto lineW = juce::jmin (r.getWidth() - 6.0f * s, 12.0f * s);
        for (int i = -1; i <= 13; ++i)
        {
            const auto y = dmMeterY (r, lynx::distructor::meterFraction (std::pow (10.0f, -3.0f * (float) i / 20.0f)));
            g.setColour (colour::textDisabled.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (lineW, juce::jmax (1.0f, 0.8f * s)).withCentre ({ r.getCentreX(), y }));
            if (i < 0)
                continue;
            g.setColour (i == 0 ? colour::textSecondary : colour::textDisabled);
            g.setFont (font (juce::jmax (6.5f, (i <= 3 ? 9.0f : 7.0f) * s)));
            g.drawText (juce::String (3 * i), juce::Rectangle<float> (r.getX(), y - 11.0f * s, r.getWidth(), 10.0f * s).toNearestInt(),
                        juce::Justification::centredBottom, false);
        }
    }

    // the timer: keep the effect measuring while the meters show, take its peaks, FL's fall; repaint only moved strips
    void dmMetersTick()
    {
        const auto* fx = current();
        if (fx == nullptr || lynx::distructor::stateControl (fx->state.vec(), lynx::distructor::metersControl).value_or (1) == 0)
            return;
        const auto running = runningEffect();
        auto* view = lynx::distructor::peaksOf (running.get());
        const auto now = juce::Time::getMillisecondCounterHiRes();
        const auto elapsed = dmFrameMs > 0.0 ? juce::jlimit (0.0, 250.0, now - dmFrameMs) : 1000.0 / 30.0;
        dmFrameMs = now;
        if (view != nullptr)
            view->want.store (4096, std::memory_order_relaxed); // (blocks: the audio thread counts down; ~ 1 s at 256 frames)
        const auto fall = (float) (elapsed / (1000.0 / 30.0)) / 32.0f; // FL's DecaySpeed 2048 of 65536 per frame
        std::array<bool, dmMeters> moved {};
        for (int m = 0; m < 2 * dmMeters; ++m)
        {
            const auto peak = view != nullptr ? view->peak[(std::size_t) m].exchange (0.0f, std::memory_order_relaxed) : 0.0f;
            const auto f = lynx::distructor::meterFraction (peak);
            auto& shown = dmShown[(std::size_t) m];
            auto& hold = dmHold[(std::size_t) m];
            const auto before = shown, holdBefore = hold;
            shown = f >= shown ? f : juce::jmax (f, shown - fall);
            if (f >= hold)
                hold = f, dmHoldMs[(std::size_t) m] = 2000.0; // (FL's HoldDuration 60 frames)
            else if ((dmHoldMs[(std::size_t) m] -= elapsed) < 0.0)
                hold = juce::jmax (shown, hold - fall);
            if (shown < 0.002f)
                shown = 0.0f;
            if (hold < 0.002f)
                hold = 0.0f;
            moved[(std::size_t) (m / 2)] = moved[(std::size_t) (m / 2)] || std::abs (shown - before) > 1e-4f || std::abs (hold - holdBefore) > 1e-4f;
        }
        for (const auto& item : activeLayout().items)
            if (isDistrMeter (item) && moved[(std::size_t) juce::jlimit (0, dmMeters - 1, item.steps)] && visible (item))
                repaint (rectOf (item).getSmallestIntegerContainer());
    }

    // a click on the bar (true: handled)
    bool distrMouseDown (const juce::MouseEvent& e, const LayoutItem& item)
    {
        if (! isDistrBar (item))
            return false;
        const auto column = item.steps, part = dmPartAt (item, e.position);
        if (part < 0 || ! dmPartEnabled (column, part))
            return true;
        const auto* fx = current();
        if (fx == nullptr)
            return true;
        if (part != 1) // ◀ / ▶: swap with the neighbour (one undo step)
        {
            const auto other = lynx::distructor::neighbourColumn (column, part == 2);
            auto bytes = lynx::distructor::withModulesSwapped (fx->state.vec(), column, other);
            if (bytes == fx->state.vec())
                return true;
            if (usesBar())
                bar.willEdit();
            editSlot ([bytes = std::move (bytes), column, other] (EffectSlot& target) {
                target.state = bytes;
                lynx::distructor::swapColumnParams (target.params.data(), column, other);
            });
            return true;
        }
        dmModuleMenu (column, rectOf (item));
        return true;
    }

    // ⚙: FL's module menu (on a module: Remove; on the first empty column: Add with the four kinds)
    void dmModuleMenu (int column, juce::Rectangle<float> barArea)
    {
        juce::PopupMenu menu;
        const auto has = column < dmModules();
        if (has)
            menu.addItem (1, tr ("Remove"));
        else
        {
            menu.addSectionHeader (tr ("Add"));
            menu.addItem (10, tr ("Distortion"));
            menu.addItem (11, tr ("Filter"));
            menu.addItem (12, tr ("Chorus"));
            menu.addItem (13, tr ("Speaker"));
        }
        const auto target = dmPart (barArea, 1).toNearestInt();
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (target)),
                            [safe = juce::Component::SafePointer<NativeEffectEditor> (this), column] (int chosen) {
                                if (safe == nullptr || chosen <= 0)
                                    return;
                                if (chosen == 1)
                                    safe->dmAskRemove (column);
                                else
                                    safe->dmAdd ((lynx::distructor::ModuleType) (chosen - 10));
                            });
    }

    // FL asks before it removes a module ("Remove module?|Do you really want to remove this module?", Yes / No)
    void dmAskRemove (int column)
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Remove module?"), tr ("Do you really want to remove this module?"),
                                            tr ("Yes"), tr ("No"), this,
                                            juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<NativeEffectEditor> (this), column] (int yes) {
                                                if (safe != nullptr && yes == 1)
                                                    safe->dmRemove (column);
                                            }));
    }

    void dmRemove (int column)
    {
        const auto* fx = current();
        if (fx == nullptr)
            return;
        const auto modules = dmModules();
        auto bytes = lynx::distructor::withModuleRemoved (fx->state.vec(), column);
        if (bytes == fx->state.vec())
            return;
        if (usesBar())
            bar.willEdit();
        editSlot ([bytes = std::move (bytes), column, modules] (EffectSlot& target) {
            target.state = bytes;
            lynx::distructor::removeColumnParams (target.params.data(), column, modules);
        });
    }

    void dmAdd (lynx::distructor::ModuleType type)
    {
        const auto* fx = current();
        if (fx == nullptr)
            return;
        auto bytes = lynx::distructor::withModuleAdded (fx->state.vec(), type);
        if (bytes == fx->state.vec())
            return;
        if (usesBar())
            bar.willEdit();
        editSlot ([bytes = std::move (bytes)] (EffectSlot& target) { target.state = bytes; });
    }

    // the hover: the part under the pointer (lit), FL's hint for the module options
    bool dmMouseMove (const LayoutItem& item, juce::Point<float> p)
    {
        const auto column = isDistrBar (item) ? item.steps : -1;
        const auto part = column >= 0 ? dmPartAt (item, p) : -1;
        if (column == dmHoverColumn && part == dmHoverPart)
            return false;
        juce::Rectangle<int> dirty;
        for (const auto& it : activeLayout().items)
            if (isDistrBar (it) && (it.steps == column || it.steps == dmHoverColumn))
                dirty = dirty.getUnion (rectOf (it).getSmallestIntegerContainer());
        dmHoverColumn = column, dmHoverPart = part;
        if (! dirty.isEmpty())
            repaint (dirty);
        return true;
    }
    juce::String dmHint (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto part = dmPartAt (item, p);
        if (part == 1)
            return item.steps < dmModules() ? tr ("Module options") : tr ("Add a module");
        return part == 0 ? tr ("Move the module left") : part == 2 ? tr ("Move the module right") : juce::String();
    }
