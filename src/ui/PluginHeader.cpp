#include "ui/PluginHeader.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"

#include <map>

#include "core/EffectPresets.h"
#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/MixerOps.h"
#include "core/ParamHelp.h"
#include "engine/AudioEngine.h"
#include "engine/PluginHost.h"
#include "engine/Text.h"
#include "platform/Paths.h"
#include "ui/FlMods.h"
#include "ui/I18n.h"
#include "ui/PluginSkin.h"
#include "ui/Theme.h"
#include "ui/ValueControl.h"
#include "ui/HintBar.h"

namespace lynx::pluginheader
{
namespace
{
struct Snapshot
{
    EffectParams params {};
    std::vector<std::uint8_t> state;
    std::string presetName;

    bool operator== (const Snapshot& o) const { return params == o.params && state == o.state && presetName == o.presetName; }
};

struct SlotHistory
{
    EffectKind kind = EffectKind::eq;
    std::vector<Snapshot> undo, redo;
};

constexpr std::size_t maxSteps = 100;

std::map<std::pair<int, int>, SlotHistory>& histories()
{
    static std::map<std::pair<int, int>, SlotHistory> h;
    return h;
}

SlotHistory& historyOf (int track, int slot, EffectKind kind)
{
    auto& h = histories()[{ track, slot }];
    if (h.kind != kind) // another effect now sits in the slot
    {
        h = {};
        h.kind = kind;
    }
    return h;
}

Snapshot snapshotOf (const EffectSlot& fx) { return { fx.params, fx.state, fx.presetName }; }

void drawArrow (juce::Graphics& g, juce::Rectangle<float> r, bool left, juce::Colour c)
{
    juce::Path p;
    p.addTriangle (-3.0f, -5.0f, -3.0f, 5.0f, 4.0f, 0.0f);
    p.applyTransform (juce::AffineTransform::rotation (left ? juce::MathConstants<float>::pi : 0.0f).translated (r.getCentreX(), r.getCentreY()));
    g.setColour (c);
    g.fillPath (p);
}

// the preset box too narrow for a name: the arrow of a drop-down menu
constexpr float presetTextFrom = 50.0f;
void drawMenuArrow (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::Path p;
    p.addTriangle (-4.0f, -2.5f, 4.0f, -2.5f, 0.0f, 2.5f);
    p.applyTransform (juce::AffineTransform::translation (r.getCentreX(), r.getCentreY()));
    g.fillPath (p);
}

// a curved arrow (undo: pointing left, redo: right)
void drawTurn (juce::Graphics& g, juce::Rectangle<float> r, bool redo, juce::Colour c)
{
    const auto cx = r.getCentreX(), cy = r.getCentreY() + 1.5f;
    juce::Path arc;
    arc.addCentredArc (cx, cy, 5.0f, 5.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
    if (redo)
        arc.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, cx, cy));
    g.setColour (c);
    g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // the arrow head at the arc's upper end
    const auto tip = juce::Point<float> (redo ? cx + 0.5f : cx - 0.5f, cy - 5.0f);
    juce::Path head;
    const auto d = redo ? 1.0f : -1.0f;
    head.addTriangle (tip.x + d * 3.5f, tip.y, tip.x - d * 1.0f, tip.y - 3.5f, tip.x - d * 1.0f, tip.y + 3.5f);
    g.fillPath (head);
}

bool isLynxEngine (EffectKind kind)
{
    return flPluginsForEffect (kind).empty();
}

// "Keep the Mix when loading presets" (the reference reverbs' mix lock): per engine, a marker file in its presets folder
juce::File mixLockFile (EffectKind kind) { return userFolder (kind).getChildFile (".mixlock"); }
bool mixLocked (EffectKind kind) { return mixLockFile (kind).existsAsFile(); }
void setMixLocked (EffectKind kind, bool on)
{
    if (on)
    {
        userFolder (kind).createDirectory();
        mixLockFile (kind).create();
    }
    else
        mixLockFile (kind).deleteFile();
}

// the preset's parameters with the slot's Mix kept when the mix lock is on
EffectParams withMixLock (EffectKind kind, EffectParams params, const EffectParams& current)
{
    if (mixLocked (kind))
        if (const auto p = presets::paramByName (kind, "Mix"); p >= 0)
            params[(std::size_t) p] = current[(std::size_t) p];
    return params;
}
} // namespace

juce::File userFolder (EffectKind kind)
{
    return platform::settingsFile ("Presets").getChildFile (juce::File::createLegalFileName (utf8 (effectInfo (kind).name)));
}

