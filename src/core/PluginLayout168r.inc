// Round 168r: designed editors for the effects that still had a generated knob page (included by core/PluginLayout.cpp
// inside its anonymous namespace, after the builders).
//
// FL effects: the arrangement of FL Studio 2026's own editor form (the TSynthEditorForm resource of each plugin DLL,
// read as a layout reference only — positions, sizes, control kinds and ranges; docs/analise/REA_rodada168r.md §2),
// drawn in LYNX's style. LYNX's own built-ins: LYNX's own design (§3).

// --- FL's generic "Fruity" cells (Fast LP, Bass Boost, Delay, Center, Phase Inverter): FL's bevels sit 165 apart from x = 5

Layout fruityFastLP()
{
    // FL: two 160 × 45 bevels, CUTOFF and RESONANCE, each a wheel + a value slider (335 × 55)
    auto l = fruityGrid ("Fruity Fast LP", 1, 2);
    auto& v = l.items;
    fruityCell (v, 0, 0, "Cutoff", TR_NOOP ("Cutoff"), Cell::slider);
    fruityCell (v, 1, 0, "Resonance", TR_NOOP ("Resonance"), Cell::slider);
    l.height += 70;
    v.push_back (display (6, 58, 324, 62, "fxresponse"));
    return l;
}

Layout flBassBoost()
{
    // FL: FREQ (wheel + read-out) and AMOUNT (wheel + slider), 335 × 55
    auto l = fruityGrid ("Fruity Bass Boost", 1, 2);
    auto& v = l.items;
    fruityCell (v, 0, 0, "Frequency", TR_NOOP ("Freq"));
    fruityCell (v, 1, 0, "Amount", TR_NOOP ("Amount"), Cell::slider);
    l.height += 70;
    v.push_back (display (6, 58, 324, 62, "fxresponse"));
    return l;
}

Layout flDelay1()
{
    // FL: INPUT / FEEDBACK / CUTOFF (wheel + slider) over TEMPO / STEPS / MODE (wheel + read-out), 500 × 105
    auto l = fruityGrid ("Fruity Delay", 2, 3);
    auto& v = l.items;
    fruityCell (v, 0, 0, "Input", TR_NOOP ("Input"), Cell::slider);
    fruityCell (v, 1, 0, "Feedback", TR_NOOP ("Feedback"), Cell::slider);
    fruityCell (v, 2, 0, "Cutoff", TR_NOOP ("Cutoff"), Cell::slider);
    fruityCell (v, 0, 1, "Tempo", TR_NOOP ("Tempo"));
    fruityCell (v, 1, 1, "Time", TR_NOOP ("Steps"), Cell::value, 15);
    fruityCell (v, 2, 1, "Mode", TR_NOOP ("Mode"), Cell::value, 2);
    return l;
}

Layout flCenter()
{
    // FL: one bevel, STATUS, an off / on switch (170 × 55)
    auto l = fruityGrid ("Fruity Center", 1, 1);
    auto& v = l.items;
    v.push_back (section (6, 5, 160, 45, nullptr, boxed));
    v.push_back (label (60, 8, 102, 15, TR_NOOP ("Status"), boxed));
    v.push_back (tabs (12, 25, 150, 20, "On", TR_NOOP ("Off|On")));
    return l;
}

Layout flPhaseInverter()
{
    // FL: one bevel, STATE, a wheel and its read-out (none / left / right; 170 × 55)
    auto l = fruityGrid ("Fruity Phase Inverter", 1, 1);
    auto& v = l.items;
    v.push_back (section (6, 5, 160, 45, nullptr, boxed));
    v.push_back (label (60, 8, 102, 15, TR_NOOP ("State"), boxed));
    v.push_back (tabs (12, 25, 150, 20, "Invert", TR_NOOP ("None|Left|Right"), { 0.0f, 0.5f, 1.0f }));
    return l;
}

Layout fl7BandEq()
{
    // FL: seven vertical ±18 dB faders 47.5 apart, the band's frequency under each (340 × 150); LYNX adds the curve
    Layout l;
    l.fl = "Fruity 7 Band EQ";
    l.width = 340;
    l.height = 222;
    auto& v = l.items;
    v.push_back (section (0, 0, 340, 150, nullptr, boxed));
    static const char* const bands[7] = { "63 Hz", "250 Hz", "500 Hz", "1.5 kHz", "3 kHz", "5 kHz", "8 kHz" };
    static const char* const marks[7] = { "63", "250", "500", "1500", "3000", "5000", "8000" };
    static const float xs[7] = { 15, 62, 110, 157, 205, 252, 300 };
    for (int b = 0; b < 7; ++b)
    {
        auto s = slider (Item::vslider, xs[b], 4, 29, 123, bands[b], nullptr, bipolar | noCaption);
        s.colour = b;
        v.push_back (s);
        v.push_back (label (xs[b] - 4, 130, 37, 14, marks[b]));
    }
    v.push_back (display (0, 154, 340, 68, "fxresponse"));
    return l;
}

// --- Spreader (FL: 540 × 255, the three wheels down the left, Mono under them, the field on the right) ---------------

Layout spreaderLayout()
{
    Layout l;
    l.fl = "Spreader";
    l.width = 540;
    l.height = 255;
    auto& v = l.items;
    v.push_back (section (0, 0, 78, 255, nullptr, boxed));
    v.push_back (toggle (10, 6, 62, 18, "Enable", TR_NOOP ("On")));
    v.push_back (knob (38, 55, 44, "Width", TR_NOOP ("Spread"), 88, bipolar));
    v.push_back (knob (38, 123, 44, "Separation", TR_NOOP ("Separation"), 156, bipolar));
    v.push_back (knob (38, 189, 44, "Low bypass", TR_NOOP ("LF bypass"), 222));
    v.push_back (toggle (8, 233, 66, 16, "Mono bass", TR_NOOP ("Mono"), boxed));
    v.push_back (section (82, 0, 458, 255, nullptr, boxed));
    v.push_back (display (88, 6, 446, 243, "spreadfield"));
    return l;
}

// --- Frequency Shifter (FL: 460 × 220) ---------------------------------------------------------------------------------

Layout freqShifterFl()
{
    Layout l;
    l.fl = "Frequency Shifter";
    l.width = 460;
    l.height = 220;
    auto& v = l.items;
    v.push_back (section (0, 0, 460, 132, nullptr, boxed));
    v.push_back (knob (85, 65, 88, "Frequency", TR_NOOP ("Frequency"), 120, bipolar | big));
    v.push_back (display (140, 10, 140, 64, "fshift"));
    v.push_back (label (292, 8, 158, 20, TR_NOOP ("Frequency Shifter"), dim | alignLeft));
    v.push_back (value (290, 30, 160, 24, "Frequency"));
    v.push_back (radio (165, 80, 70, 48, "Range", TR_NOOP ("20 kHz|200 Hz|Tempo"), { 0.0f, 0.5f, 1.0f }));
    v.push_back (radio (262, 80, 130, 48, "Type", TR_NOOP ("Shifter HQ|Shifter|Ring modulator"), { 0.0f, 0.5f, 1.0f }));
    v.push_back (section (0, 134, 460, 86, nullptr, boxed));
    v.push_back (knob (37, 164, 44, "L shape", TR_NOOP ("Left shape"), 200, bipolar));
    v.push_back (knob (134, 164, 44, "R shape", TR_NOOP ("Right shape"), 200, bipolar));
    v.push_back (knob (201, 166, 36, "Left phase offset", TR_NOOP ("Start phase"), 200, bipolar));
    v.push_back (knob (255, 166, 36, "L/R phase offset", TR_NOOP ("L/R phase"), 200));
    v.push_back (knob (308, 166, 36, "Feedback", TR_NOOP ("Feedback"), 200, bipolar));
    v.push_back (knob (372, 166, 36, "Mix", TR_NOOP ("Mix"), 200));
    v.push_back (knob (424, 166, 36, "Mono/stereo", TR_NOOP ("Stereo"), 200));
    return l;
}

