// Round 192d: a damaged plug-in state (a word at the ends of an int, a NaN) reads as a refusal or as settings that are
// numbers; before, `raw - low end` ran past int in 22 readers (found by fuzz_flpstate). scripts/state-damage.sh does the same
// with more values, and the sanitizer run of this suite reports an overflow here. The states are LYNX's own defaults.

#include "core/FruityDance.h"
#include "core/LmmsImport.h"
#include "core/SoundFont.h"
namespace c192d
{
inline void putWord (std::vector<std::uint8_t>& d, std::size_t at, std::uint32_t w)
{
    for (std::size_t b = 0; b < 4; ++b)
        d[at + b] = (std::uint8_t) (w >> (8 * b));
}
inline std::vector<std::uint8_t> state (std::initializer_list<std::int32_t> words, std::size_t size)
{
    std::vector<std::uint8_t> d (std::max (size, words.size() * 4));
    std::size_t at = 0;
    for (const auto w : words)
        putWord (d, at, (std::uint32_t) w), at += 4;
    return d;
}
} // namespace c192d

TEST (states192d_a_damaged_word_reads_as_a_number_or_not_at_all)
{
    using namespace lynx;
    int read = 0, bad = 0;
    for (const auto kind : flpexport::freshNativeKinds())
    {
        const auto w = flpexport::freshNativeState (makeEffectSlot (kind));
        CHECK (w.has_value());
        if (! w)
            continue;
        for (const std::uint32_t word : { 0x80000000u, 0x7fffffffu, 0x7fc00000u })
            for (std::size_t at = 0; at + 4 <= std::min<std::size_t> (w->second.size(), 400); at += 4)
            {
                auto d = w->second;
                c192d::putWord (d, at, word);
                const auto slot = effectFromFl (w->first, d, 120.0);
                if (! slot)
                    continue;
                ++read;
                for (const auto v : slot->params)
                    if (! std::isfinite (v))
                    {
                        if (bad++ < 10)
                            std::printf ("  %s: word %d = %08x reads as a setting that is no number\n", w->first.c_str(), (int) (at / 4), word);
                        break;
                    }
            }
    }
    CHECK (read > 1000);
    CHECK (bad == 0);
}

TEST (states192d_a_setting_past_the_end_stays_at_that_end)
{
    using namespace lynx;
    constexpr auto low = std::numeric_limits<std::int32_t>::min(), high = std::numeric_limits<std::int32_t>::max();
    const auto value = [] (const char* name, const std::vector<std::uint8_t>& d, int param) {
        const auto slot = effectFromFl (name, d, 120.0);
        CHECK (slot.has_value());
        return slot ? slot->params[(std::size_t) param] : -1.0f;
    };
    // Fruity X-Y Controller: speed (word 9, from 1024) and acceleration (word 10, from 256)
    const auto xy = [&] (std::int32_t s) { return c192d::state ({ 1, 0, 0, 0, 0, 0, 0, 0, 0, s, s }, 52); };
    for (const int p : { xy::speed (EffectKind::xyController), xy::acceleration (EffectKind::xyController) })
    {
        CHECK (value ("Fruity X-Y Controller", xy (low), p) == 0.0f);
        CHECK (value ("Fruity X-Y Controller", xy (high), p) == 1.0f);
    }
    // Fruity Free Filter: the type, also in the old layout a small one is converted from
    CHECK (value ("Fruity Free Filter", c192d::state ({ 1, low, 0, 0, 0 }, 20), 0) == 0.0f);
    CHECK (value ("Fruity Free Filter", c192d::state ({ 1, high, 0, 0, 0 }, 20), 0) == 1.0f);
    // Fruity Fast Dist: the pre-amp (from 64; its state has no version word)
    CHECK (value ("Fruity Fast Dist", c192d::state ({ low, 1, 0, 128, 128 }, 20), 0) == 0.0f);
    CHECK (value ("Fruity Fast Dist", c192d::state ({ high, 1, 0, 128, 128 }, 20), 0) == 1.0f);
}