juce::Array<juce::File> userPresets (EffectKind kind)
{
    auto files = userFolder (kind).findChildFiles (juce::File::findFiles, false, "*.lynxpreset");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) {
        return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
    });
    return files;
}

void clearHistory() { histories().clear(); }

juce::String describe (EffectKind kind, const char* param)
{
    // round 135: the texts moved to core/ParamHelp (tested; every LYNX engine has its own wording)
    const auto* text = paramhelp::describe (kind, param);
    return text != nullptr ? tr (text) : juce::String();
}

juce::String modeLine (EffectKind kind, const EffectParams& params, double bpm)
{
    const auto s = paramhelp::summary (kind, params);
    if (s.param < 0)
        return {};
    const auto& info = effectInfo (kind);
    auto line = tr (info.params[(std::size_t) s.param].name) + ": " + tr (lynx::utf8text::toJuce (formatEffectParam (kind, s.param, params[(std::size_t) s.param], bpm, params)));
    if (s.text != nullptr)
        line << juce::String::fromUTF8 (" \xe2\x80\x94 ") << tr (s.text);
    if (s.detail != nullptr)
        line << ", " << tr (s.detail);
    return line;
}

bool isMixLocked (EffectKind kind) { return mixLocked (kind); }
void toggleMixLock (EffectKind kind) { setMixLocked (kind, ! mixLocked (kind)); }

PresetBar::PresetBar (AudioEngine& e, int t, int s) : engine (e), track (t), slot (s)
{
    const auto& mixer = engine.getSong().mixer;
    if (track >= 0 && track < (int) mixer.size() && slot >= 0 && slot < (int) mixer[(std::size_t) track].effects.size())
        kind = mixer[(std::size_t) track].effects[(std::size_t) slot].kind; // (current() checks the kind: read it directly)
}

const EffectSlot* PresetBar::current() const
{
    const auto& mixer = engine.getSong().mixer;
    if (track < 0 || track >= (int) mixer.size() || slot < 0 || slot >= (int) mixer[(std::size_t) track].effects.size())
        return nullptr;
    const auto& fx = mixer[(std::size_t) track].effects[(std::size_t) slot];
    return fx.kind == kind ? &fx : nullptr;
}

bool PresetBar::hasLynxPresets() const
{
    return ! presets::factory (kind).empty() || isLynxEngine (kind);
}

bool PresetBar::flNative() const
{
    // (LYNX's simple built-ins list the presets of an FL plugin of the same role: they stay LYNX's engines)
    return ! isLynxEngine (kind) && kind != EffectKind::compressor && kind != EffectKind::limiter && kind != EffectKind::delay
           && kind != EffectKind::reverb && kind != EffectKind::utility;
}

juce::Rectangle<float> PresetBar::place (juce::Rectangle<float> area, bool withPresets, float keepLeft)
{
    presetsShown = withPresets;
    const auto h = juce::jmin (20.0f, area.getHeight() - 4.0f);
    const auto y = area.getCentreY() - h * 0.5f;
    auto x = area.getRight() - 4.0f;
    auto take = [&] (float w) {
        x -= w;
        return juce::Rectangle<float> (x, y, w, h);
    };
    if (withPresets)
    {
        rNext = take (18.0f);
        rPrev = take (18.0f);
        x -= 2.0f;
        // round 170k2: the preset box gives way to the title first (never below 70 px)
        const auto spare = area.getWidth() - keepLeft - narrowWidth (true);
        rPreset = take (juce::jlimit (70.0f, juce::jmax (70.0f, 70.0f + spare), juce::jlimit (70.0f, 180.0f, area.getWidth() * 0.26f)));
        x -= 8.0f;
    }
    else
        rNext = rPrev = rPreset = {};
    // narrow windows (Quell) keep the title readable: A / B without the copy button (round 170k2: also when the title needs its room)
    if (area.getWidth() >= 420.0f && x - 37.0f - (18.0f + 18.0f + 8.0f + 20.0f + 20.0f + 6.0f) - area.getX() >= keepLeft)
    {
        rCopy = take (34.0f);
        x -= 3.0f;
    }
    else
        rCopy = {};
    rB = take (18.0f);
    rA = take (18.0f);
    x -= 8.0f;
    rRedo = take (20.0f);
    rUndo = take (20.0f);
    x -= 6.0f;
    return area.withRight (juce::jmax (area.getX(), x));
}

