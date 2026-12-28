#include "core/PluginLayoutSynths.h"

#include <algorithm>
#include <string>
#include <utility>

#include "core/Braid.h"
#include "core/HarmorControls.h"

// (the i18n test scans the sources for TR_NOOP: captions below are translated by the editor)
#ifndef TR_NOOP
#define TR_NOOP(text) text
#endif

namespace lynx::plugui
{
namespace
{
// --- builders: rectangles as the plugins' editor forms give them (Left, Top, Width, Height) ----------------------------

struct Page
{
    Layout l;
    std::vector<LayoutItem>& v = l.items;

    explicit Page (const char* fl, int width, int height)
    {
        l.fl = fl;
        l.width = width;
        l.height = height;
    }

    void section (float x, float y, float w, float h, const char* title, std::uint32_t style = 0)
    {
        LayoutItem i;
        i.type = Item::section;
        i.x = x, i.y = y, i.w = w, i.h = h;
        i.label = title;
        i.style = style;
        v.push_back (i);
    }

    void label (float x, float y, float w, float h, const char* text, std::uint32_t style = 0)
    {
        LayoutItem i;
        i.type = Item::label;
        i.x = x, i.y = y, i.w = w, i.h = h;
        i.label = text;
        i.style = style;
        v.push_back (i);
    }

    // a knob in the square (x, y, d, d), its caption under it
    void knob (float x, float y, float d, const char* param, const char* caption, std::uint32_t style = 0, int steps = 0)
    {
        LayoutItem i;
        i.steps = steps;
        i.type = Item::knob;
        i.x = x, i.y = y, i.w = d;
        i.h = caption != nullptr && (style & noCaption) == 0 ? d + 14.0f : d;
        i.param = param;
        i.label = caption;
        i.style = caption == nullptr ? (std::uint32_t) (style | noCaption) : style;
        v.push_back (i);
    }

    // a vertical fader in (x, y, w, h), its caption under it
    void fader (float x, float y, float w, float h, const char* param, const char* caption, std::uint32_t style = 0)
    {
        LayoutItem i;
        i.type = Item::vslider;
        i.x = x, i.y = y, i.w = w;
        i.h = caption != nullptr ? h + 14.0f : h;
        i.param = param;
        i.label = caption;
        i.style = caption == nullptr ? (std::uint32_t) (style | noCaption) : style;
        v.push_back (i);
    }

    // a horizontal slider in (x, y, w, h), its caption under it
    void hslider (float x, float y, float w, float h, const char* param, const char* caption, std::uint32_t style = 0)
    {
        LayoutItem i;
        i.type = Item::hslider;
        i.x = x, i.y = y, i.w = w;
        i.h = caption != nullptr ? h + 13.0f : h;
        i.param = param;
        i.label = caption;
        i.style = caption == nullptr ? (std::uint32_t) (style | noCaption) : style;
        v.push_back (i);
    }

    // an on / off switch: `boxed` = a push button with the caption inside (FL's VEL buttons), else an LED and the caption
    void toggle (float x, float y, float w, float h, const char* param, const char* caption, std::uint32_t style = 0)
    {
        LayoutItem i;
        i.type = Item::toggle;
        i.x = x, i.y = y, i.w = w, i.h = h;
        i.param = param;
        i.label = caption;
        i.style = style;
        v.push_back (i);
    }

    void vel (float x, float y, const char* param) { toggle (x, y, 30, 17, param, TR_NOOP ("Vel"), boxed); }

    // a choice list; with a caption, the caption sits above the box
    void menu (float x, float y, float w, float h, const char* param, const char* caption, const char* options, std::vector<float> values = {})
    {
        LayoutItem i;
        i.type = Item::menu;
        i.x = x, i.y = caption != nullptr ? y - 13.0f : y, i.w = w, i.h = caption != nullptr ? h + 13.0f : h;
        i.param = param;
        i.label = caption;
        i.options = options;
        i.values = std::move (values);
        v.push_back (i);
    }

    // segmented buttons
    void tabs (float x, float y, float w, float h, const char* param, const char* options, std::vector<float> values = {})
    {
        LayoutItem i;
        i.type = Item::tabs;
        i.x = x, i.y = y, i.w = w, i.h = h;
        i.param = param;
        i.options = options;
        i.values = std::move (values);
        v.push_back (i);
    }

    void stepper (float x, float y, float w, float h, const char* param, const char* caption, int steps)
    {
        LayoutItem i;
        i.type = Item::stepper;
        i.x = x, i.y = caption != nullptr ? y - 12.0f : y, i.w = w, i.h = caption != nullptr ? h + 12.0f : h;
        i.param = param;
        i.label = caption;
        i.steps = steps;
        v.push_back (i);
    }

    void display (float x, float y, float w, float h, const char* id, const char* param = nullptr, const char* param2 = nullptr)
    {
        LayoutItem i;
        i.type = Item::display;
        i.x = x, i.y = y, i.w = w, i.h = h;
        i.display = id;
        i.param = param;
        i.param2 = param2;
        v.push_back (i);
    }

    // the parameter's value as text
    void value (float x, float y, float w, float h, const char* param)
    {
        LayoutItem i;
        i.type = Item::value;
        i.x = x, i.y = y, i.w = w, i.h = h;
        i.param = param;
        v.push_back (i);
    }

