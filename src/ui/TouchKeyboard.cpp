#include "engine/SafeWrite.h"
#include "ui/TouchKeyboard.h"
#include "engine/SafeText.h"
#include "core/NoteNames.h"

#include <array>
#include <map>
#include <set>

#include "core/ChordLaneOps.h" // round 190pf
#include "core/ChordReadout.h"
#include "core/HeldNotes.h"
#include "core/ProjectKey.h"
#include "core/ScaleKeys.h"
#include "core/TouchKeyboard.h"
#include "core/TouchPads.h"
#include "engine/AudioEngine.h"
#include "engine/SafeJson.h"
#include "platform/Paths.h"
#include "ui/ColourPicker.h"
#include "ui/I18n.h"
#include "ui/ValueControl.h"
#include "ui/SettingsPages.h"
#include "ui/SimpleLook.h"
#include "ui/Theme.h"
#include "ui/TextCache.h"
#include "ui/ToolWindow.h"

namespace lynx
{
namespace
{
juce::String keyName (int key)
{
    return juce::String (notenames::keyName (key)); // Settings › General › Note names (round 165f)
}

juce::String utf8 (const std::string& s) { return lynx::utf8text::toJuce (s); }

// "A minor", "C Dorian" (the Key button's names)
juce::String projectKeyText (const Song& song)
{
    const auto key = projectkey::get (song);
    if (! key)
        return tr ("No key");
    return utf8 (projectkey::rootName (key->root)) + " " + tr (projectkey::shortScaleName (key->flScale).c_str());
}

// The scale selector on the keyboard (round 190ds, BandLab's "Scale" on the instrument, FL Studio Mobile's key locker):
// the project key, the same one the toolbar's Key button sets (one undo step)
juce::PopupMenu keyMenu (AudioEngine& engine)
{
    const auto current = projectkey::get (engine.getSong());
    auto set = [&engine] (std::optional<projectkey::Key> key) { engine.editSong ([key] (Song& s) { projectkey::set (s, key); }); };
    const auto order = projectkey::commonFirst();
    juce::PopupMenu menu;
    auto roots = [&] (int flScale) {
        juce::PopupMenu m;
        for (int root = 0; root < 12; ++root)
            m.addItem (utf8 (projectkey::rootName (root)), true, current && current->root == root && current->flScale == flScale,
                       [set, root, flScale] { set (projectkey::Key { root, flScale }); });
        return m;
    };
    menu.addSectionHeader (tr ("Project key"));
    menu.addSubMenu (tr ("Major"), roots (order[0]), true, nullptr, current && current->flScale == order[0]);
    menu.addSubMenu (tr ("Minor"), roots (order[1]), true, nullptr, current && current->flScale == order[1]);
    juce::PopupMenu more;
    for (std::size_t i = 2; i < order.size(); ++i)
    {
        const auto fl = order[i];
        more.addSubMenu (tr (projectkey::shortScaleName (fl).c_str()), roots (fl), true, nullptr, current && current->flScale == fl);
        if (i == 9)
            more.addSeparator();
    }
    menu.addSubMenu (tr ("Other scales"), more);
    menu.addSeparator();
    menu.addItem (tr ("No key"), true, ! current, [set] { set (std::nullopt); });
    return menu;
}
void showKeyMenu (AudioEngine& engine, juce::Component* target) { keyMenu (engine).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target)); }

std::function<std::string (int)>& typingLetterSource()
{
    static std::function<std::string (int)> source;
    return source;
}

// Live notes of one of the play surfaces, recorded like the typing keyboard's; drawn pressed while held. With Sustain
// (round 190ds) a released note sounds on until Sustain goes off (or the same key is played again).
struct Player
{
    explicit Player (AudioEngine& e, std::function<void()> changedFn) : engine (e), changed (std::move (changedFn)), notes ([this] (int ch, int key, float velocity, bool on) {
                                                                          if (! on && sustain)
                                                                          {
                                                                              sustained.insert ({ ch, key });
                                                                              return;
                                                                          }
                                                                          if (on && sustained.erase ({ ch, key }) > 0)
                                                                              send (ch, key, 0.0f, false);
                                                                          send (ch, key, velocity, on);
                                                                      })
    {
    }
    ~Player()
    {
        notes.releaseAll();
        sustain = false;
        flush();
    }
    void send (int ch, int key, float velocity, bool on)
    {
        if (live)
            engine.sendLiveNote (ch, key, velocity, on, true);
        if (on)
            shown[key] = velocity;
        else
            shown.erase (key);
        if (changed)
            changed();
    }
    // the notes Sustain holds stop
    void flush()
    {
        const auto held = sustained;
        sustained.clear();
        for (const auto& [ch, key] : held)
            send (ch, key, 0.0f, false);
    }
    void setSustain (bool on)
    {
        sustain = on;
        if (! on)
            flush();
    }
    AudioEngine& engine;
    std::function<void()> changed;
    std::set<std::pair<int, int>> sustained;
    bool sustain = false;
    HeldNotes notes;
    std::map<int, float> shown; // key → velocity
    bool live = true;
};

class Keys final : public juce::Component
{
    AudioEngine& engine;
    Player player;

public:
    std::function<int()> channel;              // the channel to play (-1: none)
    std::function<float (float)> fixedVelocity; // returns < 0 when the position decides
    bool labels = true;
    // round 190jc (design190ia SG-12, the Simple dock's keyboard): the typing letters in 16 px keycaps (#2c2f37 on #eceef2,
    // about 11:1; they were #8a8f99 on the white key, 2.34:1) and darker note names (#4a4e57, 6:1). FL's Touch keyboard
    // window keeps its look.
    bool keycaps = false;
    // round 190jj (capture190ji §1b, shots/bl-b-keys-held-vs-playback.png): BandLab fills a held key with the track's
    // colour and turns its label white; the song's playback lights no key (only held keys: here, the computer keys or a
    // MIDI keyboard). Empty: FL's Touch keyboard look (the accent, by velocity).
    std::function<juce::Colour()> heldColour;
    touchkb::Layout layout;
    std::map<int, float>& shown;               // key → velocity, for drawing (also the snapshot's pressed keys)
    // round 190zp-c (FL's Touch keyboard, C-touchKeyboard 1c6fde): the Root note. A key plays key + 60 - root (FL: "Set a
    // root note (this will transpose the keyboard). The default is C5"); the root key is drawn in FL's root colour (its
    // MIDI keyboard's MiddleColor, a light blue) and a right-click on a key makes it the root. Only the window marks it
    // (`markRoot`); the Simple dock's keyboard keeps C5 and no mark.
    int root = touchpads::defaultRoot;
    bool markRoot = false;
    std::function<void (int)> onRootPicked; // a right-click picked `key` as the root
    std::function<void()> onTouched;        // a key was touched (the window's "current keyboard" for its menu)

    explicit Keys (AudioEngine& e) : engine (e), player (e, [this] { repaint(); }), shown (player.shown)
    {
        setRepaintsOnMouseActivity (false);
    }



    void setLive (bool on) { player.live = on; }
    void setSustain (bool on) { player.setSustain (on); }
    // Keys held on the typing piano or a MIDI input (AudioEngine::heldInputKeyBits, all channels): drawn pressed too.
    void setHeldElsewhere (std::array<std::uint64_t, 2> bits)
    {
        if (bits == elsewhere)
            return;
        elsewhere = bits;
        repaint();
    }
    void releaseAll()
    {
        player.notes.releaseAll();
        player.flush();
    }

    void resized() override
    {
        layout.width = (float) getWidth();
        layout.height = (float) getHeight();
    }

    // the typing key that plays `key` now ("" when the typing keyboard is off or no key plays it)
    static std::string typingLetter (int key)
    {
        const auto& source = typingLetterSource();
        return source ? source (key) : std::string();
    }

    // Lock to key (round 190ds): the keys outside the project key don't play
    bool locked (int key) const
    {
        if (! scalekeys::current().lockToKey)
            return false;
        const auto k = projectkey::get (engine.getSong());
        return k && ! projectkey::contains (*k, key);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg0);
        const auto top = layout.lowest, last = layout.highest();
        // the keys held here, and those held elsewhere: the computer keys or a MIDI keyboard (round 190t)
        auto pressed = shown;
        if (const auto offset = touchpads::played (0, root); offset != 0) // (transposed: the key pressed lights with the note played)
            for (const auto& [key, velocity] : shown)
                if (key - offset >= 0 && key - offset <= 127)
                    pressed.emplace (key - offset, velocity);
        const auto trackColour = heldColour ? heldColour() : juce::Colour();
        for (int key = 0; key < 128; ++key)
            if ((elsewhere[(std::size_t) (key >> 6)] >> (key & 63) & 1u) != 0)
                pressed.emplace (key, 0.8f);
        auto draw = [&] (bool black) {
            for (int key = top; key <= last + 1 && key <= 127; ++key)
            {
                if (touchkb::isBlack (key) != black || (key > last && ! black))
                    continue;
                const auto r = layout.keyRect (key);
                if (r.x + r.w > layout.width + 0.5f)
                    continue;
                auto box = juce::Rectangle<float> (r.x, r.y, r.w, r.h);
                const auto held = pressed.find (key);
                const auto off = locked (key);
                if (! black)
                {
                    box = box.reduced (1.0f, 0.0f).withTrimmedBottom (1.0f);
                    auto fill = held == pressed.end()             ? (markRoot && key == root ? rootColour() : theme::colour::keyWhite)
                                : ! trackColour.isTransparent() ? trackColour
                                                                : theme::colour::keyWhite.interpolatedWith (theme::colour::accent, 0.35f + 0.5f * held->second);
                    g.setColour (off ? fill.withMultipliedBrightness (0.45f) : fill);
                    g.fillRoundedRectangle (box, 3.0f);
                    if (markRoot && key % 12 == 0 && key != root && held == pressed.end() && ! off) // FL's window shades its C keys
                    {
                        g.setColour (theme::colour::keyWhite.darker (0.12f));
                        g.fillRoundedRectangle (box, 3.0f);
                    }
                    if (labels && (key % 12 == 0 || held != pressed.end() || (markRoot && box.getWidth() >= 16.0f))) // (FL labels every white key)
                    {
                        g.setColour (held != pressed.end() ? (trackColour.isTransparent() ? theme::colour::onAccent : juce::Colours::white)
                                                           : juce::Colour (keycaps ? 0xff4a4e57 : 0xff6b707a));
                        g.setFont (theme::font (theme::type::caption, key % 12 == 0));
                        g.drawText (keyName (key), box.withTrimmedBottom (6.0f).toNearestInt(), juce::Justification::centredBottom);
                    }
                    if (const auto letter = typingLetter (key); ! letter.empty()) // the typing key that plays it (round 190ds)
                    {
                        const auto place = box.withTrimmedTop (box.getHeight() * 0.64f).withHeight (16.0f);
                        if (keycaps && box.getWidth() >= 18.0f)
                        {
                            const auto cap = place.withSizeKeepingCentre (16.0f, 16.0f);
                            g.setColour (juce::Colour (0xffeceef2));
                            g.fillRoundedRectangle (cap, 3.0f);
                            g.setColour (juce::Colour (0xffa1a6b0));
                            g.drawRoundedRectangle (cap.reduced (0.5f), 3.0f, 1.0f);
                            g.setColour (juce::Colour (0xff2c2f37));
                            g.setFont (theme::font (theme::type::caption, true));
                            g.drawText (letter, cap.toNearestInt(), juce::Justification::centred);
                        }
                        else
                        {
                            g.setColour (juce::Colour (0xff8a8f99));
                            g.setFont (theme::monoFont (theme::type::caption));
                            g.drawText (letter, place.toNearestInt(), juce::Justification::centred);
                        }
                    }
                }
                else
                {
                    g.setColour (held != pressed.end() ? (trackColour.isTransparent() ? theme::colour::accent.withMultipliedBrightness (0.6f + 0.4f * held->second) : trackColour)
                                 : off                         ? theme::colour::bg4 // (locked out: a flat grey)
                                 : markRoot && key == root     ? rootColour().darker (0.35f)
                                                               : theme::colour::keyBlack);
                    g.fillRoundedRectangle (box.withTrimmedTop (-3.0f), 3.0f);
                    g.setColour (juce::Colours::white.withAlpha (off ? 0.02f : 0.07f));
                    g.fillRect (box.reduced (3.0f, 0.0f).withTrimmedTop (box.getHeight() - 6.0f));
                    if (const auto letter = typingLetter (key); ! letter.empty())
                    {
                        g.setColour (juce::Colour (0xffa1a6b0));
                        g.setFont (theme::monoFont (theme::type::caption));
                        g.drawText (letter, box.withTrimmedTop (box.getHeight() - 22.0f).withTrimmedBottom (6.0f).toNearestInt(), juce::Justification::centred);
                    }
                }
            }
        };
        draw (false);
        draw (true);
        // the window's top edge over the keys
        g.setColour (theme::colour::accent.withAlpha (theme::alpha::strong));
        g.fillRect (0, 0, getWidth(), 2);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (onTouched)
            onTouched();
        if (e.mods.isPopupMenu() && onRootPicked) // FL: "Right-click a note to set it as the root note"
        {
            if (const auto key = layout.noteAt (e.position.x, e.position.y); key >= 0 && key <= touchpads::rootMenuLast)
                onRootPicked (key);
            return;
        }
        touch (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! (e.mods.isPopupMenu() && onRootPicked))
            touch (e);
    }
    void mouseUp (const juce::MouseEvent& e) override { player.notes.releaseTag (e.source.getIndex()); }
    void mouseExit (const juce::MouseEvent& e) override
    {
        if (! e.mods.isAnyMouseButtonDown())
            player.notes.releaseTag (e.source.getIndex());
    }
    // FL's root colour (its keyboard's MiddleColor): a light blue, from the theme's info blue
    static juce::Colour rootColour() { return theme::colour::info.interpolatedWith (theme::colour::keyWhite, 0.35f); }
    void focusLost (FocusChangeType) override { player.notes.releaseAll(); }
    void visibilityChanged() override
    {
        if (! isShowing())
            player.notes.releaseAll();
    }
    void parentHierarchyChanged() override
    {
        if (! isShowing())
            player.notes.releaseAll();
    }