HeaderSlots headerSlots (juce::Rectangle<float> header, float titleWant)
{
    HeaderSlots s;
    s.compact = header.getWidth() < compactBelow;
    const auto h = juce::jmin (20.0f, header.getHeight() - 4.0f);
    const auto y = header.getCentreY() - h * 0.5f;
    const auto x0 = header.getX(), right = header.getRight();
    s.menu = { x0 + 4.0f, y, 16.0f, h };
    float titleX;
    if (s.compact)
    {
        s.logo = { x0 + 21.0f, header.getY(), 17.0f, header.getHeight() };
        s.led = { x0 + 44.0f, header.getCentreY() };
        titleX = x0 + 51.0f;
    }
    else
    {
        s.logo = { x0 + 22.0f, header.getY(), 18.0f, header.getHeight() };
        s.led = { x0 + 48.0f, header.getCentreY() };
        titleX = x0 + 56.0f;
    }
    auto x = right;
    auto take = [&] (float gap, float w) {
        x -= gap + w;
        return juce::Rectangle<float> (x, y, w, h);
    };
    const auto c = s.compact;
    s.next = take (c ? 3.0f : 4.0f, c ? 14.0f : 16.0f);
    s.prev = take (0.0f, c ? 14.0f : 16.0f);
    constexpr float others = 192.0f; // (what the compact grid takes beside the title and the preset box; with the arrow alone 222)
    s.preset = take (2.0f, c ? juce::jlimit (presetArrow, 160.0f, header.getWidth() - others - titleWant) : 160.0f);
    s.copy = take (c ? 5.0f : 8.0f, c ? 26.0f : 30.0f);
    s.b = take (2.0f, c ? 16.0f : 18.0f);
    s.a = take (2.0f, c ? 16.0f : 18.0f);
    s.redo = take (c ? 5.0f : 8.0f, c ? 16.0f : 18.0f);
    s.undo = take (0.0f, c ? 16.0f : 18.0f);
    x -= c ? 4.0f : 6.0f;
    s.title = { titleX, header.getY(), juce::jmax (0.0f, x - titleX), header.getHeight() };
    return s;
}

juce::Rectangle<float> ledHitArea (const HeaderSlots& slots)
{
    // 14 px wide: from the end of LYNX's mark to the title's start (12 in the compact grid, where they are closer)
    return juce::Rectangle<float> (slots.compact ? 12.0f : 14.0f, 18.0f).withCentre (slots.led);
}

void clickLed (AudioEngine& engine, int track, int slot, const juce::ModifierKeys& mods)
{
    if (mods.isShiftDown()) // (the Mixer slot LED's Shift+click: FL's "Lock/Unlock State")
        engine.editSong ([track, slot] (Song& song) { mixerops::toggleSlotLock (song, track, slot); });
    else if (flmods::ctrl (mods) || mods.isAltDown()) // (its Ctrl / Alt+click: FL's "Solo/Unsolo")
        engine.editSong ([track, slot] (Song& song) { mixerops::soloSlot (song, track, slot); });
    else
        engine.editSong ([track, slot] (Song& song) {
            if (track >= 0 && track < (int) song.mixer.size() && slot >= 0 && slot < (int) song.mixer[(std::size_t) track].effects.size())
            {
                auto& fx = song.mixer[(std::size_t) track].effects[(std::size_t) slot];
                fx.enabled = ! fx.enabled;
            }
        });
    if (! mods.isShiftDown() && ! mods.isCtrlDown() && ! mods.isCommandDown() && ! mods.isAltDown()) // (round 193d: "Last tweaked" knows the switch; a lock or solo is none)
        ui::reportTweak (AutomationTarget { AutomationTargetKind::effectEnabled, track, slot, 0 });
}

juce::String ledHint()
{
    return tr ("Effect on/off: click bypasses.  Ctrl+click or Alt+click: solo this effect (again: all on).  Shift+click: lock its state");
}

void paintDisabledSlots (juce::Graphics& g, const HeaderSlots& slots)
{
    using namespace theme;
    const auto tone = colour::textSecondary.withAlpha (0.35f);
    drawTurn (g, slots.undo, false, tone);
    drawTurn (g, slots.redo, true, tone);
    g.setFont (font (type::small, true));
    for (const auto side : { 0, 1 })
    {
        const auto r = side == 0 ? slots.a : slots.b;
        g.setColour (colour::bg3.withAlpha (0.35f));
        g.fillRoundedRectangle (r, radius::sm);
        g.setColour (tone);
        g.drawText (side == 0 ? "A" : "B", r, juce::Justification::centred, false);
    }
    if (! slots.copy.isEmpty())
    {
        g.setColour (colour::bg3.withAlpha (0.35f));
        g.fillRoundedRectangle (slots.copy, radius::sm);
        g.setColour (tone);
        g.setFont (font (type::caption, true));
        g.drawText (juce::String::fromUTF8 ("A\xe2\x86\x92" "B"), slots.copy, juce::Justification::centred, false);
    }
}

