// The graphs of round 168r's designed effect editors (core/PluginLayout168r.inc), included by ui/PluginEditors.cpp:
// - "fxresponse": the effect's measured magnitude response (core/EffectResponse.h: an impulse through a fresh instance
//   of the slot's engine with the slot's settings), for the linear filters and EQs;
// - "fxtransfer": the effect's measured output over one cycle of a full-scale sine against its input (shapers);
// - "spreadfield", "fshift", "lowlifter", "delaytaps", "reverbspace", "chorusvoices", "utilitymatrix", "rhythmcurve",
//   "pitchshift": pictures of the settings;
// - "peakmeter": the Peak Controller's three outputs scrolling (live).

#include <map>
#include <mutex>
#include <optional>

#include "core/DistructorFx.h"
#include "core/Platter.h"    // (round 190zv: "platterband")
#include "core/Soundboard.h" // (round 190zv: "soundboardbody")
#include "core/LiveHistory.h"
#include "core/EffectResponse.h"

namespace lynx::designui
{
// round 190kl (issue #197): the history advances by the time that passed (core/LiveHistory.h), 30 columns a second
struct History : livehistory::History<3, 240>
{
    using livehistory::History<3, 240>::push;
    void push (float a, float b, float c) noexcept { push (std::array<float, 3> { a, b, c }); }
};

inline bool handles (const char* id) noexcept
{
    if (id == nullptr)
        return false;
    for (const auto* d : { "fxresponse", "fxtransfer", "spreadfield", "fshift", "lowlifter", "peakmeter", "delaytaps", "reverbspace",
                           "chorusvoices", "utilitymatrix", "rhythmcurve", "pitchshift", "distructormodule", "vxgender", "platterband", "soundboardbody" })
        if (std::strcmp (id, d) == 0)
            return true;
    return false;
}

inline bool isLive (const char* id) noexcept { return id != nullptr && std::strcmp (id, "peakmeter") == 0; }

namespace detail
{
using namespace theme;

inline float freqX (double hz, juce::Rectangle<float> a)
{
    return a.getX() + a.getWidth() * (float) (std::log (juce::jlimit (20.0, 20000.0, hz) / 20.0) / std::log (1000.0));
}

inline void freqGrid (juce::Graphics& g, juce::Rectangle<float> a, float s, bool labels)
{
    g.setColour (colour::gridBeat);
    for (const auto hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        g.drawVerticalLine ((int) freqX (hz, a), a.getY(), a.getBottom());
    if (! labels)
        return;
    g.setColour (colour::textDisabled);
    g.setFont (font (juce::jmax (7.5f, 8.5f * s)));
    for (const auto hz : { 100.0, 1000.0, 10000.0 })
        g.drawText (hz >= 1000.0 ? juce::String ((int) (hz / 1000.0)) + "k" : juce::String ((int) hz),
                    juce::Rectangle<float> (28.0f * s, 11.0f * s).withCentre ({ freqX (hz, a), a.getBottom() - 6.0f * s }).toNearestInt(),
                    juce::Justification::centred, false);
}

inline void stroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float s, bool enabled)
{
    skin::glowStroke (g, p, c, juce::jmax (1.5f, 2.0f * s), enabled ? 1.0f : 0.0f);
}

inline void caption (juce::Graphics& g, juce::Rectangle<float> a, float s, const juce::String& text, juce::Justification j = juce::Justification::topLeft)
{
    g.setColour (colour::textSecondary);
    g.setFont (font (juce::jmax (8.0f, 9.5f * s), true));
    g.drawFittedText (text, a.reduced (4.0f * s, 2.0f * s).toNearestInt(), j, 2, 1.0f);
}

// the response of a setting, measured once per setting (a few ms) and kept for the next paints
inline const std::vector<float>& cachedResponse (const EffectSlot& fx, const std::vector<double>& hz)
{
    static std::mutex lock;
    static std::map<std::vector<float>, std::vector<float>> cache;
    std::vector<float> key { (float) fx.kind };
    key.insert (key.end(), fx.params.begin(), fx.params.end());
    const std::lock_guard<std::mutex> guard (lock);
    if (auto it = cache.find (key); it != cache.end())
        return it->second;
    if (cache.size() > 64)
        cache.clear();
    return cache.emplace (key, fxresponse::responseDb (fx, hz)).first->second;
}

inline const std::vector<float>& cachedTransfer (const EffectSlot& fx)
{
    static std::mutex lock;
    static std::map<std::vector<float>, std::vector<float>> cache;
    std::vector<float> key { (float) fx.kind };
    key.insert (key.end(), fx.params.begin(), fx.params.end());
    const std::lock_guard<std::mutex> guard (lock);
    if (auto it = cache.find (key); it != cache.end())
        return it->second;
    if (cache.size() > 64)
        cache.clear();
    return cache.emplace (key, fxresponse::transferCycle (fx, 256)).first->second;
}

inline float p01 (const EffectSlot& fx, const char* name)
{
    const auto i = plugui::paramIndex (fx.kind, name);
    return i >= 0 && i < (int) fx.params.size() ? fx.params[(std::size_t) i] : 0.0f;
}

// a parameter's displayed number ("250 ms", "+3.0 dB" → 250, 3) through the engine's own text
inline double shownNumber (const EffectSlot& fx, const char* name, double bpm = 120.0)
{
    const auto i = plugui::paramIndex (fx.kind, name);
    if (i < 0)
        return 0.0;
    const auto text = formatEffectParam (fx.kind, i, fx.params[(std::size_t) i], bpm);
    const auto* c = text.c_str();
    while (*c != 0 && ! ((*c >= '0' && *c <= '9') || *c == '-' || *c == '+' || *c == '.'))
        ++c;
    return std::atof (c);
}

inline void paintResponse (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    static const std::vector<double> hz = [] {
        std::vector<double> f;
        for (int i = 0; i <= 120; ++i)
            f.push_back (20.0 * std::pow (1000.0, i / 120.0));
        return f;
    }();
    const auto& db = cachedResponse (fx, hz);
    // range: ±12 dB, or ±24 dB when the curve goes further
    float extreme = 0.0f;
    for (const auto v : db)
        extreme = juce::jmax (extreme, std::abs (v));
    const auto range = extreme > 12.5f ? 24.0f : 12.0f;
    freqGrid (g, a, s, true);
    g.setColour (colour::gridBar);
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    g.setColour (colour::textDisabled);
    g.setFont (font (juce::jmax (7.5f, 8.5f * s)));
    g.drawText ("+" + juce::String ((int) range) + " dB", a.withHeight (11.0f * s).reduced (3.0f * s, 0).toNearestInt(), juce::Justification::left, false);
    g.drawText ("-" + juce::String ((int) range) + " dB", a.withTop (a.getBottom() - 22.0f * s).withHeight (11.0f * s).reduced (3.0f * s, 0).toNearestInt(),
                juce::Justification::left, false);
    if (db.size() != hz.size())
        return;
    juce::Path p, fill;
    for (std::size_t i = 0; i < hz.size(); ++i)
    {
        const juce::Point<float> pt { freqX (hz[i], a), a.getCentreY() - a.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db[i] / range) };
        if (i == 0)
            p.startNewSubPath (pt);
        else
            p.lineTo (pt);
    }
    fill = p;
    fill.lineTo (a.getRight(), a.getCentreY());
    fill.lineTo (a.getX(), a.getCentreY());
    fill.closeSubPath();
    g.setColour (c.withAlpha (0.14f));
    g.fillPath (fill);
    stroke (g, p, c, s, fx.enabled);
}

inline void paintTransfer (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const auto& y = cachedTransfer (fx);
    g.setColour (colour::gridBeat);
    g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom());
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    g.setColour (colour::gridBar);
    g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 1.0f); // unity
    if (y.empty())
        return;
    // the first quarter of the cycle rises from 0 to +1, the third falls to −1: plot the output against the input sine
    juce::Path p;
    const auto n = (int) y.size();
    bool first = true;
    for (int i = -n / 4; i <= n / 4; ++i)
    {
        const auto k = (i + n) % n;
        const auto in = std::sin (6.283185307179586 * (double) k / n);
        const juce::Point<float> pt { a.getCentreX() + a.getWidth() * 0.5f * (float) in, a.getCentreY() - a.getHeight() * 0.5f * juce::jlimit (-1.2f, 1.2f, y[(std::size_t) k]) };
        if (first)
            p.startNewSubPath (pt);
        else
            p.lineTo (pt);
        first = false;
    }
    stroke (g, p, c, s, fx.enabled);
    caption (g, a, s, tr ("In") + juce::String (juce::CharPointer_UTF8 (" \xe2\x86\x92 ")) + tr ("Out"), juce::Justification::bottomRight);
}

