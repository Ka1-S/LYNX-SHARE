// Round 190y1 (issue #315, a LYNX extra on top of FL): "Create pre-FX volume automation" (core/PreFxVolume.h).
//   - an empty insert: Fruity Balance (FL's defaults) in slot 1, a clip of its Volume (two points at 0.8), placed as FL's
//     "Create automation clip" places a clip;
//   - slot 1 taken: the effects from slot 1 down to the first empty slot move one slot down, the ones after the gap stay;
//     automations of the moved effects follow them;
//   - a plain Fruity Balance already first is used as it is (no second one); one in a Master look / goal knob is not;
//   - a full insert (every slot taken) changes nothing;
//   - the Balance's Volume really scales the insert's audio before the next effect (the engine's own effect).
// And the Master phase panel's tap and measures (core/MasterScope.h): nothing copied while not wanted, the newest frames
// read, the want lapsing after a second; the correlation of mono / wide / out-of-phase signals; the goniometer's axes.
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "flp/Flp.h"
#include "core/MasterScope.h"
#include "core/PreFxVolume.h"

namespace c190y1
{
lynx::Song song (int inserts)
{
    auto s = lynx::Song::makeDefault();
    s.mixer = lynx::Song::defaultMixer (inserts);
    s.playlist.clear();
    s.automations.clear();
    s.loopStart = s.loopEnd = 0;
    return s;
}

lynx::EffectSlot fx (lynx::EffectKind kind, int row = -1)
{
    auto s = lynx::makeEffectSlot (kind);
    s.row = row;
    return s;
}
} // namespace c190y1

TEST (prefx190y1_empty_insert_gets_balance_in_slot_one_and_a_clip)
{
    using K = lynx::EffectKind;
    namespace mo = lynx::mixerops;
    auto s = c190y1::song (4);
    const auto made = lynx::prefx::create (s, 2, "Insert 2 - Pre-FX volume", true, 0);
    CHECK (made.balance.added && ! made.balance.shifted && made.balance.slot == 0);
    CHECK (s.mixer[2].effects.size() == 1 && s.mixer[2].effects[0].kind == K::fruityBalance);
    CHECK ((mo::effectRows (s.mixer[2].effects) == std::vector<int> { 0 }));
    // FL's Fruity Balance defaults: Balance centred, Volume 0.8 (= 100 %, unity)
    CHECK (std::abs (s.mixer[2].effects[0].params[0] - 0.5f) < 1e-6f && std::abs (s.mixer[2].effects[0].params[1] - 0.8f) < 1e-6f);
    CHECK (made.automation == 0 && s.automations.size() == 1);
    if (s.automations.size() != 1)
        return;
    const auto& a = s.automations[0];
    CHECK (a.name == "Insert 2 - Pre-FX volume");
    CHECK ((a.target == lynx::AutomationTarget { lynx::AutomationTargetKind::effectParam, 2, 0, lynx::prefx::balanceVolumeParam }));
    CHECK (a.points.size() == 2 && std::abs (a.points[0].value - 0.8f) < 1e-6f && std::abs (a.points[1].value - 0.8f) < 1e-6f);
    // its clip, where FL's "Create automation clip" puts one (an empty Playlist: track 1, the song start, one bar)
    CHECK (s.playlist.size() == 1);
    if (s.playlist.size() != 1)
        return;
    const auto place = lynx::autoclipplace::forNewClip (c190y1::song (4), true, 0);
    CHECK (s.playlist[0].kind == lynx::ClipKind::automation && s.playlist[0].automation == 0);
    CHECK (s.playlist[0].track == place.track && s.playlist[0].start == place.start && s.playlist[0].length == place.length);
    // the Master too (FL users do it there for a whole-mix pre-FX ride)
    const auto master = lynx::prefx::create (s, 0, "Master - Pre-FX volume", true, 0);
    CHECK (master.balance.added && s.mixer[0].effects[0].kind == K::fruityBalance && master.automation == 1);
    // out of range: nothing
    CHECK (lynx::prefx::create (s, 99, "x", true, 0).automation == -1 && s.automations.size() == 2);
}

