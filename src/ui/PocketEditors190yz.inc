// Round 190yz (0.1.35, owner decision 4 a): nine more FL Studio Mobile module pages on the Pocket kit (PocketEditors.inc),
// each laid out from FL 2026's shot of "FL Studio Mobile Rack FX" with that module at IL's default preset
// (/mnt/e/lynx-work/flm188i/flshots/<m>_D-w0.png; reference units = the shot's pixels − (10, 40)). The captions are FLM's own
// (its library's strings, REA flm182c dll-strings + flm189h specs); the values print through the engines' own laws.
// Drawn by LYNX code only: no bitmap, font or logo of the original.

// --- Compressor (FLM module 8): seven sliders, the Auto gain switch, the GR / IN / OUT meters ----------------------
class PocketCompressorEditor final : public PocketPanel
{
public:
    PocketCompressorEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketCompressor, d, 138.0f)
    {
        fitCaptions = true;
        els.push_back (fslider (7, 23.5f, 2.0f, 130.0f, TR_NOOP ("Input gain"), true));
        els.push_back (fslider (0, 67.5f, 2.0f, 130.0f, TR_NOOP ("Thresh")));
        els.push_back (fslider (1, 111.5f, 2.0f, 130.0f, TR_NOOP ("Ratio")));
        els.push_back (fslider (2, 156.0f, 2.0f, 130.0f, TR_NOOP ("Attack")));
        els.push_back (fslider (5, 200.0f, 2.0f, 130.0f, TR_NOOP ("Hold")));
        els.push_back (fslider (3, 243.5f, 2.0f, 130.0f, TR_NOOP ("Release")));
        els.push_back (fslider (4, 288.0f, 2.0f, 130.0f, TR_NOOP ("Level")));
        auto autoGain = toggle (6, { 322.5f, 47.5f, 19.0f, 35.0f }, TR_NOOP ("Auto gain"), 0, 9.0f);
        autoGain.valueBelow = true;
        autoGain.size = 123.0f; // the state on the values' line
        autoGain.capW = 54.0f;
        els.push_back (autoGain);
        fillDemo();
    }
    juce::String title() const override { return "Pocket Compressor"; }
    bool usesHistory() const override { return true; }

private:
    Column demoColumn (int i) const override
    {
        const auto beat = std::fmod ((float) i * 0.01f, 0.5f);
        const auto in = -24.0f + 20.0f * std::exp (-beat * 8.0f);
        return { in, in > -20.0f ? -20.0f + (in + 20.0f) * 0.25f : in, 0.0f };
    }
    // the reduction now: the input through Input gain, minus the output without Level and the auto make-up
    float reductionDb() const
    {
        const auto& c = columnBack (0);
        if (c.in < -90.0f || c.out < -119.0f) return 0.0f;
        const auto autoGain = v (6) >= 0.5f;
        const auto makeup = autoGain ? dbOf (pocket::compressorTransfer (v (0), v (1)).makeup) : 0.0f;
        const auto level = 40.0f * v (4) - (autoGain ? 20.0f : 0.0f);
        return juce::jlimit (0.0f, 60.0f, c.in + (40.0f * v (7) - 20.0f) + level + makeup - c.out);
    }
    // a meter's height for a dB value on FLM's evenly spaced, unevenly numbered scale
    static float scaleFrac (float db, const float* marks, int n)
    {
        // marks run from the top (index 0) to the bottom (n − 1)
        if (db >= marks[0]) return 1.0f;
        for (int k = 1; k < n; ++k)
            if (db >= marks[k])
                return 1.0f - ((float) (k - 1) + (marks[k - 1] - db) / (marks[k - 1] - marks[k])) / (float) (n - 1);
        return 0.0f;
    }
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        const auto orange = fx.enabled ? cOrange() : cLine();
        const auto box = px ({ 360.0f, -1.0f, 97.0f, 131.0f });
        g.setColour (cBack().withAlpha (0.55f));
        g.drawRect (box, 1.0f);
        static const float grMarks[] { 0.0f, -3.0f, -6.0f, -10.0f, -14.0f, -20.0f, -29.0f, -43.0f, -60.0f };
        static const float ioMarks[] { 6.0f, 3.0f, 0.0f, -3.0f, -6.0f, -12.0f, -24.0f, -48.0f, -120.0f };
        static const char* const grText[] { "0", "-3", "-6", "-10", "-14", "-20", "-29", "-43", "-60" };
        static const char* const ioText[] { "6", "3", "0", "-3", "-6", "-12", "-24", "-48", "-inf" };
        const auto top = 9.0f, bottom = 111.5f;
        const auto bar = [&] (float x, float frac, bool fromTop) {
            const auto lane = px ({ x, top, 4.0f, bottom - top });
            g.setColour (cDeep());
            g.fillRect (lane.expanded (1.0f * kScale, 1.5f * kScale));
            if (frac <= 0.0f) return;
            g.setColour (orange);
            g.fillRect (fromTop ? lane.withHeight (lane.getHeight() * frac) : lane.withTop (lane.getBottom() - lane.getHeight() * frac));
        };
        const auto scale = [&] (float tickX, const char* const* texts) {
            for (int k = 0; k < 9; ++k)
            {
                const auto y = top + (bottom - top) * (float) k / 8.0f;
                g.setColour (orange);
                g.fillRect (px ({ tickX, y - 0.6f, 4.0f, 1.2f }));
                label (g, px ({ tickX + 4.5f, y - 5.0f, 18.0f, 10.0f }), texts[k], 6.5f, cText(), juce::Justification::centredLeft);
            }
        };
        bar (374.0f, juce::jlimit (0.0f, 1.0f, 1.0f - scaleFrac (-reductionDb(), grMarks, 9)), true);
        scale (380.0f, grText);
        bar (403.0f, scaleFrac (columnBack (0).in, ioMarks, 9), false);
        scale (409.0f, ioText);
        bar (432.0f, scaleFrac (columnBack (0).out, ioMarks, 9), false);
        for (const auto& [x, t] : std::initializer_list<std::pair<float, const char*>> { { 376.0f, "GR" }, { 405.0f, "IN" }, { 434.0f, "OUT" } })
            label (g, px ({ x - 15.0f, 116.0f, 30.0f, 12.0f }), t, 8.5f, orange);
    }
};

// --- Autoduck (FLM module 29): the shape list, five sliders, the duck curve and Shift ----------------------------
class PocketAutoduckEditor final : public PocketPanel
{
public:
    PocketAutoduckEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketAutoduck, d, 114.0f)
    {
        fitCaptions = true;
        std::vector<float> shapes;
        for (int k = 0; k < 6; ++k) shapes.push_back (k == 5 ? 1.0f : ((float) k + 0.01f) / 5.0f); // the engine's ⌊5v⌋
        els.push_back (stepper (6, { -6.0f, 26.0f, 56.0f, 53.0f }, nullptr, shapes));
        els.push_back (fslider (1, 73.0f, 2.0f, 104.5f, TR_NOOP ("Attack")));
        els.push_back (fslider (5, 124.5f, 2.0f, 104.5f, TR_NOOP ("Hold")));
        els.push_back (fslider (0, 176.5f, 2.0f, 104.5f, TR_NOOP ("Ducking")));
        els.push_back (fslider (2, 228.0f, 2.0f, 104.5f, TR_NOOP ("Curve")));
        els.push_back (fslider (3, 280.0f, 2.0f, 104.5f, TR_NOOP ("Time")));
        els.push_back (hslider (4, { 319.0f, 94.0f, 132.0f, 5.0f }, TR_NOOP ("Shift"), 78.0f));
        fillDemo();
    }
    juce::String title() const override { return "Pocket Autoduck"; }

private:
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        // the duck over one beat: the level 1 − Ducking · envelope (the engine's own curve), the next beat's dip at the end
        const auto r = px ({ 317.5f, 4.0f, 133.5f, 59.5f });
        g.setColour (cTrack().darker (0.1f));
        g.fillRect (r);
        g.setColour (cDeep());
        for (int k = 1; k < 4; ++k) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) k / 4.0f), r.getY(), r.getBottom());
        g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
        g.drawRect (r, 1.0f);
        const auto* slot = current();
        if (slot == nullptr) return;
        auto p = slot->params;
        for (int k = 0; k < 7; ++k) p[(std::size_t) k] = v (k);
        const auto inner = r.reduced (2.0f * kScale);
        const auto yOf = [&] (float phase) { return inner.getBottom() - inner.getHeight() * (1.0f - p[0] * pocket::autoduckEnvelope (p, phase)); };
        juce::Path curve;
        const int n = 160;
        for (int k = 0; k <= n; ++k)
        {
            const auto x = (float) k / (float) n;
            const auto px_ = inner.getX() + inner.getWidth() * x;
            if (k == 0) curve.startNewSubPath (px_, yOf (x)); else curve.lineTo (px_, yOf (x));
        }
        curve.lineTo (inner.getRight(), yOf (0.0f));
        g.setColour (fx.enabled ? cOrange() : cLine());
        g.strokePath (curve, juce::PathStrokeType (1.8f * kScale));
    }
};

// the beat lengths of FLM's LFO sync menus (Flanger, Phaser): the menu's own labels ("1 Bar" … "16 Bars")
static juce::String pocketSyncLabel (const juce::String& engineText)
{
    return engineText.replace ("bars", "Bars").replace ("bar", "Bar");
}

