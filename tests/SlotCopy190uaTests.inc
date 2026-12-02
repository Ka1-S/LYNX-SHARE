// Round 190ua (issue #370): an effect dragged from a mixer slot onto another insert is copied there (core/SlotCopy.h; FL 2026
// checked live 12-02: the slot menu's "Save preset as..." dragged onto a strip or a slot of the Effects panel).
#include "core/ExtrasDefaults.h"
#include "core/SlotCopy.h"
#include "core/UndoNames.h"

namespace slotcopy190ua
{
inline lynx::Song song()
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.mixer = Song::defaultMixer (4);
    auto delay = makeEffectSlot (EffectKind::delay);
    delay.params[0] = 0.31f;
    delay.mix = 0.42f;
    delay.enabled = false;
    delay.lockState = true;
    delay.title = "My Delay";
    delay.presetName = "Short";
    delay.abOther = { 0.5f, 0.5f };
    delay.state = CowVector<std::uint8_t> { 1, 2, 3, 4 };
    delay.row = 2;
    s.mixer[1].effects.push_back (delay);
    // insert 2: effects in rows 1 and 3 (rows 0 and 2 free), the second automated
    auto eq = makeEffectSlot (EffectKind::eq);
    eq.row = 1;
    auto comp = makeEffectSlot (EffectKind::compressor);
    comp.row = 3;
    s.mixer[2].effects.push_back (eq);
    s.mixer[2].effects.push_back (comp);
    Automation a;
    a.name = "comp";
    a.target = { AutomationTargetKind::effectParam, 2, 1, 0 };
    s.automations.push_back (a);
    return s;
}
} // namespace slotcopy190ua

TEST (slotcopy190ua_first_free_row_is_the_lowest_empty_one)
{
    using namespace lynx;
    auto s = slotcopy190ua::song();
    CHECK (slotcopy::firstFreeRow (s, 2) == 0); // (FL: Insert 27's slots 1, 3, 5, 6 free -> slot 1)
    CHECK (slotcopy::firstFreeRow (s, 1) == 0);
    CHECK (slotcopy::firstFreeRow (s, 99) == -1);
    for (int r = 0; r < flEffectSlots; ++r)
    {
        auto e = makeEffectSlot (EffectKind::eq);
        e.row = r;
        s.mixer[3].effects.push_back (e);
    }
    CHECK (slotcopy::firstFreeRow (s, 3) == -1); // (FL's 10 rows full)
    s.mixer[3].slotRows = 12;                    // (FL 2026.2's "+" tab gave it two more rows)
    CHECK (slotcopy::firstFreeRow (s, 3) == 10);
}

TEST (slotcopy190ua_fl_preset_copy_onto_a_strip)
{
    using namespace lynx;
    auto s = slotcopy190ua::song();
    const auto source = s.mixer[1].effects[0];
    const auto r = slotcopy::put (s, source, 1, 0, 2, -1, slotcopy::Mode::flPreset);
    CHECK (r.index == 0 && ! r.replaced && ! r.full);
    CHECK (s.mixer[2].effects.size() == 3u);
    const auto& copy = s.mixer[2].effects[0];
    CHECK (copy.row == 0 || copy.row == -1); // (row 0: packed rows are written as -1)
    CHECK (mixerops::effectAtRow (s.mixer[2].effects, 0) == 0);
    // FL's preset: the plugin's state and the slot's name travel; the slot's knob and LED start as for a new plugin
    CHECK (copy.kind == EffectKind::delay && copy.params[0] == 0.31f && copy.title == "My Delay" && copy.presetName == "Short");
    CHECK (copy.state.vec() == std::vector<std::uint8_t> ({ 1, 2, 3, 4 }));
    CHECK (copy.mix == 1.0f && copy.enabled && ! copy.lockState && copy.abOther.empty());
    CHECK (copy.instance.id != source.instance.id); // (a new device)
    // the source stays as it was (FL copies, it never moves)
    CHECK (s.mixer[1].effects.size() == 1u && s.mixer[1].effects[0].mix == 0.42f && ! s.mixer[1].effects[0].enabled);
    // the automated compressor moved one place down the chain: its automation followed it
    CHECK (s.mixer[2].effects[2].kind == EffectKind::compressor && s.automations[0].target.slot == 2);
}

TEST (slotcopy190ua_exact_copy_keeps_the_slot)
{
    using namespace lynx;
    auto s = slotcopy190ua::song();
    const auto r = slotcopy::put (s, s.mixer[1].effects[0], 1, 0, 3, -1, slotcopy::Mode::exact);
    CHECK (r.index == 0);
    const auto& copy = s.mixer[3].effects[0];
    CHECK (copy.mix == 0.42f && ! copy.enabled && copy.lockState && copy.abOther.size() == 2u && copy.title == "My Delay");
}