TEST (prefx190y1_taken_slot_one_shifts_down_to_the_first_gap)
{
    using K = lynx::EffectKind;
    namespace mo = lynx::mixerops;
    auto s = c190y1::song (3);
    // slots 1, 2, 3 taken, 4 empty, 5 taken: an FL-style insert with a gap
    s.mixer[1].effects.push_back (c190y1::fx (K::eq, 0));
    s.mixer[1].effects.push_back (c190y1::fx (K::compressor, 1));
    s.mixer[1].effects.push_back (c190y1::fx (K::delay, 2));
    s.mixer[1].effects.push_back (c190y1::fx (K::reverb, 4));
    lynx::Automation eqAuto;
    eqAuto.target = { lynx::AutomationTargetKind::effectParam, 1, 0, 3 }; // the EQ's parameter 3
    lynx::Automation reverbAuto;
    reverbAuto.target = { lynx::AutomationTargetKind::effectParam, 1, 3, 1 }; // the reverb's parameter 1
    s.automations = { eqAuto, reverbAuto };

    const auto made = lynx::prefx::create (s, 1, "Insert 1 - Pre-FX volume", true, 0);
    CHECK (made.balance.added && made.balance.shifted && made.balance.slot == 0);
    const auto& e = s.mixer[1].effects;
    CHECK (e.size() == 5);
    if (e.size() != 5)
        return;
    CHECK (e[0].kind == K::fruityBalance && e[1].kind == K::eq && e[2].kind == K::compressor && e[3].kind == K::delay && e[4].kind == K::reverb);
    // EQ / compressor / delay one slot down (2, 3, 4), the reverb after the gap stays in slot 5
    CHECK ((mo::effectRows (e) == std::vector<int> { 0, 1, 2, 3, 4 }));
    // automations follow their effects
    CHECK (s.automations[0].target.slot == 1 && s.automations[1].target.slot == 4);
    CHECK ((s.automations[2].target == lynx::AutomationTarget { lynx::AutomationTargetKind::effectParam, 1, 0, 1 }));

    // slot 1 taken, slot 2 empty: only the first effect moves
    auto t = c190y1::song (2);
    t.mixer[1].effects.push_back (c190y1::fx (K::eq, 0));
    t.mixer[1].effects.push_back (c190y1::fx (K::delay, 6));
    CHECK (lynx::prefx::create (t, 1, "x", true, 0).balance.shifted);
    CHECK ((mo::effectRows (t.mixer[1].effects) == std::vector<int> { 0, 1, 6 }));
    CHECK (t.mixer[1].effects[1].kind == K::eq && t.mixer[1].effects[2].kind == K::delay);

    // slot 1 empty, an effect in slot 3: the Balance just takes slot 1, nothing moves
    auto u = c190y1::song (2);
    u.mixer[1].effects.push_back (c190y1::fx (K::compressor, 2));
    const auto m = lynx::prefx::create (u, 1, "x", true, 0);
    CHECK (m.balance.added && ! m.balance.shifted);
    CHECK ((mo::effectRows (u.mixer[1].effects) == std::vector<int> { 0, 2 }));
}

TEST (prefx190y1_existing_first_balance_is_used_full_insert_changes_nothing)
{
    using K = lynx::EffectKind;
    namespace mo = lynx::mixerops;
    auto s = c190y1::song (2);
    s.mixer[1].effects.push_back (c190y1::fx (K::fruityBalance, 0));
    s.mixer[1].effects[0].params[1] = 0.5f; // turned down by hand
    s.mixer[1].effects.push_back (c190y1::fx (K::compressor, 1));
    const auto made = lynx::prefx::create (s, 1, "x", true, 0);
    CHECK (! made.balance.added && made.balance.slot == 0 && s.mixer[1].effects.size() == 2);
    CHECK (std::abs (s.automations[0].points[0].value - 0.5f) < 1e-6f); // (the clip starts where the knob is)
    // the first effect in slot 3 is a Balance: still before every other effect, used as it is
    auto b = c190y1::song (2);
    b.mixer[1].effects.push_back (c190y1::fx (K::fruityBalance, 2));
    b.mixer[1].effects.push_back (c190y1::fx (K::eq, 3));
    const auto m = lynx::prefx::create (b, 1, "x", true, 0);
    CHECK (! m.balance.added && m.balance.slot == 0 && b.mixer[1].effects.size() == 2);
    // a Balance that belongs to a Master look is not taken over: a new one goes in front of it
    auto l = c190y1::song (1);
    l.mixer[0].effects.push_back (c190y1::fx (K::fruityBalance, 0));
    l.mixer[0].effects[0].look = 3;
    CHECK (lynx::prefx::create (l, 0, "x", true, 0).balance.added && l.mixer[0].effects.size() == 2 && l.mixer[0].effects[1].look == 3);
    // a Balance later in the chain is not pre-FX: a new one goes first
    auto later = c190y1::song (2);
    later.mixer[1].effects.push_back (c190y1::fx (K::eq, 0));
    later.mixer[1].effects.push_back (c190y1::fx (K::fruityBalance, 1));
    CHECK (lynx::prefx::create (later, 1, "x", true, 0).balance.added && later.mixer[1].effects[0].kind == K::fruityBalance
           && later.mixer[1].effects.size() == 3);

    // every slot taken: nothing changes, no automation, no clip
    auto full = c190y1::song (2);
    for (int r = 0; r < lynx::maxEffectSlots; ++r)
        full.mixer[1].effects.push_back (c190y1::fx (K::eq, r));
    const auto before = full;
    const auto none = lynx::prefx::create (full, 1, "x", true, 0);
    CHECK (none.automation == -1 && none.balance.slot == -1);
    CHECK (full.mixer[1].effects.size() == (std::size_t) lynx::maxEffectSlots && full.automations.empty() && full.playlist.empty());
    CHECK ((mo::effectRows (full.mixer[1].effects) == mo::effectRows (before.mixer[1].effects)));
    // the last slot empty: room is made down to it
    full.mixer[1].effects.pop_back();
    CHECK (lynx::prefx::create (full, 1, "x", true, 0).balance.shifted);
    CHECK (full.mixer[1].effects.size() == (std::size_t) lynx::maxEffectSlots && full.mixer[1].effects[0].kind == K::fruityBalance);
}