// Spreader: the stereo image — the source's left / right as two arcs spread by Width, Separation pushing the halves
// apart, the bass under Low bypass kept in the middle (or mono)
inline void paintSpread (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const auto width = p01 (fx, "Width"), sep = p01 (fx, "Separation") * 2.0f - 1.0f;
    const auto on = p01 (fx, "Enable") >= 0.5f;
    const auto centre = juce::Point<float> (a.getCentreX(), a.getBottom() - 14.0f * s);
    const auto radius = juce::jmin (a.getWidth() * 0.46f, a.getHeight() - 30.0f * s);
    g.setColour (colour::gridBeat);
    for (int k = 1; k <= 3; ++k)
        g.drawEllipse (juce::Rectangle<float> (radius * 2.0f * (float) k / 3.0f, radius * 2.0f * (float) k / 3.0f).withCentre (centre), 1.0f);
    g.setColour (colour::gridBar);
    g.drawLine (centre.x, centre.y, centre.x, centre.y - radius, 1.0f);
    g.drawLine (centre.x, centre.y, centre.x - radius * 0.707f, centre.y - radius * 0.707f, 1.0f);
    g.drawLine (centre.x, centre.y, centre.x + radius * 0.707f, centre.y - radius * 0.707f, 1.0f);
    g.setColour (colour::textDisabled);
    g.setFont (font (juce::jmax (8.0f, 10.0f * s), true));
    g.drawText ("L", juce::Rectangle<float> (16.0f * s, 14.0f * s).withCentre ({ centre.x - radius * 0.76f, centre.y - radius * 0.76f }).toNearestInt(), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (16.0f * s, 14.0f * s).withCentre ({ centre.x + radius * 0.76f, centre.y - radius * 0.76f }).toNearestInt(), juce::Justification::centred, false);
    // the image: an arc from −spread to +spread (spread 0 … 90°), the halves pushed out by separation
    const auto spread = on ? juce::jlimit (0.0f, 1.0f, width) * juce::MathConstants<float>::halfPi : 0.785f;
    const auto push = on ? sep * 0.35f : 0.0f;
    auto arc = [&] (float from, float to, float r) {
        juce::Path p;
        p.addCentredArc (centre.x, centre.y, r, r, 0.0f, from, to, true);
        return p;
    };
    for (int k = 0; k < 6; ++k)
    {
        const auto r = radius * (0.35f + 0.11f * (float) k);
        const auto lean = push * (1.0f - 0.12f * (float) k);
        stroke (g, arc (-spread - lean, -0.04f - lean * 0.5f, r), c.withAlpha (0.35f + 0.1f * (float) k), s * 0.8f, fx.enabled);
        stroke (g, arc (0.04f + lean * 0.5f, spread + lean, r), c.withAlpha (0.35f + 0.1f * (float) k), s * 0.8f, fx.enabled);
    }
    // the low end: centred when Mono is on
    const auto mono = p01 (fx, "Mono bass") >= 0.5f;
    g.setColour ((mono ? colour::info : colour::textDisabled).withAlpha (fx.enabled ? 0.9f : 0.4f));
    g.fillEllipse (juce::Rectangle<float> (12.0f * s, 12.0f * s).withCentre (centre.translated (0.0f, -radius * 0.18f)));
    caption (g, a, s, tr ("Stereo image") + "   " + tr ("Width") + " " + juce::String (juce::roundToInt (width * 100.0f)) + " %   "
                          + tr ("Separation") + " " + juce::String (juce::roundToInt (sep * 100.0f)) + " %"
                          + (mono ? "   " + tr ("Bass in mono") : juce::String()));
}