// the same in the .flp's channel record (fuzz_flp, 26 December): the echo delay's pan, a whole 32-bit word in the file
TEST (states192d_a_damaged_echo_pan_in_an_flp_stays_at_its_end)
{
    using namespace lynx;
    for (const auto& [stored, wanted] : { std::pair { std::numeric_limits<std::int32_t>::min(), -1.0f }, std::pair { std::numeric_limits<std::int32_t>::max(), 1.0f },
                                          std::pair { 6400, 0.0f }, std::pair { 9600, 0.5f } })
    {
        flp::Project project;
        flp::Channel c;
        c.name = "Echo";
        c.type = flp::ChannelType::sampler;
        c.echoPan = stored;
        project.channels.push_back (c);
        const auto song = importFlp (project);
        CHECK (song.channels.size() == 1);
        if (! song.channels.empty())
            CHECK (song.channels[0].misc.echo.pan == wanted);
    }
}

// Fruity Dance's speed (word 5; fuzz_flpstate, 26 December): the far ends give the slowest and the fastest dancer
TEST (states192d_a_damaged_dancer_has_a_speed_in_range)
{
    using namespace lynx;
    const auto speed = [] (std::int32_t stored) {
        const auto s = dance::fromFl (c192d::state ({ 1, 0, 0, 1, 256, stored, 0, 0, 64 }, 40), {});
        CHECK (s.has_value());
        return s ? s->speed : -1.0f;
    };
    CHECK (speed (std::numeric_limits<std::int32_t>::min()) == 0.125f);
    CHECK (speed (std::numeric_limits<std::int32_t>::max()) == 4.0f);
    CHECK (speed (0) == 1.0f && speed (32) == 2.0f && speed (-32) == 0.5f);
}

// an LMMS project whose whole numbers are none (fuzz_otherprojects, 26 December): it opens, and a good one reads as before
TEST (states192d_an_lmms_project_with_numbers_past_int_opens)
{
    using namespace lynx;
    for (const std::string number : { "66666466666", "-1e300", "1e300", "57" })
    {
        const auto text = "<?xml version=\"1.0\"?><!DOCTYPE lmms-project><lmms-project version=\"1.0\" creator=\"LMMS\"><head bpm=\"120\" timesig_numerator=\"4\" "
                          "timesig_denominator=\"4\" mastervol=\"100\"/><song><trackcontainer type=\"song\"><track type=\"0\" name=\"K\" muted=\"0\"><instrumenttrack "
                          "vol=\"100\" pan=\"0\" pitch=\"" + number + "\" basenote=\"" + number + "\" fxch=\"" + number + "\"><instrument name=\"kicker\"><kicker "
                          "startfreq=\"150\" endfreq=\"40\" decay=\"440\"/></instrument></instrumenttrack><pattern steps=\"16\" pos=\"" + number + "\" name=\"B\"><note pos=\""
                          + number + "\" len=\"48\" key=\"" + number + "\" vol=\"100\" pan=\"0\"/></pattern></track></trackcontainer><fxmixer/></song></lmms-project>";
        std::string error;
        const auto song = importLmms (std::vector<std::uint8_t> (text.begin(), text.end()), LmmsImportOptions {}, &error);
        CHECK (song.has_value());
        CHECK (! song || song->channels.size() == 1);
    }
}

// SoundFont Player's vibrato (scripts/state-damage.sh, 26 December): past the knob's end stays at the end
TEST (states192d_a_damaged_soundfont_vibrato_stays_at_its_end)
{
    using namespace lynx;
    const auto vibrato = [] (int raw) { return sf::paramFromFl (10, raw)->second; };
    CHECK (vibrato (std::numeric_limits<int>::max()) == 1.0f && vibrato (128) == 1.0f && vibrato (127) == 1.0f);
    CHECK (vibrato (std::numeric_limits<int>::min()) == 0.0f && vibrato (-128) == 0.0f && vibrato (0) == 0.5f);
}