juce::Rectangle<float> PresetBar::placeInGrid (juce::Rectangle<float> header, bool withPresets, float titleWant)
{
    presetsShown = withPresets;
    const auto s = headerSlots (header, titleWant);
    rUndo = s.undo;
    rRedo = s.redo;
    rA = s.a;
    rB = s.b;
    rCopy = s.copy;
    if (withPresets)
    {
        rPreset = s.preset;
        rPrev = s.prev;
        rNext = s.next;
    }
    else
        rNext = rPrev = rPreset = {};
    return s.title;
}

float PresetBar::narrowWidth (bool withPresets)
{
    // as place() lays it out below 420 px: (next, prev, gap, preset box, gap) + B, A, gap + redo, undo, gap + margin
    return (withPresets ? 18.0f + 18.0f + 2.0f + 70.0f + 8.0f : 0.0f) + 18.0f + 18.0f + 8.0f + 20.0f + 20.0f + 6.0f + 4.0f;
}

void PresetBar::paint (juce::Graphics& g, juce::Colour accent) const
{
    using namespace theme;
    const auto* fx = current();
    if (fx == nullptr)
        return;
    const auto& h = histories();
    const auto it = h.find ({ track, slot });
    const auto canUndo = it != h.end() && it->second.kind == kind && ! it->second.undo.empty();
    const auto canRedo = it != h.end() && it->second.kind == kind && ! it->second.redo.empty();
    auto tone = [&] (Part p, bool enabled) {
        return ! enabled ? colour::textDisabled : hovered == p ? accent : colour::textSecondary;
    };

    drawTurn (g, rUndo, false, tone (Part::undo, canUndo));
    drawTurn (g, rRedo, true, tone (Part::redo, canRedo));

    // A / B: the live setting lit; the copy button names the direction
    const auto showingB = fx->abShowingB;
    for (const auto side : { 0, 1 })
    {
        const auto r = side == 0 ? rA : rB;
        const auto lit = (side == 1) == showingB;
        skin::button (g, r, lit, hovered == (side == 0 ? Part::a : Part::b), accent, radius::sm);
        g.setColour (! lit ? colour::textSecondary : skin::litText (accent));
        g.setFont (font (type::small, true));
        g.drawText (side == 0 ? "A" : "B", r, juce::Justification::centred, false);
    }
    if (! rCopy.isEmpty())
    {
        skin::button (g, rCopy, false, hovered == Part::copy, accent, radius::sm);
        g.setColour (hovered == Part::copy ? colour::textPrimary : colour::textSecondary);
        g.setFont (font (type::caption, true));
        g.drawText (showingB ? juce::String::fromUTF8 ("B\xe2\x86\x92" "A") : juce::String::fromUTF8 ("A\xe2\x86\x92" "B"), rCopy,
                    juce::Justification::centred, false);
    }

    if (! presetsShown)
        return;
    skin::valuePlate (g, rPreset, radius::md);
    if (hovered == Part::preset)
    {
        g.setColour (accent.withAlpha (theme::alpha::line));
        g.drawRoundedRectangle (rPreset.reduced (0.5f), radius::md, 1.0f);
    }
    const auto label = presetLabel();
    const auto named = fx->presetName.size() > 0;
    g.setColour (named ? colour::textPrimary : colour::textSecondary);
    if (rPreset.getWidth() < presetTextFrom) // (a narrow window: the menu's arrow; the hint bar has the preset's name)
        drawMenuArrow (g, rPreset);
    else
        ui::drawFittingText (g, label, rPreset.reduced (6.0f, 0.0f), juce::Justification::centred, font (type::small, named), 7.5f, 0.0f); // (round 165)
    drawArrow (g, rPrev, true, hovered == Part::prev ? accent : colour::textSecondary);
    drawArrow (g, rNext, false, hovered == Part::next ? accent : colour::textSecondary);
}

juce::String PresetBar::presetLabel (const FlPresets* flPresets) const
{
    if (flPresets != nullptr && ! hasLynxPresets() && flPresets->name)
    {
        const auto n = flPresets->name();
        return n.isNotEmpty() ? n : tr ("(no preset)");
    }
    const auto* fx = current();
    if (fx != nullptr && ! fx->presetName.empty())
        return utf8 (fx->presetName.c_str());
    return flNative() ? tr ("Presets") : tr ("(no preset)"); // (round 190tn: FL's wrapper reads "Presets" with none loaded)
}

