// Round 190tn (issue #363): LYNX's own preset banks for FL's native effects (core/EffectBanks190tn.inc,
// core/EffectBanks190tnState.inc). Needs Design168rTests.inc (its test signal) included before.
#include "core/NativeSlots.h"
#include "core/StateParams.h"
#include "core/UndoNames.h"

TEST (presets190tn_every_native_effect_has_a_bank_that_renders)
{
    using namespace lynx;
    std::vector<float> inL, inR;
    constexpr double sr = 48000.0;
    design168r::testSignal (inL, inR, sr);
    int total = 0;
    for (const auto kind : presets::flNativesWithOwnBank())
    {
        // every one is an FL native effect (its FL plugin is known), with at least 4 presets of LYNX's own (Fruity Center's
        // only control has 2 states, Fruity Phase Inverter's 3)
        CHECK (! flPluginsForEffect (kind).empty());
        const auto& bank = presets::factory (kind);
        const auto wanted = kind == EffectKind::flCenter ? 2u : kind == EffectKind::flPhaseInverter ? 3u : 4u;
        if (bank.size() < wanted)
            std::printf ("  %s: only %d presets\n", effectInfo (kind).name, (int) bank.size());
        CHECK (bank.size() >= wanted);
        std::set<std::string> names;
        for (const auto& preset : bank)
        {
            ++total;
            CHECK (names.insert (preset.name).second); // (no name twice in one bank)
            std::vector<std::string> unresolved;
            auto slot = nativeslots::make (kind).value_or (makeEffectSlot (kind));
            slot.params = presets::apply (kind, preset, 120.0, &unresolved);
            if (! preset.state.empty())
                slot.state = preset.state;
            if (! unresolved.empty())
                std::printf ("  %s / %s: unresolved %s\n", effectInfo (kind).name, preset.name.c_str(), unresolved.front().c_str());
            CHECK (unresolved.empty());
            // the effects whose settings live in their state get a whole state (LYNX's own start and the preset's controls)
            if (stateparams::tableFor (kind) != nullptr)
                CHECK (! preset.state.empty());
            auto fx = makeEffect (slot);
            CHECK (fx != nullptr);
            if (fx == nullptr)
                continue;
            fx->prepare (sr);
            fx->reset();
            fx->setPlaying (true);
            auto l = inL, r = inR;
            constexpr int block = 256;
            for (std::size_t at = 0; at + block <= l.size(); at += block)
            {
                fx->setSongPosition ((double) at / sr * 2.0 * 960.0);
                fx->process (l.data() + at, r.data() + at, block, slot.params, 120.0);
            }
            double sum = 0.0, peak = 0.0;
            bool finite = true;
            for (std::size_t i = l.size() / 4; i < l.size(); ++i)
            {
                finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                sum += (double) l[i] * l[i] + (double) r[i] * r[i];
                peak = std::max ({ peak, (double) std::abs (l[i]), (double) std::abs (r[i]) });
            }
            const auto rms = std::sqrt (sum / (double) (l.size() * 3 / 2));
            if (! finite || rms < 0.003 || peak > 1.0)
                std::printf ("  %s / %s: rms %.4f peak %.3f%s\n", effectInfo (kind).name, preset.name.c_str(), rms, peak, finite ? "" : " NaN");
            CHECK (finite);
            CHECK (rms >= 0.003);
            CHECK (peak <= 1.0);
        }
    }
    CHECK (total >= 300);
    CHECK (presets::flNativesWithOwnBank().size() >= 50);
}

TEST (presets190tn_state_entries_and_own_rooms)
{
    using namespace lynx;
    // "{control} = raw" sets that control of the state, on top of LYNX's own start; the rest of the state is the own start's
    const auto& bank = presets::factory (EffectKind::fruityDelayBank);
    const auto* table = stateparams::tableFor (EffectKind::fruityDelayBank);
    CHECK (table != nullptr && ! bank.empty());
    if (table != nullptr && ! bank.empty())
    {
        const auto& first = bank.front();
        CHECK (! first.stateEdits.empty());
        for (const auto& [name, raw] : first.stateEdits)
            CHECK (table->get (first.state, table->index (name.c_str())) == std::optional<int> (raw));
        // a control the preset leaves alone keeps the own start's value
        const auto start = makeEffectSlot (EffectKind::fruityDelayBank);
        const auto other = table->index ("B5 Time");
        CHECK (table->get (first.state, other) == table->get (start.state.vec(), other));
    }
    // a parameter of a state preset starts at the own start's value
    const auto equo = nativeslots::make (EffectKind::equo);
    CHECK (equo.has_value());
    if (equo)
        for (const auto& preset : presets::factory (EffectKind::equo))
        {
            const auto params = presets::apply (EffectKind::equo, preset);
            for (std::size_t i = 0; i < effectInfo (EffectKind::equo).params.size(); ++i)
                CHECK (params[i] == equo->params[i]);
        }
    // the own Convolver start is the default room (its impulse unchanged by round 190tn's room parameters)
    const auto start = nativeslots::make (EffectKind::convolver);
    const auto room = nativeslots::convolverRoom ({});
    CHECK (start.has_value() && room.has_value() && start->state.vec() == room->state.vec());
    // the rooms differ from each other
    std::set<std::vector<std::uint8_t>> states;
    for (const auto& preset : presets::factory (EffectKind::convolver))
        states.insert (preset.state);
    CHECK (states.size() == presets::factory (EffectKind::convolver).size());
    CHECK (states.size() >= 4);
}

TEST (presets190tn_fl_names_of_the_undo_steps)
{
    using namespace lynx::undonames;
    // FL 2026's Edit menu after the wrapper's ◀ ▶ and after a pick from its list (live check 12-01)
    CHECK (std::string (names (Action::presetStep).fl) == "next/previous preset");
    CHECK (std::string (names (Action::presetSelect).fl) == "select preset");
    CHECK (inLayout (Action::presetStep, {}, lynx::layoutstyle::Style::pattern, false) == "next/previous preset");
    CHECK (inLayout (Action::presetSelect, {}, lynx::layoutstyle::Style::pattern, true) == "Select preset");
}

TEST (presets190tn_fruity_reeverb_lists_fl_presets)
{
    // the first Fruity Reeverb (FL's "Fruity Reeverb") lists its FL presets like every other native
    CHECK (lynx::flPluginsForEffect (lynx::EffectKind::reeverb1) == std::vector<std::string> { "Fruity Reeverb" });
}