// --- Flanger (FLM module 13): LFO Speed (or the synced LFO Rate), LFO Shape, five sliders, three switches --------
class PocketFlangerEditor final : public PocketPanel
{
public:
    PocketFlangerEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketFlanger, d, 150.0f)
    {
        fitCaptions = true;
        std::vector<float> rates, shapes { 0.0f, 0.5f, 1.0f };
        for (int k = 0; k < 13; ++k) rates.push_back (k == 12 ? 1.0f : ((float) k + 0.01f) / 12.0f); // the engine's ⌊12v⌋
        els.push_back (fring (2, 37.5f, 45.0f, 23.0f, TR_NOOP ("LFO Speed"), 9.0f, 70.0f));
        els.push_back (stepper (0, { 7.5f, 0.5f, 60.0f, 68.0f }, TR_NOOP ("LFO Rate"), rates));
        els.push_back (stepper (3, { 7.5f, 71.5f, 60.0f, 68.0f }, TR_NOOP ("LFO Shape"), shapes));
        els.push_back (fslider (4, 105.0f, 2.0f, 141.0f, TR_NOOP ("LFO Amount")));
        els.push_back (fslider (6, 160.0f, 2.0f, 141.0f, TR_NOOP ("Feedback")));
        els.push_back (fslider (5, 215.0f, 2.0f, 141.0f, TR_NOOP ("Delay")));
        els.push_back (fslider (8, 270.0f, 2.0f, 141.0f, TR_NOOP ("Stereo")));
        els.push_back (fslider (9, 325.0f, 2.0f, 141.0f, TR_NOOP ("Mix")));
        els.push_back (toggle (10, { 361.0f, 3.5f, 20.0f, 40.0f }, TR_NOOP ("Inv. Mix"), 1));
        els.push_back (toggle (7, { 361.0f, 51.0f, 20.0f, 40.0f }, TR_NOOP ("Inv. Fdbk"), 1));
        els.push_back (toggle (1, { 361.0f, 99.0f, 20.0f, 40.0f }, TR_NOOP ("Sync"), 1));
        tick();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Flanger"; }

private:
    // FLM shows the LFO Speed knob, or the LFO Rate menu while Sync is on (its slot 81)
    void tick() override
    {
        const auto sync = v (1) >= 0.5f;
        if (els[1].visible != sync || els[0].visible == sync) { els[0].visible = ! sync; els[1].visible = sync; repaint(); }
    }
    juce::String valueText (const El& e) const override { return e.p == 0 ? pocketSyncLabel (text (0)) : PocketPanel::valueText (e); }
};

// --- Phaser (FLM module 14): the synced LFO Rate (or LFO Speed), LFO Shape, Sync, five sliders ------------------
class PocketPhaserEditor final : public PocketPanel
{
public:
    PocketPhaserEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketPhaser, d, 150.0f)
    {
        fitCaptions = true;
        std::vector<float> rates, shapes { 0.0f, 0.5f, 1.0f };
        for (int k = 0; k < 13; ++k) rates.push_back (k == 12 ? 1.0f : ((float) k + 0.01f) / 12.0f);
        els.push_back (stepper (0, { -0.5f, 0.5f, 60.0f, 68.0f }, TR_NOOP ("LFO Rate"), rates));
        els.push_back (fring (6, 29.5f, 45.0f, 23.0f, TR_NOOP ("LFO Speed"), 9.0f, 70.0f));
        els.push_back (stepper (7, { -0.5f, 71.5f, 60.0f, 68.0f }, TR_NOOP ("LFO Shape"), shapes));
        auto sync = toggle (5, { 85.0f, 53.0f, 20.0f, 36.0f }, TR_NOOP ("Sync"), 0, 44.0f);
        sync.valueBelow = true;
        sync.size = 97.5f;
        els.push_back (sync);
        els.push_back (fslider (1, 162.5f, 2.0f, 141.0f, TR_NOOP ("LFO Amount")));
        els.push_back (fslider (2, 229.0f, 2.0f, 141.0f, TR_NOOP ("Feedback")));
        els.push_back (fslider (3, 295.5f, 2.0f, 141.0f, TR_NOOP ("Frequency")));
        els.push_back (fslider (8, 362.0f, 2.0f, 141.0f, TR_NOOP ("Stereo")));
        els.push_back (fslider (4, 428.5f, 2.0f, 141.0f, TR_NOOP ("Mix")));
        tick();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Phaser"; }

private:
    void tick() override
    {
        const auto sync = v (5) >= 0.5f;
        if (els[0].visible != sync || els[1].visible == sync) { els[0].visible = sync; els[1].visible = ! sync; repaint(); }
    }
    juce::String valueText (const El& e) const override { return e.p == 0 ? pocketSyncLabel (text (0)) : PocketPanel::valueText (e); }
};

// --- Spacer (FLM module 34): two inversion lists, four rings, the stereo mode, the input / output phase lines ----
class PocketSpacerEditor final : public PocketPanel
{
public:
    PocketSpacerEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketSpacer, d, 126.0f)
    {
        fitCaptions = true;
        const std::vector<float> four { 0.0f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f }, three { 0.0f, 0.5f, 1.0f };
        els.push_back (textEl ({ -8.0f, 2.0f, 74.0f, 14.0f }, TR_NOOP ("L/R Inversion")));
        els.push_back (stepper (3, { -3.0f, 34.0f, 64.0f, 52.0f }, nullptr, four));
        els.push_back (fring (0, 96.0f, 60.0f, 28.0f, TR_NOOP ("L/R Delay"), 9.0f, 66.0f));
        els.push_back (fring (2, 162.5f, 60.0f, 28.0f, TR_NOOP ("Separation"), 9.0f, 66.0f));
        els.push_back (fring (1, 229.0f, 60.0f, 28.0f, TR_NOOP ("Pan"), 9.0f, 66.0f));
        els.push_back (textEl ({ 259.0f, 2.0f, 74.0f, 14.0f }, TR_NOOP ("M/S Inversion")));
        els.push_back (stepper (5, { 264.0f, 34.0f, 64.0f, 52.0f }, nullptr, four));
        els.push_back (fring (4, 362.5f, 60.0f, 28.0f, TR_NOOP ("M/S Delay"), 9.0f, 66.0f));
        els.push_back (textEl ({ 397.0f, 2.0f, 64.0f, 14.0f }, TR_NOOP ("Mode")));
        els.push_back (stepper (6, { 397.0f, 34.0f, 64.0f, 52.0f }, nullptr, three));
        fillDemo();
    }
    juce::String title() const override { return "Pocket Spacer"; }

private:
    // the lists' own words (FLM's constructor: "Nothing / Left / Right / Both", "Nothing / Mid / Side / Both",
    // "Standard / Output M/S / Input M/S"), at the engine's round(3v) / round(2v)
    juce::String valueText (const El& e) const override
    {
        static const char* const lr[] { TR_NOOP ("Nothing"), TR_NOOP ("Left"), TR_NOOP ("Right"), TR_NOOP ("Both") };
        static const char* const ms[] { TR_NOOP ("Nothing"), TR_NOOP ("Mid"), TR_NOOP ("Side"), TR_NOOP ("Both") };
        static const char* const mode[] { TR_NOOP ("Standard"), TR_NOOP ("Output M/S"), TR_NOOP ("Input M/S") };
        if (e.p == 3) return lr[juce::jlimit (0, 3, (int) std::round (3.0f * v (3)))];
        if (e.p == 5) return ms[juce::jlimit (0, 3, (int) std::round (3.0f * v (5)))];
        if (e.p == 6) return mode[juce::jlimit (0, 2, (int) std::round (2.0f * v (6)))];
        return PocketPanel::valueText (e);
    }
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        // the input / output phase lines: − … + with the mark at the centre (LYNX's tap carries no stereo pair, so the
        // mark rests where FLM's does on silence)
        const auto orange = fx.enabled ? cOrange() : cLine();
        for (const auto& [x0, x1, name] : std::initializer_list<std::tuple<float, float, const char*>> {
                 { 8.0f, 217.5f, TR_NOOP ("input phase") }, { 240.0f, 451.0f, TR_NOOP ("output phase") } })
        {
            const auto lane = px ({ x0, 101.0f, x1 - x0, 3.0f });
            g.setColour (cTrack());
            g.fillRect (lane);
            g.setColour (orange);
            g.fillRect (juce::Rectangle<float> (1.5f * kScale, 5.0f * kScale).withCentre (lane.getCentre()));
            label (g, px ({ x0 - 4.0f, 106.0f, 12.0f, 13.0f }), "-", 8.5f, orange);
            label (g, px ({ x1 - 8.0f, 106.0f, 12.0f, 13.0f }), "+", 8.5f, orange);
            fitLabel (g, px ({ x0 + 20.0f, 106.0f, x1 - x0 - 40.0f, 13.0f }), tr (name), 8.5f, orange);
        }
    }
};

// --- Spreader (FLM module 31): Width, Separation, the stereo field, Low Bypass, Mono ----------------------------
class PocketSpreaderEditor final : public PocketPanel
{
public:
    PocketSpreaderEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketSpreader, d, 150.0f)
    {
        fitCaptions = true;
        els.push_back (fring (0, 48.5f, 45.0f, 23.0f, TR_NOOP ("Width"), 9.0f));
        els.push_back (fring (3, 48.5f, 116.5f, 23.0f, TR_NOOP ("Separation"), 81.0f, 70.0f));
        els.push_back (fring (1, 403.5f, 45.0f, 23.0f, TR_NOOP ("Low Bypass"), 9.0f, 70.0f));
        els.push_back (toggle (2, { 382.0f, 89.5f, 54.0f, 54.0f }, TR_NOOP ("Mono"), 3));
        fillDemo();
    }
    juce::String title() const override { return "Pocket Spreader"; }

private:
    void paintCard (juce::Graphics& g, const EffectSlot&) override
    {
        // the stereo field: a half disc in three rings, the two 45° lines, L and R, the centre mark on the top
        const auto c = juce::Point<float> ((229.0f + kPad) * kScale, headerH + (131.5f + kPad) * kScale);
        const auto R = 109.5f * kScale;
        const auto half = [&] (float rad) {
            juce::Path p;
            p.addCentredArc (c.x, c.y, rad, rad, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            p.closeSubPath();
            return p;
        };
        g.setColour (cTrack());
        g.fillPath (half (R));
        g.setColour (cDeep().withAlpha (0.85f));
        for (const auto rad : { R, R * 2.0f / 3.0f, R / 3.0f })
            g.strokePath (half (rad), juce::PathStrokeType (1.2f * kScale));
        const auto d = R * std::sqrt (0.5f);
        g.drawLine (c.x, c.y, c.x - d, c.y - d, 1.2f * kScale);
        g.drawLine (c.x, c.y, c.x + d, c.y - d, 1.2f * kScale);
        label (g, px ({ 132.5f, 35.0f, 10.0f, 12.0f }), "L", 8.5f, cDeep());
        label (g, px ({ 316.0f, 35.0f, 10.0f, 12.0f }), "R", 8.5f, cDeep());
        g.setColour (cOrange());
        g.fillEllipse (juce::Rectangle<float> (10.0f * kScale, 10.0f * kScale).withCentre ({ c.x, c.y - R - 6.0f * kScale }));
    }
};