Part PresetBar::partAt (juce::Point<float> p) const
{
    if (rUndo.contains (p)) return Part::undo;
    if (rRedo.contains (p)) return Part::redo;
    if (rA.contains (p)) return Part::a;
    if (rB.contains (p)) return Part::b;
    if (rCopy.contains (p)) return Part::copy;
    if (presetsShown)
    {
        if (rPreset.contains (p)) return Part::preset;
        if (rPrev.contains (p)) return Part::prev;
        if (rNext.contains (p)) return Part::next;
    }
    return Part::none;
}

bool PresetBar::hover (juce::Point<float> p)
{
    const auto part = partAt (p);
    if (part == hovered)
        return false;
    hovered = part;
    return true;
}

juce::String PresetBar::hintFor (Part part) const
{
    switch (part)
    {
        case Part::undo: return tr ("Undo this plugin's last change");
        case Part::redo: return tr ("Redo this plugin's change");
        case Part::a: return tr ("Setting A: compare two settings (A / B)");
        case Part::b: return tr ("Setting B: compare two settings (A / B)");
        case Part::copy: return tr ("Copy the setting you hear to the other one (A / B)");
        case Part::preset:
            if (const auto* fx = current(); fx != nullptr && ! fx->presetName.empty() && rPreset.getWidth() < presetTextFrom)
                return utf8 (fx->presetName.c_str()) + "  -  " + tr ("Presets: factory presets, your presets, save");
            return tr ("Presets: factory presets, your presets, save");
        case Part::prev: return tr ("Previous preset");
        case Part::next: return tr ("Next preset");
        case Part::none: break;
    }
    return {};
}

void PresetBar::willEdit()
{
    const auto* fx = current();
    if (fx == nullptr)
        return;
    const auto now = juce::Time::getMillisecondCounter();
    if (gesture || now - lastEdit > 600)
    {
        auto& h = historyOf (track, slot, kind);
        const auto snap = snapshotOf (*fx);
        if (h.undo.empty() || ! (h.undo.back() == snap))
        {
            h.undo.push_back (snap);
            if (h.undo.size() > maxSteps)
                h.undo.erase (h.undo.begin());
        }
        h.redo.clear();
    }
    gesture = false;
    lastEdit = now;
}

void PresetBar::restore (const EffectParams& params, const std::vector<std::uint8_t>& state, const std::string& presetName, bool undoable)
{
    engine.editSong ([t = track, s = slot, k = kind, params, state, presetName] (Song& song) {
        if (t >= (int) song.mixer.size() || s >= (int) song.mixer[(std::size_t) t].effects.size())
            return;
        auto& fx = song.mixer[(std::size_t) t].effects[(std::size_t) s];
        if (fx.kind != k)
            return;
        fx.params = params;
        fx.state = state;
        fx.presetName = presetName;
    }, undoable);
}

void PresetBar::click (Part part, juce::Component& owner, const FlPresets* flPresets)
{
    const auto* fx = current();
    if (fx == nullptr)
        return;
    auto& h = historyOf (track, slot, kind);
    switch (part)
    {
        case Part::undo:
        case Part::redo:
        {
            auto& from = part == Part::undo ? h.undo : h.redo;
            auto& to = part == Part::undo ? h.redo : h.undo;
            if (from.empty())
                return;
            to.push_back (snapshotOf (*fx));
            const auto snap = from.back();
            from.pop_back();
            restore (snap.params, snap.state, snap.presetName);
            gesture = true;
            break;
        }
        case Part::a:
        case Part::b:
        {
            const auto wantB = part == Part::b;
            if (wantB == fx->abShowingB)
                return;
            engine.editSong ([t = track, s = slot] (Song& song) {
                auto& target = song.mixer[(std::size_t) t].effects[(std::size_t) s];
                std::vector<float> live (target.params.begin(), target.params.end());
                if (target.abOther.empty()) // B used for the first time: it starts as a copy of A
                    target.abOther = live;
                for (std::size_t i = 0; i < target.params.size() && i < target.abOther.size(); ++i)
                    target.params[i] = target.abOther[i];
                target.abOther = live;
                target.abShowingB = ! target.abShowingB;
            });
            gesture = true;
            break;
        }
        case Part::copy:
            engine.editSong ([t = track, s = slot] (Song& song) {
                auto& target = song.mixer[(std::size_t) t].effects[(std::size_t) s];
                target.abOther.assign (target.params.begin(), target.params.end());
            });
            break;
        case Part::preset: showPresetMenu (owner, flPresets); break;
        case Part::prev: stepPreset (-1, flPresets); break;
        case Part::next: stepPreset (1, flPresets); break;
        case Part::none: break;
    }
    owner.repaint();
}