// Frequency Shifter: partials of a harmonic input (grey) and where they land (accent; both sidebands for ring modulation)
inline void paintShift (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    // FL's Frequency Shifter (Type, Range, Frequency) or LYNX's (Shift, read through its displayed Hz)
    const auto lynxOwn = fx.kind == EffectKind::freqShift;
    const auto type = lynxOwn ? 0.0f : p01 (fx, "Type"), range = lynxOwn ? 0.0f : p01 (fx, "Range");
    const auto x = 2.0f * p01 (fx, "Frequency") - 1.0f;
    const auto top = range < 1.0f / 3.0f ? 20000.0 : 200.0;
    const auto hz = lynxOwn ? shownNumber (fx, "Shift")
                            : range >= 2.0f / 3.0f ? 0.0 : (x < 0 ? -1.0 : 1.0) * top * std::pow (std::abs ((double) x), 2.0);
    g.setColour (colour::gridBeat);
    g.drawHorizontalLine ((int) (a.getBottom() - 1.0f), a.getX(), a.getRight());
    auto line = [&] (double f, float h, juce::Colour col) {
        if (f <= 20.0 || f >= 20000.0)
            return;
        const auto px = freqX (f, a);
        g.setColour (col);
        g.fillRect (juce::Rectangle<float> (juce::jmax (1.5f, 2.0f * s), a.getHeight() * h).withPosition (px - 1.0f, a.getBottom() - a.getHeight() * h));
    };
    for (int k = 1; k <= 8; ++k)
    {
        const auto f = 220.0 * k;
        const auto h = 0.85f / (float) k + 0.1f;
        line (f, h, colour::textDisabled.withAlpha (0.6f));
        line (f + hz, h * 0.9f, c.withAlpha (fx.enabled ? 1.0f : 0.4f));
        if (type >= 2.0f / 3.0f)
            line (f - hz, h * 0.9f, c.withAlpha (fx.enabled ? 0.7f : 0.3f));
    }
    caption (g, a, s, range >= 2.0f / 3.0f ? tr ("Tempo") : (hz >= 0 ? "+" : "") + juce::String (hz, std::abs (hz) < 10 ? 1 : 0) + " Hz");
}

// Low Lifter: the low band (lifted, its harmonics decaying with the slope), the crossover, the high band, the low cut
inline void paintLowLifter (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    freqGrid (g, a, s, true);
    const auto multiband = p01 (fx, "Multiband") >= 0.5f;
    const auto xoverHz = 20.0 * std::pow (1000.0, (double) p01 (fx, "Crossover") * 0.75);
    const auto lowCutHz = 20.0 * std::pow (1000.0, (double) p01 (fx, "Low cut") * 0.5);
    const auto lowGain = p01 (fx, "Low band gain"), highGain = p01 (fx, "High band gain");
    const auto slope = p01 (fx, "Slope"), boost = p01 (fx, "Pre gain");
    const auto mid = a.getY() + a.getHeight() * 0.55f;
    // bands
    const auto xx = freqX (multiband ? xoverHz : 20000.0, a);
    g.setColour (c.withAlpha (0.12f + 0.25f * lowGain));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a.getX(), mid - a.getHeight() * 0.4f * lowGain, xx, mid));
    if (multiband)
    {
        g.setColour (colour::info.withAlpha (0.10f + 0.25f * highGain));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xx, mid - a.getHeight() * 0.4f * highGain, a.getRight(), mid));
        g.setColour (colour::textSecondary);
        g.drawVerticalLine ((int) xx, a.getY(), a.getBottom());
    }
    // the generated harmonics of a 55 Hz bass note
    for (int k = 1; k <= 10; ++k)
    {
        const auto f = 55.0 * k;
        const auto h = (k == 1 ? 0.55f : 0.5f * std::pow (0.35f + 0.6f * (1.0f - slope), (float) (k - 1)) * (0.4f + boost));
        const auto px = freqX (f, a);
        g.setColour ((k == 1 ? colour::textSecondary : c).withAlpha (fx.enabled ? 0.95f : 0.4f));
        g.fillRect (juce::Rectangle<float> (juce::jmax (2.0f, 3.0f * s), a.getHeight() * 0.8f * h).withPosition (px - 1.5f, a.getBottom() - a.getHeight() * 0.8f * h - 14.0f * s));
    }
    if (p01 (fx, "Low cut") > 0.001f)
    {
        g.setColour (colour::bg0.withAlpha (0.6f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a.getX(), a.getY(), freqX (lowCutHz, a), a.getBottom()));
    }
    caption (g, a, s, tr ("Harmonics of the low end") + (multiband ? "   " + tr ("Multiband") : juce::String()));
}