// --- Low Lifter (FL: 680 × 280, the band view on top, the settings strip under it) -----------------------------------

Layout lowLifterFl()
{
    Layout l;
    l.fl = "Low Lifter";
    l.width = 680;
    l.height = 280;
    auto& v = l.items;
    v.push_back (display (6, 6, 668, 182, "lowlifter"));
    v.push_back (section (0, 196, 680, 84, nullptr, boxed));
    v.push_back (knob (38, 236, 40, "Pre gain", TR_NOOP ("Boost"), 270, bipolar));
    v.push_back (toggle (72, 226, 64, 16, "Multiband", TR_NOOP ("Multiband")));
    v.push_back (toggle (72, 251, 64, 16, "Look-ahead", TR_NOOP ("Look-ahead")));
    v.push_back (knob (159, 236, 40, "Slope", TR_NOOP ("Slope"), 270));
    v.push_back (toggle (186, 238, 58, 16, "Invert polarity", TR_NOOP ("Invert")));
    v.push_back (section (246, 202, 106, 74, TR_NOOP ("Diffuser"), raised));
    v.push_back (knob (273, 242, 34, "Diffuser depth", TR_NOOP ("Depth"), 270, bipolar));
    v.push_back (knob (325, 242, 34, "Diffuser mix", TR_NOOP ("Mix"), 270));
    v.push_back (section (356, 202, 200, 74, TR_NOOP ("Bands"), raised));
    // the solo switches of the two bands at the section's sides, their gains and the crossover between them
    v.push_back (toggle (361, 236, 36, 14, "Low band", TR_NOOP ("Low"), boxed));
    v.push_back (knob (419, 242, 34, "Low band gain", TR_NOOP ("Low"), 270, bipolar));
    v.push_back (knob (456, 242, 34, "Crossover", TR_NOOP ("X-over"), 270));
    v.push_back (knob (493, 242, 34, "High band gain", TR_NOOP ("High"), 270, bipolar));
    v.push_back (toggle (515, 236, 36, 14, "High band", TR_NOOP ("High"), boxed));
    v.push_back (knob (584, 242, 34, "Low cut", TR_NOOP ("Low cut"), 270));
    v.push_back (toggle (606, 206, 66, 16, "On", TR_NOOP ("On")));
    v.push_back (knob (645, 242, 34, "Dry/Wet", TR_NOOP ("Mix"), 270));
    return l;
}

// --- Peak Controller (FL: PEAK and LFO panels, the meter under them, Ramp / Mute) -------------------------------------

Layout peakControllerFl()
{
    Layout l;
    l.fl = "Fruity Peak Controller";
    l.width = 521;
    l.height = 214;
    auto& v = l.items;
    v.push_back (section (7, 7, 188, 88, TR_NOOP ("PEAK")));
    v.push_back (knob (32, 52, 34, "Base", TR_NOOP ("Base"), 84));
    v.push_back (knob (78, 52, 34, "Amount", TR_NOOP ("Vol"), 84, bipolar));
    v.push_back (knob (124, 52, 34, "Tension", TR_NOOP ("Tension"), 84, bipolar));
    v.push_back (knob (170, 52, 34, "Decay", TR_NOOP ("Decay"), 84));
    v.push_back (section (203, 7, 311, 88, TR_NOOP ("LFO")));
    v.push_back (knob (228, 52, 34, "LFO base", TR_NOOP ("Base"), 84));
    v.push_back (knob (274, 52, 34, "LFO amount", TR_NOOP ("Vol"), 84, bipolar));
    v.push_back (knob (320, 52, 34, "LFO tension", TR_NOOP ("Tension"), 84, bipolar));
    v.push_back (menuOf (360, 40, 56, 24, "LFO shape", TR_NOOP ("Shape"), TR_NOOP ("Sine|Triangle|Square|Saw|Random")));
    v.push_back (label (360, 76, 56, 12, TR_NOOP ("Shape")));
    v.push_back (knob (441, 52, 34, "LFO speed", TR_NOOP ("Speed"), 84));
    v.push_back (knob (488, 52, 34, "LFO phase", TR_NOOP ("Phase"), 84));
    v.push_back (section (7, 100, 507, 80, nullptr, boxed));
    v.push_back (display (12, 104, 497, 72, "peakmeter"));
    v.push_back (toggle (392, 186, 66, 22, "Ramp", TR_NOOP ("Ramp"), boxed));
    v.push_back (toggle (462, 186, 52, 22, "Mute", TR_NOOP ("Mute"), boxed));
    return l;
}

// --- Pitcher (FL: 523 × 354; scale / key, the twelve note buttons between the input and output pitch, the bypass row,
// Speed and Fine tune, the gender meter, Formant, MIDI / Octaves / Harmonize; with Harmonize: voice panning, stereo
// spread, replace / mix) ---------------------------------------------------------------------------------------------

Layout pitcherLayout()
{
    Layout l;
    l.fl = "Pitcher";
    l.width = 523;
    l.height = 352;
    auto& v = l.items;
    static const char* const notes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* const offs[12] = { "C off", "C# off", "D off", "D# off", "E off", "F off", "F# off", "G off", "G# off", "A off", "A# off", "B off" };
    v.push_back (section (0, 0, 523, 132, TR_NOOP ("Pitch")));
    v.push_back (knob (34, 50, 30, "A freq.", TR_NOOP ("A3 (Hz)"), 76));
    v.push_back (value (54, 40, 54, 18, "A freq."));
    v.push_back (menuOf (12, 84, 92, 22, "Range", TR_NOOP ("Range"), "220 Hz|170 Hz|110 Hz|80 Hz|55 Hz|25 Hz"));
    v.push_back (label (12, 108, 92, 12, TR_NOOP ("Lowest note"), dim));
    v.push_back (label (118, 28, 394, 14, TR_NOOP ("Input pitch"), dim));
    // round 190oa (DP-81, capture 190oa C11): FL's thin INPUT PITCH strip over the note row and OUTPUT PITCH under it,
    // ticks per note and a red marker at the pitch (left end when there is none)
    v.push_back (display (118, 41, 394, 4, "pitchin"));
    v.push_back (display (118, 75, 394, 4, "pitchout"));
    for (int n = 0; n < 12; ++n)
    {
        auto t = toggle (118.0f + 33.0f * (float) n, 46, 30, 28, notes[n], notes[n], boxed);
        v.push_back (t);
    }
    v.push_back (label (118, 78, 394, 14, TR_NOOP ("Output pitch"), dim));
    v.push_back (label (118, 98, 394, 12, TR_NOOP ("Lit notes: the voice is pulled to them"), dim));
    v.push_back (section (0, 134, 523, 52, nullptr, boxed));
    v.push_back (toggle (8, 146, 82, 26, "Bypass all", TR_NOOP ("Enable bypass"), boxed));
    for (int n = 0; n < 12; ++n)
        v.push_back (toggle (124.0f + 33.0f * (float) n, 148, 18, 18, offs[n], nullptr, boxed));
    v.push_back (label (118, 168, 394, 14, TR_NOOP ("Bypass: the note passes uncorrected"), dim));

    v.push_back (section (0, 188, 523, 142, nullptr, boxed));
    // without Harmonize: Speed on the left (FL's BG1); with Harmonize: the voice panning, the stereo spread, replace / mix
    v.push_back (when (knob (48, 232, 44, "Speed", TR_NOOP ("Speed"), 266, showValue), "Harmonize", 0.0f, 0.5f));
    v.push_back (when (label (8, 196, 120, 14, TR_NOOP ("Voice panning"), dim | alignLeft), "Harmonize", 0.5f, 1.0f));
    for (int i = 0; i < 4; ++i)
    {
        static const char* const pans[4] = { "Voice 1 pan", "Voice 2 pan", "Voice 3 pan", "Voice 4 pan" };
        v.push_back (when (slider (Item::hslider, 8, 212.0f + 20.0f * (float) i, 100, 16, pans[i], nullptr, bipolar | noCaption), "Harmonize", 0.5f, 1.0f));
    }
    v.push_back (when (knob (148, 236, 40, "Stereo", TR_NOOP ("Stereo spread"), 270, showValue), "Harmonize", 0.5f, 1.0f));
    v.push_back (when (tabs (8, 298, 100, 20, "Mix", TR_NOOP ("Replace|Mix")), "Harmonize", 0.5f, 1.0f));
    v.push_back (when (toggle (114, 298, 44, 20, "Vel", TR_NOOP ("Vel"), boxed), "Harmonize", 0.5f, 1.0f));

    v.push_back (section (196, 196, 130, 92, TR_NOOP ("Gender"), raised));
    v.push_back (knob (261, 248, 52, "Gender", nullptr, 0, bipolar | noCaption));
    v.push_back (value (206, 270, 110, 14, "Gender", 0));
    v.push_back (toggle (340, 214, 80, 22, "Formant", TR_NOOP ("Formant"), boxed));
    v.push_back (menuOf (340, 244, 80, 22, "Pitch ref.", TR_NOOP ("Reference"), TR_NOOP ("Left|Independent|Right")));
    v.push_back (label (330, 267, 100, 12, TR_NOOP ("Reference"), dim)); // FL: the channel the pitch is read from
    v.push_back (knob (468, 232, 44, "Fine", TR_NOOP ("Fine tune"), 266, bipolar | showValue));
    v.push_back (toggle (196, 298, 50, 22, "MIDI", TR_NOOP ("MIDI"), boxed));
    v.push_back (toggle (250, 298, 70, 22, "Octaves", TR_NOOP ("Octaves"), boxed));
    v.push_back (toggle (324, 298, 96, 22, "Harmonize", TR_NOOP ("Harmonize"), boxed));
    // round 190ez: FL's bottom line "MIDI Input Port Number: ..." (live FL check 190ew PIT-1: "..." = none, a vertical
    // drag on it sets the number); Port routing is saved state
    v.push_back (display (8, 332, 300, 18, "pitchport"));
    l.editedElsewhere = { "MIDI port", "Port routing" };
    return l;
}

