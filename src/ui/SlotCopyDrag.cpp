#include "ui/SlotCopyDrag.h"
#include "engine/SafeText.h"

#include "core/StandIns.h"
#include "core/UndoNames.h"
#include "engine/AudioEngine.h"
#include "engine/ProjectFile.h"
#include "ui/Dialogs.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/ImageCaches.h"
#include "ui/Icons.h"
#include "ui/Theme.h"

namespace lynx::slotdrag
{
namespace
{
// The effect a payload names, found again by its running identity when the chain changed during the drag (-1: gone).
int sourceIndex (const Song& song, const Payload& p)
{
    if (p.track < 0 || p.track >= (int) song.mixer.size())
        return -1;
    const auto& fx = song.mixer[(std::size_t) p.track].effects;
    if (p.slot >= 0 && p.slot < (int) fx.size() && fx[(std::size_t) p.slot].instance.id == p.instance)
        return p.slot;
    for (int i = 0; i < (int) fx.size(); ++i)
        if (fx[(std::size_t) i].instance.id == p.instance)
            return i;
    return -1;
}

// The ghost under the mouse: the dragged item's picture, half see-through, never hit by the mouse
class Ghost final : public juce::Component
{
public:
    explicit Ghost (const juce::Image& im) : image (im)
    {
        setInterceptsMouseClicks (false, false);
        setOpaque (false);
        setAlwaysOnTop (true);
        setSize (juce::jmax (1, image.getWidth()), juce::jmax (1, image.getHeight()));
    }
    void paint (juce::Graphics& g) override
    {
        g.setOpacity (0.75f);
        g.drawImage (image, getLocalBounds().toFloat());
    }

private:
    juce::Image image;
};

// The drag in progress: follows the mouse with a timer only while it runs
class Drag final : private juce::Timer
{
public:
    Drag (const Payload& p, const juce::Image& ghostImage, juce::Point<int> offset) : payload (p), grab (offset)
    {
        if (ghostImage.isValid() && ! noGhost())
        {
            ghost = std::make_unique<Ghost> (ghostImage);
            ghost->addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresMouseClicks);
            ghost->setAlwaysOnTop (true);
        }
        follow();
        startTimerHz (60);
    }
    ~Drag() override { stopTimer(); }

    Payload payload;

private:
    void follow()
    {
        const auto at = juce::Desktop::getMousePosition();
        if (ghost != nullptr)
        {
            ghost->setTopLeftPosition (at - grab);
            if (! ghost->isVisible())
                ghost->setVisible (true);
        }
        ui::postHint ({ tr ("Dragging {0}", { payload.name }), {} }, 400); // (FL's hint bar: "Dragging Fruity Soft Clipper.fst")
    }
    void timerCallback() override
    {
        if (juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::escapeKey))
        {
            juce::MessageManager::callAsync ([] { cancel(); });
            stopTimer();
            return;
        }
        if (! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        {
            stopTimer();
            const auto at = juce::Desktop::getMousePosition();
            const auto p = payload;
            juce::MessageManager::callAsync ([p, at] {
                cancel();
                dropAt (p, at);
            });
            return;
        }
        follow();
    }

    juce::Point<int> grab;
    std::unique_ptr<Ghost> ghost;
};

std::unique_ptr<Drag>& current()
{
    static std::unique_ptr<Drag> drag;
    return drag;
}

// FL's "Save preset as..." in the slot ▸ menu: a plain item to click, a drag source to copy the effect
class DragItem final : public juce::PopupMenu::CustomComponent
{
public:
    DragItem (const juce::String& t, bool canClick, std::optional<Payload> p)
        : juce::PopupMenu::CustomComponent (canClick), text (t.upToFirstOccurrenceOf ("\t", false, false)),
          shortcut (t.fromFirstOccurrenceOf ("\t", false, false)), clickable (canClick), payload (std::move (p))
    {
    }
    void getIdealSize (int& width, int& height) override
    {
        getLookAndFeel().getIdealPopupMenuItemSize (shortcut.isEmpty() ? text : text + "    " + shortcut, false, theme::menus::itemHeight(), width, height);
    }
    void paint (juce::Graphics& g) override
    {
        const auto active = clickable || payload.has_value();
        const auto hot = isItemHighlighted() && active;
        // FL's small drag icon left of the text (a LYNX vector: the preset page), in the menu's icon column as any item icon
        const auto look = theme::menus::colours();
        juce::Image picture (juce::Image::ARGB, 14, 14, true);
        {
            juce::Graphics ig (picture);
            icons::draw (ig, Icon::preset, { 1.0f, 1.0f, 12.0f, 12.0f }, hot ? look.hoverText : look.shortcut);
        }
        juce::DrawableImage icon;
        icon.setImage (picture);
        getLookAndFeel().drawPopupMenuItem (g, getLocalBounds(), false, active, hot, false, false, text, shortcut, &icon, nullptr);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (started || ! payload || e.getDistanceFromDragStart() < 5)
            return;
        started = true;
        // the ghost: the item on the menu's own background (FL's ghost is its menu row)
        juce::Image picture (juce::Image::ARGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), true);
        {
            juce::Graphics g (picture);
            g.fillAll (theme::menus::colours().background);
            g.drawImageAt (createComponentSnapshot (getLocalBounds(), true, 1.0f), 0, 0);
        }
        const auto grab = e.getMouseDownPosition();
        begin (*payload, picture, grab);
        // FL closes the menu as the drag starts (after this callback: the menu owns this component)
        juce::MessageManager::callAsync ([] { juce::PopupMenu::dismissAllActiveMenus(); });
    }

