// Round 190yb (Discord): SoundFont 2.01 modulators. A font's own pmod / imod modulators (velocity → filter, controller
// routings, LFO depths: GeneralUser GS uses them) were skipped; the ten default modulators stay LYNX's own code, and a
// font without modulators plays exactly as before. Uses the SoundFont158Tests.inc rig (sft::).

namespace
{
namespace sfm
{
using lynx::sf::Modulator;

std::string font (const char* name, std::vector<Modulator> inst, std::vector<Modulator> preset = {})
{
    lynx::sf::TestPreset p { "Mod", 0, 0 };
    p.instMods = std::move (inst), p.presetMods = std::move (preset);
    return sft::writeFile (sft::tempDir (name) + "/font.sf2", lynx::sf::makeTestFont ({ p }, 1));
}

void cc (sft::Rig& rig, int number, int value)
{
    const std::uint8_t m[3] { 0xB0, (std::uint8_t) number, (std::uint8_t) value };
    rig.inst->midiMessage (m, 3);
}

float level (sft::Rig& rig, int key = 72)
{
    rig.inst->noteOn (key, 0.8f);
    const auto x = rig.run (0.2);
    rig.inst->allNotesOff();
    (void) rig.run (0.3);
    return sft::peak (x, 4800);
}
} // namespace sfm
} // namespace

TEST (sf2mods190yb_merge_rules)
{
    using lynx::sf::Modulator;
    const Modulator cc74ToCutoff { 0x00CA, 8, 0, 0, -2000.0f }, wheelVibrato { 0x0081, 6, 0, 0, 100.0f };
    const Modulator copyOfDefault { 0x0081, 6, 0, 0, 50.0f }, link { 0x007F, 8, 0, 0, 100.0f }, toModulator { 0x00CA, 0x8001, 0, 0, 1.0f };
    const auto parse = [] (std::vector<Modulator> inst, std::vector<Modulator> preset = {}) {
        lynx::sf::TestPreset p { "Mod", 0, 0 };
        p.instMods = std::move (inst), p.presetMods = std::move (preset);
        auto f = lynx::sf::parseFont (lynx::sf::makeTestFont ({ p }, 1));
        CHECK (f != nullptr && ! f->presets.empty() && f->presets[0].regions.size() == 2);
        return f;
    };
    // no modulators: the regions carry none (the voices take the old code path, bit-identical)
    auto f = parse ({});
    for (const auto& r : f->presets[0].regions)
        CHECK (r.modulators.empty() && r.overriddenDefaults == 0);
    // a new routing is added; a changed default replaces it (its bit set); an exact copy of a default changes nothing;
    // links and modulator destinations are ignored
    f = parse ({ cc74ToCutoff, wheelVibrato, link, toModulator });
    for (const auto& r : f->presets[0].regions)
    {
        CHECK (r.modulators.size() == 2);
        CHECK (r.overriddenDefaults == (1u << 3));
    }
    f = parse ({ copyOfDefault });
    CHECK (f->presets[0].regions[0].modulators.empty() && f->presets[0].regions[0].overriddenDefaults == 0);
    // a preset modulator identical to an instrument one adds its amount; another is appended
    f = parse ({ cc74ToCutoff }, { Modulator { 0x00CA, 8, 0, 0, -400.0f }, Modulator { 0x00CB, 48, 0, 0, 100.0f } });
    const auto& r = f->presets[0].regions[0];
    CHECK (r.modulators.size() == 2);
    CHECK (r.modulators.size() == 2 && r.modulators[0].amount == -2400.0f && r.modulators[1].src == 0x00CB);
    // the preset level adds to a default too: the mod wheel's vibrato depth 50 + 25 cents
    f = parse ({}, { Modulator { 0x0081, 6, 0, 0, 25.0f } });
    CHECK (f->presets[0].regions[0].modulators.size() == 1 && f->presets[0].regions[0].modulators[0].amount == 75.0f
           && f->presets[0].regions[0].overriddenDefaults == (1u << 3));
}