// --- Tremolo (FLM module 46): Shape and Rate, the LFO curve between its Max and Min tags, Phase, Stereo, Sync,
// Smooth, Skew and Width
class PocketTremoloEditor final : public PocketPanel
{
public:
    PocketTremoloEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketTremolo, d, 174.0f)
    {
        fitCaptions = true;
        std::vector<float> rates;
        for (int k = 0; k < 10; ++k) rates.push_back (k == 9 ? 1.0f : ((float) k + 0.01f) / 9.0f); // ⌊9v⌋
        els.push_back (fring (7, 42.5f, 49.0f, 25.0f, TR_NOOP ("Shape"), 9.0f));
        els.push_back (fring (0, 42.5f, 137.5f, 25.0f, TR_NOOP ("Rate"), 99.0f));
        els.push_back (stepper (1, { 12.5f, 90.5f, 60.0f, 68.0f }, TR_NOOP ("Rate"), rates));
        els.push_back (fring (4, 416.0f, 49.0f, 25.0f, TR_NOOP ("Phase"), 9.0f));
        els.push_back (fring (5, 416.0f, 137.5f, 25.0f, TR_NOOP ("Stereo"), 99.0f));
        els.push_back (toggle (6, { 91.5f, 136.0f, 35.0f, 17.0f }, TR_NOOP ("Sync"), 2, 125.0f));
        els.push_back (fring (8, 169.0f, 150.0f, 12.0f, TR_NOOP ("Smooth"), 125.0f, 56.0f));
        els.push_back (fring (9, 249.0f, 150.0f, 12.0f, TR_NOOP ("Skew"), 125.0f, 56.0f));
        els.push_back (fring (10, 329.5f, 150.0f, 12.0f, TR_NOOP ("Width"), 125.0f, 56.0f));
        tick();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Tremolo"; }

private:
    std::vector<int> extraParams() const override { return { 2, 3 }; } // the Max / Min tags
    static constexpr int idMax = idPad + 50, idMin = idPad + 51;
    juce::Rectangle<float> box() const { return px ({ 122.5f, 10.0f, 213.5f, 88.0f }); }
    juce::Rectangle<float> tag (bool max) const
    {
        const auto b = box();
        const auto y = b.getBottom() - b.getHeight() * v (max ? 2 : 3);
        return max ? juce::Rectangle<float> (b.getX() - 33.0f * kScale, y - 8.0f * kScale, 31.0f * kScale, 16.0f * kScale)
                   : juce::Rectangle<float> (b.getRight() + 2.0f * kScale, y - 8.0f * kScale, 31.0f * kScale, 16.0f * kScale);
    }
    void tick() override
    {
        const auto sync = v (6) >= 0.5f; // the Rate knob, or the Rate menu while Sync is on
        if (els[2].visible != sync || els[1].visible == sync) { els[1].visible = ! sync; els[2].visible = sync; repaint(); }
    }
    void layoutControls (std::vector<Ctl>& out) const override
    {
        PocketPanel::layoutControls (out);
        out.push_back (custom (tag (true).expanded (2.0f), idMax, -1, hintFor (2)));
        out.push_back (custom (tag (false).expanded (2.0f), idMin, -1, hintFor (3)));
    }
    void customDown (const Ctl& c, const juce::MouseEvent& e) override
    {
        if (c.id != idMax && c.id != idMin) { PocketPanel::customDown (c, e); return; }
        const auto p = c.id == idMax ? 2 : 3;
        if (ui::isResetClick (e)) { set ({ { p, (float) specFor (p).defaultValue } }); return; }
        if (e.mods.isPopupMenu())
        {
            ui::showValueMenu (*this, &engine, specFor (p), v (p), [this, p] (double x) { set ({ { p, (float) x } }); });
            return;
        }
        tagTo (p, e.position.y);
    }
    void customDrag (const Ctl& c, const juce::MouseEvent& e) override
    {
        if (c.id != idMax && c.id != idMin) { PocketPanel::customDrag (c, e); return; }
        const auto p = c.id == idMax ? 2 : 3;
        tagTo (p, e.position.y);
        ui::showValueTip (*this, c.r.toNearestInt(), text (p));
    }
    void tagTo (int p, float y)
    {
        const auto b = box();
        set ({ { p, juce::jlimit (0.0f, 1.0f, (b.getBottom() - y) / b.getHeight()) } });
    }
    // FLM's LFO-F shape 3 (core/PocketFxB.cpp, the same law as the engine's): the triangle skewed by Skew, widened by
    // Width, bent by 16^Shape and blended with its sine by Smooth; the phase offset moves it
    float lfo (float phase) const
    {
        const auto P = (double) (2.0f * v (7) - 1.0f), Sm = (double) (0.998f * v (8) + 0.001f);
        const auto S = (double) (0.998f * v (9) + 0.001f), W = (double) (0.999f - 1.998f * v (10));
        const auto p = std::fmod ((double) phase + (double) v (4) + 1.0, 1.0);
        const auto tri = std::min ((1.0 - p) / (1.0 - S), p / S);
        const auto k = 1.0 / (1.0 - std::abs (W));
        const auto u = std::min (std::max ((2.0 * tri - 1.0) * k - k * W, -1.0), 1.0);
        const auto b = std::pow (std::abs (u), (double) std::pow (16.0f, (float) P));
        const auto x = u >= 0.0 ? b : -b;
        return (float) (std::sin (x * juce::MathConstants<double>::halfPi) * Sm + (1.0 - Sm) * x);
    }
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        const auto orange = fx.enabled ? cOrange() : cLine();
        const auto b = box();
        g.setColour (cTrack().darker (0.1f));
        g.fillRect (b);
        const auto hi = v (2), lo = v (3);
        const auto yOf = [&] (float out) { return b.getBottom() - b.getHeight() * (lo + (hi - lo) * (out + 1.0f) * 0.5f); };
        juce::Path curve;
        const int n = 200;
        for (int k = 0; k <= n; ++k)
        {
            const auto x = b.getX() + b.getWidth() * (float) k / (float) n;
            const auto y = yOf (lfo ((float) k / (float) n));
            if (k == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        }
        g.setColour (orange);
        g.strokePath (curve, juce::PathStrokeType (1.8f * kScale));
        g.fillEllipse (juce::Rectangle<float> (8.0f * kScale, 8.0f * kScale).withCentre ({ b.getX() + 6.0f * kScale, yOf (lfo (6.0f * kScale / b.getWidth())) }));
        // the Max (left) and Min (right) tags, each pointing at its level
        for (const auto max : { true, false })
        {
            const auto t = tag (max);
            juce::Path p;
            p.addRoundedRectangle (t.getX(), t.getY(), t.getWidth(), t.getHeight(), 2.0f * kScale);
            const auto tipX = max ? t.getRight() + 5.0f * kScale : t.getX() - 5.0f * kScale;
            const auto baseX = max ? t.getRight() - 1.0f : t.getX() + 1.0f;
            p.addTriangle (baseX, t.getY(), tipX, t.getCentreY(), baseX, t.getBottom());
            g.setColour (cCard().interpolatedWith (orange, 0.42f));
            g.fillPath (p);
            fitLabel (g, t, tr (max ? TR_NOOP ("Max") : TR_NOOP ("Min")), 9.5f, orange.brighter (0.35f), juce::Justification::centred, true);
        }
    }
};