private:
    void touch (const juce::MouseEvent& e)
    {
        const auto tag = e.source.getIndex();
        const auto ch = channel ? channel() : -1;
        const auto pos = e.position;
        auto key = getLocalBounds().toFloat().contains (pos) ? layout.noteAt (pos.x, pos.y) : -1;
        if (key >= 0 && (touchpads::played (key, root) < 0 || touchpads::played (key, root) > 127 || locked (touchpads::played (key, root))))
            key = -1;
        const auto currentKey = keyOf (tag);

        if (key < 0 || ch < 0)
        {
            player.notes.releaseTag (tag); // dragged off the keys
            return;
        }
        if (key == currentKey)
            return;

        player.notes.releaseTag (tag); // glide: the previous key stops before the next starts
        const auto fixed = fixedVelocity ? fixedVelocity (0.0f) : -1.0f;
        player.notes.press (ch, touchpads::played (key, root), fixed >= 0.0f ? fixed : layout.velocityAt (key, pos.y), tag);
        tagKeys[tag] = key;
    }

    int keyOf (int tag) const
    {
        const auto it = tagKeys.find (tag);
        return it != tagKeys.end() && player.notes.hasTag (tag) ? it->second : -1;
    }

    std::map<int, int> tagKeys;
    std::array<std::uint64_t, 2> elsewhere {};
};

// "Set a key first" over Scale keys and Chord pad when the project has no key
void paintNoKey (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (theme::colour::textSecondary);
    g.setFont (theme::font (theme::type::title));
    g.drawText (tr ("Set a key first: Scale keys and Chord pad play in the project key"), area.withTrimmedBottom (40), juce::Justification::centred, true);
}

// Scale keys (round 190ds): one wide key per degree of the project key over two octaves, from the root
class ScaleKeysView final : public juce::Component
{
    AudioEngine& engine;
    Player player;

public:
    std::function<int()> channel;
    std::function<float()> velocity; // < 0: where the key is touched (top soft, bottom loud)
    std::function<int()> octaveBase; // the lowest C (the keyboard's octave)
    bool labels = true;
    std::map<int, float>& shown;

    explicit ScaleKeysView (AudioEngine& e) : engine (e), player (e, [this] { repaint(); }), shown (player.shown) { setRepaintsOnMouseActivity (false); }
    void setLive (bool on) { player.live = on; }
    void setSustain (bool on) { player.setSustain (on); }
    void releaseAll()
    {
        player.notes.releaseAll();
        player.flush();
    }

    int keyCount() const
    {
        const auto key = projectkey::get (engine.getSong());
        return key ? 2 * scalekeys::degreeCount (*key) + 1 : 0; // two octaves and the top root
    }
    int noteOf (int index) const
    {
        const auto key = projectkey::get (engine.getSong());
        if (! key)
            return -1;
        const auto n = scalekeys::scaleNote (*key, index, scalekeys::rootAtOrAbove (*key, octaveBase ? octaveBase() : 48));
        return n >= 0 && n <= 127 ? n : -1;
    }
    int indexAt (juce::Point<float> p) const
    {
        const auto count = keyCount();
        if (count <= 0 || ! getLocalBounds().toFloat().contains (p))
            return -1;
        return juce::jlimit (0, count - 1, (int) (p.x / ((float) getWidth() / (float) count)));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg0);
        const auto key = projectkey::get (engine.getSong());
        if (! key)
        {
            paintNoKey (g, getLocalBounds());
            return;
        }
        const auto count = keyCount();
        const auto w = (float) getWidth() / (float) count;
        const auto n = scalekeys::degreeCount (*key);
        for (int i = 0; i < count; ++i)
        {
            const auto note = noteOf (i);
            auto box = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (2.0f, 3.0f);
            const auto held = shown.find (note);
            const auto root = i % n == 0;
            auto fill = root ? theme::colour::accentMuted.brighter (0.25f) : theme::colour::bg4;
            if (held != shown.end())
                fill = theme::colour::accent.withMultipliedBrightness (0.7f + 0.3f * held->second);
            g.setColour (fill);
            g.fillRoundedRectangle (box, 6.0f);
            g.setColour (root ? theme::colour::accent.withAlpha (theme::alpha::bold) : theme::colour::borderStrong);
            g.drawRoundedRectangle (box, 6.0f, 1.0f);
            if (! labels || note < 0)
                continue;
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::font (box.getWidth() > 44.0f ? theme::type::title : theme::type::small, true));
            g.drawText (keyName (note), box.withTrimmedBottom (box.getHeight() * 0.45f).toNearestInt(), juce::Justification::centredBottom, false);
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::caption));
            g.drawText (juce::String ((i % n) + 1), box.withTrimmedTop (box.getHeight() * 0.55f).withHeight (16.0f).toNearestInt(),
                        juce::Justification::centredTop, false);
            if (const auto* letter = scalekeys::typingLabel (i); *letter != 0)
            {
                auto chip = box.removeFromBottom (24.0f).reduced (box.getWidth() * 0.5f - 11.0f, 3.0f);
                g.setColour (theme::colour::bg1.withAlpha (0.8f));
                g.fillRoundedRectangle (chip, 3.0f);
                g.setColour (theme::colour::textSecondary);
                g.setFont (theme::monoFont (theme::type::caption));
                g.drawText (letter, chip.toNearestInt(), juce::Justification::centred, false);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { touch (e); }
    void mouseDrag (const juce::MouseEvent& e) override { touch (e); }
    void mouseUp (const juce::MouseEvent& e) override { player.notes.releaseTag (e.source.getIndex()); }
    void visibilityChanged() override
    {
        if (! isShowing())
            player.notes.releaseAll();
    }

private:
    void touch (const juce::MouseEvent& e)
    {
        const auto tag = e.source.getIndex();
        const auto ch = channel ? channel() : -1;
        const auto i = indexAt (e.position);
        const auto note = i >= 0 ? noteOf (i) : -1;
        if (note < 0 || ch < 0)
        {
            player.notes.releaseTag (tag);
            return;
        }
        if (const auto it = tagKeys.find (tag); it != tagKeys.end() && it->second == note && player.notes.hasTag (tag))
            return;
        player.notes.releaseTag (tag);
        const auto v = velocity ? velocity() : -1.0f;
        player.notes.press (ch, note, v >= 0.0f ? v : 0.2f + 0.8f * std::sqrt (juce::jlimit (0.0f, 1.0f, e.position.y / (float) juce::jmax (1, getHeight()))), tag);
        tagKeys[tag] = note;
    }

    std::map<int, int> tagKeys;
};

// Chord pad (round 190ds): one pad per degree (the diatonic chords of the project key) or per chord of the project's
// chord set; a pad plays its chord, strummed if asked; a right-click edits it
class ChordPadView final : public juce::Component,
                           private juce::Timer
{
    AudioEngine& engine;
    Player player;

public:
    std::function<int()> channel;
    std::function<float()> velocity;
    std::function<int()> octaveBase;
    std::map<int, float>& shown;

    explicit ChordPadView (AudioEngine& e) : engine (e), player (e, [this] { repaint(); }), shown (player.shown) { setRepaintsOnMouseActivity (true); }
    ~ChordPadView() override { stopTimer(); }
    void setLive (bool on) { player.live = on; }
    void setSustain (bool on) { player.setSustain (on); }
    void releaseAll()
    {
        pending.clear();
        player.notes.releaseAll();
        player.flush();
        pressedPad.clear();
    }

    int padCount() const { return scalekeys::padCount (engine.getSong(), scalekeys::current()); }
    std::vector<int> notesOf (int pad) const { return scalekeys::padNotes (engine.getSong(), scalekeys::current(), pad, octaveBase ? octaveBase() : 48); }
    bool usable() const
    {
        const auto& s = scalekeys::current();
        return (s.projectChords && ! engine.getSong().keyboardChords.empty()) || projectkey::get (engine.getSong()).has_value();
    }
    int padAt (juce::Point<float> p) const
    {
        const auto n = padCount();
        if (n <= 0 || ! getLocalBounds().toFloat().contains (p))
            return -1;
        return juce::jlimit (0, n - 1, (int) (p.x / ((float) getWidth() / (float) n)));
    }
    // pads drawn held for the snapshot
    void showPressedForSnapshot (int pad)
    {
        pressedPad[0] = pad;
        for (auto n : notesOf (pad))
            shown[n] = 0.9f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg0);
        if (! usable())
        {
            paintNoKey (g, getLocalBounds());
            return;
        }
        const auto n = padCount();
        const auto w = (float) getWidth() / (float) n;
        const auto key = projectkey::get (engine.getSong());
        const auto& settings = scalekeys::current();
        const bool fromSet = settings.projectChords && ! engine.getSong().keyboardChords.empty();
        for (int i = 0; i < n; ++i)
        {
            const auto notes = notesOf (i);
            auto box = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (4.0f, 5.0f);
            bool held = false;
            for (const auto& [tag, pad] : pressedPad)
                held = held || pad == i;
            const auto hover = isMouseOver() && padAt (getMouseXYRelative().toFloat()) == i;
            g.setColour (held ? theme::colour::accent : hover ? theme::colour::bg5 : theme::colour::bg4);
            g.fillRoundedRectangle (box, 8.0f);
            g.setColour (held ? theme::colour::accentHover : theme::colour::borderStrong);
            g.drawRoundedRectangle (box, 8.0f, 1.2f);
            if (notes.empty())
                continue;
            auto text = box.reduced (6.0f, 8.0f);
            // the numeral against the key (diatonic pads), then the chord's name, then its typing key
            int degree = i;
            if (fromSet && key)
                degree = (int) std::distance (projectkey::intervals (*key).begin(),
                                              std::find (projectkey::intervals (*key).begin(), projectkey::intervals (*key).end(),
                                                         scalekeys::wrap12 (notes.front() - key->root)));
            g.setColour (held ? theme::colour::onAccent : theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::display, true));
            const auto numeral = fromSet && (! key || degree >= (int) projectkey::intervals (*key).size()) ? juce::String() : utf8 (scalekeys::numeral (degree, notes));
            g.drawText (numeral, text.removeFromTop (text.getHeight() * 0.42f).toNearestInt(), juce::Justification::centredBottom, false);
            chordread::NameOptions options;
            const auto name = chordread::nameKeys (notes, options);
            g.setColour (held ? theme::colour::onAccent : theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::title));
            g.drawText (utf8 (name.novelty ? std::string() : name.text), text.removeFromTop (24.0f).toNearestInt(), juce::Justification::centred, true);
            if (const auto* letter = scalekeys::typingLabel (i); *letter != 0)
            {
                auto chip = text.removeFromBottom (22.0f).withSizeKeepingCentre (24.0f, 20.0f);
                g.setColour (theme::colour::bg1.withAlpha (0.8f));
                g.fillRoundedRectangle (chip, 3.0f);
                g.setColour (theme::colour::textSecondary);
                g.setFont (theme::monoFont (theme::type::caption));
                g.drawText (letter, chip.toNearestInt(), juce::Justification::centred, false);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (const auto pad = padAt (e.position); pad >= 0)
                editMenu (pad);
            return;
        }
        touch (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            touch (e);
    }
    void mouseUp (const juce::MouseEvent& e) override { release (e.source.getIndex()); }
    void visibilityChanged() override
    {
        if (! isShowing())
            releaseAll();
    }

    juce::PopupMenu editMenuForSnapshot (int pad) { return buildEditMenu (pad); }