void PresetBar::loadFactory (int index)
{
    const auto& list = presets::factory (kind);
    const auto* fx = current();
    if (fx == nullptr || index < 0 || index >= (int) list.size())
        return;
    gesture = true;
    willEdit();
    const auto& preset = list[(std::size_t) index];
    restore (withMixLock (kind, presets::apply (kind, preset, engine.getSong().bpm, nullptr, &fx->params), fx->params),
             preset.state.empty() ? fx->state.vec() : preset.state, preset.name); // round 168m: Gross Beat presets bring their slots
    gesture = true;
}

void PresetBar::loadUser (const juce::File& file)
{
    const auto* fx = current();
    if (fx == nullptr)
        return;
    const auto loaded = presets::fromText (kind, file.loadFileAsString().toStdString());
    if (! loaded)
        return;
    gesture = true;
    willEdit();
    restore (withMixLock (kind, loaded->params, fx->params), loaded->hasState ? loaded->state : fx->state.vec(),
             loaded->name.empty() ? file.getFileNameWithoutExtension().toStdString() : loaded->name);
    gesture = true;
}

void PresetBar::stepPreset (int delta, const FlPresets* flPresets)
{
    if (! hasLynxPresets())
    {
        if (flPresets != nullptr && flPresets->step)
            flPresets->step (delta);
        return;
    }
    const auto* fx = current();
    if (fx == nullptr)
        return;
    const auto& factory = presets::factory (kind);
    const auto users = userPresets (kind);
    const auto own = (int) factory.size() + users.size();
    const auto fl = flPresets != nullptr && flPresets->count && flPresets->load ? flPresets->count() : 0; // round 168r
    const auto count = own + fl;
    if (count == 0)
        return;
    // round 190tn (issue #363): an FL native runs through FL's presets first, then LYNX's bank, then the user's (FL's
    // wrapper: one list, ◀ ▶ wrap, "<name> <n> / <N>" in the hint bar, an undo step "next/previous preset")
    const auto flFirst = flNative();
    const auto flBase = flFirst ? 0 : own, factoryBase = flFirst ? fl : 0, userBase = factoryBase + (int) factory.size();
    int at = -1;
    if (fl > 0 && flPresets->index)
        if (const auto i = flPresets->index(); i >= 0 && i < fl)
            at = flBase + i;
    for (int i = 0; i < (int) factory.size() && at < 0; ++i)
        if (factory[(std::size_t) i].name == fx->presetName)
            at = factoryBase + i;
    for (int i = 0; i < users.size() && at < 0; ++i)
        if (users[i].getFileNameWithoutExtension().toStdString() == presets::fileNameFor (fx->presetName))
            at = userBase + i;
    at = at < 0 ? (delta > 0 ? 0 : count - 1) : (at + delta + count) % count;
    engine.nameNextStep (undonames::Action::presetStep);
    if (at >= flBase && at < flBase + fl)
        flPresets->load (at - flBase);
    else if (at >= factoryBase && at < factoryBase + (int) factory.size())
        loadFactory (at - factoryBase);
    else
        loadUser (users[at - userBase]);
    if (flFirst)
        if (const auto* now = current())
            ui::postHint ({ utf8 (now->presetName.c_str()), juce::String (std::to_string (at + 1) + " / " + std::to_string (count)) }, 2500);
}

void PresetBar::showPresetMenu (juce::Component& owner, const FlPresets* flPresets)
{
    if (current() == nullptr)
        return;
    auto menu = buildPresetMenu (owner, flPresets);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withTargetScreenArea (owner.localAreaToGlobal (rPreset.toNearestInt())));
}

