// Round 195g: LYNX's themed Gross Beat banks (Slot banks in the preset box). Every bank is a whole state of LYNX's own
// slots; its preset selects a pair of them. The factory bank of round 168m is not touched (GrossBeat168mTests).
// Included from tests.cpp after GrossBeat168mTests.inc (uses renderGrossBeat and gb168Slot).

namespace
{
const lynx::presets::Preset* gb195gPreset (const std::string& name)
{
    for (const auto& p : lynx::presets::factory (lynx::EffectKind::grossBeat))
        if (p.name == name && p.folder == "Slot banks")
            return &p;
    return nullptr;
}
} // namespace

TEST (gb195g_every_bank_is_full_and_valid)
{
    using namespace lynx::grossbeat;
    const auto& banks = factoryBanks();
    CHECK (banks.size() == 7);
    // the raw shapes, before setPoints clamps: delays 0…8 beats, x in order inside the bar, ≤ maxEditPoints (192d)
    for (const auto& fault : factoryBankShapeFaults())
        std::printf ("  shape fault: %s\n", fault.c_str());
    CHECK (factoryBankShapeFaults().empty());
    for (const auto& bank : banks)
    {
        for (int kind = 0; kind < 2; ++kind)
        {
            std::set<std::string> names;
            int named = 0;
            for (int i = 0; i < slotsPerKind; ++i)
            {
                const auto& slot = bank.state.slots[(std::size_t) (kind * slotsPerKind + i)];
                if (i == 0)
                {
                    CHECK (slot.name.empty() && slot.flat); // slot 1 plays the sound as it comes
                    continue;
                }
                named += slot.name.empty() ? 0 : 1;
                CHECK (slot.name.size() <= 18);         // fits the slot grid's cell
                CHECK (names.insert (slot.name).second); // no name twice on one side
                CHECK (! slot.flat);                     // every named slot does something
                CHECK (slot.points.size() >= 2 && slot.points.size() <= (std::size_t) maxEditPoints);
                double x = 0.0;
                for (const auto& p : slot.points)
                {
                    CHECK (std::isfinite (p.y) && p.y >= 0.0f && p.y <= 1.0f);
                    CHECK (p.dx >= 0.0);
                    x += p.dx;
                }
                CHECK (x == barBeats);
            }
            CHECK (named == slotsPerKind - 1);
        }
        CHECK (bank.timeSlot >= 0 && bank.timeSlot < slotsPerKind && bank.volumeSlot >= 0 && bank.volumeSlot < slotsPerKind);
        CHECK (bank.timeSlot + bank.volumeSlot > 0); // the preset shows the bank off at once
        // written in FL's layout and read back: the same slots, and writing again gives the same bytes
        const auto bytes = writeState (bank.state);
        const auto back = parseState (bytes.data(), bytes.size());
        CHECK (back.has_value());
        if (back)
        {
            CHECK (writeState (*back) == bytes);
            for (int i = 0; i < 2 * slotsPerKind; ++i)
                CHECK (back->slots[(std::size_t) i].name == bank.state.slots[(std::size_t) i].name);
        }
    }
}

TEST (gb195g_bank_presets_carry_their_bank)
{
    using namespace lynx::grossbeat;
    int listed = 0;
    for (const auto& p : lynx::presets::factory (lynx::EffectKind::grossBeat))
        listed += p.folder == "Slot banks" ? 1 : 0;
    CHECK (listed == (int) factoryBanks().size());
    for (const auto& bank : factoryBanks())
    {
        const auto* preset = gb195gPreset (bank.name);
        CHECK (preset != nullptr);
        if (preset == nullptr)
            continue;
        CHECK (preset->state == withState ({}, bank.state));
        auto slot = lynx::makeEffectSlot (lynx::EffectKind::grossBeat);
        const auto params = lynx::presets::apply (lynx::EffectKind::grossBeat, *preset, 120.0, nullptr, &slot.params);
        CHECK (rawFromParam (0, params[0]) == bank.timeSlot && rawFromParam (1, params[1]) == bank.volumeSlot);
        CHECK (slotNames (preset->state, false)[(std::size_t) bank.timeSlot] == bank.state.slots[(std::size_t) bank.timeSlot].name);
    }
    // the round-168m presets are still there, unchanged in number
    int others = 0;
    for (const auto& p : lynx::presets::factory (lynx::EffectKind::grossBeat))
        others += p.folder != "Slot banks" ? 1 : 0;
    CHECK (others == 29);
}