private:
    void touch (const juce::MouseEvent& e)
    {
        const auto tag = e.source.getIndex();
        const auto pad = usable() ? padAt (e.position) : -1;
        const auto ch = channel ? channel() : -1;
        if (pad < 0 || ch < 0)
        {
            release (tag);
            return;
        }
        if (const auto it = pressedPad.find (tag); it != pressedPad.end() && it->second == pad)
            return;
        release (tag);
        pressedPad[tag] = pad;
        const auto v = velocity ? velocity() : -1.0f;
        const auto vel = v >= 0.0f ? v : 0.8f;
        const auto now = juce::Time::getMillisecondCounterHiRes();
        for (const auto& [note, delay] : scalekeys::strummed (notesOf (pad), scalekeys::current()))
        {
            if (delay <= 0)
                player.notes.press (ch, note, vel, tag);
            else
                pending.push_back ({ now + delay, ch, note, vel, tag });
        }
        if (! pending.empty() && ! isTimerRunning())
            startTimer (2);
        repaint();
    }

    void release (int tag)
    {
        pending.erase (std::remove_if (pending.begin(), pending.end(), [tag] (const Pending& p) { return p.tag == tag; }), pending.end());
        player.notes.releaseTag (tag);
        if (pressedPad.erase (tag) > 0)
            repaint();
    }

    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        for (std::size_t i = 0; i < pending.size();)
            if (pending[i].at <= now)
            {
                const auto p = pending[i];
                pending.erase (pending.begin() + (std::ptrdiff_t) i);
                player.notes.press (p.channel, p.note, p.velocity, p.tag);
            }
            else
                ++i;
        if (pending.empty())
            stopTimer();
    }

    juce::PopupMenu buildEditMenu (int pad)
    {
        juce::PopupMenu menu;
        const auto& song = engine.getSong();
        const auto key = projectkey::get (song);
        auto& settings = scalekeys::current();
        const bool fromSet = settings.projectChords && ! song.keyboardChords.empty();
        // the set the edit starts from: the project's, or the key's diatonic triads
        auto base = fromSet ? song.keyboardChords : key ? scalekeys::diatonicSet (*key) : std::vector<KeyboardChord> {};
        // round 190pf (research190oe P13): the song's own chords (its Chord lane, core/ChordLane.h), each once in song order
        const auto laneChords = chordlane::padSet (song.chords());
        const auto addLaneItem = [this, &menu, laneChords] {
            menu.addItem (tr ("The song's chords (Chord lane)"), ! laneChords.empty(), false, [this, laneChords] {
                engine.editSong (undonames::Action::chordPads, [laneChords] (Song& s) { s.keyboardChords = laneChords; });
                scalekeys::current().projectChords = true;
                repaint();
            });
        };
        if (pad < 0 || pad >= (int) base.size())
        {
            if (! laneChords.empty())
                addLaneItem();
            return menu;
        }
        menu.addSectionHeader (tr ("Edit chord"));
        juce::PopupMenu roots, qualities;
        auto apply = [this, base, pad] (int root, int quality) {
            auto set = base;
            if (root >= 0)
                set[(std::size_t) pad].root = root;
            if (quality >= 0)
                set[(std::size_t) pad].quality = quality;
            set[(std::size_t) pad].extensions.clear();
            engine.editSong (undonames::Action::chordPads, [set] (Song& s) { s.keyboardChords = set; });
            scalekeys::current().projectChords = true;
            repaint();
        };
        for (int r = 0; r < 12; ++r)
            roots.addItem (utf8 (projectkey::rootName (r)), true, base[(std::size_t) pad].root == r, [apply, r] { apply (r, -1); });
        for (int q = 0; q < scalekeys::qualityCount; ++q)
            qualities.addItem (tr (scalekeys::qualityName (q)), true, base[(std::size_t) pad].quality == q, [apply, q] { apply (-1, q); });
        menu.addSubMenu (tr ("Root"), roots);
        menu.addSubMenu (tr ("Chord type"), qualities);
        menu.addSeparator();
        menu.addItem (tr ("Add a pad"), fromSet && song.keyboardChords.size() < 24, false, [this] {
            auto set = engine.getSong().keyboardChords;
            set.push_back (set.empty() ? KeyboardChord {} : set.back());
            engine.editSong (undonames::Action::chordPads, [set] (Song& s) { s.keyboardChords = set; });
        });
        menu.addItem (tr ("Remove this pad"), fromSet && song.keyboardChords.size() > 1, false, [this, pad] {
            auto set = engine.getSong().keyboardChords;
            if (pad < (int) set.size())
                set.erase (set.begin() + pad);
            engine.editSong (undonames::Action::chordPads, [set] (Song& s) { s.keyboardChords = set; });
        });
        menu.addItem (tr ("Back to the key's chords"), fromSet, false, [this] {
            scalekeys::current().projectChords = false;
            repaint();
        });
        addLaneItem();
        return menu;
    }

    void editMenu (int pad)
    {
        auto menu = buildEditMenu (pad);
        if (menu.getNumItems() > 0)
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }

    struct Pending
    {
        double at;
        int channel, note;
        float velocity;
        int tag;
    };
    std::vector<Pending> pending;
    std::map<int, int> pressedPad; // tag → pad
};

// ---- round 190zp-c (C-touchKeyboard 1c6fde, 190zg decision D2): FL's Touch pads, rows, Key size, Keyboard height, Root
// note and presets (core/TouchPads.h has the evidence). The window's settings are the user's (touch-controller.json in
// the settings folder; never in the project).
juce::var touchToVar (const touchpads::Settings& s, bool withMode)
{
    auto* o = new juce::DynamicObject();
    if (withMode)
        o->setProperty ("pads", s.pads);
    o->setProperty ("keyRows", s.keyRows);
    juce::Array<juce::var> sizes, heights, roots;
    for (int r = 0; r < 2; ++r)
    {
        sizes.add (s.keySize[(std::size_t) r]);
        heights.add (s.keyHeight[(std::size_t) r]);
        roots.add (s.root[(std::size_t) r]);
    }
    o->setProperty ("keySize", sizes);
    o->setProperty ("keyHeight", heights);
    o->setProperty ("root", roots);
    o->setProperty ("columns", s.columns);
    o->setProperty ("rows", s.rows);
    juce::Array<juce::var> notes, colours, rowDiv, colDiv;
    for (int p = 0; p < touchpads::padCount; ++p)
    {
        if (s.padNote[(std::size_t) p] >= 0)
            notes.add (juce::Array<juce::var> { p, s.padNote[(std::size_t) p] });
        if (s.padColour[(std::size_t) p] != 0)
            colours.add (juce::Array<juce::var> { p, juce::String::toHexString ((juce::int64) s.padColour[(std::size_t) p]) });
    }
    for (auto d : s.rowDiv)
        rowDiv.add ((int) d);
    for (auto d : s.colDiv)
        colDiv.add ((int) d);
    o->setProperty ("padNotes", notes);
    o->setProperty ("padColours", colours);
    o->setProperty ("rowDiv", rowDiv);
    o->setProperty ("colDiv", colDiv);
    if (withMode)
        o->setProperty ("preset", juce::String (s.preset));
    return juce::var (o);
}

void touchFromVar (touchpads::Settings& s, const juce::var& v, bool withMode)
{
    if (v.getDynamicObject() == nullptr)
        return;
    const auto num = [&v] (const char* key, int lo, int hi, int fallback) {
        const auto x = v[key];
        return x.isVoid() ? fallback : juce::jlimit (lo, hi, (int) x);
    };
    if (withMode)
        s.pads = (bool) v["pads"];
    s.keyRows = num ("keyRows", 1, 2, 1);
    for (int r = 0; r < 2; ++r)
    {
        const auto at = [&v, r] (const char* key, int lo, int hi, int fallback) {
            const auto* a = v[key].getArray();
            return a != nullptr && r < a->size() ? juce::jlimit (lo, hi, (int) (*a)[r]) : fallback;
        };
        s.keySize[(std::size_t) r] = at ("keySize", 1, 5, 3);
        const auto h = at ("keyHeight", 1, 4, 1);
        s.keyHeight[(std::size_t) r] = h == 3 ? 2 : h;
        s.root[(std::size_t) r] = at ("root", 0, touchpads::rootMenuLast, touchpads::defaultRoot);
    }
    s.columns = num ("columns", touchpads::minColumns, touchpads::maxColumns, 4);
    s.rows = num ("rows", touchpads::minRows, touchpads::maxRows, 4);
    s.padNote.fill (-1);
    s.padColour.fill (0);
    if (const auto* a = v["padNotes"].getArray())
        for (const auto& pair : *a)
            if (const auto p = (int) pair[0]; p >= 0 && p < touchpads::padCount)
                s.padNote[(std::size_t) p] = juce::jlimit (0, 127, (int) pair[1]);
    if (const auto* a = v["padColours"].getArray())
        for (const auto& pair : *a)
            if (const auto p = (int) pair[0]; p >= 0 && p < touchpads::padCount)
                s.padColour[(std::size_t) p] = (std::uint32_t) pair[1].toString().getHexValue64();
    s.rowDiv.fill (0);
    s.colDiv.fill (0);
    if (const auto* a = v["rowDiv"].getArray())
        for (int i = 0; i < juce::jmin (a->size(), touchpads::maxRows); ++i)
            s.rowDiv[(std::size_t) i] = (std::uint8_t) ((int) (*a)[i] == 2 ? 2 : 0);
    if (const auto* a = v["colDiv"].getArray())
        for (int i = 0; i < juce::jmin (a->size(), touchpads::maxColumns); ++i)
            s.colDiv[(std::size_t) i] = (std::uint8_t) ((int) (*a)[i] == 2 ? 2 : 0);
    if (withMode && v["preset"].toString().isNotEmpty())
        s.preset = v["preset"].toString().toStdString();
}

juce::File touchFile() { return platform::settingsFile ("touch-controller.json"); }
juce::File touchPresetFolder() { return platform::settingsFile ("Touch presets"); }