juce::PopupMenu PresetBar::buildPresetMenu (juce::Component& owner, const FlPresets* flPresets)
{
    const auto* fx = current();
    juce::PopupMenu menu;
    if (fx == nullptr)
        return menu;
    // round 190tn (issue #363): an FL native lists FL's presets first, as FL's wrapper does (its folders as submenus), then
    // LYNX's own bank in a "LYNX" group, then the user's; FL's Randomize and Hybridize follow, then LYNX's own actions
    const auto flFirst = flNative();
    juce::PopupMenu flMenu;
    if (flPresets != nullptr && flPresets->addTo)
        flPresets->addTo (flMenu);
    if (flFirst)
        menu = flMenu;
    const auto& factory = presets::factory (kind);
    if (! factory.empty())
    {
        std::map<std::string, juce::PopupMenu> folders;
        std::vector<std::string> order;
        for (int i = 0; i < (int) factory.size(); ++i)
        {
            const auto& p = factory[(std::size_t) i];
            if (folders.find (p.folder) == folders.end())
                order.push_back (p.folder);
            folders[p.folder].addItem (utf8 (p.name.c_str()), true, p.name == fx->presetName, [this, i] {
                engine.nameNextStep (undonames::Action::presetSelect);
                loadFactory (i);
            });
        }
        if (! flFirst)
            menu.addSectionHeader (tr ("LYNX SHARE presets"));
        else if (menu.getNumItems() > 0)
            menu.addSectionHeader ("LYNX"); // (the brand: not translated)
        for (const auto& f : order)
            if (f.empty())
                for (juce::PopupMenu::MenuItemIterator it (folders[f]); it.next();)
                    menu.addItem (it.getItem());
            else
                menu.addSubMenu (tr (f.c_str()), folders[f]);
    }
    const auto users = userPresets (kind);
    if (! users.isEmpty())
    {
        menu.addSectionHeader (tr ("Your presets"));
        for (const auto& f : users)
            menu.addItem (f.getFileNameWithoutExtension(), true, f.getFileNameWithoutExtension().toStdString() == presets::fileNameFor (fx->presetName),
                          [this, f] {
                              engine.nameNextStep (undonames::Action::presetSelect);
                              loadUser (f);
                          });
    }
    if (! flFirst && flMenu.getNumItems() > 0)
    {
        if (menu.getNumItems() == 0)
            menu = flMenu;
        else
            menu.addSubMenu (tr ("FL Studio presets"), flMenu);
    }
    if (flFirst && flPresets != nullptr && flPresets->addActions)
    {
        menu.addSeparator();
        flPresets->addActions (menu);
    }
    menu.addSeparator();
    juce::Component::SafePointer<juce::Component> safe (&owner);
    menu.addItem (tr ("Copy the setting you hear to the other one (A / B)"), [this, safe] {
        if (safe != nullptr)
            click (Part::copy, *safe);
    });
    menu.addItem (tr ("Save preset..."), [this, safe] {
        if (safe != nullptr)
            saveAs (*safe);
    });
    for (const auto& f : users)
        if (f.getFileNameWithoutExtension().toStdString() == presets::fileNameFor (fx->presetName) && ! fx->presetName.empty())
        {
            menu.addItem (tr ("Delete preset \"{0}\"", { f.getFileNameWithoutExtension() }), [this, f, safe] {
                f.deleteFile();
                engine.editSong ([t = track, s = slot] (Song& song) { song.mixer[(std::size_t) t].effects[(std::size_t) s].presetName.clear(); }, false);
                if (safe != nullptr)
                    safe->repaint();
            });
            break;
        }
    if (presets::paramByName (kind, "Mix") >= 0)
        menu.addItem (tr ("Keep the Mix when loading presets"), true, mixLocked (kind), [this] { setMixLocked (kind, ! mixLocked (kind)); });
    menu.addItem (tr ("Show the presets folder"), [this] {
        const auto folder = userFolder (kind);
        folder.createDirectory();
        folder.revealToUser();
    });
    return menu;
}

void PresetBar::saveAs (juce::Component& owner)
{
    const auto* fx = current();
    if (fx == nullptr)
        return;
    auto* window = new juce::AlertWindow (tr ("Save preset"), tr ("Name of the preset:"), juce::MessageBoxIconType::NoIcon, &owner);
    window->addTextEditor ("name", fx->presetName.empty() ? tr ("My preset") : utf8 (fx->presetName.c_str()));
    window->addButton (tr ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::Component> safe (&owner);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window, safe] (int result) {
        const auto name = window->getTextEditorContents ("name").trim();
        if (result != 1 || name.isEmpty() || safe == nullptr)
            return;
        const auto* slotNow = current();
        if (slotNow == nullptr)
            return;
        const auto folder = userFolder (kind);
        folder.createDirectory();
        const auto file = folder.getChildFile (utf8 (presets::fileNameFor (name.toStdString()).c_str()) + ".lynxpreset");
        safewrite::replaceWithText (file, utf8 (presets::toText (kind, name.toStdString(), slotNow->params, &slotNow->state.vec()).c_str()));
        engine.editSong ([t = track, s = slot, n = name.toStdString()] (Song& song) { song.mixer[(std::size_t) t].effects[(std::size_t) s].presetName = n; }, false);
        safe->repaint();
    }), true);
}
// --- One-click sidechain (round 177b) ------------------------------------------------------------------------------
bool takesSidechain (AudioEngine& engine, int track, int slot)
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size() || slot < 0 || slot >= (int) song.mixer[(std::size_t) track].effects.size())
        return false;
    const auto kind = song.mixer[(std::size_t) track].effects[(std::size_t) slot].kind;
    if (kind == EffectKind::plugin)
    {
        const auto effect = engine.getEffect (track, slot);
        const auto* plugin = dynamic_cast<const PluginEffect*> (effect.get());
        return plugin != nullptr && plugin->canTakeSideInput(); // (on only once a source is picked: issue #109)
    }
    return mixerops::acceptsSidechain (kind);
}