inline void paintPeakMeter (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c, const History& h, bool demo)
{
    g.setColour (colour::gridBeat);
    for (int k = 1; k < 4; ++k)
        g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) k / 4.0f), a.getX(), a.getRight());
    History shown = h;
    if (demo && shown.count == 0)
        for (int i = 0; i < History::length; ++i)
        {
            const auto t = (float) i / 30.0f;
            const auto beat = std::fmod (t * 2.0f, 1.0f);
            const auto peak = 0.15f + 0.7f * std::exp (-beat * 5.0f);
            const auto lfo = 0.5f + 0.4f * std::sin (t * 1.6f);
            shown.push (juce::jmin (1.0f, peak + lfo * 0.3f), peak, lfo * 0.3f);
        }
    const juce::Colour colours[3] { colour::textPrimary, c, colour::info };
    for (int o = 2; o >= 0; --o)
    {
        juce::Path p;
        for (int i = 0; i < shown.count; ++i)
        {
            const auto idx = (shown.pos - shown.count + i + History::length) % History::length;
            const auto v = juce::jlimit (0.0f, 1.0f, shown.values[(std::size_t) idx][(std::size_t) o]);
            const juce::Point<float> pt { a.getRight() - a.getWidth() * (float) (shown.count - 1 - i) / (float) (History::length - 1), a.getBottom() - a.getHeight() * v };
            if (i == 0)
                p.startNewSubPath (pt);
            else
                p.lineTo (pt);
        }
        skin::glowStroke (g, p, colours[o].withAlpha (o == 0 ? 0.55f : 1.0f), juce::jmax (1.2f, 1.6f * s), fx.enabled ? 1.0f : 0.0f);
    }
    auto legend = a.reduced (4.0f * s, 2.0f * s).removeFromTop (12.0f * s);
    g.setFont (font (juce::jmax (7.5f, 9.0f * s), true));
    const char* names[3] = { TR_NOOP ("Peak + LFO"), TR_NOOP ("Peak"), TR_NOOP ("LFO") };
    for (int o = 0; o < 3; ++o)
    {
        g.setColour (colours[o]);
        g.drawText (tr (names[o]), legend.removeFromLeft (80.0f * s).toNearestInt(), juce::Justification::centredLeft, false);
    }
}

// Delay: the echoes on a time axis (two bars), left up and right down when they ping-pong, darker as damping grows
inline void paintDelayTaps (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const auto timeText = formatEffectParam (fx.kind, 0, fx.params[0], 120.0);
    const auto ms = [&] { const auto open = timeText.find ('('); return open != std::string::npos ? std::atof (timeText.c_str() + open + 1) : 250.0; }();
    const auto feedback = p01 (fx, "Feedback"), damping = p01 (fx, "Damping"), mix = p01 (fx, "Mix");
    const auto pingPong = p01 (fx, "Ping-pong") > 0.5f;
    const auto span = 4000.0; // two bars at 120 BPM
    g.setColour (colour::gridBeat);
    for (int b = 1; b < 8; ++b)
        g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) b / 8.0f), a.getY(), a.getBottom());
    g.setColour (colour::gridBar);
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    auto tap = [&] (double t, float level, bool down, juce::Colour col) {
        const auto x = a.getX() + a.getWidth() * (float) (t / span);
        const auto h = a.getHeight() * 0.46f * juce::jlimit (0.0f, 1.0f, level);
        g.setColour (col);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmax (3.0f, 4.0f * s), h).withPosition (x - 1.5f * s, down ? a.getCentreY() : a.getCentreY() - h), 1.5f);
    };
    tap (0.0, 1.0f, false, colour::textSecondary);
    if (! pingPong)
        tap (0.0, 1.0f, true, colour::textSecondary);
    auto level = mix;
    for (int k = 1; k <= 24 && k * ms < span; ++k)
    {
        tap (k * ms, level, pingPong ? (k % 2 == 1) : false, c.withAlpha (fx.enabled ? 1.0f - 0.5f * damping * (float) k / 8.0f : 0.4f));
        if (! pingPong)
            tap (k * ms, level, true, c.withAlpha (fx.enabled ? 1.0f - 0.5f * damping * (float) k / 8.0f : 0.4f));
        level *= feedback;
        if (level < 0.01f)
            break;
    }
    caption (g, a, s, juce::String (timeText) + (pingPong ? "   " + tr ("Ping-pong") : juce::String()));
}

// Reverb: the predelay gap, then the tail decaying with the room size, its brightness shown by the damping
inline void paintReverbSpace (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const auto room = p01 (fx, "Room"), damping = p01 (fx, "Damping"), mix = p01 (fx, "Mix"), width = p01 (fx, "Width");
    const auto pre = p01 (fx, "Predelay"); // 0 … 1 s
    const auto span = 4.0f;               // seconds shown
    const auto decay = 0.3f + room * 4.5f;
    g.setColour (colour::gridBeat);
    for (int k = 1; k < 8; ++k)
        g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) k / 8.0f), a.getY(), a.getBottom());
    juce::Path tail, bright;
    const auto x0 = a.getX() + a.getWidth() * pre / span;
    tail.startNewSubPath (x0, a.getBottom());
    bright.startNewSubPath (x0, a.getBottom());
    for (int i = 0; i <= 120; ++i)
    {
        const auto t = (float) i / 120.0f * (span - pre);
        const auto env = std::exp (-t * 6.9f / decay) * (0.4f + 0.6f * mix);
        const auto x = x0 + a.getWidth() * t / span;
        tail.lineTo (x, a.getBottom() - a.getHeight() * 0.9f * env);
        bright.lineTo (x, a.getBottom() - a.getHeight() * 0.9f * env * std::exp (-t * 4.0f * damping));
    }
    tail.lineTo (a.getRight(), a.getBottom());
    tail.closeSubPath();
    g.setColour (c.withAlpha (0.10f + 0.12f * width));
    g.fillPath (tail);
    stroke (g, bright, c, s, fx.enabled);
    g.setColour (colour::textSecondary);
    g.fillRect (juce::Rectangle<float> (juce::jmax (2.0f, 3.0f * s), a.getHeight() * 0.9f).withPosition (a.getX(), a.getBottom() - a.getHeight() * 0.9f));
    caption (g, a, s, tr ("Decay") + juce::String (juce::CharPointer_UTF8 (" \xe2\x89\x88 ")) + juce::String (decay, 1) + " s", juce::Justification::topRight);
}