TEST (slotcopy190ua_drop_on_a_slot_fills_or_replaces_it)
{
    using namespace lynx;
    auto s = slotcopy190ua::song();
    const auto source = s.mixer[1].effects[0];
    // an empty slot (row 2, between the EQ and the compressor) takes it there
    auto r = slotcopy::put (s, source, 1, 0, 2, 2, slotcopy::Mode::flPreset);
    CHECK (r.index == 1 && ! r.replaced && mixerops::effectAtRow (s.mixer[2].effects, 2) == 1);
    CHECK (s.mixer[2].effects[1].kind == EffectKind::delay);
    // a filled slot (the EQ in row 1) is replaced ("replace effect plugin"), its row kept, the count unchanged
    r = slotcopy::put (s, source, 1, 0, 2, 1, slotcopy::Mode::flPreset);
    CHECK (r.index == 0 && r.replaced && s.mixer[2].effects.size() == 3u);
    CHECK (s.mixer[2].effects[0].kind == EffectKind::delay && mixerops::effectAtRow (s.mixer[2].effects, 1) == 0);
    // onto itself: nothing changes
    const auto before = s;
    r = slotcopy::put (s, s.mixer[2].effects[0], 2, 0, 2, 1, slotcopy::Mode::flPreset);
    CHECK (r.index == -1 && ! r.full && s.mixer == before.mixer);
}

TEST (slotcopy190ua_same_insert_master_and_a_full_insert)
{
    using namespace lynx;
    auto s = slotcopy190ua::song();
    // its own strip: a second copy in the first free slot (FL: Insert 27 onto Insert 27 -> slot 5)
    auto r = slotcopy::put (s, s.mixer[1].effects[0], 1, 0, 1, -1, slotcopy::Mode::flPreset);
    CHECK (r.index == 0 && s.mixer[1].effects.size() == 2u && s.mixer[1].effects[1].kind == EffectKind::delay);
    // the Master is an insert like any other
    r = slotcopy::put (s, s.mixer[1].effects[1], 1, 1, 0, -1, slotcopy::Mode::flPreset);
    CHECK (r.index == 0 && s.mixer[0].effects.size() == 1u);
    // a full insert: nothing changes (FL's "There are no available effect slots on the mixer track.")
    for (int row = 0; row < flEffectSlots; ++row)
    {
        auto e = makeEffectSlot (EffectKind::eq);
        e.row = row;
        s.mixer[3].effects.push_back (e);
    }
    const auto before = s;
    r = slotcopy::put (s, s.mixer[1].effects[0], 1, 0, 3, -1, slotcopy::Mode::flPreset);
    CHECK (r.full && r.index == -1 && s.mixer == before.mixer);
}

TEST (slotcopy190ua_side_input_on_its_own_insert_is_dropped)
{
    using namespace lynx;
    auto s = slotcopy190ua::song();
    auto comp = makeEffectSlot (EffectKind::compressor);
    comp.sidechain = 2;
    comp.sidechain2 = 3;
    s.mixer[1].effects.push_back (comp);
    slotcopy::put (s, comp, 1, 1, 2, -1, slotcopy::Mode::flPreset);
    const auto& copy = s.mixer[2].effects[(std::size_t) mixerops::effectAtRow (s.mixer[2].effects, 0)];
    CHECK (copy.sidechain == -1 && copy.sidechain2 == 3);
    slotcopy::put (s, comp, 1, 1, 0, -1, slotcopy::Mode::flPreset);
    CHECK (s.mixer[0].effects[0].sidechain == 2); // (another insert: kept)
}

TEST (slotcopy190ua_hosted_plugin_state_travels)
{
    using namespace lynx;
    auto s = slotcopy190ua::song();
    EffectSlot vst;
    vst.kind = EffectKind::plugin;
    vst.plugin.id = "VST3-LYNX Test Param-1234";
    vst.plugin.name = "LYNX Test Param";
    vst.plugin.state = std::string ("Q0hVTks="); // (the chunk the host captured, base64)
    vst.plugin.fixedBuffers = true;
    vst.title = "Level 0.8";
    vst.mix = 0.5f;
    s.mixer[1].effects.push_back (vst);
    const auto r = slotcopy::put (s, s.mixer[1].effects[1], 1, 1, 3, -1, slotcopy::Mode::flPreset);
    CHECK (r.index == 0);
    const auto& copy = s.mixer[3].effects[0];
    CHECK (copy.plugin.id == vst.plugin.id && copy.plugin.state == vst.plugin.state && copy.plugin.fixedBuffers && copy.title == "Level 0.8");
    CHECK (copy.mix == 1.0f);
}

TEST (slotcopy190ua_extra_listed_and_on)
{
    using namespace lynx;
    CHECK (std::any_of (std::begin (extras::items), std::end (extras::items), [] (const extras::Item& i) { return i.id == "mixer.slotDragCopy"; }));
    CHECK (extras::defaultOn ("mixer.slotDragCopy") && ! extras::flExactOn ("mixer.slotDragCopy"));
    // FL's History names of the two drops (live 12-02, raw f08h / f12h)
    CHECK (std::string (undonames::names (undonames::Action::effectAdd).fl) == "insert effect plugin");
    CHECK (std::string (undonames::names (undonames::Action::effectReplace).fl) == "replace effect plugin");
    CHECK (std::string (undonames::names (undonames::Action::insertState).fl) == "load mixer state"); // (raw m04z)
}