juce::String sidechainSourceText (const Song& song, const EffectSlot& fx, bool second)
{
    const auto source = second ? fx.sidechain2 : fx.sidechain;
    if (source <= 0 || source >= (int) song.mixer.size())
        return {};
    return juce::String (source) + " " + lynx::utf8text::toJuce (song.mixer[(std::size_t) source].name);
}

void addSidechainPicker (juce::PopupMenu& menu, AudioEngine& engine, int track, int slot, bool second)
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size() || slot < 0 || slot >= (int) song.mixer[(std::size_t) track].effects.size())
        return;
    const auto& fx = song.mixer[(std::size_t) track].effects[(std::size_t) slot];
    const auto current = second ? fx.sidechain2 : fx.sidechain;
    auto pick = [&engine, track, slot, second] (int from) {
        auto result = mixerops::SidechainPick::invalid;
        engine.editSong ([&] (Song& s) { result = mixerops::sidechainFrom (s, track, slot, from, second); });
        const auto& now = engine.getSong();
        if (result == mixerops::SidechainPick::linked && from < (int) now.mixer.size())
            ui::postHint ({ tr ("Sidechain") + ": " + juce::String (from) + " " + lynx::utf8text::toJuce (now.mixer[(std::size_t) from].name)
                                + juce::String::fromUTF8 (" \xe2\x86\x92 ") + juce::String (track) + " "
                                + lynx::utf8text::toJuce (now.mixer[(std::size_t) track].name),
                            tr ("The source still plays through its own outputs.") }, 4000);
        else if (result == mixerops::SidechainPick::cycle)
            ui::postHint ({ tr ("Sidechain"), tr ("That track is fed by this one: the link would make a loop.") }, 4000);
    };
    menu.addItem (tr ("None"), true, current < 0, [pick] { pick (-1); });
    menu.addSeparator();
    for (int t = 1; t < (int) song.mixer.size(); ++t)
    {
        if (t == track)
            continue;
        const auto loop = track != 0 && ! song.routes (t, track) && ! song.canRoute (t, track);
        auto text = juce::String (t) + " " + lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name);
        if (loop)
            text << " (" << tr ("loop") << ")";
        menu.addItem (text, ! loop, current == t, [pick, t] { pick (t); });
    }
    // round 190zu-C (E-routing dfa6c9): where the source is tapped, as Live's "Audio From" second chooser (Post Mixer = FL's
    // tap, the default), and the sidechain summed to mono
    if (! second && current > 0)
    {
        auto setTap = [&engine, track, slot] (EffectSlot::SideTap tap, int mono) {
            engine.editSong ([&] (Song& s) {
                if (track < (int) s.mixer.size() && slot < (int) s.mixer[(std::size_t) track].effects.size())
                {
                    auto& e = s.mixer[(std::size_t) track].effects[(std::size_t) slot];
                    e.sideTap = tap;
                    if (mono >= 0)
                        e.sideMono = mono != 0;
                }
            });
        };
        juce::PopupMenu taps;
        const std::array<std::pair<EffectSlot::SideTap, juce::String>, 3> choices { { { EffectSlot::SideTap::postMixer, tr ("Post Mixer") },
                                                                                      { EffectSlot::SideTap::preFx, tr ("Pre FX") },
                                                                                      { EffectSlot::SideTap::postFx, tr ("Post FX") } } };
        for (const auto& [tap, name] : choices)
            taps.addItem (name, true, fx.sideTap == tap, [setTap, tap = tap] { setTap (tap, -1); });
        taps.addSeparator();
        taps.addItem (tr ("Mono"), true, fx.sideMono, [setTap, tap = fx.sideTap, mono = fx.sideMono] { setTap (tap, mono ? 0 : 1); });
        menu.addSeparator();
        menu.addSubMenu (tr ("Tap point"), taps);
    }
}

void showSidechainPicker (AudioEngine& engine, int track, int slot, juce::Component* target, juce::Rectangle<int> area, bool second)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (second ? tr ("Carrier from") : tr ("Sidechain from"));
    addSidechainPicker (menu, engine, track, slot, second);
    auto options = juce::PopupMenu::Options();
    if (target != nullptr)
        options = area.isEmpty() ? options.withTargetComponent (target)
                                 : options.withTargetScreenArea (target->localAreaToGlobal (area));
    menu.showMenuAsync (options);
}

} // namespace lynx::pluginheader