touchpads::Settings& touchState()
{
    static touchpads::Settings s;
    static bool loaded = false;
    if (! loaded)
    {
        loaded = true;
        if (const auto file = touchFile(); safewrite::existsLatest (file))
            touchFromVar (s, lynx::safejson::parse (safewrite::loadTextLatest (file)), true);
    }
    return s;
}

void saveTouchState()
{
    touchFile().getParentDirectory().createDirectory();
    safewrite::saveWithoutSync (touchFile(), juce::JSON::toString (touchToVar (touchState(), true), true));
}

// FL's TVectorDigiWheel (the rows / columns boxes): a number dragged up and down, one step per wheel notch
class DigitBox final : public juce::Component, public juce::SettableTooltipClient
{
public:
    DigitBox (const juce::String& name, int lo, int hi, std::function<int()> get, std::function<void (int)> set)
        : getter (std::move (get)), setter (std::move (set))
    {
        ui::ValueSpec s;
        s.name = name;
        s.minimum = lo;
        s.maximum = hi;
        s.defaultValue = juce::jlimit (lo, hi, 4);
        s.interval = 1.0;
        s.toText = [] (double v) { return juce::String ((int) std::lround (v)); };
        spec = ui::digitWheel (s);
        setTooltip (name);
        setRepaintsOnMouseActivity (true);
        setWantsKeyboardFocus (true);
        setTitle (name);
    }
    int value() const { return getter(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (theme::colour::bg0);
        g.fillRoundedRectangle (r, theme::radius::sm);
        g.setColour (isMouseOverOrDragging() || hasKeyboardFocus (false) ? theme::colour::accent : theme::colour::borderStrong);
        g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::sm, 1.0f);
        g.setColour (isEnabled() ? theme::colour::textPrimary : theme::colour::textDisabled);
        g.setFont (theme::font (theme::type::body, true));
        g.drawText (juce::String (getter()), getLocalBounds(), juce::Justification::centred);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (ui::isResetClick (e))
        {
            set ((int) spec.defaultValue);
            return;
        }
        drag.begin (e, getter());
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag.isActive())
            set ((int) std::lround (drag.update (e, spec)));
    }
    void mouseUp (const juce::MouseEvent&) override { drag.end(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (const auto v = ui::wheelValue (getter(), e, wheel, spec))
            set ((int) std::lround (*v));
    }
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey)
        {
            set (getter() + 1);
            return true;
        }
        if (key == juce::KeyPress::downKey || key == juce::KeyPress::leftKey)
        {
            set (getter() - 1);
            return true;
        }
        return false;
    }
    void set (int v)
    {
        v = juce::jlimit ((int) spec.minimum, (int) spec.maximum, v);
        if (v != getter())
            setter (v);
        repaint();
    }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Value final : public juce::AccessibilityRangedNumericValueInterface
        {
            explicit Value (DigitBox& b) : box (b) {}
            bool isReadOnly() const override { return false; }
            double getCurrentValue() const override { return box.getter(); }
            void setValue (double v) override { box.set ((int) std::lround (v)); }
            AccessibleValueRange getRange() const override { return { { box.spec.minimum, box.spec.maximum }, 1.0 }; }
            DigitBox& box;
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider,
                                                             juce::AccessibilityActions(),
                                                             juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }

private:
    std::function<int()> getter;
    std::function<void (int)> setter;
    ui::ValueSpec spec;
    ui::ValueDrag drag;
};

// FL's menu button (the ▾ at the end of the Touch controller's bar): a down triangle
class MenuArrowButton final : public juce::Button
{
public:
    MenuArrowButton() : juce::Button ("Menu") {}
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (down ? theme::colour::bg6 : over ? theme::colour::bg5 : theme::colour::bg4);
        g.fillRoundedRectangle (r, theme::radius::sm);
        g.setColour (theme::colour::borderStrong);
        g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::sm, 1.0f);
        juce::Path arrow;
        const auto c = r.getCentre();
        arrow.addTriangle (c.x - 4.5f, c.y - 2.0f, c.x + 4.5f, c.y - 2.0f, c.x, c.y + 3.0f);
        g.setColour (isEnabled() ? theme::colour::textPrimary : theme::colour::textDisabled);
        g.fillPath (arrow);
    }
};

// FL's Touch pads: a columns x rows grid of the middle pads of 128, the bottom-left one the lowest; each pad plays its own
// note (default its index, FL: 4 x 4 = G#4 .. B5) in its own colour (default FL's violet-to-teal by row). Edit mode (FL's
// gear: "touching/clicking keys and pads will then show their options"): a click selects a pad (Shift+click adds), the
// menu and Pad color then act on the selection; else a touch plays (several fingers at once; velocity from how far down
// the pad, FL's curve, or the fixed velocity).
class PadsView final : public juce::Component
{
public:
    explicit PadsView (AudioEngine& e) : player (e, [this] { repaint(); }) { setRepaintsOnMouseActivity (false); }
    std::function<int()> channel;
    std::function<float (float y, float height)> velocity; // the panel's velocity mode
    std::function<void()> selectionChanged;
    std::function<void (int pad)> padMenu; // right-click on a pad
    bool labels = true;
    bool editMode = false;
    std::set<int> selected; // pad indices

    void setLive (bool on) { player.live = on; }
    void setSustain (bool on) { player.setSustain (on); }
    void releaseAll()
    {
        player.notes.releaseAll();
        player.flush();
        tagPads.clear();
        repaint();
    }
    const std::map<int, float>& heldForCheck() const { return player.shown; }
    void showPressedForSnapshot (int pad, float v)
    {
        player.shown[touchState().noteOfPad (pad)] = v;
        repaint();
    }

    touchpads::Grid grid() const
    {
        const auto& s = touchState();
        touchpads::Grid gr;
        gr.columns = s.columns;
        gr.rows = s.rows;
        gr.rowDiv = s.rowDiv;
        gr.colDiv = s.colDiv;
        gr.width = (float) getWidth();
        gr.height = (float) getHeight();
        return gr;
    }
    static juce::Colour rgb (std::uint32_t v) { return juce::Colour ((juce::uint8) (v >> 16), (juce::uint8) (v >> 8), (juce::uint8) v); }
    static juce::Colour colourOf (int pad, int row, int rows)
    {
        const auto custom = touchState().padColour[(std::size_t) juce::jlimit (0, touchpads::padCount - 1, pad)];
        return rgb (custom != 0 ? custom : touchpads::defaultEdge (row, rows));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        const auto gr = grid();
        const auto& s = touchState();
        for (int r = 0; r < gr.rws(); ++r)
            for (int c = 0; c < gr.cols(); ++c)
            {
                const auto cell = gr.cell (r, c);
                const juce::Rectangle<float> box (cell.x, cell.y, cell.w, cell.h);
                const auto pad = touchpads::padAt (gr.columns, gr.rows, r, c);
                const auto note = s.noteOfPad (pad);
                const auto edge = colourOf (pad, r, gr.rws());
                const auto held = player.shown.count (note) > 0;
                const auto middle = rgb (touchpads::lighter (edge.getARGB()));
                // FL's pad: a lighter middle fading to its edge tone, a darker hairline round it; held: lit
                juce::ColourGradient fill (held ? middle.brighter (0.25f) : middle, box.getCentreX(), box.getCentreY(),
                                           held ? middle : edge, box.getX(), box.getY(), true);
                g.setGradientFill (fill);
                g.fillRoundedRectangle (box, theme::radius::lg);
                g.setColour (edge.darker (0.45f));
                g.drawRoundedRectangle (box.reduced (0.5f), theme::radius::lg, 1.0f);
                if (selected.count (pad) > 0) // FL (tk-11-pads.png): a selected pad turns a pale blue-grey
                {
                    const auto pale = theme::colour::info.interpolatedWith (theme::colour::keyWhite, 0.7f);
                    g.setGradientFill (juce::ColourGradient (pale.brighter (0.15f), box.getCentreX(), box.getCentreY(), pale.darker (0.1f), box.getX(), box.getY(), true));
                    g.fillRoundedRectangle (box, theme::radius::lg);
                }
                if (labels && box.getWidth() > 18.0f && box.getHeight() > 14.0f)
                {
                    g.setColour (edge.darker (0.55f));
                    g.setFont (theme::font (theme::type::body, true));
                    g.drawText (keyName (note), box.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::bottomRight, false);
                }
            }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto [r, c] = grid().hit (e.position.x, e.position.y);
        if (r < 0)
            return;
        const auto& s = touchState();
        const auto pad = touchpads::padAt (s.columns, s.rows, r, c);
        if (e.mods.isPopupMenu())
        {
            if (selected.count (pad) == 0)
                select (pad, false);
            if (padMenu)
                padMenu (pad);
            return;
        }
        if (editMode) // FL (0xf0e610): Shift toggles a pad in the selection, a click selects only it
        {
            select (pad, e.mods.isShiftDown());
            return;
        }
        touch (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! editMode && ! e.mods.isPopupMenu())
            touch (e);
    }
    void mouseUp (const juce::MouseEvent& e) override { release (e.source.getIndex()); }
    void visibilityChanged() override
    {
        if (! isShowing())
            releaseAll();
    }
    void focusLost (FocusChangeType) override { player.notes.releaseAll(); }

    void select (int pad, bool toggle)
    {
        if (toggle)
        {
            if (selected.erase (pad) == 0)
                selected.insert (pad);
        }
        else
            selected = { pad };
        repaint();
        if (selectionChanged)
            selectionChanged();
    }

private:
    void touch (const juce::MouseEvent& e)
    {
        const auto tag = e.source.getIndex();
        const auto gr = grid();
        const auto [r, c] = gr.hit (e.position.x, e.position.y);
        const auto ch = channel ? channel() : -1;
        if (r < 0 || ch < 0)
        {
            release (tag);
            return;
        }
        const auto pad = touchpads::padAt (gr.columns, gr.rows, r, c);
        if (const auto it = tagPads.find (tag); it != tagPads.end() && it->second == pad && player.notes.hasTag (tag))
            return;
        release (tag);
        const auto cell = gr.cell (r, c);
        const auto v = velocity ? velocity (e.position.y - cell.y, cell.h) : 0.78f;
        player.notes.press (ch, touchState().noteOfPad (pad), v, tag);
        tagPads[tag] = pad;
    }
    void release (int tag)
    {
        player.notes.releaseTag (tag);
        tagPads.erase (tag);
    }

    Player player;
    std::map<int, int> tagPads; // pointer → pad
};

// The Root note / Assign note list: C0 .. B7 (or B10) in one column per octave, as FL's (fl24-rootnote-c.png)
juce::PopupMenu noteColumnsMenu (int last, int ticked, std::function<void (int)> pick)
{
    juce::PopupMenu m;
    for (int octave = 0; octave * 12 <= last; ++octave)
    {
        if (octave > 0)
            m.addColumnBreak();
        for (int k = octave * 12; k < octave * 12 + 12 && k <= last; ++k)
            m.addItem (keyName (k), true, k == ticked, [pick, k] { pick (k); });
    }
    return m;
}

// The octave − / + (round 190jc, design190ia SG-12): in the Simple dock one capsule [− | C4 - B7 | +] with vector glyphs;
// FL's Touch keyboard window keeps its text buttons
class OctaveButton final : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    bool capsule = false;
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        if (! capsule)
        {
            juce::TextButton::paintButton (g, over, down);
            return;
        }
        const auto r = getLocalBounds().toFloat();
        if (isEnabled() && (over || down))
        {
            g.setColour (down ? theme::colour::bg6 : theme::colour::bg5);
            g.fillRoundedRectangle (r.reduced (1.0f), r.getHeight() * 0.5f - 1.0f);
        }
        const auto minus = getButtonText() == "-";
        ui::simplelook::drawGlyph (g, minus ? ui::simplelook::Glyph::minus : ui::simplelook::Glyph::plus, r.withSizeKeepingCentre (10.0f, 10.0f),
                                   isEnabled() ? theme::colour::textPrimary : theme::colour::textDisabled, 1.5f);
    }
};