    juce::String text, shortcut;
    bool clickable;
    std::optional<Payload> payload;
    bool started = false;
};
} // namespace

std::optional<Payload> payloadFor (AudioEngine& engine, int track, int slot, slotcopy::Mode mode)
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size() || slot < 0 || slot >= (int) song.mixer[(std::size_t) track].effects.size())
        return std::nullopt;
    const auto& fx = song.mixer[(std::size_t) track].effects[(std::size_t) slot];
    Payload p;
    p.engine = &engine;
    p.track = track;
    p.slot = slot;
    p.instance = fx.instance.id;
    p.mode = mode;
    p.name = lynx::utf8text::toJuce (! fx.title.empty() ? fx.title.c_str() : fx.kind == EffectKind::plugin ? fx.plugin.name.c_str() : effectInfo (fx.kind).name);
    return p;
}

std::optional<Payload> trackPayloadFor (AudioEngine& engine, int track)
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size())
        return std::nullopt;
    Payload p;
    p.engine = &engine;
    p.track = track;
    p.wholeTrack = true;
    const auto& name = song.mixer[(std::size_t) track].name;
    p.name = name.empty() ? (track == 0 ? tr ("Master") : tr ("Insert {0}", { juce::String (track) })) : lynx::utf8text::toJuce (name);
    return p;
}

namespace
{
// FL's "load mixer state" of a dragged track: the source's state now (every plugin's running settings) onto `toTrack`
slotcopy::Result applyTrack (const Payload& payload, int toTrack)
{
    slotcopy::Result result;
    auto& engine = *payload.engine;
    const auto& song = engine.getSong();
    if (payload.track < 0 || payload.track >= (int) song.mixer.size() || toTrack < 0 || toTrack >= (int) song.mixer.size())
        return result;
    if (const auto channel = freeze::frozenByInsert (song, toTrack); channel >= 0)
    {
        ui::postNotice ({ tr ("{0} is frozen with its effects: Unfreeze the track to edit them",
                              { lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) }), {} },
                        3000);
        return result;
    }
    auto state = song.mixer[(std::size_t) payload.track];
    {
        auto& fx = state.effects.edit();
        for (std::size_t s = 0; s < fx.size(); ++s)
        {
            if (auto live = engine.liveEffectSlot (payload.track, (int) s))
                fx[s] = std::move (*live);
            fx[s] = slotcopy::copyOf (fx[s], toTrack, slotcopy::Mode::exact); // (new devices; the slot settings as they are)
        }
    }
    const AudioEngine::NamedEdit named (engine, undonames::Action::insertState);
    engine.editSongStructural ([&] (Song& s) {
        ProjectFile::applyMixerTrackState (s.mixer[(std::size_t) toTrack], state, true); // (FL: the name and colour too)
        result.index = 0;
    });
    return result;
}
} // namespace