// Chorus: the delay line's sweep (rate, depth) of the two voices (left / right in opposite phase)
inline void paintChorus (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const auto rate = shownNumber (fx, "Rate");
    const auto depth = p01 (fx, "Depth"), fb = p01 (fx, "Feedback");
    g.setColour (colour::gridBar);
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    for (int voice = 0; voice < 2; ++voice)
    {
        juce::Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const auto t = (double) i / 160.0 * 4.0; // 4 s
            const auto y = std::sin (6.283185307179586 * rate * t + voice * 3.141592653589793) * (0.15 + 0.8 * depth);
            const juce::Point<float> pt { a.getX() + a.getWidth() * (float) i / 160.0f, a.getCentreY() - a.getHeight() * 0.45f * (float) y };
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        stroke (g, p, voice == 0 ? c : colour::info, s * (0.8f + fb * 0.6f), fx.enabled);
    }
    caption (g, a, s, "L / R", juce::Justification::topRight);
}

// Utility: how each input reaches each output (line thickness = |gain|, dashed = inverted)
inline void paintMatrix (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const float m[4] = { (float) shownNumber (fx, "L -> L"), (float) shownNumber (fx, "R -> L"), (float) shownNumber (fx, "L -> R"), (float) shownNumber (fx, "R -> R") };
    const juce::Point<float> inL { a.getX() + 14.0f * s, a.getY() + a.getHeight() * 0.3f }, inR { a.getX() + 14.0f * s, a.getY() + a.getHeight() * 0.7f };
    const juce::Point<float> outL { a.getRight() - 14.0f * s, inL.y }, outR { a.getRight() - 14.0f * s, inR.y };
    auto wire = [&] (juce::Point<float> from, juce::Point<float> to, float gain) {
        if (std::abs (gain) < 0.01f)
            return;
        juce::Path p;
        p.startNewSubPath (from);
        p.cubicTo (from.translated (a.getWidth() * 0.4f, 0), to.translated (-a.getWidth() * 0.4f, 0), to);
        const auto col = (gain < 0.0f ? colour::info : c).withAlpha (fx.enabled ? 0.95f : 0.4f);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (juce::jmax (1.0f, 3.0f * s * juce::jmin (2.0f, std::abs (gain)))));
    };
    wire (inL, outL, m[0]);
    wire (inR, outL, m[1]);
    wire (inL, outR, m[2]);
    wire (inR, outR, m[3]);
    g.setFont (font (juce::jmax (8.0f, 10.0f * s), true));
    for (const auto& [pt, name] : { std::pair { inL, "L" }, std::pair { inR, "R" }, std::pair { outL, "L" }, std::pair { outR, "R" } })
    {
        g.setColour (colour::bg3);
        g.fillEllipse (juce::Rectangle<float> (18.0f * s, 18.0f * s).withCentre (pt));
        g.setColour (colour::textPrimary);
        g.drawText (name, juce::Rectangle<float> (18.0f * s, 18.0f * s).withCentre (pt).toNearestInt(), juce::Justification::centred, false);
    }
    caption (g, a, s, tr ("In"), juce::Justification::topLeft);
    caption (g, a, s, tr ("Out"), juce::Justification::topRight);
}

// Rhythmic envelope: one period of the gain curve with its points
inline void paintRhythm (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const auto count = juce::jlimit (0, 12, (int) std::lround (fx.params[1] * 12.0f));
    auto curve = [] (double x, double t) {
        if (std::abs (t) < 1e-6) return x;
        const auto q = std::pow (1000001.0, std::abs (t)) - 1.0;
        return t > 0.0 ? 1.0 - (std::pow (1.0 + q, 1.0 - x) - 1.0) / q : (std::pow (1.0 + q, x) - 1.0) / q;
    };
    auto valueAt = [&] (double u) {
        if (count == 0) return 1.0;
        auto prevX = 0.0, prevY = (double) fx.params[3];
        for (int k = 0; k < count; ++k)
        {
            const auto x = (double) fx.params[(std::size_t) (2 + 3 * k)], y = (double) fx.params[(std::size_t) (3 + 3 * k)];
            if (u < x)
            {
                const auto f = x > prevX ? (u - prevX) / (x - prevX) : 1.0;
                return prevY + (y - prevY) * curve (f, 2.0 * fx.params[(std::size_t) (4 + 3 * k)] - 1.0);
            }
            prevX = x, prevY = y;
        }
        return prevY;
    };
    g.setColour (colour::gridBeat);
    for (int k = 1; k < 8; ++k)
        g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) k / 8.0f), a.getY(), a.getBottom());
    juce::Path p;
    for (int i = 0; i <= 200; ++i)
    {
        const auto u = (double) i / 200.0;
        const juce::Point<float> pt { a.getX() + a.getWidth() * (float) u, a.getBottom() - a.getHeight() * (float) juce::jlimit (0.0, 1.0, valueAt (u)) };
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    auto fill = p;
    fill.lineTo (a.getRight(), a.getBottom());
    fill.lineTo (a.getX(), a.getBottom());
    fill.closeSubPath();
    g.setColour (c.withAlpha (0.14f));
    g.fillPath (fill);
    stroke (g, p, c, s, fx.enabled);
    g.setColour (colour::textPrimary);
    for (int k = 0; k < count; ++k)
        g.fillEllipse (juce::Rectangle<float> (6.0f * s, 6.0f * s).withCentre ({ a.getX() + a.getWidth() * fx.params[(std::size_t) (2 + 3 * k)],
                                                                               a.getBottom() - a.getHeight() * fx.params[(std::size_t) (3 + 3 * k)] }));
    caption (g, a, s, juce::String (formatEffectParam (fx.kind, 0, fx.params[0], 120.0)), juce::Justification::topRight);
}