// --- LYNX's own simple built-ins: LYNX's own design (a graph of what the setting does on top, the controls in titled
// sections under it; captions above the knobs, values under them) -------------------------------------------------

Layout lynxEq()
{
    Layout l;
    l.width = 420;
    l.height = 236;
    auto& v = l.items;
    v.push_back (display (8, 8, 404, 120, "fxresponse"));
    v.push_back (section (8, 136, 404, 92, TR_NOOP ("THREE-BAND EQ")));
    v.push_back (knob (56, 180, 38, "Low", TR_NOOP ("Low"), 212, bipolar | showValue));
    v.push_back (knob (136, 180, 38, "Mid", TR_NOOP ("Mid"), 212, bipolar | showValue));
    v.push_back (knob (210, 180, 38, "Mid freq.", TR_NOOP ("Mid freq."), 212, showValue));
    v.push_back (knob (290, 180, 38, "High", TR_NOOP ("High"), 212, bipolar | showValue));
    v.push_back (knob (370, 180, 38, "Output", TR_NOOP ("Output"), 212, bipolar | showValue));
    return l;
}

Layout lynxDelay()
{
    Layout l;
    l.width = 420;
    l.height = 236;
    auto& v = l.items;
    v.push_back (display (8, 8, 404, 110, "delaytaps"));
    v.push_back (section (8, 126, 260, 102, TR_NOOP ("ECHO")));
    v.push_back (knob (52, 174, 40, "Time", TR_NOOP ("Time"), 208, showValue | big, 7));
    v.push_back (knob (134, 174, 40, "Feedback", TR_NOOP ("Feedback"), 208, showValue));
    v.push_back (knob (216, 174, 40, "Damping", TR_NOOP ("Damping"), 208, showValue));
    v.push_back (section (272, 126, 140, 102, TR_NOOP ("OUTPUT")));
    v.push_back (knob (312, 174, 40, "Mix", TR_NOOP ("Mix"), 208, showValue));
    v.push_back (toggle (348, 162, 60, 22, "Ping-pong", TR_NOOP ("Ping-pong"), boxed));
    return l;
}

Layout lynxReverb()
{
    Layout l;
    l.width = 460;
    l.height = 270;
    auto& v = l.items;
    v.push_back (display (8, 8, 444, 100, "reverbspace"));
    v.push_back (section (8, 116, 220, 146, TR_NOOP ("SPACE")));
    v.push_back (knob (48, 160, 34, "Predelay", TR_NOOP ("Predelay"), 190, showValue));
    v.push_back (knob (118, 160, 34, "Room", TR_NOOP ("Size"), 190, showValue | big));
    v.push_back (knob (188, 160, 34, "Damping", TR_NOOP ("Damping"), 190, showValue));
    v.push_back (knob (118, 228, 26, "Width", TR_NOOP ("Width"), 246, noCaption));
    v.push_back (label (24, 222, 70, 14, TR_NOOP ("Width"), dim));
    // TONE: each knob keeps its full size above its caption and value (rel 0.1.23: High cut was squeezed to 15 px and
    // its value ran past the section)
    v.push_back (section (232, 116, 110, 146, TR_NOOP ("TONE")));
    v.push_back (knob (287, 158, 30, "Low cut", TR_NOOP ("Low cut"), 194, showValue));
    v.push_back (knob (287, 218, 30, "High cut", TR_NOOP ("High cut"), 252, showValue));
    v.push_back (section (346, 116, 106, 146, TR_NOOP ("MIX")));
    v.push_back (slider (Item::vslider, 360, 140, 34, 116, "Dry", TR_NOOP ("Dry")));
    v.push_back (slider (Item::vslider, 404, 140, 34, 116, "Mix", TR_NOOP ("Wet")));
    return l;
}

Layout lynxLimiter()
{
    Layout l;
    l.width = 380;
    l.height = 170;
    auto& v = l.items;
    v.push_back (display (8, 8, 150, 154, "limiter"));
    v.push_back (section (166, 8, 206, 154, TR_NOOP ("LIMITER")));
    v.push_back (knob (214, 76, 50, "Gain", TR_NOOP ("Gain"), 118, showValue | big));
    v.push_back (knob (300, 64, 34, "Ceiling", TR_NOOP ("Ceiling"), 96, showValue));
    v.push_back (knob (300, 128, 30, "Release", TR_NOOP ("Release"), 156, noCaption));
    v.push_back (label (330, 118, 40, 14, TR_NOOP ("Release"), dim | alignLeft));
    v.push_back (value (330, 132, 42, 14, "Release"));
    return l;
}

Layout lynxFilter()
{
    Layout l;
    l.width = 400;
    l.height = 224;
    auto& v = l.items;
    v.push_back (display (8, 8, 384, 110, "fxresponse"));
    v.push_back (section (8, 126, 384, 90, TR_NOOP ("FILTER")));
    // (round 190yo, ledger B-Filter 41bdc4: the type tabs take the section's room up to the Cutoff knob, "HIGH-PA…" before)
    v.push_back (tabs (16, 150, 168, 22, "Type", TR_NOOP ("Low-pass|High-pass|Band-pass"), { 0.0f, 0.5f, 1.0f }));
    // round 190da: the appended Slope (12 dB/oct = the filter every older project has; 24 dB/oct adds a second stage)
    v.push_back (tabs (16, 182, 168, 22, "Slope", TR_NOOP ("12 dB/oct|24 dB/oct"), { 0.0f, 1.0f }));
    v.push_back (knob (210, 166, 40, "Cutoff", TR_NOOP ("Cutoff"), 202, showValue | big));
    v.push_back (knob (284, 166, 34, "Reso.", TR_NOOP ("Resonance"), 202, showValue));
    v.back().captionW = 62;
    v.push_back (knob (352, 166, 34, "Mix", TR_NOOP ("Mix"), 202, showValue));
    return l;
}