// the Stutters preset plays the first eighth of every beat again and again: a ramp in comes out as a saw that starts
// again every eighth of a beat (120 BPM at 48 kHz: a beat = 24000 samples, an eighth of a beat = 3000)
TEST (gb195g_stutters_preset_stutters)
{
    const auto* preset = gb195gPreset ("Stutters");
    CHECK (preset != nullptr);
    if (preset == nullptr)
        return;
    const auto& bank = lynx::grossbeat::factoryBanks().front();
    CHECK (bank.state.slots[(std::size_t) bank.timeSlot].name == "Stutter 1/8");
    std::vector<float> ramp (120000);
    for (int i = 0; i < (int) ramp.size(); ++i)
        ramp[(std::size_t) i] = (float) i / 120000.0f;
    // (declick off for this check: on a ramp its offset decays over 35 ms and hides where the read lands; the shape is
    // what is tested here)
    auto quiet = lynx::grossbeat::editableState (preset->state);
    quiet.options[8] = 0;
    const auto out = renderGrossBeat (gb168Slot (bank.timeSlot, 0, lynx::grossbeat::withState (preset->state, quiet)), ramp, 48000.0, 120.0);
    int good = 0, tried = 0;
    for (int beat = 1; beat < 4; ++beat)
        for (int cell = 0; cell < 8; ++cell)
            for (const int within : { 600, 1500, 2400 })
            {
                const auto t = beat * 24000 + cell * 3000 + within;      // time in the input
                const auto want = (float) (beat * 24000 + within) / 120000.0f; // the beat's first eighth, again
                ++tried;
                good += std::abs (out[(std::size_t) (t + 15)] - want) < 40.0f / 120000.0f ? 1 : 0;
            }
    CHECK (good == tried);
}

// Grooves and gates selects Trance 1: sixteenth notes 1101101101101011 on a steady input
TEST (gb195g_grooves_preset_gates_its_pattern)
{
    const auto* preset = gb195gPreset ("Grooves and gates");
    CHECK (preset != nullptr);
    if (preset == nullptr)
        return;
    const auto& bank = lynx::grossbeat::factoryBanks()[3];
    CHECK (bank.state.slots[(std::size_t) (lynx::grossbeat::slotsPerKind + bank.volumeSlot)].name == "Trance 1");
    const auto out = renderGrossBeat (gb168Slot (0, bank.volumeSlot, preset->state), std::vector<float> (100000, 1.0f), 48000.0, 120.0);
    const char* bits = "1101101101101011";
    for (int step = 0; step < 16; ++step)
        CHECK (out[(std::size_t) (15 + step * 6000 + 3000)] == (bits[step] == '1' ? 1.0f : 0.0f));
}

// the factory bank a new Gross Beat starts with is the one of 0.1.35.1 (round 168m), slot for slot
TEST (gb195g_factory_bank_unchanged)
{
    const auto fresh = lynx::makeEffectSlot (lynx::EffectKind::grossBeat);
    CHECK (fresh.state == lynx::grossbeat::factoryContainer());
    const auto names = lynx::grossbeat::slotNames (fresh.state, false);
    CHECK (names[1] == "Repeat 1/2 beat" && names[25] == "1/2 Spd Last Bt" && names[26].empty());
    const auto volume = lynx::grossbeat::slotNames (fresh.state, true);
    CHECK (volume[1] == "Gate 1 beat" && volume[30] == "Stutter gate 1/16" && volume[31].empty());
}