TEST (sf2mods190yb_source_curves)
{
    using lynx::sf::mods::mapSource;
    CHECK (mapSource (0x0002, 0.0f) == 0.0f && mapSource (0x0002, 1.0f) == 1.0f && mapSource (0x0002, 0.25f) == 0.25f);
    CHECK (mapSource (0x0102, 0.25f) == 0.75f);                                     // negative
    CHECK (std::abs (mapSource (0x0202, 0.75f) - 0.5f) < 1e-6f && mapSource (0x0202, 0.0f) == -1.0f); // bipolar
    CHECK (mapSource (0x0C02, 0.49f) == 0.0f && mapSource (0x0C02, 0.5f) == 1.0f);  // switch
    // concave: −(20/96)·log10((1 − x)²): 0 at 0, 1 at 1, below the line in between; convex mirrors it
    CHECK (mapSource (0x0402, 0.0f) == 0.0f && mapSource (0x0402, 1.0f) == 1.0f && mapSource (0x0402, 0.5f) < 0.2f);
    CHECK (std::abs (mapSource (0x0402, 0.5f) - (-(20.0f / 96.0f) * std::log10 (0.25f))) < 1e-5f);
    CHECK (std::abs (mapSource (0x0802, 0.5f) - (1.0f - mapSource (0x0402, 0.5f))) < 1e-6f);
    // what LYNX applies
    using lynx::sf::mods::supported;
    CHECK (supported ({ 0x0502, 48, 0, 0, 960.0f }) && supported ({ 0x00CA, 8, 0, 2, 100.0f }));
    CHECK (! supported ({ 0x0086, 8, 0, 0, 1.0f })); // CC 6 (data entry): not a modulator source
    CHECK (! supported ({ 0x00CA, 8, 0, 1, 1.0f })); // transform 1: undefined
    CHECK (! supported ({ 0x00CA, 41, 0, 0, 1.0f })); // a generator that isn't a voice parameter (instrument)
    CHECK (! supported ({ 0x0000, 8, 0, 0, 1.0f }));  // no source
}

TEST (sf2mods190yb_controller_routings_play)
{
    // CC 74 → initial attenuation 200 cB: full CC 74 = 20 · 127/128 dB down
    {
        sft::Rig rig (sfm::font ("att", { { 0x00CA, 48, 0, 0, 200.0f } }));
        rig.set (lynx::sf::pVelocityCurve, 4);
        sfm::cc (rig, 74, 0);
        const auto open = sfm::level (rig);
        sfm::cc (rig, 74, 127);
        const auto down = sfm::level (rig);
        CHECK (open > 0.05f);
        CHECK (std::abs (20.0f * std::log10 (down / open) + 20.0f * 127.0f / 128.0f) < 0.2f);
        // and while a note sounds (a real-time destination)
        sfm::cc (rig, 74, 0);
        rig.inst->noteOn (72, 0.8f);
        const auto a = rig.run (0.2);
        sfm::cc (rig, 74, 127);
        const auto b = rig.run (0.2);
        rig.inst->allNotesOff();
        CHECK (sft::peak (b, 4800) < 0.2f * sft::peak (a, 4800));
    }
    // the same font with the controller at rest plays as a font without modulators (level within float rounding)
    {
        sft::Rig plain (sfm::font ("plain", {})), modded (sfm::font ("rest", { { 0x00CA, 48, 0, 0, 200.0f } }));
        plain.set (lynx::sf::pVelocityCurve, 4), modded.set (lynx::sf::pVelocityCurve, 4);
        const auto a = sfm::level (plain), b = sfm::level (modded);
        CHECK (std::abs (a - b) < 1e-4f * a);
    }
    // CC 2 (breath) → fine tune 100 cents: the pitch follows the controller (not the mod wheel: its default vibrato)
    {
        sft::Rig rig (sfm::font ("tune", { { 0x0082, 52, 0, 0, 100.0f } }));
        sfm::cc (rig, 2, 127);
        rig.inst->noteOn (72, 0.8f);
        const auto x = rig.run (1.0);
        rig.inst->allNotesOff();
        const auto expect = 523.25 * std::pow (2.0, 100.0 * 127.0 / 128.0 / 1200.0);
        CHECK (std::abs (sft::frequency (x, 48000.0) - expect) < 2.0);
    }
    // a font that sets the pitch wheel's default to 0 cents: bending does nothing
    {
        sft::Rig rig (sfm::font ("bend", { { 0x020E, 52, 0x0010, 0, 0.0f } }));
        const std::uint8_t up[3] { 0xE0, 0x7F, 0x7F };
        rig.inst->midiMessage (up, 3);
        rig.inst->noteOn (72, 0.8f);
        const auto x = rig.run (1.0);
        rig.inst->allNotesOff();
        CHECK (std::abs (sft::frequency (x, 48000.0) - 523.25) < 1.5);
    }
    // velocity → attenuation replaced by the font (concave, 480 cB instead of 960): 20·log10 of the ratio follows the
    // font's curve at the "SoundFont" velocity setting
    {
        sft::Rig rig (sfm::font ("vel", { { 0x0502, 48, 0, 0, 480.0f } }));
        rig.set (lynx::sf::pVelocityCurve, 0);
        rig.inst->noteOn (72, 1.0f);
        auto x = rig.run (0.2);
        rig.inst->allNotesOff();
        (void) rig.run (0.3);
        const auto full = sft::peak (x, 4800);
        rig.inst->noteOn (72, 64.0f / 127.0f);
        x = rig.run (0.2);
        rig.inst->allNotesOff();
        const auto half = sft::peak (x, 4800);
        const auto atFull = 480.0f * lynx::sf::mods::mapSource (0x0502, 127.0f / 128.0f);
        const auto atHalf = 480.0f * lynx::sf::mods::mapSource (0x0502, 64.0f / 128.0f);
        CHECK (std::abs (20.0f * std::log10 (half / full) + (atHalf - atFull) / 10.0f) < 0.3f);
    }
}