class TouchKeyboardPanel final : public juce::Component,
                                 private juce::Timer
{
public:
    TouchKeyboardPanel (AudioEngine& e, bool liveMode, std::function<int()> channelFn = {})
        : engine (e), keys (e), keys2 (e), scaleKeys (e), pads (e), padView (e), channelOf (std::move (channelFn))
    {
        const auto ch = [this] { return channelOf ? channelOf() : engine.getSelectedChannel(); };
        const auto vel = [this] { return velocityMode.getSelectedItemIndex() == 0 ? -1.0f : (float) fixedVelocity.getValue() / 100.0f; };
        const auto base = [this] { return keys.layout.lowest; };
        keys.setLive (liveMode);
        keys.channel = ch;
        keys.fixedVelocity = [vel] (float) { return vel(); };
        scaleKeys.setLive (liveMode);
        scaleKeys.channel = ch;
        scaleKeys.velocity = vel;
        scaleKeys.octaveBase = base;
        pads.setLive (liveMode);
        pads.channel = ch;
        pads.velocity = [this] { return velocityMode.getSelectedItemIndex() == 0 ? 0.8f : (float) fixedVelocity.getValue() / 100.0f; };
        pads.octaveBase = base;
        addAndMakeVisible (keys);
        addChildComponent (scaleKeys);
        addChildComponent (pads);

        // round 190zp-c (C-touchKeyboard 1c6fde): FL's Touch pads, the keyboard's second row, Root note, Key size and
        // Keyboard height, presets: the window only (the Simple dock's keyboard stays as it is)
        keys2.setLive (liveMode);
        keys2.channel = ch;
        keys2.fixedVelocity = keys.fixedVelocity;
        keys.onTouched = [this] { currentRow = 0; updateRange(); };
        keys2.onTouched = [this] { currentRow = 1; updateRange(); };
        keys.onRootPicked = [this] (int k) { setRoot (0, k); };
        keys2.onRootPicked = [this] (int k) { setRoot (1, k); };
        padView.setLive (liveMode);
        padView.channel = ch;
        padView.velocity = [this] (float y, float h) {
            return velocityMode.getSelectedItemIndex() == 0 ? touchpads::velocity (y, h, true) : (float) fixedVelocity.getValue() / 100.0f;
        };
        padView.selectionChanged = [this] { colourButton.setEnabled (! padView.selected.empty()); };
        padView.padMenu = [this] (int) { showPadMenu (&padView); };
        addChildComponent (keys2);
        addChildComponent (padView);
        padsButton.setButtonText (tr ("Pads"));
        padsButton.setTooltip (tr ("Show pads"));
        padsButton.setClickingTogglesState (true);
        padsButton.setRadioGroupId (19045);
        padsButton.setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
        padsButton.onClick = [this] {
            if (padsButton.getToggleState())
                setPads (true);
        };
        addChildComponent (padsButton);
        keyRowsBox = std::make_unique<DigitBox> (tr ("Number of rows"), 1, 2, [] { return touchState().keyRows; }, [this] (int v) {
            releaseAll();
            touchState().keyRows = v;
            touchChanged();
        });
        padColumnsBox = std::make_unique<DigitBox> (tr ("Number of columns"), touchpads::minColumns, touchpads::maxColumns,
                                                    [] { return touchState().columns; }, [this] (int v) {
                                                        releaseAll();
                                                        touchState().columns = v;
                                                        touchChanged();
                                                    });
        padRowsBox = std::make_unique<DigitBox> (tr ("Number of rows"), touchpads::minRows, touchpads::maxRows, [] { return touchState().rows; },
                                                 [this] (int v) {
                                                     releaseAll();
                                                     touchState().rows = v;
                                                     touchChanged();
                                                 });
        for (auto* b : { keyRowsBox.get(), padColumnsBox.get(), padRowsBox.get() })
            addChildComponent (*b);
        timesLabel.setText ("x", juce::dontSendNotification);
        timesLabel.setJustificationType (juce::Justification::centred);
        timesLabel.setBorderSize ({}); // (the 14 px between the boxes: no inset, or the "x" turns into "...")
        timesLabel.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addChildComponent (timesLabel);
        menuButton.setTooltip (tr ("Menu"));
        menuButton.onClick = [this] {
            if (touchState().pads)
                showPadMenu (&menuButton);
            else
                showKeyboardMenu();
        };
        addChildComponent (menuButton);
        editButton.setButtonText (tr ("Edit"));
        editButton.setClickingTogglesState (true);
        editButton.setTooltip (tr ("Edit mode: a click selects a pad (Shift+click adds pads); the menu and Pad color then change them"));
        editButton.onClick = [this] {
            releaseAll();
            padView.editMode = editButton.getToggleState();
            if (! padView.editMode)
                padView.selected.clear();
            colourButton.setEnabled (! padView.selected.empty());
            padView.repaint();
        };
        addChildComponent (editButton);
        colourButton.setButtonText (tr ("Pad color"));
        colourButton.setTooltip (tr ("Pad color"));
        colourButton.setEnabled (false);
        colourButton.onClick = [this] { pickPadColour(); };
        addChildComponent (colourButton);
        presetButton.setTooltip (tr ("Current snapshot"));
        presetButton.onClick = [this] { showPresetMenu(); };
        addChildComponent (presetButton);

        // the mode switch (round 190ds)
        const juce::String modeNames[] { tr ("Keys"), tr ("Scale keys"), tr ("Chord pad") };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = modeButtons[(std::size_t) i];
            b.setButtonText (modeNames[i]);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (19045);
            b.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0));
            b.onClick = [this, i] {
                if (modeButtons[(std::size_t) i].getToggleState())
                    setMode ((scalekeys::Mode) i);
            };
            addAndMakeVisible (b);
        }
        modeButtons[0].setTooltip (tr ("The usual piano"));
        modeButtons[1].setTooltip (tr ("One key per note of the project key: nothing out of key can be played. The typing keys Z X C V... play the notes of the scale"));
        modeButtons[2].setTooltip (tr ("One pad per chord of the project key. The typing keys Z X C V... play the chords; right-click a pad to change its chord"));
        modeButtons[2].setComponentID ("keyboard.chordPad"); // (round 190dv: the first-song tour's ring)
        keyButton.setComponentID ("keyboard.key");
        keyButton.setTooltip (tr ("The project key (the same as the toolbar's Key)"));
        keyButton.onClick = [this] { showKeyMenu (engine, &keyButton); };
        addAndMakeVisible (keyButton);

        octaveDown.setTooltip (tr ("One octave down"));
        octaveUp.setTooltip (tr ("One octave up"));
        octaveDown.onClick = [this] { shift (-1); };
        octaveUp.onClick = [this] { shift (1); };
        addAndMakeVisible (octaveDown);
        addAndMakeVisible (octaveUp);
        range.setFont (theme::monoFont (theme::type::small));
        range.setJustificationType (juce::Justification::centred);
        range.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        addAndMakeVisible (range);
        sustain.setButtonText (tr ("Sustain"));
        sustain.setTooltip (tr ("Released notes sound on until Sustain is switched off"));
        sustain.onClick = [this] {
            keys.setSustain (sustain.getToggleState());
            keys2.setSustain (sustain.getToggleState());
            scaleKeys.setSustain (sustain.getToggleState());
            pads.setSustain (sustain.getToggleState());
            padView.setSustain (sustain.getToggleState());
        };
        addAndMakeVisible (sustain);

        sizeBox.addItemList ({ tr ("Small keys"), tr ("Medium keys"), tr ("Large keys") }, 1);
        sizeBox.setSelectedItemIndex (1, juce::dontSendNotification);
        sizeBox.onChange = [this] { layoutKeys(); };
        addAndMakeVisible (sizeBox);
        velocityMode.addItemList ({ tr ("Velocity: where you touch"), tr ("Velocity: fixed") }, 1);
        velocityMode.setSelectedItemIndex (0, juce::dontSendNotification);
        velocityMode.setTooltip (tr ("Where you touch: near the top of a key plays soft, near the bottom loud"));
        velocityMode.onChange = [this] { fixedVelocity.setEnabled (velocityMode.getSelectedItemIndex() == 1); };
        addAndMakeVisible (velocityMode);
        fixedVelocity.setSliderStyle (juce::Slider::LinearHorizontal);
        fixedVelocity.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
        fixedVelocity.setRange (1.0, 100.0, 1.0);
        fixedVelocity.setValue (80.0, juce::dontSendNotification);
        fixedVelocity.setEnabled (false);
        addAndMakeVisible (fixedVelocity);
        labels.setButtonText (tr ("Note names"));
        labels.setToggleState (true, juce::dontSendNotification);
        labels.onClick = [this] {
            keys.labels = keys2.labels = scaleKeys.labels = padView.labels = labels.getToggleState();
            keys.repaint();
            keys2.repaint();
            scaleKeys.repaint();
            padView.repaint();
        };
        addAndMakeVisible (labels);
        lock.setButtonText (tr ("Lock to key"));
        lock.setTooltip (tr ("Keys outside the project key don't play (also on the typing keys)"));
        lock.onClick = [this] {
            scalekeys::current().lockToKey = lock.getToggleState();
            keys.repaint();
            settingsChanged();
        };
        addChildComponent (lock);

        // the Chord pad's controls
        for (int c = 0; c < scalekeys::complexityCount; ++c)
            complexity.addItem (tr (scalekeys::complexityName ((scalekeys::Complexity) c)), c + 1);
        complexity.setTooltip (tr ("How rich the chords are"));
        complexity.onChange = [this] {
            scalekeys::current().complexity = (scalekeys::Complexity) juce::jmax (0, complexity.getSelectedItemIndex());
            pads.repaint();
            settingsChanged();
        };
        for (int s = 0; s < scalekeys::spreadCount; ++s)
            spread.addItem (tr (scalekeys::spreadName ((scalekeys::Spread) s)), s + 1);
        spread.setTooltip (tr ("Close chords, or spread over two octaves"));
        spread.onChange = [this] {
            scalekeys::current().spread = (scalekeys::Spread) juce::jmax (0, spread.getSelectedItemIndex());
            pads.repaint();
            settingsChanged();
        };
        strum.setSliderStyle (juce::Slider::LinearHorizontal);
        strum.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        strum.setRange (0.0, scalekeys::maxStrumMs, 1.0);
        strum.setTextValueSuffix (" ms");
        strum.setTooltip (tr ("Strum: the chord's notes start this far apart"));
        strum.onValueChange = [this] {
            scalekeys::current().strumMs = (int) strum.getValue();
            settingsChanged();
        };
        strumDown.setButtonText (tr ("Down"));
        strumDown.setTooltip (tr ("Strum from the highest note"));
        strumDown.onClick = [this] {
            scalekeys::current().strumDown = strumDown.getToggleState();
            settingsChanged();
        };
        chordSet.setTooltip (tr ("The key's chords, or the project's own chord set (from an FL Studio Mobile project, or edited on the pads)"));
        chordSet.onChange = [this] {
            scalekeys::current().projectChords = chordSet.getSelectedItemIndex() == 1;
            complexity.setEnabled (! scalekeys::current().projectChords);
            pads.repaint();
            settingsChanged();
        };
        strumLabel.setText (tr ("Strum"), juce::dontSendNotification);
        strumLabel.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        for (auto* c : std::initializer_list<juce::Component*> { &complexity, &spread, &strum, &strumDown, &chordSet, &strumLabel })
            addChildComponent (*c);

        target.setFont (theme::font (theme::type::body));
        target.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        target.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (target);

        if (liveMode)
            startTimerHz (30); // (fast enough for the held keys to light as they are played)
        timerCallback();
        syncFromSettings();
        setSize (900, 240);
        layoutKeys();
    }

    ~TouchKeyboardPanel() override { releaseAll(); }

    void releaseAll()
    {
        keys.releaseAll();
        keys2.releaseAll();
        scaleKeys.releaseAll();
        pads.releaseAll();
        padView.releaseAll();
    }

    void showPressedForSnapshot()
    {
        keys.shown = { { 60, 0.95f }, { 64, 0.7f }, { 67, 0.45f }, { 70, 0.8f } };
        keys.repaint();
    }
    void showModeForSnapshot (scalekeys::Mode mode, int pressed)
    {
        setMode (mode);
        if (mode == scalekeys::Mode::scaleKeys && pressed >= 0)
            scaleKeys.shown = { { scaleKeys.noteOf (pressed), 0.9f } };
        if (mode == scalekeys::Mode::chordPad && pressed >= 0)
            pads.showPressedForSnapshot (pressed);
        timerCallback();
    }
    juce::PopupMenu chordMenuForSnapshot (int pad) { return pads.editMenuForSnapshot (pad); }
    // round 190zp-c: checks and shots of FL's Touch pads / rows / menus
    PadsView& padsForCheck() { return padView; }
    Keys& keysForCheck (int row) { return row == 0 ? keys : keys2; }
    void setPadsForCheck (bool on) { setPads (on); }
    void editForCheck (bool on)
    {
        editButton.setToggleState (on, juce::sendNotificationSync);
    }
    juce::PopupMenu keyboardMenuForCheck() { return keyboardMenu(); }
    juce::PopupMenu padMenuForCheck() { return padMenu(); }
    juce::PopupMenu presetMenuForCheck() { return presetMenu(); }
    juce::Component* controlForCheck (const juce::String& id)
    {
        if (id == "padsButton") return &padsButton;
        if (id == "keyRows") return keyRowsBox.get();
        if (id == "padColumns") return padColumnsBox.get();
        if (id == "padRows") return padRowsBox.get();
        if (id == "menu") return &menuButton;
        if (id == "edit") return &editButton;
        if (id == "colour") return &colourButton;
        if (id == "preset") return &presetButton;
        if (id == "chordSet") return &chordSet;
        if (id == "target") // (round 190zx: "Plays: ...", its text brought up to date first)
        {
            refreshForSnapshot();
            return &target;
        }
        return nullptr;
    }
    void touchChangedForCheck() { touchChanged(); }
    int currentRowForCheck() const { return currentRow; }
    void refreshForSnapshot() { timerCallback(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg3);
        if (simpleLook) // the octave capsule behind − range +
        {
            const auto capsule = octaveDown.getBounds().getUnion (octaveUp.getBounds()).toFloat();
            g.setColour (theme::colour::bg4);
            g.fillRoundedRectangle (capsule, capsule.getHeight() * 0.5f);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto bar = area.removeFromTop (36).reduced (10, 5);
        const auto win = ! simpleLook;
        const auto padsOn = win && touchState().pads;
        // the window: FL's keyboard / pads pair first, then LYNX's Scale keys and Chord pad
        const auto modeW = 96; // (ru "Клавиши гаммы" needs it)
        modeButtons[0].setBounds (bar.removeFromLeft (modeW));
        if (win)
            padsButton.setBounds (bar.removeFromLeft (modeW));
        modeButtons[1].setBounds (bar.removeFromLeft (modeW));
        modeButtons[2].setBounds (bar.removeFromLeft (modeW));
        modeButtons[0].setConnectedEdges (juce::Button::ConnectedOnRight);
        modeButtons[1].setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
        bar.removeFromLeft (8);
        keyButton.setBounds (bar.removeFromLeft (150));
        bar.removeFromLeft (12);
        const auto octaveSide = simpleLook ? ui::simplelook::px (28, 40) : 28;
        if (! padsOn) // (pads play their own notes: no octave)
        {
            octaveDown.setBounds (bar.removeFromLeft (octaveSide));
            range.setBounds (bar.removeFromLeft (simpleLook ? 94 : 92));
            octaveUp.setBounds (bar.removeFromLeft (octaveSide));
            bar.removeFromLeft (10);
        }
        sustain.setBounds (bar.removeFromLeft (100));
        bar.removeFromLeft (8);
        const auto topFree = bar;

        auto row = area.removeFromTop (32).reduced (10, 4);
        const auto mode = scalekeys::current().mode;
        velocityMode.setBounds (row.removeFromLeft (190));
        row.removeFromLeft (6);
        fixedVelocity.setBounds (row.removeFromLeft (win ? 90 : 120));
        row.removeFromLeft (10);
        if (win && (padsOn || mode == scalekeys::Mode::keys))
            presetButton.setBounds (row.removeFromRight (juce::jmin (170, presetButton.getBestWidthForHeight (row.getHeight()) + 8)));
        if (padsOn)
        {
            labels.setBounds (row.removeFromLeft (110));
            row.removeFromLeft (8);
            padColumnsBox->setBounds (row.removeFromLeft (36));
            timesLabel.setBounds (row.removeFromLeft (14));
            padRowsBox->setBounds (row.removeFromLeft (36));
            row.removeFromLeft (8);
            // (sized from their texts: "Bearbeiten", "Couleur du pad"...)
            editButton.setBounds (row.removeFromLeft (juce::jmax (56, editButton.getBestWidthForHeight (row.getHeight()) + 10)));
            row.removeFromLeft (6);
            colourButton.setBounds (row.removeFromLeft (juce::jmax (80, colourButton.getBestWidthForHeight (row.getHeight()) + 10)));
            row.removeFromLeft (6);
            menuButton.setBounds (row.removeFromLeft (28));
        }
        else if (mode == scalekeys::Mode::chordPad)
        {
            chordSet.setBounds (row.removeFromLeft (170));
            row.removeFromLeft (8);
            complexity.setBounds (row.removeFromLeft (110));
            row.removeFromLeft (8);
            spread.setBounds (row.removeFromLeft (90));
            row.removeFromLeft (10);
            strumLabel.setBounds (row.removeFromLeft (52));
            strum.setBounds (row.removeFromLeft (150));
            row.removeFromLeft (6);
            strumDown.setBounds (row.removeFromLeft (80));
        }
        else
        {
            labels.setBounds (row.removeFromLeft (110));
            row.removeFromLeft (8);
            if (mode == scalekeys::Mode::keys)
            {
                if (win) // FL: the rows box; Key size is in the menu
                {
                    keyRowsBox->setBounds (row.removeFromLeft (36));
                    row.removeFromLeft (8);
                }
                else
                {
                    sizeBox.setBounds (row.removeFromLeft (124));
                    row.removeFromLeft (8);
                }
                lock.setBounds (row.removeFromLeft (130));
                if (win)
                {
                    row.removeFromLeft (6);
                    menuButton.setBounds (row.removeFromLeft (28));
                }
            }
        }
        placeTarget (topFree, row.withTrimmedLeft (10));
        if (win && keys2.isVisible())
        {
            const auto [bottom, top] = touchpads::rowHeights (touchState(), (float) area.getHeight());
            juce::ignoreUnused (bottom);
            keys2.setBounds (area.removeFromTop (juce::roundToInt (top)));
        }
        keys.setBounds (area);
        scaleKeys.setBounds (area.reduced (4, 2));
        pads.setBounds (area.reduced (4, 2));
        padView.setBounds (area);
        if (win)
            applyKeyWidths();
    }

private:
    // round 190zx: "Plays: <channel>" took only what the top bar left (~50 px in English: "Plays: K..."). It now goes to
    // the top bar when its whole text fits there, else to the free part of the second row when that one is wider
    // (between the row's controls and Preset), else to the wider of the two (cut at the end, the name's start kept)
    void placeTarget (juce::Rectangle<int> topFree, juce::Rectangle<int> rowFree)
    {
        targetTop = topFree;
        targetRow = rowFree;
        const auto need = juce::roundToInt (std::ceil (textcache::stringWidth (target.getFont(), target.getText())))
                          + target.getBorderSize().getLeftAndRight() + 2;
        const auto onTop = topFree.getWidth() >= need || topFree.getWidth() >= rowFree.getWidth();
        target.setBounds (onTop ? topFree : rowFree.removeFromRight (juce::jmin (rowFree.getWidth(), need)));
    }

    void setTargetText (const juce::String& text)
    {
        if (target.getText() == text)
            return;
        target.setText (text, juce::dontSendNotification);
        if (! targetTop.isEmpty() || ! targetRow.isEmpty())
            placeTarget (targetTop, targetRow);
    }

    void setMode (scalekeys::Mode mode)
    {
        releaseAll(); // (the notes held in the old mode stop)
        scalekeys::current().mode = mode;
        if (! simpleLook && touchState().pads)
        {
            touchState().pads = false; // (FL's "Show keyboard"; Scale keys / Chord pad are LYNX's)
            saveTouchState();
        }
        syncFromSettings();
        settingsChanged();
    }

    // round 190zp-c: FL's "Show pads" / "Show keyboard"
    void setPads (bool on)
    {
        releaseAll();
        touchState().pads = on;
        if (! on)
            scalekeys::current().mode = scalekeys::Mode::keys;
        touchChanged();
        settingsChanged();
    }
    // the window's own settings changed (rows, sizes, root, pads): saved per user, shown at once
    void touchChanged()
    {
        saveTouchState();
        syncFromSettings();
    }
    void setRoot (int row, int key)
    {
        releaseAll();
        touchState().root[(std::size_t) juce::jlimit (0, 1, row)] = juce::jlimit (0, touchpads::rootMenuLast, key);
        touchChanged();
    }
    void updateTitle()
    {
        if (simpleLook)
            return;
        if (auto* w = dynamic_cast<juce::DocumentWindow*> (getTopLevelComponent()); w != nullptr && w != (juce::Component*) this)
        {
            const auto title = touchState().pads ? tr ("Touch pads") : tr ("Touch keyboard"); // (FL's caption follows the mode)
            if (w->getName() != title)
                w->setName (title);
        }
    }
    void parentHierarchyChanged() override { updateTitle(); }

    // the keys' widths: the window takes FL's Key size (a white key's width), the Simple dock its size box
    void applyKeyWidths()
    {
        const auto& t = touchState();
        for (int r = 0; r < 2; ++r)
        {
            auto& k = r == 0 ? keys : keys2;
            const auto w = (float) juce::jmax (1, k.getWidth() > 0 ? k.getWidth() : getWidth());
            const auto whites = juce::jlimit (3, 75, juce::roundToInt (w / touchpads::whiteKeyWidth (t.keySize[(std::size_t) r])));
            k.root = t.root[(std::size_t) r];
            k.markRoot = true;
            if (k.layout.whiteKeys != whites)
            {
                k.releaseAll();
                k.layout.whiteKeys = whites;
                k.layout.lowest = touchkb::shiftOctave (k.layout.lowest, 0, whites);
            }
        }
        // FL (tk-02-keys2rows.png): each row scrolls on its own; LYNX starts the upper one an octave above the lower one the
        // first time it shows, then the octave buttons move the row touched last
        if (! upperPlaced && keys2.isVisible())
        {
            upperPlaced = true;
            keys2.releaseAll();
            keys2.layout.lowest = touchkb::shiftOctave (keys.layout.lowest, 1, keys2.layout.whiteKeys);
        }
        updateRange();
        keys.repaint();
        keys2.repaint();
    }

    juce::PopupMenu keyboardMenu()
    {
        const auto row = touchState().keyRows > 1 ? juce::jlimit (0, 1, currentRow) : 0;
        juce::PopupMenu menu, sizes, heights;
        menu.addSubMenu (tr ("Root note"), noteColumnsMenu (touchpads::rootMenuLast, touchState().root[(std::size_t) row], [this, row] (int k) { setRoot (row, k); }));
        for (int size = 1; size <= 5; ++size)
            sizes.addItem (tr (touchpads::keySizeName (size)), true, touchState().keySize[(std::size_t) row] == size, [this, row, size] {
                releaseAll();
                touchState().keySize[(std::size_t) row] = size;
                touchChanged();
            });
        menu.addSubMenu (tr ("Key size"), sizes);
        if (touchState().keyRows > 1) // FL shows Keyboard height only with two rows (KeyboardMenuPopup)
        {
            menu.addSeparator();
            const std::pair<int, const char*> steps[] { { 1, "Full" }, { 2, "Half" }, { 4, "Quarter" } };
            for (const auto& [div, name] : steps)
                heights.addItem (tr (name), true, touchState().keyHeight[(std::size_t) row] == div, [this, row, d = div] {
                    touchState().keyHeight[(std::size_t) row] = d;
                    touchChanged();
                });
            menu.addSubMenu (tr ("Keyboard height"), heights);
        }
        return menu;
    }
    void showKeyboardMenu() { keyboardMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton)); }

    // FL's PadMenu: Assign note (the selected pads), Half height row, Half width column (the first selected pad's row /
    // column); greyed without a selection
    juce::PopupMenu padMenu()
    {
        juce::PopupMenu menu;
        auto& t = touchState();
        const auto any = ! padView.selected.empty();
        const auto first = any ? *padView.selected.begin() : -1;
        const auto shown = t.noteOfPad (first);
        menu.addSubMenu (tr ("Assign note"), noteColumnsMenu (127, padView.selected.size() == 1 ? shown : -1, [this] (int note) {
                             releaseAll();
                             for (const auto pad : padView.selected)
                                 touchState().padNote[(std::size_t) pad] = note == pad ? -1 : note;
                             touchChanged();
                         }),
                         any);
        menu.addSeparator();
        const auto index = first - touchpads::firstPad (t.columns, t.rows);
        const auto cols = juce::jlimit (touchpads::minColumns, touchpads::maxColumns, t.columns);
        const auto r = any && index >= 0 ? index / cols : -1, c = any && index >= 0 ? index % cols : -1;
        menu.addItem (tr ("Half height row"), r >= 0, r >= 0 && t.rowDiv[(std::size_t) r] == 2, [this, r] {
            auto& d = touchState().rowDiv[(std::size_t) r];
            d = d == 2 ? 0 : 2;
            touchChanged();
        });
        menu.addItem (tr ("Half width column"), c >= 0, c >= 0 && t.colDiv[(std::size_t) c] == 2, [this, c] {
            auto& d = touchState().colDiv[(std::size_t) c];
            d = d == 2 ? 0 : 2;
            touchChanged();
        });
        return menu;
    }
    void showPadMenu (juce::Component* at)
    {
        auto options = juce::PopupMenu::Options();
        padMenu().showMenuAsync (at == &menuButton ? options.withTargetComponent (at) : options.withMousePosition());
    }
    void pickPadColour()
    {
        if (padView.selected.empty())
            return;
        const auto first = *padView.selected.begin();
        const auto& t = touchState();
        const auto index = first - touchpads::firstPad (t.columns, t.rows);
        const auto initial = PadsView::colourOf (first, juce::jmax (0, index) / juce::jlimit (touchpads::minColumns, touchpads::maxColumns, t.columns), t.rows);
        const auto before = touchState().padColour;
        const auto apply = [this] (juce::Colour c) {
            for (const auto pad : padView.selected)
                touchState().padColour[(std::size_t) pad] = c.getARGB() | 0xff000000u;
            padView.repaint();
        };
        ui::showColourPickerPopup (colourButton.getScreenBounds(), tr ("Pad color"), initial, apply,
                                   [this, apply] (juce::Colour c) {
                                       apply (c);
                                       touchChanged();
                                   },
                                   [this, before] {
                                       touchState().padColour = before;
                                       padView.repaint();
                                   },
                                   [this] {
                                       for (const auto pad : padView.selected)
                                           touchState().padColour[(std::size_t) pad] = 0;
                                       touchChanged();
                                   });
    }

    // FL's preset button ("Preset - Current", "Save preset as..."): the window's layout (rows, sizes, roots, the pads'
    // grid, notes and colours) kept in the settings folder's "Touch presets"
    juce::PopupMenu presetMenu()
    {
        juce::PopupMenu menu;
        menu.addItem (tr ("Save preset as..."), [this] { savePresetAs(); });
        menu.addSeparator();
        // FL 2026's own list (capture tk-01-menu.png): Current, Default, Keys, Keys - 2 rows, Pads - 4x4, Pads - 8x4 (FL's
        // "Pads - FPC default" needs FPC's note map: not built), then the user's presets
        menu.addItem (tr ("Current"), true, touchState().preset == "Current", [] {});
        struct Factory
        {
            const char* name;
            bool pads;
            int rows, columns, padRows;
        };
        static constexpr Factory factory[] { { "Default", false, 1, 4, 4 }, { "Keys", false, 1, 4, 4 }, { "Keys - 2 rows", false, 2, 4, 4 },
                                             { "Pads - 4x4", true, 1, 4, 4 }, { "Pads - 8x4", true, 1, 8, 4 } };
        for (const auto& f : factory)
            menu.addItem (f.name, true, touchState().preset == f.name, [this, f] {
                releaseAll();
                auto& t = touchState();
                t = touchpads::Settings();
                t.pads = f.pads;
                t.keyRows = f.rows;
                t.columns = f.columns;
                t.rows = f.padRows;
                t.preset = f.name;
                if (! f.pads)
                    scalekeys::current().mode = scalekeys::Mode::keys;
                touchChanged();
                settingsChanged();
            });
        auto files = touchPresetFolder().findChildFiles (juce::File::findFiles, false, "*.json");
        files.sort();
        for (const auto& f : files)
            menu.addItem (f.getFileNameWithoutExtension(), true, f.getFileNameWithoutExtension() == juce::String (touchState().preset), [this, f] {
                releaseAll();
                auto& t = touchState();
                touchFromVar (t, lynx::safejson::parse (f.loadFileAsString()), false);
                t.preset = f.getFileNameWithoutExtension().toStdString();
                touchChanged();
            });
        return menu;
    }
    void showPresetMenu() { presetMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton)); }
    void savePresetAs()
    {
        auto* box = new juce::AlertWindow (tr ("Save preset as..."), tr ("Preset name"), juce::MessageBoxIconType::NoIcon, this);
        box->addTextEditor ("name", touchState().preset == "Current" ? juce::String() : juce::String (touchState().preset));
        box->addButton (tr ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        box->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<TouchKeyboardPanel> self (this);
        box->enterModalState (true, juce::ModalCallbackFunction::create ([self, box] (int result) {
                                  const auto name = juce::File::createLegalFileName (box->getTextEditorContents ("name").trim());
                                  if (self == nullptr || result != 1 || name.isEmpty())
                                      return;
                                  self->savePreset (name);
                              }),
                              true);
    }
public:
    void savePreset (const juce::String& name)
    {
        touchPresetFolder().createDirectory();
        touchPresetFolder().getChildFile (name + ".json").replaceWithText (juce::JSON::toString (touchToVar (touchState(), false), true));
        touchState().preset = name.toStdString();
        touchChanged();
    }

private:

    // shows the shared settings (another keyboard may have changed them)
    void syncFromSettings()
    {
        const auto& s = scalekeys::current();
        shownSettings = s;
        shownTouch = touchState();
        const auto win = ! simpleLook;
        const auto padsOn = win && touchState().pads;
        const auto mode = (int) s.mode;
        for (int i = 0; i < 3; ++i)
            modeButtons[(std::size_t) i].setToggleState (! padsOn && i == mode, juce::dontSendNotification);
        padsButton.setVisible (win);
        padsButton.setToggleState (padsOn, juce::dontSendNotification);
        const auto keysMode = ! padsOn && s.mode == scalekeys::Mode::keys;
        keys.setVisible (keysMode);
        keys2.setVisible (keysMode && win && touchState().keyRows > 1);
        scaleKeys.setVisible (! padsOn && s.mode == scalekeys::Mode::scaleKeys);
        pads.setVisible (! padsOn && s.mode == scalekeys::Mode::chordPad);
        padView.setVisible (padsOn);
        const bool chordsMode = ! padsOn && s.mode == scalekeys::Mode::chordPad;
        for (auto* c : std::initializer_list<juce::Component*> { &complexity, &spread, &strum, &strumDown, &chordSet, &strumLabel })
            c->setVisible (chordsMode);
        labels.setVisible (! chordsMode);
        sizeBox.setVisible (keysMode && ! win);
        lock.setVisible (keysMode);
        keyRowsBox->setVisible (keysMode && win);
        for (auto* c : std::initializer_list<juce::Component*> { padColumnsBox.get(), padRowsBox.get(), &timesLabel, &editButton, &colourButton })
            c->setVisible (padsOn);
        menuButton.setVisible ((keysMode && win) || padsOn);
        presetButton.setVisible ((keysMode && win) || padsOn);
        presetButton.setButtonText (tr ("Preset - {0}", { touchState().preset == "Current" ? tr ("Current") : juce::String (touchState().preset) }));
        for (auto* c : std::initializer_list<juce::Component*> { &octaveDown, &octaveUp, &range })
            c->setVisible (! padsOn);
        lock.setToggleState (s.lockToKey, juce::dontSendNotification);
        complexity.setSelectedItemIndex ((int) s.complexity, juce::dontSendNotification);
        spread.setSelectedItemIndex ((int) s.spread, juce::dontSendNotification);
        strum.setValue (s.strumMs, juce::dontSendNotification);
        strumDown.setToggleState (s.strumDown, juce::dontSendNotification);
        updateChordSetBox();
        updateTitle();
        resized();
        repaint();
    }

    void updateChordSetBox()
    {
        const auto has = ! engine.getSong().keyboardChords.empty();
        chordSet.clear (juce::dontSendNotification);
        chordSet.addItem (tr ("The key's chords"), 1);
        chordSet.addItem (tr ("Project chord set"), 2);
        chordSet.setItemEnabled (2, has);
        chordSet.setSelectedItemIndex (scalekeys::current().projectChords && has ? 1 : 0, juce::dontSendNotification);
        complexity.setEnabled (! (scalekeys::current().projectChords && has)); // (a chord set's chords are as they are)
        chordSetHad = has;
    }

    static void settingsChanged()
    {
        if (onSettingsChanged)
            onSettingsChanged();
    }

    void layoutKeys()
    {
        if (! simpleLook)
        {
            applyKeyWidths();
            return;
        }
        static const int whites[] = { 35, 28, 21 };
        keys.layout.whiteKeys = whites[juce::jlimit (0, 2, sizeBox.getSelectedItemIndex())];
        keys.layout.lowest = touchkb::shiftOctave (keys.layout.lowest, 0, keys.layout.whiteKeys);
        keys.releaseAll();
        updateRange();
        keys.repaint();
    }

    void shift (int octaves)
    {
        releaseAll(); // the held keys would otherwise change under the finger
        auto& k = shownRow(); // (round 190zp-c: with two rows, the row touched last)
        k.layout.lowest = touchkb::shiftOctave (k.layout.lowest, octaves, k.layout.whiteKeys);
        updateRange();
        keys2.repaint();
        keys.repaint();
        scaleKeys.repaint();
        pads.repaint();
    }

    Keys& shownRow() { return ! simpleLook && keys2.isVisible() && currentRow == 1 ? keys2 : keys; }
    void updateRange()
    {
        const auto& k = shownRow();
        range.setText (keyName (k.layout.lowest) + " - " + keyName (k.layout.highest()), juce::dontSendNotification);
        octaveDown.setEnabled (k.layout.lowest >= 12);
        touchkb::Layout probe = k.layout;
        probe.lowest += 12;
        octaveUp.setEnabled (probe.highest() <= 127);
    }

    void timerCallback() override
    {
        std::array<std::uint64_t, 2> held {};
        for (int midi = 0; midi < 16; ++midi)
        {
            const auto bits = engine.heldInputKeyBits (midi);
            held[0] |= bits[0];
            held[1] |= bits[1];
        }
        keys.setHeldElsewhere (held);
        keys2.setHeldElsewhere (held);
        const auto channel = channelOf ? channelOf() : engine.getSelectedChannel();
        if (channel != lastChannel)
        {
            releaseAll(); // the notes go to the channel that started them; stop them before switching
            lastChannel = channel;
        }
        const auto& song = engine.getSong();
        setTargetText (channel >= 0 && channel < (int) song.channels.size()
                           ? tr ("Plays: {0}", { lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) })
                           : tr ("Select a channel in the Channel Rack"));
        // the key, the shared settings and the project's chord set may change elsewhere
        const auto keyText = projectKeyText (song);
        if (keyButton.getButtonText() != tr ("Key: {0}", { keyText }))
        {
            keyButton.setButtonText (tr ("Key: {0}", { keyText }));
            scaleKeys.repaint();
            pads.repaint();
            keys.repaint();
        }
        if (! (shownSettings == scalekeys::current()) || ! (shownTouch == touchState()))
            syncFromSettings();
        if (chordSetHad != ! song.keyboardChords.empty() || song.keyboardChords != shownChords)
        {
            shownChords = song.keyboardChords;
            updateChordSetBox();
            pads.repaint();
        }
    }