// Pitch shift: the interval on a keyboard (from C4 to the shifted note)
inline void paintPitchShift (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    const auto semis = (int) std::lround (shownNumber (fx, "Semitones"));
    const auto cents = shownNumber (fx, "Cents");
    constexpr int lo = -24, hi = 24;
    const auto keyW = a.getWidth() / (float) (hi - lo + 1);
    for (int k = lo; k <= hi; ++k)
    {
        const auto pc = ((k % 12) + 12) % 12;
        const auto black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        auto key = juce::Rectangle<float> (a.getX() + keyW * (float) (k - lo), a.getY() + 16.0f * s, keyW - 1.0f, a.getHeight() - 16.0f * s);
        if (black)
            key = key.withHeight (key.getHeight() * 0.62f);
        g.setColour (k == 0 ? colour::textSecondary : k == semis ? c : (black ? colour::bg0 : colour::bg4));
        g.fillRect (key);
    }
    caption (g, a, s, (semis > 0 ? "+" : "") + juce::String (semis) + " st  " + (cents >= 0 ? "+" : "") + juce::String ((int) cents) + " ct");
}

// Distructor: the module in this slot (from the FL state), its kind and algorithm, bypass shown dim
inline void paintDistructorModule (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, const char* param)
{
    const auto index = juce::jmax (0, plugui::paramIndex (fx.kind, param)) / 3;
    static std::mutex lock;
    static std::vector<std::uint8_t> lastBlob;
    static std::optional<distructor::State> lastState;
    std::optional<distructor::ModuleState> module;
    bool parsed = false;
    {
        const std::lock_guard<std::mutex> guard (lock);
        if (lastBlob != fx.state)
        {
            lastBlob = fx.state;
            lastState = fx.state.empty() ? std::nullopt : distructor::parseBlob (fx.state);
        }
        parsed = lastState.has_value();
        if (lastState)
        {
            const auto slot = (std::size_t) index < lastState->order.size() ? lastState->order[(std::size_t) index] : index;
            if (slot >= 0 && slot < (int) lastState->modules.size())
                module = lastState->modules[(std::size_t) slot];
        }
    }
    g.setColour (colour::bg0);
    g.fillRoundedRectangle (a, 3.0f * s);
    const auto text = module ? juce::String (distructor::moduleName (*module))
                             : parsed ? tr ("Empty slot") : (index == 0 ? tr ("Modules come from an FL Studio Distructor preset or project") : juce::String());
    g.setColour (module && ! module->bypass && fx.enabled ? colour::textPrimary : colour::textDisabled);
    g.setFont (font (juce::jmax (8.5f, 10.5f * s), module.has_value()));
    g.drawFittedText (text, a.reduced (6.0f * s).toNearestInt(), juce::Justification::centred, 4, 1.0f);
}
// round 190zj (B-Vocodex 3c7256): Vocodex's modulator pitch knob is marked as FL marks it, a male sign at the left (pitch
// down) and a female sign at the right (pitch up), drawn as lines in the caption colour (no font glyphs)
inline void paintGenderIcons (juce::Graphics& g, juce::Rectangle<float> a, float s)
{
    const auto h = juce::jmin (a.getHeight(), 14.0f * s);
    const auto r = h * 0.24f, w = juce::jmax (1.0f, 1.25f * s);
    g.setColour (colour::textSecondary);
    { // ♂: a ring, an arrow out of its upper right
        const juce::Point<float> c { a.getX() + a.getWidth() * 0.25f - r * 0.3f, a.getCentreY() + r * 0.35f };
        g.drawEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c), w);
        const auto d = r * 0.7071f;
        const juce::Point<float> from { c.x + d, c.y - d }, to { c.x + d + r * 1.1f, c.y - d - r * 1.1f };
        g.drawLine ({ from, to }, w);
        g.drawLine ({ to, to.translated (-r * 0.85f, 0.0f) }, w);
        g.drawLine ({ to, to.translated (0.0f, r * 0.85f) }, w);
    }
    { // ♀: a ring, a cross under it
        const juce::Point<float> c { a.getX() + a.getWidth() * 0.75f, a.getCentreY() - r * 0.6f };
        g.drawEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c), w);
        const auto top = c.y + r, bottom = c.y + r * 2.4f;
        g.drawLine (c.x, top, c.x, bottom, w);
        g.drawLine (c.x - r * 0.7f, (top + bottom) * 0.5f, c.x + r * 0.7f, (top + bottom) * 0.5f, w);
    }
}
// round 190zv (sub-round C2, B-Platter 86673e): one of Platter's two bands as a picture (Live's Vinyl Distortion draws
// its Tracing Model and Pinch bands in two such panels). LYNX's own drawing of LYNX's own filters (core/Platter.h): the
// magnitude over 20 Hz … 20 kHz (log across, linear up), Tracing = a one-pole high pass at f · 2^(−0.2 w³) into a
// resonant low pass (Q 1.5) at f · 2^(0.35 w³), scaled to 1 at f; Pinch = a band pass with Q = the width. A ring marks
// the band's frequency. The band's On switch lights the curve
inline void paintPlatterBand (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c, const char* param)
{
    namespace pl = platter;
    const auto pinch = param != nullptr && std::strcmp (param, "Pinch") == 0;
    const auto at = [&] (int k) { return k < (int) fx.params.size() ? fx.params[(std::size_t) k] : 0.0f; };
    const auto f0 = pl::bandHz (at (pinch ? pl::pinchFreq : pl::tracingFreq));
    const auto w = pl::bandQ (at (pinch ? pl::pinchWidth : pl::tracingWidth));
    const auto lit = fx.enabled && pl::on (at (pinch ? pl::pinchOn : pl::tracingOn));
    const auto w3 = w * w * w, fh = f0 * std::pow (2.0, 0.35 * w3), fl = f0 * std::pow (2.0, -0.2 * w3);
    const auto raw = [&] (double hz) {
        if (pinch)
        {
            const auto x = hz / f0, q = std::max (w, 0.05);
            return (x / q) / std::sqrt ((1.0 - x * x) * (1.0 - x * x) + (x / q) * (x / q));
        }
        const auto h = hz / fl, x = hz / fh;
        return h / std::sqrt (1.0 + h * h) / std::sqrt ((1.0 - x * x) * (1.0 - x * x) + (x / 1.5) * (x / 1.5));
    };
    const auto norm = raw (f0) > 1.0e-9 ? 1.0 / raw (f0) : 1.0;
    // the grid: octave lines (Live's panel has a log grid too) and a line at the band's full level
    g.setColour (colour::gridBeat);
    for (double hz = 31.25; hz < 20000.0; hz *= 2.0)
        g.drawVerticalLine ((int) freqX (hz, a), a.getY(), a.getBottom());
    const auto top = a.getY() + a.getHeight() * 0.18f;
    const auto yOf = [&] (double m) { return a.getBottom() - (a.getBottom() - top) * (float) juce::jlimit (0.0, 1.25, m) / 1.0f; };
    g.drawHorizontalLine ((int) yOf (1.0), a.getX(), a.getRight());
    juce::Path p;
    const auto steps = juce::jmax (32, (int) (a.getWidth() / (2.0f * juce::jmax (0.5f, s))));
    for (int i = 0; i <= steps; ++i)
    {
        const auto hz = 20.0 * std::pow (1000.0, (double) i / (double) steps);
        const juce::Point<float> pt { freqX (hz, a), juce::jmax (a.getY(), yOf (raw (hz) * norm)) };
        if (i == 0)
            p.startNewSubPath (pt);
        else
            p.lineTo (pt);
    }
    const auto line = lit ? c : colour::textDisabled;
    auto fill = p;
    fill.lineTo (a.getRight(), a.getBottom());
    fill.lineTo (a.getX(), a.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (line.withAlpha (lit ? 0.22f : 0.08f), 0.0f, top, line.withAlpha (0.0f), 0.0f, a.getBottom(), false));
    g.fillPath (fill);
    stroke (g, p, line, s, lit);
    const juce::Point<float> handle { freqX (f0, a), yOf (1.0) };
    g.setColour (lit ? colour::textPrimary : colour::textDisabled);
    g.drawEllipse (juce::Rectangle<float> (11.0f * s, 11.0f * s).withCentre (handle), juce::jmax (1.2f, 1.6f * s));
}