// --- Wow & Flutter (FLM module 43): the three rates (or their synced menus) and amounts, Sync, the wobble line ----
class PocketWowFlutterEditor final : public PocketPanel
{
public:
    PocketWowFlutterEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketWowFlutter, d, 174.0f)
    {
        fitCaptions = true;
        std::vector<float> rates;
        for (int k = 0; k < 10; ++k) rates.push_back (k == 9 ? 1.0f : ((float) k + 0.01f) / 9.0f); // ⌊9v⌋
        els.push_back (fring (0, 42.5f, 48.5f, 25.0f, TR_NOOP ("Wow Rate"), 9.0f, 80.0f));
        els.push_back (stepper (1, { 12.5f, 0.5f, 60.0f, 68.0f }, TR_NOOP ("Wow Rate"), rates));
        els.push_back (fring (3, 136.0f, 48.5f, 25.0f, TR_NOOP ("Flutter Rate"), 9.0f, 80.0f));
        els.push_back (stepper (4, { 106.0f, 0.5f, 60.0f, 68.0f }, TR_NOOP ("Flutter Rate"), rates));
        els.push_back (fring (7, 416.0f, 48.5f, 25.0f, TR_NOOP ("Random Rate"), 9.0f, 80.0f));
        els.push_back (stepper (8, { 386.0f, 0.5f, 60.0f, 68.0f }, TR_NOOP ("Random Rate"), rates));
        els.push_back (fring (2, 42.5f, 137.5f, 25.0f, TR_NOOP ("Wow Amount"), 99.0f, 80.0f));
        els.push_back (fring (5, 136.0f, 137.5f, 25.0f, TR_NOOP ("Flutter Amount"), 99.0f, 84.0f));
        els.push_back (fring (9, 416.0f, 137.5f, 25.0f, TR_NOOP ("Random Amount"), 99.0f, 84.0f));
        els.push_back (toggle (6, { 257.5f, 30.0f, 35.0f, 20.0f }, TR_NOOP ("Sync"), 2, 9.0f));
        tick();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Wow & Flutter"; }

private:
    void tick() override
    {
        const auto sync = v (6) >= 0.5f; // the rate knobs, or the rate menus while Sync is on
        if (els[1].visible != sync || els[0].visible == sync)
        {
            for (const auto i : { 0, 2, 4 }) els[(std::size_t) i].visible = ! sync;
            for (const auto i : { 1, 3, 5 }) els[(std::size_t) i].visible = sync;
            repaint();
        }
    }
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        // the wobble: Wow's and Flutter's sines over two seconds at their rates and amounts (synced: at 120 BPM), the
        // random drift left out (it is not known ahead)
        const auto b = px ({ 183.0f, 74.0f, 187.0f, 92.0f });
        g.setColour (cTrack().darker (0.1f));
        g.fillRect (b);
        const auto sync = v (6) >= 0.5f;
        static const float beats[] { 0.125f, 0.25f, 0.375f, 0.5f, 0.75f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
        const auto hz = [&] (int rateP, int syncP, float lo, float span) {
            return sync ? 2.0f / beats[juce::jlimit (0, 9, (int) (9.0f * v (syncP)))] : lo + span * v (rateP);
        };
        const auto wowHz = hz (0, 1, 0.1f, 4.9f), flutterHz = hz (3, 4, 5.0f, 15.0f);
        juce::Path line;
        const int n = 240;
        for (int k = 0; k <= n; ++k)
        {
            const auto t = 2.0f * (float) k / (float) n;
            const auto w = v (2) * std::sin (juce::MathConstants<float>::twoPi * wowHz * t)
                           + 0.35f * v (5) * std::sin (juce::MathConstants<float>::twoPi * flutterHz * t);
            const auto x = b.getX() + b.getWidth() * (float) k / (float) n;
            const auto y = b.getCentreY() - b.getHeight() * 0.1f * w;
            if (k == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        g.setColour (fx.enabled ? cOrange() : cLine());
        g.strokePath (line, juce::PathStrokeType (1.5f * kScale));
    }
};

// --- Waveshaper (FLM module 41): SHAPE (the shape list, Stereo Spread, X and Y), AMP (Drive, Auto Gain, Post Gain,
// Mix), EQ (Pre Filter: High Cut, Low Cut; Post EQ: Bass, Treble, Mid Freq, Mid Gain) and LFO (LFO Shape, Rate, Sync,
// X Mod, Y Mod), the X / Y curve on every tab. Round 190zv-C1: AMP, EQ and LFO laid out after FL's shots of those tabs
// (fxcap035_190zv/gui/flshots/wsh_amp, wsh_eq, wsh_lfo, wsh_lfo_sync.png; same reference units as SHAPE's w1.png).
class PocketWaveshaperEditor final : public PocketPanel
{
public:
    PocketWaveshaperEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketWaveshaper, d, 222.0f)
    {
        fitCaptions = true;
        std::vector<float> shapes, lfoShapes { 0.0f, 0.5f, 1.0f }, rates;
        for (int k = 0; k < 7; ++k) shapes.push_back ((float) k / 6.0f); // round(6v)
        for (int k = 0; k < 10; ++k) rates.push_back (k == 9 ? 1.0f : ((float) k + 0.01f) / 9.0f);
        els.push_back (options (T::tabs, kPage, { -4.0f, 0.0f, 468.0f, 22.0f }, "SHAPE|AMP|EQ|LFO", {}));
        // SHAPE (elements 1 … 6; the curve, element 4, shows on every tab as in FL)
        els.push_back (textEl ({ 37.0f, 38.0f, 60.0f, 14.0f }, TR_NOOP ("Shape")));
        els.push_back (stepper (0, { 32.0f, 61.5f, 70.0f, 51.0f }, nullptr, shapes));
        els.push_back (fring (6, 67.0f, 182.0f, 27.0f, TR_NOOP ("Stereo Spread"), 141.0f, 90.0f));
        els.push_back (pad (2, 3, { 139.0f, 36.0f, 180.0f, 180.0f }));
        els.push_back (fslider (2, 355.0f, 38.0f, 213.0f, "X", true));
        els.push_back (fslider (3, 427.0f, 38.0f, 213.0f, "Y", true));
        els[5].valueBelow = els[6].valueBelow = false;
        const auto sw = [] (int p, float x, float top, const char* name, float capY, float stateY) {
            auto e = toggle (p, { x - 10.0f, top, 20.0f, 36.0f }, name, 0, capY);
            e.valueBelow = true;
            e.size = stateY;
            e.capW = 70.0f;
            return e;
        };
        // AMP (7 … 10): Drive over Auto Gain on the left, Post Gain over Mix on the right
        els.push_back (fring (4, 66.5f, 86.0f, 27.0f, TR_NOOP ("Drive"), 45.0f, 90.0f));
        els.push_back (sw (1, 66.5f, 155.0f, TR_NOOP ("Auto Gain"), 139.5f, 206.0f));
        els.push_back (fring (5, 390.5f, 86.0f, 27.0f, TR_NOOP ("Post Gain"), 45.0f, 90.0f));
        els.push_back (fring (7, 390.5f, 182.0f, 27.0f, TR_NOOP ("Mix"), 139.5f, 90.0f));
        // EQ (11 … 18): Pre Filter (High Cut over Low Cut rings), Post EQ (four short centred sliders)
        els.push_back (textEl ({ 21.5f, 41.0f, 90.0f, 14.0f }, TR_NOOP ("Pre Filter"), 11.0f));
        els.push_back (fring (8, 66.5f, 106.0f, 22.0f, TR_NOOP ("High Cut"), 68.5f, 76.0f));
        els.back().size = 7.5f; // (FL prints "20.00 kHz" small in it)
        els.push_back (fring (9, 66.5f, 188.5f, 22.0f, TR_NOOP ("Low Cut"), 152.5f, 76.0f));
        els.push_back (textEl ({ 345.0f, 41.0f, 90.0f, 14.0f }, TR_NOOP ("Post EQ"), 11.0f));
        for (const auto& [p, x, y0, y1, name] : std::initializer_list<std::tuple<int, float, float, float, const char*>> {
                 { 10, 355.0f, 61.5f, 136.0f, TR_NOOP ("Bass") }, { 13, 426.0f, 61.5f, 136.0f, TR_NOOP ("Treble") },
                 { 11, 355.0f, 136.5f, 214.0f, TR_NOOP ("Mid Freq") }, { 12, 426.0f, 136.5f, 214.0f, TR_NOOP ("Mid Gain") } })
        {
            auto e = fslider (p, x, y0, y1, name, true);
            e.valueBelow = false;
            e.capW = 66.0f;
            els.push_back (e);
        }
        // LFO (19 … 25): LFO Shape, Rate (a slider; a stepper of beats while Sync is on), Sync, X Mod, Y Mod
        els.push_back (textEl ({ 21.5f, 38.0f, 90.0f, 14.0f }, TR_NOOP ("LFO Shape")));
        els.push_back (stepper (14, { 31.5f, 64.5f, 70.0f, 51.0f }, nullptr, lfoShapes));
        els.push_back (textEl ({ 0.5f, 127.5f, 60.0f, 14.0f }, TR_NOOP ("Rate")));
        auto free = fslider (17, 30.5f, 141.5f, 214.5f, nullptr);
        free.valueBelow = false;
        els.push_back (free);
        els.push_back (stepper (16, { -4.5f, 154.6f, 70.0f, 48.75f }, nullptr, rates));
        els.push_back (sw (15, 102.5f, 152.5f, TR_NOOP ("Sync"), 134.5f, 206.0f));
        els.push_back (fring (18, 390.5f, 86.0f, 27.0f, TR_NOOP ("X Mod"), 45.0f, 90.0f));
        els.push_back (fring (19, 390.5f, 182.0f, 27.0f, TR_NOOP ("Y Mod"), 139.5f, 90.0f));
        pageChanged();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Waveshaper"; }

private:
    static constexpr int rateSlider = 22, rateSteps = 23;
    int pageOf (int i) const { return i == 4 ? -1 : i <= 6 ? 0 : i <= 10 ? 1 : i <= 18 ? 2 : 3; }
    void pageChanged() override
    {
        const auto sync = v (15) != 0.0f;
        for (int i = 1; i < (int) els.size(); ++i)
            els[(std::size_t) i].visible = (pageOf (i) < 0 || pageOf (i) == page) && ! (i == rateSlider && sync) && ! (i == rateSteps && ! sync);
        repaint();
    }
    void tick() override
    {
        const auto sync = v (15) != 0.0f;
        if (page == 3 && els[rateSteps].visible != sync) pageChanged();
    }
    bool toggleOn (const El& e) const override { return v (e.p) != 0.0f; } // FLM: on = any value but 0
    // FLM's Auto-Gain also sets Post Gain: 0 dB when it turns on, −12 dB when it turns off
    void linkChanges (std::vector<std::pair<int, float>>& changes) const override
    {
        for (const auto& [p, x] : std::vector<std::pair<int, float>> (changes))
            if (p == 1 && (x != 0.0f) != (v (1) != 0.0f))
                changes.push_back ({ 5, x != 0.0f ? 0.5f : 1.0f / 6.0f });
    }
    // the shapes' names in FLM's list (its strings in the class order Soft … CrossFold; the shot shows Smooth at 0)
    juce::String valueText (const El& e) const override
    {
        static const char* const names[] { "Smooth", "Analog", "Moshpit", "Foldback", "Chainsaw", "Rectifuzz", "Cyclone" };
        if (e.p == 0) return names[juce::jlimit (0, 6, (int) std::round (6.0f * v (0)))];
        // the synced rate as FLM's stepper prints it: round(9v) (FL's Sync shot: 0.5 -> "beat"; the engine's ⌊9v⌋ plays 3/4)
        if (e.p == 16) return pocket::waveshaperParamText (16, (float) juce::jlimit (0, 9, (int) std::floor (9.0f * v (16) + 0.5f)) / 9.0f + 1.0e-4f);
        return PocketPanel::valueText (e);
    }
    void paintCard (juce::Graphics& g, const EffectSlot&) override
    {
        const auto strip = px ({ -4.0f, 21.0f, 468.0f, 1.5f });
        g.setColour (cLine());
        g.fillRect (strip);
    }
    void paintPad (juce::Graphics& g, const El& e, juce::Rectangle<float> r, bool on) override
    {
        // the curve's box: a dark 8 × 8 grid, X and Y as two full lines, the shape's curve from −1 to 1 at X / Y
        g.setColour (cTrack().darker (0.2f));
        g.fillRect (r);
        g.setColour (cDeep().withAlpha (0.8f));
        for (int k = 1; k < 8; ++k)
        {
            g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) k / 8.0f), r.getY(), r.getBottom());
            g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) k / 8.0f), r.getX(), r.getRight());
        }
        const auto orange = on ? cOrange() : cLine();
        const auto x = r.getX() + r.getWidth() * v (e.p);
        const auto y = r.getBottom() - r.getHeight() * v (e.py);
        g.setColour (orange);
        g.fillRect (juce::Rectangle<float> (1.5f * kScale, r.getHeight()).withCentre ({ x, r.getCentreY() }));
        g.fillRect (juce::Rectangle<float> (r.getWidth(), 1.5f * kScale).withCentre ({ r.getCentreX(), y }));
        const auto shape = juce::jlimit (0, 6, (int) std::round (6.0f * v (0)));
        juce::Path curve;
        const int n = 160;
        // round 190zy-A: the curve's points depend on the shape and the two knobs only, and each costs waveshaperCurve's
        // 40,000 settling ticks: worked out once per setting (the same values), not at every paint
        if (const auto key = std::make_tuple (shape, v (e.p), v (e.py)); key != curveKey)
        {
            curveKey = key;
            for (int k = 0; k <= n; ++k)
                curveOut[(std::size_t) k] = juce::jlimit (-1.0f, 1.0f, pocket::waveshaperCurve (shape, -1.0f + 2.0f * (float) k / (float) n, v (e.p), v (e.py)));
        }
        for (int k = 0; k <= n; ++k)
        {
            const auto in = -1.0f + 2.0f * (float) k / (float) n;
            const auto out = curveOut[(std::size_t) k];
            const auto cx = r.getX() + r.getWidth() * (in + 1.0f) * 0.5f, cy = r.getBottom() - r.getHeight() * (out + 1.0f) * 0.5f;
            if (k == 0) curve.startNewSubPath (cx, cy); else curve.lineTo (cx, cy);
        }
        g.strokePath (curve, juce::PathStrokeType (1.6f * kScale));
        const auto start = curve.getPointAlongPath (0.0f);
        g.fillEllipse (juce::Rectangle<float> (6.0f * kScale, 6.0f * kScale).withCentre (start));
        g.fillEllipse (juce::Rectangle<float> (6.0f * kScale, 6.0f * kScale).withCentre ({ x, y })); // the X / Y handle
    }
    void padTo (const El& el, juce::Point<float> at) override
    {
        const auto r = px (el.r);
        set ({ { el.p, juce::jlimit (0.0f, 1.0f, (at.x - r.getX()) / r.getWidth()) }, { el.py, juce::jlimit (0.0f, 1.0f, (r.getBottom() - at.y) / r.getHeight()) } });
    }
    std::tuple<int, float, float> curveKey { -1, 0.0f, 0.0f }; // (round 190zy-A: the curve below was worked out for)
    std::array<float, 161> curveOut {};
};