public:
    static inline std::function<void()> onSettingsChanged; // the main window saves the keyboard's settings

private:
    AudioEngine& engine;
    Keys keys, keys2; // (keys2: FL's second keyboard row, the window only)
    ScaleKeysView scaleKeys;
    ChordPadView pads;
    PadsView padView; // FL's Touch pads (the window only)
    std::function<int()> channelOf;
    touchpads::Settings shownTouch;
    int currentRow = 0; // the keyboard row touched last (FL's menu acts on it)
    bool upperPlaced = false; // the upper row got its first place
    juce::TextButton padsButton, editButton, colourButton, presetButton;
    std::unique_ptr<DigitBox> keyRowsBox, padColumnsBox, padRowsBox;
    juce::Label timesLabel;
    MenuArrowButton menuButton;
    int lastChannel = -2;
    scalekeys::Settings shownSettings;
    std::vector<KeyboardChord> shownChords;
    bool chordSetHad = false;
    std::array<juce::TextButton, 3> modeButtons;
    juce::TextButton keyButton;
    OctaveButton octaveDown { "-" }, octaveUp { "+" };
    bool simpleLook = false;

public:
    // round 190jc: the Simple dock's look (keycap letters, the octave capsule); FL's Touch keyboard window keeps its own
    void setHeldColour (std::function<juce::Colour()> colour) { keys.heldColour = std::move (colour); } // (round 190jj)
    void setSimpleLook (bool on)
    {
        simpleLook = keys.keycaps = octaveDown.capsule = octaveUp.capsule = on;
        keys.markRoot = keys2.markRoot = ! on;
        if (on)
            keys.root = touchpads::defaultRoot; // (the dock plays keys as they are)
        syncFromSettings();
        layoutKeys();
    }