Layout lynxDistortion()
{
    Layout l;
    l.width = 400;
    l.height = 176;
    auto& v = l.items;
    v.push_back (display (8, 8, 160, 160, "fxtransfer"));
    v.push_back (section (176, 8, 216, 160, TR_NOOP ("DRIVE")));
    v.push_back (knob (230, 70, 52, "Drive", TR_NOOP ("Drive"), 114, showValue | big));
    v.push_back (knob (330, 64, 34, "Tone", TR_NOOP ("Tone"), 96, showValue));
    v.push_back (knob (230, 138, 28, "Mix", TR_NOOP ("Mix"), 160, noCaption));
    v.push_back (label (196, 150, 20, 14, TR_NOOP ("Mix"), dim));
    v.push_back (knob (330, 132, 34, "Output", TR_NOOP ("Output"), 160, bipolar | showValue));
    return l;
}

Layout lynxChorus()
{
    Layout l;
    l.width = 380;
    l.height = 200;
    auto& v = l.items;
    v.push_back (display (8, 8, 364, 84, "chorusvoices"));
    v.push_back (section (8, 100, 364, 92, TR_NOOP ("CHORUS")));
    v.push_back (knob (56, 144, 38, "Rate", TR_NOOP ("Rate"), 176, showValue));
    v.push_back (knob (146, 144, 38, "Depth", TR_NOOP ("Depth"), 176, showValue));
    v.push_back (knob (236, 144, 38, "Feedback", TR_NOOP ("Feedback"), 176, showValue));
    v.push_back (knob (324, 144, 38, "Mix", TR_NOOP ("Mix"), 176, showValue));
    return l;
}

Layout lynxUtility()
{
    Layout l;
    l.width = 584; // (round 190yz: 420 + Live Utility's INPUT column)
    l.height = 200;
    auto& v = l.items;
    v.push_back (section (8, 8, 132, 184, TR_NOOP ("LEVEL")));
    v.push_back (knob (74, 70, 50, "Gain", TR_NOOP ("Gain"), 112, bipolar | showValue | big));
    v.push_back (knob (74, 152, 34, "Balance", TR_NOOP ("Balance"), 184, bipolar | showValue));
    v.push_back (section (144, 8, 268, 184, TR_NOOP ("STEREO MATRIX")));
    v.push_back (display (152, 32, 116, 152, "utilitymatrix"));
    v.push_back (knob (306, 64, 32, "L -> L", "L > L", 94, bipolar | showValue));
    v.push_back (knob (372, 64, 32, "R -> L", "R > L", 94, bipolar | showValue));
    v.push_back (knob (306, 144, 32, "L -> R", "L > R", 174, bipolar | showValue));
    v.push_back (knob (372, 144, 32, "R -> R", "R > R", 174, bipolar | showValue));
    // round 190yz (rows B-Utility / B-LiveUtility): Live Utility's Input column (live190cw capture als190bq-06: Ø L / Ø R,
    // Width, Bass Mono and its frequency) in LYNX's style, and Live's balance law for the Balance knob; hidden parameters
    // 7 … 12 (Effects.h, namespace utilstage), after the matrix
    v.push_back (section (416, 8, 160, 184, TR_NOOP ("INPUT")));
    v.push_back (toggle (424, 30, 70, 18, "Phase L", TR_NOOP ("Phase L")));
    v.push_back (toggle (498, 30, 70, 18, "Phase R", TR_NOOP ("Phase R")));
    // (captions and values 72 px wide, centred at 456 / 536 so they stay inside INPUT; the knobs keep their size: design168r)
    const auto wide = [] (LayoutItem i) { i.captionW = 72.0f; return i; };
    v.push_back (wide (knob (439, 82, 34, "Width", TR_NOOP ("Width"), 114, showValue)));
    v.push_back (wide (knob (519, 82, 34, "Bass Mono freq", TR_NOOP ("Bass freq"), 114, showValue)));
    v.push_back (toggle (424, 136, 144, 18, "Bass Mono", TR_NOOP ("Bass Mono"))); // (Live's name)
    v.push_back (toggle (424, 164, 144, 18, "Live balance", TR_NOOP ("Live balance")));
    return l;
}

Layout lynxLofi()
{
    Layout l;
    l.width = 360;
    l.height = 176;
    auto& v = l.items;
    v.push_back (display (8, 8, 160, 160, "fxtransfer"));
    v.push_back (section (176, 8, 176, 160, TR_NOOP ("LO-FI")));
    v.push_back (knob (220, 70, 40, "Rate", TR_NOOP ("Rate"), 104, showValue));
    v.push_back (knob (306, 70, 40, "Bits", TR_NOOP ("Bits"), 104, showValue));
    v.push_back (knob (264, 138, 30, "Mix", TR_NOOP ("Mix"), 162, noCaption));
    v.push_back (label (196, 132, 46, 14, TR_NOOP ("Mix"), dim));
    v.push_back (value (290, 132, 56, 14, "Mix"));
    return l;
}

Layout lynxCrossover()
{
    Layout l;
    l.width = 420;
    l.height = 236;
    auto& v = l.items;
    v.push_back (display (8, 8, 404, 110, "fxresponse"));
    v.push_back (section (8, 126, 200, 102, TR_NOOP ("HIGH-PASS")));
    v.push_back (toggle (16, 150, 60, 20, "High-pass", TR_NOOP ("On"), boxed));
    v.push_back (knob (112, 170, 38, "HP cutoff", TR_NOOP ("Cutoff"), 206, showValue));
    v.push_back (menuOf (152, 150, 50, 20, "HP slope", TR_NOOP ("Slope"), "6|12|18|24|36|48|72|96"));
    v.push_back (label (152, 172, 50, 12, "dB/oct", dim));
    v.push_back (section (212, 126, 200, 102, TR_NOOP ("LOW-PASS")));
    v.push_back (toggle (220, 150, 60, 20, "Low-pass", TR_NOOP ("On"), boxed));
    v.push_back (knob (316, 170, 38, "LP cutoff", TR_NOOP ("Cutoff"), 206, showValue));
    v.push_back (menuOf (356, 150, 50, 20, "LP slope", TR_NOOP ("Slope"), "6|12|18|24|36|48|72|96"));
    v.push_back (label (356, 172, 50, 12, "dB/oct", dim));
    return l;
}

Layout lynxPitchShift()
{
    Layout l;
    l.width = 400;
    l.height = 200;
    auto& v = l.items;
    v.push_back (display (8, 8, 384, 76, "pitchshift"));
    v.push_back (section (8, 92, 384, 100, TR_NOOP ("PITCH")));
    v.push_back (knob (64, 140, 48, "Semitones", TR_NOOP ("Semitones"), 180, bipolar | showValue | big, 48));
    v.push_back (knob (160, 140, 36, "Cents", TR_NOOP ("Cents"), 180, bipolar | showValue));
    v.push_back (knob (250, 140, 36, "Window", TR_NOOP ("Grain"), 180, showValue));
    v.push_back (knob (338, 140, 36, "Mix", TR_NOOP ("Mix"), 180, showValue));
    return l;
}

Layout lynxFreqShift()
{
    Layout l;
    l.width = 380;
    l.height = 200;
    auto& v = l.items;
    v.push_back (display (8, 8, 364, 84, "fshift"));
    v.push_back (section (8, 100, 364, 92, TR_NOOP ("SHIFT")));
    v.push_back (knob (80, 144, 46, "Shift", TR_NOOP ("Shift"), 182, bipolar | showValue | big));
    v.push_back (knob (200, 144, 36, "Stereo", TR_NOOP ("Stereo"), 182, showValue));
    v.push_back (knob (300, 144, 36, "Mix", TR_NOOP ("Mix"), 182, showValue));
    return l;
}