TEST (prefx190y1_balance_volume_scales_before_the_next_effect)
{
    // the engine's own Fruity Balance: Volume 0.8 = unity, 0.4 = half (FL's 0..125 % law in 0..1), Balance centred
    auto slot = lynx::makeEffectSlot (lynx::EffectKind::fruityBalance);
    const auto fxp = lynx::makeEffect (lynx::EffectKind::fruityBalance);
    CHECK (fxp != nullptr);
    if (fxp == nullptr)
        return;
    fxp->prepare (44100.0);
    std::vector<float> l (64, 0.5f), r (64, 0.5f);
    fxp->process (l.data(), r.data(), 64, slot.params, 120.0);
    CHECK (std::abs (l[63] - 0.5f) < 1e-4f && std::abs (r[63] - 0.5f) < 1e-4f);
    slot.params[(std::size_t) lynx::prefx::balanceVolumeParam] = 0.4f;
    for (int k = 0; k < 40; ++k) // (past any smoothing)
    {
        std::fill (l.begin(), l.end(), 0.5f);
        std::fill (r.begin(), r.end(), 0.5f);
        fxp->process (l.data(), r.data(), 64, slot.params, 120.0);
    }
    CHECK (l[63] < 0.5f * 0.8f && r[63] < 0.5f * 0.8f && l[63] > 0.0f);
}

// The .flp export: the Balance this made is FL's own Fruity Balance in slot 1 (its 8-byte state, FL 2026's layout), the
// effects it moved down keep their slots, and the clip drives the Balance's Volume in FL; the import reads all of it back.
// Before round 190y1 a Balance LYNX made had no FL state and was rendered into the insert with its clip left out.
TEST (prefx190y1_flp_export_writes_the_balance_and_its_clip)
{
    using K = lynx::EffectKind;
    auto s = c190y1::song (3);
    const auto made = lynx::prefx::create (s, 1, "Insert 1 - Pre-FX volume", true, 0);
    CHECK (made.automation == 0);
    // a ride: down to half the volume over the bar
    if (s.automations.size() != 1)
        return;
    s.automations[0].points[1].value = 0.4f;
    const auto native = lynx::flpexport::freshNativeState (s.mixer[1].effects[0]); // (round 190y5: every FL native LYNX made)
    CHECK (native && native->first == "Fruity Balance" && native->second.size() == 8);
    if (native && native->second.size() == 8)
    {
        // pan 0, volume 256 (= 0.8 of 0..320, unity), little-endian
        CHECK ((native->second == std::vector<std::uint8_t> { 0, 0, 0, 0, 0, 1, 0, 0 }));
    }
    lynx::flpexport::Options options;
    lynx::flpexport::Report report;
    const auto project = flp::parseProject (lynx::flpexport::exportFlp (s, options, report));
    bool slotOne = false;
    for (const auto& m : project.mixer)
        for (const auto& slot : m.slots)
            if (m.index == 1 && slot.index == 0 && slot.plugin == "Fruity Balance")
                slotOne = true;
    CHECK (slotOne);
    lynx::FlpImportOptions io;
    io.fileExists = [] (const std::string&) { return true; };
    const auto back = lynx::importFlp (project, io);
    CHECK (back.mixer.size() > 1 && ! back.mixer[1].effects.empty() && back.mixer[1].effects[0].kind == K::fruityBalance);
    bool clip = false;
    for (const auto& a : back.automations)
        if (a.target.kind == lynx::AutomationTargetKind::effectParam && a.target.index == 1 && a.target.slot == 0
            && a.target.param == lynx::prefx::balanceVolumeParam && a.points.size() >= 2)
            clip = std::abs (a.points.front().value - 0.8f) < 0.01f && std::abs (a.points.back().value - 0.4f) < 0.01f;
    CHECK (clip);
    // an imported Balance keeps FL's own bytes (its origin), as before
    auto imported = lynx::makeEffectSlot (K::fruityBalance);
    imported.flOrigin.plugin = "Fruity Balance";
    imported.flOrigin.state = { 9, 9, 9, 9, 9, 9, 9, 9, 9 };
    imported.flOrigin.fingerprint = lynx::flpexport::fingerprint (imported);
    CHECK (! lynx::flpexport::nativeLookState (imported));
}

