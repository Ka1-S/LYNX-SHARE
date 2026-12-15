// Round 190zj (sub-round fxui): Live's EQ Three face on Prism Multiband (B-LiveEQThree db04ee)
#include "core/DynamicsSuite.h"

TEST (fxui190zj_eq_three_face_edits_prism)
{
    using namespace lynx;
    namespace pr = dyn::prism;
    // the face's controls are Prism's own or its hidden face switches
    const auto& l = plugui::eqThreeLayout();
    for (const auto& item : l.items)
        if (item.param != nullptr)
        {
            if (plugui::paramIndex (EffectKind::prismMultiband, item.param) < 0)
                std::printf ("  EQ Three face: unknown parameter '%s'\n", item.param);
            CHECK (plugui::paramIndex (EffectKind::prismMultiband, item.param) >= 0);
        }
    CHECK (plugui::paramIndex (EffectKind::prismMultiband, "EQ Three face") == pr::eqThreeFace);
    CHECK (plugui::paramIndex (EffectKind::prismMultiband, "High kill") == pr::eqThreeKill0 + 2);
    CHECK (pr::eqThreeKill0 + 2 < maxEffectParams);
    // a new Prism saves as before (the face's switches are 0: not written)
    auto slot = makeEffectSlot (EffectKind::prismMultiband);
    const auto before = savedEffectParamCount (slot);
    CHECK (slot.params[(std::size_t) pr::eqThreeFace] == 0.0f);
    CHECK (before < (std::size_t) pr::eqThreeFace);
    auto apply = [&] (const std::vector<std::pair<int, float>>& edits) {
        for (const auto& [p, v] : edits)
            slot.params[(std::size_t) p] = v;
    };
    // L off: mid and high soloed, low not
    apply (pr::eqThreeEdit (slot.params, pr::eqThreeKill0, 1.0f));
    CHECK (slot.params[(std::size_t) pr::param (0, pr::fSolo)] == 0.0f);
    CHECK (slot.params[(std::size_t) pr::param (1, pr::fSolo)] == 1.0f && slot.params[(std::size_t) pr::param (2, pr::fSolo)] == 1.0f);
    // M and H off too: every band killed = Prism's lowest output
    apply (pr::eqThreeEdit (slot.params, pr::eqThreeKill0 + 1, 1.0f));
    apply (pr::eqThreeEdit (slot.params, pr::eqThreeKill0 + 2, 1.0f));
    CHECK (slot.params[(std::size_t) pr::output] == 0.0f);
    // all back on: no solo, 0 dB out
    for (int b = 0; b < 3; ++b)
        apply (pr::eqThreeEdit (slot.params, pr::eqThreeKill0 + b, 0.0f));
    for (int b = 0; b < 3; ++b)
        CHECK (slot.params[(std::size_t) pr::param (b, pr::fSolo)] == 0.0f);
    CHECK (slot.params[(std::size_t) pr::output] == 0.5f);
    // 48 dB/oct: both crossovers' own slopes follow
    apply (pr::eqThreeEdit (slot.params, pr::slope, 1.0f));
    CHECK (slot.params[(std::size_t) pr::xoverSlope0] == pr::crossoverSlopeValue (48));
    CHECK (slot.params[(std::size_t) pr::xoverSlope0 + 1] == pr::crossoverSlopeValue (48));
    // a gain is itself alone
    CHECK (pr::eqThreeEdit (slot.params, pr::param (1, pr::fLevel), 0.7f).size() == 1);
}

// B-GrossBeat 3754e8: the two factory names that did not fit FL's 62 x 18 cell take FL's own short forms; a saved slot
// keeps the name its state carries (only new instances get the new names)
#include "core/GrossBeat.h"
TEST (fxui190zj_gross_beat_short_factory_names)
{
    using namespace lynx;
    const auto names = grossbeat::slotNames (grossbeat::factoryContainer(), false);
    CHECK (std::find (names.begin(), names.end(), std::string ("Stutter Rev")) != names.end());
    CHECK (std::find (names.begin(), names.end(), std::string ("1/2 Spd Last Bt")) != names.end());
    auto old = grossbeat::factoryState();
    for (auto& s : old.slots)
        if (s.name == "Stutter Rev")
            s.name = "Stutter into reverse";
    const auto saved = grossbeat::withState ({}, old);
    const auto back = grossbeat::slotNames (saved, false);
    CHECK (std::find (back.begin(), back.end(), std::string ("Stutter into reverse")) != back.end());
}
