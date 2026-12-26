// Round 192d: a damaged plug-in state (a word at the ends of an int, a NaN) reads as a refusal or as settings that are
// numbers; before, `raw - low end` ran past int in 22 readers (found by fuzz_flpstate). scripts/state-damage.sh does the same
// with more values, and the sanitizer run of this suite reports an overflow here. The states are LYNX's own defaults.

#include "core/AlsDevices.h"
#include "core/DrumSynthLive.h"
#include "core/FlmEffects.h"
#include "core/FlmFormat.h"
#include "core/FruityDance.h"
#include "core/FruityDelayBank.h"
#include "core/FruitySlicer.h"
#include "core/LmmsImport.h"
#include "core/EmphasisFx.h"
#include "core/Scratcher.h"
#include "core/SoundFont.h"
#include "core/StateWords.h"
#include "core/XmlLite.h"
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

// Emphasis' envelope order, stored from 0 before version 8: one more than an int's highest (fuzz_flpstate, 26 December); a good one as before
TEST (states192d_a_damaged_emphasis_order_stays_in_range)
{
    using namespace lynx;
    const auto order = [] (std::int32_t version, std::int32_t stored) {
        const auto s = emphasis::parse (c192d::state ({ version, 0, 0, stored }, 64));
        CHECK (s.has_value());
        return s ? s->raw[2] : -1;
    };
    for (int k = 0; k < 4; ++k)
        CHECK (order (7, k) == k + 1 && order (8, k + 1) == k + 1);
    CHECK (order (7, std::numeric_limits<std::int32_t>::max()) == 4 && order (7, std::numeric_limits<std::int32_t>::min()) == 1);
}

// Fruity Scratcher stores floats and reads four of them as whole numbers: a float that no int holds (fuzz_flpstate, 26 December)
TEST (states192d_a_damaged_scratcher_float_is_a_number_in_range)
{
    using namespace lynx;
    const auto words = [] (float stored) {
        auto d = c192d::state ({ 0xF462A }, 80);
        for (std::size_t i = 0; i < 14; ++i)
            c192d::putWord (d, 4 + 4 * i, std::bit_cast<std::uint32_t> (stored));
        return scratcher::parse (d);
    };
    for (const float stored : { 1e29f, -1e29f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 0.0f, 1.0f, -1.0f })
    {
        const auto s = words (stored);
        CHECK (s.has_value());
        if (s)
            for (const auto v : s->values)
                CHECK (v >= 0.0f && v <= 1.0f);
    }
    const auto forwards = words (1.9f), backwards = words (-1.0f), stopped = words (-0.9f); // (cut to 1, -1 and 0)
    CHECK (forwards && forwards->values[scratcher::transport] == 1.0f && backwards && backwards->values[scratcher::transport] == 0.0f);
    CHECK (stopped && stopped->values[scratcher::transport] == 0.5f && stopped->values[scratcher::mute] == 1.0f && stopped->values[scratcher::hold] == 0.0f);
}

// a Playlist track's number in an .flp, 1 for the first (fuzz_flp in round 192a, 26 December): the lowest int minus 1
TEST (states192d_a_damaged_playlist_track_number_is_no_track)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    flpexport::Report report;
    const auto good = flpexport::exportFlp (song, {}, report);
    std::size_t at = 0;
    for (std::size_t i = 0; i + 6 < good.size() && at == 0; ++i) // (event 0xEE, its length, then track 1)
        if (good[i] == 0xEE && good[i + 1] >= 13 && good[i + 1] < 0x80 && good[i + 2] == 1 && good[i + 3] == 0 && good[i + 4] == 0 && good[i + 5] == 0)
            at = i + 2;
    CHECK (at != 0);
    if (at == 0)
        return;
    const auto first = [&] (std::uint32_t stored) {
        auto d = good;
        c192d::putWord (d, at, stored);
        const auto project = flp::parseProject (d);
        CHECK (importFlp (project).channels.size() == importFlp (flp::parseProject (good)).channels.size());
        return project.arrangements.empty() || project.arrangements[0].tracks.empty() ? -99 : project.arrangements[0].tracks[0].index;
    };
    CHECK (first (1) == 0 && first (500) == 499 && first (0) == -1);
    CHECK (first (0x80000000u) == std::numeric_limits<int>::max()); // (the import leaves out what is not 0 to 499)
}

// a mixer preset of FL Studio before 8.0 counts level, pan and mix to 128, LYNX to 12800: a value whose hundredfold no int holds
TEST (states192d_a_damaged_old_mixer_preset_level_stays_an_int)
{
    using namespace lynx;
    const auto level = [] (std::uint32_t control, std::int32_t stored) {
        std::vector<std::uint8_t> d { 'F', 'L', 'h', 'd', 6, 0, 0, 0, 0, 0, 1, 0, 96, 0, 'F', 'L', 'd', 't', 0, 0, 0, 0, 0xC7, 6, '5', '.', '3', '.', '3', 0, 0xE1, 12 };
        const auto at = d.size();
        d.resize (at + 12);
        c192d::putWord (d, at + 4, control);
        c192d::putWord (d, at + 8, (std::uint32_t) stored);
        const auto project = flp::parseMixerPreset (d);
        CHECK (project.controls.size() == 1);
        return project.controls.empty() ? -1 : project.controls[0].value;
    };
    constexpr auto low = std::numeric_limits<std::int32_t>::min(), high = std::numeric_limits<std::int32_t>::max();
    for (const std::uint32_t control : { 0x20001F60u, 0x20001F01u }) // (the track's level, a slot's mix)
        CHECK (level (control, 100) == 10000 && level (control, -64) == -6400 && level (control, high) == high && level (control, low) == low);
}