// ================================================================================================================
// Part 2: the modules the parent shot in FL 2026 for this round (/mnt/e/lynx-work/plugrest2035_190yz/flshots/<m>_D-w0.png,
// the same reference units). A tab FL's shot did not open shows its controls in FLM's control style in parameter order,
// with FLM's own captions; those pages are marked "tab page not FL-checked" in the round's NOTES.md.

// a page of tabs: each element belongs to a page (−1: every page); `extraHidden` hides one more on top of it
class PocketPagedPanel : public PocketPanel
{
public:
    using PocketPanel::PocketPanel;

protected:
    std::vector<int> pageOfEl;
    void add (El e, int pg = -1)
    {
        els.push_back (std::move (e));
        pageOfEl.push_back (pg);
    }
    virtual bool extraHidden (int) const { return false; }
    void pageChanged() override
    {
        for (int i = 0; i < (int) els.size(); ++i)
        {
            const auto pg = pageOfEl[(std::size_t) i];
            els[(std::size_t) i].visible = (pg < 0 || pg == page) && ! extraHidden (i);
        }
        repaint();
    }
    void refreshVisibility()
    {
        for (int i = 0; i < (int) els.size(); ++i)
        {
            const auto pg = pageOfEl[(std::size_t) i];
            if (els[(std::size_t) i].visible != ((pg < 0 || pg == page) && ! extraHidden (i)))
            {
                pageChanged();
                return;
            }
        }
    }
    void tick() override { refreshVisibility(); }
    // the tab strip's grey line under the tabs, at the reference's height y
    void tabLine (juce::Graphics& g, float y) const
    {
        g.setColour (cLine());
        g.fillRect (px ({ -4.0f, y, 468.0f, 1.5f }));
    }
    static juce::String baseText (float v) { return juce::String ((int) (100.0f * v)); } // FLM's plain display: ⌊100v⌋
};

// --- Comb Filter (FLM module 48): Tracking, Snap, Octave and Note, Polarity, Asym, Feedback, Smoothing, Mix ----
class PocketCombEditor final : public PocketPagedPanel
{
public:
    PocketCombEditor (AudioEngine& e, int t, int s, bool d) : PocketPagedPanel (e, t, s, EffectKind::pocketComb, d, 126.0f)
    {
        fitCaptions = true;
        add (textEl ({ -4.0f, 2.0f, 71.0f, 14.0f }, TR_NOOP ("Tracking")));
        add (stepper (0, { -0.5f, 44.3f, 64.0f, 49.0f }, nullptr, { 0.0f, 0.5f, 1.0f })); // ⌊2v⌋
        add (toggle (6, { 77.0f, 33.5f, 52.0f, 52.0f }, TR_NOOP ("Snap"), 3));
        add (fslider (9, 168.5f, 2.0f, 116.0f, TR_NOOP ("Octave"), true)); // 3: Manual with Snap (the shot)
        add (fslider (10, 228.5f, 2.0f, 116.0f, TR_NOOP ("Note")));
        add (fslider (1, 198.5f, 2.0f, 116.0f, TR_NOOP ("Pitch")));         // 5: Manual without Snap (not FL-checked)
        add (fslider (4, 198.5f, 2.0f, 116.0f, TR_NOOP ("Offset"), true)); // 6: the tracking modes (not FL-checked)
        add (textEl ({ 259.0f, 2.0f, 60.0f, 14.0f }, TR_NOOP ("Polarity")));
        add (stepper (7, { 257.0f, 44.3f, 64.0f, 49.0f }, nullptr, { 0.0f, 0.34f, 0.67f, 1.0f })); // ⌊3v⌋
        add (fring (8, 355.0f, 38.5f, 17.0f, TR_NOOP ("Asym"), 9.0f, 64.0f));
        add (fring (2, 426.5f, 38.5f, 17.0f, TR_NOOP ("Feedback"), 9.0f, 64.0f));
        add (fring (5, 355.0f, 98.0f, 17.0f, TR_NOOP ("Smoothing"), 68.5f, 64.0f));
        add (fring (3, 426.5f, 98.0f, 17.0f, TR_NOOP ("Mix"), 68.5f, 64.0f));
        pageChanged();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Comb Filter"; }

private:
    bool extraHidden (int i) const override
    {
        const auto manual = pocket::combMode (v (0)) == 0, snap = v (6) != 0.0f;
        if (i == 3 || i == 4) return ! (manual && snap);
        if (i == 5) return ! (manual && ! snap);
        if (i == 6) return manual;
        return false;
    }
    bool toggleOn (const El& e) const override { return v (e.p) != 0.0f; }
};

// --- Graphic EQ (FLM module 7): eight bands, 80 Hz … 12 kHz ------------------------------------------------------
class PocketGraphicEqEditor final : public PocketPanel
{
public:
    PocketGraphicEqEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketGraphicEq, d, 198.0f)
    {
        fitCaptions = true;
        const float xs[] { 25.0f, 82.5f, 141.0f, 200.0f, 258.0f, 316.5f, 375.0f, 433.0f };
        for (int k = 0; k < 8; ++k)
        {
            auto band = fslider (k, xs[k], 2.0f, 189.5f, effectInfo (EffectKind::pocketGraphicEq).params[(std::size_t) k].name, true);
            band.valueBelow = false;
            band.grow = false;
            els.push_back (band);
        }
        fillDemo();
    }
    juce::String title() const override { return "Pocket Graphic EQ"; }
};