Layout lynxRhythm()
{
    // the curve on top; Period, Points and Control only; each point's position, level and tension (6 per page)
    Layout l;
    l.width = 520;
    l.height = 330;
    l.pages = { TR_NOOP ("Points 1-6"), TR_NOOP ("Points 7-12") };
    auto& v = l.items;
    v.push_back (display (8, 8, 504, 96, "rhythmcurve"));
    v.push_back (section (8, 112, 504, 58, nullptr, boxed));
    v.push_back (knob (40, 138, 30, "Period", TR_NOOP ("Period"), 0, noCaption));
    v.push_back (label (60, 124, 70, 14, TR_NOOP ("Period"), dim | alignLeft));
    v.push_back (value (60, 140, 90, 16, "Period"));
    v.push_back (stepper (170, 120, 80, 42, "Points", TR_NOOP ("Points"), 12));
    v.push_back (toggle (270, 130, 120, 22, "Control only", TR_NOOP ("Control only")));
    v.push_back (pageTabs (400, 128, 106, 26, TR_NOOP ("1-6|7-12")));
    static const char* const names[12][3] = { { "P1 pos", "P1 level", "P1 tension" }, { "P2 pos", "P2 level", "P2 tension" },
                                              { "P3 pos", "P3 level", "P3 tension" }, { "P4 pos", "P4 level", "P4 tension" },
                                              { "P5 pos", "P5 level", "P5 tension" }, { "P6 pos", "P6 level", "P6 tension" },
                                              { "P7 pos", "P7 level", "P7 tension" }, { "P8 pos", "P8 level", "P8 tension" },
                                              { "P9 pos", "P9 level", "P9 tension" }, { "P10 pos", "P10 level", "P10 tension" },
                                              { "P11 pos", "P11 level", "P11 tension" }, { "P12 pos", "P12 level", "P12 tension" } };
    static const char* const titles[12] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12" };
    for (int page = 0; page < 2; ++page)
    {
        v.push_back (onPage (label (8, 194, 60, 14, TR_NOOP ("Position"), dim | alignLeft), page));
        v.push_back (onPage (label (8, 238, 60, 14, TR_NOOP ("Level"), dim | alignLeft), page));
        v.push_back (onPage (label (8, 282, 60, 14, TR_NOOP ("Tension"), dim | alignLeft), page));
        for (int k = 0; k < 6; ++k)
        {
            const auto p = page * 6 + k;
            const auto cx = 104.0f + 70.0f * (float) k;
            v.push_back (onPage (section (cx - 32.0f, 174, 64, 150, titles[p], raised), page));
            v.push_back (onPage (knob (cx, 210, 26, names[p][0], nullptr, 0, noCaption), page));
            v.push_back (onPage (knob (cx, 254, 26, names[p][1], nullptr, 0, noCaption), page));
            v.push_back (onPage (knob (cx, 298, 26, names[p][2], nullptr, 0, bipolar | noCaption), page));
        }
    }
    return l;
}

Layout lynxStepGate()
{
    // the 32 steps as bars (two bars of sixteenths), the mix and the edges
    Layout l;
    l.width = 560;
    l.height = 222;
    auto& v = l.items;
    v.push_back (section (8, 8, 544, 132, TR_NOOP ("STEPS")));
    static const char* const steps[32] = { "Step 1", "Step 2", "Step 3", "Step 4", "Step 5", "Step 6", "Step 7", "Step 8",
                                           "Step 9", "Step 10", "Step 11", "Step 12", "Step 13", "Step 14", "Step 15", "Step 16",
                                           "Step 17", "Step 18", "Step 19", "Step 20", "Step 21", "Step 22", "Step 23", "Step 24",
                                           "Step 25", "Step 26", "Step 27", "Step 28", "Step 29", "Step 30", "Step 31", "Step 32" };
    for (int k = 0; k < 32; ++k)
    {
        auto s = slider (Item::vslider, 16.0f + 16.6f * (float) k + (k >= 16 ? 4.0f : 0.0f), 32, 15, 100, steps[k], nullptr, noCaption);
        s.colour = (k / 4) % 2 == 0 ? 0 : 3;
        v.push_back (s);
    }
    v.push_back (section (8, 144, 544, 70, TR_NOOP ("GATE")));
    v.push_back (knob (70, 184, 32, "Attack", TR_NOOP ("Attack"), 0, noCaption));
    v.push_back (label (94, 172, 80, 14, TR_NOOP ("Attack"), dim | alignLeft));
    v.push_back (value (94, 188, 90, 14, "Attack"));
    v.push_back (knob (230, 184, 32, "Release", TR_NOOP ("Release"), 0, noCaption));
    v.push_back (label (254, 172, 80, 14, TR_NOOP ("Release"), dim | alignLeft));
    v.push_back (value (254, 188, 90, 14, "Release"));
    v.push_back (knob (400, 184, 32, "Mix", TR_NOOP ("Mix"), 0, noCaption));
    v.push_back (label (424, 172, 80, 14, TR_NOOP ("Mix"), dim | alignLeft));
    v.push_back (value (424, 188, 90, 14, "Mix"));
    return l;
}

// --- Love Philter (FL: 670 × 400) and Distructor (FL: 924 × 385) -----------------------------------------------------

// the names of Love Philter's per-unit controls ("Unit 3 cutoff", "Unit 3 type", "Unit 3 cutoff LFO speed"…) as stable C strings
const char* philterName (int unit, const char* field)
{
    static std::map<std::string, std::string> names;
    auto key = "Unit " + std::to_string (unit + 1) + " " + field;
    return names.emplace (key, key).first->second.c_str();
}