    // the plugin's name, big and quiet
    void name (float x, float y, float w, float h, const char* text) { label (x, y, w, h, text, dim | enginePlate); }
};

// --- Harmless (Harmless_x64.dll TSynthEditorForm, 848 × 569; the keyboard strip under y = 500 left out) -------------

Layout harmlessLayout()
{
    Page p ("Harmless", 848, 492);

    // TIMBRE: low harmonics protection, the three subs, the six-band timbre EQ, colour and phase randomness
    p.section (24, 0, 222, 162, TR_NOOP ("Timbre"));
    p.fader (34, 22, 17, 83, "Low harmonics protection", TR_NOOP ("Prot"));
    p.fader (64, 22, 17, 83, "Sub harmonic 1", "1");
    p.fader (82, 22, 17, 83, "Sub harmonic 3", "3");
    p.fader (100, 22, 17, 83, "Sub harmonic 4", "4");
    p.label (60, 120, 62, 12, TR_NOOP ("Sub"), dim);
    static const char* const eq[6] = { "Timbre EQ band 1", "Timbre EQ band 2", "Timbre EQ band 3", "Timbre EQ band 4", "Timbre EQ band 5", "Timbre EQ band 6" };
    for (int i = 0; i < 6; ++i)
        p.fader (130.0f + 18.0f * (float) i, 22, 17, 83, eq[i], nullptr, bipolar);
    p.label (130, 106, 108, 12, TR_NOOP ("Timbre EQ"), dim);
    p.menu (34, 136, 150, 20, "Timbre color", TR_NOOP ("Color"),
            "Saw|Bright saw|Brighter saw|Dephased saw|Dephased saw 2|Squaretooth|Squaretooth 2|Mole|Double saw|Triple saw|Triple saw 2|Custom");
    p.knob (198, 118, 30, "Phase randomness", TR_NOOP ("Phase"), bipolar);

    // MASK: twelve harmonic mask faders, the mask mix and its LFO amount
    p.section (250, 0, 324, 74, TR_NOOP ("Harmonic mask"));
    static const char* const mask[12] = { "Harmonic mask 1", "Harmonic mask 2", "Harmonic mask 3", "Harmonic mask 4", "Harmonic mask 5", "Harmonic mask 6",
                                          "Harmonic mask 7", "Harmonic mask 8", "Harmonic mask 9", "Harmonic mask 10", "Harmonic mask 11", "Harmonic mask 12" };
    for (int i = 0; i < 12; ++i)
        p.fader (254.0f + 17.5f * (float) i, 20, 15, 50, mask[i], nullptr);
    p.knob (476, 18, 34, "Harmonic mask mix", TR_NOOP ("Mix"));
    p.knob (526, 22, 28, "Mask mix LFO amount", TR_NOOP ("LFO"), bipolar);

    // ENVELOPE: stereo tremolo, attack / decay / release with their velocity switches
    p.section (250, 78, 222, 84, TR_NOOP ("Envelope"));
    p.knob (262, 98, 30, "Stereo tremolo depth", TR_NOOP ("Trem"));
    p.knob (306, 94, 36, "Volume attack", TR_NOOP ("Att"));
    p.knob (354, 94, 36, "Volume decay", TR_NOOP ("Dec"));
    p.knob (402, 94, 36, "Volume release", TR_NOOP ("Rel"));
    p.vel (309, 142, "Velocity to attack");
    p.vel (405, 142, "Release velocity to release");

    // PLUCK: decay, its velocity switch and the three modes
    p.section (476, 78, 98, 84, TR_NOOP ("Pluck"));
    p.knob (482, 94, 34, "Pluck decay", TR_NOOP ("Decay"));
    p.vel (484, 142, "Velocity to pluck decay");
    p.toggle (520, 96, 52, 14, "Alternate pluck mode", TR_NOOP ("Alt"));
    p.toggle (520, 112, 52, 14, "Pluck uses harmonic mask", TR_NOOP ("Mask"));
    p.toggle (520, 128, 52, 14, "Pluck only on release", TR_NOOP ("Rel"));

    // VOLUME and PITCH
    p.section (578, 0, 46, 162, TR_NOOP ("Vol"));
    p.fader (591, 22, 19, 104, "Master volume", nullptr);
    p.vel (586, 142, "Velocity to volume");
    p.section (628, 0, 196, 162, TR_NOOP ("Pitch"));
    p.fader (636, 22, 19, 104, "Master pitch", TR_NOOP ("Pitch"), bipolar);
    p.fader (664, 22, 19, 104, "Detuning", TR_NOOP ("Det"), bipolar);
    p.knob (700, 20, 28, "Grittiness", TR_NOOP ("Grit"), bipolar);
    p.knob (700, 66, 28, "Vibrato depth", TR_NOOP ("Vib"));
    p.knob (700, 110, 28, "Pitch LFO amount", TR_NOOP ("LFO"), bipolar);
    p.toggle (746, 22, 72, 14, "Portamento", TR_NOOP ("Porta"));
    p.toggle (746, 40, 72, 14, "Monophonic", TR_NOOP ("Mono"));
    p.knob (752, 64, 30, "Portamento time", TR_NOOP ("Time"), bipolar);
    p.vel (787, 72, "Velocity to portamento time");

    // FILTER: the filter envelope (adaptive, attack / decay with their slopes, amount), LFO and key amounts, width,
    // frequency, resonance (amount, offset, self-oscillation), types and scales
    p.section (24, 166, 550, 128, TR_NOOP ("Filter"));
    p.toggle (32, 188, 60, 14, "Adaptive filter envelope", TR_NOOP ("Adapt"));
    p.knob (96, 182, 34, "Filter env attack", TR_NOOP ("Att"));
    p.knob (138, 182, 34, "Filter env decay", TR_NOOP ("Dec"));
    p.knob (100, 238, 28, "Filter env attack slope", TR_NOOP ("Slope"), bipolar);
    p.knob (142, 238, 28, "Filter env decay slope", TR_NOOP ("Slope"), bipolar);
    p.knob (184, 178, 44, "Filter env amount", TR_NOOP ("Env"), big | bipolar);
    p.vel (191, 246, "Velocity to filter env amount");
    p.knob (238, 186, 28, "Filter LFO amount", TR_NOOP ("LFO"), bipolar);
    p.knob (274, 186, 28, "Key to filter frequency", TR_NOOP ("Key"), bipolar);
    p.knob (312, 184, 32, "Filter width", TR_NOOP ("Width"));
    p.knob (360, 176, 48, "Filter frequency", TR_NOOP ("Freq"), big);
    p.knob (420, 180, 38, "Resonance amount", TR_NOOP ("Res"));
    p.knob (470, 186, 30, "Resonance offset", TR_NOOP ("Ofs"), bipolar);
    p.knob (510, 186, 30, "Resonance self-oscillation", TR_NOOP ("Osc"));
    p.menu (238, 260, 120, 20, "Filter type", TR_NOOP ("Type"),
            "Classic low pass|Classic band pass|Classic band stop|Classic high pass|Crude low pass|Crude band pass|Crude band stop|"
            "Crude high pass|Hill low pass|Leg low pass|Hybrid low pass|Snake low pass|Fin low pass|Leaky low pass|Phaser|Band phaser|Flat band pass");
    p.tabs (364, 262, 50, 16, "Filter scale", "Oct|Hz");
    p.menu (420, 260, 86, 20, "Resonance type", TR_NOOP ("Res type"), "Classic|Spring|Pedestal|Sedge hat|Wide bump|Double cone|Well|Wormhole|Noise");
    p.tabs (420, 282, 50, 10, "Resonance scale", "Oct|Hz");
    p.toggle (510, 236, 62, 14, "Track filter frequency motion", TR_NOOP ("Motion"));
    p.toggle (510, 252, 62, 14, "Adaptive resonance width", TR_NOOP ("Adapt"));

    // UNISON
    p.section (578, 166, 246, 128, TR_NOOP ("Unison"));
    p.stepper (590, 194, 34, 24, "Unison order", TR_NOOP ("Order"), 8);
    p.menu (590, 248, 70, 20, "Unison type", TR_NOOP ("Type"), "Classic|Uniform|Blurred");
    p.vel (630, 196, "Velocity to unison pitch thickness");
    p.fader (690, 186, 17, 88, "Unison panning", TR_NOOP ("Pan"));
    p.fader (722, 186, 17, 88, "Unison pitch thickness", TR_NOOP ("Pitch"));
    p.fader (754, 186, 17, 88, "Unison phase", TR_NOOP ("Phase"));
    p.fader (786, 186, 17, 88, "Unison variation", TR_NOOP ("Var"));

    // PHASER
    p.section (24, 298, 296, 120, TR_NOOP ("Phaser"));
    p.menu (32, 330, 64, 20, "Phaser type", TR_NOOP ("Type"), "Classic|Triangle|Eggs|Deep|Deeper|Condom|Twins|Cascade|Box|Freq");
    p.tabs (32, 370, 64, 18, "Phaser scale", "Oct|Hz");
    p.knob (104, 318, 44, "Phaser mix", TR_NOOP ("Mix"), big);
    p.knob (156, 322, 34, "Phaser width", TR_NOOP ("Width"));
    p.knob (198, 322, 34, "Phaser offset", TR_NOOP ("Offset"));
    p.knob (159, 376, 26, "Phaser width LFO amount", TR_NOOP ("LFO"), bipolar);
    p.knob (202, 376, 26, "Phaser offset LFO amount", TR_NOOP ("LFO"), bipolar);
    p.knob (240, 322, 30, "Phaser motion speed", TR_NOOP ("Speed"), bipolar);
    p.knob (280, 322, 30, "Key to phaser offset", TR_NOOP ("Key"), bipolar);

    // HARMONIZER
    p.section (324, 298, 286, 120, TR_NOOP ("Harmonizer"));
    p.knob (334, 318, 44, "Harmonizer mix", TR_NOOP ("Mix"), big);
    p.knob (386, 322, 34, "Harmonizer width", TR_NOOP ("Width"));
    p.knob (389, 376, 26, "Harmonizer width LFO amount", TR_NOOP ("LFO"), bipolar);
    p.vel (424, 380, "Velocity to harmonizer width");
    p.knob (430, 322, 30, "Harmonizer strength", TR_NOOP ("Str"));
    p.menu (472, 332, 132, 20, "Harmonizer type", TR_NOOP ("Type"), "Oct up|Oct up +1|Oct up +2|Harm up|Harm up +1");
    p.menu (472, 376, 132, 20, "Harmonizer position", TR_NOOP ("Position"), "Pre-filter|Pre-phaser|Pre-pluck|Final");

    // LFO
    p.section (614, 298, 210, 120, TR_NOOP ("LFO"));
    p.menu (622, 330, 104, 20, "LFO shape", TR_NOOP ("Shape"),
            "Sine|Smooth saw|Smooth pulse|Saw|Pulse|Stairs|Triangle|Sickle|Multisine|Filter envelope|Filter frequency|Voice random|Velocity|Pitch");
    p.toggle (622, 370, 100, 14, "Global LFO", TR_NOOP ("Global"));
    p.knob (734, 324, 30, "LFO attack", TR_NOOP ("Att"));
    p.knob (772, 318, 44, "LFO speed", TR_NOOP ("Speed"), big | bipolar);

    // EFFECTS: chorus, delay, reverb, compressor; threaded and quality
    p.section (24, 422, 800, 66, TR_NOOP ("Effects"));
    p.menu (32, 452, 92, 20, "Chorus type", TR_NOOP ("Chorus"),
            "Off|Classic|Thick|Deep|Flanger|Alt flanger|Stereoized|Modulation|Surround|Vibration");
    p.knob (130, 442, 30, "Chorus mix", TR_NOOP ("Mix"));
    p.menu (174, 452, 86, 20, "Delay type", TR_NOOP ("Delay"), "Off|Classic|Ping-pong|Stereoized");
    p.knob (266, 442, 30, "Delay input level", TR_NOOP ("Vol"));
    p.knob (302, 442, 30, "Delay feedback", TR_NOOP ("Fb"));
    p.knob (338, 442, 30, "Delay time", TR_NOOP ("Time"));
    p.menu (382, 452, 100, 20, "Reverb type", TR_NOOP ("Reverb"), "Off|Classic|Large hall|Cathedral|The venue|Drum room|Small studio");
    p.knob (488, 442, 30, "Reverb wet level", TR_NOOP ("Wet"));
    p.menu (534, 452, 92, 20, "Compression type", TR_NOOP ("Comp"), "Off|Limiting|Warming|Heating|Distortion");
    p.knob (632, 442, 30, "Compression level", TR_NOOP ("Level"));
    p.toggle (680, 444, 70, 14, "High quality", TR_NOOP ("HQ"));
    p.toggle (680, 464, 70, 14, "Threaded", TR_NOOP ("Threaded"));
    return std::move (p.l);
}

// --- Fruity DX10 (Fruity DX10_x64.dll TSynthEditorForm, 536 × 340; keyboard under y = 238 left out) ----------------

Layout dx10Layout()
{
    Page p ("Fruity DX10", 536, 236);
    // MISC: waveform, coarse (octave), LFO rate, vibrato
    p.section (2, 2, 176, 89, TR_NOOP ("Misc"));
    p.knob (6, 30, 36, "Waveform", TR_NOOP ("Wave"));
    p.knob (50, 30, 36, "Coarse", TR_NOOP ("Coarse"), bipolar);
    p.knob (95, 30, 36, "LFO rate", TR_NOOP ("LFO rate"));
    p.knob (140, 30, 36, "Vibrato", TR_NOOP ("Vib"));
    // AMPLITUDE: the envelope display, attack / decay / release
    p.section (2, 93, 176, 143, TR_NOOP ("Amplitude"));
    p.display (6, 114, 170, 50, "dx10amp");
    p.knob (6, 172, 36, "Attack", TR_NOOP ("Att"));
    p.knob (50, 172, 36, "Decay", TR_NOOP ("Dec"));
    p.knob (95, 172, 36, "Release", TR_NOOP ("Rel"));
    // MODULATION 1 and 2: coarse, fine, velocity sensitivity (Mod thru on the first), the envelope and its knobs
    p.section (180, 2, 176, 201, TR_NOOP ("Modulation 1"));
    p.knob (185, 30, 36, "Mod 1 coarse", TR_NOOP ("Coarse"));
    p.knob (228, 30, 36, "Mod 1 fine", TR_NOOP ("Fine"));
    p.knob (273, 30, 36, "Mod 1 velocity", TR_NOOP ("Vel sens"));
    p.knob (317, 30, 36, "Mod thru", TR_NOOP ("Thru"));
    p.display (184, 86, 170, 50, "dx10mod1");
    p.knob (185, 142, 36, "Mod 1 init", TR_NOOP ("Init"));
    p.knob (228, 142, 36, "Mod 1 time", TR_NOOP ("Time"));
    p.knob (273, 142, 36, "Mod 1 sustain", TR_NOOP ("Sus"));
    p.knob (317, 142, 36, "Mod 1 release", TR_NOOP ("Rel"));
    p.section (358, 2, 176, 201, TR_NOOP ("Modulation 2"));
    p.knob (363, 30, 36, "Mod 2 coarse", TR_NOOP ("Coarse"));
    p.knob (407, 30, 36, "Mod 2 fine", TR_NOOP ("Fine"));
    p.knob (452, 30, 36, "Mod 2 velocity", TR_NOOP ("Vel sens"));
    p.display (362, 86, 170, 50, "dx10mod2");
    p.knob (362, 142, 36, "Mod 2 init", TR_NOOP ("Init"));
    p.knob (406, 142, 36, "Mod 2 time", TR_NOOP ("Time"));
    p.knob (450, 142, 36, "Mod 2 sustain", TR_NOOP ("Sus"));
    p.knob (495, 142, 36, "Mod 2 release", TR_NOOP ("Rel"));
    p.section (180, 205, 354, 31, nullptr, boxed);
    p.name (186, 207, 340, 27, "Fruity DX10  FM synth");
    return std::move (p.l);
}

// --- SimSynth (SimSynth_x64.dll TSynthEditorForm, 562 × 376; the preview keyboard at the bottom left left out) -------

Layout simSynthLayout()
{
    Page p ("SimSynth", 562, 376);
    // the three oscillators: on, wave, shape (pulse width), coarse, fine, level, LFO and envelope to pitch, +1 / +2
    // octave layers and WARM (unison); ring modulation on the first
    static const char* const on[3] = { "Osc 1 on", "Osc 2 on", "Osc 3 on" };
    static const char* const wave[3] = { "Osc 1 wave", "Osc 2 wave", "Osc 3 wave" };
    static const char* const shape[3] = { "Osc 1 shape", "Osc 2 shape", "Osc 3 shape" };
    static const char* const coarse[3] = { "Osc 1 coarse", "Osc 2 coarse", "Osc 3 coarse" };
    static const char* const fine[3] = { "Osc 1 fine", "Osc 2 fine", "Osc 3 fine" };
    static const char* const level[3] = { "Osc 1 level", "Osc 2 level", "Osc 3 level" };
    static const char* const lfo[3] = { "Osc 1 LFO", "Osc 2 LFO", "Osc 3 LFO" };
    static const char* const env[3] = { "Osc 1 envelope", "Osc 2 envelope", "Osc 3 envelope" };
    static const char* const oct1[3] = { "Osc 1 +1 octave", "Osc 2 +1 octave", "Osc 3 +1 octave" };
    static const char* const oct2[3] = { "Osc 1 +2 octaves", "Osc 2 +2 octaves", "Osc 3 +2 octaves" };
    static const char* const warm[3] = { "Osc 1 warm", "Osc 2 warm", "Osc 3 warm" };
    static const char* const titles[3] = { TR_NOOP ("Osc 1"), TR_NOOP ("Osc 2"), TR_NOOP ("Osc 3") };
    for (int o = 0; o < 3; ++o)
    {
        const auto y = 97.0f * (float) o;
        p.section (2, y + 2, 326, 92, titles[o]);
        p.toggle (60, y + 4, 28, 14, on[o], nullptr);
        p.tabs (94, y + 20, 161, 18, wave[o], "Pulse|Cos|Tri|Noise|Sine", { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f });
        p.knob (8, y + 44, 30, shape[o], TR_NOOP ("Shape"));
        p.knob (51, y + 44, 30, coarse[o], TR_NOOP ("Coarse"), bipolar);
        p.knob (94, y + 44, 30, fine[o], TR_NOOP ("Fine"), bipolar);
        p.knob (137, y + 44, 30, level[o], TR_NOOP ("Level"));
        p.knob (180, y + 44, 30, lfo[o], TR_NOOP ("LFO"), bipolar);
        p.knob (223, y + 44, 30, env[o], TR_NOOP ("Env"), bipolar);
        p.toggle (264, y + 44, 30, 16, oct1[o], "+1", boxed);
        p.toggle (294, y + 44, 30, 16, oct2[o], "+2", boxed);
        p.toggle (264, y + 64, 60, 16, warm[o], TR_NOOP ("Warm"), boxed);
    }
    p.toggle (262, 20, 64, 16, "Ring mod 1 x 2", TR_NOOP ("Ring 1x2"), boxed);

    // AMP: the envelope display, attack / decay / sustain / release, velocity to volume
    p.section (332, 2, 228, 92, TR_NOOP ("Amp"));
    p.display (342, 19, 208, 20, "simamp");
    p.knob (347, 42, 30, "Attack", TR_NOOP ("Att"));
    p.knob (390, 42, 30, "Decay", TR_NOOP ("Dec"));
    p.knob (433, 42, 30, "Sustain", TR_NOOP ("Sus"));
    p.knob (476, 42, 30, "Release", TR_NOOP ("Rel"));
    p.knob (519, 42, 30, "Velocity to volume", TR_NOOP ("Vel"));

    // SVF: on, the filter envelope (display and knobs), its amount, LFO, key tracking, track amp, cutoff, emphasis,
    // high and band pass mix
    p.section (332, 98, 228, 190, TR_NOOP ("Filter"));
    p.toggle (380, 101, 28, 14, "Filter on", nullptr);
    p.display (342, 116, 208, 20, "simfilt");
    p.knob (347, 140, 30, "Filter attack", TR_NOOP ("Att"));
    p.knob (390, 140, 30, "Filter decay", TR_NOOP ("Dec"));
    p.knob (433, 140, 30, "Filter sustain", TR_NOOP ("Sus"));
    p.knob (476, 140, 30, "Filter release", TR_NOOP ("Rel"));
    p.knob (519, 140, 30, "Filter envelope", TR_NOOP ("Env"), bipolar);
    p.knob (347, 190, 30, "Filter LFO", TR_NOOP ("LFO"), bipolar);
    p.knob (390, 190, 30, "Key tracking", TR_NOOP ("Kb"));
    p.toggle (436, 196, 118, 16, "Filter tracks amp envelope", TR_NOOP ("Track amp"), boxed);
    p.knob (347, 240, 30, "Cutoff", TR_NOOP ("Cut"));
    p.knob (390, 240, 30, "Emphasis", TR_NOOP ("Emph"));
    p.knob (433, 240, 30, "High pass", TR_NOOP ("High"));
    p.knob (476, 240, 30, "Band pass", TR_NOOP ("Band"));

    // LFO: on, shape, rate, delay, retrigger; chorus
    p.section (332, 292, 186, 82, TR_NOOP ("LFO"));
    p.toggle (380, 295, 28, 14, "LFO on", nullptr);
    p.tabs (426, 318, 88, 16, "LFO shape", "Sq|Saw|Tri|S&H", { 0.0f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f });
    p.knob (347, 320, 30, "LFO rate", TR_NOOP ("Rate"));
    p.knob (390, 320, 30, "LFO delay", TR_NOOP ("Delay"));
    p.toggle (426, 342, 88, 16, "LFO retrigger", TR_NOOP ("Retrigger"), boxed);
    p.section (522, 292, 38, 82, nullptr, boxed);
    p.toggle (525, 300, 32, 66, "Chorus", TR_NOOP ("Ch"), boxed);
    p.name (6, 296, 320, 74, "SimSynth");
    return std::move (p.l);
}
// --- Ogun / Autogun (Ogun_x64.dll TSynthEditorForm, 560 × 640): master, modulation X/Y, timbre, unison, filter, the
// output EQ and the effects row (the articulator editor's curves are not edited in LYNX) ------------------------------

Layout ogunLayout (bool autogun)
{
    Page p (autogun ? "Autogun" : "Ogun", 560, 436);
    p.section (4, 0, 92, 96, TR_NOOP ("Master"));
    p.fader (11, 18, 20, 58, "Master volume", TR_NOOP ("Vol"));
    p.fader (40, 18, 20, 58, "Coarse pitch", TR_NOOP ("Crs"), bipolar);
    p.fader (69, 18, 20, 58, "Fine pitch", TR_NOOP ("Fine"), bipolar);
    p.section (98, 0, 216, 96, TR_NOOP ("Modulation"));
    p.display (104, 18, 74, 74, "xy", "Modulation X", "Modulation Y");
    p.knob (188, 18, 22, "Modulation X", "X");
    p.knob (188, 56, 22, "Modulation Y", "Y");
    p.stepper (240, 36, 66, 22, "Quality", TR_NOOP ("Quality"), 4);
    p.section (318, 0, 238, 96, nullptr, boxed);
    p.name (326, 8, 222, 50, autogun ? "Autogun" : "Ogun");
    if (autogun)
        p.knob (500, 54, 34, "Magic dust", TR_NOOP ("Dust"));

    // TIMBRE: richness, pre-decay, decay, release, fullness, morph, the two seeds
    p.section (4, 100, 230, 116, TR_NOOP ("Timbre"));
    p.fader (12, 122, 20, 70, "Richness", TR_NOOP ("Rich"));
    p.fader (39, 122, 20, 70, "Pre-decay", TR_NOOP ("Pre"));
    p.fader (66, 122, 20, 70, "Decay time", TR_NOOP ("Dec"));
    p.fader (93, 122, 20, 70, "Release time", TR_NOOP ("Rel"));
    p.fader (120, 122, 20, 70, "Fullness", TR_NOOP ("Full"), bipolar);
    p.fader (150, 122, 20, 70, "Morph", TR_NOOP ("Morph"));
    p.stepper (184, 136, 44, 22, "Seed 2", TR_NOOP ("Seed 2"), 9999);
    p.stepper (184, 182, 44, 22, "Seed 1", TR_NOOP ("Seed 1"), 9999);
    // UNISON
    p.section (238, 100, 156, 116, TR_NOOP ("Unison"));
    p.stepper (246, 136, 30, 22, "Unison order", TR_NOOP ("Ord"), 8);
    p.fader (284, 122, 20, 70, "Unison panning", TR_NOOP ("Pan"));
    p.fader (310, 122, 20, 70, "Unison volume", TR_NOOP ("Vol"));
    p.fader (336, 122, 20, 70, "Unison pitch", TR_NOOP ("Pitch"));
    p.fader (362, 122, 20, 70, "Unison phase", TR_NOOP ("Phase"));
    // FILTER (round 190xx, FL 2026's window r169h/fl-ogun-x0.png): the type row LP / BP / BS / HP and the order row OF /
    // x1 / x2 / x3 at the top right, FLAT at the bottom left, the cutoff and resonance knobs
    p.section (398, 100, 158, 116, TR_NOOP ("Filter"));
    // (the rows under the section's centred title, where LYNX's sections start their controls)
    p.tabs (448, 116, 104, 14, "Filter type", "LP|BP|BS|HP");
    p.tabs (448, 131, 104, 14, "Filter order", "OF|x1|x2|x3");
    p.toggle (402, 194, 40, 16, "Filter flat", TR_NOOP ("Flat"), boxed);
    p.knob (452, 152, 40, "Filter frequency", TR_NOOP ("Freq"), big);
    p.knob (506, 158, 32, "Filter resonance", TR_NOOP ("Res"));
    // EQ: three bands (level fader, frequency and width knobs), a strip across the page where FL has the articulator
    // editor and the EQ column (round 172a: the articulators' curves are not editable in LYNX, so no panel for them)
    p.section (4, 220, 552, 98, TR_NOOP ("EQ"));
    static const char* const lv[3] = { "EQ band 1 level", "EQ band 2 level", "EQ band 3 level" };
    static const char* const fq[3] = { "EQ band 1 freq", "EQ band 2 freq", "EQ band 3 freq" };
    static const char* const bw[3] = { "EQ band 1 width", "EQ band 2 width", "EQ band 3 width" };
    static const char* const band[3] = { "1", "2", "3" };
    for (int k = 0; k < 3; ++k)
    {
        const auto x = 40.0f + 180.0f * (float) k;
        p.fader (x, 240, 20, 56, lv[k], band[k], bipolar);
        p.knob (x + 40, 250, 32, fq[k], TR_NOOP ("Freq"));
        p.knob (x + 88, 250, 32, bw[k], TR_NOOP ("Width"));
    }
    // EFFECTS: chorus, delay, reverb
    p.section (4, 322, 168, 114, TR_NOOP ("Chorus"));
    p.stepper (8, 354, 26, 22, "Chorus order", TR_NOOP ("Ord"), 9);
    p.fader (38, 340, 18, 74, "Chorus depth", TR_NOOP ("Dep"));
    p.fader (60, 340, 18, 74, "Chorus speed", TR_NOOP ("Spd"));
    p.fader (82, 340, 18, 74, "Chorus delay", TR_NOOP ("Del"));
    p.fader (104, 340, 18, 74, "Chorus spread", TR_NOOP ("Spr"));
    p.fader (126, 340, 18, 74, "Chorus cross", TR_NOOP ("Crs"), bipolar);
    p.fader (148, 340, 18, 74, "Chorus mix", TR_NOOP ("Mix"), bipolar);
    p.section (176, 322, 160, 114, TR_NOOP ("Delay"));
    p.stepper (184, 354, 40, 22, "Delay feedback mode", TR_NOOP ("Mode"), 3);
    // (round 170i3: the delay and reverb run only with these switches on; FL's Plugin database Ogun: delay off, reverb on)
    p.toggle (184, 384, 48, 16, "Delay on", TR_NOOP ("On"), boxed);
    p.toggle (184, 406, 48, 16, "Delay tempo sync", TR_NOOP ("Tempo"), boxed);
    p.fader (240, 340, 18, 74, "Delay feedback", TR_NOOP ("Fb"));
    p.fader (262, 340, 18, 74, "Delay time", TR_NOOP ("Time"));
    p.fader (284, 340, 18, 74, "Delay stereo offset", TR_NOOP ("Ofs"), bipolar);
    p.fader (306, 340, 18, 74, "Delay volume", TR_NOOP ("Vol"), bipolar);
    p.section (340, 322, 216, 114, TR_NOOP ("Reverb"));
    p.stepper (346, 354, 26, 22, "Reverb color", TR_NOOP ("Col"), 4);
    p.toggle (344, 384, 30, 16, "Reverb on", TR_NOOP ("On"), boxed);
    static const std::pair<const char*, const char*> rev[8] = {
        { "Reverb low cut", TR_NOOP ("LC") }, { "Reverb high cut", TR_NOOP ("HC") }, { "Reverb predelay", TR_NOOP ("Pre") },
        { "Reverb room size", TR_NOOP ("Size") }, { "Reverb diffusion", TR_NOOP ("Diff") }, { "Reverb decay", TR_NOOP ("Dec") },
        { "Reverb high damping", TR_NOOP ("HD") }, { "Reverb wet", TR_NOOP ("Wet") } };
    for (int i = 0; i < 8; ++i)
        p.fader (378.0f + 22.0f * (float) i, 340, 18, 74, rev[i].first, rev[i].second, i == 7 ? bipolar : 0);
    return std::move (p.l);
}

// --- MiniSynth (its own skin, 717 × 473 with the six page tabs: Oscillator, Amplifier, Filter, Filter Env, LFO, Effects;
// the Effects page's four units shown side by side) --------------------------------------------------------------------

Layout miniSynthLayout()
{
    Page p ("MiniSynth", 717, 400);
    p.l.pages = { TR_NOOP ("Oscillator"), TR_NOOP ("Amplifier"), TR_NOOP ("Filter"), TR_NOOP ("Filter env"), TR_NOOP ("LFO"), TR_NOOP ("Effects") };
    {
        LayoutItem t;
        t.type = Item::tabs;
        t.x = 8, t.y = 4, t.w = 701, t.h = 30;
        t.options = "Oscillator|Amplifier|Filter|Filter env|LFO|Effects";
        t.style = pageTabs;
        p.v.push_back (t);
    }
    const auto on = [&p] (int page, std::size_t from) {
        for (auto i = from; i < p.v.size(); ++i)
            p.v[i].page = page;
    };
    // OSCILLATOR
    auto from = p.v.size();
    p.section (18, 50, 300, 300, TR_NOOP ("Waveform"));
    p.menu (34, 110, 140, 26, "Osc kind", nullptr, "Saw|Saw + saw|Pulse|Square + saw|Square + square|Supersaw|Bell|Deaf saw|Saw spread|Saw spread 2",
            { 0.0f, 1.0f / 9.0f, 2.0f / 9.0f, 3.0f / 9.0f, 4.0f / 9.0f, 5.0f / 9.0f, 6.0f / 9.0f, 7.0f / 9.0f, 8.0f / 9.0f, 1.0f });
    p.knob (206, 80, 74, "Transpose", TR_NOOP ("Transpose"), bipolar | big);
    p.knob (44, 216, 74, "Osc mod", TR_NOOP ("Modifier"), big);
    p.knob (206, 216, 74, "Noise", TR_NOOP ("Noise"), big);
    p.section (362, 50, 144, 300, TR_NOOP ("Voice mode"));
    p.v.push_back ([] {
        LayoutItem r;
        r.type = Item::radio;
        r.x = 380, r.y = 80, r.w = 110, r.h = 120;
        r.param = "Voices mode";
        r.options = "Poly|Mono|Lead";
        r.values = { 0.0f, 0.5f, 1.0f };
        return r;
    }());
    p.knob (398, 230, 74, "Slide time", TR_NOOP ("Slide time"), big);
    p.section (548, 50, 130, 300, TR_NOOP ("Mod wheel"));
    p.v.push_back ([] {
        LayoutItem r;
        r.type = Item::radio;
        r.x = 562, r.y = 100, r.w = 100, r.h = 90;
        r.param = "Mod wheel destination";
        r.options = "Filter|LFO";
        r.values = { 0.0f, 1.0f };
        return r;
    }());
    p.knob (576, 230, 74, "Mod wheel amount", TR_NOOP ("Amount"), big);
    on (0, from);
    // AMPLIFIER
    from = p.v.size();
    p.section (30, 50, 330, 300, TR_NOOP ("Amplifier"));
    static const std::pair<const char*, const char*> amp[4] = { { "Attack", TR_NOOP ("Attack") }, { "Decay", TR_NOOP ("Decay") },
                                                                { "Sustain", TR_NOOP ("Sustain") }, { "Release", TR_NOOP ("Release") } };
    for (int i = 0; i < 4; ++i)
        p.fader (60.0f + 72.0f * (float) i, 78, 26, 230, amp[i].first, amp[i].second);
    p.display (390, 70, 300, 200, "ministenv", "Attack");
    on (1, from);
    // FILTER
    from = p.v.size();
    p.section (24, 50, 330, 300, TR_NOOP ("Filter"));
    p.display (40, 74, 296, 260, "xy", "Cutoff", "Resonance");
    p.section (380, 50, 300, 190, TR_NOOP ("Filter tracking"));
    p.knob (420, 90, 74, "Filter key tracking", TR_NOOP ("Keyboard"), big);
    p.knob (560, 90, 74, "Filter velocity", TR_NOOP ("Velocity"), big);
    p.knob (420, 260, 50, "Cutoff", TR_NOOP ("Cutoff"));
    p.knob (520, 260, 50, "Resonance", TR_NOOP ("Resonance"));
    on (2, from);
    // FILTER ENV
    from = p.v.size();
    p.section (24, 50, 380, 300, TR_NOOP ("Filter envelope"));
    static const std::pair<const char*, const char*> fenv[4] = { { "Filter attack", TR_NOOP ("Attack") }, { "Filter decay", TR_NOOP ("Decay") },
                                                                 { "Filter sustain", TR_NOOP ("Sustain") }, { "Filter release", TR_NOOP ("Release") } };
    for (int i = 0; i < 4; ++i)
        p.fader (56.0f + 88.0f * (float) i, 78, 26, 230, fenv[i].first, fenv[i].second);
    p.section (430, 120, 140, 150, TR_NOOP ("Amount"));
    p.knob (464, 150, 70, "Filter env amount", nullptr, bipolar | big);
    on (3, from);
    // LFO
    from = p.v.size();
    p.section (18, 50, 136, 300, TR_NOOP ("Shape"));
    p.v.push_back ([] {
        LayoutItem r;
        r.type = Item::radio;
        r.x = 30, r.y = 80, r.w = 110, r.h = 140;
        r.param = "LFO shape";
        r.options = "Sine|Saw|Square";
        r.values = { 0.0f, 0.5f, 1.0f };
        return r;
    }());
    p.section (168, 50, 136, 300, TR_NOOP ("Rate"));
    p.knob (200, 110, 72, "LFO rate", nullptr, big, 11);
    p.value (190, 200, 92, 20, "LFO rate");
    p.section (320, 50, 190, 300, TR_NOOP ("Destination"));
    p.v.push_back ([] {
        LayoutItem r;
        r.type = Item::radio;
        r.x = 340, r.y = 80, r.w = 150, r.h = 140;
        r.param = "LFO destination";
        r.options = "Filter|Frequency|Osc. modifier";
        r.values = { 0.0f, 0.5f, 1.0f };
        return r;
    }());
    p.section (526, 50, 136, 300, TR_NOOP ("Amount"));
    p.knob (558, 110, 72, "LFO amount", nullptr, bipolar | big);
    on (4, from);
    // EFFECTS: distortion, delay, chorus, phaser
    from = p.v.size();
    p.section (8, 50, 160, 300, TR_NOOP ("Distortion"));
    p.toggle (20, 74, 120, 18, "Distortion on", TR_NOOP ("On"));
    p.knob (50, 110, 56, "Overdrive", TR_NOOP ("Overdrive"));
    p.knob (50, 220, 56, "Decimator", TR_NOOP ("Decimator"));
    p.section (176, 50, 176, 300, TR_NOOP ("Delay"));
    p.toggle (188, 74, 120, 18, "Delay on", TR_NOOP ("On"));
    p.knob (190, 110, 44, "Delay time", TR_NOOP ("Time"));
    p.knob (290, 110, 44, "Delay feedback", TR_NOOP ("Feedback"));
    p.knob (190, 220, 44, "Delay filter", TR_NOOP ("Filter"));
    p.knob (290, 220, 44, "Delay mix", TR_NOOP ("Mix"));
    p.section (360, 50, 160, 300, TR_NOOP ("Chorus"));
    p.toggle (372, 74, 120, 18, "Chorus on", TR_NOOP ("On"));
    p.knob (376, 110, 44, "Chorus rate", TR_NOOP ("Rate"));
    p.knob (456, 110, 44, "Chorus depth", TR_NOOP ("Mod"));
    p.knob (416, 220, 44, "Chorus mix", TR_NOOP ("Mix"));
    p.section (528, 50, 181, 300, TR_NOOP ("Phaser"));
    p.toggle (540, 74, 120, 18, "Phaser on", TR_NOOP ("On"));
    p.knob (544, 110, 40, "Phaser speed", TR_NOOP ("Speed"), 0, 11);
    p.knob (634, 110, 40, "Phaser width", TR_NOOP ("Width"));
    p.knob (544, 210, 40, "Phaser feedback", TR_NOOP ("Feedback"));
    p.knob (634, 210, 40, "Phaser mix", TR_NOOP ("Mix"));
    p.knob (590, 280, 40, "Phaser frequency", TR_NOOP ("Freq"));
    on (5, from);
    p.name (8, 360, 200, 36, "MiniSynth");
    return std::move (p.l);
}

// --- GMS (its skin, 1065 × 414): the oscillator screen (waves read from FL, so their names only), mix / phase / unison /
// octave, modulation, filter, the two envelopes and LFOs side by side, the level envelope, channel, and the ten effects
// on pages ----------------------------------------------------------------------------------------------------------

Layout gmsLayout()
{
    Page p ("GMS", 1000, 440);
    static const char* const fx[10] = { TR_NOOP ("Distortion"), TR_NOOP ("Crusher"), TR_NOOP ("Flanger"), TR_NOOP ("Phaser"), TR_NOOP ("Low pass"),
                                        TR_NOOP ("High pass"), TR_NOOP ("Delay"), TR_NOOP ("Reverb"), TR_NOOP ("Panner"), TR_NOOP ("Trancer") };
    p.l.pages.assign (fx, fx + 10);

    // the oscillator screen
    p.section (4, 4, 432, 196, TR_NOOP ("Oscillators"));
    p.display (12, 24, 150, 84, "gmswaves");
    p.label (166, 24, 44, 12, TR_NOOP ("Pitch"), dim);
    p.label (212, 24, 44, 12, TR_NOOP ("Fine"), dim);
    static const char* const pitch[3] = { "Osc 1 pitch", "Osc 2 pitch", "Osc 3 pitch" };
    static const char* const fine[3] = { "Osc 1 detune", "Osc 2 detune", "Osc 3 detune" };
    for (int o = 0; o < 3; ++o)
    {
        p.knob (174, 38.0f + 24.0f * (float) o, 22, pitch[o], nullptr, bipolar);
        p.knob (220, 38.0f + 24.0f * (float) o, 22, fine[o], nullptr, bipolar);
    }
    p.knob (266, 30, 28, "Osc 2 mix", TR_NOOP ("Osc 2"));
    p.knob (266, 78, 28, "Osc 3 mix", TR_NOOP ("Osc 3"));
    p.knob (266, 126, 28, "Noise mix", TR_NOOP ("Noise"));
    p.knob (310, 30, 28, "Osc 2 phase offset", TR_NOOP ("Phase"));
    p.toggle (302, 78, 50, 16, "Osc 2 phase retrigger", TR_NOOP ("Retrig"), boxed);
    p.toggle (302, 98, 50, 16, "Osc 2 invert", TR_NOOP ("Inv"), boxed);
    p.knob (310, 126, 28, "Unison phase", TR_NOOP ("Unison"));
    p.toggle (302, 170, 50, 16, "Unison phase retrigger", TR_NOOP ("Retrig"), boxed);
    p.knob (356, 30, 28, "Unison voices", TR_NOOP ("Voices"), 0, 15);
    p.knob (356, 78, 28, "Unison stereo", TR_NOOP ("Stereo"));
    p.knob (356, 126, 28, "Unison detune", TR_NOOP ("Detune"));
    p.knob (398, 30, 28, "Octave", TR_NOOP ("Octave"), bipolar, 4);
    p.toggle (392, 78, 40, 16, "Mono", TR_NOOP ("Mono"), boxed);
    p.menu (12, 124, 150, 20, "Modulation kind", TR_NOOP ("Modulation"), "Off|FM|Sync", { 0.0f, 0.5f, 1.0f });
    p.fader (12, 160, 150, 16, "Modulation", nullptr);
    p.v.back().type = Item::hslider;
    p.label (12, 182, 150, 12, TR_NOOP ("Amount"), dim);

    // FILTER, ENVELOPES, LFOS
    p.section (4, 204, 120, 212, TR_NOOP ("Filter"));
    p.fader (12, 226, 18, 120, "Cutoff", TR_NOOP ("Cut"));
    p.fader (38, 226, 18, 120, "Resonance", TR_NOOP ("Res"));
    p.fader (64, 226, 18, 120, "Key tracking", TR_NOOP ("Kbd"));
    p.v.push_back ([] {
        LayoutItem r;
        r.type = Item::radio;
        r.x = 88, r.y = 290, r.w = 32, r.h = 66;
        r.param = "Filter type";
        r.options = "LP|BP|HP";
        r.values = { 0.0f, 0.5f, 1.0f };
        return r;
    }());
    static const char* const envTitles[2] = { TR_NOOP ("Envelope 1"), TR_NOOP ("Envelope 2") };
    for (int e = 0; e < 2; ++e)
    {
        static const char* const att[2] = { "Envelope 1 attack", "Envelope 2 attack" };
        static const char* const dec[2] = { "Envelope 1 decay", "Envelope 2 decay" };
        static const char* const amt[2] = { "Envelope 1 amount", "Envelope 2 amount" };
        static const char* const inv[2] = { "Envelope 1 invert", "Envelope 2 invert" };
        static const char* const dst[2] = { "Envelope 1 destination", "Envelope 2 destination" };
        const auto x = 128.0f + 124.0f * (float) e;
        p.section (x, 204, 120, 212, envTitles[e]);
        p.fader (x + 6, 226, 18, 120, att[e], TR_NOOP ("Atk"));
        p.fader (x + 30, 226, 18, 120, dec[e], TR_NOOP ("Dec"));
        p.fader (x + 54, 226, 18, 120, amt[e], TR_NOOP ("Amt"));
        p.toggle (x + 78, 226, 38, 16, inv[e], TR_NOOP ("Inv"), boxed);
        p.v.push_back ([&] {
            LayoutItem r;
            r.type = Item::radio;
            r.x = x + 78, r.y = 268, r.w = 40, r.h = 90;
            r.param = dst[e];
            r.options = "Flt|Mod|Freq|LFO";
            r.values = { 0.0f, 0.34f, 0.67f, 1.0f };
            return r;
        }());
    }
    static const char* const lfoTitles[2] = { TR_NOOP ("LFO 1"), TR_NOOP ("LFO 2") };
    for (int l = 0; l < 2; ++l)
    {
        static const char* const rate[2] = { "LFO 1 rate", "LFO 2 rate" };
        static const char* const amt[2] = { "LFO 1 amount", "LFO 2 amount" };
        static const char* const sync[2] = { "LFO 1 sync", "LFO 2 sync" };
        static const char* const retrig[2] = { "LFO 1 retrigger", "LFO 2 retrigger" };
        static const char* const inv[2] = { "LFO 1 invert", "LFO 2 invert" };
        static const char* const dst[2] = { "LFO 1 destination", "LFO 2 destination" };
        static const char* const shape[2] = { "LFO 1 shape", "LFO 2 shape" };
        const auto x = 376.0f + 150.0f * (float) l;
        p.section (x, 204, 146, 212, lfoTitles[l]);
        p.fader (x + 6, 226, 18, 120, rate[l], TR_NOOP ("Rate"));
        p.fader (x + 30, 226, 18, 120, amt[l], TR_NOOP ("Amt"));
        p.menu (x + 56, 238, 84, 18, sync[l], TR_NOOP ("Sync"), "None|Beat|Bar", { 0.0f, 0.5f, 1.0f });
        p.toggle (x + 56, 262, 40, 16, retrig[l], TR_NOOP ("Retrig"), boxed);
        p.toggle (x + 100, 262, 40, 16, inv[l], TR_NOOP ("Inv"), boxed);
        p.menu (x + 56, 298, 84, 18, dst[l], TR_NOOP ("Dest"), "Flt|Mod|Freq|Level", { 0.0f, 0.34f, 0.67f, 1.0f });
        p.menu (x + 56, 336, 84, 18, shape[l], TR_NOOP ("Shape"), "Sine|Triangle|Saw|Square", { 0.0f, 0.34f, 0.67f, 1.0f });
    }
    // LEVEL ENVELOPE and CHANNEL
    p.section (440, 4, 100, 196, TR_NOOP ("Level EG"));
    p.knob (448, 26, 30, "Amp level", TR_NOOP ("Amp"));
    p.knob (500, 26, 30, "Attack", TR_NOOP ("Att"));
    p.knob (448, 84, 30, "Decay", TR_NOOP ("Dec"));
    p.knob (500, 84, 30, "Sustain", TR_NOOP ("Sus"));
    p.knob (474, 140, 30, "Release", TR_NOOP ("Rel"));
    p.section (544, 4, 128, 196, TR_NOOP ("Channel"));
    p.fader (552, 24, 22, 130, "Master level", TR_NOOP ("Out"));
    p.knob (590, 26, 30, "Panning", TR_NOOP ("Pan"), bipolar);
    p.knob (632, 26, 30, "Pitch", TR_NOOP ("Pitch"), bipolar);
    p.knob (590, 90, 30, "Slide time", TR_NOOP ("Slide"));
    p.toggle (628, 96, 40, 16, "Slide", TR_NOOP ("On"), boxed);
    // EFFECTS: one page per unit
    p.section (676, 4, 320, 196, TR_NOOP ("Effects"));
    {
        LayoutItem t;
        t.type = Item::tabs;
        t.x = 682, t.y = 24, t.w = 308, t.h = 36;
        t.options = "Dist|Crush|Flang|Phas|LP|HP|Delay|Verb|Pan|Tranc";
        t.style = pageTabs;
        p.v.push_back (t);
    }
    static const char* const fxNames[10] = { "Distortion", "Crusher", "Flanger", "Phaser", "Low pass", "High pass", "Delay", "Reverb", "Panner", "Trancer" };
    static const char* const xNames[10] = { TR_NOOP ("Distortion"), TR_NOOP ("Crush"), TR_NOOP ("Time"), TR_NOOP ("Depth"), TR_NOOP ("Frequency"),
                                            TR_NOOP ("Frequency"), TR_NOOP ("Feedback"), TR_NOOP ("Decay"), TR_NOOP ("Panning"), TR_NOOP ("Release") };
    static const char* const yNames[10] = { TR_NOOP ("Filter"), TR_NOOP ("Filter"), TR_NOOP ("Feedback"), TR_NOOP ("Feedback"), TR_NOOP ("Bandwidth"),
                                            TR_NOOP ("Bandwidth"), TR_NOOP ("Filter"), TR_NOOP ("Damping"), TR_NOOP ("Binaural"), TR_NOOP ("Depth") };
    static std::vector<std::string> keep; // the items' parameter names ("<unit> X"...): stable storage
    if (keep.empty())
        for (int k = 0; k < 10; ++k)
            for (const char* f : { " on", " X", " Y", " LFO rate", " LFO amount", " LFO shape", " LFO sync" })
                keep.push_back (std::string (fxNames[k]) + f);
    for (int k = 0; k < 10; ++k)
    {
        const auto at = [&] (int f) { return keep[(std::size_t) (7 * k + f)].c_str(); };
        const auto from = p.v.size();
        p.toggle (690, 70, 60, 18, at (0), TR_NOOP ("On"), boxed);
        p.knob (692, 108, 40, at (1), xNames[k]);
        p.knob (752, 108, 40, at (2), yNames[k]);
        p.knob (820, 70, 30, at (3), TR_NOOP ("LFO rate"));
        p.knob (870, 70, 30, at (4), TR_NOOP ("LFO amt"), bipolar);
        p.menu (820, 136, 80, 18, at (5), TR_NOOP ("Shape"), "Sine|Triangle|Saw|Square", { 0.0f, 0.34f, 0.67f, 1.0f });
        p.menu (910, 136, 80, 18, at (6), TR_NOOP ("Sync"), "None|Beat|Bar", { 0.0f, 0.5f, 1.0f });
        for (auto i = from; i < p.v.size(); ++i)
            p.v[i].page = k;
    }
    // output EQ
    p.section (676, 204, 320, 212, TR_NOOP ("Output EQ"));
    p.toggle (686, 226, 60, 18, "Output EQ", TR_NOOP ("On"), boxed);
    static const char* const eq[5] = { "EQ band 1", "EQ band 2", "EQ band 3", "EQ band 4", "EQ band 5" };
    for (int i = 0; i < 5; ++i)
        p.fader (760.0f + 44.0f * (float) i, 230, 20, 140, eq[i], nullptr, bipolar);
    p.knob (690, 290, 34, "Pitch bend range", TR_NOOP ("Bend"), 0, 12);
    return std::move (p.l);
}

// --- Morphine (its skin, 886 × 552): the top bar (polyphony / transpose / fine, glide, velocity curve, the master
// envelope, drive and level), the noise generator, the 8-band EQ and the effects row (chorus, delay, reverb); the
// generators, morph line and modulation pages are not edited in LYNX ------------------------------------------------

Layout morphineLayout()
{
    Page p ("Morphine", 886, 368);
    p.section (4, 4, 270, 96, nullptr, boxed);
    p.name (12, 8, 122, 40, "Morphine");
    // issue #399 (round 190vd): FL's two lists of the top bar, the voices ("Mono" = one legato voice) and the glide mode
    p.menu (140, 26, 58, 18, "Polyphony", TR_NOOP ("Poly"), "Mono|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24|25|26|27|28|29|30|31|32");
    p.menu (204, 26, 62, 18, "Glide mode", TR_NOOP ("Glide mode"), "Bend VT|Held VT|Bend ST|Held ST");
    p.knob (20, 56, 28, "Transpose", TR_NOOP ("Transp"), bipolar);
    p.knob (90, 56, 28, "Fine", TR_NOOP ("Fine"), bipolar);
    p.knob (160, 56, 28, "Bend range", TR_NOOP ("Bend"));
    p.section (278, 4, 130, 96, nullptr, boxed);
    p.knob (290, 30, 34, "Glide", TR_NOOP ("Glide"));
    p.knob (350, 30, 34, "Velocity curve", TR_NOOP ("Vel crv"));
    p.section (412, 4, 320, 96, TR_NOOP ("Master envelope"));
    p.knob (430, 30, 34, "Attack", TR_NOOP ("Attack"));
    p.knob (505, 30, 34, "Decay", TR_NOOP ("Decay"));
    p.knob (580, 30, 34, "Sustain", TR_NOOP ("Sustain"));
    p.knob (655, 30, 34, "Release", TR_NOOP ("Release"));
    p.section (736, 4, 146, 96, TR_NOOP ("Master"));
    p.knob (750, 30, 34, "Overdrive", TR_NOOP ("Drive"));
    p.knob (820, 30, 34, "Master level", TR_NOOP ("Level"));

    // round 172a: the noise generator and the 8-band EQ under the top bar, the effects row under them (the generators'
    // pages are not editable in LYNX, so no panel for them)
    p.section (4, 104, 300, 128, TR_NOOP ("Noise"));
    p.knob (20, 132, 40, "Noise mix", TR_NOOP ("Mix"));
    p.knob (86, 132, 40, "Noise pan", TR_NOOP ("Pan"), bipolar);
    p.knob (152, 132, 40, "Noise velocity", TR_NOOP ("Vel"));
    p.toggle (214, 146, 74, 18, "Noise mute", TR_NOOP ("Mute"), boxed);
    p.section (308, 104, 574, 128, TR_NOOP ("Equalizer"));
    p.toggle (838, 106, 40, 14, "EQ on", TR_NOOP ("On"), boxed);
    static const std::pair<const char*, const char*> eq[8] = { { "EQ 62 Hz", "62" }, { "EQ 125 Hz", "125" }, { "EQ 250 Hz", "250" },
                                                               { "EQ 500 Hz", "500" }, { "EQ 1 kHz", "1K" }, { "EQ 2 kHz", "2K" },
                                                               { "EQ 4 kHz", "4K" }, { "EQ 8 kHz", "8K" } };
    for (int i = 0; i < 8; ++i)
        p.fader (346.0f + 68.0f * (float) i, 126, 18, 84, eq[i].first, eq[i].second, bipolar);

    p.section (4, 236, 200, 128, TR_NOOP ("Chorus"));
    p.toggle (160, 238, 40, 14, "Chorus on", TR_NOOP ("On"), boxed);
    p.knob (20, 270, 34, "Chorus depth", TR_NOOP ("Depth"));
    p.knob (86, 270, 34, "Chorus rate", TR_NOOP ("Rate"));
    p.knob (152, 270, 34, "Chorus mix", TR_NOOP ("Mix"));
    p.section (208, 236, 404, 128, TR_NOOP ("Delay"));
    p.toggle (568, 238, 40, 14, "Delay on", TR_NOOP ("On"), boxed);
    p.knob (228, 270, 34, "Delay time", TR_NOOP ("Time"));
    p.knob (304, 270, 34, "Delay stereo", TR_NOOP ("Stereo"), bipolar);
    p.knob (380, 270, 34, "Delay feedback", TR_NOOP ("Fdbk"));
    p.knob (456, 270, 34, "Delay modulation", TR_NOOP ("Mod depth"));
    p.knob (532, 270, 34, "Delay mix", TR_NOOP ("Mix"));
    p.section (616, 236, 266, 128, TR_NOOP ("Reverb"));
    p.toggle (838, 238, 40, 14, "Reverb on", TR_NOOP ("On"), boxed);
    p.knob (640, 270, 34, "Reverb decay", TR_NOOP ("Decay"));
    p.knob (722, 270, 34, "Reverb damping", TR_NOOP ("Hi-cut"));
    p.knob (804, 270, 34, "Reverb mix", TR_NOOP ("Mix"));
    return std::move (p.l);
}

// --- Harmor (round 172a): FL's part panel in its order — TIMBRE and the level faders at the top left, BLUR / TREM,
// PRISM / HARMONIZER / VIBRATO under them, UNISON beside them, the filtering section (filter 1, filter 2 and their
// mix) on the right with PLUCK and PHASER under it, and the GLOBAL strip at the bottom with the A / B part tabs, the
// part crossfade, legato / porta, the volumes before and after the effects, pitch, LFO and the X / Y / Z controls.
// The part panel shows part A or part B (the tabs are the layout's two pages); every control is a raw FL integer of
// the saved state (core/HarmorControls.h). FL's timbre / filter shape menus, EQ, envelopes and image pages are not
// editable in LYNX, so they are left out instead of shown empty.

Layout harmorLayout()
{
    Page p ("Harmor", 1000, 430);
    p.l.pages = { "A", "B" };
    const auto n = [] (int part, int index) { return harmorui::name (part, index); };
    for (int part = 0; part < 2; ++part)
    {
        const auto first = p.v.size();
        const auto N = [&] (int index) { return n (part, index); };

        // TIMBRE: phase start / randomness, the timbre mix, the three subs, protection and clip
        p.section (4, 0, 316, 96, TR_NOOP ("Timbre"));
        p.label (12, 20, 80, 12, TR_NOOP ("Phase"), dim);
        p.knob (16, 34, 30, N (0), TR_NOOP ("Start"));
        p.knob (56, 34, 30, N (1), TR_NOOP ("Rand"), bipolar);
        p.knob (104, 26, 44, N (4), TR_NOOP ("Mix"), big);
        p.fader (170, 22, 16, 52, N (5), nullptr);
        p.fader (190, 22, 16, 52, N (6), nullptr);
        p.fader (210, 22, 16, 52, N (7), nullptr);
        p.label (164, 76, 68, 12, TR_NOOP ("Sub"), dim);
        p.fader (248, 22, 16, 52, N (8), TR_NOOP ("Prot"));
        p.fader (284, 22, 16, 52, N (9), TR_NOOP ("Clip"));
        // the part's levels: FX send, volume, volume envelope amount, auto gain
        p.section (324, 0, 178, 96, TR_NOOP ("Level"));
        p.fader (338, 22, 16, 52, N (10), TR_NOOP ("FX"), bipolar);
        p.fader (370, 22, 16, 52, N (11), TR_NOOP ("Vol"));
        p.fader (402, 22, 16, 52, N (12), TR_NOOP ("Env"));
        p.knob (446, 32, 34, N (13), TR_NOOP ("Auto"));

        // BLUR (mix, time attack / decay, harmonic) and TREM (depth, stereo gap)
        p.section (4, 100, 214, 92, TR_NOOP ("Blur"));
        p.knob (16, 126, 30, N (20), TR_NOOP ("Mix"));
        p.knob (62, 126, 30, N (21), TR_NOOP ("Att"));
        p.knob (108, 126, 30, N (22), TR_NOOP ("Dec"));
        p.knob (166, 122, 36, N (23), TR_NOOP ("Harm"));
        p.section (222, 100, 116, 92, TR_NOOP ("Trem"));
        p.knob (238, 126, 30, N (17), TR_NOOP ("Depth"));
        p.knob (290, 126, 30, N (19), TR_NOOP ("Gap"));

        // PRISM, HARMONIZER (amount, width, strength), VIBRATO (depth, speed)
        p.section (4, 196, 76, 92, TR_NOOP ("Prism"));
        p.knob (22, 220, 38, N (26), TR_NOOP ("Amt"), bipolar);
        p.section (84, 196, 150, 92, TR_NOOP ("Harmonizer"));
        p.knob (94, 220, 38, N (27), TR_NOOP ("Amt"));
        p.knob (144, 224, 30, N (28), TR_NOOP ("Width"));
        p.knob (190, 224, 30, N (29), TR_NOOP ("Str"));
        p.section (238, 196, 100, 92, TR_NOOP ("Vibrato"));
        p.knob (250, 224, 30, N (45), TR_NOOP ("Depth"));
        p.knob (296, 224, 30, N (46), TR_NOOP ("Speed"));

        // UNISON: order, type, alternate phase; pitch, panning and phase faders
        p.section (342, 100, 160, 188, TR_NOOP ("Unison"));
        // (round 192c: 26 apart and 4 further left, the menu 4 narrower: "Phase" ended on the section's border)
        p.stepper (350, 138, 40, 22, N (34), TR_NOOP ("Order"), 8);
        p.menu (350, 190, 64, 20, N (35), TR_NOOP ("Type"), "Classic|Blurred|Uniform|Random|Hz");
        p.toggle (350, 222, 64, 14, N (36), TR_NOOP ("Alt"));
        p.fader (422, 122, 16, 130, N (38), TR_NOOP ("Pitch"));
        p.fader (448, 122, 16, 130, N (37), TR_NOOP ("Pan"));
        p.fader (474, 122, 16, 130, N (39), TR_NOOP ("Phase"), bipolar);

        // the filtering section: per filter the adaptive envelope and scale, envelope amount, key tracking, width and
        // frequency, then its resonance (amount, width, offset, scale, adaptive width); self-oscillation on filter 1,
        // the filter 1 / 2 mix on filter 2
        for (int f = 0; f < 2; ++f)
        {
            const auto y = f == 0 ? 0.0f : 100.0f;
            const auto o = 12 * f;
            p.section (506, y, 490, f == 0 ? 96.0f : 92.0f, f == 0 ? TR_NOOP ("Filter 1") : TR_NOOP ("Filter 2"));
            p.toggle (516, y + 26, 62, 14, N (51 + o), TR_NOOP ("Adapt"));
            p.tabs (516, y + 48, 62, 16, N (53 + o), "Oct|Hz");
            p.knob (590, y + 22, 40, N (56 + o), TR_NOOP ("Env"), big | bipolar);
            p.knob (642, y + 28, 30, N (55 + o), TR_NOOP ("Key"), bipolar);
            p.knob (684, y + 28, 30, N (54 + o), TR_NOOP ("Width"));
            p.knob (726, y + 20, 46, N (52 + o), TR_NOOP ("Freq"), big);
            p.knob (786, y + 24, 38, N (57 + o), TR_NOOP ("Res"));
            p.knob (834, y + 28, 30, N (59 + o), TR_NOOP ("Width"));
            p.knob (874, y + 28, 30, N (60 + o), TR_NOOP ("Ofs"), bipolar);
            p.tabs (912, y + 26, 40, 16, N (58 + o), "Oct|Hz");
            p.toggle (912, y + 48, 40, 14, N (61 + o), TR_NOOP ("Adapt"));
            p.knob (958, y + 28, 30, N (f == 0 ? 62 : 74), f == 0 ? TR_NOOP ("Osc") : TR_NOOP ("Mix"), f == 0 ? 0 : bipolar);
        }

        // PLUCK (time) and PHASER (scale, mix, width, offset, speed, key tracking)
        p.section (506, 196, 100, 92, TR_NOOP ("Pluck"));
        p.knob (534, 218, 44, N (75), TR_NOOP ("Time"), big);
        p.section (610, 196, 386, 92, TR_NOOP ("Phaser"));
        p.tabs (622, 232, 80, 18, N (77), "Oct|Hz|Harm");
        p.knob (716, 216, 44, N (76), TR_NOOP ("Mix"), big);
        p.knob (786, 222, 30, N (78), TR_NOOP ("Width"));
        p.knob (840, 222, 30, N (79), TR_NOOP ("Ofs"));
        p.knob (894, 222, 30, N (80), TR_NOOP ("Speed"), bipolar);
        p.knob (948, 222, 30, N (81), TR_NOOP ("Key"), bipolar);

        for (auto i = first; i < p.v.size(); ++i)
            p.v[i].page = part;
    }

    // GLOBAL: the part tabs and crossfade, legato / velocity / porta, the volumes before and after the effects, pitch,
    // LFO, the X / Y / Z pad; FX: the rack's delay and reverb (FL's FX page, the units with an on switch)
    p.section (4, 292, 636, 134, TR_NOOP ("Global"));
    p.label (16, 314, 80, 12, TR_NOOP ("Part"), dim);
    {
        LayoutItem t;
        t.type = Item::tabs;
        t.x = 16, t.y = 330, t.w = 80, t.h = 26;
        t.options = "A|B";
        t.style = pageTabs;
        p.v.push_back (t);
    }
    p.hslider (12, 370, 88, 22, n (-1, 10), "A / B");
    p.toggle (130, 324, 86, 16, n (-1, 4), TR_NOOP ("Legato"));
    p.toggle (130, 348, 86, 16, n (-1, 6), TR_NOOP ("Vel"));
    p.toggle (130, 372, 86, 16, n (-1, 5), TR_NOOP ("Porta"));
    p.fader (246, 316, 18, 82, n (-1, 11), TR_NOOP ("Pre"));
    p.fader (280, 316, 18, 82, n (-1, 12), TR_NOOP ("Post"));
    p.fader (314, 316, 18, 82, n (-1, 14), TR_NOOP ("Pitch"), bipolar);
    p.knob (354, 330, 34, n (-1, 15), TR_NOOP ("LFO"));
    p.display (420, 314, 104, 104, "xy", n (-1, 0), n (-1, 1));
    p.knob (544, 318, 28, n (-1, 0), "X");
    p.knob (544, 372, 28, n (-1, 1), "Y");
    p.knob (590, 318, 28, n (-1, 2), "Z");
    p.section (644, 292, 352, 134, TR_NOOP ("FX"));
    p.toggle (658, 316, 80, 16, n (-1, 39), TR_NOOP ("Delay"));
    p.knob (660, 340, 30, n (-1, 41), TR_NOOP ("Fdbk"));
    p.knob (706, 340, 30, n (-1, 44), TR_NOOP ("Vol"));
    p.toggle (762, 316, 80, 16, n (-1, 22), TR_NOOP ("Reverb"));
    p.knob (764, 340, 30, n (-1, 31), TR_NOOP ("Wet"));
    p.name (816, 372, 172, 44, "Harmor");
    return std::move (p.l);
}
// --- Braid (round 192c; LYNX's own synth, core/Braid.h): engine A on the left, B on the right, a row for each part, what both
// share in a strip below. Each of the 124 parameters has its control; the caption is the short name (its row says the rest), the
// tooltip, the automation and the links keep the whole one --------------------------------------------------------------

Layout braidLayout()
{
    namespace e = braid::eng;
    static const std::vector<std::string> names = [] {
        std::vector<std::string> all;
        for (int i = 0; i < braid::paramCount; ++i)
            all.push_back (braid::paramName (i));
        return all;
    }();
    const auto n = [] (int index) { return names[(std::size_t) index].c_str(); };
    const auto list = [] (int count, const char* (*name) (int) noexcept) {
        std::string s;
        for (int i = 0; i < count; ++i)
            s += (i > 0 ? "|" : "") + std::string (name (i));
        return s;
    };
    static const std::string oscTypes = list (braid::oscTypeCount, braid::oscTypeName), filterTypes = list (braid::filterTypeCount, braid::filterTypeName),
                             lfoTypes = list (braid::lfoGenCount, braid::lfoGenName), effects = list (braid::lfoFxCount, braid::lfoFxName),
                             waves = list (braid::lfo2WaveCount, braid::lfo2WaveName);
    static const char* const loops = "None|Trigger|Loop|AD Loop";

    constexpr float half = 490.0f, row = 66.0f, step = 68.0f, top = 20.0f, strip = top + 7.0f * step + 6.0f;
    Page p ("Braid", 988, (int) (strip + row));
    const auto knob = [&p, &n] (float x, float y, int index, const char* caption, std::uint32_t style = 0) {
        p.knob (x + 8, y + 15, 24, n (index), caption, style); // (a cell of 40, the value under the caption)
        p.value (x + 1, y + 54, 38, 10, n (index));
    };
    for (int k = 0; k < 2; ++k)
    {
        const auto x = k == 0 ? 0.0f : 498.0f;
        const auto b = braid::engineBase (k);
        // every item from `from` on does nothing while `index` is within [low, high)
        const auto idle = [&p, &n] (std::size_t from, int index, float low, float high) {
            for (auto i = from; i < p.v.size(); ++i)
                if (p.v[i].type != Item::section)
                    p.v[i].idle2Param = n (index), p.v[i].idle2Min = low, p.v[i].idle2Max = high;
        };
        const auto part = [&] (int r, const char* title) {
            const auto y = top + step * (float) r;
            p.section (x + 4, y, half - 8, row, title, raised);
            return y;
        };
        const auto wide = [x] (int column) { return x + 124.0f + 40.0f * (float) column; }; // (beside a list of 106)
        const auto close = [x] (int column) { return x + 80.0f + 40.0f * (float) column; }; // (beside a list of 62)

        p.section (x, 0, half, strip - 4, k == 0 ? TR_NOOP ("Engine A") : TR_NOOP ("Engine B"));
        p.toggle (x + half - 56, 3, 52, 14, n (b + e::on), TR_NOOP ("On"));
        const auto first = p.v.size();

        auto y = part (0, TR_NOOP ("Oscillator"));
        p.menu (x + 10, y + 29, 106, 14, n (b + e::oscType), TR_NOOP ("Type"), oscTypes.c_str());
        p.toggle (x + 10, y + 48, 62, 14, n (b + e::keytrack), TR_NOOP ("Key track"));
        p.toggle (x + 74, y + 48, 44, 14, n (b + e::oscReset), TR_NOOP ("Reset"));
        knob (wide (0), y, b + e::oscMacro1, TR_NOOP ("Macro 1"));
        knob (wide (1), y, b + e::oscMacro2, TR_NOOP ("Macro 2"));
        knob (wide (3), y, b + e::transpose, TR_NOOP ("Transpose"), bipolar);
        knob (wide (4) + 10, y, b + e::octaves, TR_NOOP ("Octave"), bipolar);
        knob (wide (5) + 20, y, b + e::degrees, TR_NOOP ("Degrees"), bipolar);
        knob (wide (6) + 30, y, b + e::detune, TR_NOOP ("Detune"), bipolar);

        y = part (1, TR_NOOP ("Filter"));
        auto from = p.v.size();
        p.menu (x + 10, y + 29, 106, 14, n (b + e::filterType), TR_NOOP ("Type"), filterTypes.c_str());
        knob (wide (0), y, b + e::filterFreq, TR_NOOP ("Freq"));
        knob (wide (1), y, b + e::filterMacro1, TR_NOOP ("Macro 1"));
        knob (wide (2), y, b + e::filterMacro2, TR_NOOP ("Macro 2"));
        idle (from, b + e::filterOn, 0.0f, 0.5f);
        p.toggle (x + 10, y + 48, 62, 14, n (b + e::filterOn), TR_NOOP ("On"));

        // (an LFO's two rates: the one that its Sync switch leaves out is dimmed)
        const auto lfo = [&] (int sync, int retrigger, int rate, int synced, int phase) {
            p.toggle (x + 10, y + 48, 40, 14, n (b + sync), TR_NOOP ("Sync"));
            p.toggle (x + 52, y + 48, 66, 14, n (b + retrigger), TR_NOOP ("Retrigger"));
            from = p.v.size();
            knob (wide (0), y, b + rate, TR_NOOP ("Rate"));
            idle (from, b + sync, 0.5f, 1.0f);
            from = p.v.size();
            knob (wide (1), y, b + synced, TR_NOOP ("Sync rate"));
            idle (from, b + sync, 0.0f, 0.5f);
            knob (wide (2), y, b + phase, TR_NOOP ("Phase"));
        };
        y = part (2, TR_NOOP ("LFO 1"));
        p.menu (x + 10, y + 29, 106, 14, n (b + e::lfo1Gen), TR_NOOP ("Type"), lfoTypes.c_str());
        lfo (e::lfo1Sync, e::lfo1Retrig, e::lfo1Rate, e::lfo1Synced, e::lfo1Phase);
        knob (wide (3), y, b + e::lfo1Macro1, TR_NOOP ("Macro 1"));
        knob (wide (4), y, b + e::lfo1Macro2, TR_NOOP ("Macro 2"));
        const auto effect = [&] (float left, int type, int amount, const char* title) { // (its name, its list, below that its knob and value)
            p.label (left, y + 1, 74, 14, title);
            p.menu (left, y + 17, 74, 14, n (b + type), nullptr, effects.c_str());
            p.knob (left + 4, y + 35, 26, n (b + amount), nullptr);
            p.value (left + 34, y + 43, 40, 10, n (b + amount));
        };
        effect (x + 328, e::lfo1Fx1, e::lfo1Fx1Macro, TR_NOOP ("FX 1"));
        effect (x + 406, e::lfo1Fx2, e::lfo1Fx2Macro, TR_NOOP ("FX 2"));

        y = part (3, TR_NOOP ("LFO 2"));
        p.menu (x + 10, y + 29, 106, 14, n (b + e::lfo2Wave), TR_NOOP ("Wave"), waves.c_str());
        lfo (e::lfo2Sync, e::lfo2Retrig, e::lfo2Rate, e::lfo2Synced, e::lfo2Phase);

        // (both envelopes in the order they run, the same stage in the same column)
        const auto slopes = [&] (int attack, int decay, int release) {
            p.label (close (7), y + 1, 120, 14, TR_NOOP ("Slope"));
            knob (close (7), y, b + attack, TR_NOOP ("Attack"), bipolar);
            knob (close (8), y, b + decay, TR_NOOP ("Decay"), bipolar);
            knob (close (9), y, b + release, TR_NOOP ("Release"), bipolar);
        };
        y = part (4, TR_NOOP ("Amp envelope"));
        p.menu (x + 10, y + 29, 62, 14, n (b + e::ampLoop), TR_NOOP ("Loop"), loops);
        knob (close (1), y, b + e::ampAttack, TR_NOOP ("Attack"));
        knob (close (3), y, b + e::ampDecay, TR_NOOP ("Decay"));
        knob (close (4), y, b + e::ampSustain, TR_NOOP ("Sustain"));
        knob (close (5), y, b + e::ampRelease, TR_NOOP ("Release"));
        slopes (e::ampSlopeA, e::ampSlopeD, e::ampSlopeR);

        y = part (5, TR_NOOP ("Mod envelope"));
        p.menu (x + 10, y + 29, 62, 14, n (b + e::modLoop), TR_NOOP ("Loop"), loops);
        knob (close (0), y, b + e::modInitial, TR_NOOP ("Initial"));
        knob (close (1), y, b + e::modAttack, TR_NOOP ("Attack"));
        knob (close (2), y, b + e::modPeak, TR_NOOP ("Peak"));
        knob (close (3), y, b + e::modDecay, TR_NOOP ("Decay"));
        knob (close (4), y, b + e::modSustain, TR_NOOP ("Sustain"));
        knob (close (5), y, b + e::modRelease, TR_NOOP ("Release"));
        knob (close (6), y, b + e::modFinal, TR_NOOP ("Final"));
        slopes (e::modSlopeA, e::modSlopeD, e::modSlopeR);

        y = part (6, TR_NOOP ("Output"));
        p.menu (x + 10, y + 29, 106, 14, n (b + e::glideMode), TR_NOOP ("Glide"), "Portamento|Glissando");
        knob (wide (0), y, b + e::glideTime, TR_NOOP ("Glide time"));
        knob (wide (3), y, b + e::tone, TR_NOOP ("Tone"), bipolar);
        knob (wide (4) + 10, y, b + e::pan, TR_NOOP ("Pan"), bipolar);
        knob (wide (5) + 20, y, b + e::volume, TR_NOOP ("Volume"));

        for (auto i = first; i < p.v.size(); ++i) // (an engine that is off)
            if (p.v[i].type != Item::section)
                p.v[i].idleParam = n (b + e::on), p.v[i].idleMax = 0.5f;
    }

    p.section (0, strip, 882, row, TR_NOOP ("Both engines"));
    p.menu (10, strip + 29, 90, 14, n (braid::monoPoly), TR_NOOP ("Mode"), "Mono|Poly");
    p.toggle (10, strip + 48, 80, 14, n (braid::legato), TR_NOOP ("Legato"));
    knob (124, strip, braid::polyVoices, TR_NOOP ("Voices"));
    knob (194, strip, braid::stacked, TR_NOOP ("Stacked voices"));
    p.toggle (300, strip + 22, 130, 14, n (braid::linkAmp), TR_NOOP ("Link envelopes"));
    p.toggle (300, strip + 44, 130, 14, n (braid::limiter), TR_NOOP ("Limiter"));
    knob (482, strip, braid::drive, TR_NOOP ("Drive"));
    knob (562, strip, braid::spread, TR_NOOP ("Spread"));
    knob (642, strip, braid::volume, TR_NOOP ("Volume"));
    p.section (886, strip, 102, row, TR_NOOP ("Engine B only"));
    knob (917, strip, braid::bDelay, TR_NOOP ("Delay"));
    for (auto i = p.v.size() - 2; i < p.v.size(); ++i) // (its knob and value)
        p.v[i].idleParam = n (braid::engineBase (1) + e::on), p.v[i].idleMax = 0.5f;
    // the frames first: their glow would else fall on the controls listed before them, and the page could not keep them as
    // one picture (ChannelSettings' paintBase)
    std::stable_partition (p.v.begin(), p.v.end(), [] (const LayoutItem& item) { return item.type == Item::section; });
    return std::move (p.l);
}
} // namespace

const Layout* synthGroupLayout (InstrumentKind kind)
{
    static const Layout harmless = harmlessLayout(), dx10 = dx10Layout(), sim = simSynthLayout(), ogun = ogunLayout (false),
                        autogun = ogunLayout (true), mini = miniSynthLayout(), gms = gmsLayout(), morphine = morphineLayout(),
                        harmor = harmorLayout(), braidPage = braidLayout();
    switch (kind)
    {
        case InstrumentKind::harmless: return &harmless;
        case InstrumentKind::dx10: return &dx10;
        case InstrumentKind::simsynth: return &sim;
        case InstrumentKind::ogun: return &ogun;
        case InstrumentKind::autogun: return &autogun;
        case InstrumentKind::minisynth: return &mini;
        case InstrumentKind::gms: return &gms;
        case InstrumentKind::morphine: return &morphine;
        case InstrumentKind::braid: return &braidPage;
        case InstrumentKind::harmor: return &harmor; // (listed with the first designed pages in instrumentLayoutKinds)
        default: return nullptr;
    }
}

const std::vector<InstrumentKind>& synthGroupLayoutKinds()
{
    static const std::vector<InstrumentKind> kinds { InstrumentKind::harmless, InstrumentKind::dx10, InstrumentKind::simsynth, InstrumentKind::ogun,
                                                     InstrumentKind::autogun, InstrumentKind::minisynth, InstrumentKind::gms, InstrumentKind::morphine,
                                                     InstrumentKind::braid };
    return kinds;
}
} // namespace lynx::plugui