// round 190zv (sub-round C2, B-Soundboard aa2934): Soundboard's object (Live's Corpus shows the resonating object with
// its hit and listening points). LYNX's own line drawing of each of Soundboard's seven objects (beam, marimba bar, string,
// membrane, plate, pipe, tube: core/Soundboard.h Kind), drawn from the panel's centre in a slanted view; along the
// object's length the hit point (a ring) and the left / right listening points (L, R), each at Soundboard's own
// position law p = 0.5 + 0.225 · x (core/Soundboard.h)
inline void paintSoundboardBody (juce::Graphics& g, juce::Rectangle<float> a, float s, const EffectSlot& fx, juce::Colour c)
{
    namespace sbd = soundboard;
    const auto at = [&] (int k) { return k < (int) fx.params.size() ? fx.params[(std::size_t) k] : 0.0f; };
    const auto kind = sbd::kindOf (at (sbd::type));
    const auto ink = fx.enabled ? colour::textSecondary : colour::textDisabled;
    const auto lw = juce::jmax (1.0f, 1.3f * s);
    // the slanted view: the object's length runs from `from` to `to`; depth goes up-right by `depth`
    const auto len = juce::jmin (a.getWidth() * 0.62f, a.getHeight() * 1.5f);
    const auto mid = a.getCentre().translated (0.0f, a.getHeight() * 0.06f);
    const juce::Point<float> along { len * 0.5f * 0.94f, -len * 0.5f * 0.34f }; // (half the length, slanted up to the right)
    const juce::Point<float> depth { len * 0.16f, len * 0.09f };                   // (into the picture: down-right)
    const auto from = mid - along, to = mid + along;
    const auto pointAt = [&] (double p) { return from + (to - from) * (float) p; };
    g.setColour (ink);
    const auto quad = [&] (juce::Point<float> p0, juce::Point<float> p1, juce::Point<float> p2, juce::Point<float> p3) {
        juce::Path q;
        q.startNewSubPath (p0);
        q.lineTo (p1);
        q.lineTo (p2);
        q.lineTo (p3);
        q.closeSubPath();
        g.strokePath (q, juce::PathStrokeType (lw));
    };
    const auto ring = [&] (juce::Point<float> centre, float rx, float ry, bool filled) {
        const auto e = juce::Rectangle<float> (2.0f * rx, 2.0f * ry).withCentre (centre);
        if (filled)
        {
            g.setColour (ink.withAlpha (0.35f));
            g.fillEllipse (e);
            g.setColour (ink);
        }
        g.drawEllipse (e, lw);
    };
    const auto bar = [&] (float thick, float wide) { // a bar: its top face and its front side
        const auto d = depth * wide;
        const juce::Point<float> down { 0.0f, thick };
        quad (from - d * 0.5f, to - d * 0.5f, to + d * 0.5f, from + d * 0.5f);
        quad (from + d * 0.5f, to + d * 0.5f, to + d * 0.5f + down, from + d * 0.5f + down);
        g.drawLine ({ to - d * 0.5f, to - d * 0.5f + down }, lw);
        g.drawLine ({ to - d * 0.5f + down, to + d * 0.5f + down }, lw);
    };
    switch (kind)
    {
        case sbd::Kind::beam:
            bar (len * 0.05f, 0.6f);
            break;
        case sbd::Kind::marimba:
        {
            bar (len * 0.06f, 1.0f);
            for (const auto p : { 0.224, 0.776 }) // (a bar rests on its two nodal points: a post under each, its foot across)
            {
                const auto top = pointAt (p) + depth * 0.5f + juce::Point<float> (0.0f, len * 0.06f);
                const auto foot = top + juce::Point<float> (0.0f, len * 0.12f);
                g.drawLine ({ top, foot }, lw);
                g.drawLine ({ foot, foot - depth }, lw);
            }
            break;
        }
        case sbd::Kind::string:
        {
            const juce::Point<float> lift { 0.0f, -len * 0.08f };
            const auto d = depth * 1.2f;
            quad (from - d * 0.5f, to - d * 0.5f, to + d * 0.5f, from + d * 0.5f); // (the board)
            for (const auto& end : { from, to })
                g.drawLine ({ end, end + lift }, lw); // (the bridges)
            g.drawLine ({ from + lift, to + lift }, lw * 1.2f);
            break;
        }
        case sbd::Kind::membrane:
        {
            const auto rx = len * 0.5f, ry = len * 0.2f;
            ring (mid, rx, ry, false);
            const juce::Point<float> down { 0.0f, len * 0.16f };
            g.drawLine ({ mid.translated (-rx, 0.0f), mid.translated (-rx, 0.0f) + down }, lw);
            g.drawLine ({ mid.translated (rx, 0.0f), mid.translated (rx, 0.0f) + down }, lw);
            juce::Path rim;
            rim.addCentredArc (mid.x + down.x, mid.y + down.y, rx, ry, 0.0f, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi * 3.0f, true);
            g.strokePath (rim, juce::PathStrokeType (lw));
            break;
        }
        case sbd::Kind::plate:
        {
            const auto d = depth * 2.2f;
            quad (from - d * 0.5f, to - d * 0.5f, to + d * 0.5f, from + d * 0.5f);
            break;
        }
        case sbd::Kind::pipe:
        case sbd::Kind::tube:
        {
            const auto r = len * 0.11f;
            const juce::Point<float> n { -along.y, along.x }; // (across the pipe)
            const auto unit = n / std::max (1.0f, n.getDistanceFromOrigin());
            g.drawLine ({ from + unit * r, to + unit * r }, lw);
            g.drawLine ({ from - unit * r, to - unit * r }, lw);
            const auto angle = std::atan2 (along.y, along.x);
            for (const auto& [end, closed] : { std::pair<juce::Point<float>, bool> { from, kind == sbd::Kind::tube }, { to, false } })
            {
                juce::Path e;
                e.addEllipse (-r * 0.45f, -r, r * 0.9f, 2.0f * r);
                e.applyTransform (juce::AffineTransform::rotation (angle).translated (end));
                if (closed) // (a tube is closed at one end)
                {
                    g.setColour (ink.withAlpha (0.35f));
                    g.fillPath (e);
                    g.setColour (ink);
                }
                g.strokePath (e, juce::PathStrokeType (lw));
            }
            break;
        }
    }
    // the points: hit (a ring in the accent) and the two listening points (L, R)
    const auto posOf = [&] (int k) { return 0.5 + 0.225 * (double) juce::jlimit (0.0f, 1.0f, at (k)); };
    const auto onObject = [&] (double p) {
        auto pt = pointAt (p);
        if (kind == sbd::Kind::string)
            pt = pt.translated (0.0f, -len * 0.08f);
        return pt;
    };
    g.setFont (font (juce::jmax (8.0f, 9.5f * s), true));
    for (const auto& [k, text] : { std::pair<int, const char*> { sbd::listenL, "L" }, { sbd::listenR, "R" } })
    {
        const auto pt = onObject (posOf (k));
        const auto tick = juce::Rectangle<float> (5.0f * s, 5.0f * s).withCentre (pt);
        g.setColour (fx.enabled ? colour::textPrimary : colour::textDisabled);
        g.fillRect (tick);
        g.drawText (text, juce::Rectangle<float> (14.0f * s, 12.0f * s).withCentre (pt.translated (0.0f, k == sbd::listenL ? -12.0f * s : 12.0f * s)).toNearestInt(),
                    juce::Justification::centred, false);
    }
    g.setColour (fx.enabled ? c : colour::textDisabled);
    g.drawEllipse (juce::Rectangle<float> (13.0f * s, 13.0f * s).withCentre (onObject (posOf (sbd::hit))), juce::jmax (1.5f, 2.0f * s));
}
} // namespace detail

