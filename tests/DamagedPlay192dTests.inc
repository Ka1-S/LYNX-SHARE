// Round 192d: damaged plug-in states that read cleanly and stopped LYNX when a note played: Kepler Exo, FL Slayer, BassDrum
// and BeepMap crashed, Fruity DX10 never came back, others made numbers past int. Their knobs are now held in range where the
// state is read (keptWithin, core/StateWords.h). Here every damaged file of tests/fuzz/seeds/flpstate plays; a crash or a hang
// shows in any run of this suite, a number past int under sanitize.yml.

#include "core/Effects.h"
#include "core/Kepler.h"
#include "core/Patcher.h"
#include "core/SimSynth.h"

namespace damaged192d
{
// the song's instruments and effects as the engine starts them, a note and a few blocks; true when what they give is a number
inline bool plays (const lynx::Song& song)
{
    const auto make = lynx::patcher::builtInFactories (44100.0);
    std::vector<float> l (512), r (512);
    auto finite = true;
    const auto listen = [&] { finite = finite && std::isfinite (l[511]) && std::isfinite (r[511]); };
    for (const auto& c : song.channels)
        if (const auto instrument = make.instrument (c))
        {
            instrument->prepare (44100.0);
            instrument->configure (c, 120.0);
            instrument->noteOn (60, 0.8f);
            for (int block = 0; block < 4; ++block)
                instrument->render (l.data(), r.data(), 512, 1.0f, 1.0f), listen();
            instrument->noteOff (60);
            instrument->render (l.data(), r.data(), 512, 1.0f, 1.0f), listen();
        }
    for (const auto& insert : song.mixer)
        for (const auto& slot : insert.effects)
            if (const auto effect = make.effect (slot))
            {
                effect->prepare (44100.0);
                for (int block = 0; block < 4; ++block)
                {
                    for (std::size_t i = 0; i < 512; ++i)
                        l[i] = r[i] = 0.3f * std::sin ((float) i * 0.05f);
                    effect->process (l.data(), r.data(), 512, slot.params, 120.0), listen();
                }
            }
    return finite;
}
} // namespace damaged192d

TEST (damaged192d_kept_within)
{
    using lynx::keptWithin;
    constexpr auto nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    static_assert (keptWithin (5, 0, 9) == 5 && keptWithin (-5, 0, 9) == 0 && keptWithin (50, 0, 9) == 9);
    CHECK (keptWithin (nan, -1.0f, 1.0f) == -1.0f && keptWithin (inf, -1.0f, 1.0f) == 1.0f && keptWithin (-inf, -1.0f, 1.0f) == -1.0f);
    CHECK (keptWithin (1.0f, 0.0f, 1.0f) == 1.0f && std::signbit (keptWithin (-0.0f, 0.0f, 1.0f))); // (a value inside its range keeps every bit)
}

TEST (damaged192d_states_play)
{
    using namespace lynx;
    namespace fs = std::filesystem;
    auto seeds = fs::path ("tests/fuzz/seeds/flpstate"); // (from the repository root, as scripts/run-tests.sh runs)
    if (! fs::is_directory (seeds))
        seeds = fs::path (__FILE__).parent_path() / "fuzz" / "seeds" / "flpstate";
    std::set<std::string> played;
    if (fs::is_directory (seeds))
        for (const auto& entry : fs::directory_iterator (seeds))
        {
            const auto file = entry.path().filename().string();
            if (file.rfind ("damaged-", 0) != 0)
                continue;
            std::ifstream in (entry.path(), std::ios::binary);
            const std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
            const auto zero = std::find (bytes.begin() + (bytes.empty() ? 0 : 1), bytes.end(), 0);
            CHECK (zero != bytes.end());
            if (zero == bytes.end())
                continue;
            flp::Project project;
            project.version = "25.2.0.5000";
            project.versionNumber = 25'002'000u;
            flp::Channel channel;
            channel.type = flp::ChannelType::instrument;
            channel.name = channel.pluginName = std::string (bytes.begin() + 1, zero);
            channel.pluginState = std::vector<std::uint8_t> (zero + 1, bytes.end());
            channel.mixerTrack = 1;
            project.channels.push_back (channel);
            project.mixer.resize (2);
            project.mixer[1].index = 1;
            flp::MixerInsert::Slot slot;
            slot.plugin = channel.pluginName;
            slot.state = channel.pluginState;
            project.mixer[1].slots.push_back (slot);
            const auto song = importFlp (project, fuzz::samplesExist());
            const auto finite = damaged192d::plays (song);
            CHECK (finite);
            if (! finite)
                std::printf ("  %s\n", file.c_str());
            played.insert (file);
        }
    for (const char* file : { "damaged-kepler-exo", "damaged-slayer", "damaged-slayer-2", "damaged-bassdrum", "damaged-beepmap", "damaged-dx10", "damaged-3x-osc", "damaged-granulizer",
                              "damaged-convolver", "damaged-delay-bank-2", "damaged-delay-bank-3", "damaged-wave-shaper" })
        CHECK (played.count (file) == 1); // (files that are not found must not pass quietly)
}