// --- Multiband Compressor (FLM module 26): Master (solo, crossovers, widths, Dry Mix, Gain, Full / Safe, the level
// scale), Low, Mid and High
class PocketMultibandEditor final : public PocketPagedPanel
{
public:
    PocketMultibandEditor (AudioEngine& e, int t, int s, bool d) : PocketPagedPanel (e, t, s, EffectKind::pocketMultiband, d, 174.0f)
    {
        fitCaptions = true;
        add (options (T::tabs, kPage, { -4.0f, 0.0f, 464.0f, 27.0f }, TR_NOOP ("Master") "|" TR_NOOP ("Low") "|" TR_NOOP ("Mid") "|" TR_NOOP ("High"), {}));
        auto solo = options (T::list, 3, { -4.0f, 31.0f, 51.0f, 116.0f }, TR_NOOP ("All") "|" TR_NOOP ("Low") "|" TR_NOOP ("Mid") "|" TR_NOOP ("High"),
                             { 0.0f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f });
        solo.capW = 56.0f;
        add (solo, 0);
        add (fslider (1, 82.5f, 32.0f, 147.0f, TR_NOOP ("Low Freq")), 0);
        add (fslider (2, 141.0f, 32.0f, 147.0f, TR_NOOP ("High Freq")), 0);
        for (const auto& [p, x, name] : std::initializer_list<std::tuple<int, float, const char*>> {
                 { 26, 200.0f, TR_NOOP ("Low Width") }, { 27, 258.0f, TR_NOOP ("Mid Width") }, { 28, 316.5f, TR_NOOP ("High Width") } })
        {
            // (round 190zv-C1, FL's m0.png) a short track centred on the knob's middle: the caption on its own, the
            // handle from y 64 to 109; the Full / Safe switch sits under them
            add (textEl ({ x - 27.0f, 32.0f, 54.0f, 14.0f }, name), 0);
            auto w = fslider (p, x, 51.0f, 120.0f, nullptr, true);
            w.valueBelow = false;
            add (w, 0);
        }
        add (fslider (4, 375.0f, 32.0f, 147.0f, TR_NOOP ("Dry Mix")), 0);
        add (fslider (0, 433.0f, 32.0f, 147.0f, TR_NOOP ("Gain"), true), 0);
        auto mode = options (T::tabs, 29, { 171.0f, 122.0f, 174.0f, 27.0f }, TR_NOOP ("Full") "|" TR_NOOP ("Safe"), { 0.0f, 1.0f });
        mode.wideBar = true; // (round 190zv-C1: FL's bar spans the chosen mode's half, on a grey lane under both)
        add (mode, 0);
        // Low, Mid, High (round 190zv-C1, after FL's mbc_low / mbc_mid / mbc_high.png): Input Gain over Thres, Attack and
        // Release with their values, the band's display, Ratio over Gain, the On / Bps / Mute list and Solo
        for (int b = 0; b < 3; ++b)
        {
            const auto base = 5 + 7 * b;
            add (fring (base, 25.0f, 69.0f, 17.0f, TR_NOOP ("Input Gain"), 39.0f, 56.0f), b + 1);
            add (fring (base + 1, 25.0f, 129.0f, 17.0f, TR_NOOP ("Thres"), 99.0f, 56.0f), b + 1);
            add (fslider (base + 3, 82.5f, 32.0f, 147.0f, TR_NOOP ("Attack")), b + 1);
            add (fslider (base + 4, 141.0f, 32.0f, 147.0f, TR_NOOP ("Release")), b + 1);
            auto ratio = fring (base + 2, 375.0f, 69.0f, 17.0f, TR_NOOP ("Ratio"), 39.0f, 56.0f);
            ratio.size = 11.5f; // (FL prints the ratio big: "1.0")
            add (ratio, b + 1);
            add (fring (base + 5, 375.0f, 129.0f, 17.0f, TR_NOOP ("Gain"), 99.0f, 56.0f), b + 1);
            auto state = options (T::list, base + 6, { 410.0f, 31.0f, 52.0f, 69.0f }, TR_NOOP ("On") "|" TR_NOOP ("Bps") "|" TR_NOOP ("Mute"),
                                  { 0.0f, 0.5f, 1.0f });
            state.capW = -4.5f; // (the selection bar on the list's left)
            add (state, b + 1);
            // Solo: a round button; on = this band soloed (the Solo parameter's value of the band), off = All
            auto solo = toggle (3, { 415.0f, 108.0f, 35.0f, 35.0f }, TR_NOOP ("Solo"), 4);
            solo.values = { 0.0f, (float) (b + 1) / 3.0f };
            add (solo, b + 1);
        }
        pageChanged();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Multiband Compressor"; }
    bool usesHistory() const override { return true; }

private:
    bool toggleOn (const El& e) const override
    {
        if (e.p == 3 && e.values.size() == 2) return pocket::multibandSolo (v (3)) == pocket::multibandSolo (e.values[1]);
        return PocketPagedPanel::toggleOn (e);
    }
    int shownOption (const El& e) const override
    {
        if (e.p == 3) return pocket::multibandSolo (v (3));
        if (e.p >= 5 && e.p < 26) return juce::jlimit (0, 2, (int) (2.0f * v (e.p)));
        if (e.p == 29) return (int) (v (29) + 0.5f);
        return PocketPagedPanel::shownOption (e);
    }
    Column demoColumn (int i) const override
    {
        const auto beat = std::fmod ((float) i * 0.01f, 0.5f);
        const auto out = -18.0f + 12.0f * std::exp (-beat * 6.0f);
        return { out, out, 0.0f };
    }
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        tabLine (g, 27.5f);
        if (page != 0)
        {
            // a band's display (round 190zv-C1, FL's band tabs): a dark box with a middle line, the band's 0 dB line in
            // white and its gain-reduction trace in orange under it (FL's idle shot: both on the 0 dB line; the trace while
            // audio plays is not FL-checked)
            const auto box = px ({ 170.5f, 42.5f, 174.5f, 106.5f });
            g.setColour (cTrack());
            g.fillRect (box);
            g.setColour (juce::Colour (0xff40464b));
            g.fillRect (box.getX(), box.getCentreY(), box.getWidth(), 1.0f);
            g.fillRect (box.getX(), box.getBottom() - 1.0f, box.getWidth(), 1.0f);
            const auto top = box.getY() + 9.0f * kScale;
            g.setColour (cText());
            g.fillRect (box.getX(), top - 1.0f, box.getWidth(), 1.0f);
            juce::Path trace;
            const int n = 120;
            for (int k = 0; k < n; ++k)
            {
                const auto gr = juce::jlimit (0.0f, 24.0f, columnBack (n - 1 - k).gr);
                const auto x = box.getX() + box.getWidth() * (float) k / (float) (n - 1);
                const auto y = top + (box.getBottom() - 2.0f - top) * gr / 24.0f;
                if (k == 0) trace.startNewSubPath (x, y); else trace.lineTo (x, y);
            }
            g.setColour (fx.enabled ? cOrange() : cLine());
            g.strokePath (trace, juce::PathStrokeType (1.2f * kScale));
        }
        // the level scale under the page (FLM's marks; FL shows it on every tab), the output level along it
        static const std::pair<float, float> marks[] { { -60.0f, 20.0f }, { -50.0f, 82.5f }, { -40.0f, 146.0f }, { -30.0f, 210.0f },
                                                       { -20.0f, 273.0f }, { -10.0f, 336.5f }, { -5.0f, 369.0f }, { 0.0f, 400.0f },
                                                       { 3.0f, 419.0f }, { 6.0f, 438.5f } };
        for (const auto& [db, x] : marks)
            label (g, px ({ x - 15.0f, 164.0f, 30.0f, 12.0f }), db <= -60.0f ? juce::String ("-inf.") : juce::String ((int) db), 8.0f, cText());
        const auto level = columnBack (0).out;
        if (level <= -60.0f) return;
        auto x = marks[0].second;
        for (int k = 1; k < 10; ++k)
            if (level <= marks[k].first)
            {
                x = marks[k - 1].second + (marks[k].second - marks[k - 1].second) * (level - marks[k - 1].first) / (marks[k].first - marks[k - 1].first);
                break;
            }
            else
                x = marks[k].second;
        g.setColour ((fx.enabled ? cOrange() : cLine()).withAlpha (0.85f));
        g.fillRect (px ({ marks[0].second, 160.0f, x - marks[0].second, 2.5f }));
    }
};

// --- Tape Stop (FLM module 47): the Start Time and Stop Time reels with their arcs, Sync, Play, Warp -----------------
class PocketTapeStopEditor final : public PocketPanel
{
public:
    PocketTapeStopEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketTapeStop, d, 159.0f)
    {
        fitCaptions = true;
        els.push_back (toggle (6, { 211.5f, 6.0f, 35.0f, 19.0f }, TR_NOOP ("Sync"), 2, 41.0f));
        els.push_back (hslider (5, { 187.5f, 122.5f, 82.5f, 5.0f }, TR_NOOP ("Warp"), 145.0f));
        fillDemo();
    }
    juce::String title() const override { return "Pocket Tape Stop"; }