slotcopy::Result apply (const Payload& payload, int toTrack, int row)
{
    slotcopy::Result result;
    if (payload.engine == nullptr)
        return result;
    if (payload.wholeTrack)
        return applyTrack (payload, toTrack);
    auto& engine = *payload.engine;
    const auto from = sourceIndex (engine.getSong(), payload);
    if (from < 0 || toTrack < 0 || toTrack >= (int) engine.getSong().mixer.size())
        return result;
    // the effect with its running plugin's state now (a hosted plugin's chunk, in a separate process too)
    const auto live = engine.liveEffectSlot (payload.track, from);
    if (! live)
        return result;
    // a track frozen with its effects holds this insert's chain (round 190ff): refused with the panel's notice
    if (const auto channel = freeze::frozenByInsert (engine.getSong(), toTrack); channel >= 0)
    {
        ui::postNotice ({ tr ("{0} is frozen with its effects: Unfreeze the track to edit them",
                              { lynx::utf8text::toJuce (engine.getSong().channels[(std::size_t) channel].name) }), {} },
                        3000);
        return result;
    }
    const auto& target = engine.getSong().mixer[(std::size_t) toTrack];
    const auto there = row >= 0 ? mixerops::effectAtRow (target.effects, row) : -1;
    if (there < 0 && slotcopy::firstFreeRow (engine.getSong(), toTrack) < 0 && (row < 0 || (int) target.effects.size() >= maxEffectSlots))
    {
        // FL 2026 (live 12-02, raw f17e): "Error | There are no available effect slots on the mixer track." [OK]
        FlMessage box { tr ("Error"), tr ("There are no available effect slots on the mixer track."), { tr ("OK") }, false };
        box.icon = juce::MessageBoxIconType::WarningIcon;
        lastMessage() = box.text;
        showFlMessage (box, [] (int, bool) {});
        result.full = true;
        return result;
    }
    if (there >= 0 && toTrack == payload.track && there == from)
        return result; // (onto itself: nothing to do)
    const AudioEngine::NamedEdit named (engine, there >= 0 ? undonames::Action::effectReplace : undonames::Action::effectAdd);
    engine.editSongStructural ([&] (Song& song) { result = slotcopy::put (song, *live, payload.track, from, toTrack, row, payload.mode); });
    return result;
}

void begin (const Payload& payload, const juce::Image& ghost, juce::Point<int> grabOffset)
{
    lastGhost() = ghost;
    current() = std::make_unique<Drag> (payload, ghost, grabOffset);
}

bool active() noexcept { return current() != nullptr; }

void cancel()
{
    current().reset();
    ui::clearPostedHint();
}

namespace
{
// the first Target from `hit` up through its parents, with `point` (in `from`'s coordinates; nullptr: the screen's) in its own
Target* targetFrom (juce::Component* hit, const juce::Component* from, juce::Point<int> point, juce::Point<int>& local)
{
    for (auto* c = hit; c != nullptr; c = c->getParentComponent())
        if (auto* t = dynamic_cast<Target*> (c))
        {
            local = c->getLocalPoint (from, point);
            return t;
        }
    return nullptr;
}
} // namespace

Target* targetAt (juce::Point<int> screen, juce::Point<int>& local)
{
    return targetFrom (juce::Desktop::getInstance().findComponentAt (screen), nullptr, screen, local);
}

Target* targetIn (juce::Component& root, juce::Point<int> point, juce::Point<int>& local)
{
    return targetFrom (root.getComponentAt (point), &root, point, local);
}

juce::Image& lastGhost()
{
    static juce::Image image;
    static const bool registered = ui::registerImageCache ([] { image = {}; }); (void) registered;
    return image;
}

juce::String& lastMessage()
{
    static juce::String text;
    return text;
}

bool& noGhost() noexcept
{
    static bool off = false;
    return off;
}

bool dropAt (const Payload& payload, juce::Point<int> screen)
{
    juce::Point<int> local;
    auto* target = targetAt (screen, local);
    if (target == nullptr || target->slotDropAt (local).first < 0)
        return false;
    target->slotDropped (payload, local);
    return true;
}

juce::PopupMenu::Item menuItem (const juce::String& text, bool clickable, std::function<void()> onClick, std::optional<Payload> payload)
{
    juce::PopupMenu::Item item (text);
    item.isEnabled = clickable || payload.has_value();
    if (clickable)
        item.action = std::move (onClick);
    item.customComponent = new DragItem (text, clickable, std::move (payload));
    return item;
}

juce::PopupMenu::CustomComponent* menuItemComponent (const juce::PopupMenu::Item& item)
{
    return dynamic_cast<DragItem*> (item.customComponent.get());
}
} // namespace lynx::slotdrag