private:
    juce::Label range, target, strumLabel;
    juce::Rectangle<int> targetTop, targetRow; // (round 190zx: the two places "Plays: ..." can take)
    juce::ComboBox sizeBox, velocityMode, complexity, spread, chordSet;
    juce::Slider fixedVelocity, strum;
    juce::ToggleButton labels, lock, strumDown, sustain;
};
} // namespace

bool isTouchKeyboardOpen()
{
    return findToolWindow ("touch-keyboard") != nullptr;
}

void toggleTouchKeyboard (AudioEngine& engine)
{
    if (auto* w = findToolWindow ("touch-keyboard"))
    {
        if (auto* content = w->getContentComponent())
            closeToolWindowOf (*content);
        return;
    }
    // (round 190xw, C-touchKeyboard "fixed 900x240": resizable, wider / taller keys, never narrower than its bar of
    // controls; FL's Touch controller is a window of its own too, raw/f28)
    // round 190zc-W (C-touchKeyboard db6c5f): the place and size it was closed at come back (openToolWindow); only its first
    // opening goes to the bottom of the main window, and the smallest size is the panel's own (a remembered bigger size
    // did set the limit, so it could not be made smaller again)
    const auto firstTime = rememberedToolWindowPlace ("touch-keyboard").isEmpty();
    auto* window = openToolWindow (std::make_unique<TouchKeyboardPanel> (engine, true), tr ("Touch keyboard"), "touch-keyboard", true);
    if (window == nullptr)
        return;
    const auto* content = window->getContentComponent();
    const auto frameW = window->getWidth() - (content != nullptr ? content->getWidth() : 900);
    const auto frameH = window->getHeight() - (content != nullptr ? content->getHeight() : 240);
    window->setResizeLimits (frameW + 900, frameH + 240, 8192, 8192);
    if (auto* main = juce::TopLevelWindow::getTopLevelWindow (0); firstTime && main != nullptr)
    {
        // along the bottom of the main window, where an on-screen keyboard is expected
        const auto area = main->getScreenBounds();
        window->setTopLeftPosition (area.getCentreX() - window->getWidth() / 2, area.getBottom() - window->getHeight() - 40);
    }
}