private:
    std::vector<int> extraParams() const override { return { 0, 1, 2, 3, 4 }; } // the reels' times (free, synced) and Play
    static constexpr int idStart = idPad + 60, idStop = idPad + 61, idPlay = idPad + 62;
    static constexpr float arcR = 67.0f, reelR = 54.0f, span = 92.0f;
    bool sync() const { return v (6) > 0.5f; }
    int paramOf (bool start) const { return start ? (sync() ? 3 : 1) : (sync() ? 2 : 0); }
    juce::Point<float> centre (bool start) const { return { ((start ? 97.5f : 360.0f) + kPad) * kScale, headerH + (76.0f + kPad) * kScale }; }
    // the arc's angle (radians, clockwise from 12 o'clock): Start rises up the left side, Stop up the right side
    static float angle (bool start, float x)
    {
        const auto deg = start ? 225.0f + span * x : 135.0f - span * x;
        return juce::degreesToRadians (deg);
    }
    void layoutControls (std::vector<Ctl>& out) const override
    {
        PocketPanel::layoutControls (out);
        for (const auto start : { true, false })
            out.push_back (custom (juce::Rectangle<float> (2.0f * (arcR + 8.0f) * kScale, 2.0f * (arcR + 8.0f) * kScale).withCentre (centre (start)),
                                   start ? idStart : idStop, -1, hintFor (paramOf (start))));
        out.push_back (custom (px ({ 216.0f, 60.0f, 30.0f, 30.0f }), idPlay, -1, hintFor (4)));
    }
    void customDown (const Ctl& c, const juce::MouseEvent& e) override
    {
        if (c.id == idPlay) { set ({ { 4, v (4) > 0.5f ? 0.0f : 1.0f } }); return; }
        if (c.id != idStart && c.id != idStop) { PocketPanel::customDown (c, e); return; }
        const auto p = paramOf (c.id == idStart);
        if (ui::isResetClick (e)) { set ({ { p, (float) specFor (p).defaultValue } }); return; }
        if (e.mods.isPopupMenu())
        {
            ui::showValueMenu (*this, &engine, specFor (p), v (p), [this, p] (double x) { set ({ { p, (float) x } }); });
            return;
        }
        reelDrag = p;
        valueDrag.begin (e, v (p));
    }
    void customDrag (const Ctl& c, const juce::MouseEvent& e) override
    {
        if (c.id != idStart && c.id != idStop) { PocketPanel::customDrag (c, e); return; }
        if (reelDrag < 0) return;
        const auto spec = specFor (reelDrag);
        set ({ { reelDrag, (float) valueDrag.update (e, spec) } });
        ui::showValueTip (*this, c.r.toNearestInt(), spec.text (v (reelDrag)));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        reelDrag = -1;
        PocketPanel::mouseUp (e);
    }
    int reelDrag = -1;
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        const auto orange = fx.enabled ? cOrange() : cOrange().withSaturation (0.15f).withMultipliedBrightness (0.7f);
        for (const auto start : { true, false })
        {
            const auto c = centre (start);
            const auto p = paramOf (start);
            // the arc: its dark lane, the orange part from its low end to the value, the handle
            const auto a0 = angle (start, 0.0f), a1 = angle (start, 1.0f), a = angle (start, juce::jlimit (0.0f, 1.0f, v (p)));
            const auto ar = arcR * kScale;
            juce::Path lane, lit;
            lane.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
            lit.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0 + (start ? -0.08f : 0.08f), a, true);
            g.setColour (cTrack());
            g.strokePath (lane, juce::PathStrokeType (4.5f * kScale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (orange);
            g.strokePath (lit, juce::PathStrokeType (4.5f * kScale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const auto h = c + juce::Point<float> (std::sin (a), -std::cos (a)) * ar;
            g.setColour (cCard().darker (0.35f));
            g.fillEllipse (juce::Rectangle<float> (18.0f * kScale, 18.0f * kScale).withCentre (h));
            g.setColour (orange);
            g.fillEllipse (juce::Rectangle<float> (14.0f * kScale, 14.0f * kScale).withCentre (h));
            // the reel: an orange disc, three windows, the hub with the time
            const auto rr = reelR * kScale;
            juce::Path reel;
            reel.addEllipse (juce::Rectangle<float> (2.0f * rr, 2.0f * rr).withCentre (c));
            reel.setUsingNonZeroWinding (false);
            for (const auto mid : { -60.0f, 60.0f, 180.0f })
            {
                juce::Path w;
                w.addPieSegment (juce::Rectangle<float> (2.0f * rr * 0.86f, 2.0f * rr * 0.86f).withCentre (c), juce::degreesToRadians (mid - 36.0f),
                                 juce::degreesToRadians (mid + 36.0f), 0.53f);
                reel.addPath (w);
            }
            g.setColour (orange);
            g.fillPath (reel);
            // the hub: a dark disc in an orange rim, with the three sprocket dots on the spokes
            const auto hub = rr * 0.42f;
            g.setColour (cCard());
            g.fillEllipse (juce::Rectangle<float> (2.0f * hub, 2.0f * hub).withCentre (c));
            g.setColour (orange);
            g.drawEllipse (juce::Rectangle<float> (2.0f * hub, 2.0f * hub).withCentre (c), 1.6f * kScale);
            for (const auto deg : { 0.0f, 120.0f, 240.0f })
            {
                const auto ang = juce::degreesToRadians (deg);
                const auto dot = c + juce::Point<float> (std::sin (ang), -std::cos (ang)) * hub;
                g.fillEllipse (juce::Rectangle<float> (5.0f * kScale, 5.0f * kScale).withCentre (dot));
            }
            fitLabel (g, juce::Rectangle<float> (hub * 1.7f, hub * 0.8f).withCentre (c), text (p), 10.5f, orange);
            fitLabel (g, px ({ (start ? 97.5f : 360.0f) - 50.0f, 138.0f, 100.0f, 14.0f }), tr (start ? TR_NOOP ("Start Time") : TR_NOOP ("Stop Time")), 10.0f,
                      orange);
        }
        // Play: the triangle, lit while the tape runs, an outline while it is stopped
        const auto pr = px ({ 220.0f, 64.0f, 22.0f, 22.0f });
        juce::Path tri;
        tri.addTriangle (pr.getX(), pr.getY(), pr.getRight(), pr.getCentreY(), pr.getX(), pr.getBottom());
        g.setColour (orange);
        if (v (4) > 0.5f) g.fillPath (tri);
        else g.strokePath (tri, juce::PathStrokeType (2.0f * kScale, juce::PathStrokeType::mitered));
        // Warp's speed curve over the slider (the engine's (B^u − 1) / (B − 1))
        const auto box = px ({ 205.0f, 99.0f, 47.0f, 14.0f });
        const auto base = pocket::tapeStopBase (v (5));
        juce::Path curve;
        for (int k = 0; k <= 24; ++k)
        {
            const auto u = (float) k / 24.0f;
            const auto x = box.getX() + box.getWidth() * u, y = box.getBottom() - box.getHeight() * pocket::tapeStopSpeed (base, u);
            if (k == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        }
        g.strokePath (curve, juce::PathStrokeType (2.6f * kScale));
    }
};

// --- Equalizer (FLM module 3, FL's "Param EQ"): BAND 1 … 4, the band display, Gain, Frequency, Bandwidth, Channel,
// the band's kind
class PocketEqEditor final : public PocketPagedPanel
{
public:
    PocketEqEditor (AudioEngine& e, int t, int s, bool d) : PocketPagedPanel (e, t, s, EffectKind::pocketEq, d, 198.0f)
    {
        fitCaptions = true;
        add (options (T::tabs, kPage, { -4.0f, 0.0f, 464.0f, 27.0f }, TR_NOOP ("BAND 1") "|" TR_NOOP ("BAND 2") "|" TR_NOOP ("BAND 3") "|" TR_NOOP ("BAND 4"), {}));
        add (fring (0, 42.5f, 152.0f, 31.0f, TR_NOOP ("Gain"), 105.0f, 76.0f));
        add (fring (1, 136.0f, 152.0f, 31.0f, TR_NOOP ("Frequency"), 105.0f, 76.0f));
        add (fring (2, 229.5f, 152.0f, 31.0f, TR_NOOP ("Bandwidth"), 105.0f, 76.0f));
        add (textEl ({ 292.5f, 97.0f, 60.0f, 14.0f }, TR_NOOP ("Channel")));
        add (stepper (16, { 290.5f, 128.0f, 64.0f, 48.0f }, nullptr, { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })); // ⌊4v⌋
        auto kind = options (T::list, 3, { 377.0f, 94.0f, 86.0f, 98.0f }, TR_NOOP ("LowShelf") "|" TR_NOOP ("Peak") "|" TR_NOOP ("HiShelf"), { 0.0f, 0.51f, 1.0f });
        kind.capW = -6.0f;
        add (kind);
        pageChanged();
        fillDemo();
    }
    juce::String title() const override { return "Pocket EQ"; }

private:
    static constexpr int idDisplay = idPad + 70;
    void pageChanged() override
    {
        // the band's own parameters behind the same controls
        els[1].p = 4 * page;
        els[2].p = 4 * page + 1;
        els[3].p = 4 * page + 2;
        els[5].p = 16 + page;
        els[6].p = 4 * page + 3;
        PocketPagedPanel::pageChanged();
    }
    int shownOption (const El& e) const override
    {
        if (e.t == T::list) return pocket::eqKind (v (e.p));
        return PocketPagedPanel::shownOption (e);
    }
    juce::String valueText (const El& e) const override
    {
        // FLM's channel list (its strings "Both", "Left", "Right", "Opp. L", "Opp. R" at the engine's ⌊4v⌋) and its
        // plain Bandwidth number
        static const char* const channel[] { TR_NOOP ("Both"), TR_NOOP ("Left"), TR_NOOP ("Right"), TR_NOOP ("Opp. L"), TR_NOOP ("Opp. R") };
        if (e.p >= 16) return channel[juce::jlimit (0, 4, pocket::eqChannelMode (v (e.p)))];
        if (e.p % 4 == 2) return baseText (v (e.p));
        return PocketPagedPanel::valueText (e);
    }
    juce::Rectangle<float> display() const { return px ({ -4.0f, 30.0f, 468.0f, 64.0f }); }
    void layoutControls (std::vector<Ctl>& out) const override
    {
        PocketPagedPanel::layoutControls (out);
        out.insert (out.begin(), custom (display(), idDisplay, -1, hintFor (4 * page + 1)));
    }
    void customDown (const Ctl& c, const juce::MouseEvent& e) override
    {
        if (c.id != idDisplay) { PocketPagedPanel::customDown (c, e); return; }
        displayTo (e.position);
    }
    void customDrag (const Ctl& c, const juce::MouseEvent& e) override
    {
        if (c.id != idDisplay) { PocketPagedPanel::customDrag (c, e); return; }
        displayTo (e.position);
        ui::showValueTip (*this, c.r.toNearestInt(), text (4 * page + 1) + "  " + text (4 * page));
    }
    void displayTo (juce::Point<float> at)
    {
        // the selected band's point: frequency along, gain up
        const auto r = display();
        set ({ { 4 * page + 1, juce::jlimit (0.0f, 1.0f, (at.x - r.getX()) / r.getWidth()) },
               { 4 * page, juce::jlimit (0.0f, 1.0f, (r.getBottom() - at.y) / r.getHeight()) } });
    }
    void paintCard (juce::Graphics& g, const EffectSlot& fx) override
    {
        tabLine (g, 27.5f);
        const auto r = display();
        g.setColour (cTrack().darker (0.12f));
        g.fillRect (r);
        // the lower half's bands (the analyser's columns at rest)
        const auto lower = r.withTrimmedTop (r.getHeight() * 0.5f);
        g.setColour (cTrack().brighter (0.08f));
        for (float x = lower.getX(); x < lower.getRight(); x += 9.6f * kScale)
            g.fillRect (juce::Rectangle<float> (x, lower.getY(), 4.4f * kScale, lower.getHeight()));
        const auto orange = fx.enabled ? cOrange() : cLine();
        for (int b = 3; b >= 0; --b)
        {
            const auto x = r.getX() + r.getWidth() * v (4 * b + 1), y = r.getBottom() - r.getHeight() * v (4 * b);
            const auto sel = b == page;
            g.setColour (sel ? orange : cLine().brighter (0.2f));
            g.fillRect (juce::Rectangle<float> (1.5f * kScale, (sel ? r.getBottom() : y) - r.getY()).withPosition (x - 0.75f * kScale, r.getY()));
            const auto dot = juce::Rectangle<float> (15.0f * kScale, 15.0f * kScale).withCentre ({ x, y });
            g.setColour (sel ? orange : cLine());
            g.fillEllipse (dot);
            label (g, dot, juce::String (b + 1), 8.5f, sel ? cText() : cDeep(), juce::Justification::centred, true);
        }
    }
};

// --- Filter (FLM module 9): the type list, Frequency, Resonance, the slope list ----------------------------------
class PocketFilterEditor final : public PocketPanel
{
public:
    PocketFilterEditor (AudioEngine& e, int t, int s, bool d) : PocketPanel (e, t, s, EffectKind::pocketFilter, d, 102.0f)
    {
        fitCaptions = true;
        auto type = options (T::list, 2, { 6.0f, 0.5f, 90.0f, 93.0f }, TR_NOOP ("Low Pass") "|" TR_NOOP ("Band Pass") "|" TR_NOOP ("High Pass"), { 0.0f, 0.5f, 1.0f });
        type.capW = 104.0f;
        els.push_back (type);
        els.push_back (fring (0, 171.0f, 56.0f, 32.0f, TR_NOOP ("Frequency"), 9.0f, 80.0f));
        els.push_back (fring (1, 288.0f, 56.0f, 32.0f, TR_NOOP ("Resonance"), 9.0f, 80.0f));
        auto slope = options (T::list, 3, { 360.0f, 0.5f, 95.0f, 93.0f }, "24 dB/Oct|48 dB/Oct|96 dB/Oct", { 0.0f, 0.5f, 1.0f });
        slope.capW = -12.0f;
        els.push_back (slope);
        fillDemo();
    }
    juce::String title() const override { return "Pocket Filter"; }

private:
    int shownOption (const El& e) const override
    {
        if (e.p == 2) return pocket::filterType (v (2));
        if (e.p == 3) { const auto p = pocket::filterPairs (v (3)); return p == 1 ? 0 : p == 2 ? 1 : 2; }
        return PocketPanel::shownOption (e);
    }
    juce::String valueText (const El& e) const override
    {
        if (e.p == 1) return juce::String ((int) (100.0f * v (1))); // FLM prints Resonance plainly (⌊100v⌋)
        return PocketPanel::valueText (e);
    }
};

// --- Reverb 2 (FLM module 35): MAIN (High Cut, Low Cut, Size, Decay, Diffusion, Damping, Dry, ER, Wet) and TUNE ----
class PocketReverb2Editor final : public PocketPagedPanel
{
public:
    PocketReverb2Editor (AudioEngine& e, int t, int s, bool d) : PocketPagedPanel (e, t, s, EffectKind::pocketReverb2, d, 174.0f)
    {
        fitCaptions = true;
        add (options (T::tabs, kPage, { -4.0f, 0.0f, 466.0f, 27.0f }, TR_NOOP ("MAIN") "|" TR_NOOP ("TUNE"), {}));
        add (fslider (0, 29.0f, 32.0f, 164.5f, TR_NOOP ("High Cut")), 0);
        add (fslider (1, 96.0f, 32.0f, 164.5f, TR_NOOP ("Low Cut")), 0);
        add (fring (2, 162.5f, 73.0f, 21.0f, TR_NOOP ("Size"), 39.0f, 64.0f), 0);
        add (fring (3, 229.0f, 73.0f, 21.0f, TR_NOOP ("Decay"), 39.0f, 64.0f), 0);
        add (fring (4, 162.5f, 141.5f, 21.0f, TR_NOOP ("Diffusion"), 108.0f, 64.0f), 0);
        add (fring (5, 229.0f, 141.5f, 21.0f, TR_NOOP ("Damping"), 108.0f, 64.0f), 0);
        add (fslider (6, 296.0f, 32.0f, 164.5f, TR_NOOP ("Dry")), 0);
        add (fslider (7, 362.0f, 32.0f, 164.5f, TR_NOOP ("ER")), 0);
        add (fslider (8, 428.5f, 32.0f, 164.5f, TR_NOOP ("Wet")), 0);
        // TUNE (round 190zv-C1, after FL's rev2_tune.png): Side Input, Delay, Tempo; Mod, Bass, Separation over Speed,
        // Cross, Pan
        const auto sw = [] (int p, float x, const char* name) {
            auto e = toggle (p, { x - 10.0f, 80.5f, 20.0f, 36.0f }, name, 0, 39.0f);
            e.valueBelow = true;
            e.size = 158.0f;
            e.capW = 60.0f;
            return e;
        };
        add (sw (9, 28.5f, TR_NOOP ("Side Input")), 1);
        add (fslider (10, 95.5f, 32.0f, 164.5f, TR_NOOP ("Delay")), 1);
        add (sw (11, 162.0f, TR_NOOP ("Tempo")), 1);
        for (const auto& [p, x, y, capY, name] : std::initializer_list<std::tuple<int, float, float, float, const char*>> {
                 { 12, 240.0f, 73.0f, 39.0f, TR_NOOP ("Mod") }, { 13, 329.0f, 73.0f, 39.0f, TR_NOOP ("Bass") },
                 { 14, 418.0f, 73.0f, 39.0f, TR_NOOP ("Separation") }, { 15, 240.0f, 141.5f, 108.0f, TR_NOOP ("Speed") },
                 { 16, 329.0f, 141.5f, 108.0f, TR_NOOP ("Cross") }, { 17, 418.0f, 141.5f, 108.0f, TR_NOOP ("Pan") } })
        {
            auto ring = fring (p, x, y, 21.0f, name, capY, 70.0f);
            ring.size = 11.5f; // (FL's TUNE rings print their values big: "33%", "1.0")
            add (ring, 1);
        }
        pageChanged();
        fillDemo();
    }
    juce::String title() const override { return "Pocket Reverb 2"; }

private:
    // FLM's page prints MAIN's values without the space ("5.4kHz", "706Hz", "1.0s") and Size as a percent ("100%")
    // TUNE (round 190zv-C1, FL's shot): Delay bare ("0"), Mod and Speed as percents ("33%"), Bass without its "x" ("1.0"),
    // Separation and Pan from the centre ("0%"), Cross without the space ("500Hz")
    juce::String valueText (const El& e) const override
    {
        if (e.p == 2) return text (2) + "%";
        if (e.p == 0 || e.p == 1 || e.p == 3 || e.p == 5 || e.p == 16) return text (e.p).removeCharacters (" ");
        if (e.p == 10) return text (10).upToFirstOccurrenceOf (" ", false, false);
        if (e.p == 12 || e.p == 15) return juce::String (juce::roundToInt (100.0f * v (e.p))) + "%";
        if (e.p == 13) return text (13).removeCharacters ("x");
        if (e.p == 14 || e.p == 17) return juce::String (juce::roundToInt ((2.0f * v (e.p) - 1.0f) * 100.0f)) + "%";
        return PocketPagedPanel::valueText (e);
    }
    void paintCard (juce::Graphics& g, const EffectSlot&) override { tabLine (g, 27.5f); }
};

// --- Reverb (FLM module 32) and Reverb (legacy, module 12): MAIN's rings (FL-checked), TUNE and MIXER ---------------
class PocketReverbEditor final : public PocketPagedPanel
{
public:
    PocketReverbEditor (AudioEngine& e, int t, int s, bool d, bool legacy)
        : PocketPagedPanel (e, t, s, legacy ? EffectKind::pocketReverbClassic : EffectKind::pocketReverb, d, 126.0f)
    {
        fitCaptions = true;
        add (options (T::tabs, kPage, { -4.0f, 0.0f, 465.0f, 27.0f }, TR_NOOP ("MAIN") "|" TR_NOOP ("TUNE") "|" TR_NOOP ("MIXER"), {}));
        if (! legacy)
        {
            const std::tuple<int, float, const char*> mainRow[] { { 0, 42.5f, TR_NOOP ("Decay") }, { 1, 136.0f, TR_NOOP ("High Damp") }, { 2, 229.5f, TR_NOOP ("Mix") },
                                                               { 4, 323.0f, TR_NOOP ("Early Refl.") }, { 6, 416.0f, TR_NOOP ("Room Size") } };
            for (const auto& [p, x, name] : mainRow)
                add (fring (p, x, 84.0f, 30.0f, name, 39.0f, 84.0f), 0);
            // TUNE, MIXER (round 190zv-C1, after FL's rev_tune / rev_mixer.png): seven sliders; Wet Level, Dry Level, Rev Pan
            const std::tuple<int, float, const char*> tune[] { { 5, 28.5f, TR_NOOP ("Predelay") }, { 7, 95.5f, TR_NOOP ("Diffusion") }, { 8, 162.0f, TR_NOOP ("Width") },
                                                               { 9, 228.5f, TR_NOOP ("Lo-Cut") }, { 10, 295.5f, TR_NOOP ("Hi-Cut") },
                                                               { 11, 362.0f, TR_NOOP ("Mod Speed") }, { 12, 428.5f, TR_NOOP ("Mod Amount") } };
            for (const auto& [p, x, name] : tune)
                add (tuneSlider (p, x, name, 66.0f), 1);
            const std::tuple<int, float, const char*> mixer[] { { 13, 73.5f, TR_NOOP ("Wet Level") }, { 14, 229.0f, TR_NOOP ("Dry Level") }, { 3, 384.5f, TR_NOOP ("Rev Pan") } };
            for (const auto& [p, x, name] : mixer)
                add (fring (p, x, 84.0f, 30.0f, name, 39.0f, 84.0f), 2);
        }
        else
        {
            const std::tuple<int, float, const char*> mainRow[] { { 0, 73.5f, TR_NOOP ("Decay") }, { 1, 229.5f, TR_NOOP ("High Damp") }, { 2, 384.5f, TR_NOOP ("Mix") } };
            for (const auto& [p, x, name] : mainRow)
                add (fring (p, x, 84.0f, 30.0f, name, 39.0f, 84.0f), 0);
            // TUNE, MIXER (round 190zv-C1, after FL's revc_tune / revc_mixer.png): eight sliders; Input, Early Refl. and Dry
            // Level rings, Bass Mult. and CRSV sliders. FL's page has no control for Input / Dry / ER / Wet off (12 … 15).
            const std::tuple<int, float, const char*> tuneList[] { { 3, 24.5f, TR_NOOP ("Predelay") }, { 4, 82.5f, TR_NOOP ("Room Size") }, { 5, 140.5f, TR_NOOP ("Diffusion") },
                                                                   { 6, 199.0f, TR_NOOP ("Width") }, { 7, 258.0f, TR_NOOP ("Lo-Cut") }, { 8, 316.5f, TR_NOOP ("Hi-Cut") },
                                                                   { 18, 374.5f, TR_NOOP ("Mod Speed") }, { 19, 432.5f, TR_NOOP ("Mod Amount") } };
            for (const auto& [p, x, name] : tuneList)
                add (tuneSlider (p, x, name, 58.0f), 1);
            const std::tuple<int, float, const char*> levels[] { { 9, 47.5f, TR_NOOP ("Input") }, { 10, 151.0f, TR_NOOP ("Early Refl.") }, { 11, 255.0f, TR_NOOP ("Dry Level") } };
            for (const auto& [p, x, name] : levels)
                add (fring (p, x, 84.0f, 30.0f, name, 39.0f, 84.0f), 2);
            add (tuneSlider (16, 345.5f, TR_NOOP ("Bass Mult."), 66.0f), 2);
            add (tuneSlider (17, 423.5f, TR_NOOP ("CRSV"), 66.0f), 2);
        }
        pageChanged();
        fillDemo();
    }
    juce::String title() const override { return kind == EffectKind::pocketReverb ? "Pocket Reverb" : "Pocket Reverb Classic"; }

private:
    // a TUNE / MIXER slider: no value under it (FL's shots), the caption kept to its column
    static El tuneSlider (int p, float x, const char* name, float capW)
    {
        auto e = fslider (p, x, 32.0f, 118.5f, name);
        e.valueBelow = false;
        e.capW = capW;
        return e;
    }
    // FLM prints these rings plainly (⌊100v⌋, the shot's 40 / 80 / 40 / 25 / 100); Rev Pan from the centre ("0"); the hint
    // keeps the engine's units
    juce::String valueText (const El& e) const override
    {
        if (e.t == T::ring && kind == EffectKind::pocketReverb && e.p == 3) return juce::String (juce::roundToInt ((v (3) - 0.5f) * 200.0f));
        if (e.t == T::ring) return baseText (v (e.p));
        return PocketPagedPanel::valueText (e);
    }
    void paintCard (juce::Graphics& g, const EffectSlot&) override { tabLine (g, 27.5f); }
};