Layout lovePhilterLayout()
{
    // FL's form (Fruity Love Philter_x64.dll, TSynthEditorForm 670 × 400, read from the DFM in round 173d3): the unit
    // page on the left — the eight enable boxes, the unit tabs, IN, FILTER (type, mode, ALT, ENV / CUT / RES, L / B / H
    // or GAIN), WS (ON, AMP, MIX, unipolar / bipolar), OUT (PAN, VOL, NEXT) — over the articulator editor (target,
    // part, pattern number, the curve and its LFO / envelope panel); the main panel on the right: the X / Y pad with
    // SMOOTH and the X / Y wheels, the master level, master LFO and follower (IEF) level sliders, the follower's USE1 /
    // ATT / REL, CENTER, HQ ENVELOPES and OVERSAMPLING. The page = unit (×1) + editor target (×8, nine) + articulator part (×72).
    Layout l;
    l.fl = "Fruity Love Philter";
    l.width = 670;
    l.height = 400;
    auto& v = l.items;
    constexpr int units = 8, targets = 9, shaperTarget = 7;
    const auto unitItem = [&] (LayoutItem i, int u) {
        i.page = u, i.pageModulo = units, i.pageStride = 1;
        v.push_back (std::move (i));
    };
    // --- unit page
    v.push_back (section (0, 0, 443, 400, nullptr, boxed));
    for (int u = 0; u < units; ++u) // EnableBank1…8 (right-click: solo, in the options)
        v.push_back (toggle (7.0f + 29.8f * (float) u, 8, 14, 14, philterName (u, "on"), nullptr)); // (FL: LEDs)
    v.push_back (pageDigit (3, 26, 240, 31, "1|2|3|4|5|6|7|8", 1));
    v.push_back (label (4, 59, 47, 16, "IN", boxed));
    v.push_back (label (55, 59, 235, 16, "FILTER", boxed));
    v.push_back (label (294, 59, 72, 16, "WS", boxed));
    v.push_back (label (370, 59, 69, 16, "OUT", boxed));
    v.push_back (section (4, 74, 47, 119, nullptr, boxed | raised));
    v.push_back (section (55, 74, 235, 119, nullptr, boxed | raised));
    v.push_back (section (294, 74, 72, 119, nullptr, boxed | raised));
    v.push_back (section (370, 74, 69, 119, nullptr, boxed | raised));
    v.push_back (section (68, 79, 146, 53, nullptr, boxed));
    for (int u = 0; u < units; ++u)
    {
        const auto shelf = [&] (LayoutItem i, bool gain) { // L / B / H for the plain filters, GAIN (or DRIVE) for shelves, peaking, Mango
            // (FL shot: L / B / H mix the state variable filter's outputs, so only the Chocolate type shows them)
            return gain ? when (std::move (i), philterName (u, "type"), 7.5f / 11.0f, 1.0f)
                        : when (std::move (i), philterName (u, "type"), 0.0f, 0.5f / 11.0f);
        };
        unitItem (knob (27, 161, 36, philterName (u, "input"), "VOL", 184), u);
        unitItem (stepper (72, 95, 27, 21, philterName (u, "type"), nullptr, 11), u);
        // (FL shot: two columns, OFF / SINGLE / DUAL then TRIPLE / ALT DUAL / ALT TRIPLE; the grid fills rows first)
        auto mode = radio (105, 81, 106, 48, philterName (u, "mode"), "OFF|TRIPLE|SINGLE|ALT DUAL|DUAL|ALT TRIPLE",
                           { 0.0f, 0.6f, 0.2f, 0.8f, 0.4f, 1.0f });
        mode.columns = 2;
        unitItem (mode, u);
        unitItem (toggle (246, 61, 40, 12, philterName (u, "ALT"), "ALT"), u);
        unitItem (knob (98, 161, 36, philterName (u, "envelope amount"), "ENV", 184), u);
        unitItem (knob (141, 159, 42, philterName (u, "cutoff"), "CUT", 184), u);
        unitItem (knob (185, 161, 36, philterName (u, "resonance"), "RES", 184), u);
        unitItem (shelf (slider (Item::vslider, 225, 81, 16, 96, philterName (u, "low"), "L"), false), u);
        unitItem (shelf (slider (Item::vslider, 245, 81, 16, 96, philterName (u, "band"), "B"), false), u);
        unitItem (shelf (slider (Item::vslider, 265, 81, 16, 96, philterName (u, "high"), "H"), false), u);
        unitItem (shelf (knob (253, 161, 36, philterName (u, "low"), "GAIN", 184), true), u);
        // (round 190zx, text-fit gate: "ON" beside the switch had 5 px, "..."; it sits under the switch now, as MODE does)
        unitItem (toggle (300, 98, 23, 26, philterName (u, "shaper on"), nullptr), u);
        unitItem (label (295, 124, 32, 9, "ON"), u);
        unitItem (knob (344, 101, 36, philterName (u, "shaper pre amp"), "AMP", 123), u);
        unitItem (knob (344, 161, 36, philterName (u, "shaper mix"), "MIX", 184), u);
        unitItem (toggle (300, 154, 22, 24, philterName (u, "shaper unipolar"), nullptr, boxed), u);
        unitItem (label (295, 180, 32, 9, "MODE"), u);
        unitItem (knob (392, 101, 36, philterName (u, "pan"), "PAN", 123, bipolar), u);
        unitItem (knob (392, 161, 36, philterName (u, "volume"), "VOL", 184), u);
        if (u < units - 1) // (the last unit has nothing to feed)
            unitItem (slider (Item::vslider, 417, 81, 16, 98, philterName (u, "to next"), "NEXT", bipolar), u);
    }
    // --- the articulator editor: target, part, pattern, the curve and the part's panel
    v.push_back (section (3, 197, 436, 200, nullptr, boxed | raised));
    // FL shot: nine targets (WS = the unit's shaper curve, a map with no part row or panel; WMIX = the shaper mix's
    // articulator) and the part row PAT / LFO / MOD X / MOD Y / IEF with the pattern number left of it
    v.push_back (pageDigit (4, 199, 434, 15, "PAN|VOL|CUT|RES|LOW|BAND|HIGH|WS|WMIX", units));
    for (int t = 0; t < targets; ++t)
        if (t != shaperTarget)
        {
            auto pattern = stepper (4, 216, 41, 17, "Pattern", nullptr, 9);
            auto parts = pageDigit (46, 217, 392, 15, "PAT|LFO|MOD X|MOD Y|IEF", units * targets);
            for (auto* i : { &pattern, &parts })
            {
                i->page = t, i->pageStride = units, i->pageModulo = targets;
                v.push_back (*i);
            }
        }
    v.push_back (display (4, 235, 434, 129, "lpcurve"));
    static const char* const artNames[8] = { "pan", "volume", "cutoff", "resonance", "low", "band", "high", "shaper mix" };
    for (int u = 0; u < units; ++u)
        for (int t = 0; t < targets; ++t)
        {
            if (t == shaperTarget)
                continue;
            const auto art = t < shaperTarget ? t : 7;
            const auto at = [&] (const char* field) { return philterName (u, (std::string (artNames[art]) + " " + field).c_str()); };
            const int envPage = u + units * t, lfoPage = envPage + units * targets;
            v.push_back (onPage (toggle (5, 366, 16, 16, at ("envelope on"), nullptr, boxed), envPage));
            v.push_back (onPage (toggle (114, 365, 42, 17, at ("envelope tempo"), "TEMPO"), envPage));
            v.push_back (onPage (toggle (5, 366, 16, 16, at ("LFO on"), nullptr, boxed), lfoPage));
            v.push_back (onPage (knob (33, 378, 20, at ("LFO speed"), "SPD", 393, noCaption), lfoPage));
            v.push_back (onPage (knob (56, 378, 20, at ("LFO tension"), "TNS", 393, noCaption | bipolar), lfoPage));
            v.push_back (onPage (knob (79, 378, 20, at ("LFO skew"), "SKEW", 393, noCaption | bipolar), lfoPage));
            v.push_back (onPage (knob (102, 378, 20, at ("LFO pulse width"), "PW", 393, noCaption | bipolar), lfoPage));
            for (const auto& [x, c] : { std::pair<float, const char*> { 24, "SPD" }, { 47, "TNS" }, { 68, "SKEW" }, { 93, "PW" } })
                v.push_back (onPage (label (x, 389, 22, 8, c), lfoPage));
            v.push_back (onPage (toggle (114, 365, 42, 17, at ("LFO tempo"), "TEMPO"), lfoPage));
        }
    // --- the main panel (FL's x + 443)
    constexpr float m = 443;
    v.push_back (section (m, 0, 227, 400, nullptr, boxed));
    v.push_back (label (m + 5, 2, 58, 26, "FRUITY", alignLeft));
    v.push_back (label (m + 5, 27, 65, 26, "PHILTER", alignLeft));
    v.push_back (section (m + 5, 55, 152, 242, nullptr, boxed | raised));
    v.push_back (display (m + 12, 63, 138, 138, "xy", "Mod X", "Mod Y"));
    v.push_back (toggle (m + 8, 207, 64, 15, "Smooth", "SMOOTH"));
    v.push_back (knob (m + 85, 256, 44, "Mod X", "X", 284));
    v.push_back (knob (m + 131, 256, 44, "Mod Y", "Y", 284));
    v.push_back (label (m + 8, 277, 54, 15, "Modulation", alignLeft));
    v.push_back (slider (Item::vslider, m + 161, 52, 15, 88, "Master level", nullptr, noCaption));
    v.push_back (slider (Item::vslider, m + 185, 52, 15, 88, "Master LFO", nullptr, noCaption | bipolar));
    v.push_back (slider (Item::vslider, m + 208, 52, 15, 88, "Follower level", nullptr, noCaption));
    v.push_back (label (m + 159, 141, 15, 9, "VOL"));
    v.push_back (label (m + 175, 141, 31, 9, "LFO"));
    v.push_back (label (m + 201, 141, 26, 9, "IEF"));
    v.push_back (label (m + 162, 153, 61, 18, "IEF", boxed));
    v.push_back (section (m + 162, 171, 61, 126, nullptr, boxed | raised));
    v.push_back (toggle (m + 170, 174, 47, 17, "Use unit 1", "USE1"));
    v.push_back (knob (m + 193, 211, 38, "Follower attack", "ATT", 234));
    v.push_back (knob (m + 193, 263, 38, "Follower release", "REL", 287));
    v.push_back (toggle (m + 0, 301, 61, 19, "Center", "CENTER"));
    v.push_back (toggle (m + 63, 301, 95, 19, "HQ envelopes", "HQ ENVELOPES"));
    v.push_back (stepper (m + 191, 321, 32, 20, "Oversampling", nullptr, 4));
    v.push_back (label (m + 108, 326, 79, 9, "OVERSAMPLING"));
    // the solo (FL: right-click an enable box) and the sync of pattern changes (FL's options menu)
    l.editedElsewhere = { "Solo unit", "Sync pattern changes" };
    // every articulator's switches for the patterns not shown (one pattern's at a time) live in the state too
    return l;
}