// Fruity Convolver's predelay knob (half a second at its end) as a damaged word: 7^x of it, in samples, was past every whole
// number, or gigabytes of silence in front of the impulse
TEST (damaged192d_convolver_predelay)
{
    using namespace lynx;
    const auto bytes = damaged192d::seed ("flpstate", "damaged-convolver");
    const auto zero = std::find (bytes.begin() + (bytes.empty() ? 0 : 1), bytes.end(), 0);
    CHECK (zero != bytes.end());
    if (zero == bytes.end())
        return;
    std::vector<std::uint8_t> state (zero + 1, bytes.end());
    const auto whole = convolver::parseState (state);
    CHECK (whole && whole->knobsAt > 0 && whole->knobCount >= 4);
    if (! whole || whole->knobsAt == 0)
        return;
    for (const auto& [raw, read] : { std::pair { 0, 0 }, { 1000, 1000 }, { 2000, 2000 }, { -2000, -2000 }, { 5000, 2000 }, { 0x41200000, 2000 },
                                     { std::numeric_limits<int>::max(), 2000 }, { std::numeric_limits<int>::min(), -2000 } })
    {
        c192d::putWord (state, whole->knobsAt + 4, (std::uint32_t) raw);
        const auto s = convolver::parseState (state);
        CHECK (s && s->knobs[1] == read);
    }
}

TEST (damaged192d_simsynth_plays)
{
    using namespace lynx;
    std::vector<std::uint8_t> sim (564, 0);
    for (int i = 0; i < 45; ++i)
    {
        const double far = i % 2 == 0 ? 1e300 : -1e300;
        std::memcpy (sim.data() + 8 * i, &far, 8);
    }
    sim[560] = 14;
    CHECK (! simSynthHostParams (sim).empty());
    {
        ChannelDef channel;
        channel.instrument = InstrumentKind::simsynth;
        channel.pluginState = sim;
        auto instrument = makeSimSynthInstrument();
        instrument->prepare (192000.0);
        instrument->configure (channel, 120.0);
        instrument->noteOn (60, 0.8f);
        std::vector<float> l (4096), r (4096);
        for (int block = 0; block < 8; ++block)
            instrument->render (l.data(), r.data(), 4096, 1.0f, 1.0f);
        instrument->noteOff (60);
        instrument->render (l.data(), r.data(), 4096, 1.0f, 1.0f);
    }
}

TEST (damaged192d_kepler_exo_old_rates)
{
    using namespace lynx;
    const auto word = [] (std::vector<std::uint8_t>& d, std::size_t at, std::int32_t w) { c192d::putWord (d, at, (std::uint32_t) w); };
    const auto number = [] (std::vector<std::uint8_t>& d, std::size_t at, float v) { std::memcpy (d.data() + at, &v, 4); };
    // Kepler Exo, an old state (version 1): its LFO rates are converted when it plays
    for (const auto rate : { 1.0e30f, -1.0e30f, 0.5f })
    {
        const auto file = damaged192d::seed ("flpstate", "damaged-kepler");
        CHECK (file.size() > 64);
        if (file.size() <= 64)
            return;
        std::vector<std::uint8_t> d (file.begin() + 8, file.end());
        d[0x17] = '2'; // ("Kepler-2": Kepler Exo's layout, whose first versions kept other rates)
        d.resize (0x21);
        d.resize (0x21 + 4 * 0x40 + 4);
        word (d, 0x19, 1), word (d, 0x1D, 0x40);
        for (std::size_t at = 0x21; at < 0x21 + 4 * 0x40; at += 4)
            number (d, at, rate);
        ChannelDef channel;
        channel.instrument = InstrumentKind::kepler;
        channel.samplePath = "KeplerExo_x64.dll"; // (no such file: LYNX's own tables)
        channel.pluginState = d;
        auto instrument = makeKeplerInstrument();
        instrument->prepare (44100.0);
        instrument->configure (channel, 120.0);
        instrument->noteOn (60, 0.8f);
        std::vector<float> l (4096), r (4096);
        instrument->render (l.data(), r.data(), 4096, 1.0f, 1.0f);
    }
}