// The same rule for sums and conversions behind the first list: each value FL writes comes out as before, the ends of an int stay in it
TEST (states192d_values_a_reader_works_out_stay_whole_numbers)
{
    using namespace lynx;
    constexpr auto low = std::numeric_limits<std::int32_t>::min(), high = std::numeric_limits<std::int32_t>::max();
    CHECK (plusWithin (60, 48) == 108 && plusWithin (high, 48) == high && plusWithin (low, -1) == low && plusWithin (-1, 1) == 0);
    CHECK (wholeOf (2.9) == 2 && wholeOf (-2.9f) == -2 && wholeOf<std::int64_t> (3.0e10) == 30'000'000'000);
    CHECK (wholeOf (1.0e30) == low && wholeOf (-1.0e30) == low && wholeOf<std::int64_t> (1.0e30) == std::numeric_limits<std::int64_t>::min()); // (as x86 gave it)

    const auto delay = [] (std::int32_t stored) { // Fruity Delay Bank, version 15: a time counts tenfold
        auto d = c192d::state ({ 15 }, 800);
        c192d::putWord (d, 4 + 4 * 12, (std::uint32_t) stored);
        const auto s = fldbank::parse (d);
        CHECK (s.has_value());
        return s ? s->p[12] : -1;
    };
    CHECK (delay (96) == 960 && delay (0) == 0 && delay (high) == 2'000'000'000 && delay (low) == -2'000'000'000);

    const auto morph = [] (std::int32_t stored) { // Fruity DrumSynth Live, a kit of 24 patches: patch 1's morph target moves by 48
        auto d = c192d::state ({ 1, 12 }, 8 + 0x240 + 24 * 38 * 4);
        c192d::putWord (d, 8 + 0x240 + 34 * 4, (std::uint32_t) stored);
        const auto p = drumSynthLiveParams (d);
        CHECK (p.has_value());
        return p ? p->at (34) : -1.0f;
    };
    CHECK (morph (3) == 51.0f && morph (high) == (float) high && morph (low) == (float) (low + 48));

    const auto method = [] (std::int32_t version, std::int32_t stored) { // Fruity Slicer: version 15 renumbered the stretching method
        auto d = c192d::state ({ version, 0, 0, 0, 0, stored }, 80);
        const auto s = fslicer::parse (d);
        CHECK (s.has_value());
        return s ? s->method : -1;
    };
    CHECK (method (14, 1) == 1 && method (14, 2) == 4 && method (15, 2) == 2 && method (14, high) == high);
}

// Ableton Live's MIDI devices: a note moves by the device's own range at most (the numbers came from no real set; 60 + int's end overflowed)
TEST (damaged192d_live_devices)
{
    using namespace lynx;
    const auto read = [] (const std::string& device) {
        xml::Document document;
        CHECK (document.parse (device));
        alsdev::Notes notes;
        return alsdev::noteEffectFromLiveDevice (document.root(), alsdev::Context {}, notes);
    };
    const auto pitch = [&] (const std::string& stored) {
        const auto e = read ("<MidiPitcher><Pitch><Manual Value=\"" + stored + "\" /></Pitch></MidiPitcher>");
        CHECK (e.has_value());
        return e ? e->semitones : -1000;
    };
    CHECK (pitch ("7") == 7 && pitch ("-128") == -128 && pitch ("128") == 128 && pitch ("2147483647") == 128 && pitch ("-1e300") == -128);

    const auto chord = [&] (const std::string& stored) {
        const auto e = read ("<MidiChord><Shift1><Manual Value=\"" + stored + "\" /></Shift1></MidiChord>");
        CHECK (e.has_value() && e->chord.size() == 1);
        return e && e->chord.size() == 1 ? e->chord[0].first : -1000;
    };
    CHECK (chord ("-12") == -12 && chord ("36") == 36 && chord ("2147483647") == 128 && chord ("-1e300") == -128);
}

// FL Studio Mobile: an automation lane's parameter number from a damaged song (939,524,096 of them were prepared: 3.7 GB)
TEST (damaged192d_mobile_lane_parameter)
{
    using namespace lynx;
    flm::Module module;
    for (std::uint32_t type = 1; type < 1000 && module.type == 0; ++type)
        if (flm::moduleName (type) != nullptr && ! flm::isGenerator (type) && flm::moduleCategory (type) != flm::ModuleCategory::noteEffect)
        {
            module.type = type;
            module.params.assign (32, 0.5f);
            if (flmfx::automate (module, 2, { 0.25f, 0.75f }).empty())
                module.type = 0;
        }
    CHECK (module.type != 0); // (a module with a parameter that moves)
    CHECK (flmfx::automate (module, 0x38000000, { 0.25f, 0.75f }).empty());
    CHECK (flmfx::automate (module, std::numeric_limits<int>::max(), { 0.25f, 0.75f }).empty());
}