// Round 190zj (B-Distructor:4.0): each module column shows the module's own controls, as Module_x64's editor does (FL
// capture plugrest2035_190yz/flshots/distr_S1-w0.png: a Distortion module with PRE AMP, POSTGAIN, THRESHOLD, MIX, TYPE,
// CENTER, OVERSAMPLING and the algorithm menu, then IN / MIX / OUT). Which controls, their captions and places come from
// the module's descriptor table (per distortion algorithm, filter type and module kind; core/DistructorFx.h): knob boxes
// in the module's own pixels from the top of its knob area. Only the Distortion page (Fast dist, Aperture) is on an FL
// capture; the filter / chorus / amp-cabinet pages use the same table, their bottom rows (Smooth, the chorus mode and
// cabinet menus) are not FL-checked (NOTES of round 190zj).
namespace distructorui
{
struct Knob
{
    int control;          // the module control (0…48)
    const char* caption;
    float x, y, d;        // the knob's box in the module's knob area
};
struct Page
{
    int kind;             // 0 distortion, 1 filter, 2 chorus, 3 amp/cabinet
    int first, last;      // algorithms (distortion) or filter types (filter) it covers; −1 = any
    std::vector<Knob> knobs;
    int button = -1;      // the square switch at the right (Blood's X100, Fast dist's TYPE, Aperture's MODE, Abrasive's FILTER)
    const char* buttonCaption = nullptr;
};
const std::vector<Page>& pages()
{
    static const std::vector<Page> list {
        { 0, 0, 0, { { 0, TR_NOOP ("Pre band"), 12, 30, 46 }, { 1, TR_NOOP ("Color"), 77, 30, 46 }, { 2, TR_NOOP ("Pre amp"), 142, 30, 46 },
                     { 3, TR_NOOP ("Post gain"), 12, 105, 46 }, { 4, TR_NOOP ("Post filter"), 77, 105, 46 } }, 5, "X100" },
        { 0, 1, 1, { { 16, TR_NOOP ("Pre amp"), 12, 60, 62 }, { 17, TR_NOOP ("Threshold"), 142, 30, 46 }, { 18, TR_NOOP ("Postgain"), 81, 30, 46 },
                     { 19, TR_NOOP ("Mix"), 81, 105, 46 } }, 20, TR_NOOP ("Type") },
        { 0, 2, 2, { { 21, TR_NOOP ("Threshold"), 12, 50, 78 }, { 22, TR_NOOP ("Post gain"), 110, 50, 78 } } },
        { 0, 3, 13, { { 23, TR_NOOP ("Pre amp"), 65, 56, 70 }, { 24, TR_NOOP ("Asymmetry"), 12, 30, 46 }, { 25, TR_NOOP ("Wet vol"), 142, 30, 46 },
                      { 26, TR_NOOP ("Dry mix"), 12, 105, 46 }, { 27, TR_NOOP ("Filter cut"), 142, 105, 46 } } },
        { 0, 14, 14, { { 6, TR_NOOP ("Pre amp"), 34, 30, 54 }, { 7, TR_NOOP ("Crossover"), 42, 109, 38 }, { 8, TR_NOOP ("Asymmetry"), 118, 109, 38 },
                       { 9, TR_NOOP ("Threshold"), 110, 30, 54 } } },
        { 0, 15, 15, { { 10, TR_NOOP ("Pre amp"), 12, 30, 46 }, { 11, TR_NOOP ("Crossover"), 77, 30, 46 }, { 12, TR_NOOP ("Asymmetry"), 142, 30, 46 },
                       { 13, TR_NOOP ("Threshold"), 12, 105, 46 }, { 14, TR_NOOP ("Warp point"), 77, 105, 46 } }, 15, TR_NOOP ("Mode") },
        { 0, 16, 16, { { 28, TR_NOOP ("Pre amp"), 12, 30, 46 }, { 29, TR_NOOP ("Gate thresh"), 77, 30, 46 }, { 30, TR_NOOP ("Dry/wet"), 142, 30, 46 },
                       { 31, TR_NOOP ("Post gain"), 12, 105, 46 }, { 32, TR_NOOP ("Noise BP"), 77, 105, 46 } }, 33, TR_NOOP ("Filter") },
        { 0, 17, 17, { { 34, TR_NOOP ("Rate crush"), 12, 50, 78 }, { 35, TR_NOOP ("Bit crush"), 110, 50, 78 } } },
        { 1, 0, 1, { { 39, TR_NOOP ("Cutoff"), 40, 30, 118 } } },
        { 1, 2, 18, { { 39, TR_NOOP ("Cutoff"), 12, 42, 92 }, { 40, TR_NOOP ("Resonance"), 126, 58, 62 } } },
        { 1, 19, 20, { { 39, TR_NOOP ("Cutoff"), 12, 42, 92 }, { 40, TR_NOOP ("Gain"), 126, 58, 62 } } },
        { 1, 21, 21, { { 39, TR_NOOP ("Cutoff"), 12, 42, 92 }, { 40, TR_NOOP ("Resonance"), 126, 58, 62 } } },
        { 2, -1, -1, { { 43, TR_NOOP ("Delay"), 12, 51, 46 }, { 44, TR_NOOP ("Feedback"), 77, 51, 46 }, { 45, TR_NOOP ("Speed"), 142, 51, 46 },
                       { 46, TR_NOOP ("Depth"), 12, 126, 46 }, { 47, TR_NOOP ("Blur"), 77, 126, 46 }, { 48, TR_NOOP ("Color"), 142, 126, 46 } } },
        { 3, -1, -1, { { 41, TR_NOOP ("Stereo sep in"), 12, 72, 78 }, { 42, TR_NOOP ("Stereo sep out"), 110, 72, 78 } } },
    };
    return list;
}
const char* setting (int module, int s) { return distructor::stateControls()[(std::size_t) distructor::stateControlIndex (module, s)].name.c_str(); }
const char* control (int module, int c) { return distructor::stateControls()[(std::size_t) distructor::stateControlOfControl (module, c)].name.c_str(); }
// the menus' option lists ("A|B|…": names from Module_x64; not TR_NOOP lists: each word alone is translated when it
// has a translation (Distortion, Filter, Chorus, Wide, Mono, Stereo), FL's own names stay as FL shows them)
const char* joined (int count, const char* (*name) (int) noexcept)
{
    static std::map<const void*, std::string> cache;
    auto& text = cache[(const void*) name];
    if (text.empty())
        for (int i = 0; i < count; ++i)
            text += (i > 0 ? "|" : "") + std::string (name (i));
    return text.c_str();
}
} // namespace distructorui