inline bool paint (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> area, float s, const EffectSlot& fx, juce::Colour accent,
                   const History& history, bool demo, const char* param = nullptr)
{
    if (! handles (id.toRawUTF8()))
        return false;
    const auto a = area.reduced (5.0f * s);
    const auto c = fx.enabled ? accent : theme::colour::textDisabled;
    if (id == "fxresponse")
        detail::paintResponse (g, a, s, fx, c);
    else if (id == "fxtransfer")
        detail::paintTransfer (g, a, s, fx, c);
    else if (id == "spreadfield")
        detail::paintSpread (g, a, s, fx, c);
    else if (id == "fshift")
        detail::paintShift (g, a, s, fx, c);
    else if (id == "lowlifter")
        detail::paintLowLifter (g, a, s, fx, c);
    else if (id == "delaytaps")
        detail::paintDelayTaps (g, a, s, fx, c);
    else if (id == "reverbspace")
        detail::paintReverbSpace (g, a, s, fx, c);
    else if (id == "chorusvoices")
        detail::paintChorus (g, a, s, fx, c);
    else if (id == "utilitymatrix")
        detail::paintMatrix (g, a, s, fx, c);
    else if (id == "rhythmcurve")
        detail::paintRhythm (g, a, s, fx, c);
    else if (id == "pitchshift")
        detail::paintPitchShift (g, a, s, fx, c);
    else if (id == "vxgender")
        detail::paintGenderIcons (g, area, s);
    else if (id == "platterband") // round 190zv
        detail::paintPlatterBand (g, a, s, fx, c, param);
    else if (id == "soundboardbody") // round 190zv
        detail::paintSoundboardBody (g, a, s, fx, c);
    else if (id == "distructormodule")
        detail::paintDistructorModule (g, area.reduced (1.0f), s, fx, param);
    else if (id == "peakmeter")
        detail::paintPeakMeter (g, a, s, fx, c, history, demo);
    return true;
}
} // namespace lynx::designui