std::unique_ptr<juce::Component> makeTouchKeyboardPanel (AudioEngine& engine)
{
    auto panel = std::make_unique<TouchKeyboardPanel> (engine, false);
    panel->showPressedForSnapshot();
    return panel;
}

std::unique_ptr<juce::Component> makeKeyboardPanel (AudioEngine& engine, std::function<int()> channel, std::function<juce::Colour()> heldColour)
{
    auto panel = std::make_unique<TouchKeyboardPanel> (engine, true, std::move (channel));
    panel->setSimpleLook (true); // (the Simple dock's Keyboard tab)
    panel->setHeldColour (std::move (heldColour));
    return panel;
}

std::unique_ptr<juce::Component> makeKeyboardPanelForSnapshot (AudioEngine& engine, scalekeys::Mode mode, int pressed, std::function<int()> channel,
                                                               std::function<juce::Colour()> heldColour)
{
    auto panel = std::make_unique<TouchKeyboardPanel> (engine, false, std::move (channel));
    panel->setSimpleLook (true); // (the Simple dock's Keyboard tab)
    panel->setHeldColour (std::move (heldColour));
    panel->showModeForSnapshot (mode, pressed);
    return panel;
}

void keyboardPressForSnapshot (juce::Component& panel)
{
    if (auto* p = dynamic_cast<TouchKeyboardPanel*> (&panel))
        p->showPressedForSnapshot();
    panel.repaint();
}

juce::PopupMenu chordPadMenuForSnapshot (juce::Component& panel, int pad)
{
    if (auto* p = dynamic_cast<TouchKeyboardPanel*> (&panel))
        return p->chordMenuForSnapshot (pad);
    return {};
}

void refreshKeyboardPanel (juce::Component& panel)
{
    if (auto* p = dynamic_cast<TouchKeyboardPanel*> (&panel))
        p->refreshForSnapshot();
}

void setTypingKeyLetters (std::function<std::string (int)> letterOfKey) { typingLetterSource() = std::move (letterOfKey); }

void setKeyboardSettingsListener (std::function<void()> listener) { TouchKeyboardPanel::onSettingsChanged = std::move (listener); }
} // namespace lynx

namespace lynx
{
// ---- round 190zp-c: the check's door into the window's panel (src/Round190zpCCheck.inc)
std::unique_ptr<juce::Component> makeTouchKeyboardPanelForCheck (AudioEngine& engine)
{
    return std::make_unique<TouchKeyboardPanel> (engine, true);
}

juce::PopupMenu touchMenuForCheck (juce::Component& panel, const juce::String& which)
{
    auto* p = dynamic_cast<TouchKeyboardPanel*> (&panel);
    if (p == nullptr)
        return {};
    if (which == "keyboard")
        return p->keyboardMenuForCheck();
    if (which == "pads")
        return p->padMenuForCheck();
    if (which == "preset")
        return p->presetMenuForCheck();
    if (which.startsWith ("chord:"))
        return p->chordMenuForSnapshot (which.fromFirstOccurrenceOf (":", false, false).getIntValue());
    return {};
}

juce::PopupMenu touchKeyMenuForCheck (AudioEngine& engine) { return keyMenu (engine); }

juce::Component* touchPartForCheck (juce::Component& panel, const juce::String& part)
{
    auto* p = dynamic_cast<TouchKeyboardPanel*> (&panel);
    if (p == nullptr)
        return nullptr;
    if (part == "pads")
        return &p->padsForCheck();
    if (part == "keys")
        return &p->keysForCheck (0);
    if (part == "keys2")
        return &p->keysForCheck (1);
    return p->controlForCheck (part);
}

int touchActionForCheck (juce::Component& panel, const juce::String& action, int a, int b)
{
    auto* p = dynamic_cast<TouchKeyboardPanel*> (&panel);
    if (p == nullptr)
        return -1;
    auto& t = touchState();
    if (action == "reset")
    {
        t = touchpads::Settings();
        p->touchChangedForCheck();
        return 0;
    }
    if (action == "pads")
    {
        p->setPadsForCheck (a != 0);
        return 0;
    }
    if (action == "edit")
    {
        p->editForCheck (a != 0);
        return 0;
    }
    if (action == "select") // grid row a, column b (Shift-add when the pad view is in edit mode and `select+`)
    {
        p->padsForCheck().select (touchpads::padAt (t.columns, t.rows, a, b), false);
        return 0;
    }
    if (action == "select+")
    {
        p->padsForCheck().select (touchpads::padAt (t.columns, t.rows, a, b), true);
        return (int) p->padsForCheck().selected.size();
    }
    if (action == "selected")
        return (int) p->padsForCheck().selected.size();
    if (action == "savePreset")
    {
        p->savePreset ("Check preset");
        return 0;
    }
    // reads
    if (action == "keyRows") return t.keyRows;
    if (action == "keySize") return t.keySize[(std::size_t) juce::jlimit (0, 1, a)];
    if (action == "keyHeight") return t.keyHeight[(std::size_t) juce::jlimit (0, 1, a)];
    if (action == "root") return t.root[(std::size_t) juce::jlimit (0, 1, a)];
    if (action == "columns") return t.columns;
    if (action == "rows") return t.rows;
    if (action == "padNote") return t.noteOfPad (touchpads::padAt (t.columns, t.rows, a, b));
    if (action == "rowDiv") return t.rowDiv[(std::size_t) juce::jlimit (0, touchpads::maxRows - 1, a)];
    if (action == "colDiv") return t.colDiv[(std::size_t) juce::jlimit (0, touchpads::maxColumns - 1, a)];
    if (action == "padColour") return (int) (t.padColour[(std::size_t) touchpads::padAt (t.columns, t.rows, a, b)] & 0xffffff);
    if (action == "isPads") return t.pads ? 1 : 0;
    if (action == "currentRow") return p->currentRowForCheck();
    if (action == "whiteKeys") return p->keysForCheck (juce::jlimit (0, 1, a)).layout.whiteKeys;
    if (action == "lowest") return p->keysForCheck (juce::jlimit (0, 1, a)).layout.lowest;
    if (action == "presetIsCheck") return t.preset == "Check preset" ? 1 : 0;
    return -1;
}

void touchSetForCheck (const juce::String& what, int a, int b)
{
    auto& t = touchState();
    if (what == "colour")
        t.padColour[(std::size_t) touchpads::padAt (t.columns, t.rows, a, b)] = 0xff123456u;
    if (what == "columns")
        t.columns = a;
    if (what == "rows")
        t.rows = a;
    if (what == "keyRows")
        t.keyRows = a;
}

// the notes a part shows held now (keys: played notes; pads: their notes)
std::vector<int> touchHeldForCheck (juce::Component& part)
{
    std::vector<int> out;
    if (auto* k = dynamic_cast<Keys*> (&part))
        for (const auto& [key, v] : k->shown)
            out.push_back (key);
    if (auto* pv = dynamic_cast<PadsView*> (&part))
        for (const auto& [key, v] : pv->heldForCheck())
            out.push_back (key);
    return out;
}
} // namespace lynx