Layout distructorLayout()
{
    using namespace distructorui;
    Layout l;
    l.fl = "Distructor";
    // round 190zz-A (190zv decision O4): FL's form as its DFM places it (Distructor_x64.dll, 924 × 385; NOTES of 190zz-A):
    // five peak meters (20 wide, x 4 + 224k), the four module columns between them (200 × 321 at x 26 + 224m), under each
    // column its bar ◀ ⚙ ▶ (y 327, 20 high), then SOFT CLIP OUTPUT and SHOW PEAKMETERS (y 358). The module pages keep
    // round 190zj's places inside their column (centred: + 2)
    l.width = 924;
    l.height = 385;
    auto& v = l.items;
    constexpr float top = 4.0f, header = 45.0f;
    // the kind (Type: 0…3, 4 = no module) as a 0…1 range; an algorithm / filter type range likewise
    const auto kindRange = [] (LayoutItem i, const char* type, int kind) { return when (std::move (i), type, (kind - 0.5f) / 4.0f, (kind + 0.5f) / 4.0f); };
    // round 190zv: FL draws each module in its kind's colour (knob arcs, power and CENTER / SMOOTH lights, the kind's
    // name and the menu text: distortion rose, filter green, chorus blue, speaker lilac; flshots/distr_A00, F00, C):
    // the editor's band colours of those hues (ui/PluginEditors.cpp reads `colour` on Distructor's toggles and menus)
    const auto tinted = [] (LayoutItem i, int kind) {
        static constexpr int colours[4] = { 0, 3, 5, 6 };
        i.colour = colours[std::clamp (kind, 0, 3)];
        return i;
    };
    for (int k = 0; k <= 4; ++k) // the peak meters (input, then each column's output), shown with SHOW PEAKMETERS
    {
        auto meter = when (display (4.0f + 224.0f * (float) k, top, 20, 346, "distrmeter"), "Show peakmeters", 0.5f, 1.0f);
        meter.steps = k;
        v.push_back (meter);
    }
    for (int m = 0; m < 4; ++m)
    {
        const auto x = 28.0f + 224.0f * (float) m, y0 = top + header;
        const auto* type = setting (m, 0);
        v.push_back (section (x - 2.0f, top, 200, 321, nullptr, boxed));
        // the bar under the column: ◀ / ▶ swap the module with its neighbour, ⚙ its menu (Remove; on an empty column "+": Add)
        auto bar = display (x - 2.0f, top + 323, 200, 20, "distrbar");
        bar.steps = m;
        v.push_back (bar);
        // the header: the module kind (a click picks another kind: a new module of it) and its power switch, in the
        // kind's colour (round 190zv: FL's kind names, DISTORTION / FILTER / CHORUS / SPEAKER, flshots/dm_kind.png; round
        // 190zz-A: "Speaker", as FL's kind menu)
        for (int kind = 0; kind < 4; ++kind)
        {
            v.push_back (tinted (kindRange (menu (x + 6, top + 10, 140, 26, type, "Distortion|Filter|Chorus|Speaker", { 0.0f, 0.25f, 0.5f, 0.75f }), type, kind), kind));
            v.push_back (tinted (kindRange (toggle (x + 152, top + 12, 38, 22, setting (m, 1), TR_NOOP ("On"), boxed), type, kind), kind));
        }
        // the knobs of each page (caption above, as FL draws them)
        for (const auto& page : pages())
        {
            const auto shown = [&] (LayoutItem i) {
                i = kindRange (std::move (i), type, page.kind);
                if (page.first >= 0)
                {
                    const auto n = page.kind == 0 ? 17.0f : 21.0f;
                    i = when (std::move (i), setting (m, page.kind == 0 ? 2 : 3), ((float) page.first - 0.5f) / n, ((float) page.last + 0.5f) / n);
                }
                return i;
            };
            for (const auto& k : page.knobs)
            {
                const auto info = distructor::stateControls()[(std::size_t) distructor::stateControlOfControl (m, k.control)];
                const auto bip = info.minimum < 0 || k.control == 7 || k.control == 8 || k.control == 11 || k.control == 12;
                v.push_back (tinted (shown (knob (x + k.x + k.d * 0.5f, y0 + k.y + k.d * 0.5f, k.d, control (m, k.control), k.caption, 0,
                                                  noCaption | (bip ? bipolar : 0u) | (k.d >= 60 ? big : 0u))), page.kind));
                v.push_back (shown (label (x + k.x + k.d * 0.5f - 34.0f, y0 + k.y - 15.0f, 68, 12, k.caption)));
            }
            if (page.button >= 0)
            {
                v.push_back (shown (label (x + 132, y0 + 100, 60, 12, page.buttonCaption)));
                v.push_back (tinted (shown (toggle (x + 152, y0 + 117, 20, 20, control (m, page.button), nullptr, boxed)), page.kind));
            }
        }
        // the row under the knobs: CENTER (distortion) or the smoothing (filter), the oversampling, then the menu of the
        // algorithm / filter type / chorus mode / cabinet
        v.push_back (tinted (kindRange (toggle (x + 8, y0 + 165, 74, 20, setting (m, 5), TR_NOOP ("Center")), type, 0), 0));
        v.push_back (tinted (kindRange (toggle (x + 8, y0 + 165, 74, 20, setting (m, 6), TR_NOOP ("Smooth")), type, 1), 1));
        for (int kind = 0; kind < 2; ++kind)
        {
            v.push_back (kindRange (label (x + 80, y0 + 167, 72, 16, TR_NOOP ("Oversampling")), type, kind));
            v.push_back (kindRange (stepper (x + 154, y0 + 165, 36, 20, setting (m, 4), nullptr, 4), type, kind));
        }
        v.push_back (tinted (kindRange (menu (x + 40, y0 + 194, 116, 22, setting (m, 2), joined (18, distructor::algorithmName)), type, 0), 0));
        v.push_back (tinted (kindRange (menu (x + 40, y0 + 194, 116, 22, setting (m, 3), joined (22, distructor::filterTypeName)), type, 1), 1));
        v.push_back (tinted (kindRange (menu (x + 40, y0 + 194, 116, 22, setting (m, 8), "Wide|Mono|Stereo"), type, 2), 2));
        v.push_back (tinted (kindRange (menu (x + 24, y0 + 194, 148, 22, setting (m, 7), joined (59, distructor::impulseName)), type, 3), 3));
        // IN / MIX / OUT (the slot parameters), captions above
        static const char* const gains[4][3] = { { "M1 In", "M1 Mix", "M1 Out" }, { "M2 In", "M2 Mix", "M2 Out" },
                                                 { "M3 In", "M3 Mix", "M3 Out" }, { "M4 In", "M4 Mix", "M4 Out" } };
        static const char* const gainCaptions[3] = { TR_NOOP ("In"), TR_NOOP ("Mix"), TR_NOOP ("Out") };
        v.push_back (when (section (x + 4, y0 + 219, 188, 52, nullptr, boxed | raised), type, 0.0f, 0.875f));
        for (int j = 0; j < 3; ++j)
        {
            const auto cx = x + 39.0f + 58.5f * (float) j;
            v.push_back (when (label (cx - 30, y0 + 223, 60, 12, gainCaptions[j]), type, 0.0f, 0.875f));
            for (int kind = 0; kind < 4; ++kind)
                v.push_back (tinted (kindRange (knob (cx, y0 + 252, 28, gains[m][j], gainCaptions[j], 0, noCaption), type, kind), kind));
        }
    }
    v.push_back (toggle (7, 358, 128, 20, "Clipper", TR_NOOP ("Soft clip output")));
    v.push_back (toggle (140, 358, 140, 20, "Show peakmeters", TR_NOOP ("Show peakmeters")));
    return l;
}