TEST (prefx190y1_master_scope_tap_and_measures)
{
    auto scope = std::make_unique<lynx::MasterScope>();
    std::vector<float> l (512), r (512), outL (lynx::MasterScope::readMax), outR (lynx::MasterScope::readMax);
    for (int i = 0; i < 512; ++i)
    {
        l[(std::size_t) i] = std::sin ((float) i * 0.05f);
        r[(std::size_t) i] = -l[(std::size_t) i];
    }
    // not wanted: nothing is copied
    scope->push (l.data(), r.data(), 512);
    CHECK (! scope->isWanted() && scope->read (outL.data(), outR.data(), 512) == 0);
    // wanted: the frames since the last read, in order
    scope->want (1000);
    scope->push (l.data(), r.data(), 512);
    CHECK (scope->read (outL.data(), outR.data(), lynx::MasterScope::readMax) == 512);
    CHECK (outL[10] == l[10] && outR[511] == r[511]);
    CHECK (scope->read (outL.data(), outR.data(), 512) == 0); // (nothing new)
    // more than half the ring since the last read: the newest half
    for (int k = 0; k < 10; ++k)
        scope->push (l.data(), r.data(), 512);
    CHECK (scope->read (outL.data(), outR.data(), lynx::MasterScope::readMax) == lynx::MasterScope::readMax);
    CHECK (outL[(std::size_t) lynx::MasterScope::readMax - 1] == l[511]);
    // the want lapses a second after the last read
    scope->expire (1900);
    CHECK (scope->isWanted());
    scope->expire (2100);
    CHECK (! scope->isWanted());

    namespace sc = lynx::scope;
    CHECK (std::abs (sc::correlation (l.data(), l.data(), 512) - 1.0f) < 1e-4f);  // mono
    CHECK (std::abs (sc::correlation (l.data(), r.data(), 512) + 1.0f) < 1e-4f);  // out of phase
    std::vector<float> c (512), z (512, 0.0f);
    for (int i = 0; i < 512; ++i)
        c[(std::size_t) i] = std::cos ((float) i * 0.05f * 7.0f);
    CHECK (std::abs (sc::correlation (l.data(), c.data(), 512)) < 0.1f); // unrelated
    CHECK (sc::correlation (l.data(), z.data(), 512) == 0.0f);           // one side silent
    // goniometer: mono vertical, left-only leans left, right-only right, out of phase horizontal
    const auto mono = sc::goniometer (0.5f, 0.5f), leftOnly = sc::goniometer (0.5f, 0.0f), rightOnly = sc::goniometer (0.0f, 0.5f),
               anti = sc::goniometer (0.5f, -0.5f);
    CHECK (std::abs (mono.x) < 1e-6f && mono.y > 0.7f);
    CHECK (leftOnly.x < 0.0f && leftOnly.y > 0.0f && rightOnly.x > 0.0f && rightOnly.y > 0.0f);
    CHECK (std::abs (anti.y) < 1e-6f && std::abs (anti.x) > 0.7f);
}
